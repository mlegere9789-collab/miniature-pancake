#pragma once

// Wave 27 mesh squad: isosurface extraction from a scalar field sampled on a regular grid, smoothing of such a grid, and metaball meshes (point charges with a radius of
// influence and a strength, possibly negative). Headless logic only.

#include <cstddef>
#include <functional>
#include <vector>

#include "dino8/kernel/mesh_sq24.h"
#include "dino8/kernel/types.h"

namespace dino8::kernel {

// Samples of a scalar field at the nodes of a regular lattice: node (i, j, k) is at origin + spacing (i, j, k) and its value is values[i + nx (j + ny k)].
struct ScalarGrid {
  Point3d origin = Point3d(0, 0, 0);
  double spacing = 1.0;
  int nx = 0, ny = 0, nz = 0;
  std::vector<double> values;
  double At(int i, int j, int k) const { return values[static_cast<size_t>(i) + static_cast<size_t>(nx) * (static_cast<size_t>(j) + static_cast<size_t>(ny) * static_cast<size_t>(k))]; }
  Point3d PointAt(int i, int j, int k) const { return Point3d(origin.x + spacing * i, origin.y + spacing * j, origin.z + spacing * k); }
};

// Evaluates `field` at every node of the lattice. Throws std::invalid_argument for fewer than 2 nodes along an axis, a spacing that is not finite and positive, a non-finite
// origin, more than 64 million nodes, or a sample that is not finite.
ScalarGrid SampleGrid(const std::function<double(const Point3d&)>& field, const Point3d& origin, double spacing, int nx, int ny, int nz);

// The surface where the field crosses `iso`, as triangles. A node is inside when its value is above `iso` (a value equal to `iso` is outside). Each lattice cube is cut into six
// tetrahedra around its main diagonal (the cut is the same in every cube, so neighbouring cubes agree on the shared faces and the surface has no cracks). On every lattice edge
// (and face diagonal, and cube diagonal) with one inside and one outside end the surface vertex lies at the linear interpolation of the field between the ends, shared by every
// triangle that uses the edge. Triangles face away from the inside (their normal points towards decreasing field), so a bounded inside gives a closed mesh with positive volume.
// A vertex that falls exactly on a node (the outside end equals `iso`) is shared with every other triangle at that node and triangles that collapse to a line are dropped.
// Vertex ids follow the order of first use. Throws std::invalid_argument for a grid whose values size is not nx ny nz, fewer than 2 nodes along an axis, a spacing that is not finite
// and positive, a value that is not finite or an iso that is not finite.
FaceMesh ExtractIsoSurface(const ScalarGrid& grid, double iso);

// `iterations` passes of a 3 x 3 x 3 box mean: every node becomes the mean of the 27 nodes around it (a lattice index outside the grid is replaced by the nearest index inside),
// all nodes updated together from the previous pass. A constant field and, away from the border, a field that is linear in the coordinates stay as they are. Throws
// std::invalid_argument for iterations below 0 or a grid that ExtractIsoSurface would refuse.
ScalarGrid SmoothGrid(const ScalarGrid& grid, int iterations);

// One point charge of a metaball field: it adds strength (1 - (d / radius)^2)^3 to the field at distance d < radius from `center` and nothing beyond.
struct MetaCharge {
  Point3d center = Point3d(0, 0, 0);
  double radius = 1.0;
  double strength = 1.0;
};

// The field of the charges (the sum of their contributions) at p.
double MetaballField(const std::vector<MetaCharge>& charges, const Point3d& p);

// The surface where the field of the charges equals `iso` (> 0), sampled on a lattice of step `cell` that starts at the lowest corner of the spheres of influence of the positive
// charges and covers them (negative charges only remove material, so they never enlarge the lattice; the field is 0 on and beyond the sphere of influence, so the surface never
// touches the lattice border), extracted with ExtractIsoSurface. Throws std::invalid_argument for no charge, no charge with
// positive strength, a radius or strength that is not finite (radius also positive), an iso or cell that is not finite and positive, or a lattice with more than 64 million nodes.
FaceMesh MetaballMesh(const std::vector<MetaCharge>& charges, double iso, double cell);

}  // namespace dino8::kernel
