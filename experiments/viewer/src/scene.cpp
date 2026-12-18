#include "scene.hpp"

#include <array>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "shader_loader.hpp"

namespace viewer {
namespace {

struct Vertex {
  float x, y, z;
  std::uint32_t abgr;
};

constexpr std::uint32_t Pack(float r, float g, float b) {
  return 0xff000000u | (static_cast<std::uint32_t>(b * 255.0f) << 16) |
         (static_cast<std::uint32_t>(g * 255.0f) << 8) |
         static_cast<std::uint32_t>(r * 255.0f);
}

// Unit cube (0..1 in x/z, 0..1 in y) with per-face baked shading.
constexpr std::array<Vertex, 24> MakeCube() {
  constexpr std::uint32_t top = Pack(1.00f, 1.00f, 1.00f);
  constexpr std::uint32_t left = Pack(0.70f, 0.70f, 0.70f);
  constexpr std::uint32_t right = Pack(0.45f, 0.45f, 0.45f);
  constexpr std::uint32_t other = Pack(0.58f, 0.58f, 0.58f);
  return {{
      // +Y (top)
      {0, 1, 0, top}, {1, 1, 0, top}, {1, 1, 1, top}, {0, 1, 1, top},
      // -Y (bottom)
      {0, 0, 1, other}, {1, 0, 1, other}, {1, 0, 0, other}, {0, 0, 0, other},
      // +X
      {1, 0, 0, right}, {1, 0, 1, right}, {1, 1, 1, right}, {1, 1, 0, right},
      // -X
      {0, 0, 1, other}, {0, 0, 0, other}, {0, 1, 0, other}, {0, 1, 1, other},
      // +Z
      {0, 0, 1, left}, {1, 0, 1, left}, {1, 1, 1, left}, {0, 1, 1, left},
      // -Z
      {1, 0, 0, other}, {0, 0, 0, other}, {0, 1, 0, other}, {1, 1, 0, other},
  }};
}

constexpr std::array<std::uint16_t, 36> MakeIndices() {
  std::array<std::uint16_t, 36> out{};
  for (std::uint16_t f = 0; f < 6; ++f) {
    const std::uint16_t b = static_cast<std::uint16_t>(f * 4);
    const std::array<std::uint16_t, 6> quad = {0, 1, 2, 0, 2, 3};
    for (std::size_t i = 0; i < 6; ++i) {
      out[f * 6 + i] = static_cast<std::uint16_t>(b + quad[i]);
    }
  }
  return out;
}

// Static storage (not a local) because bgfx::makeRef needs memory that lives
// until the frame after creation.
constexpr auto kCube = MakeCube();
constexpr auto kIndices = MakeIndices();

// Deterministic hash noise in [0, 1).
float Hash(int x, int z) {
  std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u +
                    static_cast<std::uint32_t>(z) * 668265263u;
  h = (h ^ (h >> 13)) * 1274126177u;
  h ^= h >> 16;
  return static_cast<float>(h & 0xffffu) / 65536.0f;
}

}  // namespace

Scene::Scene() {
  layout_.begin()
      .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
      .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
      .end();
  vbh_ = bgfx::createVertexBuffer(
      bgfx::makeRef(kCube.data(), sizeof(Vertex) * kCube.size()), layout_);
  ibh_ = bgfx::createIndexBuffer(
      bgfx::makeRef(kIndices.data(), sizeof(std::uint16_t) * kIndices.size()));
  program_ = LoadProgram("vs_color", "fs_color");
}

Scene::~Scene() {
  if (bgfx::isValid(program_)) bgfx::destroy(program_);
  if (bgfx::isValid(ibh_)) bgfx::destroy(ibh_);
  if (bgfx::isValid(vbh_)) bgfx::destroy(vbh_);
}

float Scene::TileHeight(int ix, int iz) const {
  const float base = 0.4f + 1.6f * Hash(ix, iz);
  return base + 0.15f * std::sin(phase_ + 0.7f * static_cast<float>(ix + iz));
}

void Scene::Update(float dt) { phase_ += dt * 2.0f; }

void Scene::Draw(bgfx::ViewId view, const Camera& camera, int width,
                 int height) {
  const float aspect =
      height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.f;
  const float yaw = glm::radians(camera.yaw_degrees);
  const float pitch = glm::radians(camera.pitch_degrees);
  const glm::vec3 target(kGrid * 0.5f, 0.5f, kGrid * 0.5f);
  const glm::vec3 offset(std::cos(pitch) * std::sin(yaw), std::sin(pitch),
                         std::cos(pitch) * std::cos(yaw));
  const glm::mat4 v = glm::lookAtLH(target + offset * 40.0f, target,
                                    glm::vec3(0, 1, 0));
  const float h = camera.zoom;
  const glm::mat4 p = bgfx::getCaps()->homogeneousDepth
                          ? glm::orthoLH_NO(-h * aspect, h * aspect, -h, h,
                                            0.1f, 100.0f)
                          : glm::orthoLH_ZO(-h * aspect, h * aspect, -h, h,
                                            0.1f, 100.0f);
  bgfx::setViewTransform(view, glm::value_ptr(v), glm::value_ptr(p));
  bgfx::setViewRect(view, 0, 0, static_cast<std::uint16_t>(width),
                    static_cast<std::uint16_t>(height));
  if (!ok()) {
    return;
  }
  for (int iz = 0; iz < kGrid; ++iz) {
    for (int ix = 0; ix < kGrid; ++ix) {
      const float tile_h = TileHeight(ix, iz);
      glm::mat4 m = glm::translate(
          glm::mat4(1.0f),
          glm::vec3(static_cast<float>(ix), 0.0f, static_cast<float>(iz)));
      m = glm::scale(m, glm::vec3(0.94f, tile_h, 0.94f));
      bgfx::setTransform(glm::value_ptr(m));
      bgfx::setVertexBuffer(0, vbh_);
      bgfx::setIndexBuffer(ibh_);
      bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A |
                     BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS);
      bgfx::submit(view, program_);
    }
  }
}

}  // namespace viewer
