# The native Linux build (i386 for now): the units of config/units.csv, with the Android platform layer replaced by
# platform/. src/ is shared with the matching build and isn't changed: see README.md.
cmake_minimum_required(VERSION 3.16)
project(gtasa-linux C CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_EXTENSIONS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

get_filename_component(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../.. ABSOLUTE)

file(GLOB_RECURSE PATCHES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/patches/*.patch)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
execute_process(COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/units.py ${ROOT} ${CMAKE_BINARY_DIR}
                OUTPUT_FILE ${CMAKE_BINARY_DIR}/units.cmake RESULT_VARIABLE UNITS_RESULT)
if(UNITS_RESULT)
  message(FATAL_ERROR "units.py failed")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             ${ROOT}/config/units.csv ${ROOT}/config/thirdparty.csv ${CMAKE_CURRENT_SOURCE_DIR}/units.py
             ${PATCHES})
include(${CMAKE_BINARY_DIR}/units.cmake)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED sdl2)
pkg_check_modules(GLES REQUIRED glesv2)
pkg_check_modules(OPENAL REQUIRED openal)

add_executable(gtasa ${GAME_SOURCES} platform/OSWrapperLinux.cpp platform/Input.cpp platform/Stubs.cpp)

target_include_directories(gtasa PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${ROOT}/src ${ROOT}/src/OSWrapper ${ROOT}/src/OSWrapper/OS_AND/BUILD/jnilibs
  ${ROOT}/thirdparty/nvidia-tegra ${ROOT}/thirdparty ${ROOT}/thirdparty/jpeg-6b
  ${ROOT}/thirdparty/zlib-1.1.3 ${ROOT}/thirdparty/libpng-1.6.34 ${ROOT}/thirdparty/mpg123-1.13.3/Mobile
  ${SDL2_INCLUDE_DIRS} ${GLES_INCLUDE_DIRS} ${OPENAL_INCLUDE_DIRS})

target_compile_options(gtasa PRIVATE
  -m32 -msse2 -mfpmath=sse -fno-strict-aliasing -fno-math-errno -w
  -include ${CMAKE_CURRENT_SOURCE_DIR}/include/gtasa_linux_compat.h)
target_compile_definitions(gtasa PRIVATE GTASA_LINUX PNG_ARM_NEON_OPT=0)
target_link_options(gtasa PRIVATE -m32 -no-pie)
target_link_libraries(gtasa PRIVATE ${SDL2_LINK_LIBRARIES} ${GLES_LINK_LIBRARIES} ${OPENAL_LINK_LIBRARIES}
                      pthread m dl)

set_property(SOURCE ${ROOT}/src/RWMBR/SDK/tool/png/rtpng.cpp APPEND PROPERTY COMPILE_OPTIONS
             -include ${CMAKE_CURRENT_SOURCE_DIR}/include/rtpng_compat.h)
