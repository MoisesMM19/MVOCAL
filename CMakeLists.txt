cmake_minimum_required(VERSION 3.22)
project(MVOCAL VERSION 0.1.1 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(CTest)
add_executable(MVOCAL_engine_tests Tests/EngineTests.cpp)
add_test(NAME MVOCAL_engine_tests COMMAND MVOCAL_engine_tests)
if(MSVC)
  target_compile_options(MVOCAL_engine_tests PRIVATE /UNDEBUG)
else()
  target_compile_options(MVOCAL_engine_tests PRIVATE -UNDEBUG)
endif()
option(MVOCAL_ENGINE_ONLY "Build only the portable DSP tests" OFF)
if(MVOCAL_ENGINE_ONLY)
  return()
endif()
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(MVOCAL
 COMPANY_NAME "MVOCAL"
 BUNDLE_ID "com.mvocal.editor"
 PLUGIN_MANUFACTURER_CODE Mvcl
 PLUGIN_CODE Mvfx
 FORMATS VST3
 PRODUCT_NAME "MVOCAL"
 DESCRIPTION "Paint vocal effects"
 IS_SYNTH FALSE
 NEEDS_MIDI_INPUT FALSE
 NEEDS_MIDI_OUTPUT FALSE
 IS_MIDI_EFFECT FALSE
 VST3_CATEGORIES Fx
 COPY_PLUGIN_AFTER_BUILD FALSE)
juce_generate_juce_header(MVOCAL)
target_sources(MVOCAL PRIVATE Source/Processor.cpp Source/Editor.cpp)
target_compile_definitions(MVOCAL PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MVOCAL PRIVATE juce::juce_audio_utils juce::juce_audio_formats juce::juce_gui_extra PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Exercise the exact editor compiled into the VST3 (including its waveform
# component) without needing a third-party DAW on the CI runner.
if(BUILD_TESTING)
  add_executable(MVOCAL_editor_tests Tests/EditorTests.cpp)
  add_dependencies(MVOCAL_editor_tests MVOCAL)
  target_include_directories(MVOCAL_editor_tests PRIVATE $<TARGET_PROPERTY:MVOCAL,INCLUDE_DIRECTORIES>)
  target_compile_definitions(MVOCAL_editor_tests PRIVATE $<TARGET_PROPERTY:MVOCAL,COMPILE_DEFINITIONS>)
  target_link_libraries(MVOCAL_editor_tests PRIVATE MVOCAL)
  add_test(NAME MVOCAL_editor_tests COMMAND MVOCAL_editor_tests)
endif()
