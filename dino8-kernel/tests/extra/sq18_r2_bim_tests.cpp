// SQ18 squad r2: repair tests for building-services rows whose mutation gate left survivors.  Expected values are series or closed forms worked out in the
// comments, never read back from the code under test.  Calculation code: src/sq13_bim.cpp.
#include <cmath>
#include <cstdio>
#include <string>

#include "dino8/kernel/sq13_bim.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq13bim;
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// A typical-year file in the EnergyPlus weather layout (LOCATION line, seven header lines ending in DATA PERIODS, hourly records of 35 fields) with a constant dry bulb.
std::string EpwYear(int year, bool feb29, const std::string& emptyFieldInFirstRecord = "") {
  static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  std::string s =
      "LOCATION,Bern,BE,CHE,TestSource,066700,46.95,7.44,1.0,540.0\nDESIGN CONDITIONS,0\nTYPICAL/EXTREME PERIODS,0\nGROUND TEMPERATURES,0\nHOLIDAYS/DAYLIGHT SAVINGS,No,0,0,0\nCOMMENTS 1,t\nCOMMENTS 2,t\n"
      "DATA PERIODS,1,1,Data,Sunday, 1/ 1,12/31\n";
  bool first = true;
  for (int m = 1; m <= 12; ++m)
    for (int d = 1; d <= days[m - 1] + ((feb29 && m == 2) ? 1 : 0); ++d)
      for (int h = 1; h <= 24; ++h) {
        char b[512];
        std::snprintf(b, sizeof b, "%d,%d,%d,%d,60,A7A7*,%s,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0,0,0,0,0,0,0,0,0,0,0,0,0\n", year, m, d, h,
                      (first && !emptyFieldInFirstRecord.empty()) ? "" : "10.0");
        first = false;
        s += b;
      }
  return s;
}
}  // namespace

// D8-ARCHICAD-MEP-0020 (elbow geometry): the tangent length of an elbow is R tan(turn/2) with R = bend factor x diameter, for EVERY turn in (0, 180) degrees, also
// the very small ones.  D 0.2 m, bend factor 1.5: R = 0.3 m.  tan x = x + x^3/3 + 2 x^5/15 + 17 x^7/315 for small x (x = turn/2 in radians):
//   turn 1 degree:    x = 0.00872664625997165, tan x = 0.00872664625997165 + 2.2153e-7 + ... = 0.008726867638...; 0.3 tan x = 0.0026180603372276
//   turn 0.5 degree:  x = 0.00436332312998582, 0.3 tan x = 0.00130900524621047
//   turn 0.001 degree: x = 8.72664625997165e-6, 0.3 tan x = 2.6179938780579517e-6 (x + x^3/3 to 1e-22)
// A turn of exactly 1 degree is a valid turn (the lower bound of the refused range is 0), and so is anything just above 0.
D8_EXTRA_TEST(Sq18R2ElbowTangentOfSmallTurns) {
  d8test::Check(Near(ElbowTangentLength(0.2, 1.5, 1.0), 0.0026180603372276, 1e-15), "elbow tangent of a 1 degree turn is 0.0026180603 m");
  d8test::Check(Near(ElbowTangentLength(0.2, 1.5, 0.5), 0.00130900524621047, 1e-15), "elbow tangent of a 0.5 degree turn is 0.0013090052 m");
  d8test::Check(Near(ElbowTangentLength(0.2, 1.5, 0.001), 2.6179938780579517e-6, 1e-18), "elbow tangent of a 0.001 degree turn is 2.6179939e-6 m");
  d8test::Check(ElbowTangentLength(0.2, 1.5, 0.5) > 0.0 && ElbowTangentLength(0.2, 1.5, 1.0) > ElbowTangentLength(0.2, 1.5, 0.5), "a larger small turn has a longer tangent");
}

// D8-ARCHICAD-ANALYSIS-0004 (weather file import): which days exist, and what a record may hold.  The Gregorian leap rule: a year is leap when divisible by 4, except
// the ones divisible by 100 and not by 400.  So 2004 and 2024 and 2000 are leap (8784 records with a 29 February are accepted), while 1900 and 2100 are not (a file for
// them that has a 29 February is refused at that record), and 2001 is not (8760 records are accepted).  A numeric field that is empty is no number: the record is
// refused and named.  Records given out of calendar order still fill the day-by-hour table in calendar order (day 1 is row 0 whatever its position in the file).
D8_EXTRA_TEST(Sq18R2EpwLeapRuleEmptyFieldsAndRecordOrder) {
  for (int y : {2004, 2024, 2000}) {
    const WeatherFile w = ParseEpw(EpwYear(y, true));
    d8test::Check(w.ok && w.records.size() == 8784 && w.error.empty(), ("epw: " + std::to_string(y) + " is a leap year, 8784 records with a 29 February are accepted").c_str());
  }
  for (int y : {1900, 2100}) {
    const WeatherFile w = ParseEpw(EpwYear(y, true));
    // the refused record is the first of 29 February: 31 + 28 days of 24 hourly records come before it, so it is record 59 x 24 + 1 = 1417
    d8test::Check(!w.ok && w.error == "record 1417 has an invalid date or hour", ("epw: " + std::to_string(y) + " is no leap year, its 29 February (record 1417) is refused").c_str());
  }
  d8test::Check(ParseEpw(EpwYear(2001, false)).ok && ParseEpw(EpwYear(1900, false)).ok && ParseEpw(EpwYear(2100, false)).ok, "epw: 8760 records of 2001, 1900 and 2100 are accepted");
  const WeatherFile blank = ParseEpw(EpwYear(2001, false, "x"));
  d8test::Check(!blank.ok && blank.error == "record 1 has a field that is not a number", "epw: an empty numeric field is no number: the record is refused and named");
  WeatherFile hand;
  hand.records.push_back({2001, 1, 2, 24, 7.0, 50, 0, 0, 0, 0, 0});
  hand.records.push_back({2001, 1, 1, 1, 5.0, 50, 0, 0, 0, 0, 0});
  hand.records.push_back({2001, 1, 3, 12, 9.0, 50, 0, 0, 0, 0, 0});
  hand.records.push_back({2001, 1, 1, 2, 6.0, 50, 0, 0, 0, 0, 0});
  const std::vector<std::vector<double>> m = DryBulbDayHourMatrix(hand);
  d8test::Check(m.size() == 3 && Near(m[0][0], 5.0, 1e-12) && Near(m[0][1], 6.0, 1e-12) && Near(m[1][23], 7.0, 1e-12) && Near(m[2][11], 9.0, 1e-12) && std::isnan(m[0][2]) && std::isnan(m[1][0]),
                "epw: records out of calendar order still land in their own day rows (3 rows, day 1 first)");
}
