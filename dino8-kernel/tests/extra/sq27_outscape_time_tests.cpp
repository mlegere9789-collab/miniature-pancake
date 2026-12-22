// SQ27 outscape: shutter windows and motion blur, the motion blur switch, the scene angle unit and the frame stamp. Functions under test: dino8/kernel/outscape_sq27_time.h. Rows: D8-BLENDER-CENSUS-0721
// (Cycles motion blur shutter), D8-BLENDER-CENSUS-0790 (EEVEE motion blur shutter), D8-BLENDER-CENSUS-0933 (scene rotation unit), D8-BLENDER-CENSUS-0863 (metadata frame), D8-ENSCAPE-CAMERA-0012 (motion blur switch).
// Oracles: the definition of a shutter that is open for a fraction of a frame (window arithmetic worked by hand), exact box coverage of a moving 2 pixel wide bar worked by hand pixel by pixel, the pinhole
// camera relation x = f tan(angle) with f = (width / 2) / tan(fov / 2), the definition of the radian (180 degrees = pi), and printf-style zero padding.
#include <climits>
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq27_time.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
using os::ShutterPosition;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
bool LineIs(const std::vector<double>& got, const std::vector<double>& want, double tol = 1e-12) {
  if (got.size() != want.size()) return false;
  for (size_t i = 0; i < got.size(); ++i)
    if (!Near(got[i], want[i], tol)) return false;
  return true;
}
const double kPi = 3.14159265358979323846;

}  // namespace

// D8-BLENDER-CENSUS-0721 (shutter window of the path tracer). Clauses: for frame 10 and fraction 0.5 the window is [10, 10.5] at Start, [9.75, 10.25] at Center, [9.5, 10] at End; fraction 1 centred is [9.5, 10.5]; fraction 2
// centred [9, 11] (no upper limit); fraction 0, a negative or a not-a-number fraction gives the zero-length window [10, 10]; the n samples are the midpoints of n equal parts (n = 4 centred, 0.5: 9.8125 9.9375 10.0625 10.1875);
// one sample is the middle of the window (Start 1: 10.5, End 1: 9.5); n below 1 counts as 1; a fraction of 0 gives n times at the frame time; the mean of the samples is the window middle, they increase and stay inside; a fractional
// frame (2.5) shifts everything; Start and End differ (negative control).
D8_EXTRA_TEST(Sq27OutscapeCyclesShutterFractionSetsTheSampleWindow) {
  using P = ShutterPosition;
  const os::ShutterWindow s = os::ComputeShutterWindow(10, 0.5, P::Start), c = os::ComputeShutterWindow(10, 0.5, P::Center), e = os::ComputeShutterWindow(10, 0.5, P::End);
  Chk(Near(s.open, 10.0, 1e-12) && Near(s.close, 10.5, 1e-12), "Start window of fraction 0.5 at frame 10 is [10, 10.5]");
  Chk(Near(c.open, 9.75, 1e-12) && Near(c.close, 10.25, 1e-12), "Center window is [9.75, 10.25]");
  Chk(Near(e.open, 9.5, 1e-12) && Near(e.close, 10.0, 1e-12), "End window is [9.5, 10]");
  const os::ShutterWindow one = os::ComputeShutterWindow(10, 1.0, P::Center), two = os::ComputeShutterWindow(10, 2.0, P::Center), twoS = os::ComputeShutterWindow(10, 2.0, P::Start), twoE = os::ComputeShutterWindow(10, 2.0, P::End);
  Chk(Near(one.open, 9.5, 1e-12) && Near(one.close, 10.5, 1e-12) && Near(two.open, 9.0, 1e-12) && Near(two.close, 11.0, 1e-12) && Near(twoS.close, 12.0, 1e-12) && Near(twoE.open, 8.0, 1e-12), "fraction 1 centred is [9.5, 10.5], fraction 2 spans two frames (no upper limit)");
  bool zero = true;
  for (P p : {P::Start, P::Center, P::End})
    for (double f : {0.0, -1.0, -1e-9, std::nan("")}) {
      const os::ShutterWindow w = os::ComputeShutterWindow(10, f, p);
      zero = zero && w.open == 10.0 && w.close == 10.0;
    }
  Chk(zero, "fraction 0, a negative fraction and a fraction that is not a number give the window [10, 10] in every position");
  const std::vector<double> t = os::ShutterSampleTimes(10, 0.5, P::Center, 4);
  Chk(LineIs(t, {9.8125, 9.9375, 10.0625, 10.1875}), "4 samples of the centred window of fraction 0.5 are 9.8125 9.9375 10.0625 10.1875");
  Chk(LineIs(os::ShutterSampleTimes(10, 1.0, P::Start, 1), {10.5}) && LineIs(os::ShutterSampleTimes(10, 1.0, P::End, 1), {9.5}) && LineIs(os::ShutterSampleTimes(10, 1.0, P::Center, 1), {10.0}), "one sample is the middle of the window");
  Chk(os::ShutterSampleTimes(10, 0.5, P::Start, 0).size() == 1 && os::ShutterSampleTimes(10, 0.5, P::Start, -7).size() == 1 && LineIs(os::ShutterSampleTimes(10, 0.5, P::Start, 0), {10.25}), "a sample count below 1 counts as 1");
  Chk(LineIs(os::ShutterSampleTimes(10, 0.0, P::Center, 3), {10, 10, 10}) && LineIs(os::ShutterSampleTimes(10, -2.0, P::End, 2), {10, 10}), "fraction 0 gives every sample at the frame time");
  bool props = true;
  for (int n : {1, 2, 3, 5, 8, 17})
    for (P p : {P::Start, P::Center, P::End}) {
      const std::vector<double> ts = os::ShutterSampleTimes(2.5, 0.8, p, n);
      const os::ShutterWindow w = os::ComputeShutterWindow(2.5, 0.8, p);
      double sum = 0.0;
      bool inc = static_cast<int>(ts.size()) == n;
      for (size_t i = 0; i < ts.size(); ++i) {
        sum += ts[i];
        inc = inc && ts[i] > w.open && ts[i] < w.close && (i == 0 || ts[i] > ts[i - 1]);
      }
      props = props && inc && Near(sum / n, 0.5 * (w.open + w.close), 1e-12);
    }
  Chk(props, "n samples increase strictly inside the window and their mean is the middle of the window (fractional frame 2.5)");
  Chk(Near(os::ComputeShutterWindow(2.5, 0.4, P::Center).open, 2.3, 1e-12) && Near(os::ComputeShutterWindow(-3.0, 0.4, P::End).open, -3.4, 1e-12), "a fractional and a negative frame shift the window");
  Chk(!Near(s.open, e.open, 0.1) && !Near(s.close, e.close, 0.1), "negative control: Start and End windows differ");
}

// D8-BLENDER-CENSUS-0790 (streak of the real-time renderer). Clauses: the streak of an object moving v pixels per frame is |v| f pixels: 12 px per frame at 0.5 gives 6, minus 12 the same, fraction 0 gives 0, fraction 2 gives 24, a
// negative fraction 0; a bar 2 pixels wide with left edge 10 moving 8 pixels per frame, centred shutter 0.5, 4 samples (lefts 8.5, 9.5, 10.5, 11.5) averages to the profile .125 .375 .5 .5 .375 .125 on pixels 8 .. 13 (total
// coverage 2 = the bar width, kept); velocity -8 gives the same (symmetric) profile; fraction 0 gives the sharp bar (pixels 10 and 11 at 1) whatever the velocity; Start with fraction 0.5 and 2 samples (lefts 11 and 13) gives
// 0.5 on pixels 11 .. 14; End with 2 samples (lefts 7 and 9) gives 0.5 on pixels 7 .. 10; the smear spans (bar + streak) pixels (no pixel outside 8 .. 13 is touched); a bar that leaves the line loses its outside part (width 3, left -1,
// width 2: pixel 0 at 1); width 0 gives an empty line; a larger fraction smears wider (negative control).
D8_EXTRA_TEST(Sq27OutscapeEeveeShutterFractionSetsTheStreakLength) {
  using P = ShutterPosition;
  Chk(Near(os::ShutterStreakPixels(12, 0.5), 6.0, 1e-12) && Near(os::ShutterStreakPixels(-12, 0.5), 6.0, 1e-12) && Near(os::ShutterStreakPixels(12, 0.0), 0.0, 1e-12) && Near(os::ShutterStreakPixels(12, 2.0), 24.0, 1e-12) && Near(os::ShutterStreakPixels(12, -1.0), 0.0, 1e-12) && Near(os::ShutterStreakPixels(12, std::nan("")), 0.0, 1e-12), "streak length is |v| f");
  const std::vector<double> want = {0, 0, 0, 0, 0, 0, 0, 0, 0.125, 0.375, 0.5, 0.5, 0.375, 0.125, 0, 0, 0, 0, 0, 0};
  const std::vector<double> got = os::ShutterBlurLine(20, 10, 2, 8, 0.5, P::Center, 4);
  Chk(LineIs(got, want), "the centred shutter of 0.5 with 4 samples spreads a 2 pixel bar moving 8 px per frame into .125 .375 .5 .5 .375 .125 on pixels 8 .. 13");
  double total = 0.0;
  for (double v : got) total += v;
  Chk(Near(total, 2.0, 1e-12), "the total coverage stays the bar width");
  Chk(LineIs(os::ShutterBlurLine(20, 10, 2, -8, 0.5, P::Center, 4), want), "the opposite velocity gives the same symmetric profile");
  std::vector<double> sharp(20, 0.0);
  sharp[10] = 1.0; sharp[11] = 1.0;
  Chk(LineIs(os::ShutterBlurLine(20, 10, 2, 8, 0.0, P::Center, 4), sharp) && LineIs(os::ShutterBlurLine(20, 10, 2, -30, -1.0, P::End, 3), sharp), "fraction 0 (or below) gives the sharp bar whatever the velocity");
  std::vector<double> st(20, 0.0), en(20, 0.0);
  for (int i = 11; i <= 14; ++i) st[i] = 0.5;
  for (int i = 7; i <= 10; ++i) en[i] = 0.5;
  Chk(LineIs(os::ShutterBlurLine(20, 10, 2, 8, 0.5, P::Start, 2), st), "Start with 2 samples: lefts 11 and 13 give 0.5 on pixels 11 .. 14");
  Chk(LineIs(os::ShutterBlurLine(20, 10, 2, 8, 0.5, P::End, 2), en), "End with 2 samples: lefts 7 and 9 give 0.5 on pixels 7 .. 10");
  bool outside = true;
  for (int i = 0; i < 20; ++i)
    if ((i < 8 || i > 13) && got[static_cast<size_t>(i)] != 0.0) outside = false;
  Chk(outside, "the smear touches only the pixels from the first left edge to the last right edge");
  Chk(LineIs(os::ShutterBlurLine(3, 2, 3, 0, 0.5, P::Center, 2), {0, 0, 1}) && LineIs(os::ShutterBlurLine(4, 1.5, 1, 0, 0.0, P::Center, 3), {0, 0.5, 0.5, 0}), "a bar reaching the end of the line, and one covering two pixels by halves, are drawn without leaving the line");
  Chk(LineIs(os::ShutterBlurLine(3, -1, 2, 0, 0.5, P::Center, 2), {1, 0, 0}) && os::ShutterBlurLine(0, 10, 2, 8, 0.5, P::Center, 4).empty() && os::ShutterBlurLine(-4, 10, 2, 8, 0.5, P::Center, 4).empty(), "a bar leaving the line loses its outside part; a width of 0 or below gives an empty line");
  const std::vector<double> wide = os::ShutterBlurLine(20, 10, 2, 8, 1.0, P::Center, 4);
  int nz = 0, nzNarrow = 0;
  for (double v : wide) if (v > 0.0) ++nz;
  for (double v : got) if (v > 0.0) ++nzNarrow;
  Chk(nz > nzNarrow && nzNarrow == 6, "negative control: a longer shutter touches more pixels (6 pixels at 0.5)");
  Chk(LineIs(os::ShutterBlurLine(20, 10, 2, 8, 0.5, P::Center, 0), os::ShutterBlurLine(20, 10, 2, 8, 0.5, P::Center, 1)), "a sample count below 1 counts as 1");
}

// D8-BLENDER-CENSUS-0933 (scene rotation unit). Clauses: pi/2 reads '90.0 deg' (1 decimal) in degrees and '1.57 rad' (2 decimals) in radians; 1 rad reads '57.2958 deg' (4 decimals); pi reads '180.00 deg'; 0.5 rad reads
// '0.500 rad'; decimals below 0 count as 0 ('90 deg') and above 9 as 9; -pi/4 reads '-45 deg'; a value that rounds to a negative zero reads '0.0 deg' without the sign; parsing: '90' in a degree scene is pi/2, in a radian scene
// 90 rad; a suffix overrides the scene unit: '90 deg', '45DEG', ' 45 Degrees ', '45' + degree sign (UTF-8) in a radian scene, '1.5707963267948966 rad' and '1.5707963267948966rad' and '2 Radians' in a degree scene; signs: '-30 degrees'
// is -pi/6, '+2.5 Radians' is 2.5; '.5' is 0.5 and '5.' is 5 in a radian scene; refused with the output untouched: '', blanks, 'abc', '1e3', '1.2.3', '90 degs', '--5', '-', '.', '90 deg x', 'nan', 'inf', a number of 400 digits;
// the text of 0.7 rad with 9 decimals in degrees parses back to 0.7 within 1e-9.
D8_EXTRA_TEST(Sq27OutscapeSceneRotationUnitShowsAndReadsAngles) {
  using os::AngleUnit;
  Chk(os::AngleText(kPi / 2, AngleUnit::Degrees, 1) == "90.0 deg" && os::AngleText(kPi / 2, AngleUnit::Radians, 2) == "1.57 rad" && os::AngleText(1.0, AngleUnit::Degrees, 4) == "57.2958 deg" && os::AngleText(kPi, AngleUnit::Degrees, 2) == "180.00 deg" && os::AngleText(0.5, AngleUnit::Radians, 3) == "0.500 rad", "angle texts: 90.0 deg, 1.57 rad, 57.2958 deg, 180.00 deg, 0.500 rad");
  Chk(os::AngleText(kPi / 2, AngleUnit::Degrees, -3) == "90 deg" && os::AngleText(kPi / 2, AngleUnit::Degrees, 0) == "90 deg" && os::AngleText(1.0, AngleUnit::Radians, 20) == "1.000000000 rad" && os::AngleText(-kPi / 4, AngleUnit::Degrees, 0) == "-45 deg", "decimals limited to 0 .. 9; negative angle keeps its sign");
  Chk(os::AngleText(-1e-12, AngleUnit::Degrees, 1) == "0.0 deg" && os::AngleText(-1e-12, AngleUnit::Radians, 2) == "0.00 rad" && os::AngleText(-0.4, AngleUnit::Degrees, 0) == "-23 deg", "a value that rounds to a negative zero reads without the sign, a real negative value keeps it");
  double r = 123.0;
  Chk(os::ParseAngle("90", AngleUnit::Degrees, &r) && Near(r, kPi / 2, 1e-12) && os::ParseAngle("90", AngleUnit::Radians, &r) && Near(r, 90.0, 1e-12), "a number without a suffix is in the scene unit (90 degrees or 90 radians)");
  Chk(os::ParseAngle("90 deg", AngleUnit::Radians, &r) && Near(r, kPi / 2, 1e-12) && os::ParseAngle("45DEG", AngleUnit::Radians, &r) && Near(r, kPi / 4, 1e-12) && os::ParseAngle("  45 Degrees ", AngleUnit::Radians, &r) && Near(r, kPi / 4, 1e-12) && os::ParseAngle("45\xC2\xB0", AngleUnit::Radians, &r) && Near(r, kPi / 4, 1e-12) && os::ParseAngle("180 \xC2\xB0", AngleUnit::Radians, &r) && Near(r, kPi, 1e-12), "degree suffixes win over a radian scene (deg, DEG, Degrees, degree sign)");
  Chk(os::ParseAngle("1.5707963267948966 rad", AngleUnit::Degrees, &r) && Near(r, kPi / 2, 1e-15) && os::ParseAngle("1.5707963267948966rad", AngleUnit::Degrees, &r) && Near(r, kPi / 2, 1e-15) && os::ParseAngle("2 Radians", AngleUnit::Degrees, &r) && Near(r, 2.0, 1e-15) && os::ParseAngle("2 RAD", AngleUnit::Degrees, &r) && Near(r, 2.0, 1e-15), "radian suffixes win over a degree scene");
  Chk(os::ParseAngle("-30 degrees", AngleUnit::Radians, &r) && Near(r, -kPi / 6, 1e-12) && os::ParseAngle("+2.5 Radians", AngleUnit::Degrees, &r) && Near(r, 2.5, 1e-12) && os::ParseAngle(".5", AngleUnit::Radians, &r) && Near(r, 0.5, 1e-15) && os::ParseAngle("5.", AngleUnit::Radians, &r) && Near(r, 5.0, 1e-15) && os::ParseAngle("0", AngleUnit::Degrees, &r) && r == 0.0, "signs and a leading or trailing point are accepted");
  Chk(os::ParseAngle("\t 45 \t deg \t", AngleUnit::Radians, &r) && Near(r, kPi / 4, 1e-12) && os::ParseAngle("90\t", AngleUnit::Degrees, &r) && Near(r, kPi / 2, 1e-12) && os::ParseAngle("\t90", AngleUnit::Degrees, &r) && Near(r, kPi / 2, 1e-12) && os::ParseAngle("1\trad", AngleUnit::Degrees, &r) && Near(r, 1.0, 1e-15) && os::ParseAngle("  1   rad  ", AngleUnit::Degrees, &r) && Near(r, 1.0, 1e-15), "tabs and blanks are skipped around the text, between the number and the suffix");
  Chk(!os::ParseAngle("\t", AngleUnit::Degrees, &r) && !os::ParseAngle("45 \t x", AngleUnit::Degrees, &r) && !os::ParseAngle("4 5", AngleUnit::Degrees, &r), "a text of tabs only, and a number split by a blank, are refused");
  const char* bad[] = {"", "   ", "abc", "1e3", "1.2.3", "90 degs", "--5", "-", ".", "90 deg x", "nan", "inf", "-inf", "90 d", "deg", "9 0", "90 rad deg"};
  bool refused = true;
  std::string first;
  for (const char* b : bad) {
    r = 123.0;
    if (os::ParseAngle(b, AngleUnit::Degrees, &r) || r != 123.0) { refused = false; if (first.empty()) first = b; }
  }
  Chk(refused, "empty, blank, malformed, exponent, nan and inf texts are refused with the output untouched" + (first.empty() ? std::string() : " [" + first + "]"));
  r = 123.0;
  Chk(!os::ParseAngle(std::string(400, '9'), AngleUnit::Radians, &r) && r == 123.0 && !os::ParseAngle(std::string(400, '9') + " deg", AngleUnit::Degrees, &r), "a number too large for a double is refused");
  Chk(os::ParseAngle(os::AngleText(0.7, AngleUnit::Degrees, 9), AngleUnit::Radians, &r) && Near(r, 0.7, 1e-9) && os::ParseAngle(os::AngleText(-2.3, AngleUnit::Radians, 9), AngleUnit::Degrees, &r) && Near(r, -2.3, 1e-9), "the text of an angle parses back to it (either unit, either scene)");
  Chk(os::AngleText(kPi / 2, AngleUnit::Degrees, 2) != os::AngleText(kPi / 2, AngleUnit::Radians, 2) && os::AngleText(kPi / 2, AngleUnit::Degrees, 2) == "90.00 deg", "negative control: the same angle has different texts in the two units");
}

// D8-BLENDER-CENSUS-0863 (frame stamp). Clauses: 'Frame ' followed by the number with at least `padding` digits: (7, 4) -> 'Frame 0007', (12345, 4) -> 'Frame 12345', (0, 4) -> 'Frame 0000', (7, 1) -> 'Frame 7', padding 0 or below
// counts as 1, above 9 as 9 ((7, 20) -> 'Frame 000000007'), (123456789, 9) -> 'Frame 123456789', (1234567890, 9) -> 'Frame 1234567890'; a negative frame has its sign in front of the padded digits ((-7, 4) -> 'Frame -0007', (-12345, 2) ->
// 'Frame -12345', (-1, 1) -> 'Frame -1'); the smallest 64-bit frame reads in full ('Frame -9223372036854775808'), the largest too; two frames never give the same text.
D8_EXTRA_TEST(Sq27OutscapeFrameStampWritesThePaddedFrameNumber) {
  Chk(os::FrameStampText(7, 4) == "Frame 0007" && os::FrameStampText(12345, 4) == "Frame 12345" && os::FrameStampText(0, 4) == "Frame 0000" && os::FrameStampText(7, 1) == "Frame 7" && os::FrameStampText(1000, 4) == "Frame 1000" && os::FrameStampText(999, 4) == "Frame 0999", "frames are padded to the given digits and never cut: 0007, 12345, 0000, 7, 1000, 0999");
  Chk(os::FrameStampText(7, 0) == "Frame 7" && os::FrameStampText(7, -5) == "Frame 7" && os::FrameStampText(7, 20) == "Frame 000000007" && os::FrameStampText(123456789, 9) == "Frame 123456789" && os::FrameStampText(1234567890, 9) == "Frame 1234567890" && os::FrameStampText(7, 9) == "Frame 000000007" && os::FrameStampText(7, 10) == "Frame 000000007", "padding limited to 1 .. 9");
  Chk(os::FrameStampText(-7, 4) == "Frame -0007" && os::FrameStampText(-12345, 2) == "Frame -12345" && os::FrameStampText(-1, 1) == "Frame -1" && os::FrameStampText(-10, 3) == "Frame -010", "a negative frame has its sign in front of the padded digits");
  Chk(os::FrameStampText(LLONG_MIN, 4) == "Frame -9223372036854775808" && os::FrameStampText(LLONG_MAX, 4) == "Frame 9223372036854775807", "the 64-bit extremes read in full");
  Chk(os::FrameStampText(7, 4) != os::FrameStampText(8, 4) && os::FrameStampText(7, 4) != os::FrameStampText(-7, 4) && os::FrameStampText(7, 4) != os::FrameStampText(7, 5), "negative control: other frames, signs and paddings give other texts");
}

// D8-ENSCAPE-CAMERA-0012 (motion blur switch). Clauses: with the switch on and a clip, the camera is blurred when it moves and the assets when one moves (all four combinations of moving camera and moving asset); with the switch off
// nothing is blurred in any case; a still is never blurred, whatever moves and whatever the switch says (a still of a static camera is not blurred); sixteen switch / clip / camera / asset combinations match the truth table; the smear of a
// camera turning 30 degrees per second for 1/30 s at 90 degrees of field of view over 1000 pixels is 2 x 500 tan(0.5 degree) = 8.72686779 pixels (the sign of the rate does not matter), 90 degrees per second for 0.5 s at 60 degrees over
// 1000 pixels is 717.43894; a rate of 0 gives 0; the smear is about f times the angle in radians for small angles; a shutter, width or field of view that is not positive, a field of view of 180 or more and a sweep of 180 degrees or more give 0.
D8_EXTRA_TEST(Sq27OutscapeMotionBlurSwitchAppliesToClipsOnly) {
  bool table = true;
  for (int bits = 0; bits < 16; ++bits) {
    os::MotionBlurRequest q;
    q.switchedOn = (bits & 1) != 0; q.isClip = (bits & 2) != 0; q.cameraMoves = (bits & 4) != 0; q.assetMoves = (bits & 8) != 0;
    const os::MotionBlurPlan p = os::PlanMotionBlur(q);
    table = table && p.blurCamera == (q.switchedOn && q.isClip && q.cameraMoves) && p.blurAssets == (q.switchedOn && q.isClip && q.assetMoves);
  }
  Chk(table, "all sixteen combinations of switch, clip, moving camera and moving asset follow the truth table");
  os::MotionBlurRequest q;
  q.switchedOn = true; q.isClip = true; q.cameraMoves = true; q.assetMoves = false;
  Chk(os::PlanMotionBlur(q).blurCamera && !os::PlanMotionBlur(q).blurAssets, "a clip with a moving camera and static assets blurs the camera only");
  q.cameraMoves = false; q.assetMoves = true;
  Chk(!os::PlanMotionBlur(q).blurCamera && os::PlanMotionBlur(q).blurAssets, "a clip with a static camera and a moving asset blurs the assets only");
  q.isClip = false; q.cameraMoves = true;
  Chk(!os::PlanMotionBlur(q).blurCamera && !os::PlanMotionBlur(q).blurAssets, "a still is not blurred even with the switch on and everything moving");
  q.switchedOn = false; q.isClip = true;
  Chk(!os::PlanMotionBlur(q).blurCamera && !os::PlanMotionBlur(q).blurAssets, "with the switch off nothing is blurred");
  const os::MotionBlurPlan none = os::PlanMotionBlur(os::MotionBlurRequest{});
  Chk(!none.blurCamera && !none.blurAssets, "the default request blurs nothing");
  Chk(Near(os::CameraPanSmearPixels(30, 1.0 / 30.0, 90, 1000), 8.72686779075879, 1e-9) && Near(os::CameraPanSmearPixels(-30, 1.0 / 30.0, 90, 1000), 8.72686779075879, 1e-9) && Near(os::CameraPanSmearPixels(90, 0.5, 60, 1000), 717.4389352143008, 1e-9), "the smear of a pan follows 2 f tan(angle / 2): 8.72687 px and 717.439 px");
  Chk(os::CameraPanSmearPixels(0, 0.5, 90, 1000) == 0.0 && Near(os::CameraPanSmearPixels(179, 1, 90, 1000), 114588.65012931012, 1e-4), "a rate of 0 gives 0 and a sweep of 179 degrees is allowed");
  const double tiny = os::CameraPanSmearPixels(1, 0.01, 90, 1000);
  Chk(Near(tiny, 500.0 * 0.01 * kPi / 180.0, 1e-6) && Near(os::CameraPanSmearPixels(2, 0.01, 90, 1000), 2.0 * tiny, 1e-6), "for small angles the smear is f times the angle in radians and doubles with the rate");
  Chk(os::CameraPanSmearPixels(180, 1, 90, 1000) == 0.0 && os::CameraPanSmearPixels(200, 1, 90, 1000) == 0.0 && os::CameraPanSmearPixels(30, 0, 90, 1000) == 0.0 && os::CameraPanSmearPixels(30, -1, 90, 1000) == 0.0 && os::CameraPanSmearPixels(30, 1.0 / 30, 90, 0) == 0.0 && os::CameraPanSmearPixels(30, 1.0 / 30, 0, 1000) == 0.0 && os::CameraPanSmearPixels(30, 1.0 / 30, 180, 1000) == 0.0 && os::CameraPanSmearPixels(30, 1.0 / 30, std::nan(""), 1000) == 0.0 && os::CameraPanSmearPixels(30, 1.0 / 30, 90, -5) == 0.0, "a sweep of 180 degrees or more, a shutter, width or field of view that is not positive, a field of view of 180 degrees give 0");
  Chk(Near(os::CameraPanSmearPixels(30, 1.0 / 30, 0.5, 1000), 2.0 * 500.0 / std::tan(0.25 * kPi / 180.0) * std::tan(0.5 * kPi / 180.0), 1e-3) && Near(os::CameraPanSmearPixels(30, 1.0 / 30, 90, 1), 2.0 * 0.5 * std::tan(0.5 * kPi / 180.0), 1e-12) && Near(os::CameraPanSmearPixels(30, 1.0 / 30, 90, 0.25), 2.0 * 0.125 * std::tan(0.5 * kPi / 180.0), 1e-12) && Near(os::CameraPanSmearPixels(30, 1e-6, 90, 1000), 2.0 * 500.0 * std::tan(0.5 * 30e-6 * kPi / 180.0), 1e-9), "a field of view of 0.5 degrees, a width of 1 pixel and a shutter of a microsecond are valid");
  Chk(os::CameraPanSmearPixels(30, 1.0 / 30, 60, 1000) > os::CameraPanSmearPixels(30, 1.0 / 30, 90, 1000), "negative control: a narrower field of view smears more pixels for the same turn");
}
