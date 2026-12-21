// SQ16 interop squad: Radiance picture files (.hdr, RGBE), dino8-kernel/include/dino8/kernel/radiance_hdr.h: EncodeRadianceHdr, DecodeRadianceHdr, SaveRadianceHdr,
// LoadRadianceHdr, FloatToRgbe, RgbeToFloat.
//
// Row D8-BLENDER-CENSUS-2309 (Radiance HDR high dynamic range image) -> Sq16InteropHdrWriteDecoded, Sq16InteropHdrReadForeignAndRefusals
//
// ORACLE. The published Radiance picture format (Greg Ward, "Real Pixels", Graphics Gems II 1991; the Radiance file format notes). A picture file is a header
// of text lines (`#?RADIANCE`, then lines such as `FORMAT=32-bit_rle_rgbe`, comments, `EXPOSURE=...`), an empty line, the resolution line `-Y h +X w`, and
// the pixels. A pixel is four bytes (R, G, B mantissas, E exponent): for max(r, g, b) = m = f * 2^e, 0.5 <= f < 1, the bytes are floor(256 f c / m) per channel
// and e + 128 (m < 1e-32 gives all zero bytes); a byte quadruple decodes to c = byte * 2^(E - 136) (E = 0 gives black). Worked values (by hand, from those
// rules, before reading any output of the codec):
//   (1, 1, 1):          m = 1 = 0.5 * 2^1, 256 f / m = 128               -> 128 128 128 129
//   (0.5, 0.25, 0.125): m = 0.5 = 0.5 * 2^0, 256 f / m = 256             -> 128 64 32 128
//   (3, 1.5, 0.75):     m = 3 = 0.75 * 2^2, 256 f / m = 64               -> 192 96 48 130
//   (100, 0, 0):        m = 100 = 0.78125 * 2^7, 256 f / m = 2           -> 200 0 0 135
//   (0, 0, 0) and (1e-40, 0, 0)                                          -> 0 0 0 0
//   (0.3, 0.7, 0.01):   m = 0.7 = 0.7 * 2^0, 256 f / m = 256 (floor of 76.8, 179.2, 2.56) -> 76 179 2 128
// Run-length scanlines (width 8..32767): 2 2 hi lo, then the four channels each as packets: count > 128 then one byte = a run of count - 128 equal bytes;
// count 1..128 then that many literal bytes. Their decoder is written in this file; the codec's reader is only used where the clause says "reads".
//
// Clauses (w = writing, r = reading):
//  w1 the file starts `#?RADIANCE\n`, holds the line `FORMAT=32-bit_rle_rgbe`, an empty line and then `-Y <h> +X <w>\n`, directly followed by the pixel data;
//  w2 the worked pixels above give exactly the listed bytes (width 5, flat: 4 bytes per pixel, no scanline header), rows top to bottom;
//  w3 widths below 8 and 32768 and above are flat, widths 8 and 32767 are run-length encoded (the scanline starts 2 2 hi lo); decoding the packets with the
//     test's own decoder gives the same four bytes per pixel as the flat conversion of the same pixels;
//  w4 packets: a scanline of 16 equal pixels is one run packet per channel (4 + 4 * 2 = 12 bytes); eight different values per channel are one literal
//     packet per channel (4 + 4 * 9 = 36 bytes); a run of exactly 3 equal bytes stays literal, a run of 4 is a run packet, a run of 130 equal bytes is a run
//     of 127 plus literals (never a count byte above 255); 300 literal bytes are packets of 128, 128 and 44;
//  w5 negative components are written as 0, the output is the same for the same input, an empty image, a buffer of the wrong size, NaN, infinity and
//     2^127 are refused with a message and nothing is produced; 2^126 is written;
//  w6 decoding a written file gives back every pixel as the decoder of the specification gives it (byte * 2^(E - 136)), and each component is within
//     max(r, g, b) / 128 of the original (the mantissa is 8 bits); (1, 1, 1), (0.5, 0.25, 0.125) and (3, 1.5, 0.75) come back exactly; Save and Load through
//     a file give the same; a missing path and an unwritable path are refused;
//  r1 foreign files read: `#?RGBE` first line, comment and EXPOSURE lines, the old header without FORMAT, flat scanlines at a width of 8 or more (a scanline whose
//     first bytes are not 2 2), a pixel line of the run-length form made by hand with a mix of runs and literals;
//  r2 refusals: no `#?` line, an empty file, FORMAT=32-bit_rle_xyze, no empty line, no resolution line, the orientations `+Y h +X w`, `-Y h -X w` and `+Y h -X w`,
//     height or width 0 or negative, text after the width, truncated pixel data (flat and run-length), a scanline header that names another width,
//     a run beyond the scanline, an empty literal packet, a literal packet beyond the scanline, the old run-length form (1 1 1 n); the output image is not
//     changed by a refused file.
// ============================================================================================================================================
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <unistd.h>

#include "dino8/kernel/radiance_hdr.h"
#include "test_registry.h"

namespace {

using dino8::kernel::DecodeRadianceHdr;
using dino8::kernel::EncodeRadianceHdr;
using dino8::kernel::HdrImage;
using dino8::kernel::Result;

using Bytes = std::vector<unsigned char>;

HdrImage Img(int w, int h, const std::vector<float>& rgb) {
  HdrImage i;
  i.width = w;
  i.height = h;
  i.rgb = rgb;
  return i;
}

std::string TempPath(const char* leaf) { return "/tmp/d8_sq16_hdr_" + std::to_string(static_cast<long>(getpid())) + "_" + leaf; }

// The header written by the codec up to and including the resolution line; returns the offset of the first pixel byte or npos.
size_t PixelStart(const std::string& s, int w, int h) {
  const std::string head = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y " + std::to_string(h) + " +X " + std::to_string(w) + "\n";
  return s.compare(0, head.size(), head) == 0 ? head.size() : std::string::npos;
}

// The specification's pixel to bytes, written for the test (frexp-free for the exponent: it counts powers of two).
void SpecRgbe(float r, float g, float b, unsigned char out[4]) {
  r = r < 0 ? 0 : r;
  g = g < 0 ? 0 : g;
  b = b < 0 ? 0 : b;
  double m = r;
  if (g > m) m = g;
  if (b > m) m = b;
  if (m < 1e-32) {
    out[0] = out[1] = out[2] = out[3] = 0;
    return;
  }
  int e = 0;
  double f = m;
  while (f >= 1.0) { f /= 2; ++e; }
  while (f < 0.5) { f *= 2; --e; }
  const double k = 256.0 * f / m;
  out[0] = static_cast<unsigned char>(std::floor(r * k));
  out[1] = static_cast<unsigned char>(std::floor(g * k));
  out[2] = static_cast<unsigned char>(std::floor(b * k));
  out[3] = static_cast<unsigned char>(e + 128);
}

// The test's own decoder of the pixel data: width w, height h, from byte offset `at`; returns false for a malformed packet stream. Bytes: 4 per pixel.
bool SpecPixels(const std::string& s, size_t at, int w, int h, Bytes& out) {
  out.assign(static_cast<size_t>(w) * h * 4, 0);
  for (int y = 0; y < h; ++y) {
    auto u = [&](size_t i) { return static_cast<unsigned char>(s[i]); };
    if (at + 4 > s.size()) return false;
    if (w >= 8 && w <= 32767 && u(at) == 2 && u(at + 1) == 2) {
      if (((u(at + 2) << 8) | u(at + 3)) != w) return false;
      at += 4;
      for (int c = 0; c < 4; ++c) {
        int x = 0;
        while (x < w) {
          if (at >= s.size()) return false;
          int n = u(at++);
          if (n > 128) {
            n -= 128;
            if (at >= s.size() || x + n > w) return false;
            const unsigned char v = u(at++);
            for (int k = 0; k < n; ++k) out[(static_cast<size_t>(y) * w + x++) * 4 + c] = v;
          } else {
            if (n == 0 || x + n > w || at + n > s.size()) return false;
            for (int k = 0; k < n; ++k) out[(static_cast<size_t>(y) * w + x++) * 4 + c] = u(at++);
          }
        }
      }
    } else {
      if (at + static_cast<size_t>(w) * 4 > s.size()) return false;
      for (int x = 0; x < w * 4; ++x) out[static_cast<size_t>(y) * w * 4 + x] = u(at + x);
      at += static_cast<size_t>(w) * 4;
    }
  }
  return at == s.size();
}

// Packets of one channel as (is_run, count) pairs, for the packet clauses: decodes the single scanline `pixel bytes` of a 1-row image at offset `at`.
std::vector<std::pair<bool, int>> Packets(const std::string& s, size_t at, int w, int channel) {
  std::vector<std::pair<bool, int>> out;
  at += 4;
  for (int c = 0; c <= channel; ++c) {
    out.clear();
    int x = 0;
    while (x < w) {
      int n = static_cast<unsigned char>(s[at++]);
      if (n > 128) {
        n -= 128;
        ++at;
        out.push_back({true, n});
      } else {
        at += n;
        out.push_back({false, n});
      }
      x += n;
    }
  }
  return out;
}

bool Writes(const HdrImage& img, std::string& s) { return EncodeRadianceHdr(img, s); }

std::vector<float> Gray(int n, float v) { return std::vector<float>(static_cast<size_t>(n) * 3, v); }

// A one-row image of w pixels whose channel c has the byte pattern given (red = bytes[x], green and blue 0, exponent from the largest red value): built
// through floats that map to the wanted red byte exactly: red mantissa b at E = 128 + 8 means value b / 256 (b in 128..255 with m = 0.5 .. 1).
// Simpler: pixels (v/256, 0, 0) with v in 128..255 give R = v, E = 128 (m = v/256 = f * 2^0 with f in [0.5, 1)).
HdrImage RedBytes(const std::vector<int>& red) {
  HdrImage i;
  i.width = static_cast<int>(red.size());
  i.height = 1;
  for (int v : red) {
    i.rgb.push_back(static_cast<float>(v) / 256.0f);
    i.rgb.push_back(0);
    i.rgb.push_back(0);
  }
  return i;
}

}  // namespace

D8_EXTRA_TEST(Sq16InteropHdrWriteDecoded) {
  using d8test::Check;
  // w1, w2: the worked pixels, flat (width 5).
  {
    const HdrImage img = Img(5, 1, {1, 1, 1, 0.5f, 0.25f, 0.125f, 3, 1.5f, 0.75f, 100, 0, 0, 1e-40f, 0, 0});
    std::string s;
    Check(Writes(img, s), "the worked image encodes");
    const size_t at = PixelStart(s, 5, 1);
    Check(at != std::string::npos, "w1: header = #?RADIANCE, FORMAT line, empty line, -Y 1 +X 5");
    const unsigned char want[20] = {128, 128, 128, 129, 128, 64, 32, 128, 192, 96, 48, 130, 200, 0, 0, 135, 0, 0, 0, 0};
    Check(at != std::string::npos && s.size() == at + 20 && std::memcmp(s.data() + at, want, 20) == 0, "w2: the five worked pixels give exactly the hand-derived bytes");
    std::string s2;
    Check(Writes(Img(1, 1, {0.3f, 0.7f, 0.01f}), s2), "(0.3, 0.7, 0.01) encodes");
    const size_t at2 = PixelStart(s2, 1, 1);
    const unsigned char want2[4] = {76, 179, 2, 128};
    Check(at2 != std::string::npos && s2.size() == at2 + 4 && std::memcmp(s2.data() + at2, want2, 4) == 0, "w2: (0.3, 0.7, 0.01) = 76 179 2 128");
    // tiny values: 2^-100 = 0.5 * 2^-99 -> 128 0 0 29; 2^-106 (about 1.2e-32, just above the 1e-32 limit) = 0.5 * 2^-105 -> 128 0 0 23;
    // 2^-107 (about 6.2e-33, below the limit) -> 0 0 0 0
    std::string s6;
    Check(Writes(Img(3, 1, {std::ldexp(1.0f, -100), 0, 0, std::ldexp(1.0f, -106), 0, 0, std::ldexp(1.0f, -107), 0, 0}), s6), "tiny values encode");
    const size_t at6 = PixelStart(s6, 3, 1);
    const unsigned char want6[12] = {128, 0, 0, 29, 128, 0, 0, 23, 0, 0, 0, 0};
    Check(at6 != std::string::npos && s6.size() == at6 + 12 && std::memcmp(s6.data() + at6, want6, 12) == 0, "w2: 2^-100 and 2^-106 are kept, 2^-107 (below 1e-32) is black");
    // rows top to bottom
    std::string s3;
    Check(Writes(Img(1, 2, {1, 1, 1, 0.5f, 0.25f, 0.125f}), s3), "two rows encode");
    const size_t at3 = PixelStart(s3, 1, 2);
    const unsigned char want3[8] = {128, 128, 128, 129, 128, 64, 32, 128};
    Check(at3 != std::string::npos && s3.size() == at3 + 8 && std::memcmp(s3.data() + at3, want3, 8) == 0, "w2: the first row of the buffer is the first row of the file");
    // a black pixel under a bright one: the row buffer of an earlier row never leaks into a later one
    std::string s7;
    Check(Writes(Img(1, 3, {1, 1, 1, 0, 0, 0, 0.5f, 0.25f, 0.125f}), s7), "three rows encode");
    const size_t at7 = PixelStart(s7, 1, 3);
    const unsigned char want7[12] = {128, 128, 128, 129, 0, 0, 0, 0, 128, 64, 32, 128};
    Check(at7 != std::string::npos && s7.size() == at7 + 12 && std::memcmp(s7.data() + at7, want7, 12) == 0, "w2: (1, 1, 1), (0, 0, 0), (0.5, 0.25, 0.125) in three rows: black stays 0 0 0 0");
    // the byte level conversion in both directions
    {
      unsigned char px[4] = {7, 7, 7, 7};
      dino8::kernel::FloatToRgbe(0, 0, 0, px);
      Check(px[0] == 0 && px[1] == 0 && px[2] == 0 && px[3] == 0, "w2: FloatToRgbe writes all four bytes for black");
      float f[3] = {9, 9, 9};
      const unsigned char dark[4] = {200, 100, 50, 0};
      dino8::kernel::RgbeToFloat(dark, f);
      Check(f[0] == 0 && f[1] == 0 && f[2] == 0, "w6: RgbeToFloat writes all three components for E = 0");
      const unsigned char one[4] = {128, 64, 32, 129};
      dino8::kernel::RgbeToFloat(one, f);
      Check(f[0] == 1.0f && f[1] == 0.5f && f[2] == 0.25f, "w6: RgbeToFloat of 128 64 32 129 is (1, 0.5, 0.25)");
    }
    // w5: negative clamps to 0; same input same bytes.
    std::string s4, s5;
    Check(Writes(Img(1, 1, {-3, 1, -0.5f}), s4) && Writes(Img(1, 1, {-3, 1, -0.5f}), s5) && s4 == s5, "w5: the same input gives the same bytes");
    const size_t at4 = PixelStart(s4, 1, 1);
    const unsigned char want4[4] = {0, 128, 0, 129};
    Check(at4 != std::string::npos && std::memcmp(s4.data() + at4, want4, 4) == 0, "w5: negative components are written as 0 (-3, 1, -0.5 -> 0 128 0 129)");
  }
  // w3: flat below 8 and above 32767, run-length at 8 and 32767; both decode to the flat conversion.
  for (int w : {1, 7, 8, 9, 100, 32767, 32768}) {
    HdrImage img;
    img.width = w;
    img.height = 2;
    for (int y = 0; y < 2; ++y) {
      for (int x = 0; x < w; ++x) {
        img.rgb.push_back(static_cast<float>((x * 7 + y * 3) % 50) / 8.0f + 0.01f);
        img.rgb.push_back(static_cast<float>((x * 5) % 11) / 4.0f);
        img.rgb.push_back(static_cast<float>(y) * 0.5f + (x % 3 == 0 ? 2.0f : 0.0f));
      }
    }
    std::string s;
    const std::string tag = "width " + std::to_string(w) + ": ";
    Check(Writes(img, s), (tag + "encodes").c_str());
    const size_t at = PixelStart(s, w, 2);
    Check(at != std::string::npos, (tag + "header").c_str());
    const bool rle = w >= 8 && w <= 32767;
    if (at != std::string::npos) {
      const bool starts = static_cast<unsigned char>(s[at]) == 2 && static_cast<unsigned char>(s[at + 1]) == 2 && static_cast<unsigned char>(s[at + 2]) == (w >> 8) &&
                          static_cast<unsigned char>(s[at + 3]) == (w & 255);
      Check(rle == starts, (tag + (rle ? "the scanline starts 2 2 hi lo" : "flat scanlines")).c_str());
      Bytes got;
      Check(SpecPixels(s, at, w, 2, got), (tag + "the packets decode with the test's own decoder").c_str());
      bool same = got.size() == static_cast<size_t>(w) * 8;
      for (size_t p = 0; same && p < static_cast<size_t>(w) * 2; ++p) {
        unsigned char b[4];
        SpecRgbe(img.rgb[p * 3], img.rgb[p * 3 + 1], img.rgb[p * 3 + 2], b);
        same = std::memcmp(&got[p * 4], b, 4) == 0;
      }
      Check(same, (tag + "every pixel equals the specification's bytes (w3)").c_str());
    }
  }
  // w4: packet structure of one scanline.
  {
    std::string s;
    Check(Writes(Img(16, 1, Gray(16, 1.0f)), s), "16 equal pixels encode");
    size_t at = PixelStart(s, 16, 1);
    Check(at != std::string::npos && s.size() == at + 12, "w4: 16 equal pixels take 4 + 4 * 2 = 12 bytes");
    Check(at != std::string::npos && static_cast<unsigned char>(s[at + 4]) == 128 + 16 && static_cast<unsigned char>(s[at + 5]) == 128 &&
              static_cast<unsigned char>(s[at + 10]) == 128 + 16 && static_cast<unsigned char>(s[at + 11]) == 129,
          "w4: red is run 16 of 128, exponent is run 16 of 129");
    // eight different red values (green, blue 0 -> run of 8 zeros? no: 8 equal bytes make a run); use distinct values in all three channels
    HdrImage d;
    d.width = 8;
    d.height = 1;
    for (int x = 0; x < 8; ++x) {
      // red x*0.1+0.5 .. and green, blue distinct too, same exponent byte only if max stays within [0.5, 1): use values in [0.5, 1) for the maximum channel
      d.rgb.push_back(0.50f + 0.05f * static_cast<float>(x));
      d.rgb.push_back(0.51f + 0.04f * static_cast<float>(x));
      d.rgb.push_back(0.52f + 0.03f * static_cast<float>(x));
    }
    std::string t;
    Check(Writes(d, t), "eight distinct pixels encode");
    at = PixelStart(t, 8, 1);
    // exponent byte is 128 for all (max < 1, >= 0.5): that channel is one run of 8; the other three are one literal packet each: 4 + 3 * 9 + 2 = 33
    Check(at != std::string::npos && t.size() == at + 4 + 3 * 9 + 2, "w4: three literal packets of 8 and one run of 8 for the equal exponent bytes (33 bytes)");
    if (at != std::string::npos) {
      const auto pr = Packets(t, at, 8, 0);
      const auto pe = Packets(t, at, 8, 3);
      Check(pr.size() == 1 && !pr[0].first && pr[0].second == 8, "w4: red is one literal packet of 8");
      Check(pe.size() == 1 && pe[0].first && pe[0].second == 8, "w4: the exponent bytes are one run of 8");
    }
    // runs of 3 and 4 in the red channel: values v/256 with v in 128..255 give E = 128 and R = v.
    auto red_packets = [&](const std::vector<int>& red) {
      std::string u;
      Check(Writes(RedBytes(red), u), "a red pattern encodes");
      const size_t a = PixelStart(u, static_cast<int>(red.size()), 1);
      return a == std::string::npos ? std::vector<std::pair<bool, int>>() : Packets(u, a, static_cast<int>(red.size()), 0);
    };
    {
      // 3 equal bytes among others stay literal: 130 131 131 131 132 133 134 135 -> one literal of 8
      const auto p3 = red_packets({130, 131, 131, 131, 132, 133, 134, 135});
      Check(p3.size() == 1 && !p3[0].first && p3[0].second == 8, "w4: a run of 3 equal bytes stays literal");
      const auto p4 = red_packets({130, 131, 131, 131, 131, 132, 133, 134});
      Check(p4.size() == 3 && !p4[0].first && p4[0].second == 1 && p4[1].first && p4[1].second == 4 && !p4[2].first && p4[2].second == 3, "w4: a run of 4 is a run packet between literals (1, run 4, 3)");
      std::vector<int> big(130, 200);
      const auto p130 = red_packets(big);
      Check(p130.size() == 2 && p130[0].first && p130[0].second == 127 && !p130[1].first && p130[1].second == 3, "w4: a run of 130 is a run of 127 and 3 literals");
      std::vector<int> lit;
      for (int i = 0; i < 300; ++i) lit.push_back(128 + (i % 2 == 0 ? (i / 2) % 100 : 100 + (i / 2) % 27));  // never three equal in a row
      const auto p300 = red_packets(lit);
      Check(p300.size() == 3 && !p300[0].first && p300[0].second == 128 && p300[1].second == 128 && p300[2].second == 44 && !p300[1].first && !p300[2].first, "w4: 300 literal bytes are packets of 128, 128 and 44");
    }
  }
  // w5 refusals and the 2^126 / 2^127 boundary.
  {
    std::string s = "keep";
    std::string err;
    Check(!EncodeRadianceHdr(Img(0, 1, {}), s, &err) && s == "keep" && !err.empty(), "w5: width 0 is refused, output untouched, message set");
    auto refused = [&](const auto& im) {
      std::string e;
      const bool r = !EncodeRadianceHdr(im, s, &e);
      return r && s == "keep" && !e.empty();
    };
    Check(refused(Img(1, 0, {})) && refused(Img(-1, 1, {1, 1, 1})), "w5: height 0 and a negative width are refused, output untouched, message set");
    Check(refused(Img(2, 1, {1, 1, 1})) && refused(Img(1, 1, {1, 1, 1, 1})), "w5: a buffer of the wrong size is refused, output untouched, message set");
    Check(refused(Img(1, 1, {NAN, 0, 0})) && refused(Img(1, 1, {0, INFINITY, 0})) && refused(Img(1, 1, {0, 0, -INFINITY})), "w5: NaN and infinity are refused, output untouched, message set");
    Check(refused(Img(1, 1, {std::ldexp(1.0f, 127), 0, 0})), "w5: 2^127 is refused, output untouched, message set");
    std::string big;
    Check(EncodeRadianceHdr(Img(1, 1, {std::ldexp(1.0f, 126), 0, 0}), big), "w5: 2^126 is written");
    const size_t at = PixelStart(big, 1, 1);
    // 2^126 = 0.5 * 2^127 -> e = 127, E = 255, R = 128
    Check(at != std::string::npos && static_cast<unsigned char>(big[at]) == 128 && static_cast<unsigned char>(big[at + 3]) == 255, "w5: 2^126 = 0.5 * 2^127 gives 128 0 0 255");
  }
  // w6: decoding gives the spec's values and stays within max/128.
  {
    HdrImage img;
    img.width = 20;
    img.height = 3;
    for (int i = 0; i < 20 * 3; ++i) {
      img.rgb.push_back(0.37f * static_cast<float>((i * 13) % 17) + 0.001f * static_cast<float>(i));
      img.rgb.push_back(static_cast<float>((i * 5) % 9) * 2.5f);
      img.rgb.push_back(static_cast<float>(i % 4) * 0.125f);
    }
    std::string s;
    Check(Writes(img, s), "w6: a 20 x 3 image encodes");
    HdrImage back;
    std::string err;
    Check(DecodeRadianceHdr(s, back, &err) && back.width == 20 && back.height == 3 && back.rgb.size() == img.rgb.size(), "w6: it decodes with the same size");
    bool spec = back.rgb.size() == img.rgb.size(), bound = spec;
    for (size_t p = 0; spec && p < static_cast<size_t>(60); ++p) {
      unsigned char b[4];
      SpecRgbe(img.rgb[p * 3], img.rgb[p * 3 + 1], img.rgb[p * 3 + 2], b);
      const double f = b[3] == 0 ? 0.0 : std::ldexp(1.0, static_cast<int>(b[3]) - 136);
      const double m = std::fmax(img.rgb[p * 3], std::fmax(img.rgb[p * 3 + 1], img.rgb[p * 3 + 2]));
      for (int c = 0; c < 3; ++c) {
        spec = spec && back.rgb[p * 3 + c] == static_cast<float>(b[c] * f);
        bound = bound && std::fabs(back.rgb[p * 3 + c] - img.rgb[p * 3 + c]) <= m / 128.0 + 1e-12;
      }
    }
    Check(spec, "w6: every decoded component equals byte * 2^(E - 136) of the specification");
    Check(bound, "w6: every component is within max(r, g, b) / 128 of the original");
    HdrImage exact;
    Check(DecodeRadianceHdr([&] { std::string t; EncodeRadianceHdr(Img(3, 1, {1, 1, 1, 0.5f, 0.25f, 0.125f, 3, 1.5f, 0.75f}), t); return t; }(), exact) && exact.rgb ==
              std::vector<float>({1, 1, 1, 0.5f, 0.25f, 0.125f, 3, 1.5f, 0.75f}),
          "w6: the three worked pixels come back exactly");
    // Save and Load.
    const std::string path = TempPath("a.hdr");
    HdrImage loaded;
    Check(dino8::kernel::SaveRadianceHdr(path, img, &err) == Result::Ok && dino8::kernel::LoadRadianceHdr(path, loaded, &err) == Result::Ok && loaded.rgb == back.rgb && loaded.width == 20,
          "w6: Save then Load gives the decoded image");
    std::remove(path.c_str());
    Check(dino8::kernel::LoadRadianceHdr(TempPath("missing.hdr"), loaded, &err) == Result::Failed && !err.empty(), "w6: a missing file is refused");
    err.clear();
    Check(dino8::kernel::SaveRadianceHdr("/nonexistent_dir_sq16/x.hdr", img, &err) == Result::Failed && !err.empty(), "w6: an unwritable path is refused with a message");
    if (::access("/dev/full", W_OK) == 0) {
      err.clear();
      Check(dino8::kernel::SaveRadianceHdr("/dev/full", img, &err) == Result::Failed && !err.empty(), "w6: a device that is full is reported (the write fails)");
    }
    Check(dino8::kernel::SaveRadianceHdr(TempPath("bad.hdr"), Img(0, 0, {}), &err) == Result::Failed, "w6: an empty image is not saved");
    Check(::access(TempPath("bad.hdr").c_str(), F_OK) != 0, "w6: and no file is created for it");
  }
}

D8_EXTRA_TEST(Sq16InteropHdrReadForeignAndRefusals) {
  using d8test::Check;
  const std::string head = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n";
  auto reads = [&](const std::string& bytes, HdrImage& out) { return DecodeRadianceHdr(bytes, out); };
  // r1: foreign headers and flat scanlines at width 8.
  {
    std::string px;
    for (int x = 0; x < 8; ++x) {
      px += std::string({static_cast<char>(128 + x), static_cast<char>(64), static_cast<char>(32), static_cast<char>(129)});
    }
    HdrImage img;
    Check(reads("#?RGBE\n# made by hand\nEXPOSURE=1.0\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 8\n" + px, img) && img.width == 8 && img.height == 1, "r1: #?RGBE, a comment, EXPOSURE, flat scanline of width 8");
    // pixel 3: R = 131, G = 64, B = 32, E = 129 -> 131 / 128, 64 / 128, 32 / 128
    Check(img.rgb.size() == 24 && img.rgb[9] == 131.0f / 128.0f && img.rgb[10] == 0.5f && img.rgb[11] == 0.25f, "r1: flat pixel decoded as byte * 2^(E - 136)");
    HdrImage old;
    Check(reads("#?RADIANCE\n\n-Y 1 +X 2\n" + std::string({static_cast<char>(128), static_cast<char>(128), static_cast<char>(128), static_cast<char>(129), 0, 0, 0, 0}), old) &&
              old.rgb == std::vector<float>({1, 1, 1, 0, 0, 0}),
          "r1: a header without FORMAT reads; exponent byte 0 is black whatever the mantissas");
    HdrImage black;
    Check(reads("#?RADIANCE\n\n-Y 1 +X 1\n" + std::string({static_cast<char>(200), static_cast<char>(100), 50, 0}), black) && black.rgb == std::vector<float>({0, 0, 0}), "r1: E = 0 gives (0, 0, 0)");
    // hand made run-length scanline, width 10: red = run of 6 of 150, then literal 4 (1 2 3 4); green all 90 (run 10); blue literal 10 .. ; exponent run 10 of 128.
    std::string rle = {2, 2, 0, 10};
    rle += std::string({static_cast<char>(128 + 6), static_cast<char>(150), 4, 1, 2, 3, 4});
    rle += std::string({static_cast<char>(128 + 10), 90});
    rle += std::string({10, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10});
    rle += std::string({static_cast<char>(128 + 10), static_cast<char>(128)});
    HdrImage r;
    Check(reads("#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 10\n" + rle, r) && r.width == 10 && r.rgb.size() == 30, "r1: a hand-made run-length scanline reads");
    bool ok = r.rgb.size() == 30;
    for (int x = 0; ok && x < 10; ++x) {
      const float red = x < 6 ? 150.0f : static_cast<float>(x - 5);
      ok = r.rgb[x * 3] == red / 256.0f && r.rgb[x * 3 + 1] == 90.0f / 256.0f && r.rgb[x * 3 + 2] == static_cast<float>(x + 1) / 256.0f;
    }
    Check(ok, "r1: runs and literals land on the right pixels (E = 128: value byte / 256)");
    // two rows: first flat-looking, second run-length at width 8 mixed in one file.
    std::string rle8 = {2, 2, 0, 8};
    for (int c = 0; c < 4; ++c) rle8 += std::string({static_cast<char>(128 + 8), static_cast<char>(c == 3 ? 129 : 128)});
    HdrImage two;
    Check(reads("#?RADIANCE\n\n-Y 2 +X 8\n" + px + rle8, two) && two.height == 2 && two.rgb[24] == 1.0f && two.rgb[24 + 23] == 1.0f, "r1: a flat row followed by a run-length row");
  }
  // r2: refusals, each leaves `keep` unchanged.
  {
    HdrImage keep = Img(1, 1, {7, 8, 9});
    auto refused = [&](const std::string& bytes) {
      HdrImage out = keep;
      std::string err;
      const bool ok = DecodeRadianceHdr(bytes, out, &err);
      return !ok && !err.empty() && out.rgb == keep.rgb && out.width == 1;
    };
    const std::string px4 = std::string({static_cast<char>(128), static_cast<char>(128), static_cast<char>(128), static_cast<char>(129)});
    Check(refused("") && refused("\n"), "r2: an empty file");
    Check(refused("#RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 1\n" + px4) && refused("RADIANCE\n\n-Y 1 +X 1\n" + px4), "r2: no #? line");
    Check(refused("#?RADIANCE\nFORMAT=32-bit_rle_xyze\n\n-Y 1 +X 1\n" + px4), "r2: FORMAT=32-bit_rle_xyze");
    Check(refused("#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n-Y 1 +X 1\n" + px4), "r2: no empty line before the resolution line");
    {
      HdrImage o2;
      std::string e2;
      Check(!DecodeRadianceHdr("#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n-Y 1 +X 1\n", o2, &e2) && e2.find("empty line") != std::string::npos, "r2: a header that ends without the empty line says so");
      e2.clear();
      Check(!DecodeRadianceHdr("#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n", o2, &e2) && e2.find("empty line") != std::string::npos, "r2: a header cut after the FORMAT line says so");
      e2.clear();
      Check(!DecodeRadianceHdr(head, o2, &e2) && e2.find("resolution") != std::string::npos, "r2: a header with the empty line and nothing after it names the resolution line");
    }
    Check(refused("#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n"), "r2: no resolution line");
    Check(refused(head + "+Y 1 +X 1\n" + px4) && refused(head + "-Y 1 -X 1\n" + px4) && refused(head + "+Y 1 -X 1\n" + px4), "r2: other orientations");
    Check(refused(head + "-Y 0 +X 1\n" + px4) && refused(head + "-Y 1 +X 0\n") && refused(head + "-Y -1 +X 1\n" + px4) && refused(head + "-Y 1 +X -1\n" + px4), "r2: zero and negative sizes");
    Check(refused(head + "-Y 1 +X 1 \n" + px4) && refused(head + "-Y 1 +X 1x\n" + px4) && refused(head + "-Y one +X 1\n" + px4), "r2: text after the width or not a number");
    Check(refused(head + "-Y 1 +X 2\n" + px4) && refused(head + "-Y 2 +X 1\n" + px4) && refused(head + "-Y 1 +X 1\n" + px4.substr(0, 3)), "r2: truncated flat pixel data");
    const std::string rle_ok = std::string({2, 2, 0, 8}) + std::string({static_cast<char>(136), 10}) + std::string({static_cast<char>(136), 10}) + std::string({static_cast<char>(136), 10}) +
                               std::string({static_cast<char>(136), static_cast<char>(129)});
    HdrImage good;
    Check(DecodeRadianceHdr(head + "-Y 1 +X 8\n" + rle_ok, good) && good.rgb.size() == 24, "r2 control: the run-length scanline of 8 reads");
    Check(refused(head + "-Y 1 +X 8\n" + rle_ok.substr(0, rle_ok.size() - 1)), "r2: truncated run-length data (last packet value missing)");
    Check(refused(head + "-Y 1 +X 8\n" + rle_ok.substr(0, 9)), "r2: truncated run-length data (channels missing)");
    std::string wrong_width = rle_ok;
    wrong_width[3] = 9;
    Check(refused(head + "-Y 1 +X 8\n" + wrong_width), "r2: a scanline header that names another width");
    std::string long_run = std::string({2, 2, 0, 8}) + std::string({static_cast<char>(128 + 9), 10});
    Check(refused(head + "-Y 1 +X 8\n" + long_run + long_run.substr(4) + long_run.substr(4) + long_run.substr(4)), "r2: a run beyond the scanline");
    // an empty literal packet (count 0) in front of otherwise valid packets: the red channel is `0`, then the run of 8, then the other three channels
    std::string empty_lit = std::string({2, 2, 0, 8, 0}) + rle_ok.substr(4);
    Check(refused(head + "-Y 1 +X 8\n" + empty_lit), "r2: an empty literal packet (count 0) in front of valid packets");
    std::string long_lit = std::string({2, 2, 0, 8, 9, 1, 2, 3, 4, 5, 6, 7, 8, 9});
    Check(refused(head + "-Y 1 +X 8\n" + long_lit), "r2: a literal packet beyond the scanline");
    std::string old_rle = std::string({1, 1, 1, 5}) + std::string(28, '\0');
    Check(refused(head + "-Y 1 +X 8\n" + old_rle), "r2: the old run-length form");
  }
}
