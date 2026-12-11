cmake_minimum_required(VERSION 3.22)

project(Rioaudio VERSION 0.9.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(JUCE)

juce_add_plugin(Rioaudio
    COMPANY_NAME "Rioaudio"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Rioa
    PLUGIN_CODE Rias
    FORMATS VST3 Standalone
    PRODUCT_NAME "Rioaudio"
)

target_sources(Rioaudio
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/Parameters/ParameterIDs.h
        Source/Parameters/ParameterLayout.h
        Source/DSP/PreEffectsEngine.h
        Source/DSP/DualIRLoader.h
        Source/DSP/AmpEngine.h
        Source/DSP/GraphicEqEngine.h
        Source/DSP/PostEffectsEngine.h
        Source/UI/CustomLookAndFeel.h
        Source/UI/PreFxViewComponent.h
        Source/UI/AmpViewComponent.h
        Source/UI/CabIRViewComponent.h
        Source/UI/GraphicEqViewComponent.h
        Source/UI/PostFxViewComponent.h
        Source/UI/TunerComponent.h
)

target_compile_definitions(Rioaudio
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_CLOUD_STORAGE=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(Rioaudio
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
