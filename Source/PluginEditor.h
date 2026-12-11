#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "UI/CustomLookAndFeel.h"
#include "UI/PreFxViewComponent.h"
#include "UI/AmpViewComponent.h"
#include "UI/CabIRViewComponent.h"
#include "UI/GraphicEqViewComponent.h"
#include "UI/PostFxViewComponent.h"
#include "UI/TunerComponent.h"

class RioaudioEditor : public juce::AudioProcessorEditor,
                       private juce::Timer,
                       private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit RioaudioEditor(RioaudioProcessor&);
    ~RioaudioEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    void timerCallback() override;
    void parameterChanged(const juce::String& parameterID, float newValue) override;
    void setActiveTab(int index);
    void toggleModuleBypassByTab(int index);
    void syncTabBypassVisuals();
    void switchABSlot(int targetSlot);
    void refreshCabIRView();
    void refreshPresetsCombo();
    void savePresetDialog();
    void overwriteCurrentPreset();
    void deleteCurrentPreset();
    void openAudioSettingsIfStandalone();
    void installGlobalHoverHelp();
    void setHoverDescription(const juce::String& text);
    void recordUndoSnapshot();
    void performUndo();
    void performRedo();
    void syncUndoRedoButtons();

    RioaudioProcessor& processor;
    SuiteLookAndFeel lnf;
    int activeTab = 1;

    static constexpr int baseWidth  = 1100;
    static constexpr int baseHeight = 680;

    // Fila 1 de cabecera: Pestanas de modulos (clic = vista, doble clic = bypass) + A/B + BYPASS + Oversampling
    ModuleTabButton tabButtons[5] {
        ModuleTabButton(ModuleTabButton::IconPreFx,  "PRE FX"),
        ModuleTabButton(ModuleTabButton::IconAmps,   "AMPS"),
        ModuleTabButton(ModuleTabButton::IconCabIr,  "CAB / IR"),
        ModuleTabButton(ModuleTabButton::IconEq,     "EQ 9-BAND"),
        ModuleTabButton(ModuleTabButton::IconPostFx, "POST FX")
    };
    juce::TextButton undoBtn { juce::CharPointer_UTF8("\xe2\x86\xb6") };
    juce::TextButton redoBtn { juce::CharPointer_UTF8("\xe2\x86\xb7") };
    juce::TextButton slotABtn { "A" };
    juce::TextButton slotBBtn { "B" };
    juce::TextButton globalBypassBtn { "BYPASS" };
    juce::ValueTree stateSlotA, stateSlotB;
    std::vector<juce::ValueTree> undoStack;
    std::vector<juce::ValueTree> redoStack;
    bool applyingHistoryState = false;
    juce::uint32 lastSnapshotMs = 0;
    int activeABSlot = 0;

    juce::Label osLabel;
    juce::ComboBox osCombo;

    // Fila 2 de cabecera:
    // [INPUT] | [GATE + pill] | [INPUT MODE Stereo/Mono] | [< > SAVE ... + Combo] | [DOUBLER + pill] | [OUTPUT]
    juce::Label inputHeaderLabel, gateHeaderLabel, inputModeHeaderLabel, doublerHeaderLabel, outputHeaderLabel;
    juce::Slider inputSlider, gateThreshSlider, doublerSpreadSlider, outputSlider;
    PillToggleButton gateToggle { juce::Colour(0xff38bdf8) };
    PillToggleButton doublerToggle { juce::Colour(0xffa855f7) };

    juce::TextButton inputModeBtn { "STEREO" };

    juce::TextButton prevPresetBtn   { "<-" };
    juce::TextButton nextPresetBtn   { "->" };
    juce::TextButton savePresetBtn   { "SAVE" };
    juce::TextButton presetMenuBtn   { "..." };
    juce::ComboBox presetCombo;
    juce::Array<juce::File> presetFiles;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inputAtt, gateThreshAtt, doublerSpreadAtt, outputAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> gateOnAtt, doublerOnAtt, limiterOnAtt, globalBypassAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> osAtt;

    PreFxViewComponent preFxView;
    AmpViewComponent ampView;
    CabIRViewComponent cabIrView;
    GraphicEqViewComponent graphicEqView;
    PostFxViewComponent postFxView;
    TunerOverlayComponent tunerOverlay;

    std::unique_ptr<juce::FileChooser> folderChooser;
    std::unique_ptr<juce::FileChooser> presetChooser;

    juce::TextButton tunerBtn { "TUNER" };
    juce::TextButton audioSettingsBtn { "Audio Settings" };
    juce::TextButton limiterBtn { "LIMITER" };
    juce::Label helpDescriptionLabel;
    std::unique_ptr<juce::ResizableCornerComponent> resizerCorner;
    juce::ComponentBoundsConstrainer boundsConstrainer;

    std::vector<std::unique_ptr<HoverHelpBinder>> helpBinders;

    float meterIn = 0.0f;
    float meterOut = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RioaudioEditor)
};
