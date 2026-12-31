# SPDX-License-Identifier: AGPL-3.0-only
cmake_minimum_required(VERSION 3.25)
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET) # otherwise the plug-ins only load on the macOS that built them, or later
  set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "Oldest macOS: the first on Apple silicon" FORCE)
endif()
project(Confound VERSION 0.2.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

if(MSVC)
  set(strict /W4 /WX /utf-8 /D_CRT_SECURE_NO_WARNINGS)
else()
  set(strict -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror)
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU") # about the layout of the text only
    list(APPEND strict -Wno-misleading-indentation)
  endif()
endif()

add_library(confound_engine STATIC engine/Engine.cpp)
target_include_directories(confound_engine PUBLIC engine)
set_target_properties(confound_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(NOT MSVC) # fused operations round left and right differently, by where the compiler puts them
  target_compile_options(confound_engine PRIVATE -ffp-contract=off)
endif()
add_executable(confound-render tools/Render.cpp)
add_executable(confound-tests tests/EngineTests.cpp tests/Allocations.cpp)
foreach(target confound_engine confound-render confound-tests)
  target_compile_options(${target} PRIVATE ${strict})
endforeach()
target_link_libraries(confound-render PRIVATE confound_engine)
target_link_libraries(confound-tests PRIVATE confound_engine)
enable_testing()
add_test(NAME engine COMMAND confound-tests)
add_test(NAME spdx COMMAND ${CMAKE_COMMAND} -DROOT=${CMAKE_SOURCE_DIR} -P ${CMAKE_SOURCE_DIR}/tests/check_spdx.cmake)
add_test(NAME third_party COMMAND ${CMAKE_COMMAND} -DROOT=${CMAKE_SOURCE_DIR} -P ${CMAKE_SOURCE_DIR}/tests/check_third_party.cmake)

option(CONFOUND_BUILD_PLUGIN "Build the AU, VST3 and CLAP plug-ins" ON)
if(NOT CONFOUND_BUILD_PLUGIN)
  return()
endif()

add_subdirectory(libs/JUCE EXCLUDE_FROM_ALL)
add_subdirectory(libs/clap-juce-extensions EXCLUDE_FROM_ALL)
set(formats VST3)
if(APPLE)
  list(APPEND formats AU)
endif()
# NEEDS_MIDI_INPUT makes the AU a music effect (aumf): the only kind of AU effect that receives notes
juce_add_plugin(Confound
  COMPANY_NAME "Confine Project" PRODUCT_NAME Confound
  BUNDLE_ID org.confine.confound PLUGIN_MANUFACTURER_CODE Cnfp PLUGIN_CODE Cnfd
  FORMATS ${formats} VST3_CATEGORIES Fx Modulation NEEDS_MIDI_INPUT TRUE
  COPY_PLUGIN_AFTER_BUILD FALSE VST3_AUTO_MANIFEST FALSE)
juce_add_binary_data(confound_fonts HEADER_NAME ConfoundFontData.h NAMESPACE fontdata
  SOURCES ui/fonts/IBMPlexSans-Regular.ttf ui/fonts/IBMPlexSans-SemiBold.ttf)
set_target_properties(confound_fonts PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_sources(Confound PRIVATE plugin/Processor.cpp ui/Editor.cpp)
target_include_directories(Confound PUBLIC plugin ui)
target_compile_definitions(Confound PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_USE_FLAC=0 JUCE_USE_OGGVORBIS=0 JUCE_USE_OPUS=0 JUCE_USE_WEBP=0)
target_link_libraries(Confound PRIVATE confound_fonts clap_juce_extensions juce::juce_audio_processors
  PUBLIC confound_engine juce::juce_recommended_config_flags)
clap_juce_extensions_plugin(TARGET Confound CLAP_ID org.confine.confound CLAP_FEATURES audio-effect glitch stereo mono)

add_executable(confound-snapshot tools/Snapshot.cpp)
target_include_directories(confound-snapshot PRIVATE libs/JUCE/modules)
target_compile_definitions(confound-snapshot PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
target_link_libraries(confound-snapshot PRIVATE Confound confound_fonts)

# A host in miniature: does a note reach the sound in every format?
juce_add_console_app(confound-host-tests)
target_sources(confound-host-tests PRIVATE tests/HostTests.cpp)
target_compile_definitions(confound-host-tests PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_AU=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(confound-host-tests PRIVATE juce::juce_audio_processors clap juce::juce_recommended_config_flags)
add_dependencies(confound-host-tests Confound_VST3 Confound_CLAP)
add_test(NAME host_vst3 COMMAND confound-host-tests "$<TARGET_GENEX_EVAL:Confound_VST3,$<TARGET_PROPERTY:Confound_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")
if(APPLE)
  target_link_libraries(confound-host-tests PRIVATE "-framework CoreAudioKit")
  add_dependencies(confound-host-tests Confound_AU)
  add_test(NAME host_au COMMAND confound-host-tests "$<TARGET_BUNDLE_DIR:Confound_AU>")
  add_test(NAME host_clap COMMAND confound-host-tests "$<TARGET_BUNDLE_DIR:Confound_CLAP>")
else()
  add_test(NAME host_clap COMMAND confound-host-tests "$<TARGET_FILE:Confound_CLAP>")
endif()

if(APPLE) # local bundles need a sealed bundle as well as a signed executable
  foreach(format AU CLAP VST3)
    add_custom_command(TARGET Confound_${format} POST_BUILD
      COMMAND /usr/bin/codesign --force --sign - "$<TARGET_BUNDLE_DIR:Confound_${format}>" VERBATIM)
  endforeach()
endif()
