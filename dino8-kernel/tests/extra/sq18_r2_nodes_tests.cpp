// SQ18 squad r2: repair tests for Grasshopper-style flow components whose mutation gate left survivors. Every test builds a real Flow graph around ONE
// component (the same rig as sq6_nodes_*.cpp), solves it, saves it to .dflow text, reloads it into a fresh graph and solves again; the expected values are
// derived in the comment above each test from definitions or closed forms and never read back from the component.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

bool VecIs(const Value& v, double x, double y, double z, double tol = 1e-12) {
  return v.kind == Kind::Vector && Near(v.point.x, x, tol) && Near(v.point.y, y, tol) && Near(v.point.z, z, tol);
}

// A bilinear patch over [0,1]^2 with the four corner points z(0,0), z(1,0), z(0,1), z(1,1) (x = u, y = v).
dino8::kernel::NurbsSurface Patch(double z00, double z10, double z01, double z11) {
  ON_NurbsSurface ns(3, false, 2, 2, 2, 2);
  ns.MakeClampedUniformKnotVector(0, 1.0);
  ns.MakeClampedUniformKnotVector(1, 1.0);
  ns.SetCV(0, 0, ON_3dPoint(0, 0, z00));
  ns.SetCV(1, 0, ON_3dPoint(1, 0, z10));
  ns.SetCV(0, 1, ON_3dPoint(0, 1, z01));
  ns.SetCV(1, 1, ON_3dPoint(1, 1, z11));
  dino8::kernel::NurbsSurface s;
  s.raw() = ns;
  return s;
}

dino8::kernel::NurbsCurve Line345() {
  ON_NurbsCurve nc(3, false, 2, 2);
  nc.SetCV(0, ON_3dPoint(0, 0, 0));
  nc.SetCV(1, ON_3dPoint(3, 4, 0));  // length 5
  nc.SetKnot(0, 0.0);
  nc.SetKnot(1, 1.0);
  dino8::kernel::NurbsCurve c;
  c.raw() = nc;
  return c;
}

dino8::kernel::NurbsCurve Line345On(double lo, double hi) {
  ON_NurbsCurve nc(3, false, 2, 2);
  nc.SetCV(0, ON_3dPoint(0, 0, 0));
  nc.SetCV(1, ON_3dPoint(3, 4, 0));  // length 5
  nc.SetKnot(0, lo);
  nc.SetKnot(1, hi);
  dino8::kernel::NurbsCurve c;
  c.raw() = nc;
  return c;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-VECTOR-0012 Vector Mass Addition: items that are not vectors are left out of the sum.
// Oracle: component-wise sum of the vector items only. List [(1,0,0), "abc", true, (0,2,0), (0,0,-3)]: the text "abc" and the boolean are not vectors (a number would count as (n,n,n));
// the vectors sum to (1,2,-3) with running sums (1,0,0), (1,2,0), (1,2,-3), so three partial results, not two (which a stop at the first non-vector gives).
D8_EXTRA_TEST(Sq18R2VectorMassAdditionLeavesOutNonVectors) {
  Rig r("Vector Mass Addition");
  r.FeedList(0, {V(1, 0, 0), T("abc"), B(true), V(0, 2, 0), V(0, 0, -3)});
  BothWays(r, "Vector Mass Addition with junk", [&](Rig& x, const std::string& w) {
    const std::vector<Value> part = x.Items(1);
    Chk(x.Items(0).size() == 1 && VecIs(x.Items(0)[0], 1, 2, -3), w + ": the total is (1,2,-3)");
    Chk(part.size() == 3 && VecIs(part[0], 1, 0, 0) && VecIs(part[1], 1, 2, 0) && VecIs(part[2], 1, 2, -3), w + ": running sums (1,0,0) (1,2,0) (1,2,-3)");
  });
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SURFACE-0012 Is Planar: a tolerance far below the default is honoured.
// Oracle: the patch z = h x y over the unit square (corner heights 0, 0, 0, h). Its best plane is z = (h/2)(x + y) - h/4: the height error h (x - 1/2)(y - 1/2)
// is largest at the four corners, h/4 (all four corners are equally far, so no plane does better). With h = 2e-9 the surface is 5e-10 away from every
// plane: not planar at tolerance 1e-11 (below 5e-10), planar at tolerance 1e-8 (above it).
D8_EXTRA_TEST(Sq18R2IsPlanarHonoursTolerancesBelowOneNanometre) {
  Rig r("Is Planar");
  r.Feed(0, L({Value::Surface(Patch(0, 0, 0, 2e-9))}));
  r.Set(1, N(1e-11));
  r.Solve();
  Chk(r.Items(0).size() == 1 && r.Items(0)[0].num == 0, "a patch 5e-10 off every plane is not planar at tolerance 1e-11");
  r.Set(1, N(1e-8));
  r.Solve();
  Chk(r.Items(0).size() == 1 && r.Items(0)[0].num == 1, "the same patch is planar at tolerance 1e-8");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0032 Repeat Data: the smallest positive length with nothing to repeat, and the largest length allowed.
// Oracle: result[i] = data[i mod |data|] needs a data item for every result item, so Length 1 with empty data has no answer: flagged, no output (not
// only Length 3). A Length of exactly 1000000 (the documented limit) is answered with one item per index: all 1000000 items of the single-item list [4.25].
D8_EXTRA_TEST(Sq18R2RepeatDataOneFromNothingAndTheLimit) {
  Rig e("Repeat Data");
  e.Set(1, I(1));
  e.Solve();
  Chk(!e.node->error.empty() && e.Out(0).ItemCount() == 0, "empty data with length 1 is flagged and gives no output");
  Rig big("Repeat Data");
  big.FeedNums(0, {4.25});
  big.Set(1, I(1000000));
  big.Solve();
  Chk(big.node->error.empty() && big.Out(0).ItemCount() == 1000000 && Near(big.Num(0, 0), 4.25, 0.0) && Near(big.Num(0, 999999), 4.25, 0.0), "length 1000000 gives 1000000 items");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0069 Flip Matrix: nothing to transpose gives nothing, without an error.
// Oracle: the transpose of a matrix with no rows has no columns: an unconnected input and a tree with no branches give an empty result and no message.
D8_EXTRA_TEST(Sq18R2FlipMatrixOfNothingIsNothing) {
  Rig r("Flip Matrix");
  r.Solve();
  Chk(r.Out(0).ItemCount() == 0 && r.node->error.empty(), "an unconnected Flip Matrix gives an empty tree and no error");
  Rig t("Flip Matrix");
  t.Feed(0, Tree());
  t.Solve();
  Chk(t.Out(0).ItemCount() == 0 && t.node->error.empty(), "an empty tree flips to an empty tree without an error");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0036 Set Intersection: items of different kinds are never the same item.
// Oracle: an item is in both sets when an item of the other set is equal to it by kind and value (a number is not a text, a point is not a text). Set A
// [0, "zero", (0,0,0)], Set B ["zero", "other"]: only "zero" is in both. A number 0 must not match the text "zero" (a text has no number), and a point
// must not match a text either. Number 0 and Integer 0 are the same number.
D8_EXTRA_TEST(Sq18R2SetIntersectionKindsDoNotMix) {
  Rig r("Set Intersection");
  r.FeedList(0, {N(0), T("zero"), P(0, 0, 0)});
  r.FeedList(1, {T("zero"), T("other")});
  BothWays(r, "Set Intersection mixed", [&](Rig& x, const std::string& w) {
    const std::vector<Value> out = x.Items(0);
    Chk(out.size() == 1 && out[0].kind == Kind::Text && out[0].text == "zero", w + ": only the text \"zero\" is in both sets");
  });
  Rig q("Set Intersection");
  q.FeedList(0, {T("zero"), N(0), P(1, 2, 3)});
  q.FeedList(1, {I(0), P(1, 2, 3), N(5)});
  q.Solve();
  const std::vector<Value> o = q.Items(0);
  Chk(o.size() == 2 && o[0].kind == Kind::Number && o[0].num == 0 && o[1].kind == Kind::Point && o[1].point.x == 1 && o[1].point.y == 2 && o[1].point.z == 3,
      "Set A [\"zero\", 0, (1,2,3)] with Set B [integer 0, (1,2,3), 5] gives [0, (1,2,3)] in the order of Set A");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0020 Item Index: items of different kinds are not equal, and a missing item is reported.
// Oracle: the index of the first EQUAL item, equal meaning the same kind and value (numbers by value, text by content, points by coordinates), -1 when none.
// List ["a", 0, (0,0,0)]: 0 is at index 1 (the text "a" is not 0), the point (0,0,0) at 2 (the number 0 is not a point), "a" at 0, the point (5,5,5) and the
// number 7 and the text "z" are absent (-1). The component warns exactly when the item is not found.
D8_EXTRA_TEST(Sq18R2ItemIndexKindsDoNotMixAndMissingItemWarns) {
  struct Q { Value item; double idx; };
  const Q qs[] = {{N(0), 1}, {P(0, 0, 0), 2}, {T("a"), 0}, {P(5, 5, 5), -1}, {N(7), -1}, {T("z"), -1}};
  for (const Q& q : qs) {
    Rig r("Item Index");
    r.FeedList(0, {T("a"), N(0), P(0, 0, 0)});
    r.Set(1, q.item);
    r.Solve();
    Chk(SameNums(r.Numbers(0), {q.idx}, 0.0), "mixed list: index " + Join({q.idx}) + " got " + Join(r.Numbers(0)));
    Chk(r.node->warning.empty() == (q.idx >= 0), std::string("a warning is given exactly when the item is missing (index ") + Join({q.idx}) + ")");
    Chk(r.node->error.empty(), "a missing item is not an error");
  }
  // Index 0 is a found item (no warning), not a missing one.
  Rig z("Item Index");
  z.FeedNums(0, {9, 8});
  z.Set(1, N(9));
  z.Solve();
  Chk(SameNums(z.Numbers(0), {0}, 0.0) && z.node->warning.empty(), "index 0 is a hit without a warning");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-VECTOR-0061 Rectangular (Vector > Grid): the extent limits, 0 to 100 cells on each side.
// Oracle: (2 Ex + 1) x (2 Ey + 1) points and (2 Ex) x (2 Ey) cells. Extent X = 0, Extent Y = 1: 1 x 3 = 3 points (three rows of one point) and no cells.
// Extent X = 100, Extent Y = 0: 201 x 1 points, no cells, no error (100 is the largest allowed); 101 and -1 are flagged with no output (either direction).
D8_EXTRA_TEST(Sq18R2RectangularGridExtentLimits) {
  {
    Rig r("Rectangular");
    r.Set(3, I(0)); r.Set(4, I(1));
    r.Solve();
    Chk(r.node->error.empty() && r.Out(1).ItemCount() == 3 && r.Out(1).branches.size() == 3 && r.Out(0).ItemCount() == 0, "Extent X = 0, Y = 1: three points in three rows, no cells");
  }
  {
    Rig r("Rectangular");
    r.Set(3, I(100)); r.Set(4, I(0));
    r.Solve();
    Chk(r.node->error.empty() && r.Out(1).ItemCount() == 201 && r.Out(0).ItemCount() == 0, "Extent X = 100, Y = 0: 201 points, no error");
    Rig q("Rectangular");
    q.Set(3, I(0)); q.Set(4, I(100));
    q.Solve();
    Chk(q.node->error.empty() && q.Out(1).ItemCount() == 201, "Extent Y = 100 is allowed too");
  }
  {
    // Branch paths: one branch {j} per row along the plane's Y axis, numbered from 0 (row j = 0 is the lowest row, y = -Extent Y). Extent X = 1, Y = 2: five point rows
    // {0}..{4} of three points, four cell rows {0}..{3} of two cells.
    Rig r("Rectangular");
    r.Set(3, I(1)); r.Set(4, I(2));
    r.Solve();
    bool paths = r.Out(1).branches.size() == 5 && r.Out(0).branches.size() == 4;
    for (size_t j = 0; paths && j < 5; ++j) paths = r.Out(1).branches[j].path == std::vector<int>{static_cast<int>(j)} && r.Out(1).branches[j].items.size() == 3;
    for (size_t j = 0; paths && j < 4; ++j) paths = r.Out(0).branches[j].path == std::vector<int>{static_cast<int>(j)} && r.Out(0).branches[j].items.size() == 2;
    Chk(paths, "points sit in branches {0}..{4} of 3 items and cells in branches {0}..{3} of 2 items");
  }
  const struct { int ex, ey; } bad[] = {{101, 0}, {0, 101}, {-1, 0}, {0, -1}};
  for (const auto& b : bad) {
    Rig r("Rectangular");
    r.Set(3, I(b.ex)); r.Set(4, I(b.ey));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0, "extents (" + std::to_string(b.ex) + ", " + std::to_string(b.ey) + ") are flagged and give nothing");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-REVIT-CENSUS-1613 Evaluate Length: a not-a-number distance is flagged, and a finite one is answered.
// Oracle: on the straight line from (0,0,0) to (3,4,0), of length 5 (3-4-5 triangle) and domain [0,1], the distance 2.5 is the middle (1.5, 2, 0) at parameter 0.5;
// Normalized with 0.5 is the same point. The distance NaN has no point: the component flags it and gives no point, tangent or parameter (also when Normalized).
D8_EXTRA_TEST(Sq18R2EvaluateLengthFlagsANotANumberDistance) {
  const double nan_ = std::nan("");
  for (bool normalized : {false, true}) {
    Rig r("Evaluate Length");
    r.Feed(0, L({Value::Curve(Line345())}));
    r.Set(1, N(nan_));
    r.Set(2, B(normalized));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0 && r.Out(2).ItemCount() == 0,
        std::string("a NaN distance is flagged with no output (normalized ") + (normalized ? "yes" : "no") + ")");
  }
  Rig ok("Evaluate Length");
  ok.Feed(0, L({Value::Curve(Line345())}));
  ok.Set(1, N(2.5));
  ok.Solve();
  Chk(ok.node->error.empty() && ok.Out(0).ItemCount() == 1 && ok.Item(0).kind == Kind::Point && Near(ok.Item(0).point.x, 1.5, 1e-9) && Near(ok.Item(0).point.y, 2.0, 1e-9) && Near(ok.Num(2), 0.5, 1e-9),
      "the distance 2.5 on the 3-4-5 line is the point (1.5, 2, 0) at parameter 0.5");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-CURVE-0021 Length Domain: an empty Domain Start or Domain End means the curve's own start or end, whatever the domain is.
// Oracle: the straight line of length 5 on the parameter domain [-2, 3] (5 parameter units, so one unit is length 1): with only End = 1 given the part runs from the
// curve's start -2 to 1 = 3 units = length 3 (not from parameter 0); with only Start = 1 given it runs from 1 to the curve's end 3 = 2 units = length 2 (not to
// parameter 0, which would give 1); with both empty it is the whole curve, 5. On the domain [-5, -1] (length 5 over 4 units, 1.25 per unit): only Start = -4 gives
// 3 units = 3.75, only End = -4 gives 1 unit = 1.25.
D8_EXTRA_TEST(Sq18R2LengthDomainEmptyEndsMeanTheCurveEnds) {
  struct Q { double lo, hi; double a, b; double want; };
  const double nan_ = std::nan("");
  const Q qs[] = {{-2, 3, nan_, 1, 3.0}, {-2, 3, 1, nan_, 2.0}, {-2, 3, nan_, nan_, 5.0}, {-5, -1, -4, nan_, 3.75}, {-5, -1, nan_, -4, 1.25}};
  for (const Q& q : qs) {
    Rig r("Length Domain");
    r.Feed(0, L({Value::Curve(Line345On(q.lo, q.hi))}));
    if (!std::isnan(q.a)) r.Set(1, N(q.a));
    if (!std::isnan(q.b)) r.Set(2, N(q.b));
    BothWays(r, "Length Domain empty ends", [&](Rig& x, const std::string& w) {
      Chk(x.node->error.empty() && x.Out(0).ItemCount() == 1 && Near(x.Num(0), q.want, 1e-9),
          w + ": domain [" + std::to_string(q.lo) + ", " + std::to_string(q.hi) + "] gives length " + std::to_string(q.want) + ", got " + std::to_string(x.Num(0)));
    });
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0092 Closest Number: not-a-number members are no candidates.
// Oracle: the member with the smallest |s - target| among the NUMBERS of the set (a not-a-number is no number and has no distance). Set [NaN, 5, 7, NaN], target 6:
// distances -, 1, 1, - -> a tie between 5 and 7, the first wins: 5 at index 1 (an index counts the NaN at position 0). Set [NaN, 9, NaN, 8.5] target 2: distances
// -, 7, -, 6.5 -> 8.5 at index 3. A set with nothing but NaN has no closest number: flagged, no output.
D8_EXTRA_TEST(Sq18R2ClosestNumberSkipsNotANumber) {
  const double nan_ = std::nan("");
  {
    Rig r("Closest Number");
    r.Set(0, N(6));
    r.FeedNums(1, {nan_, 5, 7, nan_});
    BothWays(r, "Closest Number with NaN", [&](Rig& x, const std::string& w) {
      Chk(SameNums(x.Numbers(0), {5}, 0.0) && SameNums(x.Numbers(1), {1}, 0.0), w + ": [NaN,5,7,NaN] target 6 gives 5 at index 1");
    });
  }
  {
    Rig r("Closest Number");
    r.Set(0, N(2));
    r.FeedNums(1, {nan_, 9, nan_, 8.5});
    r.Solve();
    Chk(SameNums(r.Numbers(0), {8.5}, 0.0) && SameNums(r.Numbers(1), {3}, 0.0), "[NaN,9,NaN,8.5] target 2 gives 8.5 at index 3");
  }
  {
    Rig r("Closest Number");
    r.Set(0, N(2));
    r.FeedNums(1, {nan_, nan_});
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0, "a set of nothing but NaN is flagged and gives no output");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0002 Bounds 2D: items that are not points are left out and the rest still counts.
// Oracle: U range = [min x, max x] and V range = [min y, max y] over the POINT items, the z coordinate ignored. List [(1,5,0), "junk", (-3,2,9), (4,-6,1)]: the
// text is no point; x runs over {1,-3,4} -> [-3,4] and y over {5,2,-6} -> [-6,5]. (A stop at the first non-point would give [1,1] and [5,5].)
D8_EXTRA_TEST(Sq18R2Bounds2DSkipsNonPoints) {
  Rig r("Bounds 2D");
  r.FeedList(0, {P(1, 5, 0), T("junk"), P(-3, 2, 9), P(4, -6, 1)});
  BothWays(r, "Bounds 2D with junk", [&](Rig& x, const std::string& w) {
    Chk(Near(x.Num(0), -3, 0) && Near(x.Num(1), 4, 0) && Near(x.Num(2), -6, 0) && Near(x.Num(3), 5, 0), w + ": U [-3,4], V [-6,5]");
  });
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-CURVE-0051 Rectangle 3Pt: the height vector may have a z component.
// Oracle: A (0,0,0), B (4,0,0), C (1,2,3): AB = (4,0,0), AC = (1,2,3), the part of AC along AB is (1,0,0), so h = AC - (1,0,0) = (0,2,3), |h| = sqrt 13.
// Corners A, B, B + h, A + h = (0,0,0) (4,0,0) (4,2,3) (0,2,3); perimeter 2 (4 + sqrt 13). A second case with the line along y: A (1,1,1), B (1,5,1), C (4,3,-2):
// AB = (0,4,0), AC = (3,2,-3), h = (3,0,-3), |h| = sqrt 18; corners (1,1,1) (1,5,1) (4,5,-2) (4,1,-2), perimeter 2 (4 + sqrt 18).
D8_EXTRA_TEST(Sq18R2Rectangle3PtHeightWithAllComponents) {
  struct Q { double a[3], b[3], c[3], c2[3], c3[3]; double h; };
  const Q qs[] = {{{0, 0, 0}, {4, 0, 0}, {1, 2, 3}, {4, 2, 3}, {0, 2, 3}, std::sqrt(13.0)}, {{1, 1, 1}, {1, 5, 1}, {4, 3, -2}, {4, 5, -2}, {4, 1, -2}, std::sqrt(18.0)}};
  for (const Q& q : qs) {
    Rig r("Rectangle 3Pt");
    r.Set(0, P(q.a[0], q.a[1], q.a[2])); r.Set(1, P(q.b[0], q.b[1], q.b[2])); r.Set(2, P(q.c[0], q.c[1], q.c[2]));
    BothWays(r, "Rectangle 3Pt 3D", [&](Rig& x, const std::string& w) {
      bl::Poly poly;
      const bool ok = x.Items(0).size() == 1 && bl::CurvePoly(x.Items(0)[0], poly) && poly.closed && poly.pts.size() == 4;
      Chk(ok, w + ": a closed 4-corner curve comes out");
      if (!ok) return;
      auto at = [&](size_t k, const double* e) { return Near(poly.pts[k].x, e[0], 1e-9) && Near(poly.pts[k].y, e[1], 1e-9) && Near(poly.pts[k].z, e[2], 1e-9); };
      Chk(at(0, q.a) && at(1, q.b) && at(2, q.c2) && at(3, q.c3), w + ": the corners A, B, B + h, A + h with the full 3D height vector");
      const double ab = std::sqrt((q.b[0] - q.a[0]) * (q.b[0] - q.a[0]) + (q.b[1] - q.a[1]) * (q.b[1] - q.a[1]) + (q.b[2] - q.a[2]) * (q.b[2] - q.a[2]));
      Chk(Near(x.Num(1), 2 * (ab + q.h), 1e-9), w + ": perimeter 2 (|AB| + |h|)");
    });
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0096 Prime Test: the documented limit of 9e15 (an exact double, below 2^53 = 9007199254740992).
// Oracle: the component answers for every whole number of absolute value at most 9e15 and flags the larger ones. 9000000000000000 = 9 x 10^15 is even, so it is
// not prime and no error is given (the limit itself is inside); 9000000000000001 is above the limit: flagged, no output; the same for -9000000000000001.
// 8999999999999999 = 9 x 10^15 - 1 is below the limit: it is answered without an error (no claim is made on its primality).
D8_EXTRA_TEST(Sq18R2PrimeTestLimit) {
  {
    Rig r("Prime Test");
    r.Set(0, N(9000000000000000.0));
    r.Solve();
    Chk(r.node->error.empty() && r.Out(0).ItemCount() == 1 && r.Item(0).kind == Kind::Boolean && r.Item(0).num == 0, "9e15 itself is inside the limit and not prime (even)");
  }
  for (double v : {9000000000000001.0, -9000000000000001.0}) {
    Rig r("Prime Test");
    r.Set(0, N(v));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "a number above 9e15 in size is flagged and gives no output");
  }
  {
    // nothing wired and nothing typed: the Number input holds its default 2, the smallest prime, so the answer is True
    Rig d("Prime Test");
    d.Solve();
    Chk(d.node->error.empty() && d.Out(0).ItemCount() == 1 && d.Item(0).num == 1, "with no number given the default 2 is tested: prime");
    const NodeDef* pd = Palette("Prime Test");
    Chk(pd && pd->inputs.size() == 1 && pd->inputs[0].def.num == 2, "the Number input defaults to 2, the smallest prime");
  }
  Rig q("Prime Test");
  q.Set(0, N(8999999999999999.0));
  q.Solve();
  Chk(q.node->error.empty() && q.Out(0).ItemCount() == 1, "a number just below the limit is answered");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0032 Repeat Data: the length -1 is refused, and the default length is 1.
// Oracle: a length below 0 has no list: Length -1 is flagged and gives nothing (also for data that is there). With nothing typed in Length the default is 1, so the
// data ["a", "b"] gives the one item "a".
D8_EXTRA_TEST(Sq18R2RepeatDataMinusOneAndDefaultLength) {
  Rig m("Repeat Data");
  m.FeedList(0, {T("a"), T("b")});
  m.Set(1, I(-1));
  m.Solve();
  Chk(!m.node->error.empty() && m.Out(0).ItemCount() == 0, "length -1 is flagged and gives no output");
  Rig d("Repeat Data");
  d.FeedList(0, {T("a"), T("b")});
  d.Solve();
  Chk(d.node->error.empty() && d.Out(0).ItemCount() == 1 && d.Item(0).AsText() == "a", "with no length given the default 1 repeats the data to one item: \"a\"");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-CURVE-0063 Bezier Span: a tangent input that holds no vector is read as the default tangent (3, 0, 0).
// Oracle: with the default Start (0,0,0) and End (10,0,0), and both tangents the default (3,0,0): the control points are P0, P0 + T0/3, P1 - T1/3, P1 =
// (0,0,0) (1,0,0) (9,0,0) (10,0,0), and B(0.5) = h10 T0 + h01 P1 + h11 T1 with h10 = 1/8, h01 = 1/2, h11 = -1/8: x = 3/8 + 5 - 3/8 = 5. A Start Tangent that is the
// text "x" and an End Tangent that is the boolean True are no vectors and give exactly this span.
D8_EXTRA_TEST(Sq18R2BezierSpanUnusableTangentsTakeTheDefault) {
  Rig r("Bezier Span");
  r.Set(1, T("x"));
  r.Set(2, B(true));
  r.Solve();
  const Value it = r.Item(0);
  const ON_NurbsCurve* nc = it.kind == Kind::Curve && it.curve ? &it.curve->raw() : nullptr;
  Chk(r.node->error.empty() && nc != nullptr && nc->CVCount() == 4, "a span comes out");
  if (!nc || nc->CVCount() != 4) return;
  ON_3dPoint cv[4];
  for (int k = 0; k < 4; ++k) nc->GetCV(k, cv[k]);
  const double want[4][3] = {{0, 0, 0}, {1, 0, 0}, {9, 0, 0}, {10, 0, 0}};
  bool ok = true;
  for (int k = 0; k < 4; ++k) ok = ok && Near(cv[k].x, want[k][0], 1e-12) && Near(cv[k].y, want[k][1], 1e-12) && Near(cv[k].z, want[k][2], 1e-12);
  Chk(ok, "the control points are (0,0,0) (1,0,0) (9,0,0) (10,0,0): both tangents are the default (3,0,0)");
  const ON_3dPoint mid = nc->PointAt(nc->Domain().ParameterAt(0.5));
  Chk(Near(mid.x, 5.0, 1e-12) && Near(mid.y, 0.0, 1e-12) && Near(mid.z, 0.0, 1e-12), "the middle of the span is (5,0,0)");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-CURVE-0047 Arc SED: a Direction input that holds no vector is read as the default direction (1, 0, 0).
// Oracle: the circle that leaves Start (0,0,0) along +x and passes through End (10,10,0) has its centre on the normal to the direction at Start, the y axis, at (0, c, 0):
// equal distances to Start and End give c^2 = 100 + (10 - c)^2, so c = 10, radius 10, and End is a quarter turn round: Angle = pi/2. With the default Start and End and a
// Direction that is the text "x" (no vector) the component gives exactly that arc: radius 10, angle pi/2, and the arc passes through (10,10,0) at its end.
D8_EXTRA_TEST(Sq18R2ArcSedUnusableDirectionTakesTheDefault) {
  Rig r("Arc SED");
  r.Set(2, T("x"));
  r.Solve();
  Chk(r.node->error.empty() && r.Out(2).ItemCount() == 1 && Near(r.Num(2), 10.0, 1e-9) && Near(r.Num(3), 1.5707963267948966, 1e-9), "radius 10 and angle pi/2 for the default direction (1,0,0)");
  const Value it = r.Item(0);
  const ON_NurbsCurve* nc = it.kind == Kind::Curve && it.curve ? &it.curve->raw() : nullptr;
  Chk(nc != nullptr, "an arc comes out");
  if (!nc) return;
  const ON_3dPoint a = nc->PointAt(nc->Domain().Min()), b = nc->PointAt(nc->Domain().Max());
  Chk(Near(a.x, 0, 1e-9) && Near(a.y, 0, 1e-9) && Near(a.z, 0, 1e-9) && Near(b.x, 10, 1e-9) && Near(b.y, 10, 1e-9) && Near(b.z, 0, 1e-9), "the arc runs from (0,0,0) to (10,10,0)");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-XFORM-0016 Rectangular Array: an input that holds no number or no vector is read as its default (counts 3, 3, 1; units (1,0,0) (0,1,0) (0,0,1)).
// Oracle: copy (i,j,k) of the origin point is i UX + j UY + k UZ, i fastest. Count Z the text "x" (no number) is the default 1: with counts (2,2) that is 4 copies
// (0,0,0) (1,0,0) (0,1,0) (1,1,0). Unit X the text "x" is (1,0,0): counts (2,1,1) give (0,0,0) (1,0,0). Unit Y the text "x" is (0,1,0): counts (1,2,1) give (0,0,0) (0,1,0).
D8_EXTRA_TEST(Sq18R2RectangularArrayUnusableInputsTakeTheirDefaults) {
  {
    Rig r("Rectangular Array");
    r.Set(0, P(0, 0, 0)); r.Set(4, I(2)); r.Set(5, I(2)); r.Set(6, T("x"));
    r.Solve();
    const std::vector<Value> g = r.Items(0);
    Chk(r.node->error.empty() && g.size() == 4 && PointIs(g[0], 0, 0, 0) && PointIs(g[1], 1, 0, 0) && PointIs(g[2], 0, 1, 0) && PointIs(g[3], 1, 1, 0), "Count Z that is no number is 1: four copies in the plane z = 0");
  }
  {
    Rig r("Rectangular Array");
    r.Set(0, P(0, 0, 0)); r.Set(1, T("x")); r.Set(4, I(2)); r.Set(5, I(1)); r.Set(6, I(1));
    r.Solve();
    const std::vector<Value> g = r.Items(0);
    Chk(g.size() == 2 && PointIs(g[0], 0, 0, 0) && PointIs(g[1], 1, 0, 0), "Unit X that is no vector is (1,0,0)");
  }
  {
    Rig r("Rectangular Array");
    r.Set(0, P(0, 0, 0)); r.Set(2, T("x")); r.Set(4, I(1)); r.Set(5, I(2)); r.Set(6, I(1));
    r.Solve();
    const std::vector<Value> g = r.Items(0);
    Chk(g.size() == 2 && PointIs(g[0], 0, 0, 0) && PointIs(g[1], 0, 1, 0), "Unit Y that is no vector is (0,1,0)");
  }
  {
    // a Unit Z with all three components: copy k of the point (1,1,1) is (1,1,1) + k (1,2,3); counts (1,1,3) give (1,1,1) (2,3,4) (3,5,7)
    Rig r("Rectangular Array");
    r.Set(0, P(1, 1, 1)); r.Set(3, V(1, 2, 3)); r.Set(4, I(1)); r.Set(5, I(1)); r.Set(6, I(3));
    r.Solve();
    const std::vector<Value> g = r.Items(0);
    Chk(g.size() == 3 && PointIs(g[0], 1, 1, 1) && PointIs(g[1], 2, 3, 4) && PointIs(g[2], 3, 5, 7), "a slanted Unit Z (1,2,3): the layers are (1,1,1) (2,3,4) (3,5,7)");
  }
  {
    Rig r("Rectangular Array");
    r.Set(0, P(0, 0, 0)); r.Set(3, T("x")); r.Set(4, I(1)); r.Set(5, I(1)); r.Set(6, I(2));
    r.Solve();
    const std::vector<Value> g = r.Items(0);
    Chk(g.size() == 2 && PointIs(g[0], 0, 0, 0) && PointIs(g[1], 0, 0, 1), "Unit Z that is no vector is (0,0,1)");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
