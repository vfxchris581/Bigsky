cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Oldest supported macOS")
project(Gravewake VERSION 0.9.1 LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # no redistributable needed
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(GRAVEWAKE_BUILD_PLUGIN "Build the VST3 and standalone application (fetches JUCE)" ON)
option(GRAVEWAKE_BUILD_TESTS "Build the automated tests" ON)
set(GRAVEWAKE_JUCE_DIR "" CACHE PATH "Use this JUCE checkout instead of downloading")

# The DSP engine: plain C++17, no dependencies.
add_library(gravewake_dsp STATIC
  Source/Parameters/ParameterTable.cpp Source/Algorithms/Algorithms.cpp Source/AudioEngine/ReverbEngine.cpp)
target_include_directories(gravewake_dsp PUBLIC Source)
if(MSVC)
  target_compile_options(gravewake_dsp PRIVATE /O2 /fp:precise /W3)
  target_compile_definitions(gravewake_dsp PUBLIC _USE_MATH_DEFINES NOMINMAX)
else()
  target_compile_options(gravewake_dsp PRIVATE $<$<CONFIG:Release>:-O3> -Wall)     # baseline SSE2 / NEON only: runs on every supported Mac and PC
endif()

if(GRAVEWAKE_BUILD_TESTS)
  enable_testing()
  add_executable(dsp_tests Tests/dsp_tests.cpp)
  target_link_libraries(dsp_tests PRIVATE gravewake_dsp)
  foreach(t silence noisefloor decay stability freeze infinite steps switching blocksize samplerates cpu realtime dry stereo character distinct pitch specifics guitar long)
    add_test(NAME dsp_${t} COMMAND dsp_tests --only ${t})
    set_tests_properties(dsp_${t} PROPERTIES TIMEOUT 1500)
  endforeach()
  set_tests_properties(dsp_cpu PROPERTIES RUN_SERIAL TRUE)
endif()

if(GRAVEWAKE_BUILD_PLUGIN)
  if(GRAVEWAKE_JUCE_DIR)
    add_subdirectory(${GRAVEWAKE_JUCE_DIR} juce EXCLUDE_FROM_ALL)
  else()
    include(FetchContent)
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
  endif()

  # Product name and codes live here only. The two codes identify the plugin in saved sessions: never change them after release.
  juce_add_plugin(Gravewake
    PRODUCT_NAME "Gravewake" COMPANY_NAME "VFX Audio" BUNDLE_ID com.vfxaudio.gravewake
    PLUGIN_MANUFACTURER_CODE Vfxa PLUGIN_CODE Grwk FORMATS VST3 Standalone
    VERSION ${PROJECT_VERSION} IS_SYNTH FALSE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Reverb MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Gravewake needs audio input to process your guitar."
    HARDENED_RUNTIME_ENABLED TRUE HARDENED_RUNTIME_OPTIONS com.apple.security.device.audio-input
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png" COPY_PLUGIN_AFTER_BUILD FALSE)
  juce_add_binary_data(GravewakeData SOURCES
    Resources/Presets/factory.json Resources/Fonts/BarlowCondensed-Medium.ttf Resources/Fonts/BarlowCondensed-SemiBold.ttf)
  target_sources(Gravewake PRIVATE
    Source/Plugin/Processor.cpp Source/Presets/PresetManager.cpp Source/MIDI/MidiMap.cpp
    Source/GUI/Editor.cpp Source/GUI/Controls.cpp Source/GUI/Browser.cpp Source/GUI/MidiPage.cpp Source/Standalone/AudioSettings.cpp)
  target_compile_definitions(Gravewake PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0 JUCE_MODAL_LOOPS_PERMITTED=0)
  target_link_libraries(Gravewake PRIVATE gravewake_dsp GravewakeData juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags)
  if(GRAVEWAKE_BUILD_TESTS)
    juce_add_console_app(plugin_tests PRODUCT_NAME "plugin_tests")
    target_sources(plugin_tests PRIVATE Tests/plugin_tests.cpp)
    target_include_directories(plugin_tests PRIVATE $<TARGET_PROPERTY:Gravewake,INCLUDE_DIRECTORIES>)
    target_compile_definitions(plugin_tests PRIVATE $<TARGET_PROPERTY:Gravewake,COMPILE_DEFINITIONS>)
    target_link_libraries(plugin_tests PRIVATE Gravewake gravewake_dsp GravewakeData)
    add_test(NAME plugin COMMAND plugin_tests)
    set_tests_properties(plugin PROPERTIES TIMEOUT 1200)
  endif()
endif()
