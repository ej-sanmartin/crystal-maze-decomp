#include "shader_loader.hpp"

#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace viewer {
namespace {

const char* ProfileDir() {
  switch (bgfx::getRendererType()) {
    case bgfx::RendererType::Metal:      return "metal";
    case bgfx::RendererType::Direct3D11:
    case bgfx::RendererType::Direct3D12: return "dx11";
    case bgfx::RendererType::Vulkan:     return "spirv";
    default:                             return "glsl";
  }
}

bgfx::ShaderHandle LoadShader(const char* name) {
  const std::string path =
      std::string(CMR_SHADER_DIR) + "/" + ProfileDir() + "/" + name + ".sc.bin";
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    return BGFX_INVALID_HANDLE;
  }
  std::vector<char> bytes((std::istreambuf_iterator<char>(in)),
                          std::istreambuf_iterator<char>());
  const bgfx::Memory* mem =
      bgfx::copy(bytes.data(), static_cast<std::uint32_t>(bytes.size()));
  return bgfx::createShader(mem);
}

}  // namespace

bgfx::ProgramHandle LoadProgram(const char* vs_name, const char* fs_name) {
  bgfx::ShaderHandle vs = LoadShader(vs_name);
  bgfx::ShaderHandle fs = LoadShader(fs_name);
  if (!bgfx::isValid(vs) || !bgfx::isValid(fs)) {
    return BGFX_INVALID_HANDLE;
  }
  return bgfx::createProgram(vs, fs, /*destroyShaders=*/true);
}

}  // namespace viewer
