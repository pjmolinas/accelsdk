# accel_sdk.cmake - include it BEFORE project(), then call accel_sdk_init() after it.
#
#   cmake_minimum_required(VERSION 3.13)
#   include(/path/to/accel_sdk/cmake/accel_sdk.cmake)
#   project(my_game C CXX ASM)
#   accel_sdk_init()
#   accel_add_game(my_game main.c level.c)
#
# Builds for the A8PicoCart. Requires PICO_SDK_PATH.
get_filename_component(ACCEL_SDK_ROOT ${CMAKE_CURRENT_LIST_DIR}/.. ABSOLUTE)
set(PICO_BOARD a8picocart)
list(APPEND PICO_BOARD_HEADER_DIRS ${ACCEL_SDK_ROOT}/core/boards)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)          # the bus loop needs optimization
endif()
include(${CMAKE_CURRENT_LIST_DIR}/pico_sdk_import.cmake)

macro(accel_sdk_init)
  pico_sdk_init()
endmacro()

function(accel_target name main)
  add_executable(${name} ${main} ${ARGN}
    ${ACCEL_SDK_ROOT}/lib/accel_gfx.c ${ACCEL_SDK_ROOT}/lib/accel_math.c ${ACCEL_SDK_ROOT}/lib/accel_pad.c
    ${ACCEL_SDK_ROOT}/lib/accel_save.c ${ACCEL_SDK_ROOT}/lib/accel_snd.c)
  target_include_directories(${name} PRIVATE ${ACCEL_SDK_ROOT}/core ${ACCEL_SDK_ROOT}/lib ${ACCEL_SDK_ROOT}/host)
  pico_set_binary_type(${name} copy_to_ram)              # everything runs from RAM, no flash waits
  target_link_options(${name} PRIVATE -Wl,--print-memory-usage)
endfunction()

# Cartridge firmware: <name>.uf2
function(accel_add_game name)
  accel_target(${name} ${ACCEL_SDK_ROOT}/core/main.c ${ARGN})
  target_link_libraries(${name} pico_stdlib pico_multicore)
  pico_add_extra_outputs(${name})
endfunction()

# Benchmark for the RP2040 simulator (tools/accel bench). Never flash it on a cartridge: it
# uses GP0 as a serial port, which is an address line there.
function(accel_add_bench name)
  accel_target(${name} ${ACCEL_SDK_ROOT}/tools/bench/bench.c ${ARGN})
  target_link_libraries(${name} pico_stdlib)
  target_compile_definitions(${name} PRIVATE ACCEL_BENCH=1)      # ACCEL_MARK
  pico_enable_stdio_uart(${name} 1)
  pico_enable_stdio_usb(${name} 0)
  pico_add_bin_output(${name})
endfunction()
