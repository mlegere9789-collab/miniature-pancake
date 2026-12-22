#pragma once

#include <string>
#include <vector>

namespace dino8::kernel {

// Analysis-model building for structural frames and shells: polylines to beam elements with merged nodes, shortest-distance links
// between unconnected beams, and triangle / quad meshes to shell elements. Plain numbers only (one consistent unit system); no
// geometry kernel types.
struct FrV3 {
  double x = 0, y = 0, z = 0;
};

// One input curve of a beam model: a straight line (two points) or a polyline (three or more points). Every consecutive point pair is
// one beam element.
struct BeamCurve {
  std::vector<FrV3> points;
  int cross_section = -1;          // index into the caller's cross-section table, -1 when none is assigned
  unsigned colour = 0x808080u;     // 0xRRGGBB
  std::string name;                // identifier carried by every element of the curve
  bool has_custom_z = false;       // a custom local Z direction (projected perpendicular to the element axis)
  FrV3 custom_z;
};

struct FrameBeam {
  int id = 0;                       // element id: first_id, first_id + 1, ... in input order
  int node_a = 0, node_b = 0;       // indices into FrameModel::nodes
  int curve = 0;                    // index of the input curve
  int cross_section = -1;
  unsigned colour = 0;
  std::string name;
  double length = 0;
  FrV3 lx, ly, lz;                  // right-handed local axes: lx along the element (node_a to node_b), lx x ly = lz
};

struct FrameModel {
  bool ok = false;
  std::string error;
  std::vector<FrV3> nodes;
  std::vector<FrameBeam> beams;
  int dropped_segments = 0;         // segments whose two ends merged into one node
};

// Converts curves to beams. Points closer than or equal to `merge_tol` to an earlier node (the first node found, in creation order)
// become that node, so coincident ends of different curves are one node. A segment whose two ends fall into the same node is dropped
// (counted in dropped_segments). Local axes: lx = unit(b - a). Default lz = global Z with its lx component removed, normalised; for
// an element parallel to Z (the sine of the angle to Z below 1e-9) lz is the global X direction with its lx component removed.
// ly = lz x lx. A custom Z of a curve replaces the default (also projected perpendicular to lx and normalised). Refused (ok false,
// error names the curve): a curve with fewer than two points, a negative tolerance, or a custom Z that is zero or parallel to an element.
FrameModel LinesToBeams(const std::vector<BeamCurve>& curves, double merge_tol, int first_id = 0);

// A link between two beams that do not touch.
struct FrameLink {
  int beam_a = 0, beam_b = 0;       // indices into the beam list, beam_a < beam_b
  double ta = 0, tb = 0;            // parameter (0 at node_a, 1 at node_b) of the closest points
  FrV3 pa, pb;                      // the closest points
  double length = 0;                // distance between them
};
struct LinkOptions {
  double threshold = 0;             // a pair is linked when its shortest distance is below this (strictly), and above 0
  double max_link_length = 0;       // longer links are not made; 0 means no limit
  int max_per_beam = 0;             // a beam takes part in at most this many new links; 0 means no limit
};
// Pairs of beams whose shortest distance is above zero (beams that share a node or cross are connected already), in order of increasing shortest distance
// (ties by beam_a, then beam_b), each accepted when both beams still have room under max_per_beam. Shortest distance between two segments: the closed-form
// minimum over the two parameters clamped to [0, 1].
std::vector<FrameLink> ConnectNearbyBeams(const std::vector<FrV3>& nodes, const std::vector<FrameBeam>& beams, const LinkOptions& opt);

// Shell elements from a face mesh.
struct ShellFace {
  std::vector<int> v;               // 3 or 4 vertex indices
  int patch = 0;                    // patch id of the face
};
struct ShellPatch {
  int cross_section = -1;
  int material = -1;
};
struct ShellElement {
  int n0 = 0, n1 = 0, n2 = 0;       // node indices, same winding as the face
  int patch = 0;
  int cross_section = -1;
  int material = -1;
  bool bending = true;              // false for a membrane
  int face = 0;                     // index of the source face
};
struct ShellModel {
  bool ok = false;
  std::string error;
  std::vector<FrV3> nodes;
  std::vector<ShellElement> elements;
  int dropped_faces = 0;            // triangles that collapsed after merging
};
// A triangle is one element; a quad (v0 v1 v2 v3) is split along the diagonal v0 - v2 into (v0 v1 v2) and (v0 v2 v3). Vertices closer
// than or equal to merge_tol to an earlier node are merged (first node found wins). An element with two equal nodes is dropped (a quad
// that collapses to one triangle keeps the other half). Patch properties come from patches[face.patch] (out of range: cross section and
// material -1). membrane = true drops the bending stiffness of every element. Refused: a face with fewer than 3 or more than 4
// vertices, a vertex index out of range, a negative patch id or a negative tolerance.
ShellModel MeshToShells(const std::vector<FrV3>& vertices, const std::vector<ShellFace>& faces, const std::vector<ShellPatch>& patches,
                        double merge_tol, bool membrane);

}  // namespace dino8::kernel
