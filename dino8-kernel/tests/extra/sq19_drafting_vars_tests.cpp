// SQ19 drafting: system variables TSTACKSIZE, POLARDIST, GRIPCOLOR, GRIPHOT and PEDITACCEPT with the behaviour they control (include/dino8/kernel/cad2d_sq19_vars.h,
// cad2d_sysvars.h). Every expected number is worked out on paper in the comment above its test; none is read back from the code under test.
#include <cmath>
#include <string>

#include "dino8/kernel/cad2d_sq19_vars.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace sv = dino8::kernel::cad2d::sv;
using c2::P2;
using namespace dino8::kernel::cad2d::sq19;

bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }

// D8-AUTOCAD-CENSUS-0581: "Dino 8 provides the TSTACKSIZE system variable, which holds or controls: percent of stacked text height."
// TSTACKSIZE is a whole number 25 to 125, 70 at the start in both unit systems; 24, 126 and 70.5 are refused with the value kept. The numerator and denominator of a stacked fraction have that percent of
// the height of the text. By hand, text height 2.5: 70 percent is 1.75; 100 is 2.5; 25 is 0.625; 125 is 3.125; text height 10 with 50 is 5; text height 0 gives 0. The value is not part of the drawing text.
D8_EXTRA_TEST(Sq19TstacksizeStackedTextPercent) {
  sv::Store s(false), m(true);
  d8test::Check(s.Num("TSTACKSIZE") == 70 && m.Num("TSTACKSIZE") == 70, "TSTACKSIZE is 70 at the start, imperial and metric");
  d8test::Check(Near(StackedFractionHeight(s, 2.5), 1.75), "70 percent of 2.5 is 1.75");
  struct Row { int v; double h; double want; };
  const Row rows[] = {{100, 2.5, 2.5}, {25, 2.5, 0.625}, {125, 2.5, 3.125}, {50, 10, 5}, {70, 0, 0}, {99, 4, 3.96}};
  for (const Row& r : rows) {
    d8test::Check(s.SetNumber("TSTACKSIZE", r.v) == sv::Res::Ok && s.Num("TSTACKSIZE") == r.v, (std::string("TSTACKSIZE ") + std::to_string(r.v) + " accepted").c_str());
    d8test::Check(Near(StackedFractionHeight(s, r.h), r.want), (std::string("TSTACKSIZE ") + std::to_string(r.v) + " on text of height " + std::to_string(r.h) + " gives " + std::to_string(r.want)).c_str());
  }
  d8test::Check(s.SetNumber("TSTACKSIZE", 24) == sv::Res::OutOfRange && s.SetNumber("TSTACKSIZE", 126) == sv::Res::OutOfRange && s.SetText("TSTACKSIZE", "70.5") == sv::Res::BadType && s.Num("TSTACKSIZE") == 99,
                "24, 126 and 70.5 are refused and the value stays");
  d8test::Check(s.SaveDrawing().find("TSTACKSIZE") == std::string::npos, "the value is not written into the drawing text");
}

// D8-AUTOCAD-CENSUS-0486: "Dino 8 provides the POLARDIST system variable, which holds or controls: polar snap distance."
// POLARDIST is a number of 0 or more, 0 at the start (no distance step), imperial and metric; -1 is refused. With the snap polar and POLARDIST above zero, a cursor within the tolerance of a polar direction
// is tracked at a distance from the base that is a whole multiple of POLARDIST, the nearest one (a half goes up). Base (0,0), POLARANG 90, tolerance 5 degrees, cursor (7.3,0) on the X axis: step 2 gives
// 3.65 steps, so 4 steps, (8,0); step 5 gives 1.46, 1 step, (5,0); step 10 gives 0.73, 1 step, (10,0); step 0 keeps (7.3,0); the snap not polar keeps (7.3,0) with step 2. A cursor (5,0) with step 2 is
// exactly 2.5 steps, 3 steps, (6,0). Cursor (0.4,0) with step 2 is 0.2 steps, 0, the base (0,0). Cursor (0.4,12.4) is 1.85 degrees from the Y axis, tracked to 90 degrees at distance hypot(0.4,12.4) =
// 12.4064: step 3 gives 4.135 steps, 4, (0,12). POLARANG 45 and the cursor (3,3.1), 45.9 degrees, distance 4.3139: step 1 gives 4 and the point 4 (cos 45, sin 45) = (2.8284,2.8284). A cursor (7.3,3), 22.3 degrees
// from the X axis, is outside the 5 degrees of play and is not tracked at all.
D8_EXTRA_TEST(Sq19PolardistPolarSnapDistance) {
  sv::Store s(false), m(true);
  d8test::Check(s.Num("POLARDIST") == 0 && m.Num("POLARDIST") == 0, "POLARDIST is 0 at the start, imperial and metric");
  P2 out;
  double ang = -1;
  d8test::Check(PolarSnapPoint(s, true, {0, 0}, {7.3, 0}, 5, out, ang) && Near(out.x, 7.3) && Near(out.y, 0) && Near(ang, 0), "step 0: the cursor distance 7.3 is kept");
  d8test::Check(s.SetNumber("POLARDIST", 2) == sv::Res::Ok && s.Num("POLARDIST") == 2, "2 accepted");
  d8test::Check(PolarSnapPoint(s, true, {0, 0}, {7.3, 0}, 5, out, ang) && Near(out.x, 8) && Near(out.y, 0), "step 2: 7.3 is 3.65 steps, 4 steps, (8,0)");
  d8test::Check(PolarSnapPoint(s, false, {0, 0}, {7.3, 0}, 5, out, ang) && Near(out.x, 7.3) && Near(out.y, 0), "the snap not polar: (7.3,0) kept");
  d8test::Check(PolarSnapPoint(s, true, {0, 0}, {5, 0}, 5, out, ang) && Near(out.x, 6) && Near(out.y, 0), "a half step goes up: 5 is 2.5 steps, (6,0)");
  d8test::Check(PolarSnapPoint(s, true, {0, 0}, {0.4, 0}, 5, out, ang) && Near(out.x, 0) && Near(out.y, 0), "0.4 is 0.2 steps: the base");
  d8test::Check(PolarSnapPoint(s, true, {0, 0}, {7.3, 0.2}, 5, out, ang) && Near(out.x, 8) && Near(out.y, 0) && Near(ang, 0), "a cursor 1.6 degrees off the axis is tracked onto it, 7.3 is still 4 steps");
  d8test::Check(s.SetNumber("POLARDIST", 5) == sv::Res::Ok && PolarSnapPoint(s, true, {0, 0}, {7.3, 0}, 5, out, ang) && Near(out.x, 5) && Near(out.y, 0), "step 5: 1.46 steps, (5,0)");
  d8test::Check(s.SetNumber("POLARDIST", 10) == sv::Res::Ok && PolarSnapPoint(s, true, {0, 0}, {7.3, 0}, 5, out, ang) && Near(out.x, 10) && Near(out.y, 0), "step 10: 0.73 steps, (10,0)");
  d8test::Check(s.SetNumber("POLARDIST", 3) == sv::Res::Ok && PolarSnapPoint(s, true, {0, 0}, {0.4, 12.4}, 5, out, ang) && Near(out.x, 0) && Near(out.y, 12) && Near(ang, 90),
                "step 3 on the Y axis: 12.4064 is 4.135 steps, (0,12)");
  d8test::Check(PolarSnapPoint(s, true, {10, 10}, {10.4, 22.4}, 5, out, ang) && Near(out.x, 10) && Near(out.y, 22), "the same from the base (10,10): (10,22)");
  s.SetNumber("POLARANG", 45);
  s.SetNumber("POLARDIST", 1);
  d8test::Check(PolarSnapPoint(s, true, {0, 0}, {3, 3.1}, 5, out, ang) && Near(out.x, 2.8284271247461903) && Near(out.y, 2.8284271247461903) && Near(ang, 45), "POLARANG 45, step 1: (2.8284,2.8284)");
  d8test::Check(!PolarSnapPoint(s, true, {0, 0}, {7.3, 3}, 5, out, ang), "outside the play of the polar direction: not tracked");
  d8test::Check(s.SetNumber("POLARDIST", -1) == sv::Res::OutOfRange && s.Num("POLARDIST") == 1, "-1 is refused and the value stays");
  d8test::Check(s.SetNumber("POLARDIST", 0.25) == sv::Res::Ok && s.SetText("POLARDIST", "abc") == sv::Res::BadType && s.Num("POLARDIST") == 0.25, "a fraction is accepted, text is not");
  d8test::Check(s.SetNumber("POLARDIST", 0) == sv::Res::Ok && s.Num("POLARDIST") == 0 && PolarSnapPoint(s, true, {0, 0}, {7.3, 0}, 5, out, ang) && Near(out.x, 7.3), "0 is accepted again and means no step");
}

// D8-AUTOCAD-CENSUS-0377: "Dino 8 provides the GRIPCOLOR system variable, which holds or controls: colour of unselected grips."
// GRIPCOLOR is a colour index 1 to 255, 150 at the start in both unit systems; 0, 256 and 7.5 are refused. A grip that is not selected is drawn in that colour whatever GRIPHOT says (GRIPHOT starts at 12);
// a selected grip is not drawn in it. Neither colour is part of the drawing text. By hand: at the start unselected 150 and selected 12; GRIPCOLOR 7 gives unselected 7 and selected still 12; 1 and 255 are the ends of the range.
D8_EXTRA_TEST(Sq19GripcolorUnselectedGripColour) {
  sv::Store s(false), m(true);
  d8test::Check(s.Num("GRIPCOLOR") == 150 && m.Num("GRIPCOLOR") == 150, "GRIPCOLOR is 150 at the start, imperial and metric");
  d8test::Check(GripColorIndex(s, false) == 150 && GripColorIndex(s, true) == 12, "unselected 150, selected 12 at the start");
  d8test::Check(s.SetNumber("GRIPCOLOR", 7) == sv::Res::Ok && GripColorIndex(s, false) == 7 && GripColorIndex(s, true) == 12, "GRIPCOLOR 7: unselected 7, selected still 12");
  d8test::Check(s.SetNumber("GRIPCOLOR", 1) == sv::Res::Ok && GripColorIndex(s, false) == 1 && s.SetNumber("GRIPCOLOR", 255) == sv::Res::Ok && GripColorIndex(s, false) == 255, "1 and 255 are the ends of the range");
  d8test::Check(s.SetNumber("GRIPCOLOR", 0) == sv::Res::OutOfRange && s.SetNumber("GRIPCOLOR", 256) == sv::Res::OutOfRange && s.SetText("GRIPCOLOR", "7.5") == sv::Res::BadType && s.Num("GRIPCOLOR") == 255,
                "0, 256 and 7.5 are refused and the value stays");
  d8test::Check(s.SetNumber("GRIPHOT", 40) == sv::Res::Ok && GripColorIndex(s, false) == 255, "GRIPHOT does not change the unselected colour");
  d8test::Check(s.SaveDrawing().find("GRIPCOLOR") == std::string::npos, "the colour is not written into the drawing text");
}

// D8-AUTOCAD-CENSUS-0380: "Dino 8 provides the GRIPHOT system variable, which holds or controls: colour of selected grips."
// GRIPHOT is a colour index 1 to 255, 12 at the start in both unit systems; 0, 256 and 12.5 are refused. A selected grip is drawn in that colour whatever GRIPCOLOR says (GRIPCOLOR starts at 150). Neither colour is part of the drawing text. By hand: at
// the start selected 12, unselected 150; GRIPHOT 33 gives selected 33 and unselected still 150; 1 and 255 are the ends of the range; GRIPCOLOR 40 leaves the selected colour at 255 after GRIPHOT 255.
D8_EXTRA_TEST(Sq19GriphotSelectedGripColour) {
  sv::Store s(false), m(true);
  d8test::Check(s.Num("GRIPHOT") == 12 && m.Num("GRIPHOT") == 12, "GRIPHOT is 12 at the start, imperial and metric");
  d8test::Check(GripColorIndex(s, true) == 12 && GripColorIndex(s, false) == 150, "selected 12, unselected 150 at the start");
  d8test::Check(s.SetNumber("GRIPHOT", 33) == sv::Res::Ok && GripColorIndex(s, true) == 33 && GripColorIndex(s, false) == 150, "GRIPHOT 33: selected 33, unselected still 150");
  d8test::Check(s.SetNumber("GRIPHOT", 1) == sv::Res::Ok && GripColorIndex(s, true) == 1 && s.SetNumber("GRIPHOT", 255) == sv::Res::Ok && GripColorIndex(s, true) == 255, "1 and 255 are the ends of the range");
  d8test::Check(s.SetNumber("GRIPHOT", 0) == sv::Res::OutOfRange && s.SetNumber("GRIPHOT", 256) == sv::Res::OutOfRange && s.SetText("GRIPHOT", "12.5") == sv::Res::BadType && s.Num("GRIPHOT") == 255,
                "0, 256 and 12.5 are refused and the value stays");
  d8test::Check(s.SetNumber("GRIPCOLOR", 40) == sv::Res::Ok && GripColorIndex(s, true) == 255 && GripColorIndex(s, false) == 40, "GRIPCOLOR does not change the selected colour");
  d8test::Check(s.SaveDrawing().find("GRIPHOT") == std::string::npos, "the colour is not written into the drawing text");
}

// D8-AUTOCAD-CENSUS-0477: "Dino 8 provides the PEDITACCEPT system variable, which holds or controls: suppresses the prompt to convert objects into polylines."
// PEDITACCEPT is 0 or 1, 0 at the start; 2, -1 and 0.5 are refused. PEDIT on a line, arc or other object that is not a polyline asks whether to turn it into one while PEDITACCEPT is 0, and converts it at once
// without asking while it is 1. A polyline is edited as it is: no question and no conversion in either state. By hand: 0 and a line: ask, no silent conversion; 1 and a line: no question, converted; 0 or 1 and
// a polyline: neither.
D8_EXTRA_TEST(Sq19PeditacceptSuppressesTheConvertPrompt) {
  sv::Store s(false), m(true);
  d8test::Check(s.Num("PEDITACCEPT") == 0 && m.Num("PEDITACCEPT") == 0, "PEDITACCEPT is 0 at the start, imperial and metric");
  PeditStart r = PeditConvertPrompt(s, false);
  d8test::Check(r.ask && !r.converts_silently, "0 and a line: the question is asked, nothing is converted unasked");
  r = PeditConvertPrompt(s, true);
  d8test::Check(!r.ask && !r.converts_silently, "0 and a polyline: no question, no conversion");
  d8test::Check(s.SetNumber("PEDITACCEPT", 1) == sv::Res::Ok, "1 accepted");
  r = PeditConvertPrompt(s, false);
  d8test::Check(!r.ask && r.converts_silently, "1 and a line: no question, converted at once");
  r = PeditConvertPrompt(s, true);
  d8test::Check(!r.ask && !r.converts_silently, "1 and a polyline: no question, no conversion");
  d8test::Check(s.SetNumber("PEDITACCEPT", 2) == sv::Res::OutOfRange && s.SetNumber("PEDITACCEPT", -1) == sv::Res::OutOfRange && s.SetText("PEDITACCEPT", "0.5") == sv::Res::BadType && s.Num("PEDITACCEPT") == 1,
                "2, -1 and 0.5 are refused and the value stays");
  d8test::Check(s.SetNumber("PEDITACCEPT", 0) == sv::Res::Ok && PeditConvertPrompt(s, false).ask, "back to 0: the question again");
}

}  // namespace
