cmake_minimum_required(VERSION 3.22)
project(VoxBox VERSION 0.3.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Use a local JUCE checkout if given (-DJUCE_PATH=...), otherwise download the pinned release.
if(JUCE_PATH)
  if(UNIX AND NOT APPLE)
    execute_process(COMMAND ${CMAKE_COMMAND} -DJUCE_DIR=${JUCE_PATH} -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/patch-juce-linux.cmake COMMAND_ERROR_IS_FATAL ANY)
  endif()
  add_subdirectory(${JUCE_PATH} juce EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  if(UNIX AND NOT APPLE)
    set(JUCE_PATCH PATCH_COMMAND ${CMAKE_COMMAND} -DJUCE_DIR=<SOURCE_DIR> -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/patch-juce-linux.cmake)
  endif()
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW TRUE ${JUCE_PATCH})
  FetchContent_MakeAvailable(JUCE)
endif()

set(FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND FORMATS AU)
endif()

juce_add_plugin(VoxBox
  PRODUCT_NAME "VoxBox"
  COMPANY_NAME "VoxBox"
  BUNDLE_ID "com.voxbox.voxbox"
  PLUGIN_MANUFACTURER_CODE Vxbx
  PLUGIN_CODE Vox1
  FORMATS ${FORMATS}
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  COPY_PLUGIN_AFTER_BUILD ${VOXBOX_INSTALL}
  VST3_CATEGORIES Instrument Synth
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  NEEDS_WEB_BROWSER TRUE
  NEEDS_WEBVIEW2 TRUE)

file(GLOB UI_FILES CONFIGURE_DEPENDS ui/*)
juce_add_binary_data(VoxBoxUI SOURCES ${UI_FILES})
target_sources(VoxBox PRIVATE Source/Plugin.cpp)
target_compile_definitions(VoxBox PUBLIC
  JUCE_WEB_BROWSER=1 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0
  JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1 JUCE_USE_FLAC=1)
target_link_libraries(VoxBox PRIVATE VoxBoxUI juce::juce_audio_utils juce::juce_audio_formats juce::juce_gui_extra
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Headless self-test: cmake --build build --target voxtest && ./build/voxtest_artefacts/Release/voxtest
juce_add_console_app(voxtest)
set_target_properties(voxtest PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(voxtest PRIVATE tests/Test.cpp)
target_compile_definitions(voxtest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_FLAC=1)
target_link_libraries(voxtest PRIVATE juce::juce_audio_formats juce::juce_audio_processors juce::juce_recommended_config_flags)

# A stand-in DAW that loads the built VST3, for end-to-end checks
juce_add_console_app(voxhost)
set_target_properties(voxhost PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(voxhost PRIVATE tests/Host.cpp)
target_compile_definitions(voxhost PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(voxhost PRIVATE juce::juce_audio_formats juce::juce_audio_processors juce::juce_gui_basics juce::juce_recommended_config_flags)
if(UNIX AND NOT APPLE)
  target_link_libraries(voxhost PRIVATE X11)
endif()
