// SQ24 bim: structural analysis-model building (include/dino8/kernel/sq24_bim_frame.h, src/sq24_bim_frame.cpp):
//   D8-GH-KARAMBA-5701 lines / polylines to beam elements (node merging, ids, cross sections, colours, custom local Z),
//   D8-GH-KARAMBA-5762 links between nearby unconnected beams (distance threshold, link length cap, per-beam cap),
//   D8-GH-KARAMBA-5703 triangle / quad mesh to shell elements (quad split, node merging, patch properties, membrane).
// Expected values are 3-4-5 style closed forms, hand-derived right-handed axis triples and hand-numbered node lists, written in
// the comments before the checks; nothing is taken from the code's output.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/sq24_bim_frame.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool V(const FrV3& a, double x, double y, double z, double tol = 1e-12) { return Near(a.x, x, tol) && Near(a.y, y, tol) && Near(a.z, z, tol); }

BeamCurve Curve(std::vector<FrV3> pts, int cs, unsigned colour, const char* name) {
  BeamCurve c;
  c.points = std::move(pts);
  c.cross_section = cs;
  c.colour = colour;
  c.name = name;
  return c;
}

// D8-GH-KARAMBA-5701 (lines and polylines; splines are a separate open row). Clauses: one element per consecutive point pair; ends
// within the tolerance (inclusive) merge into the first node found, which keeps its own position; ids count up from first_id in
// input order; cross section, colour and name of the curve go to its elements; lengths; right-handed local axes with the default Z
// (global Z, or global X for an element parallel to Z) and a custom Z projected perpendicular to the element; refusals.
// Curve 1: line (0,0,0)-(4,0,0). Curve 2: polyline (4,0.001,0) -> (4,3,0) -> (4,3,3). With tolerance 0.01 the start of curve 2 joins
// node 1 (4,0,0): 4 nodes, 3 beams, ids 100..102, pairs (0,1) (1,2) (2,3), lengths 4, 3, 3. With tolerance 0.0005 it does not: 5 nodes,
// the second beam runs from the extra node (4,0.001,0) to (4,3,0): length 2.999.
// Axes (lx; lz; ly = lz x lx): along +X: lz (0,0,1), ly (0,1,0). Along +Y: lz (0,0,1), ly = (0,0,1)x(0,1,0) = (-1,0,0). Along +Z (vertical):
// lz = global X (1,0,0), ly = (1,0,0)x(0,0,1) = (0,-1,0). Along -Z: lz (1,0,0), ly = (1,0,0)x(0,0,-1) = (0,1,0). Slope (3,0,4)/5: lx
// (0.6,0,0.8), lz = (Z - 0.8 lx)/0.6 = (-0.8,0,0.6), ly = (0,1,0).
D8_EXTRA_TEST(Sq24FrameLinesToBeamsMergeAndIds) {
  std::vector<BeamCurve> cs = {Curve({{0, 0, 0}, {4, 0, 0}}, 2, 0xFF0000u, "beam"), Curve({{4, 0.001, 0}, {4, 3, 0}, {4, 3, 3}}, 5, 0x00FF00u, "col")};
  const FrameModel m = LinesToBeams(cs, 0.01, 100);
  d8test::Check(m.ok && m.nodes.size() == 4 && m.beams.size() == 3 && m.dropped_segments == 0, "beams: ends within 0.01 merge: 4 nodes, 3 beams");
  d8test::Check(m.beams.size() == 3 && m.beams[0].id == 100 && m.beams[1].id == 101 && m.beams[2].id == 102 && m.beams[0].curve == 0 && m.beams[1].curve == 1 && m.beams[2].curve == 1, "beams: ids count up from 100 in input order, one per consecutive point pair");
  d8test::Check(m.beams.size() == 3 && m.beams[0].node_a == 0 && m.beams[0].node_b == 1 && m.beams[1].node_a == 1 && m.beams[1].node_b == 2 && m.beams[2].node_a == 2 && m.beams[2].node_b == 3, "beams: node pairs (0,1) (1,2) (2,3)");
  d8test::Check(m.nodes.size() == 4 && V(m.nodes[1], 4, 0, 0) && V(m.nodes[2], 4, 3, 0) && V(m.nodes[3], 4, 3, 3), "beams: a merged node keeps the position of the first point found (4,0,0), not the later (4,0.001,0)");
  d8test::Check(m.beams.size() == 3 && Near(m.beams[0].length, 4.0) && Near(m.beams[1].length, 3.0) && Near(m.beams[2].length, 3.0), "beams: lengths 4, 3, 3");
  d8test::Check(m.beams.size() == 3 && m.beams[0].cross_section == 2 && m.beams[1].cross_section == 5 && m.beams[2].cross_section == 5 && m.beams[0].colour == 0xFF0000u && m.beams[1].colour == 0x00FF00u && m.beams[2].colour == 0x00FF00u && m.beams[0].name == "beam" && m.beams[2].name == "col", "beams: cross section, colour and name of the curve go to its elements");
  const FrameModel f = LinesToBeams(cs, 0.0005, 0);
  d8test::Check(f.ok && f.nodes.size() == 5 && f.beams.size() == 3 && f.beams[0].id == 0 && f.beams[2].id == 2 && Near(f.beams[1].length, 2.999, 1e-12), "beams: below the 0.001 gap nothing merges: 5 nodes, ids from 0, the second beam is 2.999 long");
  // inclusive boundary: (0,0,0) and (3,4,0) are exactly 5 apart
  const std::vector<BeamCurve> pair = {Curve({{0, 0, 0}, {3, 4, 0}}, -1, 0x808080u, "")};
  const FrameModel at = LinesToBeams(pair, 5.0);
  const FrameModel under = LinesToBeams(pair, 4.999999);
  d8test::Check(at.ok && at.beams.empty() && at.nodes.size() == 1 && at.dropped_segments == 1, "beams: a segment whose ends are exactly the tolerance apart collapses to one node and is dropped");
  d8test::Check(under.ok && under.beams.size() == 1 && under.nodes.size() == 2 && under.dropped_segments == 0 && Near(under.beams[0].length, 5.0) && under.beams[0].cross_section == -1 && under.beams[0].colour == 0x808080u, "beams: just below the tolerance the beam stays (length 5, defaults -1 and grey)");
  // repeated point inside a polyline is a zero-length segment: dropped, the rest stays
  const FrameModel rep = LinesToBeams({Curve({{0, 0, 0}, {1, 0, 0}, {1, 0, 0}, {1, 2, 0}}, 1, 1u, "r")}, 0.0, 7);
  d8test::Check(rep.ok && rep.beams.size() == 2 && rep.dropped_segments == 1 && rep.beams[0].id == 7 && rep.beams[1].id == 8 && Near(rep.beams[1].length, 2.0), "beams: a repeated point makes a zero-length segment that is dropped without using up an id");
}

D8_EXTRA_TEST(Sq24FrameBeamLocalAxesAndCustomZ) {
  const FrameModel x = LinesToBeams({Curve({{0, 0, 0}, {4, 0, 0}}, 0, 0, "")}, 0);
  d8test::Check(x.ok && V(x.beams[0].lx, 1, 0, 0) && V(x.beams[0].lz, 0, 0, 1) && V(x.beams[0].ly, 0, 1, 0), "axes: along +X: lz = Z, ly = +Y");
  const FrameModel y = LinesToBeams({Curve({{0, 0, 0}, {0, 3, 0}}, 0, 0, "")}, 0);
  d8test::Check(y.ok && V(y.beams[0].lx, 0, 1, 0) && V(y.beams[0].lz, 0, 0, 1) && V(y.beams[0].ly, -1, 0, 0), "axes: along +Y: lz = Z, ly = -X");
  const FrameModel up = LinesToBeams({Curve({{0, 0, 0}, {0, 0, 3}}, 0, 0, "")}, 0);
  d8test::Check(up.ok && V(up.beams[0].lx, 0, 0, 1) && V(up.beams[0].lz, 1, 0, 0) && V(up.beams[0].ly, 0, -1, 0), "axes: a column going up has lz = global X and ly = -Y");
  const FrameModel down = LinesToBeams({Curve({{0, 0, 3}, {0, 0, 0}}, 0, 0, "")}, 0);
  d8test::Check(down.ok && V(down.beams[0].lx, 0, 0, -1) && V(down.beams[0].lz, 1, 0, 0) && V(down.beams[0].ly, 0, 1, 0), "axes: a column going down has lz = global X and ly = +Y");
  const FrameModel sl = LinesToBeams({Curve({{0, 0, 0}, {3, 0, 4}}, 0, 0, "")}, 0);
  d8test::Check(sl.ok && V(sl.beams[0].lx, 0.6, 0, 0.8) && V(sl.beams[0].lz, -0.8, 0, 0.6) && V(sl.beams[0].ly, 0, 1, 0), "axes: slope 3-4-5: lz = (-0.8, 0, 0.6)");
  // custom Z: along +X with (0,1,0): lz = (0,1,0), ly = lz x lx = (0,1,0)x(1,0,0) = (0,0,-1); with (5,0,2) the x component is removed: lz = (0,0,1)
  BeamCurve c1 = Curve({{0, 0, 0}, {4, 0, 0}}, 0, 0, "");
  c1.has_custom_z = true;
  c1.custom_z = {0, 2, 0};
  const FrameModel a = LinesToBeams({c1}, 0);
  d8test::Check(a.ok && V(a.beams[0].lz, 0, 1, 0) && V(a.beams[0].ly, 0, 0, -1), "axes: a custom Z of (0,2,0) along X gives lz = (0,1,0), ly = (0,0,-1)");
  c1.custom_z = {5, 0, 2};
  const FrameModel b = LinesToBeams({c1}, 0);
  d8test::Check(b.ok && V(b.beams[0].lz, 0, 0, 1) && V(b.beams[0].ly, 0, 1, 0), "axes: the custom Z loses its component along the element: (5,0,2) acts as (0,0,1)");
  // the custom Z of the curve applies to every element of a polyline: second element along +Y, custom (1,1,0) -> (1,0,0)
  BeamCurve c2 = Curve({{0, 0, 0}, {4, 0, 0}, {4, 5, 0}}, 0, 0, "");
  c2.has_custom_z = true;
  c2.custom_z = {1, 1, 0};
  const FrameModel p = LinesToBeams({c2}, 0);
  d8test::Check(p.ok && p.beams.size() == 2 && V(p.beams[0].lz, 0, 1, 0) && V(p.beams[1].lz, 1, 0, 0) && V(p.beams[1].ly, 0, 0, -1) == false && V(p.beams[1].ly, 0, 0, 1), "axes: a polyline's custom Z is projected for each element (first (0,1,0), second (1,0,0), ly = (1,0,0)x(0,1,0) = (0,0,1))");
  // refusals (negative controls): custom Z parallel to the element, zero custom Z, a one-point curve, a negative tolerance
  c1.custom_z = {-3, 0, 0};
  const FrameModel par = LinesToBeams({c1}, 0);
  c1.custom_z = {0, 0, 0};
  const FrameModel zero = LinesToBeams({c1}, 0);
  d8test::Check(!par.ok && !par.error.empty() && par.beams.empty() && !zero.ok && zero.beams.empty(), "axes: a custom Z parallel to the element, or zero, is refused");
  const FrameModel one = LinesToBeams({Curve({{0, 0, 0}, {1, 0, 0}}, 0, 0, ""), Curve({{0, 0, 0}}, 0, 0, "")}, 0);
  d8test::Check(!one.ok && one.error.find("curve 1") != std::string::npos && one.beams.empty() && one.nodes.empty(), "beams: a curve with one point is refused and the error names curve 1");
  d8test::Check(!LinesToBeams({Curve({{0, 0, 0}, {1, 0, 0}}, 0, 0, "")}, -0.1).ok, "beams: a negative tolerance is refused");
}

FrameBeam MkBeam(int a, int b) {
  FrameBeam f;
  f.node_a = a;
  f.node_b = b;
  return f;
}

// D8-GH-KARAMBA-5762. Beams (nodes in the list): b0 (0,0,0)-(10,0,0); b1 (4,-3,2)-(4,3,2); b2 (13,0,1)-(13,5,1); b3 (6,-4,-1)-(6,-8,-1).
// Shortest distances: b0-b1 2 (closest points (4,0,0) and (4,0,2): t 0.4 and 0.5); b0-b2 sqrt(10) = 3.1622777 (end (10,0,0) to (13,0,1));
// b1-b3 sqrt(14) = 3.7416574 (ends (4,-3,2) and (6,-4,-1)); b0-b3 sqrt(17) = 4.1231056 (point (6,0,0) at t 0.6 to the end (6,-4,-1)); b1-b2 and
// b2-b3 are over 9 apart.
D8_EXTRA_TEST(Sq24FrameConnectNearbyBeams) {
  const std::vector<FrV3> nodes = {{0, 0, 0}, {10, 0, 0}, {4, -3, 2}, {4, 3, 2}, {13, 0, 1}, {13, 5, 1}, {6, -4, -1}, {6, -8, -1}};
  const std::vector<FrameBeam> beams = {MkBeam(0, 1), MkBeam(2, 3), MkBeam(4, 5), MkBeam(6, 7)};
  LinkOptions o;
  o.threshold = 5.0;
  const std::vector<FrameLink> all = ConnectNearbyBeams(nodes, beams, o);
  d8test::Check(all.size() == 4, "links: threshold 5 links four pairs");
  if (all.size() == 4) {
    d8test::Check(all[0].beam_a == 0 && all[0].beam_b == 1 && Near(all[0].length, 2.0) && Near(all[0].ta, 0.4) && Near(all[0].tb, 0.5) && V(all[0].pa, 4, 0, 0) && V(all[0].pb, 4, 0, 2), "links: b0-b1 at distance 2, closest points (4,0,0) and (4,0,2), parameters 0.4 and 0.5");
    d8test::Check(all[1].beam_a == 0 && all[1].beam_b == 2 && Near(all[1].length, std::sqrt(10.0)) && Near(all[1].ta, 1.0) && Near(all[1].tb, 0.0), "links: b0-b2 joins the end of b0 to the start of b2 (sqrt 10)");
    d8test::Check(all[2].beam_a == 1 && all[2].beam_b == 3 && Near(all[2].length, std::sqrt(14.0)) && Near(all[2].ta, 0.0) && Near(all[2].tb, 0.0), "links: b1-b3 joins the two start nodes (sqrt 14), after b0-b2 (order of increasing distance)");
    d8test::Check(all[3].beam_a == 0 && all[3].beam_b == 3 && Near(all[3].length, std::sqrt(17.0)) && Near(all[3].ta, 0.6) && Near(all[3].tb, 0.0) && V(all[3].pa, 6, 0, 0), "links: b0-b3 joins (6,0,0) to the end (6,-4,-1) (sqrt 17)");
  }
  // threshold is strict: exactly 2 gives no link for b0-b1; a hair above gives one
  o.threshold = 2.0;
  d8test::Check(ConnectNearbyBeams(nodes, beams, o).empty(), "links: a distance equal to the threshold is not below it");
  o.threshold = 2.0000001;
  const std::vector<FrameLink> one = ConnectNearbyBeams(nodes, beams, o);
  d8test::Check(one.size() == 1 && one[0].beam_a == 0 && one[0].beam_b == 1, "links: just above 2 only b0-b1 qualifies");
  // link length cap: longer than 3.2 is dropped: b0-b1 (2) and b0-b2 (3.162) remain
  o.threshold = 5.0;
  o.max_link_length = 3.2;
  const std::vector<FrameLink> capped = ConnectNearbyBeams(nodes, beams, o);
  d8test::Check(capped.size() == 2 && capped[0].beam_b == 1 && capped[1].beam_b == 2, "links: a link length cap of 3.2 keeps the two shortest links");
  o.max_link_length = std::sqrt(10.0);
  d8test::Check(ConnectNearbyBeams(nodes, beams, o).size() == 2, "links: a link exactly as long as the cap is allowed");
  // per-beam cap: 1 -> only b0-b1 (b0 and b1 used up, which also blocks b0-b2, b1-b3 and b0-b3); 2 -> b0-b1, b0-b2, b1-b3 (b0-b3 blocked: b0 has two)
  o.max_link_length = 0;
  o.max_per_beam = 1;
  const std::vector<FrameLink> m1 = ConnectNearbyBeams(nodes, beams, o);
  d8test::Check(m1.size() == 1 && m1[0].beam_b == 1, "links: at most one new link per beam leaves only the nearest pair");
  o.max_per_beam = 2;
  const std::vector<FrameLink> m2 = ConnectNearbyBeams(nodes, beams, o);
  d8test::Check(m2.size() == 3 && m2[0].beam_b == 1 && m2[1].beam_b == 2 && m2[2].beam_a == 1 && m2[2].beam_b == 3, "links: at most two per beam gives b0-b1, b0-b2, b1-b3");
}

// Pairs that must not be linked: beams sharing a node (an L shape, distance 0), beams that cross without a shared node (distance 0), and
// parallel beams, which are linked at their constant distance 0.5 (also when they overlap only partly).
D8_EXTRA_TEST(Sq24FrameConnectNearbyExclusions) {
  LinkOptions o;
  o.threshold = 5.0;
  const std::vector<FrV3> l_nodes = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}};
  d8test::Check(ConnectNearbyBeams(l_nodes, {MkBeam(0, 1), MkBeam(1, 2)}, o).empty(), "links: beams that share a node are already connected");
  const std::vector<FrV3> x_nodes = {{-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 1, 0}};
  d8test::Check(ConnectNearbyBeams(x_nodes, {MkBeam(0, 1), MkBeam(2, 3)}, o).empty(), "links: crossing beams (distance 0) get no zero-length link");
  const std::vector<FrV3> p_nodes = {{0, 0, 0}, {10, 0, 0}, {-5, 0.5, 0}, {3, 0.5, 0}};
  const std::vector<FrameLink> par = ConnectNearbyBeams(p_nodes, {MkBeam(0, 1), MkBeam(2, 3)}, o);
  d8test::Check(par.size() == 1 && Near(par[0].length, 0.5) && std::fabs(par[0].pa.y) < 1e-12 && Near(par[0].pb.y, 0.5), "links: partly overlapping parallel beams are linked at distance 0.5");
  const std::vector<FrV3> r_nodes = {{0, 0, 0}, {10, 0, 0}, {10, 0.5, 0}, {0, 0.5, 0}};
  const std::vector<FrameLink> anti = ConnectNearbyBeams(r_nodes, {MkBeam(0, 1), MkBeam(2, 3)}, o);
  d8test::Check(anti.size() == 1 && Near(anti[0].length, 0.5), "links: anti-parallel beams are linked at distance 0.5");
  o.threshold = 0.5;
  d8test::Check(ConnectNearbyBeams(p_nodes, {MkBeam(0, 1), MkBeam(2, 3)}, o).empty() && ConnectNearbyBeams(p_nodes, {MkBeam(0, 1), MkBeam(2, 3)}, LinkOptions{}).empty(), "links: parallel beams at exactly the threshold, or the default zero threshold, give no link");
  // a single beam, or an empty list, gives nothing
  o.threshold = 5.0;
  d8test::Check(ConnectNearbyBeams(p_nodes, {MkBeam(0, 1)}, o).empty() && ConnectNearbyBeams(p_nodes, {}, o).empty(), "links: fewer than two beams give no links");
}

// D8-GH-KARAMBA-5703. A 2 x 2 grid of unit quads written as four separate quads of four vertices each (16 vertices), cell order (0,0) (1,0) (0,1)
// (1,1), vertices counter-clockwise from the lower left. Merged nodes are numbered by first appearance: cell (0,0): 0 1 2 3; cell (1,0): 1 4 5 2;
// cell (0,1): 3 2 6 7; cell (1,1): 2 5 8 6. Each quad (v0 v1 v2 v3) gives (v0 v1 v2) and (v0 v2 v3): face 0 (0,1,2) (0,2,3); face 1 (1,4,5)
// (1,5,2); face 2 (3,2,6) (3,6,7); face 3 (2,5,8) (2,8,6). Patches: faces 0, 1 patch 0 (cross section 3, material 7); faces 2, 3 patch 1 (4, 8).
D8_EXTRA_TEST(Sq24FrameMeshToShells) {
  std::vector<FrV3> vs;
  std::vector<ShellFace> faces;
  const int cell[4][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
  for (int k = 0; k < 4; ++k) {
    const double x0 = cell[k][0], y0 = cell[k][1];
    const double jitter = (k % 2) ? 0.0001 : 0.0;  // the duplicated vertices of odd cells are 1e-4 off
    vs.push_back({x0 + jitter, y0, 0});
    vs.push_back({x0 + 1, y0 + jitter, 0});
    vs.push_back({x0 + 1 + jitter, y0 + 1, 0});
    vs.push_back({x0, y0 + 1 - jitter, 0});
    ShellFace f;
    f.v = {4 * k, 4 * k + 1, 4 * k + 2, 4 * k + 3};
    f.patch = k / 2;
    faces.push_back(f);
  }
  const std::vector<ShellPatch> patches = {{3, 7}, {4, 8}};
  const ShellModel m = MeshToShells(vs, faces, patches, 1e-3, false);
  const int expect[8][3] = {{0, 1, 2}, {0, 2, 3}, {1, 4, 5}, {1, 5, 2}, {3, 2, 6}, {3, 6, 7}, {2, 5, 8}, {2, 8, 6}};
  d8test::Check(m.ok && m.nodes.size() == 9 && m.elements.size() == 8 && m.dropped_faces == 0, "shells: four quads sharing edges merge to 9 nodes and give 8 triangles");
  bool same = m.elements.size() == 8;
  for (size_t i = 0; same && i < 8; ++i) same = m.elements[i].n0 == expect[i][0] && m.elements[i].n1 == expect[i][1] && m.elements[i].n2 == expect[i][2] && m.elements[i].face == static_cast<int>(i / 2);
  d8test::Check(same, "shells: each quad is split along v0-v2 into (v0 v1 v2) and (v0 v2 v3) with the merged node numbers");
  bool props = m.elements.size() == 8;
  for (size_t i = 0; props && i < 8; ++i) {
    const bool first = i < 4;
    props = m.elements[i].patch == (first ? 0 : 1) && m.elements[i].cross_section == (first ? 3 : 4) && m.elements[i].material == (first ? 7 : 8) && m.elements[i].bending;
  }
  d8test::Check(props, "shells: patch id, cross section and material of the face go to both triangles; bending is on");
  d8test::Check(m.nodes.size() == 9 && V(m.nodes[1], 1, 0, 0) && V(m.nodes[2], 1, 1, 0) && V(m.nodes[4], 2, 0.0001, 0) && V(m.nodes[8], 2.0001, 2, 0), "shells: a merged node keeps the first vertex position");
  const ShellModel mem = MeshToShells(vs, faces, patches, 1e-3, true);
  bool all_membrane = mem.elements.size() == 8;
  for (const ShellElement& e : mem.elements) all_membrane = all_membrane && !e.bending;
  d8test::Check(all_membrane && mem.nodes.size() == 9, "shells: membrane = true drops bending on every element");
  const ShellModel tight = MeshToShells(vs, faces, patches, 1e-5, false);
  d8test::Check(tight.ok && tight.nodes.size() == 14 && tight.elements.size() == 8, "shells: with tolerance 1e-5 the 1e-4 offsets do not merge: 14 nodes (the jittered duplicates stay apart: 4 + 4 + 2 + 4)");
}

// Triangles, collapse and refusals. A triangle (0,0,0) (1,0,0) (0,1,0) is one element. A quad whose fourth vertex coincides with its first
// gives only (v0 v1 v2); a triangle with all three vertices coincident is dropped and counted. Patch id 5 with two patches gives -1, -1.
D8_EXTRA_TEST(Sq24FrameMeshToShellsCollapseAndRefusals) {
  const std::vector<FrV3> vs = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}, {0, 0, 0.0005}, {0, 0, 0.0001}, {0, 0, 0.0002}};
  ShellFace tri;
  tri.v = {0, 1, 2};
  tri.patch = 5;
  ShellFace quad;
  quad.v = {0, 1, 3, 4};  // vertex 4 is within 1e-3 of vertex 0: second half collapses
  ShellFace dead;
  dead.v = {0, 5, 6};
  const std::vector<ShellPatch> patches = {{1, 1}, {2, 2}};
  const ShellModel m = MeshToShells(vs, {tri, quad, dead}, patches, 1e-3, false);
  d8test::Check(m.ok && m.elements.size() == 2 && m.dropped_faces == 1, "shells: one triangle, one collapsed quad half, one dropped face");
  d8test::Check(m.elements.size() == 2 && m.elements[0].face == 0 && m.elements[0].cross_section == -1 && m.elements[0].material == -1 && m.elements[0].patch == 5, "shells: patch id outside the table gives cross section and material -1");
  d8test::Check(m.elements.size() == 2 && m.elements[1].face == 1 && m.elements[1].n0 == 0 && m.elements[1].n1 == 1 && m.elements[1].n2 == 3, "shells: the surviving half of the collapsed quad is (v0 v1 v2)");
  ShellFace two;
  two.v = {0, 1};
  ShellFace five;
  five.v = {0, 1, 2, 3, 0};
  ShellFace bad;
  bad.v = {0, 1, 7};
  ShellFace neg;
  neg.v = {0, -1, 2};
  ShellFace badpatch;
  badpatch.v = {0, 1, 2};
  badpatch.patch = -1;
  d8test::Check(!MeshToShells(vs, {two}, patches, 0, false).ok && !MeshToShells(vs, {five}, patches, 0, false).ok, "shells: a face with 2 or 5 vertices is refused");
  d8test::Check(!MeshToShells(vs, {bad}, patches, 0, false).ok && !MeshToShells(vs, {neg}, patches, 0, false).ok && !MeshToShells(vs, {badpatch}, patches, 0, false).ok && !MeshToShells(vs, {tri}, patches, -1, false).ok, "shells: a vertex index out of range, a negative patch id and a negative tolerance are refused");
  d8test::Check(MeshToShells(vs, {tri}, patches, 0, false).ok && MeshToShells(vs, {}, patches, 0, false).ok && MeshToShells(vs, {}, patches, 0, false).elements.empty(), "shells: a valid triangle and an empty face list are accepted");
}
}  // namespace
