// Shared checks of the matrixnodes family: one runner per Register row (unpacking one table case into a call of the code under test and flattening
// the result into numbers). The comparison with the oracle's numbers is fam_geonodes::CheckGroup. Expected values are in data/fam_matrixnodes_data.h
// (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <array>
#include <cstddef>
#include <vector>

#include "dino8/kernel/matrixnodes_sq30.h"
#include "fam_geonodes_support.h"
#include "fam_geonodes_types.h"

namespace fam_matrixnodes {

namespace mx = dino8::kernel::matrixnodes;
using fam_geonodes::Case;
using fam_geonodes::CheckGroup;
using fam_geonodes::kInf;
using fam_geonodes::kNaN;
using fam_geonodes::P3;
using fam_geonodes::Put;
using fam_geonodes::ReadMat;
using Vec = std::vector<double>;

inline Vec Out(const mx::Mat4& m) { return Vec(m.begin(), m.end()); }

inline Vec RunM0408(const Case& c) { return Out(mx::CombineMatrix(ReadMat(c.a, 0))); }
inline Vec RunM0413(const Case& c) { return Out(mx::SeparateMatrix(ReadMat(c.a, 0))); }
inline Vec RunM0417(const Case& c) { return Out(mx::TransposeMatrix(ReadMat(c.a, 0))); }
inline Vec RunM0410(const Case& c) { return {mx::MatrixDeterminant(ReadMat(c.a, 0))}; }
inline Vec RunM0411(const Case& c) {
  const mx::Inverse r = mx::InvertMatrix(ReadMat(c.a, 0));
  Vec out{r.invertible ? 1.0 : 0.0};
  out.insert(out.end(), r.m.begin(), r.m.end());
  return out;
}
inline Vec RunM0415(const Case& c) {
  Vec out;
  Put(&out, mx::TransformDirection(ReadMat(c.a, 0), P3(c.b, 0)));
  return out;
}
inline Vec RunM0416(const Case& c) {
  Vec out;
  Put(&out, mx::TransformPoint(ReadMat(c.a, 0), P3(c.b, 0)));
  return out;
}
inline Vec RunM0418(const Case& c) {
  Vec out;
  Put(&out, mx::ProjectPoint(ReadMat(c.a, 0), P3(c.b, 0)));
  return out;
}
inline Vec RunM0409(const Case& c) {
  const mx::Quat q{c.b.at(0), c.b.at(1), c.b.at(2), c.b.at(3)};
  return Out(mx::CombineTransform(P3(c.a, 0), q, P3(c.c, 0)));
}
inline Vec RunM0406(const Case& c) {
  std::array<double, 9> r{};
  for (std::size_t i = 0; i < 9; ++i) r[i] = c.a.at(i);
  const mx::Quat q = mx::RotationToQuaternion(r);
  return {q.w, q.x, q.y, q.z};
}

}  // namespace fam_matrixnodes
