// Loads precompiled bgfx shader programs from the build-time output folder.
#ifndef CMR_VIEWER_SHADER_LOADER_HPP_
#define CMR_VIEWER_SHADER_LOADER_HPP_

#include <bgfx/bgfx.h>

namespace viewer {

// Creates a program from `<shader dir>/<profile>/<vs>.sc.bin` and `<fs>.sc.bin`.
// Returns an invalid handle (check bgfx::isValid) if a file is missing.
bgfx::ProgramHandle LoadProgram(const char* vs_name, const char* fs_name);

}  // namespace viewer

#endif  // CMR_VIEWER_SHADER_LOADER_HPP_
