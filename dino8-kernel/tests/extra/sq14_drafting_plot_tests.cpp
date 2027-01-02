// SQ14 drafting: TIFOUT and named page setups (include/dino8/kernel/cad2d_sq14_plot.h). The TIFF file is read back with a small reader written in this file from the TIFF 6.0 specification
// (header, image file directory, tag types, strip offsets); the sheet sizes are the ISO 216 and ANSI/ASME Y14.1 values; every pixel and every size is worked out on paper in the comment above its test.
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq14_plot.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
using namespace dino8::kernel::cad2d::sq14;

bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }

uint32_t Rd(const std::string& s, size_t at, int bytes) {
  uint32_t v = 0;
  for (int i = 0; i < bytes; ++i) v |= static_cast<uint32_t>(static_cast<unsigned char>(s.at(at + static_cast<size_t>(i)))) << (8 * i);
  return v;
}
struct Tag {
  uint32_t type = 0, count = 0, value = 0;
};
// The directory of a TIFF file: the tag number -> type, count and the 4-byte value/offset field; false if the header is not "II", 42 or the file is cut short.
bool ReadTiff(const std::string& f, std::map<uint32_t, Tag>& tags, std::vector<uint32_t>& order, uint32_t& next) {
  if (f.size() < 8 || f[0] != 'I' || f[1] != 'I' || Rd(f, 2, 2) != 42) return false;
  const uint32_t ifd = Rd(f, 4, 4);
  if (ifd + 2 > f.size()) return false;
  const uint32_t n = Rd(f, ifd, 2);
  if (ifd + 2 + 12 * n + 4 > f.size()) return false;
  for (uint32_t i = 0; i < n; ++i) {
    const size_t e = ifd + 2 + 12 * i;
    const uint32_t tag = Rd(f, e, 2);
    tags[tag] = {Rd(f, e + 2, 2), Rd(f, e + 4, 4), Rd(f, e + 8, 4)};
    order.push_back(tag);
  }
  next = Rd(f, ifd + 2 + 12 * n, 4);
  return true;
}

c2::sq11::Rgb W{255, 255, 255}, Red{255, 0, 0}, Green{0, 255, 0}, Blue{0, 0, 255};

// D8-AUTOCAD-PLOT-0043: "The program must provide TIFOUT to export the selected objects, or all objects in viewports, as a TIFF raster file that reflects the current screen display."
// Window: lower left (10,20), 2 pixels per unit, 12 x 8 pixels, white background; a world point (x,y) is the pixel (floor(2(x-10)), 7 - floor(2(y-20))).
// Segments in this order: A (11,21)-(15,21) red, selected: pixels (2,5) to (10,5), nine pixels in row 5. B (12,22)-(12,26) blue, not selected: column 4 from row 3 upward off the window: (4,3) (4,2) (4,1) (4,0).
// C (10,20)-(13,23) green, selected: the diagonal (0,7) (1,6) (2,5) (3,4) (4,3) (5,2) (6,1) (a later segment draws over an earlier one at (2,5) and, with B, at (4,3)).
// Selected objects only: red row 5 except (2,5), the green diagonal. All objects: also B's (4,2) (4,1) (4,0) in blue. The same diagonal drawn from its other end gives the same pixels. No object selected: only background.
// File (TIFF 6.0): "II", 42, a directory of twelve entries in ascending tag order ending in a zero offset; ImageWidth 12, ImageLength 8, BitsPerSample 8 8 8, Compression 1, Photometric 2, StripOffsets,
// SamplesPerPixel 3, RowsPerStrip 8, StripByteCounts 12 x 8 x 3 = 288, XResolution and YResolution 300/1, ResolutionUnit 2 (inch); the rows top to bottom, red green blue.
D8_EXTRA_TEST(Sq14TifoutSelectedAndAll) {
  c2::sq11::Display d;
  d.lower_left = {10, 20};
  d.pixels_per_unit = 2;
  d.w = 12;
  d.h = 8;
  std::vector<c2::sq11::Seg> segs(3);
  segs[0] = {{11, 21}, {15, 21}, Red, true};
  segs[1] = {{12, 22}, {12, 26}, Blue, false};
  segs[2] = {{10, 20}, {13, 23}, Green, true};
  auto expected = [&](bool all) {
    std::vector<c2::sq11::Rgb> px(12 * 8, W);
    auto put = [&](int x, int y, c2::sq11::Rgb c) { px[static_cast<size_t>(y) * 12 + static_cast<size_t>(x)] = c; };
    for (int x = 2; x <= 10; ++x) put(x, 5, Red);
    if (all) { put(4, 3, Blue); put(4, 2, Blue); put(4, 1, Blue); put(4, 0, Blue); }
    for (int k = 0; k <= 6; ++k) put(k, 7 - k, Green);
    return px;
  };
  for (int mode = 0; mode < 2; ++mode) {
    const bool all = mode == 1;
    const std::string f = Tifout(segs, d, W, 300, all);
    const std::string w = all ? "all objects: " : "selected objects: ";
    std::map<uint32_t, Tag> t;
    std::vector<uint32_t> order;
    uint32_t next = 99;
    d8test::Check(ReadTiff(f, t, order, next) && order.size() == 12 && next == 0, (w + "a TIFF header, a directory of twelve entries, no second directory").c_str());
    bool asc = true;
    for (size_t i = 1; i < order.size(); ++i) asc = asc && order[i - 1] < order[i];
    d8test::Check(asc && t.count(256) && t.count(257) && t.count(258) && t.count(259) && t.count(262) && t.count(273) && t.count(277) && t.count(278) && t.count(279) && t.count(282) && t.count(283) && t.count(296),
                  (w + "the entries are in ascending tag order and are the twelve of an RGB image").c_str());
    d8test::Check(t[256].value == 12 && t[257].value == 8 && t[256].type == 4 && t[257].type == 4 && t[256].count == 1, (w + "width 12 and height 8 as LONG").c_str());
    d8test::Check(t[258].type == 3 && t[258].count == 3 && Rd(f, t[258].value, 2) == 8 && Rd(f, t[258].value + 2, 2) == 8 && Rd(f, t[258].value + 4, 2) == 8, (w + "BitsPerSample is 8 8 8").c_str());
    d8test::Check(t[259].value == 1 && t[262].value == 2 && t[277].value == 3 && t[278].value == 8 && t[279].value == 288 && t[296].value == 2, (w + "no compression, RGB, 3 samples, 8 rows per strip, 288 bytes, inch").c_str());
    // TIFF 6.0 field types: 3 SHORT, 4 LONG, 5 RATIONAL; every entry here holds one value except BitsPerSample (three).
    d8test::Check(t[256].type == 4 && t[257].type == 4 && t[258].type == 3 && t[259].type == 3 && t[262].type == 3 && t[273].type == 4 && t[277].type == 3 && t[278].type == 4 && t[279].type == 4 && t[282].type == 5 && t[283].type == 5 && t[296].type == 3,
                  (w + "the field types are SHORT, LONG or RATIONAL as the specification gives them").c_str());
    d8test::Check(t[259].count == 1 && t[262].count == 1 && t[273].count == 1 && t[277].count == 1 && t[278].count == 1 && t[279].count == 1 && t[282].count == 1 && t[283].count == 1 && t[296].count == 1 && t[273].value == 8,
                  (w + "one value in each single-value entry; the pixel strip starts right after the 8-byte header").c_str());
    d8test::Check(t[282].type == 5 && Rd(f, t[282].value, 4) == 300 && Rd(f, t[282].value + 4, 4) == 1 && Rd(f, t[283].value, 4) == 300 && Rd(f, t[283].value + 4, 4) == 1, (w + "300/1 dots per inch both ways").c_str());
    const std::vector<c2::sq11::Rgb> want = expected(all);
    bool same = t[273].value + 288 <= f.size();
    for (size_t i = 0; same && i < want.size(); ++i) {
      const size_t at = t[273].value + i * 3;
      same = static_cast<unsigned char>(f[at]) == want[i].r && static_cast<unsigned char>(f[at + 1]) == want[i].g && static_cast<unsigned char>(f[at + 2]) == want[i].b;
    }
    d8test::Check(same, (w + "all 96 pixels equal the picture worked out on paper").c_str());
  }
  // The diagonal from its other end.
  std::vector<c2::sq11::Seg> rev(1);
  rev[0] = {{13, 23}, {10, 20}, Green, true};
  std::map<uint32_t, Tag> t2;
  std::vector<uint32_t> o2;
  uint32_t n2 = 0;
  const std::string f2 = Tifout(rev, d, W, 96, false);
  bool diag = ReadTiff(f2, t2, o2, n2);
  for (int y = 0; diag && y < 8; ++y)
    for (int x = 0; x < 12; ++x) {
      const size_t at = t2[273].value + (static_cast<size_t>(y) * 12 + static_cast<size_t>(x)) * 3;
      const bool on = x == 7 - y && x <= 6;
      diag = diag && static_cast<unsigned char>(f2[at]) == (on ? 0 : 255) && static_cast<unsigned char>(f2[at + 1]) == 255 && static_cast<unsigned char>(f2[at + 2]) == (on ? 0 : 255);
    }
  d8test::Check(diag && Rd(f2, t2[282].value, 4) == 96, "the diagonal from its other end gives the same pixels; 96 dpi is written as 96/1");
  // Nothing selected: only background; a different window moves the pixels.
  std::vector<c2::sq11::Seg> none(1);
  none[0] = {{11, 21}, {15, 21}, Red, false};
  const std::string f3 = Tifout(none, d, W, 300, false);
  std::map<uint32_t, Tag> t3;
  std::vector<uint32_t> o3;
  uint32_t n3 = 0;
  bool blank = ReadTiff(f3, t3, o3, n3);
  for (size_t i = 0; blank && i < 288; ++i) blank = static_cast<unsigned char>(f3[t3[273].value + i]) == 255;
  d8test::Check(blank, "no selected object: a white image");
  c2::sq11::Display d2 = d;
  d2.lower_left = {0, 0};
  d2.pixels_per_unit = 1;
  std::vector<c2::sq11::Seg> one(1);
  one[0] = {{3, 2}, {6, 2}, Blue, true};
  const std::string f4 = Tifout(one, d2, W, 300, false);
  std::map<uint32_t, Tag> t4;
  std::vector<uint32_t> o4;
  uint32_t n4 = 0;
  bool moved = ReadTiff(f4, t4, o4, n4);
  for (int y = 0; moved && y < 8; ++y)
    for (int x = 0; x < 12; ++x) {
      const size_t at = t4[273].value + (static_cast<size_t>(y) * 12 + static_cast<size_t>(x)) * 3;
      const bool on = y == 5 && x >= 3 && x <= 6;
      moved = moved && static_cast<unsigned char>(f4[at]) == (on ? 0 : 255) && static_cast<unsigned char>(f4[at + 1]) == (on ? 0 : 255) && static_cast<unsigned char>(f4[at + 2]) == 255;
    }
  d8test::Check(moved, "window at the origin, 1 pixel per unit: the segment (3,2)-(6,2) is the blue pixels (3..6, row 5)");
  std::map<uint32_t, Tag> bad;
  std::vector<uint32_t> bo;
  uint32_t bn = 0;
  std::string wrong_order = f2;
  wrong_order[2] = 43;
  d8test::Check(ReadTiff(f2, bad, bo, bn) && !ReadTiff(std::string("MM\0*\0\0\0\x08", 8), bad, bo, bn) && !ReadTiff(f2.substr(0, 20), bad, bo, bn) && !ReadTiff(wrong_order, bad, bo, bn) && !ReadTiff("", bad, bo, bn),
                "negative control: the reader refuses a big-endian header, a cut file, a wrong version number and an empty file");
}

// D8-AUTOCAD-PLOT-0049: "Dino 8 must store plot settings (device, paper size, area, scale, orientation) as named page setups with the drawing, applicable to one or several layouts and importable."
// Sheets: ISO 216 A3 is 297 x 420 mm, A4 210 x 297, Letter (ANSI/ASME Y14.1) 8.5 x 11 in = 215.9 x 279.4; landscape swaps the two. A scale p:d is d/p drawing units per paper unit: 1:50 is 50, 2:1 is
// 0.5, 1:1 is 1; Fit has no factor. A3 landscape at 1:50 covers 420 x 50 = 21000 by 297 x 50 = 14850 millimetres of drawing; A4 landscape at 2:1 covers 297 x 0.5 = 148.5 by 210 x 0.5 = 105.
// A setup "A3-Mono" (device DWG To PDF, A3, area Extents, scale 1:50, landscape) is stored once (a second of the same name in any case is refused), found in any case, applied to two layouts (both take every value;
// a third layout is untouched), written as the line "PAGESETUP|A3-Mono|DWG To PDF|A3|EXTENTS|1:50|L" and read back equal. Invalid setups (unknown paper A5, scale 1:0, 0:1, abc, 1:, area ZZZ, empty or bar-bearing name,
// empty device) are refused. Rename to a free valid name works, to a taken name not, and a change of case alone works. Import of another drawing's text: a setup with a name already here is skipped (1 taken of 2 valid
// lines), or replaces it with overwrite (2 taken); invalid and garbage lines are skipped; Load replaces everything.
D8_EXTRA_TEST(Sq14PageSetupsNamedAndApplied) {
  double w = 0, h = 0, f = 0;
  d8test::Check(PaperSizeMm("A3", w, h) && Near(w, 297) && Near(h, 420) && PaperSizeMm(" a4 ", w, h) && Near(w, 210) && Near(h, 297) && PaperSizeMm("Letter", w, h) && Near(w, 215.9) && Near(h, 279.4) &&
                    PaperSizeMm("A0", w, h) && Near(w, 841) && Near(h, 1189) && PaperSizeMm("A1", w, h) && Near(w, 594) && Near(h, 841) && PaperSizeMm("A2", w, h) && Near(w, 420) && Near(h, 594),
                "the sheet sizes A0 to A4 and Letter");
  d8test::Check(!PaperSizeMm("A5", w, h) && !PaperSizeMm("", w, h) && !PaperSizeMm("A33", w, h), "A5, empty and A33 are not sheets");
  d8test::Check(ParsePlotScale("1:50", f) && Near(f, 50) && ParsePlotScale("2:1", f) && Near(f, 0.5) && ParsePlotScale("1:1", f) && Near(f, 1) && ParsePlotScale(" 1 : 100 ", f) && Near(f, 100) && ParsePlotScale("fit", f) && f == 0 &&
                    ParsePlotScale("0.5:3", f) && Near(f, 6),
                "scales 1:50, 2:1, 1:1, 1 : 100, 0.5:3 and Fit");
  d8test::Check(!ParsePlotScale("1:0", f) && !ParsePlotScale("0:1", f) && !ParsePlotScale("-1:2", f) && !ParsePlotScale("abc", f) && !ParsePlotScale("1:", f) && !ParsePlotScale("1", f) && !ParsePlotScale("", f) && !ParsePlotScale(":5", f),
                "bad scales are refused");
  d8test::Check(PlotAreaValid("Extents") && PlotAreaValid("layout") && PlotAreaValid("Display") && PlotAreaValid("LIMITS") && PlotAreaValid("view") && PlotAreaValid("WINDOW") && !PlotAreaValid("ZZZ") && !PlotAreaValid(""), "the plot areas");
  PageSetup a3{"A3-Mono", "DWG To PDF", "A3", "Extents", "1:50", true};
  PlotSheet sh;
  d8test::Check(SheetOf(a3, sh) && Near(sh.paper_w, 420) && Near(sh.paper_h, 297) && Near(sh.covers_w, 21000) && Near(sh.covers_h, 14850), "A3 landscape at 1:50 covers 21000 x 14850 mm of drawing");
  PageSetup a4{"A4-2x", "Plotter", "A4", "Layout", "2:1", true};
  d8test::Check(SheetOf(a4, sh) && Near(sh.paper_w, 297) && Near(sh.paper_h, 210) && Near(sh.covers_w, 148.5) && Near(sh.covers_h, 105), "A4 landscape at 2:1 covers 148.5 x 105");
  a4.landscape = false;
  d8test::Check(SheetOf(a4, sh) && Near(sh.paper_w, 210) && Near(sh.paper_h, 297) && Near(sh.covers_w, 105) && Near(sh.covers_h, 148.5), "portrait: the sheet and the covered extent swap");
  PageSetup bad = a3;
  bad.paper = "A5";
  d8test::Check(!SheetOf(bad, sh), "an unknown sheet gives no extent");

  PageSetupManager m;
  d8test::Check(m.Create(a3) && m.Size() == 1 && m.Find("a3-mono") != nullptr && m.Find(" A3-MONO ") != nullptr && m.Find("A3-Mono")->paper == "A3" && m.Find("A3-Mono")->area == "EXTENTS" && m.Find("A3-Mono")->scale == "1:50" && m.Find("A3-Mono")->landscape,
                "the setup is stored once and found in any case");
  PageSetup dup = a3;
  dup.name = "a3-MONO";
  dup.scale = "1:100";
  d8test::Check(!m.Create(dup) && m.Size() == 1 && m.Find("A3-Mono")->scale == "1:50", "the same name in another case is refused and the first stays");
  const PageSetup bads[8] = {{"X1", "D", "A5", "Layout", "1:1", false},  {"X2", "D", "A3", "Layout", "1:0", false}, {"X3", "D", "A3", "ZZZ", "1:1", false}, {"", "D", "A3", "Layout", "1:1", false},
                             {"X|5", "D", "A3", "Layout", "1:1", false}, {"X6", "", "A3", "Layout", "1:1", false}, {"X7", "D", "A3", "Layout", "abc", false}, {"X8\n9", "D", "A3", "Layout", "1:1", false}};
  bool refused = true;
  for (const PageSetup& b : bads) refused = refused && !m.Create(b);
  d8test::Check(refused && m.Size() == 1, "an unknown paper, a zero scale, a bad area, an empty name or device, a bar in the name, a bad scale text and a line break are refused");
  d8test::Check(m.Create(a4) && m.Size() == 2 && m.Names() == std::vector<std::string>({"A3-Mono", "A4-2x"}), "a second setup; the names come sorted");
  PageSetup l1, l2, l3;
  l3.name = "keep";
  std::vector<PageSetup*> two{&l1, &l2};
  d8test::Check(m.Apply("a3-mono", two) && l1.name == "A3-Mono" && l1.device == "DWG To PDF" && l1.paper == "A3" && l1.area == "EXTENTS" && l1.scale == "1:50" && l1.landscape && l2.name == l1.name && l2.paper == "A3" && l2.scale == "1:50" && l2.landscape &&
                    l3.name == "keep",
                "applied to two layouts: both take every value; a third is untouched");
  SheetOf(l1, sh);
  const double cw = sh.covers_w;
  SheetOf(l2, sh);
  d8test::Check(Near(cw, 21000) && Near(sh.covers_w, 21000) && Near(sh.paper_h, 297), "both layouts plot A3 landscape at 1:50");
  std::vector<PageSetup*> one{&l3};
  d8test::Check(!m.Apply("NoSuch", one) && l3.name == "keep" && m.Apply("A4-2x", one) && l3.paper == "A4" && !l3.landscape && l3.scale == "2:1", "an unknown name changes nothing; another setup applies to the third layout");
  const std::string text = m.Save();
  d8test::Check(text == "PAGESETUP|A3-Mono|DWG To PDF|A3|EXTENTS|1:50|L\nPAGESETUP|A4-2x|Plotter|A4|LAYOUT|2:1|P\n", "the text stored with the drawing");
  PageSetupManager order;
  PageSetup z1{"  Zed  ", "Dev", " a4 ", " layout ", " 1:1 ", false};
  PageSetup b1{"Bee", "Dev", "A3", "Display", "1:20", true};
  PageSetup a1{"Aye", "Dev", "A2", "Window", "Fit", false};
  d8test::Check(order.Create(z1) && order.Create(b1) && order.Create(a1) && order.Names() == std::vector<std::string>({"Aye", "Bee", "Zed"}), "created in the order Zed, Bee, Aye the names come sorted, and the padded name is stored trimmed");
  d8test::Check(order.Find("Zed")->name == "Zed" && order.Find("Zed")->paper == "A4" && order.Find("Zed")->area == "LAYOUT" && order.Find("Zed")->scale == "1:1" && order.Save().find("PAGESETUP|Zed|Dev|A4|LAYOUT|1:1|P") == 0,
                "the padded paper, area and scale are stored trimmed and in capitals; the file keeps the creation order");
  PageSetupManager back;
  d8test::Check(back.Load(text) == 2 && back.Save() == text && back.Find("A4-2x")->device == "Plotter" && !back.Find("A4-2x")->landscape, "read back equal");
  d8test::Check(back.Load("garbage\nPAGESETUP|Z|D|A9|Layout|1:1|P\nPAGESETUP|Z|D|A3|Layout|1:1|X\nPAGESETUP|Z|D|A3|Layout|1:1\nPAGESETUP|OK|D|A3|Layout|1:1|P\n") == 1 && back.Size() == 1 && back.Find("OK") != nullptr,
                "Load keeps only the valid line and replaces everything else");
  // Import.
  const std::string other = "PAGESETUP|A3-Mono|Other|A3|LAYOUT|1:100|P\nPAGESETUP|A1-Plot|Big|A1|WINDOW|FIT|L\nPAGESETUP|Bad|D|A5|LAYOUT|1:1|P\nnot a line\n";
  d8test::Check(m.Import(other, false) == 1 && m.Size() == 3 && m.Find("A3-Mono")->scale == "1:50" && m.Find("A3-Mono")->device == "DWG To PDF" && m.Find("A1-Plot")->scale == "FIT" && m.Find("A1-Plot")->landscape && m.Find("A1-Plot")->area == "WINDOW",
                "import skips a name that is here and takes the new valid setup");
  d8test::Check(m.Import(other, true) == 2 && m.Size() == 3 && m.Find("A3-Mono")->scale == "1:100" && m.Find("A3-Mono")->device == "Other" && !m.Find("A3-Mono")->landscape, "import with overwrite replaces the setup of the same name");
  d8test::Check(m.Rename("A1-Plot", "Sheet-A1") && m.Find("A1-Plot") == nullptr && m.Find("sheet-a1") != nullptr && m.Find("Sheet-A1")->paper == "A1", "rename to a free name");
  d8test::Check(!m.Rename("Sheet-A1", "a3-mono") && !m.Rename("Sheet-A1", "") && !m.Rename("Sheet-A1", "x|y") && !m.Rename("NoSuch", "Q") && m.Find("Sheet-A1") != nullptr, "rename to a taken, empty or bar-bearing name, or of an unknown setup, is refused");
  d8test::Check(m.Rename("Sheet-A1", "SHEET-A1") && m.Find("sheet-a1")->name == "SHEET-A1" && m.Size() == 3, "a change of case alone is allowed");
  d8test::Check(m.Delete("a4-2x") && m.Size() == 2 && !m.Delete("a4-2x") && m.Find("A4-2x") == nullptr, "delete removes once");
}

}  // namespace
