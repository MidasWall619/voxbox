cmake_minimum_required(VERSION 3.22)
project(RSP550 VERSION 0.3.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# The DSP engine: plain C++, no JUCE.
file(GLOB ENGINE_SOURCES CONFIGURE_DEPENDS engine/*.cpp)
add_library(rsp_engine STATIC ${ENGINE_SOURCES})
target_include_directories(rsp_engine PUBLIC engine)
set_target_properties(rsp_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
  target_compile_definitions(rsp_engine PUBLIC _USE_MATH_DEFINES)
endif()

# Engine self-test (no JUCE needed): cmake --build build --target enginetest && ./build/enginetest
add_executable(enginetest tests/EngineTest.cpp)
target_link_libraries(enginetest PRIVATE rsp_engine)

# Offline renderer: renders a WAV through any program for listening and comparison.
# Parameter table dump, input for tools/gen_sysex_map.py (regenerates engine/SysexMap.cpp).
add_executable(paramdump tests/ParamDump.cpp)
target_link_libraries(paramdump PRIVATE rsp_engine)

add_executable(rsprender tools/Render.cpp)
target_link_libraries(rsprender PRIVATE rsp_engine)

option(RSP_ENGINE_ONLY "Build only the engine and its tools" OFF)
if(RSP_ENGINE_ONLY)
  return()
endif()

if(JUCE_PATH)
  add_subdirectory(${JUCE_PATH} juce EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

set(FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND FORMATS AU)
endif()

juce_add_plugin(RSP550
  PRODUCT_NAME "RSP-550"
  COMPANY_NAME "RSP550 Project"
  BUNDLE_ID "com.rsp550project.rsp550"
  PLUGIN_MANUFACTURER_CODE Rsp5
  PLUGIN_CODE R550
  FORMATS ${FORMATS}
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT TRUE
  VST3_CATEGORIES Fx Reverb Delay Modulation
  AU_MAIN_TYPE kAudioUnitType_MusicEffect)

target_sources(RSP550 PRIVATE plugin/Processor.cpp plugin/Editor.cpp plugin/Resampler.cpp)
target_compile_definitions(RSP550 PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(RSP550 PRIVATE rsp_engine juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
