# SDL3 + bgfx + GLM + Dear ImGui viewer over synthetic data.
# Dependencies other than SDL3 are fetched at configure time (network needed).
include(FetchContent)

find_package(SDL3 CONFIG REQUIRED)

FetchContent_Declare(glm
  GIT_REPOSITORY https://github.com/g-truc/glm.git
  GIT_TAG 1.0.3
  GIT_SHALLOW TRUE)
FetchContent_Declare(imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG v1.91.9b
  GIT_SHALLOW TRUE)
FetchContent_Declare(bgfx_cmake
  GIT_REPOSITORY https://github.com/bkaradzic/bgfx.cmake.git
  GIT_TAG v1.178.9699-627
  GIT_SUBMODULES_RECURSE TRUE
  GIT_SHALLOW TRUE)

set(BGFX_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS ON CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS_BIN2C OFF CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS_GEOMETRY OFF CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS_TEXTURE OFF CACHE BOOL "" FORCE)
set(BGFX_INSTALL OFF CACHE BOOL "" FORCE)
set(BGFX_CUSTOM_TARGETS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(glm imgui bgfx_cmake)

add_library(imgui_lib STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp)
target_include_directories(imgui_lib PUBLIC ${imgui_SOURCE_DIR}
                                            ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui_lib PUBLIC SDL3::SDL3)

# Compile shaders for the current platform's bgfx profile.
set(SHADER_OUT ${CMAKE_CURRENT_BINARY_DIR}/shaders)
FetchContent_GetProperties(bgfx SOURCE_DIR BGFX_SRC_DIR)
set(SHADER_INC ${BGFX_SRC_DIR}/src)
bgfx_compile_shaders(TYPE VERTEX SHADERS shaders/vs_color.sc
  VARYING_DEF ${CMAKE_CURRENT_SOURCE_DIR}/shaders/varying.def.sc
  OUTPUT_DIR ${SHADER_OUT} INCLUDE_DIRS ${SHADER_INC}
  OUT_FILES_VAR VS_COLOR)
bgfx_compile_shaders(TYPE FRAGMENT SHADERS shaders/fs_color.sc
  VARYING_DEF ${CMAKE_CURRENT_SOURCE_DIR}/shaders/varying.def.sc
  OUTPUT_DIR ${SHADER_OUT} INCLUDE_DIRS ${SHADER_INC}
  OUT_FILES_VAR FS_COLOR)
bgfx_compile_shaders(TYPE VERTEX SHADERS shaders/vs_ui.sc
  VARYING_DEF ${CMAKE_CURRENT_SOURCE_DIR}/shaders/varying.def.sc
  OUTPUT_DIR ${SHADER_OUT} INCLUDE_DIRS ${SHADER_INC}
  OUT_FILES_VAR VS_UI)
bgfx_compile_shaders(TYPE FRAGMENT SHADERS shaders/fs_ui.sc
  VARYING_DEF ${CMAKE_CURRENT_SOURCE_DIR}/shaders/varying.def.sc
  OUTPUT_DIR ${SHADER_OUT} INCLUDE_DIRS ${SHADER_INC}
  OUT_FILES_VAR FS_UI)

add_executable(cmr_viewer
  src/main.cpp src/window.cpp src/imgui_bgfx.cpp src/scene.cpp
  src/panels.cpp src/shader_loader.cpp
  ${VS_COLOR} ${FS_COLOR} ${VS_UI} ${FS_UI})
target_include_directories(cmr_viewer PRIVATE src)
target_compile_definitions(cmr_viewer PRIVATE
  CMR_SHADER_DIR="${SHADER_OUT}" GLM_FORCE_DEPTH_ZERO_TO_ONE)
target_link_libraries(cmr_viewer PRIVATE cmr_core bgfx bx bimg glm::glm
                                         imgui_lib SDL3::SDL3)
cmr_target_options(cmr_viewer)
