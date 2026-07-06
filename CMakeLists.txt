cmake_minimum_required(VERSION 3.22)

project(NeuralDouble VERSION 1.0.0)

# ──────────────────────────────────────────────────────────────────────────────
# Language standard
# ──────────────────────────────────────────────────────────────────────────────
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ──────────────────────────────────────────────────────────────────────────────
# JUCE — pulled in from the sibling directory matching the Projucer module path.
# If you ever move JUCE, update this one line.
# ──────────────────────────────────────────────────────────────────────────────
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../JUCE" "${CMAKE_BINARY_DIR}/JUCE")

# ──────────────────────────────────────────────────────────────────────────────
# Plugin target
# ──────────────────────────────────────────────────────────────────────────────
juce_add_plugin(NeuralDouble

    # Identity — keep these in sync with your DAW's plugin database.
    VERSION                     1.0.0
    COMPANY_NAME                "NeuralDouble"
    COMPANY_WEBSITE             ""
    BUNDLE_ID                   com.neuraldouble.NeuralDouble

    # 4-char codes must match the original Projucer values so existing presets
    # and DAW sessions continue to resolve the plugin correctly.
    PLUGIN_MANUFACTURER_CODE    Manu          # 0x4d616e75
    PLUGIN_CODE                 Qa31          # 0x51613331

    PLUGIN_NAME                 "NeuralDouble"
    DESCRIPTION                 "Mono-to-Stereo Guitar Doubler"

    # Build only VST3. Add AU here (and link CoreAudioKit) if you need AU.
    FORMATS                     VST3

    VST3_CATEGORIES             "Fx"

    # Plugin capabilities
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE

    # Deploy the built bundle directly to ~/Library/Audio/Plug-Ins/VST3
    # so your DAW picks it up without a manual copy step.
    COPY_PLUGIN_AFTER_BUILD     TRUE
)

# ──────────────────────────────────────────────────────────────────────────────
# Generate <JuceHeader.h> — replaces the Projucer-generated JuceLibraryCode
# headers.  The JuceLibraryCode directory is NOT used by this CMake build.
# ──────────────────────────────────────────────────────────────────────────────
juce_generate_juce_header(NeuralDouble)

# ──────────────────────────────────────────────────────────────────────────────
# Source files
# ──────────────────────────────────────────────────────────────────────────────
target_sources(NeuralDouble PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

# ──────────────────────────────────────────────────────────────────────────────
# Compile definitions
# Mirrors the JUCEOPTIONS block in NeuralDouble.jucer.
# PUBLIC scope so the same flags apply to the plugin client wrappers that
# JUCE's CMake compiles alongside your source.
# ──────────────────────────────────────────────────────────────────────────────
target_compile_definitions(NeuralDouble
    PUBLIC
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

# ──────────────────────────────────────────────────────────────────────────────
# Module linkage
# Matches every module declared in NeuralDouble.jucer.
# The juce::juce_recommended_* targets wire in -O2/-O3, LTO, and
# -Wall / -Wextra automatically for Debug/Release configurations.
# ──────────────────────────────────────────────────────────────────────────────
target_link_libraries(NeuralDouble
    PRIVATE
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_audio_plugin_client
        juce::juce_audio_processors
        juce::juce_audio_utils
        juce::juce_core
        juce::juce_data_structures
        juce::juce_events
        juce::juce_graphics
        juce::juce_gui_basics
        juce::juce_gui_extra
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
