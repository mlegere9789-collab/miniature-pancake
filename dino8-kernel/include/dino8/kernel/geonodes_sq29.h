// Geometry-node models of the "geonodes" family (wave 29): index maps of curves and meshes, a few mesh edits, a polyline fillet, curve tangents,
// nearest-neighbour and sort fields, and the instance transform nodes. Pure data in, pure data out (no ON_ types), so a table can drive every
// function. Each function states its model in the comment above it; invalid input is refused with std::invalid_argument.
#pragma once

#include <array>
#include <cstddef>
#include <vector>

namespace dino8::kernel::geonodes {

struct V3 {
  double x = 0, y = 0, z = 0;
};

// A polygon mesh: vertex positions and faces as corner lists (3 or more corners, indices into v).
struct Mesh {
  std::vector<V3> v;
  std::vector<std::vector<int>> f;
};

struct Edge {
  int a = 0, b = 0;
};

// A 4x4 transform, row-major, column-vector convention (the translation is m[3], m[7], m[11]).
using Mat4 = std::array<double, 16>;

// Instances: one transform and one reference index (into a list of meshes) each.
struct Instances {
  std::vector<Mat4> xf;
  std::vector<int> ref;
};

struct CurvePos {
  int curve = -1, index = -1;
};
struct PointPick {
  int point = -1, total = 0;
};
struct OffsetPick {
  bool valid = false;
  int point = -1;
};
struct CornerPick {
  int corner = -1, total = 0;
};
struct CornerEdges {
  int next = -1, prev = -1;
};
struct EdgeVerts {
  int a = 0, b = 0;
  V3 pa, pb;
};
struct FaceNeighbor {
  int vertex_count = 0, face_count = 0;
};
struct EdgeAngle {
  double angle = 0, signed_angle = 0;
};
struct Nearest {
  int index = 0;
  bool has = false;
};
struct MeshPair {
  Mesh selected, rest;
};

// Curve index maps. sizes = points per curve (each at least 1); points are numbered curve after curve.
CurvePos CurveOfPoint(const std::vector<int>& sizes, int point);
PointPick PointsOfCurve(const std::vector<int>& sizes, const std::vector<double>& weights, int curve, int sort_index);
OffsetPick OffsetPointInCurve(const std::vector<int>& sizes, const std::vector<int>& cyclic, int point, long long offset);

// Mesh index maps. Edges are numbered in order of first appearance while walking the faces in order, corner k of a face joining its vertex k to
// its vertex k + 1, each edge oriented as it was first walked. Corners are numbered face after face.
std::vector<Edge> MeshEdges(const Mesh& m);
int OffsetCornerInFace(const std::vector<int>& face_sizes, int corner, long long offset);
CornerPick CornersOfEdge(const Mesh& m, int edge, int sort_index);
CornerEdges EdgesOfCorner(const Mesh& m, int corner);
std::vector<int> EdgeNeighbors(const Mesh& m);
std::vector<EdgeVerts> EdgeVertices(const Mesh& m);
std::vector<FaceNeighbor> FaceNeighbors(const Mesh& m);
std::vector<EdgeAngle> EdgeAngles(const Mesh& m);
std::vector<char> FacePlanar(const Mesh& m, double threshold);

// Mesh edits. domain 0 = mask per vertex, 1 = mask per face.
Mesh DeleteGeometry(const Mesh& m, int domain, const std::vector<char>& mask);
Mesh ExtrudeFacesIndividual(const Mesh& m, const std::vector<char>& mask, double distance);
MeshPair SeparateFaces(const Mesh& m, const std::vector<char>& mask);
Mesh ScaleFaceIslands(const Mesh& m, const std::vector<char>& mask, double factor);

// Curve and field nodes.
std::vector<V3> FilletPolyline(const std::vector<V3>& pts, bool closed, double radius, int count);
std::vector<V3> CurveTangents(const std::vector<V3>& pts, bool closed);
std::vector<Nearest> IndexOfNearest(const std::vector<V3>& pts, const std::vector<int>& groups);
std::vector<int> SortOrder(const std::vector<double>& keys, const std::vector<int>& groups);

// Instances. A mask of size 0 selects everything; otherwise it needs one entry per element.
Mat4 EulerMatrix(V3 euler);
Instances InstanceOnPoints(const std::vector<V3>& pts, const std::vector<char>& mask, const std::vector<V3>& rotations, const std::vector<V3>& scales,
                           int ref_count, bool pick_instance);
Mesh RealizeInstances(const Instances& inst, const std::vector<Mesh>& refs);
std::vector<V3> InstancesToPoints(const Instances& inst, const std::vector<char>& mask);
Instances GeometryToInstance(std::size_t geometry_count);
Instances TranslateInstances(const Instances& inst, const std::vector<char>& mask, V3 offset, bool local);
Instances RotateInstances(const Instances& inst, const std::vector<char>& mask, V3 euler, bool use_pivot, V3 pivot, bool local);
Instances ScaleInstances(const Instances& inst, const std::vector<char>& mask, V3 scale, bool use_center, V3 center, bool local);

}  // namespace dino8::kernel::geonodes
