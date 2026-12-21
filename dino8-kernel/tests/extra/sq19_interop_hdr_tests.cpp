// SQ19 interop squad: Radiance picture reading options (radiance_hdr.h DecodeRadianceHdrEx): the eight resolution-line orientations and the EXPOSURE header lines.
//
// Row D8-BLENDER-SPLIT-8801 (codec part: EXPOSURE applied to the pixel values, reading the other orientations +Y and -X that the codec refused)
//   -> Sq19InteropHdrOrientations, Sq19InteropHdrExposure
//
// ORACLE. The Radiance picture format (Greg Ward; the file format notes of the Radiance package). The resolution line has two axis words. The axis named first changes
// slowest: "-Y h +X w" is the standard picture (h scanlines from the top row down, each running left to right); "+Y" lists the rows from the bottom; "-X" runs a scanline
// from right to left; when the X word comes first the scanlines are columns (scanline k is column k, "-Y" meaning it runs from the top down, "+Y" from the bottom up).
// Worked by hand for a picture of width 3, height 2 whose canonical pixels (top row first) are  A B C / D E F  (values 1..6): the stored sequences are
//   -Y 2 +X 3: A B C D E F            +Y 2 +X 3: D E F A B C            -Y 2 -X 3: C B A F E D            +Y 2 -X 3: F E D C B A
//   +X 3 -Y 2: A D B E C F            +X 3 +Y 2: D A E B F C            -X 3 -Y 2: C F B E A D            -X 3 +Y 2: F C E B D A
// The pixel bytes are written by the test (a value v with m = f * 2^e, 0.5 <= f < 1 is stored as floor(256 f) three times and e + 128; the values here are small
// integers, so the bytes are exact and reading gives back the integer). EXPOSURE: the header line `EXPOSURE=v` records a factor that was applied to the stored
// values (Radiance divides by the product of all of them to recover the original values); expected values are the stored integers divided by hand-chosen
// factors (2, 4, 0.5, 3), exact in binary except the division by 3, which is compared with a float tolerance of 1e-7.
//
// Clauses:
//  h1 the eight forms give the canonical picture (width, height and each of the six pixels), and the report names the orientation read;
//  h2 run-length scanlines: a scanline length of 9 in the X-first form (scanline = column, 9 pixels) and in the Y-first form with "+Y" decodes, with literal
//     and run packets; a scanline header that names the image width instead of the scanline length is refused;
//  h3 without the option every form but "-Y +X" is refused as before and "-Y +X" is unchanged; with it, refusals: the same axis twice, a missing axis, lower-case axis,
//     no sign, a zero or signed count, a fifth token, text after a number, too few scanlines for the form;
//  e1 EXPOSURE=2 divides every pixel by 2 when asked and changes nothing otherwise; several lines multiply (2 and 4: 8); 0.5 doubles; 3 gives 1/3 within 1e-7;
//     the report gives the product either way; trailing blanks are allowed;
//  e2 a value that is not a positive finite number (0, -1, abc, empty, 2x, nan, inf) is refused when asked, ignored otherwise (report: exposure 1, not valid);
//     lower-case "exposure=" and a "#" comment are not EXPOSURE lines; exposure and a +Y orientation together;
//  e3 the default decoder (no options) is unchanged: it ignores EXPOSURE and refuses the other orientations.
// ============================================================================================================================================
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/radiance_hdr.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;

std::string PixelBytes(int v) {
  int e = 0;
  double f = v;
  while (f >= 1.0) { f /= 2; ++e; }
  while (f < 0.5) { f *= 2; --e; }
  const unsigned char m = static_cast<unsigned char>(std::floor(256.0 * f));
  std::string s;
  s.push_back(static_cast<char>(m));
  s.push_back(static_cast<char>(m));
  s.push_back(static_cast<char>(m));
  s.push_back(static_cast<char>(e + 128));
  return s;
}

std::string Header(const std::string& extra, const std::string& res) { return "#?RADIANCE\n" + extra + "FORMAT=32-bit_rle_rgbe\n\n" + res + "\n"; }

std::string Flat(const std::string& extra, const std::string& res, const std::vector<int>& values) {
  std::string s = Header(extra, res);
  for (int v : values) s += PixelBytes(v);
  return s;
}

// A run-length scanline of `values` (length 8 to 32767): literal packets of up to 128, or one run packet when all values are equal.
std::string RleLine(const std::vector<int>& values) {
  std::string s;
  const int n = static_cast<int>(values.size());
  s.push_back(2);
  s.push_back(2);
  s.push_back(static_cast<char>(n >> 8));
  s.push_back(static_cast<char>(n & 255));
  bool same = true;
  for (int v : values) same = same && v == values[0];
  for (int c = 0; c < 4; ++c) {
    if (same) {
      s.push_back(static_cast<char>(128 + n));
      s.push_back(PixelBytes(values[0])[static_cast<size_t>(c)]);
    } else {
      s.push_back(static_cast<char>(n));
      for (int v : values) s.push_back(PixelBytes(v)[static_cast<size_t>(c)]);
    }
  }
  return s;
}

// A run-length scanline with several packets per channel: runs of 4 or more equal bytes become run packets, everything between them literal packets.
std::string RleLineMixed(const std::vector<int>& values) {
  const int n = static_cast<int>(values.size());
  std::string s;
  s.push_back(2);
  s.push_back(2);
  s.push_back(static_cast<char>(n >> 8));
  s.push_back(static_cast<char>(n & 255));
  for (int c = 0; c < 4; ++c) {
    std::string ch;
    for (int v : values) ch.push_back(PixelBytes(v)[static_cast<size_t>(c)]);
    size_t i = 0;
    std::string lit;
    auto flush = [&]() {
      if (!lit.empty()) {
        s.push_back(static_cast<char>(lit.size()));
        s += lit;
        lit.clear();
      }
    };
    while (i < ch.size()) {
      size_t j = i;
      while (j < ch.size() && ch[j] == ch[i]) ++j;
      if (j - i >= 4) {
        flush();
        s.push_back(static_cast<char>(128 + (j - i)));
        s.push_back(ch[i]);
        i = j;
      } else {
        lit += ch[i];
        ++i;
      }
    }
    flush();
  }
  return s;
}

bool Same(const HdrImage& im, int w, int h, const std::vector<float>& gray, double tol = 0.0) {
  if (im.width != w || im.height != h || im.rgb.size() != static_cast<size_t>(w) * h * 3 || gray.size() != static_cast<size_t>(w) * h) return false;
  for (size_t i = 0; i < gray.size(); ++i)
    for (int c = 0; c < 3; ++c)
      if (std::fabs(im.rgb[i * 3 + static_cast<size_t>(c)] - gray[i]) > tol) return false;
  return true;
}

HdrReadOptions Any() {
  HdrReadOptions o;
  o.any_orientation = true;
  return o;
}

}  // namespace

D8_EXTRA_TEST(Sq19InteropHdrOrientations) {
  using d8test::Check;
  struct Form {
    const char* res;
    std::vector<int> stored;
    bool y_major, y_decr, x_decr;
  };
  const std::vector<float> canon = {1, 2, 3, 4, 5, 6};  // A B C / D E F
  const Form forms[8] = {
      {"-Y 2 +X 3", {1, 2, 3, 4, 5, 6}, true, true, false}, {"+Y 2 +X 3", {4, 5, 6, 1, 2, 3}, true, false, false}, {"-Y 2 -X 3", {3, 2, 1, 6, 5, 4}, true, true, true},
      {"+Y 2 -X 3", {6, 5, 4, 3, 2, 1}, true, false, true},  {"+X 3 -Y 2", {1, 4, 2, 5, 3, 6}, false, true, false}, {"+X 3 +Y 2", {4, 1, 5, 2, 6, 3}, false, false, false},
      {"-X 3 -Y 2", {3, 6, 2, 5, 1, 4}, false, true, true}, {"-X 3 +Y 2", {6, 3, 5, 2, 4, 1}, false, false, true}};
  for (const Form& f : forms) {
    HdrImage im;
    HdrReadReport rep;
    std::string err;
    const std::string file = Flat("", f.res, f.stored);
    const bool ok = DecodeRadianceHdrEx(file, im, Any(), &rep, &err);
    Check(ok && Same(im, 3, 2, canon), (std::string("orientation ") + f.res + " gives the canonical 3x2 picture").c_str());
    Check(ok && rep.y_major == f.y_major && rep.y_decreasing == f.y_decr && rep.x_decreasing == f.x_decr, (std::string("orientation ") + f.res + " is reported as read").c_str());
    // e3 / h3: the default decoder refuses all but the standard form
    HdrImage plain;
    const bool plain_ok = DecodeRadianceHdr(file, plain);
    Check(plain_ok == (std::string(f.res) == "-Y 2 +X 3"), (std::string("the default decoder on ") + f.res + (plain_ok ? " reads" : " refuses")).c_str());
    HdrImage no_any;
    Check(DecodeRadianceHdrEx(file, no_any, HdrReadOptions(), nullptr, nullptr) == plain_ok, (std::string("default options give the default decoder's answer on ") + f.res).c_str());
  }
  // negative control for the flips: the same bytes read as the standard form are a different picture
  {
    HdrImage im;
    Check(DecodeRadianceHdrEx(Flat("", "-Y 2 +X 3", {4, 5, 6, 1, 2, 3}), im, Any()) && !Same(im, 3, 2, canon) && Same(im, 3, 2, {4, 5, 6, 1, 2, 3}), "orientation: the +Y bytes read as -Y are the flipped picture");
  }
  // h2: run-length scanlines of length 9
  {
    // X-first "+X 2 -Y 9": 2 scanlines (columns), each 9 pixels from the top down. column 0 = 1..9 (literal packets), column 1 = 5 five times... all equal (run packet)
    std::vector<int> c0 = {1, 2, 3, 4, 5, 6, 7, 8, 9}, c1(9, 5);
    std::string file = Header("", "+X 2 -Y 9") + RleLine(c0) + RleLine(c1);
    HdrImage im;
    std::vector<float> want(18);
    for (int row = 0; row < 9; ++row) {
      want[static_cast<size_t>(row) * 2] = static_cast<float>(c0[static_cast<size_t>(row)]);
      want[static_cast<size_t>(row) * 2 + 1] = 5;
    }
    Check(DecodeRadianceHdrEx(file, im, Any()) && Same(im, 2, 9, want), "orientation: run-length columns of 9 pixels in the X-first form");
    // the same columns read bottom-up for +Y
    file = Header("", "+X 2 +Y 9") + RleLine(c0) + RleLine(c1);
    std::vector<float> flipped(18);
    for (int row = 0; row < 9; ++row) {
      flipped[static_cast<size_t>(row) * 2] = static_cast<float>(c0[static_cast<size_t>(8 - row)]);
      flipped[static_cast<size_t>(row) * 2 + 1] = 5;
    }
    Check(DecodeRadianceHdrEx(file, im, Any()) && Same(im, 2, 9, flipped), "orientation: +Y reverses the column");
    // Y-first "+Y 2 +X 9": scanline 0 is the bottom row
    std::vector<int> r0 = {1, 2, 3, 4, 5, 6, 7, 8, 9}, r1 = {9, 8, 7, 6, 5, 4, 3, 2, 1};
    file = Header("", "+Y 2 +X 9") + RleLine(r0) + RleLine(r1);
    std::vector<float> rows;
    for (int v : r1) rows.push_back(static_cast<float>(v));
    for (int v : r0) rows.push_back(static_cast<float>(v));
    Check(DecodeRadianceHdrEx(file, im, Any()) && Same(im, 9, 2, rows), "orientation: run-length rows with +Y: the second scanline is the top row");
    // several packets per channel: a run of 8 then one literal, and a literal, a run of 5 and a literal
    const std::vector<int> pk1 = {5, 5, 5, 5, 5, 5, 5, 5, 9}, pk2 = {1, 2, 3, 3, 3, 3, 3, 4, 4};
    file = Header("", "-Y 2 +X 9") + RleLineMixed(pk1) + RleLineMixed(pk2);
    std::vector<float> pk;
    for (int v : pk1) pk.push_back(static_cast<float>(v));
    for (int v : pk2) pk.push_back(static_cast<float>(v));
    Check(DecodeRadianceHdrEx(file, im, Any()) && Same(im, 9, 2, pk), "orientation: scanlines with several run and literal packets per channel");
    // -X reverses each run-length row
    file = Header("", "-Y 2 -X 9") + RleLine(r0) + RleLine(r1);
    std::vector<float> mirrored;
    for (int i = 8; i >= 0; --i) mirrored.push_back(static_cast<float>(r0[static_cast<size_t>(i)]));
    for (int i = 8; i >= 0; --i) mirrored.push_back(static_cast<float>(r1[static_cast<size_t>(i)]));
    Check(DecodeRadianceHdrEx(file, im, Any()) && Same(im, 9, 2, mirrored), "orientation: -X reverses each run-length row");
    // a scanline header that names the image width (2) instead of the scanline length (9) is refused
    std::string bad = Header("", "+X 2 -Y 9") + RleLine(c0) + RleLine(c1);
    const size_t at = Header("", "+X 2 -Y 9").size();
    bad[at + 2] = 0;
    bad[at + 3] = 2;
    Check(!DecodeRadianceHdrEx(bad, im, Any()), "orientation: a run-length header with the image width instead of the scanline length is refused");
    // too few scanlines for the form
    Check(!DecodeRadianceHdrEx(Header("", "+X 2 -Y 9") + RleLine(c0), im, Any()), "orientation: one column of two is truncated data");
    Check(!DecodeRadianceHdrEx(Flat("", "+X 3 -Y 2", {1, 4, 2, 5, 3}), im, Any()), "orientation: five of six flat pixels are truncated data");
  }
  // h3 refusals with the option on
  const char* bad[] = {"-Y 2 -Y 3", "+X 2 +X 3", "Y 2 X 3", "-Y 0 +X 3", "-Y 2 +X", "-Y 2 +X 3 +Z 1", "-Y 2 +X 3x", "-Y 2 +X -3", "-Y +2 +X 3", "-y 2 +x 3", "-Y 2", "", "-Y 2 +Z 3", "-Y 2.5 +X 3"};
  for (const char* res : bad) {
    HdrImage keep;
    keep.width = 7;
    std::string err;
    const bool ok = DecodeRadianceHdrEx(Flat("", res, {1, 2, 3, 4, 5, 6}), keep, Any(), nullptr, &err);
    Check(!ok && !err.empty() && keep.width == 7, (std::string("orientation refused and untouched: '") + res + "'").c_str());
  }
  {
    HdrImage im;
    Check(DecodeRadianceHdrEx(Flat("", "-Y  2  +X  3 ", {1, 2, 3, 4, 5, 6}), im, Any()) && Same(im, 3, 2, canon), "orientation: blanks between and after the words are not significant");
  }
}

D8_EXTRA_TEST(Sq19InteropHdrRefusalMessages) {
  using d8test::Check;
  // The refusals that the new reader shares with the old one, each with the message that names the damage, under the new options.
  const std::string head9 = Header("", "-Y 2 +X 9");
  struct Bad {
    std::string text;
    const char* message;
    const char* what;
  };
  const Bad bad[] = {
      {"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n", "empty line", "a header without the empty line"},
      {"#?RADIANCE\n\n", "no resolution", "no resolution line"},
      {"hello\n\n-Y 1 +X 1\n", "not a Radiance", "no program line"},
      {"#?RADIANCE\nFORMAT=32-bit_rle_xyze\n\n-Y 1 +X 1\n", "unsupported pixel format", "an XYZE picture"},
      {Header("", "-Y 20000 +X 10001"), "too large", "200020000 pixels"},
      {Header("", "-Y 10000000000 +X 1"), "resolution", "a count of eleven digits"},
      {Header("", "-Y 1234567890 +X 1"), "resolution", "a count of ten digits"},
      {Header("", "-Y 1 +X 2") + PixelBytes(1) + PixelBytes(2).substr(0, 3), "truncated", "flat data cut inside the last pixel"},
      {head9 + std::string("\x02\x02\x00", 3), "truncated", "only three bytes where a scanline starts"},
      {head9 + std::string("\x02\x02\x00\x09", 4), "truncated", "a scanline header and nothing else"},
      {head9 + std::string("\x02\x02\x00\x09\x89", 5), "truncated", "a run packet without its value"},
      {head9 + std::string("\x02\x02\x00\x09\x8A\x05", 6), "beyond", "a run of 10 in a scanline of 9"},
      {head9 + std::string("\x02\x02\x00\x09\x00", 5), "literal packet", "an empty literal packet"},
      {head9 + std::string("\x02\x02\x00\x09\x0A", 5) + std::string(10, 'x'), "literal packet", "a literal packet of 10 in a scanline of 9"},
      {head9 + std::string("\x02\x02\x00\x09\x09\x01\x02", 7), "truncated", "a literal packet whose bytes are cut"},
      {head9 + std::string("\x01\x01\x01\x02", 4), "old run-length", "the old run-length form"},
      {head9 + std::string("\x02\x02\x00\x08", 4), "differs", "a scanline header that names 8 instead of 9"},
  };
  for (const Bad& b : bad) {
    HdrImage keep;
    keep.width = 5;
    std::string err;
    HdrReadReport rep;
    rep.exposure = 77;
    const bool ok = DecodeRadianceHdrEx(b.text, keep, Any(), &rep, &err);
    Check(!ok && err.find(b.message) != std::string::npos && keep.width == 5 && rep.exposure == 77, (std::string("refused with its message and nothing delivered: ") + b.what).c_str());
  }
  // a flat scanline of 8 pixels whose first bytes are 2, 5, 1, 130 is not run-length coded (the second byte is not 2)
  {
    std::string flat = Header("", "-Y 1 +X 8") + std::string("\x02\x05\x01\x82", 4);
    for (int i = 1; i < 8; ++i) flat += PixelBytes(i);
    HdrImage fim;
    Check(DecodeRadianceHdrEx(flat, fim, Any()) && fim.width == 8 && fim.height == 1 && fim.rgb[0] == 2.0f / 64.0f && fim.rgb[1] == 5.0f / 64.0f && fim.rgb[2] == 1.0f / 64.0f &&
              fim.rgb[3 * 7] == 7.0f,
          "flat scanline: first bytes 2 5 1 130 are the pixel (2/64, 5/64, 1/64), not a run-length header");
  }
  // control: the same damage-free picture reads
  HdrImage im;
  Check(DecodeRadianceHdrEx(head9 + RleLine({1, 2, 3, 4, 5, 6, 7, 8, 9}) + RleLine({9, 8, 7, 6, 5, 4, 3, 2, 1}), im, Any()) && im.width == 9 && im.height == 2, "refusals: the undamaged twin reads");
}

D8_EXTRA_TEST(Sq19InteropHdrExposure) {
  using d8test::Check;
  const std::vector<int> v = {4, 8, 12, 16};
  HdrImage im;
  HdrReadReport rep;
  HdrReadOptions apply;
  apply.apply_exposure = true;
  Check(DecodeRadianceHdrEx(Flat("EXPOSURE=2\n", "-Y 2 +X 2", v), im, apply, &rep) && Same(im, 2, 2, {2, 4, 6, 8}) && rep.exposure == 2.0 && rep.exposure_valid,
        "exposure: EXPOSURE=2 divides the pixels by 2 when asked");
  Check(DecodeRadianceHdrEx(Flat("EXPOSURE=2\n", "-Y 2 +X 2", v), im, HdrReadOptions(), &rep) && Same(im, 2, 2, {4, 8, 12, 16}) && rep.exposure == 2.0,
        "exposure: nothing is applied by default, the report still gives 2");
  Check(DecodeRadianceHdrEx(Flat("EXPOSURE=2\nEXPOSURE=4\n", "-Y 2 +X 2", v), im, apply, &rep) && Same(im, 2, 2, {0.5f, 1, 1.5f, 2}) && rep.exposure == 8.0, "exposure: two lines multiply (2 x 4 = 8)");
  Check(DecodeRadianceHdrEx(Flat("EXPOSURE=0.5\n", "-Y 2 +X 2", v), im, apply, &rep) && Same(im, 2, 2, {8, 16, 24, 32}) && rep.exposure == 0.5, "exposure: 0.5 doubles the values");
  Check(DecodeRadianceHdrEx(Flat("EXPOSURE=3\n", "-Y 1 +X 1", {3}), im, apply, &rep) && Same(im, 1, 1, {1.0f}), "exposure: 3 divided by 3 is 1");
  Check(DecodeRadianceHdrEx(Flat("EXPOSURE=3\n", "-Y 1 +X 1", {1}), im, apply, &rep) && Same(im, 1, 1, {1.0f / 3.0f}, 1e-7), "exposure: 1 divided by 3 within 1e-7");
  Check(DecodeRadianceHdrEx(Flat("EXPOSURE=2 \nEXPOSURE=1e1\n", "-Y 1 +X 1", {8}), im, apply, &rep) && rep.exposure == 20.0 && Same(im, 1, 1, {0.4f}, 1e-7), "exposure: a trailing blank and an exponent form (2 x 10)");
  Check(DecodeRadianceHdrEx(Flat("", "-Y 1 +X 1", {8}), im, apply, &rep) && rep.exposure == 1.0 && rep.exposure_valid && Same(im, 1, 1, {8}), "exposure: no line, factor 1, values unchanged");
  // a pixel whose channels differ: RGBE bytes 128 64 32 130 are (2, 1, 0.5); divided by 2 they are (1, 0.5, 0.25), each channel by itself
  {
    const std::string px("\x80\x40\x20\x82", 4);
    Check(DecodeRadianceHdrEx(Header("EXPOSURE=2\n", "-Y 1 +X 1") + px, im, apply, &rep) && im.rgb.size() == 3 && im.rgb[0] == 1.0f && im.rgb[1] == 0.5f && im.rgb[2] == 0.25f, "exposure: a coloured pixel (2, 1, 0.5) divided by 2 is (1, 0.5, 0.25)");
    Check(DecodeRadianceHdrEx(Header("EXPOSURE=2\n", "-Y 1 +X 1") + px, im, HdrReadOptions(), &rep) && im.rgb[0] == 2.0f && im.rgb[1] == 1.0f && im.rgb[2] == 0.5f, "exposure: the same pixel without the option is (2, 1, 0.5)");
  }
  // e2: invalid values
  const char* bad[] = {"EXPOSURE=0\n", "EXPOSURE=-1\n", "EXPOSURE=abc\n", "EXPOSURE=\n", "EXPOSURE=2x\n", "EXPOSURE=nan\n", "EXPOSURE=inf\n", "EXPOSURE=2\nEXPOSURE=0\n"};
  for (const char* line : bad) {
    HdrImage keep;
    keep.width = 5;
    std::string err;
    Check(!DecodeRadianceHdrEx(Flat(line, "-Y 1 +X 1", {8}), keep, apply, nullptr, &err) && !err.empty() && keep.width == 5, (std::string("exposure refused when asked: ") + line).c_str());
    HdrReadReport r2;
    Check(DecodeRadianceHdrEx(Flat(line, "-Y 1 +X 1", {8}), im, HdrReadOptions(), &r2) && Same(im, 1, 1, {8}) && r2.exposure == 1.0 && !r2.exposure_valid,
          (std::string("exposure ignored but flagged when not asked: ") + line).c_str());
  }
  Check(DecodeRadianceHdrEx(Flat("exposure=2\n# EXPOSURE=4\nSOFTWARE=EXPOSURE=5\n", "-Y 1 +X 1", {8}), im, apply, &rep) && rep.exposure == 1.0 && rep.exposure_valid && Same(im, 1, 1, {8}),
        "exposure: lower case, a comment and a value inside another line are not EXPOSURE lines");
  // together with an orientation
  HdrReadOptions both;
  both.apply_exposure = true;
  both.any_orientation = true;
  Check(DecodeRadianceHdrEx(Flat("EXPOSURE=2\n", "+Y 2 +X 2", {12, 16, 4, 8}), im, both, &rep) && Same(im, 2, 2, {2, 4, 6, 8}) && rep.exposure == 2.0 && !rep.y_decreasing,
        "exposure: with a +Y picture the rows are flipped and the values divided");
  // e3 the default decoder ignores EXPOSURE
  HdrImage plain;
  Check(DecodeRadianceHdr(Flat("EXPOSURE=2\n", "-Y 2 +X 2", v), plain) && Same(plain, 2, 2, {4, 8, 12, 16}), "exposure: the default decoder leaves the values alone");
  Check(!DecodeRadianceHdr(Flat("EXPOSURE=2\n", "+Y 2 +X 2", v), plain), "exposure: the default decoder still refuses +Y");
}
