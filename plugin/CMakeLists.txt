cmake_minimum_required(VERSION 3.25)
project(GoodKnob VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(GOODKNOB_COPY_AFTER_BUILD "Copy the built plugins into ~/Library/Audio/Plug-Ins" OFF)
# CI turns this on. Off by default, so a newer compiler's new warnings don't stop a build from source.
option(GOODKNOB_WARNINGS_AS_ERRORS "Fail the build on a compiler warning in Good Knob's own code" OFF)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.7
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# CLAP, which JUCE doesn't build itself: free-audio's extension, pinned (it brings clap and
# clap-helpers as submodules)
FetchContent_Declare(clap-juce-extensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG 1a1f724153f7
    GIT_SUBMODULES_RECURSE TRUE)
FetchContent_GetProperties(clap-juce-extensions)
if(NOT clap-juce-extensions_POPULATED)
    FetchContent_Populate(clap-juce-extensions)
    # The wrapper doesn't flag the processor's bypass parameter as CLAP_PARAM_IS_BYPASS
    # (upstream issue #15), so CLAP hosts would keep their bypass apart from ours. Add the
    # flag; this runs on every configure and does nothing once the line is there.
    set(clap_wrapper "${clap-juce-extensions_SOURCE_DIR}/src/wrapper/clap-juce-wrapper.cpp")
    file(READ "${clap_wrapper}" clap_wrapper_src)
    if(NOT clap_wrapper_src MATCHES "CLAP_PARAM_IS_BYPASS")
        # no line ending in the anchor: git on Windows checks the file out with CRLF
        set(anchor "        if (paramVariant.processorParam->isBoolean())")
        string(FIND "${clap_wrapper_src}" "${anchor}" at)
        if(at EQUAL -1)
            message(FATAL_ERROR "clap-juce-extensions changed: redo the bypass patch in plugin/CMakeLists.txt")
        endif()
        string(REPLACE "${anchor}"
            "        if (paramVariant.processorParam == processor->getBypassParameter())\n            info->flags = info->flags | CLAP_PARAM_IS_BYPASS;\n${anchor}"
            clap_wrapper_src "${clap_wrapper_src}")
        file(WRITE "${clap_wrapper}" "${clap_wrapper_src}")
    endif()
    add_subdirectory(${clap-juce-extensions_SOURCE_DIR} ${clap-juce-extensions_BINARY_DIR} EXCLUDE_FROM_ALL)
endif()

juce_add_plugin(GoodKnob
    COMPANY_NAME "Sebastian Mattar"
    BUNDLE_ID com.sebastianmattar.goodknob
    PLUGIN_MANUFACTURER_CODE Smtr
    PLUGIN_CODE Gdkn
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "Good Knob"
    ICON_BIG Resources/icon/icon-1024.png   # drawn by tools/make_icon.py (icon.svg)
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD ${GOODKNOB_COPY_AFTER_BUILD})

set(GOODKNOB_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters.cpp
    Source/ui/Style.cpp
    Source/ui/Look.cpp
    Source/ui/Controls.cpp)
target_sources(GoodKnob PRIVATE ${GOODKNOB_SOURCES})

juce_add_binary_data(GoodKnobFonts SOURCES
    Resources/fonts/BarlowSemiCondensed-500.ttf
    Resources/fonts/BarlowSemiCondensed-700.ttf
    Resources/fonts/OverpassMono-500.ttf
    Resources/fonts/OverpassMono-700.ttf)

target_include_directories(GoodKnob PRIVATE Source)

clap_juce_extensions_plugin(TARGET GoodKnob
    CLAP_ID "com.sebastianmattar.goodknob"
    CLAP_FEATURES audio-effect mastering equalizer compressor limiter distortion stereo)

# The commit the build comes from, shown next to the version in the window
set(GOODKNOB_GENERATED "${CMAKE_BINARY_DIR}/generated")
add_custom_target(GoodKnobGitSha
    COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_SOURCE_DIR}/.. -DOUT=${GOODKNOB_GENERATED}/GitSha.h -P ${CMAKE_SOURCE_DIR}/cmake/GitSha.cmake
    BYPRODUCTS ${GOODKNOB_GENERATED}/GitSha.h
    COMMENT "Reading the git commit")
add_dependencies(GoodKnob GoodKnobGitSha)

# macOS: sign each bundle ad hoc once the build has finished adding to it (the VST3 helper writes
# moduleinfo.json after JUCE's own signing, which breaks the seal). Not notarized; see README.
if(APPLE)
    foreach(format IN ITEMS VST3 AU Standalone CLAP)
        add_custom_command(TARGET GoodKnob_${format} POST_BUILD
            COMMAND codesign --force --deep --sign - "$<TARGET_BUNDLE_DIR:GoodKnob_${format}>"
            COMMENT "Signing the ${format} bundle ad hoc")
    endforeach()
endif()
target_include_directories(GoodKnob PRIVATE ${GOODKNOB_GENERATED})

target_compile_definitions(GoodKnob PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(GoodKnob
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        GoodKnobFonts
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# The tools below build on the plugin's own compiled code: they link the shared-code target
# GoodKnob, which every plugin format links too, so they test exactly what ships. They see the
# module headers and settings the way JUCE's format wrappers do.
function(goodknob_tool target source)
    add_executable(${target} ${source})
    # where juce_add_console_app put them before, which CI and the README use
    set_target_properties(${target} PROPERTIES EXCLUDE_FROM_ALL TRUE
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/${target}_artefacts/$<CONFIG>")
    target_include_directories(${target} PRIVATE $<TARGET_PROPERTY:GoodKnob,INCLUDE_DIRECTORIES>)
    target_link_libraries(${target} PRIVATE GoodKnob)
endfunction()

# Regression test of the sound (tools/regression.cpp): not built by default; CI builds and runs it.
#   cmake --build <build> --target gkregress, then gkregress check plugin/tests/golden
goodknob_tool(gkregress tools/regression.cpp)

# Audio-quality bench (tools/bench.cpp): true peaks, aliasing, distortion, clicks, sample rates,
# CPU. Not built by default: cmake --build <build> --target gkbench, then gkbench [--quick]
goodknob_tool(gkbench tools/bench.cpp)

# Window snapshots (tools/snapshot.cpp): renders the editor offscreen to PNG, one file per state.
#   cmake --build <build> --target gksnap, then gksnap <outDir>
goodknob_tool(gksnap tools/snapshot.cpp)
# a JUCE app with a console: _CONSOLE makes START_JUCE_APPLICATION define main, not WinMain
target_compile_definitions(gksnap PRIVATE $<$<PLATFORM_ID:Windows>:_CONSOLE>)

# Warnings as errors in Good Knob's own files (and the headers they include), not in JUCE's
# modules, which build inside the same targets, or in the CLAP wrapper.
if(GOODKNOB_WARNINGS_AS_ERRORS)
    set_source_files_properties(${GOODKNOB_SOURCES} tools/regression.cpp tools/bench.cpp tools/snapshot.cpp
        PROPERTIES COMPILE_OPTIONS "$<IF:$<CXX_COMPILER_ID:MSVC>,/WX,-Werror>")
endif()

# Measurement helper (not part of the plugin): impulse responses of JUCE's oversampling filters.
option(GOODKNOB_TOOLS "Build measurement helper tools" OFF)
if(GOODKNOB_TOOLS)
    juce_add_console_app(osprobe PRODUCT_NAME "osprobe")
    target_sources(osprobe PRIVATE tools/osprobe.cpp)
    target_compile_definitions(osprobe PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(osprobe PRIVATE juce::juce_dsp juce::juce_recommended_config_flags)
endif()
