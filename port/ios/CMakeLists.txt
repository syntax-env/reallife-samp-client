# Native iOS (arm64) build of decompiled GTA:SA v2.10 + Hookless SA-MP 0.3.7.
# Shares the exact same src/ and port/samp/ codebase as Windows and Android.
# Designed for GitHub Actions macOS runners (unsigned/ad-hoc .ipa for sideloading).
cmake_minimum_required(VERSION 3.20)
project(gtasa-ios C CXX OBJCXX)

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
  message(FATAL_ERROR "port/ios/units.py failed")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${ROOT}/config/units.csv"
  "${ROOT}/config/thirdparty.csv"
  "${CMAKE_CURRENT_SOURCE_DIR}/units.py"
)
include("${CMAKE_BINARY_DIR}/units.cmake")

# SA-MP RakNet static library (vendored in thirdparty/raknet for standalone CI builds)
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

# Dear ImGui static library (vendored in thirdparty/imgui for standalone CI builds)
set(SAMP_IMGUI_DIR "${ROOT}/thirdparty/imgui")
add_library(samp_imgui STATIC
  "${SAMP_IMGUI_DIR}/imgui.cpp"
  "${SAMP_IMGUI_DIR}/imgui_draw.cpp"
  "${SAMP_IMGUI_DIR}/imgui_widgets.cpp"
)
target_include_directories(samp_imgui PUBLIC "${SAMP_IMGUI_DIR}")
target_compile_options(samp_imgui PRIVATE -w -fno-exceptions -fno-rtti)

# Opus codec static library (local thirdparty/opus or ../app/.../opus, or FetchContent on CI)
set(OPUS_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_CMAKE_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_SHARED_LIBRARY OFF CACHE BOOL "" FORCE)
set(OPUS_DISABLE_INTRINSICS OFF CACHE BOOL "" FORCE)

if(EXISTS "${ROOT}/thirdparty/opus/CMakeLists.txt")
  set(OPUS_DIR "${ROOT}/thirdparty/opus")
  add_subdirectory("${OPUS_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/opus_build" EXCLUDE_FROM_ALL)
elseif(EXISTS "${ROOT}/../app/src/main/cpp/opus/CMakeLists.txt")
  get_filename_component(OPUS_DIR "${ROOT}/../app/src/main/cpp/opus" ABSOLUTE)
  add_subdirectory("${OPUS_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/opus_build" EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(
    opus
    GIT_REPOSITORY https://github.com/xiph/opus.git
    GIT_TAG v1.5.2
    GIT_SHALLOW TRUE
  )
  FetchContent_MakeAvailable(opus)
  set(OPUS_DIR "${opus_SOURCE_DIR}")
endif()

add_subdirectory("${ROOT}/thirdparty/rnnoise" "${CMAKE_CURRENT_BINARY_DIR}/rnnoise_build" EXCLUDE_FROM_ALL)

file(GLOB IOS_APP_ICONS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/icons/*.png")
set_source_files_properties(${IOS_APP_ICONS} PROPERTIES MACOSX_PACKAGE_LOCATION ".")

add_executable(RealLifeSA MACOSX_BUNDLE
  ${IOS_APP_ICONS}
  ${GAME_SOURCES}
  "${CMAKE_CURRENT_SOURCE_DIR}/platform/OSWrapperIOS.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform/IOSApp.mm"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform/IosVoiceVpio.mm"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform/IntegrityIOS.cpp"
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
)

set(IOS_APP_VERSION "1.0.14" CACHE STRING "iOS CFBundleShortVersionString")
set(IOS_BUILD_NUMBER "14" CACHE STRING "iOS CFBundleVersion")

set_target_properties(RealLifeSA PROPERTIES
  MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
  MACOSX_BUNDLE_BUNDLE_NAME "RealLifeSA"
  MACOSX_BUNDLE_GUI_IDENTIFIER "com.reallife.samp"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "${IOS_APP_VERSION}"
  MACOSX_BUNDLE_BUNDLE_VERSION "${IOS_BUILD_NUMBER}"
  XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED "NO"
  XCODE_ATTRIBUTE_CODE_SIGNING_REQUIRED "NO"
  XCODE_ATTRIBUTE_CODE_SIGN_IDENTITY ""
)

target_include_directories(RealLifeSA PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${ROOT}/port/linux/include"
  "${ROOT}/src"
  "${ROOT}/src/OSWrapper"
  "${ROOT}/src/OSWrapper/OAL/Soft"
  "${ROOT}/src/OSWrapper/OS_AND/BUILD/jnilibs"
  "${ROOT}/thirdparty/nvidia-tegra"
  "${ROOT}/thirdparty"
  "${ROOT}/thirdparty/jpeg-6b"
  "${ROOT}/thirdparty/zlib-1.1.3"
  "${ROOT}/thirdparty/libpng-1.6.34"
  "${ROOT}/thirdparty/mpg123-1.13.3/Mobile"
  "${OPUS_DIR}/include"
  "${ROOT}/thirdparty/rnnoise/include"
  "${ROOT}/port/samp"
  "${ROOT}/port/samp/core"
  "${ROOT}/port/samp/pools"
  "${ROOT}/port/samp/ui"
)

target_compile_definitions(RealLifeSA PRIVATE
  SAMP_BUILD=1
  GTASA_IOS=1
  GLES_SILENCE_DEPRECATION=1
  PNG_ARM_NEON_OPT=0
)

target_compile_options(RealLifeSA PRIVATE
  -fno-strict-aliasing
  -fno-math-errno
  -w
  -include "${CMAKE_CURRENT_SOURCE_DIR}/include/gtasa_ios_compat.h"
  $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
  $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
  $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>
  $<$<COMPILE_LANGUAGE:OBJCXX>:-std=gnu++14>
)

set_property(SOURCE "${ROOT}/src/RWMBR/SDK/tool/png/rtpng.cpp" APPEND PROPERTY COMPILE_OPTIONS
  -include "${CMAKE_CURRENT_SOURCE_DIR}/include/rtpng_compat.h"
)

# IOSApp.mm calls real glBindFramebuffer directly when setting up g_iosDefaultFBO
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/platform/IOSApp.mm" APPEND PROPERTY COMPILE_DEFINITIONS
  GTASA_IOS_NO_FBO_REDIRECT=1
)

target_link_libraries(RealLifeSA PRIVATE
  samp_raknet
  samp_imgui
  opus
  rnnoise
  "-framework UIKit"
  "-framework Foundation"
  "-framework QuartzCore"
  "-framework OpenGLES"
  "-framework OpenAL"
  "-framework WebKit"
  "-framework AudioToolbox"
  "-framework AVFoundation"
  "-framework CoreGraphics"
  "-framework CoreText"
  "-framework GameController"
  "-framework Security"
  pthread
  m
  dl
  compression
)

# Optional shared Flutter pre-boot launcher UI (Flutter.framework + App.framework)
set(FLUTTER_FRAMEWORKS_DIR "" CACHE PATH "Path to Flutter Release frameworks directory")
if(FLUTTER_FRAMEWORKS_DIR AND EXISTS "${FLUTTER_FRAMEWORKS_DIR}")
  if(EXISTS "${FLUTTER_FRAMEWORKS_DIR}/Flutter.xcframework/ios-arm64/Flutter.framework")
    set(_FLUTTER_FW_DIR "${FLUTTER_FRAMEWORKS_DIR}/Flutter.xcframework/ios-arm64")
  elseif(EXISTS "${FLUTTER_FRAMEWORKS_DIR}/Flutter.framework")
    set(_FLUTTER_FW_DIR "${FLUTTER_FRAMEWORKS_DIR}")
  endif()

  if(EXISTS "${FLUTTER_FRAMEWORKS_DIR}/App.xcframework/ios-arm64/App.framework")
    set(_APP_FW_DIR "${FLUTTER_FRAMEWORKS_DIR}/App.xcframework/ios-arm64")
  elseif(EXISTS "${FLUTTER_FRAMEWORKS_DIR}/App.framework")
    set(_APP_FW_DIR "${FLUTTER_FRAMEWORKS_DIR}")
  endif()

  if(_FLUTTER_FW_DIR AND _APP_FW_DIR)
    message(STATUS "Enabling Flutter pre-boot launcher: Flutter=${_FLUTTER_FW_DIR}, App=${_APP_FW_DIR}")
    target_compile_definitions(RealLifeSA PRIVATE RL_HAS_FLUTTER_HEADERS=1)
    target_compile_options(RealLifeSA PRIVATE
      $<$<COMPILE_LANGUAGE:OBJCXX>:-F${_FLUTTER_FW_DIR}>
      $<$<COMPILE_LANGUAGE:OBJCXX>:-F${_APP_FW_DIR}>
    )
    target_link_options(RealLifeSA PRIVATE
      "-F${_FLUTTER_FW_DIR}"
      "-F${_APP_FW_DIR}"
      "-Wl,-rpath,@executable_path/Frameworks"
    )
    target_link_libraries(RealLifeSA PRIVATE
      "-framework Flutter"
      "-framework App"
    )
  else()
    message(WARNING "FLUTTER_FRAMEWORKS_DIR set (${FLUTTER_FRAMEWORKS_DIR}) but Flutter/App frameworks not found")
  endif()
endif()
