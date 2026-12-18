// Procedural isometric tile field built from original synthetic data.
#ifndef CMR_VIEWER_SCENE_HPP_
#define CMR_VIEWER_SCENE_HPP_

#include <cstdint>

#include <bgfx/bgfx.h>
#include <glm/glm.hpp>

namespace viewer {

struct Camera {
  float yaw_degrees = 45.0f;
  float pitch_degrees = 35.264f;  // True isometric elevation.
  float zoom = 9.0f;              // Half-height of the view volume (world units).
};

class Scene {
 public:
  static constexpr int kGrid = 14;

  Scene();
  ~Scene();
  Scene(const Scene&) = delete;
  Scene& operator=(const Scene&) = delete;

  bool ok() const { return bgfx::isValid(program_); }

  // Fixed-rate simulation tick (seconds per step).
  void Update(float dt);

  // Draws into `view` with an orthographic isometric camera.
  void Draw(bgfx::ViewId view, const Camera& camera, int width, int height);

 private:
  float TileHeight(int ix, int iz) const;

  bgfx::VertexLayout layout_;
  bgfx::VertexBufferHandle vbh_ = BGFX_INVALID_HANDLE;
  bgfx::IndexBufferHandle ibh_ = BGFX_INVALID_HANDLE;
  bgfx::ProgramHandle program_ = BGFX_INVALID_HANDLE;
  float phase_ = 0.0f;
};

}  // namespace viewer

#endif  // CMR_VIEWER_SCENE_HPP_
