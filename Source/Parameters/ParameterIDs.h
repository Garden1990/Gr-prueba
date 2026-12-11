#pragma once
#include <juce_core/juce_core.h>

namespace ParamIDs
{
    // Global, Input Mode & Gate
    inline const juce::String inputGain      { "inputGain" };
    inline const juce::String outputGain     { "outputGain" };
    inline const juce::String inputStereo    { "inputStereo" };    // false=Mono, true=Stereo
    inline const juce::String oversampleMode { "oversampleMode" }; // 0=2x, 1=4x, 2=8x
    inline const juce::String gateEnabled    { "gateEnabled" };
    inline const juce::String gateThreshold  { "gateThreshold" };
    inline const juce::String gateRelease    { "gateRelease" };
    inline const juce::String globalBypass   { "globalBypass" };   // Bypass global del plugin

    // Bypasses de bloque completos (doble clic en pestanas superiores)
    inline const juce::String preFxBypass    { "preFxBypass" };
    inline const juce::String irBypass       { "irBypass" };
    inline const juce::String postFxBypass   { "postFxBypass" };

    // Pre-Pedal 1: Compressor
    inline const juce::String compEnabled    { "compEnabled" };
    inline const juce::String compAmount     { "compAmount" };
    inline const juce::String compLevel      { "compLevel" };
    inline const juce::String compSnappy     { "compSnappy" };
    inline const juce::String compAttack     { "compAttack" };
    inline const juce::String compRelease    { "compRelease" };
    inline const juce::String compMix        { "compMix" };

    // Pre-Pedal 2: Classic TS
    inline const juce::String tsEnabled      { "tsEnabled" };
    inline const juce::String tsDrive        { "tsDrive" };
    inline const juce::String tsTone         { "tsTone" };
    inline const juce::String tsLevel        { "tsLevel" };

    // Pre-Pedal 3: Precision Drive
    inline const juce::String precEnabled    { "precEnabled" };
    inline const juce::String precDrive      { "precDrive" };
    inline const juce::String precBright     { "precBright" };
    inline const juce::String precVolume     { "precVolume" };
    inline const juce::String precAttack     { "precAttack" };
    inline const juce::String precMid        { "precMid" };

    // Pre-Pedal 4: Klon
    inline const juce::String klonEnabled    { "klonEnabled" };
    inline const juce::String klonGain       { "klonGain" };
    inline const juce::String klonTreble     { "klonTreble" };
    inline const juce::String klonOutput     { "klonOutput" };
    inline const juce::String klonBass       { "klonBass" };

    // Amplificador (9 modelos + Bypass + Controles extra)
    inline const juce::String ampBypass      { "ampBypass" };
    inline const juce::String ampModel       { "ampModel" }; // 0..8
    inline const juce::String ampGain        { "ampGain" };
    inline const juce::String ampBass        { "ampBass" };
    inline const juce::String ampMid         { "ampMid" };
    inline const juce::String ampTreble      { "ampTreble" };
    inline const juce::String ampPresence    { "ampPresence" };
    inline const juce::String ampDepth       { "ampDepth" };
    inline const juce::String ampMaster      { "ampMaster" };
    inline const juce::String ampSwitch1     { "ampSwitch1" };
    inline const juce::String ampSwitch2     { "ampSwitch2" };
    inline const juce::String ampExtra1      { "ampExtra1" };
    inline const juce::String ampExtra2      { "ampExtra2" };

    // Cargador Doble de IRs
    inline const juce::String irAEnabled     { "irAEnabled" };
    inline const juce::String irASolo        { "irASolo" };
    inline const juce::String irALevel       { "irALevel" };
    inline const juce::String irAPan         { "irAPan" };
    inline const juce::String irAHpf         { "irAHpf" };
    inline const juce::String irALpf         { "irALpf" };
    inline const juce::String irAAlignMs     { "irAAlignMs" };
    inline const juce::String irAPhase       { "irAPhase" };

    inline const juce::String irBEnabled     { "irBEnabled" };
    inline const juce::String irBSolo        { "irBSolo" };
    inline const juce::String irBLevel       { "irBLevel" };
    inline const juce::String irBPan         { "irBPan" };
    inline const juce::String irBHpf         { "irBHpf" };
    inline const juce::String irBLpf         { "irBLpf" };
    inline const juce::String irBAlignMs     { "irBAlignMs" };
    inline const juce::String irBPhase       { "irBPhase" };

    // EQ Gráfico (HP, LP, 9 Bandas de ganancia + 9 Frecuencias de banda)
    inline const juce::String eqEnabled      { "eqEnabled" };
    inline const juce::String eqHpfFreq      { "eqHpfFreq" };
    inline const juce::String eqLpfFreq      { "eqLpfFreq" };
    inline const juce::String eqBand0        { "eqBand0" };
    inline const juce::String eqBand1        { "eqBand1" };
    inline const juce::String eqBand2        { "eqBand2" };
    inline const juce::String eqBand3        { "eqBand3" };
    inline const juce::String eqBand4        { "eqBand4" };
    inline const juce::String eqBand5        { "eqBand5" };
    inline const juce::String eqBand6        { "eqBand6" };
    inline const juce::String eqBand7        { "eqBand7" };
    inline const juce::String eqBand8        { "eqBand8" };
    inline const juce::String eqFreq0        { "eqFreq0" };
    inline const juce::String eqFreq1        { "eqFreq1" };
    inline const juce::String eqFreq2        { "eqFreq2" };
    inline const juce::String eqFreq3        { "eqFreq3" };
    inline const juce::String eqFreq4        { "eqFreq4" };
    inline const juce::String eqFreq5        { "eqFreq5" };
    inline const juce::String eqFreq6        { "eqFreq6" };
    inline const juce::String eqFreq7        { "eqFreq7" };
    inline const juce::String eqFreq8        { "eqFreq8" };
    inline const juce::String eqAutoMatch    { "eqAutoMatch" };

    // Post-Pedal 1: Delay (Space Echo / Tape & Ping-Pong)
    inline const juce::String delayEnabled   { "delayEnabled" };
    inline const juce::String delayMode      { "delayMode" };     // 0=Tape Echo, 1=Digital, 2=Analog BBD
    inline const juce::String delaySync      { "delaySync" };     // false=ms, true=BPM Sync
    inline const juce::String delayTimeMs    { "delayTimeMs" };
    inline const juce::String delaySyncDiv   { "delaySyncDiv" };  // 0=1/16, 1=1/8D, 2=1/8, 3=1/4D, 4=1/4, 5=1/2
    inline const juce::String delayFeedback  { "delayFeedback" };
    inline const juce::String delayTone      { "delayTone" };
    inline const juce::String delayMod       { "delayMod" };      // Wow & Flutter / Tape Age
    inline const juce::String delayMix       { "delayMix" };
    inline const juce::String delayPingPong  { "delayPingPong" };
    inline const juce::String delayDucking   { "delayDucking" };

    // Post-Pedal 2: Reverb (Lexicon 224 Style Plate / Hall / Room / Shimmer)
    inline const juce::String reverbEnabled  { "reverbEnabled" };
    inline const juce::String reverbType     { "reverbType" };    // 0=Plate, 1=Hall, 2=Room, 3=Ambient
    inline const juce::String reverbDecay    { "reverbDecay" };
    inline const juce::String reverbPreDelay { "reverbPreDelay" };
    inline const juce::String reverbDamping  { "reverbDamping" };
    inline const juce::String reverbMod      { "reverbMod" };
    inline const juce::String reverbMix      { "reverbMix" };
    inline const juce::String reverbShimmer  { "reverbShimmer" };

    // Post-Pedal 3: Chorus (Boss CE-2 / Roland Dimension D)
    inline const juce::String chorusEnabled  { "chorusEnabled" };
    inline const juce::String chorusMode     { "chorusMode" };    // 0=CE-2 Classic, 1=Dimension I, 2=Dimension II, 3=Tri-Chorus
    inline const juce::String chorusRate     { "chorusRate" };
    inline const juce::String chorusDepth    { "chorusDepth" };
    inline const juce::String chorusTone     { "chorusTone" };
    inline const juce::String chorusMix      { "chorusMix" };
    inline const juce::String chorusWidth    { "chorusWidth" };

    // Doubler & Limiter
    inline const juce::String doublerEnabled { "doublerEnabled" };
    inline const juce::String doublerSpread  { "doublerSpread" };
    inline const juce::String limiterEnabled { "limiterEnabled" };
}
