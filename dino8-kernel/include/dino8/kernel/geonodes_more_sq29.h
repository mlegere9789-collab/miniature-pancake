// More geometry-node models (wave 29, lane geonodes2): face groups of a mesh, instance bounds and decomposition, set-on-selection fields of curves
// and points, sampling of a triangle mesh and merging of points. Pure data in, pure data out (the types of geonodes_sq29.h), so a table can drive
// every function. Each function states its model in the comment above it; invalid input is refused with std::invalid_argument.
#pragma once

#include <array>
#include <cstddef>
#include <vector>

#include "dino8/kernel/geonodes_sq29.h"

namespace dino8::kernel::geonodes_more {

using geonodes::Instances;
using geonodes::Mat4;
using geonodes::Mesh;
using geonodes::V3;

struct Bounds {
  V3 lo, hi;
};
struct SplitGroups {
  std::vector<int> ids;                    // the distinct group ids, ascending
  std::vector<std::vector<int>> members;   // per id, the selected element numbers, ascending
};
struct Sampled {
  double value = 0;
  bool valid = false;
};
struct SurfaceHit {
  int face = -1;
  V3 point;
  double distance_squared = 0;
};
struct UvHit {
  bool valid = false;
  int face = -1;
  V3 bary;
  V3 point;
};
struct Merged {
  std::vector<int> map;      // per input point, the number of its kept point in `points`
  std::vector<V3> points;    // kept points, in order of their first input point
};

// Mesh face groups. Edges are numbered as geonodes::MeshEdges numbers them.
std::vector<int> FaceGroupsByEdges(const Mesh& m, const std::vector<char>& edge_selected);
std::vector<char> FaceGroupBoundaries(const Mesh& m, const std::vector<int>& face_group);

// Instances.
std::vector<Bounds> InstanceBounds(const Instances& inst, const std::vector<Mesh>& refs, bool apply_transform);
std::vector<V3> InstanceRotations(const Instances& inst);
std::vector<V3> InstanceScales(const Instances& inst);
Instances SetInstanceTransform(const Instances& inst, const std::vector<char>& mask, const std::vector<Mat4>& value, int mode);
SplitGroups SplitToGroups(const std::vector<char>& mask, const std::vector<int>& group_ids);

// Fields.
std::vector<Sampled> SampleIndex(const std::vector<double>& values, const std::vector<long long>& index, bool clamp);
std::vector<int> IndexField(int count);
std::vector<V3> SetHandlePositions(const std::vector<V3>& old_handles, const std::vector<char>& mask, const std::vector<V3>& position, const std::vector<V3>& offset);
std::vector<V3> HandlePositions(const std::vector<V3>& points, const std::vector<V3>& handles, bool relative);
std::vector<double> SetPointRadius(const std::vector<double>& old_radius, const std::vector<char>& mask, const std::vector<double>& value);
std::vector<int> SetSplineResolution(const std::vector<int>& old_resolution, const std::vector<char>& mask, const std::vector<int>& value);
std::vector<int> SetNurbsOrder(const std::vector<int>& old_order, const std::vector<char>& mask, const std::vector<int>& value);

// Triangle-mesh sampling and point merging.
std::vector<SurfaceHit> SampleNearestSurface(const Mesh& m, const std::vector<V3>& queries);
std::vector<UvHit> SampleUvSurface(const Mesh& m, const std::vector<double>& corner_uv, const std::vector<std::array<double, 2>>& queries);
Merged MergePoints(const std::vector<V3>& pts, const std::vector<char>& mask, double distance);

}  // namespace dino8::kernel::geonodes_more
