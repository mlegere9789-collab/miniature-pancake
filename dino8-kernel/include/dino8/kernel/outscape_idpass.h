#pragma once

// Outscape ID passes: the cryptomatte-style identifier of a material (or object) name, its manifest, the ranked
// (id, coverage) record a pixel stores, and the matte read back from it. Header-only and free of the document model,
// like outscape_calc.h, so the renderer, the exporter and the tests share one definition.
//
// Published basis: MurmurHash3 x86 32-bit (Austin Appleby, public domain) over the UTF-8 bytes of the name with seed 0;
// the 32 bits are read as an IEEE-754 single whose exponent field must be neither 0 (zero / denormal) nor 255 (inf / NaN):
// when it is, its lowest bit (bit 23 of the word) is flipped. The manifest is a JSON object from name to the 8 lower-case
// hex digits of the word.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace dino8::kernel::outscape {

inline uint32_t Murmur3X86_32(const std::string& data, uint32_t seed = 0) {
  const uint32_t c1 = 0xcc9e2d51u, c2 = 0x1b873593u;
  auto rotl = [](uint32_t x, int r) { return (x << r) | (x >> (32 - r)); };
  uint32_t h = seed;
  const size_t blocks = data.size() / 4;
  for (size_t i = 0; i < blocks; ++i) {
    const uint32_t b0 = static_cast<uint8_t>(data[4 * i]), b1 = static_cast<uint8_t>(data[4 * i + 1]),
                   b2 = static_cast<uint8_t>(data[4 * i + 2]), b3 = static_cast<uint8_t>(data[4 * i + 3]);
    uint32_t k = b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
    k *= c1;
    k = rotl(k, 15);
    k *= c2;
    h ^= k;
    h = rotl(h, 13);
    h = h * 5u + 0xe6546b64u;
  }
  uint32_t k = 0;
  const size_t tail = blocks * 4;
  switch (data.size() & 3) {
    case 3: k ^= static_cast<uint32_t>(static_cast<uint8_t>(data[tail + 2])) << 16; [[fallthrough]];
    case 2: k ^= static_cast<uint32_t>(static_cast<uint8_t>(data[tail + 1])) << 8; [[fallthrough]];
    case 1:
      k ^= static_cast<uint32_t>(static_cast<uint8_t>(data[tail]));
      k *= c1;
      k = rotl(k, 15);
      k *= c2;
      h ^= k;
      break;
    default: break;
  }
  h ^= static_cast<uint32_t>(data.size());
  h ^= h >> 16;
  h *= 0x85ebca6bu;
  h ^= h >> 13;
  h *= 0xc2b2ae35u;
  h ^= h >> 16;
  return h;
}

// The 32 bits that identify a name. Never 0, and its exponent field is always in 1..254.
inline uint32_t IdBitsOfName(const std::string& name) {
  uint32_t h = Murmur3X86_32(name, 0);
  const uint32_t exponent = (h >> 23) & 255u;
  if (exponent == 0u || exponent == 255u) h ^= 1u << 23;
  return h;
}
// The same word as the float stored in the pass image channels.
inline float IdFloatOfBits(uint32_t bits) {
  float f;
  std::memcpy(&f, &bits, sizeof f);
  return f;
}
inline std::string IdHex(uint32_t bits) {
  char buf[16];
  std::snprintf(buf, sizeof buf, "%08x", static_cast<unsigned>(bits));
  return buf;
}

inline std::string JsonQuote(const std::string& s) {
  std::string o = "\"";
  for (unsigned char c : s) {
    if (c == '"') o += "\\\"";
    else if (c == '\\') o += "\\\\";
    else if (c < 0x20) {
      char buf[8];
      std::snprintf(buf, sizeof buf, "\\u%04x", static_cast<unsigned>(c));
      o += buf;
    } else o += static_cast<char>(c);
  }
  return o + "\"";
}
// {"name":"hex",...} in order of first appearance; a repeated name is listed once.
inline std::string IdManifest(const std::vector<std::string>& names) {
  std::string o = "{";
  std::vector<std::string> seen;
  for (const std::string& n : names) {
    if (std::find(seen.begin(), seen.end(), n) != seen.end()) continue;
    if (!seen.empty()) o += ",";
    seen.push_back(n);
    o += JsonQuote(n) + ":" + JsonQuote(IdHex(IdBitsOfName(n)));
  }
  return o + "}";
}

// One sub-pixel sample: the id bits of what it hit and its weight (the weights of a pixel add up to 1).
struct IdSample {
  uint32_t id = 0;
  double weight = 0.0;
};
struct IdCoverage {
  uint32_t id = 0;       // 0 marks an empty slot
  double coverage = 0.0;
};
// The pixel record: weights are summed per id, the ids are ranked by descending coverage (equal coverage: ascending id
// bits), the best `levels` are kept and the rest of the slots are empty (id 0, coverage 0).
inline std::vector<IdCoverage> EncodeIdPixel(const std::vector<IdSample>& samples, int levels) {
  std::map<uint32_t, double> sum;
  for (const IdSample& s : samples) sum[s.id] += s.weight;
  std::vector<IdCoverage> ranked;
  for (const auto& kv : sum) ranked.push_back({kv.first, kv.second});
  std::stable_sort(ranked.begin(), ranked.end(),
                   [](const IdCoverage& a, const IdCoverage& b) { return a.coverage > b.coverage; });
  std::vector<IdCoverage> out;
  for (int i = 0; i < levels; ++i) out.push_back(i < static_cast<int>(ranked.size()) ? ranked[i] : IdCoverage{});
  return out;
}
// The matte of one id in a pixel record: the coverage stored for it (0 when it is not among the kept slots).
inline double IdMatte(const std::vector<IdCoverage>& pixel, uint32_t id) {
  double m = 0.0;
  for (const IdCoverage& c : pixel)
    if (c.id == id && id != 0u) m += c.coverage;
  return m;
}

}  // namespace dino8::kernel::outscape
