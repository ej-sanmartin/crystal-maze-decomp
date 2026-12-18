// Parser for an original, synthetic "text header + markers" container.
//
// Demonstrates a general technique seen in legacy engines: a human-readable
// header followed by binary sections found via marker tokens. The format here
// is invented for this experiment ("SYN1"), not any retail format:
//
//   "SYN1." kind " " banner CRLF
//   note LF CRLF extra CRLF
//   ".START" LF  <binary...>  ".BODY"  <payload...>
#ifndef CMR_TAGGED_FILE_HPP_
#define CMR_TAGGED_FILE_HPP_

#include <cstddef>
#include <optional>
#include <span>
#include <string>

namespace cmr {

struct TaggedHeader {
  std::string kind;
  std::string banner;
  std::string note;
  std::string extra;
  std::size_t binary_offset = 0;  // First byte after ".START\n".
  std::size_t body_marker = 0;    // Offset of ".BODY".
};

// Parses the header. Returns nullopt for any malformed or truncated input.
// Reads at most `kMaxHeaderBytes` bytes of the input before giving up.
std::optional<TaggedHeader> ParseTaggedHeader(
    std::span<const std::byte> file);

constexpr std::size_t kMaxHeaderBytes = 512;

}  // namespace cmr

#endif  // CMR_TAGGED_FILE_HPP_
