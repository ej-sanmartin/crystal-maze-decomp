#include "cmr/tagged_file.hpp"

#include <algorithm>
#include <string_view>

namespace cmr {
namespace {

constexpr std::string_view kMagic = "SYN1.";
constexpr std::string_view kStart = ".START\n";
constexpr std::string_view kBody = ".BODY";

// Pops text up to `delim` from `rest`; returns false if `delim` is absent.
bool TakeUntil(std::string_view& rest, std::string_view delim,
               std::string_view& out) {
  const std::size_t at = rest.find(delim);
  if (at == std::string_view::npos) {
    return false;
  }
  out = rest.substr(0, at);
  rest.remove_prefix(at + delim.size());
  return true;
}

}  // namespace

std::optional<TaggedHeader> ParseTaggedHeader(
    std::span<const std::byte> file) {
  const std::size_t window = std::min(file.size(), kMaxHeaderBytes);
  const std::string_view text(reinterpret_cast<const char*>(file.data()),
                              window);
  std::string_view rest = text;
  if (!rest.starts_with(kMagic)) {
    return std::nullopt;
  }
  rest.remove_prefix(kMagic.size());

  std::string_view kind_and_banner, note, extra;
  if (!TakeUntil(rest, "\r\n", kind_and_banner) ||
      !TakeUntil(rest, "\n\r\n", note) || !TakeUntil(rest, "\r\n", extra)) {
    return std::nullopt;
  }
  const std::size_t space = kind_and_banner.find(' ');
  if (space == std::string_view::npos || space == 0 || space > 8) {
    return std::nullopt;
  }
  if (!rest.starts_with(kStart)) {
    return std::nullopt;
  }
  TaggedHeader header;
  header.kind = std::string(kind_and_banner.substr(0, space));
  header.banner = std::string(kind_and_banner.substr(space + 1));
  header.note = std::string(note);
  header.extra = std::string(extra);
  header.binary_offset = static_cast<std::size_t>(
      (rest.data() + kStart.size()) - text.data());
  const std::size_t body = text.find(kBody, header.binary_offset);
  if (body == std::string_view::npos) {
    return std::nullopt;  // Marker must be inside the bounded window.
  }
  header.body_marker = body;
  return header;
}

}  // namespace cmr
