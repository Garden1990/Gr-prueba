#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cmath>

class AmpEngine
{
public:
    enum Model
    {
        FenderTwin = 0,
        VoxAC30,
        MesaLoneStar,
        FriedmanBE100,
        SoldanoSLO100,
        DiezelVH4,
        Peavey5150,
        PRSArchon,
        AmpegSVT,
        NumModels
    };

    struct Params
    {
        bool bypass = false;
        int oversampleOrder = 1;
        int model = FriedmanBE100;
        float gain = 5.0f;
        float bass = 5.0f;
        float mid = 5.0f;
        float treble = 5.0f;
        float presence = 5.0f;
        float depth = 5.0f;
        float master = 5.0f;
        bool switch1 = false;
        bool switch2 = false;
        float extra1 = 5.0f;
        float extra2 = 5.0f;
    };

    void prepare(const juce::dsp::ProcessSpec& spec)
    {
        baseSampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        numChannels = juce::jmax(1, (int)spec.numChannels);
        maxBlockSize = juce::jmax(32, (int)spec.maximumBlockSize);

        for (int i = 0; i < 3; ++i)
            oversamplers[i].reset();

        rebuildOversampler(1);

        for (int ch = 0; ch < 2; ++ch)
        {
            gainSmoothed[ch].reset(baseSampleRate, 0.015);
            masterSmoothed[ch].reset(baseSampleRate, 0.015);
            sagEnv[ch] = 0.0f;
            currentGainNorm[ch] = 0.5f;
            currentMasterNorm[ch] = 0.5f;
        }

        bassSmoothed.reset(baseSampleRate, 0.020);
        midSmoothed.reset(baseSampleRate, 0.020);
        trebleSmoothed.reset(baseSampleRate, 0.020);
        presenceSmoothed.reset(baseSampleRate, 0.020);
        depthSmoothed.reset(baseSampleRate, 0.020);
        extra1Smoothed.reset(baseSampleRate, 0.020);
        extra2Smoothed.reset(baseSampleRate, 0.020);

        lastModel = -1;
        lastSw1 = false;
        lastSw2 = false;
    }

    void reset()
    {
        for (int i = 0; i < 3; ++i)
            if (oversamplers[i] != nullptr)
                oversamplers[i]->reset();

        for (int ch = 0; ch < 2; ++ch)
        {
            sagEnv[ch] = 0.0f;
            preHPF[ch].reset();
            interHPF1[ch].reset();
            interHPF2[ch].reset();
            preEmphasis[ch].reset();
            lowShelf[ch].reset();
            midPeak[ch].reset();
            highShelf[ch].reset();
            presenceFilter[ch].reset();
            depthFilter[ch].reset();
            transformerRes[ch].reset();
            dcBlocker[ch].reset();
            cabLPF[ch].reset();
        }
    }

    void process(juce::AudioBuffer<float>& buffer, const Params& p)
    {
        if (p.bypass)
            return;

        const int chCount = juce::jmin(2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();
        if (chCount == 0 || numSamples == 0)
            return;

        const int order = juce::jlimit(1, 3, p.oversampleOrder);
        const int idx = order - 1;
        if (oversamplers[idx] == nullptr)
            rebuildOversampler(order);

        const double activeOsRate = baseSampleRate * (double)(1 << order);

        for (int ch = 0; ch < chCount; ++ch)
        {
            gainSmoothed[ch].setTargetValue(p.gain / 10.0f);
            masterSmoothed[ch].setTargetValue(p.master / 10.0f);
        }

        bassSmoothed.setTargetValue(p.bass);
        midSmoothed.setTargetValue(p.mid);
        trebleSmoothed.setTargetValue(p.treble);
        presenceSmoothed.setTargetValue(p.presence);
        depthSmoothed.setTargetValue(p.depth);
        extra1Smoothed.setTargetValue(p.extra1);
        extra2Smoothed.setTargetValue(p.extra2);

        const float smBass     = bassSmoothed.skip(numSamples);
        const float smMid      = midSmoothed.skip(numSamples);
        const float smTreble   = trebleSmoothed.skip(numSamples);
        const float smPresence = presenceSmoothed.skip(numSamples);
        const float smDepth    = depthSmoothed.skip(numSamples);
        const float smExtra1   = extra1Smoothed.skip(numSamples);
        const float smExtra2   = extra2Smoothed.skip(numSamples);

        const bool eqChanged = (p.model != lastModel)
            || (p.switch1 != lastSw1)
            || (p.switch2 != lastSw2)
            || (std::abs(activeOsRate - lastOsRate) > 0.5)
            || (std::abs(smBass - lastBass) > 0.01f)
            || (std::abs(smMid - lastMid) > 0.01f)
            || (std::abs(smTreble - lastTreble) > 0.01f)
            || (std::abs(smPresence - lastPresence) > 0.01f)
            || (std::abs(smDepth - lastDepth) > 0.01f)
            || (std::abs(smExtra1 - lastExtra1) > 0.01f)
            || (std::abs(smExtra2 - lastExtra2) > 0.01f);

        if (eqChanged)
        {
            updateVoicingAndEQ(p.model, p.switch1, p.switch2,
                               smBass, smMid, smTreble, smPresence, smDepth,
                               smExtra1, smExtra2, activeOsRate);
            lastModel = p.model;
            lastSw1 = p.switch1;
            lastSw2 = p.switch2;
            lastOsRate = activeOsRate;
            lastBass = smBass;
            lastMid = smMid;
            lastTreble = smTreble;
            lastPresence = smPresence;
            lastDepth = smDepth;
            lastExtra1 = smExtra1;
            lastExtra2 = smExtra2;
        }

        juce::dsp::AudioBlock<float> inputBlock(buffer);
        auto osBlock = oversamplers[idx]->processSamplesUp(inputBlock);
        const size_t osSamples = osBlock.getNumSamples();

        const Voicing v = getVoicingForModel(p.model, p.switch1, p.switch2, smExtra1, smExtra2);

        const float sagAttackCoeff  = 1.0f - std::exp(-1.0f / (float)(activeOsRate * 0.008));
        const float sagReleaseCoeff = 1.0f - std::exp(-1.0f / (float)(activeOsRate * 0.085));
        const size_t stepMask = (size_t)((1 << order) - 1);

        for (int ch = 0; ch < chCount; ++ch)
        {
            float* data = osBlock.getChannelPointer((size_t)ch);
            float env = sagEnv[ch];
            float gNorm = currentGainNorm[ch];
            float mNorm = currentMasterNorm[ch];

            for (size_t i = 0; i < osSamples; ++i)
            {
                if ((i & stepMask) == 0)
                {
                    gNorm = gainSmoothed[ch].getNextValue();
                    mNorm = masterSmoothed[ch].getNextValue();
                }

                float x = data[i];

                x = preHPF[ch].processSample(x);
                x = preEmphasis[ch].processSample(x);

                const float g1 = v.stage1Drive * (0.35f + 1.65f * std::pow(gNorm, 1.35f));
                x = asymmetricTubeStage(x * g1, v.asym1);
                x = interHPF1[ch].processSample(x);

                const float g2 = v.stage2Drive * (0.30f + 1.85f * gNorm);
                x = asymmetricTubeStage(x * g2, v.asym2);

                if (v.numStages >= 3)
                {
                    x = interHPF2[ch].processSample(x);
                    const float g3 = v.stage3Drive * (0.25f + 1.75f * gNorm);
                    x = asymmetricTubeStage(x * g3, v.asym3);
                }

                x = lowShelf[ch].processSample(x);
                x = midPeak[ch].processSample(x);
                x = highShelf[ch].processSample(x);

                const float absX = std::abs(x);
                const float coeff = (absX > env) ? sagAttackCoeff : sagReleaseCoeff;
                env += coeff * (absX - env);

                const float dynBoost = juce::jlimit(0.0f, 0.35f, env * 0.45f) * (0.35f + 0.65f * mNorm);
                const float effectiveComp = juce::jlimit(0.05f, 0.75f, v.powerComp + dynBoost);
                const float sagAtten = 1.0f / (1.0f + dynBoost * 0.55f);

                const float pwrDrive = v.powerDrive * (0.42f + 1.38f * mNorm);
                x = powerAmpSaturation(x * pwrDrive, effectiveComp) * sagAtten;
                x = transformerRes[ch].processSample(x);
                x = depthFilter[ch].processSample(x);
                x = presenceFilter[ch].processSample(x);

                x = dcBlocker[ch].processSample(x);
                x = cabLPF[ch].processSample(x);

                data[i] = x * v.outputTrim * (0.35f + 0.95f * mNorm);
            }

            sagEnv[ch] = env;
            currentGainNorm[ch] = gNorm;
            currentMasterNorm[ch] = mNorm;
        }

        oversamplers[idx]->processSamplesDown(inputBlock);
    }

private:
    void rebuildOversampler(int order)
    {
        const int idx = juce::jlimit(0, 2, order - 1);
        if (oversamplers[idx] == nullptr)
        {
            oversamplers[idx] = std::make_unique<juce::dsp::Oversampling<float>>(
                (size_t)numChannels, (size_t)order,
                juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
            oversamplers[idx]->initProcessing((size_t)maxBlockSize);
        }
    }

    struct Voicing
    {
        float preHpfHz = 65.0f;
        float preShelfHz = 1200.0f;
        float preShelfDb = 2.0f;

        int numStages = 2;
        float stage1Drive = 2.0f;
        float stage2Drive = 2.0f;
        float stage3Drive = 1.8f;
        float asym1 = 0.12f;
        float asym2 = -0.15f;
        float asym3 = 0.18f;

        float interHpf1Hz = 90.0f;
        float interHpf2Hz = 120.0f;

        float bassHz = 110.0f;
        float midHz = 650.0f;
        float midQ = 0.9f;
        float trebleHz = 2800.0f;
        float midScoopBaseDb = 0.0f;

        float transformerHz = 105.0f;
        float transformerDb = 1.2f;

        float powerDrive = 1.4f;
        float powerComp = 0.25f;
        float cabLpfHz = 11500.0f;
        float outputTrim = 0.55f;
    };

    static Voicing getVoicingForModel(int model, bool sw1, bool sw2, float ex1, float ex2)
    {
        Voicing v;
        const float e1 = (ex1 - 5.0f) / 5.0f;
        const float e2 = (ex2 - 5.0f) / 5.0f;

        switch (model)
        {
            case FenderTwin:
                v.preHpfHz = 42.0f; v.preShelfHz = 3200.0f; v.preShelfDb = (sw1 ? 4.5f : 1.0f) + e1 * 2.0f;
                v.numStages = 2; v.stage1Drive = 1.35f; v.stage2Drive = sw2 ? 1.85f : 1.25f;
                v.asym1 = 0.06f; v.asym2 = -0.06f; v.interHpf1Hz = 50.0f;
                v.bassHz = 95.0f; v.midHz = 520.0f; v.midQ = 0.8f; v.trebleHz = 3400.0f;
                v.midScoopBaseDb = -3.0f; v.transformerHz = 95.0f; v.transformerDb = 0.9f;
                v.powerDrive = 1.15f + e2 * 0.25f; v.powerComp = 0.15f;
                v.cabLpfHz = 12500.0f; v.outputTrim = 0.72f;
                break;
            case VoxAC30:
                v.preHpfHz = 65.0f; v.preShelfHz = 2200.0f; v.preShelfDb = 3.5f + e1 * 2.0f;
                v.numStages = 2; v.stage1Drive = 1.85f; v.stage2Drive = sw2 ? 2.65f : 2.05f;
                v.asym1 = 0.14f; v.asym2 = -0.10f; v.interHpf1Hz = 85.0f;
                v.bassHz = 115.0f; v.midHz = 950.0f; v.midQ = 1.0f; v.trebleHz = 3100.0f;
                v.midScoopBaseDb = 1.5f; v.transformerHz = 115.0f; v.transformerDb = 1.3f;
                v.powerDrive = 1.55f; v.powerComp = 0.35f + e2 * 0.15f;
                v.cabLpfHz = 10500.0f; v.outputTrim = 0.60f;
                break;
            case MesaLoneStar:
                v.preHpfHz = 55.0f; v.preShelfHz = 1800.0f; v.preShelfDb = (sw1 ? 3.5f : 1.5f) + e1 * 1.5f;
                v.numStages = 3; v.stage1Drive = 1.9f; v.stage2Drive = 2.1f; v.stage3Drive = sw2 ? 2.4f : 1.55f;
                v.asym1 = 0.12f; v.asym2 = -0.14f; v.asym3 = 0.10f; v.interHpf1Hz = 75.0f; v.interHpf2Hz = 95.0f;
                v.bassHz = 105.0f; v.midHz = 720.0f; v.midQ = 0.85f; v.trebleHz = 2700.0f;
                v.midScoopBaseDb = 0.5f; v.transformerHz = 100.0f; v.transformerDb = 1.4f;
                v.powerDrive = 1.45f; v.powerComp = 0.30f + e2 * 0.12f;
                v.cabLpfHz = 11000.0f; v.outputTrim = 0.56f;
                break;
            case FriedmanBE100:
                v.preHpfHz = (sw1 ? 115.0f : 78.0f) + e1 * 22.0f; v.preShelfHz = 1500.0f; v.preShelfDb = 3.2f;
                v.numStages = 3; v.stage1Drive = 2.5f; v.stage2Drive = 2.9f; v.stage3Drive = sw2 ? 3.2f : 2.35f;
                v.asym1 = 0.16f; v.asym2 = -0.18f; v.asym3 = 0.14f; v.interHpf1Hz = 105.0f; v.interHpf2Hz = 130.0f;
                v.bassHz = 110.0f; v.midHz = 780.0f; v.midQ = 0.95f; v.trebleHz = 2600.0f;
                v.midScoopBaseDb = 1.2f; v.transformerHz = 108.0f; v.transformerDb = 1.6f;
                v.powerDrive = 1.65f; v.powerComp = 0.32f + e2 * 0.12f;
                v.cabLpfHz = 11500.0f; v.outputTrim = 0.48f;
                break;
            case SoldanoSLO100:
                v.preHpfHz = (sw1 ? 120.0f : 85.0f) + e1 * 20.0f; v.preShelfHz = 1650.0f; v.preShelfDb = 3.8f;
                v.numStages = 3; v.stage1Drive = 2.8f; v.stage2Drive = 3.3f; v.stage3Drive = sw2 ? 3.6f : 2.85f;
                v.asym1 = 0.18f; v.asym2 = -0.22f; v.asym3 = 0.20f; v.interHpf1Hz = 120.0f; v.interHpf2Hz = 150.0f;
                v.bassHz = 100.0f; v.midHz = 820.0f; v.midQ = 0.9f; v.trebleHz = 2900.0f;
                v.midScoopBaseDb = 0.8f; v.transformerHz = 112.0f; v.transformerDb = 1.4f;
                v.powerDrive = 1.60f; v.powerComp = 0.28f + e2 * 0.12f;
                v.cabLpfHz = 12000.0f; v.outputTrim = 0.45f;
                break;
            case DiezelVH4:
                v.preHpfHz = (sw1 ? 135.0f : 95.0f) + e1 * 25.0f; v.preShelfHz = 1400.0f; v.preShelfDb = 3.5f;
                v.numStages = 3; v.stage1Drive = 3.0f; v.stage2Drive = 3.6f; v.stage3Drive = sw2 ? 4.0f : 3.2f;
                v.asym1 = 0.14f; v.asym2 = -0.16f; v.asym3 = 0.15f; v.interHpf1Hz = 135.0f; v.interHpf2Hz = 165.0f;
                v.bassHz = 95.0f; v.midHz = 680.0f; v.midQ = 1.05f; v.trebleHz = 2750.0f;
                v.midScoopBaseDb = -0.5f + e2 * 2.5f; v.transformerHz = 96.0f; v.transformerDb = 1.8f;
                v.powerDrive = 1.70f; v.powerComp = 0.22f;
                v.cabLpfHz = 12200.0f; v.outputTrim = 0.43f;
                break;
            case Peavey5150:
                v.preHpfHz = (sw1 ? 130.0f : 90.0f) + e1 * 22.0f; v.preShelfHz = 1750.0f; v.preShelfDb = 4.2f;
                v.numStages = 3; v.stage1Drive = 3.2f; v.stage2Drive = 3.8f; v.stage3Drive = sw2 ? 4.2f : 3.4f;
                v.asym1 = 0.22f; v.asym2 = -0.24f; v.asym3 = 0.20f; v.interHpf1Hz = 130.0f; v.interHpf2Hz = 170.0f;
                v.bassHz = 105.0f; v.midHz = 740.0f; v.midQ = 1.0f; v.trebleHz = 3000.0f;
                v.midScoopBaseDb = -1.0f; v.transformerHz = 102.0f; v.transformerDb = 1.7f;
                v.powerDrive = 1.75f; v.powerComp = 0.25f + e2 * 0.12f;
                v.cabLpfHz = 11800.0f; v.outputTrim = 0.42f;
                break;
            case PRSArchon:
                v.preHpfHz = (sw1 ? 145.0f : 105.0f) + e1 * 25.0f; v.preShelfHz = 1900.0f; v.preShelfDb = 4.0f;
                v.numStages = 3; v.stage1Drive = 2.9f; v.stage2Drive = 3.5f; v.stage3Drive = sw2 ? 3.9f : 3.1f;
                v.asym1 = 0.15f; v.asym2 = -0.17f; v.asym3 = 0.16f; v.interHpf1Hz = 140.0f; v.interHpf2Hz = 180.0f;
                v.bassHz = 95.0f; v.midHz = 840.0f; v.midQ = 0.95f; v.trebleHz = 3100.0f;
                v.midScoopBaseDb = 0.4f; v.transformerHz = 98.0f; v.transformerDb = 1.5f;
                v.powerDrive = 1.65f; v.powerComp = 0.22f + e2 * 0.12f;
                v.cabLpfHz = 12500.0f; v.outputTrim = 0.44f;
                break;
            case AmpegSVT:
            default:
                v.preHpfHz = 24.0f; v.preShelfHz = 2600.0f; v.preShelfDb = (sw1 ? 5.5f : 0.5f) + e1 * 2.0f;
                v.numStages = 2; v.stage1Drive = 1.65f; v.stage2Drive = 1.95f;
                v.asym1 = 0.10f; v.asym2 = -0.12f; v.interHpf1Hz = 28.0f;
                v.bassHz = 55.0f; v.midHz = 450.0f; v.midQ = 0.9f; v.trebleHz = 2400.0f;
                v.midScoopBaseDb = sw2 ? -4.5f : 0.0f; v.transformerHz = 58.0f; v.transformerDb = 2.0f;
                v.powerDrive = 1.55f; v.powerComp = 0.32f + e2 * 0.15f;
                v.cabLpfHz = 8500.0f; v.outputTrim = 0.65f;
                break;
        }
        return v;
    }

    static inline float asymmetricTubeStage(float x, float asym)
    {
        const float shifted = x + asym;
        return std::tanh(shifted) - std::tanh(asym);
    }

    static inline float powerAmpSaturation(float x, float compAmount)
    {
        const float k = 1.0f + compAmount * 1.5f;
        return std::tanh(x * k) / std::tanh(k);
    }

    void updateVoicingAndEQ(int model, bool sw1, bool sw2,
                            float bassVal, float midVal, float trebleVal,
                            float presenceVal, float depthVal,
                            float ex1Val, float ex2Val, double osRate)
    {
        const Voicing v = getVoicingForModel(model, sw1, sw2, ex1Val, ex2Val);

        auto preHpfCoeffs   = juce::dsp::IIR::Coefficients<float>::makeHighPass(osRate, juce::jlimit(20.0f, 350.0f, v.preHpfHz), 0.707f);
        auto inter1Coeffs   = juce::dsp::IIR::Coefficients<float>::makeHighPass(osRate, juce::jlimit(20.0f, 400.0f, v.interHpf1Hz), 0.707f);
        auto inter2Coeffs   = juce::dsp::IIR::Coefficients<float>::makeHighPass(osRate, juce::jlimit(25.0f, 450.0f, v.interHpf2Hz), 0.707f);
        auto preEmphCoeffs  = juce::dsp::IIR::Coefficients<float>::makeHighShelf(osRate, v.preShelfHz, 0.707f,
                                juce::Decibels::decibelsToGain(v.preShelfDb));

        float bassDb   = (bassVal - 5.0f) * 2.4f + ((model == AmpegSVT && sw2) ? 4.5f : 0.0f);
        float midDb    = (midVal - 5.0f) * 2.2f + v.midScoopBaseDb;
        float trebleDb = (trebleVal - 5.0f) * 2.4f;
        float presDb   = (model == VoxAC30)
                         ? -(presenceVal - 5.0f) * 2.0f
                         : (presenceVal - 5.0f) * 2.2f;
        float depthDb  = (depthVal - 5.0f) * 2.2f;

        auto bassCoeffs  = juce::dsp::IIR::Coefficients<float>::makeLowShelf(osRate, v.bassHz, 0.75f,
                                juce::Decibels::decibelsToGain(bassDb));
        auto midCoeffs   = juce::dsp::IIR::Coefficients<float>::makePeakFilter(osRate, v.midHz, v.midQ,
                                juce::Decibels::decibelsToGain(midDb));
        auto trebCoeffs  = juce::dsp::IIR::Coefficients<float>::makeHighShelf(osRate, v.trebleHz, 0.75f,
                                juce::Decibels::decibelsToGain(trebleDb));
        auto transCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(osRate, v.transformerHz, 1.35f,
                                juce::Decibels::decibelsToGain(v.transformerDb));
        auto presCoeffs  = juce::dsp::IIR::Coefficients<float>::makeHighShelf(osRate, 4200.0f, 0.707f,
                                juce::Decibels::decibelsToGain(presDb));
        auto depthCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(osRate, (model == AmpegSVT) ? 65.0f : 95.0f, 0.75f,
                                juce::Decibels::decibelsToGain(depthDb));
        auto dcCoeffs    = juce::dsp::IIR::Coefficients<float>::makeHighPass(osRate, 15.0f, 0.707f);
        auto lpfCoeffs   = juce::dsp::IIR::Coefficients<float>::makeLowPass(osRate, juce::jlimit(6000.0f, 16000.0f, v.cabLpfHz), 0.707f);

        for (int ch = 0; ch < 2; ++ch)
        {
            *preHPF[ch].coefficients         = *preHpfCoeffs;
            *interHPF1[ch].coefficients      = *inter1Coeffs;
            *interHPF2[ch].coefficients      = *inter2Coeffs;
            *preEmphasis[ch].coefficients    = *preEmphCoeffs;
            *lowShelf[ch].coefficients       = *bassCoeffs;
            *midPeak[ch].coefficients        = *midCoeffs;
            *highShelf[ch].coefficients      = *trebCoeffs;
            *transformerRes[ch].coefficients = *transCoeffs;
            *presenceFilter[ch].coefficients = *presCoeffs;
            *depthFilter[ch].coefficients    = *depthCoeffs;
            *dcBlocker[ch].coefficients      = *dcCoeffs;
            *cabLPF[ch].coefficients         = *lpfCoeffs;
        }
    }

    double baseSampleRate = 44100.0;
    int numChannels = 2;
    int maxBlockSize = 512;
    int lastModel = -1;
    bool lastSw1 = false;
    bool lastSw2 = false;
    double lastOsRate = 0.0;
    float lastBass = -999.0f, lastMid = -999.0f, lastTreble = -999.0f;
    float lastPresence = -999.0f, lastDepth = -999.0f;
    float lastExtra1 = -999.0f, lastExtra2 = -999.0f;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversamplers[3];

    juce::dsp::IIR::Filter<float> preHPF[2], interHPF1[2], interHPF2[2], preEmphasis[2];
    juce::dsp::IIR::Filter<float> lowShelf[2], midPeak[2], highShelf[2];
    juce::dsp::IIR::Filter<float> transformerRes[2], presenceFilter[2], depthFilter[2];
    juce::dsp::IIR::Filter<float> dcBlocker[2], cabLPF[2];

    juce::SmoothedValue<float> gainSmoothed[2], masterSmoothed[2];
    juce::SmoothedValue<float> bassSmoothed, midSmoothed, trebleSmoothed;
    juce::SmoothedValue<float> presenceSmoothed, depthSmoothed;
    juce::SmoothedValue<float> extra1Smoothed, extra2Smoothed;
    float currentGainNorm[2] { 0.5f, 0.5f };
    float currentMasterNorm[2] { 0.5f, 0.5f };
    float sagEnv[2] { 0.0f, 0.0f };
};
