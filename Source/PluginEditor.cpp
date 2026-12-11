#include "PluginEditor.h"
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

RioaudioEditor::RioaudioEditor(RioaudioProcessor& p)
    : AudioProcessorEditor(&p),
      processor(p),
      preFxView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); }),
      ampView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); }),
      cabIrView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); }),
      graphicEqView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); }),
      postFxView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); }),
      tunerOverlay(
          [this] { return processor.getDetectedPitchHz(); },
          [this] { return processor.getInputLevel(); },
          [this] { tunerOverlay.setVisible(false); tunerBtn.setToggleState(false, juce::dontSendNotification); })
{
    setLookAndFeel(&lnf);

    const juce::String bypassIds[] = {
        ParamIDs::preFxBypass, ParamIDs::ampBypass, ParamIDs::irBypass,
        ParamIDs::eqEnabled, ParamIDs::postFxBypass, ParamIDs::globalBypass
    };
    for (const auto& id : bypassIds)
        processor.apvts.addParameterListener(id, this);

    boundsConstrainer.setFixedAspectRatio((double)baseWidth / (double)baseHeight);
    boundsConstrainer.setMinimumSize(825, 510);
    boundsConstrainer.setMaximumSize(2200, 1360);
    setConstrainer(&boundsConstrainer);
    setResizable(true, true);
    setSize(baseWidth, baseHeight);

    resizerCorner = std::make_unique<juce::ResizableCornerComponent>(this, &boundsConstrainer);
    addAndMakeVisible(resizerCorner.get());

    // Fila superior: 5 pestanas con simbolos (clic = cambiar vista, doble clic = bypass de bloque)
    for (int i = 0; i < 5; ++i)
    {
        tabButtons[i].setClickingTogglesState(false);
        tabButtons[i].onSingleClick = [this, i] { setActiveTab(i); };
        tabButtons[i].onDoubleClickAction = [this, i] { toggleModuleBypassByTab(i); };
        addAndMakeVisible(tabButtons[i]);
    }

    // Historial Deshacer / Rehacer (Ctrl+Z / Ctrl+Y o flechas)
    undoBtn.setTooltip("Deshacer cambio (Ctrl+Z)");
    redoBtn.setTooltip("Rehacer cambio (Ctrl+Y / Ctrl+Shift+Z)");
    undoBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1e293b));
    redoBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1e293b));
    undoBtn.onClick = [this] { performUndo(); };
    redoBtn.onClick = [this] { performRedo(); };
    addAndMakeVisible(undoBtn);
    addAndMakeVisible(redoBtn);
    undoStack.push_back(processor.apvts.copyState());
    syncUndoRedoButtons();

    // Comparador A/B + Bypass Global
    slotABtn.setClickingTogglesState(false);
    slotBBtn.setClickingTogglesState(false);
    slotABtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff0284c7));
    slotBBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffa855f7));
    slotABtn.setToggleState(true, juce::dontSendNotification);
    slotBBtn.setToggleState(false, juce::dontSendNotification);
    slotABtn.onClick = [this] { switchABSlot(0); };
    slotBBtn.onClick = [this] { switchABSlot(1); };
    addAndMakeVisible(slotABtn);
    addAndMakeVisible(slotBBtn);

    stateSlotA = processor.apvts.copyState();
    stateSlotB = processor.apvts.copyState();

    globalBypassBtn.setClickingTogglesState(true);
    globalBypassBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff141926));
    globalBypassBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffef4444));
    globalBypassBtn.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    addAndMakeVisible(globalBypassBtn);
    globalBypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, ParamIDs::globalBypass, globalBypassBtn);

    osLabel.setText("OS", juce::dontSendNotification);
    osLabel.setJustificationType(juce::Justification::centredRight);
    osLabel.setColour(juce::Label::textColourId, juce::Colour(0xffcbd5e1));
    addAndMakeVisible(osLabel);

    osCombo.addItemList({ "2x", "4x", "8x" }, 1);
    osCombo.setScrollWheelEnabled(true);
    addAndMakeVisible(osCombo);
    osAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.apvts, ParamIDs::oversampleMode, osCombo);

    // Barra superior (INPUT | GATE | INPUT MODE | PRESET BAR | DOUBLER | OUTPUT)
    auto setupHeaderTitle = [this](juce::Label& l, const juce::String& txt, juce::Justification just = juce::Justification::centred)
    {
        l.setText(txt, juce::dontSendNotification);
        l.setJustificationType(just);
        l.setColour(juce::Label::textColourId, juce::Colour(0xffe2e8f0));
        addAndMakeVisible(l);
    };

    setupHeaderTitle(inputHeaderLabel,     "INPUT");
    setupHeaderTitle(gateHeaderLabel,      "GATE", juce::Justification::centredRight);
    setupHeaderTitle(inputModeHeaderLabel, "INPUT MODE");
    setupHeaderTitle(doublerHeaderLabel,   "DOUBLER", juce::Justification::centredRight);
    setupHeaderTitle(outputHeaderLabel,    "OUTPUT");

    // INPUT y OUTPUT conservan lectura fija sin recuadro; GATE y DOUBLER muestran valor vivo en barra inferior
    auto setupHeaderKnob = [this](juce::Slider& s, const juce::String& suffix, juce::Colour accent, bool showFixedText)
    {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        if (showFixedText)
            s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 58, 14);
        else
            s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        s.setTextValueSuffix(suffix);
        s.setScrollWheelEnabled(true);
        s.setColour(juce::Slider::rotarySliderFillColourId, accent);
        s.setColour(juce::Slider::thumbColourId, juce::Colour(0xff232732));
        s.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xffe2e8f0));
        addAndMakeVisible(s);
    };

    setupHeaderKnob(inputSlider,         " dB", juce::Colour(0xff38bdf8), true);
    setupHeaderKnob(gateThreshSlider,    " dB", juce::Colour(0xff38bdf8), false);
    setupHeaderKnob(doublerSpreadSlider, " ms", juce::Colour(0xffa855f7), false);
    setupHeaderKnob(outputSlider,        " dB", juce::Colour(0xff38bdf8), true);

    addAndMakeVisible(gateToggle);
    addAndMakeVisible(doublerToggle);

    inputAtt         = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::inputGain, inputSlider);
    gateThreshAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::gateThreshold, gateThreshSlider);
    gateOnAtt        = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, ParamIDs::gateEnabled, gateToggle);
    doublerSpreadAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::doublerSpread, doublerSpreadSlider);
    doublerOnAtt     = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, ParamIDs::doublerEnabled, doublerToggle);
    outputAtt        = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::outputGain, outputSlider);

    auto syncInputModeUI = [this](bool isStereo)
    {
        inputModeBtn.setButtonText(isStereo ? "STEREO" : "MONO");
        inputModeBtn.setToggleState(isStereo, juce::dontSendNotification);
    };
    inputModeBtn.setClickingTogglesState(false);
    inputModeBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1e293b));
    inputModeBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff0284c7));
    inputModeBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe2e8f0));
    inputModeBtn.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    inputModeBtn.onClick = [this, syncInputModeUI]
    {
        const bool currentStereo = processor.apvts.getRawParameterValue(ParamIDs::inputStereo)->load() > 0.5f;
        const bool nextStereo = !currentStereo;
        if (auto* p = processor.apvts.getParameter(ParamIDs::inputStereo))
            p->setValueNotifyingHost(nextStereo ? 1.0f : 0.0f);
        syncInputModeUI(nextStereo);
        repaint();
    };
    addAndMakeVisible(inputModeBtn);
    syncInputModeUI(processor.apvts.getRawParameterValue(ParamIDs::inputStereo)->load() > 0.5f);

    auto styleMiniActionBtn = [this](juce::TextButton& b, bool primary = false)
    {
        b.setColour(juce::TextButton::buttonColourId, primary ? juce::Colour(0xff1e293b) : juce::Colour(0xff141926));
        b.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe2e8f0));
        addAndMakeVisible(b);
    };
    styleMiniActionBtn(prevPresetBtn);
    styleMiniActionBtn(nextPresetBtn);
    styleMiniActionBtn(savePresetBtn, true);
    styleMiniActionBtn(presetMenuBtn);

    presetCombo.setScrollWheelEnabled(true);
    addAndMakeVisible(presetCombo);

    presetCombo.onChange = [this, syncInputModeUI]
    {
        int id = presetCombo.getSelectedId();
        if (id >= 2 && (id - 2) < presetFiles.size())
        {
            processor.loadPresetFromFile(presetFiles.getReference(id - 2));
            syncInputModeUI(processor.apvts.getRawParameterValue(ParamIDs::inputStereo)->load() > 0.5f);
            undoStack.clear();
            redoStack.clear();
            undoStack.push_back(processor.apvts.copyState());
            syncUndoRedoButtons();
            refreshCabIRView();
            syncTabBypassVisuals();
        }
    };

    prevPresetBtn.onClick = [this]
    {
        int count = presetCombo.getNumItems();
        if (count <= 1) return;
        int next = presetCombo.getSelectedItemIndex() - 1;
        if (next < 1) next = count - 1;
        presetCombo.setSelectedItemIndex(next, juce::sendNotificationSync);
    };

    nextPresetBtn.onClick = [this]
    {
        int count = presetCombo.getNumItems();
        if (count <= 1) return;
        int next = presetCombo.getSelectedItemIndex() + 1;
        if (next >= count) next = 1;
        presetCombo.setSelectedItemIndex(next, juce::sendNotificationSync);
    };

    savePresetBtn.onClick = [this] { overwriteCurrentPreset(); };
    presetMenuBtn.onClick = [this]
    {
        juce::PopupMenu menu;
        menu.addItem(1, "Guardar como (.rio)...");
        menu.addItem(2, "Eliminar preset actual", presetCombo.getSelectedId() >= 2);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&presetMenuBtn),
            [this](int result)
            {
                if (result == 1)
                    savePresetDialog();
                else if (result == 2)
                    deleteCurrentPreset();
            });
    };
    refreshPresetsCombo();

    // Modulos centrales
    addAndMakeVisible(preFxView);
    ampView.onFlatApplied = [this] { recordUndoSnapshot(); };
    addAndMakeVisible(ampView);
    addAndMakeVisible(cabIrView);
    addAndMakeVisible(graphicEqView);
    graphicEqView.onAutoMatchRequested = [this]
    {
        processor.applyAutoMatchEq();
        setHoverDescription("AUTO-MATCH aplicado: curva equilibrada de guitarra calculada sobre tu senal.");
    };
    addAndMakeVisible(postFxView);

    cabIrView.onChooseFolder = [this]
    {
        folderChooser = std::make_unique<juce::FileChooser>("Selecciona tu carpeta de IRs (.wav)", processor.getIRFolder());
        folderChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
            [this](const juce::FileChooser& fc)
            {
                auto dir = fc.getResult();
                if (dir.isDirectory())
                {
                    processor.setIRFolder(dir);
                    refreshCabIRView();
                }
            });
    };

    cabIrView.onRescanFolder = [this]
    {
        processor.rescanIRFolder();
        refreshCabIRView();
    };

    cabIrView.onIRFileChosen = [this](int slotIndex, const juce::File& file)
    {
        if (slotIndex == 0)
        {
            processor.loadIRSlotA(file);
            cabIrView.updateSlotInfo(0, processor.getIRSlotInfoA(), processor.getCurrentIRNameA());
        }
        else if (slotIndex == 1)
        {
            processor.loadIRSlotB(file);
            cabIrView.updateSlotInfo(1, processor.getIRSlotInfoB(), processor.getCurrentIRNameB());
        }
    };

    cabIrView.onSlotsSwapped = [this]
    {
        const auto fA = processor.getIRSlotInfoA().loaded ? processor.getCurrentIRNameA() : juce::String();
        const auto fB = processor.getIRSlotInfoB().loaded ? processor.getCurrentIRNameB() : juce::String();
        juce::Array<juce::File> all = processor.getAvailableIRFiles();
        juce::File resolvedA, resolvedB;
        for (const auto& f : all)
        {
            if (fA.isNotEmpty() && f.getFileNameWithoutExtension() == fA) resolvedA = f;
            if (fB.isNotEmpty() && f.getFileNameWithoutExtension() == fB) resolvedB = f;
        }
        processor.loadIRSlotA(resolvedB);
        processor.loadIRSlotB(resolvedA);
        refreshCabIRView();
    };

    tunerBtn.setClickingTogglesState(true);
    tunerBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff22c55e));
    tunerBtn.setColour(juce::TextButton::textColourOnId, juce::Colour(0xff0f172a));
    tunerBtn.onClick = [this]
    {
        bool show = tunerBtn.getToggleState();
        tunerOverlay.setVisible(show);
        if (show)
            tunerOverlay.toFront(true);
    };
    addAndMakeVisible(tunerBtn);

    addAndMakeVisible(audioSettingsBtn);
    audioSettingsBtn.onClick = [this] { openAudioSettingsIfStandalone(); };

    limiterBtn.setClickingTogglesState(true);
    limiterBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff0284c7));
    limiterBtn.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    addAndMakeVisible(limiterBtn);
    limiterOnAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, ParamIDs::limiterEnabled, limiterBtn);

    helpDescriptionLabel.setJustificationType(juce::Justification::centredLeft);
    helpDescriptionLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(helpDescriptionLabel);
    setHoverDescription({});

    addChildComponent(tunerOverlay);

    installGlobalHoverHelp();
    refreshCabIRView();
    syncTabBypassVisuals();
    setActiveTab(1);
    startTimerHz(25);
}

RioaudioEditor::~RioaudioEditor()
{
    stopTimer();
    const juce::String bypassIds[] = {
        ParamIDs::preFxBypass, ParamIDs::ampBypass, ParamIDs::irBypass,
        ParamIDs::eqEnabled, ParamIDs::postFxBypass, ParamIDs::globalBypass
    };
    for (const auto& id : bypassIds)
        processor.apvts.removeParameterListener(id, this);
    setLookAndFeel(nullptr);
}

void RioaudioEditor::parameterChanged(const juce::String&, float)
{
    juce::MessageManager::callAsync([this] { syncTabBypassVisuals(); });
}

void RioaudioEditor::syncTabBypassVisuals()
{
    tabButtons[0].setModuleBypassed(processor.apvts.getRawParameterValue(ParamIDs::preFxBypass)->load() > 0.5f);
    tabButtons[1].setModuleBypassed(processor.apvts.getRawParameterValue(ParamIDs::ampBypass)->load() > 0.5f);
    tabButtons[2].setModuleBypassed(processor.apvts.getRawParameterValue(ParamIDs::irBypass)->load() > 0.5f);
    tabButtons[3].setModuleBypassed(processor.apvts.getRawParameterValue(ParamIDs::eqEnabled)->load() < 0.5f);
    tabButtons[4].setModuleBypassed(processor.apvts.getRawParameterValue(ParamIDs::postFxBypass)->load() > 0.5f);
}

void RioaudioEditor::toggleModuleBypassByTab(int index)
{
    const char* names[5] = { "PRE FX", "AMPS", "CAB / IR", "EQ 9-BAND", "POST FX" };
    bool nowBypassed = false;

    auto toggleBoolParam = [this](const juce::String& id) -> bool
    {
        if (auto* p = processor.apvts.getParameter(id))
        {
            const bool cur = processor.apvts.getRawParameterValue(id)->load() > 0.5f;
            const bool next = !cur;
            p->setValueNotifyingHost(next ? 1.0f : 0.0f);
            return next;
        }
        return false;
    };

    switch (index)
    {
        case 0: nowBypassed = toggleBoolParam(ParamIDs::preFxBypass); break;
        case 1: nowBypassed = toggleBoolParam(ParamIDs::ampBypass); break;
        case 2: nowBypassed = toggleBoolParam(ParamIDs::irBypass); break;
        case 3: nowBypassed = !toggleBoolParam(ParamIDs::eqEnabled); break;
        case 4: nowBypassed = toggleBoolParam(ParamIDs::postFxBypass); break;
        default: break;
    }

    syncTabBypassVisuals();
    setHoverDescription(juce::String(names[index]) + (nowBypassed ? " [BYPASSED]" : " [ACTIVO]"));
}

void RioaudioEditor::switchABSlot(int targetSlot)
{
    if (targetSlot == activeABSlot)
        return;

    if (activeABSlot == 0)
        stateSlotA = processor.apvts.copyState();
    else
        stateSlotB = processor.apvts.copyState();

    activeABSlot = targetSlot;
    slotABtn.setToggleState(activeABSlot == 0, juce::dontSendNotification);
    slotBBtn.setToggleState(activeABSlot == 1, juce::dontSendNotification);

    const auto& nextTree = (activeABSlot == 0) ? stateSlotA : stateSlotB;
    if (nextTree.isValid())
        processor.apvts.replaceState(nextTree.createCopy());

    undoStack.clear();
    redoStack.clear();
    undoStack.push_back(processor.apvts.copyState());
    syncUndoRedoButtons();
    syncTabBypassVisuals();
    setHoverDescription(activeABSlot == 0 ? "Comparador A/B: Banco A activo" : "Comparador A/B: Banco B activo");
}

void RioaudioEditor::timerCallback()
{
    float inL = processor.getInputLevel();
    float outL = processor.getOutputLevel();
    if (std::abs(inL - meterIn) > 0.005f || std::abs(outL - meterOut) > 0.005f)
    {
        meterIn = inL;
        meterOut = outL;
        const float scale = (float)getWidth() / (float)baseWidth;
        repaint(0, 0, getWidth(), juce::roundToInt(132.0f * scale));
    }

    ampView.setInputDriveLevel(processor.getPreAmpLevel());
    preFxView.setGainReductionDb(processor.getCompressorGainReductionDb());
    if (!applyingHistoryState)
    {
        const juce::uint32 now = juce::Time::getMillisecondCounter();
        if (now - lastSnapshotMs >= 350)
        {
            auto cur = processor.apvts.copyState();
            if (undoStack.empty() || !undoStack.back().isEquivalentTo(cur))
            {
                undoStack.push_back(cur.createCopy());
                if (undoStack.size() > 60)
                    undoStack.erase(undoStack.begin());
                redoStack.clear();
                lastSnapshotMs = now;
                syncUndoRedoButtons();
            }
        }
    }

    const bool st = processor.apvts.getRawParameterValue(ParamIDs::inputStereo)->load() > 0.5f;
    if (inputModeBtn.getToggleState() != st)
    {
        inputModeBtn.setToggleState(st, juce::dontSendNotification);
        inputModeBtn.setButtonText(st ? "STEREO" : "MONO");
    }
}

void RioaudioEditor::recordUndoSnapshot()
{
    if (applyingHistoryState)
        return;
    auto cur = processor.apvts.copyState();
    if (undoStack.empty() || !undoStack.back().isEquivalentTo(cur))
    {
        undoStack.push_back(cur.createCopy());
        if (undoStack.size() > 60)
            undoStack.erase(undoStack.begin());
        redoStack.clear();
        syncUndoRedoButtons();
    }
}

void RioaudioEditor::performUndo()
{
    if (undoStack.size() <= 1)
        return;
    auto current = undoStack.back().createCopy();
    undoStack.pop_back();
    redoStack.push_back(current);
    if (redoStack.size() > 60)
        redoStack.erase(redoStack.begin());

    applyingHistoryState = true;
    processor.apvts.replaceState(undoStack.back().createCopy());
    applyingHistoryState = false;
    syncTabBypassVisuals();
    syncUndoRedoButtons();
    setHoverDescription("Deshacer (Ctrl+Z)");
}

void RioaudioEditor::performRedo()
{
    if (redoStack.empty())
        return;
    auto target = redoStack.back().createCopy();
    redoStack.pop_back();
    undoStack.push_back(target.createCopy());

    applyingHistoryState = true;
    processor.apvts.replaceState(target);
    applyingHistoryState = false;
    syncTabBypassVisuals();
    syncUndoRedoButtons();
    setHoverDescription("Rehacer (Ctrl+Y)");
}

void RioaudioEditor::syncUndoRedoButtons()
{
    undoBtn.setEnabled(undoStack.size() > 1);
    redoBtn.setEnabled(!redoStack.empty());
}

bool RioaudioEditor::keyPressed(const juce::KeyPress& key)
{
    if (key.getModifiers().isCommandDown())
    {
        if (key.getTextCharacter() == 'z' || key.getKeyCode() == 'Z')
        {
            if (key.getModifiers().isShiftDown())
                performRedo();
            else
                performUndo();
            return true;
        }
        if (key.getTextCharacter() == 'y' || key.getKeyCode() == 'Y')
        {
            performRedo();
            return true;
        }
    }
    return false;
}

void RioaudioEditor::setHoverDescription(const juce::String& text)
{
    if (text.isEmpty())
    {
        const bool isBypassed = processor.apvts.getRawParameterValue(ParamIDs::globalBypass)->load() > 0.5f;
        if (isBypassed)
            helpDescriptionLabel.setText("RIOAUDIO  |  [GLOBAL BYPASS ACTIVO] Senal limpia directa.", juce::dontSendNotification);
        else
            helpDescriptionLabel.setText("RIOAUDIO  |  Clic en pestana para ver modulo | Doble clic para activar/desactivar.", juce::dontSendNotification);
    }
    else
    {
        helpDescriptionLabel.setText(text, juce::dontSendNotification);
    }
}

void RioaudioEditor::installGlobalHoverHelp()
{
    auto addHelp = [this](juce::Component& c, const juce::String& desc, juce::Slider* s = nullptr)
    {
        auto b = std::make_unique<HoverHelpBinder>([this](const juce::String& str) { setHoverDescription(str); }, desc, s);
        c.addMouseListener(b.get(), true);
        helpBinders.push_back(std::move(b));
    };

    addHelp(tabButtons[0], "PRE FX: Clic para abrir pedales previos | Doble clic para activar/desactivar el modulo entero.");
    addHelp(tabButtons[1], "AMPS: Clic para abrir amplificadores | Doble clic para activar/desactivar el bloque de ampli.");
    addHelp(tabButtons[2], "CAB / IR: Clic para abrir cabinas | Doble clic para activar/desactivar la simulacion de altavoz.");
    addHelp(tabButtons[3], "EQ 9-BAND: Clic para abrir ecualizador | Doble clic para activar/desactivar el modulo EQ.");
    addHelp(tabButtons[4], "POST FX: Clic para abrir efectos | Doble clic para activar/desactivar Delay, Reverb y Chorus.");

    addHelp(slotABtn,        "Comparador A: Carga o edita el banco de sonido A.");
    addHelp(slotBBtn,        "Comparador B: Alterna al banco B para comparar dos ajustes al instante.");
    addHelp(globalBypassBtn, "BYPASS GLOBAL: Desactiva todo el procesamiento del plugin para comparar con la guitarra limpia.");

    addHelp(inputSlider,         "INPUT: Ganancia de entrada antes de entrar al procesamiento.", &inputSlider);
    addHelp(gateThreshSlider,    "GATE THRESH: Umbral de puerta de ruido inteligente.", &gateThreshSlider);
    addHelp(gateToggle,          "GATE ON/OFF: Activa o desactiva la puerta de ruido desde la barra superior.");
    addHelp(inputModeBtn,        "INPUT MODE: Alterna entre STEREO y MONO.");
    addHelp(prevPresetBtn,       "Preset anterior: Carga el preset anterior de la lista.");
    addHelp(nextPresetBtn,       "Preset siguiente: Carga el siguiente preset de la lista.");
    addHelp(savePresetBtn,       "SAVE: Sobrescribe el preset actual con los cambios realizados.");
    addHelp(presetMenuBtn,       "Mas opciones de preset: Guardar como (.rio) o eliminar el preset actual.");
    addHelp(presetCombo,         "Presets: Selecciona tus sonidos guardados en Documentos/Rioaudio_Presets.");
    addHelp(doublerToggle,       "DOUBLER ON/OFF: Activa el duplicador estereo.");
    addHelp(doublerSpreadSlider, "DOUBLER SPREAD: Micro-retardo estereo (1 a 25 ms).", &doublerSpreadSlider);
    addHelp(outputSlider,        "OUTPUT: Nivel general de salida de Rioaudio.", &outputSlider);
    addHelp(osCombo,             "OVERSAMPLING: Elige 2x para baja latencia o 4x / 8x para maxima definicion.");
    addHelp(tunerBtn,            "TUNER: Abre o cierra el afinador cromatico en tiempo real.");
    addHelp(audioSettingsBtn,    "Audio Settings: Configuracion de tarjeta de audio y buffer en Standalone.");
    addHelp(limiterBtn,          "LIMITER: Limitador transparente de seguridad (-0.3 dBFS) en la salida.");
}

void RioaudioEditor::refreshPresetsCombo()
{
    presetFiles = processor.getAvailablePresets();
    presetCombo.clear(juce::dontSendNotification);
    presetCombo.addItem(processor.getCurrentPresetName(), 1);

    auto baseDir = processor.getPresetsFolder();
    int id = 2;
    int selectedId = 1;
    for (const auto& f : presetFiles)
    {
        juce::String rel = f.getRelativePathFrom(baseDir);
        juce::String label = rel.replaceCharacter('\\', '/');
        if (label.endsWithIgnoreCase(".rio"))
            label = label.dropLastCharacters(4);

        auto cleanName = f.getFileNameWithoutExtension();
        presetCombo.addItem(label, id);
        if (label == processor.getCurrentPresetName() || cleanName == processor.getCurrentPresetName())
            selectedId = id;
        ++id;
    }
    presetCombo.setSelectedId(selectedId, juce::dontSendNotification);
}

void RioaudioEditor::overwriteCurrentPreset()
{
    int id = presetCombo.getSelectedId();
    if (id >= 2 && (id - 2) < presetFiles.size())
    {
        processor.savePresetToFile(presetFiles.getReference(id - 2));
        setHoverDescription("Preset guardado: " + processor.getCurrentPresetName());
    }
    else
    {
        savePresetDialog();
    }
}

void RioaudioEditor::deleteCurrentPreset()
{
    int id = presetCombo.getSelectedId();
    if (id >= 2 && (id - 2) < presetFiles.size())
    {
        processor.deletePresetFile(presetFiles.getReference(id - 2));
        refreshPresetsCombo();
        setHoverDescription("Preset eliminado.");
    }
}

void RioaudioEditor::savePresetDialog()
{
    presetChooser = std::make_unique<juce::FileChooser>(
        "Guardar Preset de Rioaudio (.rio)",
        processor.getPresetsFolder().getChildFile("Rock").getChildFile("MiPreset.rio"),
        "*.rio");

    presetChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file != juce::File())
            {
                auto target = file.withFileExtension(".rio");
                target.getParentDirectory().createDirectory();
                processor.savePresetToFile(target);
                refreshPresetsCombo();
            }
        });
}

void RioaudioEditor::setActiveTab(int index)
{
    activeTab = index;
    for (int i = 0; i < 5; ++i)
        tabButtons[i].setToggleState(i == activeTab, juce::dontSendNotification);

    preFxView.setVisible(activeTab == 0);
    ampView.setVisible(activeTab == 1);
    cabIrView.setVisible(activeTab == 2);
    graphicEqView.setVisible(activeTab == 3);
    postFxView.setVisible(activeTab == 4);

    repaint();
}

void RioaudioEditor::refreshCabIRView()
{
    cabIrView.updateFromProcessor(
        processor.getIRFolder(),
        processor.getAvailableIRFiles(),
        processor.getCurrentIRNameA(),
        processor.getCurrentIRNameB(),
        processor.getIRSlotInfoA(),
        processor.getIRSlotInfoB()
    );
}

void RioaudioEditor::openAudioSettingsIfStandalone()
{
    if (auto* holder = juce::StandalonePluginHolder::getInstance())
        holder->showAudioSettingsDialog();
    else
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon,
            "Ajustes de Audio",
            "En modo VST3, la tarjeta de sonido y el Sample Rate los gestiona tu DAW.");
}

void RioaudioEditor::paint(juce::Graphics& g)
{
    const float scale = (float)getWidth() / (float)baseWidth;
    SuiteLookAndFeel::drawPluginBackground(g, getLocalBounds());

    const int row1H = juce::roundToInt(48.0f * scale);
    const int topH  = juce::roundToInt(136.0f * scale);

    g.setColour(juce::Colour(0xff090c14).withAlpha(0.88f));
    g.fillRect(0, 0, getWidth(), row1H);
    g.setColour(juce::Colours::white.withAlpha(0.12f));
    g.fillRect(0, row1H - 1, getWidth(), 1);

    g.setColour(juce::Colour(0xff10141f).withAlpha(0.84f));
    g.fillRect(0, row1H, getWidth(), topH - row1H);
    g.setColour(juce::Colours::white.withAlpha(0.20f));
    g.fillRect(0, topH - 1, getWidth(), 1);

    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(17.0f * scale, juce::Font::bold));
    g.drawText("RIOAUDIO", juce::roundToInt(18.0f * scale), juce::roundToInt(7.0f * scale),
               juce::roundToInt(118.0f * scale), juce::roundToInt(26.0f * scale), juce::Justification::left);

    auto drawSep = [&](float x)
    {
        g.setColour(juce::Colours::white.withAlpha(0.14f));
        g.fillRect(x, (float)row1H + 10.0f * scale, 1.0f, (float)(topH - row1H) - 20.0f * scale);
    };
    drawSep(118.0f * scale);
    drawSep(236.0f * scale);
    drawSep(348.0f * scale);
    drawSep((float)getWidth() - 236.0f * scale);
    drawSep((float)getWidth() - 118.0f * scale);

    auto drawCompressorMeter = [&](float x, float y, float w, float h, float level)
    {
        g.setColour(juce::Colour(0xff070a12));
        g.fillRoundedRectangle(x, y, w, h, 3.0f * scale);
        g.setColour(juce::Colours::white.withAlpha(0.18f));
        g.drawRoundedRectangle(x, y, w, h, 3.0f * scale, 1.0f);

        float db = juce::Decibels::gainToDecibels(juce::jmax(level, 1e-5f), -60.0f);
        float norm = juce::jlimit(0.0f, 1.0f, (db + 48.0f) / 48.0f);

        const int numSegs = 14;
        const float pad = 2.0f * scale;
        const float gap = 1.5f * scale;
        const float innerH = h - pad * 2.0f;
        const float segH = (innerH - gap * (numSegs - 1)) / (float)numSegs;
        const float segW = w - pad * 2.0f;

        for (int i = 0; i < numSegs; ++i)
        {
            float frac = (float)(i + 1) / (float)numSegs;
            bool lit = norm >= (frac - (0.5f / (float)numSegs));

            juce::Colour segCol = (i >= 12) ? juce::Colour(0xffef4444)
                                : (i >= 9)  ? juce::Colour(0xfff59e0b)
                                            : juce::Colour(0xff22c55e);

            float sy = y + h - pad - (i + 1) * segH - i * gap;
            g.setColour(lit ? segCol : segCol.darker(2.8f).withAlpha(0.45f));
            g.fillRoundedRectangle(x + pad, sy, segW, segH, 1.2f * scale);
        }
    };

    const float meterY = (float)row1H + 9.0f * scale;
    const float meterH = (float)(topH - row1H) - 18.0f * scale;
    drawCompressorMeter(14.0f * scale, meterY, 9.0f * scale, meterH, meterIn);
    drawCompressorMeter((float)getWidth() - 23.0f * scale, meterY, 9.0f * scale, meterH, meterOut);

    const int bottomH = juce::roundToInt(42.0f * scale);
    auto bottomRect = juce::Rectangle<int>(0, getHeight() - bottomH, getWidth(), bottomH);
    g.setColour(juce::Colour(0xff0b0e17).withAlpha(0.88f));
    g.fillRect(bottomRect);
    g.setColour(juce::Colours::white.withAlpha(0.22f));
    g.fillRect(0, getHeight() - bottomH, getWidth(), 1);
}

void RioaudioEditor::resized()
{
    const float s = (float)getWidth() / (float)baseWidth;
    auto S = [s](float v) { return juce::roundToInt(v * s); };

    const int row1H = S(48.0f);
    const int topH  = S(136.0f);
    const int bottomH = S(42.0f);

    // FILA 1: Logo izquierda | Deshacer/Rehacer (separados del logo) + A/B | 5 Pestanas | BYPASS + OS
    undoBtn.setBounds(S(120.0f), S(7.0f), S(48.0f), S(26.0f));
    redoBtn.setBounds(S(172.0f), S(7.0f), S(48.0f), S(26.0f));
    slotABtn.setBounds(S(228.0f), S(7.0f), S(26.0f), S(26.0f));
    slotBBtn.setBounds(S(258.0f), S(7.0f), S(26.0f), S(26.0f));

    int tabW = S(92.0f);
    int startX = (getWidth() - tabW * 5) / 2 + S(42.0f);
    for (int i = 0; i < 5; ++i)
        tabButtons[i].setBounds(startX + i * tabW + S(3.0f), S(6.0f), tabW - S(6.0f), S(36.0f));

    globalBypassBtn.setBounds(getWidth() - S(236.0f), S(7.0f), S(72.0f), S(26.0f));
    osLabel.setFont(juce::FontOptions(juce::jlimit(9.0f, 14.0f, 10.5f * s), juce::Font::bold));
    osLabel.setBounds(getWidth() - S(156.0f), S(7.0f), S(28.0f), S(26.0f));
    osCombo.setBounds(getWidth() - S(124.0f), S(7.0f), S(100.0f), S(26.0f));

    // FILA 2: Barra global limpia
    const float hdrFont = juce::jlimit(8.5f, 14.0f, 10.2f * s);
    const int tbW = S(56.0f);
    const int tbH = S(14.0f);
    const int yHdr = row1H + S(6.0f);
    const int yKnob = row1H + S(22.0f);
    const int knobH = S(56.0f);

    // 1. INPUT (con lectura fija limpia)
    inputHeaderLabel.setFont(juce::FontOptions(hdrFont, juce::Font::bold));
    inputHeaderLabel.setBounds(S(28.0f), yHdr, S(86.0f), S(15.0f));
    inputSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, tbW, tbH);
    inputSlider.setBounds(S(28.0f), yKnob, S(86.0f), knobH);

    // 2. GATE + Pill Switch
    gateHeaderLabel.setFont(juce::FontOptions(hdrFont, juce::Font::bold));
    gateHeaderLabel.setBounds(S(126.0f), yHdr, S(54.0f), S(15.0f));
    gateToggle.setBounds(S(186.0f), yHdr + S(1.0f), S(30.0f), S(13.0f));
    gateThreshSlider.setBounds(S(146.0f), yKnob, S(62.0f), knobH);

    // 3. INPUT MODE
    inputModeHeaderLabel.setFont(juce::FontOptions(hdrFont, juce::Font::bold));
    inputModeHeaderLabel.setBounds(S(242.0f), yHdr, S(100.0f), S(15.0f));
    inputModeBtn.setBounds(S(250.0f), row1H + S(33.0f), S(84.0f), S(28.0f));

    // 4. PRESET BAR CENTRAL
    const int presetLeft = S(362.0f);
    const int presetRight = getWidth() - S(250.0f);
    const int barY = row1H + S(31.0f);
    const int barH = S(32.0f);
    const int navW = S(30.0f);
    const int saveW = S(58.0f);
    const int menuW = S(30.0f);
    const int gap = S(5.0f);

    prevPresetBtn.setBounds(presetLeft, barY, navW, barH);
    nextPresetBtn.setBounds(presetLeft + navW + gap, barY, navW, barH);
    presetMenuBtn.setBounds(presetRight - menuW, barY, menuW, barH);
    savePresetBtn.setBounds(presetRight - menuW - gap - saveW, barY, saveW, barH);

    const int comboX = presetLeft + (navW + gap) * 2;
    const int comboW = juce::jmax(S(120.0f), (presetRight - menuW - gap - saveW - gap) - comboX);
    presetCombo.setBounds(comboX, barY, comboW, barH);

    // 5. DOUBLER + Pill Switch
    const int dblX = getWidth() - S(232.0f);
    doublerHeaderLabel.setFont(juce::FontOptions(hdrFont, juce::Font::bold));
    doublerHeaderLabel.setBounds(dblX + S(2.0f), yHdr, S(68.0f), S(15.0f));
    doublerToggle.setBounds(dblX + S(74.0f), yHdr + S(1.0f), S(30.0f), S(13.0f));
    doublerSpreadSlider.setBounds(dblX + S(24.0f), yKnob, S(62.0f), knobH);

    // 6. OUTPUT (con lectura fija limpia)
    const int outX = getWidth() - S(114.0f);
    outputHeaderLabel.setFont(juce::FontOptions(hdrFont, juce::Font::bold));
    outputHeaderLabel.setBounds(outX, yHdr, S(86.0f), S(15.0f));
    outputSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, tbW, tbH);
    outputSlider.setBounds(outX, yKnob, S(86.0f), knobH);

    // Area central de modulos
    auto centerArea = juce::Rectangle<int>(0, topH + S(2.0f), getWidth(), getHeight() - topH - bottomH - S(4.0f));
    preFxView.setBounds(centerArea);
    ampView.setBounds(centerArea);
    cabIrView.setBounds(centerArea);
    graphicEqView.setBounds(centerArea);
    postFxView.setBounds(centerArea);

    // Barra inferior viva
    int botY = getHeight() - bottomH + S(6.0f);
    int botH = bottomH - S(12.0f);
    tunerBtn.setBounds(S(14.0f), botY, S(82.0f), botH);
    audioSettingsBtn.setBounds(S(102.0f), botY, S(128.0f), botH);
    limiterBtn.setBounds(S(236.0f), botY, S(78.0f), botH);
    helpDescriptionLabel.setFont(juce::FontOptions(juce::jlimit(11.5f, 20.0f, 14.0f * s), juce::Font::bold));
    helpDescriptionLabel.setBounds(S(326.0f), botY, getWidth() - S(360.0f), botH);

    tunerOverlay.setBounds(getLocalBounds());

    if (resizerCorner != nullptr)
        resizerCorner->setBounds(getWidth() - S(22.0f), getHeight() - S(22.0f), S(22.0f), S(22.0f));
}
