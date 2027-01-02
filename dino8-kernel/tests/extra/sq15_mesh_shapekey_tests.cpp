// SQ15 mesh squad: shape keys. Relative key blending (D8-BLENDER-CENSUS-1865) and the interpolation of absolute keys (D8-BLENDER-CENSUS-1871).
//
// Relative oracle: result = basis + sum_k clamp(value_k) * weight_k * (key_k - reference_k). The numbers below are worked by hand.
// Absolute oracle: with the keys of one coordinate p0 = 0, p1 = 1, p2 = 4, p3 = 9 (k squared) the uniform Catmull-Rom cubic reproduces t^2 exactly, so
// at t = 1.5 it gives 2.25 while the straight line gives 2.5; the uniform cubic B-spline uses the weights ((1 - f)^3, 3 f^3 - 6 f^2 + 4, -3 f^3 + 3 f^2 + 3 f + 1, f^3) / 6,
// which give (0 + 4 + 4) / 6 = 4/3 at a key (t = 1) and 15.5 / 6 at t = 1.5.
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh_sq15.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;

bool At(const Point3d& p, double x, double y, double z, double tol = 1e-12) { return p.DistanceTo(Point3d(x, y, z)) < tol; }

template <typename F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

RelativeShapeKey Key(std::vector<Point3d> pts, double value) {
  RelativeShapeKey k;
  k.points = std::move(pts);
  k.value = value;
  return k;
}

}  // namespace

// Clause list: (1) with no keys the basis is returned; (2) a key at value 0.5 moves each vertex half way from the basis to the key, two keys add their offsets;
// (3) a slider value is clamped to the key's range (default 0..1: 1.5 acts as 1 and -0.5 as 0; a range -1..2 lets 1.5 and -0.5 through); (4) vertex weights scale the
// offset per vertex (weight 0 leaves the vertex alone); (5) a key measured from another key moves by the difference to that key (not to the basis) and the
// reference key's own slider does not matter; (6) a muted key does nothing; (7) different point count, weight count, a relative_to that is not -1 or a key index,
// and an empty slider range (min above max) are refused, one value (min = max) is a valid range.
D8_EXTRA_TEST(Sq15ShapeKeysRelativeBlendAddsTheWeightedOffsets) {
  const std::vector<Point3d> basis = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0)};
  const std::vector<Point3d> raise = {Point3d(0, 0, 2), Point3d(1, 0, 2), Point3d(0, 1, 0)};
  const std::vector<Point3d> shift = {Point3d(1, 0, 0), Point3d(2, 0, 0), Point3d(1, 1, 0)};
  {
    const auto out = EvaluateRelativeShapeKeys(basis, {});
    d8test::Check(out.size() == 3 && At(out[0], 0, 0, 0) && At(out[1], 1, 0, 0) && At(out[2], 0, 1, 0), "no keys: the basis comes back");
  }
  {
    const auto out = EvaluateRelativeShapeKeys(basis, {Key(raise, 0.5)});
    d8test::Check(At(out[0], 0, 0, 1) && At(out[1], 1, 0, 1) && At(out[2], 0, 1, 0), "key 'raise' at 0.5: vertices 0 and 1 half way up (z = 1), vertex 2 unchanged");
    const auto two = EvaluateRelativeShapeKeys(basis, {Key(raise, 0.5), Key(shift, 1.0)});
    d8test::Check(At(two[0], 1, 0, 1) && At(two[1], 2, 0, 1) && At(two[2], 1, 1, 0), "keys 'raise' 0.5 and 'shift' 1: the offsets add: (1,0,1), (2,0,1), (1,1,0)");
  }
  {
    const auto hi = EvaluateRelativeShapeKeys(basis, {Key(raise, 1.5)});
    const auto lo = EvaluateRelativeShapeKeys(basis, {Key(raise, -0.5)});
    d8test::Check(At(hi[0], 0, 0, 2) && At(lo[0], 0, 0, 0) && At(lo[1], 1, 0, 0), "slider 1.5 acts as 1 and -0.5 as 0 in the default range 0..1");
    RelativeShapeKey wide = Key(raise, 1.5);
    wide.slider_min = -1.0;
    wide.slider_max = 2.0;
    RelativeShapeKey neg = Key(raise, -0.5);
    neg.slider_min = -1.0;
    neg.slider_max = 2.0;
    const auto w1 = EvaluateRelativeShapeKeys(basis, {wide}), w2 = EvaluateRelativeShapeKeys(basis, {neg});
    d8test::Check(At(w1[0], 0, 0, 3) && At(w2[0], 0, 0, -1), "slider range -1..2: 1.5 gives z = 3 and -0.5 gives z = -1");
    RelativeShapeKey over = Key(raise, 5.0);
    over.slider_min = -1.0;
    over.slider_max = 2.0;
    d8test::Check(At(EvaluateRelativeShapeKeys(basis, {over})[0], 0, 0, 4), "slider 5 in the range -1..2 acts as 2: z = 4");
    RelativeShapeKey pinned = Key(raise, 1.0);
    pinned.slider_min = 0.5;
    pinned.slider_max = 0.5;
    d8test::Check(At(EvaluateRelativeShapeKeys(basis, {pinned})[0], 0, 0, 1), "a slider range of one value (0.5 to 0.5) is allowed and pins the key at 0.5: z = 1");
  }
  {
    RelativeShapeKey s = Key(shift, 1.0);
    s.vertex_weights = {1.0, 0.5, 0.0};
    const auto out = EvaluateRelativeShapeKeys(basis, {s});
    d8test::Check(At(out[0], 1, 0, 0) && At(out[1], 1.5, 0, 0) && At(out[2], 0, 1, 0), "vertex weights 1, 0.5, 0: the shift moves vertex 0 by 1, vertex 1 by 0.5 and vertex 2 not at all");
  }
  {
    // key 'up3' is measured from 'raise': (up3 - raise) = (0,0,1) at every vertex.
    const std::vector<Point3d> up3 = {Point3d(0, 0, 3), Point3d(1, 0, 3), Point3d(0, 1, 1)};
    RelativeShapeKey r = Key(raise, 0.0);
    RelativeShapeKey k = Key(up3, 1.0);
    k.relative_to = 0;
    const auto out = EvaluateRelativeShapeKeys(basis, {r, k});
    d8test::Check(At(out[0], 0, 0, 1) && At(out[1], 1, 0, 1) && At(out[2], 0, 1, 1), "key measured from another key moves by the difference to it: (0,0,1) (1,0,1) (0,1,1), whatever the reference's own slider (0)");
    r.value = 1.0;
    const auto both = EvaluateRelativeShapeKeys(basis, {r, k});
    d8test::Check(At(both[0], 0, 0, 3) && At(both[2], 0, 1, 1), "with the reference key's slider at 1 the two offsets add: z = 2 + 1 at vertex 0, 0 + 1 at vertex 2");
  }
  {
    RelativeShapeKey m = Key(raise, 1.0);
    m.mute = true;
    const auto out = EvaluateRelativeShapeKeys(basis, {m});
    d8test::Check(At(out[0], 0, 0, 0) && At(out[1], 1, 0, 0), "a muted key does nothing");
    const auto after = EvaluateRelativeShapeKeys(basis, {m, Key(shift, 1.0)});
    d8test::Check(At(after[0], 1, 0, 0) && At(after[1], 2, 0, 0) && At(after[2], 1, 1, 0), "a muted key does not stop the keys after it: the shift after a muted raise still applies");
  }
  {
    RelativeShapeKey bad_count = Key({Point3d(0, 0, 0)}, 1.0);
    RelativeShapeKey bad_w = Key(raise, 1.0);
    bad_w.vertex_weights = {1.0};
    RelativeShapeKey bad_rel = Key(raise, 1.0);
    bad_rel.relative_to = 1;
    RelativeShapeKey bad_rel2 = Key(raise, 1.0);
    bad_rel2.relative_to = -2;
    RelativeShapeKey bad_range = Key(raise, 1.0);
    bad_range.slider_min = 1.0;
    bad_range.slider_max = 0.0;
    d8test::Check(Throws([&] { EvaluateRelativeShapeKeys(basis, {bad_count}); }) && Throws([&] { EvaluateRelativeShapeKeys(basis, {bad_w}); }) && Throws([&] { EvaluateRelativeShapeKeys(basis, {bad_rel}); }) &&
                      Throws([&] { EvaluateRelativeShapeKeys(basis, {bad_rel2}); }) && Throws([&] { EvaluateRelativeShapeKeys(basis, {bad_range}); }),
                  "wrong point count, wrong weight count, relative_to out of range (1 with one key, -2) and an empty slider range are refused");
    RelativeShapeKey self = Key(raise, 1.0);
    self.relative_to = 0;
    const auto out = EvaluateRelativeShapeKeys(basis, {self});
    d8test::Check(At(out[0], 0, 0, 0), "a key measured from itself has no offset");
  }
}

// Clause list: (1) Linear between neighbouring keys (t = 1.25 gives 1.75, t = 2.5 gives 6.5, keys exactly at integer times); (2) times outside 0..n-1 clamp to the first and last
// key; (3) CatmullRom passes through the keys and is the cubic with tangent (next - previous) / 2: 2.25 at t = 1.5 where Linear gives 2.5; (4) BSpline does not pass
// through the keys: (0 + 4 + 4) / 6 at t = 1, 15.5 / 6 at 1.5; (5) at the ends the first and last key are repeated (CatmullRom 0.3125 at t = 0.5, BSpline 1/6 at t = 0);
// (6) the three coordinates and the vertices are independent; (7) one key is a constant, two keys interpolate over the single span; (8) no keys, differing point counts and a non-finite time are refused.
D8_EXTRA_TEST(Sq15ShapeKeysAbsoluteInterpolationFollowsTheCubicWeights) {
  // one vertex per key: (k^2, 2k, -k) for k = 0..3, a second vertex at the constant (5, 5, 5).
  std::vector<std::vector<Point3d>> keys;
  for (int k = 0; k < 4; ++k) keys.push_back({Point3d(k * k, 2.0 * k, -1.0 * k), Point3d(5, 5, 5)});
  const auto lin = [&](double t) { return EvaluateAbsoluteShapeKeys(keys, t, KeyInterpolation::Linear); };
  const auto cr = [&](double t) { return EvaluateAbsoluteShapeKeys(keys, t, KeyInterpolation::CatmullRom); };
  const auto bs = [&](double t) { return EvaluateAbsoluteShapeKeys(keys, t, KeyInterpolation::BSpline); };
  d8test::Check(At(lin(1.25)[0], 1.75, 2.5, -1.25) && At(lin(2.5)[0], 6.5, 5.0, -2.5) && At(lin(2.0)[0], 4, 4, -2) && At(lin(0.0)[0], 0, 0, 0) && At(lin(3.0)[0], 9, 6, -3), "Linear: t = 1.25 -> (1.75, 2.5, -1.25), 2.5 -> (6.5, 5, -2.5), keys at integer times");
  d8test::Check(At(lin(-3.0)[0], 0, 0, 0) && At(lin(10.0)[0], 9, 6, -3) && At(cr(-1.0)[0], 0, 0, 0) && At(cr(99.0)[0], 9, 6, -3) && At(bs(-5.0)[0], 1.0 / 6.0, 2.0 / 6.0, -1.0 / 6.0, 1e-9), "times outside 0..3 clamp to the first and last key (B-spline at the first key: x = 1/6)");
  d8test::Check(At(cr(1.0)[0], 1, 2, -1) && At(cr(2.0)[0], 4, 4, -2) && At(cr(0.0)[0], 0, 0, 0) && At(cr(3.0)[0], 9, 6, -3), "CatmullRom passes through every key");
  d8test::Check(At(cr(1.5)[0], 2.25, 3.0, -1.5, 1e-12) && !At(lin(1.5)[0], 2.25, 3.0, -1.5, 1e-3), "CatmullRom at t = 1.5: x = 2.25 (the cubic reproduces t^2); Linear gives 2.5 there, not 2.25");
  {
    const Point3d p = bs(1.0)[0];
    d8test::Check(std::abs(p.x - 8.0 / 6.0) < 1e-12 && std::abs(p.y - 2.0) < 1e-12 && std::abs(p.z + 1.0) < 1e-12, "BSpline at t = 1: x = (0 + 4 + 4) / 6, y = (0 + 8 + 4) / 6 = 2, z = -1 (linear data is reproduced, the squares are not)");
    const Point3d q = bs(1.5)[0];
    d8test::Check(std::abs(q.x - 15.5 / 6.0) < 1e-12 && std::abs(q.y - 3.0) < 1e-12 && std::abs(q.z + 1.5) < 1e-12, "BSpline at t = 1.5: x = 15.5 / 6, y = 3, z = -1.5");
  }
  {
    // first key repeated, f = 0.5: weights (-0.0625, 0.5625, 0.5625, -0.0625) on the keys (0, 0, 1, 2): x (0, 0, 1, 4) gives 0.3125, y (0, 0, 2, 4) gives 0.875, z (0, 0, -1, -2) gives -0.4375.
    const Point3d q = cr(0.5)[0];
    d8test::Check(std::abs(q.x - 0.3125) < 1e-12 && std::abs(q.y - 0.875) < 1e-12 && std::abs(q.z + 0.4375) < 1e-12, "CatmullRom at t = 0.5 uses the first key twice: (0.3125, 0.875, -0.4375)");
  }
  {
    const Point3d q = bs(0.0)[0];
    d8test::Check(std::abs(q.x - 1.0 / 6.0) < 1e-12 && std::abs(q.y - 2.0 / 6.0) < 1e-12 && std::abs(q.z + 1.0 / 6.0) < 1e-12, "BSpline at t = 0 repeats the first key: (0 + 0 + 1) / 6 in x, 2 / 6 in y, -1/6 in z");
  }
  {
    // t = 2.5 between the keys 2 and 3 with the last key repeated beyond the end: x keys (1, 4, 9, 9), y (2, 4, 6, 6), z (-1, -2, -3, -3); at f = 0.5 the weights are
    // Catmull-Rom (-1/16, 9/16, 9/16, -1/16) and B-spline (1, 23, 23, 1)/48: x 6.6875 and 6.4375, y 5.125 and 4.958333, z -2.5625 and -2.479167.
    const Point3d c = cr(2.5)[0], b = bs(2.5)[0];
    d8test::Check(std::abs(c.x - 6.6875) < 1e-12 && std::abs(c.y - 5.125) < 1e-12 && std::abs(c.z + 2.5625) < 1e-12, "CatmullRom at t = 2.5 (last key repeated): (6.6875, 5.125, -2.5625)");
    d8test::Check(std::abs(b.x - 6.4375) < 1e-12 && std::abs(b.y - 29.75 / 6.0) < 1e-12 && std::abs(b.z + 29.75 / 12.0) < 1e-12, "BSpline at t = 2.5 (last key repeated): (6.4375, 4.958333, -2.479167)");
  }
  {
    // two keys only: A = (0, 0, 0) and B = (4, 8, 12). Linear at 0.25 is (1, 2, 3); with both ends repeated Catmull-Rom at 0.25 has the weights (-0.0703125, 0.8671875, 0.2265625, -0.0234375),
    // so x = 4 (0.2265625 - 0.0234375) = 0.8125, and B-spline the weights (0.0703125, 0.6119792, 0.3151042, 0.0026042), so x = 4 (0.3151042 + 0.0026042) = 1.270833; at 0.5 both are the midpoint 2.
    const std::vector<std::vector<Point3d>> two = {{Point3d(0, 0, 0)}, {Point3d(4, 8, 12)}};
    const Point3d l = EvaluateAbsoluteShapeKeys(two, 0.25, KeyInterpolation::Linear)[0], c = EvaluateAbsoluteShapeKeys(two, 0.25, KeyInterpolation::CatmullRom)[0], b = EvaluateAbsoluteShapeKeys(two, 0.25, KeyInterpolation::BSpline)[0];
    d8test::Check(At(l, 1, 2, 3) && std::abs(c.x - 0.8125) < 1e-12 && std::abs(c.y - 1.625) < 1e-12 && std::abs(c.z - 2.4375) < 1e-12 && std::abs(b.x - 4.0 * (0.3151041666666667 + 0.0026041666666666665)) < 1e-12,
                  "two keys at t = 0.25: Linear (1, 2, 3), Catmull-Rom x 0.8125, B-spline x 1.270833");
    const Point3d m = EvaluateAbsoluteShapeKeys(two, 0.5, KeyInterpolation::CatmullRom)[0], mb = EvaluateAbsoluteShapeKeys(two, 0.5, KeyInterpolation::BSpline)[0];
    d8test::Check(At(m, 2, 4, 6) && At(mb, 2, 4, 6) && At(EvaluateAbsoluteShapeKeys(two, 1.0, KeyInterpolation::Linear)[0], 4, 8, 12) && At(EvaluateAbsoluteShapeKeys(two, 7.0, KeyInterpolation::CatmullRom)[0], 4, 8, 12),
                  "two keys at t = 0.5: Catmull-Rom and B-spline give the midpoint; Linear at t = 1 and a time past the end give the last key");
  }
  d8test::Check(At(lin(1.7)[1], 5, 5, 5) && At(cr(1.7)[1], 5, 5, 5) && At(bs(1.7)[1], 5, 5, 5), "a vertex whose keys are all equal stays where it is in every mode");
  {
    const std::vector<std::vector<Point3d>> one = {{Point3d(1, 2, 3)}};
    d8test::Check(At(EvaluateAbsoluteShapeKeys(one, 0.7, KeyInterpolation::Linear)[0], 1, 2, 3) && At(EvaluateAbsoluteShapeKeys(one, 0.7, KeyInterpolation::CatmullRom)[0], 1, 2, 3) &&
                      At(EvaluateAbsoluteShapeKeys(one, -2.0, KeyInterpolation::BSpline)[0], 1, 2, 3),
                  "one key is a constant in every mode");
  }
  {
    const std::vector<std::vector<Point3d>> uneven = {{Point3d(0, 0, 0)}, {Point3d(0, 0, 0), Point3d(1, 1, 1)}};
    d8test::Check(Throws([&] { EvaluateAbsoluteShapeKeys({}, 0.0, KeyInterpolation::Linear); }) && Throws([&] { EvaluateAbsoluteShapeKeys(uneven, 0.0, KeyInterpolation::Linear); }) &&
                      Throws([&] { EvaluateAbsoluteShapeKeys(keys, std::nan(""), KeyInterpolation::Linear); }) && Throws([&] { EvaluateAbsoluteShapeKeys(keys, INFINITY, KeyInterpolation::CatmullRom); }),
                  "no keys, keys of different sizes and a NaN or infinite time are refused");
  }
}
