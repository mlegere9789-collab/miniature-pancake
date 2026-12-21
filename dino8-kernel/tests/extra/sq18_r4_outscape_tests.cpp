// SQ18 r4 test repair: added assertions for Outscape rows whose mutation gate left survivors. Expected values are derived from the definition of a running mean in the comments.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_refine.h"
#include "dino8/kernel/outscape_sunpath.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

}  // namespace

// D8-ENSCAPE-QUALITY-0012: "a limit below 1 behaves as 1". An image buffer that was sized for a frame of two values but has not had a frame averaged yet (samples 0, mean 0 0) is fed
// still frames with limits 0 and -3. A limit of 1 accepts exactly one frame (samples 0 < 1): the running mean after one frame is that frame, (4, 6), samples 1; the next frame, (8, 10),
// is ignored (samples 1 >= 1) so the image stays (4, 6). Limits 0, -1 and -3 must behave identically; with limit 2 the second frame is averaged in: (4+8)/2, (6+10)/2 = (6, 8).
D8_EXTRA_TEST(Sq18R4RefinementLimitBelowOneBehavesAsOneOnABufferWithNoFrameYet) {
  for (int limit : {0, -1, -3, 1}) {
    os::ProgressiveImage img;
    img.limit = limit;
    img.mean = {0.0, 0.0};
    img.samples = 0;
    const bool first = os::RefineProgressively(&img, false, {4.0, 6.0});
    d8test::Check(first && img.samples == 1 && Near(img.mean[0], 4.0, 1e-15) && Near(img.mean[1], 6.0, 1e-15), ("limit " + std::to_string(limit) + ": the first frame is accepted and is the image (4,6)").c_str());
    const bool second = os::RefineProgressively(&img, false, {8.0, 10.0});
    d8test::Check(!second && img.samples == 1 && Near(img.mean[0], 4.0, 1e-15) && Near(img.mean[1], 6.0, 1e-15), ("limit " + std::to_string(limit) + ": the second frame is ignored, the image stays (4,6)").c_str());
  }
  os::ProgressiveImage two;
  two.limit = 2;
  two.mean = {0.0, 0.0};
  const bool a = os::RefineProgressively(&two, false, {4.0, 6.0}), b = os::RefineProgressively(&two, false, {8.0, 10.0}), c = os::RefineProgressively(&two, false, {100.0, 100.0});
  d8test::Check(a && b && !c && two.samples == 2 && Near(two.mean[0], 6.0, 1e-15) && Near(two.mean[1], 8.0, 1e-15), "limit 2: two frames are averaged to (6,8) and the third is ignored");
}

// D8-ENSCAPE-VIDEO-0006 (sun direction in a model that is not aligned with north, and a clock on daylight saving time).
// The file comment of outscape_sunpath.h states the contract: the model azimuth of the sun, measured clockwise from the model +y axis, is the true azimuth plus the north angle, and the
// direction is a unit vector with up component sin(elevation) and horizontal length cos(elevation). Check for the site of the clip test (48.2 N, 16.37 E, zone +1, 21 June 2026) at
// 09:00, 12:00 and 15:00 with north angles 0, 30, 90, 200 and -45 degrees: atan2(x, y) (clockwise from +y) equals the true azimuth plus the angle modulo 360, z = sin(elevation), the horizontal
// length is cos(elevation). Daylight saving time: the clock runs one hour ahead of standard time, so 13:00 with daylight saving is the moment 12:00 without it: same azimuth and elevation.
D8_EXTRA_TEST(Sq18R4SunDirectionFollowsTheNorthAngleAndDaylightSavingMovesTheClock) {
  os::SunSetting site;
  site.year = 2026; site.month = 6; site.day = 21; site.utcOffsetHours = 1.0; site.latDeg = 48.2; site.lonDeg = 16.37;
  const double kRad = 3.14159265358979323846 / 180.0;
  bool all = true;
  int cases = 0;
  for (double clock : {9.0, 12.0, 15.0}) {
    for (double north : {0.0, 30.0, 90.0, 200.0, -45.0}) {
      site.clockHours = clock;
      site.northAngleDeg = 0.0;
      const os::SunPosition p = os::SunPositionOf(site);
      site.northAngleDeg = north;
      const os::Pt3 d = os::SunDirection(site);
      double want = std::fmod(p.azimuthDeg + north, 360.0);
      if (want < 0) want += 360.0;
      double got = std::atan2(d.x, d.y) / kRad;
      if (got < 0) got += 360.0;
      const double diff = std::fabs(std::remainder(got - want, 360.0));
      const double horiz = std::hypot(d.x, d.y);
      if (!(diff < 1e-9 && std::fabs(d.z - std::sin(p.elevationDeg * kRad)) < 1e-12 && std::fabs(horiz - std::cos(p.elevationDeg * kRad)) < 1e-12)) all = false;
      ++cases;
    }
  }
  d8test::Check(cases == 15 && all, "sun direction: the model azimuth is the true azimuth plus the north angle, z = sin(elevation), horizontal length cos(elevation) (15 cases)");
  // north at 90 degrees: north is +x and east is -y: the direction is (north0, -east0, up) of the unturned one.
  site.clockHours = 15.0;
  site.northAngleDeg = 0.0;
  const os::Pt3 d0 = os::SunDirection(site);
  site.northAngleDeg = 90.0;
  const os::Pt3 d90 = os::SunDirection(site);
  d8test::Check(std::fabs(d90.x - d0.y) < 1e-12 && std::fabs(d90.y + d0.x) < 1e-12 && std::fabs(d90.z - d0.z) < 1e-12, "sun direction: a north angle of 90 degrees turns (x, y) into (y, -x)");
  os::SunSetting dst = site, std_time = site;
  dst.northAngleDeg = std_time.northAngleDeg = 0.0;
  dst.clockHours = 13.0;
  dst.daylightSaving = true;
  std_time.clockHours = 12.0;
  std_time.daylightSaving = false;
  const os::SunPosition a = os::SunPositionOf(dst), b = os::SunPositionOf(std_time);
  d8test::Check(std::fabs(a.azimuthDeg - b.azimuthDeg) < 1e-9 && std::fabs(a.elevationDeg - b.elevationDeg) < 1e-9, "sun position: 13:00 on daylight saving time is the moment 12:00 on standard time");
  os::SunSetting no_dst = dst;
  no_dst.daylightSaving = false;
  const os::SunPosition c = os::SunPositionOf(no_dst);
  d8test::Check(std::fabs(c.azimuthDeg - a.azimuthDeg) > 1.0, "sun position: the same clock reading without daylight saving is another moment (more than a degree of azimuth apart)");
}
