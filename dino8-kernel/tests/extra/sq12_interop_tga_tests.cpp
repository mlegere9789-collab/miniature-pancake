// SQ12 interop squad: Truevision TGA files written and read by the app's image codec (dino8-app/src/render/ImageIO.cpp: EncodeTga, DecodeTga, LoadImageTga).
//
// Row D8-BLENDER-CENSUS-2314 (Targa image format) -> Sq12InteropTgaWriteDecoded, Sq12InteropTgaReadVariants, Sq12InteropTgaRefusals
//
// ORACLE. Truevision TGA File Format Specification 2.0: an 18-byte header (id length; colour map type 0 or 1; image type 1 colour-mapped, 2 true colour, 3
// monochrome, 9, 10, 11 the run-length coded forms of 1, 2, 3; colour map first entry (2 bytes), length (2 bytes), entry size in bits; x origin, y origin (2 bytes
// each); width, height (2 bytes each, little endian); bits per pixel; image descriptor: bits 0-3 alpha bits per pixel, bit 4 right-to-left, bit 5 top-to-bottom
// (clear = rows stored bottom first)), then the image id, the colour map, the pixels, and for 2.0 the 26-byte footer (extension area offset, developer directory offset,
// both 4 bytes, then "TRUEVISION-XFILE." and a NUL). True-colour pixels are b g r (a) bytes or 16-bit little-endian A1R5G5B5 (bit 15 alpha, then 5 bits each
// of r, g, b); a 5-bit value c is shown as 8 bits by (255 c + 15) div 31 (the rounded scale). Run-length packets: a byte whose bit 7 is set means a run of
// (byte & 127) + 1 copies of the one pixel that follows, otherwise (byte & 127) + 1 pixels follow literally; a packet may cross a row. The test builds files byte
// by byte from this description and compares the loader's result with the pixels it intended; the writer's file is compared byte by byte with the layout above.
//
// Clauses of Sq12InteropTgaWriteDecoded:
//  w1 the file is 18 + 3 w h + 26 bytes: header (0, 0, 2, zeros up to byte 12, width and height little endian, 24, 0x20), pixels as b g r top row first, footer 00 x 8
//     then "TRUEVISION-XFILE." and 0 (a width of 300 and of 1 are used so that the high width byte matters);
//  w2 widths and heights above 255 (300 x 2, 2 x 300) put the high byte in the right place;
//  w3 a width or height of 0 or 65536, a buffer shorter than width x height x 3: refused with a message and the output untouched; 65535 x 1 is accepted;
//  w4 the same input gives the same bytes; DecodeTga reads the written bytes back as the input with alpha 255, and LoadImageTga does the same from a file.
// Clauses of Sq12InteropTgaReadVariants: type 2 with the origin bits (bottom-left 0x00, top-left 0x20, right-to-left 0x30), 24-bit and 32-bit (alpha from the
// fourth byte when the descriptor says 8 alpha bits, opaque otherwise), 16-bit A1R5G5B5 (with and without an alpha bit), type 3 gray, run-length types 10 and 11
// with packets of both kinds and a run that crosses a row, an image id and a colour map skipped before the pixels, bytes after the pixels (the footer) ignored.
// Clauses of Sq12InteropTgaRefusals (each with the plain file as negative control): types 1, 9 and 7, colour map type 2, depth 15 for true colour, depth 24 for gray, a width
// or height of 0, a header of 17 bytes, pixel data one byte short, an RLE run that passes the last pixel, an RLE file that ends inside a packet, a missing file.
// ============================================================================================================================================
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

struct Tga {
  unsigned id_len = 0, cmap_type = 0, type = 2, cmap_len = 0, cmap_bits = 0, depth = 24, desc = 0;
  int w = 2, h = 2;
  Bytes body;  // everything after the id and the colour map
  Bytes id, cmap;
  Bytes trailer;
};

Bytes Build(const Tga& t) {
  Bytes f(18, 0);
  f[0] = static_cast<unsigned char>(t.id.size());
  f[1] = static_cast<unsigned char>(t.cmap_type);
  f[2] = static_cast<unsigned char>(t.type);
  f[5] = static_cast<unsigned char>(t.cmap_len & 0xFF);
  f[6] = static_cast<unsigned char>(t.cmap_len >> 8);
  f[7] = static_cast<unsigned char>(t.cmap_bits);
  f[12] = static_cast<unsigned char>(t.w & 0xFF); f[13] = static_cast<unsigned char>(t.w >> 8);
  f[14] = static_cast<unsigned char>(t.h & 0xFF); f[15] = static_cast<unsigned char>(t.h >> 8);
  f[16] = static_cast<unsigned char>(t.depth);
  f[17] = static_cast<unsigned char>(t.desc);
  f.insert(f.end(), t.id.begin(), t.id.end());
  f.insert(f.end(), t.cmap.begin(), t.cmap.end());
  f.insert(f.end(), t.body.begin(), t.body.end());
  f.insert(f.end(), t.trailer.begin(), t.trailer.end());
  return f;
}

bool Dec(const Bytes& f, app::Image& img, std::string& err) { return app::DecodeTga(f, img, err); }

// A 2 x 2 picture: top row (1,2,3) (4,5,6), bottom row (7,8,9) (10,11,12), as RGB; expected RGBA top-down.
const Bytes kTopDown = {1, 2, 3, 255, 4, 5, 6, 255, 7, 8, 9, 255, 10, 11, 12, 255};

bool Is(const app::Image& img, int w, int h, const Bytes& rgba) { return img.width == w && img.height == h && img.rgba == rgba; }

}  // namespace

D8_EXTRA_TEST(Sq12InteropTgaWriteDecoded) {
  struct Case {
    int w, h;
    const char* what;
  };
  const Case cases[] = {{1, 1, "1 x 1"}, {2, 3, "2 x 3"}, {300, 2, "300 x 2"}, {2, 300, "2 x 300"}};
  for (const Case& c : cases) {
    Bytes rgb(static_cast<size_t>(c.w) * c.h * 3);
    uint32_t s = static_cast<uint32_t>(c.w * 31 + c.h);
    for (auto& b : rgb) { s = s * 1664525u + 1013904223u; b = static_cast<unsigned char>(s >> 24); }
    Bytes out;
    std::string err;
    const std::string tag = std::string(" for ") + c.what;
    d8test::Check(app::EncodeTga(c.w, c.h, rgb, out, err), ("tga: the image is written" + tag).c_str());
    d8test::Check(out.size() == 18 + static_cast<size_t>(c.w) * c.h * 3 + 26, ("tga w1: 18 header bytes, 3 w h pixel bytes and 26 footer bytes" + tag).c_str());
    if (out.size() != 18 + static_cast<size_t>(c.w) * c.h * 3 + 26) continue;
    bool hdr = out[0] == 0 && out[1] == 0 && out[2] == 2 && out[16] == 24 && out[17] == 0x20;
    for (int i = 3; i < 12; ++i) hdr = hdr && out[static_cast<size_t>(i)] == 0;
    d8test::Check(hdr, ("tga w1: no id, no colour map, type 2, zero map fields and origin, 24 bits, descriptor 0x20" + tag).c_str());
    d8test::Check(out[12] == (c.w & 0xFF) && out[13] == (c.w >> 8) && out[14] == (c.h & 0xFF) && out[15] == (c.h >> 8), ("tga w2: width and height are 16-bit little endian" + tag).c_str());
    bool pix = true;
    for (size_t i = 0; i < static_cast<size_t>(c.w) * c.h; ++i) pix = pix && out[18 + i * 3] == rgb[i * 3 + 2] && out[18 + i * 3 + 1] == rgb[i * 3 + 1] && out[18 + i * 3 + 2] == rgb[i * 3];
    d8test::Check(pix, ("tga w1: the pixels are b g r in top-to-bottom order" + tag).c_str());
    const size_t f0 = out.size() - 26;
    bool foot = true;
    for (size_t i = 0; i < 8; ++i) foot = foot && out[f0 + i] == 0;
    const char sig[] = "TRUEVISION-XFILE.";
    for (size_t i = 0; i < 17; ++i) foot = foot && out[f0 + 8 + i] == static_cast<unsigned char>(sig[i]);
    foot = foot && out[f0 + 25] == 0;
    d8test::Check(foot, ("tga w1: the footer is 8 zero bytes, TRUEVISION-XFILE. and a NUL" + tag).c_str());
    Bytes again;
    d8test::Check(app::EncodeTga(c.w, c.h, rgb, again, err) && again == out, ("tga w4: the same input gives the same bytes" + tag).c_str());
    app::Image img;
    Bytes want;
    for (size_t i = 0; i < static_cast<size_t>(c.w) * c.h; ++i) { want.push_back(rgb[i * 3]); want.push_back(rgb[i * 3 + 1]); want.push_back(rgb[i * 3 + 2]); want.push_back(255); }
    d8test::Check(Dec(out, img, err) && Is(img, c.w, c.h, want), ("tga w4: DecodeTga reads the written bytes back as the input with alpha 255" + tag).c_str());
    const std::string path = TempPath("sq12_tga.tga");
    sq8i::WriteFileBytes(path, std::string(out.begin(), out.end()));
    app::Image img2;
    d8test::Check(app::LoadImageTga(path, img2, err) && Is(img2, c.w, c.h, want), ("tga w4: LoadImageTga reads the file back" + tag).c_str());
    std::remove(path.c_str());
  }
  // w3
  Bytes keep = {9, 9};
  std::string err;
  d8test::Check(!app::EncodeTga(0, 2, Bytes(12), keep, err) && !err.empty() && keep.size() == 2, "tga w3: a width of 0 is refused and the output untouched");
  err.clear();
  d8test::Check(!app::EncodeTga(2, 0, Bytes(12), keep, err) && !err.empty(), "tga w3: a height of 0 is refused");
  err.clear();
  d8test::Check(!app::EncodeTga(65536, 1, Bytes(65536 * 3), keep, err) && !err.empty() && keep.size() == 2, "tga w3: a width of 65536 is refused (16 bit field)");
  err.clear();
  d8test::Check(!app::EncodeTga(1, 65536, Bytes(65536 * 3), keep, err) && !err.empty(), "tga w3: a height of 65536 is refused");
  err.clear();
  d8test::Check(!app::EncodeTga(2, 2, Bytes(11), keep, err) && !err.empty(), "tga w3: a buffer of 11 bytes for 2 x 2 x 3 is refused");
  Bytes wide;
  d8test::Check(app::EncodeTga(65535, 1, Bytes(65535 * 3, 5), wide, err) && wide[12] == 0xFF && wide[13] == 0xFF, "tga w3: a width of 65535 is accepted (negative control)");
}

D8_EXTRA_TEST(Sq12InteropTgaReadVariants) {
  auto check = [&](const Tga& t, int w, int h, const Bytes& want, const char* what) {
    app::Image img;
    std::string err;
    const bool ok = Dec(Build(t), img, err);
    if (!ok) std::fprintf(stderr, "tga read %s: %s\n", what, err.c_str());
    d8test::Check(ok && Is(img, w, h, want), what);
  };
  // type 2, 24 bit; the rows as stored: bottom-left origin stores the bottom row first.
  Tga bl;  // bottom-left origin: stored order = bottom row (7,8,9)(10,11,12) then top row, each pixel b g r
  bl.body = {9, 8, 7, 12, 11, 10, 3, 2, 1, 6, 5, 4};
  check(bl, 2, 2, kTopDown, "tga read: 24 bit, descriptor 0 (bottom row stored first) gives the picture top down");
  Tga tl = bl;
  tl.desc = 0x20;
  tl.body = {3, 2, 1, 6, 5, 4, 9, 8, 7, 12, 11, 10};
  check(tl, 2, 2, kTopDown, "tga read: 24 bit, descriptor 0x20 (top row stored first)");
  Tga rl = tl;
  rl.desc = 0x30;  // top first and right to left: each stored row is mirrored
  rl.body = {6, 5, 4, 3, 2, 1, 12, 11, 10, 9, 8, 7};
  check(rl, 2, 2, kTopDown, "tga read: descriptor 0x30 (top first, right to left) mirrors each stored row");
  Tga br = bl;
  br.desc = 0x10;  // bottom first, right to left
  br.body = {12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1};
  check(br, 2, 2, kTopDown, "tga read: descriptor 0x10 (bottom first, right to left)");
  // 32 bit
  Tga a32;
  a32.depth = 32;
  a32.desc = 0x28;  // top-left, 8 alpha bits
  a32.body = {3, 2, 1, 40, 6, 5, 4, 0, 9, 8, 7, 255, 12, 11, 10, 128};
  check(a32, 2, 2, Bytes{1, 2, 3, 40, 4, 5, 6, 0, 7, 8, 9, 255, 10, 11, 12, 128}, "tga read: 32 bit with 8 alpha bits keeps the fourth byte as alpha");
  Tga n32 = a32;
  n32.desc = 0x20;  // no alpha bits declared: the fourth byte is not alpha
  check(n32, 2, 2, kTopDown, "tga read: 32 bit with 0 alpha bits in the descriptor is opaque");
  // 16 bit: 0x7C00 = r 31 -> (255,0,0); 0x83E0 = bit 15 + g 31 -> (0,255,0); 0x0010 = b 16 -> 132 (16 * 255 + 15) / 31 = 132; 0x03E0 g 31
  Tga p16;
  p16.w = 5; p16.h = 1; p16.depth = 16; p16.desc = 0x21;  // top-left, 1 alpha bit
  p16.body = {0x00, 0x7C, 0xE0, 0x83, 0x10, 0x00, 0x00, 0x00, 0x94, 0x52};  // the fifth pixel is r = g = b = 20: (20 * 255 + 15) div 31 = 165 exactly
  check(p16, 5, 1, Bytes{255, 0, 0, 0, 0, 255, 0, 255, 0, 0, 132, 0, 0, 0, 0, 0, 165, 165, 165, 0},
        "tga read: 16 bit A1R5G5B5 with 1 alpha bit: bit 15 is alpha, 31 -> 255, 16 -> 132, 20 -> 165 in each of r, g, b");
  Tga q16 = p16;
  q16.desc = 0x20;
  check(q16, 5, 1, Bytes{255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 132, 255, 0, 0, 0, 255, 165, 165, 165, 255}, "tga read: 16 bit without alpha bits is opaque");
  // gray
  Tga g;
  g.w = 3; g.h = 1; g.type = 3; g.depth = 8; g.desc = 0x20;
  g.body = {0, 128, 255};
  check(g, 3, 1, Bytes{0, 0, 0, 255, 128, 128, 128, 255, 255, 255, 255, 255}, "tga read: type 3 gray 8 bit");
  // RLE gray: run of 3 x 7, literal 2 pixels 1 2
  Tga rg;
  rg.w = 5; rg.h = 1; rg.type = 11; rg.depth = 8; rg.desc = 0x20;
  rg.body = {0x82, 7, 0x01, 1, 2};
  check(rg, 5, 1, Bytes{7, 7, 7, 255, 7, 7, 7, 255, 7, 7, 7, 255, 1, 1, 1, 255, 2, 2, 2, 255}, "tga read: type 11 gray, a run of 3 and a raw packet of 2");
  // RLE true colour with a run crossing the row: w=3 h=2: run of 4 (red) , raw 2 pixels (green, blue)
  Tga rc;
  rc.w = 3; rc.h = 2; rc.type = 10; rc.depth = 24; rc.desc = 0x20;
  rc.body = {0x83, 0, 0, 255, 0x01, 0, 255, 0, 255, 0, 0};
  check(rc, 3, 2, Bytes{255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255}, "tga read: type 10, a run of 4 red pixels across the row end, then a raw packet green, blue");
  // RLE true colour, a run of 1 and top/bottom origin
  Tga rb;
  rb.w = 1; rb.h = 2; rb.type = 10; rb.depth = 24; rb.desc = 0;  // bottom first
  rb.body = {0x80, 1, 2, 3, 0x80, 4, 5, 6};
  check(rb, 1, 2, Bytes{6, 5, 4, 255, 3, 2, 1, 255}, "tga read: type 10 with the bottom-left origin: the first packet is the bottom row");
  // id and colour map skipped
  Tga idm = tl;
  idm.id = {'a', 'b', 'c', 'd', 'e'};
  idm.cmap_type = 1;
  idm.cmap_len = 2;
  idm.cmap_bits = 24;
  idm.cmap = {1, 1, 1, 2, 2, 2};
  check(idm, 2, 2, kTopDown, "tga read: a 5 byte id and a colour map of 2 24-bit entries before the pixels are skipped");
  // trailer ignored
  Tga tr = tl;
  tr.trailer = Bytes(26, 0x55);
  check(tr, 2, 2, kTopDown, "tga read: bytes after the pixels (the footer) are ignored");
}

D8_EXTRA_TEST(Sq12InteropTgaRefusals) {
  Tga base;
  base.desc = 0x20;
  base.body = {3, 2, 1, 6, 5, 4, 9, 8, 7, 12, 11, 10};
  {
    app::Image img;
    std::string err;
    d8test::Check(Dec(Build(base), img, err) && Is(img, 2, 2, kTopDown), "tga f1: the plain 2 x 2 file loads (negative control for every refusal)");
  }
  auto bad = [&](const Bytes& f, const char* what) {
    app::Image img;
    std::string err;
    d8test::Check(!Dec(f, img, err) && !err.empty(), what);
  };
  { Tga t = base; t.type = 1; t.cmap_type = 1; t.cmap_len = 1; t.cmap_bits = 24; t.cmap = {0, 0, 0}; t.depth = 8; t.body = {0, 0, 0, 0}; bad(Build(t), "tga f1: image type 1 (colour mapped) is refused"); }
  { Tga t = base; t.type = 9; t.depth = 8; t.body = {0x83, 0}; bad(Build(t), "tga f1: image type 9 (colour mapped, run length) is refused"); }
  { Tga t = base; t.type = 7; bad(Build(t), "tga f1: image type 7 is refused"); }
  { Tga t = base; t.cmap_type = 2; bad(Build(t), "tga f1: colour map type 2 is refused"); }
  { Tga t = base; t.depth = 15; bad(Build(t), "tga f1: true colour with 15 bits is refused"); }
  { Tga t = base; t.type = 3; t.depth = 24; bad(Build(t), "tga f1: gray with 24 bits is refused"); }
  { Tga t = base; t.w = 0; bad(Build(t), "tga f1: a width of 0 is refused"); }
  { Tga t = base; t.h = 0; bad(Build(t), "tga f1: a height of 0 is refused"); }
  { Bytes f = Build(base); f.resize(17); bad(f, "tga f1: a header of 17 bytes is refused"); }
  { Tga t = base; t.body.pop_back(); bad(Build(t), "tga f1: pixel data one byte short is refused"); }
  { Tga t = base; t.id = {1, 2, 3}; Bytes f = Build(t); f.resize(19); bad(f, "tga f1: an id longer than the file is refused"); }
  { Tga t = base; t.type = 10; t.desc = 0x20; t.body = {0x84, 1, 2, 3}; bad(Build(t), "tga f1: a run of 5 pixels in a 4 pixel image is refused"); }
  { Tga t = base; t.type = 10; t.body = {0x03, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}; bad(Build(t), "tga f1: a raw packet one pixel short (4 pixels announced, 11 bytes) is refused"); }
  { Tga t = base; t.type = 10; t.body = {0x83}; bad(Build(t), "tga f1: a run packet without its pixel is refused"); }
  { Tga t = base; t.type = 10; t.body = {0x81, 1, 2, 3}; bad(Build(t), "tga f1: an RLE file that ends after 2 of 4 pixels is refused"); }
  { Tga t = base; t.type = 10; t.body = {0x83, 1, 2, 3}; app::Image img; std::string err; d8test::Check(Dec(Build(t), img, err), "tga f1: a run of 4 in a 4 pixel image is accepted (negative control)"); }
  { app::Image img; std::string err; d8test::Check(!app::LoadImageTga((std::filesystem::temp_directory_path() / "d8_missing_sq12.tga").string(), img, err) && !err.empty(), "tga f1: a missing file fails with a message"); }
}

#endif  // DINO8_TEST_HAS_IMAGEIO
