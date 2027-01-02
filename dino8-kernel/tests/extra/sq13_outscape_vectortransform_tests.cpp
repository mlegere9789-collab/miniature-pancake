// SQ13 outscape: the Vector Transform node (dino8/kernel/render_vector_transform.h).
//
// Row D8-BLENDER-SHDNODE-0098 (narrowed statement): a point, direction or normal given in world, object or camera space is
// re-expressed in another of them: a point uses the whole matrix (translation included), a direction only the 3 x 3 block,
// a normal the inverse transpose of that block and is renormalised; the same space returns the input (a normal is still
// normalised); the transform is exactly undone by the opposite transform; a normal stays perpendicular to a transformed
// tangent under a non-uniform scale; a singular matrix gives the zero vector where its inverse is needed.
//
// Matrices (row-major, column vectors, object / camera to world), written out by hand:
//   object = translation (1,2,3) . Rz(90 degrees) . scale (2,1,0.5): rows [0 -1 0 1] [2 0 0 2] [0 0 0.5 3];
//   camera = translation (5,0,0) . Rx(90 degrees): rows [1 0 0 5] [0 0 -1 0] [0 1 0 0].
// The block inverse of the object matrix is [[0 .5 0] [-1 0 0] [0 0 2]], the camera block inverse is its transpose
// [[1 0 0] [0 0 1] [0 -1 0]]. Every expected number below follows from these by hand.
#include <cmath>

#include "dino8/kernel/render_vector_transform.h"
#include "test_registry.h"

namespace {

namespace rm = dino8::kernel::rendermath;
using T = rm::TransformType;
using S = rm::TransformSpace;
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool NearVec(const rm::Vec3& v, double x, double y, double z, double tol = 1e-12) { return Near(v.x, x, tol) && Near(v.y, y, tol) && Near(v.z, z, tol); }
void Chk(bool ok, const char* what) { d8test::Check(ok, what); }

rm::Mat4 ObjectMatrix() {
  rm::Mat4 m;
  const double v[3][4] = {{0, -1, 0, 1}, {2, 0, 0, 2}, {0, 0, 0.5, 3}};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 4; ++j) m.m[i][j] = v[i][j];
  return m;
}
rm::Mat4 CameraMatrix() {
  rm::Mat4 m;
  const double v[3][4] = {{1, 0, 0, 5}, {0, 0, -1, 0}, {0, 1, 0, 0}};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 4; ++j) m.m[i][j] = v[i][j];
  return m;
}

}  // namespace

D8_EXTRA_TEST(Sq13OutscapeVectorTransformPointsAndDirectionsBetweenSpaces) {
  const rm::Mat4 o = ObjectMatrix(), c = CameraMatrix();
  auto tr = [&](T t, S a, S b, rm::Vec3 v) { return rm::VectorTransform(t, a, b, v, o, c); };
  Chk(NearVec(tr(T::Point, S::Object, S::World, {1, 0, 0}), 1, 4, 3), "point (1,0,0): scale 2, turn 90 about z, translate (1,2,3) -> (1,4,3)");
  Chk(NearVec(tr(T::Point, S::Object, S::World, {1, 2, 3}), -1, 4, 4.5), "point (1,2,3) -> (-1,4,4.5)");
  Chk(NearVec(tr(T::Point, S::World, S::Object, {1, 4, 3}), 1, 0, 0), "world point (1,4,3) is the object point (1,0,0)");
  Chk(NearVec(tr(T::Vector, S::Object, S::World, {1, 0, 0}), 0, 2, 0) && NearVec(tr(T::Vector, S::Object, S::World, {0, 1, 0}), -1, 0, 0) && NearVec(tr(T::Vector, S::Object, S::World, {0, 0, 1}), 0, 0, 0.5),
      "directions ignore the translation: the object axes become (0,2,0), (-1,0,0), (0,0,0.5)");
  Chk(NearVec(tr(T::Vector, S::World, S::Object, {0, 2, 0}), 1, 0, 0), "world direction (0,2,0) is the object direction (1,0,0)");
  Chk(NearVec(tr(T::Point, S::World, S::Camera, {5, 0, 0}), 0, 0, 0), "the camera origin is world (5,0,0)");
  Chk(NearVec(tr(T::Point, S::World, S::Camera, {5, 1, 2}), 0, 2, -1), "world point (5,1,2) is the camera point (0,2,-1)");
  Chk(NearVec(tr(T::Point, S::Camera, S::World, {0, 2, -1}), 5, 1, 2), "and back to the world");
  Chk(NearVec(tr(T::Vector, S::World, S::Camera, {0, 1, 0}), 0, 0, -1), "world +y is camera -z");
  Chk(NearVec(tr(T::Point, S::Object, S::Camera, {1, 0, 0}), -4, 3, -4), "object point (1,0,0) is the camera point (-4,3,-4)");
  Chk(NearVec(tr(T::Point, S::Camera, S::Object, {-4, 3, -4}), 1, 0, 0), "and the camera point (-4,3,-4) is object (1,0,0)");
  Chk(NearVec(tr(T::Point, S::World, S::World, {7, -8, 9}), 7, -8, 9) && NearVec(tr(T::Vector, S::Object, S::Object, {1, 2, 3}), 1, 2, 3), "the same space returns the input");
  Chk(!NearVec(tr(T::Point, S::Object, S::World, {0, 0, 0}), 0, 0, 0), "a point at the object origin lands on the translation, not the origin (negative control)");
  Chk(NearVec(tr(T::Vector, S::Object, S::World, {0, 0, 0}), 0, 0, 0), "a zero direction stays zero");
  // round trips with arbitrary vectors
  const rm::Vec3 p{0.7, -1.3, 2.9};
  for (T t : {T::Point, T::Vector}) {
    const rm::Vec3 a = tr(t, S::Object, S::Camera, p), b = tr(t, S::Camera, S::Object, a);
    Chk(NearVec(b, p.x, p.y, p.z, 1e-12), "object -> camera -> object returns the input for points and directions");
    const rm::Vec3 w = tr(t, S::Camera, S::World, p), b2 = tr(t, S::World, S::Camera, w);
    Chk(NearVec(b2, p.x, p.y, p.z, 1e-12), "camera -> world -> camera returns the input");
  }
  // a singular object matrix: forward works, the inverse does not
  rm::Mat4 flat = o;
  flat.m[2][2] = 0.0;
  Chk(NearVec(rm::VectorTransform(T::Point, S::Object, S::World, {1, 0, 0}, flat, c), 1, 4, 3) && NearVec(rm::VectorTransform(T::Point, S::World, S::Object, {1, 4, 3}, flat, c), 0, 0, 0),
      "a flattened object matrix still maps points forward and has no inverse (zero vector)");
}

D8_EXTRA_TEST(Sq13OutscapeVectorTransformNormalsUseTheInverseTranspose) {
  const rm::Mat4 o = ObjectMatrix(), c = CameraMatrix();
  auto tr = [&](S a, S b, rm::Vec3 v) { return rm::VectorTransform(T::Normal, a, b, v, o, c); };
  Chk(NearVec(tr(S::Object, S::World, {1, 0, 0}), 0, 1, 0), "object normal (1,0,0) -> world (0,0.5,0) normalised = (0,1,0)");
  const double k = 1.0 / std::sqrt(1.25);
  Chk(NearVec(tr(S::Object, S::World, {1, 1, 0}), -1.0 * k, 0.5 * k, 0, 1e-12), "object normal (1,1,0) -> (-1,0.5,0) normalised = (-0.894427, 0.447214, 0)");
  Chk(NearVec(tr(S::Object, S::World, {0, 0, 1}), 0, 0, 1), "object normal (0,0,1) -> (0,0,2) normalised = (0,0,1)");
  Chk(NearVec(tr(S::World, S::Camera, {0, 1, 0}), 0, 0, -1), "world normal (0,1,0) -> camera (0,0,-1)");
  Chk(NearVec(tr(S::World, S::World, {0, 3, 4}), 0, 0.6, 0.8) && NearVec(tr(S::Object, S::Object, {0, 3, 4}), 0, 0.6, 0.8), "the same space only normalises");
  // A normal stays perpendicular to a surface tangent that is transformed like a direction (object normal (1,1,0), tangent (1,-1,0)).
  const rm::Vec3 nw = tr(S::Object, S::World, {1, 1, 0});
  const rm::Vec3 tw = rm::VectorTransform(T::Vector, S::Object, S::World, {1, -1, 0}, o, c);
  Chk(NearVec(tw, 1, 2, 0) && Near(rm::Dot(nw, tw), 0.0, 1e-12), "the world normal is perpendicular to the world tangent (1,2,0) although the scale is not uniform");
  const rm::Vec3 wrong = rm::VectorTransform(T::Vector, S::Object, S::World, {1, 1, 0}, o, c);
  Chk(!Near(rm::Dot(rm::Normalize(wrong), tw), 0.0, 1e-3), "transforming the normal like a direction would not stay perpendicular (negative control)");
  // Result is always a unit vector, and the opposite transform restores the input.
  const rm::Vec3 n{0.3, -0.5, 0.8}, nn = rm::Normalize(n);
  const rm::Vec3 a = tr(S::Object, S::Camera, n), back = tr(S::Camera, S::Object, a);
  Chk(Near(rm::Length(a), 1.0, 1e-12) && NearVec(back, nn.x, nn.y, nn.z, 1e-12), "object -> camera is a unit normal and camera -> object restores the normalised input");
  // a singular matrix has no inverse transpose
  rm::Mat4 flat = o;
  flat.m[2][2] = 0.0;
  Chk(NearVec(rm::VectorTransform(T::Normal, S::Object, S::World, {1, 0, 0}, flat, c), 0, 0, 0), "a singular object matrix gives the zero normal");
  Chk(NearVec(rm::VectorTransform(T::Normal, S::World, S::Object, {1, 0, 0}, flat, c), 0, 0, 0) && NearVec(rm::VectorTransform(T::Normal, S::World, S::Camera, {0, 1, 0}, flat, c), 0, 0, -1),
      "a singular target matrix also gives the zero normal, while the camera matrix still works");
}

// A dense object matrix with no zero and no symmetry in its block, rows [2 1 3 | 0.5] [4 1 2 | -1] [3 5 1 | 2], block determinant 35. Exact
// inverse of the block by fractions (python): [[-9 14 -1] [2 -7 8] [17 -7 -2]] / 35, so the world axes are, in object space, the columns
// (-9, 2, 17)/35, (14, -7, -7)/35, (-1, 8, -2)/35. Point (1,1,1) -> (6.5, 6, 11); direction (1,-2,3) -> (9, 8, -4); object normal
// (1,2,-1) -> inverse transpose gives (-22, 7, 17)/35, normalised (-0.76733812, 0.24415304, 0.59294309); the tangent (2,-1,0)
// (perpendicular to that normal) goes to (3,7,1) and stays perpendicular.
D8_EXTRA_TEST(Sq13OutscapeVectorTransformDenseMatrixUsesEveryInverseEntry) {
  rm::Mat4 o;
  const double v[3][4] = {{2, 1, 3, 0.5}, {4, 1, 2, -1}, {3, 5, 1, 2}};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 4; ++j) o.m[i][j] = v[i][j];
  const rm::Mat4 c = CameraMatrix();
  auto tr = [&](T t, S a, S b, rm::Vec3 x) { return rm::VectorTransform(t, a, b, x, o, c); };
  Chk(NearVec(tr(T::Point, S::Object, S::World, {1, 1, 1}), 6.5, 6, 11) && NearVec(tr(T::Point, S::World, S::Object, {6.5, 6, 11}), 1, 1, 1), "point (1,1,1) <-> (6.5, 6, 11)");
  Chk(NearVec(tr(T::Vector, S::Object, S::World, {1, -2, 3}), 9, 8, -4), "direction (1,-2,3) -> (9, 8, -4)");
  Chk(NearVec(tr(T::Vector, S::World, S::Object, {1, 0, 0}), -0.2571428571428571, 0.05714285714285714, 0.4857142857142857) && NearVec(tr(T::Vector, S::World, S::Object, {0, 1, 0}), 0.4, -0.2, -0.2) &&
          NearVec(tr(T::Vector, S::World, S::Object, {0, 0, 1}), -0.02857142857142857, 0.22857142857142856, -0.05714285714285714),
      "the world axes in object space are the three columns of the exact inverse");
  Chk(NearVec(tr(T::Normal, S::Object, S::World, {1, 2, -1}), -0.7673381170566712, 0.24415303724530452, 0.5929430904528823), "normal (1,2,-1) -> (-22,7,17)/35 normalised");
  const rm::Vec3 nw = tr(T::Normal, S::Object, S::World, {1, 2, -1}), tw = tr(T::Vector, S::Object, S::World, {2, -1, 0});
  Chk(NearVec(tw, 3, 7, 1) && Near(rm::Dot(nw, tw), 0.0, 1e-12), "the transformed tangent (3,7,1) is perpendicular to the transformed normal");
  const rm::Vec3 back = tr(T::Normal, S::World, S::Object, nw);
  const double k = 1.0 / std::sqrt(6.0);
  Chk(NearVec(back, 1 * k, 2 * k, -1 * k, 1e-12), "the normal returns to (1,2,-1) / sqrt 6");
}
