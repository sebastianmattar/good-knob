cmake_minimum_required(VERSION 3.25)
project(GoodKnob VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(GOODKNOB_COPY_AFTER_BUILD "Copy the built plugins into ~/Library/Audio/Plug-Ins" OFF)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.7
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(GoodKnob
    COMPANY_NAME "Sebastian Mattar"
    BUNDLE_ID com.sebastianmattar.goodknob
    PLUGIN_MANUFACTURER_CODE Smtr
    PLUGIN_CODE Gdkn
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "Good Knob"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD ${GOODKNOB_COPY_AFTER_BUILD})

target_sources(GoodKnob PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters.cpp)

juce_add_binary_data(GoodKnobFonts SOURCES
    Resources/fonts/BarlowSemiCondensed-500.ttf
    Resources/fonts/BarlowSemiCondensed-700.ttf)

target_include_directories(GoodKnob PRIVATE Source)

target_compile_definitions(GoodKnob PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(GoodKnob
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        GoodKnobFonts
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Measurement helper (not part of the plugin): impulse responses of JUCE's oversampling filters.
option(GOODKNOB_TOOLS "Build measurement helper tools" OFF)
if(GOODKNOB_TOOLS)
    juce_add_console_app(osprobe PRODUCT_NAME "osprobe")
    target_sources(osprobe PRIVATE tools/osprobe.cpp)
    target_compile_definitions(osprobe PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(osprobe PRIVATE juce::juce_dsp juce::juce_recommended_config_flags)
endif()
