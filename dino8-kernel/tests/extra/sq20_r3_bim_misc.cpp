// SQ20 r3 test repair (row D8-GH-CENSUS-0191, Calculate hour of the year).
//
// The month-length helper that the hour-of-year conversion is built on answers 0 days for a month outside 1..12; the conversion relies on it to refuse
// impossible dates. Oracle: the calendar itself (30 days hath September, April, June and November; February has 28, or 29 in a leap year; all the
// other months 31), written here as a list, and "a month that is not 1..12 has no days" for a range of out-of-range numbers.
#include <string>

#include "dino8/kernel/bim8_misc.h"
#include "test_registry.h"

D8_EXTRA_TEST(Sq20R3DaysInMonthIsZeroOutsideTheTwelveMonths) {
  using dino8::kernel::bim8::DaysInMonth;
  const int common[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  int good = 0, total = 0;
  for (int leap = 0; leap < 2; ++leap)
    for (int m = 1; m <= 12; ++m) {
      ++total;
      if (DaysInMonth(m, leap == 1) == common[m - 1] + (m == 2 && leap == 1 ? 1 : 0)) ++good;
    }
  d8test::Check(good == total && total == 24, "days in month: the calendar list for all twelve months of a common and of a leap year");
  int outside_ok = 0, outside_n = 0;
  for (int m : {0, -1, -2, -7, -100, 13, 14, 15, 24, 100, 1000}) {
    for (int leap = 0; leap < 2; ++leap) {
      ++outside_n;
      if (DaysInMonth(m, leap == 1) == 0) ++outside_ok;
    }
  }
  d8test::Check(outside_ok == outside_n && outside_n == 22, "days in month: a month number outside 1..12 (0, 13, negative, far out) has 0 days, common and leap year");
  d8test::Check(DaysInMonth(0, true) == 0 && DaysInMonth(13, false) == 0, "days in month: the months just outside the year (0 and 13) have no days");
}
