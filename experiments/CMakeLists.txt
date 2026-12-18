cmake_minimum_required(VERSION 3.24)
project(cmr_experiments LANGUAGES CXX)

# Original, synthetic-data experiments for general engineering techniques
# uncovered during the Crystal Maze research. They do not reproduce the game.

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(CMR_SANITIZE "Enable ASan+UBSan (Clang/GCC)" ON)
option(CMR_BUILD_VIEWER "Build the SDL3+bgfx+GLM+ImGui viewer (needs network)" OFF)

function(cmr_target_options target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic
                                             -Wconversion -Wshadow)
    if(CMR_SANITIZE)
      target_compile_options(${target} PRIVATE -fsanitize=address,undefined
                                               -fno-omit-frame-pointer)
      target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
  endif()
endfunction()

add_library(cmr_core STATIC
  core/src/byte_reader.cpp
  core/src/tagged_file.cpp
  core/src/glyph_table.cpp
  core/src/resource_registry.cpp
  core/src/fixed_step.cpp)
target_include_directories(cmr_core PUBLIC core/include)
target_compile_features(cmr_core PUBLIC cxx_std_20)
cmr_target_options(cmr_core)

enable_testing()
add_executable(cmr_core_tests core/tests/core_tests.cpp)
target_link_libraries(cmr_core_tests PRIVATE cmr_core)
cmr_target_options(cmr_core_tests)
add_test(NAME cmr_core_tests COMMAND cmr_core_tests)

if(CMR_BUILD_VIEWER)
  add_subdirectory(viewer)
endif()
