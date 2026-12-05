// Object-transform algebra and placement helpers (header only): the matrix and point arithmetic behind the object-level edits of a
// modeler - clear location / rotation / scale, parenting with and without a parent inverse, copy and paste of global and relative
// transforms, delta transforms, snapping a selection or a cursor to a grid / the selection / a target - and a few point maps of the
// interactive transform tools (slide, push/pull, tilt). Everything is a pure function of its arguments: no document, no selection, no UI.
//
// Conventions. Matrices are ON_Xform acting on column points, so `A * B` applies B first. An object's local matrix is
// T(location) * R(rotation) * S(scale); a child's world matrix is  parent_world * parent_inverse * local.
#pragma once

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/types.h"

namespace dino8::kernel {

// ---------------------------------------------------------------------------------------------------------------------------------
// Location / rotation / scale parts of a matrix.

struct TrsParts {
  Vector3d location;
  ON_Xform rotation = ON_Xform::IdentityTransformation;  // a pure rotation (upper 3 x 3 orthonormal, determinant +1)
  Vector3d scale = Vector3d(1, 1, 1);
};

inline ON_Xform ComposeTrs(const TrsParts& p) {
  ON_Xform m = p.rotation;
  for (int row = 0; row < 3; ++row) {
    m[row][0] *= p.scale.x;
    m[row][1] *= p.scale.y;
    m[row][2] *= p.scale.z;
  }
  m[0][3] = p.location.x;
  m[1][3] = p.location.y;
  m[2][3] = p.location.z;
  return m;
}

// Splits an affine matrix with no shear into T * R * S: the location is the last column, the scale the lengths of the three columns of the
// upper 3 x 3, the rotation the normalised columns. A matrix of negative determinant (a mirror) cannot have a proper rotation and an all-positive scale, so
// the reflection is carried by the scale: it gets a negative sign on one axis or on all three (an odd number of axes), whichever leaves the
// SMALLEST rotation (the largest trace of R; ties go to x, then y, then z, then all three). A pure mirror diag(-1,1,1) therefore splits into the identity
// rotation and the scale (-1,1,1), a point inversion into the identity and (-1,-1,-1), and Rz(a) diag(-1,1,1) into Rz(a) and (-1,1,1), so that Clear Rotation
// keeps the mirror and Clear Scale keeps the rotation. The choice is a convention (the split of a mirror is not unique); ComposeTrs() always gives the matrix
// back. Returns false for a singular matrix, for columns that are not mutually orthogonal (a shear), and for a projective last row.
inline bool DecomposeTrs(const ON_Xform& m, TrsParts& out, double tolerance = 1e-9) {
  if (std::fabs(m[3][0]) > tolerance || std::fabs(m[3][1]) > tolerance || std::fabs(m[3][2]) > tolerance || std::fabs(m[3][3] - 1.0) > tolerance) return false;
  Vector3d c[3];
  for (int j = 0; j < 3; ++j) c[j] = Vector3d(m[0][j], m[1][j], m[2][j]);
  const double len[3] = {c[0].Length(), c[1].Length(), c[2].Length()};
  if (!(len[0] > tolerance) || !(len[1] > tolerance) || !(len[2] > tolerance)) return false;
  for (int j = 0; j < 3; ++j) c[j] = c[j] * (1.0 / len[j]);
  if (std::fabs(ON_DotProduct(c[0], c[1])) > tolerance || std::fabs(ON_DotProduct(c[0], c[2])) > tolerance || std::fabs(ON_DotProduct(c[1], c[2])) > tolerance) return false;
  const double det = ON_DotProduct(ON_CrossProduct(c[0], c[1]), c[2]);
  // Sign patterns with an even number of negative signs have determinant +1 columns (det > 0: all positive); with det < 0 an odd number of axes carries the mirror.
  static const double kPatterns[4][3] = {{-1, 1, 1}, {1, -1, 1}, {1, 1, -1}, {-1, -1, -1}};
  double sign[3] = {1.0, 1.0, 1.0};
  if (det < 0.0) {
    double best_trace = -4.0;
    for (const auto& pat : kPatterns) {
      const double trace = pat[0] * c[0].x + pat[1] * c[1].y + pat[2] * c[2].z;
      if (trace > best_trace + 1e-12) {
        best_trace = trace;
        for (int j = 0; j < 3; ++j) sign[j] = pat[j];
      }
    }
  }
  ON_Xform r = ON_Xform::IdentityTransformation;
  for (int j = 0; j < 3; ++j)
    for (int i = 0; i < 3; ++i) r[i][j] = sign[j] * c[j][i];
  out.rotation = r;
  out.scale = Vector3d(sign[0] * len[0], sign[1] * len[1], sign[2] * len[2]);
  out.location = Vector3d(m[0][3], m[1][3], m[2][3]);
  return true;
}

// Clear Location / Rotation / Scale of a local matrix: the other two parts are kept. Throws std::invalid_argument when the matrix has no
// T * R * S form (singular or sheared).
inline ON_Xform ClearLocation(const ON_Xform& local) {
  TrsParts p;
  if (!DecomposeTrs(local, p)) throw std::invalid_argument("dino8::kernel::ClearLocation: the matrix is not a location / rotation / scale product");
  p.location = Vector3d(0, 0, 0);
  return ComposeTrs(p);
}
inline ON_Xform ClearRotation(const ON_Xform& local) {
  TrsParts p;
  if (!DecomposeTrs(local, p)) throw std::invalid_argument("dino8::kernel::ClearRotation: the matrix is not a location / rotation / scale product");
  p.rotation = ON_Xform::IdentityTransformation;
  return ComposeTrs(p);
}
inline ON_Xform ClearScale(const ON_Xform& local) {
  TrsParts p;
  if (!DecomposeTrs(local, p)) throw std::invalid_argument("dino8::kernel::ClearScale: the matrix is not a location / rotation / scale product");
  p.scale = Vector3d(1, 1, 1);
  return ComposeTrs(p);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Delta transforms. The effective matrix of an object is T(location + delta_location) * R(delta_rotation * rotation) *
// S(scale (componentwise) delta_scale). MoveToDeltas() moves the base location / rotation / scale into the deltas (each part on request) so that
// the effective matrix does not change.

struct ObjectTransform {
  Vector3d location, delta_location;
  ON_Xform rotation = ON_Xform::IdentityTransformation, delta_rotation = ON_Xform::IdentityTransformation;
  Vector3d scale = Vector3d(1, 1, 1), delta_scale = Vector3d(1, 1, 1);
};

inline ON_Xform EffectiveMatrix(const ObjectTransform& t) {
  TrsParts p;
  p.location = t.location + t.delta_location;
  p.rotation = t.delta_rotation * t.rotation;
  p.scale = Vector3d(t.scale.x * t.delta_scale.x, t.scale.y * t.delta_scale.y, t.scale.z * t.delta_scale.z);
  return ComposeTrs(p);
}

inline ObjectTransform MoveToDeltas(ObjectTransform t, bool location = true, bool rotation = true, bool scale = true) {
  if (location) {
    t.delta_location = t.delta_location + t.location;
    t.location = Vector3d(0, 0, 0);
  }
  if (rotation) {
    t.delta_rotation = t.delta_rotation * t.rotation;
    t.rotation = ON_Xform::IdentityTransformation;
  }
  if (scale) {
    t.delta_scale = Vector3d(t.delta_scale.x * t.scale.x, t.delta_scale.y * t.scale.y, t.delta_scale.z * t.scale.z);
    t.scale = Vector3d(1, 1, 1);
  }
  return t;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Parenting. world = parent_world * parent_inverse * local.

inline ON_Xform ChildWorldMatrix(const ON_Xform& parent_world, const ON_Xform& parent_inverse, const ON_Xform& local) { return parent_world * parent_inverse * local; }

// Make Parent (keep transform): the child stays where it is. The parent inverse is the inverse of the parent's world matrix and the child's
// local matrix is not touched, so world = P * P^-1 * local = local. Throws std::invalid_argument for a singular parent matrix.
inline ON_Xform ParentInverseForKeepTransform(const ON_Xform& parent_world) {
  ON_Xform inv = parent_world;
  if (!inv.Invert()) throw std::invalid_argument("dino8::kernel::ParentInverseForKeepTransform: the parent matrix is singular");
  return inv;
}

// Make Parent without inverse: the parent inverse is the identity, the child's world matrix becomes parent_world * local (it moves with the parent).
inline ON_Xform ParentInverseForNoInverse() { return ON_Xform::IdentityTransformation; }

// Apply Parent Inverse: the parent inverse is folded into the child's local matrix and reset to the identity, the world matrix is unchanged.
struct ParentState {
  ON_Xform parent_inverse = ON_Xform::IdentityTransformation;
  ON_Xform local = ON_Xform::IdentityTransformation;
};
inline ParentState ApplyParentInverse(const ParentState& s) {
  ParentState out;
  out.local = s.parent_inverse * s.local;
  out.parent_inverse = ON_Xform::IdentityTransformation;
  return out;
}

// Clear Parent. With keep_transform the child keeps its world matrix as its new local matrix; without it the local matrix stays as it is (the child
// drops to where its local matrix puts it in world space).
inline ON_Xform LocalAfterClearParent(const ON_Xform& parent_world, const ParentState& s, bool keep_transform) {
  return keep_transform ? ChildWorldMatrix(parent_world, s.parent_inverse, s.local) : s.local;
}

// Copy Global Transform / Paste Global Transform: the stored matrix is a world matrix; pasting it sets the local matrix such that the child's world
// matrix equals it: local = (parent_world * parent_inverse)^-1 * stored. Throws std::invalid_argument for a singular parent chain.
inline ON_Xform LocalForGlobalMatrix(const ON_Xform& parent_world, const ON_Xform& parent_inverse, const ON_Xform& global) {
  ON_Xform chain = parent_world * parent_inverse;
  if (!chain.Invert()) throw std::invalid_argument("dino8::kernel::LocalForGlobalMatrix: the parent chain is singular");
  return chain * global;
}

// Copy Relative Transform: the matrix of object A seen from object B, B^-1 * A (both world matrices). Throws std::invalid_argument for a singular B.
inline ON_Xform RelativeMatrix(const ON_Xform& world_a, const ON_Xform& world_b) {
  ON_Xform inv = world_b;
  if (!inv.Invert()) throw std::invalid_argument("dino8::kernel::RelativeMatrix: the reference matrix is singular");
  return inv * world_a;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Snapping and placement of points.

// Each coordinate to the nearest multiple of `spacing` (> 0). Exactly half-way values go to the larger multiple.
inline Point3d SnapToGrid(const Point3d& p, double spacing) {
  if (!(spacing > 0.0) || !std::isfinite(spacing)) throw std::invalid_argument("dino8::kernel::SnapToGrid: the spacing must be positive and finite");
  const auto snap = [spacing](double x) { return std::floor(x / spacing + 0.5) * spacing; };
  return Point3d(snap(p.x), snap(p.y), snap(p.z));
}

inline Point3d MedianCenter(const std::vector<Point3d>& pts) {
  if (pts.empty()) throw std::invalid_argument("dino8::kernel::MedianCenter: no points");
  Vector3d sum(0, 0, 0);
  for (const Point3d& p : pts) sum += Vector3d(p.x, p.y, p.z);
  sum = sum * (1.0 / static_cast<double>(pts.size()));
  return Point3d(sum.x, sum.y, sum.z);
}

inline Point3d BoundsCenter(const std::vector<Point3d>& pts) {
  if (pts.empty()) throw std::invalid_argument("dino8::kernel::BoundsCenter: no points");
  Point3d lo = pts[0], hi = pts[0];
  for (const Point3d& p : pts) {
    lo = Point3d(std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z));
    hi = Point3d(std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z));
  }
  return Point3d(0.5 * (lo.x + hi.x), 0.5 * (lo.y + hi.y), 0.5 * (lo.z + hi.z));
}

// Moves a selection onto `target`. keep_offset: the whole selection is translated so that `pivot` (its median or bounds centre, chosen by the caller)
// lands on the target and the points keep their positions relative to each other; otherwise every point goes to the target itself.
inline std::vector<Point3d> MoveSelectionTo(const std::vector<Point3d>& pts, const Point3d& pivot, const Point3d& target, bool keep_offset) {
  std::vector<Point3d> out;
  out.reserve(pts.size());
  for (const Point3d& p : pts) out.push_back(keep_offset ? Point3d(p.x + target.x - pivot.x, p.y + target.y - pivot.y, p.z + target.z - pivot.z) : target);
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Point maps of the interactive transform tools.

// Slide: the point moves toward `neighbor` along their edge by the fraction t of the edge (t = 1 reaches the neighbor, t < 0 moves away).
inline Point3d SlideAlongEdge(const Point3d& p, const Point3d& neighbor, double t) {
  return Point3d(p.x + t * (neighbor.x - p.x), p.y + t * (neighbor.y - p.y), p.z + t * (neighbor.z - p.z));
}

// Push/Pull: the point moves along the line to `center` by `distance` (toward the centre for a positive distance, away for a negative one). A point at
// the centre has no direction and stays.
inline Point3d PushPull(const Point3d& p, const Point3d& center, double distance) {
  Vector3d d = center - p;
  const double len = d.Length();
  if (!(len > 1e-300)) return p;
  d = d * (distance / len);
  return Point3d(p.x + d.x, p.y + d.y, p.z + d.z);
}

// Tilt of a curve frame: the normal turns about the tangent by `angle` radians (right-handed about the tangent). The tangent is unit and the normal
// perpendicular to it; both are normalised on entry. Returns the rotated unit normal.
inline Vector3d TiltNormal(Vector3d tangent, Vector3d normal, double angle) {
  tangent.Unitize();
  normal = normal - tangent * ON_DotProduct(normal, tangent);
  if (!normal.Unitize()) throw std::invalid_argument("dino8::kernel::TiltNormal: the normal is parallel to the tangent");
  return normal * std::cos(angle) + ON_CrossProduct(tangent, normal) * std::sin(angle);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Move constraints, numeric input and slide helpers of the interactive transform tools.

// Axis constraint of a move: `X`, `Y`, `Z` keep the component along that axis only; `XY`, `XZ`, `YZ` name the PLANE the move stays in (the missing axis is locked).
enum class MoveAxes { None, X, Y, Z, XY, XZ, YZ };

// The axes of a constraint are the columns of the rotation part of `orientation` (identity: global axes; the object's rotation: local axes). The result is
// the move delta with the locked components removed, expressed in the global frame.
inline Vector3d ConstrainMove(Vector3d delta, MoveAxes axes, const ON_Xform& orientation) {
  if (axes == MoveAxes::None) return delta;
  Vector3d col[3];
  for (int j = 0; j < 3; ++j) col[j] = Vector3d(orientation[0][j], orientation[1][j], orientation[2][j]);
  bool keep[3] = {false, false, false};
  switch (axes) {
    case MoveAxes::X: keep[0] = true; break;
    case MoveAxes::Y: keep[1] = true; break;
    case MoveAxes::Z: keep[2] = true; break;
    case MoveAxes::XY: keep[0] = keep[1] = true; break;
    case MoveAxes::XZ: keep[0] = keep[2] = true; break;
    case MoveAxes::YZ: keep[1] = keep[2] = true; break;
    default: break;
  }
  Vector3d out(0, 0, 0);
  for (int j = 0; j < 3; ++j)
    if (keep[j]) out += col[j] * ON_DotProduct(delta, col[j]);
  return out;
}

// A typed distance along one constrained axis (X, Y or Z) of `orientation`. Throws std::invalid_argument for None or a plane constraint, which do not name one axis.
inline Vector3d NumericMove(double value, MoveAxes axes, const ON_Xform& orientation) {
  int j = -1;
  if (axes == MoveAxes::X) j = 0;
  else if (axes == MoveAxes::Y) j = 1;
  else if (axes == MoveAxes::Z) j = 2;
  if (j < 0) throw std::invalid_argument("dino8::kernel::NumericMove: a typed distance needs a single axis constraint");
  return Vector3d(orientation[0][j], orientation[1][j], orientation[2][j]) * value;
}

// Vertex Slide: of the edges at `p` (one per neighbour) the one chosen is the neighbour whose direction from `p` makes the smallest angle with the mouse direction
// (the largest cosine); the lowest index wins a tie, a neighbour at the same place as `p` has no direction and is skipped. Returns -1 when no neighbour has a direction.
// Throws std::invalid_argument for a mouse direction of zero length.
inline int ChooseSlideNeighbour(const Point3d& p, const std::vector<Point3d>& neighbours, Vector3d mouse_direction) {
  if (!mouse_direction.Unitize()) throw std::invalid_argument("dino8::kernel::ChooseSlideNeighbour: the mouse direction has no length");
  int best = -1;
  double best_cos = -2.0;
  for (size_t i = 0; i < neighbours.size(); ++i) {
    Vector3d d = neighbours[i] - p;
    if (!d.Unitize()) continue;
    const double c = ON_DotProduct(d, mouse_direction);
    if (c > best_cos + 1e-12) {
      best_cos = c;
      best = static_cast<int>(i);
    }
  }
  return best;
}

// Edge Slide of a loop: vertex i has a rail end on each side, `positive_rail[i]` and `negative_rail[i]` (the neighbouring loop's vertices). A factor f >= 0 moves every
// vertex the fraction f of its OWN rail towards its positive rail end, a negative factor the fraction |f| towards its negative one (so rails of different length give
// different distances); with `clamp` the factor is limited to [-1, 1] (the vertices stop on the rail ends), without it a factor beyond 1 runs past the rail end by the
// same fraction of the rail. Throws std::invalid_argument when the three lists differ in size or the factor is not finite.
inline std::vector<Point3d> SlideEdgeLoop(const std::vector<Point3d>& vertices, const std::vector<Point3d>& positive_rail, const std::vector<Point3d>& negative_rail, double factor,
                                          bool clamp) {
  if (vertices.size() != positive_rail.size() || vertices.size() != negative_rail.size() || !std::isfinite(factor))
    throw std::invalid_argument("dino8::kernel::SlideEdgeLoop: one rail end per side and vertex and a finite factor are needed");
  if (clamp) factor = std::max(-1.0, std::min(1.0, factor));
  std::vector<Point3d> out;
  for (size_t i = 0; i < vertices.size(); ++i) {
    const Point3d& target = factor >= 0.0 ? positive_rail[i] : negative_rail[i];
    out.push_back(SlideAlongEdge(vertices[i], target, std::fabs(factor)));
  }
  return out;
}

}  // namespace dino8::kernel
