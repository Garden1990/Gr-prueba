#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "ParameterIDs.h"

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto dbRange  = juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f);
    auto pctRange = juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f);
    auto tenRange = juce::NormalisableRange<float>(0.0f, 10.0f, 0.05f);
    auto eqRange  = juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f);

    // Global, Input Mode, Oversampling, Gate & Bypasses de bloque
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::inputGain, "Input", dbRange, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::outputGain, "Output", dbRange, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::inputStereo, "Input Mode", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(ParamIDs::oversampleMode, "Oversampling",
        juce::StringArray{ "2x", "4x", "8x" }, 0));
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::gateEnabled, "Gate On", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::gateThreshold, "Gate Thresh",
        juce::NormalisableRange<float>(-90.0f, -10.0f, 0.5f), -65.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::gateRelease, "Gate Release",
        juce::NormalisableRange<float>(10.0f, 500.0f, 1.0f), 80.0f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::globalBypass, "Global Bypass", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::preFxBypass,  "Pre FX Bypass", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::irBypass,     "Cab/IR Bypass", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::postFxBypass, "Post FX Bypass", false));

    // Pre-Pedals
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::compEnabled, "Comp On", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::compAmount, "Comp", tenRange, 4.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::compLevel, "Comp Level", tenRange, 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::compSnappy, "Comp Attack", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::compAttack, "Comp Att ms",
        juce::NormalisableRange<float>(0.5f, 60.0f, 0.5f), 12.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::compRelease, "Comp Rel ms",
        juce::NormalisableRange<float>(20.0f, 400.0f, 1.0f), 140.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::compMix, "Comp Mix", pctRange, 100.0f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::tsEnabled, "TS On", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::tsDrive, "TS Drive", tenRange, 1.5f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::tsTone, "TS Tone", tenRange, 6.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::tsLevel, "TS Level", tenRange, 7.5f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::precEnabled, "Precision On", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::precDrive, "Precision Drive", tenRange, 1.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::precBright, "Precision Bright", tenRange, 5.5f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::precVolume, "Precision Vol", tenRange, 7.5f));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(ParamIDs::precAttack, "Precision Attack",
        juce::StringArray{ "1", "2", "3", "4", "5", "6" }, 3));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::precMid, "Precision Mid", tenRange, 5.0f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::klonEnabled, "Klon On", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::klonGain, "Klon Gain", tenRange, 2.5f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::klonTreble, "Klon Treble", tenRange, 5.5f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::klonOutput, "Klon Output", tenRange, 6.5f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::klonBass, "Klon Bass", tenRange, 5.0f));

    // 9 Amplificadores + Bypass + Controles planos por defecto (5.0f)
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::ampBypass, "Amp Bypass", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(ParamIDs::ampModel, "Amp Model",
        juce::StringArray{
            "Fender Twin",
            "Vox AC30",
            "Mesa Lone Star",
            "Friedman BE-100",
            "Soldano SLO-100",
            "Diezel VH4",
            "Peavey 5150",
            "PRS Archon",
            "Ampeg SVT Bass"
        }, 3));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::ampGain, "Gain", tenRange, 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::ampBass, "Bass", tenRange, 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::ampMid, "Mid", tenRange, 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::ampTreble, "Treble", tenRange, 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::ampPresence, "Presence", tenRange, 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::ampDepth, "Depth", tenRange, 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::ampMaster, "Master", tenRange, 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::ampSwitch1, "Amp Switch 1", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::ampSwitch2, "Amp Switch 2", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::ampExtra1, "Amp Extra 1", tenRange, 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::ampExtra2, "Amp Extra 2", tenRange, 5.0f));

    // Doble Cargador IR
    auto irHpfRange   = juce::NormalisableRange<float>(20.0f, 300.0f, 1.0f, 0.5f);
    auto irLpfRange   = juce::NormalisableRange<float>(3000.0f, 20000.0f, 10.0f, 0.5f);
    auto irAlignRange = juce::NormalisableRange<float>(0.0f, 20.0f, 0.05f);

    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::irAEnabled, "IR A On", true));
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::irASolo, "IR A Solo", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::irALevel, "IR A Level", dbRange, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::irAPan, "IR A Pan",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::irAHpf, "IR A HPF", irHpfRange, 20.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::irALpf, "IR A LPF", irLpfRange, 20000.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::irAAlignMs, "IR A Align", irAlignRange, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::irAPhase, "IR A Phase", false));

    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::irBEnabled, "IR B On", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::irBSolo, "IR B Solo", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::irBLevel, "IR B Level", dbRange, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::irBPan, "IR B Pan",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 0.0f));
    params.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ParameterLayout>>() if False else
    std::make_unique<juce::AudioParameterFloat>(ParamIDs::irBHpf, "IR B HPF", irHpfRange, 20.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::irBLpf, "IR B LPF", irLpfRange, 20000.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::irBAlignMs, "IR B Align", irAlignRange, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::irBPhase, "IR B Phase", false));

    // EQ Grnfico (0.0 dB exacto por defecto + frecuencias ajustables desde la curva)
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::eqEnabled, "EQ On", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::eqHpfFreq, "HPF",
        juce::NormalisableRange<float>(20.0f, 20000.0f, 1.0f, 0.25f), 20.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::eqLpfFreq, "LPF",
        juce::NormalisableRange<float>(20.0f, 20000.0f, 1.0f, 0.25f), 20000.0f));

    const juce::String* bandIDs[9] = {
        &ParamIDs::eqBand0, &ParamIDs::eqBand1, &ParamIDs::eqBand2,
        &ParamIDs::eqBand3, &ParamIDs::eqBand4, &ParamIDs::eqBand5,
        &ParamIDs::eqBand6, &ParamIDs::eqBand7, &ParamIDs::eqBand8
    };
    const juce::String* freqIDs[9] = {
        &ParamIDs::eqFreq0, &ParamIDs::eqFreq1, &ParamIDs::eqFreq2,
        &ParamIDs::eqFreq3, &ParamIDs::eqFreq4, &ParamIDs::eqFreq5,
        &ParamIDs::eqFreq6, &ParamIDs::eqFreq7, &ParamIDs::eqFreq8
    };
    const char* bandNames[9] = { "75 Hz", "150 Hz", "250 Hz", "400 Hz", "800 Hz", "1.5 kHz", "4.5 kHz", "8 kHz", "12 kHz" };
    const float defaultFreqs[9] = { 75.0f, 150.0f, 250.0f, 400.0f, 800.0f, 1500.0f, 4500.0f, 8000.0f, 12000.0f };
    const float minFreqs[9]     = { 30.0f, 80.0f, 150.0f, 250.0f, 450.0f, 850.0f, 2000.0f, 4500.0f, 8000.0f };
    const float maxFreqs[9]     = { 140.0f, 240.0f, 390.0f, 750.0f, 1450.0f, 3800.0f, 7800.0f, 11800.0f, 18000.0f };

    for (int i = 0; i < 9; ++i)
    {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(*bandIDs[i], bandNames[i], eqRange, 0.0f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(*freqIDs[i], juce::String("Freq ") + bandNames[i],
            juce::NormalisableRange<float>(minFreqs[i], maxFreqs[i], 1.0f, 0.5f), defaultFreqs[i]));
    }
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::eqAutoMatch, "EQ Auto-Match", false));

    // Post-Pedal 1: Delay
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::delayEnabled, "Delay On", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(ParamIDs::delayMode, "Delay Mode",
        juce::StringArray{ "Tape Echo", "Digital", "Analog BBD" }, 0));
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::delaySync, "Delay Sync", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::delayTimeMs, "Delay Time",
        juce::NormalisableRange<float>(20.0f, 1500.0f, 1.0f, 0.45f), 380.0f));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(ParamIDs::delaySyncDiv, "Delay Div",
        juce::StringArray{ "1/16", "1/8D", "1/8", "1/4D", "1/4", "1/2" }, 4));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::delayFeedback, "Delay Feedback", pctRange, 34.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::delayTone, "Delay Tone", pctRange, 60.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::delayMod, "Delay Mod", pctRange, 22.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::delayMix, "Delay Mix", pctRange, 28.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::delayPingPong, "Delay Ping-Pong", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::delayDucking, "Delay Ducking", pctRange, 25.0f));

    // Post-Pedal 2: Reverb
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::reverbEnabled, "Reverb On", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(ParamIDs::reverbType, "Reverb Type",
        juce::StringArray{ "Plate", "Hall", "Room", "Ambient" }, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::reverbDecay, "Reverb Decay", pctRange, 46.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::reverbPreDelay, "Reverb Pre-Delay",
        juce::NormalisableRange<float>(0.0f, 120.0f, 1.0f), 18.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::reverbDamping, "Reverb Tone", pctRange, 58.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::reverbMod, "Reverb Mod", pctRange, 25.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::reverbMix, "Reverb Mix", pctRange, 26.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::reverbShimmer, "Reverb Shimmer", pctRange, 0.0f));

    // Post-Pedal 3: Chorus
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::chorusEnabled, "Chorus On", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(ParamIDs::chorusMode, "Chorus Mode",
        juce::StringArray{ "CE-2 Classic", "Dimension I", "Dimension II", "Tri-Chorus" }, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::chorusRate, "Chorus Rate",
        juce::NormalisableRange<float>(0.1f, 6.0f, 0.05f, 0.5f), 1.15f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::chorusDepth, "Chorus Depth", pctRange, 42.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::chorusTone, "Chorus Tone", pctRange, 65.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::chorusMix, "Chorus Mix", pctRange, 40.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::chorusWidth, "Chorus Width", pctRange, 75.0f));

    // Doubler & Limiter
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::doublerEnabled, "Doubler On", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(ParamIDs::doublerSpread, "Doubler Spread",
        juce::NormalisableRange<float>(1.0f, 25.0f, 0.1f), 6.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>(ParamIDs::limiterEnabled, "Limiter On", true));

    return { params.begin(), params.end() };
}
