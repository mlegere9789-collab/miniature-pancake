// SQ11 drafting: layer transparency, BMPOUT, colour-dependent plot style tables and shaded plot size of include/dino8/kernel/cad2d_sq11_plot.h.
// Expected values come from the arithmetic of alpha blending, the published layout of the Windows bitmap file format and the luma formula of
// ITU-R BT.601, worked out in the comment above each test.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq11_plot.h"
#include "sq9_drafting_support.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::cad2d::sq11;
using dino8::kernel::cad2d::P2;
using sq9::Near;

unsigned U32(const std::string& s, size_t at) {
  return static_cast<unsigned char>(s[at]) | (static_cast<unsigned>(static_cast<unsigned char>(s[at + 1])) << 8) | (static_cast<unsigned>(static_cast<unsigned char>(s[at + 2])) << 16) |
         (static_cast<unsigned>(static_cast<unsigned char>(s[at + 3])) << 24);
}
unsigned U16(const std::string& s, size_t at) { return static_cast<unsigned char>(s[at]) | (static_cast<unsigned>(static_cast<unsigned char>(s[at + 1])) << 8); }

// D8-AUTOCAD-LAYER-0019: "Provide per-layer transparency from 0 to 90 percent that always affects screen display and affects plots only when the
// plot transparency option is switched on."
// alpha = 1 - percent/100: a layer at 50 % has alpha 0.5, at 25 % 0.75, at 90 % 0.1, at 0 % (and a layer never set) 1. The screen always uses it; a plot only with the
// option on, otherwise 1. Whole percentages 0 to 90 are accepted, 91, -1 are refused and the old value stays. Blending a colour over a background channel by channel
// alpha x fg + (1 - alpha) x bg, rounded: red (255,0,0) over white at 0.75 = (255, 0.25 x 255 = 63.75 -> 64, 64); at 0.5 over white (255, 127.5 -> 128, 128);
// (200,100,0) over black at 0.1 = (20, 10, 0).
D8_EXTRA_TEST(Sq11DraftingLayerTransparency) {
  LayerTransparency t;
  d8test::Check(Near(t.ScreenAlpha("A"), 1.0) && t.Percent("A") == 0, "a layer never set is opaque");
  d8test::Check(t.Set("B", 50) && t.Set("C", 90) && t.Set("D", 25) && t.Set("E", 0), "0, 25, 50 and 90 percent accepted");
  d8test::Check(!t.Set("C", 91) && t.Percent("C") == 90, "91 percent refused, 90 kept");
  d8test::Check(!t.Set("C", -1) && t.Percent("C") == 90, "-1 percent refused, 90 kept");
  d8test::Check(!t.Set("F", 100) && t.Percent("F") == 0, "100 percent refused for a new layer");
  d8test::Check(Near(t.ScreenAlpha("B"), 0.5, 1e-15) && Near(t.ScreenAlpha("C"), 0.1, 1e-12) && Near(t.ScreenAlpha("D"), 0.75, 1e-15) && Near(t.ScreenAlpha("E"), 1.0, 1e-15), "screen alpha 1 - p/100");
  d8test::Check(Near(t.PlotAlpha("B", true), 0.5, 1e-15) && Near(t.PlotAlpha("D", true), 0.75, 1e-15), "with plot transparency on the plot uses the layer alpha");
  d8test::Check(Near(t.PlotAlpha("B", false), 1.0) && Near(t.PlotAlpha("C", false), 1.0) && Near(t.PlotAlpha("D", false), 1.0), "with plot transparency off the plot is opaque");
  d8test::Check(Near(t.ScreenAlpha("B"), 0.5, 1e-15), "the screen is unaffected by the plot option");
  const Rgb white{255, 255, 255}, black{0, 0, 0};
  d8test::Check(Composite({255, 0, 0}, white, t.ScreenAlpha("D")) == Rgb{255, 64, 64}, "red over white at 0.75");
  d8test::Check(Composite({255, 0, 0}, white, t.ScreenAlpha("B")) == Rgb{255, 128, 128}, "red over white at 0.5");
  d8test::Check(Composite({200, 100, 0}, black, t.ScreenAlpha("C")) == Rgb{20, 10, 0}, "(200,100,0) over black at 0.1");
  d8test::Check(Composite({200, 100, 0}, black, t.PlotAlpha("C", false)) == Rgb{200, 100, 0}, "the plot without the option keeps the colour");
  d8test::Check(Composite({10, 20, 30}, {250, 240, 230}, 1.0) == Rgb{10, 20, 30} && Composite({10, 20, 30}, {250, 240, 230}, 0.0) == Rgb{250, 240, 230}, "alpha 1 and 0");
}

// D8-AUTOCAD-PLOT-0025: "The program must provide BMPOUT to save the selected objects as a device-independent bitmap that matches the screen display,
// using a file dialog or command-line prompts when FILEDIA is 0."
// Display: 5 x 3 pixels, 1 pixel per unit, lower left (0,0); the screen shows world (x, y) at column floor(x) and row 3 - 1 - floor(y) from the top.
// Selected: red horizontal (0.5,0.5)-(3.5,0.5) -> row 2 columns 0..3; blue vertical (4.5,0.5)-(4.5,2.5) -> column 4 rows 2, 1, 0; yellow 45-degree
// (0.5,1.5)-(1.5,2.5) -> (0,1) and (1,0). The unselected green line (0.5,1.5)-(3.5,1.5) is not drawn. Background white. The file by the Windows bitmap layout:
// "BM", size 14 + 40 + 16 x 3 = 102 (rows of 5 x 3 = 15 bytes padded to 16), reserved 0, pixel offset 54, header size 40, width 5, height 3, planes 1, 24 bits, no
// compression, image size 48, pixels per metre round(96 / 0.0254) = 3780 = 0x0EC4 twice, no palette; then the bottom row first, blue-green-red per pixel.
// Row sizes: width 1 -> 3 bytes + 1 pad, 2 -> 6 + 2, 3 -> 9 + 3, 4 -> 12 + 0, 5 -> 15 + 1. A line that leaves the window is clipped at its edges.
D8_EXTRA_TEST(Sq11DraftingBmpout) {
  const Rgb white{255, 255, 255}, red{255, 0, 0}, blue{0, 0, 255}, yellow{255, 255, 0}, green{0, 255, 0};
  Display d;
  d.lower_left = {0, 0};
  d.pixels_per_unit = 1;
  d.w = 5;
  d.h = 3;
  std::vector<Seg> segs;
  segs.push_back({{0.5, 0.5}, {3.5, 0.5}, red, true});
  segs.push_back({{4.5, 0.5}, {4.5, 2.5}, blue, true});
  segs.push_back({{0.5, 1.5}, {1.5, 2.5}, yellow, true});
  segs.push_back({{0.5, 1.5}, {3.5, 1.5}, green, false});
  const Raster r = RenderSelected(segs, d, white);
  d8test::Check(r.w == 5 && r.h == 3 && r.px.size() == 15, "raster 5 x 3");
  bool image = true;
  for (int y = 0; y < 3; ++y)
    for (int x = 0; x < 5; ++x) {
      Rgb want = white;
      if (y == 2 && x < 4) want = red;
      if (x == 4) want = blue;
      if ((x == 0 && y == 1) || (x == 1 && y == 0)) want = yellow;
      image = image && r.At(x, y) == want;
    }
  d8test::Check(image, "the selected objects at the screen pixels, the unselected one absent");
  const unsigned char header[54] = {0x42, 0x4D, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x00, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x18, 0x00,
                                    0x00, 0x00, 0x00, 0x00, 0x30, 0x00, 0x00, 0x00, 0xC4, 0x0E, 0x00, 0x00, 0xC4, 0x0E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
  // pixel rows from the bottom: image row 2, row 1, row 0 (blue, green, red per pixel, one pad byte)
  const unsigned char data[48] = {0x00, 0x00, 0xFF, 0x00, 0x00, 0xFF, 0x00, 0x00, 0xFF, 0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0x00,
                                  0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00,
                                  0xFF, 0xFF, 0xFF, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00};
  std::string want_file(reinterpret_cast<const char*>(header), sizeof header);
  want_file += std::string(reinterpret_cast<const char*>(data), sizeof data);
  const std::string bmp = EncodeBmp24(r, 96.0);
  d8test::Check(bmp.size() == 102, "file size 54 + 48");
  d8test::Check(bmp.compare(0, 54, want_file, 0, 54) == 0, "the 54 header bytes are exactly those of the Windows bitmap layout");
  d8test::Check(bmp.compare(54, 16, want_file, 54, 16) == 0, "the bottom row: four red pixels, one blue, one pad byte (blue-green-red order)");
  d8test::Check(bmp.compare(70, 16, want_file, 70, 16) == 0 && bmp.compare(86, 16, want_file, 86, 16) == 0, "the middle row (yellow at the left) and the top row (yellow second)");
  // an independent reading of the pixel data by the layout rules
  const size_t rowbytes = (5 * 3 + 3) / 4 * 4;
  bool pixels = rowbytes == 16;
  for (int y = 0; y < 3; ++y)
    for (int x = 0; x < 5; ++x) {
      const size_t at = 54 + static_cast<size_t>(2 - y) * rowbytes + static_cast<size_t>(x) * 3;
      const Rgb got{static_cast<unsigned char>(bmp[at + 2]), static_cast<unsigned char>(bmp[at + 1]), static_cast<unsigned char>(bmp[at])};
      pixels = pixels && got == r.At(x, y);
    }
  for (int y = 0; y < 3; ++y) pixels = pixels && bmp[54 + y * 16 + 15] == '\0';
  d8test::Check(pixels, "reading rows bottom to top, three bytes per pixel as blue green red, matches the raster; pad bytes are zero");
  d8test::Check(U32(bmp, 38) == 3780 && U32(bmp, 42) == 3780, "96 dpi is 3780 pixels per metre");
  d8test::Check(U32(EncodeBmp24(r, 300.0), 38) == 11811, "300 dpi is 11811 pixels per metre");
  // row padding
  const int widths[5] = {1, 2, 3, 4, 5};
  const unsigned rows[5] = {4, 8, 12, 12, 16};
  for (int i = 0; i < 5; ++i) {
    Raster q;
    q.w = widths[i];
    q.h = 2;
    q.px.assign(static_cast<size_t>(q.w) * 2, {1, 2, 3});
    const std::string f = EncodeBmp24(q, 96.0);
    d8test::Check(f.size() == 54 + rows[i] * 2 && U32(f, 2) == f.size() && U32(f, 34) == rows[i] * 2 && U32(f, 18) == static_cast<unsigned>(q.w) && U32(f, 22) == 2 && U16(f, 26) == 1 && U16(f, 28) == 24 && U32(f, 30) == 0,
                  ("width " + std::to_string(q.w) + ": padded rows").c_str());
    d8test::Check(f[54] == 3 && f[55] == 2 && f[56] == 1, "pixel bytes are blue, green, red");
  }
  // clipping at the window edges
  std::vector<Seg> outside{{{-5, 0.5}, {2.5, 0.5}, red, true}, {{3.5, 2.5}, {9, 2.5}, blue, true}};
  const Raster c = RenderSelected(outside, d, white);
  bool cut = true;
  for (int y = 0; y < 3; ++y)
    for (int x = 0; x < 5; ++x) {
      Rgb want = white;
      if (y == 2 && x <= 2) want = red;
      if (y == 0 && x >= 3) want = blue;
      cut = cut && c.At(x, y) == want;
    }
  d8test::Check(cut, "a line leaving the window is cut at its edge and touches no other pixel");
  // Slanted lines on an 8 x 3 window (1 pixel per unit): the pixels of the line from pixel (0,0) to (7,2) are, for each column x, the row nearest to 2x/7 (no column is a tie):
  // x = 0..7 gives 0, 0.29, 0.57, 0.86, 1.14, 1.43, 1.71, 2 -> rows 0, 0, 1, 1, 1, 1, 2, 2. Drawn in either direction it is the same pixel set (row 0 is the top: world y = 2.5 down to 0.5);
  // the line from the lower left to the upper right gives rows 2, 2, 1, 1, 1, 1, 0, 0. A steep line on a 3 x 8 window from pixel (0,0) to (2,7): for each row y the column nearest to 2y/7:
  // 0, 0, 1, 1, 1, 1, 2, 2.
  Display wide = d;
  wide.w = 8;
  for (int dir = 0; dir < 2; ++dir) {
    const std::vector<Seg> down{dir == 0 ? Seg{{0.5, 2.5}, {7.5, 0.5}, red, true} : Seg{{7.5, 0.5}, {0.5, 2.5}, red, true}};
    const Raster sl = RenderSelected(down, wide, white);
    const int rows[8] = {0, 0, 1, 1, 1, 1, 2, 2};
    bool same = true;
    for (int y = 0; y < 3; ++y)
      for (int x = 0; x < 8; ++x) same = same && (sl.At(x, y) == (rows[x] == y ? red : white));
    d8test::Check(same, dir == 0 ? "a shallow line going down to the right is the nearest-pixel line" : "the same line drawn from its other end is the same pixel set");
  }
  const std::vector<Seg> up{{{0.5, 0.5}, {7.5, 2.5}, blue, true}};
  const Raster su = RenderSelected(up, wide, white);
  const int up_rows[8] = {2, 2, 1, 1, 1, 1, 0, 0};
  bool up_same = true;
  for (int y = 0; y < 3; ++y)
    for (int x = 0; x < 8; ++x) up_same = up_same && (su.At(x, y) == (up_rows[x] == y ? blue : white));
  d8test::Check(up_same, "a shallow line going up to the right is the nearest-pixel line");
  Display tall = d;
  tall.w = 3;
  tall.h = 8;
  const std::vector<Seg> steep{{{0.5, 7.5}, {2.5, 0.5}, yellow, true}};
  const Raster st = RenderSelected(steep, tall, white);
  const int cols[8] = {0, 0, 1, 1, 1, 1, 2, 2};
  bool steep_same = true;
  for (int y = 0; y < 8; ++y)
    for (int x = 0; x < 3; ++x) steep_same = steep_same && (st.At(x, y) == (cols[y] == x ? yellow : white));
  d8test::Check(steep_same, "a steep line is the nearest-pixel line");
  // the display zoom: 2 pixels per unit puts (1.25, 0.75) at column 2, row 3 - 1 - 1 = 1
  Display z = d;
  z.pixels_per_unit = 2;
  z.w = 6;
  int px = -1, py = -1;
  ScreenPixel(z, {1.25, 0.75}, px, py);
  d8test::Check(px == 2 && py == 1, "zoom 2: world (1.25,0.75) is column 2, row 1 of 3");
  Display o = d;
  o.lower_left = {10, 20};
  ScreenPixel(o, {12.5, 20.5}, px, py);
  d8test::Check(px == 2 && py == 2, "a shifted window: (12.5,20.5) is column 2, bottom row");
  d8test::Check(BmpoutFileMode(1, "") == "dialog" && BmpoutFileMode(0, "") == "command line", "FILEDIA 1 opens the dialog, 0 prompts on the command line");
  d8test::Check(BmpoutFileMode(0, "a.bmp") == "typed" && BmpoutFileMode(1, "a.bmp") == "typed", "a typed name is used as given");
  d8test::Check(BmpoutFileMode(0, "~") == "dialog" && BmpoutFileMode(1, "~") == "dialog", "a typed ~ asks for the dialog");
  d8test::Check(BmpoutFileMode(2, "") == "dialog" && BmpoutFileMode(-1, "") == "dialog", "any FILEDIA other than 0 is the dialog");
}

// D8-AUTOCAD-PLOT-0004: "Support color-dependent plot style tables (CTB) with one fixed style per color index that sets plotted color, dithering,
// grayscale, pen, screening, linetype, lineweight, line end and join style, and fill style."
// One style for each colour index 1 to 255 (0 and 256 are refused; the pen is 0 for automatic or 1 to 32; screening 0 to 100). An object plots by the style of its colour index
// alone: what the style leaves unset (colour -1, empty linetype, negative lineweight, end/join/fill Object) is the object's own, whatever the object is. Colour: the style's 0xRRGGBB
// or the object's; then grayscale gives every channel round(0.299 R + 0.587 G + 0.114 B) (ITU-R BT.601); then screening s: c' = 255 - (255 - c) x s / 100 (rounded).
//  yellow (255,255,0) grayscale: 0.299 x 255 + 0.587 x 255 = 76.245 + 149.685 = 225.93 -> (226,226,226).
//  green (0,255,0) at 50 %: (255 - 255 x 0.5 = 127.5 -> 128, 255, 128). Black at 25 %: 255 - 255 x 0.25 = 255 - 63.75 = 191.25 -> 191.
//  Screening 0 gives white, 100 keeps the colour. Style colour red (0xFF0000) over a blue object, grayscale and 50 %: gray round(0.299 x 255 = 76.245) = 76, then
//  255 - (255 - 76) x 0.5 = 165.5 -> 166: (166,166,166).
// A style for index 10: pen 7, linetype HIDDEN, lineweight 0.35, end square, join bevel, fill crosshatch, no dither: every object of colour 10 gets exactly those, one of colour 11 gets
// its own. A lineweight of 0 is a set value (thinnest line), not "use the object's". A refused Set leaves the earlier style.
D8_EXTRA_TEST(Sq11DraftingPlotStyleTable) {
  PlotStyleTable t;
  PlotObject o;
  o.aci = 5;
  o.color = {0, 0, 255};
  o.linetype = "DASHED";
  o.lineweight_mm = 0.5;
  o.end = LineEnd::Butt;
  o.join = LineJoin::Miter;
  o.fill = FillStyle::Solid;
  PlottedObject p = t.Apply(o);
  d8test::Check(p.color == Rgb{0, 0, 255} && p.linetype == "DASHED" && Near(p.lineweight_mm, 0.5) && p.end == LineEnd::Butt && p.join == LineJoin::Miter && p.fill == FillStyle::Solid && p.dither && p.pen == 0,
                "a colour with no style plots as the object is");
  PlotStyle g;
  g.color = 0x00FF00;
  d8test::Check(t.Set(1, g), "style 1 set");
  o.aci = 1;
  o.color = {255, 0, 0};
  p = t.Apply(o);
  d8test::Check(p.color == Rgb{0, 255, 0} && p.linetype == "DASHED" && Near(p.lineweight_mm, 0.5), "style colour replaces the object colour, the rest stays the object's");
  o.linetype = "CENTER";
  o.lineweight_mm = 1.0;
  p = t.Apply(o);
  d8test::Check(p.color == Rgb{0, 255, 0} && p.linetype == "CENTER" && Near(p.lineweight_mm, 1.0), "another object of colour 1 gets the same colour");
  o.aci = 2;
  p = t.Apply(o);
  d8test::Check(p.color == Rgb{255, 0, 0}, "colour 2 has no style: the object's red stays");
  PlotStyle gray;
  gray.grayscale = true;
  d8test::Check(t.Set(2, gray), "style 2 set");
  o.aci = 2;
  o.color = {255, 255, 0};
  p = t.Apply(o);
  d8test::Check(p.color == Rgb{226, 226, 226}, "grayscale of yellow is 226");
  o.color = {0, 0, 0};
  p = t.Apply(o);
  d8test::Check(p.color == Rgb{0, 0, 0}, "grayscale of black");
  o.color = {255, 255, 255};
  p = t.Apply(o);
  d8test::Check(p.color == Rgb{255, 255, 255}, "grayscale of white");
  o.color = {0, 0, 255};
  p = t.Apply(o);
  d8test::Check(p.color == Rgb{29, 29, 29}, "grayscale of blue is round(0.114 x 255 = 29.07) = 29");
  PlotStyle scr;
  scr.screening = 50;
  d8test::Check(t.Set(3, scr), "style 3 set");
  o.aci = 3;
  o.color = {0, 255, 0};
  p = t.Apply(o);
  d8test::Check(p.color == Rgb{128, 255, 128}, "50 % screening of green");
  o.color = {0, 0, 0};
  scr.screening = 25;
  t.Set(3, scr);
  p = t.Apply(o);
  d8test::Check(p.color == Rgb{191, 191, 191}, "25 % screening of black");
  scr.screening = 0;
  t.Set(3, scr);
  o.color = {10, 20, 30};
  d8test::Check(t.Apply(o).color == Rgb{255, 255, 255}, "0 % screening is white");
  scr.screening = 100;
  t.Set(3, scr);
  d8test::Check(t.Apply(o).color == Rgb{10, 20, 30}, "100 % screening keeps the colour");
  PlotStyle all;
  all.color = 0xFF0000;
  all.grayscale = true;
  all.screening = 50;
  d8test::Check(t.Set(4, all), "style 4 set");
  o.aci = 4;
  o.color = {0, 0, 255};
  d8test::Check(t.Apply(o).color == Rgb{166, 166, 166}, "colour, then grayscale, then screening");
  PlotStyle full;
  full.dither = false;
  full.pen = 7;
  full.linetype = "HIDDEN";
  full.lineweight_mm = 0.35;
  full.end = LineEnd::Square;
  full.join = LineJoin::Bevel;
  full.fill = FillStyle::Crosshatch;
  d8test::Check(t.Set(10, full), "style 10 set");
  o.aci = 10;
  o.color = {1, 2, 3};
  p = t.Apply(o);
  d8test::Check(!p.dither && p.pen == 7 && p.linetype == "HIDDEN" && Near(p.lineweight_mm, 0.35) && p.end == LineEnd::Square && p.join == LineJoin::Bevel && p.fill == FillStyle::Crosshatch && p.color == Rgb{1, 2, 3},
                "every field of style 10 reaches an object of colour 10");
  o.aci = 11;
  p = t.Apply(o);
  d8test::Check(p.dither && p.pen == 0 && p.linetype == "CENTER" && Near(p.lineweight_mm, 1.0) && p.end == LineEnd::Butt && p.join == LineJoin::Miter && p.fill == FillStyle::Solid, "colour 11 keeps its own settings");
  full.lineweight_mm = 0.0;
  t.Set(10, full);
  o.aci = 10;
  d8test::Check(Near(t.Apply(o).lineweight_mm, 0.0), "a lineweight of 0 is a set value");
  PlotStyle edge;
  edge.pen = 32;
  edge.screening = 100;
  edge.color = 0xFFFFFF;
  d8test::Check(t.Set(255, edge) && t.Set(1, edge) && t.Get(255).pen == 32, "index 255, pen 32 and the largest colour are accepted");
  PlotStyle black;
  black.color = 0x000000;
  d8test::Check(t.Set(20, black), "style 20 set");
  o.aci = 20;
  o.color = {200, 100, 50};
  d8test::Check(t.Apply(o).color == Rgb{0, 0, 0}, "a style colour of black (0x000000) is a set colour");
  d8test::Check(t.Get(254).pen == 0 && t.Get(254).screening == 100, "index 254 is untouched by index 255");
  const PlotStyle before = t.Get(10);
  PlotStyle bad = full;
  bad.pen = 33;
  d8test::Check(!t.Set(10, bad) && t.Get(10).pen == before.pen, "pen 33 refused, style kept");
  bad = full;
  bad.pen = -1;
  d8test::Check(!t.Set(10, bad), "pen -1 refused");
  bad = full;
  bad.screening = 101;
  d8test::Check(!t.Set(10, bad), "screening 101 refused");
  bad.screening = -1;
  d8test::Check(!t.Set(10, bad), "screening -1 refused");
  bad = full;
  bad.color = 0x1000000;
  d8test::Check(!t.Set(10, bad), "colour above 0xFFFFFF refused");
  bad.color = -2;
  d8test::Check(!t.Set(10, bad), "colour below -1 refused");
  d8test::Check(!t.Set(0, full) && !t.Set(256, full) && !t.Set(-3, full), "indexes 0, 256 and -3 refused");
  d8test::Check(t.Set(1, full) && t.Set(255, full), "indexes 1 and 255 accepted");
}

// D8-AUTOCAD-CENSUS-1169: "Dino 8 provides the Shade plot quality Normal setting: normal quality at 300 dpi."
// Normal (any case) = 300 dots per inch; an unknown name gives 0. The pixel size of a sheet: side in mm / 25.4 x 300, rounded: A4 210 x 297 mm = 2480.31 x 3507.87 -> 2480 x 3508;
// Letter 215.9 x 279.4 mm = 8.5 x 11 in = 2550 x 3300; a 25.4 mm square is 300 x 300. Refused: another quality, a non-positive side (the outputs stay untouched).
D8_EXTRA_TEST(Sq11DraftingShadePlotNormal) {
  d8test::Check(ShadePlotDpi("Normal") == 300 && ShadePlotDpi("normal") == 300 && ShadePlotDpi("NORMAL") == 300, "Normal is 300 dpi in any case");
  d8test::Check(ShadePlotDpi("Draft") == 0 && ShadePlotDpi("") == 0 && ShadePlotDpi("Norma") == 0 && ShadePlotDpi("Normal ") == 0, "other names are not Normal");
  int w = -1, h = -1;
  d8test::Check(ShadePlotPixels(210, 297, "Normal", w, h) && w == 2480 && h == 3508, "A4 at Normal is 2480 x 3508");
  d8test::Check(ShadePlotPixels(297, 210, "Normal", w, h) && w == 3508 && h == 2480, "A4 landscape at Normal is 3508 x 2480 (the width rounds up too)");
  d8test::Check(ShadePlotPixels(215.9, 279.4, "normal", w, h) && w == 2550 && h == 3300, "Letter at Normal is 2550 x 3300");
  d8test::Check(ShadePlotPixels(25.4, 25.4, "Normal", w, h) && w == 300 && h == 300, "25.4 mm is 300 pixels");
  w = h = -1;
  d8test::Check(!ShadePlotPixels(210, 297, "Draft", w, h) && w == -1 && h == -1, "another quality is refused, outputs untouched");
  d8test::Check(!ShadePlotPixels(0, 297, "Normal", w, h) && !ShadePlotPixels(210, 0, "Normal", w, h) && !ShadePlotPixels(-5, 297, "Normal", w, h) && !ShadePlotPixels(210, -1, "Normal", w, h) && w == -1 && h == -1, "a non-positive side is refused");
}

}  // namespace
