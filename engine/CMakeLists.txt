# Desktop build of the LXR firmware sound engine (GPL-3.0-only).
cmake_minimum_required(VERSION 3.22)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(lxr_engine C)
endif()

if(NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
  message(FATAL_ERROR "The engine needs clang (AppleClang on macOS). Configure with -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++")
endif()

set(FW ${CMAKE_CURRENT_SOURCE_DIR}/firmware/Src)
set(ENGINE_FW_SOURCES
  ${FW}/Soundengine/FxBus.c
  ${FW}/Soundengine/MIDI/ParameterArray.c
  ${FW}/Soundengine/MIDI/MidiParser.c
  ${FW}/Soundengine/MIDI/MidiVoiceControl.c
  ${FW}/Soundengine/MIDI/MidiMessages.c
  ${FW}/menu/Cc2Text.c
  ${FW}/Parameters.c
  ${FW}/Preset/initKit.c
)
file(GLOB_RECURSE ENGINE_DSP_SOURCES CONFIGURE_DEPENDS ${FW}/Soundengine/DSPAudio/*.c)
list(APPEND ENGINE_FW_SOURCES ${ENGINE_DSP_SOURCES})

add_library(lxr_engine STATIC
  ${ENGINE_FW_SOURCES}
  host/host_stubs.c
  host/host_engine.c
  host/host_os.c
  host/host_analog.c
  host/host_state.c
)
target_include_directories(lxr_engine
  PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/host
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/shim ${CMAKE_CURRENT_SOURCE_DIR}/firmware/Inc)
target_compile_definitions(lxr_engine PRIVATE HOST_BUILD=1)
set_target_properties(lxr_engine PROPERTIES C_STANDARD 11 C_EXTENSIONS ON POSITION_INDEPENDENT_CODE ON)
# Firmware code is warning-heavy and written for GCC/ARM; keep the build quiet.
target_compile_options(lxr_engine PRIVATE -w -Wno-error=implicit-function-declaration -Wno-error=int-conversion -Wno-error=incompatible-pointer-types -fno-common -fno-strict-aliasing -ffp-contract=off)
# Every engine TU except the snapshot code gets the state-section pragma.
set(_force ${ENGINE_FW_SOURCES} host/host_stubs.c host/host_engine.c host/host_os.c host/host_analog.c)
set_source_files_properties(${_force} PROPERTIES
  COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/shim/host_sections.h")
target_link_libraries(lxr_engine PRIVATE m)

option(LXR_ENGINE_TESTS "Build engine tests" ON)
if(LXR_ENGINE_TESTS AND NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  enable_testing()
endif()
if(LXR_ENGINE_TESTS)
  enable_testing()
  add_executable(engine_render_test tests/render_test.c)
  target_link_libraries(engine_render_test PRIVATE lxr_engine m)
  add_test(NAME engine_render COMMAND engine_render_test ${CMAKE_CURRENT_BINARY_DIR}/render.wav)
  add_executable(engine_state_test tests/state_test.c)
  target_link_libraries(engine_state_test PRIVATE lxr_engine m)
  add_test(NAME engine_state COMMAND engine_state_test)
  add_executable(engine_os_test tests/os_test.c)
  target_link_libraries(engine_os_test PRIVATE lxr_engine m)
  add_test(NAME engine_oversampling COMMAND engine_os_test)
  add_executable(engine_analog_test tests/analog_test.c)
  target_link_libraries(engine_analog_test PRIVATE lxr_engine m)
  add_test(NAME engine_analog COMMAND engine_analog_test)
endif()
