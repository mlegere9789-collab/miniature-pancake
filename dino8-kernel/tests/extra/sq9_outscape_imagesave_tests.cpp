// SQ9 outscape: test of the image writers of the app (dino8-app/src/render/ImageIO.cpp, compiled into this binary when the app sources are present) for the
// Register row D8-BLENDER-IMAGE-0033 (Save As Image: reading the file back reproduces the content, and a failed save leaves the previous file intact).
// The files are checked by DECODERS WRITTEN IN THIS TEST from the file format descriptions: Windows BMP (BITMAPFILEHEADER + 40-byte BITMAPINFOHEADER, 24-bit,
// bottom-up rows of BGR padded to a multiple of four bytes), Netpbm P6, and Radiance RGBE (a pixel (r,g,b) with m = max channel is stored as
// frexp(m) = f * 2^e -> bytes floor(c / m * f * 256) and e + 128). The loaders in ImageIO.cpp are not used. Failures are provoked for real: invalid input, a
// directory blocking the temporary file, a directory in place of the file, a missing folder and a write error part-way (RLIMIT_FSIZE on Linux).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "test_registry.h"

#ifdef DINO8_TEST_HAS_IMAGEIO
#include "render/ImageIO.h"
#if defined(__linux__)
#include <csignal>
#include <sys/resource.h>
#endif

namespace {

namespace fs = std::filesystem;
namespace app = dino8::app;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }

bool ReadAll(const fs::path& p, std::vector<unsigned char>* out) {
  FILE* f = std::fopen(p.string().c_str(), "rb");
  if (!f) return false;
  out->clear();
  unsigned char buf[4096];
  size_t n;
  while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out->insert(out->end(), buf, buf + n);
  std::fclose(f);
  return true;
}
uint32_t U32(const std::vector<unsigned char>& b, size_t o) { return b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (static_cast<uint32_t>(b[o + 3]) << 24); }
uint16_t U16(const std::vector<unsigned char>& b, size_t o) { return static_cast<uint16_t>(b[o] | (b[o + 1] << 8)); }

// BMP: returns top-down RGB in *rgb; false when the file is not the 24-bit uncompressed bottom-up kind.
bool DecodeBmp(const std::vector<unsigned char>& b, int* w, int* h, std::vector<unsigned char>* rgb) {
  if (b.size() < 54 || b[0] != 'B' || b[1] != 'M') return false;
  const uint32_t offset = U32(b, 10), dib = U32(b, 14);
  const int32_t width = static_cast<int32_t>(U32(b, 18)), height = static_cast<int32_t>(U32(b, 22));
  if (dib != 40 || U16(b, 26) != 1 || U16(b, 28) != 24 || U32(b, 30) != 0 || width <= 0 || height <= 0) return false;
  const size_t stride = (static_cast<size_t>(width) * 3 + 3) / 4 * 4;
  if (U32(b, 2) != b.size() || b.size() != offset + stride * height) return false;
  *w = width;
  *h = height;
  rgb->assign(static_cast<size_t>(width) * height * 3, 0);
  for (int y = 0; y < height; ++y) {
    const size_t row = offset + stride * (height - 1 - y);  // the first stored row is the bottom row
    for (int x = 0; x < width; ++x) {
      (*rgb)[(static_cast<size_t>(y) * width + x) * 3 + 0] = b[row + x * 3 + 2];
      (*rgb)[(static_cast<size_t>(y) * width + x) * 3 + 1] = b[row + x * 3 + 1];
      (*rgb)[(static_cast<size_t>(y) * width + x) * 3 + 2] = b[row + x * 3 + 0];
    }
  }
  return true;
}

bool DecodePpm(const std::vector<unsigned char>& d, int* w, int* h, std::vector<unsigned char>* rgb) {
  size_t p = 0;
  auto token = [&]() {
    while (p < d.size() && (d[p] == ' ' || d[p] == '\n' || d[p] == '\t' || d[p] == '\r')) ++p;
    std::string t;
    while (p < d.size() && !(d[p] == ' ' || d[p] == '\n' || d[p] == '\t' || d[p] == '\r')) t += static_cast<char>(d[p++]);
    return t;
  };
  if (token() != "P6") return false;
  const int width = std::atoi(token().c_str()), height = std::atoi(token().c_str()), maxv = std::atoi(token().c_str());
  ++p;
  if (width <= 0 || height <= 0 || maxv != 255 || d.size() != p + static_cast<size_t>(width) * height * 3) return false;
  *w = width;
  *h = height;
  rgb->assign(d.begin() + static_cast<std::ptrdiff_t>(p), d.end());
  return true;
}

std::vector<unsigned char> Pattern(int w, int h, unsigned seed) {
  std::vector<unsigned char> v(static_cast<size_t>(w) * h * 3);
  uint32_t s = seed * 2654435761u + 12345u;
  for (auto& c : v) {
    s = s * 1664525u + 1013904223u;
    c = static_cast<unsigned char>(s >> 24);
  }
  return v;
}

bool Leftover(const fs::path& target) { return fs::exists(target.string() + ".d8tmp"); }

}  // namespace
#endif

D8_EXTRA_TEST(Sq9OutscapeSaveAsImageReadsBackAndFailureKeepsThePreviousFile) {
#ifdef DINO8_TEST_HAS_IMAGEIO
  const fs::path dir = fs::temp_directory_path() / "dino8_sq9_imagesave";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  std::string err;

  // ---- BMP and PPM read back pixel for pixel (odd widths exercise the row padding; the BMP stride of 3 pixels is 9 -> 12 bytes).
  {
    // 3 x 2 by hand: row 0 (top) = (1,2,3) (4,5,6) (7,8,9); row 1 = (10,11,12) (13,14,15) (16,17,18).
    const std::vector<unsigned char> hand = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18};
    Chk(app::SaveImageRGB((dir / "hand.bmp").string(), 3, 2, hand, err), "a 3x2 BMP is written");
    std::vector<unsigned char> raw;
    ReadAll(dir / "hand.bmp", &raw);
    // File = 14 + 40 + 2 rows of 12 bytes = 78. The bottom row (second) is stored first, as B,G,R: 12,11,10 15,14,13 18,17,16 + 3 pad bytes.
    Chk(raw.size() == 78 && raw[54] == 12 && raw[55] == 11 && raw[56] == 10 && raw[57] == 15 && raw[62] == 16 && raw[66] == 3 && raw[67] == 2 && raw[68] == 1 && raw[74] == 7,
        "the BMP bytes: bottom row first, BGR order, rows padded to 12 bytes");
    int w = 0, h = 0;
    std::vector<unsigned char> back;
    Chk(DecodeBmp(raw, &w, &h, &back) && w == 3 && h == 2 && back == hand, "the BMP decodes to exactly the pixels that were saved");
    // EncodeBmp (the clipboard encoder) produces the same bytes as the file and refuses invalid input.
    {
      std::vector<unsigned char> enc;
      std::string e2;
      Chk(app::EncodeBmp(3, 2, hand, enc, e2) && enc == raw, "EncodeBmp gives exactly the bytes of the saved BMP file");
      std::vector<unsigned char> none;
      Chk(!app::EncodeBmp(0, 2, hand, none, e2) && !app::EncodeBmp(3, 0, hand, none, e2) && !app::EncodeBmp(3, 2, std::vector<unsigned char>(5, 0), none, e2) && !app::EncodeBmp(-3, 2, hand, none, e2),
          "EncodeBmp refuses a zero or negative size and a short buffer");
      Chk(!app::EncodeBmp(0, 2, std::vector<unsigned char>(100, 0), none, e2) && !app::EncodeBmp(3, 0, std::vector<unsigned char>(100, 0), none, e2), "each of width 0 and height 0 is refused on its own, whatever the buffer size");
    }
    Chk(app::SaveImageRGB((dir / "hand.ppm").string(), 3, 2, hand, err), "the same image as PPM");
    ReadAll(dir / "hand.ppm", &raw);
    const std::string head(raw.begin(), raw.begin() + 11);
    Chk(head == "P6\n3 2\n255\n" && raw.size() == 11 + 18 && DecodePpm(raw, &w, &h, &back) && back == hand, "the PPM is 'P6 3 2 255' and the 18 raster bytes in top-down order");
    // Upper-case extension and an unknown one.
    app::SaveImageRGB((dir / "upper.PPM").string(), 3, 2, hand, err);
    ReadAll(dir / "upper.PPM", &raw);
    Chk(DecodePpm(raw, &w, &h, &back) && back == hand, "an upper-case .PPM extension also writes a PPM");
    app::SaveImageRGB((dir / "other.dat").string(), 3, 2, hand, err);
    ReadAll(dir / "other.dat", &raw);
    Chk(DecodeBmp(raw, &w, &h, &back) && back == hand, "any other extension writes a BMP");
    bool all = true;
    for (int sz = 1; sz <= 9; ++sz)
      for (int hh : {1, 2, 5}) {
        const std::vector<unsigned char> img = Pattern(sz, hh, static_cast<unsigned>(sz * 10 + hh));
        app::SaveImageRGB((dir / "p.bmp").string(), sz, hh, img, err);
        ReadAll(dir / "p.bmp", &raw);
        if (!(DecodeBmp(raw, &w, &h, &back) && w == sz && h == hh && back == img)) all = false;
        app::SaveImageRGB((dir / "p.ppm").string(), sz, hh, img, err);
        ReadAll(dir / "p.ppm", &raw);
        if (!(DecodePpm(raw, &w, &h, &back) && w == sz && h == hh && back == img)) all = false;
      }
    Chk(all, "widths 1 to 9 and heights 1, 2, 5 read back exactly in BMP and PPM (27 images each)");
    const std::vector<unsigned char> big = Pattern(37, 23, 7);
    app::SaveImageRGB((dir / "big.bmp").string(), 37, 23, big, err);
    ReadAll(dir / "big.bmp", &raw);
    Chk(DecodeBmp(raw, &w, &h, &back) && back == big, "a 37x23 image reads back exactly");
    // An image smaller than the file it replaces leaves no trailing bytes of the old file.
    app::SaveImageRGB((dir / "big.bmp").string(), 3, 2, hand, err);
    ReadAll(dir / "big.bmp", &raw);
    Chk(raw.size() == 78 && DecodeBmp(raw, &w, &h, &back) && back == hand, "saving over a larger file replaces it completely (78 bytes)");
    Chk(!Leftover(dir / "big.bmp") && !Leftover(dir / "p.ppm"), "a successful save leaves no temporary file");
  }

  // ---- Radiance HDR: header text and the hand-derived RGBE bytes. (1,1,1): frexp(1) = 0.5 * 2^1 -> 128,128,128 and exponent 129. (0.5,0.25,0.125):
  // frexp(0.5) = 0.5 * 2^0 -> 128, 64, 32 and exponent 128. Black is four zero bytes. (1,0,0.5): frexp(1) = 0.5 * 2^1 -> 128, 0, 64 and exponent 129.
  {
    const std::vector<float> px = {1.0f, 1.0f, 1.0f, 0.5f, 0.25f, 0.125f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.5f};
    Chk(app::SaveImageHdr((dir / "a.hdr").string(), 4, 1, px, err), "an HDR is written");
    std::vector<unsigned char> raw;
    ReadAll(dir / "a.hdr", &raw);
    const std::string head = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 4\n";
    bool okHead = raw.size() == head.size() + 16 && std::string(raw.begin(), raw.begin() + static_cast<std::ptrdiff_t>(head.size())) == head;
    const size_t o = head.size();
    Chk(okHead && raw[o] == 128 && raw[o + 1] == 128 && raw[o + 2] == 128 && raw[o + 3] == 129 && raw[o + 4] == 128 && raw[o + 5] == 64 && raw[o + 6] == 32 && raw[o + 7] == 128 &&
            raw[o + 8] == 0 && raw[o + 9] == 0 && raw[o + 10] == 0 && raw[o + 11] == 0 && raw[o + 12] == 128 && raw[o + 13] == 0 && raw[o + 14] == 64 && raw[o + 15] == 129,
        "HDR: the header lines and the RGBE bytes (128,128,128,129) (128,64,32,128) (0,0,0,0) (128,0,64,129)");
    // Two rows: the second row starts after the first (4 x 2 image, rows of 16 bytes).
    app::SaveImageHdr((dir / "b.hdr").string(), 2, 2, {1, 1, 1, 1, 1, 1, 0.5f, 0.25f, 0.125f, 0.5f, 0.25f, 0.125f}, err);
    ReadAll(dir / "b.hdr", &raw);
    const std::string head2 = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 2 +X 2\n";
    Chk(raw.size() == head2.size() + 16 && std::string(raw.begin(), raw.begin() + static_cast<std::ptrdiff_t>(head2.size())) == head2 && raw[head2.size() + 3] == 129 && raw[head2.size() + 7] == 129 &&
            raw[head2.size() + 8] == 128 && raw[head2.size() + 9] == 64 && raw[head2.size() + 11] == 128 && raw[head2.size() + 15] == 128,
        "HDR 2 x 2: '-Y 2 +X 2' names the height first, the first row holds the first two pixels");
    // Very small radiance keeps its exponent: 1e-30 = 0.6338 * 2^-99 -> mantissa floor(0.6338 * 256) = 162 in each channel and exponent -99 + 128 = 29; 1e-33 is below the 1e-32 cut-off and is black.
    app::SaveImageHdr((dir / "tiny.hdr").string(), 2, 1, {1e-30f, 1e-30f, 1e-30f, 1e-33f, 1e-33f, 1e-33f}, err);
    ReadAll(dir / "tiny.hdr", &raw);
    const size_t ot = head.size();  // '-Y 1 +X 2' has the same length as '-Y 1 +X 4'
    Chk(raw.size() == ot + 8 && raw[ot] == 162 && raw[ot + 1] == 162 && raw[ot + 2] == 162 && raw[ot + 3] == 29 && raw[ot + 4] == 0 && raw[ot + 5] == 0 && raw[ot + 6] == 0 && raw[ot + 7] == 0,
        "HDR: a radiance of 1e-30 is stored as (162,162,162,29) and 1e-33 as black");
    // Negative values are written as zero (radiance is not negative).
    app::SaveImageHdr((dir / "n.hdr").string(), 1, 1, {-1.0f, -2.0f, 0.0f}, err);
    ReadAll(dir / "n.hdr", &raw);
    Chk(raw.size() == head.size() + 4 && raw[raw.size() - 1] == 0 && raw[raw.size() - 4] == 0, "negative radiance is stored as black");
    app::SaveImageExr((dir / "a.exr").string(), 2, 1, {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f}, err);
    ReadAll(dir / "a.exr", &raw);
    Chk(raw.size() > 100 && raw[0] == 0x76 && raw[1] == 0x2f && raw[2] == 0x31 && raw[3] == 0x01 && !Leftover(dir / "a.exr"), "an EXR is written with the OpenEXR magic number and leaves no temporary file");
  }

  // ---- Failures leave the previous file byte for byte, for all four formats.
  struct Fmt {
    const char* name;
    std::string ext;
    std::function<bool(const std::string&, int, int, bool /*valid size*/, std::string&)> save;
  };
  auto rgbSave = [](const std::string& p, int w, int h, bool valid, std::string& e) {
    std::vector<unsigned char> v(valid ? static_cast<size_t>(std::max(w, 0)) * static_cast<size_t>(std::max(h, 0)) * 3 : 5, 9);
    return app::SaveImageRGB(p, w, h, v, e);
  };
  auto hdrSave = [](const std::string& p, int w, int h, bool valid, std::string& e) {
    std::vector<float> v(valid ? static_cast<size_t>(std::max(w, 0)) * static_cast<size_t>(std::max(h, 0)) * 3 : 5, 0.75f);
    return app::SaveImageHdr(p, w, h, v, e);
  };
  auto exrSave = [](const std::string& p, int w, int h, bool valid, std::string& e) {
    std::vector<float> v(valid ? static_cast<size_t>(std::max(w, 0)) * static_cast<size_t>(std::max(h, 0)) * 3 : 5, 0.75f);
    return app::SaveImageExr(p, w, h, v, e);
  };
  const Fmt formats[] = {{"bmp", ".bmp", rgbSave}, {"ppm", ".ppm", rgbSave}, {"hdr", ".hdr", hdrSave}, {"exr", ".exr", exrSave}};
  for (const Fmt& fmt : formats) {
    const fs::path target = dir / (std::string("keep") + fmt.ext);
    std::string e;
    Chk(fmt.save(target.string(), 4, 3, true, e), std::string(fmt.name) + ": the file to protect is written");
    std::vector<unsigned char> before;
    ReadAll(target, &before);
    auto intact = [&]() {
      std::vector<unsigned char> now;
      return ReadAll(target, &now) && now == before && !Leftover(target);
    };
    // invalid input
    bool invalidOk = true;
    for (int variant = 0; variant < 4; ++variant) {
      std::string ee;
      bool r = true;
      if (variant == 0) r = fmt.save(target.string(), 0, 3, true, ee);
      if (variant == 1) r = fmt.save(target.string(), 4, 0, true, ee);
      if (variant == 2) r = fmt.save(target.string(), 4, 3, false, ee);
      if (variant == 3) r = fmt.save(target.string(), -4, 3, true, ee);
      if (r || ee.empty()) invalidOk = false;
    }
    Chk(invalidOk && intact(), std::string(fmt.name) + ": invalid sizes or a short buffer are refused with a message and the previous file is untouched");
    // a directory sits where the temporary file would go
    fs::create_directory(target.string() + ".d8tmp", ec);
    std::string e2;
    const bool blocked = fmt.save(target.string(), 4, 3, true, e2);
    const bool dirStill = fs::is_directory(target.string() + ".d8tmp");
    fs::remove(target.string() + ".d8tmp", ec);
    Chk(!blocked && !e2.empty() && dirStill && intact(), std::string(fmt.name) + ": a blocked temporary file fails the save and leaves the previous file untouched");
    // a missing folder
    const fs::path missing = dir / "no_such_folder" / (std::string("x") + fmt.ext);
    std::string e3;
    Chk(!fmt.save(missing.string(), 4, 3, true, e3) && !e3.empty() && !fs::exists(missing) && !fs::exists(dir / "no_such_folder"), std::string(fmt.name) + ": a missing folder fails and creates nothing");
    // a directory in place of the file
    const fs::path asDir = dir / (std::string("isdir") + fmt.ext);
    fs::create_directory(asDir, ec);
    std::string e4;
    Chk(!fmt.save(asDir.string(), 4, 3, true, e4) && fs::is_directory(asDir) && !Leftover(asDir), std::string(fmt.name) + ": a directory in place of the file fails, stays a directory and leaves no temporary file");
#if defined(__linux__)
    // a write error part-way: the file size limit is 64 bytes while the image needs thousands
    {
      struct rlimit old;
      getrlimit(RLIMIT_FSIZE, &old);
      auto prev = std::signal(SIGXFSZ, SIG_IGN);
      struct rlimit lim = old;
      lim.rlim_cur = 64;
      setrlimit(RLIMIT_FSIZE, &lim);
      // 40 x 40 is larger than the stdio buffer (the error shows while writing); 8 x 8 is smaller (the error only shows when the buffer is flushed and the file closed).
      std::string e5, e5b;
      const bool r = fmt.save(target.string(), 40, 40, true, e5);
      const bool rb = fmt.save(target.string(), 8, 8, true, e5b);
      setrlimit(RLIMIT_FSIZE, &old);
      std::signal(SIGXFSZ, prev);
      Chk(!r && !e5.empty() && intact(), std::string(fmt.name) + ": a write error part-way fails the save, keeps the previous file and removes the partial temporary file");
      Chk(!rb && !e5b.empty() && intact(), std::string(fmt.name) + ": a write error that only shows when the buffer is flushed also fails the save and keeps the previous file");
    }
#endif
    // after all the failures a good save still replaces the file with the new content
    std::string e6;
    Chk(fmt.save(target.string(), 5, 2, true, e6), std::string(fmt.name) + ": a later good save works");
    std::vector<unsigned char> after;
    ReadAll(target, &after);
    Chk(after != before && !Leftover(target), std::string(fmt.name) + ": and replaces the previous content");
  }
  fs::remove_all(dir, ec);
#endif
}
