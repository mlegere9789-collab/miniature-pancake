// SQ10 ux squad: viewport texture size cap and the frame cache memory limit (ux_limits.h).
//
// Oracles: texture sizes follow the mip-level rule written independently here as a shift (the size at level k is max(1, n >> k), the floor of
// n / 2^k, the rule of OpenGL mip chains); the frame cache is checked against a plain reference model in this file (a map from frame to bytes and
// a use stamp, eviction of the smallest stamp) and against hand-worked literal sequences.
#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/ux_limits.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using Ints = std::vector<int>;

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-1183: the cap on viewport texture sizes.
struct Size { int w, h; };

// Reference: the smallest level k with (max side >> k) <= limit; both sides at that level as max(1, n >> k).
Size RefCapped(int w, int h, int limit, int* level) {
  int k = 0;
  if (limit > 0) while ((std::max(w, h) >> k) > limit) ++k;
  if (level) *level = k;
  return {std::max(1, w >> k), std::max(1, h >> k)};
}

D8_EXTRA_TEST(Sq10UxTextureSizeLimit) {
  TextureSizeLimit t;
  d8test::Check(t.Limit() == 0, "by default there is no cap (0)");
  d8test::Check(TextureSizeLimit::Choices() == Ints({0, 128, 256, 512, 1024, 2048, 4096, 8192, 16384}), "the caps on offer are none, then 128 up to 16384 in powers of two");
  // Choices accepted, others refused.
  bool ok = true;
  for (int c : TextureSizeLimit::Choices()) ok = ok && t.SetLimit(c) && t.Limit() == c;
  d8test::Check(ok, "every offered cap can be set");
  t.SetLimit(1024);
  bool refused = true;
  for (int bad : {-1, -1024, 1, 64, 100, 127, 129, 1000, 1023, 1025, 3000, 32768, 16385, 1 << 30}) refused = refused && !t.SetLimit(bad) && t.Limit() == 1024;
  d8test::Check(refused, "-1, 1, 64, 100, 127, 129, 1000, 1023, 1025, 3000, 16385, 32768 and 2^30 are refused and the cap stays 1024");

  // Hand-worked sizes at a cap of 1024 (each halving rounds the side down, minimum 1).
  struct Case { int w, h, ow, oh, k; };
  const Case at1024[] = {
      {1024, 1024, 1024, 1024, 0},   // exactly at the cap: unchanged
      {1025, 1, 512, 1, 1},          // one over: halved once (1025 -> 512, 1 stays 1)
      {1025, 1025, 512, 512, 1},
      {4096, 2048, 1024, 512, 2},    // two halvings
      {3000, 1000, 750, 250, 2},     // 3000 -> 1500 -> 750 (1500 is still over)
      {2048, 1, 1024, 1, 1},
      {5, 3, 5, 3, 0},
      {1, 1, 1, 1, 0},
      {1, 100000, 1, 781, 7},        // 100000 -> 50000 -> 25000 -> 12500 -> 6250 -> 3125 -> 1562 -> 781
      {1500, 1500, 750, 750, 1},
      {2047, 2047, 1023, 1023, 1},   // 2047 -> 1023
      {2049, 100, 1024, 50, 1},
      {1024, 2048, 512, 1024, 1},
  };
  bool table = true;
  for (const Case& c : at1024) {
    const auto got = t.Capped(c.w, c.h);
    table = table && got.first == c.ow && got.second == c.oh && t.Halvings(c.w, c.h) == c.k;
  }
  d8test::Check(table, "at a cap of 1024: 1024x1024 stays; 1025x1 -> 512x1; 4096x2048 -> 1024x512; 3000x1000 -> 750x250; 1x100000 -> 1x781 (7 halvings); 2047x2047 -> 1023x1023");
  // Other caps.
  t.SetLimit(128);
  d8test::Check(t.Capped(129, 129) == std::make_pair(64, 64) && t.Capped(128, 64) == std::make_pair(128, 64) && t.Capped(255, 255) == std::make_pair(127, 127) && t.Capped(257, 100) == std::make_pair(128, 50) &&
                    t.Capped(16384, 16384) == std::make_pair(128, 128) && t.Halvings(16384, 16384) == 7 && t.Capped(1, 16384) == std::make_pair(1, 128),
                "at a cap of 128: 129x129 -> 64x64 (one halving), 128x64 stays, 255x255 -> 127x127, 257x100 -> 128x50, 16384x16384 -> 128x128 (7 halvings), 1x16384 -> 1x128");
  t.SetLimit(16384);
  d8test::Check(t.Capped(16384, 16384) == std::make_pair(16384, 16384) && t.Capped(16385, 3) == std::make_pair(8192, 1) && t.Capped(20000, 20000) == std::make_pair(10000, 10000) && t.Halvings(20000, 20000) == 1, "at a cap of 16384: 16384 stays, 16385x3 -> 8192x1, 20000x20000 -> 10000x10000");
  // No cap: every size unchanged, however large.
  t.SetLimit(0);
  d8test::Check(t.Capped(100000, 3) == std::make_pair(100000, 3) && t.Capped(1, 1) == std::make_pair(1, 1) && t.Halvings(100000, 3) == 0, "with no cap even 100000x3 is unchanged");
  // Sizes below 1 give nothing, with or without a cap.
  t.SetLimit(128);
  d8test::Check(t.Capped(0, 5) == std::make_pair(0, 0) && t.Capped(5, 0) == std::make_pair(0, 0) && t.Capped(-3, 4) == std::make_pair(0, 0) && t.Halvings(0, 500) == 0 && t.Halvings(500, -2) == 0, "a width or height below 1 gives 0x0 and no halvings");
  t.SetLimit(0);
  d8test::Check(t.Capped(0, 0) == std::make_pair(0, 0), "a 0x0 texture is 0x0 with no cap too");

  // Property against the shift rule over many sizes and every cap.
  bool prop = true, within = true, shrinks = true;
  for (int cap : TextureSizeLimit::Choices()) {
    t.SetLimit(cap);
    for (int w : {1, 2, 3, 7, 100, 127, 128, 129, 255, 256, 257, 1000, 1023, 1024, 1025, 2047, 2048, 4095, 5000, 8191, 8193, 16384, 16385, 40000})
      for (int h : {1, 5, 128, 129, 777, 1024, 1025, 4096, 9999}) {
        int k = 0;
        const Size want = RefCapped(w, h, cap, &k);
        const auto got = t.Capped(w, h);
        prop = prop && got.first == want.w && got.second == want.h && t.Halvings(w, h) == k;
        within = within && (cap == 0 || std::max(got.first, got.second) <= cap);
        shrinks = shrinks && got.first <= w && got.second <= h && got.first >= 1 && got.second >= 1;
      }
  }
  d8test::Check(prop, "for 9 caps x 24 widths x 9 heights the capped size and the number of halvings equal the shift rule max(1, n >> k)");
  d8test::Check(within, "the longer side of the capped size is never above the cap");
  d8test::Check(shrinks, "a capped texture is never larger than the original and never below 1 pixel");
  // A cap that is not needed is a no-op even when the other side is small, and the result is minimal: one halving fewer would still exceed the cap.
  bool minimal = true;
  t.SetLimit(512);
  for (int n = 1; n <= 5000; n += 7) {
    const int k = t.Halvings(n, 3);
    minimal = minimal && (n >> k) <= 512 && (k == 0 || (n >> (k - 1)) > 512);
  }
  d8test::Check(minimal, "at a cap of 512 the number of halvings is the least that brings the longer side to the cap (checked for 715 widths)");

  // Persistence.
  TextureSizeLimit s;
  d8test::Check(s.ToText() == "texture_limit=0\n", "the default is saved as texture_limit=0");
  s.SetLimit(2048);
  d8test::Check(s.ToText() == "texture_limit=2048\n", "a cap of 2048 is saved as texture_limit=2048");
  bool rt = true;
  for (int c : TextureSizeLimit::Choices()) {
    TextureSizeLimit a, b;
    a.SetLimit(c);
    rt = rt && TextureSizeLimit::FromText(a.ToText(), b) && b.Limit() == c;
  }
  d8test::Check(rt, "every offered cap reads back from its saved text");
  TextureSizeLimit keep;
  keep.SetLimit(512);
  bool bad = true;
  for (const char* text : {"", "texture_limit=\n", "texture_limit=100\n", "texture_limit=-128\n", "texture_limit=abc\n", "texture_limit=1024x\n", "limit=1024\n", "texture_limit=99999999999\n", "texture_limit=32768\n"})
    bad = bad && !TextureSizeLimit::FromText(text, keep) && keep.Limit() == 512;
  d8test::Check(bad, "missing, empty, off-list, negative, non-numeric or huge text is refused and leaves the cap alone");
  d8test::Check(TextureSizeLimit::FromText("other=1\ntexture_limit=256\ntexture_limit=512\n", keep) && keep.Limit() == 256, "other lines are skipped and the first texture_limit line counts");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-1176: the memory limit for cached frames.
// Reference LRU: frame -> (bytes, stamp); a Put or Get stamps with an increasing counter; eviction drops the smallest stamp.
struct RefCache {
  std::map<int, std::pair<std::uint64_t, long long>> m;
  std::uint64_t limit;
  long long stamp = 0;
  std::uint64_t Usage() const { std::uint64_t u = 0; for (const auto& e : m) u += e.second.first; return u; }
  void Trim() {
    while (Usage() > limit && !m.empty()) {
      auto oldest = m.begin();
      for (auto it = m.begin(); it != m.end(); ++it) if (it->second.second < oldest->second.second) oldest = it;
      m.erase(oldest);
    }
  }
  int Put(int f, std::uint64_t b) {   // 0 stored, 1 replaced, 2 too large
    if (b > limit) return 2;
    const int r = m.count(f) ? 1 : 0;
    m[f] = {b, ++stamp};
    Trim();
    return r;
  }
  bool Get(int f) { auto it = m.find(f); if (it == m.end()) return false; it->second.second = ++stamp; return true; }
  void SetLimit(std::uint64_t l) { limit = l; Trim(); }
};

D8_EXTRA_TEST(Sq10UxFrameCacheLimit) {
  // The size of a frame and how many fit, closed forms.
  d8test::Check(FrameBytes(1920, 1080, 4, 1) == 8294400ULL && FrameBytes(3840, 2160, 4, 2) == 66355200ULL && FrameBytes(1, 1, 1, 1) == 1ULL && FrameBytes(100000, 100000, 4, 4) == 160000000000ULL,
                "frame sizes: 1920x1080 RGBA8 = 8294400 bytes, 3840x2160 RGBA16 = 66355200, 1x1x1x1 = 1, 100000x100000 RGBA32 = 1.6e11 (no 32-bit overflow)");
  d8test::Check(FrameBytes(0, 10, 4, 1) == 0 && FrameBytes(10, -1, 4, 1) == 0 && FrameBytes(10, 10, 0, 1) == 0 && FrameBytes(10, 10, 4, 0) == 0, "a width, height, channel count or channel size below 1 gives 0 bytes");
  d8test::Check(FramesThatFit(100, 30) == 3 && FramesThatFit(90, 30) == 3 && FramesThatFit(89, 30) == 2 && FramesThatFit(29, 30) == 0 && FramesThatFit(30, 30) == 1 && FramesThatFit(0, 30) == 0 && FramesThatFit(100, 0) == 0 && FramesThatFit(1ULL << 40, 1) == (1ULL << 40),
                "frames that fit: 100/30 = 3, 90/30 = 3, 89/30 = 2, 29/30 = 0, 30/30 = 1, a zero limit or a zero-byte frame gives 0");

  // Hand-worked LRU sequence, limit 100.
  FrameCache c(100);
  d8test::Check(c.Limit() == 100 && c.Count() == 0 && c.Usage() == 0, "an empty cache uses nothing");
  d8test::Check(c.Put(1, 40) == FrameCache::PutResult::Stored && c.Put(2, 40) == FrameCache::PutResult::Stored && c.Usage() == 80 && c.FramesOldestFirst() == Ints({1, 2}), "two 40-byte frames fit (80 of 100)");
  d8test::Check(c.Put(3, 40) == FrameCache::PutResult::Stored && c.FramesOldestFirst() == Ints({2, 3}) && c.Usage() == 80 && !c.Contains(1), "a third frame pushes out the least recently used (frame 1)");
  d8test::Check(c.Get(2) && c.FramesOldestFirst() == Ints({3, 2}) && !c.Get(1) && !c.Get(99), "reading frame 2 makes it the most recently used; a frame that is not cached is a miss");
  d8test::Check(c.Put(4, 40) == FrameCache::PutResult::Stored && c.FramesOldestFirst() == Ints({2, 4}) && !c.Contains(3), "so the next frame evicts frame 3, not 2");
  d8test::Check(c.Contains(2) && c.FramesOldestFirst() == Ints({2, 4}), "Contains does not change the order");
  c.Put(5, 40);
  d8test::Check(c.FramesOldestFirst() == Ints({4, 5}), "frame 2 (only looked at with Contains) is the next to go");
  // Replacement.
  d8test::Check(c.Put(5, 50) == FrameCache::PutResult::Replaced && c.Usage() == 90 && c.FramesOldestFirst() == Ints({4, 5}) && c.Count() == 2, "putting a cached frame again replaces its size (40 -> 50: usage 90) and keeps one entry");
  d8test::Check(c.Put(4, 20) == FrameCache::PutResult::Replaced && c.FramesOldestFirst() == Ints({5, 4}) && c.Usage() == 70, "a replaced frame becomes the most recently used");
  d8test::Check(c.Put(4, 60) == FrameCache::PutResult::Replaced && c.Usage() == 60 && c.FramesOldestFirst() == Ints({4}), "a replacement that no longer fits beside the other frame evicts it (60 + 50 > 100: frame 5 goes)");
  // Boundaries: exactly the limit fits, one over is refused and changes nothing.
  d8test::Check(c.Put(6, 100) == FrameCache::PutResult::Stored && c.Usage() == 100 && c.FramesOldestFirst() == Ints({6}), "a frame of exactly 100 bytes fits (usage 100) and evicts the rest");
  d8test::Check(c.Put(7, 101) == FrameCache::PutResult::TooLarge && c.FramesOldestFirst() == Ints({6}) && c.Usage() == 100, "a 101-byte frame is refused and nothing changes");
  d8test::Check(c.Put(6, 101) == FrameCache::PutResult::TooLarge && c.Contains(6) && c.Usage() == 100, "a too large replacement leaves the cached frame as it was");
  d8test::Check(c.Put(8, 0) == FrameCache::PutResult::Stored && c.Usage() == 100 && c.FramesOldestFirst() == Ints({6, 8}), "a zero-byte frame is cached without evicting anything");
  // Eviction and clear.
  d8test::Check(c.Evict(8) && !c.Evict(8) && c.FramesOldestFirst() == Ints({6}), "a frame can be dropped, once");
  c.Put(14, 0);
  c.Put(15, 0);
  d8test::Check(c.Count() == 3 && c.Usage() == 100, "setup: three frames (one of 100 bytes, two of none)");
  c.Clear();
  d8test::Check(c.Count() == 0 && c.Usage() == 0 && c.Limit() == 100 && !c.Contains(14) && !c.Contains(6) && c.FramesOldestFirst().empty(), "clearing drops every frame and keeps the limit");
  // Lowering the limit applies at once, least recently used first; raising keeps what is there.
  c.Put(1, 30);
  c.Put(2, 30);
  c.Put(3, 30);
  c.Get(1);   // order 2, 3, 1
  c.SetLimit(60);
  d8test::Check(c.Limit() == 60 && c.FramesOldestFirst() == Ints({3, 1}) && c.Usage() == 60, "lowering the limit to 60 drops the least recently used frame (2) at once");
  c.SetLimit(59);
  d8test::Check(c.FramesOldestFirst() == Ints({1}) && c.Usage() == 30, "to 59 drops frame 3 too (60 > 59)");
  c.SetLimit(1000);
  d8test::Check(c.FramesOldestFirst() == Ints({1}) && c.Limit() == 1000, "raising the limit does not bring frames back");
  c.SetLimit(0);
  d8test::Check(c.Count() == 0 && c.Usage() == 0, "a limit of 0 leaves the cache empty");
  d8test::Check(c.Put(1, 1) == FrameCache::PutResult::TooLarge && c.Count() == 0 && c.Put(1, 0) == FrameCache::PutResult::Stored && c.Count() == 1 && c.Usage() == 0, "at a limit of 0 only a zero-byte frame can be cached");

  // Property: 3000 pseudo-random operations (LCG) agree with the reference model; usage never exceeds the limit.
  FrameCache f(500);
  RefCache r;
  r.limit = 500;
  std::uint64_t seed = 12345;
  auto next = [&seed]() { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return static_cast<unsigned>(seed >> 33); };
  bool agree = true, under = true;
  for (int i = 0; i < 3000; ++i) {
    const unsigned op = next() % 10;
    const int frame = static_cast<int>(next() % 12);
    if (op < 6) {
      const std::uint64_t bytes = next() % 220;
      const int want = r.Put(frame, bytes);
      const FrameCache::PutResult got = f.Put(frame, bytes);
      agree = agree && static_cast<int>(got) == want;   // Stored 0, Replaced 1, TooLarge 2
    } else if (op < 9) {
      agree = agree && f.Get(frame) == r.Get(frame);
    } else {
      const std::uint64_t lim = 100 + next() % 700;
      f.SetLimit(lim);
      r.SetLimit(lim);
    }
    under = under && f.Usage() <= f.Limit() && f.Usage() == r.Usage() && f.Count() == r.m.size();
    for (int fr = 0; fr < 12; ++fr) agree = agree && f.Contains(fr) == (r.m.count(fr) != 0);
  }
  d8test::Check(agree, "3000 random puts, reads and limit changes: every result and every cached frame agree with the reference model");
  d8test::Check(under, "after each of the 3000 operations the usage equals the reference usage and never exceeds the limit");
}

}  // namespace
