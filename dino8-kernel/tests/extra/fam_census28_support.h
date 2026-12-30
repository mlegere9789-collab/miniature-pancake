// Shared checks of the census28 family: one function per implementation, each looping over the cases of one clause group of one Register row.
// Expected values are in data/fam_census28_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_draft2d.h"
#include "dino8/kernel/cad2d_geom.h"
#include "dino8/kernel/cad2d_sq11_geom.h"
#include "dino8/kernel/cad2d_sq19_edit.h"
#include "dino8/kernel/cad2d_sq23_draw.h"
#include "dino8/kernel/cad2d_sq23_mass.h"
#include "dino8/kernel/cad2d_units_calc.h"
#include "fam_census28_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_census28 {

namespace c2d = dino8::kernel::cad2d;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

inline std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}

inline bool Close(double got, double want, double tol) { return std::fabs(got - want) <= tol * std::max(1.0, std::fabs(want)); }

inline void CkNum(const char* row, const char* label, const char* name, double got, double want, double tol) {
  Ck(Close(got, want, tol), row, label, std::string(name) + ": got " + Num(got) + ", want " + Num(want) + ", tolerance " + Num(tol));
}

inline int Count(const char* row, const char* group, int n) {
  Ck(n > 0, row, group, "the clause group has cases");
  return n;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// RegularPolygon (centre method). a = [sides, cx, cy, radius, inscribed, start]; want = [count, side, apothem, circumradius, v0, v1, vlast].
inline int CheckPolygon(const char* row, const std::vector<NumCase>& cases, const char* group) {
  int n = 0;
  dino8::kernel::cad2d::sv::Store store(false);
  Ck(store.SetNumber("POLYSIDES", 7) == dino8::kernel::cad2d::sv::Res::Ok, row, group, "the polygon-sides variable is set to 7 for the cases that give 0 sides");
  for (const NumCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    const c2d::P2 centre{c.a[1], c.a[2]};
    const std::vector<c2d::P2> v = c2d::sq11::RegularPolygon(store, static_cast<int>(c.a[0]), centre, c.a[3], c.a[4] != 0.0, c.a[5]);
    Ck(static_cast<double>(v.size()) == c.want[0], row, c.label, "vertex count: got " + std::to_string(v.size()) + ", want " + Num(c.want[0]));
    if (v.empty() || static_cast<double>(v.size()) != c.want[0]) continue;
    const double R = c.want[3];
    double worst_r = 0, worst_s = 0;
    for (size_t i = 0; i < v.size(); ++i) {
      worst_r = std::max(worst_r, std::fabs(c2d::Dist(v[i], centre) - R));
      worst_s = std::max(worst_s, std::fabs(c2d::Dist(v[i], v[(i + 1) % v.size()]) - c.want[1]));
    }
    CkNum(row, c.label, "largest deviation of a vertex distance from the circumradius", worst_r, 0.0, c.tol * std::max(1.0, R));
    CkNum(row, c.label, "largest deviation of a side from the regular side", worst_s, 0.0, c.tol * std::max(1.0, R));
    const c2d::P2 mid{(v[0].x + v[1].x) / 2, (v[0].y + v[1].y) / 2};
    CkNum(row, c.label, "apothem", c2d::Dist(mid, centre), c.want[2], c.tol);
    CkNum(row, c.label, "first x", v[0].x, c.want[4], c.tol);
    CkNum(row, c.label, "first y", v[0].y, c.want[5], c.tol);
    CkNum(row, c.label, "second x", v[1].x, c.want[6], c.tol);
    CkNum(row, c.label, "second y", v[1].y, c.want[7], c.tol);
    CkNum(row, c.label, "last x", v.back().x, c.want[8], c.tol);
    CkNum(row, c.label, "last y", v.back().y, c.want[9], c.tol);
  }
  return Count(row, group, n);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// MakeDonuts. a = [inside, outside, centres...]; want = [ok, rings, middle radius, width, area, solid].
inline int CheckDonut(const char* row, const std::vector<NumCase>& cases, const char* group) {
  namespace s23 = dino8::kernel::cad2d::sq23;
  const double pi = 3.14159265358979323846;
  int n = 0;
  std::map<int, std::string> reason_text;  // refusal class -> message: the same reason gives the same message, different reasons different messages
  for (const NumCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    std::vector<c2d::P2> centres;
    for (size_t i = 2; i + 1 < c.a.size(); i += 2) centres.push_back({c.a[i], c.a[i + 1]});
    const s23::DonutResult r = s23::MakeDonuts(c.a[0], c.a[1], centres);
    Ck(r.ok == (c.want[0] != 0.0), row, c.label, std::string("acceptance: got ") + (r.ok ? "ok" : "refused"));
    if (c.want[0] == 0.0) {
      Ck(r.rings.empty() && !r.error.empty(), row, c.label, "a refused donut has no ring and gives a message");
      const int cls = static_cast<int>(c.want[6]);
      if (cls != 0) {
        const auto it = reason_text.find(cls);
        if (it == reason_text.end()) {
          for (const auto& kv : reason_text) Ck(kv.second != r.error, row, c.label, "a different refusal reason gives a different message");
          reason_text[cls] = r.error;
        } else {
          Ck(it->second == r.error, row, c.label, "the same refusal reason gives the same message");
        }
      }
      continue;
    }
    Ck(r.error.empty(), row, c.label, "an accepted donut gives no message");
    Ck(static_cast<double>(r.rings.size()) == c.want[1], row, c.label, "ring count: got " + std::to_string(r.rings.size()));
    if (static_cast<double>(r.rings.size()) != c.want[1]) continue;
    for (size_t k = 0; k < r.rings.size(); ++k) {
      const s23::WidePline& p = r.rings[k];
      const std::string tag = std::string("ring ") + std::to_string(k) + " ";
      Ck(p.closed, row, c.label, tag + "is closed");
      Ck(p.solid == (c.want[5] != 0.0), row, c.label, tag + "solid flag");
      Ck(p.v.size() == 2, row, c.label, tag + "has two vertices");
      if (p.v.size() != 2) continue;
      const double cx = centres[k].x, cy = centres[k].y;
      CkNum(row, c.label, (tag + "first x").c_str(), p.v[0].p.x, cx - c.want[2], c.tol);
      CkNum(row, c.label, (tag + "first y").c_str(), p.v[0].p.y, cy, c.tol);
      CkNum(row, c.label, (tag + "second x").c_str(), p.v[1].p.x, cx + c.want[2], c.tol);
      CkNum(row, c.label, (tag + "second y").c_str(), p.v[1].p.y, cy, c.tol);
      for (int j = 0; j < 2; ++j) {
        CkNum(row, c.label, (tag + "bulge").c_str(), p.v[static_cast<size_t>(j)].bulge, 1.0, c.tol);
        CkNum(row, c.label, (tag + "start width").c_str(), p.v[static_cast<size_t>(j)].w0, c.want[3], c.tol);
        CkNum(row, c.label, (tag + "end width").c_str(), p.v[static_cast<size_t>(j)].w1, c.want[3], c.tol);
      }
      // the covered ring: a band of width w about a circle of radius rc, area 2 pi rc w
      const double rc = (p.v[1].p.x - p.v[0].p.x) / 2;
      CkNum(row, c.label, (tag + "covered area").c_str(), 2 * pi * rc * p.v[0].w0, c.want[4], c.tol);
    }
  }
  return Count(row, group, n);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// Measures. kind 0: distance a = [x0,y0,x1,y1], want = [d]; kind 1: polygon a = [n, pts...], want = [ok, area, perimeter, cx, cy];
// kind 2: circle a = [cx,cy,r], want = [area, perimeter, cx, cy]; kind 3: region a = [n, outer..., m, island..., ...], want like polygon.
enum MeasureKind { kMeasure_dist = 0, kMeasure_poly = 1, kMeasure_circle = 2, kMeasure_region = 3 };

inline std::vector<c2d::P2> TakePoints(const std::vector<double>& a, size_t& i) {
  const size_t cnt = static_cast<size_t>(a[i++]);
  std::vector<c2d::P2> pts;
  for (size_t k = 0; k < cnt; ++k, i += 2) pts.push_back({a[i], a[i + 1]});
  return pts;
}

inline void CheckFigure(const char* row, const NumCase& c, bool ok, const dino8::kernel::cad2d::sq19::AreaFigure& f) {
  Ck(ok == (c.want[0] != 0.0), row, c.label, std::string("acceptance: got ") + (ok ? "ok" : "refused"));
  if (!ok || c.want[0] == 0.0) return;
  CkNum(row, c.label, "area", f.area, c.want[1], c.tol);
  CkNum(row, c.label, "perimeter", f.perimeter, c.want[2], c.tol);
  CkNum(row, c.label, "centroid x", f.centroid.x, c.want[3], c.tol);
  CkNum(row, c.label, "centroid y", f.centroid.y, c.want[4], c.tol);
}

inline int CheckMeasure(const char* row, const std::vector<NumCase>& cases, const char* group, int kind) {
  namespace s19 = dino8::kernel::cad2d::sq19;
  int n = 0;
  for (const NumCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    if (kind == kMeasure_dist) {
      CkNum(row, c.label, "distance", c2d::Dist({c.a[0], c.a[1]}, {c.a[2], c.a[3]}), c.want[0], c.tol);
    } else if (kind == kMeasure_poly) {
      size_t i = 0;
      const std::vector<c2d::P2> pts = TakePoints(c.a, i);
      s19::AreaFigure f;
      const bool ok = s19::PolygonMeasure(pts, f);
      CheckFigure(row, c, ok, f);
    } else if (kind == kMeasure_circle) {
      const s19::AreaFigure f = s19::CircleMeasure({c.a[0], c.a[1]}, c.a[2]);
      CkNum(row, c.label, "area", f.area, c.want[0], c.tol);
      CkNum(row, c.label, "perimeter", f.perimeter, c.want[1], c.tol);
      CkNum(row, c.label, "centroid x", f.centroid.x, c.want[2], c.tol);
      CkNum(row, c.label, "centroid y", f.centroid.y, c.want[3], c.tol);
    } else {
      size_t i = 0;
      const std::vector<c2d::P2> outer = TakePoints(c.a, i);
      std::vector<std::vector<c2d::P2>> islands;
      while (i < c.a.size()) islands.push_back(TakePoints(c.a, i));
      s19::AreaFigure f;
      const bool ok = s19::RegionMeasure(outer, islands, f);
      CheckFigure(row, c, ok, f);
    }
  }
  return Count(row, group, n);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// RegionMassProperties. a = [loops, then per loop: vertices, (x, y, bulge)...]; want = [ok, area, perimeter, cx, cy, Ix, Iy, Ixy, rx, ry, Ixc, Iyc, Ixyc, rxc, ryc, polar, i1, i2].
// The columns [lo, hi) of want are compared.
inline int CheckMass(const char* row, const std::vector<NumCase>& cases, const char* group, int lo, int hi) {
  namespace s23 = dino8::kernel::cad2d::sq23;
  int n = 0;
  for (const NumCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    size_t i = 0;
    const size_t loops = static_cast<size_t>(c.a[i++]);
    std::vector<s23::MassLoop> all;
    for (size_t l = 0; l < loops; ++l) {
      const size_t vc = static_cast<size_t>(c.a[i++]);
      s23::MassLoop loop;
      for (size_t k = 0; k < vc; ++k, i += 3) loop.push_back({{c.a[i], c.a[i + 1]}, c.a[i + 2]});
      all.push_back(loop);
    }
    const std::vector<s23::MassLoop> islands(all.begin() + 1, all.end());
    const s23::MassProps m = s23::RegionMassProperties(all[0], islands);
    Ck(m.ok == (c.want[0] != 0.0), row, c.label, std::string("acceptance: got ") + (m.ok ? "ok" : "refused"));
    if (!m.ok || c.want[0] == 0.0) continue;
    const double got[18] = {1, m.area, m.perimeter, m.centroid.x, m.centroid.y, m.ix, m.iy, m.ixy, m.rx, m.ry, m.ixc, m.iyc, m.ixyc, m.rxc, m.ryc, m.polar, m.i1, m.i2};
    static const char* names[18] = {"ok", "area", "perimeter", "centroid x", "centroid y", "Ix", "Iy", "Ixy", "rx", "ry", "Ixc", "Iyc", "Ixyc", "rxc", "ryc", "polar", "principal 1", "principal 2"};
    for (int k = std::max(lo, 1); k < hi; ++k) CkNum(row, c.label, names[k], got[k], c.want[static_cast<size_t>(k)], c.tol);
  }
  return Count(row, group, n);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// The Gauss rule on [0,1] behind the arc sides. a = [k]: want = [integral of t^k] for k >= 0; a = [-1]: want = [node count]; a = [-2]: want = [1] when all nodes lie in (0,1) and all weights are positive.
inline int CheckGauss(const char* row, const std::vector<NumCase>& cases, const char* group) {
  const auto& rule = dino8::kernel::cad2d::sq23::mass_detail::GaussLegendre24();
  int n = 0;
  for (const NumCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    Ck(rule.t.size() == rule.w.size(), row, c.label, "as many weights as nodes");
    if (c.a[0] >= 0) {
      double sum = 0;
      for (size_t i = 0; i < rule.t.size(); ++i) sum += rule.w[i] * std::pow(rule.t[i], c.a[0]);
      CkNum(row, c.label, "integral", sum, c.want[0], c.tol);
    } else if (c.a[0] == -1) {
      CkNum(row, c.label, "node count", static_cast<double>(rule.t.size()), c.want[0], c.tol);
    } else {
      bool ok = true;
      for (size_t i = 0; i < rule.t.size(); ++i) ok = ok && rule.t[i] > 0 && rule.t[i] < 1 && rule.w[i] > 0;
      Ck(ok == (c.want[0] != 0.0), row, c.label, "nodes inside (0,1) and positive weights");
    }
  }
  return Count(row, group, n);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// AlignObjects. a = [source count, destination count, scale, src (3 each), dst (3 each), probes, probe points...]; want = [ok, mapped probe points...].
inline int CheckAlign(const char* row, const std::vector<NumCase>& cases, const char* group) {
  namespace s19 = dino8::kernel::cad2d::sq19;
  using dino8::kernel::cad2d::V3;
  int n = 0;
  for (const NumCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    size_t i = 0;
    const size_t nsrc = static_cast<size_t>(c.a[i++]);
    const size_t ndst = static_cast<size_t>(c.a[i++]);
    const bool scale = c.a[i++] != 0.0;
    std::vector<V3> src, dst;
    for (size_t k = 0; k < nsrc; ++k, i += 3) src.push_back({c.a[i], c.a[i + 1], c.a[i + 2]});
    for (size_t k = 0; k < ndst; ++k, i += 3) dst.push_back({c.a[i], c.a[i + 1], c.a[i + 2]});
    const size_t probes = static_cast<size_t>(c.a[i++]);
    s19::Xform3 x;
    std::string why;
    const bool ok = s19::AlignObjects(src, dst, scale, x, &why);
    Ck(ok == (c.want[0] != 0.0), row, c.label, std::string("acceptance: got ") + (ok ? "ok" : "refused: " + why));
    if (!ok || c.want[0] == 0.0) {
      Ck(!ok ? !why.empty() : true, row, c.label, "a refusal gives a reason");
      continue;
    }
    for (size_t k = 0; k < probes; ++k, i += 3) {
      const V3 m = x.Apply({c.a[i], c.a[i + 1], c.a[i + 2]});
      const std::string tag = "probe " + std::to_string(k) + " ";
      CkNum(row, c.label, (tag + "x").c_str(), m.x, c.want[1 + 3 * k], c.tol);
      CkNum(row, c.label, (tag + "y").c_str(), m.y, c.want[2 + 3 * k], c.tol);
      CkNum(row, c.label, (tag + "z").c_str(), m.z, c.want[3 + 3 * k], c.tol);
    }
  }
  return Count(row, group, n);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// BulgeArc. a = [px, py, qx, qy, bulge]; want = [radius, cx, cy, start deg, end deg, included sweep deg].
inline int CheckBulge(const char* row, const std::vector<NumCase>& cases, const char* group) {
  int n = 0;
  for (const NumCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    const c2d::Ent e = c2d::BulgeArc({c.a[0], c.a[1]}, {c.a[2], c.a[3]}, c.a[4]);
    Ck(e.kind == c2d::EntKind::Arc, row, c.label, "the result is an arc");
    CkNum(row, c.label, "radius", e.r, c.want[0], c.tol);
    CkNum(row, c.label, "centre x", e.c.x, c.want[1], c.tol);
    CkNum(row, c.label, "centre y", e.c.y, c.want[2], c.tol);
    CkNum(row, c.label, "start angle", e.a0, c.want[3], c.tol);
    CkNum(row, c.label, "end angle", e.a1, c.want[4], c.tol);
    CkNum(row, c.label, "sweep", std::fmod(e.a1 - e.a0 + 720.0, 360.0), c.want[5], c.tol);
  }
  return Count(row, group, n);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// FormatLength and FormatAngle.
inline int CheckUnits(const char* row, const std::vector<UnitCase>& cases, const char* group) {
  const double pi = 3.14159265358979323846;
  int n = 0;
  for (const UnitCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    c2d::DrawingUnits u;
    Ck(c2d::SetLunits(u, c.lunits) && c2d::SetLuprec(u, c.luprec) && c2d::SetAunits(u, c.aunits) && c2d::SetAuprec(u, c.auprec) && c2d::SetAngdir(u, c.angdir) &&
           c2d::SetUnitmode(u, c.unitmode) && c2d::SetAngbase(u, c.angbase_deg * pi / 180.0),
       row, c.label, "the settings are accepted");
    const std::string got = c.is_angle ? c2d::FormatAngle(c.value * pi / 180.0, u) : c2d::FormatLength(c.value, u);
    Ck(got == c.text, row, c.label, "displayed text: got '" + got + "', want '" + c.text + "'");
  }
  return Count(row, group, n);
}

// The unit setters. a = [which, value]; want = [accepted]. A refused value leaves the setting as it was, an accepted one is stored.
inline int CheckUnitSetters(const char* row, const std::vector<NumCase>& cases, const char* group) {
  int n = 0;
  for (const NumCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    c2d::DrawingUnits u;
    const c2d::DrawingUnits before = u;
    const int which = static_cast<int>(c.a[0]);
    const int v = static_cast<int>(c.a[1]);
    bool ok = false;
    double stored = 0, kept = 0;
    switch (which) {
      case 0: ok = c2d::SetLunits(u, v); stored = u.lunits; kept = before.lunits; break;
      case 1: ok = c2d::SetLuprec(u, v); stored = u.luprec; kept = before.luprec; break;
      case 2: ok = c2d::SetAunits(u, v); stored = u.aunits; kept = before.aunits; break;
      case 3: ok = c2d::SetAuprec(u, v); stored = u.auprec; kept = before.auprec; break;
      case 4: ok = c2d::SetAngdir(u, v); stored = u.angdir; kept = before.angdir; break;
      case 5: ok = c2d::SetUnitmode(u, v); stored = u.unitmode; kept = before.unitmode; break;
      default: ok = c2d::SetAngbase(u, c.a[1]); stored = u.angbase; kept = before.angbase; break;
    }
    Ck(ok == (c.want[0] != 0.0), row, c.label, std::string("acceptance: got ") + (ok ? "accepted" : "refused"));
    const double given = which == 6 ? c.a[1] : static_cast<double>(v);
    Ck(ok ? stored == given : stored == kept, row, c.label, ok ? "an accepted value is stored" : "a refused value leaves the setting unchanged");
  }
  return Count(row, group, n);
}

}  // namespace fam_census28
