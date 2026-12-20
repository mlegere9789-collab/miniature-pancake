// SQ12 interop squad: TIFF 6.0 baseline files written and read by the app's image codec (dino8-app/src/render/ImageIO.cpp: EncodeTiff, DecodeTiff, LoadImageTiff).
//
// Row D8-BLENDER-CENSUS-2312 (TIFF image format) -> Sq12InteropTiffWriteDecoded, Sq12InteropTiffReadVariants, Sq12InteropTiffRefusals
//
// ORACLE. TIFF Revision 6.0 (Adobe, 1992): an 8-byte header (byte order "II" little or "MM" big endian, the number 42, the offset of the first image file directory IFD); an
// IFD is a 2-byte entry count, the 12-byte entries sorted by tag (tag 2 bytes, field type 2 bytes: 1 BYTE, 2 ASCII, 3 SHORT, 4 LONG, 5 RATIONAL; count 4 bytes; the value
// or, when count x size exceeds 4 bytes, the offset of the values; a value that fits is left-justified in the 4 bytes) and a 4-byte offset of the next IFD (0 = none).
// Baseline tags: 256 ImageWidth, 257 ImageLength, 258 BitsPerSample (one per sample), 259 Compression (1 none, 32773 PackBits), 262 PhotometricInterpretation (0 white
// is zero, 1 black is zero, 2 RGB), 273 StripOffsets, 274 Orientation (1 = top-left), 277 SamplesPerPixel, 278 RowsPerStrip (default 2^32 - 1), 279 StripByteCounts,
// 282 XResolution, 283 YResolution (RATIONAL), 284 PlanarConfiguration (1 chunky), 296 ResolutionUnit (2 inch), 317 Predictor (1 none); the image is
// ceil(ImageLength / RowsPerStrip) strips, each of RowsPerStrip rows (the last has the rest), pixels top row first, samples interleaved. PackBits: a signed byte n:
// 0..127 copy the next n + 1 bytes, -127..-1 repeat the next byte 1 - n times, -128 nothing. The test builds files byte by byte from this description (both
// byte orders) and compares the loader's pixels with what it intended; the writer's file is parsed by the test's own IFD walker. ImageIO's loader is not used to
// make an expectation.
//
// Clauses of Sq12InteropTiffWriteDecoded:
//  w1 header "II", 42, IFD offset 8; 12 entries, sorted by tag, with exactly (tag, type, count, value): 256 LONG 1 w; 257 LONG 1 h; 258 SHORT 3 at 158; 259 SHORT 1 1; 262 SHORT 1 2;
//     273 LONG 1 180; 277 SHORT 1 3; 278 LONG 1 h; 279 LONG 1 3wh; 282 RATIONAL 1 at 164; 283 RATIONAL 1 at 172; 296 SHORT 1 2; next IFD offset 0; SHORT values inline
//     in the first two bytes with the other two zero;
//  w2 the BitsPerSample array at 158 is 8 8 8, the rationals at 164 and 172 are 72/1, the pixels start at 180 and are the input RGB bytes; the file is 180 + 3 w h
//     bytes; (w, h) = (300, 2), (2, 300) and (70000, 1) put the high bytes of 2-byte and 4-byte values in the right place (LONG values above 65535 are not cut);
//  w3 a width or height of 0 and a buffer shorter than width x height x 3 are refused with a message; the same input gives the same bytes;
//  w4 DecodeTiff and LoadImageTiff read the written bytes back as the input with alpha 255.
// Clauses of Sq12InteropTiffReadVariants: RGB chunky uncompressed in both byte orders; gray black-is-zero and white-is-zero; RGBA (4 samples); StripOffsets and
// StripByteCounts as SHORT, inline (one strip) and by offset (three strips stored in reverse file order, 2 + 2 + 1 rows); a missing RowsPerStrip (one strip);
// ImageWidth as SHORT; PackBits (a run, a literal, a no-op byte); BitsPerSample of one value for a gray image; BitsPerSample 8 8 8 by offset; unknown tags (ASCII
// Software, Copyright) ignored.
// Clauses of Sq12InteropTiffRefusals (each with the plain file as negative control): header letters, version 43, IFD offset beyond the file, an IFD cut short, no
// ImageWidth, width 0, compression 5 (LZW), photometric 3 (palette), samples 2, 16 bits per sample, planar 2, predictor 2, orientation 3, a tile tag, a strip
// outside the file, strip data one byte short, a strip count that does not match the height, a PackBits run past the strip, PackBits data that ends early,
// RowsPerStrip 0, a missing file.
// ============================================================================================================================================
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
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

struct Field {
  unsigned tag, type;
  std::vector<uint32_t> v;
};

size_t UnitSize(unsigned type) { return type == 1 || type == 2 ? 1 : type == 3 ? 2 : 4; }

void Put(Bytes& b, bool le, uint32_t v, int bytes) {
  for (int k = 0; k < bytes; ++k) b.push_back(static_cast<unsigned char>(v >> (8 * (le ? k : bytes - 1 - k))));
}

// The file: header, `data` at offset 8, the IFD after it (word aligned), the long value areas after the IFD.
Bytes BuildTiff(bool le, std::vector<Field> fields, const Bytes& data, uint32_t version = 42, int32_t ifd_shift = 0) {
  std::sort(fields.begin(), fields.end(), [](const Field& a, const Field& b) { return a.tag < b.tag; });
  Bytes f;
  f.push_back(le ? 'I' : 'M');
  f.push_back(le ? 'I' : 'M');
  Put(f, le, version, 2);
  size_t ifd = 8 + data.size();
  if (ifd % 2) ++ifd;
  Put(f, le, static_cast<uint32_t>(static_cast<int64_t>(ifd) + ifd_shift), 4);
  f.insert(f.end(), data.begin(), data.end());
  while (f.size() < ifd) f.push_back(0);
  const size_t extra_start = ifd + 2 + fields.size() * 12 + 4;
  Bytes extra;
  Put(f, le, static_cast<uint32_t>(fields.size()), 2);
  for (const Field& fl : fields) {
    Put(f, le, fl.tag, 2);
    Put(f, le, fl.type, 2);
    Put(f, le, static_cast<uint32_t>(fl.v.size()), 4);
    const size_t unit = UnitSize(fl.type);
    Bytes vals;
    for (uint32_t x : fl.v) Put(vals, le, x, static_cast<int>(unit));
    if (vals.size() <= 4) {
      vals.resize(4, 0);
      f.insert(f.end(), vals.begin(), vals.end());
    } else {
      if (extra.size() % 2) extra.push_back(0);
      Put(f, le, static_cast<uint32_t>(extra_start + extra.size()), 4);
      extra.insert(extra.end(), vals.begin(), vals.end());
    }
  }
  Put(f, le, 0, 4);
  f.insert(f.end(), extra.begin(), extra.end());
  return f;
}

struct Spec {
  bool le = true;
  uint32_t w = 3, h = 2, spp = 3, photo = 2, comp = 1;
  Bytes data;  // all strips back to back, from offset 8
  std::vector<uint32_t> strip_sizes;  // empty = one strip of data.size()
  std::vector<Field> extra;
  bool rps = true;
  uint32_t rows_per_strip = 0;  // 0 = h
  unsigned dim_type = 4;
  unsigned off_type = 4;
  bool bits_by_offset = true;
};

Bytes Make(const Spec& s) {
  std::vector<Field> fl = {{256, s.dim_type, {s.w}}, {257, s.dim_type, {s.h}}, {259, 3, {s.comp}}, {262, 3, {s.photo}}, {277, 3, {s.spp}}};
  std::vector<uint32_t> bits(s.bits_by_offset ? s.spp : 1, 8);
  fl.push_back({258, 3, bits});
  std::vector<uint32_t> sizes = s.strip_sizes.empty() ? std::vector<uint32_t>{static_cast<uint32_t>(s.data.size())} : s.strip_sizes;
  std::vector<uint32_t> offs;
  uint32_t at = 8;
  for (uint32_t z : sizes) { offs.push_back(at); at += z; }
  fl.push_back({273, s.off_type, offs});
  fl.push_back({279, s.off_type, sizes});
  if (s.rps) fl.push_back({278, 4, {s.rows_per_strip ? s.rows_per_strip : s.h}});
  for (const Field& f : s.extra) {
    fl.erase(std::remove_if(fl.begin(), fl.end(), [&](const Field& x) { return x.tag == f.tag; }), fl.end());
    fl.push_back(f);
  }
  return BuildTiff(s.le, fl, s.data);
}

bool Dec(const Bytes& f, app::Image& img, std::string& err) { return app::DecodeTiff(f, img, err); }
bool Is(const app::Image& img, int w, int h, const Bytes& rgba) { return img.width == w && img.height == h && img.rgba == rgba; }

// 3 x 2 RGB picture, top row (10,20,30) (40,50,60) (70,80,90), bottom row (100,110,120) (130,140,150) (160,170,180).
const Bytes kRgb = {10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120, 130, 140, 150, 160, 170, 180};
const Bytes kRgba = {10, 20, 30, 255, 40, 50, 60, 255, 70, 80, 90, 255, 100, 110, 120, 255, 130, 140, 150, 255, 160, 170, 180, 255};

}  // namespace

D8_EXTRA_TEST(Sq12InteropTiffWriteDecoded) {
  struct Case {
    int w, h;
    const char* what;
  };
  const Case cases[] = {{1, 1, "1 x 1"}, {3, 2, "3 x 2"}, {300, 2, "300 x 2"}, {2, 300, "2 x 300"}, {70000, 1, "70000 x 1 (LONG values above 65535)"}};
  for (const Case& c : cases) {
    Bytes rgb(static_cast<size_t>(c.w) * c.h * 3);
    uint32_t s = static_cast<uint32_t>(c.w * 17 + c.h);
    for (auto& b : rgb) { s = s * 1664525u + 1013904223u; b = static_cast<unsigned char>(s >> 24); }
    Bytes out;
    std::string err;
    const std::string tag = std::string(" for ") + c.what;
    d8test::Check(app::EncodeTiff(c.w, c.h, rgb, out, err), ("tiff: the image is written" + tag).c_str());
    const size_t total = 180 + static_cast<size_t>(c.w) * c.h * 3;
    d8test::Check(out.size() == total, ("tiff w2: the file is 180 + 3 w h bytes" + tag).c_str());
    if (out.size() != total) continue;
    auto le16 = [&](size_t at) { return static_cast<unsigned>(out[at]) | (static_cast<unsigned>(out[at + 1]) << 8); };
    auto le32 = [&](size_t at) { return static_cast<uint32_t>(le16(at)) | (static_cast<uint32_t>(le16(at + 2)) << 16); };
    d8test::Check(out[0] == 'I' && out[1] == 'I' && le16(2) == 42 && le32(4) == 8, ("tiff w1: header II, 42, IFD at 8" + tag).c_str());
    d8test::Check(le16(8) == 12, ("tiff w1: 12 directory entries" + tag).c_str());
    struct E {
      unsigned tag, type;
      uint32_t count, value;
    };
    const uint32_t wh3 = static_cast<uint32_t>(c.w * c.h * 3);
    const E want[12] = {{256, 4, 1, static_cast<uint32_t>(c.w)}, {257, 4, 1, static_cast<uint32_t>(c.h)}, {258, 3, 3, 158}, {259, 3, 1, 1}, {262, 3, 1, 2}, {273, 4, 1, 180},
                        {277, 3, 1, 3}, {278, 4, 1, static_cast<uint32_t>(c.h)}, {279, 4, 1, wh3}, {282, 5, 1, 164}, {283, 5, 1, 172}, {296, 3, 1, 2}};
    bool entries = true, inline_ok = true;
    for (size_t i = 0; i < 12; ++i) {
      const size_t e = 10 + i * 12;
      entries = entries && le16(e) == want[i].tag && le16(e + 2) == want[i].type && le32(e + 4) == want[i].count;
      if (want[i].type == 3 && want[i].count == 1) {
        entries = entries && le16(e + 8) == want[i].value;
        inline_ok = inline_ok && le16(e + 10) == 0;
      } else {
        entries = entries && le32(e + 8) == want[i].value;
      }
    }
    d8test::Check(entries, ("tiff w1: the 12 entries are exactly the baseline list in tag order" + tag).c_str());
    d8test::Check(inline_ok && le32(10 + 12 * 12) == 0, ("tiff w1: SHORT values leave the last two bytes zero and there is no next IFD" + tag).c_str());
    d8test::Check(le16(158) == 8 && le16(160) == 8 && le16(162) == 8, ("tiff w2: BitsPerSample at 158 is 8 8 8" + tag).c_str());
    d8test::Check(le32(164) == 72 && le32(168) == 1 && le32(172) == 72 && le32(176) == 1, ("tiff w2: both resolutions are 72/1" + tag).c_str());
    d8test::Check(std::equal(rgb.begin(), rgb.end(), out.begin() + 180), ("tiff w2: the pixels from byte 180 are the input RGB bytes" + tag).c_str());
    Bytes again;
    d8test::Check(app::EncodeTiff(c.w, c.h, rgb, again, err) && again == out, ("tiff w3: the same input gives the same bytes" + tag).c_str());
    Bytes dirty = {1, 2, 3};
    d8test::Check(app::EncodeTiff(c.w, c.h, rgb, dirty, err) && dirty == out, ("tiff w3: an output vector that already holds bytes is replaced, not appended to" + tag).c_str());
    Bytes want_rgba;
    for (size_t i = 0; i < static_cast<size_t>(c.w) * c.h; ++i) { want_rgba.push_back(rgb[i * 3]); want_rgba.push_back(rgb[i * 3 + 1]); want_rgba.push_back(rgb[i * 3 + 2]); want_rgba.push_back(255); }
    app::Image img;
    d8test::Check(Dec(out, img, err) && Is(img, c.w, c.h, want_rgba), ("tiff w4: DecodeTiff reads the written bytes back as the input with alpha 255" + tag).c_str());
    const std::string path = TempPath("sq12_tiff.tif");
    sq8i::WriteFileBytes(path, std::string(out.begin(), out.end()));
    app::Image img2;
    d8test::Check(app::LoadImageTiff(path, img2, err) && Is(img2, c.w, c.h, want_rgba), ("tiff w4: LoadImageTiff reads the file back" + tag).c_str());
    std::remove(path.c_str());
  }
  Bytes keep = {7, 7};
  std::string err;
  d8test::Check(!app::EncodeTiff(0, 2, Bytes(12), keep, err) && !err.empty() && keep.size() == 2, "tiff w3: a width of 0 is refused and the output untouched");
  err.clear();
  d8test::Check(!app::EncodeTiff(2, 0, Bytes(12), keep, err) && !err.empty(), "tiff w3: a height of 0 is refused");
  err.clear();
  d8test::Check(!app::EncodeTiff(2, 2, Bytes(11), keep, err) && !err.empty(), "tiff w3: a buffer of 11 bytes for 2 x 2 x 3 is refused");
  d8test::Check(app::EncodeTiff(2, 2, Bytes(12, 1), keep, err), "tiff w3: exactly 12 bytes are accepted (negative control)");
}

D8_EXTRA_TEST(Sq12InteropTiffReadVariants) {
  auto check = [&](const Spec& s, int w, int h, const Bytes& want, const char* what) {
    app::Image img;
    std::string err;
    const bool ok = Dec(Make(s), img, err);
    if (!ok) std::fprintf(stderr, "tiff read %s: %s\n", what, err.c_str());
    d8test::Check(ok && Is(img, w, h, want), what);
  };
  Spec le;
  le.data = kRgb;
  check(le, 3, 2, kRgba, "tiff read: little endian RGB, one strip, chunky, uncompressed");
  Spec be = le;
  be.le = false;
  check(be, 3, 2, kRgba, "tiff read: the same picture in big endian byte order (MM)");
  Spec shorts = le;
  shorts.dim_type = 3;
  shorts.off_type = 3;
  check(shorts, 3, 2, kRgba, "tiff read: ImageWidth, StripOffsets and StripByteCounts written as SHORT");
  Spec bytes_dim = le;
  bytes_dim.dim_type = 1;  // ImageWidth and ImageLength as BYTE (a reader takes any integer type of 1, 2 or 4 bytes)
  check(bytes_dim, 3, 2, kRgba, "tiff read: ImageWidth and ImageLength written as BYTE fields are read");
  Spec shorts_be = shorts;
  shorts_be.le = false;
  check(shorts_be, 3, 2, kRgba, "tiff read: the same SHORT fields in big endian");
  Spec norps = le;
  norps.rps = false;
  check(norps, 3, 2, kRgba, "tiff read: no RowsPerStrip means one strip for the whole image");
  Spec gray_black;
  gray_black.w = 4; gray_black.h = 1; gray_black.spp = 1; gray_black.photo = 1; gray_black.bits_by_offset = false;
  gray_black.data = {0, 64, 128, 255};
  check(gray_black, 4, 1, Bytes{0, 0, 0, 255, 64, 64, 64, 255, 128, 128, 128, 255, 255, 255, 255, 255}, "tiff read: gray, black is zero (photometric 1), BitsPerSample with one value");
  Spec gray_white = gray_black;
  gray_white.photo = 0;
  check(gray_white, 4, 1, Bytes{255, 255, 255, 255, 191, 191, 191, 255, 127, 127, 127, 255, 0, 0, 0, 255}, "tiff read: gray, white is zero (photometric 0): 255 - v");
  Spec rgba;
  rgba.w = 2; rgba.h = 1; rgba.spp = 4;
  rgba.data = {1, 2, 3, 4, 250, 251, 252, 0};
  check(rgba, 2, 1, Bytes{1, 2, 3, 4, 250, 251, 252, 0}, "tiff read: four samples (RGB + alpha) keep the alpha 4 and 0");
  // three strips of 2, 2 and 1 rows stored in reverse order in the file
  {
    Spec s;
    s.w = 2; s.h = 5; s.rows_per_strip = 2;
    const Bytes px = {1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 5, 6, 6, 6, 7, 7, 7, 8, 8, 8, 9, 9, 9, 10, 10, 10};
    // rows: r0 = px[0..6), r1 = [6..12), r2 = [12..18), r3 = [18..24), r4 = [24..30); strips: rows 0-1, rows 2-3, row 4. File order: strip 2, strip 1, strip 0.
    Bytes data(px.begin() + 24, px.end());
    data.insert(data.end(), px.begin() + 12, px.begin() + 24);
    data.insert(data.end(), px.begin(), px.begin() + 12);
    s.data = data;
    s.strip_sizes = {6, 12, 12};  // sizes in file order: [row 4][rows 2-3][rows 0-1]
    // Make() lays the strips out in the order given, so StripOffsets lists them in file order; the loader needs them in strip order: swap via extra fields.
    Field offs = {273, 4, {8 + 6 + 12, 8 + 6, 8}};
    Field cnts = {279, 4, {12, 12, 6}};
    s.extra = {offs, cnts};
    Bytes want;
    for (size_t i = 0; i < 10; ++i) { want.push_back(px[i * 3]); want.push_back(px[i * 3 + 1]); want.push_back(px[i * 3 + 2]); want.push_back(255); }
    check(s, 2, 5, want, "tiff read: five rows in three strips (2, 2, 1 rows) by offset array, stored in reverse order in the file");
    Spec sb = s;
    sb.le = false;
    check(sb, 2, 5, want, "tiff read: the same three strips in big endian");
  }
  // PackBits: 5 x 2 gray: row 1: run of 5 x 7 = FC 07 (-4 -> 5 copies); row 2: literal 3 (02 a b c) + no-op 80 + literal 2 (01 d e)
  {
    Spec s;
    s.w = 5; s.h = 2; s.spp = 1; s.photo = 1; s.comp = 32773; s.bits_by_offset = false; s.rows_per_strip = 2;
    s.data = {0xFC, 7, 0x02, 10, 20, 30, 0x80, 0x01, 40, 50};
    check(s, 5, 2, Bytes{7, 7, 7, 255, 7, 7, 7, 255, 7, 7, 7, 255, 7, 7, 7, 255, 7, 7, 7, 255, 10, 10, 10, 255, 20, 20, 20, 255, 30, 30, 30, 255, 40, 40, 40, 255, 50, 50, 50, 255},
          "tiff read: PackBits with a run of 5 (0xFC), a literal of 3, a no-op byte 0x80 and a literal of 2");
    Spec sb = s;
    sb.le = false;
    check(sb, 5, 2, Bytes{7, 7, 7, 255, 7, 7, 7, 255, 7, 7, 7, 255, 7, 7, 7, 255, 7, 7, 7, 255, 10, 10, 10, 255, 20, 20, 20, 255, 30, 30, 30, 255, 40, 40, 40, 255, 50, 50, 50, 255},
          "tiff read: the same PackBits strip in big endian");
  }
  // unknown tags
  {
    Spec s = le;
    s.extra = {{305, 2, {'D', 'i', 'n', 'o', ' ', '8', 0}}, {33432, 2, {'(', 'c', ')', 0}}, {50000, 4, {1, 2, 3}}};
    check(s, 3, 2, kRgba, "tiff read: unknown tags (Software, Copyright, a private LONG array) are ignored");
  }
}

D8_EXTRA_TEST(Sq12InteropTiffRefusals) {
  Spec base;
  base.data = kRgb;
  {
    app::Image img;
    std::string err;
    d8test::Check(Dec(Make(base), img, err) && Is(img, 3, 2, kRgba), "tiff f1: the plain 3 x 2 file loads (negative control for every refusal)");
  }
  auto bad = [&](const Bytes& f, const char* what) {
    app::Image img;
    std::string err;
    d8test::Check(!Dec(f, img, err) && !err.empty(), what);
  };
  auto with = [&](const Field& f) {
    Spec s = base;
    s.extra = {f};
    return Make(s);
  };
  { Bytes f = Make(base); f[0] = 'X'; bad(f, "tiff f1: header letters XX are refused"); }
  { Bytes f = Make(base); f.resize(7); bad(f, "tiff f1: a file shorter than the 8-byte header is refused"); }
  bad(BuildTiff(true, {{256, 4, {3}}}, kRgb, 43), "tiff f1: version 43 (BigTIFF) is refused");
  { Bytes f = Make(base); f.resize(f.size() - 100); bad(f, "tiff f1: a file cut inside the directory is refused"); }
  bad(BuildTiff(true, {{256, 4, {3}}}, kRgb, 42, 100000), "tiff f1: an IFD offset beyond the file is refused");
  { bad(BuildTiff(true, {{257, 4, {2}}, {259, 3, {1}}, {262, 3, {2}}, {277, 3, {3}}, {258, 3, {8, 8, 8}}, {273, 4, {8}}, {279, 4, {18}}}, kRgb), "tiff f1: no ImageWidth is refused"); }
  bad(with({256, 4, {0}}), "tiff f1: ImageWidth 0 is refused");
  bad(with({256, 5, {3, 1}}), "tiff f1: ImageWidth as a RATIONAL field is refused");
  bad(with({257, 4, {0}}), "tiff f1: ImageLength 0 is refused");
  bad(with({259, 3, {5}}), "tiff f1: compression 5 (LZW) is refused");
  bad(with({262, 3, {3}}), "tiff f1: photometric 3 (palette) is refused");
  bad(with({277, 3, {2}}), "tiff f1: 2 samples per pixel is refused");
  bad(with({258, 3, {16, 16, 16}}), "tiff f1: 16 bits per sample are refused");
  bad(with({258, 3, {8, 8, 4}}), "tiff f1: bits per sample 8 8 4 are refused");
  bad(with({284, 3, {2}}), "tiff f1: planar configuration 2 is refused");
  bad(with({317, 3, {2}}), "tiff f1: predictor 2 is refused");
  bad(with({274, 3, {3}}), "tiff f1: orientation 3 is refused");
  { Spec s = base; s.extra = {{274, 3, {1}}}; app::Image img; std::string err; d8test::Check(Dec(Make(s), img, err), "tiff f1: orientation 1 is accepted (negative control)"); }
  bad(with({322, 4, {16}}), "tiff f1: a TileWidth tag (tiled image) is refused");
  bad(with({273, 4, {100000}}), "tiff f1: a strip offset beyond the file is refused");
  bad(with({279, 4, {17}}), "tiff f1: a strip of 17 bytes for 18 bytes of pixels is refused");
  { Spec s = base; s.extra = {{279, 4, {18}}}; app::Image img; std::string err; d8test::Check(Dec(Make(s), img, err), "tiff f1: a strip of exactly 18 bytes is accepted (negative control)"); }
  { Spec s = base; s.rows_per_strip = 1; bad(Make(s), "tiff f1: RowsPerStrip 1 with one strip for 2 rows is refused (strip count mismatch)"); }
  bad(with({278, 4, {0}}), "tiff f1: RowsPerStrip 0 is refused");
  {
    Spec s;
    s.w = 3; s.h = 1; s.spp = 1; s.photo = 1; s.comp = 32773; s.bits_by_offset = false;
    s.data = {0x01, 5, 6, 0x00, 9};
    app::Image img; std::string err;
    d8test::Check(Dec(Make(s), img, err) && Is(img, 3, 1, Bytes{5, 5, 5, 255, 6, 6, 6, 255, 9, 9, 9, 255}), "tiff f1: a PackBits strip of exactly 3 pixels is accepted (negative control)");
    Spec over = s;
    over.data = {0xFD, 5};  // 4 copies of 5 for a 3 pixel row
    bad(Make(over), "tiff f1: a PackBits run that passes the end of the row is refused");
    Spec lit = s;
    lit.data = {0x03, 1, 2, 3, 4};  // literal of 4 for 3 pixels
    bad(Make(lit), "tiff f1: a PackBits literal that passes the end of the row is refused");
    Spec shortd = s;
    shortd.data = {0x01, 5, 6};  // only 2 of 3 pixels
    bad(Make(shortd), "tiff f1: PackBits data that ends before the row is full is refused");
    Spec trunc = s;
    trunc.data = {0x02, 5, 6};  // literal of 3 but 2 bytes left
    bad(Make(trunc), "tiff f1: a PackBits literal that runs past the strip bytes is refused");
  }
  { app::Image img; std::string err; d8test::Check(!app::LoadImageTiff((std::filesystem::temp_directory_path() / "d8_missing_sq12.tif").string(), img, err) && !err.empty(), "tiff f1: a missing file fails with a message"); }
}

#endif  // DINO8_TEST_HAS_IMAGEIO
