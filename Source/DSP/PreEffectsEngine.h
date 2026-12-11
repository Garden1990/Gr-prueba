#pragma once
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <cmath>

class PreEffectsEngine
{
public:
    struct Params
    {
        bool gateOn = true;
        float gateThreshDb = -65.0f;
        float gateReleaseMs = 80.0f;

        bool compOn = false;
        float compAmount = 4.0f;
        float compLevel = 5.0f;
        bool compSnappy = false;
        float compAttackMs = 12.0f;
        float compReleaseMs = 140.0f;
        float compMixPct = 100.0f;

        bool tsOn = false;
        float tsDrive = 1.5f;
        float tsTone = 6.0f;
        float tsLevel = 7.5f;

        bool precOn = false;
        float precDrive = 1.0f;
        float precBright = 5.5f;
        float precVolume = 7.5f;
        int precAttack = 3;
        float precMid = 5.0f;

        bool klonOn = false;
        float klonGain = 2.5f;
        float klonTreble = 5.5f;
        float klonOutput = 6.5f;
        float klonBass = 5.0f;
    };

    void prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        numChannels = juce::jlimit(1, 2, (int)spec.numChannels);
        reset();
    }

    void reset()
    {
        gateEnv = 0.0f;
        gateGain = 1.0f;
        gateHoldCounter = 0;
        compEnv = 0.0f;
        gainReductionDb.store(0.0f, std::memory_order_relaxed);

        for (int ch = 0; ch < 2; ++ch)
        {
            gateSidechainHpf[ch].reset();

            tsPreHpf[ch].reset();
            tsMidHump[ch].reset();
            tsToneLpf[ch].reset();
            tsDcBlock[ch].reset();

            precAttackHpf[ch].reset();
            precMidPeak[ch].reset();
            precBrightShelf[ch].reset();
            precDcBlock[ch].reset();

            klonBassShelf[ch].reset();
            klonMidHump[ch].reset();
            klonTrebleShelf[ch].reset();
            klonDcBlock[ch].reset();
        }
    }

    void process(juce::AudioBuffer<float>& buffer, const Params& p)
    {
        const int chCount = juce::jmin(2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();
        if (chCount == 0 || numSamples == 0)
            return;

        updateFilters(p);

        // 1. NOISE GATE CON SIDECHAIN HPF + HOLD ANTI-CHATTERING
        if (p.gateOn)
        {
            const float threshLin = juce::Decibels::decibelsToGain(p.gateThreshDb);
            const float closeThreshLin = threshLin * 0.72f;
            const float attCoeff = std::exp(-1.0f / (float)(sampleRate * 0.0012));
            const float relCoeff = std::exp(-1.0f / (float)(sampleRate * (juce::jmax(10.0f, p.gateReleaseMs) * 0.001)));
            const float gateOpenSmooth  = 1.0f - std::exp(-1.0f / (float)(sampleRate * 0.0015));
            const float gateCloseSmooth = 1.0f - std::exp(-1.0f / (float)(sampleRate * (juce::jmax(10.0f, p.gateReleaseMs) * 0.001)));
            const int holdSamples = (int)(sampleRate * 0.018); // 18 ms de hold para evitar cortes abruptos en palm-mutes

            for (int i = 0; i < numSamples; ++i)
            {
                float scPeak = 0.0f;
                for (int ch = 0; ch < chCount; ++ch)
                {
                    const float sc = gateSidechainHpf[ch].processSample(buffer.getSample(ch, i));
                    scPeak = juce::jmax(scPeak, std::abs(sc));
                }

                if (scPeak > gateEnv)
                    gateEnv = attCoeff * gateEnv + (1.0f - attCoeff) * scPeak;
                else
                    gateEnv = relCoeff * gateEnv + (1.0f - relCoeff) * scPeak;

                float targetG = 0.0f;
                if (gateEnv >= threshLin)
                {
                    targetG = 1.0f;
                    gateHoldCounter = holdSamples;
                }
                else if (gateHoldCounter > 0)
                {
                    --gateHoldCounter;
                    targetG = 1.0f;
                }
                else if (gateEnv >= closeThreshLin && gateGain > 0.5f)
                {
                    targetG = 1.0f;
                }

                const float coeff = (targetG > gateGain) ? gateOpenSmooth : gateCloseSmooth;
                gateGain += coeff * (targetG - gateGain);

                for (int ch = 0; ch < chCount; ++ch)
                    buffer.setSample(ch, i, buffer.getSample(ch, i) * gateGain);
            }
        }
        else
        {
            gateGain = 1.0f;
            gateHoldCounter = 0;
        }

        // 2. COMPRESSOR (Soft-knee + mezcla paralela)
        float maxBlockGrDb = 0.0f;
        if (p.compOn)
        {
            const float amt = p.compAmount / 10.0f;
            const float threshDb = -10.0f - amt * 26.0f;
            const float ratio = 2.5f + amt * 5.5f;
            const float kneeWidth = 6.0f;
            const double attSec = p.compSnappy ? 0.0022 : juce::jlimit(0.0005, 0.060, (double)p.compAttackMs * 0.001);
            const double relSec = juce::jlimit(0.020, 0.400, (double)p.compReleaseMs * 0.001);
            const float attC = std::exp(-1.0f / (float)(sampleRate * attSec));
            const float relC = std::exp(-1.0f / (float)(sampleRate * relSec));
            const float makeup = juce::Decibels::decibelsToGain((p.compLevel - 5.0f) * 3.0f + amt * 6.5f);
            const float mix = juce::jlimit(0.0f, 1.0f, p.compMixPct / 100.0f);

            for (int i = 0; i < numSamples; ++i)
            {
                float peak = 0.0f;
                for (int ch = 0; ch < chCount; ++ch)
                    peak = juce::jmax(peak, std::abs(buffer.getSample(ch, i)));

                if (peak > compEnv)
                    compEnv = attC * compEnv + (1.0f - attC) * peak;
                else
                    compEnv = relC * compEnv + (1.0f - relC) * peak;

                const float envDb = juce::Decibels::gainToDecibels(compEnv + 1e-7f);
                const float overDb = envDb - threshDb;
                float gainRedDb = 0.0f;

                if (overDb > kneeWidth * 0.5f)
                {
                    gainRedDb = -overDb * (1.0f - 1.0f / ratio);
                }
                else if (overDb > -kneeWidth * 0.5f)
                {
                    const float x = overDb + kneeWidth * 0.5f;
                    gainRedDb = -(1.0f - 1.0f / ratio) * (x * x) / (2.0f * kneeWidth);
                }

                const float g = juce::Decibels::decibelsToGain(gainRedDb) * makeup;
                if (gainRedDb < maxBlockGrDb)
                    maxBlockGrDb = gainRedDb;

                for (int ch = 0; ch < chCount; ++ch)
                {
                    const float dry = buffer.getSample(ch, i);
                    const float wet = dry * g;
                    buffer.setSample(ch, i, dry * (1.0f - mix) + wet * mix);
                }
            }
            const float prevGr = gainReductionDb.load(std::memory_order_relaxed);
            const float nextGr = (maxBlockGrDb < prevGr) ? maxBlockGrDb : prevGr * 0.82f;
            gainReductionDb.store(nextGr, std::memory_order_relaxed);
        }
        else
        {
            const float prevGr = gainReductionDb.load(std::memory_order_relaxed);
            gainReductionDb.store(prevGr * 0.75f, std::memory_order_relaxed);
        }

        // 3. CLASSIC TS (Soft-clipping asimétrico + DC block)
        if (p.tsOn)
        {
            const float drive = 1.2f + std::pow(p.tsDrive / 10.0f, 1.3f) * 14.0f;
            const float outGain = juce::Decibels::decibelsToGain((p.tsLevel - 5.0f) * 3.2f + 2.5f);

            for (int ch = 0; ch < chCount; ++ch)
            {
                float* data = buffer.getWritePointer(ch);
                for (int i = 0; i < numSamples; ++i)
                {
                    float dry = data[i];
                    float x = tsPreHpf[ch].processSample(dry);
                    x = tsMidHump[ch].processSample(x);

                    float clipped = std::tanh((x * drive) + 0.08f) - std::tanh(0.08f);
                    float mixed = 0.78f * clipped + 0.22f * dry;
                    mixed = tsToneLpf[ch].processSample(mixed);
                    mixed = tsDcBlock[ch].processSample(mixed);
                    data[i] = mixed * outGain;
                }
            }
        }

        // 4. PRECISION DRIVE (Attack 6-pos + Mid + Bright + DC block)
        if (p.precOn)
        {
            const float drive = 1.1f + std::pow(p.precDrive / 10.0f, 1.35f) * 13.0f;
            const float outGain = juce::Decibels::decibelsToGain((p.precVolume - 5.0f) * 3.4f + 3.0f);

            for (int ch = 0; ch < chCount; ++ch)
            {
                float* data = buffer.getWritePointer(ch);
                for (int i = 0; i < numSamples; ++i)
                {
                    float x = precAttackHpf[ch].processSample(data[i]);
                    x = precMidPeak[ch].processSample(x);
                    float sat = std::tanh(x * drive * 1.15f);
                    sat = precBrightShelf[ch].processSample(sat);
                    sat = precDcBlock[ch].processSample(sat);
                    data[i] = sat * outGain;
                }
            }
        }

        // 5. KLON CENTAUR (Dual-ganged clean/dirty blend + Bass/Treble + DC block)
        if (p.klonOn)
        {
            const float gNorm = p.klonGain / 10.0f;
            const float cleanWeight = 1.0f - gNorm * 0.65f;
            const float dirtyWeight = 0.25f + gNorm * 0.85f;
            const float drive = 1.5f + gNorm * 11.0f;
            const float outGain = juce::Decibels::decibelsToGain((p.klonOutput - 5.0f) * 3.2f + 2.0f);

            for (int ch = 0; ch < chCount; ++ch)
            {
                float* data = buffer.getWritePointer(ch);
                for (int i = 0; i < numSamples; ++i)
                {
                    float dry = data[i];
                    float bassShaped = klonBassShelf[ch].processSample(dry);
                    float boosted = klonMidHump[ch].processSample(bassShaped);
                    float clip = std::tanh((boosted * drive) + 0.12f) - std::tanh(0.12f);
                    float sum = bassShaped * cleanWeight + clip * dirtyWeight;
                    sum = klonTrebleShelf[ch].processSample(sum);
                    sum = klonDcBlock[ch].processSample(sum);
                    data[i] = sum * outGain;
                }
            }
        }
    }

public:
    float getGainReductionDb() const noexcept { return gainReductionDb.load(std::memory_order_relaxed); }

private:
    void updateFilters(const Params& p)
    {
        auto scHpf = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 95.0f, 0.707f);
        auto dcBlk = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 14.0f, 0.707f);

        const float tsToneHz = 900.0f + (p.tsTone / 10.0f) * 3600.0f;
        auto tsHpf  = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 130.0f, 0.707f);
        auto tsMid  = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, 720.0f, 1.1f,
                        juce::Decibels::decibelsToGain(5.5f));
        auto tsLpf  = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, tsToneHz, 0.707f);

        const float attackFreqs[6] = { 65.0f, 95.0f, 130.0f, 170.0f, 215.0f, 260.0f };
        const int attIdx = juce::jlimit(0, 5, p.precAttack);
        const float precMidDb = (p.precMid - 5.0f) * 2.2f;
        const float brightDb = (p.precBright - 5.0f) * 2.2f;
        auto prHpf = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, attackFreqs[attIdx], 0.75f);
        auto prMid = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, 850.0f, 1.05f,
                        juce::Decibels::decibelsToGain(precMidDb));
        auto prShf = juce::dsp::IIR::Coefficients<float>::makeHighShelf(sampleRate, 2400.0f, 0.707f,
                        juce::Decibels::decibelsToGain(brightDb));

        const float klonBassDb = (p.klonBass - 5.0f) * 2.2f;
        const float klonMidDb = 1.5f + (p.klonGain / 10.0f) * 4.5f;
        const float klonTrebDb = (p.klonTreble - 5.0f) * 2.4f;
        auto klBass = juce::dsp::IIR::Coefficients<float>::makeLowShelf(sampleRate, 180.0f, 0.707f,
                        juce::Decibels::decibelsToGain(klonBassDb));
        auto klMid = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, 980.0f, 0.95f,
                        juce::Decibels::decibelsToGain(klonMidDb));
        auto klShf = juce::dsp::IIR::Coefficients<float>::makeHighShelf(sampleRate, 2100.0f, 0.707f,
                        juce::Decibels::decibelsToGain(klonTrebDb));

        for (int ch = 0; ch < 2; ++ch)
        {
            *gateSidechainHpf[ch].coefficients = *scHpf;
            *tsPreHpf[ch].coefficients         = *tsHpf;
            *tsMidHump[ch].coefficients        = *tsMid;
            *tsToneLpf[ch].coefficients        = *tsLpf;
            *tsDcBlock[ch].coefficients        = *dcBlk;
            *precAttackHpf[ch].coefficients    = *prHpf;
            *precMidPeak[ch].coefficients      = *prMid;
            *precBrightShelf[ch].coefficients  = *prShf;
            *precDcBlock[ch].coefficients      = *dcBlk;
            *klonBassShelf[ch].coefficients    = *klBass;
            *klonMidHump[ch].coefficients      = *klMid;
            *klonTrebleShelf[ch].coefficients  = *klShf;
            *klonDcBlock[ch].coefficients      = *dcBlk;
        }
    }

    double sampleRate = 44100.0;
    int numChannels = 2;

    float gateEnv = 0.0f;
    float gateGain = 1.0f;
    int gateHoldCounter = 0;
    float compEnv = 0.0f;
    std::atomic<float> gainReductionDb { 0.0f };

    juce::dsp::IIR::Filter<float> gateSidechainHpf[2];
    juce::dsp::IIR::Filter<float> tsPreHpf[2], tsMidHump[2], tsToneLpf[2], tsDcBlock[2];
    juce::dsp::IIR::Filter<float> precAttackHpf[2], precMidPeak[2], precBrightShelf[2], precDcBlock[2];
    juce::dsp::IIR::Filter<float> klonBassShelf[2], klonMidHump[2], klonTrebleShelf[2], klonDcBlock[2];
};
