#pragma once

// 2D drafting geometry (header only, namespace dino8::kernel::cad2d), built on cad2d_units_calc.h and cad2d_expr.h:
//  * apparent intersections of two 3D segments in an orthographic or a perspective view (object snap);
//  * the plan view of the current, a named or the world coordinate system (PLAN);
//  * oblique extension lines of a linear dimension (DIMEDIT Oblique);
//  * polar arrays about a point or a two-point axis, associative or independent (ARRAYPOLAR);
//  * scaling text, multiline text, attributes and attribute definitions about a justification point (TSCALE);
//  * the horizontal geometric constraint of a line or of two points in the active UCS (GCHORIZONTAL);
//  * exploding polylines with bulges and block references with property inheritance;
//  * clipping lines to a rectangular view crop region.
// Written from the mathematics of each operation (rotation matrices, Rodrigues' formula, the singular values of a 2x2 map, Liang-Barsky clipping).

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_expr.h"
#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d {

// ===========================================================================================================================
// Apparent intersection.
struct ApparentHit {
  bool found = false;
  V3 on_a, on_b;      // the point of each object that lies on the line of sight through the crossing
  double ta = 0, tb = 0;  // parameters on a0..a1 and b0..b1 (0 at the start, 1 at the end)
  double gap = 0;     // distance between on_a and on_b; zero when the objects really meet
};

// Orthographic view looking along `view_dir`. `extended` also accepts crossings of the extensions of the segments.
inline ApparentHit ApparentIntersection(V3 a0, V3 a1, V3 b0, V3 b1, V3 view_dir, bool extended) {
  ApparentHit h;
  const double vl = Len(view_dir);
  if (vl < 1e-14) return h;
  const V3 d = (1.0 / vl) * view_dir;
  // Project onto the plane normal to d: p - (p.d) d.
  auto proj = [&](V3 p) { return p - Dot(p, d) * d; };
  const V3 pa = proj(a0), da = proj(a1) - proj(a0), pb = proj(b0), db = proj(b1) - proj(b0);
  // Solve pa + s da = pb + t db in the projection plane; the cross product along d gives the 2D determinant.
  const double den = Dot(Cross(da, db), d);
  const double scale = std::max({Len(da), Len(db), 1e-300});
  if (std::fabs(den) <= 1e-12 * scale * scale) return h;  // parallel in this view (also two zero-length segments, where both sides underflow to 0)
  const V3 w = pb - pa;
  const double s = Dot(Cross(w, db), d) / den, t = Dot(Cross(w, da), d) / den;
  const double eps = 1e-9;
  if (!extended && (s < -eps || s > 1 + eps || t < -eps || t > 1 + eps)) return h;
  h.found = true;
  h.ta = s;
  h.tb = t;
  h.on_a = a0 + s * (a1 - a0);
  h.on_b = b0 + t * (b1 - b0);
  h.gap = Len(h.on_a - h.on_b);
  return h;
}

// Perspective view from `eye`: the crossing lies on a ray from the eye, in front of it.
inline ApparentHit ApparentIntersectionPerspective(V3 a0, V3 a1, V3 b0, V3 b1, V3 eye, bool extended) {
  ApparentHit h;
  const V3 da = a1 - a0, db = b1 - b0;
  const V3 na = Cross(a0 - eye, a1 - eye), nb = Cross(b0 - eye, b1 - eye);
  const V3 r = Cross(na, nb);  // direction of the line of sight common to both planes through the eye
  if (Len(r) < 1e-12 * Len(na) * Len(nb) || Len(na) < 1e-14 || Len(nb) < 1e-14) return h;
  auto hit = [&](V3 p0, V3 d, double& param, V3& pt) {
    const V3 dxr = Cross(d, r);
    const double dd = Dot(dxr, dxr);
    if (dd < 1e-24) return false;
    param = -Dot(Cross(p0 - eye, r), dxr) / dd;
    pt = p0 + param * d;
    return true;
  };
  double s, t;
  V3 pa, pb;
  if (!hit(a0, da, s, pa) || !hit(b0, db, t, pb)) return h;
  if (Dot(pa - eye, r) * Dot(pb - eye, r) <= 0) return h;  // on opposite sides of the eye
  const double eps = 1e-9;
  if (!extended && (s < -eps || s > 1 + eps || t < -eps || t > 1 + eps)) return h;
  h.found = true;
  h.ta = s;
  h.tb = t;
  h.on_a = pa;
  h.on_b = pb;
  h.gap = Len(pa - pb);
  return h;
}

// ===========================================================================================================================
// Plan view.
struct Ucs {
  V3 origin{0, 0, 0}, x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};
};
inline bool UcsValid(const Ucs& u) {
  const double e = 1e-9;
  return std::fabs(Len(u.x) - 1) < e && std::fabs(Len(u.y) - 1) < e && std::fabs(Len(u.z) - 1) < e && std::fabs(Dot(u.x, u.y)) < e && std::fabs(Dot(u.x, u.z)) < e &&
         std::fabs(Dot(u.y, u.z)) < e && Dot(Cross(u.x, u.y), u.z) > 0;
}
struct ViewBasis {
  V3 target, right, up, toward_viewer;
};
inline ViewBasis PlanView(const Ucs& u) { return ViewBasis{u.origin, u.x, u.y, u.z}; }
struct UcsTable {
  Ucs current;
  std::map<std::string, Ucs> named;
};
// PLAN with an option: "" or "Current", "World", or the name of a saved UCS. False (and `out` untouched) for an unknown name or a UCS that is not a right-handed frame.
inline bool PlanCommand(const UcsTable& t, const std::string& option, ViewBasis& out) {
  const std::string o = Upper(option);
  if (o.empty() || o == "C" || o == "CURRENT") { if (!UcsValid(t.current)) return false; out = PlanView(t.current); return true; }
  if (o == "W" || o == "WORLD") { out = PlanView(Ucs()); return true; }
  for (const auto& kv : t.named) {
    if (Upper(kv.first) == o) { if (!UcsValid(kv.second)) return false; out = PlanView(kv.second); return true; }
  }
  return false;
}
// Where a world point appears: screen x to the right, y up, depth toward the viewer, all measured from the target.
inline V3 ToScreen(const ViewBasis& v, V3 p) {
  const V3 d = p - v.target;
  return {Dot(d, v.right), Dot(d, v.up), Dot(d, v.toward_viewer)};
}

// ===========================================================================================================================
// Oblique extension lines.
struct ObliqueDim {
  bool ok = false;
  V3 foot0, foot1;     // where the extension lines meet the dimension line
  double measured = 0; // the measured length: p0 to p1 projected on the dimension direction (unchanged by the slant)
  double drawn = 0;    // length of the dimension line between the feet
};
// A linear dimension measures p0 to p1 along `dir_deg`; its dimension line passes through `line_pt`. The extension lines of both points are slanted to `oblique_deg`
// from the UCS X axis (2D, in the UCS plane). Refused when the extension lines would run parallel to the dimension line.
inline ObliqueDim ObliqueLinearDimension(P2 p0, P2 p1, P2 line_pt, double dir_deg, double oblique_deg) {
  ObliqueDim o;
  const double dr = dir_deg * kPi / 180.0, orr = oblique_deg * kPi / 180.0;
  const P2 u{std::cos(dr), std::sin(dr)}, e{std::cos(orr), std::sin(orr)};
  const double cross_eu = e.x * u.y - e.y * u.x;
  if (std::fabs(cross_eu) < 1e-12) return o;
  auto foot = [&](P2 p) {
    // p + t e on the line through line_pt with direction u: cross(p + t e - line_pt, u) = 0.
    const double t = ((line_pt.x - p.x) * u.y - (line_pt.y - p.y) * u.x) / cross_eu;
    return V3{p.x + t * e.x, p.y + t * e.y, 0};
  };
  o.foot0 = foot(p0);
  o.foot1 = foot(p1);
  o.measured = std::fabs((p1.x - p0.x) * u.x + (p1.y - p0.y) * u.y);
  o.drawn = Len(o.foot1 - o.foot0);
  o.ok = true;
  return o;
}

// ===========================================================================================================================
// Polar array.
struct PolarSpec {
  V3 centre;                 // used when no axis is given: the axis is the Z direction through the centre
  bool use_axis = false;
  V3 axis_a, axis_b;         // two-point axis (3D)
  int count = 2;             // number of items around, including the original
  double fill_deg = 360;     // angle over which the items are spread
  bool has_between = false;
  double between_deg = 0;    // angle between items (used instead of the fill angle when has_between)
  int rows = 1;
  double row_distance = 0;   // radial distance between rows, outward from the axis
  int levels = 1;
  double level_distance = 0; // distance between levels along the axis
  bool rotate_items = true;
};
struct PolarItem {
  V3 pos;
  double rot_deg = 0;  // rotation of the item about the axis (0 when the items are not rotated)
  int k = 0, row = 0, level = 0;
};

inline V3 RotateAbout(V3 p, V3 axis_pt, V3 axis_unit, double deg) {
  const double t = deg * kPi / 180.0, c = std::cos(t), s = std::sin(t);
  const V3 v = p - axis_pt;
  return axis_pt + (c * v + s * Cross(axis_unit, v) + (Dot(axis_unit, v) * (1 - c)) * axis_unit);
}

// The positions of all items for an original at `base`. Empty (with `err`) for a count below 1, a non-positive row or level count, a zero angle, or a degenerate axis.
inline std::vector<PolarItem> PolarArray(V3 base, const PolarSpec& sp, std::string* err = nullptr) {
  std::vector<PolarItem> out;
  auto fail = [&](const char* m) { if (err) *err = m; return out; };
  if (sp.count < 1) return fail("the item count must be at least 1");
  if (sp.rows < 1 || sp.levels < 1) return fail("rows and levels must be at least 1");
  V3 ap = sp.centre, au{0, 0, 1};
  if (sp.use_axis) {
    ap = sp.axis_a;
    const V3 d = sp.axis_b - sp.axis_a;
    if (Len(d) < 1e-12) return fail("the two axis points coincide");
    au = (1.0 / Len(d)) * d;
  }
  double step = 0;
  if (sp.count > 1) {
    if (sp.has_between) step = sp.between_deg;
    else if (std::fabs(std::fabs(sp.fill_deg) - 360.0) < 1e-9) step = sp.fill_deg / sp.count;
    else step = sp.fill_deg / (sp.count - 1);
    if (step == 0) return fail("the angle is zero");
  }
  // The radial direction of the original: the part of (base - axis point) perpendicular to the axis.
  V3 rad = (base - ap) - Dot(base - ap, au) * au;
  const double rl = Len(rad);
  const V3 rad_unit = rl > 1e-14 ? (1.0 / rl) * rad : V3{0, 0, 0};
  if (sp.rows > 1 && rl < 1e-14) return fail("the original lies on the axis, rows have no direction");
  for (int l = 0; l < sp.levels; ++l)
    for (int r = 0; r < sp.rows; ++r)
      for (int k = 0; k < sp.count; ++k) {
        const V3 b = base + (r * sp.row_distance) * rad_unit + (l * sp.level_distance) * au;
        PolarItem it;
        it.k = k; it.row = r; it.level = l;
        it.pos = RotateAbout(b, ap, au, k * step);
        it.rot_deg = sp.rotate_items ? k * step : 0.0;
        out.push_back(it);
      }
  return out;
}

// An array that stays tied to its definition (associative) re-evaluates when a parameter changes; an independent array is a fixed set of copies.
class PolarArrayObject {
 public:
  PolarArrayObject(V3 base, const PolarSpec& spec, bool associative) : base_(base), spec_(spec), associative_(associative) { items_ = PolarArray(base_, spec_); }
  bool associative() const { return associative_; }
  const std::vector<PolarItem>& items() const { return items_; }
  bool SetCount(int n) { if (!associative_) return false; PolarSpec s = spec_; s.count = n; return Apply(s); }
  bool SetFill(double deg) { if (!associative_) return false; PolarSpec s = spec_; s.fill_deg = deg; s.has_between = false; return Apply(s); }
  bool SetRows(int rows, double distance) { if (!associative_) return false; PolarSpec s = spec_; s.rows = rows; s.row_distance = distance; return Apply(s); }
  bool MoveBase(V3 b) { if (!associative_) return false; base_ = b; items_ = PolarArray(base_, spec_); return true; }
  // Makes the items independent: the array becomes a fixed list.
  void Detach() { associative_ = false; }

 private:
  bool Apply(const PolarSpec& s) {
    std::vector<PolarItem> n = PolarArray(base_, s);
    if (n.empty()) return false;
    spec_ = s;
    items_ = std::move(n);
    return true;
  }
  V3 base_;
  PolarSpec spec_;
  bool associative_;
  std::vector<PolarItem> items_;
};

// ===========================================================================================================================
// TSCALE.
enum class TextKind { Text, MText, Attribute, AttributeDefinition };
struct TextEntity {
  TextKind kind = TextKind::Text;
  P2 ins;              // the insertion (justification) point
  double height = 1;   // character height
  double width = 1;    // length of the text box (the reference width of multiline text)
  double rot_deg = 0;
  int just_h = 0;      // 0 left, 1 centre, 2 right: where the insertion point sits in the box
  int just_v = 0;      // 0 bottom, 1 middle, 2 top
};
struct TextAnchor {
  bool existing = true;  // scale about the text's own justification point
  int h = 0, v = 0;      // otherwise the chosen point of the box: 0 left/bottom, 1 centre/middle, 2 right/top
};
inline P2 TextAnchorPoint(const TextEntity& t, const TextAnchor& a) {
  if (a.existing) return t.ins;
  const double r = t.rot_deg * kPi / 180.0, c = std::cos(r), s = std::sin(r);
  const double ox = (a.h / 2.0 - t.just_h / 2.0) * t.width, oy = (a.v / 2.0 - t.just_v / 2.0) * t.height;
  return {t.ins.x + c * ox - s * oy, t.ins.y + s * ox + c * oy};
}
// Scales by `factor` about the anchor; the anchor keeps its place. Refused for a factor that is not positive.
inline bool ScaleText(TextEntity& t, double factor, const TextAnchor& a = TextAnchor()) {
  if (!(factor > 0) || !std::isfinite(factor)) return false;
  const P2 p = TextAnchorPoint(t, a);
  t.ins = {p.x + factor * (t.ins.x - p.x), p.y + factor * (t.ins.y - p.y)};
  t.height *= factor;
  t.width *= factor;
  return true;
}
// Scales to a final character height.
inline bool ScaleTextToHeight(TextEntity& t, double final_height, const TextAnchor& a = TextAnchor()) {
  if (!(final_height > 0) || !(t.height > 0)) return false;
  return ScaleText(t, final_height / t.height, a);
}

// ===========================================================================================================================
// Horizontal constraint in the active UCS (an angle in the XY plane).
struct Ucs2 {
  P2 origin;
  double angle_deg = 0;  // direction of the UCS X axis
};
inline P2 ToLocal(const Ucs2& u, P2 p) {
  const double r = u.angle_deg * kPi / 180.0, c = std::cos(r), s = std::sin(r);
  const double dx = p.x - u.origin.x, dy = p.y - u.origin.y;
  return {c * dx + s * dy, -s * dx + c * dy};
}
inline P2 FromLocal(const Ucs2& u, P2 p) {
  const double r = u.angle_deg * kPi / 180.0, c = std::cos(r), s = std::sin(r);
  return {u.origin.x + c * p.x - s * p.y, u.origin.y + s * p.x + c * p.y};
}
// Makes the line a-b run along the UCS X direction: the end `fixed_end` (0 or 1) stays, the other end swings round it keeping the length and its side.
inline bool ApplyHorizontalLine(P2& a, P2& b, const Ucs2& u, int fixed_end) {
  if (fixed_end != 0 && fixed_end != 1) return false;
  P2& fixed = fixed_end == 0 ? a : b;
  P2& moving = fixed_end == 0 ? b : a;
  const P2 lf = ToLocal(u, fixed), lm = ToLocal(u, moving);
  const double len = std::hypot(lm.x - lf.x, lm.y - lf.y);
  if (len < 1e-12) return false;
  const double side = lm.x - lf.x >= 0 ? 1.0 : -1.0;
  moving = FromLocal(u, {lf.x + side * len, lf.y});
  return true;
}
// Two constraint points: the second moves to the height of the first (along the UCS Y direction).
inline bool ApplyHorizontalPoints(P2& first, P2& second, const Ucs2& u) {
  const P2 l1 = ToLocal(u, first), l2 = ToLocal(u, second);
  second = FromLocal(u, {l2.x, l1.y});
  return true;
}
// A line that keeps itself horizontal while an end is dragged: the dragged end follows the target in the UCS X direction only.
struct HorizontalLine {
  P2 a, b;
  Ucs2 ucs;
  bool constrained = true;
  bool Drag(int end, P2 target) {
    if (end != 0 && end != 1) return false;
    P2& moved = end == 0 ? a : b;
    const P2& other = end == 0 ? b : a;
    if (!constrained) { moved = target; return true; }
    const P2 lt = ToLocal(ucs, target), lo = ToLocal(ucs, other);
    moved = FromLocal(ucs, {lt.x, lo.y});
    return true;
  }
};

// ===========================================================================================================================
// Explode.
constexpr int kColorByLayer = 256, kColorByBlock = 0;
struct Props {
  int color = kColorByLayer;
  std::string linetype = "BYLAYER";
  int lineweight = kLwByLayer;
  std::string layer = "0";
};
enum class EntKind { Line, Arc, Circle, Ellipse };
struct Ent {
  EntKind kind = EntKind::Line;
  P2 a, b;              // Line
  P2 c;                 // Arc, Circle, Ellipse centre
  double r = 0;         // Arc, Circle
  double a0 = 0, a1 = 0;  // Arc: start and end angle in degrees, counter-clockwise
  P2 ex, ey;            // Ellipse: the images of the unit X and Y vectors scaled by the radius: point(t) = c + cos(t) ex + sin(t) ey
  double t0 = 0, t1 = 0;  // Ellipse parameter range, radians (a full ellipse is 0 to 2 pi)
  Props props;
};
struct PlineVertex {
  P2 p;
  double bulge = 0;  // tan(included angle / 4), positive counter-clockwise, towards the next vertex
};
struct Pline {
  std::vector<PlineVertex> v;
  bool closed = false;
  Props props;
};

inline double NormDeg(double d) { d = std::fmod(d, 360.0); if (d < 0) d += 360.0; if (d >= 360.0) d = 0.0; return d; }  // [0, 360): a tiny negative angle folds to 0

// An arc through p and q with the given bulge (non-zero), as a counter-clockwise arc.
inline Ent BulgeArc(P2 p, P2 q, double bulge) {
  Ent e;
  e.kind = EntKind::Arc;
  const double chord = Dist(p, q);
  const double included = 4.0 * std::atan(bulge);  // signed
  e.r = chord / (2.0 * std::sin(std::fabs(included) / 2.0));
  const P2 m{(p.x + q.x) / 2, (p.y + q.y) / 2};
  const P2 left{-(q.y - p.y) / chord, (q.x - p.x) / chord};  // unit normal, left of p -> q
  const double d = (chord / 2.0) * (1.0 - bulge * bulge) / (2.0 * bulge);  // signed distance of the centre to the left of the chord
  e.c = {m.x + d * left.x, m.y + d * left.y};
  const double ap = std::atan2(p.y - e.c.y, p.x - e.c.x) * 180.0 / kPi, aq = std::atan2(q.y - e.c.y, q.x - e.c.x) * 180.0 / kPi;
  if (bulge > 0) { e.a0 = NormDeg(ap); e.a1 = NormDeg(aq); } else { e.a0 = NormDeg(aq); e.a1 = NormDeg(ap); }
  return e;
}

inline std::vector<Ent> ExplodePolyline(const Pline& pl) {
  std::vector<Ent> out;
  const size_t n = pl.v.size();
  if (n < 2) return out;
  const size_t segs = pl.closed ? n : n - 1;
  for (size_t i = 0; i < segs; ++i) {
    const PlineVertex& s = pl.v[i];
    const PlineVertex& t = pl.v[(i + 1) % n];
    if (Dist(s.p, t.p) < 1e-14) continue;
    Ent e;
    if (std::fabs(s.bulge) < 1e-14) { e.kind = EntKind::Line; e.a = s.p; e.b = t.p; }
    else e = BulgeArc(s.p, t.p, s.bulge);
    e.props = pl.props;
    out.push_back(e);
  }
  return out;
}

struct BlockRef {
  P2 insert;
  double sx = 1, sy = 1;
  double rot_deg = 0;
  std::vector<Ent> content;  // in the block's own coordinates
  Props props;
};
struct Mat2 {
  double a = 1, b = 0, c = 0, d = 1;  // [a b; c d]
  P2 Apply(P2 p) const { return {a * p.x + b * p.y, c * p.x + d * p.y}; }
};
// The semi-axes of the ellipse c + cos t ex + sin t ey: lengths of the major and minor axis and the direction of the major axis in degrees.
struct EllipseAxes {
  double major = 0, minor = 0, major_dir_deg = 0;
};
inline EllipseAxes EllipseSemiAxes(const Ent& e) {
  // The map L has columns ex, ey; its singular values are the semi-axes (closed form for 2x2).
  const double a = e.ex.x, b = e.ey.x, c = e.ex.y, d = e.ey.y;
  const double E = (a + d) / 2, F = (a - d) / 2, G = (c + b) / 2, H = (c - b) / 2;
  const double Q = std::hypot(E, H), R = std::hypot(F, G);
  const double a1 = std::atan2(G, F), a2 = std::atan2(H, E);
  EllipseAxes ax;
  ax.major = Q + R;
  ax.minor = std::fabs(Q - R);
  ax.major_dir_deg = NormDeg(((a2 + a1) / 2.0) * 180.0 / kPi);
  if (ax.major_dir_deg >= 180.0 - 1e-9) ax.major_dir_deg -= 180.0;
  return ax;
}

// Properties that are by block take the insert's; entities on layer "0" take the insert's layer; everything else keeps its own.
inline Props InheritProps(const Props& own, const Props& insert) {
  Props p = own;
  if (own.color == kColorByBlock) p.color = insert.color;
  if (own.linetype == "BYBLOCK") p.linetype = insert.linetype;
  if (own.lineweight == kLwByBlock) p.lineweight = insert.lineweight;
  if (own.layer == "0") p.layer = insert.layer;
  return p;
}

inline std::vector<Ent> ExplodeBlock(const BlockRef& br) {
  std::vector<Ent> out;
  const double r = br.rot_deg * kPi / 180.0, cs = std::cos(r), sn = std::sin(r);
  // Scale first, then rotate, then move: L = R(rot) diag(sx, sy).
  const Mat2 L{cs * br.sx, -sn * br.sy, sn * br.sx, cs * br.sy};
  const bool uniform = std::fabs(std::fabs(br.sx) - std::fabs(br.sy)) < 1e-12;
  const bool mirrored = br.sx * br.sy < 0;
  auto pt = [&](P2 p) { const P2 q = L.Apply(p); return P2{q.x + br.insert.x, q.y + br.insert.y}; };
  for (const Ent& e : br.content) {
    Ent o = e;
    o.props = InheritProps(e.props, br.props);
    if (e.kind == EntKind::Line) { o.a = pt(e.a); o.b = pt(e.b); out.push_back(o); continue; }
    if (e.kind == EntKind::Ellipse) {
      o.c = pt(e.c);
      o.ex = L.Apply(e.ex);
      o.ey = L.Apply(e.ey);
      out.push_back(o);
      continue;
    }
    // Circle or arc.
    if (uniform) {
      o.c = pt(e.c);
      o.r = e.r * std::fabs(br.sx);
      if (e.kind == EntKind::Arc) {
        const double off = br.sx < 0 ? 180.0 : 0.0;  // diag(-k, +-k) turns a direction by half a turn before the rest
        if (!mirrored) { o.a0 = NormDeg(e.a0 + off + br.rot_deg); o.a1 = NormDeg(e.a1 + off + br.rot_deg); }
        else {  // a mirror reverses the sense: the old end becomes the new start, angles reflect about the X axis first
          o.a0 = NormDeg(-e.a1 + off + br.rot_deg);
          o.a1 = NormDeg(-e.a0 + off + br.rot_deg);
        }
      }
      out.push_back(o);
      continue;
    }
    // Non-uniform scale: a circle becomes an ellipse, an arc an elliptical arc over the same parameter range.
    o.kind = EntKind::Ellipse;
    o.c = pt(e.c);
    o.ex = L.Apply({e.r, 0});
    o.ey = L.Apply({0, e.r});
    if (e.kind == EntKind::Circle) { o.t0 = 0; o.t1 = 2 * kPi; }
    else {
      o.t0 = e.a0 * kPi / 180.0;
      o.t1 = e.a1 * kPi / 180.0;
      if (o.t1 <= o.t0) o.t1 += 2 * kPi;
    }
    out.push_back(o);
  }
  return out;
}

// ===========================================================================================================================
// View crop region (an axis-aligned rectangle).
struct Seg {
  P2 a, b;
};
struct CropRegion {
  double xmin = 0, ymin = 0, xmax = 1, ymax = 1;
  bool boundary_visible = true;
};
// Liang-Barsky clipping of one segment; false when nothing (or only a single point) is inside.
inline bool ClipSegment(Seg s, const CropRegion& r, Seg& out) {
  const double dx = s.b.x - s.a.x, dy = s.b.y - s.a.y;
  const double p[4] = {-dx, dx, -dy, dy};
  const double q[4] = {s.a.x - r.xmin, r.xmax - s.a.x, s.a.y - r.ymin, r.ymax - s.a.y};
  double t0 = 0, t1 = 1;
  for (int i = 0; i < 4; ++i) {
    if (p[i] == 0) { if (q[i] < 0) return false; continue; }
    const double t = q[i] / p[i];
    if (p[i] < 0) { if (t > t1) return false; t0 = std::max(t0, t); }
    else { if (t < t0) return false; t1 = std::min(t1, t); }
  }
  if (t1 - t0 < 1e-12) return false;
  out = Seg{{s.a.x + t0 * dx, s.a.y + t0 * dy}, {s.a.x + t1 * dx, s.a.y + t1 * dy}};
  return true;
}
struct CroppedView {
  std::vector<Seg> content;
  std::vector<Seg> boundary;  // the four edges of the region; empty when the boundary is hidden
};
inline CroppedView CropView(const std::vector<Seg>& lines, const CropRegion& r) {
  CroppedView v;
  for (const Seg& s : lines) { Seg o; if (ClipSegment(s, r, o)) v.content.push_back(o); }
  if (r.boundary_visible) {
    v.boundary = {{{r.xmin, r.ymin}, {r.xmax, r.ymin}}, {{r.xmax, r.ymin}, {r.xmax, r.ymax}}, {{r.xmax, r.ymax}, {r.xmin, r.ymax}}, {{r.xmin, r.ymax}, {r.xmin, r.ymin}}};
  }
  return v;
}

}  // namespace dino8::kernel::cad2d
