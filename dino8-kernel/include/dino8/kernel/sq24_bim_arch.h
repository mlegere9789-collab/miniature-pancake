#pragma once

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel {

// Building-model logic over plain numbers: rooms and stories with multipliers (and the split of the end stories), railing pattern
// distribution along segments, zones that follow their walls only on request, and the solid check of closed face meshes.

// ---------------------------------------------------------------------------------------------------------------------------
// Rooms and stories
struct P2 {
  double x = 0, y = 0;
};
struct Room2D {
  std::string name;
  std::vector<P2> floor;            // floor polygon, either direction
  double height = 0;                // floor-to-ceiling height
};
struct RoomProps {
  bool ok = false;
  std::string error;
  double area = 0, perimeter = 0, volume = 0;
};
// area by the shoelace formula, perimeter, volume = area x height. Refused: fewer than 3 vertices, zero area, height <= 0.
RoomProps ComputeRoom(const Room2D& r);

struct Story {
  std::string name;
  std::vector<Room2D> rooms;
  double floor_to_floor = 0;        // 0: the tallest room's height
  int multiplier = 1;               // the number of identical floors this story stands for
  bool ground_contact = false;      // its floor touches the ground
  bool roof_exposed = false;        // its ceiling is an exposed roof
};
struct StoryProps {
  bool ok = false;
  std::string error;
  double floor_area = 0;            // of one floor
  double volume = 0;                // of one floor
  double floor_to_floor = 0;        // as used
  double total_area = 0;            // x multiplier
  double total_volume = 0;
  double total_height = 0;          // floor_to_floor x multiplier
};
// Refused: no rooms, a bad room, multiplier < 1, a floor-to-floor height below the tallest room, a negative floor-to-floor height.
StoryProps ComputeStory(const Story& s);

struct BuildingProps {
  bool ok = false;
  std::string error;
  double total_area = 0, total_volume = 0, total_height = 0;
  std::vector<double> base_elevation;   // of the lowest floor of each story, from base 0 upwards
};
BuildingProps ComputeBuilding(const std::vector<Story>& stories);

// The bottom story gets its own story with multiplier 1 and ground contact, the top story its own with multiplier 1 and an exposed roof. A story with
// multiplier m > 1 at an end gives that end floor plus the remaining story with multiplier m - 1 (nothing remains when m = 1 ... m = 2 leaves
// one bottom and one top floor). The single story of a building with multiplier m gives bottom (1), middle (m - 2, left out when 0) and top (1);
// with multiplier 1 it is both: ground contact and exposed roof. Total area, volume and height are unchanged. Stories are named "<name>_bottom",
// "<name>_middle" and "<name>_top"; a story that is not split keeps its name. Empty result for an empty building or a bad multiplier.
std::vector<Story> SplitEndStories(const std::vector<Story>& stories);

// ---------------------------------------------------------------------------------------------------------------------------
// Railing pattern distribution along a run of segments.
enum class RailMode { FixedLength, FixedDivisions, Stretch };
struct RailSegment {
  double length = 0;
  int patterns = 0;                 // whole pattern repeats on the segment
  double pattern_length = 0;        // length of one repeat as used
  double remainder = 0;             // length left at the end that no whole pattern fills (FixedLength only)
  std::vector<double> inner_posts;  // distance of every inner post from the segment start, increasing, strictly between 0 and length
};
struct RailLayout {
  bool ok = false;
  std::string error;
  std::vector<RailSegment> segments;
};
// FixedLength: whole patterns of `pattern` from the start; posts at every multiple of the pattern length strictly inside the segment; the rest
// of the segment is the remainder. With `continue_across_nodes` the pattern phase runs on from the end of the previous segment (posts where the
// distance along the whole run is a multiple of the pattern). FixedDivisions: `divisions` equal repeats per segment. Stretch: n = max(1,
// floor(length / pattern + 0.5)) equal repeats, each stretched to length / n. Refused: a segment length <= 0, pattern <= 0 (FixedLength and Stretch),
// divisions < 1 (FixedDivisions), no segments. Continuity applies to FixedLength only.
RailLayout LayOutRailing(const std::vector<double>& segment_lengths, RailMode mode, double pattern, int divisions, bool continue_across_nodes);

// ---------------------------------------------------------------------------------------------------------------------------
// Zones. A wall is a centre line with a thickness. An automatic zone is bounded by the inner faces of a closed chain of walls (each wall
// shifted by half its thickness towards the inside of the loop; neighbouring faces meet where they intersect); a manual zone keeps the polygon
// that was drawn.
struct Wall {
  P2 a, b;
  double thickness = 0;
};
struct Zone {
  std::string name;
  bool automatic = false;
  std::vector<int> walls;           // automatic: the closed chain of wall indices, in order, wall i meeting wall i + 1 (and the last the first)
  std::vector<P2> boundary;         // current boundary
  double area = 0;                  // current area (of `boundary`)
};
// Boundary polygon of a closed chain of walls (corner i is where wall i meets wall i + 1); false when a wall index is out of range, there are fewer than 3 walls, a wall has zero length or two
// neighbouring walls are parallel.
bool WallLoopBoundary(const std::vector<Wall>& walls, const std::vector<int>& chain, std::vector<P2>& out);
// Zone created inside a closed wall chain: boundary and area computed now.
bool MakeAutomaticZone(const std::string& name, const std::vector<Wall>& walls, const std::vector<int>& chain, Zone& out);
Zone MakeManualZone(const std::string& name, const std::vector<P2>& polygon);
struct ZoneUpdate {
  int updated = 0;
  int manual = 0;                   // zones that cannot be updated because they were drawn by hand
  int failed = 0;                   // automatic zones whose wall chain no longer closes
  std::vector<int> updated_index, manual_index, failed_index;
};
// Recomputes boundary and area of every automatic zone from the current walls; manual zones are reported and untouched; a failing automatic zone
// keeps its old boundary and area.
ZoneUpdate UpdateZones(std::vector<Zone>& zones, const std::vector<Wall>& walls);
double PolygonArea(const std::vector<P2>& p);   // absolute shoelace area

// ---------------------------------------------------------------------------------------------------------------------------
// Solid check of a closed face mesh (a morph).
struct MorphMesh {
  std::vector<std::array<double, 3>> vertices;
  std::vector<std::vector<int>> faces;   // each face a polygon of at least 3 vertex indices
};
struct SolidReport {
  bool valid_input = false;
  bool solid = false;               // every edge is shared by exactly two faces
  int edge_count = 0;
  std::vector<std::pair<int, int>> offending_edges;   // (low, high) vertex indices of edges used by a number of faces other than two
  std::vector<int> offending_face_counts;             // how many faces use each offending edge
};
SolidReport CheckSolid(const MorphMesh& m);
// Volume as the absolute value of the divergence-theorem sum over the polygons (each fanned from its first vertex); 0 for a mesh that is not solid.
double MorphVolume(const MorphMesh& m);
// Adds a cap face to every closed loop of free edges (edges used by exactly one face). Returns false, leaving the mesh unchanged, when an edge is used by
// more than two faces or the free edges do not form simple closed loops. The cap runs against the direction in which the loop's edges are used.
bool Solidify(MorphMesh& m);

}  // namespace dino8::kernel
