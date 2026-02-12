cmake_minimum_required(VERSION 3.22)

option(FAUST_ORBIT_FETCH_JUCE "Fetch JUCE via FetchContent when not found locally" ON)
set(FAUST_ORBIT_JUCE_GIT_TAG "8.0.8" CACHE STRING "JUCE git tag used by FetchContent")

if (NOT TARGET juce::juce_audio_processors)
  if (DEFINED JUCE_SOURCE_DIR AND EXISTS "${JUCE_SOURCE_DIR}/CMakeLists.txt")
    add_subdirectory(${JUCE_SOURCE_DIR} juce)
  else()
    find_package(juce CONFIG QUIET)

    if (NOT TARGET juce::juce_audio_processors AND FAUST_ORBIT_FETCH_JUCE)
      include(FetchContent)
      FetchContent_Declare(
        juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG ${FAUST_ORBIT_JUCE_GIT_TAG}
        GIT_SHALLOW TRUE
      )
      FetchContent_MakeAvailable(juce)
    endif()

    if (NOT TARGET juce::juce_audio_processors)
      message(FATAL_ERROR
        "JUCE not found. Set JUCE_SOURCE_DIR, set juce_DIR, or enable FAUST_ORBIT_FETCH_JUCE=ON.")
    endif()
  endif()
endif()

juce_add_module(${CMAKE_CURRENT_LIST_DIR}/../modules/faust_orbit_ui)

juce_add_plugin(FaustOrbitPlugin
  COMPANY_NAME "FaustOrbit"
  BUNDLE_ID "com.faustorbit.plugin"
  VERSION 0.1.0
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  COPY_PLUGIN_AFTER_BUILD FALSE
  PLUGIN_MANUFACTURER_CODE FbOr
  PLUGIN_CODE FOrb
  FORMATS AU VST3 Standalone
  PRODUCT_NAME "Faust Orbit Plugin"
)

target_sources(FaustOrbitPlugin
  PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
)

target_compile_features(FaustOrbitPlugin PRIVATE cxx_std_17)
target_compile_definitions(FaustOrbitPlugin
  PRIVATE
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(FaustOrbitPlugin
  PRIVATE
    faust_orbit_ui
    juce::juce_audio_utils
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
