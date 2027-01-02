// Shared checks of the census9 family: one function per row, each looping over the cases of one clause group of the row.
// Expected values are in data/fam_censusnine_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <string>
#include <vector>

#include "dino8/kernel/curve.h"
#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/rhino_construct9.h"
#include "dino8/kernel/sq28_bim_modify.h"
#include "data/fam_censusnine_data.h"
#include "fam_censusnine_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusnine {

namespace gk = dino8::kernel;
namespace rc = dino8::kernel::rhino_construct;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

inline void Num(const char* row, const Case& c, const char* what, double got, double want) { famh::CheckNumber(row, c.label, what, got, want, c.tol); }

inline void Count(const char* row, const char* group, int n) { Ck(n > 0, row, group, "the clause group has cases"); }

// Every wanted item (a run of `width` numbers starting at `from` in `want`) must match one distinct item of `got` within the case tolerance, and the counts must agree.
inline void MatchSets(const char* row, const Case& c, const std::vector<std::vector<double>>& got, size_t width, size_t from) {
  const size_t n = (c.want.size() - from) / width;
  Ck(got.size() == n, row, c.label, "the number of items is " + std::to_string(got.size()) + ", expected " + std::to_string(n));
  std::vector<bool> used(got.size(), false);
  for (size_t i = 0; i < n; ++i) {
    bool found = false;
    for (size_t j = 0; j < got.size() && !found; ++j) {
      if (used[j] || got[j].size() != width) continue;
      bool same = true;
      for (size_t k = 0; k < width; ++k) same = same && std::fabs(got[j][k] - c.want[from + i * width + k]) <= c.tol;
      if (same) {
        used[j] = true;
        found = true;
      }
    }
    Ck(found, row, c.label, "expected item " + std::to_string(i) + " is present");
  }
}

inline rc::Q2 Q(double x, double y) { return rc::Q2{x, y}; }
inline rc::Q3 Q3v(const std::vector<double>& v, size_t at) { return rc::Q3{v[at], v[at + 1], v[at + 2]}; }

// ---------------------------------------------------------------------------------------------------------------------------------
inline void Check_star(const char* row, const std::vector<Case>& cases, const char* group) {
  int n = 0;
  for (const Case& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    std::vector<rc::Q2> out = {Q(7, 7)};
    const bool ok = rc::StarCorners(Q(c.in[0], c.in[1]), c.in[2], c.in[3], static_cast<int>(c.in[4]), c.in[5], out);
    if (c.refuse) {
      Ck(!ok && out.empty(), row, c.label, "the request is refused and the list is empty");
      continue;
    }
    Ck(ok, row, c.label, "the request is accepted");
    if (c.count >= 0) Ck(static_cast<int>(out.size()) == c.count, row, c.label, "the number of corners is " + std::to_string(out.size()));
    if (c.want.empty()) continue;
    for (size_t i = 0; i < out.size() && 2 * i + 1 < c.want.size(); ++i) {
      Num(row, c, ("corner " + std::to_string(i) + " x").c_str(), out[i].x, c.want[2 * i]);
      Num(row, c, ("corner " + std::to_string(i) + " y").c_str(), out[i].y, c.want[2 * i + 1]);
    }
  }
  Count(row, group, n);
}

inline void Check_axis(const char* row, const std::vector<Case>& cases, const char* group) {
  int n = 0;
  for (const Case& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    rc::EllipseFrame f;
    f.semi_first = 9.0;
    const bool ok = rc::EllipseFromAxisAndSide(Q(c.in[0], c.in[1]), Q(c.in[2], c.in[3]), Q(c.in[4], c.in[5]), f);
    if (c.refuse) {
      Ck(!ok && f.semi_first == 0.0 && f.semi_second == 0.0, row, c.label, "the request is refused and the result is cleared");
      continue;
    }
    Ck(ok, row, c.label, "the request is accepted");
    Num(row, c, "centre x", f.centre.x, c.want[0]);
    Num(row, c, "centre y", f.centre.y, c.want[1]);
    Num(row, c, "first half axis", f.semi_first, c.want[2]);
    Num(row, c, "second half axis", f.semi_second, c.want[3]);
    Num(row, c, "first direction x", f.first_dir.x, c.want[4]);
    Num(row, c, "first direction y", f.first_dir.y, c.want[5]);
    Num(row, c, "second direction x", f.second_dir.x, c.want[6]);
    Num(row, c, "second direction y", f.second_dir.y, c.want[7]);
  }
  Count(row, group, n);
}

inline void Check_foci(const char* row, const std::vector<Case>& cases, const char* group) {
  int n = 0;
  for (const Case& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    rc::FociEllipse f;
    f.semi_major = 9.0;
    const bool ok = rc::EllipseFromFoci(Q(c.in[0], c.in[1]), Q(c.in[2], c.in[3]), Q(c.in[4], c.in[5]), f);
    if (c.refuse) {
      Ck(!ok && f.semi_major == 0.0 && f.semi_minor == 0.0, row, c.label, "the request is refused and the result is cleared");
      continue;
    }
    Ck(ok, row, c.label, "the request is accepted");
    Num(row, c, "centre x", f.centre.x, c.want[0]);
    Num(row, c, "centre y", f.centre.y, c.want[1]);
    Num(row, c, "major half axis", f.semi_major, c.want[2]);
    Num(row, c, "minor half axis", f.semi_minor, c.want[3]);
    Num(row, c, "direction x", f.major_dir.x, c.want[4]);
    Num(row, c, "direction y", f.major_dir.y, c.want[5]);
  }
  Count(row, group, n);
}

inline void Check_circle(const char* row, const std::vector<Case>& cases, const char* group) {
  int n = 0;
  for (const Case& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    rc::UprightFrame f;
    f.across = rc::Q3{9, 9, 9};
    f.up = rc::Q3{9, 9, 9};
    f.normal = rc::Q3{9, 9, 9};
    rc::Q3 high{9, 9, 9}, far_end{9, 9, 9};
    const bool ok = rc::UprightCircle(Q3v(c.in, 0), c.in[3], Q3v(c.in, 4), Q3v(c.in, 7), f, high, far_end);
    if (c.refuse) {
      Ck(!ok && high.x == 0.0 && high.y == 0.0 && high.z == 0.0 && far_end.x == 0.0 && far_end.y == 0.0 && far_end.z == 0.0 && f.across.x == 0.0 && f.up.x == 0.0 && f.normal.x == 0.0, row, c.label, "the request is refused and the points and the frame are cleared");
      continue;
    }
    Ck(ok, row, c.label, "the request is accepted");
    const double got[15] = {f.across.x, f.across.y, f.across.z, f.up.x, f.up.y, f.up.z, f.normal.x, f.normal.y, f.normal.z, high.x, high.y, high.z, far_end.x, far_end.y, far_end.z};
    static const char* const names[15] = {"across x", "across y", "across z", "up x", "up y", "up z", "normal x", "normal y", "normal z", "highest x", "highest y", "highest z", "far end x", "far end y", "far end z"};
    for (int i = 0; i < 15; ++i) Num(row, c, names[i], got[i], c.want[static_cast<size_t>(i)]);
  }
  Count(row, group, n);
}

inline void Check_rect(const char* row, const std::vector<Case>& cases, const char* group) {
  int n = 0;
  for (const Case& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    std::vector<rc::Q3> out = {rc::Q3{7, 7, 7}};
    const bool ok = rc::UprightRectangle(Q3v(c.in, 0), Q3v(c.in, 3), c.in[6], Q3v(c.in, 7), out);
    if (c.refuse) {
      Ck(!ok && out.empty(), row, c.label, "the request is refused and the list is empty");
      continue;
    }
    Ck(ok && out.size() == 4, row, c.label, "the request is accepted and gives four corners");
    for (size_t i = 0; i < out.size() && i < 4; ++i) {
      Num(row, c, ("corner " + std::to_string(i) + " x").c_str(), out[i].x, c.want[3 * i]);
      Num(row, c, ("corner " + std::to_string(i) + " y").c_str(), out[i].y, c.want[3 * i + 1]);
      Num(row, c, ("corner " + std::to_string(i) + " z").c_str(), out[i].z, c.want[3 * i + 2]);
    }
  }
  Count(row, group, n);
}

inline void Check_fit(const char* row, const std::vector<Case>& cases, const char* group) {
  int n = 0;
  for (const Case& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    std::vector<rc::Q2> pts;
    for (size_t i = 0; i + 1 < c.in.size(); i += 2) pts.push_back(Q(c.in[i], c.in[i + 1]));
    rc::Q2 centre{9, 9};
    double radius = 9.0;
    const bool ok = rc::FitCircle(pts, centre, radius);
    if (c.refuse) {
      Ck(!ok && centre.x == 0.0 && centre.y == 0.0 && radius == 0.0, row, c.label, "the request is refused and the result is cleared");
      continue;
    }
    Ck(ok, row, c.label, "the request is accepted");
    if (c.want.empty()) continue;
    Num(row, c, "centre x", centre.x, c.want[0]);
    Num(row, c, "centre y", centre.y, c.want[1]);
    Num(row, c, "radius", radius, c.want[2]);
  }
  Count(row, group, n);
}

inline void Check_arc(const char* row, const std::vector<Case>& cases, const char* group) {
  namespace bm = dino8::kernel::bim_modify2d;
  int n = 0;
  for (const Case& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    bm::ArcFromChord a;
    a.sweep_deg = 9.0;
    const bool ok = bm::ArcFromEndsAndRadius(bm::Pt{c.in[0], c.in[1]}, bm::Pt{c.in[2], c.in[3]}, c.in[4], static_cast<int>(c.in[5]), a);
    if (c.refuse) {
      Ck(!ok, row, c.label, "the request is refused");
      continue;
    }
    Ck(ok, row, c.label, "the request is accepted");
    Num(row, c, "centre x", a.centre.x, c.want[0]);
    Num(row, c, "centre y", a.centre.y, c.want[1]);
    Num(row, c, "middle x", a.middle.x, c.want[2]);
    Num(row, c, "middle y", a.middle.y, c.want[3]);
    Num(row, c, "sweep", a.sweep_deg, c.want[4]);
    Num(row, c, "length", a.length, c.want[5]);
  }
  Count(row, group, n);
}

// A curve of a case: kind 0 circle, 1 ellipse (centre, semi axes, turn in degrees about z), 2 straight segment (ends in place of centre and axes).
inline gk::NurbsCurve CurveOf(const Case& c) {
  const int kind = static_cast<int>(c.in[0]);
  if (kind == 2) return gk::NurbsCurve::FromControlPoints({gk::Point3d(c.in[1], c.in[2], 0), gk::Point3d(c.in[3], c.in[4], 0)}, 1);
  const double turn = c.in[5] * 3.14159265358979323846 / 180.0;
  const ON_Plane plane(ON_3dPoint(c.in[1], c.in[2], 0), ON_3dVector(std::cos(turn), std::sin(turn), 0), ON_3dVector(-std::sin(turn), std::cos(turn), 0));
  ON_NurbsCurve nurbs;
  if (kind == 0) {
    ON_ArcCurve(ON_Circle(plane, c.in[3])).GetNurbForm(nurbs);
  } else {
    ON_Ellipse(plane, c.in[3], c.in[4]).GetNurbForm(nurbs);
  }
  gk::NurbsCurve curve;
  curve.raw() = nurbs;
  return curve;
}

inline void Check_foot(const char* row, const std::vector<Case>& cases, const char* group) {
  int n = 0;
  for (const Case& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    const gk::NurbsCurve curve = CurveOf(c);
    const gk::Point3d from(c.in[6], c.in[7], 0.0);
    ON_Line line;
    const bool ok = gk::LinePerpendicularToCurve(from, curve, line);
    if (c.refuse) {
      Ck(!ok, row, c.label, "no line is given");
      continue;
    }
    Ck(ok, row, c.label, "a line is given");
    Ck(gk::Point3d(line.from).DistanceTo(from) == 0.0, row, c.label, "the line starts at the point");
    Num(row, c, "foot x", line.to.x, c.want[0]);
    Num(row, c, "foot y", line.to.y, c.want[1]);
  }
  Count(row, group, n);
}

inline void Check_chamfer(const char* row, const std::vector<Case>& cases, const char* group) {
  int n = 0;
  for (const Case& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    const gk::Point3d p0(c.in[0], c.in[1], c.in[2]), corner(c.in[3], c.in[4], c.in[5]), p1(c.in[6], c.in[7], c.in[8]);
    gk::NurbsCurve out = gk::NurbsCurve::FromControlPoints({gk::Point3d(100, 100, 100), gk::Point3d(101, 100, 100)}, 1);
    int outcome = 0;
    try {
      outcome = gk::NurbsCurve::ChamferCorner(p0, corner, p1, c.in[9], c.in[10], out) == gk::Result::Ok ? 0 : 2;
    } catch (const std::exception&) {
      outcome = 1;
    }
    Ck(outcome == c.count, row, c.label, "the outcome is " + std::to_string(outcome) + ", expected " + std::to_string(c.count));
    if (c.refuse) {
      Ck(out.ControlPointCount() == 2 && out.ControlPointAt(0).x == 100.0 && out.ControlPointAt(1).x == 101.0, row, c.label, "the result is left unchanged");
      continue;
    }
    Ck(out.Degree() == 1 && out.ControlPointCount() == 4, row, c.label, "the curve has degree 1 and four points");
    if (out.ControlPointCount() != 4) continue;
    const gk::Point3d want[4] = {p0, gk::Point3d(c.want[0], c.want[1], c.want[2]), gk::Point3d(c.want[3], c.want[4], c.want[5]), p1};
    for (int i = 0; i < 4; ++i) {
      Num(row, c, ("point " + std::to_string(i) + " x").c_str(), out.ControlPointAt(i).x, want[i].x);
      Num(row, c, ("point " + std::to_string(i) + " y").c_str(), out.ControlPointAt(i).y, want[i].y);
      Num(row, c, ("point " + std::to_string(i) + " z").c_str(), out.ControlPointAt(i).z, want[i].z);
    }
  }
  Count(row, group, n);
}

inline void Check_contour(const char* row, const std::vector<Case>& cases, const char* group) {
  int n = 0;
  for (const Case& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    gk::NurbsCurve curve;
    if (c.in[0] == 3.0) {
      // a curve with no control points
    } else if (c.in[0] == 0.0) {
      curve = gk::NurbsCurve::FromControlPoints({gk::Point3d(c.in[1], c.in[2], c.in[3]), gk::Point3d(c.in[4], c.in[5], c.in[6])}, 1);
    } else if (c.in[0] == 2.0) {
      // the same straight line split into two equal spans by a middle control point: a plane through the middle meets both spans at the same parameter
      curve = gk::NurbsCurve::FromControlPoints({gk::Point3d(c.in[1], c.in[2], c.in[3]), gk::Point3d(0.5 * (c.in[1] + c.in[4]), 0.5 * (c.in[2] + c.in[5]), 0.5 * (c.in[3] + c.in[6])),
                                                 gk::Point3d(c.in[4], c.in[5], c.in[6])}, 1);
    } else {
      const ON_Plane xz(ON_3dPoint(c.in[1], c.in[2], c.in[3]), ON_3dVector(1, 0, 0), ON_3dVector(0, 0, 1));
      ON_NurbsCurve nurbs;
      ON_ArcCurve(ON_Circle(xz, c.in[4])).GetNurbForm(nurbs);
      curve.raw() = nurbs;
    }
    ON_Plane base(ON_3dPoint(c.in[7], c.in[8], c.in[9]), ON_3dVector(1, 0, 0), ON_3dVector(0, 1, 0));
    base.zaxis = ON_3dVector(c.in[10], c.in[11], c.in[12]);
    std::vector<gk::ContourPoint> hits;
    bool threw = false;
    try {
      hits = gk::ContourCurvePoints(curve, base, c.in[13], c.in[14]);
    } catch (const std::exception&) {
      threw = true;
    }
    if (c.refuse) {
      Ck(threw, row, c.label, "the request is refused with an exception");
      continue;
    }
    Ck(!threw, row, c.label, "the request is accepted");
    Ck(static_cast<int>(hits.size()) == c.count, row, c.label, "the number of points is " + std::to_string(hits.size()) + ", expected " + std::to_string(c.count));
    if (c.want.empty()) continue;
    // in order: offset, then curve parameter (the order of the oracle); each point carries its offset and, for a straight line, its parameter
    const gk::Interval dom = curve.Domain();
    for (size_t i = 0; i < hits.size() && 5 * i + 4 < c.want.size(); ++i) {
      const std::string at = "point " + std::to_string(i) + " ";
      Num(row, c, (at + "offset").c_str(), hits[i].offset, c.want[5 * i]);
      Num(row, c, (at + "x").c_str(), hits[i].point.x, c.want[5 * i + 1]);
      Num(row, c, (at + "y").c_str(), hits[i].point.y, c.want[5 * i + 2]);
      Num(row, c, (at + "z").c_str(), hits[i].point.z, c.want[5 * i + 3]);
      if (c.want[5 * i + 4] >= 0.0) Num(row, c, (at + "parameter").c_str(), hits[i].t, dom.min + c.want[5 * i + 4] * (dom.max - dom.min));
    }
  }
  Count(row, group, n);
}

}  // namespace fam_censusnine
