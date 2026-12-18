// Parser for a synthetic little-endian glyph atlas table.
//
// Layout (invented for this experiment): u32 cell_height, u32 row_pitch,
// u32 atlas_width, u32 first_code, then N records of 4 x u32:
// x, y, width, charcode. Demonstrates validated table parsing.
#ifndef CMR_GLYPH_TABLE_HPP_
#define CMR_GLYPH_TABLE_HPP_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace cmr {

struct Glyph {
  std::uint32_t x;
  std::uint32_t y;
  std::uint32_t width;
  std::uint32_t code;
};

struct GlyphTable {
  std::uint32_t cell_height = 0;
  std::uint32_t row_pitch = 0;
  std::uint32_t atlas_width = 0;
  std::uint32_t first_code = 0;
  std::vector<Glyph> glyphs;
};

// Returns nullopt if the header is truncated or a glyph exceeds the atlas
// width. Trailing bytes that do not form a whole record are ignored.
std::optional<GlyphTable> ParseGlyphTable(std::span<const std::byte> file);

// Returns the glyph for `code`, or nullptr.
const Glyph* FindGlyph(const GlyphTable& table, std::uint32_t code);

}  // namespace cmr

#endif  // CMR_GLYPH_TABLE_HPP_
