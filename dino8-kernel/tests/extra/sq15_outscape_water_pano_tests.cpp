// SQ15 outscape: water and stereo panorama tests for the Register rows D8-ENSCAPE-WATER-0002 (waves with settable height and scale that move),
// -0003 (ripple strength scales the normal tilt, zero is a flat mirror), -0008 (wave phase is a pure function of time), -0009 (shallow water tints
// and darkens the bed) and D8-ENSCAPE-PANO-0006 (stereo layout, eyes), -0007 (eye separation settable, 64 mm by default). Functions under test:
// dino8/kernel/outscape_waves.h and outscape_stereopano.h.
// Oracles: the deep-water dispersion relation w^2 = g k (so the crest of a wave of wavelength 2 pi m moves at sqrt(g) = 3.131557 m/s), the height
// field A sin(k s - w t) worked by hand, the slope of that field for the tilt of the normal, Beer-Lambert absorption worked by hand for the bed
// colour, and the geometry of the omnidirectional stereo projection (two eyes one separation apart on the line at right angles to each ray).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_stereopano.h"
#include "dino8/kernel/outscape_waves.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPi = 3.14159265358979323846;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
std::string S(double v) { char b[64]; std::snprintf(b, sizeof b, "%g", v); return b; }

}  // namespace

// WATER-0002. Clauses: the height of the surface is A sin(k s - w t), A = height / 2, k = 2 pi / wavelength, w = sqrt(g k) (hand: wavelength 2 pi,
// height 0.2: 0.1 at x = pi / 2, 0.05 at x = pi / 6 at t = 0; w = 3.131557 and 7.849650 for wavelengths 2 pi and 1); the height setting is the
// crest to trough height (crest +H/2 and trough -H/2 for H 0.2, 0.5, 1.5); the wavelength setting is the period in space (h(x + L) = h(x) and
// h(x + L / 2) = -h(x) for L 2, 3.5, 0.5); the waves move: a crest that is at x = pi / 2 at t = 0 is at pi / 2 + sqrt(g) t later and keeps its
// height; the pattern repeats after one period 2 pi / w; the direction setting turns the travel (90 degrees: no dependence on x, crest moves along y;
// 180 degrees: the crest moves toward -x); height 0 and a wavelength that is not positive give the flat surface.
D8_EXTRA_TEST(Sq15OutscapeWavesHaveSettableHeightAndScaleAndMoveWithTime) {
  os::WaveSettings w;
  w.heightMetres = 0.2;
  w.wavelengthMetres = 2.0 * kPi;
  Chk(Near(os::WaveAngularFrequency(2.0 * kPi), 3.1315571206669692, 1e-12), "w for wavelength 2 pi is sqrt(g)");
  Chk(Near(os::WaveAngularFrequency(1.0), 7.8496496222858685, 1e-12), "w for wavelength 1 m is 7.84965");
  Chk(os::WaveAngularFrequency(0.0) == 0.0 && os::WaveAngularFrequency(-3.0) == 0.0 && os::WaveAngularFrequency(std::nan("")) == 0.0, "no wave without a positive wavelength");
  Chk(Near(os::WaveHeightAt(w, kPi / 2.0, 0.0, 0.0), 0.1, 1e-12), "height 0.1 at x = pi / 2, t = 0");
  Chk(Near(os::WaveHeightAt(w, kPi / 6.0, 0.0, 0.0), 0.05, 1e-12), "height 0.05 at x = pi / 6, t = 0");
  Chk(Near(os::WaveHeightAt(w, 0.0, 0.0, 0.0), 0.0, 1e-12) && Near(os::WaveHeightAt(w, 3.0 * kPi / 2.0, 0.0, 0.0), -0.1, 1e-12), "zero crossing and trough");
  Chk(Near(os::WaveHeightAt(w, 0.0, 0.0, 1.0), -0.1 * std::sin(3.1315571206669692), 1e-12), "a second later the height at x = 0 is -A sin(w)");
  const double c = 3.1315571206669692;
  for (double t : {0.5, 1.0, 2.5, 100.0}) {
    Chk(Near(os::WaveHeightAt(w, kPi / 2.0 + c * t, 0.0, t), 0.1, 1e-9), "the crest has moved by sqrt(g) t at t = " + S(t));
    Chk(!Near(os::WaveHeightAt(w, kPi / 2.0, 0.0, t), 0.1, 1e-3) || t == 100.0 || Near(std::fmod(c * t, 2.0 * kPi), 0.0, 1e-3), "the old crest place no longer holds a crest at t = " + S(t));
  }
  const double period = 2.0 * kPi / c;
  for (double x : {0.3, 1.7, 4.0}) Chk(Near(os::WaveHeightAt(w, x, 0.0, 0.8 + period), os::WaveHeightAt(w, x, 0.0, 0.8), 1e-12), "the pattern repeats after one period at x = " + S(x));
  for (double H : {0.2, 0.5, 1.5}) {
    os::WaveSettings h = w;
    h.heightMetres = H;
    Chk(Near(os::WaveHeightAt(h, kPi / 2.0, 0.0, 0.0), 0.5 * H, 1e-12) && Near(os::WaveHeightAt(h, 3.0 * kPi / 2.0, 0.0, 0.0), -0.5 * H, 1e-12), "crest and trough of height " + S(H));
  }
  for (double L : {2.0, 3.5, 0.5}) {
    os::WaveSettings s = w;
    s.wavelengthMetres = L;
    for (double x : {0.1, 0.77, 1.9}) {
      Chk(Near(os::WaveHeightAt(s, x + L, 0.0, 0.3), os::WaveHeightAt(s, x, 0.0, 0.3), 1e-9), "period in space L = " + S(L) + " at x = " + S(x));
      Chk(Near(os::WaveHeightAt(s, x + 0.5 * L, 0.0, 0.3), -os::WaveHeightAt(s, x, 0.0, 0.3), 1e-9), "half a wavelength flips the sign, L = " + S(L));
    }
    Chk(Near(os::WaveHeightAt(s, L / 4.0, 0.0, 0.0), 0.1, 1e-9), "the first crest is a quarter wavelength out for L = " + S(L));
  }
  os::WaveSettings up = w;
  up.directionDeg = 90.0;
  Chk(Near(os::WaveHeightAt(up, 0.0, kPi / 2.0, 0.0), 0.1, 1e-12) && Near(os::WaveHeightAt(up, 7.0, kPi / 2.0, 0.0), 0.1, 1e-12), "waves travelling along y do not depend on x");
  Chk(Near(os::WaveHeightAt(up, 0.0, kPi / 2.0 + c * 2.0, 2.0), 0.1, 1e-9), "the crest moves along +y");
  os::WaveSettings back = w;
  back.directionDeg = 180.0;
  Chk(Near(os::WaveHeightAt(back, -(kPi / 2.0) - c * 2.0, 0.0, 2.0), 0.1, 1e-9), "waves travelling along -x have their crest at -(pi / 2) - c t");
  os::WaveSettings flat = w;
  flat.heightMetres = 0.0;
  Chk(os::WaveHeightAt(flat, 1.0, 2.0, 3.0) == 0.0, "height 0 is flat");
  flat = w;
  flat.wavelengthMetres = 0.0;
  Chk(os::WaveHeightAt(flat, 1.0, 2.0, 3.0) == 0.0, "no wavelength, no waves");
  flat = w;
  flat.heightMetres = -1.0;
  Chk(os::WaveHeightAt(flat, kPi / 2.0, 2.0, 3.0) == 0.0, "a negative height is flat");
}

// WATER-0008. Clauses: the height at a time depends on nothing but the position and that time: the frames of a 24 fps clip (frame 0, 12, 24, 48, 96,
// 1000) give the same heights bit for bit when rendered in forward, reverse and shuffled order and alone after other calls, and they equal the closed
// form 0.5 H sin(k x - w t) with w = sqrt(g k) written out in the test; the frame time is frame / fps (12 at 24 fps = 0.5 s, 90 at 30 fps = 3 s);
// the normal is a pure function of time as well; a clip rate that is not positive gives time 0.
D8_EXTRA_TEST(Sq15OutscapeWavePhaseIsAPureFunctionOfTime) {
  os::WaveSettings w;
  w.heightMetres = 0.35;
  w.wavelengthMetres = 1.7;
  w.directionDeg = 30.0;
  const int frames[] = {0, 12, 24, 48, 96, 1000};
  const double xs[] = {0.0, 0.4, 2.2}, ys[] = {0.0, 1.3, -0.6};
  auto closed = [&](double x, double y, double t) {
    const double k = 2.0 * kPi / 1.7, om = std::sqrt(9.80665 * k), d = 30.0 * kPi / 180.0;
    return 0.5 * 0.35 * std::sin(k * (x * std::cos(d) + y * std::sin(d)) - om * t);
  };
  std::vector<double> forward;
  for (int f : frames)
    for (double x : xs)
      for (double y : ys) forward.push_back(os::WaveHeightAt(w, x, y, os::ClipFrameTimeSeconds(f, 24.0)));
  size_t idx = 0;
  for (int f : frames)
    for (double x : xs)
      for (double y : ys) {
        Chk(Near(forward[idx], closed(x, y, f / 24.0), 1e-9), "frame " + S(f) + " equals the closed form at (" + S(x) + ", " + S(y) + ")");
        ++idx;
      }
  const int order[] = {5, 2, 4, 0, 3, 1};
  for (int pass = 0; pass < 2; ++pass)
    for (int oi = 0; oi < 6; ++oi) {
      const int fi = pass == 0 ? 5 - oi : order[oi];
      bool same = true;
      size_t k = static_cast<size_t>(fi) * 9;
      for (double x : xs)
        for (double y : ys) {
          same = same && os::WaveHeightAt(w, x, y, os::ClipFrameTimeSeconds(frames[fi], 24.0)) == forward[k];
          ++k;
        }
      Chk(same, "frame " + S(frames[fi]) + " rendered " + (pass == 0 ? "in reverse" : "shuffled") + " equals the forward run");
    }
  Chk(os::ClipFrameTimeSeconds(12, 24.0) == 0.5 && os::ClipFrameTimeSeconds(90, 30.0) == 3.0 && os::ClipFrameTimeSeconds(0, 60.0) == 0.0, "the frame time is frame / fps");
  Chk(os::ClipFrameTimeSeconds(10, 0.0) == 0.0 && os::ClipFrameTimeSeconds(10, -24.0) == 0.0, "a clip rate that is not positive gives time 0");
  Chk(os::WaveAngularFrequency(0.0) == 0.0 && os::WaveAngularFrequency(-3.0) == 0.0 && os::WaveAngularFrequency(std::nan("")) == 0.0 && os::WaveAngularFrequency(std::numeric_limits<double>::infinity()) == 0.0, "no wave without a positive finite wavelength");
  Chk(Near(os::WaveAngularFrequency(1.7), std::sqrt(9.80665 * 2.0 * kPi / 1.7), 1e-12), "the dispersion relation w = sqrt(g k)");
  os::WaveSettings bad = w;
  bad.wavelengthMetres = 0.0;
  Chk(os::WaveHeightAt(bad, 0.4, 0.1, 2.0) == 0.0, "no wavelength: flat at any time");
  bad = w;
  bad.heightMetres = -0.3;
  Chk(os::WaveHeightAt(bad, 0.4, 0.1, 2.0) == 0.0, "negative height: flat at any time");
  bad = w;
  bad.heightMetres = std::nan("");
  Chk(os::WaveHeightAt(bad, 0.4, 0.1, 2.0) == 0.0, "unknown height: flat at any time");
  bad = w;
  bad.wavelengthMetres = std::numeric_limits<double>::infinity();
  Chk(os::WaveHeightAt(bad, 0.4, 0.1, 2.0) == 0.0, "infinite wavelength: flat at any time");
  // a later frame rendered after an earlier one equals the same frame rendered first (no state is carried)
  const double late = os::WaveHeightAt(w, 0.4, 1.3, os::ClipFrameTimeSeconds(1000, 24.0));
  (void)os::WaveHeightAt(w, 0.4, 1.3, 0.0);
  Chk(os::WaveHeightAt(w, 0.4, 1.3, os::ClipFrameTimeSeconds(1000, 24.0)) == late && late == forward[5 * 9 + 1 * 3 + 1], "frame 1000 rendered again after frame 0 is the same");
}

// WATER-0003. Clauses (waves of height 0.2 and wavelength 2 pi, so A = 0.1 and k = 1; at x = 0, t = 0 the slope is 0.1): strength 1 gives the normal
// (-0.0995037, 0, 0.9950372), 2 gives (-0.196116, 0, 0.980581), 0.5 gives (-0.0499376, 0, 0.998752); the tangent of the tilt (-n.x / n.z) is the
// strength times the slope (0.5, 1, 2 and 4 times 0.1) and the normal is a unit vector; strength 0 gives exactly (0, 0, 1) whatever the phase and
// the waves, which mirrors a ray (0.6, 0, -0.8) to (0.6, 0, 0.8) like a flat mirror, while strength 1 does not; a strength above 4 counts as 4 and
// a negative or unknown one as 0; where the wave slope is zero (phase pi / 2) the normal is flat at every strength; the tilt follows the travel
// direction (90 degrees: the normal tilts along y); a flat sea (height 0) has the flat normal.
D8_EXTRA_TEST(Sq15OutscapeRippleStrengthScalesTheNormalTiltAndZeroIsAFlatMirror) {
  os::WaveSettings w;
  w.heightMetres = 0.2;
  w.wavelengthMetres = 2.0 * kPi;
  const os::Dir3 n1 = os::WaterNormalWithRipple(w, 0.0, 0.0, 0.0, 1.0), n2 = os::WaterNormalWithRipple(w, 0.0, 0.0, 0.0, 2.0), nh = os::WaterNormalWithRipple(w, 0.0, 0.0, 0.0, 0.5);
  Chk(Near(n1.x, -0.09950371902099893, 1e-12) && n1.y == 0.0 && Near(n1.z, 0.9950371902099893, 1e-12), "normal at strength 1");
  Chk(Near(n2.x, -0.19611613513818402, 1e-12) && Near(n2.z, 0.9805806756909201, 1e-12), "normal at strength 2");
  Chk(Near(nh.x, -0.04993761694389223, 1e-12) && Near(nh.z, 0.9987523388778446, 1e-12), "normal at strength 0.5");
  {
    // an oblique wave: travel direction 30 degrees, at (2, 1): phase k (x cos d + y sin d) - w t = 2.2320508 at t = 0 and 0.6662722 at t = 0.5 (w = sqrt(g) = 3.13156), slope q A k cos(phase)
    // with A k = 0.1: -0.0614107 at strength 1 and 0.1572262 at strength 2 at t = 0.5, normal (-slope cos d, -slope sin d, 1) / sqrt(1 + slope^2)
    os::WaveSettings ob = w;
    ob.directionDeg = 30.0;
    const os::Dir3 a = os::WaterNormalWithRipple(ob, 2.0, 1.0, 0.0, 1.0), b = os::WaterNormalWithRipple(ob, 2.0, 1.0, 0.5, 2.0);
    Chk(Near(a.x, 0.053083259153351055, 1e-9) && Near(a.y, 0.030647633961649892, 1e-9) && Near(a.z, 0.998119677258299, 1e-9), "an oblique wave away from the origin tilts the normal as worked by hand (t = 0, strength 1)");
    Chk(Near(b.x, -0.13450950642514325, 1e-9) && Near(b.y, -0.07765909974312013, 1e-9) && Near(b.z, 0.9878644931914259, 1e-9), "and at t = 0.5 with strength 2");
  }
  for (double q : {0.5, 1.0, 2.0, 4.0}) {
    const os::Dir3 n = os::WaterNormalWithRipple(w, 0.0, 0.0, 0.0, q);
    Chk(Near(-n.x / n.z, q * 0.1, 1e-12), "the tilt tangent is " + S(q) + " times the slope");
    Chk(Near(n.x * n.x + n.y * n.y + n.z * n.z, 1.0, 1e-12), "the normal is a unit vector at strength " + S(q));
  }
  double lastTilt = -1.0;
  for (double q : {0.0, 0.25, 0.5, 1.0, 2.0, 3.0, 4.0}) {
    const os::Dir3 n = os::WaterNormalWithRipple(w, 0.0, 0.0, 0.0, q);
    const double tilt = std::acos(n.z);
    Chk(tilt >= lastTilt, "a larger strength tilts the normal farther at " + S(q));
    lastTilt = tilt;
  }
  for (double x : {0.0, 0.7, 2.0, 5.1}) {
    const os::Dir3 z = os::WaterNormalWithRipple(w, x, 0.4, 1.3, 0.0);
    Chk(z.x == 0.0 && z.y == 0.0 && z.z == 1.0, "strength 0 gives exactly the flat normal at x = " + S(x));
  }
  const os::Dir3 zero = os::WaterNormalWithRipple(w, 0.0, 0.0, 0.0, 0.0), one = os::WaterNormalWithRipple(w, 0.0, 0.0, 0.0, 1.0);
  auto reflect = [](const os::Dir3& n, double dx, double dz) {
    const double dn = dx * n.x + dz * n.z;
    return os::Dir3{dx - 2.0 * dn * n.x, -2.0 * dn * n.y, dz - 2.0 * dn * n.z};
  };
  const os::Dir3 mz = reflect(zero, 0.6, -0.8), mo = reflect(one, 0.6, -0.8);
  Chk(Near(mz.x, 0.6, 1e-15) && Near(mz.z, 0.8, 1e-15), "a flat mirror reflects (0.6, 0, -0.8) to (0.6, 0, 0.8)");
  Chk(std::fabs(mo.x - 0.6) > 0.05, "a rippled surface does not mirror it flat");
  const os::Dir3 big = os::WaterNormalWithRipple(w, 0.0, 0.0, 0.0, 40.0), cap = os::WaterNormalWithRipple(w, 0.0, 0.0, 0.0, 4.0);
  Chk(big.x == cap.x && big.z == cap.z, "a strength above 4 counts as 4");
  const os::Dir3 neg = os::WaterNormalWithRipple(w, 0.0, 0.0, 0.0, -2.0), nan = os::WaterNormalWithRipple(w, 0.0, 0.0, 0.0, std::nan(""));
  Chk(neg.x == 0.0 && neg.z == 1.0 && nan.x == 0.0 && nan.z == 1.0, "a negative or unknown strength counts as 0");
  const double halfPeriod = kPi / std::sqrt(9.80665);  // w t = pi: the phase at x = 0 is -pi, cos = -1, the slope -0.1
  const os::Dir3 later = os::WaterNormalWithRipple(w, 0.0, 0.0, halfPeriod, 1.0), quarter = os::WaterNormalWithRipple(w, 0.0, 0.0, halfPeriod / 2.0, 2.0);
  Chk(Near(later.x, 0.09950371902099893, 1e-9) && Near(later.z, 0.9950371902099893, 1e-9), "half a period later the normal tilts the other way");
  Chk(Near(quarter.x, 0.0, 1e-9) && Near(quarter.z, 1.0, 1e-9), "a quarter period later the slope is zero at x = 0");
  os::WaveSettings bad = w;
  bad.wavelengthMetres = 0.0;
  const os::Dir3 b0 = os::WaterNormalWithRipple(bad, 0.3, 0.2, 0.7, 1.0);
  bad = w;
  bad.wavelengthMetres = -2.0;
  const os::Dir3 b1 = os::WaterNormalWithRipple(bad, 0.3, 0.2, 0.7, 1.0);
  bad = w;
  bad.heightMetres = -0.2;
  const os::Dir3 b2 = os::WaterNormalWithRipple(bad, 0.3, 0.2, 0.7, 1.0);
  bad = w;
  bad.heightMetres = std::nan("");
  const os::Dir3 b3 = os::WaterNormalWithRipple(bad, 0.3, 0.2, 0.7, 1.0);
  Chk(b0.x == 0.0 && b0.z == 1.0 && b1.x == 0.0 && b1.z == 1.0 && b2.x == 0.0 && b2.z == 1.0 && b3.x == 0.0 && b3.z == 1.0, "no wavelength, a negative wavelength or height and an unknown height all give the flat normal");
  const os::Dir3 slopeless = os::WaterNormalWithRipple(w, kPi / 2.0, 0.0, 0.0, 3.0);
  Chk(Near(slopeless.x, 0.0, 1e-12) && Near(slopeless.z, 1.0, 1e-12), "the normal is flat at the crest where the slope is zero");
  os::WaveSettings up = w;
  up.directionDeg = 90.0;
  const os::Dir3 ny = os::WaterNormalWithRipple(up, 0.0, 0.0, 0.0, 1.0);
  Chk(Near(ny.y, -0.09950371902099893, 1e-12) && Near(ny.x, 0.0, 1e-12) && Near(ny.z, 0.9950371902099893, 1e-12), "waves travelling along y tilt the normal along y");
  os::WaveSettings flat = w;
  flat.heightMetres = 0.0;
  const os::Dir3 nf = os::WaterNormalWithRipple(flat, 0.0, 0.0, 0.0, 1.0);
  Chk(nf.x == 0.0 && nf.y == 0.0 && nf.z == 1.0, "a flat sea has the flat normal");
}

// WATER-0009. Clauses (bed (0.6, 0.5, 0.4), absorption (0.45, 0.8, 0.9) per metre): the bed seen through depth d is the bed times absorption^(2 d) per
// channel (hand values: depth 0.5 gives (0.27, 0.4, 0.36), depth 1 gives (0.1215, 0.32, 0.324), depth 2 gives (0.0246038, 0.2048, 0.2624)); depth 0 and
// a negative depth give the bed unchanged; every channel falls with depth; the bed takes the tint of the water (red falls fastest, so red over blue
// falls from 1.5 at the surface); clear water (absorption 1) leaves any bed alone at any depth; a black bed stays black.
D8_EXTRA_TEST(Sq15OutscapeShallowWaterTintsAndDarkensTheBedWithDepth) {
  const os::Rgb3 bed{0.6, 0.5, 0.4}, ab{0.45, 0.8, 0.9};
  const os::Rgb3 d0 = os::WaterBedColour(bed, ab, 0.0), dn = os::WaterBedColour(bed, ab, -3.0);
  Chk(d0.r == 0.6 && d0.g == 0.5 && d0.b == 0.4 && dn.r == 0.6 && dn.g == 0.5 && dn.b == 0.4, "no water, no change");
  const os::Rgb3 d05 = os::WaterBedColour(bed, ab, 0.5), d1 = os::WaterBedColour(bed, ab, 1.0), d2 = os::WaterBedColour(bed, ab, 2.0);
  Chk(Near(d05.r, 0.27, 1e-12) && Near(d05.g, 0.4, 1e-12) && Near(d05.b, 0.36, 1e-12), "bed under half a metre of water");
  Chk(Near(d1.r, 0.1215, 1e-12) && Near(d1.g, 0.32, 1e-12) && Near(d1.b, 0.324, 1e-12), "bed under one metre of water");
  Chk(Near(d2.r, 0.0246037500, 1e-12) && Near(d2.g, 0.2048, 1e-12) && Near(d2.b, 0.2624400, 1e-12), "bed under two metres of water");
  double pr = 1.0, pg = 1.0, pb = 1.0, ratioPrev = 1.5 + 1e-9;
  for (double d = 0.1; d <= 3.0; d += 0.1) {
    const os::Rgb3 c = os::WaterBedColour(bed, ab, d);
    Chk(c.r < pr && c.g < pg && c.b < pb, "every channel is darker at depth " + S(d));
    Chk(c.r / c.b < ratioPrev, "the bed gets bluer-green as red goes first at depth " + S(d));
    pr = c.r; pg = c.g; pb = c.b; ratioPrev = c.r / c.b;
  }
  for (double d : {0.0, 0.3, 4.0}) {
    const os::Rgb3 c = os::WaterBedColour(bed, os::Rgb3{1.0, 1.0, 1.0}, d);
    Chk(c.r == 0.6 && c.g == 0.5 && c.b == 0.4, "clear water leaves the bed alone at depth " + S(d));
    const os::Rgb3 k = os::WaterBedColour(os::Rgb3{0.0, 0.0, 0.0}, ab, d);
    Chk(k.r == 0.0 && k.g == 0.0 && k.b == 0.0, "a black bed stays black at depth " + S(d));
  }
}

// PANO-0006. Clauses (eye image 4096 x 2048): stacked puts the left eye on top at (0, 0) and the right eye below it at (0, 2048) in a 4096 x 4096 file;
// side by side puts the left eye at (0, 0) and the right eye at (4096, 0) in an 8192 x 2048 file; the eye size is kept; the two eyes of a column
// look along the same ray from points one separation apart (0.064 m: left (-0.032, 0, 0) and right (0.032, 0, 0) at longitude 0, right (0, 0, -0.032)
// at 90 degrees, (-0.032, 0, 0) at 180 and (0, 0, 0.032) at -90), the right eye on the right of the ray, the baseline at right angles to the ray
// and the rig centre halfway between them at every longitude (24 steps around); a separation of 0 gives both eyes at the rig centre; a size below 1
// gives an empty layout.
D8_EXTRA_TEST(Sq15OutscapeStereoPanoramaHoldsTwoEyesStackedOrSideBySide) {
  const os::StereoPanoImage st = os::StereoPanoLayoutFor(os::StereoLayout::Stacked, 4096, 2048);
  Chk(st.width == 4096 && st.height == 4096 && st.leftX == 0 && st.leftY == 0 && st.rightX == 0 && st.rightY == 2048 && st.eyeWidth == 4096 && st.eyeHeight == 2048, "stacked layout");
  const os::StereoPanoImage sb = os::StereoPanoLayoutFor(os::StereoLayout::SideBySide, 4096, 2048);
  Chk(sb.width == 8192 && sb.height == 2048 && sb.leftX == 0 && sb.leftY == 0 && sb.rightX == 4096 && sb.rightY == 0 && sb.eyeWidth == 4096 && sb.eyeHeight == 2048, "side by side layout");
  const os::StereoPanoImage tiny = os::StereoPanoLayoutFor(os::StereoLayout::Stacked, 1, 1), tiny2 = os::StereoPanoLayoutFor(os::StereoLayout::SideBySide, 1, 1);
  Chk(tiny.width == 1 && tiny.height == 2 && tiny.rightY == 1 && tiny2.width == 2 && tiny2.height == 1 && tiny2.rightX == 1, "one pixel eyes are laid out too");
  const os::StereoPanoImage bad = os::StereoPanoLayoutFor(os::StereoLayout::Stacked, 0, 2048), bad2 = os::StereoPanoLayoutFor(os::StereoLayout::SideBySide, 4096, -1);
  Chk(bad.width == 0 && bad.height == 0 && bad.eyeWidth == 0 && bad2.width == 0 && bad2.rightX == 0, "a size below 1 gives an empty layout");
  const double sep = 0.064;
  const os::Dir3 l0 = os::StereoEyeOrigin(0.0, false, sep), r0 = os::StereoEyeOrigin(0.0, true, sep);
  Chk(Near(l0.x, -0.032, 1e-15) && l0.y == 0.0 && Near(l0.z, 0.0, 1e-15) && Near(r0.x, 0.032, 1e-15) && Near(r0.z, 0.0, 1e-15), "eyes at longitude 0");
  const os::Dir3 r90 = os::StereoEyeOrigin(kPi / 2.0, true, sep), r180 = os::StereoEyeOrigin(kPi, true, sep), rm90 = os::StereoEyeOrigin(-kPi / 2.0, true, sep);
  Chk(Near(r90.x, 0.0, 1e-15) && Near(r90.z, -0.032, 1e-15), "right eye at longitude 90 degrees");
  Chk(Near(r180.x, -0.032, 1e-15) && Near(r180.z, 0.0, 1e-15), "right eye at longitude 180 degrees");
  Chk(Near(rm90.x, 0.0, 1e-15) && Near(rm90.z, 0.032, 1e-15), "right eye at longitude -90 degrees");
  for (int i = 0; i < 24; ++i) {
    const double lon = i * 2.0 * kPi / 24.0 - kPi;
    const os::Dir3 l = os::StereoEyeOrigin(lon, false, sep), r = os::StereoEyeOrigin(lon, true, sep);
    const os::Dir3 ray{std::sin(lon), 0.0, std::cos(lon)}, rightOfRay{std::cos(lon), 0.0, -std::sin(lon)};
    const os::Dir3 base{r.x - l.x, r.y - l.y, r.z - l.z};
    Chk(Near(std::sqrt(base.x * base.x + base.y * base.y + base.z * base.z), sep, 1e-14), "the eyes are one separation apart at longitude step " + S(i));
    Chk(Near(base.x * ray.x + base.z * ray.z, 0.0, 1e-14), "the baseline is at right angles to the ray at longitude step " + S(i));
    Chk(Near(base.x * rightOfRay.x + base.z * rightOfRay.z, sep, 1e-14), "the right eye is on the right of the ray at longitude step " + S(i));
    Chk(Near(l.x + r.x, 0.0, 1e-15) && Near(l.z + r.z, 0.0, 1e-15), "the rig centre is halfway between the eyes at longitude step " + S(i));
  }
  const os::Dir3 mono = os::StereoEyeOrigin(1.0, true, 0.0);
  Chk(mono.x == 0.0 && mono.y == 0.0 && mono.z == 0.0, "no separation puts both eyes at the rig centre");
}

// PANO-0007. Clauses: the default eye separation of the panorama settings is 0.064 m (64 mm, exactly, and within 60 to 68 mm "about the human
// average"); it is settable (set to 0.058 the eye origins move to +-0.029 at longitude 0, to 0.07 they move to +-0.035); the default layout is the stacked one;
// the separation is the baseline length at every longitude (hand values 0.058 and 0.07 at longitude 0.7); the default constant equals the settings default.
D8_EXTRA_TEST(Sq15OutscapeStereoEyeSeparationIsSettableAndDefaultsToSixtyFourMillimetres) {
  const os::StereoPanoSettings def;
  Chk(def.separationMetres == 0.064 && os::kDefaultEyeSeparationMetres == 0.064, "the default separation is 64 mm");
  Chk(def.separationMetres > 0.060 && def.separationMetres < 0.068, "about the human average");
  Chk(def.layout == os::StereoLayout::Stacked, "the default layout is stacked");
  const os::Dir3 rd = os::StereoEyeOrigin(0.0, true, def.separationMetres);
  Chk(Near(rd.x, 0.032, 1e-15) && rd.y == 0.0 && Near(rd.z, 0.0, 1e-15), "the default right eye is 32 mm from the centre, level with it");
  const os::Dir3 rl = os::StereoEyeOrigin(0.7, true, def.separationMetres), ll = os::StereoEyeOrigin(0.7, false, def.separationMetres);
  Chk(Near(rl.x, 0.032 * 0.76484218728, 1e-10) && Near(rl.z, -0.032 * 0.64421768723, 1e-10) && rl.y == 0.0 && Near(ll.x, -rl.x, 1e-15) && Near(ll.z, -rl.z, 1e-15) && ll.y == 0.0, "at longitude 0.7 the default eyes sit 32 mm from the centre, turned with the ray (cos 0.7 = 0.764842, sin 0.7 = 0.644218)");
  os::StereoPanoSettings s;
  s.separationMetres = 0.058;
  Chk(Near(os::StereoEyeOrigin(0.0, true, s.separationMetres).x, 0.029, 1e-15) && Near(os::StereoEyeOrigin(0.0, false, s.separationMetres).x, -0.029, 1e-15), "separation set to 58 mm");
  s.separationMetres = 0.07;
  Chk(Near(os::StereoEyeOrigin(0.0, true, s.separationMetres).x, 0.035, 1e-15) && Near(os::StereoEyeOrigin(0.0, false, s.separationMetres).x, -0.035, 1e-15), "separation set to 70 mm");
  for (double sep : {0.058, 0.07}) {
    const os::Dir3 l = os::StereoEyeOrigin(0.7, false, sep), r = os::StereoEyeOrigin(0.7, true, sep);
    Chk(Near(std::hypot(r.x - l.x, r.z - l.z), sep, 1e-14), "the baseline is the separation " + S(sep) + " at longitude 0.7");
  }
  const os::Dir3 a = os::StereoEyeOrigin(0.7, true, 0.058), b = os::StereoEyeOrigin(0.7, true, 0.07);
  Chk(a.x != b.x && a.z != b.z, "a different separation gives a different eye origin");
}
