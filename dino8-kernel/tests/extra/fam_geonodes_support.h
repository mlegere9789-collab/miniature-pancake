// Shared checks of the geonodes family: one runner per Register row (unpacking one table case into a call of the code under test and flattening
// the result into numbers) and one comparison of the result with the oracle's. Expected values are in data/fam_geonodes_data.h (Python oracle);
// nothing here computes an expectation from the code under test. The mesh measurements (counts, area, volume, box) are made here, in the test.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <exception>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/geonodes_sq29.h"
#include "fam_geonodes_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_geonodes {

namespace gn = dino8::kernel::geonodes;
using Runner = std::vector<double> (*)(const Case&);
using Vec = std::vector<double>;

inline int I(double x) { return static_cast<int>(x); }
inline std::vector<int> Ints(const Vec& v) {
  std::vector<int> r;
  for (double x : v) r.push_back(I(x));
  return r;
}
inline std::vector<char> Mask(const Vec& v) {
  std::vector<char> r;
  for (double x : v) r.push_back(x != 0 ? 1 : 0);
  return r;
}
inline std::vector<gn::V3> Pts(const Vec& v) {
  std::vector<gn::V3> r;
  for (std::size_t i = 0; i + 2 < v.size(); i += 3) r.push_back({v[i], v[i + 1], v[i + 2]});
  return r;
}
inline void Put(Vec* out, gn::V3 p) {
  out->push_back(p.x);
  out->push_back(p.y);
  out->push_back(p.z);
}
inline Vec Flat(const std::vector<gn::V3>& v) {
  Vec r;
  for (const gn::V3& p : v) Put(&r, p);
  return r;
}
inline gn::V3 P3(const Vec& v, std::size_t at) { return {v.at(at), v.at(at + 1), v.at(at + 2)}; }

// A mesh as [nv, x y z ..., nf, (n, corner ...) ...], read from `d` at `*at`.
inline gn::Mesh ReadMesh(const Vec& d, std::size_t* at) {
  gn::Mesh m;
  const int nv = I(d.at((*at)++));
  for (int i = 0; i < nv; ++i) {
    m.v.push_back(P3(d, *at));
    *at += 3;
  }
  const int nf = I(d.at((*at)++));
  for (int i = 0; i < nf; ++i) {
    const int n = I(d.at((*at)++));
    std::vector<int> f;
    for (int k = 0; k < n; ++k) f.push_back(I(d.at((*at)++)));
    m.f.push_back(f);
  }
  return m;
}
inline gn::Mesh MeshOf(const Vec& d) {
  std::size_t at = 0;
  return ReadMesh(d, &at);
}
inline std::vector<gn::Mesh> MeshList(const Vec& d) {
  std::size_t at = 0;
  std::vector<gn::Mesh> r;
  const int n = I(d.at(at++));
  for (int i = 0; i < n; ++i) r.push_back(ReadMesh(d, &at));
  return r;
}
inline void Dump(Vec* out, const gn::Mesh& m) {
  out->push_back(static_cast<double>(m.v.size()));
  for (const gn::V3& p : m.v) Put(out, p);
  out->push_back(static_cast<double>(m.f.size()));
  for (const auto& f : m.f) {
    out->push_back(static_cast<double>(f.size()));
    for (int c : f) out->push_back(c);
  }
}
// [vertices, distinct edges, faces, corners, area, signed volume, box min xyz, box max xyz] (box of the vertices the faces use; zeros without faces).
inline void Summary(Vec* out, const gn::Mesh& m) {
  std::set<std::pair<int, int>> edges;
  double area = 0, vol = 0, corners = 0;
  double lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
  bool first = true;
  for (const auto& f : m.f) {
    corners += static_cast<double>(f.size());
    double nx = 0, ny = 0, nz = 0;
    for (std::size_t k = 0; k < f.size(); ++k) {
      const int a = f[k], b = f[(k + 1) % f.size()];
      edges.insert({std::min(a, b), std::max(a, b)});
      const gn::V3 pa = m.v[static_cast<std::size_t>(a)], pb = m.v[static_cast<std::size_t>(b)];
      nx += (pa.y - pb.y) * (pa.z + pb.z);
      ny += (pa.z - pb.z) * (pa.x + pb.x);
      nz += (pa.x - pb.x) * (pa.y + pb.y);
      const double q[3] = {pa.x, pa.y, pa.z};
      for (int i = 0; i < 3; ++i) {
        if (first || q[i] < lo[i]) lo[i] = q[i];
        if (first || q[i] > hi[i]) hi[i] = q[i];
      }
      first = false;
    }
    area += 0.5 * std::sqrt(nx * nx + ny * ny + nz * nz);
    const gn::V3 p0 = m.v[static_cast<std::size_t>(f[0])];
    for (std::size_t i = 1; i + 1 < f.size(); ++i) {
      const gn::V3 p1 = m.v[static_cast<std::size_t>(f[i])], p2 = m.v[static_cast<std::size_t>(f[i + 1])];
      vol += (p0.x * (p1.y * p2.z - p1.z * p2.y) + p0.y * (p1.z * p2.x - p1.x * p2.z) + p0.z * (p1.x * p2.y - p1.y * p2.x)) / 6.0;
    }
  }
  for (double x : {static_cast<double>(m.v.size()), static_cast<double>(edges.size()), static_cast<double>(m.f.size()), corners, area, vol, lo[0], lo[1], lo[2], hi[0], hi[1], hi[2]})
    out->push_back(x);
}

inline gn::Mat4 ReadMat(const Vec& d, std::size_t at) {
  gn::Mat4 m;
  for (std::size_t i = 0; i < 16; ++i) m[i] = d.at(at + i);
  return m;
}
inline gn::Instances ReadInst(const Vec& matrices, const Vec& refs) {
  gn::Instances r;
  for (std::size_t i = 0; i + 15 < matrices.size(); i += 16) r.xf.push_back(ReadMat(matrices, i));
  for (double x : refs) r.ref.push_back(I(x));
  return r;
}
// References from `d` when the case gives some (to test a count that does not match the transforms), else one 0 per transform.
inline gn::Instances ReadInstZeroRefs(const Vec& matrices, const Vec& given = Vec()) {
  Vec refs(matrices.size() / 16, 0.0);
  return ReadInst(matrices, given.empty() ? refs : given);
}
inline void PutInst(Vec* out, const gn::Instances& inst, bool with_refs) {
  out->push_back(static_cast<double>(inst.xf.size()));
  if (with_refs)
    for (int r : inst.ref) out->push_back(r);
  for (const gn::Mat4& m : inst.xf) out->insert(out->end(), m.begin(), m.end());
}
inline Vec OnlyMatrices(const gn::Instances& inst) {
  Vec r;
  for (const gn::Mat4& m : inst.xf) r.insert(r.end(), m.begin(), m.end());
  return r;
}

inline Vec Run0027(const Case& c) {
  Vec out;
  const std::vector<int> sizes = Ints(c.a);
  for (double q : c.b) {
    const gn::CurvePos p = gn::CurveOfPoint(sizes, I(q));
    out.push_back(p.curve);
    out.push_back(p.index);
  }
  return out;
}
inline Vec Run0185(const Case& c) {
  Vec out;
  const std::vector<int> sizes = Ints(c.a);
  for (std::size_t i = 0; i + 1 < c.c.size(); i += 2) {
    const gn::PointPick p = gn::PointsOfCurve(sizes, c.b, I(c.c[i]), I(c.c[i + 1]));
    out.push_back(p.point);
    out.push_back(p.total);
  }
  return out;
}
inline Vec Run0183(const Case& c) {
  Vec out;
  const std::vector<int> sizes = Ints(c.a), cyc = Ints(c.b);
  for (std::size_t i = 0; i + 1 < c.c.size(); i += 2) {
    const gn::OffsetPick p = gn::OffsetPointInCurve(sizes, cyc, I(c.c[i]), static_cast<long long>(c.c[i + 1]));
    out.push_back(p.valid ? 1.0 : 0.0);
    out.push_back(p.point);
  }
  return out;
}
inline Vec Run0182(const Case& c) {
  Vec out;
  const std::vector<int> sizes = Ints(c.a);
  for (std::size_t i = 0; i + 1 < c.c.size(); i += 2) out.push_back(gn::OffsetCornerInFace(sizes, I(c.c[i]), static_cast<long long>(c.c[i + 1])));
  return out;
}
inline Vec Run0019(const Case& c) {
  Vec out;
  const gn::Mesh m = MeshOf(c.a);
  for (std::size_t i = 0; i + 1 < c.c.size(); i += 2) {
    const gn::CornerPick p = gn::CornersOfEdge(m, I(c.c[i]), I(c.c[i + 1]));
    out.push_back(p.corner);
    out.push_back(p.total);
  }
  return out;
}
inline Vec Run0050(const Case& c) {
  Vec out;
  const gn::Mesh m = MeshOf(c.a);
  for (double q : c.c) {
    const gn::CornerEdges e = gn::EdgesOfCorner(m, I(q));
    out.push_back(e.next);
    out.push_back(e.prev);
  }
  return out;
}
inline Vec Run0130(const Case& c) {
  Vec out;
  for (int n : gn::EdgeNeighbors(MeshOf(c.a))) out.push_back(n);
  return out;
}
inline Vec Run0131(const Case& c) {
  Vec out;
  for (const gn::EdgeVerts& e : gn::EdgeVertices(MeshOf(c.a))) {
    out.push_back(e.a);
    out.push_back(e.b);
    Put(&out, e.pa);
    Put(&out, e.pb);
  }
  return out;
}
inline Vec Run0134(const Case& c) {
  Vec out;
  for (const gn::FaceNeighbor& f : gn::FaceNeighbors(MeshOf(c.a))) {
    out.push_back(f.vertex_count);
    out.push_back(f.face_count);
  }
  return out;
}
inline Vec Run0129(const Case& c) {
  Vec out;
  for (const gn::EdgeAngle& e : gn::EdgeAngles(MeshOf(c.a))) {
    out.push_back(e.angle);
    out.push_back(e.signed_angle);
  }
  return out;
}
inline Vec Run0133(const Case& c) {
  Vec out;
  for (char v : gn::FacePlanar(MeshOf(c.a), c.p.at(0))) out.push_back(static_cast<double>(v));
  return out;
}
inline Vec Run0042(const Case& c) {
  Vec out;
  const gn::Mesh m = gn::DeleteGeometry(MeshOf(c.a), I(c.p.at(0)), Mask(c.b));
  Dump(&out, m);
  Summary(&out, m);
  return out;
}
inline Vec Run0053(const Case& c) {
  Vec out;
  const gn::Mesh m = gn::ExtrudeFacesIndividual(MeshOf(c.a), Mask(c.b), c.p.at(0));
  Dump(&out, m);
  Summary(&out, m);
  return out;
}
inline Vec Run0222(const Case& c) {
  Vec out;
  const gn::MeshPair m = gn::SeparateFaces(MeshOf(c.a), Mask(c.b));
  Dump(&out, m.selected);
  Dump(&out, m.rest);
  Summary(&out, m.selected);
  Summary(&out, m.rest);
  return out;
}
inline Vec Run0218(const Case& c) {
  Vec out;
  const gn::Mesh m = gn::ScaleFaceIslands(MeshOf(c.a), Mask(c.b), c.p.at(0));
  Dump(&out, m);
  Summary(&out, m);
  return out;
}
inline Vec Run0063(const Case& c) {
  const bool closed = c.p.at(0) != 0;
  const std::vector<gn::V3> r = gn::FilletPolyline(Pts(c.a), closed, c.p.at(1), I(c.p.at(2)));
  Vec out{static_cast<double>(r.size())};
  for (const gn::V3& p : r) Put(&out, p);
  double len = 0;
  auto dist = [](gn::V3 a, gn::V3 b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); };
  for (std::size_t i = 0; i + 1 < r.size(); ++i) len += dist(r[i], r[i + 1]);
  if (closed && !r.empty()) len += dist(r.back(), r.front());
  out.push_back(len);
  return out;
}
inline Vec Run0148(const Case& c) { return Flat(gn::CurveTangents(Pts(c.a), c.p.at(0) != 0)); }
inline Vec Run0112(const Case& c) {
  Vec out;
  for (const gn::Nearest& n : gn::IndexOfNearest(Pts(c.a), Ints(c.b))) {
    out.push_back(n.index);
    out.push_back(n.has ? 1.0 : 0.0);
  }
  return out;
}
inline Vec Run0248(const Case& c) {
  Vec out;
  for (int i : gn::SortOrder(c.a, Ints(c.b))) out.push_back(i);
  return out;
}
inline Vec Run0150(const Case& c) {
  Vec out;
  PutInst(&out, gn::InstanceOnPoints(Pts(c.a), Mask(c.b), Pts(c.c), Pts(c.d), I(c.p.at(0)), c.p.at(1) != 0), true);
  return out;
}
inline Vec Run0194(const Case& c) {
  Vec out;
  const gn::Mesh m = gn::RealizeInstances(ReadInst(c.c, c.b), MeshList(c.a));
  Dump(&out, m);
  Summary(&out, m);
  return out;
}
inline Vec Run0152(const Case& c) { return Flat(gn::InstancesToPoints(ReadInstZeroRefs(c.c, c.d), Mask(c.b))); }
inline Vec Run0069(const Case& c) {
  Vec out;
  const gn::Instances inst = gn::GeometryToInstance(static_cast<std::size_t>(I(c.p.at(0))));
  PutInst(&out, inst, true);
  const gn::Mesh m = gn::RealizeInstances(inst, MeshList(c.a));
  Dump(&out, m);
  Summary(&out, m);
  return out;
}
inline Vec Run0272(const Case& c) {
  return OnlyMatrices(gn::TranslateInstances(ReadInstZeroRefs(c.c, c.d), Mask(c.b), P3(c.p, 0), c.p.at(3) != 0));
}
inline Vec Run0202(const Case& c) {
  return OnlyMatrices(gn::RotateInstances(ReadInstZeroRefs(c.c, c.d), Mask(c.b), P3(c.p, 0), c.p.at(3) != 0, P3(c.p, 4), c.p.at(7) != 0));
}
inline Vec Run0219(const Case& c) {
  return OnlyMatrices(gn::ScaleInstances(ReadInstZeroRefs(c.c, c.d), Mask(c.b), P3(c.p, 0), c.p.at(3) != 0, P3(c.p, 4), c.p.at(7) != 0));
}

// Runs every case of one group: a value case must reproduce the oracle's numbers within its tolerance (size and every number compared), a
// refusal case must throw std::invalid_argument and nothing else.
inline void CheckGroup(const char* row, const std::vector<Case>& cases, Runner run, int group) {
  int seen = 0;
  for (const Case& c : cases) {
    if (c.group != group) continue;
    ++seen;
    if (c.refuse) {
      bool refused = false, other = false;
      try {
        run(c);
      } catch (const std::invalid_argument&) {
        refused = true;
      } catch (...) {
        other = true;
      }
      const std::string name = famh::Where(row, c.label, other ? "refused with an exception of another kind" : "invalid input refused");
      d8test::Check(refused && !other, name.c_str());
      continue;
    }
    std::vector<double> got;
    std::string error;
    try {
      got = run(c);
    } catch (const std::exception& e) {
      error = std::string(": threw ") + e.what();
    }
    std::string bad = error;
    if (error.empty() && got.size() != c.want.size()) bad = ": result has " + std::to_string(got.size()) + " numbers, want " + std::to_string(c.want.size());
    for (std::size_t i = 0; error.empty() && bad.empty() && i < got.size(); ++i) {
      const bool same = (std::isnan(got[i]) && std::isnan(c.want[i])) || got[i] == c.want[i] || std::fabs(got[i] - c.want[i]) <= c.tol;
      if (!same) {
        char buf[200];
        std::snprintf(buf, sizeof buf, ": number %zu is %.17g, want %.17g, tolerance %g", i, got[i], c.want[i], c.tol);
        bad = buf;
      }
    }
    const std::string name = famh::Where(row, c.label, "matches the oracle") + bad;
    d8test::Check(bad.empty(), name.c_str());
  }
  const std::string name = std::string(row) + " group " + std::to_string(group) + " has cases";
  d8test::Check(seen > 0, name.c_str());
}

}  // namespace fam_geonodes
