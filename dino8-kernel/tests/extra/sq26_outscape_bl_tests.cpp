// SQ26 outscape: layer blend modes, UV editor pivot and vertex selection, texture painting front faces. Functions under test: dino8/kernel/outscape_sq26_bl.h. Rows: D8-BLENDER-CENSUS-2192 (layer blend
// modes), -2070 (UV pivot), -2073 (UV vertex selection), -2039 (painting skips back faces). Oracles: the blend functions and compositing equation of the W3C "Compositing and Blending Level 1" specification
// worked by hand per mode and per case, rotations and scalings about a pivot worked by hand on a small triangle, distances worked by hand, and the sign of a dot product.
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq26_bl.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
using os::LayerBlend;
using os::Rgba;
using os::UvPoint;
using os::UvPivot;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool Is(const Rgba& c, double r, double g, double b, double a) { return Near(c.r, r) && Near(c.g, g) && Near(c.b, b) && Near(c.a, a); }
bool AtUv(const UvPoint& p, double u, double v) { return Near(p.u, u, 1e-12) && Near(p.v, v, 1e-12); }
const double kPi = 3.14159265358979323846;
const double kNaN = std::numeric_limits<double>::quiet_NaN();

}  // namespace

// BLENDER-CENSUS-2192 (layer blend modes). Clauses (W3C Compositing and Blending): for backdrop 0.6 and source 0.3 the 12 modes give Regular 0.3, Multiply 0.18, Screen 0.72, Overlay 0.44, Darken 0.3, Lighten 0.6, Difference
// 0.3, Exclusion 0.54, HardLight 0.36, SoftLight 0.504, ColorDodge 0.6 / 0.7, ColorBurn 0; for backdrop 0.6 and source 0.8 they give 0.8, 0.48, 0.92, 0.84, 0.6, 0.8, 0.2, 0.44, 0.84, 0.6 + 0.6 (sqrt(0.6) - 0.6), 1 and 0.5;
// SoftLight with backdrop 0.2 (D = 0.448) and source 0.8 is 0.3488; ColorDodge is 0 for a backdrop of 0 even with a source of 1 and 1 for a source of 1 over a backdrop above 0; ColorBurn is 1 for a backdrop of 1 even with a
// source of 0 and 0 for a source of 0 under a backdrop below 1; Overlay equals HardLight with the two swapped over a grid and every mode stays within 0..1 over an 11 x 11 grid; compositing: an opaque backdrop (0.2, 0.4, 0.6)
// under an opaque source (0.8, 0.6, 0.2) Multiply gives (0.16, 0.24, 0.12) with alpha 1; half-alpha Regular gives the mean (0.5, 0.5, 0.4); opacity 0.25 weighs the source 0.25 (0.35, 0.45, 0.5); a transparent backdrop gives the
// source colour with the source alpha for any mode; a source alpha of 0 (or opacity 0, -1 or NaN) gives the backdrop; both alphas 0 give (0, 0, 0, 0); backdrop alpha 0.5 and source alpha 0.5 Multiply of 0.6 and 0.3 gives 0.36 with
// alpha 0.75; the result alpha is as + ab (1 - as) (0.3 and 0.6: 0.72); opacity above 1 counts as 1, a channel above 1 as 1.
D8_EXTRA_TEST(Sq26OutscapeLayerBlendModesFollowTheCompositingSpecification) {
  const LayerBlend modes[12] = {LayerBlend::Regular, LayerBlend::Multiply, LayerBlend::Screen, LayerBlend::Overlay, LayerBlend::Darken, LayerBlend::Lighten, LayerBlend::Difference, LayerBlend::Exclusion, LayerBlend::HardLight, LayerBlend::SoftLight, LayerBlend::ColorDodge, LayerBlend::ColorBurn};
  const char* names[12] = {"Regular", "Multiply", "Screen", "Overlay", "Darken", "Lighten", "Difference", "Exclusion", "HardLight", "SoftLight", "ColorDodge", "ColorBurn"};
  const double a[12] = {0.3, 0.18, 0.72, 0.44, 0.3, 0.6, 0.3, 0.54, 0.36, 0.504, 0.6 / 0.7, 0.0};
  const double b[12] = {0.8, 0.48, 0.92, 0.84, 0.6, 0.8, 0.2, 0.44, 0.84, 0.6 + 0.6 * (std::sqrt(0.6) - 0.6), 1.0, 0.5};
  for (int i = 0; i < 12; ++i) {
    Chk(Near(os::BlendChannel(modes[i], 0.6, 0.3), a[i]), std::string(names[i]) + " of backdrop 0.6 and source 0.3");
    Chk(Near(os::BlendChannel(modes[i], 0.6, 0.8), b[i]), std::string(names[i]) + " of backdrop 0.6 and source 0.8");
  }
  Chk(Near(os::BlendChannel(LayerBlend::HardLight, 0.6, 0.45), 0.54) && Near(os::BlendChannel(LayerBlend::HardLight, 0.6, 0.5), 0.6) && Near(os::BlendChannel(LayerBlend::HardLight, 0.6, 0.55), 0.64), "HardLight at source 0.45, 0.5 and 0.55 over 0.6: 0.54 (multiply branch), 0.6, 0.64 (screen branch)");
  Chk(Near(os::BlendChannel(LayerBlend::SoftLight, 0.6, 0.45), 0.576) && Near(os::BlendChannel(LayerBlend::SoftLight, 0.6, 0.5), 0.6) && Near(os::BlendChannel(LayerBlend::SoftLight, 0.6, 0.55), 0.6 + 0.1 * (std::sqrt(0.6) - 0.6)), "SoftLight at source 0.45, 0.5 and 0.55 over 0.6: 0.576, 0.6 and 0.6 + 0.1 (sqrt(0.6) - 0.6)");
  Chk(Near(os::BlendChannel(LayerBlend::SoftLight, 0.2, 0.8), 0.3488), "SoftLight with backdrop 0.2 (below 1/4) and source 0.8 is 0.3488");
  Chk(os::BlendChannel(LayerBlend::ColorDodge, 0.0, 1.0) == 0.0 && os::BlendChannel(LayerBlend::ColorDodge, 0.3, 1.0) == 1.0 && os::BlendChannel(LayerBlend::ColorDodge, 0.0, 0.5) == 0.0, "ColorDodge: 0 for a backdrop of 0, 1 for a source of 1 over a backdrop above 0");
  Chk(os::BlendChannel(LayerBlend::ColorBurn, 1.0, 0.0) == 1.0 && os::BlendChannel(LayerBlend::ColorBurn, 0.5, 0.0) == 0.0 && os::BlendChannel(LayerBlend::ColorBurn, 1.0, 0.5) == 1.0, "ColorBurn: 1 for a backdrop of 1, 0 for a source of 0 under a backdrop below 1");
  bool swapped = true, range = true;
  for (int i = 0; i <= 10; ++i)
    for (int j = 0; j <= 10; ++j) {
      const double cb = i / 10.0, cs = j / 10.0;
      swapped = swapped && Near(os::BlendChannel(LayerBlend::Overlay, cb, cs), os::BlendChannel(LayerBlend::HardLight, cs, cb));
      for (LayerBlend m : modes) {
        const double v = os::BlendChannel(m, cb, cs);
        range = range && v >= -1e-12 && v <= 1.0 + 1e-12 && !std::isnan(v);
      }
    }
  Chk(swapped, "Overlay equals HardLight with backdrop and source swapped over an 11 x 11 grid");
  Chk(range, "every mode stays within 0..1 over an 11 x 11 grid");
  const Rgba bd{0.2, 0.4, 0.6, 1.0}, sr{0.8, 0.6, 0.2, 1.0};
  Chk(Is(os::CompositeLayer(LayerBlend::Multiply, bd, sr, 1.0), 0.16, 0.24, 0.12, 1.0), "an opaque source Multiply over an opaque backdrop is the product with alpha 1");
  Chk(Is(os::CompositeLayer(LayerBlend::Regular, bd, {0.8, 0.6, 0.2, 0.5}, 1.0), 0.5, 0.5, 0.4, 1.0), "half-alpha Regular over an opaque backdrop is the mean colour");
  Chk(Is(os::CompositeLayer(LayerBlend::Regular, bd, sr, 0.25), 0.35, 0.45, 0.5, 1.0), "opacity 0.25 weighs the source with 0.25");
  Chk(Is(os::CompositeLayer(LayerBlend::Multiply, {0.9, 0.9, 0.9, 0.0}, {0.2, 0.3, 0.4, 0.5}, 1.0), 0.2, 0.3, 0.4, 0.5) && Is(os::CompositeLayer(LayerBlend::ColorBurn, {0.1, 0.1, 0.1, 0.0}, {0.7, 0.2, 0.9, 1.0}, 1.0), 0.7, 0.2, 0.9, 1.0), "a transparent backdrop gives the source colour with the source alpha for any mode");
  const Rgba back{0.2, 0.4, 0.6, 0.7};
  Chk(Is(os::CompositeLayer(LayerBlend::Screen, back, {0.9, 0.9, 0.9, 0.0}, 1.0), 0.2, 0.4, 0.6, 0.7) && Is(os::CompositeLayer(LayerBlend::Screen, back, sr, 0.0), 0.2, 0.4, 0.6, 0.7) && Is(os::CompositeLayer(LayerBlend::Screen, back, sr, -1.0), 0.2, 0.4, 0.6, 0.7) && Is(os::CompositeLayer(LayerBlend::Screen, back, sr, kNaN), 0.2, 0.4, 0.6, 0.7), "a source alpha or opacity of 0 (or below, or NaN) gives the backdrop");
  Chk(Is(os::CompositeLayer(LayerBlend::Multiply, {0.5, 0.5, 0.5, 0.0}, {0.5, 0.5, 0.5, 0.0}, 1.0), 0, 0, 0, 0), "both alphas 0 give (0, 0, 0, 0)");
  Chk(Is(os::CompositeLayer(LayerBlend::Multiply, {0.6, 0.6, 0.6, 0.5}, {0.3, 0.3, 0.3, 0.5}, 1.0), 0.36, 0.36, 0.36, 0.75), "backdrop alpha 0.5 and source alpha 0.5 Multiply of 0.6 and 0.3 gives 0.36 with alpha 0.75");
  Chk(Near(os::CompositeLayer(LayerBlend::Regular, {0.1, 0.1, 0.1, 0.6}, {0.2, 0.2, 0.2, 0.3}, 1.0).a, 0.72), "the result alpha is as + ab (1 - as): 0.3 and 0.6 give 0.72");
  Chk(Is(os::CompositeLayer(LayerBlend::Regular, bd, {0.8, 0.6, 0.2, 0.5}, 2.0), 0.5, 0.5, 0.4, 1.0) && Is(os::CompositeLayer(LayerBlend::Regular, bd, {2.0, 0.6, 0.2, 1.0}, 1.0), 1.0, 0.6, 0.2, 1.0), "an opacity above 1 counts as 1 and a channel above 1 as 1");
  Chk(!Is(os::CompositeLayer(LayerBlend::Multiply, bd, sr, 1.0), 0.16, 0.24, 0.12, 1.0) || !Is(os::CompositeLayer(LayerBlend::Screen, bd, sr, 1.0), 0.16, 0.24, 0.12, 1.0), "negative control: Multiply and Screen do not give the same colour");
}

// BLENDER-CENSUS-2070 (UV pivot). Clauses (triangle (0, 0), (3, 0), (0, 3) selected): the bounding-box pivot is (1.5, 1.5), the median (1, 1) and the cursor whatever is given; a quarter turn about the bounding-box centre
// gives (3, 0), (3, 3), (0, 0); about the median (2, 0), (2, 3), (-1, 0); scaling by 2 about the bounding-box centre gives (-1.5, -1.5), (4.5, -1.5), (-1.5, 4.5), about the median (-1, -1), (5, -1), (-1, 5); scaling
// by 0.5 about the cursor (2, 2) gives (1, 1), (2.5, 1), (1, 2.5); scaling is applied before the turn (point (1, 0), scale (2, 1), quarter turn about the origin gives (0, 2)); only the selected points move and only
// they set the pivot (points (0, 0), (1, 0), (4, 0) selected: bounding-box centre 2, median 5/3; a square with two corners selected has its pivot at the middle of those); nothing selected, or a selection list of
// the wrong length, moves nothing and the pivot of an empty selection is the cursor; the identity (turn 0, scale 1) and a full turn change nothing; turning keeps every distance to the pivot.
D8_EXTRA_TEST(Sq26OutscapeUvPivotChoosesTheCentreOfRotationAndScale) {
  const std::vector<UvPoint> tri = {{0, 0}, {3, 0}, {0, 3}};
  const std::vector<bool> all = {true, true, true};
  const UvPoint cur{2, 2};
  Chk(AtUv(os::UvPivotPoint(tri, all, UvPivot::BoundingBoxCentre, cur), 1.5, 1.5) && AtUv(os::UvPivotPoint(tri, all, UvPivot::Median, cur), 1, 1) && AtUv(os::UvPivotPoint(tri, all, UvPivot::Cursor, cur), 2, 2), "the pivots of the triangle: bounding-box centre (1.5, 1.5), median (1, 1), cursor (2, 2)");
  auto q = os::TransformUvs(tri, all, UvPivot::BoundingBoxCentre, cur, kPi / 2, 1, 1);
  Chk(AtUv(q[0], 3, 0) && AtUv(q[1], 3, 3) && AtUv(q[2], 0, 0), "a quarter turn about the bounding-box centre gives (3, 0), (3, 3), (0, 0)");
  q = os::TransformUvs(tri, all, UvPivot::Median, cur, kPi / 2, 1, 1);
  Chk(AtUv(q[0], 2, 0) && AtUv(q[1], 2, 3) && AtUv(q[2], -1, 0), "a quarter turn about the median gives (2, 0), (2, 3), (-1, 0)");
  q = os::TransformUvs(tri, all, UvPivot::BoundingBoxCentre, cur, 0, 2, 2);
  Chk(AtUv(q[0], -1.5, -1.5) && AtUv(q[1], 4.5, -1.5) && AtUv(q[2], -1.5, 4.5), "doubling about the bounding-box centre gives (-1.5, -1.5), (4.5, -1.5), (-1.5, 4.5)");
  q = os::TransformUvs(tri, all, UvPivot::Median, cur, 0, 2, 2);
  Chk(AtUv(q[0], -1, -1) && AtUv(q[1], 5, -1) && AtUv(q[2], -1, 5), "doubling about the median gives (-1, -1), (5, -1), (-1, 5)");
  q = os::TransformUvs(tri, all, UvPivot::Cursor, cur, 0, 0.5, 0.5);
  Chk(AtUv(q[0], 1, 1) && AtUv(q[1], 2.5, 1) && AtUv(q[2], 1, 2.5), "halving about the cursor (2, 2) gives (1, 1), (2.5, 1), (1, 2.5)");
  q = os::TransformUvs({{1, 0}}, {true}, UvPivot::Cursor, {0, 0}, kPi / 2, 2, 1);
  Chk(AtUv(q[0], 0, 2), "scaling comes before the turn: (1, 0) with scale (2, 1) and a quarter turn about the origin is (0, 2)");
  const std::vector<UvPoint> line = {{0, 0}, {1, 0}, {4, 0}};
  Chk(AtUv(os::UvPivotPoint(line, {true, true, true}, UvPivot::BoundingBoxCentre, cur), 2, 0) && AtUv(os::UvPivotPoint(line, {true, true, true}, UvPivot::Median, cur), 5.0 / 3.0, 0), "bounding-box centre 2 and median 5/3 differ for (0, 1, 4)");
  const std::vector<UvPoint> sq = {{0, 0}, {2, 0}, {2, 2}, {0, 2}};
  Chk(AtUv(os::UvPivotPoint(sq, {false, true, true, false}, UvPivot::BoundingBoxCentre, cur), 2, 1) && AtUv(os::UvPivotPoint(sq, {false, true, true, false}, UvPivot::Median, cur), 2, 1), "only the selected points set the pivot: two corners of a square give (2, 1)");
  q = os::TransformUvs(sq, {false, true, true, false}, UvPivot::BoundingBoxCentre, cur, 0, 3, 1);
  Chk(AtUv(q[0], 0, 0) && AtUv(q[3], 0, 2) && AtUv(q[1], 2, 0) && AtUv(q[2], 2, 2), "unselected points stay and a scale of 3 across u about a pivot on the selected points' line keeps them in place (u = 2)");
  q = os::TransformUvs(sq, {false, true, true, false}, UvPivot::BoundingBoxCentre, cur, kPi, 1, 1);
  Chk(AtUv(q[0], 0, 0) && AtUv(q[3], 0, 2) && AtUv(q[1], 2, 2) && AtUv(q[2], 2, 0), "a half turn about the middle (2, 1) swaps the two selected corners and leaves the others");
  q = os::TransformUvs(tri, {false, false, false}, UvPivot::Median, cur, 1.0, 2, 2);
  const auto q2 = os::TransformUvs(tri, {true, true}, UvPivot::Median, cur, 1.0, 2, 2);
  Chk(AtUv(q[0], 0, 0) && AtUv(q[1], 3, 0) && AtUv(q[2], 0, 3) && AtUv(q2[1], 3, 0) && AtUv(os::UvPivotPoint(tri, {false, false, false}, UvPivot::Median, cur), 2, 2) && AtUv(os::UvPivotPoint(tri, {false, false, false}, UvPivot::BoundingBoxCentre, cur), 2, 2), "nothing selected, or a selection of the wrong length, moves nothing; the pivot of an empty selection is the cursor");
  q = os::TransformUvs(tri, all, UvPivot::Median, cur, 0, 1, 1);
  const auto full = os::TransformUvs(tri, all, UvPivot::Median, cur, 2 * kPi, 1, 1);
  Chk(AtUv(q[1], 3, 0) && AtUv(full[0], 0, 0) && AtUv(full[1], 3, 0) && AtUv(full[2], 0, 3), "the identity and a full turn change nothing");
  const auto rot = os::TransformUvs(tri, all, UvPivot::Median, cur, 0.7, 1, 1);
  bool dist = true;
  for (int i = 0; i < 3; ++i) dist = dist && Near(std::hypot(rot[i].u - 1, rot[i].v - 1), std::hypot(tri[i].u - 1, tri[i].v - 1), 1e-12);
  Chk(dist && !AtUv(rot[0], 0, 0), "turning keeps every distance to the pivot (and moves the points)");
}

// BLENDER-CENSUS-2073 (UV vertex selection). Clauses (vertices (0, 0), (1, 0), (1, 1)): a pick at (0.9, 0.1) with radius 0.2 is vertex 1 (distance 0.1414), with radius 0.1 nothing (-1); a pick at (0.5, 0) with radius 1 is
// vertex 0 (first of two equally near); the distance is Euclidean ((0.85, 0.15) is 0.212 from vertex 1: radius 0.25 picks it, 0.2 does not; of (1.3, 0) and (0.9, 0.9) seen from the origin the second is nearer); the radius is inclusive: (1.5, 0) with radius 0.5 is vertex 1 and with 0.4999 nothing; a negative or NaN radius and an empty list give -1; a pick takes the nearest of several in
// range ((0.8, 0.9), radius 5, is vertex 2); box select: the box (0, 0)-(1, 0) takes vertices 0 and 1 (edges included), the same box with corners given the other way round (1, 0)-(0, 0) as well, the box (1, 1)-(1, 1) only
// vertex 2, the box (0.1, 0.1)-(0.9, 0.9) nothing, the box (-1, -1)-(2, 2) all three in increasing order.
D8_EXTRA_TEST(Sq26OutscapeUvVertexSelectionPicksAndBoxSelects) {
  const std::vector<UvPoint> v = {{0, 0}, {1, 0}, {1, 1}};
  Chk(os::PickUvVertex(v, 0.9, 0.1, 0.2) == 1 && os::PickUvVertex(v, 0.9, 0.1, 0.1) == -1, "a pick at (0.9, 0.1) is vertex 1 with radius 0.2 and nothing with 0.1");
  Chk(os::PickUvVertex(v, 0.5, 0.0, 1.0) == 0, "the first of two equally near vertices is picked");
  Chk(os::PickUvVertex(v, 1.5, 0.0, 0.5) == 1 && os::PickUvVertex(v, 1.5, 0.0, 0.4999) == -1, "the radius is inclusive");
  Chk(os::PickUvVertex(v, 0.0, 0.0, -0.1) == -1 && os::PickUvVertex(v, 0.0, 0.0, kNaN) == -1 && os::PickUvVertex({}, 0.0, 0.0, 1.0) == -1, "a negative or NaN radius and an empty list give -1");
  Chk(os::PickUvVertex(v, 0.85, 0.15, 0.25) == 1 && os::PickUvVertex(v, 0.85, 0.15, 0.2) == -1, "the distance is Euclidean: (0.85, 0.15) is 0.212 from vertex 1, in range of 0.25 and out of range of 0.2");
  Chk(os::PickUvVertex({{1.3, 0}, {0.9, 0.9}}, 0, 0, 5.0) == 1, "the nearer vertex wins by the Euclidean distance (1.273 beats 1.3 although its coordinates add up to 1.8)");
  Chk(os::PickUvVertex(v, 0.8, 0.9, 5.0) == 2 && os::PickUvVertex(v, 0.1, 0.05, 5.0) == 0 && os::PickUvVertex(v, 0.6, 0.1, 0.5) == 1, "the nearest vertex in range is picked");
  Chk(os::BoxSelectUvVertices(v, 0, 0, 1, 0) == std::vector<int>({0, 1}) && os::BoxSelectUvVertices(v, 1, 0, 0, 0) == std::vector<int>({0, 1}), "the box (0, 0)-(1, 0) takes vertices 0 and 1, edges included, whichever order the corners come in");
  Chk(os::BoxSelectUvVertices(v, 1, 1, 1, 1) == std::vector<int>({2}) && os::BoxSelectUvVertices(v, 0.1, 0.1, 0.9, 0.9).empty(), "a box on one vertex takes it; a box between them takes none");
  Chk(os::BoxSelectUvVertices(v, -1, -1, 2, 2) == std::vector<int>({0, 1, 2}) && os::BoxSelectUvVertices(v, 2, 2, -1, -1) == std::vector<int>({0, 1, 2}), "a large box takes all three in increasing order");
  Chk(os::BoxSelectUvVertices(v, 0, 0.5, 1, 1) == std::vector<int>({2}) && os::BoxSelectUvVertices(v, 0.5, -1, 2, 0.5) == std::vector<int>({1}), "the box limits apply to u and v each");
  Chk(os::BoxSelectUvVertices({}, 0, 0, 1, 1).empty(), "an empty list gives an empty selection");
}

// BLENDER-CENSUS-2039 (painting skips back faces). Clauses: a face at the origin with the normal +z seen from (0, 0, 5) is painted with culling on; from (0, 0, -5) it is not; seen edge-on from (5, 0, 0) it is not (the dot
// product is 0); with culling off every face is painted; a face at (0, 0, 2) with the normal +z seen from (0, 0, 1) (below its plane) is not painted; a face with the normal -z seen from (0, 0, 5) is not; a face at (1, 0, 0) with
// the normal +x is painted from (3, 5, 5) (dot 2) and not from (0.5, 5, 5) (dot -0.5); the test uses the vector to the viewer, not the viewing axis (a face to the side of an eye looking straight down is still painted when its
// normal points at the eye).
D8_EXTRA_TEST(Sq26OutscapeTexturePaintingSkipsBackFacingFaces) {
  using os::PaintFace;
  const PaintFace up{0, 0, 0, 0, 0, 1};
  Chk(os::PaintableFromViewpoint(up, 0, 0, 5, true) && !os::PaintableFromViewpoint(up, 0, 0, -5, true), "a +z face is painted from above and not from below");
  Chk(!os::PaintableFromViewpoint(up, 5, 0, 0, true), "a face seen edge-on is not painted");
  Chk(os::PaintableFromViewpoint(up, 0, 0, -5, false) && os::PaintableFromViewpoint(up, 5, 0, 0, false) && os::PaintableFromViewpoint(up, 0, 0, 5, false), "with culling off every face is painted");
  const PaintFace high{0, 0, 2, 0, 0, 1}, down{0, 0, 0, 0, 0, -1};
  Chk(!os::PaintableFromViewpoint(high, 0, 0, 1, true) && os::PaintableFromViewpoint(high, 0, 0, 3, true), "a +z face at z = 2 is painted from z = 3 and not from z = 1");
  Chk(!os::PaintableFromViewpoint(down, 0, 0, 5, true) && os::PaintableFromViewpoint(down, 0, 0, -5, true), "a -z face is painted from below only");
  const PaintFace side{1, 0, 0, 1, 0, 0};
  Chk(os::PaintableFromViewpoint(side, 3, 5, 5, true) && !os::PaintableFromViewpoint(side, 0.5, 5, 5, true), "a +x face at x = 1 is painted from x = 3 and not from x = 0.5");
  const PaintFace north{0, 1, 0, 0, 1, 0};
  Chk(os::PaintableFromViewpoint(north, 0, 5, 0, true) && !os::PaintableFromViewpoint(north, 0, -5, 0, true) && !os::PaintableFromViewpoint(north, 0, 0.5, 0, true) && os::PaintableFromViewpoint(north, 7, 1.5, -3, true), "a +y face at y = 1 is painted from y = 5 and from y = 1.5 off to the side, not from y = -5 or y = 0.5");
  const PaintFace slanted{0, 0, 0, 0.6, 0.0, 0.8};
  Chk(os::PaintableFromViewpoint(slanted, 1, 7, 0.1, true) && !os::PaintableFromViewpoint(slanted, -1, 7, 0.1, true) && !os::PaintableFromViewpoint(slanted, 0.8, 7, -0.6, true) && os::PaintableFromViewpoint(slanted, 0.8, -7, -0.4, true), "a slanted normal (0.6, 0, 0.8) decides by the whole dot product: 0.6 + 0.08 > 0, -0.6 + 0.08 < 0, 0.48 - 0.48 = 0 (edge-on, not painted), 0.48 - 0.32 > 0");
  const PaintFace tilted{4, 0, 0, 0, 0, 1};
  Chk(os::PaintableFromViewpoint(tilted, 0, 0, 1, true) && !os::PaintableFromViewpoint(tilted, 0, 0, -1, true), "the vector to the viewer counts, not the viewing axis: a +z face to the side is painted from above the plane");
}
