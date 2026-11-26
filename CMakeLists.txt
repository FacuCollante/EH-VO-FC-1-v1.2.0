cmake_minimum_required(VERSION 3.22)

project(EHVO_FC1 VERSION 1.2.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW ON
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(EHVO_FC1
    COMPANY_NAME "EH VO"
    PLUGIN_MANUFACTURER_CODE EhVo
    PLUGIN_CODE Fc01
    FORMATS VST3 Standalone
    PRODUCT_NAME "EH VO FC-1"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Modulation
)

# La foto del pedal queda incrustada en el binario (BinaryData::INTERFAZ_EH_VO_png)
juce_add_binary_data(EHVO_Assets SOURCES assets/INTERFAZ_EH_VO.png)

target_sources(EHVO_FC1 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetManager.cpp
)

target_compile_definitions(EHVO_FC1 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(EHVO_FC1
    PRIVATE
        EHVO_Assets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
