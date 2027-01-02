// SQ20 repair squad r2: extra assertions for D8-BLENDER-IMAGE-0033 and D8-ENSCAPE-EXPOSURE-0023 (image writers of the app, ImageIO.cpp). The files are parsed here, byte
// for byte, by a reader written from the public format descriptions:
//  * OpenEXR file layout (single-part scanline file, no compression): magic 76 2f 31 01, version int32 = 2, then header attributes (name NUL, type NUL, size int32, value)
//    ended by one NUL byte; the required attributes channels (chlist: per channel name NUL, pixelType int32 (FLOAT = 2), pLinear byte, 3 reserved bytes, xSampling int32,
//    ySampling int32, the list ended by a NUL), compression (byte 0 = none), dataWindow and displayWindow (box2i = xmin ymin xmax ymax, int32), lineOrder (byte 0 = increasing y),
//    pixelAspectRatio (float 1), screenWindowCenter (v2f 0 0), screenWindowWidth (float 1); then the scanline offset table (h x int64, little endian), then per scanline the
//    y coordinate (int32), the byte count (int32) and the channel rows one after the other in the channel-list order, all little endian. The file ends with the last scanline.
//  * Radiance picture file: text header "#?RADIANCE", the line "FORMAT=32-bit_rle_rgbe", an empty line, the resolution line "-Y h +X w", then four bytes per pixel: a pixel with
//    largest channel m > 1e-32 and frexp(m) = f 2^e stores floor(c f 256 / m) in each channel byte and e + 128 as the exponent byte; m <= 1e-32 (and every negative channel
//    treated as 0) is stored as four zero bytes (Ward's setcolr).
#include <algorithm>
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

bool ReadFileR2(const std::string& path, std::vector<unsigned char>* out) {
  FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) return false;
  out->clear();
  unsigned char buf[4096];
  size_t n;
  while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out->insert(out->end(), buf, buf + n);
  std::fclose(f);
  return true;
}
std::string TempR2(const char* ext) {
  static int n = 0;
  const fs::path p = fs::temp_directory_path() / ("sq20_r2_img_" + std::to_string(++n) + ext);
  std::error_code ec;
  fs::remove(p, ec);
  return p.string();
}
struct Cur {
  const std::vector<unsigned char>& b;
  size_t p = 0;
  bool bad = false;
  explicit Cur(const std::vector<unsigned char>& v) : b(v) {}
  unsigned char U8() { if (p >= b.size()) { bad = true; return 0; } return b[p++]; }
  uint32_t U32() { uint32_t v = 0; for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(U8()) << (8 * i); return v; }
  uint64_t U64() { uint64_t v = 0; for (int i = 0; i < 8; ++i) v |= static_cast<uint64_t>(U8()) << (8 * i); return v; }
  float F32() { const uint32_t u = U32(); float f; std::memcpy(&f, &u, 4); return f; }
  std::string Str() { std::string s; while (p < b.size() && b[p]) s += static_cast<char>(b[p++]); if (p >= b.size()) bad = true; else ++p; return s; }
};

// Returns an empty string when the whole file follows the layout and holds the expected samples (rgb top-down, negatives as 0), else the first defect.
std::string CheckExr(const std::vector<unsigned char>& b, int w, int h, const std::vector<float>& rgb) {
  Cur c(b);
  if (c.U8() != 0x76 || c.U8() != 0x2f || c.U8() != 0x31 || c.U8() != 0x01) return "magic";
  if (c.U32() != 2) return "version";
  const char* want[8] = {"channels", "compression", "dataWindow", "displayWindow", "lineOrder", "pixelAspectRatio", "screenWindowCenter", "screenWindowWidth"};
  const char* types[8] = {"chlist", "compression", "box2i", "box2i", "lineOrder", "float", "v2f", "float"};
  const uint32_t sizes[8] = {3 * (2 + 16) + 1, 1, 16, 16, 1, 4, 8, 4};
  for (int a = 0; a < 8; ++a) {
    if (c.Str() != want[a]) return std::string("attribute name ") + want[a];
    if (c.Str() != types[a]) return std::string("attribute type ") + want[a];
    if (c.U32() != sizes[a]) return std::string("attribute size ") + want[a];
    const size_t start = c.p;
    if (a == 0) {
      const char* names[3] = {"B", "G", "R"};
      for (const char* n : names) {
        if (c.Str() != n) return "channel name";
        if (c.U32() != 2) return "pixel type";
        if (c.U8() != 0) return "pLinear";
        if (c.U8() != 0 || c.U8() != 0 || c.U8() != 0) return "reserved";
        if (c.U32() != 1 || c.U32() != 1) return "sampling";
      }
      if (c.U8() != 0) return "chlist end";
    } else if (a == 1) {
      if (c.U8() != 0) return "compression value";
    } else if (a == 2 || a == 3) {
      if (c.U32() != 0 || c.U32() != 0 || c.U32() != static_cast<uint32_t>(w - 1) || c.U32() != static_cast<uint32_t>(h - 1)) return std::string("window ") + want[a];
    } else if (a == 4) {
      if (c.U8() != 0) return "line order";
    } else if (a == 5 || a == 7) {
      if (c.F32() != 1.0f) return std::string("float ") + want[a];
    } else if (a == 6) {
      if (c.F32() != 0.0f || c.F32() != 0.0f) return "screen window centre";
    }
    if (c.p - start != sizes[a]) return std::string("attribute length ") + want[a];
  }
  if (c.U8() != 0) return "header end";
  const size_t table = c.p;
  const size_t chunk = 8 + static_cast<size_t>(w) * 12;
  for (int y = 0; y < h; ++y)
    if (c.U64() != table + static_cast<size_t>(h) * 8 + static_cast<size_t>(y) * chunk) return "offset table entry " + std::to_string(y);
  for (int y = 0; y < h; ++y) {
    if (c.U32() != static_cast<uint32_t>(y)) return "scanline y";
    if (c.U32() != static_cast<uint32_t>(w) * 12) return "scanline size";
    for (int ch = 0; ch < 3; ++ch)  // B, G, R
      for (int x = 0; x < w; ++x) {
        const float want_v = std::max(0.0f, rgb[(static_cast<size_t>(y) * w + x) * 3 + (2 - ch)]);
        const float got = c.F32();
        if (std::memcmp(&got, &want_v, 4) != 0) return "sample y " + std::to_string(y) + " x " + std::to_string(x) + " ch " + std::to_string(ch);
      }
  }
  if (c.bad) return "truncated";
  if (c.p != b.size()) return "trailing bytes";
  return "";
}

std::vector<float> Pattern(int w, int h) {
  std::vector<float> v(static_cast<size_t>(w) * h * 3);
  for (size_t i = 0; i < v.size(); ++i) v[i] = (i % 7 == 3 ? -0.5f : 0.0f) + 0.25f * static_cast<float>((i * 37) % 41) + 1e-3f * static_cast<float>(i);
  return v;
}

void RgbeOf(float r, float g, float b, unsigned char out[4]) {
  const float m = std::max(r, std::max(g, b));
  if (!(m > 1e-32f)) { out[0] = out[1] = out[2] = out[3] = 0; return; }
  int e = 0;
  const double f = std::frexp(static_cast<double>(m), &e);
  const float c[3] = {r, g, b};
  for (int i = 0; i < 3; ++i) out[i] = static_cast<unsigned char>(std::floor(static_cast<double>(c[i]) * f * 256.0 / static_cast<double>(m)));
  out[3] = static_cast<unsigned char>(e + 128);
}
}  // namespace

D8_EXTRA_TEST(Sq20R2ExrFileFollowsTheLayoutByteForByte) {
  const int sizes[][2] = {{3, 2}, {1, 1}, {1, 3}, {300, 2}, {2, 300}, {5, 4}};
  for (const auto& s : sizes) {
    const int w = s[0], h = s[1];
    const std::vector<float> rgb = Pattern(w, h);
    const std::string path = TempR2(".exr");
    std::string err;
    std::vector<unsigned char> bytes;
    const bool wrote = dino8::app::SaveImageExr(path, w, h, rgb, err) && ReadFileR2(path, &bytes);
    const std::string why = wrote ? CheckExr(bytes, w, h, rgb) : std::string("not written: ") + err;
    d8test::Check(wrote && why.empty(), (std::string("EXR ") + std::to_string(w) + " x " + std::to_string(h) + " follows the file layout byte for byte (" + why + ")").c_str());
    std::error_code ec;
    fs::remove(path, ec);
  }
}

D8_EXTRA_TEST(Sq20R2HdrFileHasTheRadianceHeaderAndTheRgbeBytes) {
  // pixels: black, below the cut-off, exactly at the cut-off, just above it, a mixed colour, a negative channel, a bright pixel
  const std::vector<float> rgb = {0, 0, 0,  1e-33f, 5e-34f, 0,  1e-32f, 1e-32f, 1e-32f,  2e-32f, 1e-32f, 0,  0.75f, 0.1f, 0.3f,  -2.0f, 0.5f, 0.25f,  1000.f, 3.f, 0.f,  1.0f, 1.0f, 1.0f};
  const int w = 4, h = 2;
  const std::string path = TempR2(".hdr");
  std::string err;
  std::vector<unsigned char> b;
  d8test::Check(dino8::app::SaveImageHdr(path, w, h, rgb, err) && ReadFileR2(path, &b), "HDR: the 4 x 2 image is written");
  const std::string head = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 2 +X 4\n";
  d8test::Check(b.size() == head.size() + 32 && std::string(b.begin(), b.begin() + static_cast<std::ptrdiff_t>(std::min(b.size(), head.size()))) == head, "HDR: the file is the exact header text plus four bytes for each of the eight pixels");
  bool bytesOk = b.size() == head.size() + 32;
  for (int i = 0; bytesOk && i < 8; ++i) {
    unsigned char want[4];
    RgbeOf(std::max(0.0f, rgb[i * 3]), std::max(0.0f, rgb[i * 3 + 1]), std::max(0.0f, rgb[i * 3 + 2]), want);
    for (int k = 0; k < 4; ++k)
      if (b[head.size() + static_cast<size_t>(i) * 4 + k] != want[k]) bytesOk = false;
  }
  d8test::Check(bytesOk, "HDR: every pixel holds the RGBE bytes of the format (floor(c f 256 / m), e + 128)");
  // the cut-off pixels are four zero bytes: black, 1e-33, and exactly 1e-32 (m <= 1e-32 is black); 2e-32 is above it and is not
  auto at = [&](int px, int k) { return b[head.size() + static_cast<size_t>(px) * 4 + k]; };
  d8test::Check(at(0, 0) + at(0, 1) + at(0, 2) + at(0, 3) == 0 && at(1, 0) + at(1, 1) + at(1, 2) + at(1, 3) == 0 && at(2, 0) + at(2, 1) + at(2, 2) + at(2, 3) == 0, "HDR: black, 1e-33 and exactly 1e-32 are stored as four zero bytes");
  d8test::Check(at(3, 3) != 0 && at(3, 0) >= 128, "HDR: a pixel just above the cut-off has a non-zero exponent byte and the largest channel mantissa in 128..255");
  std::error_code ec;
  fs::remove(path, ec);
}

// Windows BMP (BITMAPFILEHEADER 14 bytes: "BM", bfSize uint32 = whole file, 4 reserved, bfOffBits = 54; BITMAPINFOHEADER 40 bytes: biSize 40, width, height, planes 1, bitCount 24,
// compression 0, biSizeImage = padded rows, the rest 0). A file over 16 MiB needs all four bytes of every 32-bit field: 2500 x 2300 x 3 bytes = 17.25 MB (rows of 7500 bytes, already
// a multiple of four). A buffer shorter than width x height x 3 is refused with a message and nothing in the output.
D8_EXTRA_TEST(Sq20R2BmpHeaderCarriesFullWidthFieldsForAFileOverSixteenMebibytesAndShortBuffersAreRefused) {
  const int w = 2500, h = 2300;
  std::vector<unsigned char> rgb(static_cast<size_t>(w) * h * 3);
  for (size_t i = 0; i < rgb.size(); ++i) rgb[i] = static_cast<unsigned char>((i * 7) & 0xff);
  std::vector<unsigned char> bmp;
  std::string err;
  const bool ok = dino8::app::EncodeBmp(w, h, rgb, bmp, err);
  const uint64_t data = static_cast<uint64_t>(w) * 3 * h, total = 54 + data;
  auto u32 = [&](size_t o) { return static_cast<uint64_t>(bmp[o]) | (static_cast<uint64_t>(bmp[o + 1]) << 8) | (static_cast<uint64_t>(bmp[o + 2]) << 16) | (static_cast<uint64_t>(bmp[o + 3]) << 24); };
  d8test::Check(ok && bmp.size() == total && total > (1u << 24), "BMP: a 2500 x 2300 image encodes to 17250054 bytes");
  d8test::Check(ok && bmp.size() == total && bmp[0] == 'B' && bmp[1] == 'M' && u32(2) == total && u32(6) == 0 && u32(10) == 54 && u32(14) == 40 && u32(18) == static_cast<uint64_t>(w) && u32(22) == static_cast<uint64_t>(h) &&
                    bmp[26] == 1 && bmp[27] == 0 && bmp[28] == 24 && bmp[29] == 0 && u32(30) == 0 && u32(34) == data && u32(38) == 0 && u32(42) == 0 && u32(46) == 0 && u32(50) == 0,
                "BMP: file size, data offset, header size, width, height, planes, bit count, compression and image size are exact in all four bytes");
  // BMP rows are stored bottom-up: the first stored row (offset 54) is the bottom image row, the last stored row is image row 0 whose first pixel is stored as B, G, R
  const size_t lastRow = 54 + static_cast<size_t>(h - 1) * w * 3, firstRow = 54;
  const size_t bottomPx = static_cast<size_t>(h - 1) * w * 3;
  d8test::Check(ok && bmp.size() == total && bmp[lastRow] == rgb[2] && bmp[lastRow + 1] == rgb[1] && bmp[lastRow + 2] == rgb[0] && bmp[firstRow] == rgb[bottomPx + 2] && bmp[firstRow + 1] == rgb[bottomPx + 1] && bmp[firstRow + 2] == rgb[bottomPx], "BMP: rows are bottom-up and pixels are stored B, G, R");
  std::vector<unsigned char> shortBuf(static_cast<size_t>(20) * 10 * 3 - 1, 7), out2;
  std::string err2;
  d8test::Check(!dino8::app::EncodeBmp(20, 10, shortBuf, out2, err2) && !err2.empty(), "BMP: a buffer one byte short of w x h x 3 is refused with a message");
  std::vector<unsigned char> twoThirds(static_cast<size_t>(20) * 10 * 2, 7), out3;
  std::string err3;
  d8test::Check(!dino8::app::EncodeBmp(20, 10, twoThirds, out3, err3) && !err3.empty(), "BMP: a buffer of two thirds of the needed size is refused with a message");
}

// Every writer refuses a buffer shorter than width x height x 3 values (even one only a third short), a zero or negative width or height, with a message and without creating a file.
D8_EXTRA_TEST(Sq20R2WritersRefuseShortBuffersAndEmptySizesWithAMessageAndNoFile) {
  namespace app = dino8::app;
  const int w = 7, h = 5;
  const size_t need = static_cast<size_t>(w) * h * 3;
  struct Bad { int w, h; size_t n; const char* what; };
  const Bad bads[] = {{w, h, need - 1, "one value short"}, {w, h, need * 2 / 3, "two thirds"}, {w, h, 0, "empty"}, {0, h, need, "zero width"}, {w, 0, need, "zero height"}, {-w, h, need, "negative width"}, {w, -h, need, "negative height"}};
  for (const char* ext : {".bmp", ".ppm", ".hdr", ".exr"}) {
    for (const Bad& b : bads) {
      const std::string path = TempR2(ext);
      std::string err;
      bool refused;
      if (std::string(ext) == ".hdr") refused = !app::SaveImageHdr(path, b.w, b.h, std::vector<float>(b.n, 0.5f), err);
      else if (std::string(ext) == ".exr") refused = !app::SaveImageExr(path, b.w, b.h, std::vector<float>(b.n, 0.5f), err);
      else refused = !app::SaveImageRGB(path, b.w, b.h, std::vector<unsigned char>(b.n, 9), err);
      d8test::Check(refused && !err.empty() && !fs::exists(path), (std::string(ext) + " writer refuses " + b.what + " with a message and creates no file").c_str());
      std::error_code ec;
      fs::remove(path, ec);
    }
  }
}
#endif
