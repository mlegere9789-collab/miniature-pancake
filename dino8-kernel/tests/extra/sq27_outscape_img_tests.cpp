// SQ27 outscape: image extension modes, alpha modes, output colour mode and depth (PNG written and read back by a decoder in the test), and the pixel aspect. Functions under test:
// dino8/kernel/outscape_sq27_img.h. Rows: D8-BLENDER-CENSUS-2047 (extension modes), D8-BLENDER-CENSUS-2045 (alpha modes), D8-BLENDER-CENSUS-0850 (output colour mode), D8-BLENDER-CENSUS-0851
// (output colour depth), D8-BLENDER-CENSUS-0832 (pixel aspect).
// Oracles: index arithmetic worked by hand on a 3 texel line, the Porter-Duff / W3C compositing algebra of straight and premultiplied colour, the PNG specification (RFC 2083 / ISO 15948: chunk
// layout, CRC-32, zlib RFC 1950 with stored deflate blocks RFC 1951, Adler-32, colour types 0, 2 and 6, big-endian 16-bit samples, pHYs) decoded by a separate reader written in the test, and the Rec. 709
// luma coefficients; every expected sample code was worked out as round(value x (2^bits - 1)) by a separate calculation before the implementation was run.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq27_img.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
using os::AlphaMode;
using os::ExtensionMode;
using os::Rgba4;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
bool SameRgba(const Rgba4& a, double r, double g, double b, double al, double tol = 1e-12) { return Near(a.r, r, tol) && Near(a.g, g, tol) && Near(a.b, b, tol) && Near(a.a, al, tol); }

// ---- an independent PNG reader ----------------------------------------------------------------------------------------------------------
struct Decoded {
  bool ok = false;
  std::string why;
  uint32_t w = 0, h = 0;
  int depth = 0, ctype = 0;
  bool phys = false;
  uint32_t ppuX = 0, ppuY = 0;
  int unit = -1;
  std::vector<std::string> order;
  std::vector<uint32_t> samples;  // row-major, channel-interleaved
};
uint32_t Be32At(const std::vector<uint8_t>& b, size_t at) { return (static_cast<uint32_t>(b[at]) << 24) | (static_cast<uint32_t>(b[at + 1]) << 16) | (static_cast<uint32_t>(b[at + 2]) << 8) | b[at + 3]; }
uint32_t CrcTable(uint32_t n) {
  uint32_t c = n;
  for (int k = 0; k < 8; ++k) c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
  return c;
}
uint32_t RefCrc(const std::vector<uint8_t>& b, size_t from, size_t len) {
  static uint32_t table[256];
  static bool built = false;
  if (!built) { for (uint32_t n = 0; n < 256; ++n) table[n] = CrcTable(n); built = true; }
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < len; ++i) c = table[(c ^ b[from + i]) & 0xFFu] ^ (c >> 8);
  return c ^ 0xFFFFFFFFu;
}
Decoded DecodePng(const std::vector<uint8_t>& b) {
  Decoded d;
  auto bad = [&](const char* why) { d.why = why; return d; };
  static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
  if (b.size() < 8 + 12 || !std::equal(sig, sig + 8, b.begin())) return bad("signature");
  std::vector<uint8_t> idat;
  size_t at = 8;
  bool end = false;
  while (at + 12 <= b.size() && !end) {
    const uint32_t len = Be32At(b, at);
    if (at + 12 + len > b.size()) return bad("chunk length");
    const std::string type(b.begin() + at + 4, b.begin() + at + 8);
    if (RefCrc(b, at + 4, 4 + len) != Be32At(b, at + 8 + len)) return bad("crc");
    d.order.push_back(type);
    const size_t body = at + 8;
    if (type == "IHDR") {
      if (len != 13) return bad("ihdr length");
      d.w = Be32At(b, body); d.h = Be32At(b, body + 4);
      d.depth = b[body + 8]; d.ctype = b[body + 9];
      if (b[body + 10] != 0 || b[body + 11] != 0 || b[body + 12] != 0) return bad("ihdr methods");
    } else if (type == "pHYs") {
      if (len != 9) return bad("phys length");
      d.phys = true; d.ppuX = Be32At(b, body); d.ppuY = Be32At(b, body + 4); d.unit = b[body + 8];
    } else if (type == "IDAT") {
      idat.insert(idat.end(), b.begin() + body, b.begin() + body + len);
    } else if (type == "IEND") {
      end = true;
      if (len != 0) return bad("iend length");
    }
    at += 12 + len;
  }
  if (!end || at != b.size()) return bad("trailing bytes or no IEND");
  if (idat.size() < 2 + 5 + 4) return bad("idat too short");
  if (((idat[0] * 256 + idat[1]) % 31) != 0 || (idat[0] & 15) != 8 || (idat[1] & 32) != 0) return bad("zlib header");
  std::vector<uint8_t> raw;
  size_t p = 2;
  bool last = false;
  while (!last) {
    if (p + 5 > idat.size()) return bad("stored block header");
    last = (idat[p] & 1) != 0;
    if (((idat[p] >> 1) & 3) != 0) return bad("block is not stored");
    const size_t len = idat[p + 1] | (idat[p + 2] << 8), nlen = idat[p + 3] | (idat[p + 4] << 8);
    if ((len ^ 0xFFFF) != nlen) return bad("nlen");
    p += 5;
    if (p + len + 4 > idat.size()) return bad("stored data");
    raw.insert(raw.end(), idat.begin() + p, idat.begin() + p + len);
    p += len;
  }
  if (p + 4 != idat.size()) return bad("zlib trailer");
  uint32_t s1 = 1, s2 = 0;
  for (uint8_t x : raw) { s1 = (s1 + x) % 65521; s2 = (s2 + s1) % 65521; }
  if ((s2 * 65536u + s1) != Be32At(idat, p)) return bad("adler");
  const int channels = d.ctype == 0 ? 1 : (d.ctype == 2 ? 3 : (d.ctype == 6 ? 4 : 0));
  if (channels == 0 || (d.depth != 8 && d.depth != 16)) return bad("colour type or depth");
  const size_t rowBytes = static_cast<size_t>(d.w) * channels * (d.depth / 8);
  if (raw.size() != (rowBytes + 1) * d.h) return bad("raw size");
  for (uint32_t y = 0; y < d.h; ++y) {
    const size_t row = y * (rowBytes + 1);
    if (raw[row] != 0) return bad("filter byte");
    for (size_t k = 0; k < static_cast<size_t>(d.w) * channels; ++k)
      d.samples.push_back(d.depth == 8 ? raw[row + 1 + k] : (static_cast<uint32_t>(raw[row + 1 + 2 * k]) << 8) | raw[row + 2 + 2 * k]);
  }
  d.ok = true;
  return d;
}
// 2 x 2 test image worked out by hand (straight RGBA).
const std::vector<double> kPixels = {1, 0, 0, 1, 0, 1, 0, 0.5, 0, 0, 1, 0, 0.6, 0.6, 0.6, 0.25};
// 3 x 2 image with an out-of-range, a quarter-step and a not-a-number value in it.
const std::vector<double> kPixels6 = {1, 0, 0, 1, 0, 1, 0, 0.5, 0, 0, 1, 0, 0.6, 0.6, 0.6, 0.25, 0.25, 0.5, 0.75, 0.75, 1.5, -0.2, 0.3, 2.0};

std::vector<Rgba4> Line3() { return {{0.1, 0.2, 0.3, 1.0}, {0.4, 0.5, 0.6, 1.0}, {0.7, 0.8, 0.9, 1.0}}; }

}  // namespace

// D8-BLENDER-CENSUS-2047 (extension modes). Clauses: for an image n texels long an index inside 0 .. n - 1 is itself in every mode; Repeat: -1 -> n - 1, -n -> 0, n -> 0, 2n + 1 -> 1, -4 (n = 3) -> 2; Extend: -5 -> 0, n + 9 -> n - 1;
// Clip: any outside index -> -1; Mirror (period 2n, edge texel doubled): n = 3 gives -3..8 as 2 1 0 | 0 1 2 | 2 1 0 | 0 1 2; n = 1: everything 0; an empty image (n <= 0) has no texel in any mode; sampling: Closest reads the texel
// containing the position (a position on a texel edge takes the right / lower texel) with the mode applied to both indices (Repeat at u = -0.5 reads the last column); Linear mixes the four texels around the position
// (weights worked by hand), at a texel centre it is that texel, Clip mixes in transparent black by premultiplied weights (colour stays the texel colour, alpha falls to the weight), a position beyond the clip edge is
// transparent black (alpha 0, colour 0); the four modes differ at an outside position (negative control); a buffer shorter than w x h reads transparent black.
D8_EXTRA_TEST(Sq27OutscapeExtensionModesDecideWhatLiesOutsideTheImage) {
  const long long rep[] = {2, 0, 1, 2, 0, 1, 2, 0};      // i = -4 .. 3 for n = 3 (repeat)
  bool allRep = true;
  for (int i = -4; i <= 3; ++i) allRep = allRep && os::ExtendIndex(ExtensionMode::Repeat, i, 3) == rep[i + 4];
  Chk(allRep, "Repeat tiles the index: -4 -> 2, -3 -> 0, -1 -> 2, 3 -> 0 (n = 3)");
  Chk(os::ExtendIndex(ExtensionMode::Repeat, 2 * 5 + 1, 5) == 1 && os::ExtendIndex(ExtensionMode::Repeat, -5, 5) == 0 && os::ExtendIndex(ExtensionMode::Repeat, -1, 5) == 4 && os::ExtendIndex(ExtensionMode::Repeat, -11, 5) == 4, "Repeat: 11 -> 1, -5 -> 0, -1 -> 4, -11 -> 4 (n = 5)");
  Chk(os::ExtendIndex(ExtensionMode::Extend, -5, 3) == 0 && os::ExtendIndex(ExtensionMode::Extend, -1, 3) == 0 && os::ExtendIndex(ExtensionMode::Extend, 3, 3) == 2 && os::ExtendIndex(ExtensionMode::Extend, 12, 3) == 2, "Extend takes the nearest edge texel");
  Chk(os::ExtendIndex(ExtensionMode::Clip, -1, 3) == -1 && os::ExtendIndex(ExtensionMode::Clip, 3, 3) == -1 && os::ExtendIndex(ExtensionMode::Clip, -40, 3) == -1 && os::ExtendIndex(ExtensionMode::Clip, 1, 3) == 1, "Clip has no texel outside and the texel inside");
  const long long mir[] = {2, 1, 0, 0, 1, 2, 2, 1, 0, 0, 1, 2};  // i = -3 .. 8 for n = 3
  bool allMir = true;
  for (int i = -3; i <= 8; ++i) allMir = allMir && os::ExtendIndex(ExtensionMode::Mirror, i, 3) == mir[i + 3];
  Chk(allMir, "Mirror runs 2 1 0 | 0 1 2 | 2 1 0 | 0 1 2 for -3 .. 8 (n = 3, edge texel doubled)");
  Chk(os::ExtendIndex(ExtensionMode::Mirror, -1, 1) == 0 && os::ExtendIndex(ExtensionMode::Mirror, 7, 1) == 0 && os::ExtendIndex(ExtensionMode::Mirror, -9, 1) == 0 && os::ExtendIndex(ExtensionMode::Mirror, -7, 4) == 1 && os::ExtendIndex(ExtensionMode::Mirror, -8, 4) == 0 && os::ExtendIndex(ExtensionMode::Mirror, 9, 4) == 1 && os::ExtendIndex(ExtensionMode::Mirror, 12, 4) == 3 && os::ExtendIndex(ExtensionMode::Mirror, -4, 4) == 3, "Mirror with n = 1 is always 0; n = 4: -7 -> 1, -8 -> 0, 9 -> 1, 12 -> 3, -4 -> 3");
  bool inside = true;
  for (ExtensionMode m : {ExtensionMode::Repeat, ExtensionMode::Extend, ExtensionMode::Clip, ExtensionMode::Mirror})
    for (int i = 0; i < 5; ++i) inside = inside && os::ExtendIndex(m, i, 5) == i;
  Chk(inside, "an index inside the image is itself in every mode");
  Chk(os::ExtendIndex(ExtensionMode::Repeat, 0, 0) == -1 && os::ExtendIndex(ExtensionMode::Extend, 0, 0) == -1 && os::ExtendIndex(ExtensionMode::Mirror, 3, -2) == -1 && os::ExtendIndex(ExtensionMode::Clip, 0, 0) == -1, "an image with no texels has no texel in any mode");
  const std::vector<Rgba4> img = Line3();  // 3 x 1: a ramp in r
  using SF = os::SampleFilter;
  Chk(SameRgba(os::SampleExtended(img, 3, 1, 1.5, 0.5, ExtensionMode::Clip, SF::Closest), 0.4, 0.5, 0.6, 1.0) && SameRgba(os::SampleExtended(img, 3, 1, 1.0, 0.0, ExtensionMode::Clip, SF::Closest), 0.4, 0.5, 0.6, 1.0) && SameRgba(os::SampleExtended(img, 3, 1, 0.99999, 0.5, ExtensionMode::Clip, SF::Closest), 0.1, 0.2, 0.3, 1.0), "Closest reads the texel that contains the position; an edge takes the right texel");
  Chk(SameRgba(os::SampleExtended(img, 3, 1, -0.5, 0.5, ExtensionMode::Repeat, SF::Closest), 0.7, 0.8, 0.9, 1.0) && SameRgba(os::SampleExtended(img, 3, 1, 3.2, 0.5, ExtensionMode::Repeat, SF::Closest), 0.1, 0.2, 0.3, 1.0) && SameRgba(os::SampleExtended(img, 3, 1, 1.5, 7.5, ExtensionMode::Repeat, SF::Closest), 0.4, 0.5, 0.6, 1.0), "Closest with Repeat wraps both indices");
  Chk(SameRgba(os::SampleExtended(img, 3, 1, -0.5, 0.5, ExtensionMode::Extend, SF::Closest), 0.1, 0.2, 0.3, 1.0) && SameRgba(os::SampleExtended(img, 3, 1, 9.5, 0.5, ExtensionMode::Extend, SF::Closest), 0.7, 0.8, 0.9, 1.0) && SameRgba(os::SampleExtended(img, 3, 1, -0.5, 0.5, ExtensionMode::Mirror, SF::Closest), 0.1, 0.2, 0.3, 1.0) && SameRgba(os::SampleExtended(img, 3, 1, -1.5, 0.5, ExtensionMode::Mirror, SF::Closest), 0.4, 0.5, 0.6, 1.0) && SameRgba(os::SampleExtended(img, 3, 1, 3.5, 0.5, ExtensionMode::Mirror, SF::Closest), 0.7, 0.8, 0.9, 1.0) && SameRgba(os::SampleExtended(img, 3, 1, 4.5, 0.5, ExtensionMode::Mirror, SF::Closest), 0.4, 0.5, 0.6, 1.0), "Extend repeats the edge texel, Mirror reflects (-0.5 -> texel 0, -1.5 -> texel 1, 3.5 -> texel 2, 4.5 -> texel 1)");
  Chk(SameRgba(os::SampleExtended(img, 3, 1, -0.5, 0.5, ExtensionMode::Clip, SF::Closest), 0, 0, 0, 0) && SameRgba(os::SampleExtended(img, 3, 1, 1.5, 1.5, ExtensionMode::Clip, SF::Closest), 0, 0, 0, 0) && SameRgba(os::SampleExtended(img, 3, 1, 1.5, -0.1, ExtensionMode::Clip, SF::Closest), 0, 0, 0, 0), "Clip outside the image is transparent black");
  Chk(SameRgba(os::SampleExtended(img, 3, 1, 1.5, 0.5, ExtensionMode::Repeat, SF::Linear), 0.4, 0.5, 0.6, 1.0) && SameRgba(os::SampleExtended(img, 3, 1, 1.0, 0.5, ExtensionMode::Repeat, SF::Linear), 0.25, 0.35, 0.45, 1.0) && SameRgba(os::SampleExtended(img, 3, 1, 2.0, 0.5, ExtensionMode::Repeat, SF::Linear), 0.55, 0.65, 0.75, 1.0), "Linear at a texel centre is the texel, halfway between two centres their mean");
  Chk(SameRgba(os::SampleExtended(img, 3, 1, 3.0, 0.5, ExtensionMode::Repeat, SF::Linear), 0.4, 0.5, 0.6, 1.0, 1e-12) && SameRgba(os::SampleExtended(img, 3, 1, 3.0, 0.5, ExtensionMode::Extend, SF::Linear), 0.7, 0.8, 0.9, 1.0) && SameRgba(os::SampleExtended(img, 3, 1, 3.0, 0.5, ExtensionMode::Mirror, SF::Linear), 0.7, 0.8, 0.9, 1.0) && SameRgba(os::SampleExtended(img, 3, 1, 0.0, 0.5, ExtensionMode::Repeat, SF::Linear), 0.4, 0.5, 0.6, 1.0), "Linear across the right edge mixes texel 2 with texel 0 (Repeat: (0.7 + 0.1)/2 = 0.4), 2 and 2 (Extend, Mirror: 0.7)");
  Chk(SameRgba(os::SampleExtended(img, 3, 1, 3.0, 0.5, ExtensionMode::Clip, SF::Linear), 0.7, 0.8, 0.9, 0.5) && SameRgba(os::SampleExtended(img, 3, 1, 3.25, 0.5, ExtensionMode::Clip, SF::Linear), 0.7, 0.8, 0.9, 0.25) && SameRgba(os::SampleExtended(img, 3, 1, 0.5, 0.0, ExtensionMode::Clip, SF::Linear), 0.1, 0.2, 0.3, 0.5), "Linear with Clip keeps the colour and lets the alpha fall (0.5 at the edge, 0.25 a quarter texel further, 0.5 at the top row's upper edge)");
  Chk(SameRgba(os::SampleExtended(img, 3, 1, 4.5, 0.5, ExtensionMode::Clip, SF::Linear), 0, 0, 0, 0) && SameRgba(os::SampleExtended(img, 3, 1, 0.5, 5.0, ExtensionMode::Clip, SF::Linear), 0, 0, 0, 0), "Linear far outside a clipped image is transparent black");
  std::vector<Rgba4> half = img;
  half[2].a = 0.5;
  Chk(SameRgba(os::SampleExtended(half, 3, 1, 3.0, 0.5, ExtensionMode::Repeat, SF::Linear), (0.5 * 0.7 * 0.5 + 0.5 * 0.1) / (0.5 * 0.5 + 0.5), (0.5 * 0.8 * 0.5 + 0.5 * 0.2) / (0.5 * 0.5 + 0.5), (0.5 * 0.9 * 0.5 + 0.5 * 0.3) / (0.5 * 0.5 + 0.5), 0.5 * 0.5 + 0.5, 1e-12), "Linear weights the colours by the alphas: a half-transparent texel counts half in the colour and in the alpha");
  Chk(!SameRgba(os::SampleExtended(img, 3, 1, -0.5, 0.5, ExtensionMode::Repeat, SF::Closest), 0.1, 0.2, 0.3, 1.0) && SameRgba(os::SampleExtended(img, 3, 1, -0.5, 0.5, ExtensionMode::Mirror, SF::Closest), 0.1, 0.2, 0.3, 1.0), "negative control: Repeat at -0.5 is texel 2 and not texel 0 (Extend and Mirror give texel 0)");
  const std::vector<Rgba4> two = {{0.1, 0.1, 0.1, 1}, {0.3, 0.3, 0.3, 1}, {0.5, 0.5, 0.5, 1}, {0.9, 0.9, 0.9, 1}};  // 2 x 2
  Chk(SameRgba(os::SampleExtended(two, 2, 2, 2.0, 2.0, ExtensionMode::Repeat, SF::Linear), 0.45, 0.45, 0.45, 1.0) && SameRgba(os::SampleExtended(two, 2, 2, 1.0, 1.0, ExtensionMode::Repeat, SF::Linear), 0.45, 0.45, 0.45, 1.0) && SameRgba(os::SampleExtended(two, 2, 2, 1.0, 0.5, ExtensionMode::Repeat, SF::Linear), 0.2, 0.2, 0.2, 1.0) && SameRgba(os::SampleExtended(two, 2, 2, 0.75, 0.75, ExtensionMode::Extend, SF::Linear), 0.1 * 0.5625 + 0.3 * 0.1875 + 0.5 * 0.1875 + 0.9 * 0.0625, 0.1 * 0.5625 + 0.3 * 0.1875 + 0.5 * 0.1875 + 0.9 * 0.0625, 0.1 * 0.5625 + 0.3 * 0.1875 + 0.5 * 0.1875 + 0.9 * 0.0625, 1.0), "a two-dimensional case: Repeat at the corners mixes all four texels, bilinear weights 9/16, 3/16, 3/16, 1/16 at (0.75, 0.75) with Extend");
  Chk(SameRgba(os::SampleExtended(std::vector<Rgba4>(4), 2, 3, 0.5, 0.5, ExtensionMode::Repeat, SF::Closest), 0, 0, 0, 0) && SameRgba(os::SampleExtended(std::vector<Rgba4>(5), 2, 3, 0.5, 0.5, ExtensionMode::Repeat, SF::Closest), 0, 0, 0, 0) && SameRgba(os::SampleExtended(std::vector<Rgba4>(6), 2, 3, 0.5, 0.5, ExtensionMode::Repeat, SF::Closest), 0, 0, 0, 1), "a buffer with fewer than w x h texels reads transparent black, one with exactly w x h reads its texels");
  const std::vector<Rgba4> single = {{0.3, 0.6, 0.9, 0.8}};
  Chk(SameRgba(os::SampleExtended(single, 1, 1, 0.5, 0.5, ExtensionMode::Clip, SF::Closest), 0.3, 0.6, 0.9, 0.8) && SameRgba(os::SampleExtended(single, 1, 1, 0.5, 0.5, ExtensionMode::Clip, SF::Linear), 0.3, 0.6, 0.9, 0.8) && SameRgba(os::SampleExtended(single, 1, 1, 7.5, -3.5, ExtensionMode::Mirror, SF::Closest), 0.3, 0.6, 0.9, 0.8) && SameRgba(os::SampleExtended(single, 1, 1, 1.5, 0.5, ExtensionMode::Repeat, SF::Linear), 0.3, 0.6, 0.9, 0.8), "a 1 x 1 image is read in every mode");
  Chk(SameRgba(os::SampleExtended(img, 3, 1, 1.5, 0.5, ExtensionMode::Repeat, SF::Closest), 0.4, 0.5, 0.6, 1.0) && SameRgba(os::SampleExtended(std::vector<Rgba4>(2), 3, 1, 1.5, 0.5, ExtensionMode::Repeat, SF::Closest), 0, 0, 0, 0) && SameRgba(os::SampleExtended(img, 0, 1, 1.5, 0.5, ExtensionMode::Repeat, SF::Linear), 0, 0, 0, 0), "a buffer shorter than w x h or an empty image reads transparent black");
}

// D8-BLENDER-CENSUS-2045 (alpha modes). Clauses: Straight -> Premultiplied multiplies the colour by the alpha ((0.8, 0.4, 0.2, 0.5) -> (0.4, 0.2, 0.1, 0.5)); Premultiplied -> Straight divides (back to the original, also for alpha 0.25);
// alpha 0 un-premultiplies to (0, 0, 0, 0); the round trip Straight -> Premultiplied -> Straight is the identity for alpha > 0; converting to the same mode changes nothing; ChannelPacked to Straight or Premultiplied keeps the colour
// and sets alpha 1 (the alpha was data); Straight or Premultiplied to ChannelPacked changes no channel; over a background colour (0.2, 0.4, 0.6): Straight gives c a + bg (1 - a), Premultiplied gives c + bg (1 - a),
// ChannelPacked gives the colour itself with alpha 1; a straight and a premultiplied pixel that mean the same colour give the same result over the background; a premultiplied pixel with colour above its alpha (an additive
// glow, alpha 0) shows colour + background; the alpha of a packed pixel does not change what is shown (alpha 0.1 and 0.9 give the same colour).
D8_EXTRA_TEST(Sq27OutscapeAlphaModesConvertStraightPremultipliedAndPacked) {
  const Rgba4 s{0.8, 0.4, 0.2, 0.5};
  Chk(SameRgba(os::ConvertAlphaMode(s, AlphaMode::Straight, AlphaMode::Premultiplied), 0.4, 0.2, 0.1, 0.5), "Straight to Premultiplied multiplies the colour by the alpha");
  const Rgba4 p{0.4, 0.2, 0.1, 0.5};
  Chk(SameRgba(os::ConvertAlphaMode(p, AlphaMode::Premultiplied, AlphaMode::Straight), 0.8, 0.4, 0.2, 0.5), "Premultiplied to Straight divides the colour by the alpha");
  Chk(SameRgba(os::ConvertAlphaMode({0.1, 0.05, 0.025, 0.25}, AlphaMode::Premultiplied, AlphaMode::Straight), 0.4, 0.2, 0.1, 0.25) && SameRgba(os::ConvertAlphaMode({0.3, 0.2, 0.1, 1.0}, AlphaMode::Premultiplied, AlphaMode::Straight), 0.3, 0.2, 0.1, 1.0) && SameRgba(os::ConvertAlphaMode({0.3, 0.2, 0.1, 1.0}, AlphaMode::Straight, AlphaMode::Premultiplied), 0.3, 0.2, 0.1, 1.0), "alpha 0.25 divides by 0.25 and alpha 1 changes nothing");
  Chk(SameRgba(os::ConvertAlphaMode({0.3, 0.2, 0.1, 0.0}, AlphaMode::Premultiplied, AlphaMode::Straight), 0, 0, 0, 0) && SameRgba(os::ConvertAlphaMode({0.3, 0.2, 0.1, 0.0}, AlphaMode::Straight, AlphaMode::Premultiplied), 0, 0, 0, 0), "alpha 0 gives colour 0 in both directions");
  bool trip = true;
  for (double a : {0.05, 0.3, 0.77, 1.0}) {
    const Rgba4 in{0.9, 0.35, 0.02, a};
    const Rgba4 back = os::ConvertAlphaMode(os::ConvertAlphaMode(in, AlphaMode::Straight, AlphaMode::Premultiplied), AlphaMode::Premultiplied, AlphaMode::Straight);
    trip = trip && SameRgba(back, 0.9, 0.35, 0.02, a, 1e-12);
  }
  Chk(trip, "Straight -> Premultiplied -> Straight is the identity for alpha > 0");
  Chk(SameRgba(os::ConvertAlphaMode(s, AlphaMode::Straight, AlphaMode::Straight), 0.8, 0.4, 0.2, 0.5) && SameRgba(os::ConvertAlphaMode(s, AlphaMode::Premultiplied, AlphaMode::Premultiplied), 0.8, 0.4, 0.2, 0.5) && SameRgba(os::ConvertAlphaMode(s, AlphaMode::ChannelPacked, AlphaMode::ChannelPacked), 0.8, 0.4, 0.2, 0.5), "the same mode changes nothing");
  Chk(SameRgba(os::ConvertAlphaMode(s, AlphaMode::ChannelPacked, AlphaMode::Straight), 0.8, 0.4, 0.2, 1.0) && SameRgba(os::ConvertAlphaMode(s, AlphaMode::ChannelPacked, AlphaMode::Premultiplied), 0.8, 0.4, 0.2, 1.0), "leaving ChannelPacked keeps the colour and gives an opaque pixel");
  Chk(SameRgba(os::ConvertAlphaMode(s, AlphaMode::Straight, AlphaMode::ChannelPacked), 0.8, 0.4, 0.2, 0.5) && SameRgba(os::ConvertAlphaMode(s, AlphaMode::Premultiplied, AlphaMode::ChannelPacked), 0.8, 0.4, 0.2, 0.5), "entering ChannelPacked changes no channel");
  Chk(SameRgba(os::OverBackground(s, AlphaMode::Straight, 0.2, 0.4, 0.6), 0.8 * 0.5 + 0.2 * 0.5, 0.4 * 0.5 + 0.4 * 0.5, 0.2 * 0.5 + 0.6 * 0.5, 1.0), "Straight over a background: c a + bg (1 - a)");
  Chk(SameRgba(os::OverBackground(p, AlphaMode::Premultiplied, 0.2, 0.4, 0.6), 0.4 + 0.2 * 0.5, 0.2 + 0.4 * 0.5, 0.1 + 0.6 * 0.5, 1.0), "Premultiplied over a background: c + bg (1 - a)");
  Chk(SameRgba(os::OverBackground({0.8, 0.4, 0.2, 0.1}, AlphaMode::ChannelPacked, 0.2, 0.4, 0.6), 0.8, 0.4, 0.2, 1.0) && SameRgba(os::OverBackground({0.8, 0.4, 0.2, 0.9}, AlphaMode::ChannelPacked, 0.2, 0.4, 0.6), 0.8, 0.4, 0.2, 1.0), "ChannelPacked shows the colour whatever the alpha channel holds");
  const Rgba4 a = os::OverBackground(s, AlphaMode::Straight, 0.2, 0.4, 0.6), b = os::OverBackground(os::ConvertAlphaMode(s, AlphaMode::Straight, AlphaMode::Premultiplied), AlphaMode::Premultiplied, 0.2, 0.4, 0.6);
  Chk(SameRgba(a, b.r, b.g, b.b, b.a), "a straight pixel and the same pixel premultiplied show the same colour over the background");
  Chk(SameRgba(os::OverBackground({0.3, 0.2, 0.1, 0.0}, AlphaMode::Premultiplied, 0.2, 0.4, 0.6), 0.5, 0.6, 0.7, 1.0) && SameRgba(os::OverBackground({0.3, 0.2, 0.1, 0.0}, AlphaMode::Straight, 0.2, 0.4, 0.6), 0.2, 0.4, 0.6, 1.0), "a premultiplied pixel of alpha 0 still adds its colour (an additive glow); a straight one of alpha 0 hides it");
  Chk(!SameRgba(os::OverBackground(s, AlphaMode::Straight, 0.2, 0.4, 0.6), os::OverBackground(s, AlphaMode::Premultiplied, 0.2, 0.4, 0.6).r, os::OverBackground(s, AlphaMode::Premultiplied, 0.2, 0.4, 0.6).g, os::OverBackground(s, AlphaMode::Premultiplied, 0.2, 0.4, 0.6).b, 1.0, 1e-3), "negative control: the same numbers read as straight and as premultiplied show different colours");
}

// D8-BLENDER-CENSUS-0850 (output colour mode). Clauses: BW (PNG colour type 0) holds one sample per pixel, the Rec. 709 luma 0.2126 r + 0.7152 g + 0.0722 b rounded to 8 bits: red 54, green 182, blue 18, grey 0.6 -> 153, (0.25, 0.5, 0.75)
// -> 119, (1.5, -0.2, 0.3) -> 50; RGB (type 2) holds three samples and drops the alpha: red 255 0 0, (0.6 grey) 153 153 153, (0.25, 0.5, 0.75) -> 64 128 191, (1.5, -0.2, 0.3) -> 255 0 77 (out of range clamps); RGBA (type 6) holds four,
// alpha 1 -> 255, 0.5 -> 128, 0 -> 0, 0.25 -> 64, 0.75 -> 191, 2.0 -> 255; the image size is in IHDR, every chunk CRC, the zlib header, the Adler-32, the stored block lengths and the scanline filter bytes are correct (found by the independent
// reader), the chunk order is IHDR, IDAT, IEND, and the sample count is w x h x channels; a size below 1, a buffer of the wrong length and a depth other than 8 or 16 are refused with a message and an empty result; the three modes
// give different colour types and sample counts (negative control).
D8_EXTRA_TEST(Sq27OutscapeOutputColorModeWritesBwRgbOrRgbaPng) {
  std::string err;
  const std::vector<uint8_t> bw = os::EncodePngColorMode(3, 2, kPixels6, os::ColorMode::Bw, 8, 0, 0, &err);
  const Decoded dbw = DecodePng(bw);
  Chk(dbw.ok && dbw.w == 3 && dbw.h == 2 && dbw.depth == 8 && dbw.ctype == 0, "BW: a valid PNG of 3 x 2, 8 bit, colour type 0 (the reader checked signature, chunk CRCs, zlib, Adler-32 and filters)");
  Chk(dbw.samples == std::vector<uint32_t>({54, 182, 18, 153, 119, 50}), "BW holds one luma sample per pixel: 54 182 18 153 119 50");
  const Decoded drgb = DecodePng(os::EncodePngColorMode(3, 2, kPixels6, os::ColorMode::Rgb, 8, 0, 0, &err));
  Chk(drgb.ok && drgb.ctype == 2 && drgb.depth == 8 && drgb.w == 3 && drgb.h == 2, "RGB: colour type 2, 8 bit, 3 x 2");
  Chk(drgb.samples == std::vector<uint32_t>({255, 0, 0, 0, 255, 0, 0, 0, 255, 153, 153, 153, 64, 128, 191, 255, 0, 77}), "RGB holds three samples per pixel with the alpha dropped and out-of-range values clamped");
  const Decoded drgba = DecodePng(os::EncodePngColorMode(3, 2, kPixels6, os::ColorMode::Rgba, 8, 0, 0, &err));
  Chk(drgba.ok && drgba.ctype == 6 && drgba.depth == 8, "RGBA: colour type 6, 8 bit");
  Chk(drgba.samples == std::vector<uint32_t>({255, 0, 0, 255, 0, 255, 0, 128, 0, 0, 255, 0, 153, 153, 153, 64, 64, 128, 191, 191, 255, 0, 77, 255}), "RGBA holds four samples per pixel, the alpha rounded like the colour");
  Chk(dbw.order == std::vector<std::string>({"IHDR", "IDAT", "IEND"}) && drgb.order == dbw.order && !dbw.phys, "the chunks are IHDR, IDAT, IEND and no pHYs without an aspect");
  Chk(dbw.samples.size() == 6 && drgb.samples.size() == 18 && drgba.samples.size() == 24 && dbw.ctype != drgb.ctype && drgb.ctype != drgba.ctype, "negative control: the three modes differ in colour type and sample count");
  const Decoded one = DecodePng(os::EncodePngColorMode(1, 1, {0.2126, 0.7152, 0.0722, 1.0}, os::ColorMode::Bw, 8, 0, 0, &err));
  Chk(one.ok && one.samples.size() == 1 && one.samples[0] == 143, "a 1 x 1 image is valid; the luma of (0.2126, 0.7152, 0.0722) is 0.2126^2 + 0.7152^2 + 0.0722^2 = 0.56192264, which is 143 in 8 bits");
  const Decoded big = DecodePng(os::EncodePngColorMode(300, 300, std::vector<double>(300 * 300 * 4, 0.5), os::ColorMode::Rgba, 8, 0, 0, &err));
  Chk(big.ok && big.samples.size() == 300u * 300u * 4u && big.samples[0] == 128 && big.samples.back() == 128, "a 300 x 300 RGBA image (360000 bytes, several stored blocks) reads back whole (0.5 -> 128)");
  Chk(os::EncodePngColorMode(0, 2, kPixels, os::ColorMode::Rgb, 8, 0, 0, &err).empty() && !err.empty(), "a width of 0 is refused with a message");
  err.clear();
  Chk(os::EncodePngColorMode(2, 0, kPixels, os::ColorMode::Rgb, 8, 0, 0, &err).empty() && !err.empty(), "a height of 0 is refused");
  err.clear();
  Chk(os::EncodePngColorMode(2, 2, std::vector<double>(15, 0.5), os::ColorMode::Rgb, 8, 0, 0, &err).empty() && !err.empty() && os::EncodePngColorMode(2, 2, std::vector<double>(17, 0.5), os::ColorMode::Rgb, 8, 0, 0, nullptr).empty(), "a buffer that is not w x h x 4 long is refused");
  err.clear();
  Chk(os::EncodePngColorMode(2, 2, kPixels, os::ColorMode::Rgb, 12, 0, 0, &err).empty() && !err.empty() && os::EncodePngColorMode(2, 2, kPixels, os::ColorMode::Rgb, 32, 0, 0, nullptr).empty(), "a depth other than 8 and 16 is refused");
  Chk(os::ColorModeChannels(os::ColorMode::Bw) == 1 && os::ColorModeChannels(os::ColorMode::Rgb) == 3 && os::ColorModeChannels(os::ColorMode::Rgba) == 4, "the modes have 1, 3 and 4 channels");
  Chk(Near(os::LumaRec709(1, 1, 1), 1.0, 1e-12) && Near(os::LumaRec709(1, 0, 0), 0.2126, 1e-15) && Near(os::LumaRec709(0, 1, 0), 0.7152, 1e-15) && Near(os::LumaRec709(0, 0, 1), 0.0722, 1e-15), "the luma coefficients are 0.2126, 0.7152, 0.0722");
}

// D8-BLENDER-CENSUS-0851 (output colour depth). Clauses: a channel of 8 bits holds round(v x 255), of 16 bits round(v x 65535), halves up (0.5 -> 128 and 32768, 0.25 -> 64 and 16384, 0.75 -> 191 and 49151), clamped to 0 .. 1
// (1.5 -> 255 and 65535, -0.2 -> 0), a not-a-number value is 0, 1 -> 255 / 65535, 0 -> 0, 1/255 -> 1; the PNG at 16 bits has bit depth 16 in IHDR and big-endian samples, whole-image values worked out separately: BW 13933 46871 4732 39321 30467
// 12944, RGB (0.6 grey) 39321 39321 39321, (0.25, 0.5, 0.75) 16384 32768 49151, (1.5, -0.2, 0.3) 65535 0 19661, RGBA alpha 0.5 -> 32768, 0.25 -> 16384, 2.0 -> 65535; the two bytes of a 16-bit sample are in the order high, low
// (65535 -> FF FF, 32768 -> 80 00, 256 -> 01 00); 8 and 16 bits of the same image differ in IHDR, in raw size (twice the sample bytes) and in the samples (negative control); the 16-bit sample / 257 is within 1 of the 8-bit sample.
D8_EXTRA_TEST(Sq27OutscapeOutputColorDepthWrites8Or16BitSamples) {
  Chk(os::QuantiseChannel(0.5, 8) == 128 && os::QuantiseChannel(0.5, 16) == 32768 && os::QuantiseChannel(0.25, 8) == 64 && os::QuantiseChannel(0.25, 16) == 16384 && os::QuantiseChannel(0.75, 8) == 191 && os::QuantiseChannel(0.75, 16) == 49151, "0.25, 0.5 and 0.75 give 64 128 191 at 8 bits and 16384 32768 49151 at 16 bits (halves up)");
  Chk(os::QuantiseChannel(0.0, 8) == 0 && os::QuantiseChannel(1.0, 8) == 255 && os::QuantiseChannel(0.0, 16) == 0 && os::QuantiseChannel(1.0, 16) == 65535 && os::QuantiseChannel(1.0 / 255.0, 8) == 1 && os::QuantiseChannel(1.0 / 65535.0, 16) == 1 && os::QuantiseChannel(0.4 / 255.0, 8) == 0 && os::QuantiseChannel(0.6 / 255.0, 8) == 1, "0 and 1 are the end codes; 0.4 and 0.6 of one step round to 0 and 1");
  Chk(os::QuantiseChannel(1.5, 8) == 255 && os::QuantiseChannel(1.5, 16) == 65535 && os::QuantiseChannel(-0.2, 8) == 0 && os::QuantiseChannel(-0.2, 16) == 0 && os::QuantiseChannel(1e30, 16) == 65535 && os::QuantiseChannel(-1e30, 8) == 0, "values outside 0 .. 1 clamp");
  Chk(os::QuantiseChannel(std::nan(""), 8) == 0 && os::QuantiseChannel(std::nan(""), 16) == 0, "a value that is not a number is 0");
  Chk(os::QuantiseChannel(0.6, 16) == 39321 && os::QuantiseChannel(0.2126, 16) == 13933 && os::QuantiseChannel(0.3, 16) == 19661 && os::QuantiseChannel(0.6, 8) == 153, "0.6 -> 39321 (16 bit) and 153 (8 bit), 0.2126 -> 13933, 0.3 -> 19661");
  std::string err;
  const Decoded bw = DecodePng(os::EncodePngColorMode(3, 2, kPixels6, os::ColorMode::Bw, 16, 0, 0, &err));
  Chk(bw.ok && bw.depth == 16 && bw.ctype == 0 && bw.samples == std::vector<uint32_t>({13933, 46871, 4732, 39321, 30467, 12944}), "BW at 16 bits: bit depth 16 and the six luma samples 13933 46871 4732 39321 30467 12944");
  const Decoded rgb = DecodePng(os::EncodePngColorMode(3, 2, kPixels6, os::ColorMode::Rgb, 16, 0, 0, &err));
  Chk(rgb.ok && rgb.depth == 16 && rgb.ctype == 2 && rgb.samples == std::vector<uint32_t>({65535, 0, 0, 0, 65535, 0, 0, 0, 65535, 39321, 39321, 39321, 16384, 32768, 49151, 65535, 0, 19661}), "RGB at 16 bits holds the worked-out samples");
  const Decoded rgba = DecodePng(os::EncodePngColorMode(3, 2, kPixels6, os::ColorMode::Rgba, 16, 0, 0, &err));
  Chk(rgba.ok && rgba.depth == 16 && rgba.ctype == 6 && rgba.samples == std::vector<uint32_t>({65535, 0, 0, 65535, 0, 65535, 0, 32768, 0, 0, 65535, 0, 39321, 39321, 39321, 16384, 16384, 32768, 49151, 49151, 65535, 0, 19661, 65535}), "RGBA at 16 bits holds the worked-out samples with alpha 32768, 0, 16384, 49151, 65535");
  const std::vector<uint8_t> bytes = os::EncodePngColorMode(3, 1, {1, 1, 1, 1, 0.5, 0.5, 0.5, 1, 256.0 / 65535.0, 256.0 / 65535.0, 256.0 / 65535.0, 1}, os::ColorMode::Bw, 16, 0, 0, &err);
  // the raw scanline starts after the zlib header (2) and stored block header (5) inside IDAT: signature 8 + IHDR 25 + IDAT length/type 8
  const size_t rawAt = 8 + 25 + 8 + 2 + 5;
  Chk(bytes.size() > rawAt + 7 && bytes[rawAt] == 0 && bytes[rawAt + 1] == 0xFF && bytes[rawAt + 2] == 0xFF && bytes[rawAt + 3] == 0x80 && bytes[rawAt + 4] == 0x00 && bytes[rawAt + 5] == 0x01 && bytes[rawAt + 6] == 0x00, "the bytes of a 16-bit sample are high then low: FF FF, 80 00, 01 00 after the filter byte");
  std::string errDepth;
  Chk(os::EncodePngColorMode(2, 2, kPixels, os::ColorMode::Rgb, 12, 0, 0, &errDepth).empty() && !errDepth.empty() && os::EncodePngColorMode(2, 2, kPixels, os::ColorMode::Rgb, 0, 0, 0, nullptr).empty() && os::EncodePngColorMode(2, 2, kPixels, os::ColorMode::Rgb, 32, 0, 0, nullptr).empty() && os::EncodePngColorMode(2, 2, kPixels, os::ColorMode::Rgb, 9, 0, 0, nullptr).empty() && os::EncodePngColorMode(2, 2, kPixels, os::ColorMode::Rgb, 7, 0, 0, nullptr).empty() && !os::EncodePngColorMode(2, 2, kPixels, os::ColorMode::Rgb, 16, 0, 0, nullptr).empty(), "a depth other than 8 and 16 (7, 9, 12, 32, 0) is refused with a message, 16 is accepted");
  const Decoded e8 = DecodePng(os::EncodePngColorMode(3, 2, kPixels6, os::ColorMode::Rgba, 8, 0, 0, &err));
  bool close = e8.ok && rgba.ok && e8.samples.size() == rgba.samples.size();
  for (size_t i = 0; close && i < e8.samples.size(); ++i) close = std::fabs(static_cast<double>(rgba.samples[i]) / 257.0 - static_cast<double>(e8.samples[i])) <= 1.0;
  Chk(close, "every 16-bit sample divided by 257 is within 1 of the 8-bit sample");
  Chk(e8.depth != rgba.depth && e8.samples != rgba.samples, "negative control: 8 and 16 bits differ in the header and in the samples");
  std::vector<double> ramp(150 * 100 * 4);
  for (size_t i = 0; i < ramp.size(); ++i) ramp[i] = static_cast<double>(i % 1021) / 1020.0;
  const Decoded bigDepth = DecodePng(os::EncodePngColorMode(150, 100, ramp, os::ColorMode::Rgb, 16, 0, 0, &err));
  bool bigOk = bigDepth.ok && bigDepth.samples.size() == 150u * 100u * 3u;
  for (size_t px = 0; bigOk && px < 150u * 100u; ++px)
    for (size_t k = 0; k < 3; ++k) {
      const double v = static_cast<double>((px * 4 + k) % 1021) / 1020.0;
      bigOk = bigOk && bigDepth.samples[px * 3 + k] == static_cast<uint32_t>(std::floor(v * 65535.0 + 0.5));
    }
  Chk(bigOk, "a 150 x 100 RGB image at 16 bits (90000 data bytes, two stored blocks) reads back sample by sample");
  const std::vector<uint8_t> p8 = os::EncodePngColorMode(40, 40, std::vector<double>(40 * 40 * 4, 0.5), os::ColorMode::Rgb, 8, 0, 0, &err);
  const std::vector<uint8_t> p16 = os::EncodePngColorMode(40, 40, std::vector<double>(40 * 40 * 4, 0.5), os::ColorMode::Rgb, 16, 0, 0, &err);
  Chk(p16.size() > p8.size() + 40 * 40 * 3 - 8 && DecodePng(p16).ok && DecodePng(p8).ok, "a 16-bit file carries one more byte per sample than the 8-bit one");
}

// D8-BLENDER-CENSUS-0832 (pixel aspect). Clauses: the displayed aspect of w x h pixels of aspect ax : ay is w ax / (h ay) (720 x 480 at 10 : 11 -> 1.363636..., 1920 x 1080 at 1 : 1 -> 16/9, 1440 x 1080 at 4 : 3 -> 16/9, 960 x 720
// at 3 : 4 -> 1.0); an aspect, width or height that is not positive or not finite gives 0; square-pixel size: ax >= ay stretches the width (720 x 480 at 11 : 10 -> 792 x 480; 1440 x 1080 at 4 : 3 -> 1920 x 1080), otherwise the height
// (720 x 480 at 10 : 11 -> 720 x 528; 960 x 720 at 3 : 4 -> 960 x 960), 1 : 1 changes nothing, the result has the displayed aspect (1920 / 1080 for the second) within half a pixel; invalid input gives 0 x 0; the PNG pixel density (pHYs,
// unit metre): 1 : 1 -> 2835 and 2835, 2 : 1 -> 1418 (2835 / 2 rounded) and 2835, 1 : 2 -> 2835 and 1418, 4 : 3 -> 2126 and 2835, 3 : 4 -> 2835 and 2126; a PNG written with an aspect carries pHYs between IHDR and IDAT with these numbers and
// unit 1, one written without an aspect (0, or either value not positive) carries none; the density ratio x : y is ay : ax (a wider pixel is less dense).
D8_EXTRA_TEST(Sq27OutscapePixelAspectScalesDisplaySizeAndDensity) {
  Chk(Near(os::DisplayAspect(720, 480, 10, 11), 720.0 * 10.0 / (480.0 * 11.0), 1e-12) && Near(os::DisplayAspect(720, 480, 10, 11), 1.3636363636363635, 1e-12) && Near(os::DisplayAspect(1920, 1080, 1, 1), 16.0 / 9.0, 1e-12) && Near(os::DisplayAspect(1440, 1080, 4, 3), 16.0 / 9.0, 1e-12) && Near(os::DisplayAspect(960, 720, 3, 4), 1.0, 1e-12), "the displayed aspect is w ax / (h ay): 720 x 480 at 10 : 11 is 1.3636, 1440 x 1080 at 4 : 3 is 16/9, 960 x 720 at 3 : 4 is 1");
  Chk(os::DisplayAspect(0, 480, 1, 1) == 0.0 && os::DisplayAspect(720, 0, 1, 1) == 0.0 && os::DisplayAspect(720, 480, 0, 1) == 0.0 && os::DisplayAspect(720, 480, 1, -1) == 0.0 && os::DisplayAspect(720, 480, std::nan(""), 1) == 0.0 && os::DisplayAspect(720, 480, 1, INFINITY) == 0.0 && os::DisplayAspect(-720, 480, 1, 1) == 0.0, "a size, aspect or infinity that is not valid gives 0");
  const os::PixelSize a = os::SquarePixelSize(720, 480, 11, 10), b = os::SquarePixelSize(1440, 1080, 4, 3), c = os::SquarePixelSize(720, 480, 10, 11), d = os::SquarePixelSize(960, 720, 3, 4), e = os::SquarePixelSize(640, 480, 1, 1);
  Chk(a.width == 792 && a.height == 480 && b.width == 1920 && b.height == 1080, "a wide pixel stretches the width: 720 x 480 at 11 : 10 -> 792 x 480, 1440 x 1080 at 4 : 3 -> 1920 x 1080");
  Chk(c.width == 720 && c.height == 528 && d.width == 960 && d.height == 960, "a tall pixel stretches the height: 720 x 480 at 10 : 11 -> 720 x 528, 960 x 720 at 3 : 4 -> 960 x 960");
  Chk(e.width == 640 && e.height == 480 && os::SquarePixelSize(641, 481, 1, 1).width == 641, "1 : 1 changes nothing");
  Chk(Near(static_cast<double>(b.width) / b.height, os::DisplayAspect(1440, 1080, 4, 3), 1e-12) && Near(static_cast<double>(c.width) / c.height, os::DisplayAspect(720, 480, 10, 11), 0.5 / 480.0), "the square-pixel picture has the displayed aspect (within half a pixel when rounded)");
  Chk(os::SquarePixelSize(0, 480, 1, 1).width == 0 && os::SquarePixelSize(720, 480, 0, 1).height == 0 && os::SquarePixelSize(720, 480, 1, std::nan("")).width == 0 && os::SquarePixelSize(720, -4, 1, 1).height == 0, "invalid input gives 0 x 0");
  const os::PixelDensity d11 = os::PixelDensityForAspect(1, 1), d21 = os::PixelDensityForAspect(2, 1), d12 = os::PixelDensityForAspect(1, 2), d43 = os::PixelDensityForAspect(4, 3), d34 = os::PixelDensityForAspect(3, 4);
  Chk(d11.perMetreX == 2835 && d11.perMetreY == 2835 && d21.perMetreX == 1418 && d21.perMetreY == 2835 && d12.perMetreX == 2835 && d12.perMetreY == 1418, "density: 1 : 1 -> 2835 2835, 2 : 1 -> 1418 2835, 1 : 2 -> 2835 1418");
  Chk(d43.perMetreX == 2126 && d43.perMetreY == 2835 && d34.perMetreX == 2835 && d34.perMetreY == 2126, "density: 4 : 3 -> 2126 2835, 3 : 4 -> 2835 2126");
  Chk(os::PixelDensityForAspect(0, 1).perMetreX == 0 && os::PixelDensityForAspect(1, -2).perMetreY == 0 && os::PixelDensityForAspect(std::nan(""), 1).perMetreX == 0, "a density for an aspect that is not positive is 0");
  std::string err;
  const Decoded wide = DecodePng(os::EncodePngColorMode(2, 2, kPixels, os::ColorMode::Rgb, 8, 4, 3, &err));
  Chk(wide.ok && wide.phys && wide.unit == 1 && wide.ppuX == 2126 && wide.ppuY == 2835 && wide.order == std::vector<std::string>({"IHDR", "pHYs", "IDAT", "IEND"}), "a PNG written at 4 : 3 carries pHYs 2126 x 2835 (unit metre) between IHDR and IDAT");
  const Decoded tall = DecodePng(os::EncodePngColorMode(2, 2, kPixels, os::ColorMode::Rgba, 16, 3, 4, &err));
  Chk(tall.ok && tall.phys && tall.ppuX == 2835 && tall.ppuY == 2126 && tall.depth == 16, "a PNG written at 3 : 4 carries pHYs 2835 x 2126");
  Chk(wide.ctype == 2 && wide.depth == 8 && wide.w == 2 && wide.h == 2 && wide.samples == std::vector<uint32_t>({255, 0, 0, 0, 255, 0, 0, 0, 255, 153, 153, 153}) && tall.ctype == 6 && tall.samples == std::vector<uint32_t>({65535, 0, 0, 65535, 0, 65535, 0, 32768, 0, 0, 65535, 0, 39321, 39321, 39321, 16384}), "the pictures written with an aspect hold their pixels as usual (RGB 8 bit and RGBA 16 bit)");
  Chk(!DecodePng(os::EncodePngColorMode(2, 2, kPixels, os::ColorMode::Rgb, 8, 0, 1, &err)).phys && !DecodePng(os::EncodePngColorMode(2, 2, kPixels, os::ColorMode::Rgb, 8, 1, 0, &err)).phys && !DecodePng(os::EncodePngColorMode(2, 2, kPixels, os::ColorMode::Rgb, 8, -1, 1, &err)).phys, "an aspect of 0 or below writes no pHYs");
  Chk(Near(static_cast<double>(wide.ppuX) / wide.ppuY, 3.0 / 4.0, 1e-3) && Near(static_cast<double>(tall.ppuX) / tall.ppuY, 4.0 / 3.0, 1e-3), "the density ratio x : y is ay : ax, a wider pixel is less dense");
}
