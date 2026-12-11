#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

RioaudioProcessor::RioaudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    juce::PropertiesFile::Options opts;
    opts.applicationName = "Rioaudio";
    opts.filenameSuffix = ".settings";
    opts.osxLibrarySubFolder = "Application Support";
    appProperties = std::make_unique<juce::PropertiesFile>(opts);

    auto docsDir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);

    auto savedFolder = appProperties->getValue("irFolder");
    if (savedFolder.isNotEmpty() && juce::File(savedFolder).isDirectory())
    {
        irFolder = juce::File(savedFolder);
    }
    else
    {
        irFolder = docsDir.getChildFile("Rioaudio_IRs");
        irFolder.createDirectory();
    }

    factoryIrFolder = findBundledFactoryIRsFolder();

    presetsFolder = docsDir.getChildFile("Rioaudio_Presets");
    presetsFolder.createDirectory();
    ensureFactoryPresetsInstalled();

    rescanIRFolder();
    ensureDefaultIRLoaded();
}

void RioaudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    pitchRingBuffer.assign((size_t)juce::jmax(2048, (int)(currentSampleRate * 0.06)), 0.0f);
    pitchWritePos = 0;
    autoMatchScratchBuffer.setSize(juce::jmax(1, getTotalNumOutputChannels()), juce::jmax(2048, samplesPerBlock * 4));
    autoMatchScratchBuffer.clear();

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = (juce::uint32)juce::jmax(64, samplesPerBlock);
    spec.numChannels = (juce::uint32)getTotalNumOutputChannels();

    preFxEngine.prepare(spec);
    ampEngine.prepare(spec);
    irLoader.prepare(spec);
    eqEngine.prepare(spec);
    postFxEngine.prepare(spec);

    ensureDefaultIRLoaded();
}

void RioaudioProcessor::releaseResources()
{
    preFxEngine.reset();
    ampEngine.reset();
    irLoader.reset();
    eqEngine.reset();
    postFxEngine.reset();
}

bool RioaudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainInputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return true;
}

void RioaudioProcessor::analyzePitch(const float* samples, int numSamples)
{
    const int bufSize = (int)pitchRingBuffer.size();
    if (bufSize < 512 || numSamples <= 0)
        return;

    for (int i = 0; i < numSamples; ++i)
    {
        pitchRingBuffer[(size_t)pitchWritePos] = samples[i];
        pitchWritePos = (pitchWritePos + 1) % bufSize;
    }

    const int minLag = juce::jmax(16, (int)(currentSampleRate / 1000.0));
    const int maxLag = juce::jmin(bufSize / 2 - 1, (int)(currentSampleRate / 40.0));
    if (maxLag <= minLag)
        return;

    const int window = maxLag;
    float energy = 0.0f;
    for (int i = 0; i < window; ++i)
    {
        float v = pitchRingBuffer[(size_t)((pitchWritePos - window + i + bufSize) % bufSize)];
        energy += v * v;
    }

    if (energy < 1e-4f)
    {
        detectedPitchHz.store(0.0f, std::memory_order_relaxed);
        return;
    }

    int bestLag = -1;
    float bestCorr = 0.0f;

    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        float corr = 0.0f;
        for (int i = 0; i < window; i += 2)
        {
            float a = pitchRingBuffer[(size_t)((pitchWritePos - window + i + bufSize) % bufSize)];
            float b = pitchRingBuffer[(size_t)((pitchWritePos - window + i - lag + bufSize) % bufSize)];
            corr += a * b;
        }
        if (corr > bestCorr)
        {
            bestCorr = corr;
            bestLag = lag;
        }
    }

    if (bestLag > 0 && bestCorr > energy * 0.25f)
        detectedPitchHz.store((float)(currentSampleRate / (double)bestLag), std::memory_order_relaxed);
}

void RioaudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numChannels == 0 || numSamples == 0)
        return;

    // Input Mode: Mono (canal 1 a L+R) o Stereo
    const bool isStereoIn = apvts.getRawParameterValue(ParamIDs::inputStereo)->load() > 0.5f;
    if (!isStereoIn && numChannels >= 2)
    {
        buffer.copyFrom(1, 0, buffer, 0, 0, numSamples);
    }

    const float inGainDb = apvts.getRawParameterValue(ParamIDs::inputGain)->load();
    buffer.applyGain(juce::Decibels::decibelsToGain(inGainDb));

    {
        float peakIn = buffer.getMagnitude(0, 0, numSamples);
        if (numChannels > 1)
            peakIn = juce::jmax(peakIn, buffer.getMagnitude(1, 0, numSamples));
        float prevIn = inputLevel.load(std::memory_order_relaxed);
        inputLevel.store(peakIn > prevIn ? peakIn : prevIn * 0.88f, std::memory_order_relaxed);

        analyzePitch(buffer.getReadPointer(0), numSamples);
    }

    // Global Bypass
    if (apvts.getRawParameterValue(ParamIDs::globalBypass)->load() > 0.5f)
    {
        float peakOut = buffer.getMagnitude(0, 0, numSamples);
        if (numChannels > 1)
            peakOut = juce::jmax(peakOut, buffer.getMagnitude(1, 0, numSamples));
        float prevOut = outputLevel.load(std::memory_order_relaxed);
        outputLevel.store(peakOut > prevOut ? peakOut : prevOut * 0.88f, std::memory_order_relaxed);
        return;
    }

    // 1. Pre-Effects + Gate (respetando preFxBypass)
    const bool preBypassed = apvts.getRawParameterValue(ParamIDs::preFxBypass)->load() > 0.5f;
    if (!preBypassed)
    {
        PreEffectsEngine::Params preParams;
        preParams.gateOn        = apvts.getRawParameterValue(ParamIDs::gateEnabled)->load() > 0.5f;
        preParams.gateThreshDb  = apvts.getRawParameterValue(ParamIDs::gateThreshold)->load();
        preParams.gateReleaseMs = apvts.getRawParameterValue(ParamIDs::gateRelease)->load();

        preParams.compOn        = apvts.getRawParameterValue(ParamIDs::compEnabled)->load() > 0.5f;
        preParams.compAmount    = apvts.getRawParameterValue(ParamIDs::compAmount)->load();
        preParams.compLevel     = apvts.getRawParameterValue(ParamIDs::compLevel)->load();
        preParams.compSnappy    = apvts.getRawParameterValue(ParamIDs::compSnappy)->load() > 0.5f;
        preParams.compAttackMs  = apvts.getRawParameterValue(ParamIDs::compAttack)->load();
        preParams.compReleaseMs = apvts.getRawParameterValue(ParamIDs::compRelease)->load();
        preParams.compMixPct    = apvts.getRawParameterValue(ParamIDs::compMix)->load();

        preParams.tsOn          = apvts.getRawParameterValue(ParamIDs::tsEnabled)->load() > 0.5f;
        preParams.tsDrive       = apvts.getRawParameterValue(ParamIDs::tsDrive)->load();
        preParams.tsTone        = apvts.getRawParameterValue(ParamIDs::tsTone)->load();
        preParams.tsLevel       = apvts.getRawParameterValue(ParamIDs::tsLevel)->load();

        preParams.precOn        = apvts.getRawParameterValue(ParamIDs::precEnabled)->load() > 0.5f;
        preParams.precDrive     = apvts.getRawParameterValue(ParamIDs::precDrive)->load();
        preParams.precBright    = apvts.getRawParameterValue(ParamIDs::precBright)->load();
        preParams.precVolume    = apvts.getRawParameterValue(ParamIDs::precVolume)->load();
        preParams.precAttack    = (int)apvts.getRawParameterValue(ParamIDs::precAttack)->load();
        preParams.precMid       = apvts.getRawParameterValue(ParamIDs::precMid)->load();

        preParams.klonOn        = apvts.getRawParameterValue(ParamIDs::klonEnabled)->load() > 0.5f;
        preParams.klonGain      = apvts.getRawParameterValue(ParamIDs::klonGain)->load();
        preParams.klonTreble    = apvts.getRawParameterValue(ParamIDs::klonTreble)->load();
        preParams.klonOutput    = apvts.getRawParameterValue(ParamIDs::klonOutput)->load();
        preParams.klonBass      = apvts.getRawParameterValue(ParamIDs::klonBass)->load();

        preFxEngine.process(buffer, preParams);
    }

    // Nivel justo antes de entrar al ampli para indicador de Gain/Clip suave
    {
        float peakPreAmp = buffer.getMagnitude(0, 0, numSamples);
        if (numChannels > 1)
            peakPreAmp = juce::jmax(peakPreAmp, buffer.getMagnitude(1, 0, numSamples));
        float prevPre = preAmpLevel.load(std::memory_order_relaxed);
        preAmpLevel.store(peakPreAmp > prevPre ? peakPreAmp : prevPre * 0.85f, std::memory_order_relaxed);
    }

    // 2. Amplificador
    const int osChoice = (int)apvts.getRawParameterValue(ParamIDs::oversampleMode)->load();
    const int osOrder  = juce::jlimit(1, 3, osChoice + 1);

    AmpEngine::Params ampParams;
    ampParams.bypass          = apvts.getRawParameterValue(ParamIDs::ampBypass)->load() > 0.5f;
    ampParams.oversampleOrder = osOrder;
    ampParams.model           = (int)apvts.getRawParameterValue(ParamIDs::ampModel)->load();
    ampParams.gain            = apvts.getRawParameterValue(ParamIDs::ampGain)->load();
    ampParams.bass            = apvts.getRawParameterValue(ParamIDs::ampBass)->load();
    ampParams.mid             = apvts.getRawParameterValue(ParamIDs::ampMid)->load();
    ampParams.treble          = apvts.getRawParameterValue(ParamIDs::ampTreble)->load();
    ampParams.presence        = apvts.getRawParameterValue(ParamIDs::ampPresence)->load();
    ampParams.depth           = apvts.getRawParameterValue(ParamIDs::ampDepth)->load();
    ampParams.master          = apvts.getRawParameterValue(ParamIDs::ampMaster)->load();
    ampParams.switch1         = apvts.getRawParameterValue(ParamIDs::ampSwitch1)->load() > 0.5f;
    ampParams.switch2         = apvts.getRawParameterValue(ParamIDs::ampSwitch2)->load() > 0.5f;
    ampParams.extra1          = apvts.getRawParameterValue(ParamIDs::ampExtra1)->load();
    ampParams.extra2          = apvts.getRawParameterValue(ParamIDs::ampExtra2)->load();

    ampEngine.process(buffer, ampParams);

    // 3. Dual IR Loader (respetando irBypass)
    const bool cabBypassed = apvts.getRawParameterValue(ParamIDs::irBypass)->load() > 0.5f;
    DualIRLoader::SlotParams irParamsA;
    irParamsA.enabled     = apvts.getRawParameterValue(ParamIDs::irAEnabled)->load() > 0.5f;
    irParamsA.solo        = apvts.getRawParameterValue(ParamIDs::irASolo)->load() > 0.5f;
    irParamsA.gainDb      = apvts.getRawParameterValue(ParamIDs::irALevel)->load();
    irParamsA.pan         = apvts.getRawParameterValue(ParamIDs::irAPan)->load();
    irParamsA.hpfHz       = apvts.getRawParameterValue(ParamIDs::irAHpf)->load();
    irParamsA.lpfHz       = apvts.getRawParameterValue(ParamIDs::irALpf)->load();
    irParamsA.alignMs     = apvts.getRawParameterValue(ParamIDs::irAAlignMs)->load();
    irParamsA.invertPhase = apvts.getRawParameterValue(ParamIDs::irAPhase)->load() > 0.5f;

    DualIRLoader::SlotParams irParamsB;
    irParamsB.enabled     = apvts.getRawParameterValue(ParamIDs::irBEnabled)->load() > 0.5f;
    irParamsB.solo        = apvts.getRawParameterValue(ParamIDs::irBSolo)->load() > 0.5f;
    irParamsB.gainDb      = apvts.getRawParameterValue(ParamIDs::irBLevel)->load();
    irParamsB.pan         = apvts.getRawParameterValue(ParamIDs::irBPan)->load();
    irParamsB.hpfHz       = apvts.getRawParameterValue(ParamIDs::irBHpf)->load();
    irParamsB.lpfHz       = apvts.getRawParameterValue(ParamIDs::irBLpf)->load();
    irParamsB.alignMs     = apvts.getRawParameterValue(ParamIDs::irBAlignMs)->load();
    irParamsB.invertPhase = apvts.getRawParameterValue(ParamIDs::irBPhase)->load() > 0.5f;

    irLoader.process(buffer, irParamsA, irParamsB, cabBypassed);

    // 4. EQ Grnfico de 9 Bandas + HPF/LPF + Frecuencias ajustables
    GraphicEqEngine::Params eqParams;
    eqParams.enabled = apvts.getRawParameterValue(ParamIDs::eqEnabled)->load() > 0.5f;
    eqParams.hpfHz   = apvts.getRawParameterValue(ParamIDs::eqHpfFreq)->load();
    eqParams.lpfHz   = apvts.getRawParameterValue(ParamIDs::eqLpfFreq)->load();
    const juce::String* eqBandIds[9] = {
        &ParamIDs::eqBand0, &ParamIDs::eqBand1, &ParamIDs::eqBand2,
        &ParamIDs::eqBand3, &ParamIDs::eqBand4, &ParamIDs::eqBand5,
        &ParamIDs::eqBand6, &ParamIDs::eqBand7, &ParamIDs::eqBand8
    };
    const juce::String* eqFreqIds[9] = {
        &ParamIDs::eqFreq0, &ParamIDs::eqFreq1, &ParamIDs::eqFreq2,
        &ParamIDs::eqFreq3, &ParamIDs::eqFreq4, &ParamIDs::eqFreq5,
        &ParamIDs::eqFreq6, &ParamIDs::eqFreq7, &ParamIDs::eqFreq8
    };
    for (int b = 0; b < 9; ++b)
    {
        eqParams.gainsDb[(size_t)b] = apvts.getRawParameterValue(*eqBandIds[b])->load();
        eqParams.freqsHz[(size_t)b] = apvts.getRawParameterValue(*eqFreqIds[b])->load();
    }

    eqEngine.process(buffer, eqParams);

    // 5. Post FX (Delay -> Reverb -> Chorus) + Doubler Stereo (respetando postFxBypass)
    const bool postBypassed = apvts.getRawParameterValue(ParamIDs::postFxBypass)->load() > 0.5f;
    PostEffectsEngine::Params postParams;

    double hostBpm = 120.0;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
            if (auto bpmOpt = pos->getBpm())
                hostBpm = *bpmOpt;
    }
    postParams.hostBpm = hostBpm;

    postParams.delayOn       = !postBypassed && (apvts.getRawParameterValue(ParamIDs::delayEnabled)->load() > 0.5f);
    postParams.delayMode     = (int)apvts.getRawParameterValue(ParamIDs::delayMode)->load();
    postParams.delaySync     = apvts.getRawParameterValue(ParamIDs::delaySync)->load() > 0.5f;
    postParams.delayTimeMs   = apvts.getRawParameterValue(ParamIDs::delayTimeMs)->load();
    postParams.delaySyncDiv  = (int)apvts.getRawParameterValue(ParamIDs::delaySyncDiv)->load();
    postParams.delayFeedback = apvts.getRawParameterValue(ParamIDs::delayFeedback)->load();
    postParams.delayTone     = apvts.getRawParameterValue(ParamIDs::delayTone)->load();
    postParams.delayMod      = apvts.getRawParameterValue(ParamIDs::delayMod)->load();
    postParams.delayMix      = apvts.getRawParameterValue(ParamIDs::delayMix)->load();
    postParams.delayPingPong = apvts.getRawParameterValue(ParamIDs::delayPingPong)->load() > 0.5f;
    postParams.delayDucking  = apvts.getRawParameterValue(ParamIDs::delayDucking)->load();

    postParams.reverbOn         = !postBypassed && (apvts.getRawParameterValue(ParamIDs::reverbEnabled)->load() > 0.5f);
    postParams.reverbType       = (int)apvts.getRawParameterValue(ParamIDs::reverbType)->load();
    postParams.reverbDecay      = apvts.getRawParameterValue(ParamIDs::reverbDecay)->load();
    postParams.reverbPreDelayMs = apvts.getRawParameterValue(ParamIDs::reverbPreDelay)->load();
    postParams.reverbDamping    = apvts.getRawParameterValue(ParamIDs::reverbDamping)->load();
    postParams.reverbMod        = apvts.getRawParameterValue(ParamIDs::reverbMod)->load();
    postParams.reverbMix        = apvts.getRawParameterValue(ParamIDs::reverbMix)->load();
    postParams.reverbShimmer    = apvts.getRawParameterValue(ParamIDs::reverbShimmer)->load();

    postParams.chorusOn    = !postBypassed && (apvts.getRawParameterValue(ParamIDs::chorusEnabled)->load() > 0.5f);
    postParams.chorusMode  = (int)apvts.getRawParameterValue(ParamIDs::chorusMode)->load();
    postParams.chorusRate  = apvts.getRawParameterValue(ParamIDs::chorusRate)->load();
    postParams.chorusDepth = apvts.getRawParameterValue(ParamIDs::chorusDepth)->load();
    postParams.chorusTone  = apvts.getRawParameterValue(ParamIDs::chorusTone)->load();
    postParams.chorusMix   = apvts.getRawParameterValue(ParamIDs::chorusMix)->load();
    postParams.chorusWidth = apvts.getRawParameterValue(ParamIDs::chorusWidth)->load();

    postParams.doublerOn       = apvts.getRawParameterValue(ParamIDs::doublerEnabled)->load() > 0.5f;
    postParams.doublerSpreadMs = apvts.getRawParameterValue(ParamIDs::doublerSpread)->load();
    postParams.limiterOn       = false;
    postFxEngine.process(buffer, postParams);

    // 6. Output Gain + Limitador de Seguridad
    if (autoMatchScratchBuffer.getNumChannels() > 0 && autoMatchScratchBuffer.getNumSamples() > 0)
    {
        const int copyN = juce::jmin(numSamples, autoMatchScratchBuffer.getNumSamples());
        for (int ch = 0; ch < juce::jmin(numChannels, autoMatchScratchBuffer.getNumChannels()); ++ch)
            autoMatchScratchBuffer.copyFrom(ch, 0, buffer, ch, 0, copyN);
    }

    const float outGainDb = apvts.getRawParameterValue(ParamIDs::outputGain)->load();
    buffer.applyGain(juce::Decibels::decibelsToGain(outGainDb));

    if (apvts.getRawParameterValue(ParamIDs::limiterEnabled)->load() > 0.5f)
        postFxEngine.applyOutputLimiter(buffer);

    {
        float peakOut = buffer.getMagnitude(0, 0, numSamples);
        if (numChannels > 1)
            peakOut = juce::jmax(peakOut, buffer.getMagnitude(1, 0, numSamples));
        float prevOut = outputLevel.load(std::memory_order_relaxed);
        outputLevel.store(peakOut > prevOut ? peakOut : prevOut * 0.88f, std::memory_order_relaxed);
    }
}

void RioaudioProcessor::applyAutoMatchEq()
{
    auto suggested = GraphicEqEngine::computeGuitarBalanceCurve(autoMatchScratchBuffer, currentSampleRate);
    const juce::String* eqBandIds[9] = {
        &ParamIDs::eqBand0, &ParamIDs::eqBand1, &ParamIDs::eqBand2,
        &ParamIDs::eqBand3, &ParamIDs::eqBand4, &ParamIDs::eqBand5,
        &ParamIDs::eqBand6, &ParamIDs::eqBand7, &ParamIDs::eqBand8
    };
    for (int b = 0; b < 9; ++b)
    {
        if (auto* p = apvts.getParameter(*eqBandIds[b]))
            p->setValueNotifyingHost(p->convertTo0to1(suggested[(size_t)b]));
    }
}

void RioaudioProcessor::setIRFolder(const juce::File& folder)
{
    if (folder.isDirectory())
    {
        irFolder = folder;
        appProperties->setValue("irFolder", irFolder.getFullPathName());
        appProperties->saveIfNeeded();
        rescanIRFolder();
    }
}

juce::File RioaudioProcessor::findBundledFactoryIRsFolder() const
{
    auto exeFile = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
    juce::File searchDir = exeFile.getParentDirectory();

    for (int up = 0; up < 7 && searchDir.isDirectory(); ++up)
    {
        juce::File candidate = searchDir.getChildFile("Resources").getChildFile("FactoryIRs");
        if (candidate.isDirectory())
            return candidate;

        juce::File direct = searchDir.getChildFile("FactoryIRs");
        if (direct.isDirectory())
            return direct;

        searchDir = searchDir.getParentDirectory();
    }
    return {};
}

void RioaudioProcessor::rescanIRFolder()
{
    availableIRFiles.clear();

    // 1. IRs de serie (Resources/FactoryIRs y Resources/UserIRs)
    factoryIrFolder = findBundledFactoryIRsFolder();
    if (factoryIrFolder.isDirectory())
    {
        auto factoryFiles = factoryIrFolder.findChildFiles(juce::File::findFiles, true, "*.wav");
        factoryFiles.sort();
        for (const auto& f : factoryFiles)
            availableIRFiles.addIfNotAlreadyThere(f);
    }

    auto exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    for (int up = 0; up < 7 && exeDir.isDirectory(); ++up)
    {
        juce::File bundledUserIrs = exeDir.getChildFile("Resources").getChildFile("UserIRs");
        if (bundledUserIrs.isDirectory())
        {
            auto bundledUserWavs = bundledUserIrs.findChildFiles(juce::File::findFiles, true, "*.wav");
            bundledUserWavs.sort();
            for (const auto& f : bundledUserWavs)
                availableIRFiles.addIfNotAlreadyThere(f);
            break;
        }
        exeDir = exeDir.getParentDirectory();
    }

    // 2. IRs de usuario (Documents/Rioaudio_IRs o carpeta elegida)
    if (irFolder.isDirectory())
    {
        auto userFiles = irFolder.findChildFiles(juce::File::findFiles, true, "*.wav");
        userFiles.sort();
        for (const auto& f : userFiles)
            availableIRFiles.addIfNotAlreadyThere(f);
    }
}

void RioaudioProcessor::ensureDefaultIRLoaded()
{
    if (!irLoader.isLoadedA() && availableIRFiles.size() > 0)
    {
        loadIRSlotA(availableIRFiles.getFirst());
    }
}

juce::File RioaudioProcessor::findBundledPresetsFolder() const
{
    auto exeFile = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
    juce::File searchDir = exeFile.getParentDirectory();

    for (int up = 0; up < 7 && searchDir.isDirectory(); ++up)
    {
        juce::File candidate = searchDir.getChildFile("Presets");
        if (candidate.isDirectory())
            return candidate;

        juce::File resourcesSub = searchDir.getChildFile("Resources").getChildFile("Presets");
        if (resourcesSub.isDirectory())
            return resourcesSub;

        searchDir = searchDir.getParentDirectory();
    }

    return {};
}

void RioaudioProcessor::ensureFactoryPresetsInstalled()
{
    const bool alreadyInstalled = appProperties->getBoolValue("factoryPresetsV070Installed", false);
    if (alreadyInstalled && presetsFolder.findChildFiles(juce::File::findFiles, true, "*.rio").size() > 0)
        return;

    juce::File bundledDir = findBundledPresetsFolder();
    if (bundledDir.isDirectory())
    {
        auto bundledFiles = bundledDir.findChildFiles(juce::File::findFiles, true, "*.rio");
        for (const auto& srcFile : bundledFiles)
        {
            juce::String relPath = srcFile.getRelativePathFrom(bundledDir);
            juce::File destFile = presetsFolder.getChildFile(relPath);
            destFile.getParentDirectory().createDirectory();
            if (!destFile.existsAsFile())
                srcFile.copyFileTo(destFile);
        }
    }

    const char* folders[] = { "Cleans", "Crunch", "Rock", "Metal", "Bass" };
    for (auto* folderName : folders)
        presetsFolder.getChildFile(folderName).createDirectory();

    appProperties->setValue("factoryPresetsV070Installed", true);
    appProperties->saveIfNeeded();
}

juce::Array<juce::File> RioaudioProcessor::getAvailablePresets() const
{
    juce::Array<juce::File> files;
    if (presetsFolder.isDirectory())
    {
        files = presetsFolder.findChildFiles(juce::File::findFiles, true, "*.rio");
        files.sort();
    }
    return files;
}

void RioaudioProcessor::savePresetToFile(const juce::File& file)
{
    auto state = apvts.copyState();
    state.setProperty("irPathA", irLoader.getCurrentFileA().getFullPathName(), nullptr);
    state.setProperty("irPathB", irLoader.getCurrentFileB().getFullPathName(), nullptr);
    state.setProperty("presetName", file.getFileNameWithoutExtension(), nullptr);
    if (std::unique_ptr<juce::XmlElement> xml = state.createXml())
    {
        xml->writeTo(file);
        currentPresetName = file.getFileNameWithoutExtension();
    }
}

void RioaudioProcessor::loadPresetFromFile(const juce::File& file)
{
    if (!file.existsAsFile())
        return;

    if (std::unique_ptr<juce::XmlElement> xml = juce::XmlDocument::parse(file))
    {
        if (xml->hasTagName(apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml(*xml);
            apvts.replaceState(tree);
            juce::File fileA(tree.getProperty("irPathA").toString());
            juce::File fileB(tree.getProperty("irPathB").toString());
            if (fileA.existsAsFile()) loadIRSlotA(fileA);
            else ensureDefaultIRLoaded();
            if (fileB.existsAsFile()) loadIRSlotB(fileB);
            currentPresetName = file.getFileNameWithoutExtension();
        }
    }
}

void RioaudioProcessor::deletePresetFile(const juce::File& file)
{
    if (file.existsAsFile())
    {
        file.deleteFile();
        currentPresetName = "Default Crunch";
    }
}

void RioaudioProcessor::loadIRSlotA(const juce::File& file) { irLoader.loadIR_A(file); }
void RioaudioProcessor::loadIRSlotB(const juce::File& file) { irLoader.loadIR_B(file); }

juce::String RioaudioProcessor::getCurrentIRNameA() const
{
    return irLoader.isLoadedA() ? irLoader.getCurrentFileA().getFileNameWithoutExtension() : "Sin IR (A)";
}

juce::String RioaudioProcessor::getCurrentIRNameB() const
{
    return irLoader.isLoadedB() ? irLoader.getCurrentFileB().getFileNameWithoutExtension() : "Sin IR (B)";
}

void RioaudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("irPathA", irLoader.getCurrentFileA().getFullPathName(), nullptr);
    state.setProperty("irPathB", irLoader.getCurrentFileB().getFullPathName(), nullptr);
    state.setProperty("presetName", currentPresetName, nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void RioaudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml(*xmlState);
        apvts.replaceState(tree);

        auto pName = tree.getProperty("presetName").toString();
        if (pName.isNotEmpty())
            currentPresetName = pName;

        juce::File fileA(tree.getProperty("irPathA").toString());
        juce::File fileB(tree.getProperty("irPathB").toString());
        if (fileA.existsAsFile()) loadIRSlotA(fileA);
        else ensureDefaultIRLoaded();
        if (fileB.existsAsFile()) loadIRSlotB(fileB);
    }
}

juce::AudioProcessorEditor* RioaudioProcessor::createEditor()
{
    return new RioaudioEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RioaudioProcessor();
}
