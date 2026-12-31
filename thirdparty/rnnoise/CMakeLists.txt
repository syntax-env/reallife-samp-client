cmake_minimum_required(VERSION 3.10)
project(rnnoise C)

add_library(rnnoise STATIC
  src/denoise.c
  src/rnn.c
  src/rnn_data.c
  src/pitch.c
  src/kiss_fft.c
  src/celt_lpc.c
)

target_include_directories(rnnoise
  PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
  PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_compile_definitions(rnnoise PRIVATE RNNOISE_BUILD=1)

if(NOT MSVC)
  target_compile_options(rnnoise PRIVATE -O2 -w)
endif()
