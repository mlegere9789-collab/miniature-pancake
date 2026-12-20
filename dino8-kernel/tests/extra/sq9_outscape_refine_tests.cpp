// SQ9 outscape: tests for progressive refinement (D8-ENSCAPE-QUALITY-0012), the automatic / manual exposure switch
// (D8-ENSCAPE-EXPOSURE-0008), flat material-id colours (D8-ENSCAPE-STYLES-0013) and the absorbing two-pane unit at oblique
// incidence (D8-ENSCAPE-SPLIT-7003). Functions under test: dino8/kernel/outscape_refine.h. Every expected value is a closed
// form worked out in the comments, or a separate computation written here by a different route (a photon-bookkeeping
// simulation of the glazing built from the Fresnel sine and tangent laws; an exhaustive pass over all 2^24 id colours).
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_refine.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPi = 3.14159265358979323846;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }

}  // namespace

// Progressive refinement. Clauses: the first frame of a still camera starts the image; each further frame is averaged in
// (running mean of the frames since the camera stopped); the change per update is (x_n - mean_{n-1}) / n so it shrinks; at the
// sample limit further frames are ignored and the image is frozen; any camera movement restarts from the new frame alone (also
// after the limit was reached); a frame of a different size restarts; a limit below 1 behaves as 1.
D8_EXTRA_TEST(Sq9OutscapeProgressiveRefinementAveragesUntilTheSampleLimit) {
  // Truth c = (0.2, 0.5, 0.8) with an alternating error of amplitude d = (0.1, 0.2, 0.3): frame k (k = 1, 2, ...) is c + (-1)^(k+1) d.
  // The mean of the first n frames is c + d / n for odd n and exactly c for even n, so the error is d/n at odd n and 0 at even n.
  const double c[3] = {0.2, 0.5, 0.8}, d[3] = {0.1, 0.2, 0.3};
  auto frame = [&](int k) {
    std::vector<double> f(3);
    for (int i = 0; i < 3; ++i) f[i] = c[i] + ((k % 2 == 1) ? d[i] : -d[i]);
    return f;
  };
  os::ProgressiveImage img;
  img.limit = 5;
  Chk(os::RefineProgressively(&img, false, frame(1)) && img.samples == 1, "the first frame starts the image even when the camera did not move");
  Chk(Near(img.mean[0], 0.3, 1e-15) && Near(img.mean[1], 0.7, 1e-15) && Near(img.mean[2], 1.1, 1e-15), "after 1 frame the image is that frame (0.3, 0.7, 1.1)");
  double lastStep = 1e9;
  for (int n = 2; n <= 5; ++n) {
    const std::vector<double> before = img.mean;
    Chk(os::RefineProgressively(&img, false, frame(n)) && img.samples == n, "frame " + std::to_string(n) + " is averaged in");
    for (int i = 0; i < 3; ++i) {
      const double wantMean = c[i] + ((n % 2 == 1) ? d[i] / n : 0.0);
      Chk(Near(img.mean[i], wantMean, 1e-14), "n=" + std::to_string(n) + " channel " + std::to_string(i) + ": mean c + d/n (odd n) or c (even n)");
    }
    // the step: (x_n - mean_{n-1}) / n; e.g. n=2: x_2 = c - d, mean_1 = c + d -> step -2d / 2 = -d.
    const double step = std::fabs(img.mean[2] - before[2]);
    // offsets from the truth: x_n is +d (odd n) or -d (even n); mean_{n-1} is d/(n-1) when n-1 is odd and 0 when it is even
    const double wantStep = std::fabs(((n % 2 == 1) ? d[2] : -d[2]) - (((n - 1) % 2 == 1) ? d[2] / (n - 1) : 0.0)) / n;
    Chk(Near(step, wantStep, 1e-14), "the change made by frame " + std::to_string(n) + " is |x_n - mean_{n-1}| / n");
    Chk(step <= lastStep + 1e-15, "frame-to-frame change does not grow");
    lastStep = step;
  }
  // at the limit
  const std::vector<double> frozen = img.mean;
  Chk(!os::RefineProgressively(&img, false, frame(6)) && img.samples == 5, "the sixth frame is ignored at limit 5");
  Chk(img.mean == frozen, "the image is frozen at the limit");
  Chk(!os::RefineProgressively(&img, false, frame(7)) && img.mean == frozen, "and stays frozen");
  // camera moves: restart from the new frame alone
  const std::vector<double> moved = {0.9, 0.9, 0.9};
  Chk(os::RefineProgressively(&img, true, moved) && img.samples == 1 && img.mean == moved, "a camera move after the limit restarts from the new frame alone");
  Chk(os::RefineProgressively(&img, false, {0.5, 0.5, 0.5}) && img.samples == 2 && Near(img.mean[0], 0.7, 1e-15), "refinement resumes after the move: (0.9 + 0.5) / 2 = 0.7");
  // moving mid-way restarts too, forgetting the earlier frames: after (0.9, 0.5) a move frame 0.1 gives exactly 0.1
  Chk(os::RefineProgressively(&img, true, {0.1, 0.1, 0.1}) && img.samples == 1 && img.mean[1] == 0.1, "a camera move in the middle of refinement forgets the earlier frames");
  // a different frame size restarts even for a still camera
  Chk(os::RefineProgressively(&img, false, {1.0, 2.0}) && img.samples == 1 && img.mean.size() == 2 && img.mean[1] == 2.0, "a frame of another size restarts the image");
  // limits below 1 behave as 1
  os::ProgressiveImage one;
  one.limit = 0;
  Chk(os::RefineProgressively(&one, false, {4.0}) && one.samples == 1, "limit 0: the first frame is still shown");
  Chk(!os::RefineProgressively(&one, false, {8.0}) && one.mean[0] == 4.0, "limit 0 behaves as limit 1: the second frame is ignored");
  os::ProgressiveImage two;
  two.limit = 2;
  os::RefineProgressively(&two, false, {4.0});
  Chk(os::RefineProgressively(&two, false, {8.0}) && two.mean[0] == 6.0 && !os::RefineProgressively(&two, false, {100.0}) && two.mean[0] == 6.0,
      "limit 2: (4 + 8) / 2 = 6 and then frozen");
  // A longer unrelated sequence against a plain sum / n computed here: 40 frames of a deterministic pseudo-random series on 2 channels.
  os::ProgressiveImage longImg;
  longImg.limit = 100;
  std::vector<double> sum(2, 0.0);
  uint64_t s = 12345;
  bool allEqual = true;
  for (int n = 1; n <= 40; ++n) {
    std::vector<double> f(2);
    for (int i = 0; i < 2; ++i) {
      s = s * 6364136223846793005ULL + 1442695040888963407ULL;
      f[i] = static_cast<double>(s >> 40) / 16777216.0;
      sum[i] += f[i];
    }
    os::RefineProgressively(&longImg, false, f);
    for (int i = 0; i < 2; ++i)
      if (!Near(longImg.mean[i], sum[i] / n, 1e-12)) allEqual = false;
  }
  Chk(allEqual && longImg.samples == 40, "40 frames: the displayed image equals the plain mean of the frames after every update");
}

// Automatic or manual exposure. Clauses: manual exposure uses the scale of the fixed EV100 whatever the scene, the previous scale
// or the time step, so output brightness follows scene luminance; automatic exposure picks the EV100 of the reflected-light meter
// equation for the metered average luminance (K = 12.5), limited to the allowed EV range, and approaches its scale exponentially
// with the time constant; switching between the modes uses the rule of the mode being switched to.
D8_EXTRA_TEST(Sq9OutscapeExposureSwitchAutomaticFollowsTheSceneManualStaysFixed) {
  using os::ExposureMode;
  // EV 12: display white at 1.2 * 2^12 = 4915.2 cd/m2, scale 1 / 4915.2 = 2.0345052e-4.
  const double manualScale = 1.0 / 4915.2;
  const double bright = 1000.0, dark = 1.0;  // a bright room and a dark room (average luminance in cd/m2)
  const double mBright = os::NextExposureScale(ExposureMode::Manual, 12.0, bright, 5.0, 0.1, 1.0, -4.0, 20.0);
  const double mDark = os::NextExposureScale(ExposureMode::Manual, 12.0, dark, 7.0, 3.0, 0.0, -4.0, 20.0);
  Chk(Near(mBright, manualScale, 1e-18) && Near(mDark, manualScale, 1e-18), "manual: the scale is 1/4915.2 whatever the scene, the current scale or the time step");
  // so brightness follows the scene: 1000 cd/m2 -> 0.2034505, 1 cd/m2 -> 2.0345e-4: a factor 1000.
  Chk(Near(bright * mBright, 0.20345052, 1e-8) && Near(dark * mDark, 2.0345052e-4, 1e-11), "manual: output brightness of the average is proportional to the scene (0.2035 against 0.0002)");
  // Another manual EV: EV 10 -> 1/(1.2 * 1024) = 8.138020833e-4.
  Chk(Near(os::NextExposureScale(ExposureMode::Manual, 10.0, bright, 1.0, 1.0, 1.0, -4.0, 20.0), 8.138020833e-4, 1e-13), "manual EV 10 gives scale 1/(1.2 * 1024)");
  // Automatic with an instant adaptation: EV = log2(L * 100 / 12.5) = log2(8 L); display white at 1.2 * 8 L = 9.6 L; so L * scale = 1/9.6 = 0.1041667 for any L.
  for (double L : {0.5, 1.0, 40.0, 1000.0}) {
    const double a = os::NextExposureScale(ExposureMode::Automatic, 12.0, L, 123.0, 1.0, 0.0, -4.0, 20.0);
    Chk(Near(a, 1.0 / (9.6 * L), 1e-12 / L), "automatic, instant: scale is 1 / (9.6 L) for L = " + std::to_string(L));
    Chk(Near(L * a, 1.0 / 9.6, 1e-12), "automatic: the average always lands at 0.1041667 whatever the scene, L = " + std::to_string(L));
  }
  // The EV limits: L = 1e-5 would ask EV = log2(8e-5) = -13.6, limited to evMin = 4 -> scale 1/(1.2 * 16) = 0.05208333;
  // L = 1e6 asks log2(8e6) = 22.9, limited to evMax = 15 -> 1/(1.2 * 32768) = 2.5431315e-5.
  Chk(Near(os::NextExposureScale(ExposureMode::Automatic, 12.0, 1e-5, 0.0, 1.0, 0.0, 4.0, 15.0), 1.0 / 19.2, 1e-12), "automatic: a very dark scene is held at the lowest EV (scale 1/19.2)");
  Chk(Near(os::NextExposureScale(ExposureMode::Automatic, 12.0, 1e6, 0.0, 1.0, 0.0, 4.0, 15.0), 1.0 / 39321.6, 1e-15), "automatic: a very bright scene is held at the highest EV (scale 1/39321.6)");
  // Adaptation: current 0.2, target (L = 1: 1/9.6 = 0.10416667), dt = tau = 1: target + (current - target) / e = 0.1041667 + 0.0958333 * 0.3678794 = 0.1394156.
  const double step = os::NextExposureScale(ExposureMode::Automatic, 12.0, 1.0, 0.2, 1.0, 1.0, -4.0, 20.0);
  Chk(Near(step, 0.10416666667 + 0.09583333333 * std::exp(-1.0), 1e-9), "automatic: after dt = tau the scale is 63.2 % of the way to the target (0.1394156)");
  // dt = 0 keeps the current scale; manual ignores that.
  Chk(Near(os::NextExposureScale(ExposureMode::Automatic, 12.0, 1.0, 0.2, 0.0, 1.0, -4.0, 20.0), 0.2, 1e-15), "automatic: a zero time step keeps the current scale");
  // Camera moves from the bright room to the dark room over frames: automatic output brightness of the average stays at 0.1041667 once adapted, manual changes by 1000.
  double autoScale = os::NextExposureScale(ExposureMode::Automatic, 12.0, bright, 1.0, 100.0, 0.0, -4.0, 20.0);
  const double autoBrightRoom = bright * autoScale;
  autoScale = os::NextExposureScale(ExposureMode::Automatic, 12.0, dark, autoScale, 100.0, 0.0, -4.0, 20.0);
  const double autoDarkRoom = dark * autoScale;
  Chk(Near(autoBrightRoom, autoDarkRoom, 1e-12) && Near(autoDarkRoom, 0.1041666667, 1e-9), "bright room to dark room: automatic keeps the displayed brightness (0.10417 in both)");
  Chk(Near(bright * mBright / (dark * mDark), 1000.0, 1e-9), "bright room to dark room: manual displayed brightness drops by a factor 1000");
  // Switching modes mid-way: Manual -> Automatic starts the automatic adaptation from the previous (manual) scale.
  const double sw = os::NextExposureScale(ExposureMode::Automatic, 12.0, 1.0, manualScale, 2.0, 2.0, -4.0, 20.0);
  Chk(Near(sw, 0.10416666667 + (manualScale - 0.10416666667) * std::exp(-1.0), 1e-9), "switching manual -> automatic adapts from the manual scale toward the scene scale");
  // and Automatic -> Manual returns exactly to the manual scale at once.
  Chk(os::NextExposureScale(ExposureMode::Manual, 12.0, 1.0, sw, 2.0, 2.0, -4.0, 20.0) == manualScale, "switching automatic -> manual returns at once to the manual scale");
}

// Flat material-id colours. Clauses: ids 0.. have fixed distinct opaque colours (hand-worked: id 0 (158,55,121), 1 (60,110,242), 2 (218,166,107),
// 3 (120,221,228)); over all 2^24 - 1 usable ids no two share a colour, black is never used, and every id is recovered exactly from its colour;
// neighbouring ids differ clearly in red; ids at or above 2^24 - 1 and black have no mapping; the selection mask of a material marks exactly
// its pixels.
D8_EXTRA_TEST(Sq9OutscapeFlatMaterialColoursAreUniqueAndSelectOnlyTheirPixels) {
  // Hand-worked: (id + 1) * 0x9E3779 mod 2^24. 1 * 0x9E3779 = 0x9E3779 -> bytes 9E 37 79 = (158, 55, 121).
  // 2 * 0x9E3779 = 0x13C6EF2 -> low 24 bits 3C 6E F2 = (60, 110, 242). 3 * = 0x1DAA66B -> DA A6 6B = (218, 166, 107).
  // 4 * = 0x278DDE4 -> 78 DD E4 = (120, 221, 228).
  const uint8_t want[4][3] = {{158, 55, 121}, {60, 110, 242}, {218, 166, 107}, {120, 221, 228}};
  for (uint32_t id = 0; id < 4; ++id) {
    os::IdColour c;
    Chk(os::MaterialIdColour(id, &c) && c.r == want[id][0] && c.g == want[id][1] && c.b == want[id][2], "material " + std::to_string(id) + " has its hand-worked colour");
  }
  // Exhaustive: every usable id, a bitmap of 2^24 codes.
  std::vector<uint8_t> seen(1u << 24, 0);
  bool unique = true, inverse = true, notBlack = true, redApart = true;
  os::IdColour prev;
  for (uint32_t id = 0; id < (1u << 24) - 1; ++id) {
    os::IdColour c;
    if (!os::MaterialIdColour(id, &c)) {
      unique = false;
      break;
    }
    const uint32_t code = (static_cast<uint32_t>(c.r) << 16) | (static_cast<uint32_t>(c.g) << 8) | c.b;
    if (code == 0) notBlack = false;
    if (seen[code]) unique = false;
    seen[code] = 1;
    uint32_t back = 0;
    if (!os::MaterialIdFromColour(c, &back) || back != id) inverse = false;
    // consecutive ids: the red byte moves by 0x9E or 0x9F (158 or 159) mod 256, i.e. circular distance 97 or 98 or 158..: at least 90
    if (id > 0) {
      const int dr = std::abs(static_cast<int>(c.r) - static_cast<int>(prev.r));
      const int circ = std::min(dr, 256 - dr);
      if (circ < 90) redApart = false;
    }
    prev = c;
  }
  Chk(unique, "all 16777214 usable ids have pairwise different colours");
  Chk(inverse, "the id is recovered exactly from the colour for every usable id");
  Chk(notBlack, "black is never used as a material colour");
  Chk(redApart, "consecutive ids differ in red by at least 90 levels (circular distance)");
  Chk(!seen[0], "the code 0 (black) stays free for the background");
  // Limits.
  os::IdColour c;
  Chk(os::MaterialIdColour((1u << 24) - 2, &c), "the last usable id is 2^24 - 2");
  Chk(!os::MaterialIdColour((1u << 24) - 1, &c) && !os::MaterialIdColour(0xFFFFFFFFu, &c), "ids from 2^24 - 1 up have no colour");
  uint32_t id = 77;
  Chk(!os::MaterialIdFromColour({0, 0, 0}, &id) && id == 77, "black has no material and leaves the output alone");
  // Selection masks on a 4 x 3 image: ids 5, 6, 7 and black background (top-down rows).
  //   row 0: 5 5 . 6      row 1: . 6 6 7      row 2: 7 . . 5
  const int map[12] = {5, 5, -1, 6, -1, 6, 6, 7, 7, -1, -1, 5};
  std::vector<uint8_t> img(12 * 3, 0);
  for (int p = 0; p < 12; ++p) {
    if (map[p] < 0) continue;
    os::IdColour k;
    os::MaterialIdColour(static_cast<uint32_t>(map[p]), &k);
    img[3 * p] = k.r;
    img[3 * p + 1] = k.g;
    img[3 * p + 2] = k.b;
  }
  for (int m : {5, 6, 7}) {
    const std::vector<uint8_t> mask = os::MaterialIdMask(img, 4, 3, static_cast<uint32_t>(m));
    bool ok = mask.size() == 12;
    for (int p = 0; ok && p < 12; ++p) ok = (mask[p] == (map[p] == m ? 255 : 0));
    Chk(ok, "the mask of material " + std::to_string(m) + " marks exactly its pixels");
  }
  // Materials whose colours agree in two channels must still be told apart by the third (pairs found by a search over the first 300000 ids).
  for (int skip = 0; skip < 3; ++skip) {  // the channel that differs: 0 red, 1 green, 2 blue
    std::vector<int> firstOfKey(1u << 16, -1);
    uint32_t ia = 0, ib = 0;
    bool found = false;
    for (uint32_t id2 = 0; id2 < 300000 && !found; ++id2) {
      os::IdColour c2;
      os::MaterialIdColour(id2, &c2);
      const uint32_t key = skip == 0 ? ((c2.g << 8) | c2.b) : (skip == 1 ? ((c2.r << 8) | c2.b) : ((c2.r << 8) | c2.g));
      if (firstOfKey[key] >= 0) {
        os::IdColour c1;
        os::MaterialIdColour(static_cast<uint32_t>(firstOfKey[key]), &c1);
        if (skip == 0 ? c1.r != c2.r : (skip == 1 ? c1.g != c2.g : c1.b != c2.b)) {
          ia = static_cast<uint32_t>(firstOfKey[key]);
          ib = id2;
          found = true;
        }
      } else {
        firstOfKey[key] = static_cast<int>(id2);
      }
    }
    os::IdColour ca, cb;
    os::MaterialIdColour(ia, &ca);
    os::MaterialIdColour(ib, &cb);
    const std::vector<uint8_t> two = {ca.r, ca.g, ca.b, cb.r, cb.g, cb.b};
    const std::vector<uint8_t> ma = os::MaterialIdMask(two, 2, 1, ia), mb = os::MaterialIdMask(two, 2, 1, ib);
    Chk(found && ma.size() == 2 && mb.size() == 2 && ma[0] == 255 && ma[1] == 0 && mb[0] == 0 && mb[1] == 255,
        std::string("two materials whose colours agree in two channels are told apart by the ") + (skip == 0 ? "red" : (skip == 1 ? "green" : "blue")) + " channel");
  }
  const std::vector<uint8_t> absent = os::MaterialIdMask(img, 4, 3, 8);
  bool none = absent.size() == 12;
  for (uint8_t v : absent) none = none && v == 0;
  Chk(none, "the mask of a material that is not in the image is empty");
  Chk(os::MaterialIdMask(img, 4, 4, 5).empty() && os::MaterialIdMask(img, 2, 2, 5).empty() && os::MaterialIdMask(img, 0, 3, 5).empty() && os::MaterialIdMask(img, 4, -3, 5).empty() &&
          os::MaterialIdMask(img, 4, 3, 0xFFFFFFu).empty(),
      "a buffer smaller or larger than the stated size, a non-positive size or an id without a colour gives no mask");
}

namespace {

struct Bal { double R = 0, T = 0, A1 = 0, A2 = 0; };

// Reference: photon bookkeeping through the four interfaces of the unit. Surfaces 0..3 (air|pane1, pane1|air, air|pane2, pane2|air),
// segments 0..2 between them (body 1, air gap, body 2). Fresnel's sine and tangent laws give the reflectance of each polarisation;
// energy packets are traced bounce by bounce until the remaining energy is negligible. No closed form for the series is used.
Bal Bookkeeping(double n, double tau1, double tau2, double thetaI) {
  const double thetaT = std::asin(std::sin(thetaI) / n);
  double rho[2];
  if (thetaI < 1e-12) {
    rho[0] = rho[1] = ((n - 1.0) / (n + 1.0)) * ((n - 1.0) / (n + 1.0));
  } else {
    const double a = std::sin(thetaI - thetaT) / std::sin(thetaI + thetaT);
    const double b = std::tan(thetaI - thetaT) / std::tan(thetaI + thetaT);
    rho[0] = a * a;
    rho[1] = b * b;
  }
  const double slant = 1.0 / std::cos(thetaT);
  const double body[3] = {std::pow(tau1, slant), 1.0, std::pow(tau2, slant)};
  Bal total;
  for (int pol = 0; pol < 2; ++pol) {
    // energy heading for surface k (0..3) in direction right (index 0) or left (index 1), advanced one bounce generation at a time
    double cur[4][2] = {{1.0, 0.0}, {0.0, 0.0}, {0.0, 0.0}, {0.0, 0.0}};
    Bal b;
    auto traverse = [&](int segment, double e) {
      const double t = body[segment];
      const double lost = e * (1.0 - t);
      if (segment == 0) b.A1 += lost;
      if (segment == 2) b.A2 += lost;
      return e * t;
    };
    for (int generation = 0; generation < 100000; ++generation) {
      double next[4][2] = {{0, 0}, {0, 0}, {0, 0}, {0, 0}};
      double inFlight = 0.0;
      for (int k = 0; k < 4; ++k) {
        // heading right onto surface k: reflect goes back left through segment k-1 (out the front from surface 0), transmit goes right through segment k (out the back from surface 3)
        const double er = cur[k][0];
        if (er > 0.0) {
          const double refl = er * rho[pol], trans = er * (1.0 - rho[pol]);
          if (k == 0) b.R += refl; else next[k - 1][1] += traverse(k - 1, refl);
          if (k == 3) b.T += trans; else next[k + 1][0] += traverse(k, trans);
        }
        // heading left onto surface k from inside: reflect goes right through segment k, transmit goes left through segment k-1 (out the front from surface 0)
        const double el = cur[k][1];
        if (el > 0.0) {
          const double refl = el * rho[pol], trans = el * (1.0 - rho[pol]);
          next[k + 1][0] += traverse(k, refl);
          if (k == 0) b.R += trans; else next[k - 1][1] += traverse(k - 1, trans);
        }
      }
      for (int k = 0; k < 4; ++k) {
        cur[k][0] = next[k][0];
        cur[k][1] = next[k][1];
        inFlight += cur[k][0] + cur[k][1];
      }
      if (inFlight < 1e-17) break;
    }
    total.R += 0.5 * b.R;
    total.T += 0.5 * b.T;
    total.A1 += 0.5 * b.A1;
    total.A2 += 0.5 * b.A2;
  }
  return total;
}

}  // namespace

// Two-pane absorbing unit at oblique incidence. Clauses: Fresnel interfaces with the s and p polarisations carried separately and averaged;
// slant-path absorption tau^(1/cos theta_t); inter-reflection between all four interfaces; reflected + transmitted + absorbed (summed over
// every pass in each pane) = incident; clear panes at normal incidence give T = (1 - r) / (1 + 3 r) (four interfaces, r = 0.04); refusals.
D8_EXTRA_TEST(Sq9OutscapeAbsorbingTwoPaneUnitConservesEnergyAtOblique) {
  // Closed form for four lossless interfaces of reflectance r in series: T = (1 - r) / (1 + 3 r). At n = 1.5, r = ((n - 1) / (n + 1))^2 = 0.04:
  // T = 0.96 / 1.12 = 6/7 and R = 1/7.
  {
    const os::GlassUnitBalance u = os::GlassUnitAtIncidence(1.5, 1.0, 1.0, 1.0);
    Chk(Near(u.transmitted, 6.0 / 7.0, 1e-12) && Near(u.reflected, 1.0 / 7.0, 1e-12), "clear unit at normal incidence: T = 6/7, R = 1/7");
    Chk(u.absorbed1 == 0.0 && u.absorbed2 == 0.0, "clear panes absorb nothing");
  }
  struct Case { double n, tau1, tau2, thetaDeg; };
  const Case cases[] = {{1.5, 0.8, 0.8, 0.0},  {1.5, 0.9, 0.6, 30.0}, {1.5, 0.9, 0.6, 60.0}, {1.5, 0.5, 0.5, 75.0}, {1.5, 1.0, 0.5, 45.0},
                        {1.5, 0.5, 1.0, 45.0}, {1.52, 0.97, 0.97, 80.0}, {1.33, 0.7, 0.3, 50.0}, {2.0, 0.2, 0.9, 20.0}, {1.5, 0.9, 0.6, 85.0}};
  double worst = 0.0;
  for (const Case& k : cases) {
    const double th = k.thetaDeg * kPi / 180.0;
    const Bal want = Bookkeeping(k.n, k.tau1, k.tau2, th);
    const os::GlassUnitBalance got = os::GlassUnitAtIncidence(k.n, k.tau1, k.tau2, std::cos(th));
    const double e = std::max({std::fabs(got.reflected - want.R), std::fabs(got.transmitted - want.T), std::fabs(got.absorbed1 - want.A1), std::fabs(got.absorbed2 - want.A2)});
    worst = std::max(worst, e);
    char buf[160];
    std::snprintf(buf, sizeof buf, "n=%.2f tau=(%.2f,%.2f) %.0f deg: R %.6f T %.6f A1 %.6f A2 %.6f agree with the bookkeeping (error %.2e)", k.n, k.tau1, k.tau2, k.thetaDeg, got.reflected, got.transmitted, got.absorbed1, got.absorbed2, e);
    Chk(e < 1e-9, buf);
    const double sum = got.reflected + got.transmitted + got.absorbed1 + got.absorbed2;
    Chk(Near(sum, 1.0, 1e-12), "reflected + transmitted + absorbed = 1 at " + std::to_string(k.thetaDeg) + " degrees");
    Chk(Near(want.R + want.T + want.A1 + want.A2, 1.0, 1e-9), "the reference bookkeeping also conserves energy");
  }
  // A hand value to anchor the reference itself: normal incidence, tau = 0.8 each, r = 0.04. Body factor 0.8. One pane: Tp = (0.96^2 * 0.8) / (1 - 0.0016 * 0.64)
  // = 0.73728 / 0.998976 = 0.738036, Rp = 0.04 + 0.04 * 0.9216 * 0.64 / 0.998976 = 0.04 + 0.023617 = 0.063617, Ap = 0.96 * 0.2 / (1 - 0.032) = 0.198347.
  {
    const double r = 0.04, t = 0.8;
    const double den = 1.0 - r * r * t * t;
    const double Tp = (1 - r) * (1 - r) * t / den, Rp = r + r * (1 - r) * (1 - r) * t * t / den, Ap = (1 - r) * (1 - t) / (1 - r * t);
    Chk(Near(Tp + Rp + Ap, 1.0, 1e-12) && Near(Tp, 0.738036, 1e-5) && Near(Rp, 0.063617, 1e-5) && Near(Ap, 0.198347, 1e-5), "hand-worked single pane at normal incidence: T 0.738036, R 0.063617, A 0.198347");
    // Two such panes: x = Tp / (1 - Rp^2), R = Rp + Tp^2 Rp / (1 - Rp^2), T = Tp x, A = Ap (1 + Rp x) + Ap x.
    const double x = Tp / (1.0 - Rp * Rp);
    const os::GlassUnitBalance u = os::GlassUnitAtIncidence(1.5, 0.8, 0.8, 1.0);
    Chk(Near(u.transmitted, Tp * x, 1e-12) && Near(u.reflected, Rp + Tp * Rp * x, 1e-12) && Near(u.absorbed1, Ap * (1.0 + Rp * x), 1e-12) && Near(u.absorbed2, Ap * x, 1e-12),
        "two identical absorbing panes at normal incidence follow the hand-worked series");
  }
  // Only the second pane absorbs: pane 1 absorbs nothing; only the first absorbs: pane 2 nothing.
  {
    const double th = 45.0 * kPi / 180.0;
    const os::GlassUnitBalance a = os::GlassUnitAtIncidence(1.5, 1.0, 0.5, std::cos(th));
    const os::GlassUnitBalance b = os::GlassUnitAtIncidence(1.5, 0.5, 1.0, std::cos(th));
    Chk(a.absorbed1 == 0.0 && a.absorbed2 > 0.1 && b.absorbed2 == 0.0 && b.absorbed1 > 0.1, "absorption is booked in the pane that has the tinted body");
    // Reflected light is the same whichever pane is tinted? No: the first reflection sees the front pane's interface only, so they differ slightly.
    Chk(Near(a.reflected + a.transmitted + a.absorbed2, 1.0, 1e-12), "energy conserved with one absorbing pane");
  }
  // A fully opaque body passes nothing; a full-absorbing pane 1 leaves pane 2 dark.
  {
    const os::GlassUnitBalance z = os::GlassUnitAtIncidence(1.5, 0.0, 1.0, 0.8);
    Chk(z.transmitted == 0.0 && z.absorbed2 == 0.0 && z.absorbed1 > 0.5, "a black first pane transmits nothing and leaves the second pane unlit");
  }
  // Grazing incidence reflects almost everything; normal incidence reflects least.
  {
    const os::GlassUnitBalance g = os::GlassUnitAtIncidence(1.5, 1.0, 1.0, std::cos(88.0 * kPi / 180.0));
    const os::GlassUnitBalance nrm = os::GlassUnitAtIncidence(1.5, 1.0, 1.0, 1.0);
    Chk(g.reflected > 0.7 && g.reflected > nrm.reflected, "88 degrees: the unit reflects more than 70 %");
  }
  // An index of exactly 1 is no glass at all: nothing reflects, the light only meets the two bodies along the incidence path (cos theta_t = cos theta_i = 0.6):
  // path factors 0.8^(1/0.6) and 0.5^(1/0.6) by Beer-Lambert.
  {
    const double t1 = std::pow(0.8, 1.0 / 0.6), t2 = std::pow(0.5, 1.0 / 0.6);
    const os::GlassUnitBalance v = os::GlassUnitAtIncidence(1.0, 0.8, 0.5, 0.6);
    Chk(Near(v.reflected, 0.0, 1e-15) && Near(v.transmitted, t1 * t2, 1e-12) && Near(v.absorbed1, 1.0 - t1, 1e-12) && Near(v.absorbed2, t1 * (1.0 - t2), 1e-12),
        "index 1: no reflection, transmitted 0.8^(1/0.6) 0.5^(1/0.6), the first body absorbs 1 - 0.8^(1/0.6) and the second absorbs the rest of what reaches it");
  }
  // Refusals.
  {
    const os::GlassUnitBalance bad[] = {os::GlassUnitAtIncidence(0.9, 1, 1, 0.5), os::GlassUnitAtIncidence(1.5, 1.1, 1, 0.5), os::GlassUnitAtIncidence(1.5, 1, -0.1, 0.5),
                                        os::GlassUnitAtIncidence(1.5, 1, 1, 0.0), os::GlassUnitAtIncidence(1.5, 1, 1, 1.5)};
    bool all = true;
    for (const auto& b : bad) all = all && b.reflected == -1.0 && b.transmitted == -1.0 && b.absorbed1 == -1.0 && b.absorbed2 == -1.0;
    Chk(all, "an index below 1, a body transmittance outside 0..1, or a cosine outside (0,1] is refused with -1 in every field");
  }
  Chk(worst < 1e-9, "worst disagreement with the bookkeeping over the cases is below 1e-9");
}
