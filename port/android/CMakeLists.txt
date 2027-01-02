cmake_minimum_required(VERSION 3.18)
project(gtasa-android C CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_EXTENSIONS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

get_filename_component(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(ANDROID_ABI STREQUAL "arm64-v8a")
  set(GTASA_ARCH "arm64")
elseif(ANDROID_ABI STREQUAL "armeabi-v7a")
  set(GTASA_ARCH "armv7")
else()
  message(FATAL_ERROR "Unsupported ANDROID_ABI: ${ANDROID_ABI} (expected arm64-v8a or armeabi-v7a)")
endif()

if(NOT Python3_EXECUTABLE)
  find_program(Python3_EXECUTABLE NAMES python3 python
    PATHS
      "${ANDROID_NDK}/toolchains/llvm/prebuilt/windows-x86_64/python3"
      "${ANDROID_NDK}/toolchains/llvm/prebuilt/linux-x86_64/python3/bin"
      "${ANDROID_NDK}/toolchains/llvm/prebuilt/darwin-x86_64/python3/bin"
    NO_CMAKE_FIND_ROOT_PATH
  )
endif()
if(NOT Python3_EXECUTABLE)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
endif()
execute_process(
  COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/units.py" "${ROOT}" "${GTASA_ARCH}"
  OUTPUT_FILE "${CMAKE_BINARY_DIR}/units.cmake"
  RESULT_VARIABLE UNITS_RESULT
)
if(UNITS_RESULT)
  message(FATAL_ERROR "port/android/units.py failed with code ${UNITS_RESULT}")
endif()

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${ROOT}/config/units.csv"
  "${ROOT}/config/units-arm64.csv"
  "${ROOT}/config/thirdparty.csv"
  "${CMAKE_CURRENT_SOURCE_DIR}/units.py"
)
include("${CMAKE_BINARY_DIR}/units.cmake")

# SA-MP RakNet static library
set(SAMP_RAKNET_DIR "${ROOT}/thirdparty/raknet")
file(GLOB SAMP_RAKNET_SOURCES CONFIGURE_DEPENDS
  "${SAMP_RAKNET_DIR}/*.cpp"
  "${SAMP_RAKNET_DIR}/SAMP/*.cpp"
)
add_library(samp_raknet STATIC ${SAMP_RAKNET_SOURCES})
target_include_directories(samp_raknet PUBLIC
  "${SAMP_RAKNET_DIR}"
  "${SAMP_RAKNET_DIR}/SAMP"
)
target_include_directories(samp_raknet PRIVATE
  "${ROOT}/port/samp/raknet_shim"
)
target_compile_definitions(samp_raknet PRIVATE SAMP_STANDALONE_RAKNET=1 RAKSAMP_CLIENT=1)
set_target_properties(samp_raknet PROPERTIES CXX_STANDARD 17 CXX_EXTENSIONS ON)
if(GTASA_ARCH STREQUAL "armv7")
  target_compile_definitions(samp_raknet PRIVATE VER_x32=1)
endif()
target_compile_options(samp_raknet PRIVATE -w -fno-strict-aliasing -std=gnu++17)

# Opus codec static library
set(OPUS_DIR "${ROOT}/thirdparty/opus")
set(OPUS_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_CMAKE_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
add_subdirectory("${OPUS_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/opus_build" EXCLUDE_FROM_ALL)
add_subdirectory("${ROOT}/thirdparty/rnnoise" "${CMAKE_CURRENT_BINARY_DIR}/rnnoise_build" EXCLUDE_FROM_ALL)

# Dear ImGui static library
set(SAMP_IMGUI_DIR "${ROOT}/thirdparty/imgui")
add_library(samp_imgui STATIC
  "${SAMP_IMGUI_DIR}/imgui.cpp"
  "${SAMP_IMGUI_DIR}/imgui_draw.cpp"
  "${SAMP_IMGUI_DIR}/imgui_widgets.cpp"
)
target_include_directories(samp_imgui PUBLIC "${SAMP_IMGUI_DIR}")
target_compile_options(samp_imgui PRIVATE -w -fno-exceptions -fno-rtti)

add_library(GTASA SHARED
  ${GAME_SOURCES}
  "${CMAKE_CURRENT_SOURCE_DIR}/Stubs.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/IntegrityAndroid.cpp"
  "${ROOT}/port/samp/samp_engine_hooks.cpp"
  "${ROOT}/port/samp/core/SampClient.cpp"
  "${ROOT}/port/samp/core/SampAudioStream.cpp"
  "${ROOT}/port/samp/core/SampRpcWorld.cpp"
  "${ROOT}/port/samp/pools/SampWorldPools.cpp"
  "${ROOT}/port/samp/ui/SampOverlay.cpp"
  "${ROOT}/port/samp/ui/SampPauseMenu.cpp"
  "${ROOT}/port/samp/ui/SampShapedText.cpp"
  "${ROOT}/port/samp/ui/Minimap3D.cpp"
  "${ROOT}/port/samp/reallife/RealLifeProtocols.cpp"
  "${ROOT}/port/samp/reallife/FireworkSystem.cpp"
  "${ROOT}/port/samp/reallife/FashionFxSystem.cpp"
  "${ROOT}/port/samp/reallife/WeaponSkinSystem.cpp"
  "${ROOT}/port/samp/reallife/ClientIntegrity.cpp"
  "${ROOT}/port/samp/reallife/ImgCrypto.cpp"
  "${ROOT}/port/samp/reallife/OutfitSystem.cpp"
  "${ROOT}/port/samp/reallife/OmpCefCrypto.cpp"
  "${ROOT}/port/samp/reallife/OmpCefKcp.cpp"
  "${ROOT}/port/samp/reallife/OmpCefHandshake.cpp"
  "${ROOT}/port/samp/reallife/CinematicCam.cpp"
  "${ROOT}/port/samp/reallife/VoiceAec.cpp"
  "${ROOT}/port/samp/reallife/SampVoiceClient.cpp"
)

target_include_directories(GTASA PRIVATE
  "${ROOT}/src"
  "${ROOT}/port/samp"
  "${ROOT}/port/samp/core"
  "${ROOT}/port/samp/pools"
  "${ROOT}/port/samp/ui"
  "${ROOT}/src/OSWrapper/OAL/Soft"
  "${OPUS_DIR}/include"
  "${ROOT}/thirdparty/rnnoise/include"
)

target_compile_definitions(GTASA PRIVATE
  SAMP_BUILD=1
)

target_compile_options(GTASA PRIVATE
  -fno-strict-aliasing
  -fno-math-errno
  -w
  $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
  $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
)

if(GTASA_ARCH STREQUAL "arm64")
  target_compile_options(GTASA PRIVATE -ffp-contract=fast)
  target_link_options(GTASA PRIVATE -Wl,-z,max-page-size=16384)
elseif(GTASA_ARCH STREQUAL "armv7")
  target_compile_options(GTASA PRIVATE -mfpu=neon)
endif()

target_link_libraries(GTASA PRIVATE
  samp_raknet
  samp_imgui
  opus
  rnnoise
  android
  log
  EGL
  GLESv2
  OpenSLES
  m
  dl
)
