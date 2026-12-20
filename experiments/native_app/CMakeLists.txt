# Native macOS (arm64) application: the synthetic multi-module workload
# and the integrated app, lifted by x86recomp, linked with the HLE runtime,
# as CMRNative.app.
# tools/native/cmr_native.py drives this project (configure, build, bundle);
# build and run with:
#   python3 tools/native/cmr_native.py build [--config Debug|Release]
#   python3 tools/native/cmr_native.py run
cmake_minimum_required(VERSION 3.25)
set(CMAKE_OSX_ARCHITECTURES arm64 CACHE STRING "")
project(cmr_native LANGUAGES C CXX)

set(X86RECOMP_DIR "" CACHE PATH "x86recomp checkout")
set(CMR_NATIVE_GEN_DIR "" CACHE PATH "Lifter output of the synthetic app")
set(CMR_NATIVE_DLLS "synth_geo.dll;synth_io.dll" CACHE STRING "Lifted DLLs")
set(CMR_NATIVE_GUEST_DIR "" CACHE PATH "Directory with synth.exe and its DLLs")
set(CMR_NATIVE_DATA_DIR "" CACHE PATH "Generated hle.tsv and census.tsv")
set(CMR_NATIVE_INTEG_GEN_DIR "" CACHE PATH "Lifter output of the integrated app")
set(CMR_NATIVE_INTEG_DLLS
    "idep_a.dll;idep_b.dll;fwd.dll;ifail.dll;isrv.dll" CACHE STRING
    "Lifted DLLs of the integrated app")
set(CMR_NATIVE_INTEG_GUEST_DIR "" CACHE PATH "Directory with interop.exe and its files")
set(RECOMP_LLVM_ROOT "/opt/homebrew/opt/llvm@22" CACHE PATH "")
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
# Debug symbols in every configuration: the bundler extracts a dSYM and the
# crash reports are symbolicated against it.
set(CMAKE_C_FLAGS_RELEASE "-O2 -g")
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -g")

set(CMAKE_LINK_DEPENDS_NO_SHARED ON)
add_subdirectory("${X86RECOMP_DIR}" x86recomp EXCLUDE_FROM_ALL)
include("${CMAKE_CURRENT_SOURCE_DIR}/../recomp_host/cmr_app.cmake")

cmr_add_app(NAME cmr-native GEN_DIR "${CMR_NATIVE_GEN_DIR}"
  DLLS "${CMR_NATIVE_DLLS}" LIBS "recomp_d3d7;recomp_dsound"
  MAIN app_main.cpp SOURCES app_log.cpp app_diag.cpp app_report.cpp)
target_compile_definitions(cmr-native PRIVATE CMR_BUILD_CONFIG="${CMAKE_BUILD_TYPE}")
target_compile_options(cmr-native PRIVATE -Wall -Wextra -Wno-unused-parameter)

# The integrated app: the same launcher over the interop guest (DLL chain,
# COM server, type library, DirectDraw 1, DirectInput, DirectSound).
cmr_add_app(NAME cmr-native-integ GEN_DIR "${CMR_NATIVE_INTEG_GEN_DIR}"
  DLLS "${CMR_NATIVE_INTEG_DLLS}"
  LIBS "recomp_d3d7;recomp_dsound;recomp_dinput8"
  MAIN app_main.cpp SOURCES app_log.cpp app_diag.cpp app_report.cpp)
target_compile_definitions(cmr-native-integ PRIVATE
  CMR_BUILD_CONFIG="${CMAKE_BUILD_TYPE}" CMR_GUEST_EXE="interop.exe"
  CMR_GUEST_SUBDIR="guest-integ" CMR_DEFAULT_GROUP="integ")
target_compile_options(cmr-native-integ PRIVATE -Wall -Wextra -Wno-unused-parameter)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(CMR_APP_BUNDLE "${CMAKE_BINARY_DIR}/CMRNative.app")
add_custom_target(cmr_native_app ALL
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/native/bundle.py"
          --exe "$<TARGET_FILE:cmr-native>" --app "${CMR_APP_BUNDLE}"
          --guest "${CMR_NATIVE_GUEST_DIR}" --data "${CMR_NATIVE_DATA_DIR}"
          --extra-exe "$<TARGET_FILE:cmr-native-integ>"
          --extra-guest "${CMR_NATIVE_INTEG_GUEST_DIR}"
          --config "${CMAKE_BUILD_TYPE}"
  DEPENDS cmr-native cmr-native-integ VERBATIM)
