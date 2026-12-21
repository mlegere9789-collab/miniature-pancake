#pragma once

// Plot-side logic of the SQ14 drafting squad (header only, namespace dino8::kernel::cad2d::sq14), written from the public file-format and paper-size standards:
//  * TIFOUT: a baseline TIFF 6.0 image (uncompressed, 8-bit RGB, little-endian, one strip) of the selected objects or of every object in the viewports, with the screen mapping of BMPOUT;
//  * named page setups (device, paper size, plot area, scale, orientation) stored with the drawing as text, applied to one or several layouts and imported from another drawing.
// Paper sizes are the ISO 216 A series (A0 841 x 1189 mm ... A4 210 x 297 mm) and the ANSI/ASME Y14.1 Letter sheet (8.5 x 11 in).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq11_plot.h"
#include "dino8/kernel/cad2d_sysvars.h"

namespace dino8::kernel::cad2d::sq14 {

using sq11::Display;
using sq11::Raster;
using sq11::RenderSelected;
using sq11::Rgb;
using sq11::Seg;

// ===========================================================================================================================
// TIFOUT.
namespace tf {
inline void P16(std::string& s, uint16_t v) { s.push_back(static_cast<char>(v & 0xFF)); s.push_back(static_cast<char>(v >> 8)); }
inline void P32(std::string& s, uint32_t v) { for (int i = 0; i < 4; ++i) s.push_back(static_cast<char>((v >> (8 * i)) & 0xFF)); }
inline void Entry(std::string& s, uint16_t tag, uint16_t type, uint32_t count, uint32_t value) { P16(s, tag); P16(s, type); P32(s, count); P32(s, value); }
}  // namespace tf

// The file: header "II", 42, offset of the directory (8 bytes); the pixel rows top to bottom (3 bytes each, red, green, blue); the three BitsPerSample values (8, 8, 8); the X and Y resolution
// as rationals dpi/1; the directory with its twelve entries in ascending tag order: ImageWidth 256, ImageLength 257, BitsPerSample 258, Compression 259 (1, none), PhotometricInterpretation
// 262 (2, RGB), StripOffsets 273, SamplesPerPixel 277 (3), RowsPerStrip 278 (the height), StripByteCounts 279, XResolution 282, YResolution 283, ResolutionUnit 296 (2, inch); the offset
// of a following directory (0).
inline std::string EncodeTiffRgb(const Raster& r, double dpi) {
  using namespace tf;
  std::string s = "II";
  P16(s, 42);
  const uint32_t data = 8, bytes = static_cast<uint32_t>(r.w) * static_cast<uint32_t>(r.h) * 3;
  const uint32_t bps_at = data + bytes, res_at = bps_at + 6, ifd_at = res_at + 16;
  P32(s, ifd_at);
  for (int y = 0; y < r.h; ++y)
    for (int x = 0; x < r.w; ++x) {
      const Rgb& p = r.At(x, y);
      s.push_back(static_cast<char>(p.r));
      s.push_back(static_cast<char>(p.g));
      s.push_back(static_cast<char>(p.b));
    }
  P16(s, 8); P16(s, 8); P16(s, 8);
  const uint32_t d = static_cast<uint32_t>(std::lround(dpi));
  P32(s, d); P32(s, 1); P32(s, d); P32(s, 1);
  P16(s, 12);
  Entry(s, 256, 4, 1, static_cast<uint32_t>(r.w));
  Entry(s, 257, 4, 1, static_cast<uint32_t>(r.h));
  Entry(s, 258, 3, 3, bps_at);
  Entry(s, 259, 3, 1, 1);
  Entry(s, 262, 3, 1, 2);
  Entry(s, 273, 4, 1, data);
  Entry(s, 277, 3, 1, 3);
  Entry(s, 278, 4, 1, static_cast<uint32_t>(r.h));
  Entry(s, 279, 4, 1, bytes);
  Entry(s, 282, 5, 1, res_at);
  Entry(s, 283, 5, 1, res_at + 8);
  Entry(s, 296, 3, 1, 2);
  P32(s, 0);
  return s;
}
// TIFOUT: the selected objects (all_objects false) or every object in the viewports (true), as the screen shows them, as a TIFF file.
inline std::string Tifout(const std::vector<Seg>& segs, const Display& d, Rgb background, double dpi, bool all_objects) {
  std::vector<Seg> use = segs;
  if (all_objects)
    for (Seg& s : use) s.selected = true;
  return EncodeTiffRgb(RenderSelected(use, d, background), dpi);
}

// ===========================================================================================================================
// Page setups.
struct PageSetup {
  std::string name, device, paper, area, scale;
  bool landscape = false;
};
// The sheet in millimetres, in portrait (width, height); false for an unknown name (A0 to A4 and LETTER, any case).
inline bool PaperSizeMm(const std::string& paper, double& w, double& h) {
  const std::string p = sv::Up(sv::Trim(paper));
  struct E { const char* n; double w, h; };
  static const E t[] = {{"A0", 841, 1189}, {"A1", 594, 841}, {"A2", 420, 594}, {"A3", 297, 420}, {"A4", 210, 297}, {"LETTER", 215.9, 279.4}};
  for (const E& e : t)
    if (p == e.n) { w = e.w; h = e.h; return true; }
  return false;
}
// A plot scale "p:d" (p paper units to d drawing units, both positive numbers) as the factor drawing units per paper unit d/p; "FIT" has no factor (0 with a true result).
inline bool ParsePlotScale(const std::string& text, double& drawing_per_paper) {
  const std::string t = sv::Up(sv::Trim(text));
  if (t == "FIT") { drawing_per_paper = 0; return true; }
  const size_t c = t.find(':');
  double p = 0, d = 0;
  if (c == std::string::npos || !sv::ParseReal(t.substr(0, c), p) || !sv::ParseReal(t.substr(c + 1), d) || !(p > 0) || !(d > 0)) return false;
  drawing_per_paper = d / p;
  return true;
}
inline bool PlotAreaValid(const std::string& area) {
  const std::string a = sv::Up(sv::Trim(area));
  return a == "DISPLAY" || a == "EXTENTS" || a == "LAYOUT" || a == "LIMITS" || a == "VIEW" || a == "WINDOW";
}
// The sheet as plotted (width, height) in millimetres with the orientation applied; the drawing extent it covers at a fixed scale (millimetres of drawing).
struct PlotSheet {
  double paper_w = 0, paper_h = 0, covers_w = 0, covers_h = 0;
};
inline bool SheetOf(const PageSetup& s, PlotSheet& out) {
  double w = 0, h = 0, f = 0;
  if (!PaperSizeMm(s.paper, w, h) || !ParsePlotScale(s.scale, f)) return false;
  if (s.landscape) std::swap(w, h);
  out = {w, h, w * f, h * f};
  return true;
}

class PageSetupManager {
 public:
  // Adds a named page setup. Refused for an empty name, a name with '|' or a line break, a name already in use (any case), an unknown paper size, a bad scale, an unknown area, or an
  // empty device.
  bool Create(const PageSetup& s) {
    if (!Valid(s) || Index(s.name) >= 0) return false;
    list_.push_back(Clean(s));
    return true;
  }
  bool Delete(const std::string& name) {
    const int i = Index(name);
    if (i < 0) return false;
    list_.erase(list_.begin() + i);
    return true;
  }
  // The new name must be valid and free (a change of case of the same setup is allowed).
  bool Rename(const std::string& name, const std::string& to) {
    const int i = Index(name);
    if (i < 0) return false;
    PageSetup t = list_[static_cast<size_t>(i)];
    t.name = to;
    if (!Valid(t)) return false;
    const int j = Index(to);
    if (j >= 0 && j != i) return false;
    list_[static_cast<size_t>(i)].name = sv::Trim(to);
    return true;
  }
  const PageSetup* Find(const std::string& name) const {
    const int i = Index(name);
    return i < 0 ? nullptr : &list_[static_cast<size_t>(i)];
  }
  std::vector<std::string> Names() const {
    std::vector<std::string> n;
    for (const PageSetup& s : list_) n.push_back(s.name);
    std::sort(n.begin(), n.end());
    return n;
  }
  size_t Size() const { return list_.size(); }
  // Applies a named setup to one or several layouts: each layout takes a copy of its values (false, nothing changes, for an unknown name).
  bool Apply(const std::string& name, std::vector<PageSetup*>& layouts) const {
    const PageSetup* s = Find(name);
    if (!s) return false;
    for (PageSetup* l : layouts) *l = *s;
    return true;
  }
  // The text stored with the drawing: one line "PAGESETUP|name|device|paper|area|scale|P or L" per setup in the order of creation.
  std::string Save() const {
    std::string out;
    for (const PageSetup& s : list_) out += "PAGESETUP|" + s.name + "|" + s.device + "|" + s.paper + "|" + s.area + "|" + s.scale + "|" + (s.landscape ? "L" : "P") + "\n";
    return out;
  }
  // Replaces the list by the setups of such a text; invalid lines are skipped. Returns the number read.
  size_t Load(const std::string& text) {
    list_.clear();
    return Import(text, false);
  }
  // Imports the setups of another drawing's text: a setup whose name is already here is skipped, or replaces the one here when `overwrite`. Returns the number taken.
  size_t Import(const std::string& text, bool overwrite) {
    size_t n = 0;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
      std::vector<std::string> f;
      size_t pos = 0;
      while (true) {
        const size_t bar = line.find('|', pos);
        f.push_back(line.substr(pos, bar == std::string::npos ? std::string::npos : bar - pos));
        if (bar == std::string::npos) break;
        pos = bar + 1;
      }
      if (f.size() != 7 || f[0] != "PAGESETUP" || (f[6] != "P" && f[6] != "L")) continue;
      PageSetup s{f[1], f[2], f[3], f[4], f[5], f[6] == "L"};
      if (!Valid(s)) continue;
      const int i = Index(s.name);
      if (i >= 0) {
        if (!overwrite) continue;
        list_[static_cast<size_t>(i)] = Clean(s);
      } else {
        list_.push_back(Clean(s));
      }
      ++n;
    }
    return n;
  }

 private:
  static bool Valid(const PageSetup& s) {
    const std::string n = sv::Trim(s.name);
    double w, h, f;
    if (n.empty() || n.find_first_of("|\r\n") != std::string::npos || sv::Trim(s.device).empty() || s.device.find_first_of("|\r\n") != std::string::npos) return false;
    return PaperSizeMm(s.paper, w, h) && ParsePlotScale(s.scale, f) && PlotAreaValid(s.area);
  }
  static PageSetup Clean(PageSetup s) {
    s.name = sv::Trim(s.name);
    s.paper = sv::Up(sv::Trim(s.paper));
    s.area = sv::Up(sv::Trim(s.area));
    s.scale = sv::Up(sv::Trim(s.scale));
    return s;
  }
  int Index(const std::string& name) const {
    const std::string u = sv::Up(sv::Trim(name));
    for (size_t i = 0; i < list_.size(); ++i)
      if (sv::Up(list_[i].name) == u) return static_cast<int>(i);
    return -1;
  }
  std::vector<PageSetup> list_;
};

}  // namespace dino8::kernel::cad2d::sq14
