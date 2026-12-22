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
  d8test::Check(!par.ok && par.error.find("curve 0") != std::string::npos && par.beams.empty() && !zero.ok && zero.error.find("custom Z") != std::string::npos && zero.beams.empty(), "axes: a custom Z parallel to the element, or zero, is refused and the error names the curve");
  // almost parallel: a relative perpendicular part of 1e-7 is enough (lz = Y), 1e-10 is not
  c1.custom_z = {1, 1e-7, 0};
  const FrameModel nearly = LinesToBeams({c1}, 0);
  c1.custom_z = {1, 1e-10, 0};
  const FrameModel too_near = LinesToBeams({c1}, 0);
  d8test::Check(nearly.ok && V(nearly.beams[0].lz, 0, 1, 0, 1e-9) && !too_near.ok, "axes: a custom Z that leaves a perpendicular part of 1e-7 of its length is usable, 1e-10 counts as parallel");
  const FrameModel one = LinesToBeams({Curve({{0, 0, 0}, {1, 0, 0}}, 0, 0, ""), Curve({{0, 0, 0}}, 0, 0, "")}, 0);
  d8test::Check(!one.ok && one.error.find("curve 1") != std::string::npos && one.beams.empty() && one.nodes.empty(), "beams: a curve with one point is refused and the error names curve 1");
  d8test::Check(!LinesToBeams({Curve({{0, 0, 0}, {1, 0, 0}}, 0, 0, "")}, -0.1).ok && LinesToBeams({Curve({{0, 0, 0}, {1, 0, 0}}, 0, 0, "")}, -0.1).error.find("tolerance") != std::string::npos && LinesToBeams({Curve({{0, 0, 0}, {1, 0, 0}}, 0, 0, "")}, 0.0).ok, "beams: a negative tolerance is refused with a message about the tolerance; zero is allowed");
}

FrameBeam MkBeam(int a, int b) {
  FrameBeam f;
  f.node_a = a;
  f.node_b = b;
  return f;
}


// A refusal discards everything built so far: curve 0 is fine (one beam), curve 1 has a custom Z parallel to its element: the result has no beams and no nodes and names curve 1.
D8_EXTRA_TEST(Sq24FrameRefusalDiscardsPartialModel) {
  BeamCurve ok = Curve({{0, 0, 0}, {4, 0, 0}}, 0, 0, "ok");
  BeamCurve bad = Curve({{4, 0, 0}, {4, 3, 0}}, 0, 0, "bad");
  bad.has_custom_z = true;
  bad.custom_z = {0, 5, 0};
  const FrameModel m = LinesToBeams({ok, bad}, 0.0);
  d8test::Check(!m.ok && m.beams.empty() && m.nodes.empty() && m.error.find("curve 1") != std::string::npos, "beams: a custom Z refusal on curve 1 discards the beams and nodes of curve 0");
  const FrameModel good = LinesToBeams({ok}, 0.0);
  d8test::Check(good.ok && good.beams.size() == 1 && good.nodes.size() == 2, "beams: curve 0 alone gives one beam and two nodes");
  const FrameModel few = LinesToBeams({ok, Curve({{1, 1, 1}}, 0, 0, "short")}, 0.0);
  d8test::Check(!few.ok && few.beams.empty() && few.nodes.empty(), "beams: a one-point curve after a good one discards the partial model too");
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
    d8test::Check(all[1].beam_a == 0 && all[1].beam_b == 2 && Near(all[1].length, std::sqrt(10.0)) && Near(all[1].ta, 1.0) && Near(all[1].tb, 0.0) && V(all[1].pa, 10, 0, 0) && V(all[1].pb, 13, 0, 1), "links: b0-b2 joins the end (10,0,0) of b0 to the start (13,0,1) of b2 (sqrt 10)");
    d8test::Check(all[2].beam_a == 1 && all[2].beam_b == 3 && Near(all[2].length, std::sqrt(14.0)) && Near(all[2].ta, 0.0) && Near(all[2].tb, 0.0) && V(all[2].pa, 4, -3, 2) && V(all[2].pb, 6, -4, -1), "links: b1-b3 joins the two start nodes (4,-3,2) and (6,-4,-1) (sqrt 14), after b0-b2 (order of increasing distance)");
    d8test::Check(all[3].beam_a == 0 && all[3].beam_b == 3 && Near(all[3].length, std::sqrt(17.0)) && Near(all[3].ta, 0.6) && Near(all[3].tb, 0.0) && V(all[3].pa, 6, 0, 0) && V(all[3].pb, 6, -4, -1), "links: b0-b3 joins (6,0,0) to the start (6,-4,-1) (sqrt 17)");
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


// Ties and caps. Beams: b0 (0,0,0)-(10,0,0); b1 (5,1,0)-(5,3,0) one above the middle; b2 (5,-1,0)-(5,-3,0) one below; b3 (5,2,5)-(5,2,7) five above b1. Threshold 2: b0-b1 and b0-b2 are both at distance 1 (taken in
// beam order), b1-b2 is exactly 2 apart (not below the threshold). Chain: three parallel beams of length 4 at y = 0, 1, 2.5: pairs b0-b1 1.0, b1-b2 1.5, b0-b2 2.5 (above the threshold). With one link per beam
// b0-b1 is made and b1-b2 is blocked because b1 is used up (the second beam of the pair); without a cap both are made.
D8_EXTRA_TEST(Sq24FrameConnectNearbyTiesAndCaps) {
  LinkOptions o;
  o.threshold = 2.0;
  const std::vector<FrV3> nodes = {{0, 0, 0}, {10, 0, 0}, {5, 1, 0}, {5, 3, 0}, {5, -1, 0}, {5, -3, 0}, {5, 2, 5}, {5, 2, 7}};
  const std::vector<FrameBeam> beams = {MkBeam(0, 1), MkBeam(2, 3), MkBeam(4, 5), MkBeam(6, 7)};
  const std::vector<FrameLink> tie = ConnectNearbyBeams(nodes, beams, o);
  d8test::Check(tie.size() == 2 && tie[0].beam_a == 0 && tie[0].beam_b == 1 && tie[1].beam_a == 0 && tie[1].beam_b == 2 && Near(tie[0].length, 1.0) && Near(tie[1].length, 1.0), "links: two equal distances come out in beam order (0-1 before 0-2)");
  o.max_per_beam = 1;
  const std::vector<FrameLink> one = ConnectNearbyBeams(nodes, beams, o);
  d8test::Check(one.size() == 1 && one[0].beam_b == 1, "links: with one link per beam the first of two equal pairs wins and the other is blocked by beam 0");
  // the cap holds for either beam of a pair
  const std::vector<FrV3> n3 = {{0, 0, 0}, {4, 0, 0}, {0, 1, 0}, {4, 1, 0}, {0, 2.5, 0}, {4, 2.5, 0}};
  const std::vector<FrameBeam> chain = {MkBeam(0, 1), MkBeam(2, 3), MkBeam(4, 5)};
  o.threshold = 2.0;
  o.max_per_beam = 1;
  const std::vector<FrameLink> c1 = ConnectNearbyBeams(n3, chain, o);
  d8test::Check(c1.size() == 1 && c1[0].beam_a == 0 && c1[0].beam_b == 1 && Near(c1[0].length, 1.0), "links: with one link per beam b0-b1 (1.0) is made and b1-b2 (1.5) is blocked because b1 is used up");
  // the saturated beam is the second of the pair: beams at y = 0 (b0), 2.5 (b1) and 1 (b2): b0-b2 1.0 is made first, b1-b2 1.5 has a free b1 but b2 is used up
  const std::vector<FrV3> n6 = {{0, 0, 0}, {4, 0, 0}, {0, 2.5, 0}, {4, 2.5, 0}, {0, 1, 0}, {4, 1, 0}};
  const std::vector<FrameLink> c2 = ConnectNearbyBeams(n6, {MkBeam(0, 1), MkBeam(2, 3), MkBeam(4, 5)}, o);
  d8test::Check(c2.size() == 1 && c2[0].beam_a == 0 && c2[0].beam_b == 2 && Near(c2[0].length, 1.0), "links: when the second beam of the pair is used up the pair is blocked although the first beam is free");
  // a blocked pair does not stop the later ones: add b3 (0,10,0)-(4,10,0) and b4 (0,11.8,0)-(4,11.8,0) 1.8 apart (longer than the blocked pair 1.5): it is still linked
  const std::vector<FrV3> n7 = {{0, 0, 0}, {4, 0, 0}, {0, 1, 0}, {4, 1, 0}, {0, 2.5, 0}, {4, 2.5, 0}, {0, 10, 0}, {4, 10, 0}, {0, 11.8, 0}, {4, 11.8, 0}};
  const std::vector<FrameLink> c3 = ConnectNearbyBeams(n7, {MkBeam(0, 1), MkBeam(2, 3), MkBeam(4, 5), MkBeam(6, 7), MkBeam(8, 9)}, o);
  d8test::Check(c3.size() == 2 && c3[0].beam_a == 0 && c3[0].beam_b == 1 && c3[1].beam_a == 3 && c3[1].beam_b == 4 && Near(c3[1].length, 1.8), "links: a pair blocked by the cap does not stop later pairs (b3-b4 at 1.8 is still made)");
  o.max_per_beam = 0;
  const std::vector<FrameLink> c0 = ConnectNearbyBeams(n3, chain, o);
  d8test::Check(c0.size() == 2 && c0[0].beam_a == 0 && c0[0].beam_b == 1 && Near(c0[0].length, 1.0) && c0[1].beam_a == 1 && c0[1].beam_b == 2 && Near(c0[1].length, 1.5), "links: without a cap both b0-b1 (1.0) and b1-b2 (1.5) are made; b0-b2 (2.5) is above the threshold");
}

// Shared nodes in every combination: two beams that share their start nodes, start-end, end-start and end-end are never linked even though another pair is close.
D8_EXTRA_TEST(Sq24FrameConnectNearbySharedNodeCombinations) {
  LinkOptions o;
  o.threshold = 10.0;
  const std::vector<FrV3> nodes = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
  d8test::Check(ConnectNearbyBeams(nodes, {MkBeam(0, 1), MkBeam(0, 2)}, o).empty(), "links: start-start shared node");
  d8test::Check(ConnectNearbyBeams(nodes, {MkBeam(0, 1), MkBeam(2, 0)}, o).empty(), "links: start-end shared node");
  d8test::Check(ConnectNearbyBeams(nodes, {MkBeam(1, 0), MkBeam(0, 2)}, o).empty(), "links: end-start shared node");
  d8test::Check(ConnectNearbyBeams(nodes, {MkBeam(1, 0), MkBeam(2, 0)}, o).empty(), "links: end-end shared node");
  // a skipped (connected) pair does not stop the search: b0 (0,0,0)-(1,0,0) and b1 (1,0,0)-(1,1,0) share a node, b2 (0,0.5,5)-(1,0.5,5) is sqrt(25.25) = 5.0249 above b0
  const std::vector<FrV3> n5 = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 0.5, 5}, {1, 0.5, 5}};
  const std::vector<FrameLink> after = ConnectNearbyBeams(n5, {MkBeam(0, 1), MkBeam(1, 2), MkBeam(3, 4)}, o);
  d8test::Check(after.size() == 2 && after[0].beam_a == 1 && after[0].beam_b == 2 && Near(after[0].length, 5.0) && after[1].beam_a == 0 && after[1].beam_b == 2 && Near(after[1].length, std::sqrt(25.25)), "links: the connected pair b0-b1 is skipped and the later pairs b1-b2 (5.0, from (1,0.5,0) up) and b0-b2 (5.025) are still found");
  const std::vector<FrV3> n4 = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 5}, {0, 1, 5}};
  d8test::Check(ConnectNearbyBeams(n4, {MkBeam(0, 1), MkBeam(3, 4)}, o).size() == 1 && ConnectNearbyBeams(n4, {MkBeam(0, 1), MkBeam(3, 4)}, o)[0].length == 5.0, "links: beams with no shared node 5 apart in z are linked at length 5");
}


// Which half of a collapsed quad survives, and which coincidences collapse a triangle. Points A (0,0,0), B (1,0,0), C (1,1,0), D (0,1,0) and A', B', C' within 1e-4 of A, B, C.
// Quad (A, A', C, D): first half (A A' C) collapses, second half (A C D) = nodes (0, 2, 3) stays. Quad (A, B, B', D): the first half (A B B') collapses (B = B'), the second (A B' D) = (0, 1, 3) stays.
// Quad (A, B, A', D): v0 = v2 collapses both halves (A B A' and A A' D): dropped_faces 1. Triangles (A, A', C), (A, B, B'), (A, B, A') are each dropped.
D8_EXTRA_TEST(Sq24FrameMeshToShellsCollapseKinds) {
  const std::vector<FrV3> vs = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {0.0001, 0, 0}, {1.0001, 0, 0}, {1, 1.0001, 0}};
  auto face = [](std::vector<int> v) {
    ShellFace f;
    f.v = std::move(v);
    return f;
  };
  const ShellModel q1 = MeshToShells(vs, {face({0, 4, 2, 3})}, {}, 1e-3, false);
  d8test::Check(q1.ok && q1.elements.size() == 1 && q1.dropped_faces == 0 && q1.elements[0].n0 == 0 && q1.elements[0].n1 == 2 && q1.elements[0].n2 == 3, "shells: quad (A A' C D): the first half collapses, (A C D) = nodes (0, 2, 3) stays");
  const ShellModel q2 = MeshToShells(vs, {face({0, 1, 5, 3})}, {}, 1e-3, false);
  d8test::Check(q2.ok && q2.elements.size() == 1 && q2.elements[0].n0 == 0 && q2.elements[0].n1 == 1 && q2.elements[0].n2 == 3, "shells: quad (A B B' D): the first half collapses, (A B D) = nodes (0, 1, 3) stays");
  const ShellModel q3 = MeshToShells(vs, {face({0, 1, 4, 3})}, {}, 1e-3, false);
  d8test::Check(q3.ok && q3.elements.empty() && q3.dropped_faces == 1, "shells: quad (A B A' D) with v0 = v2 loses both halves and counts as one dropped face");
  const ShellModel t1 = MeshToShells(vs, {face({0, 4, 2})}, {}, 1e-3, false);
  const ShellModel t2 = MeshToShells(vs, {face({0, 1, 5})}, {}, 1e-3, false);
  const ShellModel t3 = MeshToShells(vs, {face({0, 1, 4})}, {}, 1e-3, false);
  const ShellModel t4 = MeshToShells(vs, {face({0, 1, 2})}, {}, 1e-3, false);
  d8test::Check(t1.elements.empty() && t1.dropped_faces == 1 && t2.elements.empty() && t2.dropped_faces == 1 && t3.elements.empty() && t3.dropped_faces == 1 && t4.elements.size() == 1 && t4.dropped_faces == 0, "shells: a triangle with v0 = v1, v1 = v2 or v0 = v2 is dropped; a proper one stays");
  // a dropped face does not stop the following faces
  const ShellModel mixed = MeshToShells(vs, {face({0, 4, 2}), face({0, 1, 2}), face({0, 1, 4}), face({0, 2, 3})}, {}, 1e-3, false);
  d8test::Check(mixed.ok && mixed.elements.size() == 2 && mixed.dropped_faces == 2 && mixed.elements[0].face == 1 && mixed.elements[1].face == 3, "shells: dropped faces do not stop later faces from being converted");
}

// Closest points of two segments against a brute-force reference written here: nested ternary search over (s, t) in [0,1]^2 of the distance between the points, which is convex
// in (s, t), on 120 pairs of random segments (a fixed linear congruential sequence). Length, closest points and parameters must agree; the points must lie on the segments.
double Dist2(const FrV3& a0, const FrV3& a1, const FrV3& b0, const FrV3& b1, double s, double t) {
  const double px = a0.x + s * (a1.x - a0.x) - b0.x - t * (b1.x - b0.x), py = a0.y + s * (a1.y - a0.y) - b0.y - t * (b1.y - b0.y), pz = a0.z + s * (a1.z - a0.z) - b0.z - t * (b1.z - b0.z);
  return px * px + py * py + pz * pz;
}
double BestT(const FrV3& a0, const FrV3& a1, const FrV3& b0, const FrV3& b1, double s, double& t_out) {
  double lo = 0, hi = 1;
  for (int i = 0; i < 100; ++i) {
    const double m1 = lo + (hi - lo) / 3, m2 = hi - (hi - lo) / 3;
    if (Dist2(a0, a1, b0, b1, s, m1) < Dist2(a0, a1, b0, b1, s, m2)) hi = m2;
    else lo = m1;
  }
  t_out = (lo + hi) / 2;
  return Dist2(a0, a1, b0, b1, s, t_out);
}
D8_EXTRA_TEST(Sq24FrameConnectNearbyAgainstBruteForce) {
  unsigned long long state = 12345;
  auto rnd = [&]() {
    state = state * 6364136223846793005ULL + 1442695040888963407ULL;
    return static_cast<double>((state >> 33) & 0xFFFFF) / static_cast<double>(0xFFFFF) * 10.0 - 5.0;
  };
  int bad_len = 0, bad_param = 0, bad_point = 0, clamped = 0, made = 0;
  for (int k = 0; k < 120; ++k) {
    const std::vector<FrV3> nodes = {{rnd(), rnd(), rnd()}, {rnd(), rnd(), rnd()}, {rnd(), rnd(), rnd()}, {rnd(), rnd(), rnd()}};
    LinkOptions o;
    o.threshold = 1e9;
    const std::vector<FrameLink> r = ConnectNearbyBeams(nodes, {MkBeam(0, 1), MkBeam(2, 3)}, o);
    if (r.size() != 1) {
      ++bad_len;
      continue;
    }
    ++made;
    double lo = 0, hi = 1;
    for (int i = 0; i < 100; ++i) {
      double t1 = 0, t2 = 0;
      const double m1 = lo + (hi - lo) / 3, m2 = hi - (hi - lo) / 3;
      if (BestT(nodes[0], nodes[1], nodes[2], nodes[3], m1, t1) < BestT(nodes[0], nodes[1], nodes[2], nodes[3], m2, t2)) hi = m2;
      else lo = m1;
    }
    const double s = (lo + hi) / 2;
    double t = 0;
    const double d2 = BestT(nodes[0], nodes[1], nodes[2], nodes[3], s, t);
    if (!Near(r[0].length, std::sqrt(d2), 1e-7)) ++bad_len;
    if (!Near(r[0].ta, s, 1e-5) || !Near(r[0].tb, t, 1e-5)) ++bad_param;
    const FrV3 pa = {nodes[0].x + r[0].ta * (nodes[1].x - nodes[0].x), nodes[0].y + r[0].ta * (nodes[1].y - nodes[0].y), nodes[0].z + r[0].ta * (nodes[1].z - nodes[0].z)};
    const FrV3 pb = {nodes[2].x + r[0].tb * (nodes[3].x - nodes[2].x), nodes[2].y + r[0].tb * (nodes[3].y - nodes[2].y), nodes[2].z + r[0].tb * (nodes[3].z - nodes[2].z)};
    if (!V(r[0].pa, pa.x, pa.y, pa.z, 1e-9) || !V(r[0].pb, pb.x, pb.y, pb.z, 1e-9) || !Near(std::hypot(pa.x - pb.x, pa.y - pb.y, pa.z - pb.z), r[0].length, 1e-9)) ++bad_point;
    if (r[0].ta == 0.0 || r[0].ta == 1.0 || r[0].tb == 0.0 || r[0].tb == 1.0) ++clamped;
  }
  d8test::Check(made == 120 && bad_len == 0, "links: the shortest distance of 120 random segment pairs equals the brute-force minimum (1e-7)");
  d8test::Check(bad_param == 0 && bad_point == 0, "links: closest-point parameters (1e-5) and positions agree with the brute-force reference and with each other");
  d8test::Check(clamped > 20, "links: the random pairs include many with a clamped parameter (an end point is the closest point)");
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
  ShellFace atend;
  atend.v = {0, 1, 2};
  atend.patch = 2;
  ShellFace badpatch;
  badpatch.v = {0, 1, 2};
  badpatch.patch = -1;
  const ShellModel at = MeshToShells(vs, {atend}, patches, 0, false);
  d8test::Check(at.ok && at.elements.size() == 1 && at.elements[0].cross_section == -1 && at.elements[0].material == -1 && at.elements[0].patch == 2, "shells: a patch id equal to the table size is outside it (-1, -1)");
  d8test::Check(!MeshToShells(vs, {two}, patches, 0, false).ok && !MeshToShells(vs, {five}, patches, 0, false).ok && MeshToShells(vs, {two}, patches, 0, false).error.find("face 0") != std::string::npos && MeshToShells(vs, {five}, patches, 0, false).error.find("triangle nor a quad") != std::string::npos, "shells: a face with 2 or 5 vertices is refused with a message naming the face");
  d8test::Check(!MeshToShells(vs, {bad}, patches, 0, false).ok && !MeshToShells(vs, {neg}, patches, 0, false).ok && !MeshToShells(vs, {badpatch}, patches, 0, false).ok && !MeshToShells(vs, {tri}, patches, -1, false).ok && MeshToShells(vs, {bad}, patches, 0, false).error.find("out of range") != std::string::npos && MeshToShells(vs, {badpatch}, patches, 0, false).error.find("patch") != std::string::npos && MeshToShells(vs, {tri}, patches, -1, false).error.find("tolerance") != std::string::npos, "shells: a vertex index out of range, a negative patch id and a negative tolerance are refused, each with its own message");
  d8test::Check(MeshToShells(vs, {tri}, patches, 0, false).ok && MeshToShells(vs, {}, patches, 0, false).ok && MeshToShells(vs, {}, patches, 0, false).elements.empty(), "shells: a valid triangle and an empty face list are accepted");
}
}  // namespace
