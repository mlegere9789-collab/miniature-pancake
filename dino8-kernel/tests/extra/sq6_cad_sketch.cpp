// SQ6 cad squad: freehand sketching (kernel header cad2d_sketch.h). The recorded points follow from the stated rule (a point is recorded once the cursor is at least SKETCHINC from the last recorded point) worked out
// on a straight run of cursor positions; the spline fit is checked by an independent brute-force distance from every recorded point to the returned cubic pieces.
#include <algorithm>
#include <cmath>
#include <vector>

#include "dino8/kernel/cad2d_sketch.h"
#include "test_registry.h"

namespace {

namespace c2 = dino8::kernel::cad2d;
using c2::P2;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

// Distance from a point to a set of cubic pieces by dense sampling (3000 samples per piece), written separately from the code under test.
double Deviation(const std::vector<c2::Bezier3>& pieces, const std::vector<P2>& pts) {
  double worst = 0;
  for (const P2& p : pts) {
    double best = 1e300;
    for (const c2::Bezier3& b : pieces) {
      P2 prev = b[0];
      for (int k = 1; k <= 3000; ++k) {
        const double t = k / 3000.0, u = 1 - t;
        const P2 cur{u * u * u * b[0].x + 3 * u * u * t * b[1].x + 3 * u * t * t * b[2].x + t * t * t * b[3].x, u * u * u * b[0].y + 3 * u * u * t * b[1].y + 3 * u * t * t * b[2].y + t * t * t * b[3].y};
        const double dx = cur.x - prev.x, dy = cur.y - prev.y, l2 = dx * dx + dy * dy;
        double s = l2 > 0 ? ((p.x - prev.x) * dx + (p.y - prev.y) * dy) / l2 : 0;
        s = std::max(0.0, std::min(1.0, s));
        best = std::min(best, std::hypot(prev.x + s * dx - p.x, prev.y + s * dy - p.y));
        prev = cur;
      }
    }
    worst = std::max(worst, best);
  }
  return worst;
}

// D8-AUTOCAD-DRAW-0052: "SKETCH must record freehand input as small segments controlled by SKETCHINC and convert the result into lines, polylines or splines according to SKPOLY and SKTOLERANCE."
// Recording: cursor positions every 0.03 along the X axis, k x 0.03 for k = 1 to 33, pen down at the origin. With SKETCHINC 0.1 a point is recorded at the first position at least 0.1 from the last one: 0.12 (k = 4), then
// 0.24, 0.36, ..., 0.96 (k = 32): 9 points in all, 8 segments of 0.12. With an increment of 0.25 the recorded positions are 0, 0.27, 0.54, 0.81. Moves with the pen up are ignored, a stroke that never left its first
// point is dropped, and two strokes stay separate. Conversion: SKPOLY 0 gives 8 lines, SKPOLY 1 one polyline with the 9 vertices, SKPOLY 2 one spline. A sketched sine wave y = 0.3 sin(2 pi x) (cursor every 0.01, increment
// 0.05) as a spline: tolerance 0 passes through every recorded point (each cubic piece starts and ends on recorded points, in order); tolerance 0.01 keeps every recorded point within 0.01 of the spline (measured here by
// brute force) with fewer fit points than recorded points; a tolerance of 0.2 needs no more fit points than 0.01; a huge tolerance leaves just the two end points, a single piece along the chord; a straight stroke
// needs only its two ends at any tolerance above zero.
D8_EXTRA_TEST(Sq6CadSketchRecordAndConvert) {
  c2::SketchRecorder rec(0.1);
  rec.PenDown({0, 0});
  for (int k = 1; k <= 33; ++k) rec.Move({k * 0.03, 0});
  rec.PenUp();
  const auto& st = rec.strokes();
  bool spaced = st.size() == 1 && st[0].size() == 9;
  for (size_t i = 1; spaced && i < st[0].size(); ++i) spaced = c2::Dist(st[0][i], st[0][i - 1]) >= 0.1 - 1e-12 && Near(c2::Dist(st[0][i], st[0][i - 1]), 0.12, 1e-9);
  d8test::Check(spaced && Near(st[0][1].x, 0.12) && Near(st[0].back().x, 0.96), "sketch: with SKETCHINC 0.1 the cursor run is recorded as 9 points 0.12 apart (0, 0.12, ..., 0.96)");
  c2::SketchRecorder coarse(0.25);
  coarse.PenDown({0, 0});
  for (int k = 1; k <= 33; ++k) coarse.Move({k * 0.03, 0});
  coarse.PenUp();
  d8test::Check(coarse.strokes().size() == 1 && coarse.strokes()[0].size() == 4 && Near(coarse.strokes()[0][1].x, 0.27) && Near(coarse.strokes()[0][2].x, 0.54) && Near(coarse.strokes()[0][3].x, 0.81), "sketch: with SKETCHINC 0.25 the points are 0, 0.27, 0.54, 0.81");
  c2::SketchRecorder two(0.1);
  two.Move({5, 5});
  two.PenDown({1, 1});
  two.PenUp();
  two.PenDown({0, 0});
  two.Move({0.05, 0});
  two.Move({0.2, 0});
  two.Move({0.35, 0});
  two.PenUp();
  two.PenDown({10, 10});
  two.Move({10, 10.5});
  two.PenUp();
  d8test::Check(two.strokes().size() == 2 && two.strokes()[0].size() == 3 && Near(two.strokes()[0][1].x, 0.2) && Near(two.strokes()[0][2].x, 0.35) && two.strokes()[1].size() == 2 && Near(two.strokes()[1][1].y, 10.5), "sketch: moves with the pen up and a stroke that never left its point are dropped; two strokes stay separate");

  c2::SketchSettings s;
  s.skpoly = 0;
  auto lines = c2::ConvertSketch(st, s);
  d8test::Check(lines.size() == 8 && lines[0].kind == c2::SketchObject::Line && Near(lines[0].pts[0].x, 0) && Near(lines[0].pts[1].x, 0.12) && Near(lines[7].pts[1].x, 0.96), "SKPOLY 0: eight line segments");
  s.skpoly = 1;
  auto poly = c2::ConvertSketch(st, s);
  d8test::Check(poly.size() == 1 && poly[0].kind == c2::SketchObject::Polyline && poly[0].pts.size() == 9 && Near(poly[0].pts[8].x, 0.96), "SKPOLY 1: one polyline with the nine vertices");
  s.skpoly = 2;
  s.sktolerance = 0.01;
  auto straight = c2::ConvertSketch(st, s);
  d8test::Check(straight.size() == 1 && straight[0].kind == c2::SketchObject::Spline && straight[0].pts.size() == 2 && straight[0].pieces.size() == 1 && Near(Deviation(straight[0].pieces, st[0]), 0.0, 1e-9), "SKPOLY 2: a straight stroke needs only its two ends within a tolerance of 0.01");
  s.sktolerance = 0.0;
  d8test::Check(c2::ConvertSketch(st, s)[0].pts.size() == 9, "SKPOLY 2: tolerance 0 keeps all nine points of the straight stroke");

  c2::SketchRecorder wave(0.05);
  wave.PenDown({0, 0});
  for (int k = 1; k <= 100; ++k) wave.Move({k * 0.01, 0.3 * std::sin(2 * c2::kPi * k * 0.01)});
  wave.PenUp();
  const std::vector<P2>& rec_pts = wave.strokes()[0];
  c2::SketchSettings sp;
  sp.skpoly = 2;
  sp.sktolerance = 0.0;
  const auto exact = c2::ConvertSketch(wave.strokes(), sp);
  bool through = exact.size() == 1 && exact[0].pts.size() == rec_pts.size() && exact[0].pieces.size() == rec_pts.size() - 1;
  for (size_t i = 0; through && i < exact[0].pieces.size(); ++i) through = Near(exact[0].pieces[i][0].x, rec_pts[i].x) && Near(exact[0].pieces[i][0].y, rec_pts[i].y) && Near(exact[0].pieces[i][3].x, rec_pts[i + 1].x) && Near(exact[0].pieces[i][3].y, rec_pts[i + 1].y);
  d8test::Check(through && rec_pts.size() > 15, "SKTOLERANCE 0: the spline passes through every recorded point (each piece runs from one to the next)");
  sp.sktolerance = 0.01;
  const auto fine = c2::ConvertSketch(wave.strokes(), sp);
  d8test::Check(fine.size() == 1 && fine[0].pts.size() < rec_pts.size() && fine[0].pts.size() >= 4 && Deviation(fine[0].pieces, rec_pts) <= 0.01 + 1e-6, "SKTOLERANCE 0.01: fewer fit points than recorded points and every recorded point within 0.01 of the spline");
  sp.sktolerance = 0.2;
  const auto loose = c2::ConvertSketch(wave.strokes(), sp);
  d8test::Check(loose.size() == 1 && loose[0].pts.size() <= fine[0].pts.size() && Deviation(loose[0].pieces, rec_pts) <= 0.2 + 1e-6, "SKTOLERANCE 0.2: no more fit points than at 0.01, still within 0.2");
  sp.sktolerance = 10.0;
  const auto huge = c2::ConvertSketch(wave.strokes(), sp);
  const c2::Bezier3& piece = huge[0].pieces[0];
  const P2 first = rec_pts.front(), last = rec_pts.back();
  const P2 mid = c2::sketch_detail::BezierPoint(piece, 0.5);
  d8test::Check(huge[0].pts.size() == 2 && huge[0].pieces.size() == 1 && Near(mid.x, (first.x + last.x) / 2) && Near(mid.y, (first.y + last.y) / 2), "SKTOLERANCE 10: only the two end points remain and the piece runs along the chord");
  // A stroke with a corner: the three corner points alone would let the spline bow away from the recorded points on the legs, so the fit adds points until every recorded point is within the tolerance.
  c2::SketchRecorder ell(0.5);
  ell.PenDown({0, 0});
  for (const P2& q : {P2{1, 0}, P2{2, 0}, P2{3, 0}, P2{3, 1}, P2{3, 2}, P2{3, 3}}) ell.Move(q);
  ell.PenUp();
  sp.sktolerance = 0.01;
  const auto corner = c2::ConvertSketch(ell.strokes(), sp);
  const double bow = Deviation(c2::sketch_detail::CatmullRom({P2{0, 0}, P2{3, 0}, P2{3, 3}}), ell.strokes()[0]);
  d8test::Check(ell.strokes()[0].size() == 7 && bow > 0.05 && corner.size() == 1 && corner[0].pts.size() > 3 && Deviation(corner[0].pieces, ell.strokes()[0]) <= 0.01 + 1e-6,
                "SKTOLERANCE 0.01 on an L-shaped stroke: the corner points alone would bow more than 0.05 from the legs, so more fit points are used and every recorded point ends within 0.01");
  d8test::Check(c2::ConvertSketch({}, sp).empty() && c2::ConvertSketch({{P2{1, 1}}}, sp).empty(), "sketch: nothing recorded, or a single point, gives no object");

  // H7 hardening. Oracles by hand (no value taken from the code under test).
  // (1) The recording rule is "at least": with SKETCHINC 0.25 and cursor positions 0.25, 0.5, 0.75, 1 (exact in binary) every position is exactly one increment from the last, so all four are recorded: 0, 0.25, 0.5, 0.75, 1
  //     (five points); a position 0.24 away is not recorded and the next one, 0.25 from the last recorded point, is.
  c2::SketchRecorder exact_inc(0.25);
  exact_inc.PenDown({0, 0});
  for (double x : {0.25, 0.5, 0.75, 1.0}) exact_inc.Move({x, 0});
  exact_inc.PenUp();
  d8test::Check(exact_inc.strokes().size() == 1 && exact_inc.strokes()[0].size() == 5 && Near(exact_inc.strokes()[0][1].x, 0.25) && Near(exact_inc.strokes()[0][2].x, 0.5) && Near(exact_inc.strokes()[0][3].x, 0.75) && Near(exact_inc.strokes()[0][4].x, 1.0),
                "sketch: a cursor exactly SKETCHINC from the last recorded point is recorded (0, 0.25, 0.5, 0.75, 1)");
  c2::SketchRecorder near_miss(0.25);
  near_miss.PenDown({0, 0});
  near_miss.Move({0.24, 0});
  near_miss.Move({0.25, 0});
  near_miss.Move({0.49, 0});
  near_miss.PenUp();
  d8test::Check(near_miss.strokes().size() == 1 && near_miss.strokes()[0].size() == 2 && Near(near_miss.strokes()[0][1].x, 0.25), "sketch: a cursor 0.24 from the last point is not recorded, 0.25 is, and 0.49 is only 0.24 from that");
  // (2) The distance counts from the last recorded point, not from the pen-down point: with SKETCHINC 0.25 the run 0.2, 0.4, 0.6 records 0.4 only (0.2 is below the increment; 0.4 is 0.4 from the start; then 0.6 is
  //     only 0.2 from 0.4), so the points are {0, 0.4}; measured from the pen-down point 0.6 would be recorded as well.
  c2::SketchRecorder from_last(0.25);
  from_last.PenDown({0, 0});
  for (double x : {0.2, 0.4, 0.6}) from_last.Move({x, 0});
  from_last.PenUp();
  d8test::Check(from_last.strokes().size() == 1 && from_last.strokes()[0].size() == 2 && Near(from_last.strokes()[0][1].x, 0.4), "sketch: the distance is measured from the last recorded point: 0.2 and 0.6 are skipped, 0.4 is recorded");
  // (3) A tolerance is a bound, inclusive: the points (0,0), (2,1), (4,0) have the middle point exactly 1 from the chord, so with SKTOLERANCE 1 the chord alone is enough (2 fit points, one piece) and with 0.99 the
  //     middle point must stay (3 fit points). The points (0,0), (1,0.0001), (2,0) with SKTOLERANCE 0.0005 need only the two ends (0.0001 from the chord); with 0.00005 the middle point stays (3 points).
  c2::SketchSettings tol;
  tol.skpoly = 2;
  tol.sktolerance = 1.0;
  const std::vector<P2> tent = {{0, 0}, {2, 1}, {4, 0}};
  const auto on_edge = c2::ConvertSketch({tent}, tol);
  tol.sktolerance = 0.99;
  const auto inside = c2::ConvertSketch({tent}, tol);
  d8test::Check(on_edge.size() == 1 && on_edge[0].pts.size() == 2 && on_edge[0].pieces.size() == 1 && Deviation(on_edge[0].pieces, tent) <= 1.0 + 1e-6 && inside.size() == 1 && inside[0].pts.size() == 3 && Deviation(inside[0].pieces, tent) <= 0.99 + 1e-6,
                "SKTOLERANCE 1 lets a point exactly 1 from the chord go, 0.99 keeps it");
  const std::vector<P2> flat = {{0, 0}, {1, 0.0001}, {2, 0}};
  tol.sktolerance = 0.0005;
  const auto tiny = c2::ConvertSketch({flat}, tol);
  tol.sktolerance = 0.00005;
  const auto tinier = c2::ConvertSketch({flat}, tol);
  d8test::Check(tiny.size() == 1 && tiny[0].pts.size() == 2 && tiny[0].pieces.size() == 1 && Deviation(tiny[0].pieces, flat) <= 0.0005 + 1e-6 && tinier.size() == 1 && tinier[0].pts.size() == 3 && Deviation(tinier[0].pieces, flat) <= 0.00005 + 1e-6,
                "SKTOLERANCE 0.0005 drops a point 0.0001 from the chord, 0.00005 keeps it");
  // (4) A hump (0,0) (1,0) (2,0) (3,0.5) (4,1) (5,0.5) (6,0) (7,0) (8,0) with SKTOLERANCE 0.5: the three points (0,0), (4,1), (8,0) are not enough (the spline through them strays more than 0.5 from the points beside the top,
  //     measured by the brute-force distance), so more fit points are used, but fewer than all nine, and every recorded point is within 0.5.
  const std::vector<P2> hump = {{0, 0}, {1, 0}, {2, 0}, {3, 0.5}, {4, 1}, {5, 0.5}, {6, 0}, {7, 0}, {8, 0}};
  tol.sktolerance = 0.5;
  const auto refined = c2::ConvertSketch({hump}, tol);
  d8test::Check(Deviation(c2::sketch_detail::CatmullRom({P2{0, 0}, P2{4, 1}, P2{8, 0}}), hump) > 0.5 && refined.size() == 1 && refined[0].pts.size() > 3 && refined[0].pts.size() < hump.size() && Deviation(refined[0].pieces, hump) <= 0.5 + 1e-6,
                "SKTOLERANCE 0.5 on a hump: three fit points stray more than 0.5, so the fit is refined to more points than three but fewer than all nine, every point within 0.5");
  // (5) Several strokes convert one by one: strokes of 3 and 2 points give 2 + 1 = 3 lines (SKPOLY 0), two polylines with 3 and 2 vertices (1), two splines (2).
  const std::vector<std::vector<P2>> pair = {{{0, 0}, {1, 1}, {2, 0}}, {{5, 5}, {6, 5}}};
  c2::SketchSettings multi;
  multi.skpoly = 0;
  const auto m0 = c2::ConvertSketch(pair, multi);
  multi.skpoly = 1;
  const auto m1 = c2::ConvertSketch(pair, multi);
  multi.skpoly = 2;
  const auto m2 = c2::ConvertSketch(pair, multi);
  d8test::Check(m0.size() == 3 && Near(m0[2].pts[0].x, 5) && m1.size() == 2 && m1[0].pts.size() == 3 && m1[1].pts.size() == 2 && Near(m1[1].pts[1].x, 6) && m2.size() == 2 && m2[0].kind == c2::SketchObject::Spline && m2[1].pts.size() == 2,
                "sketch: several strokes convert one by one into 3 lines, 2 polylines or 2 splines");
}

}  // namespace
