#pragma once

// Wave 26 mesh squad: clean-up operators on a Mesh that keep every other piece of data intact. Headless logic only; nothing here changes its input.

#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq21.h"
#include "dino8/kernel/types.h"

namespace dino8::kernel {

// Which loose elements DeleteLooseGeometry removes. A face is loose when it shares no edge with any other face (SelectLoose's definition: each of its edges, an
// unordered pair of corner indices, belongs to it alone; touching another face at a corner only does not count). A vertex is loose when no face that is kept
// uses it.
struct DeleteLooseOptions {
  bool vertices = true;  // remove vertices that no remaining face uses
  bool faces = true;     // remove loose faces
};

// What DeleteLooseGeometry did and where everything went: `vertex_map[i]` is the id of old vertex i in the result, or -1 when it was removed; `face_map` the same
// for faces.
struct DeleteLooseReport {
  int vertices_removed = 0;
  int faces_removed = 0;
  std::vector<int> vertex_map;
  std::vector<int> face_map;
};

// Delete Loose: removes the loose faces (`options.faces`) and then the vertices no remaining face uses (`options.vertices`; with `faces` off these are the vertices
// no face used at the start, with `faces` on they include the corners of the removed faces). Everything else is kept exactly: the surviving vertices and faces keep
// their order and positions, every face keeps its corner order (and a triangle stays a triangle), and every index in a face is renumbered to the closed-up vertex ids,
// so no face refers to a removed vertex. Per-vertex data (texture coordinates, colours, alpha) and per-face data (group names, material names, material colours) that
// the mesh has are carried to the surviving elements; data the mesh does not have stays absent. Cached normals are not carried. Never throws for a mesh whose faces
// refer to existing vertices; a face index outside the vertex list throws std::invalid_argument.
Mesh DeleteLooseGeometry(const Mesh& mesh, const DeleteLooseOptions& options = {}, DeleteLooseReport* report = nullptr);

// ---- Torus solid ----

// A solid torus or, for a negative torus radius, a football. The ring is given by the signed distance `torus_size` from `center` to the middle of the tube (a diameter
// when `torus_is_diameter`, which then means twice that distance) and the tube by `tube_size` (a diameter when `tube_is_diameter`). `axis` is the direction of the
// axis of revolution.
//  * torus_size > 0: the ring torus, a circle of the tube radius r swept round the axis at the distance R (same mesh as Mesh::Torus with `major_segments` steps round
//    the axis and `minor_segments` steps round the tube); it needs R > r.
//  * torus_size < 0: the football: with c = |R| the circle of radius r whose middle is c from the axis cuts the axis where the circle is c from its middle; the part
//    of the circle that lies beyond the axis is turned about the axis, a lens that is pointed at both ends on the axis (at `center` +/- h `axis`, h = sqrt(r^2 - c^2)) and
//    is r - c wide at its middle. It needs r > c. `major_segments` steps go round the axis and `minor_segments` steps along the profile arc.
// Faces are outward (positive Volume()). Throws std::invalid_argument for a size that is not finite, a zero ring size, a tube size that is not positive, a ring torus
// with R <= r, a football with r <= |R|, a zero axis, a non-finite centre, or fewer than 3 segments in either direction.
Mesh MakeTorusSolid(const Point3d& center, const Vector3d& axis, double torus_size, bool torus_is_diameter, double tube_size, bool tube_is_diameter, int major_segments = 48, int minor_segments = 24);

// ---- Mesh primitives ----

enum class MeshPrimitiveKind { Box, Cylinder, Cone, Sphere, Torus };

// A mesh primitive standing on the world axes (axis +z), with a tessellation count for each of its dimensions and an initial smoothness level.
//  Box:      `origin` is the corner with the smallest coordinates; `length`, `width`, `height` are the extents along x, y, z, cut into `length_divisions`, `width_divisions`,
//            `height_divisions` equal steps (1 or more each). The faces are quads of the lattice on the six sides (a vertex is shared by every face that touches it).
//  Cylinder: `origin` is the centre of the base, `radius` and `height`; `axis_divisions` (3 or more) corners round the axis, `height_divisions` (1 or more) rows of side quads,
//            `base_divisions` (1 or more) concentric rings on each cap (the innermost ring is a fan of triangles round the centre vertex, the others are rings of quads).
//  Cone:     as the cylinder, with the radius falling to 0 at the apex at the top: the last row of the side is a fan of triangles to the apex vertex.
//  Sphere:   `origin` is the centre; `axis_divisions` (3 or more) meridians and `height_divisions` (2 or more) bands from the south pole to the north pole; the poles are single
//            vertices with a fan of triangles, the other bands are quads.
//  Torus:    `origin` is the centre; `radius` is the torus radius (distance from the axis to the middle of the tube, larger than `tube_radius`), `tube_radius` the tube radius;
//            `axis_divisions` (3 or more) steps round the axis and `tube_divisions` (3 or more) steps round the tube; all faces are quads.
// All corners lie on the ideal solid (vertices of a polyhedron inscribed in it). Faces are outward (positive Volume()). `smoothness` (0 to 4) is the initial smoothness level of the
// returned object; its cage is the primitive itself, so the displayed mesh is SmoothMeshDisplay(object) (Catmull-Clark rounds of the cage).
struct MeshPrimitiveSpec {
  MeshPrimitiveKind kind = MeshPrimitiveKind::Box;
  Point3d origin = Point3d(0, 0, 0);
  double length = 1.0, width = 1.0, height = 1.0;
  double radius = 1.0, tube_radius = 0.25;
  int length_divisions = 1, width_divisions = 1, height_divisions = 1;
  int axis_divisions = 16, base_divisions = 1, tube_divisions = 8;
  int smoothness = 0;
};

// Builds the primitive. Throws std::invalid_argument for a count below its minimum (only the counts the chosen kind uses are checked), a smoothness outside [0, 4], a dimension
// that is not finite and positive (only those the kind uses), a torus whose tube radius is not smaller than its radius, or a non-finite origin.
SmoothMeshObject MakeMeshPrimitive(const MeshPrimitiveSpec& spec);

}  // namespace dino8::kernel
