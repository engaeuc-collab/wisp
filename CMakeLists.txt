cmake_minimum_required(VERSION 3.22)

project(Wisp VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# ---------------------------------------------------------------------------
# JUCE
# If a JUCE folder sits next to this file it is used, otherwise the pinned
# release is downloaded. CI always uses the download.
# ---------------------------------------------------------------------------
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.6
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------------------
# Plugin
# Change these values to make the plugin your own.
# ---------------------------------------------------------------------------
juce_add_plugin(Wisp
    COMPANY_NAME "Freebuff"
    BUNDLE_ID "com.freebuff.wisp"
    PLUGIN_MANUFACTURER_CODE Fbfa
    PLUGIN_CODE Wsp1
    PRODUCT_NAME "Wisp"
    PLUGIN_NAME "Wisp"
    VERSION ${PROJECT_VERSION}
    FORMATS VST3 Standalone
    VST3_CATEGORIES "Instrument|Synth"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Wisp PRIVATE
    Source/SynthEngine.cpp
    Source/Arpeggiator.cpp
    Source/MixEffects.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(Wisp PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1)

target_link_libraries(Wisp
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
