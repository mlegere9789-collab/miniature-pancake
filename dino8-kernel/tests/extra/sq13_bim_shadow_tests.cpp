// SQ13 bim squad: ground shadows of a building for a series of sun positions (D8-REVIT-SPLIT-5602).  Expected values are closed forms derived in the
// comments: the shadow of a prism with a convex footprint F is F swept along the shadow vector, area(F) + length x (width of F across the shadow direction).
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "dino8/kernel/bim10_solar.h"
#include "dino8/kernel/sq13_bim.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq13bim;
const double kPi = 3.14159265358979323846;
bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

struct Box {
  double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
};
Box Bounds(const std::vector<Pt>& p) {
  Box b;
  for (const Pt& q : p) {
    b.x0 = std::min(b.x0, q.x);
    b.x1 = std::max(b.x1, q.x);
    b.y0 = std::min(b.y0, q.y);
    b.y1 = std::max(b.y1, q.y);
  }
  return b;
}
// Width of the point set measured across the unit direction (ux, uy): the extent along the perpendicular (-uy, ux).
double WidthAcross(const std::vector<Pt>& p, double ux, double uy) {
  double lo = 1e300, hi = -1e300;
  for (const Pt& q : p) {
    const double s = q.x * -uy + q.y * ux;
    lo = std::min(lo, s);
    hi = std::max(hi, s);
  }
  return hi - lo;
}

// D8-REVIT-SPLIT-5602 (shadow positions for a date and time range): a 10 x 6 m footprint with a 12 m high roof.  Sun due south (azimuth 180) at 45 degrees: the shadow
// vector is 12 m towards north, the hull is the rectangle (0,0)-(10,18), area 60 + 12 x 10 = 180.  Sun from the east (90) at 30 degrees: length 12/tan 30 = 20.7846
// towards west, rectangle x -20.7846..10, y 0..6, area 60 + 20.7846 x 6.  Sun south-west (225) at 45 degrees: shadow vector 12 towards the north-east, area
// 60 + 12 x (extent of the footprint across that direction, (10 + 6)/sqrt2 = 11.3137) = 195.76.  Elevation 90 or height 0: the shadow is the footprint (60).  Sun on or
// below the horizon, or a negative height: no shadow.  Triangle (0,0),(8,0),(0,6), height 5, sun south at 45: area 24 + 5 x 8 = 64 and the hull has 4 corners.
// Series at the equator on 21 June 2026 (hours 6 to 18 hourly, 13 frames): at 12:00 the sun stands at 90 - 23.4366 = 66.56 degrees in the north, so the shadow
// reaches 12/tan(66.56) = 5.216 m south of the footprint; at 09:00 (sun in the north-east) it points west-south-west (min x < 0, max x = 10), at 15:00 east-south-east.
D8_EXTRA_TEST(Sq13ShadowSeriesForSunPositions) {
  const std::vector<Pt> fp = {{0, 0}, {10, 0}, {10, 6}, {0, 6}};
  std::vector<Pt> s = PrismShadow(fp, 12.0, 180.0, 45.0);
  Box b = Bounds(s);
  d8test::Check(s.size() == 4 && Near(b.x0, 0.0, 1e-9) && Near(b.x1, 10.0, 1e-9) && Near(b.y0, 0.0, 1e-9) && Near(b.y1, 18.0, 1e-9) && Near(PolygonAreaAbs(s), 180.0, 1e-9), "shadow: sun in the south at 45 degrees throws 12 m north (180 m2)");
  s = PrismShadow(fp, 12.0, 90.0, 30.0);
  b = Bounds(s);
  const double len30 = 12.0 / std::tan(30.0 * kPi / 180.0);
  d8test::Check(Near(len30, 20.784609690826528, 1e-9) && Near(b.x0, -len30, 1e-9) && Near(b.x1, 10.0, 1e-9) && Near(b.y0, 0.0, 1e-9) && Near(b.y1, 6.0, 1e-9) && Near(PolygonAreaAbs(s), 60.0 + len30 * 6.0, 1e-9),
                "shadow: sun in the east at 30 degrees throws 20.78 m west");
  s = PrismShadow(fp, 12.0, 225.0, 45.0);
  b = Bounds(s);
  const double inv = 1.0 / std::sqrt(2.0);
  d8test::Check(Near(PolygonAreaAbs(s), 60.0 + 12.0 * WidthAcross(fp, inv, inv), 1e-9) && Near(WidthAcross(fp, inv, inv), 16.0 * inv, 1e-12) && Near(PolygonAreaAbs(s), 195.76, 0.01) && Near(b.x1, 10.0 + 12.0 * inv, 1e-9) && Near(b.y1, 6.0 + 12.0 * inv, 1e-9) && Near(b.x0, 0.0, 1e-9),
                "shadow: sun in the south-west at 45 degrees throws 12 m north-east (195.76 m2)");
  s = PrismShadow(fp, 12.0, 123.0, 90.0);
  d8test::Check(Near(PolygonAreaAbs(s), 60.0, 1e-9) && s.size() == 4 && Near(PrismShadow(fp, 0.0, 123.0, 20.0).empty() ? -1.0 : PolygonAreaAbs(PrismShadow(fp, 0.0, 123.0, 20.0)), 60.0, 1e-9), "shadow: a sun overhead, or a flat roof at height 0, leaves only the footprint");
  d8test::Check(PrismShadow(fp, 12.0, 180.0, 0.0).empty() && PrismShadow(fp, 12.0, 180.0, -5.0).empty() && PrismShadow(fp, -1.0, 180.0, 45.0).empty() && PrismShadow({{0, 0}, {1, 0}}, 5.0, 180.0, 45.0).empty(), "shadow: sun on or below the horizon, a negative height or a footprint of two points give none");
  const std::vector<Pt> tri = {{0, 0}, {8, 0}, {0, 6}};
  s = PrismShadow(tri, 5.0, 180.0, 45.0);
  d8test::Check(s.size() == 4 && Near(PolygonAreaAbs(s), 64.0, 1e-9) && Near(Bounds(s).y1, 11.0, 1e-9), "shadow: a triangular footprint swept 5 m north has 4 corners and 64 m2");
  // A block away from the origin gives the same area, and the outline is counter-clockwise (positive signed area).
  const std::vector<Pt> farFp = {{100, 50}, {110, 50}, {110, 56}, {100, 56}};
  const std::vector<Pt> farShadow = PrismShadow(farFp, 12.0, 180.0, 45.0);
  double signed2 = 0;
  for (size_t i = 0; i < farShadow.size(); ++i) signed2 += farShadow[i].x * farShadow[(i + 1) % farShadow.size()].y - farShadow[(i + 1) % farShadow.size()].x * farShadow[i].y;
  const std::vector<Pt> farSw = PrismShadow(farFp, 12.0, 225.0, 45.0);
  d8test::Check(Near(PolygonAreaAbs(farShadow), 180.0, 1e-9) && Near(PolygonAreaAbs(farSw), 60.0 + 12.0 * WidthAcross(farFp, inv, inv), 1e-9) && signed2 > 0.0 && Near(signed2 / 2.0, 180.0, 1e-9), "shadow: a block at (100,50) casts the same shadow area and the outline runs counter-clockwise");
  const std::vector<Pt> small = {{0, 0}, {0.5, 0}, {0.5, 0.2}, {0, 0.2}};
  d8test::Check(Near(PolygonAreaAbs(PrismShadow(small, 0.1, 180.0, 45.0)), 0.1 + 0.1 * 0.5, 1e-12) && PrismShadow(small, 0.1, 180.0, 45.0).size() == 4, "shadow: a 0.5 x 0.2 m block of 0.1 m height keeps its exact hull (0.15 m2)");
  d8test::Check(!ShadowSeries(fp, 12.0, {{180.0, 0.0}})[0].sunUp && ShadowSeries(fp, 12.0, {{180.0, 0.0}})[0].outline.empty(), "shadow series: a sun exactly on the horizon is not up");
  const std::vector<ShadowFrame> grazing = ShadowSeries(fp, 12.0, {{180.0, 0.5}, {180.0, 1.0}});
  d8test::Check(grazing[0].sunUp && grazing[1].sunUp && Near(grazing[0].length, 12.0 / std::tan(0.5 * kPi / 180.0), 1e-6) && Near(grazing[0].length, 1375.0, 1.0) && Near(grazing[1].length, 687.5, 0.5) && Near(Bounds(grazing[0].outline).y1, 1381.0, 1.0),
                "shadow series: a sun 0.5 or 1 degree above the horizon is up and throws about 1375 or 687.5 m");
  const std::vector<Pt> cw = {{0, 6}, {10, 6}, {10, 0}, {0, 0}};
  d8test::Check(Near(PolygonAreaAbs(PrismShadow(cw, 12.0, 180.0, 45.0)), 180.0, 1e-9), "shadow: the winding of the footprint does not matter");
  const std::vector<ShadowFrame> sf = ShadowSeries(fp, 12.0, {{180.0, 45.0}, {180.0, -3.0}, {90.0, 30.0}});
  d8test::Check(sf.size() == 3 && sf[0].sunUp && !sf[1].sunUp && sf[2].sunUp && Near(sf[0].area, 180.0, 1e-9) && Near(sf[0].length, 12.0, 1e-9) && sf[1].outline.empty() && Near(sf[1].area, 0.0) && Near(sf[1].length, 0.0) && Near(sf[2].length, len30, 1e-9),
                "shadow series: three frames in the given order, the night frame is empty");

  dino8::kernel::bim10::SunSeriesSpec spec;
  spec.latDeg = 0.0;
  spec.lonDeg = 0.0;
  spec.tzHours = 0.0;
  spec.year0 = spec.year1 = 2026;
  spec.month0 = spec.month1 = 6;
  spec.day0 = spec.day1 = 21;
  spec.startMinute = 360;
  spec.endMinute = 1080;
  spec.intervalMinutes = 60;
  const dino8::kernel::bim10::SunSeries ser = dino8::kernel::bim10::BuildSunSeries(spec);
  std::vector<std::pair<double, double>> azel;
  for (const auto& f : ser.frames) azel.push_back({f.sun.azimuthDeg, f.sun.elevationDeg});
  const std::vector<ShadowFrame> day = ShadowSeries(fp, 12.0, azel);
  d8test::Check(ser.ok && day.size() == 13 && azel.size() == 13, "shadow series: 6:00 to 18:00 hourly gives 13 frames");
  const Box noon = Bounds(day[6].outline);
  const double noonLen = 12.0 / std::tan((90.0 - 23.4366) * kPi / 180.0);
  d8test::Check(day[6].sunUp && Near(day[6].length, noonLen, 0.05) && Near(noon.y0, -noonLen, 0.05) && Near(noon.x0, 0.0, 0.2) && Near(noon.x1, 10.0, 0.2), "shadow series: at noon on the equator the shadow reaches 5.2 m south");
  const Box morning = Bounds(day[3].outline), afternoon = Bounds(day[9].outline);
  d8test::Check(day[3].sunUp && day[9].sunUp && morning.x0 < -1.0 && Near(morning.x1, 10.0, 1e-9) && afternoon.x1 > 11.0 && Near(afternoon.x0, 0.0, 1e-9) && morning.y0 < 0.0 && afternoon.y0 < 0.0,
                "shadow series: the morning shadow points west-south-west, the afternoon one east-south-east");
  d8test::Check(day[1].sunUp && day[11].sunUp && day[3].length > day[5].length && day[9].length > day[7].length && day[5].length > day[6].length, "shadow series: shadows shorten towards noon");
}

}  // namespace
