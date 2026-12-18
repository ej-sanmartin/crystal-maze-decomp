#include "imgui_bgfx.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "shader_loader.hpp"

namespace viewer {

ImGuiBgfx::ImGuiBgfx(bgfx::ViewId view_id) : view_(view_id) {
  layout_.begin()
      .add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float)
      .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
      .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
      .end();
  program_ = LoadProgram("vs_ui", "fs_ui");
  sampler_ = bgfx::createUniform("s_tex", bgfx::UniformType::Sampler);

  ImGuiIO& io = ImGui::GetIO();
  unsigned char* pixels = nullptr;
  int width = 0;
  int height = 0;
  io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
  font_ = bgfx::createTexture2D(
      static_cast<std::uint16_t>(width), static_cast<std::uint16_t>(height),
      false, 1, bgfx::TextureFormat::RGBA8, 0,
      bgfx::copy(pixels, static_cast<std::uint32_t>(width * height * 4)));
  io.Fonts->SetTexID(static_cast<ImTextureID>(font_.idx));
}

ImGuiBgfx::~ImGuiBgfx() {
  if (bgfx::isValid(font_)) bgfx::destroy(font_);
  if (bgfx::isValid(sampler_)) bgfx::destroy(sampler_);
  if (bgfx::isValid(program_)) bgfx::destroy(program_);
}

void ImGuiBgfx::Render(ImDrawData* dd) {
  const int fb_w = static_cast<int>(dd->DisplaySize.x * dd->FramebufferScale.x);
  const int fb_h = static_cast<int>(dd->DisplaySize.y * dd->FramebufferScale.y);
  if (fb_w <= 0 || fb_h <= 0 || !ok()) {
    return;
  }
  const glm::mat4 ortho = glm::orthoLH_ZO(
      dd->DisplayPos.x, dd->DisplayPos.x + dd->DisplaySize.x,
      dd->DisplayPos.y + dd->DisplaySize.y, dd->DisplayPos.y, 0.0f, 1000.0f);
  const glm::mat4 identity(1.0f);
  bgfx::setViewTransform(view_, glm::value_ptr(identity),
                         glm::value_ptr(ortho));
  bgfx::setViewRect(view_, 0, 0, static_cast<std::uint16_t>(fb_w),
                    static_cast<std::uint16_t>(fb_h));
  const ImVec2 clip_off = dd->DisplayPos;
  const ImVec2 clip_scale = dd->FramebufferScale;
  const bool index32 = sizeof(ImDrawIdx) == 4;

  for (int n = 0; n < dd->CmdListsCount; ++n) {
    const ImDrawList* list = dd->CmdLists[n];
    const std::uint32_t nv = static_cast<std::uint32_t>(list->VtxBuffer.Size);
    const std::uint32_t ni = static_cast<std::uint32_t>(list->IdxBuffer.Size);
    if (!bgfx::getAvailTransientVertexBuffer(nv, layout_) ||
        bgfx::getAvailTransientIndexBuffer(ni, index32) < ni) {
      break;  // Out of transient memory; drop the rest of this frame's UI.
    }
    bgfx::TransientVertexBuffer tvb;
    bgfx::TransientIndexBuffer tib;
    bgfx::allocTransientVertexBuffer(&tvb, nv, layout_);
    bgfx::allocTransientIndexBuffer(&tib, ni, index32);
    std::memcpy(tvb.data, list->VtxBuffer.Data, nv * sizeof(ImDrawVert));
    std::memcpy(tib.data, list->IdxBuffer.Data, ni * sizeof(ImDrawIdx));

    for (const ImDrawCmd& cmd : list->CmdBuffer) {
      if (cmd.UserCallback != nullptr) {
        cmd.UserCallback(list, &cmd);
        continue;
      }
      const float x0 = std::max((cmd.ClipRect.x - clip_off.x) * clip_scale.x, 0.f);
      const float y0 = std::max((cmd.ClipRect.y - clip_off.y) * clip_scale.y, 0.f);
      const float x1 = (cmd.ClipRect.z - clip_off.x) * clip_scale.x;
      const float y1 = (cmd.ClipRect.w - clip_off.y) * clip_scale.y;
      if (x1 <= x0 || y1 <= y0) {
        continue;
      }
      bgfx::setScissor(static_cast<std::uint16_t>(x0),
                       static_cast<std::uint16_t>(y0),
                       static_cast<std::uint16_t>(x1 - x0),
                       static_cast<std::uint16_t>(y1 - y0));
      bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A |
                     BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA,
                                           BGFX_STATE_BLEND_INV_SRC_ALPHA));
      const bgfx::TextureHandle tex{static_cast<std::uint16_t>(cmd.GetTexID())};
      bgfx::setTexture(0, sampler_, tex);
      bgfx::setVertexBuffer(0, &tvb, cmd.VtxOffset, nv - cmd.VtxOffset);
      bgfx::setIndexBuffer(&tib, cmd.IdxOffset, cmd.ElemCount);
      bgfx::submit(view_, program_);
    }
  }
}

}  // namespace viewer
