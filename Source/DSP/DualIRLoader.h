#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <vector>
#include <unordered_map>
#include <cmath>

class DualIRLoader
{
public:
    struct IRSlotInfo
    {
        bool loaded = false;
        double fileSampleRate = 44100.0;
        double lengthMs = 0.0;
        int numChannels = 0;
        float perceivedGainDb = 0.0f; // Para compensacion automatica de nivel A/B
        std::vector<float> freqCurve; // 48 puntos normalizados 0..1
    };

    struct SlotParams
    {
        bool enabled = false;
        bool solo = false;
        float gainDb = 0.0f;
        float pan = 0.0f;
        float hpfHz = 20.0f;
        float lpfHz = 20000.0f;
        float alignMs = 0.0f;
        bool invertPhase = false;
    };

    void prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        blockSize = juce::jmax(32, (int)spec.maximumBlockSize);
        numChans = juce::jmax(1, (int)spec.numChannels);
        prepared = true;

        juce::dsp::ProcessSpec convSpec;
        convSpec.sampleRate = sampleRate;
        convSpec.maximumBlockSize = (juce::uint32)juce::jmax(512, blockSize * 4);
        convSpec.numChannels = (juce::uint32)juce::jmax(2, numChans);

        convA.prepare(convSpec);
        convB.prepare(convSpec);

        hpfA.prepare(convSpec);
        lpfA.prepare(convSpec);
        hpfB.prepare(convSpec);
        lpfB.prepare(convSpec);

        hpfA.setType(juce::dsp::StateVariableTPTFilterType::highpass);
        lpfA.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
        hpfB.setType(juce::dsp::StateVariableTPTFilterType::highpass);
        lpfB.setType(juce::dsp::StateVariableTPTFilterType::lowpass);

        delayA.prepare(convSpec);
        delayB.prepare(convSpec);
        delayA.setMaximumDelayInSamples((int)(sampleRate * 0.05) + 64);
        delayB.setMaximumDelayInSamples((int)(sampleRate * 0.05) + 64);

        const int safeBlockSize = juce::jmax(512, blockSize * 4);
        bufA.setSize(juce::jmax(2, numChans), safeBlockSize);
        bufB.setSize(juce::jmax(2, numChans), safeBlockSize);
    }

    void reset()
    {
        convA.reset();
        convB.reset();
        hpfA.reset();
        lpfA.reset();
        hpfB.reset();
        lpfB.reset();
        delayA.reset();
        delayB.reset();
    }

    juce::dsp::ProcessSpec makeConvSpec() const
    {
        juce::dsp::ProcessSpec s;
        s.sampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
        s.maximumBlockSize = (juce::uint32)juce::jmax(1024, blockSize * 8);
        s.numChannels = (juce::uint32)juce::jmax(2, numChans);
        return s;
    }

    void ensureConvPrepared(juce::dsp::Convolution& conv)
    {
        auto s = makeConvSpec();
        conv.prepare(s);
        conv.reset();
    }

    void loadIR_A(const juce::File& file)
    {
        if (file.existsAsFile())
        {
            currentFileA = file;
            ensureConvPrepared(convA);
            convA.loadImpulseResponse(file,
                juce::dsp::Convolution::Stereo::yes,
                juce::dsp::Convolution::Trim::yes,
                0,
                juce::dsp::Convolution::Normalise::yes);
            loadedA = true;
            loadCachedOrAnalyze(file, infoA);
        }
        else
        {
            currentFileA = juce::File();
            loadedA = false;
            infoA = IRSlotInfo{};
        }
    }

    void loadIR_B(const juce::File& file)
    {
        if (file.existsAsFile())
        {
            currentFileB = file;
            ensureConvPrepared(convB);
            convB.loadImpulseResponse(file,
                juce::dsp::Convolution::Stereo::yes,
                juce::dsp::Convolution::Trim::yes,
                0,
                juce::dsp::Convolution::Normalise::yes);
            loadedB = true;
            loadCachedOrAnalyze(file, infoB);
        }
        else
        {
            currentFileB = juce::File();
            loadedB = false;
            infoB = IRSlotInfo{};
        }
    }

    void process(juce::AudioBuffer<float>& buffer, const SlotParams& pA, const SlotParams& pB, bool bypassAll = false)
    {
        if (bypassAll)
            return;

        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        const bool anySolo = (pA.solo && loadedA) || (pB.solo && loadedB);
        const bool runA = loadedA && (anySolo ? pA.solo : pA.enabled);
        const bool runB = loadedB && (anySolo ? pB.solo : pB.enabled);

        if (!runA && !runB)
            return;

        const float dualBlendGain = (runA && runB) ? 0.70710678f : 1.0f;

        if (bufA.getNumSamples() < numSamples || bufA.getNumChannels() < numChannels)
        {
            bufA.setSize(numChannels, numSamples, false, false, true);
            bufB.setSize(numChannels, numSamples, false, false, true);
        }

        for (int ch = 0; ch < numChannels; ++ch)
        {
            bufA.copyFrom(ch, 0, buffer, ch, 0, numSamples);
            bufB.copyFrom(ch, 0, buffer, ch, 0, numSamples);
        }
        buffer.clear();

        if (runA)
        {
            hpfA.setCutoffFrequency(juce::jlimit(20.0f, 300.0f, pA.hpfHz));
            lpfA.setCutoffFrequency(juce::jlimit(3000.0f, 20000.0f, pA.lpfHz));
            delayA.setDelay(juce::jlimit(0.0f, (float)(sampleRate * 0.045), (float)(pA.alignMs * 0.001 * sampleRate)));

            juce::dsp::AudioBlock<float> fullBlockA(bufA);
            auto blockA = fullBlockA.getSubBlock(0, (size_t)numSamples);
            juce::dsp::ProcessContextReplacing<float> ctxA(blockA);
            convA.process(ctxA);
            hpfA.process(ctxA);
            lpfA.process(ctxA);
            delayA.process(ctxA);

            applySlotMix(bufA, buffer, pA.gainDb, pA.pan, pA.invertPhase, numChannels, numSamples, dualBlendGain);
        }

        if (runB)
        {
            hpfB.setCutoffFrequency(juce::jlimit(20.0f, 300.0f, pB.hpfHz));
            lpfB.setCutoffFrequency(juce::jlimit(3000.0f, 20000.0f, pB.lpfHz));
            delayB.setDelay(juce::jlimit(0.0f, (float)(sampleRate * 0.045), (float)(pB.alignMs * 0.001 * sampleRate)));

            juce::dsp::AudioBlock<float> fullBlockB(bufB);
            auto blockB = fullBlockB.getSubBlock(0, (size_t)numSamples);
            juce::dsp::ProcessContextReplacing<float> ctxB(blockB);
            convB.process(ctxB);
            hpfB.process(ctxB);
            lpfB.process(ctxB);
            delayB.process(ctxB);

            applySlotMix(bufB, buffer, pB.gainDb, pB.pan, pB.invertPhase, numChannels, numSamples, dualBlendGain);
        }
    }

    juce::File getCurrentFileA() const { return currentFileA; }
    juce::File getCurrentFileB() const { return currentFileB; }
    bool isLoadedA() const { return loadedA; }
    bool isLoadedB() const { return loadedB; }
    IRSlotInfo getSlotInfoA() const { return infoA; }
    IRSlotInfo getSlotInfoB() const { return infoB; }

private:
    void loadCachedOrAnalyze(const juce::File& file, IRSlotInfo& outInfo)
    {
        const juce::String key = file.getFullPathName()
            + "|" + juce::String(file.getSize())
            + "|" + juce::String(file.getLastModificationTime().toMilliseconds());
        std::string stdKey = key.toStdString();
        auto it = analysisCache.find(stdKey);
        if (it != analysisCache.end())
        {
            outInfo = it->second;
            return;
        }
        analyzeIRFile(file, outInfo);
        if (outInfo.loaded)
            analysisCache[stdKey] = outInfo;
    }

    static void analyzeIRFile(const juce::File& file, IRSlotInfo& outInfo)
    {
        outInfo = IRSlotInfo{};
        juce::AudioFormatManager mgr;
        mgr.registerBasicFormats();

        std::unique_ptr<juce::AudioFormatReader> reader(mgr.createReaderFor(file));
        if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
            return;

        outInfo.loaded = true;
        outInfo.fileSampleRate = reader->sampleRate;
        outInfo.numChannels = (int)reader->numChannels;
        outInfo.lengthMs = ((double)reader->lengthInSamples / reader->sampleRate) * 1000.0;

        const int maxN = (int)juce::jmin<juce::int64>(reader->lengthInSamples, 2048);
        juce::AudioBuffer<float> temp(1, maxN);
        reader->read(&temp, 0, maxN, 0, true, false);

        const float* data = temp.getReadPointer(0);

        // Energia RMS normalizada al pico para compensacion aparente A/B
        float peak = 1e-6f;
        double sumSq = 0.0;
        for (int n = 0; n < maxN; ++n)
        {
            const float a = std::abs(data[n]);
            if (a > peak) peak = a;
            sumSq += (double)data[n] * (double)data[n];
        }
        const float rmsNorm = (float)std::sqrt(sumSq / (double)maxN) / peak;
        outInfo.perceivedGainDb = juce::Decibels::gainToDecibels(juce::jmax(1e-4f, rmsNorm), -36.0f);

        constexpr int numBins = 48;
        outInfo.freqCurve.resize(numBins, 0.0f);

        float maxMag = 1e-6f;
        for (int b = 0; b < numBins; ++b)
        {
            const float norm = (float)b / (float)(numBins - 1);
            const float freq = 45.0f * std::pow(15000.0f / 45.0f, norm);
            const float omega = 2.0f * juce::MathConstants<float>::pi * freq / (float)reader->sampleRate;

            float re = 0.0f, im = 0.0f;
            for (int n = 0; n < maxN; ++n)
            {
                const float win = 0.5f * (1.0f - std::cos(2.0f * juce::MathConstants<float>::pi * n / (float)maxN));
                const float s = data[n] * win;
                re += s * std::cos(omega * n);
                im -= s * std::sin(omega * n);
            }

            const float mag = std::sqrt(re * re + im * im);
            outInfo.freqCurve[b] = mag;
            if (mag > maxMag)
                maxMag = mag;
        }

        for (int b = 0; b < numBins; ++b)
        {
            const float db = juce::Decibels::gainToDecibels(outInfo.freqCurve[b] / maxMag, -34.0f);
            outInfo.freqCurve[b] = juce::jlimit(0.0f, 1.0f, (db + 34.0f) / 34.0f);
        }
    }

    void applySlotMix(const juce::AudioBuffer<float>& src, juce::AudioBuffer<float>& dst,
                      float gainDb, float pan, bool invertPhase,
                      int numChannels, int numSamples, float extraGain = 1.0f)
    {
        const float linGain = juce::Decibels::decibelsToGain(gainDb) * extraGain * (invertPhase ? -1.0f : 1.0f);
        const float leftGain  = linGain * std::cos((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f);
        const float rightGain = linGain * std::sin((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f);

        if (numChannels == 1)
        {
            dst.addFrom(0, 0, src, 0, 0, numSamples, linGain);
        }
        else if (numChannels >= 2)
        {
            dst.addFrom(0, 0, src, 0, 0, numSamples, leftGain);
            dst.addFrom(1, 0, src, 1, 0, numSamples, rightGain);
        }
    }

    double sampleRate = 44100.0;
    int blockSize = 512;
    int numChans = 2;
    bool prepared = false;
    juce::dsp::Convolution convA;
    juce::dsp::Convolution convB;
    juce::dsp::StateVariableTPTFilter<float> hpfA, lpfA, hpfB, lpfB;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> delayA { 4096 }, delayB { 4096 };
    juce::AudioBuffer<float> bufA, bufB;
    juce::File currentFileA, currentFileB;
    bool loadedA = false;
    bool loadedB = false;
    IRSlotInfo infoA, infoB;
    std::unordered_map<std::string, IRSlotInfo> analysisCache;
};
