#pragma once

// Outscape wave 27, images: the image extension modes (what lies outside an image), the alpha modes (straight, premultiplied, channel packed), the output colour mode and depth with a PNG
// writer for them, and the pixel aspect of an output size. Header-only and free of the document model, like outscape_calc.h.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace dino8::kernel::outscape {

// ---- Extension modes -----------------------------------------------------------------------------------------------------------------
// What a texel index i outside 0 .. n - 1 of an image n texels long reads: Repeat tiles the image (i modulo n, also for negative i); Extend repeats the nearest edge texel; Clip has nothing there
// (-1: transparent black); Mirror reflects the image at its edges with the edge texel doubled (..., 2, 1, 0 | 0, 1, 2 | 2, 1, 0, ... for n = 3, period 2 n). An index inside the image is itself in
// every mode. An image with no texels (n <= 0) has no texel in any mode (-1).
enum class ExtensionMode { Repeat, Extend, Clip, Mirror };
inline long long ExtendIndex(ExtensionMode mode, long long i, long long n) {
  if (n <= 0) return -1;
  if (i >= 0 && i < n) return i;
  switch (mode) {
    case ExtensionMode::Repeat: {
      const long long r = i % n;
      return r < 0 ? r + n : r;
    }
    case ExtensionMode::Extend: return i < 0 ? 0 : n - 1;
    case ExtensionMode::Clip: return -1;
    case ExtensionMode::Mirror: {
      long long r = i % (2 * n);
      if (r < 0) r += 2 * n;
      return r < n ? r : 2 * n - 1 - r;
    }
  }
  return -1;
}

struct Rgba4 { double r = 0.0, g = 0.0, b = 0.0, a = 1.0; };
enum class SampleFilter { Closest, Linear };
// The colour of a w x h image (row-major, top row first, straight alpha) at the continuous position (u, v) in texel units (texel (i, j) covers [i, i + 1) x [j, j + 1), its centre is at (i + 1/2,
// j + 1/2)), with the extension mode applied to the texel indices. Closest reads the texel that contains the position; Linear mixes the four texels around the position with the bilinear weights, in
// premultiplied form (so a transparent texel adds no colour: the result colour is sum(weight a colour) / sum(weight a) and the alpha sum(weight a); with a total alpha of 0 the colour is black). A texel
// that Clip leaves out counts as transparent black.
inline Rgba4 SampleExtended(const std::vector<Rgba4>& image, int w, int h, double u, double v, ExtensionMode mode, SampleFilter filter) {
  auto texel = [&](long long i, long long j) -> Rgba4 {
    const long long ii = ExtendIndex(mode, i, w), jj = ExtendIndex(mode, j, h);
    if (ii < 0 || jj < 0) return {0.0, 0.0, 0.0, 0.0};
    return image[static_cast<size_t>(jj) * static_cast<size_t>(w) + static_cast<size_t>(ii)];
  };
  if (w <= 0 || h <= 0 || image.size() < static_cast<size_t>(w) * static_cast<size_t>(h)) return {0.0, 0.0, 0.0, 0.0};
  if (filter == SampleFilter::Closest) return texel(static_cast<long long>(std::floor(u)), static_cast<long long>(std::floor(v)));
  const double x = u - 0.5, y = v - 0.5;
  const double fx0 = std::floor(x), fy0 = std::floor(y);
  const long long i = static_cast<long long>(fx0), j = static_cast<long long>(fy0);
  const double fx = x - fx0, fy = y - fy0;
  const double wgt[4] = {(1.0 - fx) * (1.0 - fy), fx * (1.0 - fy), (1.0 - fx) * fy, fx * fy};
  const Rgba4 t[4] = {texel(i, j), texel(i + 1, j), texel(i, j + 1), texel(i + 1, j + 1)};
  double a = 0.0, r = 0.0, g = 0.0, b = 0.0;
  for (int k = 0; k < 4; ++k) {
    const double wa = wgt[k] * t[k].a;
    a += wa;
    r += wa * t[k].r;
    g += wa * t[k].g;
    b += wa * t[k].b;
  }
  if (a <= 0.0) return {0.0, 0.0, 0.0, 0.0};
  return {r / a, g / a, b / a, a};
}

// ---- Alpha modes -----------------------------------------------------------------------------------------------------------------------
// Straight: the colour channels are independent of the alpha (the colour of a half-transparent pixel is its full colour). Premultiplied: the colour channels are already multiplied by the alpha.
// ChannelPacked: the alpha channel carries another image (data), not an opacity; colour and alpha never influence each other. Conversion between the first two multiplies or divides the colour by the
// alpha (an alpha of 0 gives colour 0 when un-premultiplying); a conversion to or from ChannelPacked changes no channel, except that leaving ChannelPacked for a mode with an opacity gives an opaque
// pixel (alpha 1) because the data in the alpha channel is no opacity. Converting to the same mode changes nothing.
enum class AlphaMode { Straight, Premultiplied, ChannelPacked };
inline Rgba4 ConvertAlphaMode(const Rgba4& p, AlphaMode from, AlphaMode to) {
  if (from == to) return p;
  if (from == AlphaMode::ChannelPacked) return {p.r, p.g, p.b, 1.0};
  if (to == AlphaMode::ChannelPacked) return p;
  if (from == AlphaMode::Straight) return {p.r * p.a, p.g * p.a, p.b * p.a, p.a};
  if (p.a == 0.0) return {0.0, 0.0, 0.0, 0.0};
  return {p.r / p.a, p.g / p.a, p.b / p.a, p.a};
}
// The colour of a pixel seen over an opaque background colour: Straight c a + bg (1 - a); Premultiplied c + bg (1 - a); ChannelPacked the colour itself (the alpha channel is data and hides nothing).
inline Rgba4 OverBackground(const Rgba4& p, AlphaMode mode, double bgR, double bgG, double bgB) {
  switch (mode) {
    case AlphaMode::Straight: return {p.r * p.a + bgR * (1.0 - p.a), p.g * p.a + bgG * (1.0 - p.a), p.b * p.a + bgB * (1.0 - p.a), 1.0};
    case AlphaMode::Premultiplied: return {p.r + bgR * (1.0 - p.a), p.g + bgG * (1.0 - p.a), p.b + bgB * (1.0 - p.a), 1.0};
    case AlphaMode::ChannelPacked: return {p.r, p.g, p.b, 1.0};
  }
  return p;
}

// ---- Output colour mode and depth ------------------------------------------------------------------------------------------------------
// BW writes one grey channel, the Rec. 709 luma 0.2126 r + 0.7152 g + 0.0722 b of the colour; RGB writes three channels (the alpha is dropped, not multiplied in); RGBA writes four (colour, alpha).
// A channel of `bits` (8 or 16) bits holds round(clamp(v, 0, 1) (2^bits - 1)) (halves round up; a value that is not a number is 0).
enum class ColorMode { Bw, Rgb, Rgba };
inline int ColorModeChannels(ColorMode m) { return m == ColorMode::Bw ? 1 : (m == ColorMode::Rgb ? 3 : 4); }
inline double LumaRec709(double r, double g, double b) { return 0.2126 * r + 0.7152 * g + 0.0722 * b; }
inline uint32_t QuantiseChannel(double v, int bits) {
  if (std::isnan(v)) return 0u;
  const double maxCode = bits == 16 ? 65535.0 : 255.0;
  const double c = std::min(std::max(v, 0.0), 1.0);
  return static_cast<uint32_t>(std::floor(c * maxCode + 0.5));
}

// ---- Pixel aspect ---------------------------------------------------------------------------------------------------------------------
// A pixel aspect ax : ay is the width of a pixel to its height. The picture of w x h such pixels is shown w ax / (h ay) times as wide as high (DisplayAspect, 0 for a size or aspect that is not
// positive). Resampled to square pixels without losing resolution, the longer-pixel direction is stretched: ax >= ay gives (round(w ax / ay), h), otherwise (w, round(h ay / ax)). A PNG records the
// density of the pixels per metre in a pHYs chunk: the denser direction gets 2835 pixels per metre (72 per inch) and the other one 2835 times the smaller aspect over the larger.
inline double DisplayAspect(int w, int h, double ax, double ay) {
  if (w <= 0 || h <= 0 || !(ax > 0.0) || !(ay > 0.0) || !std::isfinite(ax) || !std::isfinite(ay)) return 0.0;
  return (static_cast<double>(w) * ax) / (static_cast<double>(h) * ay);
}
struct PixelSize { int width = 0, height = 0; };
inline PixelSize SquarePixelSize(int w, int h, double ax, double ay) {
  if (w <= 0 || h <= 0 || !(ax > 0.0) || !(ay > 0.0) || !std::isfinite(ax) || !std::isfinite(ay)) return {};
  if (ax >= ay) return {static_cast<int>(std::floor(w * ax / ay + 0.5)), h};
  return {w, static_cast<int>(std::floor(h * ay / ax + 0.5))};
}
struct PixelDensity { uint32_t perMetreX = 0, perMetreY = 0; };
inline PixelDensity PixelDensityForAspect(double ax, double ay) {
  if (!(ax > 0.0) || !(ay > 0.0) || !std::isfinite(ax) || !std::isfinite(ay)) return {};
  const double base = 2835.0;
  if (ax >= ay) return {static_cast<uint32_t>(std::floor(base * ay / ax + 0.5)), static_cast<uint32_t>(base)};
  return {static_cast<uint32_t>(base), static_cast<uint32_t>(std::floor(base * ax / ay + 0.5))};
}

// ---- PNG writer for a colour mode and depth ----------------------------------------------------------------------------------------------
namespace png27 {
inline uint32_t Crc32(const uint8_t* d, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i) {
    c ^= d[i];
    for (int k = 0; k < 8; ++k) c = (c & 1u) ? (c >> 1) ^ 0xEDB88320u : c >> 1;
  }
  return c ^ 0xFFFFFFFFu;
}
inline uint32_t Adler32(const std::vector<uint8_t>& d) {
  uint32_t a = 1, b = 0;
  for (uint8_t x : d) {
    a = (a + x) % 65521u;
    b = (b + a) % 65521u;
  }
  return (b << 16) | a;
}
inline void Be32(std::vector<uint8_t>* v, uint32_t x) {
  for (int s = 24; s >= 0; s -= 8) v->push_back(static_cast<uint8_t>(x >> s));
}
inline void Chunk(std::vector<uint8_t>* out, const char type[4], const std::vector<uint8_t>& body) {
  Be32(out, static_cast<uint32_t>(body.size()));
  std::vector<uint8_t> in(type, type + 4);
  in.insert(in.end(), body.begin(), body.end());
  out->insert(out->end(), in.begin(), in.end());
  Be32(out, Crc32(in.data(), in.size()));
}
}  // namespace png27

// The PNG of an image given as straight RGBA doubles in 0..1 (w x h x 4, top row first): the colour type 0 (BW), 2 (RGB) or 6 (RGBA) at `bits` 8 or 16 per channel (16-bit samples most significant byte
// first), filter type None on every scanline, one zlib stream of stored blocks. When aspectX and aspectY are both positive a pHYs chunk (unit: metre) with PixelDensityForAspect follows IHDR. Refused (empty
// result, message in *error) for a size below 1, a buffer of another length, or a depth other than 8 and 16.
inline std::vector<uint8_t> EncodePngColorMode(int w, int h, const std::vector<double>& rgba, ColorMode mode, int bits, double aspectX, double aspectY, std::string* error) {
  auto fail = [&](const char* why) {
    if (error) *error = why;
    return std::vector<uint8_t>();
  };
  if (w < 1 || h < 1) return fail("the image size must be at least 1 x 1");
  if (bits != 8 && bits != 16) return fail("the depth must be 8 or 16 bits");
  if (rgba.size() != static_cast<size_t>(w) * static_cast<size_t>(h) * 4u) return fail("the pixel buffer has the wrong length");
  const int ch = ColorModeChannels(mode);
  const int bytesPer = bits / 8;
  std::vector<uint8_t> raw;
  raw.reserve(static_cast<size_t>(h) * (1 + static_cast<size_t>(w) * ch * bytesPer));
  for (int y = 0; y < h; ++y) {
    raw.push_back(0);
    for (int x = 0; x < w; ++x) {
      const double* p = &rgba[(static_cast<size_t>(y) * w + x) * 4];
      double s[4];
      int n = 0;
      if (mode == ColorMode::Bw) {
        s[n++] = LumaRec709(p[0], p[1], p[2]);
      } else {
        s[n++] = p[0]; s[n++] = p[1]; s[n++] = p[2];
        if (mode == ColorMode::Rgba) s[n++] = p[3];
      }
      for (int k = 0; k < n; ++k) {
        const uint32_t code = QuantiseChannel(s[k], bits);
        if (bits == 16) raw.push_back(static_cast<uint8_t>(code >> 8));
        raw.push_back(static_cast<uint8_t>(code & 0xFFu));
      }
    }
  }
  std::vector<uint8_t> z = {0x78, 0x01};
  size_t at = 0;
  do {
    const size_t len = std::min<size_t>(65535, raw.size() - at);
    const bool last = at + len >= raw.size();
    z.push_back(last ? 1 : 0);
    z.push_back(static_cast<uint8_t>(len & 0xFF));
    z.push_back(static_cast<uint8_t>(len >> 8));
    z.push_back(static_cast<uint8_t>(~len & 0xFF));
    z.push_back(static_cast<uint8_t>((~len >> 8) & 0xFF));
    z.insert(z.end(), raw.begin() + static_cast<std::ptrdiff_t>(at), raw.begin() + static_cast<std::ptrdiff_t>(at + len));
    at += len;
  } while (at < raw.size());
  png27::Be32(&z, png27::Adler32(raw));
  std::vector<uint8_t> out = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
  std::vector<uint8_t> ihdr;
  png27::Be32(&ihdr, static_cast<uint32_t>(w));
  png27::Be32(&ihdr, static_cast<uint32_t>(h));
  ihdr.push_back(static_cast<uint8_t>(bits));
  ihdr.push_back(mode == ColorMode::Bw ? 0 : (mode == ColorMode::Rgb ? 2 : 6));
  ihdr.push_back(0); ihdr.push_back(0); ihdr.push_back(0);
  png27::Chunk(&out, "IHDR", ihdr);
  if (aspectX > 0.0 && aspectY > 0.0) {
    const PixelDensity d = PixelDensityForAspect(aspectX, aspectY);
    std::vector<uint8_t> phys;
    png27::Be32(&phys, d.perMetreX);
    png27::Be32(&phys, d.perMetreY);
    phys.push_back(1);
    png27::Chunk(&out, "pHYs", phys);
  }
  png27::Chunk(&out, "IDAT", z);
  png27::Chunk(&out, "IEND", {});
  return out;
}

}  // namespace dino8::kernel::outscape
