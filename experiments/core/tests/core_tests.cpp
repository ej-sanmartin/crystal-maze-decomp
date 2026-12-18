// Dependency-free unit tests for the cmr core library. Each CHECK failure is
// counted and reported; the process exit code is the number of failures.
#include <array>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "cmr/byte_reader.hpp"
#include "cmr/fixed_step.hpp"
#include "cmr/glyph_table.hpp"
#include "cmr/resource_registry.hpp"
#include "cmr/tagged_file.hpp"

namespace {

int g_failures = 0;

#define CHECK(cond)                                                      \
  do {                                                                   \
    if (!(cond)) {                                                       \
      ++g_failures;                                                      \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    }                                                                    \
  } while (0)

using Bytes = std::vector<std::byte>;

Bytes ToBytes(const std::string& s) {
  Bytes out;
  for (char c : s) out.push_back(static_cast<std::byte>(c));
  return out;
}

void PutU32(Bytes& out, std::uint32_t v) {
  for (int i = 0; i < 4; ++i) {
    out.push_back(static_cast<std::byte>((v >> (8 * i)) & 0xff));
  }
}

void TestByteReader() {
  const Bytes data = {std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4},
                      std::byte{5}, std::byte{6}, std::byte{7}, std::byte{8}};
  cmr::ByteReader le(data);
  CHECK(le.U32() == 0x04030201u);
  CHECK(le.U16() == 0x0605u);
  CHECK(le.ok());
  CHECK(le.U32() == 0u);  // Only 2 bytes left.
  CHECK(!le.ok());
  CHECK(le.U8() == 0u);  // Error is sticky.

  cmr::ByteReader be(data, cmr::Endian::kBig);
  CHECK(be.U32() == 0x01020304u);
  cmr::ByteReader wide(data);
  CHECK(wide.U64() == 0x0807060504030201ull);
}

void TestByteReaderBounds() {
  const Bytes data(10);
  cmr::ByteReader r(data);
  r.Skip(11);
  CHECK(!r.ok());
  cmr::ByteReader r2(data);
  r2.Seek(10);
  CHECK(r2.ok());
  r2.Seek(11);
  CHECK(!r2.ok());
  cmr::ByteReader r3(data);
  r3.Skip(3);
  r3.Align(4);
  CHECK(r3.ok() && r3.pos() == 4);
  r3.Align(0);
  CHECK(!r3.ok());
  cmr::ByteReader r4(data);
  CHECK(r4.Bytes(~std::size_t{0}).empty());  // Overflow-sized request.
  CHECK(!r4.ok());
}

void TestCString() {
  const Bytes data = ToBytes(std::string("hi\0there", 8));
  cmr::ByteReader r(data);
  CHECK(r.CString() == "hi");
  CHECK(r.pos() == 3);
  CHECK(r.CString().empty());  // "there" has no terminator.
  CHECK(!r.ok());
}

Bytes MakeContainer(const std::string& extra = "") {
  std::string head = "SYN1.cab Synthetic Banner\r\nmade by tests\n\r\n" +
                     extra + "\r\n.START\n";
  Bytes out = ToBytes(head);
  for (int i = 0; i < 6; ++i) out.push_back(std::byte{0});
  for (char c : std::string(".BODY")) out.push_back(static_cast<std::byte>(c));
  out.push_back(std::byte{0x42});
  return out;
}

void TestTaggedHeader() {
  const Bytes file = MakeContainer("ExtraLine");
  auto header = cmr::ParseTaggedHeader(file);
  CHECK(header.has_value());
  if (!header) return;
  CHECK(header->kind == "cab");
  CHECK(header->banner == "Synthetic Banner");
  CHECK(header->extra == "ExtraLine");
  CHECK(header->body_marker == header->binary_offset + 6);
  CHECK(!cmr::ParseTaggedHeader(ToBytes("WLD0.cab nope")).has_value());
}

void TestTaggedHeaderTruncation() {
  const Bytes file = MakeContainer();
  auto full = cmr::ParseTaggedHeader(file);
  CHECK(full.has_value());
  if (!full) return;
  const std::size_t complete = full->body_marker + 5;  // ".BODY" fully present.
  for (std::size_t n = 0; n <= file.size(); ++n) {
    auto header = cmr::ParseTaggedHeader(
        std::span<const std::byte>(file.data(), n));
    CHECK(header.has_value() == (n >= complete));
  }
}

void TestGlyphTable() {
  Bytes blob;
  for (std::uint32_t v : {40u, 50u, 100u, 32u}) PutU32(blob, v);
  for (std::uint32_t v : {0u, 0u, 17u, 33u, 17u, 0u, 12u, 35u}) {
    PutU32(blob, v);
  }
  blob.push_back(std::byte{9});  // Trailing junk is ignored.
  auto table = cmr::ParseGlyphTable(blob);
  CHECK(table.has_value());
  if (!table) return;
  CHECK(table->glyphs.size() == 2);
  const cmr::Glyph* g = cmr::FindGlyph(*table, 35);
  CHECK(g != nullptr && g->x == 17 && g->width == 12);
  CHECK(cmr::FindGlyph(*table, 99) == nullptr);

  Bytes bad = blob;
  bad.resize(16);
  PutU32(bad, 90);   // x
  PutU32(bad, 0);    // y
  PutU32(bad, 20);   // width: 90 + 20 > 100
  PutU32(bad, 65);
  CHECK(!cmr::ParseGlyphTable(bad).has_value());
  CHECK(!cmr::ParseGlyphTable(Bytes(8)).has_value());
}

class Dummy : public cmr::Resource {
 public:
  const char* ClassName() const override { return "Dummy"; }
};

void TestRegistry() {
  cmr::ResourceRegistry reg;
  CHECK(reg.RegisterClass("Dummy", [] { return std::make_unique<Dummy>(); }));
  CHECK(!reg.RegisterClass("Dummy", [] { return std::make_unique<Dummy>(); }));
  CHECK(!reg.Create("Nope"));
  cmr::Handle a = reg.Create("Dummy");
  CHECK(a && reg.Get(a) != nullptr && reg.live_count() == 1);
  CHECK(reg.Destroy(a));
  CHECK(reg.Get(a) == nullptr);  // Stale handle detected.
  CHECK(!reg.Destroy(a));
  cmr::Handle b = reg.Create("Dummy");  // Reuses the slot, new generation.
  CHECK(b.index == a.index && b.generation != a.generation);
  CHECK(reg.Get(a) == nullptr && reg.Get(b) != nullptr);
  CHECK(reg.Get(cmr::Handle{}) == nullptr);
  CHECK(reg.Get(cmr::Handle{999, 1}) == nullptr);
}

class FakeClock : public cmr::Clock {
 public:
  std::int64_t NowNanos() const override { return now; }
  std::int64_t now = 0;
};

void TestFixedStep() {
  FakeClock clock;
  cmr::FixedStepper stepper(clock, 10, /*max_updates=*/3);
  clock.now = 5;
  auto r = stepper.Advance();
  CHECK(r.updates == 0 && r.alpha > 0.49 && r.alpha < 0.51);
  clock.now = 25;  // 20 more: 25 total accumulated -> 2 steps, 5 left.
  r = stepper.Advance();
  CHECK(r.updates == 2 && r.alpha > 0.49 && r.alpha < 0.51);
  clock.now = 1000;  // Long stall: capped, backlog dropped.
  r = stepper.Advance();
  CHECK(r.updates == 3 && r.alpha == 0.0);
  clock.now = 999;  // Clock going backwards never underflows.
  r = stepper.Advance();
  CHECK(r.updates == 0);
}

}  // namespace

int main() {
  TestByteReader();
  TestByteReaderBounds();
  TestCString();
  TestTaggedHeader();
  TestTaggedHeaderTruncation();
  TestGlyphTable();
  TestRegistry();
  TestFixedStep();
  std::printf(g_failures == 0 ? "all tests passed\n" : "%d failure(s)\n",
              g_failures);
  return g_failures == 0 ? 0 : 1;
}
