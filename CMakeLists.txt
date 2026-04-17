# Sossy CMake configuration.
#
# JUCE is vendored in-tree to keep clone-and-build setup simple for contributors
# and testers. Optional development tools can be toggled with the build options
# below.

cmake_minimum_required(VERSION 3.22)

project(sossy VERSION 0.0.1)

option(SOSSY_BUILD_DEBUG_LOOP_APP "Build the development loopback debug app" ON)
option(SOSSY_BUILD_LOSS_DIAGNOSTICS "Build the offline loss diagnostic renderer" ON)

add_subdirectory(JUCE)

add_library(sossy_core STATIC)

target_sources(sossy_core
    PRIVATE
        source/dsp/DegradationEngine.cpp
        source/dsp/DegradationEngine.h
        source/dsp/DegradationSettings.h
        source/dsp/BandLimitBlock.h
        source/dsp/InputGainBlock.h
        source/dsp/LossDiagnostics.h
        source/dsp/LossEngine.h
        source/dsp/MixBlock.h
        source/dsp/WetOutputBlock.h
        source/presets/FactoryPresets.h
        source/parameters/DegradationParameters.h)

target_include_directories(sossy_core
    PUBLIC
        source)

target_link_libraries(sossy_core
    PUBLIC
        juce::juce_dsp)

juce_add_plugin(AudioPluginExample
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    PLUGIN_MANUFACTURER_CODE Sebo
    PLUGIN_CODE Sosy
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Sossy")

juce_generate_juce_header(AudioPluginExample)

target_sources(AudioPluginExample
    PRIVATE
        source/PluginProcessor.cpp
        source/PluginProcessor.h
        source/parameters/PluginParameters.cpp
        source/parameters/PluginParameters.h
        source/ui/PluginEditor.cpp
        source/ui/PluginEditor.h)

target_include_directories(AudioPluginExample
    PRIVATE
        source)

target_compile_definitions(AudioPluginExample
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(AudioPluginExample
    PRIVATE
        sossy_core
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if (SOSSY_BUILD_DEBUG_LOOP_APP)
    juce_add_gui_app(DebugLoopApp
        PRODUCT_NAME "Debug Loop App")

    juce_generate_juce_header(DebugLoopApp)

    target_sources(DebugLoopApp
        PRIVATE
            tools/DebugLoopApp/Main.cpp
            tools/DebugLoopApp/MainComponent.cpp
            tools/DebugLoopApp/MainComponent.h)

    target_include_directories(DebugLoopApp
        PRIVATE
            source
            tools/DebugLoopApp)

    target_compile_definitions(DebugLoopApp
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:DebugLoopApp,JUCE_PRODUCT_NAME>"
            JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:DebugLoopApp,JUCE_VERSION>"
            SOSSY_REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")

    target_link_libraries(DebugLoopApp
        PRIVATE
            sossy_core
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endif()

if (SOSSY_BUILD_LOSS_DIAGNOSTICS)
    juce_add_console_app(LossDiagnosticRenderer
        PRODUCT_NAME "Loss Diagnostic Renderer")

    juce_generate_juce_header(LossDiagnosticRenderer)

    target_sources(LossDiagnosticRenderer
        PRIVATE
            tools/LossDiagnosticRenderer/Main.cpp)

    target_include_directories(LossDiagnosticRenderer
        PRIVATE
            source
            tools/LossDiagnosticRenderer)

    target_compile_definitions(LossDiagnosticRenderer
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:LossDiagnosticRenderer,JUCE_PRODUCT_NAME>"
            JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:LossDiagnosticRenderer,JUCE_VERSION>"
            SOSSY_REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}"
            SOSSY_BUILD_ROOT="${CMAKE_CURRENT_BINARY_DIR}")

    target_link_libraries(LossDiagnosticRenderer
        PRIVATE
            sossy_core
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endif()
