// SQ8 outscape: tests of the app's image writers (dino8-app/src/render/ImageIO.cpp, compiled into this binary when the app sources are present) for the Register row
// D8-ENSCAPE-EXPOSURE-0023: an image can be saved as a floating-point high dynamic range file holding unclamped linear radiance with no tone mapping. The files written
// by SaveImageHdr (Radiance RGBE) and SaveImageExr (OpenEXR, 32-bit float) are decoded here by DECODERS WRITTEN IN THIS TEST from the file-format descriptions
// (OpenEXR file layout: magic 0x76 0x2f 0x31 0x01, version word, header attributes, scanline offset table, scanline chunks of planar channels; Radiance picture format:
// "#?RADIANCE" header, "-Y h +X w" resolution line, four-byte shared-exponent pixels, value = mantissa * 2^(exponent - 136)). The loaders in ImageIO.cpp are not used.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "test_registry.h"

#ifdef DINO8_TEST_HAS_IMAGEIO
#include "render/ImageIO.h"

namespace {
namespace fs = std::filesystem;

bool ReadAll(const std::string& path, std::vector<unsigned char>* out) {
  FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) return false;
  std::fseek(f, 0, SEEK_END);
  const long n = std::ftell(f);
  std::fseek(f, 0, SEEK_SET);
  out->resize(static_cast<size_t>(n));
  const size_t got = n > 0 ? std::fread(out->data(), 1, out->size(), f) : 0;
  std::fclose(f);
  return got == out->size();
}
uint32_t U32(const std::vector<unsigned char>& b, size_t o) { return b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (static_cast<uint32_t>(b[o + 3]) << 24); }
uint64_t U64(const std::vector<unsigned char>& b, size_t o) { return static_cast<uint64_t>(U32(b, o)) | (static_cast<uint64_t>(U32(b, o + 4)) << 32); }
float F32(const std::vector<unsigned char>& b, size_t o) { const uint32_t u = U32(b, o); float f; std::memcpy(&f, &u, 4); return f; }

struct Decoded { int w = 0, h = 0; std::vector<float> rgb; std::string why; };

// OpenEXR decoder (single-part scanline, no compression, FLOAT channels), written from the file layout description.
Decoded DecodeExr(const std::vector<unsigned char>& b) {
  Decoded d;
  if (b.size() < 8 || b[0] != 0x76 || b[1] != 0x2f || b[2] != 0x31 || b[3] != 0x01) { d.why = "bad magic"; return d; }
  if (U32(b, 4) != 2) { d.why = "version word is not plain version 2"; return d; }
  size_t p = 8;
  std::vector<std::string> chNames;
  int comp = -1, xMin = 0, yMin = 0, xMax = -1, yMax = -1, lineOrder = -1;
  while (p < b.size() && b[p] != 0) {
    std::string name, type;
    while (b[p]) name += static_cast<char>(b[p++]);
    ++p;
    while (b[p]) type += static_cast<char>(b[p++]);
    ++p;
    const uint32_t size = U32(b, p);
    p += 4;
    const size_t end = p + size;
    if (name == "channels") {
      size_t q = p;
      while (q < end && b[q] != 0) {
        std::string c;
        while (b[q]) c += static_cast<char>(b[q++]);
        ++q;
        if (U32(b, q) != 2) { d.why = "channel is not FLOAT"; return d; }
        q += 16;  // pixelType, pLinear + 3 reserved, xSampling, ySampling
        chNames.push_back(c);
      }
    } else if (name == "compression") comp = b[p];
    else if (name == "dataWindow") { xMin = static_cast<int>(U32(b, p)); yMin = static_cast<int>(U32(b, p + 4)); xMax = static_cast<int>(U32(b, p + 8)); yMax = static_cast<int>(U32(b, p + 12)); }
    else if (name == "lineOrder") lineOrder = b[p];
    p = end;
  }
  ++p;  // the null that ends the header
  if (comp != 0 || lineOrder != 0 || chNames.size() != 3) { d.why = "unexpected compression, line order or channel count"; return d; }
  if (chNames[0] != "B" || chNames[1] != "G" || chNames[2] != "R") { d.why = "channels are not B, G, R in alphabetical order"; return d; }
  d.w = xMax - xMin + 1;
  d.h = yMax - yMin + 1;
  d.rgb.assign(static_cast<size_t>(d.w) * d.h * 3, 0.0f);
  const size_t offsets = p;
  for (int y = 0; y < d.h; ++y) {
    size_t o = static_cast<size_t>(U64(b, offsets + static_cast<size_t>(y) * 8));
    if (static_cast<int>(U32(b, o)) != y + yMin) { d.why = "scanline y mismatch"; return d; }
    if (U32(b, o + 4) != static_cast<uint32_t>(d.w) * 4 * 3) { d.why = "scanline size mismatch"; return d; }
    o += 8;
    for (int c = 0; c < 3; ++c)          // planar, in channel list order B, G, R
      for (int x = 0; x < d.w; ++x) {
        const int rgbIndex = 2 - c;      // B -> 2, G -> 1, R -> 0
        d.rgb[(static_cast<size_t>(y) * d.w + x) * 3 + rgbIndex] = F32(b, o + (static_cast<size_t>(c) * d.w + x) * 4);
      }
  }
  return d;
}

// Radiance .hdr decoder (flat pixels), written from the picture format description.
Decoded DecodeHdr(const std::vector<unsigned char>& b) {
  Decoded d;
  const std::string head(b.begin(), b.begin() + std::min<size_t>(b.size(), 200));
  if (head.compare(0, 10, "#?RADIANCE") != 0) { d.why = "bad magic"; return d; }
  const size_t blank = head.find("\n\n");
  if (blank == std::string::npos) { d.why = "no blank line"; return d; }
  const size_t res = blank + 2, eol = head.find('\n', res);
  int h = 0, w = 0;
  if (std::sscanf(head.substr(res, eol - res).c_str(), "-Y %d +X %d", &h, &w) != 2) { d.why = "bad resolution line"; return d; }
  size_t p = eol + 1;
  if (b.size() != p + static_cast<size_t>(w) * h * 4) { d.why = "pixel data size mismatch"; return d; }
  d.w = w;
  d.h = h;
  d.rgb.assign(static_cast<size_t>(w) * h * 3, 0.0f);
  for (size_t i = 0; i < static_cast<size_t>(w) * h; ++i, p += 4) {
    if (b[p + 3] == 0) continue;
    const double f = std::ldexp(1.0, static_cast<int>(b[p + 3]) - 136);
    for (int c = 0; c < 3; ++c) d.rgb[i * 3 + c] = static_cast<float>(b[p + c] * f);
  }
  return d;
}

// 4 x 3 radiance image: black, middle grey 0.18, white, an asymmetric colour above 1, very bright, a mixed pixel, a dark one, and the three primaries at 7.5
std::vector<float> TestImage() {
  return {0, 0, 0,        0.18f, 0.18f, 0.18f,  1, 1, 1,      4.5f, 2.25f, 0.5f,
          1000, 500, 250, 1e5f, 3.0f, 0.002f,   1e-4f, 3e-4f, 2e-4f, 0.001f, 0.002f, 0.004f,
          7.5f, 0, 0,     0, 7.5f, 0,           0, 0, 7.5f,    1e7f, 1e7f, 1e7f};
}
std::string TempName(const char* ext) {
  static int n = 0;
  const fs::path p = fs::temp_directory_path() / ("sq8_outscape_img_" + std::to_string(++n) + ext);
  std::error_code ec;
  fs::remove(p, ec);  // a leftover of an earlier run must not look like output of this one
  return p.string();
}
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
}  // namespace

// D8-ENSCAPE-EXPOSURE-0023. Statement: an image can be saved as a floating-point high dynamic range file (OpenEXR 32-bit float, Radiance RGBE) holding unclamped linear radiance with no tone mapping:
// the file decodes (with the decoders above) to the radiance that was saved, values above 1 are kept, 0.18 stays 0.18, rows are top-down and the channels are R, G, B.
// Hand values for the 4 x 3 test image: EXR stores IEEE floats, so every one of the 36 values must come back BIT-EXACT (0.18f, 1000, 1e5, 1e-4, 1e7 included). Radiance RGBE keeps a shared exponent with an
// 8-bit mantissa, so every channel is within 1/128 of the largest channel of its pixel (spec decoder: m x 2^(e-136)): worked out for the exact cases 1.0 (code 128, exponent 129) and the pixel (4.5, 2.25, 0.5)
// (frexp: 0.5625 x 2^3, scale 32, codes 144, 72, 16: exact) and (7.5, 0, 0) (code 240 at exponent 131: exact). The brightest pixel 1e7 survives (unclamped; a clamp at 1 or a Reinhard curve would give 1 or 0.99999990).
// Orientation: the primaries sit in row 2 (last) as red, green, blue at x = 0, 1, 2; a flipped or BGR writer moves them. Refused (false, no file): width 0, height 0 and a buffer shorter than w x h x 3.
// Negative controls: the same image tone mapped with x / (1 + x) decodes 4.5 as 0.818 (not 4.5), and an sRGB-encoded copy decodes 0.18 as 0.4614.
D8_EXTRA_TEST(Sq8OutscapeHdrFilesHoldUnclampedLinearRadiance) {
  const std::vector<float> img = TestImage();
  const std::string exr = TempName(".exr"), hdr = TempName(".hdr");
  std::string err;
  d8test::Check(dino8::app::SaveImageExr(exr, 4, 3, img, err) && dino8::app::SaveImageHdr(hdr, 4, 3, img, err), "hdr output: both writers accept the 4 x 3 image");
  std::vector<unsigned char> eb, hb;
  d8test::Check(ReadAll(exr, &eb) && ReadAll(hdr, &hb), "hdr output: both files exist");
  const Decoded e = DecodeExr(eb), h = DecodeHdr(hb);
  d8test::Check(e.why.empty() && e.w == 4 && e.h == 3, "hdr output: the EXR file has the layout of the specification (magic, version, B/G/R FLOAT channels, no compression, increasing lines) and size 4 x 3");
  d8test::Check(h.why.empty() && h.w == 4 && h.h == 3, "hdr output: the Radiance file has a valid header, resolution line -Y 3 +X 4 and four bytes per pixel");
  bool exact = e.rgb.size() == img.size();
  for (size_t i = 0; exact && i < img.size(); ++i)
    if (std::memcmp(&e.rgb[i], &img[i], 4) != 0) exact = false;
  d8test::Check(exact, "hdr output: every one of the 36 EXR values is bit-exact, including 1000, 1e5, 1e-4 and 1e7");
  bool within = h.rgb.size() == img.size();
  for (size_t px = 0; within && px < 12; ++px) {
    const float m = std::fmax(img[px * 3], std::fmax(img[px * 3 + 1], img[px * 3 + 2]));
    for (int c = 0; c < 3; ++c)
      if (std::fabs(h.rgb[px * 3 + c] - img[px * 3 + c]) > m / 128.0f) within = false;
  }
  d8test::Check(within, "hdr output: every RGBE channel is within 1/128 of the largest channel of its pixel");
  d8test::Check(h.rgb.size() == img.size() && h.rgb[2 * 3] == 1.0f && h.rgb[3 * 3] == 4.5f && h.rgb[3 * 3 + 1] == 2.25f && h.rgb[3 * 3 + 2] == 0.5f && h.rgb[8 * 3] == 7.5f, "hdr output: 1, (4.5, 2.25, 0.5) and 7.5 are exactly representable in RGBE and come back exactly");
  d8test::Check(h.rgb.size() == img.size() && h.rgb[11 * 3] > 0.99e7f && e.rgb[11 * 3] == 1e7f && Near(h.rgb[1 * 3], 0.18, 0.18 / 128.0), "hdr output: values far above 1 are not clamped and 0.18 is stored as 0.18, not tone mapped");
  d8test::Check(e.rgb.size() == img.size() && e.rgb[9 * 3] == 0.0f && e.rgb[(8 + 1) * 3 + 1] == 7.5f && e.rgb[(8 + 2) * 3 + 2] == 7.5f && e.rgb[8 * 3] == 7.5f && e.rgb[8 * 3 + 1] == 0.0f && e.rgb[8 * 3 + 2] == 0.0f &&
                    h.rgb[8 * 3] == 7.5f && h.rgb[9 * 3 + 1] == 7.5f && h.rgb[10 * 3 + 2] == 7.5f && h.rgb[0] == 0.0f && h.rgb[9 * 3] == 0.0f, "hdr output: rows are top-down and channels are R, G, B (the primaries in the last row come back as red, green, blue)");
  // refusals
  const std::string none = TempName(".exr"), none2 = TempName(".hdr"), none3 = TempName(".exr"), none4 = TempName(".hdr"), none5 = TempName(".exr"), none6 = TempName(".hdr"), none7 = TempName(".hdr");
  d8test::Check(!dino8::app::SaveImageExr(none, 0, 3, img, err) && !dino8::app::SaveImageHdr(none2, 0, 3, img, err) && !dino8::app::SaveImageExr(none3, 4, 0, img, err) && !dino8::app::SaveImageHdr(none4, 4, 0, img, err) &&
                    !dino8::app::SaveImageExr(none5, 4, 3, std::vector<float>(10, 1.0f), err) && !dino8::app::SaveImageHdr(none6, 4, 3, std::vector<float>(10, 1.0f), err) && !dino8::app::SaveImageHdr(none7, -4, 3, img, err) &&
                    !fs::exists(none) && !fs::exists(none2) && !fs::exists(none3) && !fs::exists(none4) && !fs::exists(none5) && !fs::exists(none6) && !fs::exists(none7), "hdr output: zero width, zero height, a negative width and a short buffer are refused by both writers and leave no file");
  // negative controls
  std::vector<float> toneMapped = img, srgb = img;
  for (float& v : toneMapped) v = v / (1.0f + v);
  for (float& v : srgb) v = v <= 0.0031308f ? 12.92f * v : 1.055f * std::pow(v, 1.0f / 2.4f) - 0.055f;
  const std::string tm = TempName(".exr");
  std::vector<unsigned char> tb;
  d8test::Check(dino8::app::SaveImageExr(tm, 4, 3, toneMapped, err) && ReadAll(tm, &tb) && Near(DecodeExr(tb).rgb[3 * 3], 4.5f / 5.5f, 1e-6) && !Near(DecodeExr(tb).rgb[3 * 3], 4.5, 0.1) && !Near(srgb[1 * 3], 0.18, 0.1),
                "hdr output negative control: a tone mapped or sRGB-encoded input is visibly different from the linear radiance (0.818 instead of 4.5, 0.4614 instead of 0.18)");
  fs::remove(exr); fs::remove(hdr); fs::remove(tm);
}
#endif
