#include "cmr/byte_reader.hpp"

#include <algorithm>

namespace cmr {

std::uint64_t ByteReader::ReadUint(std::size_t width) {
  if (!ok_ || remaining() < width) {
    ok_ = false;
    return 0;
  }
  std::uint64_t value = 0;
  for (std::size_t i = 0; i < width; ++i) {
    const auto byte = static_cast<std::uint64_t>(data_[pos_ + i]);
    const std::size_t shift =
        endian_ == Endian::kLittle ? i * 8 : (width - 1 - i) * 8;
    value |= byte << shift;
  }
  pos_ += width;
  return value;
}

std::span<const std::byte> ByteReader::Bytes(std::size_t count) {
  if (!ok_ || remaining() < count) {
    ok_ = false;
    return {};
  }
  auto out = data_.subspan(pos_, count);
  pos_ += count;
  return out;
}

void ByteReader::Skip(std::size_t count) {
  if (!ok_ || remaining() < count) {
    ok_ = false;
    return;
  }
  pos_ += count;
}

void ByteReader::Seek(std::size_t offset) {
  if (!ok_ || offset > data_.size()) {
    ok_ = false;
    return;
  }
  pos_ = offset;
}

void ByteReader::Align(std::size_t alignment) {
  if (alignment == 0) {
    ok_ = false;
    return;
  }
  const std::size_t rem = pos_ % alignment;
  if (rem != 0) {
    Skip(alignment - rem);
  }
}

std::string_view ByteReader::CString(std::size_t max_len) {
  if (!ok_) {
    return {};
  }
  const std::size_t limit = std::min(max_len, remaining());
  for (std::size_t i = 0; i < limit; ++i) {
    if (data_[pos_ + i] == std::byte{0}) {
      const char* begin = reinterpret_cast<const char*>(data_.data() + pos_);
      pos_ += i + 1;
      return std::string_view(begin, i);
    }
  }
  ok_ = false;
  return {};
}

}  // namespace cmr
