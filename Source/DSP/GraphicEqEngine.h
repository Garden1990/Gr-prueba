#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>

class GraphicEqEngine
{
public:
    static constexpr int numBands = 9;
    static constexpr float defaultBandFreqs[numBands] = {
        75.0f, 150.0f, 250.0f, 400.0f, 800.0f, 1500.0f, 4500.0f, 8000.0f, 12000.0f
    };

    struct Params
    {
        bool enabled = true;
        float hpfHz = 20.0f;
        float lpfHz = 20000.0f;
        std::array<float, numBands> gainsDb { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
        std::array<float, numBands> freqsHz { 75.0f, 150.0f, 250.0f, 400.0f, 800.0f, 1500.0f, 4500.0f, 8000.0f, 12000.0f };
    };

    void prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        reset();
    }

    void reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            hpf[ch].reset();
            lpf[ch].reset();
            for (int b = 0; b < numBands; ++b)
                bands[ch][b].reset();
        }
    }

    void process(juce::AudioBuffer<float>& buffer, const Params& p)
    {
        if (!p.enabled)
            return;

        const int chCount = juce::jmin(2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();
        if (chCount == 0 || numSamples == 0)
            return;

        bool needUpdate = (std::abs(sampleRate - lastCoeffSr) > 0.5)
            || (std::abs(p.hpfHz - lastHpf) > 0.05f)
            || (std::abs(p.lpfHz - lastLpf) > 0.5f);
        if (!needUpdate)
        {
            for (int b = 0; b < numBands; ++b)
            {
                if (std::abs(p.gainsDb[b] - lastGains[b]) > 0.01f
                    || std::abs(p.freqsHz[b] - lastFreqs[b]) > 0.25f)
                {
                    needUpdate = true;
                    break;
                }
            }
        }
        if (needUpdate)
        {
            updateCoefficients(p);
            lastCoeffSr = sampleRate;
            lastHpf = p.hpfHz;
            lastLpf = p.lpfHz;
            lastGains = p.gainsDb;
            lastFreqs = p.freqsHz;
        }

        const bool runHpf = p.hpfHz > 21.0f;
        const bool runLpf = p.lpfHz < 19900.0f;

        for (int ch = 0; ch < chCount; ++ch)
        {
            float* data = buffer.getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
            {
                float x = data[i];
                if (runHpf) x = hpf[ch].processSample(x);
                if (runLpf) x = lpf[ch].processSample(x);

                for (int b = 0; b < numBands; ++b)
                {
                    if (std::abs(p.gainsDb[b]) > 0.02f)
                        x = bands[ch][b].processSample(x);
                }
                data[i] = x;
            }
        }
    }

    static float computeMagnitudeDb(float freq, const Params& p)
    {
        if (!p.enabled)
            return 0.0f;

        float totalDb = 0.0f;

        if (p.hpfHz > 21.0f)
        {
            const float r = p.hpfHz / juce::jmax(10.0f, freq);
            const float mag = 1.0f / std::sqrt(1.0f + std::pow(r, 4.0f));
            totalDb += juce::Decibels::gainToDecibels(mag, -36.0f);
        }

        if (p.lpfHz < 19900.0f)
        {
            const float r = freq / juce::jmax(20.0f, p.lpfHz);
            const float mag = 1.0f / std::sqrt(1.0f + std::pow(r, 4.0f));
            totalDb += juce::Decibels::gainToDecibels(mag, -36.0f);
        }

        const float Q = 1.45f;
        for (int b = 0; b < numBands; ++b)
        {
            const float gDb = p.gainsDb[b];
            if (std::abs(gDb) < 0.01f)
                continue;

            const float f0 = juce::jlimit(25.0f, 19000.0f, p.freqsHz[b]);
            const float logDist = std::log2(freq / f0);
            const float bw = 1.0f / Q;
            const float bell = std::exp(-(logDist * logDist) / (bw * bw * 0.68f));
            totalDb += gDb * bell;
        }

        return juce::jlimit(-24.0f, 18.0f, totalDb);
    }

    static std::array<float, numBands> computeGuitarBalanceCurve(const juce::AudioBuffer<float>& buffer, double sr)
    {
        std::array<float, numBands> out { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
        const int numSamples = buffer.getNumSamples();
        const int chCount = buffer.getNumChannels();
        if (numSamples < 64 || chCount == 0 || sr <= 0.0)
            return out;

        float bandEnergy[numBands] {};
        for (int b = 0; b < numBands; ++b)
        {
            juce::dsp::IIR::Filter<float> bp;
            auto coeffs = juce::dsp::IIR::Coefficients<float>::makeBandPass(sr, defaultBandFreqs[b], 1.8f);
            *bp.coefficients = *coeffs;
            double acc = 0.0;
            for (int ch = 0; ch < chCount; ++ch)
            {
                const float* d = buffer.getReadPointer(ch);
                for (int i = 0; i < numSamples; i += 2)
                {
                    float s = bp.processSample(d[i]);
                    acc += (double)s * (double)s;
                }
            }
            bandEnergy[b] = (float)(acc / (double)juce::jmax(1, (numSamples / 2) * chCount));
        }

        const float refMid = juce::jmax(1e-9f, 0.5f * (bandEnergy[4] + bandEnergy[5]));
        const float targetRatios[numBands] = { 0.65f, 0.85f, 0.55f, 0.60f, 1.05f, 1.15f, 1.10f, 0.85f, 0.65f };

        for (int b = 0; b < numBands; ++b)
        {
            const float ratio = (bandEnergy[b] + 1e-9f) / refMid;
            const float diffDb = 10.0f * std::log10(targetRatios[b] / juce::jlimit(0.05f, 20.0f, ratio));
            out[(size_t)b] = juce::jlimit(-6.0f, 6.0f, std::round(diffDb * 5.0f) / 5.0f);
        }
        return out;
    }

private:
    void updateCoefficients(const Params& p)
    {
        const float maxNyquist = (float)(sampleRate * 0.48);
        const float safeHpf = juce::jlimit(20.0f, maxNyquist, p.hpfHz);
        const float safeLpf = juce::jlimit(20.0f, maxNyquist, p.lpfHz);

        auto hpfC = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, safeHpf, 0.707f);
        auto lpfC = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, safeLpf, 0.707f);

        for (int ch = 0; ch < 2; ++ch)
        {
            *hpf[ch].coefficients = *hpfC;
            *lpf[ch].coefficients = *lpfC;
        }

        for (int b = 0; b < numBands; ++b)
        {
            const float safeFreq = juce::jlimit(20.0f, maxNyquist, p.freqsHz[b]);
            const float gainLin = juce::Decibels::decibelsToGain(juce::jlimit(-12.0f, 12.0f, p.gainsDb[b]));
            auto bandC = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, safeFreq, 1.45f, gainLin);
            for (int ch = 0; ch < 2; ++ch)
                *bands[ch][b].coefficients = *bandC;
        }
    }

    double sampleRate = 44100.0;
    double lastCoeffSr = 0.0;
    float lastHpf = -999.0f, lastLpf = -999.0f;
    std::array<float, numBands> lastGains {};
    std::array<float, numBands> lastFreqs {};
    juce::dsp::IIR::Filter<float> hpf[2], lpf[2];
    juce::dsp::IIR::Filter<float> bands[2][numBands];
};
