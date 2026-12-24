// SQ18 r1: repair tests for two rows of include/dino8/kernel/bim8_misc.h whose mutation gate left survivors on input classes the original SQ8 test never
// feeds in: D8-AUTOCAD-PLOT-0051 (custom plot scale with a drawing-unit count of 1 or less, Fit to Paper on a printable area of 1 mm or less) and
// D8-ARCHICAD-ATTRIB-0014 (skin 0, the first skin, as an insert position and as the target of the per-skin settings). Every expected value is a hand
// calculation written in the comment above its test.
#include <cmath>
#include <string>

#include "dino8/kernel/bim8_misc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim8;

bool Near18b(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// D8-AUTOCAD-PLOT-0051. A custom scale "a mm = n units" plots one drawing unit at a / n mm; there is no reason for the count to be large: n = 1 is "1 mm = 1 unit" (1 mm per unit), n = 0.5 is
// "2 mm per unit". Hand values: 1 mm = 1 unit -> 1.0 mm per unit; 1 in = 1 unit -> 25.4; 1 mm = 0.5 unit -> 2.0; 0.25 in = 0.5 unit -> 0.25 * 25.4 / 0.5 = 12.7. Fit to Paper fits an extent into any positive printable area, also a
// very small one: extent 1 x 1 in a 1 mm x 300 mm area -> min(1/1, 300/1) = 1.0 mm per unit; extent 4 x 2 in 0.8 mm x 300 mm -> min(0.8/4, 300/2) = 0.2; extent 2 x 4 in 300 mm x 0.8 mm -> min(150, 0.2) = 0.2.
// A plotted extent fitted this way fills the small side exactly (4 x 0.2 = 0.8 mm). Negative control: a count of exactly 1 is not refused (the result is not 0).
D8_EXTRA_TEST(Sq18R1PlotScaleAcceptsSmallCountsAndSmallPaper) {
  d8test::Check(Near18b(CustomScaleMmPerUnit(1.0, "mm", 1.0), 1.0, 1e-15) && Near18b(CustomScaleMmPerUnit(1.0, "in", 1.0), 25.4, 1e-12), "plot scale: 1 mm = 1 unit is 1 mm per unit and 1 in = 1 unit is 25.4 mm per unit");
  d8test::Check(Near18b(CustomScaleMmPerUnit(1.0, "mm", 0.5), 2.0, 1e-15) && Near18b(CustomScaleMmPerUnit(0.25, "in", 0.5), 12.7, 1e-12), "plot scale: a count below 1 is valid (1 mm = 0.5 unit is 2 mm per unit, 0.25 in = 0.5 unit is 12.7)");
  d8test::Check(Near18b(FitToPaperMmPerUnit(1.0, 1.0, 1.0, 300.0), 1.0, 1e-15) && Near18b(FitToPaperMmPerUnit(4.0, 2.0, 0.8, 300.0), 0.2, 1e-12) && Near18b(FitToPaperMmPerUnit(2.0, 4.0, 300.0, 0.8), 0.2, 1e-12), "plot scale: fit to paper works for printable sides of 1 mm and 0.8 mm");
  d8test::Check(Near18b(4.0 * FitToPaperMmPerUnit(4.0, 2.0, 0.8, 300.0), 0.8, 1e-12), "plot scale: the fitted extent fills the small side exactly (4 x 0.2 = 0.8 mm)");
  d8test::Check(CustomScaleMmPerUnit(1.0, "mm", 1.0) != 0.0, "plot scale negative control: a count of exactly 1 is not refused");
}

// D8-ARCHICAD-ATTRIB-0014. The first skin has index 0. Hand values: a composite with skins Plaster (0.04) and Brick (0.10), then a skin "Air gap" (0.05) inserted at index 0 becomes the FIRST skin
// (order Air gap, Plaster, Brick), the composite then has 3 skins and 4 lines, and the total thickness is 0.19 m; an insert at index 0 into an EMPTY composite gives one skin with two lines. The per-skin
// settings address skin 0 as well: SetSkinType(0, Core) changes only the first skin, SetEndLines(0, true) turns the end lines on for the first skin only; an index of -1 is outside the list and refused
// by both. Negative control: appending (index -1) puts the new skin last, not first.
D8_EXTRA_TEST(Sq18R1CompositeSkinZeroIsAddressable) {
  Composite c;
  Skin s1; s1.material = "Plaster"; s1.thickness = 0.04; s1.type = SkinType::Finish;
  Skin s2; s2.material = "Brick"; s2.thickness = 0.10; s2.type = SkinType::Core;
  Skin gap; gap.material = "Air gap"; gap.thickness = 0.05;
  d8test::Check(c.AddSkin(s1, 0) && c.Skins().size() == 1 && c.Lines().size() == 2, "composite: an insert at index 0 into an empty composite gives one skin and two lines");
  d8test::Check(c.AddSkin(s2) && c.AddSkin(gap, 0) && c.Skins().size() == 3 && c.Lines().size() == 4, "composite: three skins have four lines");
  d8test::Check(c.Skins()[0].material == "Air gap" && c.Skins()[1].material == "Plaster" && c.Skins()[2].material == "Brick" && Near18b(c.TotalThickness(), 0.19, 1e-12), "composite: an insert at index 0 makes the new skin the first (Air gap, Plaster, Brick, 0.19 m)");
  d8test::Check(c.SetSkinType(0, SkinType::Core) && c.Skins()[0].type == SkinType::Core && c.Skins()[1].type == SkinType::Finish && c.Skins()[2].type == SkinType::Core, "composite: the type of skin 0 can be set without touching the others");
  d8test::Check(c.SetEndLines(0, true) && c.Skins()[0].end_lines && !c.Skins()[1].end_lines && !c.Skins()[2].end_lines, "composite: the end lines of skin 0 can be turned on without touching the others");
  d8test::Check(!c.SetSkinType(-1, SkinType::Core) && !c.SetEndLines(-1, true) && !c.SetSkinType(3, SkinType::Core) && !c.SetEndLines(3, true), "composite: the index -1 and the index past the last skin are refused by both setters");
  Composite d;
  d.AddSkin(s1);
  d.AddSkin(s2);
  d8test::Check(d.Skins()[0].material == "Plaster" && d.Skins()[1].material == "Brick" && d.AddSkin(gap) && d.Skins()[2].material == "Air gap", "composite negative control: the default position appends at the end");
}

// D8-GH-CENSUS-0191 (the inverse for every minute of the hour, month lengths outside 1..12). 15 June of a common year is day 31 + 28 + 31 + 30 + 31 + 15 = 166 of the year, so 00:00 is hour (166 - 1) * 24 = 3960 and
// h:mm is 3960 + h + mm / 60 (a leap year is 24 hours later, 3984). Converting back must give 6, 15, h, mm for every hour 0..23 and the minutes 1, 29, 30 and 59 (a minute count of 59 must not carry into the hour),
// and 31 Dec 23:59 of a common year is 8759 + 59/60. The month lengths (30 days hath September, April, June and November; February 28 or 29): a month outside 1..12 has no days, so the length is 0 for 0, 13 and -1.
// Negative control: 13:59 is not hour 14.
D8_EXTRA_TEST(Sq18R1HourOfYearInverseKeepsEveryMinuteAndMonthLengthsAreExact) {
  for (int pass = 0; pass < 2; ++pass) {
    const bool leap = pass == 1;
    const double base = leap ? 3984.0 : 3960.0;
    int bad = 0;
    for (int h = 0; h < 24; ++h)
      for (int mm : {0, 1, 29, 30, 59}) {
        DateTimeParts p;
        if (!DateOfHourOfYear(base + h + mm / 60.0, leap, p) || p.month != 6 || p.day != 15 || p.hour != h || p.minute != mm) ++bad;
      }
    d8test::Check(bad == 0, leap ? "hour of year: every hour and minute of 15 June in a leap year converts back exactly" : "hour of year: every hour and minute of 15 June in a common year converts back exactly");
  }
  DateTimeParts last;
  d8test::Check(DateOfHourOfYear(8759.0 + 59.0 / 60.0, false, last) && last.month == 12 && last.day == 31 && last.hour == 23 && last.minute == 59, "hour of year: the last minute of a common year is 31 Dec 23:59");
  d8test::Check(DaysInMonth(0, false) == 0 && DaysInMonth(13, false) == 0 && DaysInMonth(-1, true) == 0 && DaysInMonth(100, true) == 0, "month length: a month outside 1..12 has no days");
  d8test::Check(DaysInMonth(1, false) == 31 && DaysInMonth(4, false) == 30 && DaysInMonth(9, true) == 30 && DaysInMonth(11, false) == 30 && DaysInMonth(12, false) == 31 && DaysInMonth(2, false) == 28 && DaysInMonth(2, true) == 29, "month length: 31, 30, 30, 30, 31 days and February 28 or 29");
  double h = 0.0;
  d8test::Check(HourOfYear(6, 15, 13, 59, false, h) && Near18b(h, 3960.0 + 13.0 + 59.0 / 60.0, 1e-9) && !Near18b(h, 3960.0 + 14.0, 0.01), "hour of year negative control: 13:59 is not hour 14");
}

}  // namespace
