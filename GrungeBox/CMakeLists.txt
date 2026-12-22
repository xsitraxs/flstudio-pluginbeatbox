cmake_minimum_required(VERSION 3.22)
project(GrungeBox VERSION 1.0.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# JUCE 8.0.4 (release tarball, pinned by SHA256 - защита supply chain:
# содержимое проверяется по хешу, подмена архива невозможна без сбоя сборки)
FetchContent_Declare(
    JUCE
    URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.4.tar.gz
    URL_HASH SHA256=0effe9823a6fd8a4f98e5c08be7d308350e417b2d15dcf34011e778fefbbf005
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(GrungeBox
    COMPANY_NAME "RawAudioDSP"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Rwds
    PLUGIN_CODE Gbox
    FORMATS VST3 Standalone
    PRODUCT_NAME "GrungeBox"
    VST3_CATEGORIES "Instrument" "Drum"
)

target_sources(GrungeBox
    PRIVATE
        Source/PluginParameters.h
        Source/PresetManager.h
        Source/PluginProcessor.h
        Source/PluginProcessor.cpp
        Source/PluginEditor.h
        Source/PluginEditor.cpp
        Source/DSP/SampleData.h
        Source/DSP/DrumPadVoice.h
        Source/DSP/MasterBusDSP.h
        Source/UI/GrungeLookAndFeel.h
        Source/UI/Visualizers.h
        Source/UI/PadComponent.h
)

target_include_directories(GrungeBox PRIVATE Source)

target_compile_definitions(GrungeBox
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(GrungeBox
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

if (MSVC)
    # /utf-8 - исходники в UTF-8 (кириллические комментарии), /MP - параллельная компиляция
    target_compile_options(GrungeBox PRIVATE /utf-8 /MP)
endif ()
