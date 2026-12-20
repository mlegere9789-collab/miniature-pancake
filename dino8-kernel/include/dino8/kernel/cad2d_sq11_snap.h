#pragma once

// Cursor, snap and grid logic of the 2D drafting kernel (header only, namespace dino8::kernel::cad2d::sq11), written from the plain
// geometry of each rule (projection on the axes of a coordinate system, planes parallel to a coordinate plane, multiples of a spacing):
//  * ortho mode: the cursor offset is projected onto the UCS axis it lies closest to;
//  * OSNAPZ: object snap points keep their own Z, or are moved along the UCS Z axis onto the UCS XY plane or the plane at ELEV;
//  * the 3D object snap list "ZVERTEX,ZMIDPOINT,..." or NONE as a bit mask;
//  * the GRID command (spacing, multiple of the snap spacing, on, off, snap, major frequency, adaptive density, subdivision, aspect)
//    on top of the system-variable store, and the grid lines and displayed spacing it implies.

#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_geom.h"
#include "dino8/kernel/cad2d_sysvars.h"

namespace dino8::kernel::cad2d::sq11 {

// ===========================================================================================================================
// Ortho mode.
enum class CursorInput { Pointer, Typed };

inline void ToggleOrtho(bool& on) { on = !on; }

// The point the cursor stands at. With ortho on and the pointer driving, the offset from `base` keeps only its largest component along the
// UCS X axis, the UCS Y axis, or (in a 3D view) the UCS Z axis; the first axis wins a tie. Typed coordinates and any active override leave
// the cursor where it is, and so does ortho off.
inline V3 OrthoCursor(const Ucs& u, V3 base, V3 cursor, bool ortho_on, bool view3d, CursorInput input, bool override_active) {
  if (!ortho_on || input == CursorInput::Typed || override_active) return cursor;
  const V3 d = cursor - base;
  const double dx = Dot(d, u.x), dy = Dot(d, u.y), dz = Dot(d, u.z);
  V3 axis = u.x;
  double best = dx;
  if (std::fabs(dy) > std::fabs(best)) { axis = u.y; best = dy; }
  if (view3d && std::fabs(dz) > std::fabs(best)) { axis = u.z; best = dz; }
  return base + best * axis;
}

// ===========================================================================================================================
// OSNAPZ: 0 the snap point keeps its own Z, 1 it is moved along the UCS Z axis onto the UCS XY plane, 2 onto the plane parallel to it at ELEV.
inline bool SetOsnapZ(int& osnapz, int v) {
  if (v < 0 || v > 2) return false;
  osnapz = v;
  return true;
}
inline V3 ApplyOsnapZ(const Ucs& u, V3 snap, int osnapz, double elev) {
  if (osnapz != 1 && osnapz != 2) return snap;
  const V3 d = snap - u.origin;
  const double z = osnapz == 1 ? 0.0 : elev;
  return u.origin + Dot(d, u.x) * u.x + Dot(d, u.y) * u.y + z * u.z;
}

// ===========================================================================================================================
// The 3D object snap list.
constexpr unsigned kZVertex = 1, kZMidpoint = 2, kZCenter = 4, kZKnot = 8, kZPerpendicular = 16, kZNearest = 32;

// Accepts a comma-separated list of ZVERTEX, ZMIDPOINT, ZCENTER, ZKNOT, ZPERPENDICULAR, ZNEAREST (any case, each written in full or cut
// to at least its first three letters) or the single word NONE (at least NON), which clears every mode. Anything else (an unknown or
// ambiguous word, an empty item, an empty list, NONE next to other items) is refused and `mask` is left as it was.
inline bool ParseOsnap3d(const std::string& text, unsigned& mask) {
  struct Mode { const char* name; unsigned bit; };
  static const Mode modes[6] = {{"ZVERTEX", kZVertex}, {"ZMIDPOINT", kZMidpoint}, {"ZCENTER", kZCenter},
                                {"ZKNOT", kZKnot},     {"ZPERPENDICULAR", kZPerpendicular}, {"ZNEAREST", kZNearest}};
  std::vector<std::string> items;
  size_t pos = 0;
  while (true) {
    const size_t comma = text.find(',', pos);
    items.push_back(sv::Up(sv::Trim(text.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos))));
    if (comma == std::string::npos) break;
    pos = comma + 1;
  }
  auto prefix_of = [](const std::string& word, const std::string& full) { return word.size() >= 3 && word.size() <= full.size() && full.compare(0, word.size(), word) == 0; };
  unsigned out = 0;
  for (const std::string& w : items) {
    if (w.empty()) return false;
    if (prefix_of(w, "NONE")) {
      if (items.size() != 1) return false;
      mask = 0;
      return true;
    }
    bool found = false;
    for (const Mode& m : modes)
      if (prefix_of(w, m.name)) { out |= m.bit; found = true; }
    if (!found) return false;
  }
  mask = out;
  return true;
}

// ===========================================================================================================================
// The GRID command.
struct GridExtras {
  int major = 5;            // every `major`-th grid line is a major line
  bool adaptive = true;     // too dense a grid is shown with a larger spacing
  bool subdivision = true;  // with adaptive on, a grid zoomed in far enough is shown with a finer spacing
};
enum class GridRes { Ok, Refused, NotForIsometric };

constexpr double kMinGridPixels = 8.0;  // the closest the displayed grid lines may be on the screen

// One command-line entry: a spacing (one number for both directions), a multiple of the snap spacing (number followed by x), ON, OFF,
// SNAP, MAJOR n, ADAPTIVE ON|OFF, SUBDIVISION ON|OFF or ASPECT x y (separate X and Y spacing, not with isometric snap). Options may be
// cut to ON, OFF, S, M, AD, SU, AS. A refused entry changes nothing.
inline GridRes GridCommand(sv::Store& s, GridExtras& ex, const std::string& input, bool isometric_snap) {
  std::vector<std::string> t;
  {
    size_t i = 0;
    while (i < input.size()) {
      while (i < input.size() && std::isspace(static_cast<unsigned char>(input[i]))) ++i;
      size_t j = i;
      while (j < input.size() && !std::isspace(static_cast<unsigned char>(input[j]))) ++j;
      if (j > i) t.push_back(input.substr(i, j - i));
      i = j;
    }
  }
  if (t.empty()) return GridRes::Refused;
  const std::string w = sv::Up(t[0]);
  auto is_opt = [&](const char* full, size_t min_len) { return w.size() >= min_len && w.size() <= std::string(full).size() && std::string(full).compare(0, w.size(), w) == 0; };
  auto onoff = [&](const std::string& v, bool& out) {
    const std::string u = sv::Up(v);
    if (u == "ON") { out = true; return true; }
    if (u == "OFF") { out = false; return true; }
    return false;
  };
  double a = 0, b = 0;
  if (t.size() == 1 && sv::ParseReal(w, a)) {
    if (!(a > 0)) return GridRes::Refused;
    return s.SetPoint("GRIDUNIT", a, a) == sv::Res::Ok ? GridRes::Ok : GridRes::Refused;
  }
  if (t.size() == 1 && w.size() > 1 && w.back() == 'X' && sv::ParseReal(w.substr(0, w.size() - 1), a)) {
    if (!(a > 0)) return GridRes::Refused;
    double sx = 0, sy = 0;
    s.GetPoint("SNAPUNIT", sx, sy);
    return s.SetPoint("GRIDUNIT", a * sx, a * sy) == sv::Res::Ok ? GridRes::Ok : GridRes::Refused;
  }
  if (t.size() == 1 && is_opt("ON", 2)) return s.SetNumber("GRIDMODE", 1) == sv::Res::Ok ? GridRes::Ok : GridRes::Refused;
  if (t.size() == 1 && is_opt("OFF", 3)) return s.SetNumber("GRIDMODE", 0) == sv::Res::Ok ? GridRes::Ok : GridRes::Refused;
  if (t.size() == 1 && is_opt("SNAP", 1)) {
    double sx = 0, sy = 0;
    s.GetPoint("SNAPUNIT", sx, sy);
    return s.SetPoint("GRIDUNIT", sx, sy) == sv::Res::Ok ? GridRes::Ok : GridRes::Refused;
  }
  if (t.size() == 2 && is_opt("MAJOR", 1)) {
    long long n = 0;
    if (!sv::ParseInt(t[1], n) || n < 1) return GridRes::Refused;
    ex.major = static_cast<int>(n);
    return GridRes::Ok;
  }
  if (t.size() == 2 && is_opt("ADAPTIVE", 2)) {
    bool v = false;
    if (!onoff(t[1], v)) return GridRes::Refused;
    ex.adaptive = v;
    return GridRes::Ok;
  }
  if (t.size() == 2 && is_opt("SUBDIVISION", 2)) {
    bool v = false;
    if (!onoff(t[1], v)) return GridRes::Refused;
    ex.subdivision = v;
    return GridRes::Ok;
  }
  if (t.size() == 3 && is_opt("ASPECT", 2)) {
    if (isometric_snap) return GridRes::NotForIsometric;
    if (!sv::ParseReal(t[1], a) || !sv::ParseReal(t[2], b) || !(a > 0) || !(b > 0)) return GridRes::Refused;
    return s.SetPoint("GRIDUNIT", a, b) == sv::Res::Ok ? GridRes::Ok : GridRes::Refused;
  }
  return GridRes::Refused;
}

// The spacing the grid is drawn with. The screen distance of neighbouring lines is spacing x pixels_per_unit. With adaptive off the grid
// keeps its spacing. With adaptive on, a grid whose lines are closer than kMinGridPixels is shown with spacing x major^k for the
// smallest k >= 0 that brings them to kMinGridPixels or more; with subdivision also on, k may be negative: the finest spacing x major^k
// whose lines are still kMinGridPixels or more apart is shown. A major frequency of 1 cannot change the spacing.
inline double DisplayedGridSpacing(double spacing, int major, bool adaptive, bool subdivision, double pixels_per_unit) {
  if (!adaptive || major < 2 || !(spacing > 0) || !(pixels_per_unit > 0)) return spacing;
  double sp = spacing;
  while (sp * pixels_per_unit < kMinGridPixels) sp *= major;
  if (subdivision)
    while (sp / major * pixels_per_unit >= kMinGridPixels) sp /= major;
  return sp;
}

struct GridLine {
  double pos;
  bool major;
};
// The grid lines of one direction inside lo..hi (both ends included): positions origin + k x spacing for whole k, every `major`-th (k a
// multiple of it, k = 0 included) a major line, in increasing order.
inline std::vector<GridLine> GridLines(double lo, double hi, double origin, double spacing, int major) {
  std::vector<GridLine> out;
  if (!(spacing > 0) || major < 1 || hi < lo) return out;
  const double eps = spacing * 1e-9;
  long long k0 = static_cast<long long>(std::ceil((lo - origin) / spacing - 1e-9));
  for (long long k = k0; origin + static_cast<double>(k) * spacing <= hi + eps; ++k) {
    const double p = origin + static_cast<double>(k) * spacing;
    if (p < lo - eps) continue;
    out.push_back({p, k % major == 0});
  }
  return out;
}

}  // namespace dino8::kernel::cad2d::sq11
