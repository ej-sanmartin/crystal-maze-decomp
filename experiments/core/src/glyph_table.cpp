#include "cmr/glyph_table.hpp"

#include <algorithm>

#include "cmr/byte_reader.hpp"

namespace cmr {

std::optional<GlyphTable> ParseGlyphTable(std::span<const std::byte> file) {
  ByteReader reader(file);
  GlyphTable table;
  table.cell_height = reader.U32();
  table.row_pitch = reader.U32();
  table.atlas_width = reader.U32();
  table.first_code = reader.U32();
  if (!reader.ok()) {
    return std::nullopt;
  }
  while (reader.remaining() >= 16) {
    Glyph g{reader.U32(), reader.U32(), reader.U32(), reader.U32()};
    if (static_cast<std::uint64_t>(g.x) + g.width > table.atlas_width) {
      return std::nullopt;
    }
    table.glyphs.push_back(g);
  }
  return table;
}

const Glyph* FindGlyph(const GlyphTable& table, std::uint32_t code) {
  auto it = std::find_if(table.glyphs.begin(), table.glyphs.end(),
                         [code](const Glyph& g) { return g.code == code; });
  return it == table.glyphs.end() ? nullptr : &*it;
}

}  // namespace cmr
