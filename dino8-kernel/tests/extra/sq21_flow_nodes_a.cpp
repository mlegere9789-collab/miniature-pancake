// Squad "flow", wave 21, file A: Box 2Pt, Populate 3D, Integer Math and Replace String.
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again. Every expected value is a closed form,
// a hand-worked example or a separate brute-force re-derivation written next to it; nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "geom/BrepMesher.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

bool Flagged(Rig& r) { return !r.node->error.empty() && r.Out(0).ItemCount() == 0; }

// The eight corners of an axis-aligned box as exact strings, for set comparison.
std::set<std::string> CornerSet(double x0, double y0, double z0, double x1, double y1, double z1) {
  std::set<std::string> s;
  char b[160];
  for (int k = 0; k < 8; ++k) {
    std::snprintf(b, sizeof b, "%.17g,%.17g,%.17g", (k & 1) ? x1 : x0, (k & 2) ? y1 : y0, (k & 4) ? z1 : z0);
    s.insert(b);
  }
  return s;
}
std::set<std::string> VertexSet(const ON_Brep& br) {
  std::set<std::string> s;
  char b[160];
  for (int i = 0; i < br.m_V.Count(); ++i) {
    std::snprintf(b, sizeof b, "%.17g,%.17g,%.17g", br.m_V[i].point.x, br.m_V[i].point.y, br.m_V[i].point.z);
    s.insert(b);
  }
  return s;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SURFACE-0049 Box 2Pt (Surface > Primitive): an axis-aligned solid box from two opposite corner points.
// Clauses: (1) ports: Corner A, Corner B (points) in; Box (brep) out; palette Surface > Primitive; (2) the box spans the smaller to the larger X, Y and Z of the two corners: (1,2,3) and (4,6,9) -> the eight vertices are exactly
// {1,4} x {2,6} x {3,9}, the bounding box is [1,4] x [2,6] x [3,9], six faces, 12 edges, a valid closed solid, and the tessellated volume is 3 x 4 x 6 = 72 (1e-9), surface area 2(12 + 24 + 18) = 108; (3) the order of the corners does not matter and
// neither does which corner is the "lower" one: swapping A and B, and the mixed pair (4,2,9) and (1,6,3), give the same eight vertices; (4) negative and far-from-origin coordinates work: (-5,-4,-3) and (-1,-2,-1) -> volume 4 x 2 x 2 = 16,
// and (1000,2000,3000) with (1001,2002,3003) -> volume 6; (5) nothing wired gives the defaults (0,0,0) and (10,10,10): volume 1000; (6) a box without thickness is flagged with no box: two corners sharing X, sharing Y, sharing Z,
// the same point twice, and extents of 5e-13 and 1e-12 in one direction, while an extent of 1e-6 still builds a box of volume 1e-6 x 2 x 3; a not-a-number or infinite coordinate is flagged; (7) lists of two corner pairs give two boxes in order; a corner that is text is flagged, a vector in a corner counts as the point with its coordinates; an extent of exactly 1e-6 along any single axis still gives a box and 9.9e-7 does not;
// (8) the same after .dflow save and load.
D8_EXTRA_TEST(Sq21FlowBox2PtSpansTheTwoCornersInAnyOrder) {
  Chk(InPalette("Box 2Pt", "Surface", "Primitive"), "Box 2Pt is in the palette under Surface > Primitive");
  Chk(Palette("Box 2Pt") && PortSignature(Palette("Box 2Pt")->inputs) == "Corner A:Point:item, Corner B:Point:item" && PortSignature(Palette("Box 2Pt")->outputs) == "Box:Brep:item", "Box 2Pt: the ports, in order, with their kinds");
  auto tessellated_volume = [](const ON_Brep& br, double* area) {
    dino8::app::BrepMeshOptions opt;
    opt.chord_tolerance = 0.02;
    const dino8::kernel::Mesh m = dino8::app::MeshBrepClosed(br, opt);
    if (area) *area = m.Area();
    return m.Volume();
  };
  struct Row { const char* name; double a[3], b[3]; double lo[3], hi[3]; };
  const Row rows[] = {
      {"main", {1, 2, 3}, {4, 6, 9}, {1, 2, 3}, {4, 6, 9}},
      {"swapped", {4, 6, 9}, {1, 2, 3}, {1, 2, 3}, {4, 6, 9}},
      {"mixed corners", {4, 2, 9}, {1, 6, 3}, {1, 2, 3}, {4, 6, 9}},
      {"mixed corners 2", {1, 6, 9}, {4, 2, 3}, {1, 2, 3}, {4, 6, 9}},
      {"negative", {-5, -4, -3}, {-1, -2, -1}, {-5, -4, -3}, {-1, -2, -1}},
      {"far away", {1000, 2000, 3000}, {1001, 2002, 3003}, {1000, 2000, 3000}, {1001, 2002, 3003}},
      {"thin", {0, 0, 0}, {1e-6, 2, 3}, {0, 0, 0}, {1e-6, 2, 3}},
  };
  for (const Row& w : rows) {
    Rig r("Box 2Pt");
    if (!r.node) { Chk(false, "Box 2Pt can be added to a graph"); return; }
    r.Set(0, P(w.a[0], w.a[1], w.a[2])); r.Set(1, P(w.b[0], w.b[1], w.b[2]));
    BothWays(r, std::string("Box 2Pt ") + w.name, [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Brep && v.brep, what + ": a brep comes out");
      if (v.kind != Kind::Brep || !v.brep) return;
      const ON_Brep& br = v.brep->raw();
      Chk(VertexSet(br) == CornerSet(w.lo[0], w.lo[1], w.lo[2], w.hi[0], w.hi[1], w.hi[2]) && br.m_V.Count() == 8, what + ": the eight vertices are exactly the corners of the box");
      // the box brep's own bounding box is padded, so the extent is read from the vertices of its tessellation
      dino8::app::BrepMeshOptions mopt;
      mopt.chord_tolerance = 0.02;
      const ON_BoundingBox bb = dino8::app::MeshBrepClosed(br, mopt).raw().BoundingBox();
      auto tol = [](double v) { return 2e-7 * std::max(1.0, std::fabs(v)); };
      Chk(Near(bb.Min().x, w.lo[0], tol(w.lo[0])) && Near(bb.Min().y, w.lo[1], tol(w.lo[1])) && Near(bb.Min().z, w.lo[2], tol(w.lo[2])) && Near(bb.Max().x, w.hi[0], tol(w.hi[0])) && Near(bb.Max().y, w.hi[1], tol(w.hi[1])) && Near(bb.Max().z, w.hi[2], tol(w.hi[2])),
          what + ": the tessellation spans lower corner to upper corner (got " + Join({bb.Min().x, bb.Min().y, bb.Min().z, bb.Max().x, bb.Max().y, bb.Max().z}) + ")");
      Chk(br.m_F.Count() == 6 && br.m_E.Count() == 12 && br.IsValid() && br.IsSolid(), what + ": six faces, 12 edges, a valid closed solid");
      double area = 0;
      const double vol = tessellated_volume(br, &area);
      const double dx = w.hi[0] - w.lo[0], dy = w.hi[1] - w.lo[1], dz = w.hi[2] - w.lo[2];
      Chk(Near(vol, dx * dy * dz, 1e-9), what + ": the volume is dx dy dz (" + Join({vol, dx * dy * dz}) + ")");
      Chk(Near(area, 2 * (dx * dy + dy * dz + dx * dz), 1e-9), what + ": the surface area is 2 (dx dy + dy dz + dx dz)");
    });
  }
  {
    Rig d("Box 2Pt");
    d.Solve();
    const Value v = d.Item(0);
    Chk(d.node->error.empty() && v.kind == Kind::Brep && v.brep && VertexSet(v.brep->raw()) == CornerSet(0, 0, 0, 10, 10, 10), "the defaults: the box from (0,0,0) to (10,10,10)");
  }
  struct Bad { const char* name; double a[3], b[3]; };
  const double nan = std::nan(""), inf = HUGE_VAL;
  const Bad bads[] = {
      {"nan in A.x", {nan, 0, 0}, {1, 1, 1}},
      {"nan in A.y", {0, nan, 0}, {1, 1, 1}},
      {"nan in A.z", {0, 0, nan}, {1, 1, 1}},
      {"infinite in B.x", {0, 0, 0}, {inf, 1, 1}},
      {"infinite in B.z", {0, 0, 0}, {1, 1, -inf}},
      {"nan in B.y", {0, 0, 0}, {1, nan, 1}},
      {"same X", {1, 2, 3}, {1, 6, 9}},
      {"same Y", {1, 2, 3}, {4, 2, 9}},
      {"same Z", {1, 2, 3}, {4, 6, 3}},
      {"same point", {1, 2, 3}, {1, 2, 3}},
      {"extent 5e-13", {0, 0, 0}, {5e-13, 2, 3}},
      {"extent 1e-12", {0, 0, 0}, {1e-12, 2, 3}},
      {"nan", {nan, 0, 0}, {1, 1, 1}},
      {"infinite", {0, 0, 0}, {1, inf, 1}},
  };
  for (const Bad& w : bads) {
    Rig r("Box 2Pt");
    r.Set(0, P(w.a[0], w.a[1], w.a[2])); r.Set(1, P(w.b[0], w.b[1], w.b[2]));
    r.Solve();
    Chk(Flagged(r), std::string("Box 2Pt ") + w.name + ": flagged, no box");
  }
  {
    // the thickness limit: an extent of exactly 1e-6 along any one axis is still a box, 9.9e-7 is flat
    const double thin[3][3] = {{1e-6, 2, 3}, {2, 1e-6, 3}, {2, 3, 1e-6}};
    for (int ax = 0; ax < 3; ++ax) {
      Rig r("Box 2Pt");
      r.Set(0, P(0, 0, 0)); r.Set(1, P(thin[ax][0], thin[ax][1], thin[ax][2]));
      r.Solve();
      const Value v = r.Item(0);
      Chk(r.node->error.empty() && v.kind == Kind::Brep && v.brep && v.brep->raw().m_V.Count() == 8, "an extent of exactly 1e-6 along axis " + std::to_string(ax) + " still gives a box");
      Rig f("Box 2Pt");
      f.Set(0, P(0, 0, 0)); f.Set(1, P(ax == 0 ? 9.9e-7 : 2, ax == 1 ? 9.9e-7 : 3, ax == 2 ? 9.9e-7 : 4));
      f.Solve();
      Chk(Flagged(f), "an extent of 9.9e-7 along axis " + std::to_string(ax) + " is flagged, no box");
    }
    // a corner that is not a point is flagged
    Rig t("Box 2Pt");
    t.Set(0, T("not a point"));
    t.Solve();
    Chk(Flagged(t), "a corner that is text is flagged, no box");
    Rig n("Box 2Pt");
    n.Set(1, V(1, 2, 3));
    n.Solve();
    Chk(n.node->error.empty() && n.Item(0).kind == Kind::Brep && VertexSet(n.Item(0).brep->raw()) == CornerSet(0, 0, 0, 1, 2, 3), "a vector in a corner is read as the point with the same coordinates");
  }
  {
    Rig r("Box 2Pt");
    r.FeedList(0, {P(0, 0, 0), P(10, 10, 10)});
    r.FeedList(1, {P(1, 2, 3), P(12, 13, 14)});
    r.Solve();
    const std::vector<Value> bs = r.Items(0);
    Chk(bs.size() == 2 && bs[0].brep && bs[1].brep && VertexSet(bs[0].brep->raw()) == CornerSet(0, 0, 0, 1, 2, 3) && VertexSet(bs[1].brep->raw()) == CornerSet(10, 10, 10, 12, 13, 14), "two corner pairs give two boxes in order");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-VECTOR-0067 Populate 3D (Vector > Grid): random points in a box, the same for the same seed.
// Clauses: (1) ports: X Min, X Max, Y Min, Y Max, Z Min, Z Max, Count, Seed in; Points out; (2) Count points, point k = (x0 + fx (x1 - x0), y0 + fy (y1 - y0), z0 + fz (z1 - z0)) where fx, fy, fz are the top 53 bits of draws 3k, 3k+1, 3k+2 of std::mt19937_64(Seed) divided by 2^53
// (reference stream in the test, exact to 1e-12), for the seeds 1, 42 and 5489 and the box 2..10 x -3..-1 x 5..6; (3) all points lie in [x0, x1) x [y0, y1) x [z0, z1); (4) the same Seed gives the same points, other seeds other points; the first 10 of 100 points are the
// 10 points of Count 10; (5) the spread is uniform: for 6000 points the mean of each axis is within five standard errors of the middle and the variance within 10 percent of width^2 / 12, each of the eight octants holds 750 +- 5 sqrt(6000 7/64) = +- 128 points;
// the three coordinates are not tied together (the correlation of x with y, y with z and x with z is within 0.07 of 0, five standard errors); (6) a reversed range runs from the other end; (7) Count 0 gives no points and no error; (8) Count -1, 100001 and 2.5, a Seed of -1 or 2.5 and a non-finite bound
// are flagged with no output; Count 100000 and Seed 0 are accepted; (9) the defaults are the 10 x 10 x 10 box, 100 points, seed 1.
D8_EXTRA_TEST(Sq21FlowPopulate3DIsSeededUniformAndInsideTheBox) {
  Chk(InPalette("Populate 3D", "Vector", "Grid"), "Populate 3D is in the palette under Vector > Grid");
  Chk(Palette("Populate 3D") && PortSignature(Palette("Populate 3D")->inputs) == "X Min:Number:item, X Max:Number:item, Y Min:Number:item, Y Max:Number:item, Z Min:Number:item, Z Max:Number:item, Count:Integer:item, Seed:Integer:item" &&
                PortSignature(Palette("Populate 3D")->outputs) == "Points:Point:item", "Populate 3D: the ports, in order, with their kinds");
  auto points = [](double x0, double x1, double y0, double y1, double z0, double z1, double count, double seed) {
    auto r = std::make_unique<Rig>("Populate 3D");
    r->Set(0, N(x0)); r->Set(1, N(x1)); r->Set(2, N(y0)); r->Set(3, N(y1)); r->Set(4, N(z0)); r->Set(5, N(z1)); r->Set(6, N(count)); r->Set(7, N(seed));
    r->Solve();
    return r;
  };
  auto frac = [](std::mt19937_64& g) { return static_cast<double>(g() >> 11) / 9007199254740992.0; };
  const double seeds[] = {1, 42, 5489};
  for (double sd : seeds) {
    auto r = points(2, 10, -3, -1, 5, 6, 200, sd);
    const std::vector<Value> out = r->Items(0);
    Chk(r->node->error.empty() && out.size() == 200, "seed " + std::to_string(static_cast<int>(sd)) + ": 200 points");
    std::mt19937_64 rng(static_cast<unsigned long long>(sd));
    int bad = 0;
    for (size_t k = 0; k < out.size(); ++k) {
      const double fx = frac(rng), fy = frac(rng), fz = frac(rng);
      if (!PointIs(out[k], 2 + fx * 8, -3 + fy * 2, 5 + fz * 1, 1e-12)) ++bad;
    }
    Chk(bad == 0, "seed " + std::to_string(static_cast<int>(sd)) + ": every point is where the reference stream puts it (" + std::to_string(bad) + " differ)");
    bool inside = true;
    for (const Value& p : out) inside = inside && p.point.x >= 2 && p.point.x < 10 && p.point.y >= -3 && p.point.y < -1 && p.point.z >= 5 && p.point.z < 6;
    Chk(inside, "seed " + std::to_string(static_cast<int>(sd)) + ": every point lies in [2,10) x [-3,-1) x [5,6)");
  }
  {
    const int n = 6000;
    auto a = points(2, 10, -3, -1, 5, 6, n, 7);
    const std::vector<Value> out = a->Items(0);
    Chk(static_cast<int>(out.size()) == n, "6000 points");
    double m[3] = {0, 0, 0};
    for (const Value& p : out) { m[0] += p.point.x; m[1] += p.point.y; m[2] += p.point.z; }
    for (double& v : m) v /= n;
    double var[3] = {0, 0, 0}, cxy = 0, cyz = 0, cxz = 0;
    int oct[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    for (const Value& p : out) {
      const double dx = p.point.x - m[0], dy = p.point.y - m[1], dz = p.point.z - m[2];
      var[0] += dx * dx; var[1] += dy * dy; var[2] += dz * dz; cxy += dx * dy; cyz += dy * dz; cxz += dx * dz;
      oct[(p.point.x >= 6 ? 1 : 0) + (p.point.y >= -2 ? 2 : 0) + (p.point.z >= 5.5 ? 4 : 0)]++;
    }
    for (double& v : var) v /= n;
    const double w[3] = {8, 2, 1}, mid[3] = {6, -2, 5.5};
    for (int ax = 0; ax < 3; ++ax) {
      const double se = w[ax] / std::sqrt(12.0 * n);
      Chk(std::fabs(m[ax] - mid[ax]) < 5 * se, "axis " + std::to_string(ax) + ": the mean is the middle within five standard errors (got " + Join({m[ax]}) + ")");
      Chk(std::fabs(var[ax] - w[ax] * w[ax] / 12) < 0.1 * w[ax] * w[ax] / 12, "axis " + std::to_string(ax) + ": the variance is width^2/12 within 10 percent (got " + Join({var[ax]}) + ")");
    }
    bool oc = true;
    for (int q : oct) oc = oc && std::abs(q - 750) <= 128;
    Chk(oc, "each octant holds 750 +- 128 points");
    const double corr_xy = cxy / n / std::sqrt(var[0] * var[1]), corr_yz = cyz / n / std::sqrt(var[1] * var[2]), corr_xz = cxz / n / std::sqrt(var[0] * var[2]);
    Chk(std::fabs(corr_xy) < 0.07 && std::fabs(corr_yz) < 0.07 && std::fabs(corr_xz) < 0.07, "the three coordinates are not tied together (correlations " + Join({corr_xy, corr_yz, corr_xz}) + ")");
  }
  {
    auto a = points(0, 10, 0, 10, 0, 10, 50, 3), b = points(0, 10, 0, 10, 0, 10, 50, 3), c = points(0, 10, 0, 10, 0, 10, 50, 4);
    const std::vector<Value> pa = a->Items(0), pb = b->Items(0), pc = c->Items(0);
    bool same = pa.size() == 50 && pb.size() == 50 && pc.size() == 50;
    int diff = 0;
    for (size_t i = 0; i < 50 && same; ++i) {
      same = same && PointIs(pa[i], pb[i].point.x, pb[i].point.y, pb[i].point.z, 0.0);
      if (pa[i].point.x != pc[i].point.x && pa[i].point.y != pc[i].point.y && pa[i].point.z != pc[i].point.z) ++diff;
    }
    Chk(same, "the same seed gives the same points");
    Chk(diff >= 49, "another seed gives other points in every coordinate (" + std::to_string(diff) + " of 50)");
    auto big = points(0, 10, 0, 10, 0, 10, 100, 3), small = points(0, 10, 0, 10, 0, 10, 10, 3);
    const std::vector<Value> pbig = big->Items(0), psmall = small->Items(0);
    bool prefix = pbig.size() == 100 && psmall.size() == 10;
    for (size_t i = 0; prefix && i < 10; ++i) prefix = PointIs(pbig[i], psmall[i].point.x, psmall[i].point.y, psmall[i].point.z, 0.0);
    Chk(prefix, "the first 10 points of 100 are the 10 points of Count 10");
    auto z = points(0, 10, 0, 10, 0, 10, 20, 0);
    Chk(z->node->error.empty() && z->Items(0).size() == 20, "seed 0 is allowed");
    auto mx = points(0, 1, 0, 1, 0, 1, 100000, 9);
    Chk(mx->node->error.empty() && mx->Items(0).size() == 100000, "Count 100000 is allowed");
  }
  {
    auto r = points(10, 2, 5, -3, 6, 5, 100, 11);
    const std::vector<Value> out = r->Items(0);
    std::mt19937_64 rng(11);
    int bad = 0;
    for (size_t k = 0; k < out.size(); ++k) {
      const double fx = frac(rng), fy = frac(rng), fz = frac(rng);
      if (!PointIs(out[k], 10 + fx * (2 - 10), 5 + fy * (-3 - 5), 6 + fz * (5 - 6), 1e-12)) ++bad;
    }
    Chk(out.size() == 100 && bad == 0, "a reversed range runs from the other end (" + std::to_string(bad) + " differ)");
  }
  {
    auto r = points(0, 10, 0, 10, 0, 10, 0, 1);
    Chk(r->node->error.empty() && r->Items(0).empty(), "Count 0 gives no points and no error");
    const double bad_counts[] = {-1, 100001, 2.5};
    for (double cnt : bad_counts) {
      auto b = points(0, 10, 0, 10, 0, 10, cnt, 1);
      Chk(Flagged(*b), "Count " + Join({cnt}) + " is flagged, no output");
    }
    const double bad_seeds[] = {-1, 2.5};
    for (double sd : bad_seeds) {
      auto b = points(0, 10, 0, 10, 0, 10, 5, sd);
      Chk(Flagged(*b), "Seed " + Join({sd}) + " is flagged, no output");
    }
    for (int ax = 0; ax < 6; ++ax) {
      double v[6] = {0, 10, 0, 10, 0, 10};
      v[ax] = ax % 2 ? HUGE_VAL : std::nan("");
      auto b = points(v[0], v[1], v[2], v[3], v[4], v[5], 5, 1);
      Chk(Flagged(*b), "a non-finite bound on input " + std::to_string(ax) + " is flagged, no output");
    }
  }
  {
    Rig d("Populate 3D");
    d.Solve();
    const std::vector<Value> out = d.Items(0);
    std::mt19937_64 rng(1);
    int bad = 0;
    for (size_t k = 0; k < out.size(); ++k) {
      const double fx = frac(rng), fy = frac(rng), fz = frac(rng);
      if (!PointIs(out[k], fx * 10, fy * 10, fz * 10, 1e-12)) ++bad;
    }
    Chk(d.node->error.empty() && out.size() == 100 && bad == 0, "the defaults: 100 points of seed 1 in the 10 x 10 x 10 box");
  }
  {
    Rig r("Populate 3D");
    r.Set(0, N(2)); r.Set(1, N(10)); r.Set(2, N(-3)); r.Set(3, N(-1)); r.Set(4, N(5)); r.Set(5, N(6)); r.Set(6, N(20)); r.Set(7, N(42));
    BothWays(r, "Populate 3D settings", [&](Rig& x, const std::string& what) {
      const std::vector<Value> out = x.Items(0);
      std::mt19937_64 rng(42);
      int bad = 0;
      for (size_t k = 0; k < out.size(); ++k) {
        const double fx = frac(rng), fy = frac(rng), fz = frac(rng);
        if (!PointIs(out[k], 2 + fx * 8, -3 + fy * 2, 5 + fz, 1e-12)) ++bad;
      }
      Chk(out.size() == 20 && bad == 0, what + ": the saved box, count and seed give the reference points");
    });
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0419 Integer Math: whole-number arithmetic.
// Clauses: (1) ports: Operation, A, B, C (whole numbers) in; Result out; category Blender Geometry > Utilities; defaults Operation 0 (Add), A = B = C = 0; (2) over every A and B in -9..9 (every pair, 361 each) the results are, for operation 0 A + B, 1 A - B, 2 A x B,
// 3 floor(A / B) (the whole number q with q <= A/B < q+1, so -7/2 -> -4, 7/-2 -> -4, -7/-2 -> 3), 4 floored modulo (the remainder A - B q of that floor quotient: sign of B, so -7 mod 2 = 1, 7 mod -2 = -1), 5 truncated modulo (the remainder of A/B cut toward zero:
// sign of A, so -7 rem 2 = -1, 7 rem -2 = 1), 6 A^B for B >= 0 (0^0 = 1), 7 min, 8 max, 9 |A|, 10 -A, 11 sign(A), 12 gcd(A, B) as the largest number dividing both (0 for 0 and 0, |B| for A = 0), 13 A x B + C; each worked out in the test by search over candidates from the definition (a
// different route than the node's formulas); (3) a third operand: 13 with C in {-3, 0, 5}; (4) beyond one digit: 2^52 + 2^52 = 2^53 is accepted and 2^52 + 2^52 + 1 as 9007199254740993 cannot be written, so 2^53 x 1 is accepted and 2^26 x (2^27 + 1) is flagged,
// (-9007199254740991) floor-divided by 2 is -4503599627370496, 9007199254740991 - (-1) = 2^53 is accepted, 3^33 = 5559060566555523 is exact and 3^34 is flagged, (-2)^53 = -2^53 is accepted and (-2)^54 is flagged, 1^1000000000 = 1 and (-1)^1000000001 = -1 and 0^5 = 0 are exact; (5) flagged with
// no output: division or modulo by 0 (operations 3, 4, 5), a negative power, an Operation of -1, 14 or 2.5, an operand of 2.5 or 2^53 + 2 or not-a-number, a result of 2^53 + 1; but 0 mod 0 is not asked for operations that do not need B (9 with B = 0 works); (6) lists of A pair with lists of B
// element by element; (7) the same after .dflow save and load.
D8_EXTRA_TEST(Sq21FlowIntegerMathIsExactWholeNumberArithmetic) {
  Chk(InPalette("Integer Math", "Blender Geometry", "Utilities"), "Integer Math is in the palette under Blender Geometry > Utilities");
  Chk(Palette("Integer Math") && PortSignature(Palette("Integer Math")->inputs) == "Operation:Integer:item, A:Integer:item, B:Integer:item, C:Integer:item" && PortSignature(Palette("Integer Math")->outputs) == "Result:Integer:item", "Integer Math: the ports, in order, with their kinds");
  auto run = [](double op, double a, double b, double c) {
    auto r = std::make_unique<Rig>("Integer Math");
    r->Set(0, I(static_cast<long long>(op))); r->Set(1, N(a)); r->Set(2, N(b)); r->Set(3, N(c));
    r->node->inputs[0].user_value = N(op);
    r->Solve();
    return r;
  };
  // Reference by search from the definitions.
  auto ref_floor_q = [](long long a, long long b) {  // the q with q <= a/b < q+1
    for (long long q = -200; q <= 200; ++q) {
      // compare q <= a/b < q+1 without dividing: multiply by |b| (and flip by the sign of b)
      const long long s = b > 0 ? 1 : -1, ab = std::llabs(b);
      if (q * ab <= a * s && a * s < (q + 1) * ab) return q;
    }
    return 0LL;
  };
  auto ref_trunc_rem = [](long long a, long long b) {  // r with |r| < |b|, r = 0 or sign(r) = sign(a), and (a - r) a multiple of b
    for (long long r = -std::llabs(b) + 1; r < std::llabs(b); ++r) {
      if ((r == 0 || (r < 0) == (a < 0)) && ((a - r) % b == 0)) return r;
    }
    return 999999LL;
  };
  auto ref_gcd = [](long long a, long long b) {
    long long best = 0;
    for (long long d = 1; d <= 20; ++d) if (a % d == 0 && b % d == 0) best = d;
    return best;  // for a = b = 0 every d divides: handled by the caller
  };
  int bad = 0, total = 0;
  std::string first_bad;
  auto expect = [&](int op, long long a, long long b, long long c, long long want) {
    ++total;
    auto r = run(op, a, b, c);
    const double got = r->Num(0);
    if (!(r->node->error.empty() && got == static_cast<double>(want))) { if (!bad++) first_bad = "op " + std::to_string(op) + " a " + std::to_string(a) + " b " + std::to_string(b) + " c " + std::to_string(c) + " want " + std::to_string(want) + " got " + Join({got}); }
  };
  for (long long a = -9; a <= 9; ++a)
    for (long long b = -9; b <= 9; ++b) {
      expect(0, a, b, 0, a + b);
      expect(1, a, b, 0, a - b);
      expect(2, a, b, 0, a * b);
      if (b != 0) {
        const long long q = ref_floor_q(a, b);
        expect(3, a, b, 0, q);
        expect(4, a, b, 0, a - b * q);
        expect(5, a, b, 0, ref_trunc_rem(a, b));
      }
      if (b >= 0) { long long p = 1; for (long long i = 0; i < b; ++i) p *= a; expect(6, a, b, 0, p); }
      expect(7, a, b, 0, a < b ? a : b);
      expect(8, a, b, 0, a > b ? a : b);
      expect(9, a, b, 0, a < 0 ? -a : a);
      expect(10, a, b, 0, -a);
      expect(11, a, b, 0, a > 0 ? 1 : (a < 0 ? -1 : 0));
      expect(12, a, b, 0, (a == 0 && b == 0) ? 0 : ref_gcd(std::llabs(a), std::llabs(b)));
      for (long long c : {-3LL, 0LL, 5LL}) expect(13, a, b, c, a * b + c);
    }
  Chk(bad == 0, "every operation over every pair A, B in -9..9 (and C in -3, 0, 5) matches the reference (" + std::to_string(bad) + " of " + std::to_string(total) + " differ; first: " + first_bad + ")");
  // spot checks written out by hand
  {
    auto v = [&](int op, double a, double b) { return run(op, a, b, 0)->Num(0); };
    Chk(v(3, -7, 2) == -4 && v(3, 7, -2) == -4 && v(3, -7, -2) == 3 && v(3, 7, 2) == 3, "floor division: -7/2 = -4, 7/-2 = -4, -7/-2 = 3, 7/2 = 3");
    Chk(v(4, -7, 2) == 1 && v(4, 7, -2) == -1 && v(4, -7, -2) == -1 && v(4, 7, 2) == 1, "floored modulo takes the sign of B: -7 mod 2 = 1, 7 mod -2 = -1, -7 mod -2 = -1, 7 mod 2 = 1");
    Chk(v(5, -7, 2) == -1 && v(5, 7, -2) == 1 && v(5, -7, -2) == -1 && v(5, 7, 2) == 1, "truncated modulo takes the sign of A: -7 rem 2 = -1, 7 rem -2 = 1, -7 rem -2 = -1, 7 rem 2 = 1");
    Chk(v(6, 0, 0) == 1 && v(6, 2, 10) == 1024 && v(6, -3, 3) == -27 && v(6, -3, 4) == 81, "powers: 0^0 = 1, 2^10 = 1024, (-3)^3 = -27, (-3)^4 = 81");
    Chk(v(12, 12, 18) == 6 && v(12, -12, 18) == 6 && v(12, 0, -5) == 5 && v(12, 0, 0) == 0 && v(12, 17, 5) == 1, "gcd: gcd(12,18) = 6, gcd(-12,18) = 6, gcd(0,-5) = 5, gcd(0,0) = 0, gcd(17,5) = 1");
    Chk(run(13, 3, 4, 5)->Num(0) == 17 && run(13, -3, 4, 5)->Num(0) == -7, "multiply add: 3 x 4 + 5 = 17, -3 x 4 + 5 = -7");
    Chk(run(9, -6, 0, 0)->node->error.empty() && run(9, -6, 0, 0)->Num(0) == 6, "absolute value works with B = 0 and C = 0");
  }
  {
    const double two52 = 4503599627370496.0, two53 = 9007199254740992.0;
    auto ok = [&](int op, double a, double b, double want) { auto r = run(op, a, b, 0); return r->node->error.empty() && r->Num(0) == want; };
    auto flagged = [&](int op, double a, double b) { auto r = run(op, a, b, 0); return Flagged(*r); };
    Chk(ok(0, two52, two52, two53), "2^52 + 2^52 = 2^53 is accepted");
    Chk(ok(2, two53, 1, two53), "2^53 x 1 = 2^53 is accepted (an operand of exactly 2^53 is allowed)");
    Chk(flagged(2, 67108864.0, 134217729.0), "2^26 x (2^27 + 1) is beyond 2^53: flagged");
    Chk(ok(2, 67108864.0, 134217728.0, two53), "2^26 x 2^27 = 2^53 is accepted");
    Chk(ok(3, -9007199254740991.0, 2, -4503599627370496.0), "(-9007199254740991) floor-divided by 2 is -4503599627370496");
    Chk(ok(1, 9007199254740991.0, -1, two53), "9007199254740991 - (-1) = 2^53 is accepted");
    Chk(ok(6, 3, 33, 5559060566555523.0) && flagged(6, 3, 34), "3^33 = 5559060566555523 is exact and 3^34 is flagged");
    Chk(ok(6, -2, 53, -two53) && flagged(6, -2, 54), "(-2)^53 = -2^53 is accepted and (-2)^54 is flagged");
    Chk(ok(6, 1, 1000000000.0, 1) && ok(6, -1, 1000000001.0, -1) && ok(6, -1, 1000000000.0, 1) && ok(6, 0, 5, 0), "1^1000000000 = 1, (-1)^1000000001 = -1, (-1)^1000000000 = 1 and 0^5 = 0");
    Chk(flagged(0, two53, 1), "2^53 + 1 is beyond 2^53: flagged");
    Chk(flagged(0, -two53, -1), "-2^53 - 1 is beyond 2^53: flagged");
    Chk(flagged(10, two53 + 2, 0) && flagged(0, 5, two53 + 2), "an operand beyond 2^53 is flagged");
  }
  {
    const int div_ops[] = {3, 4, 5};
    for (int op : div_ops) Chk(Flagged(*run(op, 7, 0, 0)), "operation " + std::to_string(op) + " by zero is flagged, no output");
    Chk(Flagged(*run(6, 2, -1, 0)), "a negative power is flagged");
    Chk(Flagged(*run(-1, 2, 2, 0)) && Flagged(*run(14, 2, 2, 0)) && Flagged(*run(2.5, 2, 2, 0)), "Operation -1, 14 and 2.5 are flagged");
    Chk(Flagged(*run(0, 2.5, 2, 0)) && Flagged(*run(0, 2, 2.5, 0)) && Flagged(*run(13, 2, 2, 0.5)), "an operand of 2.5 is flagged in A, B and C");
    Chk(Flagged(*run(0, std::nan(""), 2, 0)), "not-a-number is flagged");
  }
  {
    Rig d("Integer Math");
    d.Solve();
    Chk(d.node->error.empty() && d.Num(0) == 0 && d.Item(0).kind == Kind::Integer, "the defaults: 0 + 0 = 0");
  }
  {
    Rig r("Integer Math");
    r.Set(0, I(3));
    r.FeedNums(1, {7, -7, 9});
    r.FeedNums(2, {2, 2});
    r.Solve();
    // lists pair element by element, the shorter list repeating its last item: 7//2, -7//2, 9//2
    Chk(SameNums(r.Numbers(0), {3, -4, 4}, 0), "lists pair item by item: floor division of [7, -7, 9] by [2, 2] -> [3, -4, 4] (got " + Join(r.Numbers(0)) + ")");
  }
  {
    Rig r("Integer Math");
    r.Set(0, I(4)); r.Set(1, I(-7)); r.Set(2, I(2));
    BothWays(r, "Integer Math settings", [&](Rig& x, const std::string& what) { Chk(x.node->error.empty() && x.Num(0) == 1, what + ": floored modulo -7 mod 2 = 1"); });
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0429 Replace String: find and replace in text.
// Clauses: (1) ports: String, Find, Replace (text) in; String out; category Blender Geometry > Utilities; defaults all empty text; (2) every occurrence of Find is replaced, from left to right without overlap, and the replacement is not searched again: hello world, o -> 0 gives hell0 w0rld; aaa, aa -> b gives ba (the last a stays);
// aaaa, aa -> b gives bb; abababa, aba -> X gives XbX; aXa, a -> aa gives aaXaa; aaa, a -> aa gives aaaaaa; a.b.c, . -> :: gives a::b::c; (3) an empty Replace deletes the occurrences: abcabc, b -> (nothing) gives acac; a Find that is not present, longer than the string or
// the whole string gives the string or, when it is the whole string, the replacement; an empty String stays empty; (4) an empty Find changes nothing; (5) the search is case sensitive: Abc, a -> x gives Abc; (6) text is handled as UTF-8 bytes whole: cafe with an accented e twice, replacing the accented e by e, gives plain cafe cafe;
// replacing the two-byte letter does not cut a neighbouring letter; (7) spaces, tabs, line breaks, quotes and backslashes pass through unchanged and can be searched; (8) checked against a separate character-by-character reference on all 3-letter strings over {a, b} against every Find of length 1 to 2 over {a, b} with the Replace texts "", "x" and "bb";
// (9) a value that is not text in String, Find or Replace is flagged with no output; (10) lists pair item by item; (11) the same after .dflow save and load.
D8_EXTRA_TEST(Sq21FlowReplaceStringReplacesNonOverlappingOccurrences) {
  Chk(InPalette("Replace String", "Blender Geometry", "Utilities"), "Replace String is in the palette under Blender Geometry > Utilities");
  Chk(Palette("Replace String") && PortSignature(Palette("Replace String")->inputs) == "String:Text:item, Find:Text:item, Replace:Text:item" && PortSignature(Palette("Replace String")->outputs) == "String:Text:item", "Replace String: the ports, in order, with their kinds");
  auto run = [](const std::string& s, const std::string& f, const std::string& rep) {
    auto r = std::make_unique<Rig>("Replace String");
    r->Set(0, T(s)); r->Set(1, T(f)); r->Set(2, T(rep));
    r->Solve();
    return r;
  };
  struct Row { const char* name; std::string s, f, rep, want; };
  const Row rows[] = {
      {"zeros", "hello world", "o", "0", "hell0 w0rld"},
      {"overlap 3", "aaa", "aa", "b", "ba"},
      {"overlap 4", "aaaa", "aa", "b", "bb"},
      {"aba", "abababa", "aba", "X", "XbX"},
      {"not rescanned", "aXa", "a", "aa", "aaXaa"},
      {"grow", "aaa", "a", "aa", "aaaaaa"},
      {"dots", "a.b.c", ".", "::", "a::b::c"},
      {"delete", "abcabc", "b", "", "acac"},
      {"absent", "abc", "d", "X", "abc"},
      {"longer find", "ab", "abc", "X", "ab"},
      {"whole string", "abc", "abc", "", ""},
      {"whole string replaced", "abc", "abc", "xyz", "xyz"},
      {"empty string", "", "a", "b", ""},
      {"empty find", "abc", "", "X", "abc"},
      {"empty find empty string", "", "", "X", ""},
      {"case", "Abc", "a", "x", "Abc"},
      {"case match", "Abc", "A", "x", "xbc"},
      {"utf8", "caf\xC3\xA9 caf\xC3\xA9", "\xC3\xA9", "e", "cafe cafe"},
      {"utf8 target", "na\xC3\xAFve", "a", "o", "no\xC3\xAFve"},
      {"utf8 not partial", "\xC3\xA9\xC3\xA8", "\xC3\xA8", "x", "\xC3\xA9x"},
      {"white space", "a b\tc\nd", "\t", "\\t", "a b\\tc\nd"},
      {"quotes", "say \"hi\" 'x'", "\"", "'", "say 'hi' 'x'"},
      {"backslash", "C:\\dir\\file", "\\", "/", "C:/dir/file"},
      {"newline find", "l1\nl2\nl3", "\n", " | ", "l1 | l2 | l3"},
      {"space ends", "  x  ", " ", "_", "__x__"},
      {"replace contains find", "ab", "a", "aab", "aabb"},
  };
  for (const Row& w : rows) {
    Rig r("Replace String");
    if (!r.node) { Chk(false, "Replace String can be added to a graph"); return; }
    r.Set(0, T(w.s)); r.Set(1, T(w.f)); r.Set(2, T(w.rep));
    BothWays(r, std::string("Replace String ") + w.name, [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Text && v.text == w.want, what + ": the result is the hand-worked text (got [" + v.text + "])");
    });
  }
  {
    // reference: walk the string index by index, comparing with the Find text at each place
    auto reference = [](const std::string& s, const std::string& f, const std::string& rep) {
      if (f.empty()) return s;
      std::string out;
      size_t i = 0;
      while (i < s.size()) {
        if (s.compare(i, f.size(), f) == 0 && i + f.size() <= s.size()) { out += rep; i += f.size(); }
        else { out += s[i]; ++i; }
      }
      return out;
    };
    std::vector<std::string> strs, finds;
    for (int len = 0; len <= 3; ++len)
      for (int m = 0; m < (1 << len); ++m) { std::string t; for (int k = 0; k < len; ++k) t += (m >> k & 1) ? 'b' : 'a'; strs.push_back(t); if (len >= 1 && len <= 2) finds.push_back(t); }
    int bad = 0, total = 0;
    std::string first;
    for (const std::string& s : strs)
      for (const std::string& f : finds)
        for (const char* rep : {"", "x", "bb"}) {
          ++total;
          auto r = run(s, f, rep);
          if (!(r->node->error.empty() && r->Item(0).text == reference(s, f, rep))) { if (!bad++) first = "[" + s + "][" + f + "][" + rep + "] got [" + r->Item(0).text + "] want [" + reference(s, f, rep) + "]"; }
        }
    Chk(bad == 0, "all " + std::to_string(total) + " small strings, finds and replacements agree with the character-by-character reference (" + std::to_string(bad) + " differ; first " + first + ")");
  }
  {
    Rig d("Replace String");
    d.Solve();
    const Value v = d.Item(0);
    Chk(d.node->error.empty() && v.kind == Kind::Text && v.text.empty(), "the defaults: empty text in, empty text out");
  }
  {
    for (int port = 0; port < 3; ++port) {
      Rig r("Replace String");
      r.Set(0, T("abc")); r.Set(1, T("b")); r.Set(2, T("x"));
      r.Set(port, N(5));
      r.Solve();
      Chk(Flagged(r), "a number in input " + std::to_string(port) + " is flagged, no output");
    }
  }
  {
    Rig r("Replace String");
    r.FeedList(0, {T("a-b"), T("c-d-e")});
    r.Set(1, T("-")); r.Set(2, T("+"));
    r.Solve();
    const std::vector<Value> v = r.Items(0);
    Chk(v.size() == 2 && v[0].text == "a+b" && v[1].text == "c+d+e", "a list of strings gives a list of results in order");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
