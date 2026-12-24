// Shared checks of the geonodes_more family: one runner per Register row (unpacking one table case into a call of the code under test and
// flattening the result into numbers). The comparison with the oracle's numbers is fam_geonodes::CheckGroup. Expected values are in
// data/fam_geonodes_more_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <array>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/geonodes_more_sq29.h"
#include "dino8/kernel/shadernodes_more_sq29.h"
#include "fam_geonodes_more_types.h"
#include "fam_geonodes_support.h"

namespace fam_geonodes_more {

namespace gm = dino8::kernel::geonodes_more;
namespace sm = dino8::kernel::shadernodes_more;
using fam_geonodes::CheckGroup;
using fam_geonodes::Flat;
using fam_geonodes::I;
using fam_geonodes::Ints;
using fam_geonodes::Mask;
using fam_geonodes::MeshList;
using fam_geonodes::MeshOf;
using fam_geonodes::P3;
using fam_geonodes::Pts;
using fam_geonodes::Put;
using fam_geonodes::ReadInst;
using fam_geonodes::ReadMat;
using Vec = std::vector<double>;

inline Vec DoublesOf(const std::vector<int>& v) { return Vec(v.begin(), v.end()); }

inline Vec RunG0052(const Case& c) { return DoublesOf(gm::FaceGroupsByEdges(MeshOf(c.a), Mask(c.b))); }
inline Vec RunG0169(const Case& c) {
  Vec out;
  for (char f : gm::FaceGroupBoundaries(MeshOf(c.a), Ints(c.b))) out.push_back(f);
  return out;
}
inline Vec RunG0123(const Case& c) {
  Vec out;
  for (const gm::Bounds& b : gm::InstanceBounds(ReadInst(c.c, c.d), MeshList(c.a), c.p.at(0) != 0)) {
    Put(&out, b.lo);
    Put(&out, b.hi);
  }
  return out;
}
inline gm::Instances MatricesOnly(const Vec& m) { return ReadInst(m, Vec(m.size() / 16, 0.0)); }
inline Vec RunG0125(const Case& c) { return Flat(gm::InstanceRotations(MatricesOnly(c.c))); }
inline Vec RunG0126(const Case& c) { return Flat(gm::InstanceScales(MatricesOnly(c.c))); }
inline Vec RunG0235(const Case& c) {
  std::vector<gm::Mat4> value;
  for (std::size_t i = 0; i + 15 < c.a.size(); i += 16) value.push_back(ReadMat(c.a, i));
  const gm::Instances r = gm::SetInstanceTransform(ReadInst(c.c, c.d), Mask(c.b), value, I(c.p.at(0)));
  Vec out;
  fam_geonodes::PutInst(&out, r, true);
  return out;
}
inline Vec RunG0253(const Case& c) {
  const gm::SplitGroups g = gm::SplitToGroups(Mask(c.b), Ints(c.a));
  Vec out;
  out.push_back(static_cast<double>(g.ids.size()));
  for (std::size_t i = 0; i < g.ids.size(); ++i) {
    out.push_back(g.ids[i]);
    out.push_back(static_cast<double>(g.members[i].size()));
    for (int m : g.members[i]) out.push_back(m);
  }
  return out;
}
inline Vec RunG0213(const Case& c) {
  std::vector<long long> idx;
  for (double x : c.b) idx.push_back(static_cast<long long>(x));
  Vec out;
  for (const gm::Sampled& s : gm::SampleIndex(c.a, idx, c.p.at(0) != 0)) {
    out.push_back(s.valid ? 1.0 : 0.0);
    out.push_back(s.value);
  }
  return out;
}
inline Vec RunG0122(const Case& c) { return DoublesOf(gm::IndexField(I(c.p.at(0)))); }
inline Vec RunG0223(const Case& c) { return Flat(gm::SetHandlePositions(Pts(c.a), Mask(c.b), Pts(c.c), Pts(c.d))); }
inline Vec RunG0116(const Case& c) { return Flat(gm::HandlePositions(Pts(c.a), Pts(c.b), c.p.at(0) != 0)); }
inline Vec RunG0241(const Case& c) { return gm::SetPointRadius(c.a, Mask(c.b), c.c); }
inline Vec RunG0245(const Case& c) { return DoublesOf(gm::SetSplineResolution(Ints(c.a), Mask(c.b), Ints(c.c))); }
inline Vec RunG0239(const Case& c) { return DoublesOf(gm::SetNurbsOrder(Ints(c.a), Mask(c.b), Ints(c.c))); }
inline Vec RunG0215(const Case& c) {
  Vec out;
  for (const gm::SurfaceHit& h : gm::SampleNearestSurface(MeshOf(c.a), Pts(c.b))) {
    out.push_back(h.face);
    Put(&out, h.point);
    out.push_back(h.distance_squared);
  }
  return out;
}
inline Vec RunG0217(const Case& c) {
  std::vector<std::array<double, 2>> q;
  for (std::size_t i = 0; i + 1 < c.c.size(); i += 2) q.push_back({c.c[i], c.c[i + 1]});
  Vec out;
  for (const gm::UvHit& h : gm::SampleUvSurface(MeshOf(c.a), c.b, q)) {
    out.push_back(h.valid ? 1.0 : 0.0);
    out.push_back(h.face);
    Put(&out, h.bary);
    Put(&out, h.point);
  }
  return out;
}
inline Vec RunG0162(const Case& c) {
  const gm::Merged m = gm::MergePoints(Pts(c.a), Mask(c.b), c.p.at(0));
  Vec out;
  out.push_back(static_cast<double>(m.points.size()));
  for (int k : m.map) out.push_back(k);
  for (const gm::V3& p : m.points) Put(&out, p);
  return out;
}

inline sm::CurveXY CurveOf(const Vec& d) {
  const std::size_t nx = static_cast<std::size_t>(I(d.at(0))), ny = static_cast<std::size_t>(I(d.at(1)));
  sm::CurveXY c;
  for (std::size_t i = 0; i < nx; ++i) c.x.push_back(d.at(2 + i));
  for (std::size_t i = 0; i < ny; ++i) c.y.push_back(d.at(2 + nx + i));
  return c;
}
inline Vec RunS0038(const Case& c) {
  const sm::LayerWeight w = sm::LayerWeightEval(c.p.at(0), P3(c.a, 0), P3(c.b, 0));
  return {w.fresnel, w.facing};
}
inline Vec RunS0041(const Case& c) { return {sm::LightFalloff(c.p.at(0), c.p.at(1), I(c.p.at(2)))}; }
inline Vec RunS0022(const Case& c) {
  const sm::CameraView v = sm::CameraData(ReadMat(c.a, 0), P3(c.b, 0));
  Vec out;
  Put(&out, v.view_vector);
  out.push_back(v.z_depth);
  out.push_back(v.distance);
  return out;
}
inline Vec RunS0078(const Case& c) {
  const sm::TexCoords t = sm::TextureCoordinates(ReadMat(c.a, 0), P3(c.b, 0), P3(c.c, 0), P3(c.d, 0));
  Vec out;
  Put(&out, t.generated);
  Put(&out, t.object);
  return out;
}
inline Vec RunS0094(const Case& c) {
  const gm::V3 v = sm::VectorCurves(CurveOf(c.a), CurveOf(c.b), CurveOf(c.c), P3(c.d, 0), c.p.at(0));
  Vec out;
  Put(&out, v);
  return out;
}

}  // namespace fam_geonodes_more
