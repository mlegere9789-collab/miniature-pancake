// SQ19 ux squad: slider digits, length precision, typed polar offsets from the last point, restoring a state of the history list (ux_settings.h, ux_text.h,
// ux_sq16.h, ux_history.h).
//
// Oracles, none taken from the code under test: texts are written out by hand from the decimal value of each whole number of units, lengths come from the
// definitions (1 ft = 0.3048 m, 1 in = 25.4 mm), the polar offsets from the 3-4-5 triangle and quarter turns, and the history states from a plain copy of the
// document kept by the test after every edit.
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "opennurbs.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/units.h"
#include "dino8/kernel/ux_history.h"
#include "dino8/kernel/ux_settings.h"
#include "dino8/kernel/ux_sq16.h"
#include "dino8/kernel/ux_text.h"
#include "test_registry.h"

namespace {

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }

using dino8::kernel::NurbsCurve;
using dino8::kernel::Point3d;
using dino8::kernel::UnitSystem;
using dino8::kernel::Vector3d;
using namespace dino8::kernel::ux;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool NearP(const std::optional<Point3d>& p, double x, double y, double z, double tol = 1e-9) { return p && Near(p->x, x, tol) && Near(p->y, y, tol) && Near(p->z, z, tol); }

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-GH-CENSUS-0100: the digits a number slider shows.
D8_EXTRA_TEST(Sq19UxSliderDigitsFixTheDisplayedPrecision) {
  struct Case { int digits; long long units; const char* text; };
  const Case shown[] = {
      {0, 7, "7"}, {0, 0, "0"}, {0, -12, "-12"}, {1, 15, "1.5"}, {1, 0, "0.0"}, {1, -5, "-0.5"}, {1, -50, "-5.0"}, {2, 5, "0.05"}, {2, 0, "0.00"}, {2, 150, "1.50"},
      {3, 1234, "1.234"}, {3, 5, "0.005"}, {4, -12, "-0.0012"}, {4, 100000, "10.0000"}, {5, 1, "0.00001"}, {6, 123456789, "123.456789"}, {6, 1, "0.000001"},
  };
  for (const Case& c : shown) {
    const NumberSlider s(-1000000000LL, 1000000000LL, 1, c.digits, c.units);
    Chk(s.Text() == c.text, std::string("a slider with ") + std::to_string(c.digits) + " digits holding " + std::to_string(c.units) + " units shows " + c.text);
  }
  // The value is the exact decimal: 1234 units of 10^-3 is 1.234, and 0.1 stepped ten times is exactly 1.
  const NumberSlider s3(-5000, 5000, 1, 3, 1234);
  Chk(s3.Value() == 1.234, "3 digits, 1234 units: the value is 1.234 exactly");
  NumberSlider ten(0, 100, 1, 1, 0);
  for (int i = 0; i < 10; ++i) ten.Step(1);
  Chk(ten.ValueUnits() == 10 && ten.Value() == 1.0 && ten.Text() == "1.0", "ten steps of 0.1 reach exactly 1.0");

  // Typed text: at most the digits of the slider (zeros beyond them are no extra precision), inside the range.
  NumberSlider s(0, 1000, 25, 2, 150);   // 0.00 to 10.00, step 0.25, at 1.50
  Chk(s.Text() == "1.50" && s.Value() == 1.5 && s.MinUnits() == 0 && s.MaxUnits() == 1000, "the slider starts at 1.50 in 0.00 to 10.00");
  Chk(s.SetFromText("2.5") && s.ValueUnits() == 250 && s.Text() == "2.50", "typing 2.5 gives 2.50");
  Chk(s.SetFromText("3.75") && s.ValueUnits() == 375, "typing 3.75 gives 375 units");
  Chk(!s.SetFromText("2.505") && s.ValueUnits() == 375, "typing 2.505 needs a third digit: refused, the value stays");
  Chk(s.SetFromText("2.500") && s.ValueUnits() == 250, "typing 2.500 is accepted: the extra zero is no extra precision");
  Chk(s.SetFromText("10") && s.ValueUnits() == 1000 && s.Text() == "10.00", "typing 10 (the top of the range) gives 10.00");
  Chk(!s.SetFromText("10.01") && s.ValueUnits() == 1000, "10.01 is above the range: refused");
  Chk(s.SetFromText("0") && s.ValueUnits() == 0, "0 (the bottom) is accepted");
  Chk(!s.SetFromText("-0.01") && s.ValueUnits() == 0, "-0.01 is below the range: refused");
  Chk(s.SetFromText(" .5 ") && s.ValueUnits() == 50, "blanks are ignored and .5 is 0.50");
  Chk(s.SetFromText("+7.25") && s.ValueUnits() == 725, "a plus sign is read");
  for (const char* bad : {"", "abc", "1.2.3", "1e2", "--1", "1,5", "5 5"}) {
    Chk(!s.SetFromText(bad) && s.ValueUnits() == 725, std::string("refused, value stays: '") + bad + "'");
  }
  // Steps in whole units and clamping at the ends.
  s.SetFromText("2.5");
  Chk(s.Step(3) == 325 && s.Text() == "3.25", "3 steps of 0.25 from 2.50 reach 3.25");
  Chk(s.Step(-100) == 0 && s.Text() == "0.00", "stepping far down stops at the bottom, 0.00");
  Chk(s.Step(1000) == 1000 && s.Text() == "10.00", "stepping far up stops at the top, 10.00");
  // A whole part of more than 15 digits is refused even when the range is wide enough for it.
  NumberSlider wide(-9000000000000000000LL, 9000000000000000000LL, 1, 0, 0);
  Chk(wide.SetFromText("999999999999999") && wide.ValueUnits() == 999999999999999LL, "15 whole digits are read");
  Chk(!wide.SetFromText("1234567890123456") && wide.ValueUnits() == 999999999999999LL, "16 whole digits are refused, the value stays");
  // A start value outside the range is held to it.
  const NumberSlider hi(0, 100, 1, 1, 500);
  const NumberSlider lo(-100, 100, 1, 1, -500);
  Chk(hi.ValueUnits() == 100 && lo.ValueUnits() == -100, "a start value outside the range is held to the nearest end");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-SKETCHUP-CENSUS-0231: the precision lengths are shown with.
D8_EXTRA_TEST(Sq19UxLengthPrecisionSetsTheDigitsOfEveryLength) {
  // Digits after the point for 1234.5678 metres: rounded to the nearest digit (no value here is a tie).
  const double v = 1234.5678;
  Chk(FormatLength(v, UnitSystem::Meters, 0) == "1235 m", "0 digits: 1235 m");
  Chk(FormatLength(v, UnitSystem::Meters, 1) == "1234.6 m", "1 digit: 1234.6 m");
  Chk(FormatLength(v, UnitSystem::Meters, 2) == "1234.57 m", "2 digits: 1234.57 m");
  Chk(FormatLength(v, UnitSystem::Meters, 3) == "1234.568 m", "3 digits: 1234.568 m");
  Chk(FormatLength(v, UnitSystem::Meters, 4) == "1234.5678 m", "4 digits: 1234.5678 m");
  Chk(FormatLength(v, UnitSystem::Meters, 6) == "1234.567800 m", "6 digits pad with zeros: 1234.567800 m");
  Chk(FormatLength(1.5, UnitSystem::Feet, 2) == "1.50 ft", "1.5 feet with 2 digits: 1.50 ft");
  Chk(FormatLength(-2.345, UnitSystem::Meters, 1) == "-2.3 m", "a negative length keeps its sign: -2.3 m");
  Chk(FormatLength(0.4, UnitSystem::Meters, 0) == "0 m" && FormatLength(0.6, UnitSystem::Meters, 0) == "1 m", "rounding to the nearest: 0.4 gives 0 m and 0.6 gives 1 m");
  Chk(FormatLength(12.0, UnitSystem::Meters, 2) == "12.00 m", "a whole length still shows the digits: 12.00 m");
  // The digits are limited to 0 to 12: a smaller count is read as 0, a larger as 12.
  Chk(FormatLength(0.5, UnitSystem::Meters, 12) == "0.500000000000 m", "12 digits: the longest allowed");
  Chk(FormatLength(0.5, UnitSystem::Meters, 13) == "0.500000000000 m" && FormatLength(0.5, UnitSystem::Meters, 100) == "0.500000000000 m", "13 or 100 digits are taken as 12");
  Chk(FormatLength(7.9, UnitSystem::Meters, -1) == "8 m" && FormatLength(7.9, UnitSystem::Meters, -50) == "8 m", "a negative digit count is taken as 0");
  // The unit abbreviation follows the number; without a unit only the number is written.
  Chk(FormatLength(5.0, UnitSystem::Millimeters, 1) == "5.0 mm" && FormatLength(5.0, UnitSystem::Centimeters, 1) == "5.0 cm" && FormatLength(5.0, UnitSystem::Kilometers, 1) == "5.0 km",
                "metric abbreviations mm, cm, km");
  Chk(FormatLength(5.0, UnitSystem::Inches, 1) == "5.0 in" && FormatLength(5.0, UnitSystem::Yards, 1) == "5.0 yd" && FormatLength(5.0, UnitSystem::Miles, 1) == "5.0 mi",
                "inch, yard and mile abbreviations in, yd, mi");
  Chk(FormatLength(12.5, UnitSystem::None, 2) == "12.50" && FormatLength(12.4, UnitSystem::None, 0) == "12", "without a unit only the number is written");
  Chk(FormatLength(12.25, UnitSystem::None, 3) == "12.250", "without a unit: 12.250 for 3 digits");

  // The readout of a length measured on a curve, converted to the display unit and shown with the precision.
  const NurbsCurve three_m = NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(3, 0, 0)}, 1);
  // 3 m in feet: 3 / 0.3048 = 9.84251968...
  Chk(CurveLengthReadout(three_m, UnitSystem::Meters, UnitSystem::Feet, 2) == "9.84 ft", "3 m shown in feet with 2 digits: 9.84 ft");
  Chk(CurveLengthReadout(three_m, UnitSystem::Meters, UnitSystem::Feet, 4) == "9.8425 ft", "with 4 digits: 9.8425 ft");
  Chk(CurveLengthReadout(three_m, UnitSystem::Meters, UnitSystem::Feet, 0) == "10 ft", "with 0 digits: 10 ft");
  // A curved edge: a circle of radius 1 m (an exact rational NURBS) is 2 pi m = 2 pi / 0.3048 ft = 20.614125023555 ft long.
  NurbsCurve circle;
  ON_Arc(ON_Plane(Point3d(0, 0, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, 1, 0)), 1.0, 2.0 * 3.14159265358979323846).GetNurbForm(circle.raw());
  Chk(CurveLengthReadout(circle, UnitSystem::Meters, UnitSystem::Feet, 3) == "20.614 ft", "a circle of radius 1 m shown in feet with 3 digits: 20.614 ft");
  Chk(CurveLengthReadout(circle, UnitSystem::Meters, UnitSystem::Feet, 8) == "20.61412502 ft", "with 8 digits: 20.61412502 ft");
  Chk(CurveLengthReadout(circle, UnitSystem::Meters, UnitSystem::Meters, 6) == "6.283185 m", "in metres with 6 digits: 6.283185 m (2 pi)");
  const NurbsCurve inch = NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(25.4, 0, 0)}, 1);
  Chk(CurveLengthReadout(inch, UnitSystem::Millimeters, UnitSystem::Inches, 3) == "1.000 in", "25.4 mm shown in inches: 1.000 in");
  const NurbsCurve long_mm = NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(0, 2500, 0)}, 1);
  Chk(CurveLengthReadout(long_mm, UnitSystem::Millimeters, UnitSystem::Meters, 3) == "2.500 m", "2500 mm shown in metres: 2.500 m");
  Chk(CurveLengthReadout(three_m, UnitSystem::Meters, UnitSystem::Meters, 1) == "3.0 m", "same unit: 3.0 m");
  Chk(CurveLengthReadout(three_m, UnitSystem::None, UnitSystem::Meters, 2) == "3.00" && CurveLengthReadout(three_m, UnitSystem::Meters, UnitSystem::None, 2) == "3.00",
                "a model or display unit of None: the model number without unit text");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-ARCHICAD-CENSUS-0616: relative polar input, typed distance and angle from the last point.
D8_EXTRA_TEST(Sq19UxRelativePolarInputFromTheLastPoint) {
  const Point3d last(2, 3, 0);
  // Quarter turns from (2, 3): +x, +y, -x, -y.
  Chk(NearP(PolarPoint("10<0", last), 12, 3, 0), "10<0: (12, 3)");
  Chk(NearP(PolarPoint("10<90", last), 2, 13, 0), "10<90: (2, 13)");
  Chk(NearP(PolarPoint("10<180", last), -8, 3, 0), "10<180: (-8, 3)");
  Chk(NearP(PolarPoint("10<270", last), 2, -7, 0), "10<270: (2, -7)");
  // The 3-4-5 triangle: angle atan2(3, 4) = 36.869897645844 degrees at distance 5 gives (+4, +3).
  Chk(NearP(PolarPoint("5<36.869897645844", last), 6, 6, 0, 1e-8), "5<36.8699: (6, 6)");
  // 45 degrees at distance sqrt(2) gives (+1, +1); 405 is the same angle.
  Chk(NearP(PolarPoint("1.4142135623730951<45", last), 3, 4, 0) && NearP(PolarPoint("1.4142135623730951<405", last), 3, 4, 0), "sqrt(2)<45 and <405: (3, 4)");
  Chk(NearP(PolarPoint("1.4142135623730951<-45", last), 3, 2, 0), "an angle of -45 degrees turns clockwise: (3, 2)");
  // A negative distance goes the opposite way; a distance of 0 stays at the last point.
  Chk(NearP(PolarPoint("-10<0", last), -8, 3, 0) && NearP(PolarPoint("-10<90", last), 2, -7, 0), "-10<0 is (-8, 3) and -10<90 is (2, -7)");
  Chk(NearP(PolarPoint("0<77", last), 2, 3, 0), "distance 0 stays at the last point");
  // Blanks around the parts and a plus sign are read; a height is kept.
  Chk(NearP(PolarPoint("  10 < 90 ", last), 2, 13, 0) && NearP(PolarPoint("+10<+90", last), 2, 13, 0), "blanks and plus signs are read");
  Chk(NearP(PolarPoint("2<90", Point3d(1, 1, 5)), 1, 3, 5), "the height of the last point is kept: (1, 3, 5)");
  // A drawing plane turned a quarter turn: x axis along +y, y axis along -x: 10<0 goes along world +y and 10<90 along world -x.
  Chk(NearP(PolarPoint("10<0", last, Vector3d(0, 1, 0), Vector3d(-1, 0, 0)), 2, 13, 0), "in a plane with x along +y: 10<0 gives (2, 13)");
  Chk(NearP(PolarPoint("10<90", last, Vector3d(0, 1, 0), Vector3d(-1, 0, 0)), -8, 3, 0), "and 10<90 gives (-8, 3)");
  // The axes are read as directions only (any length above 0) and a plane may stand upright: x +x, y +z: 10<90 goes straight up from the last point (2, 3, 0).
  Chk(NearP(PolarPoint("10<0", last, Vector3d(2, 0, 0), Vector3d(0, 3, 0)), 12, 3, 0) && NearP(PolarPoint("10<90", last, Vector3d(2, 0, 0), Vector3d(0, 3, 0)), 2, 13, 0), "axes of length 2 and 3 are read as directions: (12, 3) and (2, 13)");
  Chk(NearP(PolarPoint("10<90", last, Vector3d(1, 0, 0), Vector3d(0, 0, 1)), 2, 3, 10), "an upright plane (y along +z): 10<90 gives (2, 3, 10)");
  // Axes that are zero, equal or not at right angles give nothing.
  Chk(!PolarPoint("10<0", last, Vector3d(0, 0, 0), Vector3d(0, 1, 0)) && !PolarPoint("10<0", last, Vector3d(1, 0, 0), Vector3d(0, 0, 0)), "a zero axis gives nothing");
  Chk(!PolarPoint("10<0", last, Vector3d(1, 0, 0), Vector3d(1, 0, 0)) && !PolarPoint("10<0", last, Vector3d(1, 0, 0), Vector3d(1, 1, 0)), "equal axes, or axes at 45 degrees, give nothing");
  // Right angles are checked to 1e-9 of the unit dot product: y = (1e-7, 1, 0) is too far off, y = (1e-10, 1, 0) is accepted.
  Chk(!PolarPoint("10<0", last, Vector3d(1, 0, 0), Vector3d(1e-7, 1, 0)), "axes 1e-7 off a right angle give nothing");
  Chk(NearP(PolarPoint("10<90", last, Vector3d(1, 0, 0), Vector3d(1e-10, 1, 0)), 2, 13, 0, 1e-6), "axes 1e-10 off a right angle are accepted");
  // Text that is not a distance and an angle gives nothing.
  for (const char* bad : {"10", "10<", "<90", "a<b", "10<90<5", "", "<", "10 90", "10<nan", "10<inf", "10<1e999", "1e999<0", "10<1-2", "10<--5", "1e<90", "10<0x1A"}) {
    Chk(!PolarPoint(bad, last), std::string("no point from '") + bad + "'");
  }
  // A last point that is not finite gives nothing.
  Chk(!PolarPoint("10<0", Point3d(std::nan(""), 0, 0)), "a last point that is not a number gives nothing");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-FORMA-UX-0006: restoring any earlier state from the history list.
D8_EXTRA_TEST(Sq19UxRestoreAnyStateFromTheHistoryList) {
  using Contents = std::map<std::string, std::string>;
  DeltaDocument doc;
  doc.Load("base", "loaded");
  doc.Load("keep", "same");
  std::vector<Contents> states;   // states[k] is the document after k edits, copied by hand
  states.push_back(doc.Contents());
  std::vector<DeltaDocument::EditCost> costs;
  auto edit = [&](const std::string& label, const std::vector<DeltaDocument::Change>& changes) {
    costs.push_back(doc.Apply(label, changes));
    states.push_back(doc.Contents());
  };
  edit("e1", {{"a", std::string("1")}, {"b", std::string("2")}});
  edit("e2", {{"a", std::string("5")}, {"c", std::string("3")}});
  edit("e3", {{"b", std::nullopt}, {"base", std::string("changed")}});
  edit("e4", {{"a", std::string("7")}, {"d", std::string("4")}, {"c", std::nullopt}});
  // The cost of an edit is the number of keys that really changed and, for each, key size + old value size + new value size (0 for an entry that did not exist or is
  // removed): e1 = (1 + 0 + 1) + (1 + 0 + 1) = 4; e2 = (1 + 1 + 1) + (1 + 0 + 1) = 5; e3 = (1 + 1 + 0) + (4 + 6 + 7) = 19; e4 = (1 + 1 + 1) + (1 + 0 + 1) + (1 + 1 + 0) = 7.
  Chk(costs[0].entries == 2 && costs[0].bytes == 4 && costs[1].entries == 2 && costs[1].bytes == 5 && costs[2].entries == 2 && costs[2].bytes == 19 && costs[3].entries == 3 && costs[3].bytes == 7,
      "the four edits cost 2/4, 2/5, 2/19 and 3/7 entries and bytes");
  Chk(doc.HistoryBytes() == 35, "the history holds 4 + 5 + 19 + 7 = 35 bytes");
  // By hand: after e4 the document is a=7, base=changed, d=4, keep=same (b and c are gone).
  Chk(states[4] == Contents({{"a", "7"}, {"base", "changed"}, {"d", "4"}, {"keep", "same"}}), "the document after four edits is as worked out by hand");
  Chk(states[0] == Contents({{"base", "loaded"}, {"keep", "same"}}) && states[1].size() == 4 && states[2].size() == 5 && states[3].size() == 4, "the other states have 2, 4, 5 and 4 entries");
  Chk(doc.UndoDepth() == 4 && doc.RedoDepth() == 0, "four edits in the list");
  const std::uint64_t bytes = doc.HistoryBytes();
  Chk(bytes == 35 && doc.LastUndoLabel() == "e4", "the newest edit is e4");

  // Jump about the list: every state comes back exactly, in one call, with the list unchanged.
  for (size_t k : {1, 3, 0, 4, 2, 2, 4, 0, 1}) {
    Chk(doc.RestoreToDepth(k), "restore to state " + std::to_string(k) + " is accepted");
    Chk(doc.Contents() == states[k], "state " + std::to_string(k) + " is back exactly");
    Chk(doc.UndoDepth() == k && doc.UndoDepth() + doc.RedoDepth() == 4, "the list still has 4 entries, " + std::to_string(k) + " of them applied");
    Chk(doc.HistoryBytes() == bytes, "no entry was added or dropped: the history holds the same bytes");
  }
  doc.RestoreToDepth(2);
  Chk(doc.LastUndoLabel() == "e2", "at state 2 the newest applied edit is e2");
  // A depth beyond the list is refused and changes nothing.
  Chk(!doc.RestoreToDepth(5) && doc.Contents() == states[2] && doc.UndoDepth() == 2 && doc.RedoDepth() == 2, "state 5 does not exist: refused, nothing changes");
  Chk(!doc.RestoreToDepth(1000) && doc.UndoDepth() == 2, "state 1000 is refused too");
  // The same state again is a plain success.
  Chk(doc.RestoreToDepth(2) && doc.Contents() == states[2], "restoring the state the document is in succeeds and changes nothing");
  // An edit made after a restore ends the later part of the list.
  doc.Apply("e5", {{"z", std::string("9")}});
  Chk(doc.UndoDepth() == 3 && doc.RedoDepth() == 0 && doc.Contents().count("z") == 1, "an edit at state 2 makes state 3 and drops the old e3 and e4");
  Chk(!doc.RestoreToDepth(4), "so state 4 no longer exists");
  Contents with_z = states[2];
  with_z["z"] = "9";
  Chk(doc.RestoreToDepth(0) && doc.Contents() == states[0], "state 0 is the document as loaded");
  Chk(doc.RestoreToDepth(3) && doc.Contents() == with_z, "and state 3 is state 2 plus z");

  // Undo and redo one step at a time say whether they did anything.
  DeltaDocument u;
  Chk(!u.Undo() && !u.Redo(), "nothing to undo or redo in a new document: both say no");
  u.Apply("a", {{"x", std::string("1")}});
  Chk(u.Undo() && u.Contents().empty() && !u.Undo(), "undo takes the edit back and says yes, then says no");
  Chk(u.Redo() && u.Contents().at("x") == "1" && !u.Redo(), "redo puts it back and says yes, then says no");

  // What an edit records. A key named twice in one edit ends with its last value; an edit that leaves every key as it was is not recorded.
  DeltaDocument d2;
  d2.Load("k", "v");
  DeltaDocument::EditCost c = d2.Apply("dup", {{"z", std::string("1")}, {"z", std::string("2")}});
  Chk(c.entries == 1 && c.bytes == 2 && d2.Contents().at("z") == "2" && d2.UndoDepth() == 1 && d2.LastUndoLabel() == "dup", "z named twice ends as 2: one entry of 1 + 0 + 1 = 2 bytes, recorded as dup");
  Chk(d2.RestoreToDepth(0) && d2.Contents().count("z") == 0 && d2.Contents().at("k") == "v", "restoring state 0 removes z again and keeps the loaded k");
  c = d2.Apply("back", {{"k", std::string("x")}, {"k", std::string("v")}});
  Chk(c.entries == 0 && c.bytes == 0 && d2.UndoDepth() == 0 && d2.RedoDepth() == 1, "k changed and changed back is no change: cost 0, no entry, the redo entry stays");
  c = d2.Apply("same", {{"k", std::string("v")}});
  Chk(c.entries == 0 && c.bytes == 0 && d2.UndoDepth() == 0, "setting k to the value it has is no change");
  c = d2.Apply("pair", {{"m", std::string("1")}, {"n", std::string("2")}, {"n", std::string("3")}});
  Chk(c.entries == 2 && c.bytes == 4 && d2.Contents().at("m") == "1" && d2.Contents().at("n") == "3" && d2.UndoDepth() == 1, "m, then n twice: m stays 1 and n ends 3, two entries of 2 bytes each");
  d2.RestoreToDepth(0);
  Chk(d2.Contents().count("m") == 0 && d2.Contents().count("n") == 0, "undoing pair removes m and n");
  d2.RestoreToDepth(1);
  Chk(d2.Contents().at("m") == "1" && d2.Contents().at("n") == "3", "redoing pair gives m = 1 and n = 3 again (the record holds the last value of n)");
  d2.RestoreToDepth(0);
  const std::uint64_t before_mixed = d2.HistoryBytes();
  c = d2.Apply("mixed", {{"k", std::string("v")}, {"y", std::string("1")}});
  Chk(c.entries == 1 && c.bytes == 2 && d2.UndoDepth() == 1 && d2.HistoryBytes() == before_mixed + 2 && d2.Contents().at("y") == "1", "k set to the value it has and y added in one edit: one entry of 2 bytes, only y is recorded");
  d2.RestoreToDepth(0);
  c = d2.Apply("gone", {{"q", std::string("1")}, {"q", std::nullopt}});
  Chk(c.entries == 0 && c.bytes == 0 && d2.UndoDepth() == 0 && d2.Contents().count("q") == 0, "q added and removed again in one edit is no change");
  c = d2.Apply("swap", {{"k", std::nullopt}, {"k", std::string("w")}});
  Chk(c.entries == 1 && c.bytes == 3 && d2.Contents().at("k") == "w" && d2.UndoDepth() == 1 && d2.RedoDepth() == 0, "k removed and set to w in one edit: one entry of 1 + 1 + 1 = 3 bytes, and a recorded edit ends the redo chain");
}
