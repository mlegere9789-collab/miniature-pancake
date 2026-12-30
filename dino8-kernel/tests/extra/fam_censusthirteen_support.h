// Shared checks of the census13 family: one function per implementation, each looping over the cases of one clause group of one Register row.
// Expected values are in data/fam_censusthirteen_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <limits>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/bim10_slab.h"
#include "dino8/kernel/bim8_misc.h"
#include "dino8/kernel/outscape_sunpath.h"
#include "dino8/kernel/outscape_view.h"
#include "dino8/kernel/sq30_bimarch2_calc.h"
#include "fam_censusthirteen_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusthirteen {

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

inline int Count(const char* row, const char* group, int n) {
  Ck(n > 0, row, group, "the clause group has cases");
  return n;
}

inline std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}

inline bool Close(double got, double want, double tol) { return std::fabs(got - want) <= tol; }

inline void CkNum(const char* row, const char* label, const char* name, double got, double want, double tol) {
  Ck(Close(got, want, tol), row, label, std::string(name) + ": got " + Num(got) + ", want " + Num(want) + ", tolerance " + Num(tol));
}

inline std::vector<dino8::kernel::bim10::SlabVertex> MakeOutline(int kind, const double* a) {
  namespace b10 = dino8::kernel::bim10;
  return kind == 0 ? b10::RectangleOutline(a[0], a[1], a[2], a[3]) : b10::RotatedRectangleOutline(a[0], a[1], a[2], a[3], a[4]);
}

inline int CheckOutline(const char* row, const std::vector<OutlineCase>& cases, const char* group) {
  int n = 0;
  for (const OutlineCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    const auto v = MakeOutline(c.kind, c.a);
    Ck(v.size() == 4, row, c.label, "the outline has four vertices");
    if (v.size() != 4) continue;
    for (int i = 0; i < 4; ++i) {
      const std::string w = std::string("vertex ") + std::to_string(i);
      CkNum(row, c.label, (w + " x").c_str(), v[static_cast<size_t>(i)].x, c.want[i].x, c.tol);
      CkNum(row, c.label, (w + " y").c_str(), v[static_cast<size_t>(i)].y, c.want[i].y, c.tol);
      Ck(v[static_cast<size_t>(i)].bulge == 0.0, row, c.label, w + " has no arc bulge");
    }
  }
  return Count(row, group, n);
}

inline int CheckSlabKind(const char* row, const std::vector<SlabCase>& cases, const char* group, int kind) {
  namespace b10 = dino8::kernel::bim10;
  int n = 0;
  for (const SlabCase& c : cases) {
    if (std::string(c.clause) != group || c.kind != kind) continue;
    ++n;
    const auto outline = MakeOutline(c.kind, c.a);
    const b10::SlabReference ref = c.ref == 0 ? b10::SlabReference::Top : c.ref == 1 ? b10::SlabReference::Bottom : b10::SlabReference::Middle;
    const b10::SlabQuantities q = b10::SlabFromOutline(outline, c.thickness, ref, c.ref_z);
    if (c.refuse) {
      Ck(!q.ok, row, c.label, "the slab is refused");
      continue;
    }
    Ck(q.ok, row, c.label, "the slab is accepted");
    CkNum(row, c.label, "area", q.area, c.area, c.tol);
    CkNum(row, c.label, "perimeter", q.perimeter, c.perimeter, c.tol);
    CkNum(row, c.label, "volume", q.volume, c.volume, c.tol);
    CkNum(row, c.label, "top elevation", q.topZ, c.top_z, c.tol);
    CkNum(row, c.label, "bottom elevation", q.bottomZ, c.bottom_z, c.tol);
  }
  return Count(row, group, n);
}

inline int CheckComposite(const char* row, const std::vector<CompositeCase>& cases, const char* group) {
  namespace b8 = dino8::kernel::bim8;
  int n = 0;
  for (const CompositeCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    b8::Composite comp;
    int step = 0;
    for (const SkinOp& op : c.ops) {
      ++step;
      const std::string at = "step " + std::to_string(step);
      bool got = false;
      if (op.kind == 4) {
        b8::Skin s;  // the thickness stays at its default
        s.material = op.material;
        got = comp.AddSkin(s);
      } else if (op.kind == 0) {
        b8::Skin s;
        s.material = op.material;
        s.thickness = op.thickness;
        if (op.type >= 0) s.type = static_cast<b8::SkinType>(op.type);
        got = op.index == -1 ? comp.AddSkin(s) : comp.AddSkin(s, op.index);  // no index given means append
      } else if (op.kind == 1) {
        got = comp.RemoveSkin(op.index);
      } else if (op.kind == 2) {
        got = comp.SetSkinType(op.index, static_cast<b8::SkinType>(op.type));
      } else {
        b8::SepLine l;
        l.line_type = op.line_type;
        l.pen = op.pen;
        got = comp.SetLine(op.index, l);
      }
      Ck(got == op.want, row, c.label, at + (op.want ? " is accepted" : " is refused"));
    }
    const auto& sk = comp.Skins();
    Ck(sk.size() == c.skins.size(), row, c.label, "skin count " + std::to_string(sk.size()) + ", want " + std::to_string(c.skins.size()));
    for (size_t i = 0; i < sk.size() && i < c.skins.size(); ++i) {
      const std::string w = "skin " + std::to_string(i);
      Ck(sk[i].material == c.skins[i].material, row, c.label, w + " material " + sk[i].material);
      CkNum(row, c.label, (w + " thickness").c_str(), sk[i].thickness, c.skins[i].thickness, 1e-12);
      Ck(static_cast<int>(sk[i].type) == c.skins[i].type, row, c.label, w + " type " + std::to_string(static_cast<int>(sk[i].type)));
      Ck(!sk[i].end_lines, row, c.label, w + " carries no skin-end lines");
    }
    const auto& ln = comp.Lines();
    Ck(ln.size() == c.lines.size(), row, c.label, "line count " + std::to_string(ln.size()) + ", want " + std::to_string(c.lines.size()));
    for (size_t i = 0; i < ln.size() && i < c.lines.size(); ++i) {
      const std::string w = "line " + std::to_string(i);
      Ck(ln[i].line_type == c.lines[i].line_type, row, c.label, w + " type " + ln[i].line_type);
      Ck(ln[i].pen == c.lines[i].pen, row, c.label, w + " pen " + std::to_string(ln[i].pen));
    }
    CkNum(row, c.label, "total thickness", comp.TotalThickness(), c.total, 1e-12);
  }
  return Count(row, group, n);
}

inline int CheckFov(const char* row, const std::vector<FovCase>& cases, const char* group) {
  namespace os = dino8::kernel::outscape;
  int n = 0;
  for (const FovCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    os::PinholeCamera cam;
    cam.focalMm = c.focal;
    cam.sensorWidthMm = c.sensor;
    cam.aspect = c.aspect;
    double got = 0;
    switch (c.kind) {
      case 0: got = os::HorizontalFov(cam); break;
      case 1: got = os::VerticalFov(cam); break;
      case 2: got = os::VerticalFovFromHorizontal(c.angle, c.aspect); break;
      default: got = os::HorizontalFovFromVertical(c.angle, c.aspect); break;
    }
    CkNum(row, c.label, "angle in radians", got, c.want, c.tol);
  }
  return Count(row, group, n);
}

inline dino8::kernel::outscape::SunSetting MakeSun(const SunCase& c) {
  dino8::kernel::outscape::SunSetting s;
  s.year = c.year;
  s.month = c.month;
  s.day = c.day;
  s.clockHours = c.clock;
  s.utcOffsetHours = c.utc_offset;
  s.daylightSaving = c.dst;
  s.latDeg = c.lat;
  s.lonDeg = c.lon;
  s.northAngleDeg = c.north;
  return s;
}

inline double CircularDiff(double a, double b, double period) {
  double d = std::fmod(a - b, period);
  if (d > period / 2) d -= period;
  if (d < -period / 2) d += period;
  return d;
}

inline int CheckSunPosition(const char* row, const std::vector<SunCase>& cases, const char* group) {
  namespace os = dino8::kernel::outscape;
  int n = 0;
  for (const SunCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    const os::SunPosition p = os::SunPositionOf(MakeSun(c));
    CkNum(row, c.label, "declination", p.declinationDeg, c.dec, c.tol_deg);
    CkNum(row, c.label, "equation of time", p.equationOfTimeMin, c.eot, c.tol_eot);
    CkNum(row, c.label, "hour angle", CircularDiff(p.hourAngleDeg, c.ha, 360.0), 0.0, c.tol_deg);
    CkNum(row, c.label, "elevation", p.elevationDeg, c.el, c.tol_deg);
    // the azimuth is compared as the angle it spans on the sky (difference x cos elevation): near the zenith a tiny position error swings the azimuth
    CkNum(row, c.label, "azimuth on the sky", CircularDiff(p.azimuthDeg, c.az, 360.0) * std::cos(c.el * 3.14159265358979323846 / 180.0), 0.0, c.tol_deg);
    if (c.tol_alm >= 0.0) {  // the almanac formulas are only valid near the year 2000
      CkNum(row, c.label, "elevation against the almanac model", p.elevationDeg, c.alm_el, c.tol_alm);
      CkNum(row, c.label, "azimuth on the sky against the almanac model", CircularDiff(p.azimuthDeg, c.alm_az, 360.0) * std::cos(c.el * 3.14159265358979323846 / 180.0), 0.0, c.tol_alm);
    }
    Ck(p.azimuthDeg >= 0.0 && p.azimuthDeg < 360.0, row, c.label, "the azimuth lies in 0 to under 360");
    Ck(p.hourAngleDeg > -180.0 - 1e-9 && p.hourAngleDeg <= 180.0 + 1e-9, row, c.label, "the hour angle lies in -180 to 180");
  }
  return Count(row, group, n);
}

// The sun exactly overhead or underfoot: the raw sine of the elevation lies an ulp outside -1..1 for these cases, so the elevation is a
// real number only if the sine is clamped before the arcsine. Plain comparisons (no tolerance of the oracle) so a NaN always fails.
inline int CheckSunPole(const char* row, const std::vector<SunCase>& cases, const char* group) {
  namespace os = dino8::kernel::outscape;
  int n = 0;
  for (const SunCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    const os::SunPosition p = os::SunPositionOf(MakeSun(c));
    Ck(!std::isnan(p.elevationDeg), row, c.label, "the elevation is not a number");
    if (c.el > 0.0) Ck(p.elevationDeg >= 89.99, row, c.label, "the elevation is at least 89.99 degrees (zenith)");
    else Ck(p.elevationDeg <= -89.99, row, c.label, "the elevation is at most -89.99 degrees (nadir)");
    Ck(p.elevationDeg >= -90.0 && p.elevationDeg <= 90.0, row, c.label, "the elevation lies in -90 to 90");
  }
  return Count(row, group, n);
}

inline int CheckSunDirection(const char* row, const std::vector<SunCase>& cases, const char* group) {
  namespace os = dino8::kernel::outscape;
  int n = 0;
  for (const SunCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    const os::Pt3 d = os::SunDirection(MakeSun(c));
    CkNum(row, c.label, "x", d.x, c.dir[0], c.tol_dir);
    CkNum(row, c.label, "y", d.y, c.dir[1], c.tol_dir);
    CkNum(row, c.label, "z", d.z, c.dir[2], c.tol_dir);
    Ck(!std::isnan(d.x) && !std::isnan(d.y) && !std::isnan(d.z), row, c.label, "no component is a number that is not a number");
    CkNum(row, c.label, "length", std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z), 1.0, 1e-12);
  }
  return Count(row, group, n);
}

inline int CheckSlant(const char* row, const std::vector<SlantCase>& cases, const char* group) {
  namespace b2 = dino8::kernel::bimarch2;
  int n = 0;
  for (const SlantCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    const b2::DoubleSlant r = b2::DoubleSlantedWall(c.length, c.height, c.bottom, c.outside, c.inside);
    if (c.refuse) {
      Ck(!r.ok, row, c.label, "the wall is refused");
      continue;
    }
    Ck(r.ok, row, c.label, "the wall is accepted");
    CkNum(row, c.label, "top thickness", r.top_thickness, c.top, c.tol);
    CkNum(row, c.label, "section area", r.section_area, c.area, c.tol);
    CkNum(row, c.label, "volume", r.volume, c.volume, c.tol);
    Ck(r.converges == c.converges, row, c.label, c.converges ? "the faces meet" : "the faces do not meet");
    if (c.converges) CkNum(row, c.label, "apex height", r.apex_height, c.apex, c.tol);
    CkNum(row, c.label, "perpendicular bottom thickness", r.perpendicular_bottom, c.perpendicular, c.tol);
  }
  return Count(row, group, n);
}

}  // namespace fam_censusthirteen
