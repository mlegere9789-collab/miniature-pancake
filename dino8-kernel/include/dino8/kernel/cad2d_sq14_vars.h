#pragma once

// System-variable behaviour of the SQ14 drafting squad (header only, namespace dino8::kernel::cad2d::sq14), written from the plain geometry of each rule:
//  * ARRAYASSOCIATIVITY and the array objects it governs: rectangular, path (open or closed curve) and polar arrays whose items hold several objects, and
//    whether editing a parameter re-evaluates the items (associative) or is refused (independent copies);
//  * FILL / FILLMODE: solid or outline-only display of hatches, 2D solids and wide polylines, taking effect on screen after a regeneration;
//  * SNAPBASE: the origin of the snap and the grid;
//  * DIMTFAC: the height of tolerance text, and DIMFXLON / DIMFXL: extension lines of a fixed length;
//  * LOCALE, MENUNAME, CPROFILE: environment information that the user cannot set.

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_geom.h"
#include "dino8/kernel/cad2d_sysvars.h"
#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d::sq14 {

namespace vd {
constexpr double kDeg = 3.14159265358979323846 / 180.0;
}

// ===========================================================================================================================
// Arrays.
struct ArrayItem {
  P2 pos;              // where the base point of the source objects goes
  double rot_deg = 0;  // the turn of the source objects about their base point
};
using Obj = std::vector<P2>;  // an object, as its points

// An object of the source moved to an item: turned about the base point by the item's rotation, then the base point put at the item's position.
inline Obj ApplyItem(const Obj& obj, P2 base, const ArrayItem& it) {
  const double c = std::cos(it.rot_deg * vd::kDeg), s = std::sin(it.rot_deg * vd::kDeg);
  Obj out;
  for (const P2& p : obj) {
    const double dx = p.x - base.x, dy = p.y - base.y;
    out.push_back({it.pos.x + c * dx - s * dy, it.pos.y + s * dx + c * dy});
  }
  return out;
}

// A curve an array can follow: a polyline of straight pieces (open or closed), or an arc / circle (sweep 360) turning counter-clockwise from a0.
struct PathCurve {
  bool arc = false;
  std::vector<P2> pts;
  bool closed = false;
  P2 c;
  double r = 0, a0_deg = 0, sweep_deg = 360;

  double Length() const {
    if (arc) return r * sweep_deg * vd::kDeg;
    double l = 0;
    const size_t n = pts.size();
    for (size_t i = 0; i + 1 < n; ++i) l += std::hypot(pts[i + 1].x - pts[i].x, pts[i + 1].y - pts[i].y);
    if (closed && n > 2) l += std::hypot(pts[0].x - pts[n - 1].x, pts[0].y - pts[n - 1].y);
    return l;
  }
  bool Closed() const { return arc ? sweep_deg >= 360.0 : (closed && pts.size() > 2); }
  // The point at distance s along the curve and the direction of travel (degrees).
  bool At(double s, P2& p, double& tangent_deg) const {
    if (arc) {
      if (!(r > 0)) return false;
      const double a = a0_deg + s / r / vd::kDeg;
      p = {c.x + r * std::cos(a * vd::kDeg), c.y + r * std::sin(a * vd::kDeg)};
      tangent_deg = a + 90.0;
      return true;
    }
    const size_t n = pts.size();
    if (n < 2) return false;
    const size_t m = Closed() ? n : n - 1;
    for (size_t i = 0; i < m; ++i) {
      const P2 a = pts[i], b = pts[(i + 1) % n];
      const double l = std::hypot(b.x - a.x, b.y - a.y);
      if (s <= l + 1e-12 || i + 1 == m) {
        const double t = l > 0 ? std::min(1.0, s / l) : 0.0;
        p = {a.x + t * (b.x - a.x), a.y + t * (b.y - a.y)};
        tangent_deg = std::atan2(b.y - a.y, b.x - a.x) / vd::kDeg;
        return true;
      }
      s -= l;
    }
    return false;
  }
};

// Rectangular array: `rows` x `cols` items, columns along the array axis (at angle_deg from the UCS X axis) `col_dist` apart, rows along the axis turned 90 degrees `row_dist` apart.
// Row by row; the original is the first item. Empty for fewer than one row or column.
inline std::vector<ArrayItem> RectItems(P2 base, int rows, int cols, double row_dist, double col_dist, double angle_deg) {
  std::vector<ArrayItem> out;
  if (rows < 1 || cols < 1) return out;
  const double c = std::cos(angle_deg * vd::kDeg), s = std::sin(angle_deg * vd::kDeg);
  for (int r = 0; r < rows; ++r)
    for (int k = 0; k < cols; ++k) {
      const double u = k * col_dist, v = r * row_dist;
      out.push_back({{base.x + u * c - v * s, base.y + u * s + v * c}, 0});
    }
  return out;
}
// Path array by division: `count` items spread over the path, first at its start; on an open path the last is at the end (spacing length / (count - 1)), on a closed path
// the items are evenly spaced all round (length / count). With `align` an item turns by the change of direction of the path from its start. Empty for count < 1 or a bad path.
inline std::vector<ArrayItem> PathItemsDivide(const PathCurve& path, int count, bool align) {
  std::vector<ArrayItem> out;
  if (count < 1) return out;
  const double len = path.Length();
  if (!(len > 0)) return out;
  const double step = count == 1 ? 0.0 : (path.Closed() ? len / count : len / (count - 1));
  P2 p0;
  double t0 = 0;
  if (!path.At(0, p0, t0)) return out;
  for (int k = 0; k < count; ++k) {
    ArrayItem it;
    double t = 0;
    if (!path.At(k * step, it.pos, t)) return {};
    it.rot_deg = align ? t - t0 : 0.0;
    out.push_back(it);
  }
  return out;
}
// Polar array of 2D objects about `centre`: `count` items over `fill_deg` (all round when 360, else first to last); with `rotate` the items turn with the array.
inline std::vector<ArrayItem> PolarItems(P2 base, P2 centre, int count, double fill_deg, bool rotate) {
  std::vector<ArrayItem> out;
  if (count < 1) return out;
  const double step = count == 1 ? 0.0 : (std::fabs(std::fabs(fill_deg) - 360.0) < 1e-9 ? fill_deg / count : fill_deg / (count - 1));
  for (int k = 0; k < count; ++k) {
    const double a = k * step * vd::kDeg;
    const double dx = base.x - centre.x, dy = base.y - centre.y;
    out.push_back({{centre.x + std::cos(a) * dx - std::sin(a) * dy, centre.y + std::sin(a) * dx + std::cos(a) * dy}, rotate ? k * step : 0.0});
  }
  return out;
}

// An array of source objects. Associative (new arrays follow ARRAYASSOCIATIVITY): editing a parameter re-evaluates every item. Independent: the items are fixed copies and
// every edit is refused (returns false, nothing changes).
class ArrayObject {
 public:
  enum Kind { Rect, Path, Polar };
  static ArrayObject MakeRect(const sv::Store& s, std::vector<Obj> src, P2 base, int rows, int cols, double row_dist, double col_dist, double angle_deg) {
    ArrayObject a(s, std::move(src), base, Rect);
    a.rows_ = rows; a.cols_ = cols; a.row_dist_ = row_dist; a.col_dist_ = col_dist; a.angle_ = angle_deg;
    a.Recompute();
    return a;
  }
  static ArrayObject MakePath(const sv::Store& s, std::vector<Obj> src, P2 base, const PathCurve& path, int count, bool align) {
    ArrayObject a(s, std::move(src), base, Path);
    a.path_ = path; a.count_ = count; a.align_ = align;
    a.Recompute();
    return a;
  }
  static ArrayObject MakePolar(const sv::Store& s, std::vector<Obj> src, P2 base, P2 centre, int count, double fill_deg, bool rotate) {
    ArrayObject a(s, std::move(src), base, Polar);
    a.centre_ = centre; a.count_ = count; a.fill_ = fill_deg; a.rotate_ = rotate;
    a.Recompute();
    return a;
  }
  bool associative() const { return associative_; }
  const std::vector<ArrayItem>& items() const { return items_; }
  // The source objects as they stand in item k.
  std::vector<Obj> ItemObjects(size_t k) const {
    std::vector<Obj> out;
    for (const Obj& o : src_) out.push_back(ApplyItem(o, base_, items_.at(k)));
    return out;
  }
  // Edits: refused for an independent array, and refused (nothing changes) when the new parameters give no items.
  bool SetCount(int n) { return Edit([&] { count_ = n; }); }
  bool SetRowsCols(int rows, int cols) { return Edit([&] { rows_ = rows; cols_ = cols; }); }
  bool SetSpacing(double row_dist, double col_dist) { return Edit([&] { row_dist_ = row_dist; col_dist_ = col_dist; }); }
  bool SetPath(const PathCurve& p) { return Edit([&] { path_ = p; }); }
  // Moves the base point and the source objects with it (the items follow).
  bool MoveBase(P2 b) {
    return Edit([&] {
      const double dx = b.x - base_.x, dy = b.y - base_.y;
      for (Obj& o : src_)
        for (P2& p : o) { p.x += dx; p.y += dy; }
      base_ = b;
    });
  }
  // Makes the items independent copies.
  void Detach() { associative_ = false; }

 private:
  ArrayObject(const sv::Store& s, std::vector<Obj> src, P2 base, Kind k) : kind_(k), src_(std::move(src)), base_(base), associative_(s.Num("ARRAYASSOCIATIVITY") != 0) {}
  template <class F>
  bool Edit(F change) {
    if (!associative_) return false;
    const ArrayObject keep = *this;
    change();
    Recompute();
    if (items_.empty()) {
      *this = keep;
      return false;
    }
    return true;
  }
  void Recompute() {
    if (kind_ == Rect) items_ = RectItems(base_, rows_, cols_, row_dist_, col_dist_, angle_);
    else if (kind_ == Path) items_ = PathItemsDivide(path_, count_, align_);
    else items_ = PolarItems(base_, centre_, count_, fill_, rotate_);
  }
  Kind kind_;
  std::vector<Obj> src_;
  P2 base_;
  bool associative_;
  int rows_ = 1, cols_ = 1, count_ = 1;
  double row_dist_ = 0, col_dist_ = 0, angle_ = 0, fill_ = 360;
  bool align_ = false, rotate_ = true;
  PathCurve path_;
  P2 centre_;
  std::vector<ArrayItem> items_;
};

// ===========================================================================================================================
// FILL and FILLMODE.
enum class FillKind { Hatch, Solid2D, WidePolyline, Line };
// FILL with On or Off (any case; "OF" is Off): sets FILLMODE. False for anything else, and the variable stays.
inline bool FillCommand(sv::Store& s, const std::string& option) {
  const std::string o = sv::Up(sv::Trim(option));
  if (o == "ON") return s.SetNumber("FILLMODE", 1) == sv::Res::Ok;
  if (o == "OFF" || o == "OF") return s.SetNumber("FILLMODE", 0) == sv::Res::Ok;
  return false;
}
// What a view shows. The screen keeps the fill state of its last regeneration, so a change of FILLMODE shows on existing objects only after Regen().
class FillView {
 public:
  explicit FillView(const sv::Store& s) { Regen(s); }
  void Regen(const sv::Store& s) { solid_ = s.Num("FILLMODE") != 0; }
  // Hatches, 2D solids and wide polylines are drawn solid with fill on and as an outline with it off; a plain line is a line either way.
  bool ShowsSolid(FillKind k) const { return solid_ && k != FillKind::Line; }
 private:
  bool solid_ = true;
};
// A plot regenerates first, so it follows the current FILLMODE.
inline bool PlotShowsSolid(const sv::Store& s, FillKind k) { return s.Num("FILLMODE") != 0 && k != FillKind::Line; }

// ===========================================================================================================================
// SNAPBASE: the snap and grid origin. Snap points are base + k x spacing for whole k, in each direction (the nearest to the cursor).
inline bool SnapPointOf(const sv::Store& s, double x, double y, double& ox, double& oy) {
  double bx = 0, by = 0, ux = 0, uy = 0;
  if (!s.GetPoint("SNAPBASE", bx, by) || !s.GetPoint("SNAPUNIT", ux, uy) || !(ux > 0) || !(uy > 0)) return false;
  ox = bx + std::floor((x - bx) / ux + 0.5) * ux;
  oy = by + std::floor((y - by) / uy + 0.5) * uy;
  return true;
}

// ===========================================================================================================================
// Dimension variables DIMTFAC, DIMFXLON, DIMFXL.
// The height of tolerance text: DIMTFAC times the dimension text height (DIMTXT, scaled by DIMSCALE), as set on the dimension or its style.
inline double DimToleranceTextHeight(const std::map<std::string, DimStyle>& styles, const Dimension& dim) {
  double tfac = 1;
  EffectiveDimVar(styles, dim, "DIMTFAC", tfac);
  return tfac * DimScaledSize(styles, dim, "DIMTXT");
}
// The two ends of an extension line from the dimension origin `origin` to the dimension line point `foot`. Ordinarily it starts DIMEXO from the origin and runs DIMEXE past the
// dimension line. With DIMFXLON on it starts DIMFXL (all scaled by DIMSCALE) back from the dimension line toward the origin, whatever the distance to the origin, and still
// runs DIMEXE past the line. Refused (false) when origin and foot coincide.
inline bool ExtensionLineEnds(const std::map<std::string, DimStyle>& styles, const Dimension& dim, P2 origin, P2 foot, P2& start, P2& end) {
  const double l = std::hypot(foot.x - origin.x, foot.y - origin.y);
  if (!(l > 0)) return false;
  const P2 u{(foot.x - origin.x) / l, (foot.y - origin.y) / l};
  double on = 0;
  EffectiveDimVar(styles, dim, "DIMFXLON", on);
  const double exe = DimScaledSize(styles, dim, "DIMEXE");
  if (on != 0) {
    const double fxl = DimScaledSize(styles, dim, "DIMFXL");
    start = {foot.x - fxl * u.x, foot.y - fxl * u.y};
  } else {
    const double exo = DimScaledSize(styles, dim, "DIMEXO");
    start = {origin.x + exo * u.x, origin.y + exo * u.y};
  }
  end = {foot.x + exe * u.x, foot.y + exe * u.y};
  return true;
}

// ===========================================================================================================================
// Environment information: the application records it, the user cannot set it, and it is not written into drawings.
inline void RecordEnvironment(sv::Store& s, const std::string& locale, const std::string& menu_path, const std::string& profile) {
  s.SetInternal("LOCALE", locale);
  s.SetInternal("MENUNAME", menu_path);
  s.SetInternal("CPROFILE", profile);
}

}  // namespace dino8::kernel::cad2d::sq14
