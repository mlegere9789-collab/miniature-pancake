#pragma once

// Wave 29 modifier models: closed-form readings of twenty stack modifiers (cast, displace, lattice, warp, wave, shrinkwrap, curve bend,
// armature skinning, anchor, Laplacian smoothing, UV projection and warp, weight mixing, Catmull-Clark and simple subdivision, wireframe,
// skin, block remesh, normal edit, weighted normals) on plain polygon soups and point lists. Every function returns a new value and
// never changes its input; every refusal is a std::invalid_argument. The models are the plain maths named on each function; they do not
// claim to reproduce any other application's modifier output.

#include <vector>

namespace dino8::kernel::modsq29 {

struct V3 {
  double x = 0.0, y = 0.0, z = 0.0;
};
using Faces = std::vector<std::vector<int>>;
struct Soup {
  std::vector<V3> v;
  Faces f;
};

// How far a point at normalised distance t (distance / radius, t >= 0) is carried along: None 1 everywhere; the others 0 from t >= 1,
// otherwise Linear 1-t, Smooth 1-(3t^2-2t^3), Root sqrt(1-t), Sphere sqrt(1-t^2), Sharp (1-t)^2.
enum class Falloff { None, Linear, Smooth, Root, Sphere, Sharp };
double FalloffWeight(Falloff kind, double t);

// Cast: each point moves by `factor` of the way (any finite factor, also negative or above 1) to its projection on a sphere, an
// upright cylinder (axis parallel to z through `center`; z is kept) or a cube (half-size `radius`, axes aligned) around `center`:
// sphere: center + (p-center) * radius/|p-center|; cylinder: the same in x and y; cuboid: center + d * radius/max(|dx|,|dy|,|dz|).
// A point on the centre (sphere, cuboid) or on the axis (cylinder) has no projection and stays. Refuses radius <= 0 and non-finite input.
enum class CastShape { Sphere, Cylinder, Cuboid };
std::vector<V3> CastVertices(const std::vector<V3>& pts, V3 center, CastShape shape, double factor, double radius);

// The area-weighted vertex normal: the normalised sum of the vector areas (Newell: the sum of cross products of consecutive corners, up to the factor 2) of the faces
// that use the vertex; the zero vector for a vertex of no face or of faces that cancel. Refuses a face with fewer than 3 corners, a
// repeated or out-of-range corner and a non-finite vertex.
std::vector<V3> VertexNormals(const Soup& soup);

// Displace: every vertex moves by (texture - midlevel) * strength along its direction (unit vertex normal, or the x, y or z axis).
// The texture is a constant value, or a ramp: clamp((p[axis] - lo) / (hi - lo), 0, 1) of the vertex's own original position.
enum class DisplaceDir { Normal, X, Y, Z };
struct DisplaceTexture {
  bool ramp = false;
  double value = 0.0;  // constant texture
  int axis = 0;        // ramp: 0 x, 1 y, 2 z
  double lo = 0.0, hi = 1.0;
};
std::vector<V3> DisplaceVertices(const Soup& soup, DisplaceDir dir, double strength, double midlevel, const DisplaceTexture& texture);

// Lattice: a box [lo, hi] with nx*ny*nz control points (index i + nx*(j + ny*k), nx, ny, nz >= 2) that stand where the lattice has
// been moved to. A point takes the piecewise trilinear interpolation of the control points of its lattice cell; a point outside the
// box is treated as on the nearest point of the box (each coordinate clamped to the box). Refuses a wrong count, a size < 2, an empty
// box extent and non-finite input.
struct LatticeSpec {
  V3 lo, hi;
  int nx = 2, ny = 2, nz = 2;
  std::vector<V3> ctrl;
};
std::vector<V3> LatticeDeform(const std::vector<V3>& pts, const LatticeSpec& lattice);

// Warp: every point moves by strength * FalloffWeight(kind, |p - from| / radius) * (to - from). Refuses radius <= 0.
std::vector<V3> WarpVertices(const std::vector<V3>& pts, V3 from, V3 to, double radius, Falloff kind, double strength);

// Wave: z += height * damp * sin(2 pi (d - speed * time) / width + phase) where d is x - x0 (axis 0), y - y0 (axis 1) or the distance
// to (x0, y0) (axis 2) and damp is max(0, 1 - |d| / falloff) (1 when falloff is 0). Refuses width <= 0, falloff < 0, a bad axis.
std::vector<V3> WaveVertices(const std::vector<V3>& pts, int axis, double x0, double y0, double height, double width, double speed, double time,
                             double phase, double falloff);

// Shrinkwrap to a plane (through `point`, normal `normal` of any length) or a sphere: each point goes to its nearest point of the
// target, then `offset` further along the side it came from (plane: along +-normal by the sign of its side, sign + on the plane;
// sphere: radially, the sphere's radius grows by offset). A point at the sphere's centre stays. Refuses a zero normal, radius <= 0.
std::vector<V3> ShrinkwrapToPlane(const std::vector<V3>& pts, V3 point, V3 normal, double offset);
std::vector<V3> ShrinkwrapToSphere(const std::vector<V3>& pts, V3 center, double radius, double offset);

// Curve: bends the x axis onto the circle of the given radius in the xy plane, centre (0, radius): a point (x, y, z) goes to the
// point at distance radius - y from the centre at the angle x / radius from the start: ((r-y) sin a, r - (r-y) cos a, z). Refuses radius <= 0.
std::vector<V3> CurveBend(const std::vector<V3>& pts, double radius);

// Armature: rigid bones (rotation by `angle` about the unit of `axis` through `pivot`, then translation) and per-vertex bone weights.
// A vertex moves to the weighted mean (weights normalised by their sum) of its images under its bones; a vertex with no weights, or
// whose weights sum to 0, stays. Refuses a bone index out of range, a negative weight, a zero axis and a size mismatch.
struct Bone {
  V3 pivot, axis, translation;
  double angle = 0.0;
};
struct BoneWeight {
  int bone = 0;
  double weight = 0.0;
};
std::vector<V3> ArmatureDeform(const std::vector<V3>& pts, const std::vector<Bone>& bones, const std::vector<std::vector<BoneWeight>>& weights);

// Anchor: the vertices follow a moving anchor: p goes to p + strength * w * FalloffWeight(kind, |p - center| / radius) * (q - p) where
// q = center + scale * (p - center) + translation, and w is the vertex's own weight (an empty list means 1 for every vertex).
// Refuses radius <= 0, a weight outside [0, 1] and a weight list of the wrong size.
std::vector<V3> AnchorDeform(const std::vector<V3>& pts, V3 center, V3 translation, double scale, double radius, Falloff kind, double strength,
                             const std::vector<double>& vertex_weights);

// Laplacian smoothing: `iterations` rounds, each moving every vertex that has edge neighbours to p + lambda * w * (mean of its
// neighbours' previous positions - p) (w the vertex weight in [0, 1], 1 when the list is empty); a vertex without neighbours stays.
// Refuses a negative iteration count, non-finite lambda and a bad weight list.
std::vector<V3> LaplacianSmooth(const Soup& soup, double lambda, int iterations, const std::vector<double>& vertex_weights);

// UV Project: (u, v, 0) with u = (p - origin) . eu / scale_u + offset_u and v likewise on ev (eu, ev normalised, of any length > 0).
// UV Warp: (c + R(angle) * diag(scale) * (uv - c) + offset) per (u, v) pair (the z of the input is ignored, the result's z is 0).
// Refuse a zero axis, a scale <= 0 (project) and non-finite input.
std::vector<V3> UvProject(const std::vector<V3>& pts, V3 origin, V3 axis_u, V3 axis_v, double scale_u, double scale_v, double offset_u, double offset_v);
std::vector<V3> UvWarp(const std::vector<V3>& uvs, double center_u, double center_v, double scale_u, double scale_v, double angle, double offset_u, double offset_v);

// Weight Mix: for the vertices selected by `set`, w = a + factor * (mix(a, b) - a), clamped to [0, 1]; the others keep a.
// mix: Replace b, Add a+b, Subtract a-b, Multiply a*b, Divide a/b (a when b is 0), Difference |a-b|, Average (a+b)/2.
// set: All, ANonZero (a > 0), BNonZero (b > 0), Either, Both. Refuses sizes that differ, weights outside [0, 1], factor outside [0, 1].
enum class MixMode { Replace, Add, Subtract, Multiply, Divide, Difference, Average };
enum class MixSet { All, ANonZero, BNonZero, Either, Both };
std::vector<double> WeightMix(const std::vector<double>& a, const std::vector<double>& b, MixMode mode, MixSet set, double factor);

// Subdivision: `levels` (0..5) rounds of Catmull-Clark (smooth) or simple (flat) subdivision of a polygon mesh in which every edge
// has one or two faces. Each round makes one quad per face corner. New vertex order: the old vertices, then one point per face (face
// order), then one point per edge (edge order of first appearance when scanning faces and their corners). Quad order: faces in order,
// corners in order, quad = [old vertex, point of the edge to the next corner, face point, point of the edge from the previous corner].
// Flat: face point = centroid, edge point = midpoint, old vertices unchanged. Smooth: edge with two faces (a + b + fa + fb) / 4;
// boundary edge = midpoint; vertex with n edges and no boundary edge (F + 2R + (n-3) P) / n (F mean of its face points, R mean of the
// midpoints of its edges); vertex on exactly two boundary edges (6 P + e1 + e2) / 8 (e the far ends); any other vertex unchanged.
Soup Subdivide(const Soup& soup, int levels, bool smooth);

// Wireframe: for every face (convex, planar corners) an inner ring of corners, each `thickness` from its two neighbouring edges
// (corner + bisector * thickness / sin(half angle)), and one quad per edge [p_i, p_i+1, q_i+1, q_i]. Vertices: the old ones, then
// the inner corners of every face in face order. Refuses thickness <= 0, a collinear or spiked corner and a thickness at which an
// inner edge no longer points the way of its outer edge.
Soup Wireframe(const Soup& soup, double thickness);

// Skin: a straight chain of points (all segments one direction) with a square section of half-side radii[i] at point i: four corners
// per point at (+u+v, -u+v, -u-v, +u-v) with v = d x u, u = unit(d x e) for the unit axis e of the smallest |component| of d (x before
// y before z on ties); four side quads per segment [a_k, a_k+1, b_k+1, b_k] and the two caps [ring 0 reversed], [last ring]. Outward oriented.
// Refuses fewer than 2 points, radii of another count or <= 0, a coincident pair, a segment that is not collinear within 1e-9 relative.
Soup SkinChain(const std::vector<V3>& pts, const std::vector<double>& radii);

// Remesh in blocks: a grid of cubes of side `voxel` aligned to `origin`; a cube is solid when its centre lies strictly inside the
// closed outward-oriented CONVEX polyhedron (strictly behind every face plane), and the result is the surface of the union of the
// solid cubes (one outward quad per solid-empty cube pair, vertices shared). The grid spans the bounding box of the input rounded out
// to whole cubes; more than 100000 cubes in it, a grid index beyond 1e9 voxels from the origin (refused before any integer conversion),
// voxel <= 0 or a face of no area is refused.
Soup RemeshBlocks(const Soup& convex_solid, double voxel, V3 origin);

// Normal Edit: the normal of each point becomes unit((1 - mix) * current + mix * dir) where dir is the unit direction from `target`
// to the point (Radial) or from the point to `target` (Directional), reversed when `invert`; a point on the target takes dir 0; a sum of
// length 0 keeps the current normal. Refuses mix outside [0, 1], a size mismatch and non-finite input.
enum class NormalMode { Radial, Directional };
std::vector<V3> NormalEdit(const std::vector<V3>& pts, const std::vector<V3>& current, NormalMode mode, V3 target, double mix, bool invert);

// Weighted normals: the normalised sum over the faces of a vertex of weight * unit face normal, weight the face area (Area), the
// interior angle of the face at the vertex (Angle) or their product (AreaAngle); a face of zero area adds nothing; zero when nothing adds. The two angle weightings refuse a face with two coincident corner positions.
enum class NormalWeighting { Area, Angle, AreaAngle };
std::vector<V3> WeightedNormals(const Soup& soup, NormalWeighting weighting);

}  // namespace dino8::kernel::modsq29
