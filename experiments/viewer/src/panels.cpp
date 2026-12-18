#include "panels.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#include <imgui.h>

namespace viewer {
namespace {

using Bytes = std::vector<std::byte>;

void PutU32(Bytes* out, std::uint32_t v) {
  for (int i = 0; i < 4; ++i) {
    out->push_back(static_cast<std::byte>((v >> (8 * i)) & 0xff));
  }
}

// Builds an in-memory synthetic container (never read from disk).
Bytes MakeSyntheticContainer() {
  const std::string head =
      "SYN1.demo Synthetic Banner\r\ngenerated in memory\n\r\nline3\r\n"
      ".START\n";
  Bytes out;
  for (char c : head) out.push_back(static_cast<std::byte>(c));
  out.insert(out.end(), 8, std::byte{0});
  for (char c : std::string(".BODY")) out.push_back(static_cast<std::byte>(c));
  return out;
}

// Builds a synthetic glyph table: 8 glyphs in a 64-pixel-wide atlas.
Bytes MakeSyntheticGlyphs() {
  Bytes out;
  for (std::uint32_t v : {16u, 8u, 64u, 65u}) PutU32(&out, v);
  for (std::uint32_t i = 0; i < 8; ++i) {
    for (std::uint32_t v : {i * 8u, 0u, 8u, 65u + i}) PutU32(&out, v);
  }
  return out;
}

class DemoResource : public cmr::Resource {
 public:
  const char* ClassName() const override { return "demo.resource"; }
};

}  // namespace

Panels::Panels() {
  const Bytes container = MakeSyntheticContainer();
  header_ = cmr::ParseTaggedHeader(container);
  const Bytes table = MakeSyntheticGlyphs();
  glyphs_ = cmr::ParseGlyphTable(table);
  registry_.RegisterClass("demo.resource",
                          [] { return std::make_unique<DemoResource>(); });
}

void Panels::Draw(Camera* camera, const LoopStats& stats) {
  ImGui::Begin("Loop and camera");
  ImGui::Text("fps %.1f  updates %d  alpha %.2f", stats.fps,
              stats.updates_this_frame, stats.alpha);
  ImGui::SliderFloat("yaw", &camera->yaw_degrees, 0.0f, 360.0f);
  ImGui::SliderFloat("pitch", &camera->pitch_degrees, 10.0f, 80.0f);
  ImGui::SliderFloat("zoom", &camera->zoom, 4.0f, 20.0f);
  ImGui::End();

  ImGui::Begin("Synthetic container");
  if (header_) {
    ImGui::Text("kind: %s", header_->kind.c_str());
    ImGui::Text("banner: %s", header_->banner.c_str());
    ImGui::Text("extra: %s", header_->extra.c_str());
    ImGui::Text("binary offset: %zu  body marker: %zu", header_->binary_offset,
                header_->body_marker);
  } else {
    ImGui::TextUnformatted("parse failed");
  }
  if (glyphs_) {
    ImGui::Text("glyphs: %zu (cell h %u)", glyphs_->glyphs.size(),
                glyphs_->cell_height);
    const cmr::Glyph* g = cmr::FindGlyph(*glyphs_, 67);
    if (g != nullptr) ImGui::Text("code 67 -> x=%u w=%u", g->x, g->width);
  }
  ImGui::End();

  ImGui::Begin("Handle registry");
  ImGui::Text("live resources: %zu", registry_.live_count());
  if (ImGui::Button("Create")) {
    handles_.push_back(registry_.Create("demo.resource"));
  }
  ImGui::SameLine();
  if (ImGui::Button("Destroy last") && !handles_.empty()) {
    stale_ = handles_.back();
    registry_.Destroy(handles_.back());
    handles_.pop_back();
  }
  if (stale_) {
    ImGui::Text("stale handle resolves to: %s",
                registry_.Get(stale_) == nullptr ? "nullptr (detected)"
                                                 : "BUG");
  }
  ImGui::End();
}

}  // namespace viewer
