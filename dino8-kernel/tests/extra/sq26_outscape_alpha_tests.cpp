// SQ26 outscape: PNG export with an alpha channel. Functions under test: dino8::app::EncodePngRgba and SaveImagePngWithAlpha (dino8-app/src/render/ImageIO.cpp). Row: D8-ENSCAPE-EXPORT-0007.
// Oracles: the PNG file format (IHDR colour type 6, chunk CRC-32 checked here by an implementation of the specification), the sRGB transfer values worked by hand (linear 0.5 -> code 188, 0.2 -> 124),
// the alpha code round(coverage x 255) worked by hand, and the application's PNG decoder (a separate code path from the encoder) reading the file back. Compiled to an empty test when the
// application sources are not linked in.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#include "test_registry.h"
#ifdef DINO8_TEST_HAS_IMAGEIO
#include "render/ImageIO.h"
#endif

namespace {

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
#ifdef DINO8_TEST_HAS_IMAGEIO
std::uint32_t RefCrc(const unsigned char* d, size_t n) {
  std::uint32_t table[256];
  for (std::uint32_t c = 0; c < 256; ++c) {
    std::uint32_t v = c;
    for (int k = 0; k < 8; ++k) v = (v & 1) ? 0xEDB88320u ^ (v >> 1) : v >> 1;
    table[c] = v;
  }
  std::uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i) crc = table[(crc ^ d[i]) & 255] ^ (crc >> 8);
  return crc ^ 0xFFFFFFFFu;
}
std::uint32_t Be32(const unsigned char* p) { return (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) | (std::uint32_t(p[2]) << 8) | p[3]; }
bool ReadFile(const std::string& path, std::vector<unsigned char>* out) {
  FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) return false;
  out->clear();
  unsigned char buf[4096];
  size_t n;
  while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out->insert(out->end(), buf, buf + n);
  std::fclose(f);
  return true;
}
// Checks the signature, the chunk sequence IHDR, IDAT..., IEND with valid CRCs, and returns the IHDR fields.
bool PngHeader(const std::vector<unsigned char>& f, int* w, int* h, int* depth, int* ctype, bool* crcOk) {
  static const unsigned char sig[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
  if (f.size() < 8 + 25 || std::memcmp(f.data(), sig, 8) != 0) return false;
  *crcOk = true;
  size_t at = 8;
  bool first = true, end = false;
  while (at + 12 <= f.size()) {
    const std::uint32_t len = Be32(&f[at]);
    if (at + 12 + len > f.size()) return false;
    *crcOk = *crcOk && RefCrc(&f[at + 4], 4 + len) == Be32(&f[at + 8 + len]);
    if (first) {
      if (std::memcmp(&f[at + 4], "IHDR", 4) != 0 || len != 13) return false;
      *w = static_cast<int>(Be32(&f[at + 8]));
      *h = static_cast<int>(Be32(&f[at + 12]));
      *depth = f[at + 16];
      *ctype = f[at + 17];
      first = false;
    }
    if (std::memcmp(&f[at + 4], "IEND", 4) == 0) end = true;
    at += 12 + len;
  }
  return !first && end && at == f.size();
}
#endif

}  // namespace

// EXPORT-0007 (alpha channel). Clauses: a 4 x 1 render of (0, 0, 0) with coverage 0, white with 1, (0.5, 0.2, 1) with 0.5 and the same colour with 0.25 is saved as a PNG whose IHDR says 4 x 1, 8 bits, colour type 6, with valid
// CRC-32 chunks; read back by the application's decoder it holds the straight colours (0,0,0,0), (255,255,255,255), (188,124,255,128), (188,124,255,64): the colour is the sRGB code of the linear value and is not multiplied by the
// alpha (the same colour at coverage 0.5 and 0.25 has equal RGB and different alpha, the pixel with coverage 0 keeps its rendered colour (124,188,255) with alpha 0); the alpha is round(coverage x 255): 0 -> 0, 0.001 -> 0, 0.002 -> 1,
// 0.25 -> 64, 0.5 -> 128, 0.998 -> 254, 0.999 -> 255, 1 -> 255, -0.3 -> 0, 7 -> 255, NaN -> 0, +inf -> 255, -inf -> 0; rows run top to bottom (2 x 2 coverages 0, 1 / 0.5, 0.25 land in that order); EncodePngRgba of a raw RGBA
// buffer decodes to the same bytes; a size of 0, a colour buffer or a coverage buffer that is too short is refused with an existing file left unchanged and no file created.
D8_EXTRA_TEST(Sq26OutscapeExportedPngCarriesAStraightAlphaChannel) {
#ifdef DINO8_TEST_HAS_IMAGEIO
  using dino8::app::Image;
  const std::string path = "sq26_alpha_probe.png";
  std::string err;
  const std::vector<float> col = {0, 0, 0, 1, 1, 1, 0.5f, 0.2f, 1.0f, 0.5f, 0.2f, 1.0f};
  const std::vector<float> cov = {0.0f, 1.0f, 0.5f, 0.25f};
  Chk(dino8::app::SaveImagePngWithAlpha(path, 4, 1, col, cov, err), "a 4 x 1 render with coverage is saved as a PNG");
  std::vector<unsigned char> bytes;
  int w = 0, h = 0, depth = 0, ctype = 0;
  bool crc = false;
  Chk(ReadFile(path, &bytes) && PngHeader(bytes, &w, &h, &depth, &ctype, &crc) && w == 4 && h == 1 && depth == 8 && ctype == 6 && crc, "the file is a PNG of 4 x 1, 8 bits, colour type 6 (RGBA) with valid chunk CRCs");
  Image img;
  const bool loaded = dino8::app::LoadImageFile(path, img, err);
  const unsigned char want[16] = {0, 0, 0, 0, 255, 255, 255, 255, 188, 124, 255, 128, 188, 124, 255, 64};
  bool same = loaded && img.width == 4 && img.height == 1 && img.rgba.size() == 16;
  for (int i = 0; same && i < 16; ++i) same = img.rgba[i] == want[i];
  Chk(same, "the decoder reads (0,0,0,0), (255,255,255,255), (188,124,255,128), (188,124,255,64): straight colour codes and alpha codes");
  Chk(same && img.rgba[8] == img.rgba[12] && img.rgba[9] == img.rgba[13] && img.rgba[10] == img.rgba[14] && img.rgba[11] != img.rgba[15], "the colour is not multiplied by the alpha: equal RGB at coverage 0.5 and 0.25, different alpha");
  const std::vector<float> col0 = {0.2f, 0.5f, 1.0f};
  Chk(dino8::app::SaveImagePngWithAlpha(path, 1, 1, col0, {0.0f}, err) && dino8::app::LoadImageFile(path, img, err) && img.rgba.size() == 4 && img.rgba[0] == 124 && img.rgba[1] == 188 && img.rgba[2] == 255 && img.rgba[3] == 0, "a pixel with coverage 0 keeps its rendered colour (124, 188, 255) with alpha 0");
  const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
  const std::vector<float> covs = {0.0f, 0.001f, 0.002f, 0.25f, 0.5f, 0.998f, 0.999f, 1.0f, -0.3f, 7.0f, nan, inf, -inf};
  const int wantA[13] = {0, 0, 1, 64, 128, 254, 255, 255, 0, 255, 0, 255, 0};
  const std::vector<float> white(13 * 3, 1.0f);
  bool alpha = dino8::app::SaveImagePngWithAlpha(path, 13, 1, white, covs, err) && dino8::app::LoadImageFile(path, img, err) && img.rgba.size() == 52;
  for (int i = 0; alpha && i < 13; ++i) alpha = img.rgba[i * 4 + 3] == wantA[i] && img.rgba[i * 4] == 255;
  Chk(alpha, "alpha is round(coverage x 255): 0, 0.001, 0.002, 0.25, 0.5, 0.998, 0.999, 1, -0.3, 7, NaN, +inf, -inf give 0, 0, 1, 64, 128, 254, 255, 255, 0, 255, 0, 255, 0");
  const std::vector<float> col4 = {1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 0};
  Chk(dino8::app::SaveImagePngWithAlpha(path, 2, 2, col4, {0.0f, 1.0f, 0.5f, 0.25f}, err) && dino8::app::LoadImageFile(path, img, err) && img.rgba.size() == 16 && img.rgba[0] == 255 && img.rgba[3] == 0 && img.rgba[4 + 1] == 255 && img.rgba[4 + 3] == 255 && img.rgba[8 + 2] == 255 && img.rgba[8 + 3] == 128 && img.rgba[12] == 255 && img.rgba[12 + 1] == 255 && img.rgba[12 + 3] == 64, "rows run top to bottom: coverages 0, 1 / 0.5, 0.25 land in that order with their colours");
  const std::vector<unsigned char> raw = {10, 20, 30, 40, 200, 100, 50, 255, 0, 0, 0, 0, 1, 2, 3, 4};
  std::vector<unsigned char> enc;
  Chk(dino8::app::EncodePngRgba(2, 2, raw, enc, err), "EncodePngRgba accepts a 2 x 2 RGBA buffer");
  FILE* f = std::fopen(path.c_str(), "wb");
  if (f) { std::fwrite(enc.data(), 1, enc.size(), f); std::fclose(f); }
  bool raws = dino8::app::LoadImageFile(path, img, err) && img.rgba == raw;
  Chk(raws, "the raw RGBA bytes decode to the same bytes");
  std::vector<unsigned char> stale(50, 0xAB), fresh;
  Chk(dino8::app::EncodePngRgba(2, 2, raw, stale, err) && dino8::app::EncodePngRgba(2, 2, raw, fresh, err) && stale == fresh, "an output vector that held bytes is replaced, not appended to");
  std::vector<unsigned char> shortBuf(15, 0), out2;
  Chk(!dino8::app::EncodePngRgba(2, 2, shortBuf, out2, err) && !dino8::app::EncodePngRgba(0, 2, raw, out2, err) && !dino8::app::EncodePngRgba(2, 0, raw, out2, err) && !dino8::app::EncodePngRgba(2, -1, raw, out2, err), "a short buffer and a size of 0 or below are refused");
  std::vector<unsigned char> rgb = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}, e3;
  Chk(dino8::app::EncodePng(2, 2, rgb, e3, err) && e3.size() > 8 && std::memcmp(&e3[12], "IHDR", 4) == 0 && e3[25] == 2, "the plain RGB encoder still writes colour type 2");
  // refusals leave an existing file alone and create none
  FILE* g = std::fopen(path.c_str(), "wb");
  if (g) { std::fputs("keep", g); std::fclose(g); }
  Chk(!dino8::app::SaveImagePngWithAlpha(path, 4, 1, col, {0.0f, 1.0f, 0.5f}, err) && !dino8::app::SaveImagePngWithAlpha(path, 4, 1, {0, 0, 0}, cov, err) && !dino8::app::SaveImagePngWithAlpha(path, 0, 1, col, cov, err) && !dino8::app::SaveImagePngWithAlpha(path, 4, 0, col, cov, err), "a short coverage buffer, a short colour buffer and a size of 0 are refused");
  const std::vector<float> cov4(4, 1.0f);
  Chk(!dino8::app::SaveImagePngWithAlpha(path, 2, 2, std::vector<float>(11, 0.5f), cov4, err) && !dino8::app::SaveImagePngWithAlpha(path, 2, 2, std::vector<float>(12, 0.5f), std::vector<float>(3, 1.0f), err) && dino8::app::SaveImagePngWithAlpha(path, 2, 2, std::vector<float>(13, 0.5f), std::vector<float>(5, 1.0f), err), "a 2 x 2 render needs 12 colour values and 4 coverages: 11 and 3 are refused, more than needed are accepted");
  g = std::fopen(path.c_str(), "wb");
  if (g) { std::fputs("keep", g); std::fclose(g); }
  std::vector<unsigned char> still;
  Chk(ReadFile(path, &still) && still.size() == 4 && still[0] == 'k', "a refused save leaves the existing file unchanged");
  std::remove(path.c_str());
  const std::string nofile = "sq26_alpha_never.png";
  std::remove(nofile.c_str());
  Chk(!dino8::app::SaveImagePngWithAlpha(nofile, 4, 1, col, {0.0f}, err) && !ReadFile(nofile, &still), "a refused save creates no file");
#else
  Chk(true, "the application sources are not linked in; the alpha export test is compiled out");
#endif
}
