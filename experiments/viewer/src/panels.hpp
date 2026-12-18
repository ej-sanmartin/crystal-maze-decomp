// ImGui panels demonstrating the cmr_core techniques on synthetic data.
#ifndef CMR_VIEWER_PANELS_HPP_
#define CMR_VIEWER_PANELS_HPP_

#include <optional>
#include <vector>

#include "cmr/glyph_table.hpp"
#include "cmr/resource_registry.hpp"
#include "cmr/tagged_file.hpp"
#include "scene.hpp"

namespace viewer {

// Per-frame statistics shown in the "Loop" panel.
struct LoopStats {
  int updates_this_frame = 0;
  double alpha = 0.0;
  float fps = 0.0f;
};

class Panels {
 public:
  Panels();

  // Draws all panels. Mutates `camera` from the UI controls.
  void Draw(Camera* camera, const LoopStats& stats);

 private:
  std::optional<cmr::TaggedHeader> header_;
  std::optional<cmr::GlyphTable> glyphs_;
  cmr::ResourceRegistry registry_;
  std::vector<cmr::Handle> handles_;
  cmr::Handle stale_;
};

}  // namespace viewer

#endif  // CMR_VIEWER_PANELS_HPP_
