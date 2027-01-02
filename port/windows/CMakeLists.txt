# Native Windows (CLANG64 / x86_64) build of decompiled GTA:SA v2.10 + Hookless SA-MP 0.3.7.
# Shares the exact same src/ and port/samp/ codebase as Android and iOS.
cmake_minimum_required(VERSION 3.16)
project(gtasa-windows C CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_EXTENSIONS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

get_filename_component(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
execute_process(
  COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/units.py" "${ROOT}"
  OUTPUT_FILE "${CMAKE_BINARY_DIR}/units.cmake"
  RESULT_VARIABLE UNITS_RESULT
)
if(UNITS_RESULT)
  message(FATAL_ERROR "port/windows/units.py failed")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${ROOT}/config/units.csv"
  "${ROOT}/config/thirdparty.csv"
  "${CMAKE_CURRENT_SOURCE_DIR}/units.py"
)
include("${CMAKE_BINARY_DIR}/units.cmake")

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED sdl2)
pkg_check_modules(OPENAL REQUIRED openal)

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
target_compile_options(samp_raknet PRIVATE -w -fno-strict-aliasing -std=gnu++17)

# Dear ImGui static library
set(SAMP_IMGUI_DIR "${ROOT}/thirdparty/imgui")
add_library(samp_imgui STATIC
  "${SAMP_IMGUI_DIR}/imgui.cpp"
  "${SAMP_IMGUI_DIR}/imgui_draw.cpp"
  "${SAMP_IMGUI_DIR}/imgui_widgets.cpp"
)
target_include_directories(samp_imgui PUBLIC "${SAMP_IMGUI_DIR}")
target_compile_options(samp_imgui PRIVATE -w -fno-exceptions -fno-rtti)

add_executable(gtasa
  ${GAME_SOURCES}
  "${CMAKE_CURRENT_SOURCE_DIR}/platform/OSWrapperWindows.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform/Input.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform/Stubs.cpp"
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
  "${CMAKE_CURRENT_SOURCE_DIR}/platform/CefWebView2Win.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform/CefOsrWin.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform/DiscordRpcWin.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform/IntegrityWin.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform/WinVoiceLoopback.cpp"
)

target_include_directories(gtasa PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${ROOT}/port/linux/include"
  "${ROOT}/src"
  "${ROOT}/src/OSWrapper"
  "${ROOT}/src/OSWrapper/OS_AND/BUILD/jnilibs"
  "${ROOT}/thirdparty/nvidia-tegra"
  "${ROOT}/thirdparty"
  "${ROOT}/thirdparty/jpeg-6b"
  "${ROOT}/thirdparty/zlib-1.1.3"
  "${ROOT}/thirdparty/libpng-1.6.34"
  "${ROOT}/thirdparty/mpg123-1.13.3/Mobile"
  "${ROOT}/thirdparty/webview2"
  "${ROOT}/thirdparty/cef"
  "${ROOT}/thirdparty/opus/include"
  "${ROOT}/thirdparty/rnnoise/include"
  "${ROOT}/port/samp"
  "${ROOT}/port/samp/core"
  "${ROOT}/port/samp/pools"
  "${ROOT}/port/samp/ui"
  ${SDL2_INCLUDE_DIRS}
  ${OPENAL_INCLUDE_DIRS}
)

target_compile_definitions(gtasa PRIVATE
  SAMP_BUILD=1
  GTASA_WINDOWS=1
  PNG_ARM_NEON_OPT=0
)

target_compile_options(gtasa PRIVATE
  -fno-strict-aliasing
  -fno-math-errno
  -w
  -include "${CMAKE_CURRENT_SOURCE_DIR}/include/gtasa_windows_compat.h"
  $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
  $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
)

set_property(SOURCE "${ROOT}/src/RWMBR/SDK/tool/png/rtpng.cpp" APPEND PROPERTY COMPILE_OPTIONS
  -include "${CMAKE_CURRENT_SOURCE_DIR}/include/rtpng_compat.h"
)

target_link_directories(gtasa PRIVATE
  ${SDL2_LIBRARY_DIRS}
  ${OPENAL_LIBRARY_DIRS}
)

set(OPUS_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_CMAKE_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
add_subdirectory("${ROOT}/thirdparty/opus" opus_build EXCLUDE_FROM_ALL)
add_subdirectory("${ROOT}/thirdparty/rnnoise" rnnoise_build EXCLUDE_FROM_ALL)

target_link_libraries(gtasa PRIVATE
  samp_raknet
  samp_imgui
  opus
  rnnoise
  ${SDL2_LIBRARIES}
  GLESv2
  EGL
  ${OPENAL_LIBRARIES}
  pthread
  ws2_32
  winmm
  ole32
  dwmapi
  m
)

add_custom_command(TARGET gtasa POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${ROOT}/thirdparty/webview2/WebView2Loader.dll"
    "$<TARGET_FILE_DIR:gtasa>/WebView2Loader.dll"
)

# Dedicated minimal CEF subprocess executable (<build>/cef/cef_helper.exe)
add_executable(cef_helper WIN32
  "${CMAKE_CURRENT_SOURCE_DIR}/platform/CefHelperMain.cpp"
)
target_include_directories(cef_helper PRIVATE "${ROOT}/thirdparty/cef")
set_target_properties(cef_helper PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/cef"
)
add_dependencies(gtasa cef_helper)
