#pragma once

// Wave 27 mesh squad: half-edge adjacency and manifold validation of polygon meshes (any number of corners per face), Euler operators (edge collapse, face split,
// edge split) and Conway operators (dual, ambo, kis, truncate) on a FaceMesh. Headless logic only; nothing here changes its input unless a function takes a pointer.

#include <vector>

#include "dino8/kernel/mesh_sq24.h"
#include "dino8/kernel/types.h"

namespace dino8::kernel {

// ---- Manifold validation ----

enum class EdgeProblemKind {
  None,              // the value of a ProblemEdge that was not filled in
  MoreThanTwoFaces,  // the edge is used by three or more faces
  SameDirectionTwice // two faces walk the edge the same way (their orientations disagree)
};

// An edge (a < b) that a half-edge mesh cannot hold. `uses` is the number of face corners that walk it (in either direction).
struct ProblemEdge {
  int a = 0;
  int b = 0;
  int uses = 0;
  EdgeProblemKind kind = EdgeProblemKind::None;
};

struct ManifoldReport {
  std::vector<ProblemEdge> edges;       // problem edges sorted by (a, b); a three-face edge is reported as MoreThanTwoFaces even when two of the faces also disagree
  std::vector<int> pinched_vertices;    // vertices whose faces form more than one fan (they touch only at that vertex), ascending
  std::vector<int> degenerate_faces;    // faces that repeat a corner, ascending
  int boundary_edges = 0;               // edges with exactly one face (allowed)
  bool Manifold() const { return edges.empty() && pinched_vertices.empty() && degenerate_faces.empty(); }
};

// Checks whether the faces form an oriented 2-manifold with boundary: every edge is used by one face or by two faces that walk it in opposite directions, the faces at
// a vertex form one fan, and no face repeats a corner. Throws std::invalid_argument for a face with fewer than 3 corners or a vertex index out of range.
ManifoldReport ValidateManifold(const FaceMesh& mesh);

// ---- Half-edge structure ----

// A half-edge mesh built from a FaceMesh. Face f with corners c0..c(n-1) owns the n half-edges numbered first(f) .. first(f) + n - 1 in corner order, half-edge
// first(f) + i runs from corner i to corner i + 1 (wrapping). A half-edge's twin is the half-edge of the neighbouring face that runs the other way, or -1 on the boundary.
// Faces are counter-clockwise seen from outside, so the faces and neighbours around a vertex are listed counter-clockwise.
class HalfEdgeMesh {
 public:
  // Throws std::invalid_argument when ValidateManifold(mesh) is not Manifold() (the message names the first problem) or the face list is invalid.
  explicit HalfEdgeMesh(const FaceMesh& mesh);

  int VertexCount() const { return static_cast<int>(vertex_halfedge_.size()); }
  int FaceCount() const { return static_cast<int>(face_first_.size()); }
  int HalfedgeCount() const { return static_cast<int>(origin_.size()); }
  // Distinct undirected edges.
  int EdgeCount() const;
  int BoundaryEdgeCount() const;
  // V - E + F, counting only the vertices that a face uses.
  int EulerCharacteristic() const;

  // Half-edge accessors (throw std::out_of_range for a bad id).
  int Origin(int h) const;
  int Destination(int h) const { return Origin(Next(h)); }
  int Face(int h) const;
  int Next(int h) const;
  int Prev(int h) const;
  int Twin(int h) const;
  int FirstHalfedge(int face) const;

  // Corner ids of a face in face order.
  std::vector<int> FaceVertices(int face) const;
  // Faces that share an edge with `face`, in the order of the face's edges (a boundary edge contributes nothing).
  std::vector<int> FaceNeighbours(int face) const;
  // Faces around a vertex, counter-clockwise; for a boundary vertex from the face that starts at the boundary to the one that ends at it.
  std::vector<int> VertexFaces(int vertex) const;
  // Neighbouring vertices counter-clockwise. For an interior vertex the list starts at the neighbour on the lowest-numbered outgoing half-edge; for a boundary
  // vertex it runs from the end of the outgoing boundary edge to the start of the incoming one.
  std::vector<int> VertexNeighbours(int vertex) const;
  // The number of edges at the vertex (0 when no face uses it).
  int Valence(int vertex) const;
  bool IsBoundaryVertex(int vertex) const;

 private:
  std::vector<int> origin_, face_of_, next_, prev_, twin_;
  std::vector<int> face_first_;
  std::vector<int> vertex_halfedge_;  // an outgoing half-edge (the boundary one for a boundary vertex), -1 for an unused vertex
  int boundary_halfedges_ = 0;
};

// ---- Euler operators ----

// Collapses the edge a-b: vertex b is merged into a, which moves to the midpoint of the two. Every face loses its corner b (a face that has both a and b loses one
// corner, a triangle with both disappears) and the other faces that used b now use a. Returns false and changes nothing when a and b are equal, out of range or not
// joined by an edge, when a vertex other than the two ends of the edge's faces is adjacent to both a and b (the link condition: collapsing would pinch the surface),
// when the result would not be a manifold (for instance an interior edge between two boundary vertices, which would pinch the surface) or would have two faces on the same
// vertices. Vertex ids do not change; b is left unused.
bool CollapseEdge(FaceMesh* mesh, int a, int b);

// Splits `face` along the chord between its corners `corner_i` and `corner_j` (positions in the face's corner list): the face slot keeps the corners corner_i .. corner_j
// (in order, wrapping) and a new face appended at the end gets corner_j .. corner_i. Returns false and changes nothing for a bad face, equal corners, or a chord whose two
// vertices are already joined by an edge somewhere in the mesh (which includes adjacent corners: their edge is the face's own).
bool SplitFace(FaceMesh* mesh, int face, int corner_i, int corner_j);

// Inserts a new vertex at a + t (b - a) on the edge a-b into every face that uses the edge (so each of them gains one corner) and returns its id (the old vertex count).
// Returns -1 and changes nothing when the edge does not exist, a or b is out of range or equal, or t is not strictly between 0 and 1.
int SplitEdge(FaceMesh* mesh, int a, int b, double t = 0.5);

// ---- Conway operators ----
// All four need a manifold mesh (HalfEdgeMesh throws std::invalid_argument otherwise). Faces of the result are counter-clockwise like the input's. A boundary of the input is kept
// as a boundary where noted.

// Dual: one vertex at the mean of the corners of every face; one face for every interior vertex of the input, through the new vertices of the faces around it
// (counter-clockwise). Boundary vertices give no face. A closed mesh of V, E, F gives F, E, V. Vertex ids of the result are the input's face ids.
FaceMesh ConwayDual(const FaceMesh& mesh);

// Ambo (rectify): one vertex at the midpoint of every edge; a face for every input face (through the midpoints of its edges, same corner count) and a face for every
// interior vertex (through the midpoints of its edges, counter-clockwise). A closed mesh gives E vertices, 2E edges' worth... precisely V' = E, F' = V + F,
// E' = 2 E. Vertex ids of the result are the input's edge ids: edges numbered in order of first appearance walking the faces in order and the corners of each face in order.
FaceMesh ConwayAmbo(const FaceMesh& mesh);

// Kis: every face of at least `min_sides` corners (3 by default) is replaced by one triangle per edge, (corner i, corner i + 1, apex), where the apex is the mean of the
// face's corners moved `height` along the face's unit normal (the Newell normal; a negative height digs in). Other faces stay. The old vertices keep their ids, the apexes
// follow in face order. Throws std::invalid_argument for a height that is not finite or min_sides below 3.
FaceMesh ConwayKis(const FaceMesh& mesh, double height = 0.0, int min_sides = 3);

// Truncate: every corner is cut off at the fraction `t` of each edge. Each directed edge u -> w gets the vertex u + t (w - u) (so an edge gets two), the corner at u becomes a
// face through its new vertices (counter-clockwise; none for a boundary vertex) and each input face with n sides becomes a face with 2n sides. A closed mesh gives V' = 2 E,
// E' = 3 E, F' = V + F. Vertex ids: for the edge numbering of ConwayAmbo, edge e between its first-seen end u and the other end w gets 2 e (the vertex near u) and 2 e + 1
// (the vertex near w). Throws std::invalid_argument unless 0 < t < 0.5.
FaceMesh ConwayTruncate(const FaceMesh& mesh, double t = 1.0 / 3.0);

}  // namespace dino8::kernel
