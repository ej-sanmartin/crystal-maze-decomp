// Minimal Dear ImGui renderer for bgfx (platform input comes from the SDL3
// backend). Owns its GPU resources (RAII).
#ifndef CMR_VIEWER_IMGUI_BGFX_HPP_
#define CMR_VIEWER_IMGUI_BGFX_HPP_

#include <bgfx/bgfx.h>
#include <imgui.h>

namespace viewer {

class ImGuiBgfx {
 public:
  // `view_id` is the bgfx view that UI draws into (use a high id).
  explicit ImGuiBgfx(bgfx::ViewId view_id);
  ~ImGuiBgfx();
  ImGuiBgfx(const ImGuiBgfx&) = delete;
  ImGuiBgfx& operator=(const ImGuiBgfx&) = delete;

  bool ok() const { return bgfx::isValid(program_); }

  // Submits the draw lists produced by ImGui::Render().
  void Render(ImDrawData* draw_data);

 private:
  bgfx::ViewId view_;
  bgfx::VertexLayout layout_;
  bgfx::ProgramHandle program_ = BGFX_INVALID_HANDLE;
  bgfx::TextureHandle font_ = BGFX_INVALID_HANDLE;
  bgfx::UniformHandle sampler_ = BGFX_INVALID_HANDLE;
};

}  // namespace viewer

#endif  // CMR_VIEWER_IMGUI_BGFX_HPP_
