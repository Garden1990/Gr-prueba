#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>

class PostEffectsEngine
{
public:
    struct Params
    {
        // 1. Delay (Space Echo / Digital / Analog BBD)
        bool delayOn = false;
        int delayMode = 0;         // 0=Tape Echo, 1=Digital, 2=Analog BBD
        bool delaySync = false;
        float delayTimeMs = 380.0f;
        int delaySyncDiv = 4;      // 0=1/16, 1=1/8D, 2=1/8, 3=1/4D, 4=1/4, 5=1/2
        float delayFeedback = 34.0f;
        float delayTone = 60.0f;
        float delayMod = 22.0f;
        float delayMix = 28.0f;
        bool delayPingPong = true;
        float delayDucking = 25.0f;
        double hostBpm = 120.0;

        // 2. Reverb (Lexicon 224 Style 8-Line Hadamard FDN: Plate / Hall / Room / Ambient)
        bool reverbOn = false;
        int reverbType = 0;        // 0=Plate, 1=Hall, 2=Room, 3=Ambient
        float reverbDecay = 46.0f;
        float reverbPreDelayMs = 18.0f;
        float reverbDamping = 58.0f;
        float reverbMod = 25.0f;
        float reverbMix = 26.0f;
        float reverbShimmer = 0.0f;

        // 3. Chorus (Boss CE-2 / Dimension D / Tri-Chorus)
        bool chorusOn = false;
        int chorusMode = 0;        // 0=CE-2 Classic, 1=Dimension I, 2=Dimension II, 3=Tri-Chorus
        float chorusRate = 1.15f;
        float chorusDepth = 42.0f;
        float chorusTone = 65.0f;
        float chorusMix = 40.0f;
        float chorusWidth = 75.0f;

        // 4. Global Doubler & Output Safety Limiter
        bool doublerOn = false;
        float doublerSpreadMs = 6.0f;
        bool limiterOn = true;
    };

    void prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;

        const int maxDelaySamples = (int)(sampleRate * 2.2) + 64;
        delayLineL.prepare(spec);
        delayLineR.prepare(spec);
        delayLineL.setMaximumDelayInSamples(maxDelaySamples);
        delayLineR.setMaximumDelayInSamples(maxDelaySamples);

        delayLpL.prepare(spec);
        delayLpR.prepare(spec);
        delayLpL.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
        delayLpR.setType(juce::dsp::StateVariableTPTFilterType::lowpass);

        delayHpL.prepare(spec);
        delayHpR.prepare(spec);
        delayHpL.setType(juce::dsp::StateVariableTPTFilterType::highpass);
        delayHpR.setType(juce::dsp::StateVariableTPTFilterType::highpass);

        const int maxPreDelay = (int)(sampleRate * 0.16) + 32;
        revPreDelayL.assign((size_t)maxPreDelay, 0.0f);
        revPreDelayR.assign((size_t)maxPreDelay, 0.0f);

        const double srScale = sampleRate / 44100.0;
        const int baseLengths[8] = { 1187, 1361, 1559, 1777, 1993, 2237, 2473, 2749 };
        for (int i = 0; i < 8; ++i)
        {
            int len = juce::jmax(64, (int)std::round(baseLengths[i] * srScale) + 32);
            fdnBuffers[i].assign((size_t)len, 0.0f);
            fdnBaseDelay[i] = (float)(baseLengths[i] * srScale);
            fdnWriteIdx[i] = 0;
            fdnLpState[i] = 0.0f;
            shimmerPhase[i] = 0.0f;
        }

        const int maxChorusSamples = (int)(sampleRate * 0.045) + 32;
        chorusLineL.prepare(spec);
        chorusLineR.prepare(spec);
        chorusLineC.prepare(spec);
        chorusLineL.setMaximumDelayInSamples(maxChorusSamples);
        chorusLineR.setMaximumDelayInSamples(maxChorusSamples);
        chorusLineC.setMaximumDelayInSamples(maxChorusSamples);

        chorusLpL.prepare(spec);
        chorusLpR.prepare(spec);
        chorusLpL.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
        chorusLpR.setType(juce::dsp::StateVariableTPTFilterType::lowpass);

        doublerDelay.prepare(spec);
        doublerDelay.setMaximumDelayInSamples((int)(sampleRate * 0.05) + 64);
        doublerToneFilter.prepare(spec);
        doublerToneFilter.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
        doublerToneFilter.setCutoffFrequency(9500.0f);

        reset();
    }

    void reset()
    {
        delayLineL.reset();
        delayLineR.reset();
        delayLpL.reset();
        delayLpR.reset();
        delayHpL.reset();
        delayHpR.reset();
        delayFbkStateL = 0.0f;
        delayFbkStateR = 0.0f;
        smoothedDelaySamples = (float)(0.38 * sampleRate);
        delayWowPhase = 0.0f;
        delayFlutterPhase = 0.0f;
        duckEnv = 0.0f;

        std::fill(revPreDelayL.begin(), revPreDelayL.end(), 0.0f);
        std::fill(revPreDelayR.begin(), revPreDelayR.end(), 0.0f);
        revPreWriteIdx = 0;
        for (int i = 0; i < 8; ++i)
        {
            std::fill(fdnBuffers[i].begin(), fdnBuffers[i].end(), 0.0f);
            fdnWriteIdx[i] = 0;
            fdnLpState[i] = 0.0f;
            shimmerPhase[i] = 0.0f;
        }
        revLfoPhase = 0.0f;

        chorusLineL.reset();
        chorusLineR.reset();
        chorusLineC.reset();
        chorusLpL.reset();
        chorusLpR.reset();
        chorusLfoPhase = 0.0f;

        doublerDelay.reset();
        doublerToneFilter.reset();
        doublerLfoPhase = 0.0f;

        limiterGain = 1.0f;
    }

    void process(juce::AudioBuffer<float>& buffer, const Params& p)
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();
        if (numSamples == 0 || numChannels == 0)
            return;

        if (p.delayOn)
            processDelay(buffer, p);

        if (p.reverbOn)
            processReverb(buffer, p);

        if (p.chorusOn)
            processChorus(buffer, p);

        if (p.doublerOn && numChannels >= 2)
            processDoubler(buffer, p);

        if (p.limiterOn)
            applyOutputLimiter(buffer);
    }

    // Limitador transparente de seguridad (-0.3 dBFS) para evitar picos digitales en DAW / Directo
    void applyOutputLimiter(juce::AudioBuffer<float>& buffer)
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = juce::jmin(2, buffer.getNumChannels());
        const float ceiling = 0.966f; // -0.3 dBFS
        const float attCoeff = 1.0f - std::exp(-1.0f / (float)(sampleRate * 0.0005));
        const float relCoeff = 1.0f - std::exp(-1.0f / (float)(sampleRate * 0.065));

        for (int i = 0; i < numSamples; ++i)
        {
            float peak = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
                peak = juce::jmax(peak, std::abs(buffer.getSample(ch, i)));

            const float desiredGain = (peak > ceiling) ? (ceiling / peak) : 1.0f;
            const float coeff = (desiredGain < limiterGain) ? attCoeff : relCoeff;
            limiterGain += coeff * (desiredGain - limiterGain);

            for (int ch = 0; ch < numChannels; ++ch)
            {
                float y = buffer.getSample(ch, i) * limiterGain;
                if (std::abs(y) > ceiling)
                    y = ceiling * std::tanh(y / ceiling);
                buffer.setSample(ch, i, y);
            }
        }
    }

private:
    float getTargetDelayMs(const Params& p) const
    {
        if (!p.delaySync)
            return juce::jlimit(20.0f, 1500.0f, p.delayTimeMs);

        const double bpm = juce::jlimit(40.0, 260.0, p.hostBpm > 0.0 ? p.hostBpm : 120.0);
        const double quarterMs = 60000.0 / bpm;
        static constexpr double mults[6] = { 0.25, 0.75, 0.5, 1.5, 1.0, 2.0 };
        const int idx = juce::jlimit(0, 5, p.delaySyncDiv);
        return (float)juce::jlimit(20.0, 2000.0, quarterMs * mults[idx]);
    }

    void processDelay(juce::AudioBuffer<float>& buffer, const Params& p)
    {
        const int numSamples = buffer.getNumSamples();
        const bool stereo = buffer.getNumChannels() >= 2;
        float* left  = buffer.getWritePointer(0);
        float* right = stereo ? buffer.getWritePointer(1) : nullptr;

        const float targetSamples = (float)(getTargetDelayMs(p) * 0.001 * sampleRate);
        const float feedback = juce::jlimit(0.0f, 0.92f, (p.delayFeedback / 100.0f) * 0.90f);
        const float mix = juce::jlimit(0.0f, 1.0f, p.delayMix / 100.0f);
        const float toneNorm = juce::jlimit(0.0f, 1.0f, p.delayTone / 100.0f);
        const float modNorm = juce::jlimit(0.0f, 1.0f, p.delayMod / 100.0f);
        const float duckAmt = juce::jlimit(0.0f, 1.0f, p.delayDucking / 100.0f);

        float lpFreq = 12000.0f;
        float hpFreq = 60.0f;
        float driveAmt = 1.0f;

        if (p.delayMode == 0)
        {
            lpFreq = 1600.0f + toneNorm * 5800.0f;
            hpFreq = 110.0f;
            driveAmt = 1.35f;
        }
        else if (p.delayMode == 1)
        {
            lpFreq = 3500.0f + toneNorm * 14500.0f;
            hpFreq = 45.0f;
            driveAmt = 1.0f;
        }
        else
        {
            lpFreq = 1100.0f + toneNorm * 3600.0f;
            hpFreq = 130.0f;
            driveAmt = 1.55f;
        }

        delayLpL.setCutoffFrequency(lpFreq);
        delayLpR.setCutoffFrequency(lpFreq);
        delayHpL.setCutoffFrequency(hpFreq);
        delayHpR.setCutoffFrequency(hpFreq);

        const float wowDepthSamples     = (float)((p.delayMode == 1 ? 0.00015 : 0.0014) * modNorm * sampleRate);
        const float flutterDepthSamples = (float)((p.delayMode == 0 ? 0.00045 : 0.0001) * modNorm * sampleRate);
        const float wowInc     = (float)(2.0 * juce::MathConstants<double>::pi * 0.68 / sampleRate);
        const float flutterInc = (float)(2.0 * juce::MathConstants<double>::pi * 5.4 / sampleRate);

        const float duckAtt = std::exp(-1.0f / (float)(sampleRate * 0.012));
        const float duckRel = std::exp(-1.0f / (float)(sampleRate * 0.220));
        const float maxAllowed = (float)(sampleRate * 2.1);

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = left[i];
            const float inR = stereo ? right[i] : inL;

            const float peakIn = juce::jmax(std::abs(inL), std::abs(inR));
            if (peakIn > duckEnv)
                duckEnv = duckAtt * duckEnv + (1.0f - duckAtt) * peakIn;
            else
                duckEnv = duckRel * duckEnv + (1.0f - duckRel) * peakIn;

            const float duckFactor = juce::jlimit(0.15f, 1.0f, 1.0f - duckAmt * juce::jmin(1.0f, duckEnv * 3.5f));

            smoothedDelaySamples += 0.0018f * (targetSamples - smoothedDelaySamples);

            const float wow = std::sin(delayWowPhase) * wowDepthSamples;
            const float flt = std::sin(delayFlutterPhase) * flutterDepthSamples;
            delayWowPhase += wowInc;
            delayFlutterPhase += flutterInc;
            if (delayWowPhase > juce::MathConstants<float>::twoPi) delayWowPhase -= juce::MathConstants<float>::twoPi;
            if (delayFlutterPhase > juce::MathConstants<float>::twoPi) delayFlutterPhase -= juce::MathConstants<float>::twoPi;

            const float dL = juce::jlimit(2.0f, maxAllowed, smoothedDelaySamples + wow + flt);
            const float dR = juce::jlimit(2.0f, maxAllowed, smoothedDelaySamples - wow + flt * 0.8f);

            const float readL = delayLineL.popSample(0, dL, true);
            const float readR = delayLineR.popSample(0, dR, true);

            float fbkL = delayHpL.processSample(0, delayLpL.processSample(0, readL));
            float fbkR = delayHpR.processSample(0, delayLpR.processSample(0, readR));

            if (driveAmt > 1.01f)
            {
                fbkL = std::tanh(fbkL * driveAmt) / std::tanh(driveAmt);
                fbkR = std::tanh(fbkR * driveAmt) / std::tanh(driveAmt);
            }

            if (p.delayPingPong && stereo)
            {
                const float monoIn = 0.5f * (inL + inR);
                delayLineL.pushSample(0, monoIn + fbkR * feedback);
                delayLineR.pushSample(0, fbkL * feedback);
            }
            else
            {
                delayLineL.pushSample(0, inL + fbkL * feedback);
                delayLineR.pushSample(0, inR + fbkR * feedback);
            }

            const float effectiveMix = mix * duckFactor;
            left[i] = inL + readL * effectiveMix;
            if (stereo)
                right[i] = inR + readR * effectiveMix;
        }
    }

    void processReverb(juce::AudioBuffer<float>& buffer, const Params& p)
    {
        const int numSamples = buffer.getNumSamples();
        const bool stereo = buffer.getNumChannels() >= 2;
        float* left  = buffer.getWritePointer(0);
        float* right = stereo ? buffer.getWritePointer(1) : nullptr;

        const float decayNorm = juce::jlimit(0.0f, 1.0f, p.reverbDecay / 100.0f);
        const float dampNorm  = juce::jlimit(0.0f, 1.0f, p.reverbDamping / 100.0f);
        const float modNorm   = juce::jlimit(0.0f, 1.0f, p.reverbMod / 100.0f);
        const float mix       = juce::jlimit(0.0f, 1.0f, p.reverbMix / 100.0f);
        const float shimmerAmt = juce::jlimit(0.0f, 1.0f, p.reverbShimmer / 100.0f) * 0.45f;

        float sizeScale = 1.0f;
        float baseFbk = 0.72f + decayNorm * 0.24f;
        if (p.reverbType == 0)      { sizeScale = 0.88f; baseFbk = 0.70f + decayNorm * 0.25f; }
        else if (p.reverbType == 1) { sizeScale = 1.25f; baseFbk = 0.74f + decayNorm * 0.23f; }
        else if (p.reverbType == 2) { sizeScale = 0.58f; baseFbk = 0.55f + decayNorm * 0.28f; }
        else                        { sizeScale = 1.48f; baseFbk = 0.80f + decayNorm * 0.175f; }

        baseFbk = juce::jlimit(0.35f, 0.975f, baseFbk);
        const float dampCoeff = 0.14f + dampNorm * 0.74f;

        const int preBufSize = (int)revPreDelayL.size();
        const int preDelaySamples = juce::jlimit(1, preBufSize - 2,
            (int)(juce::jlimit(0.0f, 120.0f, p.reverbPreDelayMs) * 0.001 * sampleRate));

        const float lfoInc = (float)(2.0 * juce::MathConstants<double>::pi * 0.42 / sampleRate);
        const float modDepth = modNorm * (float)(0.00055 * sampleRate);
        const float shimmerWindow = (float)(0.025 * sampleRate);
        const float shimmerRate = (float)(1.0 / shimmerWindow);

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = left[i];
            const float inR = stereo ? right[i] : inL;

            revPreDelayL[(size_t)revPreWriteIdx] = inL;
            revPreDelayR[(size_t)revPreWriteIdx] = inR;
            int preReadIdx = revPreWriteIdx - preDelaySamples;
            if (preReadIdx < 0) preReadIdx += preBufSize;
            const float pdL = revPreDelayL[(size_t)preReadIdx];
            const float pdR = revPreDelayR[(size_t)preReadIdx];
            revPreWriteIdx = (revPreWriteIdx + 1) % preBufSize;

            revLfoPhase += lfoInc;
            if (revLfoPhase > juce::MathConstants<float>::twoPi)
                revLfoPhase -= juce::MathConstants<float>::twoPi;

            float x[8];
            float shSum = 0.0f;
            for (int k = 0; k < 8; ++k)
            {
                const auto& buf = fdnBuffers[k];
                const int bSize = (int)buf.size();
                const float lfoVal = std::sin(revLfoPhase + (float)k * 0.785398f) * modDepth;
                const float dSamples = juce::jlimit(4.0f, (float)(bSize - 4), fdnBaseDelay[k] * sizeScale + lfoVal);

                float readPos = (float)fdnWriteIdx[k] - dSamples;
                while (readPos < 0.0f) readPos += (float)bSize;
                const int idx0 = ((int)readPos) % bSize;
                const int idx1 = (idx0 + 1) % bSize;
                const float frac = readPos - std::floor(readPos);
                const float raw = buf[(size_t)idx0] * (1.0f - frac) + buf[(size_t)idx1] * frac;

                fdnLpState[k] += dampCoeff * (raw - fdnLpState[k]);
                x[k] = fdnLpState[k];

                if (shimmerAmt > 0.001f)
                {
                    shimmerPhase[k] += shimmerRate;
                    if (shimmerPhase[k] >= 1.0f) shimmerPhase[k] -= 1.0f;
                    const float tapDelay = 4.0f + shimmerPhase[k] * shimmerWindow;
                    float sPos = (float)fdnWriteIdx[k] - tapDelay;
                    while (sPos < 0.0f) sPos += (float)bSize;
                    const int s0 = ((int)sPos) % bSize;
                    const int s1 = (s0 + 1) % bSize;
                    const float sFrac = sPos - std::floor(sPos);
                    const float winEnv = std::sin(shimmerPhase[k] * juce::MathConstants<float>::pi);
                    shSum += (buf[(size_t)s0] * (1.0f - sFrac) + buf[(size_t)s1] * sFrac) * winEnv;
                }
            }

            const float a0 = x[0] + x[1], a1 = x[0] - x[1];
            const float a2 = x[2] + x[3], a3 = x[2] - x[3];
            const float a4 = x[4] + x[5], a5 = x[4] - x[5];
            const float a6 = x[6] + x[7], a7 = x[6] - x[7];

            const float b0 = a0 + a2, b1 = a1 + a3, b2 = a0 - a2, b3 = a1 - a3;
            const float b4 = a4 + a6, b5 = a5 + a7, b6 = a4 - a6, b7 = a5 - a7;

            constexpr float invSqrt8 = 0.35355339f;
            float y[8] = {
                (b0 + b4) * invSqrt8, (b1 + b5) * invSqrt8,
                (b2 + b6) * invSqrt8, (b3 + b7) * invSqrt8,
                (b0 - b4) * invSqrt8, (b1 - b5) * invSqrt8,
                (b2 - b6) * invSqrt8, (b3 - b7) * invSqrt8
            };

            const float monoIn = 0.5f * (pdL + pdR);
            const float diffIn = 0.35f * (pdL - pdR);
            const float shFeed = (shSum * 0.25f) * shimmerAmt;

            for (int k = 0; k < 8; ++k)
            {
                const float inj = (k % 2 == 0) ? (monoIn + diffIn) : (monoIn - diffIn);
                fdnBuffers[k][(size_t)fdnWriteIdx[k]] = inj * 0.35f + y[k] * baseFbk + shFeed;
                fdnWriteIdx[k] = (fdnWriteIdx[k] + 1) % (int)fdnBuffers[k].size();
            }

            const float wetL = 0.42f * (x[0] + x[2] - x[4] + x[6]);
            const float wetR = 0.42f * (x[1] - x[3] + x[5] + x[7]);

            left[i] = inL + wetL * mix;
            if (stereo)
                right[i] = inR + wetR * mix;
        }
    }

    void processChorus(juce::AudioBuffer<float>& buffer, const Params& p)
    {
        const int numSamples = buffer.getNumSamples();
        const bool stereo = buffer.getNumChannels() >= 2;
        float* left  = buffer.getWritePointer(0);
        float* right = stereo ? buffer.getWritePointer(1) : nullptr;

        const float depthNorm = juce::jlimit(0.0f, 1.0f, p.chorusDepth / 100.0f);
        const float toneNorm  = juce::jlimit(0.0f, 1.0f, p.chorusTone / 100.0f);
        const float mix       = juce::jlimit(0.0f, 1.0f, p.chorusMix / 100.0f);
        const float widthNorm = juce::jlimit(0.0f, 1.0f, p.chorusWidth / 100.0f);

        const float cutoff = 2200.0f + toneNorm * 8800.0f;
        chorusLpL.setCutoffFrequency(cutoff);
        chorusLpR.setCutoffFrequency(cutoff);

        float rateHz = juce::jlimit(0.1f, 6.0f, p.chorusRate);
        float baseMs = 7.5f;
        float swingMs = 2.8f * depthNorm;

        if (p.chorusMode == 1)
        {
            rateHz *= 0.55f;
            baseMs = 9.0f;
            swingMs = 1.6f * (0.35f + 0.65f * depthNorm);
        }
        else if (p.chorusMode == 2)
        {
            rateHz *= 0.85f;
            baseMs = 11.5f;
            swingMs = 3.2f * (0.4f + 0.6f * depthNorm);
        }
        else if (p.chorusMode == 3)
        {
            baseMs = 10.0f;
            swingMs = 3.6f * depthNorm;
        }

        const float baseSamples  = (float)(baseMs * 0.001 * sampleRate);
        const float swingSamples = (float)(swingMs * 0.001 * sampleRate);
        const float lfoInc = (float)(2.0 * juce::MathConstants<double>::pi * rateHz / sampleRate);

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = left[i];
            const float inR = stereo ? right[i] : inL;

            chorusLineL.pushSample(0, inL);
            chorusLineR.pushSample(0, inR);
            chorusLineC.pushSample(0, 0.5f * (inL + inR));

            const float lfo1 = std::sin(chorusLfoPhase);
            const float lfo2 = std::sin(chorusLfoPhase + juce::MathConstants<float>::pi);
            const float lfo3 = std::sin(chorusLfoPhase * 0.73f + 1.0472f);

            chorusLfoPhase += lfoInc;
            if (chorusLfoPhase > juce::MathConstants<float>::twoPi)
                chorusLfoPhase -= juce::MathConstants<float>::twoPi;

            const float dL = juce::jmax(2.0f, baseSamples + lfo1 * swingSamples);
            const float dR = juce::jmax(2.0f, baseSamples + lfo2 * swingSamples);

            float wetL = chorusLineL.popSample(0, dL, true);
            float wetR = chorusLineR.popSample(0, dR, true);

            if (p.chorusMode == 3)
            {
                const float dC = juce::jmax(2.0f, baseSamples * 1.15f + lfo3 * swingSamples);
                const float wetC = chorusLineC.popSample(0, dC, true);
                wetL = 0.68f * wetL + 0.45f * wetC;
                wetR = 0.68f * wetR + 0.45f * wetC;
            }

            wetL = chorusLpL.processSample(0, wetL);
            wetR = chorusLpR.processSample(0, wetR);

            const float midW = 0.5f * (wetL + wetR);
            const float sideW = 0.5f * (wetL - wetR) * (0.25f + 1.45f * widthNorm);
            const float finalWetL = midW + sideW;
            const float finalWetR = midW - sideW;

            left[i] = inL * (1.0f - 0.35f * mix) + finalWetL * mix;
            if (stereo)
                right[i] = inR * (1.0f - 0.35f * mix) + finalWetR * mix;
        }
    }

    void processDoubler(juce::AudioBuffer<float>& buffer, const Params& p)
    {
        const int numSamples = buffer.getNumSamples();
        float* left  = buffer.getWritePointer(0);
        float* right = buffer.getWritePointer(1);

        const float baseDelaySamples = (float)(juce::jlimit(1.0f, 25.0f, p.doublerSpreadMs) * 0.001 * sampleRate);
        const float modDepthSamples  = (float)(0.00045 * sampleRate);
        const float lfoInc = (float)(2.0 * juce::MathConstants<double>::pi * 0.55 / sampleRate);

        for (int i = 0; i < numSamples; ++i)
        {
            const float monoSrc = 0.5f * (left[i] + right[i]);
            doublerDelay.pushSample(0, monoSrc);

            const float mod = std::sin(doublerLfoPhase) * modDepthSamples;
            doublerLfoPhase += lfoInc;
            if (doublerLfoPhase > juce::MathConstants<float>::twoPi)
                doublerLfoPhase -= juce::MathConstants<float>::twoPi;

            const float dSamples = juce::jmax(1.0f, baseDelaySamples + mod);
            float doubled = doublerDelay.popSample(0, dSamples, true);
            doubled = doublerToneFilter.processSample(0, doubled);

            left[i]  = monoSrc * 0.92f;
            right[i] = doubled * 0.92f;
        }
    }



    double sampleRate = 44100.0;

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> delayLineL { 96000 };
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> delayLineR { 96000 };
    juce::dsp::StateVariableTPTFilter<float> delayLpL, delayLpR, delayHpL, delayHpR;
    float delayFbkStateL = 0.0f;
    float delayFbkStateR = 0.0f;
    float smoothedDelaySamples = 16000.0f;
    float delayWowPhase = 0.0f;
    float delayFlutterPhase = 0.0f;
    float duckEnv = 0.0f;

    std::vector<float> revPreDelayL, revPreDelayR;
    int revPreWriteIdx = 0;
    std::array<std::vector<float>, 8> fdnBuffers;
    std::array<float, 8> fdnBaseDelay {};
    std::array<int, 8> fdnWriteIdx {};
    std::array<float, 8> fdnLpState {};
    std::array<float, 8> shimmerPhase {};
    float revLfoPhase = 0.0f;

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> chorusLineL { 4096 };
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> chorusLineR { 4096 };
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> chorusLineC { 4096 };
    juce::dsp::StateVariableTPTFilter<float> chorusLpL, chorusLpR;
    float chorusLfoPhase = 0.0f;

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> doublerDelay { 4096 };
    juce::dsp::StateVariableTPTFilter<float> doublerToneFilter;
    float doublerLfoPhase = 0.0f;

    float limiterGain = 1.0f;
};
