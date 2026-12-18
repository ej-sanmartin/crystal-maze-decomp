// Bounds-checked, explicit-endianness binary reader.
//
// Design notes (general technique, original code):
//  * Fixed-width integer types only; no struct overlays on file data.
//  * Each read validates the range first. A failed read sets a sticky error
//    flag and returns zero, so callers can parse a whole record and check
//    ok() once, without exceptions.
//  * Values are assembled byte by byte, so host endianness and pointer width
//    never matter.
#ifndef CMR_BYTE_READER_HPP_
#define CMR_BYTE_READER_HPP_

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace cmr {

enum class Endian { kLittle, kBig };

class ByteReader {
 public:
  explicit ByteReader(std::span<const std::byte> data,
                      Endian endian = Endian::kLittle)
      : data_(data), endian_(endian) {}

  bool ok() const { return ok_; }
  std::size_t pos() const { return pos_; }
  std::size_t size() const { return data_.size(); }
  std::size_t remaining() const { return data_.size() - pos_; }

  // Reads one unsigned integer of the given width.
  std::uint8_t U8() { return static_cast<std::uint8_t>(ReadUint(1)); }
  std::uint16_t U16() { return static_cast<std::uint16_t>(ReadUint(2)); }
  std::uint32_t U32() { return static_cast<std::uint32_t>(ReadUint(4)); }
  std::uint64_t U64() { return ReadUint(8); }

  // Returns a view of the next `count` bytes, or an empty span on failure.
  std::span<const std::byte> Bytes(std::size_t count);

  // Advances by `count` bytes. Fails (sticky) if that leaves the buffer.
  void Skip(std::size_t count);

  // Moves to an absolute offset in [0, size()].
  void Seek(std::size_t offset);

  // Advances to the next multiple of `alignment` (> 0).
  void Align(std::size_t alignment);

  // Reads bytes up to (not including) a NUL; fails if no NUL is found within
  // `max_len` bytes. The NUL is consumed.
  std::string_view CString(std::size_t max_len = 4096);

 private:
  std::uint64_t ReadUint(std::size_t width);

  std::span<const std::byte> data_;
  Endian endian_;
  std::size_t pos_ = 0;
  bool ok_ = true;
};

}  // namespace cmr

#endif  // CMR_BYTE_READER_HPP_
