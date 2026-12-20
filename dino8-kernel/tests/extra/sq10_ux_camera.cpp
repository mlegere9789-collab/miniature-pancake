// SQ10 ux squad: the viewport lens (ux_camera.h).
//
// Oracles: the angle of view follows tan(fov / 2) = sensor / (2 lens), checked with std::tan on the result (not by recomputing atan), plus exact values
// with a known angle: an 18 mm lens on a 36 mm sensor has tan(fov / 2) = 1, so fov = 90 degrees; a 36 mm lens has tan = 0.5 (fov 53.13 degrees).
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/ux_camera.h"
#include "test_registry.h"

namespace {

using dino8::kernel::ux::ViewLens;
const double kPi = 3.14159265358979323846;

// D8-BLENDER-CENSUS-1711: the lens used by the viewport.
D8_EXTRA_TEST(Sq10UxViewportLens) {
  ViewLens v;
  d8test::Check(v.LensMm() == 50.0 && v.SensorMm() == 36.0, "the default is a 50 mm lens on a 36 mm sensor");
  // tan(fov / 2) = sensor / (2 lens) for lenses over the whole range.
  bool prop = true, mono = true;
  double last = 1e9;
  for (double lens : {1.0, 2.0, 8.5, 18.0, 24.0, 35.0, 50.0, 85.0, 135.0, 200.0, 250.0}) {
    d8test::Check(v.SetLensMm(lens) && v.LensMm() == lens, "setup: the lens is set");
    const double half = 0.5 * v.FovDegrees() * kPi / 180.0;
    prop = prop && std::fabs(std::tan(half) - 36.0 / (2.0 * lens)) < 1e-12 * std::fmax(1.0, 36.0 / (2.0 * lens));
    mono = mono && v.FovDegrees() < last && v.FovDegrees() > 0.0 && v.FovDegrees() < 180.0;
    last = v.FovDegrees();
  }
  d8test::Check(prop, "tan(fov / 2) equals sensor / (2 lens) for 11 lenses from 1 to 250 mm");
  d8test::Check(mono, "a longer lens always gives a narrower angle of view, always between 0 and 180 degrees");
  v.SetLensMm(18.0);
  d8test::Check(std::fabs(v.FovDegrees() - 90.0) < 1e-12, "an 18 mm lens on a 36 mm sensor sees exactly 90 degrees");
  v.SetLensMm(36.0);
  d8test::Check(std::fabs(std::tan(0.5 * v.FovDegrees() * kPi / 180.0) - 0.5) < 1e-14, "a 36 mm lens has tan(fov / 2) = 0.5");
  // The sensor.
  d8test::Check(v.SetSensorMm(24.0) && v.SensorMm() == 24.0 && std::fabs(std::tan(0.5 * v.FovDegrees() * kPi / 180.0) - 24.0 / 72.0) < 1e-14, "a 24 mm sensor with a 36 mm lens gives tan(fov / 2) = 1/3");
  d8test::Check(!v.SetSensorMm(0.99) && !v.SetSensorMm(100.5) && !v.SetSensorMm(std::nan("")) && v.SensorMm() == 24.0 && v.SetSensorMm(1.0) && v.SetSensorMm(100.0) && v.SensorMm() == 100.0, "a sensor from 1 to 100 mm is accepted (ends included), anything else refused");
  v.SetSensorMm(36.0);
  // The lens range 1..250.
  v.SetLensMm(50.0);
  d8test::Check(v.SetLensMm(1.0) && v.LensMm() == 1.0 && v.SetLensMm(250.0) && v.LensMm() == 250.0, "1 mm and 250 mm are the ends of the range and are accepted");
  d8test::Check(!v.SetLensMm(0.999) && !v.SetLensMm(250.001) && !v.SetLensMm(0.0) && !v.SetLensMm(-50.0) && !v.SetLensMm(std::nan("")) && !v.SetLensMm(INFINITY) && v.LensMm() == 250.0, "0.999, 250.001, 0, -50, NaN and infinity are refused and the lens stays");
  // From an angle of view.
  v.SetLensMm(50.0);
  d8test::Check(v.SetFromFovDegrees(90.0) && std::fabs(v.LensMm() - 18.0) < 1e-12, "choosing a 90 degree angle of view gives an 18 mm lens");
  d8test::Check(v.SetFromFovDegrees(2.0 * std::atan(0.5) * 180.0 / kPi) && std::fabs(v.LensMm() - 36.0) < 1e-9, "the angle of view with tan(fov / 2) = 0.5 gives a 36 mm lens");
  bool round_trip = true;
  for (double lens : {1.0, 2.0, 18.0, 50.0, 135.0, 250.0}) {
    ViewLens a;
    a.SetLensMm(lens);
    ViewLens b;
    round_trip = round_trip && b.SetFromFovDegrees(a.FovDegrees()) && std::fabs(b.LensMm() - lens) < 1e-9 * lens;
  }
  d8test::Check(round_trip, "the lens read from its own angle of view comes back (1, 2, 18, 50, 135, 250 mm)");
  v.SetLensMm(50.0);
  d8test::Check(!v.SetFromFovDegrees(0.0) && !v.SetFromFovDegrees(-10.0) && !v.SetFromFovDegrees(180.0) && !v.SetFromFovDegrees(200.0) && !v.SetFromFovDegrees(std::nan("")) && v.LensMm() == 50.0, "angles of 0, -10, 180, 200 degrees and NaN are refused and the lens stays");
  d8test::Check(!v.SetFromFovDegrees(8.0) && v.LensMm() == 50.0 && v.SetFromFovDegrees(8.26) && v.LensMm() < 250.0 && v.LensMm() > 249.0, "8 degrees would need a lens above 250 mm and is refused; 8.26 degrees needs 249.7 mm and is accepted (the 250 mm lens sees 8.2476 degrees)");
  // tan(87.5 degrees) = 22.9038 so 175 degrees needs 18 / 22.9038 = 0.786 mm (refused); tan(85 degrees) = 11.4301 so 170 degrees needs 1.5748 mm (accepted).
  const double before = v.LensMm();
  d8test::Check(!v.SetFromFovDegrees(175.0) && v.LensMm() == before && v.SetFromFovDegrees(170.0) && std::fabs(v.LensMm() - 18.0 / 11.4300523) < 1e-6, "175 degrees needs a lens under 1 mm and is refused; 170 degrees is accepted (a lens of 1.5748 mm)");
  // A lens a rounding error outside the range counts as its end; one a visible amount outside does not. fov1 / fov250 are the angles of the 1 mm and 250 mm lens
  // (2 atan(18 / lens)). d(lens) / d(fov) near 1 mm is about -9 per radian, so +1e-12 degree needs a lens 1.5e-13 below 1 mm (a rounding error: accepted as 1 mm) and
  // +1e-6 degree one 1.5e-7 below (refused). Near 250 mm the lens changes by 1.2e-6 relative per 1e-6 degree.
  {
    ViewLens e;
    e.SetLensMm(50.0);
    const double fov1 = 2.0 * std::atan(18.0) * 180.0 / kPi, fov250 = 2.0 * std::atan(18.0 / 250.0) * 180.0 / kPi;
    d8test::Check(e.SetFromFovDegrees(fov1 + 1e-12) && e.LensMm() == 1.0 && e.SetFromFovDegrees(fov250 - 1e-12) && e.LensMm() == 250.0, "an angle a rounding error beyond the ends gives exactly the 1 mm or the 250 mm lens");
    e.SetLensMm(50.0);
    d8test::Check(!e.SetFromFovDegrees(fov1 + 1e-6) && !e.SetFromFovDegrees(fov250 - 1e-6) && e.LensMm() == 50.0, "an angle 1e-6 degree beyond the ends is refused");
  }
  // Text of a lens: the shortest text that reads back exactly (1.1 is not 1.1000000000000001).
  { ViewLens t; t.SetLensMm(1.1); d8test::Check(t.ToText() == "view_lens_mm=1.1\n", "1.1 mm is saved as view_lens_mm=1.1"); }
  // Reading the lens leaves the sensor the caller has.
  { ViewLens a; a.SetSensorMm(24.0); ViewLens b; b.SetLensMm(85.0); d8test::Check(ViewLens::FromText(b.ToText(), a) && a.LensMm() == 85.0 && a.SensorMm() == 24.0, "reading the saved lens keeps the sensor the object already had"); }
  // Persistence.
  ViewLens s;
  d8test::Check(s.ToText() == "view_lens_mm=50\n", "the default is saved as view_lens_mm=50");
  s.SetLensMm(35.5);
  d8test::Check(s.ToText() == "view_lens_mm=35.5\n", "35.5 mm is saved as view_lens_mm=35.5");
  s.SetLensMm(1.0 / 3.0 * 100.0);
  ViewLens back;
  d8test::Check(ViewLens::FromText(s.ToText(), back) && back.LensMm() == s.LensMm(), "a lens that is not a short decimal reads back exactly");
  ViewLens keep;
  keep.SetLensMm(24.0);
  bool bad = true;
  for (const char* text : {"", "view_lens_mm=\n", "view_lens_mm=0.5\n", "view_lens_mm=251\n", "view_lens_mm=abc\n", "view_lens_mm=50mm\n", "lens=50\n", "view_lens_mm=nan\n"})
    bad = bad && !ViewLens::FromText(text, keep) && keep.LensMm() == 24.0;
  d8test::Check(bad, "missing, empty, out of range, non-numeric or misspelt text is refused and leaves the lens alone");
  d8test::Check(ViewLens::FromText("other=1\n view_lens_mm = 85 \n", keep) && keep.LensMm() == 85.0 && ViewLens::FromText("view_lens_mm=1\n", keep) && keep.LensMm() == 1.0 && ViewLens::FromText("view_lens_mm=250\n", keep) && keep.LensMm() == 250.0, "blanks and other lines are skipped; the ends 1 and 250 read back");
}

}  // namespace
