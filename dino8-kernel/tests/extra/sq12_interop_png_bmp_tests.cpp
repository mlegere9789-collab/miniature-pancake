// SQ12 interop squad: PNG and BMP image files written and read by the app's image codecs (dino8-app/src/render/ImageIO.cpp, compiled into this binary when the
// app sources are present): EncodePng, EncodeBmp, LoadImageFile.
//
// Rows: D8-BLENDER-CENSUS-2310 (PNG lossless image)         -> Sq12InteropPngWriteDecoded, Sq12InteropPngReadVariants, Sq12InteropPngRefusals
//       D8-SKETCHUP-CENSUS-0481 (BMP export: write bitmaps) -> Sq12InteropBmpWriteDecoded
//
// ORACLE (PNG). RFC 2083 / ISO 15948: the 8-byte signature 89 50 4E 47 0D 0A 1A 0A; then chunks (4-byte big-endian length of the data, 4-byte type, data,
// 4-byte CRC-32 of type and data); IHDR (13 bytes: width, height, bit depth, colour type, compression 0, filter 0, interlace 0) first, one or more IDAT whose
// data concatenated is one zlib stream (RFC 1950: CMF/FLG with CM = 8 and (CMF * 256 + FLG) divisible by 31, deflate data, big-endian Adler-32 of the raw
// data), IEND last (always the 12 bytes 00 00 00 00 49 45 4E 44 AE 42 60 82). The raw data is, for each row top to bottom, a filter type byte and the row's
// bytes; filters (type 0 none; 1 sub: x - a; 2 up: x - b; 3 average: x - floor((a + b) / 2); 4 paeth: x - paeth(a, b, c)) with a the byte one pixel to the left, b the
// byte above, c above left, 0 outside the image, Paeth picks the nearest of a, b, c to p = a + b - c, ties in the order a, b, c. Deflate stored blocks (RFC 1951
// 3.2.4): a byte with BFINAL in bit 0 and BTYPE 00, LEN and its complement NLEN as 16-bit little endian, LEN bytes of data, at most 65535 per block. Colour types
// 0 gray (1, 2, 4, 8, 16 bits), 2 RGB (8, 16), 3 palette (1, 2, 4, 8; PLTE entries r g b; tRNS one alpha byte per entry, missing = 255), 4 gray + alpha, 6 RGBA (8,
// 16); tRNS of a colour type 0 or 2 image is a colour key: a pixel whose samples equal it is fully transparent. The loader's 8-bit view of a sample is the high
// byte of a 16-bit sample, and v * 255 / (2^d - 1) for a 1, 2 or 4 bit gray sample. Checksum constants of the standards: CRC-32("123456789") = CBF43926,
// Adler-32("Wikipedia") = 11E60398. The test has its own CRC-32, Adler-32, stored-block deflate and filters; ImageIO's loader and encoder are not used to make an
// expectation.
// ORACLE (BMP). The Windows bitmap file: BITMAPFILEHEADER (type 'BM', file size, two reserved 16-bit zero, offset of the pixels) then BITMAPINFOHEADER (size 40,
// width, height positive = rows bottom-up, planes 1, bit count 24, compression 0 = BI_RGB, image size, pixels per metre x and y, colours used, important colours),
// then the rows bottom-up, each pixel b g r, each row padded with zero bytes to a multiple of 4 bytes.
//
// Clauses of Sq12InteropPngWriteDecoded:
//  p1 the signature, the chunk order IHDR, IDAT (one or more), IEND, and the 12 bytes of IEND at the end; every CRC is the CRC-32 of type + data;
//  p2 IHDR: width and height big endian, depth 8, colour type 2, compression 0, filter 0, interlace 0;
//  p3 the IDATs form a zlib stream: CMF low nibble 8, header divisible by 31, stored blocks only (BTYPE 00) with NLEN = ~LEN, the last block final, no block above
//     65535 bytes (a 400 x 100 image needs two), and the Adler-32 equal to that of the raw data;
//  p4 the raw data is height rows of (filter 0, width * 3 RGB bytes) in top-to-bottom order equal to the input;
//  p5 a 1 x 1 image and a 3 x 2 image with distinct bytes are written; the same input gives the same bytes;
//  p6 a size of zero, or a buffer shorter than width * height * 3, is refused with a message and the output is left empty;
//  p7 reading the encoder's file with LoadImageFile gives the input pixels with alpha 255.
// Clauses of Sq12InteropPngReadVariants (each built here, expected values from the definitions above): the five filter types in one image, gray 8 / 1 / 2 / 4
// bit (also a width that leaves padding bits), RGB 8, RGB 16, RGBA, gray + alpha, palette 8 / 4 / 1 bit with tRNS alphas (an entry beyond tRNS is opaque), a zlib
// stream split over several IDAT chunks (also inside a stored block), ancillary chunks (tEXt, gAMA, pHYs) ignored, a colour key tRNS on gray 8 bit, gray 4 bit, gray
// 16 bit and RGB 8 bit, RGB 16 bit (the key compares whole 16-bit samples; a pixel whose high bytes match but low bytes differ stays opaque).
// Clauses of Sq12InteropPngRefusals (each with a good neighbour as negative control): a first byte that is not 0x89, a file cut inside a chunk, interlace method 1,
// bit depth 3, colour type 1, RGB with 4 bit, palette with 16 bit, a filter type 5, raw data one byte short, raw data one byte too long, zlib method 9, a reserved
// deflate block type 3, no IHDR, a width of 0, a missing file.
// Clauses of Sq12InteropBmpWriteDecoded: the headers above with the right sizes for widths 1..5 (padding 1, 2, 3, 0, 1 zero bytes), bottom-up BGR rows equal to the
// input, the written image-size field, the bytes of SaveImageRGB for a .bmp path equal to EncodeBmp's, a zero size or short buffer refused, and reading the file
// back with LoadImageFile gives the input with alpha 255.
// ============================================================================================================================================
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "test_registry.h"

#ifdef DINO8_TEST_HAS_IMAGEIO
#include "render/ImageIO.h"
#include "sq8_interop_helpers.h"

namespace {

namespace app = dino8::app;
using Bytes = std::vector<unsigned char>;
using sq8i::TempPath;

uint32_t Crc(const unsigned char* d, size_t n) {
  uint32_t table[256];
  for (uint32_t i = 0; i < 256; ++i) {
    uint32_t c = i;
    for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    table[i] = c;
  }
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i) c = table[(c ^ d[i]) & 0xFF] ^ (c >> 8);
  return c ^ 0xFFFFFFFFu;
}
uint32_t Adler(const unsigned char* d, size_t n) {
  uint32_t a = 1, b = 0;
  for (size_t i = 0; i < n; ++i) {
    a = (a + d[i]) % 65521;
    b = (b + a) % 65521;
  }
  return (b << 16) | a;
}
void Be32(Bytes& o, uint32_t v) { for (int k = 3; k >= 0; --k) o.push_back(static_cast<unsigned char>(v >> (8 * k))); }
uint32_t RdBe32(const Bytes& b, size_t at) { return (static_cast<uint32_t>(b[at]) << 24) | (static_cast<uint32_t>(b[at + 1]) << 16) | (static_cast<uint32_t>(b[at + 2]) << 8) | b[at + 3]; }

// A zlib stream of stored blocks of at most `block` bytes (block <= 65535).
Bytes ZStored(const Bytes& raw, size_t block = 65535) {
  Bytes z = {0x78, 0x01};
  size_t pos = 0;
  do {
    const size_t n = std::min(block, raw.size() - pos);
    const bool last = pos + n >= raw.size();
    z.push_back(last ? 1 : 0);
    z.push_back(static_cast<unsigned char>(n & 0xFF));
    z.push_back(static_cast<unsigned char>(n >> 8));
    z.push_back(static_cast<unsigned char>(~n & 0xFF));
    z.push_back(static_cast<unsigned char>((~n >> 8) & 0xFF));
    z.insert(z.end(), raw.begin() + static_cast<long>(pos), raw.begin() + static_cast<long>(pos + n));
    pos += n;
  } while (pos < raw.size());
  Be32(z, Adler(raw.data(), raw.size()));
  return z;
}

void AddChunk(Bytes& f, const std::string& type, const Bytes& data) {
  Be32(f, static_cast<uint32_t>(data.size()));
  Bytes td(type.begin(), type.end());
  td.insert(td.end(), data.begin(), data.end());
  f.insert(f.end(), td.begin(), td.end());
  Be32(f, Crc(td.data(), td.size()));
}

const unsigned char kSig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};

struct PngSpec {
  int w = 1, h = 1, depth = 8, ctype = 2, interlace = 0;
  std::vector<Bytes> rows;         // unfiltered scanline bytes, stride bytes each
  std::vector<int> filters;        // per row, default 0
  Bytes plte, trns;
  int idat_parts = 1;              // the zlib stream is split into this many IDAT chunks (at unequal points)
  bool ancillary = false;
  int raw_trim = 0;                // bytes removed from (negative: appended to) the raw data
  size_t block = 65535;
  unsigned char zcmf = 0x78, zflg = 0x01;
  bool omit_ihdr = false;
  int bad_block_type = 0;
};

int Paeth(int a, int b, int c) {
  const int p = a + b - c, pa = std::abs(p - a), pb = std::abs(p - b), pc = std::abs(p - c);
  return (pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c);
}

Bytes BuildPng(const PngSpec& s) {
  const int channels = s.ctype == 0 ? 1 : s.ctype == 2 ? 3 : s.ctype == 3 ? 1 : s.ctype == 4 ? 2 : 4;
  const size_t bpp = std::max<size_t>(1, static_cast<size_t>(channels * s.depth) / 8);
  Bytes raw;
  Bytes prev(s.rows.empty() ? 0 : s.rows[0].size(), 0);
  for (size_t y = 0; y < s.rows.size(); ++y) {
    const int ft = y < s.filters.size() ? s.filters[y] : 0;
    const Bytes& cur = s.rows[y];
    raw.push_back(static_cast<unsigned char>(ft));
    for (size_t i = 0; i < cur.size(); ++i) {
      const int a = i >= bpp ? cur[i - bpp] : 0, b = prev[i], c = i >= bpp ? prev[i - bpp] : 0;
      int v = cur[i];
      switch (ft) {
        case 1: v -= a; break;
        case 2: v -= b; break;
        case 3: v -= (a + b) / 2; break;
        case 4: v -= Paeth(a, b, c); break;
        default: break;
      }
      raw.push_back(static_cast<unsigned char>(v));
    }
    prev = cur;
  }
  if (s.raw_trim > 0) raw.resize(raw.size() - static_cast<size_t>(s.raw_trim));
  for (int k = 0; k < -s.raw_trim; ++k) raw.push_back(0);
  Bytes z = ZStored(raw, s.block);
  z[0] = s.zcmf;
  z[1] = s.zflg;
  if (s.bad_block_type) z[2] = static_cast<unsigned char>((s.bad_block_type << 1) | (z[2] & 1));
  Bytes f(kSig, kSig + 8);
  if (!s.omit_ihdr) {
    Bytes ih;
    Be32(ih, static_cast<uint32_t>(s.w));
    Be32(ih, static_cast<uint32_t>(s.h));
    ih.push_back(static_cast<unsigned char>(s.depth));
    ih.push_back(static_cast<unsigned char>(s.ctype));
    ih.push_back(0);
    ih.push_back(0);
    ih.push_back(static_cast<unsigned char>(s.interlace));
    AddChunk(f, "IHDR", ih);
  }
  if (s.ancillary) {
    AddChunk(f, "gAMA", Bytes{0, 1, 0x86, 0xA0});
    AddChunk(f, "pHYs", Bytes{0, 0, 0x0B, 0x13, 0, 0, 0x0B, 0x13, 1});
    const std::string t = "Comment\0hello";
    AddChunk(f, "tEXt", Bytes(t.begin(), t.end()));
  }
  if (!s.plte.empty()) AddChunk(f, "PLTE", s.plte);
  if (!s.trns.empty()) AddChunk(f, "tRNS", s.trns);
  const size_t parts = static_cast<size_t>(std::max(1, s.idat_parts));
  size_t at = 0;
  for (size_t p = 0; p < parts; ++p) {
    const size_t n = p + 1 == parts ? z.size() - at : std::max<size_t>(1, (z.size() - at) / (parts - p + 1) + 1);
    AddChunk(f, "IDAT", Bytes(z.begin() + static_cast<long>(at), z.begin() + static_cast<long>(at + std::min(n, z.size() - at))));
    at += std::min(n, z.size() - at);
  }
  AddChunk(f, "IEND", Bytes());
  return f;
}

bool Load(const Bytes& file, app::Image& img, std::string& err) {
  const std::string path = TempPath("sq12_png_in.bin");
  sq8i::WriteFileBytes(path, std::string(file.begin(), file.end()));
  const bool ok = app::LoadImageFile(path, img, err);
  std::remove(path.c_str());
  return ok;
}

// Expected RGBA (alpha 255) of an RGB buffer.
Bytes Rgba(const Bytes& rgb) {
  Bytes o;
  for (size_t i = 0; i + 2 < rgb.size(); i += 3) {
    o.push_back(rgb[i]);
    o.push_back(rgb[i + 1]);
    o.push_back(rgb[i + 2]);
    o.push_back(255);
  }
  return o;
}

// A deterministic pseudo random byte sequence (a linear congruential generator the test owns).
Bytes Noise(size_t n, uint32_t seed) {
  Bytes b(n);
  uint32_t s = seed;
  for (size_t i = 0; i < n; ++i) {
    s = s * 1664525u + 1013904223u;
    b[i] = static_cast<unsigned char>(s >> 24);
  }
  return b;
}

bool Same(const app::Image& img, int w, int h, const Bytes& rgba) { return img.width == w && img.height == h && img.rgba == rgba; }

}  // namespace

D8_EXTRA_TEST(Sq12InteropPngWriteDecoded) {
  // The oracle's own checksums against the published constants.
  const std::string nine = "123456789", wiki = "Wikipedia";
  d8test::Check(Crc(reinterpret_cast<const unsigned char*>(nine.data()), nine.size()) == 0xCBF43926u, "png: (oracle) CRC-32 of 123456789 is CBF43926");
  d8test::Check(Adler(reinterpret_cast<const unsigned char*>(wiki.data()), wiki.size()) == 0x11E60398u, "png: (oracle) Adler-32 of Wikipedia is 11E60398");

  struct Case {
    int w, h;
    Bytes rgb;
    const char* what;
  };
  const Case cases[] = {{1, 1, Bytes{200, 100, 50}, "1 x 1"},
                        {3, 2, Bytes{1, 2, 3, 4, 5, 6, 7, 8, 9, 250, 251, 252, 253, 254, 255, 0, 17, 34}, "3 x 2"},
                        {400, 100, Noise(400 * 100 * 3, 7), "400 x 100 (two stored blocks)"}};
  for (const Case& c : cases) {
    Bytes out;
    std::string err;
    const bool ok = app::EncodePng(c.w, c.h, c.rgb, out, err);
    d8test::Check(ok, (std::string("png p5: ") + c.what + " is written").c_str());
    if (!ok) continue;
    d8test::Check(out.size() > 20 && std::memcmp(out.data(), kSig, 8) == 0, (std::string("png p1: signature for ") + c.what).c_str());
    // Chunks.
    std::vector<std::string> types;
    Bytes idat;
    bool crcs = true, ihdr_ok = false;
    size_t pos = 8;
    while (pos + 12 <= out.size()) {
      const uint32_t len = RdBe32(out, pos);
      if (pos + 12 + len > out.size()) { crcs = false; break; }
      const std::string type(reinterpret_cast<const char*>(&out[pos + 4]), 4);
      types.push_back(type);
      crcs = crcs && Crc(&out[pos + 4], 4 + len) == RdBe32(out, pos + 8 + len);
      if (type == "IHDR" && len == 13) {
        ihdr_ok = RdBe32(out, pos + 8) == static_cast<uint32_t>(c.w) && RdBe32(out, pos + 12) == static_cast<uint32_t>(c.h) && out[pos + 16] == 8 && out[pos + 17] == 2 &&
                  out[pos + 18] == 0 && out[pos + 19] == 0 && out[pos + 20] == 0;
      }
      if (type == "IDAT") idat.insert(idat.end(), out.begin() + static_cast<long>(pos + 8), out.begin() + static_cast<long>(pos + 8 + len));
      pos += 12 + len;
    }
    bool order = types.size() >= 3 && types.front() == "IHDR" && types.back() == "IEND";
    for (size_t i = 1; i + 1 < types.size(); ++i) order = order && types[i] == "IDAT";
    d8test::Check(order && pos == out.size(), (std::string("png p1: IHDR, IDAT..., IEND and nothing after for ") + c.what).c_str());
    d8test::Check(crcs, (std::string("png p1: every chunk CRC is the CRC-32 of type and data for ") + c.what).c_str());
    const unsigned char iend[12] = {0, 0, 0, 0, 'I', 'E', 'N', 'D', 0xAE, 0x42, 0x60, 0x82};
    d8test::Check(out.size() >= 12 && std::memcmp(&out[out.size() - 12], iend, 12) == 0, (std::string("png p1: the file ends with the 12 bytes of IEND for ") + c.what).c_str());
    d8test::Check(ihdr_ok, (std::string("png p2: IHDR has width, height, depth 8, colour type 2, 0, 0, 0 for ") + c.what).c_str());
    // zlib.
    bool zok = idat.size() > 6 && (idat[0] & 0x0F) == 8 && ((idat[0] << 8) | idat[1]) % 31 == 0 && !(idat[1] & 0x20);
    Bytes raw;
    size_t zp = 2;
    bool saw_final = false, blocks_ok = zok;
    int nblocks = 0;
    while (zok && zp + 5 <= idat.size() - 4 && !saw_final) {
      const unsigned head = idat[zp];
      const unsigned len = idat[zp + 1] | (idat[zp + 2] << 8), nlen = idat[zp + 3] | (idat[zp + 4] << 8);
      blocks_ok = blocks_ok && (head & 6) == 0 && (head & 0xF8) == 0 && nlen == (~len & 0xFFFF) && len <= 65535 && zp + 5 + len <= idat.size() - 4;
      if (!blocks_ok) break;
      raw.insert(raw.end(), idat.begin() + static_cast<long>(zp + 5), idat.begin() + static_cast<long>(zp + 5 + len));
      saw_final = (head & 1) != 0;
      zp += 5 + len;
      ++nblocks;
    }
    d8test::Check(zok && blocks_ok && saw_final && zp == idat.size() - 4, (std::string("png p3: stored blocks, NLEN complements, the last one final, then the Adler-32 for ") + c.what).c_str());
    d8test::Check(zok && zp + 4 == idat.size() && RdBe32(idat, zp) == Adler(raw.data(), raw.size()), (std::string("png p3: the trailing Adler-32 is that of the raw data for ") + c.what).c_str());
    if (c.w == 400) d8test::Check(nblocks == 2 && raw.size() == 100u * (400 * 3 + 1), "png p3: the 400 x 100 image (120100 raw bytes) is two stored blocks of 65535 and 54565 bytes");
    // Raw data.
    bool rawok = raw.size() == static_cast<size_t>(c.h) * (static_cast<size_t>(c.w) * 3 + 1);
    for (int y = 0; rawok && y < c.h; ++y) {
      rawok = raw[static_cast<size_t>(y) * (static_cast<size_t>(c.w) * 3 + 1)] == 0 &&
              std::memcmp(&raw[static_cast<size_t>(y) * (static_cast<size_t>(c.w) * 3 + 1) + 1], &c.rgb[static_cast<size_t>(y) * static_cast<size_t>(c.w) * 3], static_cast<size_t>(c.w) * 3) == 0;
    }
    d8test::Check(rawok, (std::string("png p4: the raw data is the rows top to bottom, each with filter byte 0, for ") + c.what).c_str());
    Bytes again;
    d8test::Check(app::EncodePng(c.w, c.h, c.rgb, again, err) && again == out, (std::string("png p5: the same input gives the same bytes for ") + c.what).c_str());
    Bytes dirty = {9, 8, 7, 6, 5};
    d8test::Check(app::EncodePng(c.w, c.h, c.rgb, dirty, err) && dirty == out, (std::string("png p5: an output vector that already holds bytes is replaced, not appended to, for ") + c.what).c_str());
    // p7
    app::Image img;
    std::string lerr;
    d8test::Check(Load(out, img, lerr) && Same(img, c.w, c.h, Rgba(c.rgb)), (std::string("png p7: LoadImageFile reads the encoder's file back as the input with alpha 255 for ") + c.what).c_str());
  }
  // p6
  Bytes untouched = {1, 2, 3};
  std::string err;
  d8test::Check(!app::EncodePng(0, 3, Bytes(9), untouched, err) && !err.empty(), "png p6: a width of 0 is refused with a message");
  err.clear();
  d8test::Check(!app::EncodePng(3, 0, Bytes(9), untouched, err) && !err.empty(), "png p6: a height of 0 is refused");
  err.clear();
  d8test::Check(!app::EncodePng(-1, 1, Bytes(9), untouched, err) && !err.empty(), "png p6: a negative width is refused");
  err.clear();
  d8test::Check(!app::EncodePng(2, 2, Bytes(11), untouched, err) && !err.empty(), "png p6: a buffer of 11 bytes for 2 x 2 x 3 = 12 is refused");
  Bytes ok12;
  err.clear();
  d8test::Check(app::EncodePng(2, 2, Bytes(12, 9), ok12, err), "png p6: a buffer of exactly 12 bytes is accepted (negative control)");
  Bytes longer;
  d8test::Check(app::EncodePng(2, 2, Bytes(40, 9), longer, err), "png p6: a longer buffer is accepted, only width * height * 3 bytes are used");
}

D8_EXTRA_TEST(Sq12InteropPngReadVariants) {
  auto check = [&](const PngSpec& s, int w, int h, const Bytes& want, const char* what) {
    app::Image img;
    std::string err;
    const bool ok = Load(BuildPng(s), img, err);
    if (!ok) std::fprintf(stderr, "png read %s: %s\n", what, err.c_str());
    d8test::Check(ok && Same(img, w, h, want), what);
  };
  // 1. RGB 8 with the five filters, one per row, on noise.
  {
    PngSpec s;
    s.w = 4;
    s.h = 5;
    const Bytes px = Noise(4 * 5 * 3, 11);
    for (int y = 0; y < 5; ++y) s.rows.push_back(Bytes(px.begin() + y * 12, px.begin() + y * 12 + 12));
    s.filters = {0, 1, 2, 3, 4};
    check(s, 4, 5, Rgba(px), "png read: RGB 8 bit with the filter types none, sub, up, average, paeth, one per row");
    PngSpec t = s;
    t.filters = {4, 4, 3, 2, 1};
    check(t, 4, 5, Rgba(px), "png read: the same image with the filters in the order paeth, paeth, average, up, sub");
  }
  // 2. gray 8.
  {
    PngSpec s;
    s.w = 4; s.h = 2; s.ctype = 0;
    s.rows = {Bytes{0, 64, 128, 255}, Bytes{9, 8, 7, 6}};
    s.filters = {1, 4};
    check(s, 4, 2, Bytes{0, 0, 0, 255, 64, 64, 64, 255, 128, 128, 128, 255, 255, 255, 255, 255, 9, 9, 9, 255, 8, 8, 8, 255, 7, 7, 7, 255, 6, 6, 6, 255}, "png read: gray 8 bit (r = g = b, alpha 255)");
  }
  // 2b. Paeth with a tie between the byte above (b) and the one above left (c): a = 100, b = 60, c = 140 give p = 20, pa = 80, pb = pc = 40, and a tie goes to b.
  {
    PngSpec s;
    s.w = 2; s.h = 2; s.ctype = 0;
    s.rows = {Bytes{140, 60}, Bytes{100, 77}};
    s.filters = {0, 4};
    check(s, 2, 2, Bytes{140, 140, 140, 255, 60, 60, 60, 255, 100, 100, 100, 255, 77, 77, 77, 255}, "png read: a Paeth tie between the byte above and the one above left goes to the byte above");
  }
  // 3. gray 1, 2, 4 bits.
  {
    PngSpec s;  // 1 bit, 3 pixels 1 0 1 (bits 101 then 00000 padding): one byte per row 0b10100000 (padding bits 1 must be ignored: use 0b10111111)
    s.w = 3; s.h = 1; s.depth = 1; s.ctype = 0;
    s.rows = {Bytes{0xBF}};
    check(s, 3, 1, Bytes{255, 255, 255, 255, 0, 0, 0, 255, 255, 255, 255, 255}, "png read: gray 1 bit, 3 pixels 1 0 1 with padding bits set (255 0 255)");
    PngSpec t;  // 2 bits, 4 pixels 0 1 2 3 -> 0, 85, 170, 255
    t.w = 4; t.h = 1; t.depth = 2; t.ctype = 0;
    t.rows = {Bytes{0x1B}};  // 00 01 10 11
    check(t, 4, 1, Bytes{0, 0, 0, 255, 85, 85, 85, 255, 170, 170, 170, 255, 255, 255, 255, 255}, "png read: gray 2 bit values 0 1 2 3 are 0 85 170 255");
    PngSpec u;  // 4 bits, 3 pixels F 3 A -> 255, 51, 170
    u.w = 3; u.h = 1; u.depth = 4; u.ctype = 0;
    u.rows = {Bytes{0xF3, 0xA7}};  // F 3 | A (7 is padding)
    check(u, 3, 1, Bytes{255, 255, 255, 255, 51, 51, 51, 255, 170, 170, 170, 255}, "png read: gray 4 bit values F 3 A are 255 51 170, the padding nibble is ignored");
  }
  // 4. RGB 16, RGBA 8, gray+alpha 8.
  {
    PngSpec s;
    s.w = 2; s.h = 1; s.depth = 16; s.ctype = 2;
    s.rows = {Bytes{0x12, 0xFF, 0x34, 0x00, 0xAB, 0xCD, 0x00, 0x01, 0xFF, 0xFF, 0x80, 0x00}};
    check(s, 2, 1, Bytes{0x12, 0x34, 0xAB, 255, 0x00, 0xFF, 0x80, 255}, "png read: RGB 16 bit gives the high byte of each sample");
    PngSpec t;
    t.w = 2; t.h = 1; t.ctype = 6;
    t.rows = {Bytes{1, 2, 3, 4, 250, 251, 252, 0}};
    t.filters = {2};
    check(t, 2, 1, Bytes{1, 2, 3, 4, 250, 251, 252, 0}, "png read: RGBA 8 bit keeps its alpha (4 and 0)");
    PngSpec u;
    u.w = 2; u.h = 1; u.ctype = 4;
    u.rows = {Bytes{10, 200, 90, 7}};
    check(u, 2, 1, Bytes{10, 10, 10, 200, 90, 90, 90, 7}, "png read: gray + alpha 8 bit is (g, g, g, a)");
  }
  // 5. palette.
  {
    PngSpec s;
    s.w = 3; s.h = 1; s.ctype = 3;
    s.plte = {255, 0, 0, 0, 255, 0, 0, 0, 255};
    s.trns = {10, 200};
    s.rows = {Bytes{2, 0, 1}};
    check(s, 3, 1, Bytes{0, 0, 255, 255, 255, 0, 0, 10, 0, 255, 0, 200}, "png read: palette 8 bit with tRNS alphas 10 and 200 (entry 2 beyond tRNS is opaque)");
    PngSpec t;
    t.w = 3; t.h = 1; t.depth = 4; t.ctype = 3;
    t.plte = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    t.rows = {Bytes{0x32, 0x10}};  // indices 3 2 1 (0 padding)
    check(t, 3, 1, Bytes{10, 11, 12, 255, 7, 8, 9, 255, 4, 5, 6, 255}, "png read: palette 4 bit indices 3 2 1");
    PngSpec u;
    u.w = 2; u.h = 1; u.depth = 1; u.ctype = 3;
    u.plte = {9, 9, 9, 200, 100, 50};
    u.rows = {Bytes{0x40}};  // indices 0 1
    check(u, 2, 1, Bytes{9, 9, 9, 255, 200, 100, 50, 255}, "png read: palette 1 bit indices 0 1");
  }
  // 6. several IDAT, ancillary chunks.
  {
    PngSpec s;
    s.w = 5; s.h = 3;
    const Bytes px = Noise(5 * 3 * 3, 99);
    for (int y = 0; y < 3; ++y) s.rows.push_back(Bytes(px.begin() + y * 15, px.begin() + y * 15 + 15));
    s.idat_parts = 3;
    s.block = 20;  // several stored blocks, so that a split falls inside a block header
    check(s, 5, 3, Rgba(px), "png read: a zlib stream of stored blocks of 20 bytes split over three IDAT chunks");
    PngSpec t = s;
    t.idat_parts = 7;
    t.block = 3;
    check(t, 5, 3, Rgba(px), "png read: the same split over seven IDAT chunks and stored blocks of 3 bytes");
    PngSpec a = s;
    a.idat_parts = 1;
    a.ancillary = true;
    check(a, 5, 3, Rgba(px), "png read: gAMA, pHYs and tEXt chunks before the data are ignored");
  }
  // 7. colour key tRNS.
  {
    PngSpec s;  // gray 8, key 5
    s.w = 3; s.h = 1; s.ctype = 0;
    s.trns = {0, 5};
    s.rows = {Bytes{4, 5, 6}};
    check(s, 3, 1, Bytes{4, 4, 4, 255, 5, 5, 5, 0, 6, 6, 6, 255}, "png read: gray 8 bit colour key 5 makes only the pixels of value 5 transparent");
    PngSpec t;  // gray 4 bit, key 7
    t.w = 2; t.h = 1; t.depth = 4; t.ctype = 0;
    t.trns = {0, 7};
    t.rows = {Bytes{0x78}};
    check(t, 2, 1, Bytes{119, 119, 119, 0, 136, 136, 136, 255}, "png read: gray 4 bit colour key 7 makes the pixel of value 7 (255 * 7 / 15 = 119) transparent");
    PngSpec u;  // RGB 8, key (1,2,3)
    u.w = 3; u.h = 1; u.ctype = 2;
    u.trns = {0, 1, 0, 2, 0, 3};
    u.rows = {Bytes{1, 2, 3, 1, 2, 4, 9, 2, 3}};
    check(u, 3, 1, Bytes{1, 2, 3, 0, 1, 2, 4, 255, 9, 2, 3, 255}, "png read: RGB 8 bit colour key (1,2,3) makes only the pixel (1,2,3) transparent");
    PngSpec v;  // gray 16, key 0x1234
    v.w = 3; v.h = 1; v.depth = 16; v.ctype = 0;
    v.trns = {0x12, 0x34};
    v.rows = {Bytes{0x12, 0x34, 0x12, 0x35, 0x00, 0x34}};
    check(v, 3, 1, Bytes{0x12, 0x12, 0x12, 0, 0x12, 0x12, 0x12, 255, 0, 0, 0, 255}, "png read: gray 16 bit colour key 0x1234 compares whole samples (0x1235 stays opaque)");
    PngSpec x;  // RGB 16, key (0x0102, 0x0304, 0x0506)
    x.w = 2; x.h = 1; x.depth = 16; x.ctype = 2;
    x.trns = {1, 2, 3, 4, 5, 6};
    x.rows = {Bytes{1, 2, 3, 4, 5, 6, 1, 2, 3, 4, 5, 7}};
    check(x, 2, 1, Bytes{1, 3, 5, 0, 1, 3, 5, 255}, "png read: RGB 16 bit colour key makes the matching pixel transparent, one low byte different stays opaque");
  }
}

D8_EXTRA_TEST(Sq12InteropPngRefusals) {
  PngSpec base;
  base.w = 2; base.h = 2;
  base.rows = {Bytes{1, 2, 3, 4, 5, 6}, Bytes{7, 8, 9, 10, 11, 12}};
  const Bytes good = BuildPng(base);
  {
    app::Image img;
    std::string err;
    d8test::Check(Load(good, img, err) && Same(img, 2, 2, Rgba(Bytes{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12})), "png f1: the plain 2 x 2 file loads (negative control for every refusal)");
  }
  auto bad = [&](const Bytes& f, const char* what) {
    app::Image img;
    std::string err;
    d8test::Check(!Load(f, img, err) && !err.empty(), what);
  };
  { Bytes f = good; f[0] = 0x88; bad(f, "png f1: a first byte that is not 0x89 is not a PNG"); }
  bad(Bytes(good.begin(), good.begin() + static_cast<long>(good.size() - 20)), "png f1: a file cut inside the IDAT chunk is refused");
  { PngSpec s = base; s.interlace = 1; bad(BuildPng(s), "png f1: interlace method 1 is refused"); }
  { PngSpec s = base; s.depth = 3; bad(BuildPng(s), "png f1: bit depth 3 is refused"); }
  { PngSpec s = base; s.ctype = 1; bad(BuildPng(s), "png f1: colour type 1 is refused"); }
  { PngSpec s = base; s.depth = 4; bad(BuildPng(s), "png f1: RGB with 4 bits is refused"); }
  { PngSpec s = base; s.ctype = 3; s.depth = 16; s.plte = {1, 2, 3}; bad(BuildPng(s), "png f1: a palette image with 16 bits is refused"); }
  { PngSpec s = base; s.filters = {5, 0}; bad(BuildPng(s), "png f1: a filter type 5 is refused"); }
  { PngSpec s = base; s.raw_trim = 1; bad(BuildPng(s), "png f1: raw data one byte short is refused"); }
  { PngSpec s = base; s.raw_trim = -1; bad(BuildPng(s), "png f1: raw data one byte too long is refused"); }
  { PngSpec s = base; s.zcmf = 0x79; s.zflg = 0x01; bad(BuildPng(s), "png f1: a zlib method of 9 (header 0x79) is refused"); }
  { PngSpec s = base; s.zcmf = 0x78; s.zflg = 0x02; bad(BuildPng(s), "png f1: a zlib header that is not divisible by 31 is refused"); }
  { PngSpec s = base; s.bad_block_type = 3; bad(BuildPng(s), "png f1: a reserved deflate block type 3 is refused"); }
  { PngSpec s = base; s.omit_ihdr = true; bad(BuildPng(s), "png f1: a file without IHDR is refused"); }
  { PngSpec s = base; s.w = 0; bad(BuildPng(s), "png f1: a width of 0 is refused"); }
  { PngSpec s = base; s.h = 0; bad(BuildPng(s), "png f1: a height of 0 is refused"); }
  { app::Image img; std::string err; d8test::Check(!app::LoadImageFile((std::filesystem::temp_directory_path() / "d8_missing_sq12.png").string(), img, err) && !err.empty(), "png f1: a missing file fails with a message"); }
}

D8_EXTRA_TEST(Sq12InteropBmpWriteDecoded) {
  for (int w = 1; w <= 5; ++w) {
    const int h = 3;
    Bytes rgb = Noise(static_cast<size_t>(w) * h * 3, 40u + static_cast<unsigned>(w));
    Bytes out;
    std::string err;
    const std::string tag = " for width " + std::to_string(w);
    d8test::Check(app::EncodeBmp(w, h, rgb, out, err), ("bmp: the image is written" + tag).c_str());
    const size_t row = (static_cast<size_t>(w) * 3 + 3) / 4 * 4;
    const size_t pad = row - static_cast<size_t>(w) * 3;
    d8test::Check(pad == static_cast<size_t>((4 - (w * 3) % 4) % 4), ("bmp: (oracle) the row padding is 1, 2, 3, 0, 1 bytes" + tag).c_str());
    auto le32 = [&](size_t at) { return static_cast<uint32_t>(out[at]) | (static_cast<uint32_t>(out[at + 1]) << 8) | (static_cast<uint32_t>(out[at + 2]) << 16) | (static_cast<uint32_t>(out[at + 3]) << 24); };
    auto le16 = [&](size_t at) { return static_cast<unsigned>(out[at]) | (static_cast<unsigned>(out[at + 1]) << 8); };
    d8test::Check(out.size() == 54 + row * h, ("bmp: the file is 54 header bytes and the padded rows" + tag).c_str());
    if (out.size() != 54 + row * h) continue;
    d8test::Check(out[0] == 'B' && out[1] == 'M' && le32(2) == out.size() && le32(6) == 0 && le32(10) == 54, ("bmp: BM, file size, reserved 0, pixel offset 54" + tag).c_str());
    d8test::Check(le32(14) == 40 && le32(18) == static_cast<uint32_t>(w) && le32(22) == static_cast<uint32_t>(h) && le16(26) == 1 && le16(28) == 24 && le32(30) == 0,
                  ("bmp: info header 40, width, positive height (bottom-up), 1 plane, 24 bits, BI_RGB" + tag).c_str());
    d8test::Check(le32(34) == row * h && le32(38) == 0 && le32(42) == 0 && le32(46) == 0 && le32(50) == 0, ("bmp: the image size field is the padded rows, the resolution fields and the palette colour counts are 0" + tag).c_str());
    bool pix = true, padz = true;
    for (int y = 0; y < h; ++y) {
      const size_t line = 54 + row * static_cast<size_t>(h - 1 - y);  // the first stored row is the last input row
      for (int x = 0; x < w; ++x) {
        const unsigned char* p = &rgb[(static_cast<size_t>(y) * w + x) * 3];
        pix = pix && out[line + static_cast<size_t>(x) * 3] == p[2] && out[line + static_cast<size_t>(x) * 3 + 1] == p[1] && out[line + static_cast<size_t>(x) * 3 + 2] == p[0];
      }
      for (size_t k = 0; k < pad; ++k) padz = padz && out[line + static_cast<size_t>(w) * 3 + k] == 0;
    }
    d8test::Check(pix, ("bmp: bottom-up rows of b g r equal to the input" + tag).c_str());
    d8test::Check(padz, ("bmp: the padding bytes are zero" + tag).c_str());
    // File path form.
    const std::string path = TempPath("sq12_bmp.bmp");
    d8test::Check(app::SaveImageRGB(path, w, h, rgb, err), ("bmp: SaveImageRGB writes a .bmp file" + tag).c_str());
    const std::string file = sq8i::ReadFileBytes(path);
    d8test::Check(file == std::string(out.begin(), out.end()), ("bmp: the file bytes are those of EncodeBmp" + tag).c_str());
    app::Image img;
    std::string lerr;
    d8test::Check(app::LoadImageFile(path, img, lerr) && Same(img, w, h, Rgba(rgb)), ("bmp: LoadImageFile reads the file back as the input with alpha 255" + tag).c_str());
    std::remove(path.c_str());
  }
  Bytes out = {1};
  std::string err;
  d8test::Check(!app::EncodeBmp(0, 2, Bytes(12), out, err) && !err.empty(), "bmp: a width of 0 is refused");
  err.clear();
  d8test::Check(!app::EncodeBmp(2, 0, Bytes(12), out, err) && !err.empty(), "bmp: a height of 0 is refused");
  err.clear();
  d8test::Check(!app::EncodeBmp(2, 2, Bytes(11), out, err) && !err.empty(), "bmp: a buffer shorter than width * height * 3 is refused");
  err.clear();
  d8test::Check(app::EncodeBmp(2, 2, Bytes(12, 3), out, err), "bmp: exactly width * height * 3 bytes are accepted (negative control)");
}

#endif  // DINO8_TEST_HAS_IMAGEIO
