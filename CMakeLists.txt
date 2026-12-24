cmake_minimum_required(VERSION 3.14)
project(SoSorry VERSION 1.1.1)

if(WIN32 AND NOT MSVC)
  message(FATAL_ERROR "The Windows release uses the MSVC toolchain and Windows SDK resource compiler.")
endif()

# iPlug2 lives in deps/ (cloned separately, not part of this repo)
if(NOT DEFINED IPLUG2_DIR)
  set(IPLUG2_DIR "${CMAKE_CURRENT_SOURCE_DIR}/deps/iPlug2" CACHE PATH "iPlug2 root directory")
endif()

include(${IPLUG2_DIR}/iPlug2.cmake)

option(IPLUG_DEPLOY_PLUGINS "Deploy plugins to the host's plugin directories" OFF)
find_package(iPlug2 REQUIRED)

# VST3 + CLAP are the delivery formats; APP is a standalone build for debugging.
iplug_add_plugin(${PROJECT_NAME}
  SOURCES
    SoSorry.cpp
    SoSorry.h
    ui/SoSorryUI.h
    dsp/SampleDecoder.cpp
    resources/resource.h
  RESOURCES
    resources/fonts/Roboto-Regular.ttf
    resources/fonts/PatrickHand-Regular.ttf
    resources/fonts/SpaceMono-Regular.ttf
    resources/fonts/SoSorryZh-Regular.ttf
    resources/fonts/OFL-LXGWWenKai.txt
    resources/img/paper.png
    resources/img/paper@2x.png
    resources/img/grain.png
    resources/img/grain@2x.png
  FORMATS APP VST3 CLAP
)

if(WIN32)
  option(SOSORRY_BUNDLE_MEME_SAMPLES "Embed the separately supplied Windows meme sample pack" OFF)
  if(SOSORRY_BUNDLE_MEME_SAMPLES)
    file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/resources/sample-library.inc" sample_rows REGEX "^SOSORRY_SAMPLE")
    foreach(row IN LISTS sample_rows)
      string(REGEX MATCH "\"samples/[^\"]+\"" sample_file "${row}")
      string(REPLACE "\"" "" sample_file "${sample_file}")
      if(NOT sample_file OR NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/resources/${sample_file}")
        message(FATAL_ERROR "Missing Windows sample-pack resource: ${sample_file}")
      endif()
    endforeach()
  endif()
  foreach(target SoSorry-app SoSorry-clap SoSorry-vst3)
    if(SOSORRY_BUNDLE_MEME_SAMPLES)
      target_compile_definitions(${target} PRIVATE SOSORRY_BUNDLE_MEME_SAMPLES=1)
    endif()
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/resources")
    target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/utf-8>")
    target_link_libraries(${target} PRIVATE opengl32)
    set_target_properties(${target} PROPERTIES
      ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib/${target}")
  endforeach()
endif()

# expose factory presets as a VST3 program list (browsable in hosts)
if(TARGET ${PROJECT_NAME}-vst3)
  target_compile_definitions(${PROJECT_NAME}-vst3 PRIVATE VST3_PRESET_LIST)
endif()

# DSP core unit tests (pure headers, no iPlug dependency)
add_executable(sosorry-dsp-test tests/dsp_test.cpp)
target_include_directories(sosorry-dsp-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
enable_testing()
add_test(NAME dsp COMMAND sosorry-dsp-test)

# M2: sample decoding + playback tests
add_executable(sosorry-sample-test tests/sample_test.cpp dsp/SampleDecoder.cpp)
target_include_directories(sosorry-sample-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME sample COMMAND sosorry-sample-test)

if(WIN32 AND IPLUG2_VST3_SUPPORTED)
  add_executable(sosorry-vst3-preset-test tests/windows_vst3_preset_test.cpp)
  target_include_directories(sosorry-vst3-preset-test PRIVATE "${IPLUG2_DIR}/Dependencies/IPlug/VST3_SDK")
  target_compile_features(sosorry-vst3-preset-test PRIVATE cxx_std_17)
  add_dependencies(sosorry-vst3-preset-test SoSorry-vst3)
  add_test(NAME vst3-factory-preset COMMAND sosorry-vst3-preset-test "$<TARGET_FILE:SoSorry-vst3>")
endif()

# M5: CPU / real-time safety audit (loads the built CLAP at runtime)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_executable(sosorry-cpu-bench tests/cpu_bench.c)
  target_include_directories(sosorry-cpu-bench PRIVATE ${IPLUG2_DIR}/Dependencies/IPlug/CLAP_SDK/include)
  target_link_libraries(sosorry-cpu-bench PRIVATE ${CMAKE_DL_LIBS} m)
endif()
