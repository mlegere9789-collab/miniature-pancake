#pragma once

// Drafting objects and their rules (header only, namespace dino8::kernel::cad2d):
//  * parallel offsets of a polyline with mitred or bevelled joins, and multilines built from a style (element offsets, colours, linetypes, caps, joints, fill)
//    with a style table (create, modify, rename, delete, current);
//  * colour fill schemes by value or by range with their legend;
//  * partial display of composite structure (entire, without finishes, core only, load-bearing elements reduced to their cores);
//  * the legacy CHANGE command on lines, circles, text and blocks, and the properties it alters.
// Written from plain geometry and the published meaning of each option.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d {

// ===========================================================================================================================
// Offsets of a polyline.
inline P2 Sub(P2 a, P2 b) { return {a.x - b.x, a.y - b.y}; }
inline double Cross2(P2 a, P2 b) { return a.x * b.y - a.y * b.x; }

// Offsets `pts` by `d` to the left of the direction of travel (to the right for a negative d). A joint between two segments is the intersection of their offset lines (a mitre); when
// that point would lie further than `miter_limit` times |d| from the vertex, or the path doubles back, the joint is bevelled: two points, the ends of the two offset segments.
inline std::vector<P2> OffsetPolyline(const std::vector<P2>& in, double d, bool closed, double miter_limit = 4.0) {
  std::vector<P2> pts;
  for (const P2& p : in) if (pts.empty() || Dist(pts.back(), p) > 1e-12) pts.push_back(p);
  if (closed && pts.size() > 1 && Dist(pts.front(), pts.back()) <= 1e-12) pts.pop_back();
  std::vector<P2> out;
  const size_t n = pts.size();
  if (n < 2 || (closed && n < 3)) return out;
  const size_t segs = closed ? n : n - 1;
  std::vector<P2> nrm(segs);
  for (size_t i = 0; i < segs; ++i) {
    const P2 t = Sub(pts[(i + 1) % n], pts[i]);
    const double l = std::hypot(t.x, t.y);
    nrm[i] = {-t.y / l, t.x / l};
  }
  auto joint = [&](size_t v, size_t sa, size_t sb) {
    const P2 na = nrm[sa], nb = nrm[sb];
    const double dotn = na.x * nb.x + na.y * nb.y;
    const P2 p = pts[v];
    if (1 + dotn < 1e-12) { out.push_back({p.x + na.x * d, p.y + na.y * d}); out.push_back({p.x + nb.x * d, p.y + nb.y * d}); return; }
    const double k = d / (1 + dotn);
    const P2 m{p.x + (na.x + nb.x) * k, p.y + (na.y + nb.y) * k};
    const double reach = std::hypot(m.x - p.x, m.y - p.y);
    if (reach > miter_limit * std::fabs(d) + 1e-12) { out.push_back({p.x + na.x * d, p.y + na.y * d}); out.push_back({p.x + nb.x * d, p.y + nb.y * d}); }
    else out.push_back(m);
  };
  if (!closed) {
    out.push_back({pts[0].x + nrm[0].x * d, pts[0].y + nrm[0].y * d});
    for (size_t v = 1; v + 1 < n; ++v) joint(v, v - 1, v);
    out.push_back({pts[n - 1].x + nrm[segs - 1].x * d, pts[n - 1].y + nrm[segs - 1].y * d});
  } else {
    for (size_t v = 0; v < n; ++v) joint(v, (v + segs - 1) % segs, v);
  }
  return out;
}
// Several parallel copies of one stroke in one call (walls, kerbs, paths): one polyline per offset.
inline std::vector<std::vector<P2>> ParallelStrokes(const std::vector<P2>& stroke, const std::vector<double>& offsets, bool closed = false) {
  std::vector<std::vector<P2>> out;
  for (double o : offsets) out.push_back(OffsetPolyline(stroke, o, closed));
  return out;
}

// ===========================================================================================================================
// Multilines.
struct MlElement {
  double offset = 0;  // to the left of the path when positive
  int color = 256;
  std::string linetype = "BYLAYER";
};
struct MlCap {
  bool line = false, outer_arc = false, inner_arcs = false;
  double angle_deg = 90;  // angle between the cap line and the elements; 90 is square
};
struct MlStyle {
  std::string name;
  std::vector<MlElement> elements;
  MlCap start, end;
  bool fill = false;
  int fill_color = 256;
  bool show_joints = false;
};
struct MlLine {
  std::vector<P2> pts;
  int color = 256;
  std::string linetype;
};
struct MlArc {
  P2 centre;
  double radius = 0, a0 = 0, a1 = 0;  // degrees, counter-clockwise from a0 to a1
};
struct MlSeg {
  P2 a, b;
};
inline double NormDegCap(double d) { d = std::fmod(d, 360.0); if (d < 0) d += 360.0; return d; }
struct MlGeometry {
  std::vector<MlLine> elements;
  std::vector<MlSeg> cap_lines;
  std::vector<MlArc> cap_arcs;
  std::vector<MlSeg> joints;
  std::vector<P2> fill_polygon;
};

inline MlGeometry BuildMultiline(const std::vector<P2>& path_in, const MlStyle& s) {
  MlGeometry g;
  std::vector<P2> path;
  for (const P2& p : path_in) if (path.empty() || Dist(path.back(), p) > 1e-12) path.push_back(p);
  if (path.size() < 2 || s.elements.empty()) return g;
  std::vector<MlElement> els = s.elements;
  std::stable_sort(els.begin(), els.end(), [](const MlElement& a, const MlElement& b) { return a.offset > b.offset; });  // left-most first
  const size_t n = path.size();
  const P2 t0 = Sub(path[1], path[0]), te = Sub(path[n - 1], path[n - 2]);
  const double l0 = std::hypot(t0.x, t0.y), le = std::hypot(te.x, te.y);
  const P2 u0{t0.x / l0, t0.y / l0}, ue{te.x / le, te.y / le};
  const P2 n0{-u0.y, u0.x}, ne{-ue.y, ue.x};
  auto cot = [](double deg) { return std::cos(deg * kPi / 180.0) / std::sin(deg * kPi / 180.0); };
  for (const MlElement& e : els) {
    MlLine ln;
    ln.pts = OffsetPolyline(path, e.offset, false);
    ln.color = e.color;
    ln.linetype = e.linetype;
    // Angled caps slant the ends: the cap line leaves the path at the cap angle.
    if (std::fabs(s.start.angle_deg - 90.0) > 1e-9 && std::fabs(std::sin(s.start.angle_deg * kPi / 180.0)) > 1e-9) {
      const double k = e.offset * cot(s.start.angle_deg);
      ln.pts.front() = {path.front().x + e.offset * n0.x + k * u0.x, path.front().y + e.offset * n0.y + k * u0.y};
    }
    if (std::fabs(s.end.angle_deg - 90.0) > 1e-9 && std::fabs(std::sin(s.end.angle_deg * kPi / 180.0)) > 1e-9) {
      const double k = e.offset * cot(s.end.angle_deg);
      ln.pts.back() = {path.back().x + e.offset * ne.x + k * ue.x, path.back().y + e.offset * ne.y + k * ue.y};
    }
    g.elements.push_back(ln);
  }
  auto arc_cap = [&](P2 a, P2 b, double outward_deg) {
    MlArc arc;
    arc.centre = {(a.x + b.x) / 2, (a.y + b.y) / 2};
    arc.radius = Dist(a, b) / 2;
    arc.a0 = NormDegCap(outward_deg - 90.0);
    arc.a1 = NormDegCap(outward_deg + 90.0);
    return arc;
  };
  auto caps = [&](const MlCap& c, bool at_end) {
    auto tip = [&](const MlLine& l) { return at_end ? l.pts.back() : l.pts.front(); };
    const MlLine& first = g.elements.front();
    const MlLine& last = g.elements.back();
    const P2 dir = at_end ? ue : P2{-u0.x, -u0.y};
    const double out_deg = std::atan2(dir.y, dir.x) * 180.0 / kPi;
    // The outward semicircle runs from the right-hand end to the left-hand end as seen along the outward direction.
    if (c.line) g.cap_lines.push_back({tip(first), tip(last)});
    if (c.outer_arc && g.elements.size() >= 2) g.cap_arcs.push_back(arc_cap(tip(first), tip(last), out_deg));
    if (c.inner_arcs) {
      const int cnt = static_cast<int>(g.elements.size());
      for (int k = 1; k < cnt - 1 - k; ++k)
        g.cap_arcs.push_back(arc_cap(tip(g.elements[static_cast<size_t>(k)]), tip(g.elements[static_cast<size_t>(cnt - 1 - k)]), out_deg));
    }
  };
  caps(s.start, false);
  caps(s.end, true);
  if (s.show_joints && n > 2) {
    for (size_t v = 1; v + 1 < n; ++v) {
      std::vector<P2> pv = {path[v - 1], path[v], path[v + 1]};
      const std::vector<P2> a = OffsetPolyline(pv, els.front().offset, false, 1e9), b = OffsetPolyline(pv, els.back().offset, false, 1e9);
      if (a.size() == 3 && b.size() == 3) g.joints.push_back({a[1], b[1]});
    }
  }
  if (s.fill) {
    g.fill_polygon = g.elements.front().pts;
    for (size_t i = g.elements.back().pts.size(); i-- > 0;) g.fill_polygon.push_back(g.elements.back().pts[i]);
  }
  return g;
}

class MlStyleTable {
 public:
  // At least one and at most 16 elements; cap angles strictly between 0 and 180 degrees.
  static bool Valid(const MlStyle& s) {
    if (s.elements.empty() || s.elements.size() > 16) return false;
    for (double a : {s.start.angle_deg, s.end.angle_deg}) if (!(a > 0 && a < 180)) return false;
    return true;
  }
  MlStyleTable() {
    MlStyle st;
    st.name = "STANDARD";
    st.elements = {{0.5, 256, "BYLAYER"}, {-0.5, 256, "BYLAYER"}};
    styles_["STANDARD"] = st;
    current_ = "STANDARD";
  }
  bool Create(const std::string& name, const MlStyle& s) {
    const std::string k = Key(name);
    if (k.empty() || styles_.count(k) || !Valid(s)) return false;
    MlStyle c = s;
    c.name = name;
    styles_[k] = c;
    return true;
  }
  // A style used by drawn multilines cannot be changed.
  bool Modify(const std::string& name, const MlStyle& s) {
    const std::string k = Key(name);
    if (!styles_.count(k) || in_use_[k] > 0 || !Valid(s)) return false;
    MlStyle c = s;
    c.name = styles_[k].name;
    styles_[k] = c;
    return true;
  }
  bool Rename(const std::string& name, const std::string& to) {
    const std::string k = Key(name), k2 = Key(to);
    if (k == "STANDARD" || k2.empty() || !styles_.count(k) || styles_.count(k2) || in_use_[k] > 0) return false;
    MlStyle s = styles_[k];
    s.name = to;
    styles_.erase(k);
    styles_[k2] = s;
    if (Key(current_) == k) current_ = to;
    return true;
  }
  bool Delete(const std::string& name) {
    const std::string k = Key(name);
    if (k == "STANDARD" || !styles_.count(k) || in_use_[k] > 0 || Key(current_) == k) return false;
    styles_.erase(k);
    return true;
  }
  bool SetCurrent(const std::string& name) {
    const std::string k = Key(name);
    if (!styles_.count(k)) return false;
    current_ = styles_[k].name;
    return true;
  }
  const MlStyle* Find(const std::string& name) const { const auto it = styles_.find(Key(name)); return it == styles_.end() ? nullptr : &it->second; }
  const std::string& current() const { return current_; }
  void MarkUsed(const std::string& name, int delta) { in_use_[Key(name)] += delta; }
  std::vector<std::string> Names() const { std::vector<std::string> v; for (const auto& kv : styles_) v.push_back(kv.second.name); return v; }

 private:
  static std::string Key(std::string s) { for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return s; }
  std::map<std::string, MlStyle> styles_;
  std::map<std::string, int> in_use_;
  std::string current_;
};

// ===========================================================================================================================
// Colour fill schemes.
struct ColorEntry {
  double lo = 0, hi = 0;  // by value: lo is the value (hi unused); by range: lo <= v < hi
  int rgb = 0;
};
struct ColorScheme {
  bool by_range = false;
  std::string attribute;  // for example "Flow"
  std::vector<ColorEntry> entries;
};
// A scheme is valid when its ranges are ordered, non-empty and do not overlap, or its values are all different.
inline bool SchemeValid(const ColorScheme& s) {
  if (s.entries.empty()) return false;
  std::vector<ColorEntry> e = s.entries;
  std::sort(e.begin(), e.end(), [](const ColorEntry& a, const ColorEntry& b) { return a.lo < b.lo; });
  for (size_t i = 0; i < e.size(); ++i) {
    if (s.by_range && !(e[i].lo < e[i].hi)) return false;
    if (i > 0) {
      if (s.by_range ? e[i].lo < e[i - 1].hi : std::fabs(e[i].lo - e[i - 1].lo) < 1e-9) return false;
    }
  }
  return true;
}
// The colour of a value, or -1 when the scheme does not colour it.
inline int ColorOfValue(const ColorScheme& s, double v) {
  for (const ColorEntry& e : s.entries) {
    if (s.by_range ? (v >= e.lo && v < e.hi) : std::fabs(v - e.lo) < 1e-9) return e.rgb;
  }
  return -1;
}
// Colours for elements that carry the scheme's attribute (for example the flow of each duct); an element without it, or with a value the scheme does not colour, gets -1.
inline std::vector<int> ColorElements(const ColorScheme& s, const std::vector<std::map<std::string, double>>& elements) {
  std::vector<int> out;
  for (const auto& e : elements) {
    const auto it = e.find(s.attribute);
    out.push_back(it == e.end() ? -1 : ColorOfValue(s, it->second));
  }
  return out;
}
struct LegendRow {
  std::string label;
  int rgb = 0;
};
// The legend keys the scheme: one row per entry, ascending.
inline std::vector<LegendRow> LegendRows(const ColorScheme& s) {
  std::vector<ColorEntry> e = s.entries;
  std::sort(e.begin(), e.end(), [](const ColorEntry& a, const ColorEntry& b) { return a.lo < b.lo; });
  std::vector<LegendRow> rows;
  for (const ColorEntry& x : e) {
    char b[96];
    if (s.by_range) std::snprintf(b, sizeof b, "%g - %g", x.lo, x.hi); else std::snprintf(b, sizeof b, "%g", x.lo);
    rows.push_back({b, x.rgb});
  }
  return rows;
}

// ===========================================================================================================================
// Partial display of composite structure.
struct Skin {
  double thickness = 0;
  bool core = false, finish = false;
};
enum class StructureDisplay { Entire, WithoutFinishes, CoreOnly, LoadBearingCoreOnly };
struct ShownSkin {
  size_t index = 0;
  double from = 0, to = 0;  // distances of its faces from the first face of the whole composite
};
inline std::vector<ShownSkin> ShownSkins(const std::vector<Skin>& skins, bool load_bearing, StructureDisplay mode) {
  std::vector<ShownSkin> out;
  double pos = 0;
  for (size_t i = 0; i < skins.size(); ++i) {
    const Skin& s = skins[i];
    bool show = true;
    switch (mode) {
      case StructureDisplay::Entire: show = true; break;
      case StructureDisplay::WithoutFinishes: show = !s.finish; break;
      case StructureDisplay::CoreOnly: show = s.core; break;
      case StructureDisplay::LoadBearingCoreOnly: show = load_bearing ? s.core : true; break;
    }
    if (show) out.push_back({i, pos, pos + s.thickness});
    pos += s.thickness;
  }
  return out;
}

// ===========================================================================================================================
// CHANGE.
struct ChObj {
  enum Kind { Line, Circle, Text, Block } kind = Line;
  double ax = 0, ay = 0, bx = 0, by = 0;  // Line
  double cx = 0, cy = 0, r = 1;           // Circle
  double ix = 0, iy = 0;                  // Text and Block insertion point
  double height = 1, rotation = 0;        // Text height, Text and Block rotation (degrees)
  std::string text, style = "Standard";
  double elevation = 0;
  int color = 256;
  std::string layer = "0", linetype = "BYLAYER", material = "ByLayer";
  double ltscale = 1, thickness = 0;
  int lineweight = -1, transparency = 0;  // transparency in percent 0 to 90
  bool annotative = false;
};
struct ChangeContext {
  std::set<std::string> layers = {"0"}, linetypes = {"BYLAYER", "BYBLOCK", "CONTINUOUS"}, materials = {"ByLayer", "ByBlock", "Global"};
};

// The change point: a line's end nearest to it moves there (the first end when both are equally near); a circle is resized to pass through it; text and blocks are relocated to it.
inline bool ChangePoint(ChObj& o, double x, double y) {
  switch (o.kind) {
    case ChObj::Line: {
      const double da = std::hypot(x - o.ax, y - o.ay), db = std::hypot(x - o.bx, y - o.by);
      if (da <= db) { o.ax = x; o.ay = y; } else { o.bx = x; o.by = y; }
      return true;
    }
    case ChObj::Circle: {
      const double r = std::hypot(x - o.cx, y - o.cy);
      if (r < 1e-12) return false;
      o.r = r;
      return true;
    }
    default: o.ix = x; o.iy = y; return true;
  }
}
// The second part of a text change: style, height, rotation and contents. Refused for a non-positive height.
inline bool ChangeText(ChObj& o, const std::string& style, double height, double rotation_deg, const std::string& text) {
  if (o.kind != ChObj::Text || !(height > 0)) return false;
  o.style = style;
  o.height = height;
  o.rotation = rotation_deg;
  o.text = text;
  return true;
}
inline bool ChangeBlockRotation(ChObj& o, double rotation_deg) {
  if (o.kind != ChObj::Block) return false;
  o.rotation = rotation_deg;
  return true;
}
// The Properties option. `which`: Color, Elev, LAyer, LType, ltScale, LWeight, Thickness, TRansparency, Material, ANNotative (not case sensitive). A refused value changes nothing.
inline bool ChangeProperty(ChObj& o, const std::string& which, const std::string& value, const ChangeContext& ctx = ChangeContext()) {
  std::string w;
  for (char c : which) w += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  auto up = [](std::string s) { for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return s; };
  char* end = nullptr;
  const double num = std::strtod(value.c_str(), &end);
  const bool is_num = !value.empty() && end == value.c_str() + value.size() && std::isfinite(num);
  if (w == "color") {
    const std::string v = up(value);
    if (v == "BYLAYER") { o.color = 256; return true; }
    if (v == "BYBLOCK") { o.color = 0; return true; }
    if (!is_num || num != std::floor(num) || num < 1 || num > 255) return false;
    o.color = static_cast<int>(num);
    return true;
  }
  if (w == "elev") {
    if (!is_num) return false;
    o.elevation = num;
    return true;
  }
  if (w == "layer") {
    for (const std::string& l : ctx.layers) if (up(l) == up(value)) { o.layer = l; return true; }
    return false;
  }
  if (w == "ltype") {
    for (const std::string& l : ctx.linetypes) if (up(l) == up(value)) { o.linetype = l; return true; }
    return false;
  }
  if (w == "ltscale") {
    if (!is_num || !(num > 0)) return false;
    o.ltscale = num;
    return true;
  }
  if (w == "lweight") {
    const std::string v = up(value);
    if (v == "BYLAYER") { o.lineweight = kLwByLayer; return true; }
    if (v == "BYBLOCK") { o.lineweight = kLwByBlock; return true; }
    if (v == "DEFAULT") { o.lineweight = kLwDefault; return true; }
    if (!is_num) return false;
    const int h = static_cast<int>(std::lround(num * 100.0));
    if (!IsStandardLineweight(h)) return false;
    o.lineweight = h;
    return true;
  }
  if (w == "thickness") {
    if (!is_num) return false;
    o.thickness = num;
    return true;
  }
  if (w == "transparency") {
    const std::string v = up(value);
    if (v == "BYLAYER") { o.transparency = -1; return true; }
    if (v == "BYBLOCK") { o.transparency = -2; return true; }
    if (!is_num || num != std::floor(num) || num < 0 || num > 90) return false;
    o.transparency = static_cast<int>(num);
    return true;
  }
  if (w == "material") {
    for (const std::string& m : ctx.materials) if (up(m) == up(value)) { o.material = m; return true; }
    return false;
  }
  if (w == "annotative") {
    const std::string v = up(value);
    if (v == "YES" || v == "Y") { o.annotative = true; return true; }
    if (v == "NO" || v == "N") { o.annotative = false; return true; }
    return false;
  }
  return false;
}

}  // namespace dino8::kernel::cad2d
