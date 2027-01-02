#pragma once

// Plot and output logic of the 2D drafting kernel (header only, namespace dino8::kernel::cad2d::sq11), written from the published file
// format and arithmetic of each part:
//  * layer transparency: alpha = 1 - percent / 100, always on the screen, in plots only when plot transparency is switched on;
//  * a raster of the selected objects and its encoding as a 24-bit device-independent bitmap (BMP: file header, info header, bottom-up
//    rows of BGR pixels padded to four bytes), with the file-name prompt rule of BMPOUT;
//  * colour-dependent plot style tables: one fixed style per colour index 1 to 255;
//  * the pixel size of a shaded plot at the Normal quality (300 dpi);
//  * the LWEIGHT command line: the current lineweight (nearest valid value, BYLAYER, BYBLOCK, DEFAULT), the list of valid values, units and display.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_geom.h"
#include "dino8/kernel/cad2d_sysvars.h"

namespace dino8::kernel::cad2d::sq11 {

struct Rgb {
  int r = 0, g = 0, b = 0;
  bool operator==(const Rgb& o) const { return r == o.r && g == o.g && b == o.b; }
};

// ===========================================================================================================================
// Layer transparency.
constexpr int kMaxLayerTransparency = 90;

class LayerTransparency {
 public:
  // 0 to 90 percent in whole numbers; anything else is refused and the layer keeps its value. A new layer is opaque.
  bool Set(const std::string& layer, int percent) {
    if (percent < 0 || percent > kMaxLayerTransparency) return false;
    pct_[layer] = percent;
    return true;
  }
  int Percent(const std::string& layer) const {
    const auto it = pct_.find(layer);
    return it == pct_.end() ? 0 : it->second;
  }
  // The opacity on the screen: always the layer's own.
  double ScreenAlpha(const std::string& layer) const { return 1.0 - Percent(layer) / 100.0; }
  // The opacity in a plot: the layer's own only when the plot transparency option is on, otherwise 1.
  double PlotAlpha(const std::string& layer, bool plot_transparency) const { return plot_transparency ? ScreenAlpha(layer) : 1.0; }

 private:
  std::map<std::string, int> pct_;
};

inline int Channel(double v) { return static_cast<int>(std::lround(v)); }
// foreground over background with opacity alpha, channel by channel, rounded to the nearest value.
inline Rgb Composite(Rgb fg, Rgb bg, double alpha) {
  return {Channel(alpha * fg.r + (1 - alpha) * bg.r), Channel(alpha * fg.g + (1 - alpha) * bg.g), Channel(alpha * fg.b + (1 - alpha) * bg.b)};
}

// ===========================================================================================================================
// BMPOUT.
struct Raster {
  int w = 0, h = 0;
  std::vector<Rgb> px;  // row 0 is the top row
  Rgb& At(int x, int y) { return px[static_cast<size_t>(y) * w + x]; }
  const Rgb& At(int x, int y) const { return px[static_cast<size_t>(y) * w + x]; }
};
struct Seg {
  P2 a, b;
  Rgb color;
  bool selected = false;
};
// The display: the world point at the lower left corner of the window and the zoom.
struct Display {
  P2 lower_left;
  double pixels_per_unit = 1;
  int w = 0, h = 0;
};
// The pixel of a world point as the screen shows it: x grows to the right, y downward from the top row.
inline void ScreenPixel(const Display& d, P2 p, int& px, int& py) {
  px = static_cast<int>(std::floor((p.x - d.lower_left.x) * d.pixels_per_unit));
  py = d.h - 1 - static_cast<int>(std::floor((p.y - d.lower_left.y) * d.pixels_per_unit));
}
// Draws the selected segments (and only those) on the background with the screen mapping, one pixel wide (Bresenham lines).
inline Raster RenderSelected(const std::vector<Seg>& segs, const Display& d, Rgb background) {
  Raster r;
  r.w = d.w;
  r.h = d.h;
  r.px.assign(static_cast<size_t>(d.w) * d.h, background);
  for (const Seg& s : segs) {
    if (!s.selected) continue;
    int x0, y0, x1, y1;
    ScreenPixel(d, s.a, x0, y0);
    ScreenPixel(d, s.b, x1, y1);
    const int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while (true) {
      if (x0 >= 0 && x0 < r.w && y0 >= 0 && y0 < r.h) r.At(x0, y0) = s.color;
      if (x0 == x1 && y0 == y1) break;
      const int e2 = 2 * err;
      if (e2 >= dy) { err += dy; x0 += sx; }
      if (e2 <= dx) { err += dx; y0 += sy; }
    }
  }
  return r;
}

namespace detail {
inline void Put32(std::string& s, uint32_t v) {
  for (int i = 0; i < 4; ++i) s.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
}
inline void Put16(std::string& s, uint16_t v) {
  s.push_back(static_cast<char>(v & 0xFF));
  s.push_back(static_cast<char>((v >> 8) & 0xFF));
}
}  // namespace detail

// A 24-bit uncompressed bitmap file: 14-byte file header ("BM", file size, two reserved words, pixel data offset 54), 40-byte info header
// (size 40, width, height > 0 meaning bottom-up rows, 1 plane, 24 bits, no compression, image size, pixels per metre from the dpi, no
// palette), then the rows from the bottom to the top, each pixel as blue, green, red, each row padded with zero bytes to a multiple of four.
inline std::string EncodeBmp24(const Raster& r, double dpi) {
  const uint32_t row = static_cast<uint32_t>((r.w * 3 + 3) / 4 * 4);
  const uint32_t image = row * static_cast<uint32_t>(r.h);
  const uint32_t ppm = static_cast<uint32_t>(std::lround(dpi / 0.0254));
  std::string s = "BM";
  detail::Put32(s, 54 + image);
  detail::Put16(s, 0);
  detail::Put16(s, 0);
  detail::Put32(s, 54);
  detail::Put32(s, 40);
  detail::Put32(s, static_cast<uint32_t>(r.w));
  detail::Put32(s, static_cast<uint32_t>(r.h));
  detail::Put16(s, 1);
  detail::Put16(s, 24);
  detail::Put32(s, 0);
  detail::Put32(s, image);
  detail::Put32(s, ppm);
  detail::Put32(s, ppm);
  detail::Put32(s, 0);
  detail::Put32(s, 0);
  for (int y = r.h - 1; y >= 0; --y) {
    for (int x = 0; x < r.w; ++x) {
      const Rgb& p = r.At(x, y);
      s.push_back(static_cast<char>(p.b));
      s.push_back(static_cast<char>(p.g));
      s.push_back(static_cast<char>(p.r));
    }
    for (uint32_t k = static_cast<uint32_t>(r.w) * 3; k < row; ++k) s.push_back('\0');
  }
  return s;
}

// How BMPOUT asks for the file name: a file dialog when FILEDIA is not 0, prompts on the command line when it is 0; a name already typed
// is used as it is, and a typed "~" asks for the dialog in either case.
inline std::string BmpoutFileMode(int filedia, const std::string& typed) {
  if (typed == "~") return "dialog";
  if (!typed.empty()) return "typed";
  return filedia != 0 ? "dialog" : "command line";
}

// ===========================================================================================================================
// Color-dependent plot style tables.
enum class LineEnd { Object, Butt, Square, Round, Diamond };
enum class LineJoin { Object, Miter, Bevel, Round, Diamond };
enum class FillStyle { Object, Solid, Checkerboard, Crosshatch, Diamonds, HorizontalBars, SlantLeft, SlantRight, SquareDots, VerticalBars };

struct PlotStyle {
  int color = -1;               // plotted color as 0xRRGGBB, or -1 to plot the object's own color
  bool dither = true;
  bool grayscale = false;
  int pen = 0;                  // 0 automatic, otherwise 1 to 32
  int screening = 100;          // 0 to 100 percent of full ink
  std::string linetype;         // empty: the object's
  double lineweight_mm = -1;    // negative: the object's
  LineEnd end = LineEnd::Object;
  LineJoin join = LineJoin::Object;
  FillStyle fill = FillStyle::Object;
};
struct PlotObject {
  int aci = 7;
  Rgb color;
  std::string linetype = "Continuous";
  double lineweight_mm = 0.25;
  LineEnd end = LineEnd::Round;
  LineJoin join = LineJoin::Round;
  FillStyle fill = FillStyle::Solid;
};
struct PlottedObject {
  Rgb color;
  bool dither = true;
  int pen = 0;
  std::string linetype;
  double lineweight_mm = 0;
  LineEnd end = LineEnd::Round;
  LineJoin join = LineJoin::Round;
  FillStyle fill = FillStyle::Solid;
};

class PlotStyleTable {
 public:
  // The style of colour index 1 to 255; refused (nothing changes) for another index, a screening outside 0 to 100, a pen outside 0 to 32,
  // a color above 0xFFFFFF or below -1.
  bool Set(int index, const PlotStyle& s) {
    if (index < 1 || index > 255) return false;
    if (s.screening < 0 || s.screening > 100 || s.pen < 0 || s.pen > 32 || s.color < -1 || s.color > 0xFFFFFF) return false;
    styles_[index] = s;
    return true;
  }
  const PlotStyle& Get(int index) const {
    static const PlotStyle none;
    const auto it = styles_.find(index);
    return it == styles_.end() ? none : it->second;
  }
  // What an object with colour index o.aci plots as. The color: the style's color or the object's; then gray (0.299 R + 0.587 G + 0.114 B,
  // the ITU-R BT.601 luma, rounded) when the style says grayscale; then screened toward white: c' = 255 - (255 - c) x screening / 100.
  PlottedObject Apply(const PlotObject& o) const {
    const PlotStyle& s = Get(o.aci);
    PlottedObject p;
    Rgb c = o.color;
    if (s.color >= 0) c = {(s.color >> 16) & 0xFF, (s.color >> 8) & 0xFF, s.color & 0xFF};
    if (s.grayscale) {
      const int y = Channel(0.299 * c.r + 0.587 * c.g + 0.114 * c.b);
      c = {y, y, y};
    }
    auto screen = [&](int v) { return Channel(255.0 - (255.0 - v) * s.screening / 100.0); };
    p.color = {screen(c.r), screen(c.g), screen(c.b)};
    p.dither = s.dither;
    p.pen = s.pen;
    p.linetype = s.linetype.empty() ? o.linetype : s.linetype;
    p.lineweight_mm = s.lineweight_mm >= 0 ? s.lineweight_mm : o.lineweight_mm;
    p.end = s.end == LineEnd::Object ? o.end : s.end;
    p.join = s.join == LineJoin::Object ? o.join : s.join;
    p.fill = s.fill == FillStyle::Object ? o.fill : s.fill;
    return p;
  }

 private:
  std::map<int, PlotStyle> styles_;
};

// ===========================================================================================================================
// Shaded plots.
// The dots per inch of a named shade plot quality: 300 for Normal (any case); 0 for a name that is not known.
inline int ShadePlotDpi(const std::string& quality) {
  std::string u;
  for (char c : quality) u.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
  return u == "NORMAL" ? 300 : 0;
}
// The size in pixels of a shaded plot of a sheet given in millimetres: each side / 25.4 x dpi, rounded to the nearest pixel.
inline bool ShadePlotPixels(double width_mm, double height_mm, const std::string& quality, int& px_w, int& px_h) {
  const int dpi = ShadePlotDpi(quality);
  if (dpi == 0 || !(width_mm > 0) || !(height_mm > 0)) return false;
  px_w = static_cast<int>(std::lround(width_mm / 25.4 * dpi));
  px_h = static_cast<int>(std::lround(height_mm / 25.4 * dpi));
  return true;
}

// ===========================================================================================================================
// The LWEIGHT command line.
struct LweightResult {
  bool ok = false;
  std::vector<std::string> list;  // the lines of "?"
};

// One entry: BYLAYER, BYBLOCK or DEFAULT (each may be cut to three letters, any case) sets the current lineweight CELWEIGHT to -1, -2 or -3; a
// number is a width in the current units (millimetres for LWUNITS 1, inches for 0) and sets CELWEIGHT to the nearest of the 24 standard values (the
// lower one on a tie); a width below 0 or above 2.11 mm is refused; "?" lists the valid values in the current units, smallest first; UNITS MM or
// UNITS IN sets LWUNITS (1 or 0); DISPLAY ON or OFF sets LWDISPLAY. A refused entry changes nothing.
inline LweightResult LweightCommand(sv::Store& s, LineweightSettings& lw, const std::string& input) {
  LweightResult r;
  std::vector<std::string> t;
  size_t i = 0;
  while (i < input.size()) {
    while (i < input.size() && std::isspace(static_cast<unsigned char>(input[i]))) ++i;
    size_t j = i;
    while (j < input.size() && !std::isspace(static_cast<unsigned char>(input[j]))) ++j;
    if (j > i) t.push_back(input.substr(i, j - i));
    i = j;
  }
  if (t.empty()) return r;
  const std::string w = sv::Up(t[0]);
  auto kw = [&](const char* full) { return w.size() >= 3 && w.size() <= std::string(full).size() && std::string(full).compare(0, w.size(), w) == 0; };
  if (t.size() == 1) {
    if (kw("BYLAYER")) { r.ok = s.SetNumber("CELWEIGHT", kLwByLayer) == sv::Res::Ok; return r; }
    if (kw("BYBLOCK")) { r.ok = s.SetNumber("CELWEIGHT", kLwByBlock) == sv::Res::Ok; return r; }
    if (kw("DEFAULT")) { r.ok = s.SetNumber("CELWEIGHT", kLwDefault) == sv::Res::Ok; return r; }
    if (w == "?") {
      for (int h : StandardLineweights()) r.list.push_back(FormatLineweight(h, lw.lwunits));
      r.ok = true;
      return r;
    }
    double v = 0;
    if (!sv::ParseReal(w, v) || v < 0) return r;
    const double hundredths = lw.lwunits == 1 ? v * 100.0 : v * 25.4 * 100.0;
    const int n = NearestStandardLineweight(hundredths);
    if (n < 0) return r;
    r.ok = s.SetNumber("CELWEIGHT", n) == sv::Res::Ok;
    return r;
  }
  if (t.size() == 2) {
    const std::string v = sv::Up(t[1]);
    if (w == "UNITS" && (v == "MM" || v == "IN")) { r.ok = SetLwunits(lw, v == "MM" ? 1 : 0); return r; }
    if (w == "DISPLAY" && (v == "ON" || v == "OFF")) { lw.lwdisplay = v == "ON"; r.ok = true; return r; }
  }
  return r;
}

}  // namespace dino8::kernel::cad2d::sq11
