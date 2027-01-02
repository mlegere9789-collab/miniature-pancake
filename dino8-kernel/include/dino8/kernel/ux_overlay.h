#pragma once

// The data the mesh overlays of the viewport draw (namespace dino8::kernel::ux), computed from plain polygon data and written from the geometry of
// each overlay:
//  * EdgeLengthLabels: one label per edge, with its length;
//  * NormalLines: a short line from each face (or vertex) along its normal;
//  * FaceAngles: the angle of every corner of every face;
//  * SharpEdges: the edges where two faces meet at a sharp angle;
//  * FaceDistortion: how far each face is from flat.
// A polygon mesh is a list of points and a list of faces, each face a list of at least 3 point indices in order around the face. Nothing here changes the mesh.

#include <optional>
#include <string>
#include <vector>

#include "dino8/kernel/types.h"

namespace dino8::kernel::ux {

struct OverlayMesh {
  std::vector<Point3d> vertices;
  std::vector<std::vector<int>> faces;
};

// True when every point is finite, every face has at least 3 indices and every index names a point. Every function below returns nullopt for a mesh
// that is not valid (and for the other refusals named at each one).
bool IsValidOverlayMesh(const OverlayMesh& m);

struct EdgeLabel {
  int a = 0, b = 0;      // the point indices, a < b
  Point3d at;            // the middle of the edge
  double length = 0;     // the length of the edge times `scale`
  std::string text;      // the length with `decimals` digits after the point
};
// One label per distinct edge (an edge shared by two faces once; the edge a-b and b-a are the same edge), sorted by (a, b). `scale` converts the length to the
// unit shown (above 0, finite); `decimals` is 0 to 8. Nullopt for a scale or decimals outside those.
std::optional<std::vector<EdgeLabel>> EdgeLengthLabels(const OverlayMesh& m, double scale, int decimals);

enum class NormalKind { Face, Vertex };
struct NormalLine {
  int source = 0;        // face index (Face) or point index (Vertex)
  Point3d from, to;      // `to` is `from` plus the unit normal times the length asked for
};
// Face: from the average of the face's points, along the face normal (the Newell normal of the polygon, counter-clockwise faces point towards the viewer);
// a face with no area gets no line. Vertex: from the point, along the sum of the Newell vectors (area weighted) of the faces that use it, made unit length; a point
// whose sum is zero or that no face uses gets no line. Lines come in index order. Nullopt for a length that is not above 0 or not finite.
std::optional<std::vector<NormalLine>> NormalLines(const OverlayMesh& m, NormalKind kind, double length);

// For each face, the angle in degrees at each of its corners, in the order of the face's points: the angle between the two edges that meet there, 0 to 180
// (a corner with a zero-length edge is 0).
std::optional<std::vector<std::vector<double>>> FaceAngles(const OverlayMesh& m);

struct SharpEdge {
  int a = 0, b = 0;      // a < b
  double angle = 0;      // degrees between the two face normals: 0 for two faces in one plane, 90 for a cube edge
};
// The edges used by exactly two faces whose normals differ by strictly more than `threshold_degrees` (0 to 180). The two faces may be wound either way round
// (an edge that both traverse in the same direction has one normal turned over first). An edge of a face with no area is never sharp. Sorted by (a, b).
// Nullopt for a threshold outside 0 to 180.
std::optional<std::vector<SharpEdge>> SharpEdges(const OverlayMesh& m, double threshold_degrees);

struct FaceDistortionResult {
  int face = 0;
  double degrees = 0;    // the largest angle between the normals of the triangles of the face
  bool distorted = false;   // degrees above the threshold
};
// Every face is split into the fan of triangles from its first point; its distortion is the largest angle between the normals of two of those triangles
// (0 for a triangle). A triangle of the fan with no area is left out. A face is marked distorted when the angle is strictly above `threshold_degrees` (0 to 180).
// One entry per face in order. Nullopt for a threshold outside 0 to 180.
std::optional<std::vector<FaceDistortionResult>> FaceDistortion(const OverlayMesh& m, double threshold_degrees);

}  // namespace dino8::kernel::ux
