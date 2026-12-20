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

include("${CMAKE_CURRENT_LIST_DIR}/cmr_app.cmake")  # cmr_add_app()

if(CMR_APPS_FILE)
  include("${CMR_APPS_FILE}")
endif()
