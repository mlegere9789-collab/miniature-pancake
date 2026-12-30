// Matrix and transform node models (lane blenderflow): the data-only part of the matrix utility nodes of a node graph. A matrix is the
// geonodes::Mat4 of the geometry-node models: 16 numbers, row-major, column-vector convention (a point p maps to M * (p, 1), the
// translation sits in m[3], m[7], m[11]). Every function refuses a number that is not finite with std::invalid_argument.
#pragma once

#include <array>

#include "dino8/kernel/geonodes_sq29.h"

namespace dino8::kernel::matrixnodes {

using geonodes::Mat4;
using geonodes::V3;

struct Quat {
  double w = 1, x = 0, y = 0, z = 0;
};
struct Inverse {
  Mat4 m{};             // the inverse, or the identity when the matrix has no inverse
  bool invertible = false;
};

// Builds a matrix from 16 numbers listed column after column (the four numbers of column 0 first, then column 1 ...); the result is row-major.
Mat4 CombineMatrix(const Mat4& listed_by_column);
// The inverse operation: the 16 numbers of the matrix listed column after column.
Mat4 SeparateMatrix(const Mat4& m);
Mat4 TransposeMatrix(const Mat4& m);
// Determinant of the 4x4 matrix; a result that overflows is refused.
double MatrixDeterminant(const Mat4& m);
// Inverse by the adjugate; a matrix whose determinant is exactly 0 has no inverse (identity, invertible = false); an overflowing determinant is refused.
Inverse InvertMatrix(const Mat4& m);
// M * (p, 1) without any division: the last row of the matrix is ignored.
V3 TransformPoint(const Mat4& m, V3 p);
// The upper-left 3x3 block applied to a direction: translation and last row are ignored.
V3 TransformDirection(const Mat4& m, V3 d);
// M * (p, 1) = (x, y, z, w) followed by the division of x, y, z by w; w == 0 is refused.
V3 ProjectPoint(const Mat4& m, V3 p);
// Translation * Rotation * Scale (the scale acts first). The quaternion is normalised first; a quaternion of length 0 is refused.
Mat4 CombineTransform(V3 translation, Quat rotation, V3 scale);
// Quaternion (w, x, y, z) of a proper rotation matrix given row-major (9 numbers); w is never negative. A matrix that is not a rotation
// (rows not orthonormal within 1e-9, or determinant below 0) is refused.
Quat RotationToQuaternion(const std::array<double, 9>& r);

}  // namespace dino8::kernel::matrixnodes
