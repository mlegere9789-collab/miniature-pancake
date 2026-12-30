// Shared checks of the census12 family: one function per row, each looping over the cases of one clause group of the row.
// Expected values are in data/fam_censustwelve_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "dino8/kernel/nodemath_censustwelve.h"
#include "data/fam_censustwelve_data.h"
#include "fam_censustwelve_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censustwelve {

namespace nm = dino8::kernel::nodemath_censustwelve;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

inline void Num(const char* row, const Case& c, const std::string& what, double got, double want) { famh::CheckNumber(row, c.label, what, got, want, c.tol); }

// The cases of one clause group; the group must not be empty.
inline std::vector<const Case*> Group(const char* row, const std::vector<Case>& cases, const char* group) {
  std::vector<const Case*> g;
  for (const Case& c : cases)
    if (std::string(c.clause) == group) g.push_back(&c);
  Ck(!g.empty(), row, group, "the clause group has cases");
  return g;
}

inline void Refused(const char* row, const Case& c, bool ok) { Ck(!ok, row, c.label, "the input is refused"); }
inline void Accepted(const char* row, const Case& c, bool ok) { Ck(ok, row, c.label, "the input is accepted"); }

inline void Quat4(const char* row, const Case& c, const nm::Quat& q, size_t at) {
  Num(row, c, "w", q.w, c.want[at]);
  Num(row, c, "x", q.x, c.want[at + 1]);
  Num(row, c, "y", q.y, c.want[at + 2]);
  Num(row, c, "z", q.z, c.want[at + 3]);
}

inline nm::Quat Q(const std::vector<double>& v, size_t at) { return nm::Quat{v[at], v[at + 1], v[at + 2], v[at + 3]}; }
inline nm::V3 P(const std::vector<double>& v, size_t at) { return nm::V3{v[at], v[at + 1], v[at + 2]}; }

inline std::vector<nm::V3> Points(const std::vector<double>& v, size_t from) {
  std::vector<nm::V3> p;
  for (size_t i = from; i + 2 < v.size(); i += 3) p.push_back(P(v, i));
  return p;
}

inline void PointList(const char* row, const Case& c, const std::vector<nm::V3>& got) {
  Ck(static_cast<int>(got.size()) == c.count, row, c.label, "the number of points is " + std::to_string(got.size()) + ", expected " + std::to_string(c.count));
  Ck(got.size() * 3 == c.want.size(), row, c.label, "the number of numbers is " + std::to_string(got.size() * 3) + ", expected " + std::to_string(c.want.size()));
  for (size_t i = 0; i < got.size() && i * 3 + 2 < c.want.size(); ++i) {
    const std::string at = " of point " + std::to_string(i);
    Num(row, c, "x" + at, got[i].x, c.want[i * 3]);
    Num(row, c, "y" + at, got[i].y, c.want[i * 3 + 1]);
    Num(row, c, "z" + at, got[i].z, c.want[i * 3 + 2]);
  }
}

inline void Check_boolmath(const char* row, const std::vector<Case>& cases, const char* group) {
  for (const Case* c : Group(row, cases, group)) {
    bool out = false;
    const bool ok = nm::BooleanMath(static_cast<int>(c->in[0]), c->in[1] != 0, c->in[2] != 0, out);
    if (c->refuse) {
      Refused(row, *c, ok);
      continue;
    }
    Accepted(row, *c, ok);
    Ck(out == (c->want[0] != 0), row, c->label, std::string("the result is ") + (out ? "true" : "false"));
  }
}

inline void Check_compare(const char* row, const std::vector<Case>& cases, const char* group) {
  for (const Case* c : Group(row, cases, group)) {
    bool out = false;
    const bool ok = nm::CompareNumbers(static_cast<int>(c->in[0]), c->in[1], c->in[2], c->in[3], out);
    if (c->refuse) {
      Refused(row, *c, ok);
      continue;
    }
    Accepted(row, *c, ok);
    Ck(out == (c->want[0] != 0), row, c->label, std::string("the result is ") + (out ? "true" : "false"));
  }
}

inline void Check_bitmath(const char* row, const std::vector<Case>& cases, const char* group) {
  for (const Case* c : Group(row, cases, group)) {
    std::int32_t out = 0;
    const bool ok = nm::BitMath(static_cast<int>(c->in[0]), static_cast<std::int32_t>(c->in[1]), static_cast<std::int32_t>(c->in[2]), out);
    if (c->refuse) {
      Refused(row, *c, ok);
      continue;
    }
    Accepted(row, *c, ok);
    Ck(static_cast<double>(out) == c->want[0], row, c->label, "the result is " + std::to_string(out) + ", expected " + std::to_string(static_cast<long long>(c->want[0])));
  }
}

inline void Check_axisangle(const char* row, const std::vector<Case>& cases, const char* group) {
  for (const Case* c : Group(row, cases, group)) {
    nm::Quat q;
    const bool ok = nm::AxisAngleToRotation(P(c->in, 0), c->in[3], q);
    if (c->refuse) {
      Refused(row, *c, ok);
      continue;
    }
    Accepted(row, *c, ok);
    Quat4(row, *c, q, 0);
  }
}

inline void Check_euler(const char* row, const std::vector<Case>& cases, const char* group) {
  for (const Case* c : Group(row, cases, group)) {
    nm::Quat q;
    const bool ok = nm::EulerToRotation(P(c->in, 0), q);
    if (c->refuse) {
      Refused(row, *c, ok);
      continue;
    }
    Accepted(row, *c, ok);
    Quat4(row, *c, q, 0);
  }
}

inline void Check_invert(const char* row, const std::vector<Case>& cases, const char* group) {
  for (const Case* c : Group(row, cases, group)) {
    nm::Quat q;
    const bool ok = nm::InvertRotation(Q(c->in, 0), q);
    if (c->refuse) {
      Refused(row, *c, ok);
      continue;
    }
    Accepted(row, *c, ok);
    Quat4(row, *c, q, 0);
  }
}

inline void Check_rotrot(const char* row, const std::vector<Case>& cases, const char* group) {
  for (const Case* c : Group(row, cases, group)) {
    nm::Quat q;
    const bool ok = nm::RotateRotation(Q(c->in, 1), Q(c->in, 5), c->in[0] != 0, q);
    if (c->refuse) {
      Refused(row, *c, ok);
      continue;
    }
    Accepted(row, *c, ok);
    Quat4(row, *c, q, 0);
  }
}

inline void Check_rotvec(const char* row, const std::vector<Case>& cases, const char* group) {
  for (const Case* c : Group(row, cases, group)) {
    nm::V3 v;
    const bool ok = nm::RotateVector(Q(c->in, 0), P(c->in, 4), v);
    if (c->refuse) {
      Refused(row, *c, ok);
      continue;
    }
    Accepted(row, *c, ok);
    Num(row, *c, "x", v.x, c->want[0]);
    Num(row, *c, "y", v.y, c->want[1]);
    Num(row, *c, "z", v.z, c->want[2]);
  }
}

inline void Check_align(const char* row, const std::vector<Case>& cases, const char* group) {
  for (const Case* c : Group(row, cases, group)) {
    nm::Quat q;
    const bool ok = nm::AlignRotationToVector(static_cast<int>(c->in[0]), P(c->in, 1), q);
    if (c->refuse) {
      Refused(row, *c, ok);
      continue;
    }
    Accepted(row, *c, ok);
    Quat4(row, *c, q, 0);
  }
}

inline nm::M4 Mat(const std::vector<double>& v, size_t at) {
  nm::M4 m{};
  for (size_t i = 0; i < 16; ++i) m[i] = v[at + i];
  return m;
}

inline void Check_mul(const char* row, const std::vector<Case>& cases, const char* group) {
  for (const Case* c : Group(row, cases, group)) {
    nm::M4 out{};
    const bool ok = nm::MultiplyMatrices(Mat(c->in, 0), Mat(c->in, 16), out);
    if (c->refuse) {
      Refused(row, *c, ok);
      continue;
    }
    Accepted(row, *c, ok);
    for (size_t i = 0; i < 16; ++i) Num(row, *c, "entry " + std::to_string(i), out[i], c->want[i]);
  }
}

inline void Check_septransform(const char* row, const std::vector<Case>& cases, const char* group) {
  for (const Case* c : Group(row, cases, group)) {
    nm::Parts p;
    const bool ok = nm::SeparateTransform(Mat(c->in, 0), p);
    if (c->refuse) {
      Refused(row, *c, ok);
      continue;
    }
    Accepted(row, *c, ok);
    Num(row, *c, "translation x", p.translation.x, c->want[0]);
    Num(row, *c, "translation y", p.translation.y, c->want[1]);
    Num(row, *c, "translation z", p.translation.z, c->want[2]);
    Quat4(row, *c, p.rotation, 3);
    Num(row, *c, "scale x", p.scale.x, c->want[7]);
    Num(row, *c, "scale y", p.scale.y, c->want[8]);
    Num(row, *c, "scale z", p.scale.z, c->want[9]);
  }
}

inline void Check_sharpangle(const char* row, const std::vector<Case>& cases, const char* group) {
  for (const Case* c : Group(row, cases, group)) {
    size_t at = 0;
    const double angle = c->in[at++];
    const size_t nv = static_cast<size_t>(c->in[at++]);
    std::vector<nm::V3> verts;
    for (size_t i = 0; i < nv; ++i, at += 3) verts.push_back(P(c->in, at));
    const size_t nf = static_cast<size_t>(c->in[at++]);
    std::vector<std::vector<int>> faces;
    for (size_t f = 0; f < nf; ++f) {
      const size_t k = static_cast<size_t>(c->in[at++]);
      std::vector<int> face;
      for (size_t i = 0; i < k; ++i) face.push_back(static_cast<int>(c->in[at++]));
      faces.push_back(face);
    }
    std::vector<nm::Edge> out;
    const bool ok = nm::SharpEdgesByAngle(verts, faces, angle, out);
    if (c->refuse) {
      Refused(row, *c, ok);
      continue;
    }
    Accepted(row, *c, ok);
    Ck(static_cast<int>(out.size()) == c->count, row, c->label, "the number of sharp edges is " + std::to_string(out.size()) + ", expected " + std::to_string(c->count));
    for (size_t i = 0; i < out.size() && i * 2 + 1 < c->want.size(); ++i) {
      Ck(static_cast<double>(out[i].a) == c->want[i * 2] && static_cast<double>(out[i].b) == c->want[i * 2 + 1], row, c->label,
         "edge " + std::to_string(i) + " is " + std::to_string(out[i].a) + "-" + std::to_string(out[i].b));
    }
  }
}

inline void Check_subdivide(const char* row, const std::vector<Case>& cases, const char* group) {
  for (const Case* c : Group(row, cases, group)) {
    std::vector<nm::V3> out;
    const bool ok = nm::SubdivideStroke(Points(c->in, 2), static_cast<int>(c->in[0]), c->in[1] != 0, out);
    if (c->refuse) {
      Refused(row, *c, ok);
      continue;
    }
    Accepted(row, *c, ok);
    PointList(row, *c, out);
  }
}

inline void Check_array(const char* row, const std::vector<Case>& cases, const char* group) {
  for (const Case* c : Group(row, cases, group)) {
    std::vector<std::vector<nm::V3>> out;
    const bool ok = nm::ArrayStroke(Points(c->in, 5), static_cast<int>(c->in[0]), P(c->in, 2), c->in[1] != 0, out);
    if (c->refuse) {
      Refused(row, *c, ok);
      continue;
    }
    Accepted(row, *c, ok);
    Ck(static_cast<int>(out.size()) == c->count, row, c->label, "the number of copies is " + std::to_string(out.size()) + ", expected " + std::to_string(c->count));
    std::vector<nm::V3> all;
    for (const auto& copy : out) all.insert(all.end(), copy.begin(), copy.end());
    Case joined = *c;
    joined.count = static_cast<int>(c->want.size() / 3);
    PointList(row, joined, all);
  }
}

inline void Check_smooth(const char* row, const std::vector<Case>& cases, const char* group) {
  for (const Case* c : Group(row, cases, group)) {
    std::vector<nm::V3> out;
    const bool ok = nm::SmoothStroke(Points(c->in, 3), c->in[0], static_cast<int>(c->in[1]), c->in[2] != 0, out);
    if (c->refuse) {
      Refused(row, *c, ok);
      continue;
    }
    Accepted(row, *c, ok);
    PointList(row, *c, out);
  }
}

inline void Check_simplify(const char* row, const std::vector<Case>& cases, const char* group) {
  for (const Case* c : Group(row, cases, group)) {
    std::vector<nm::V3> out;
    const bool ok = nm::SimplifyStroke(Points(c->in, 1), c->in[0], out);
    if (c->refuse) {
      Refused(row, *c, ok);
      continue;
    }
    Accepted(row, *c, ok);
    PointList(row, *c, out);
  }
}

}  // namespace fam_censustwelve
