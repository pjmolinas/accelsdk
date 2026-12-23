# Generic project used by tools/accel: builds every .c file in a game folder.
cmake_minimum_required(VERSION 3.13)
include(${CMAKE_CURRENT_LIST_DIR}/../accel_sdk.cmake)
project(accel_game C CXX ASM)
accel_sdk_init()
file(GLOB GAME_SRC CONFIGURE_DEPENDS ${ACCEL_GAME_DIR}/*.c ${ACCEL_GAME_DIR}/src/*.c)
if(ACCEL_BENCH)
  accel_add_bench(${ACCEL_GAME_NAME} ${GAME_SRC})
  target_include_directories(${ACCEL_GAME_NAME} PRIVATE ${CMAKE_BINARY_DIR})   # bench_config.h
else()
  accel_add_game(${ACCEL_GAME_NAME} ${GAME_SRC})
endif()
target_compile_options(${ACCEL_GAME_NAME} PRIVATE -Wall)
