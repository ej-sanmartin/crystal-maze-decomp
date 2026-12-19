# Generic host build for lifted PE32 applications (x86recomp runtime).
#
# Third-party sources stay outside the tracked tree. tools/recomp/cmr_recomp.py
# writes the app list (CMR_APPS_FILE, one cmr_add_app() call per app) and
# drives this project; see docs/RECOMP_EVALUATION.md.
#
#   cmake -S experiments/recomp_host -B local/build/recomp_host \
#     -DX86RECOMP_DIR=local/third_party/recomp/x86recomp \
#     -DCMR_APPS_FILE=local/recomp/apps.cmake
cmake_minimum_required(VERSION 3.25)
project(cmr_recomp_host LANGUAGES C CXX)

set(X86RECOMP_DIR "" CACHE PATH "x86recomp checkout")
set(CMR_APPS_FILE "" CACHE FILEPATH "Generated list of cmr_add_app() calls")
set(RECOMP_LLVM_ROOT "/opt/homebrew/opt/llvm@22" CACHE PATH "")

set(CMAKE_LINK_DEPENDS_NO_SHARED ON)
enable_testing()
add_subdirectory("${X86RECOMP_DIR}" x86recomp EXCLUDE_FROM_ALL)

# cmr_add_app(NAME <n> GEN_DIR <dir> [DLLS a.dll;b.dll] [LIBS recomp_d3d7;...])
# One executable per lifted application: the lifter's function table is
# linked in (recomp_add_lifted), the guest image is read at run time.
function(cmr_add_app)
  cmake_parse_arguments(A "" "NAME;GEN_DIR" "DLLS;LIBS" ${ARGN})
  recomp_add_lifted(${A_NAME}_lifted "${A_GEN_DIR}")
  add_executable(${A_NAME} "${CMAKE_CURRENT_SOURCE_DIR}/host_main.cpp"
                 $<TARGET_OBJECTS:${A_NAME}_lifted>)
  target_link_libraries(${A_NAME} PRIVATE recomp_runtime ${A_LIBS})
  target_compile_features(${A_NAME} PRIVATE cxx_std_20)
  string(REPLACE ";" "," _dlls "${A_DLLS}")
  target_compile_definitions(${A_NAME} PRIVATE
    CMR_APP_ID="${A_NAME}" CMR_APP_DLLS="${_dlls}")
endfunction()

if(CMR_APPS_FILE)
  include("${CMR_APPS_FILE}")
endif()
