// SQ13 bim squad: weather files in the EnergyPlus weather format (EPW layout of the EnergyPlus Auxiliary Programs document: LOCATION line, seven header lines
// ending in DATA PERIODS, hourly records of 35 fields, missing-value sentinels 99.9 for dry bulb and 9999 for radiation) and tilted-plane irradiation.  The
// test files are generated here from simple formulas, so every expected monthly mean, extreme and sum is a hand-countable closed form.
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "dino8/kernel/sq13_bim.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq13bim;
const double kPi = 3.14159265358979323846;
bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

struct Hour {
  int year, month, day, hour;
};
using Gen = std::function<void(const Hour&, double& dry, double& ghi, double& dni, double& dhi)>;

std::string Header(const std::string& loc = "LOCATION,Zurich,ZH,CHE,TestSource,066700,47.38,8.57,1.0,556.0") {
  return loc + "\nDESIGN CONDITIONS,0\nTYPICAL/EXTREME PERIODS,0\nGROUND TEMPERATURES,0\nHOLIDAYS/DAYLIGHT SAVINGS,No,0,0,0\nCOMMENTS 1,test\nCOMMENTS 2,test\nDATA PERIODS,1,1,Data,Sunday, 1/ 1,12/31\n";
}
std::string Record(const Hour& h, double dry, double ghi, double dni, double dhi) {
  char b[512];
  std::snprintf(b, sizeof b, "%d,%d,%d,%d,60,A7A7*,%.1f,0.0,50,101325,0,0,300,%.0f,%.0f,%.0f,0,0,0,0,180,2.5,0,0,0,0,0,0,0,0,0,0,0,0,0\n", h.year, h.month, h.day, h.hour, dry, ghi, dni, dhi);
  return b;
}
std::string Year(int year, bool leap, const Gen& g) {
  std::string s = Header();
  for (int m = 1; m <= 12; ++m) {
    const int nd = kDays[m - 1] + ((leap && m == 2) ? 1 : 0);
    for (int d = 1; d <= nd; ++d)
      for (int hr = 1; hr <= 24; ++hr) {
        Hour h{year, m, d, hr};
        double dry = 0, ghi = 0, dni = 0, dhi = 0;
        g(h, dry, ghi, dni, dhi);
        s += Record(h, dry, ghi, dni, dhi);
      }
  }
  return s;
}
// dry bulb = month + 0.1 (hour - 1): 24-hour mean month + 1.15, minimum month, maximum month + 2.3; global radiation 100 x hour Wh/m2 up to hour 12, else 0
void Pattern(const Hour& h, double& dry, double& ghi, double& dni, double& dhi) {
  dry = h.month + 0.1 * (h.hour - 1);
  ghi = h.hour <= 12 ? 100.0 * h.hour : 0.0;
  dni = 0;
  dhi = 0;
}

// D8-ARCHICAD-ANALYSIS-0004 (import of typical-year weather files and annual charts; the online server is not covered): a file whose records are dry bulb
// month + 0.1 (hour - 1) and global radiation 100 x hour (hours 1-12) gives the monthly mean month + 1.15 (hand sum 24 + 2.76 = 51.6 over 24 hours per day), minimum month,
// maximum month + 2.3; the annual mean is (sum of days x month)/365 + 1.15 = 2382/365 + 1.15 = 7.676027; the radiation of a day is 100 (1 + ... + 12) = 7800 Wh/m2, so a month is
// 7.8 kWh/m2 x days (January 241.8).  Location 47.38 N, 8.57 E, +1 h, 556 m, city Zurich, country CHE are read from the LOCATION line.  Missing values (99.9 and 9999)
// are left out: with 5 January hour 3 missing, January has 743 values with mean (31 x 51.6 - 1.2)/743 = 2.151279 and 241.5 kWh/m2.  The heat-map table has 365 rows of 24
// columns: row 31 (1 February) column 0 is 2.0, row 0 column 23 is 3.3, row 364 column 5 is 12.5, the missing cell is NaN.  A leap-year file of 8784 records has 366 rows,
// 29 February at row 59 and 1 March at row 60.
D8_EXTRA_TEST(Sq13EpwWeatherImportAndCharts) {
  const WeatherFile w = ParseEpw(Year(2001, false, Pattern));
  d8test::Check(w.ok && w.records.size() == 8760 && w.error.empty(), "epw: a generated typical year of 8760 records is accepted");
  d8test::Check(w.city == "Zurich" && w.country == "CHE" && Near(w.latDeg, 47.38) && Near(w.lonDeg, 8.57) && Near(w.tzHours, 1.0) && Near(w.elevationM, 556.0), "epw: city, country, latitude, longitude, time zone and elevation come from the LOCATION line");
  d8test::Check(w.records[0].month == 1 && w.records[0].day == 1 && w.records[0].hour == 1 && Near(w.records[0].dryBulb, 1.0) && Near(w.records[0].ghi, 100.0) && Near(w.records[0].windSpeed, 2.5) && Near(w.records[0].windDir, 180.0) && Near(w.records[0].relHumidity, 50.0),
                "epw: the first record is 1 January hour 1 with its dry bulb, radiation, wind and humidity fields");
  d8test::Check(w.records[0].year == 2001 && w.records[0].hour == 1 && w.records[100].year == 2001 && w.records[100].day == 5 && w.records[100].hour == 5, "epw: the year, day and hour fields of the records are read");
  {
    // numbers may be padded with blanks in the file
    std::string padded = Year(2001, false, Pattern);
    const size_t at = padded.find("\n2001,1,1,1,60,A7A7*,1.0,") + 1;
    padded.replace(at, std::string("2001,1,1,1,60,A7A7*,1.0,").size(), "  2001 , 1 ,1,1,60,A7A7*,  7.5  ,");
    const WeatherFile pw = ParseEpw(padded);
    d8test::Check(pw.ok && pw.records[0].year == 2001 && pw.records[0].month == 1 && Near(pw.records[0].dryBulb, 7.5), "epw: numbers padded with blanks are read (7.5 with blanks around it)");
  }
  d8test::Check(w.records[8759].month == 12 && w.records[8759].day == 31 && w.records[8759].hour == 24 && Near(w.records[8759].dryBulb, 14.3) && Near(w.records[8759].ghi, 0.0), "epw: the last record is 31 December hour 24");
  const std::vector<MonthStat> ms = MonthlyDryBulb(w);
  bool months = ms.size() == 12;
  for (int m = 1; months && m <= 12; ++m)
    months = ms[m - 1].month == m && ms[m - 1].count == kDays[m - 1] * 24 && Near(ms[m - 1].mean, m + 1.15, 1e-9) && Near(ms[m - 1].min, m, 1e-9) && Near(ms[m - 1].max, m + 2.3, 1e-9);
  d8test::Check(months, "epw: every month has mean month + 1.15, minimum month, maximum month + 2.3 and 24 x days values");
  d8test::Check(Near(AnnualMeanDryBulb(w), 2382.0 / 365.0 + 1.15, 1e-9) && Near(AnnualMeanDryBulb(w), 7.676027397260274, 1e-9), "epw: the annual mean dry bulb is 7.6760");
  const std::vector<double> g = MonthlyGlobalHorizontal(w);
  bool gm = g.size() == 12;
  for (int m = 1; gm && m <= 12; ++m) gm = Near(g[m - 1], 7.8 * kDays[m - 1], 1e-9);
  d8test::Check(gm && Near(g[0], 241.8, 1e-9) && Near(g[1], 218.4, 1e-9), "epw: the monthly global radiation is 7.8 kWh/m2 per day (241.8 in January)");
  const std::vector<std::vector<double>> mx = DryBulbDayHourMatrix(w);
  d8test::Check(mx.size() == 365 && mx[0].size() == 24 && Near(mx[31][0], 2.0) && Near(mx[0][23], 3.3, 1e-9) && Near(mx[364][5], 12.5, 1e-9) && Near(mx[58][0], 2.0) && Near(mx[59][0], 3.0), "epw: the day-by-hour table has 365 rows of 24 values in calendar order");

  auto withGap = [](const Hour& h, double& dry, double& ghi, double& dni, double& dhi) {
    Pattern(h, dry, ghi, dni, dhi);
    if (h.month == 1 && h.day == 5 && h.hour == 3) {
      dry = 99.9;
      ghi = 9999;
    }
  };
  const WeatherFile gap = ParseEpw(Year(2001, false, withGap));
  const std::vector<MonthStat> gs = MonthlyDryBulb(gap);
  d8test::Check(gap.ok && gs[0].count == 743 && Near(gs[0].mean, 2.1512786002691793, 1e-9) && Near(gs[0].min, 1.0) && Near(gs[0].max, 3.3, 1e-9) && gs[1].count == 28 * 24, "epw: a missing dry bulb value is left out of the January statistics (743 values)");
  d8test::Check(Near(MonthlyGlobalHorizontal(gap)[0], 241.5, 1e-9) && Near(MonthlyGlobalHorizontal(gap)[1], 218.4, 1e-9), "epw: a missing radiation value is left out of the January sum (241.5)");
  const std::vector<std::vector<double>> gx = DryBulbDayHourMatrix(gap);
  d8test::Check(std::isnan(gx[4][2]) && !std::isnan(gx[4][1]) && !std::isnan(gx[4][3]), "epw: the missing cell of the table is NaN, its neighbours are not");
  d8test::Check(Near(AnnualMeanDryBulb(gap), (7.676027397260274 * 8760.0 - 1.2) / 8759.0, 1e-9), "epw: the annual mean leaves the missing value out ((7.676027 x 8760 - 1.2)/8759)");

  // Extremes in the middle of the day: dry bulb 20 except 25 at hour 7 and 12 at hour 19, so every month has maximum 25, minimum 12 and mean 20 + (5 - 8)/24 = 19.875 whatever its first and last values.
  auto spike = [](const Hour& h, double& dry, double& ghi, double& dni, double& dhi) {
    dry = 20.0 + (h.hour == 7 ? 5.0 : 0.0) - (h.hour == 19 ? 8.0 : 0.0);
    ghi = dni = dhi = 0;
  };
  const WeatherFile sp = ParseEpw(Year(2001, false, spike));
  const std::vector<MonthStat> sm = MonthlyDryBulb(sp);
  bool spikeOk = sp.ok && sm.size() == 12;
  for (int m = 0; spikeOk && m < 12; ++m) spikeOk = Near(sm[m].max, 25.0) && Near(sm[m].min, 12.0) && Near(sm[m].mean, 19.875, 1e-9);
  d8test::Check(spikeOk && Near(AnnualMeanDryBulb(sp), 19.875, 1e-9), "epw: the extremes of a month need not be its first or last value (25, 12, mean 19.875)");
  // A month with a single valid value: only 1 January hour 1 has a dry bulb (7.5), every other January record is missing.
  auto single = [](const Hour& h, double& dry, double& ghi, double& dni, double& dhi) {
    dry = (h.month == 1 && !(h.day == 1 && h.hour == 1)) ? 99.9 : 7.5;
    ghi = dni = dhi = 0;
  };
  const std::vector<MonthStat> one = MonthlyDryBulb(ParseEpw(Year(2001, false, single)));
  d8test::Check(one[0].count == 1 && Near(one[0].mean, 7.5) && Near(one[0].min, 7.5) && Near(one[0].max, 7.5) && one[1].count == 28 * 24, "epw: a month with one valid value has that value as mean, minimum and maximum");
  auto none = [](const Hour&, double& dry, double& ghi, double& dni, double& dhi) {
    dry = 99.9;
    ghi = dni = dhi = 0;
  };
  const std::vector<MonthStat> nm = MonthlyDryBulb(ParseEpw(Year(2001, false, none)));
  d8test::Check(nm[0].count == 0 && Near(nm[0].mean, 0.0) && Near(nm[0].min, 0.0) && Near(nm[0].max, 0.0) && Near(AnnualMeanDryBulb(ParseEpw(Year(2001, false, none))), 0.0), "epw: a month without values has count 0 and zero statistics");
  // The three radiation columns are read from their own positions: global 100, direct normal 200, diffuse horizontal 300 Wh/m2.
  auto columns = [](const Hour&, double& dry, double& ghi, double& dni, double& dhi) {
    dry = 12.5;
    ghi = 100;
    dni = 200;
    dhi = 300;
  };
  const WeatherFile col = ParseEpw(Year(2001, false, columns));
  d8test::Check(col.ok && Near(col.records[5].ghi, 100.0) && Near(col.records[5].dni, 200.0) && Near(col.records[5].dhi, 300.0) && Near(col.records[5].dryBulb, 12.5) && Near(col.records[5].relHumidity, 50.0), "epw: global, direct normal and diffuse horizontal radiation are read from their own columns");
  const WeatherFile leap = ParseEpw(Year(2000, true, Pattern));
  const std::vector<std::vector<double>> lm = DryBulbDayHourMatrix(leap);
  d8test::Check(leap.ok && leap.records.size() == 8784 && lm.size() == 366 && Near(lm[58][0], 2.0) && Near(lm[59][0], 2.0) && Near(lm[60][0], 3.0) && Near(lm[365][0], 12.0), "epw: a leap-year file has 8784 records and 366 table rows, 29 February at row 59");
  d8test::Check(MonthlyDryBulb(leap)[1].count == 29 * 24 && Near(MonthlyGlobalHorizontal(leap)[1], 7.8 * 29, 1e-9), "epw: February of a leap year has 29 days of values");
  WeatherFile hand;
  hand.records.push_back({2001, 1, 1, 0, 5.0, 50, 0, 0, 0, 0, 0});
  hand.records.push_back({2001, 1, 1, 25, 6.0, 50, 0, 0, 0, 0, 0});
  hand.records.push_back({2001, 1, 2, 24, 7.0, 50, 0, 0, 0, 0, 0});
  const std::vector<std::vector<double>> hm = DryBulbDayHourMatrix(hand);
  d8test::Check(hm.size() == 2 && Near(hm[1][23], 7.0) && std::isnan(hm[0][0]) && std::isnan(hm[0][23]) && std::isnan(hm[1][0]), "epw: records with an hour outside 1 to 24 are left out of the table");
  const WeatherFile empty;
  d8test::Check(Near(AnnualMeanDryBulb(empty), 0.0) && MonthlyDryBulb(empty).size() == 12 && MonthlyDryBulb(empty)[0].count == 0 && Near(MonthlyDryBulb(empty)[0].mean, 0.0) && DryBulbDayHourMatrix(empty).empty(), "epw: an empty file gives zero statistics and no table");
}

// D8-FORMA-ANALYSIS-0024 (upload of typical-year weather files; the weather-service selection is not covered): an upload is accepted only when it is a well-formed
// EPW typical year.  Refused with a reason: the first line not LOCATION, a short LOCATION line, latitude 91, longitude 181, time zone 15, line 8 not DATA PERIODS, a record with
// 21 fields, a text where the dry bulb belongs, month 13, 30 February, hour 25 or 0, 8759 records, 8761 records, and 8760 records that include 29 February (a leap file has 8784).
// Accepted: CRLF line endings, blank lines between records, extra trailing text fields, and the years of the records differing (a typical-meteorological-year file mixes years).
D8_EXTRA_TEST(Sq13WeatherFileUploadValidation) {
  const std::string good = Year(2001, false, Pattern);
  d8test::Check(ParseEpw(good).ok, "weather upload: the plain generated year is accepted (control)");
  d8test::Check(!ParseEpw("").ok && !ParseEpw("hello\nworld\n").ok && ParseEpw("").error == "the first line is not a LOCATION line", "weather upload: empty and foreign text are refused");
  std::string s = good;
  s.replace(s.find("LOCATION"), 8, "LOKATION");
  d8test::Check(!ParseEpw(s).ok && ParseEpw(s).error == "the first line is not a LOCATION line", "weather upload: a first line other than LOCATION is refused");
  d8test::Check(!ParseEpw("LOCATION,Zurich,ZH,CHE,Src,066700,47.38,8.57\n").ok && ParseEpw("LOCATION,Zurich,ZH,CHE,Src,066700,47.38,8.57\n").error == "the LOCATION line is incomplete", "weather upload: a LOCATION line with too few fields is refused");
  d8test::Check(!ParseEpw(Header("LOCATION,A,B,C,D,1,xx,8.57,1.0,556.0")).ok && ParseEpw(Header("LOCATION,A,B,C,D,1,xx,8.57,1.0,556.0")).error == "the LOCATION line is incomplete", "weather upload: a latitude that is not a number is refused");
  d8test::Check(ParseEpw(Header("LOCATION,A,B,C,D,1,91,8.57,1.0,556.0")).error == "the location is out of range" && ParseEpw(Header("LOCATION,A,B,C,D,1,-91,8.57,1.0,556.0")).error == "the location is out of range" &&
                    ParseEpw(Header("LOCATION,A,B,C,D,1,47,181,1.0,556.0")).error == "the location is out of range" && ParseEpw(Header("LOCATION,A,B,C,D,1,47,-181,1.0,556.0")).error == "the location is out of range" &&
                    ParseEpw(Header("LOCATION,A,B,C,D,1,47,8,15,556.0")).error == "the location is out of range" && ParseEpw(Header("LOCATION,A,B,C,D,1,47,8,-13,556.0")).error == "the location is out of range",
                "weather upload: latitude beyond +-90, longitude beyond +-180 and a time zone outside -12..+14 are refused");
  d8test::Check(ParseEpw(Header("LOCATION,A,B,C,D,1,90,180,14,0")).error != "the location is out of range" && ParseEpw(Header("LOCATION,A,B,C,D,1,-90,-180,-12,0")).error != "the location is out of range", "weather upload: the extreme legal locations pass the location check");
  s = good;
  s.replace(s.find("DATA PERIODS"), 12, "DATA PERIOD5");
  d8test::Check(!ParseEpw(s).ok && ParseEpw(s).error == "the header does not end with DATA PERIODS on line 8", "weather upload: the header must end with DATA PERIODS on line 8");
  const size_t firstRec = good.find("\n2001,1,1,1,") + 1;
  const std::string head = good.substr(0, firstRec), recs = good.substr(firstRec);
  d8test::Check(ParseEpw(head + "2001,1,1,1,60,A7A7*,1.0\n" + recs).error == "record 1 has fewer than 22 fields", "weather upload: a record with too few fields is refused and named by its number");
  d8test::Check(ParseEpw(head + "2001,1,1,1,60,A7A7*,1.0,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180\n" + recs).error == "record 1 has fewer than 22 fields", "weather upload: a record with 21 fields is one short");
  d8test::Check(ParseEpw(head + "2001,1,1,1,60,A7A7*,xx,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error == "record 1 has a field that is not a number", "weather upload: a text dry bulb is refused");
  d8test::Check(ParseEpw(head + "2001,13,1,1,60,A7A7*,1.0,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error == "record 1 has an invalid date or hour" && ParseEpw(head + "2001,2,30,1,60,A7A7*,1.0,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error == "record 1 has an invalid date or hour" &&
                    ParseEpw(head + "2001,1,1,25,60,A7A7*,1.0,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error == "record 1 has an invalid date or hour" && ParseEpw(head + "2001,1,1,0,60,A7A7*,1.0,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error == "record 1 has an invalid date or hour" &&
                    ParseEpw(head + "2001,0,1,1,60,A7A7*,1.0,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error == "record 1 has an invalid date or hour" && ParseEpw(head + "2001,1,0,1,60,A7A7*,1.0,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error == "record 1 has an invalid date or hour",
                "weather upload: month 13 or 0, 30 February, day 0, hour 25 and hour 0 are refused");
  d8test::Check(ParseEpw(head).error == "expected 8760 hourly records, found 0" && ParseEpw(head.substr(0, head.find("DATA PERIODS"))).error == "the header does not end with DATA PERIODS on line 8", "weather upload: a header without records is refused for the missing records, a header cut short for the missing line 8");
  const std::string feb29 = "2004,2,29,1,60,A7A7*,1.0,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n";
  d8test::Check(ParseEpw(head + feb29 + recs).error != "record 1 has an invalid date or hour" && ParseEpw(head + "2000,2,29,1,60,A7A7*,1.0,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error != "record 1 has an invalid date or hour" &&
                    ParseEpw(head + "2001,2,29,1,60,A7A7*,1.0,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error == "record 1 has an invalid date or hour" && ParseEpw(head + "1900,2,29,1,60,A7A7*,1.0,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error == "record 1 has an invalid date or hour" &&
                    ParseEpw(head + "2100,2,29,1,60,A7A7*,1.0,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error == "record 1 has an invalid date or hour",
                "weather upload: 29 February needs a leap year (2004 and 2000 pass, 2001, 1900 and 2100 do not)");
  d8test::Check(ParseEpw(head + "2000,2,30,1,60,A7A7*,1.0,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error == "record 1 has an invalid date or hour" && ParseEpw(head + "2000,4,31,1,60,A7A7*,1.0,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error == "record 1 has an invalid date or hour",
                "weather upload: 30 February of a leap year and 31 April are not dates");
  d8test::Check(ParseEpw(head + recs.substr(recs.find('\n') + 1)).error == "expected 8760 hourly records, found 8759", "weather upload: 8759 records are refused with the count");
  d8test::Check(ParseEpw(good + "2001,12,31,24,60,A7A7*,1.0,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n").error == "expected 8760 hourly records, found 8761", "weather upload: 8761 records are refused with the count");
  std::string withFeb29 = head;
  for (size_t i = 0; i < 8760; ++i) {
    if (i == 24 * 59) withFeb29 += "2000,2,29,1,60,A7A7*,1.0,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n";
    else withFeb29 += "2001,1,1,1,60,A7A7*,1.0,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n";
  }
  d8test::Check(ParseEpw(withFeb29).error == "expected 8784 hourly records, found 8760", "weather upload: 8760 records containing 29 February are refused (a leap year has 8784)");
  {
    // all records cut to 22 fields (up to the wind speed) are still a valid file; empty, nan and inf fields are not numbers
    std::string cut22;
    size_t pos = 0;
    while (pos < recs.size()) {
      const size_t nl = recs.find('\n', pos);
      const std::string line = recs.substr(pos, nl - pos);
      size_t commas = 0, k = 0;
      for (; k < line.size() && commas < 22; ++k)
        if (line[k] == ',') ++commas;
      cut22 += line.substr(0, k > 0 ? k - 1 : 0) + "\n";
      pos = nl + 1;
    }
    const WeatherFile c22 = ParseEpw(head + cut22);
    d8test::Check(c22.ok && c22.records.size() == 8760 && Near(c22.records[0].windSpeed, 2.5), "weather upload: records with exactly 22 fields are accepted");
    d8test::Check(ParseEpw(head + "2001,1,1,1,60,A7A7*,,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error == "record 1 has a field that is not a number" &&
                      ParseEpw(head + "2001,1,1,1,60,A7A7*,nan,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error == "record 1 has a field that is not a number" &&
                      ParseEpw(head + "2001,1,1,1,60,A7A7*,inf,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error == "record 1 has a field that is not a number" &&
                      ParseEpw(head + "2001,1,1,1,60,A7A7*,1.0x,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error == "record 1 has a field that is not a number" &&
                      ParseEpw(head + "2001,1,1,1,60,A7A7*,   ,0.0,50,101325,0,0,300,0,0,0,0,0,0,0,180,2.5,0\n" + recs).error == "record 1 has a field that is not a number",
                  "weather upload: an empty, blank, nan, inf or partly numeric field is not a number");
  }
  std::string crlf;
  for (char ch : good) {
    if (ch == '\n') crlf += "\r\n";
    else crlf += ch;
  }
  d8test::Check(ParseEpw(crlf).ok && ParseEpw(crlf).records.size() == 8760 && Near(ParseEpw(crlf).records[8759].windSpeed, 2.5), "weather upload: Windows line endings are accepted");
  std::string spaced = head + "\n" + recs + "\n\n";
  d8test::Check(ParseEpw(spaced).ok, "weather upload: blank lines are skipped");
  std::string mixed = good;
  mixed.replace(mixed.find("\n2001,3,1,1,") + 1, 4, "1997");
  const WeatherFile mw = ParseEpw(mixed);
  d8test::Check(mw.ok && mw.records[24 * 59].year == 1997 && mw.records[24 * 59].month == 3 && mw.records[0].year == 2001, "weather upload: a typical year that mixes the years of its months is accepted");
  d8test::Check(ParseEpw(good).records[0].dryBulb == 1.0 && Near(ParseEpw(good).records[0].ghi, 100.0), "weather upload: the radiation columns 14 to 16 are read from their positions");
}

// D8-FORMA-ANALYSIS-0022 (annual incident solar radiation on a plane from the weather file, without shading by terrain, vegetation and buildings): isotropic sky,
// G = DNI cos(incidence) + DHI (1 + cos tilt)/2 + GHI albedo (1 - cos tilt)/2.  Sun az 180, el 30 on a plane facing 180 tilted 60: cos(incidence) = sin30 cos60 + cos30 sin60 = 1, so
// 500 + 100 x 0.75 + 200 x 0.2 x 0.25 = 585.  Horizontal: 500 sin30 + 100 = 350.  South wall: 500 cos30 = 433.0127 + 100 x 0.5 + 200 x 0.2 x 0.5 = 503.0127.  North wall with the
// sun in the south and a sun below the horizon get no beam.  Sun az 90, el 20 on an east wall: 500 cos20 = 469.846.  Annual sums with DNI 0 and DHI = GHI = 100 for all 8760 hours: tilt 60,
// albedo 0.2 -> 8.76 x (75 + 5) = 700.8 kWh/m2; horizontal 876; vertical with albedo 0.5 -> 8.76 x (50 + 25) = 657.  With DNI 500 only (Zurich 47.38 N, 8.57 E, +1 h) the annual beam
// on a horizontal plane is 500 x sum(max(0, sin el))/1000 with sin el = sin(lat) sin(dec) + cos(lat) cos(dec) cos(hour angle) (Cooper declination, solar time = clock + 4 (lon - 15 tz)
// minutes) within 2 %, on a south wall 500 x sum(max(0, -sin(dec) cos(lat) + cos(dec) sin(lat) cos H) for sun up) within 2 %.
D8_EXTRA_TEST(Sq13AnnualTiltedIrradiation) {
  d8test::Check(Near(TiltedIrradiance(0, 500, 0, 180, 30, 180, 60, 0.2), 500.0, 1e-9) && Near(TiltedIrradiance(200, 500, 100, 180, 30, 180, 60, 0.2), 585.0, 1e-9), "tilted irradiance: a plane facing the sun gets its full beam, 0.75 of the diffuse and 0.25 of the reflection (585)");
  d8test::Check(Near(TiltedIrradiance(0, 500, 100, 180, 30, 0, 0, 0.2), 350.0, 1e-9), "tilted irradiance: a horizontal plane gets 500 sin 30 + 100 = 350");
  d8test::Check(Near(TiltedIrradiance(200, 500, 100, 180, 30, 180, 90, 0.2), 500.0 * std::cos(30.0 * kPi / 180.0) + 50.0 + 20.0, 1e-9) && Near(TiltedIrradiance(200, 500, 100, 180, 30, 180, 90, 0.2), 503.01270189221935, 1e-9), "tilted irradiance: a south wall gets 433.01 beam, 50 diffuse and 20 reflected");
  d8test::Check(Near(TiltedIrradiance(200, 500, 100, 180, 30, 0, 90, 0.2), 70.0, 1e-9), "tilted irradiance: a north wall facing away from the sun gets only 50 + 20");
  d8test::Check(Near(TiltedIrradiance(0, 500, 0, 180, -5, 180, 60, 0.2), 0.0, 1e-12) && Near(TiltedIrradiance(0, 500, 0, 180, 0, 180, 60, 0.2), 0.0, 1e-12), "tilted irradiance: no beam when the sun is on or below the horizon");
  d8test::Check(Near(TiltedIrradiance(0, 500, 0, 90, 20, 90, 90, 0.2), 469.846310392954, 1e-9) && Near(TiltedIrradiance(0, 500, 0, 90, 20, 270, 90, 0.2), 0.0, 1e-12), "tilted irradiance: the sun in the east lights an east wall (469.85) and not a west wall");
  auto flat = [](const Hour&, double& dry, double& ghi, double& dni, double& dhi) {
    dry = 10;
    ghi = 100;
    dni = 0;
    dhi = 100;
  };
  const WeatherFile diff = ParseEpw(Year(2001, false, flat));
  d8test::Check(diff.ok && Near(AnnualTiltedIrradiation(diff, 180, 60, 0.2), 700.8, 1e-8) && Near(AnnualTiltedIrradiation(diff, 0, 0, 0.2), 876.0, 1e-8) && Near(AnnualTiltedIrradiation(diff, 90, 90, 0.5), 657.0, 1e-8), "annual irradiation: diffuse-only weather gives 700.8, 876 and 657 kWh/m2");
  auto beam = [](const Hour&, double& dry, double& ghi, double& dni, double& dhi) {
    dry = 10;
    ghi = 0;
    dni = 500;
    dhi = 0;
  };
  const WeatherFile bw = ParseEpw(Year(2001, false, beam));
  const double lat = 47.38 * kPi / 180.0, lon = 8.57;
  double refH = 0, refS = 0;
  int doy = 0;
  for (int m = 1; m <= 12; ++m)
    for (int d = 1; d <= kDays[m - 1]; ++d) {
      ++doy;
      const double dec = 23.45 * std::sin(2.0 * kPi * (284.0 + doy) / 365.0) * kPi / 180.0;
      for (int h = 1; h <= 24; ++h) {
        const double solar = (h - 0.5) + (lon - 15.0 * 1.0) / 15.0;
        const double H = 15.0 * (solar - 12.0) * kPi / 180.0;
        const double sinEl = std::sin(lat) * std::sin(dec) + std::cos(lat) * std::cos(dec) * std::cos(H);
        if (sinEl <= 0) continue;
        refH += 500.0 * sinEl;
        const double cs = -std::sin(dec) * std::cos(lat) + std::cos(dec) * std::sin(lat) * std::cos(H);
        if (cs > 0) refS += 500.0 * cs;
      }
    }
  const double annH = AnnualTiltedIrradiation(bw, 180, 0, 0.2), annS = AnnualTiltedIrradiation(bw, 180, 90, 0.2), annN = AnnualTiltedIrradiation(bw, 0, 90, 0.2), ann30 = AnnualTiltedIrradiation(bw, 180, 30, 0.2);
  // One record only: 21 June, EPW hour 12 (the hour ending at 12:00, sun taken at 11:30 standard time), DNI 500, everything else 0.  Solar time = 11.5 + (8.57 - 15)/15 = 11.0713 h, hour
  // angle -13.93 degrees, declination 23.45 sin(2 pi (284 + 172)/365) = 23.44 degrees: sin(el) = sin(lat) sin(dec) + cos(lat) cos(dec) cos(H) = 0.8958, so the horizontal beam is 0.4479 kWh/m2
  // (within 0.5 %: the sun at 12:00 or 13:00 would give 0.4551 and 0.4536, 1.6 % and 1.3 % more).
  auto oneHour = [](const Hour& h, double& dry, double& ghi, double& dni, double& dhi) {
    dry = 10;
    ghi = 0;
    dhi = 0;
    dni = (h.month == 6 && h.day == 21 && h.hour == 12) ? 500 : 0;
  };
  const WeatherFile oh = ParseEpw(Year(2001, false, oneHour));
  const double dec21 = 23.45 * std::sin(2.0 * kPi * (284.0 + 172.0) / 365.0) * kPi / 180.0;
  const double H21 = 15.0 * (11.5 + (lon - 15.0) / 15.0 - 12.0) * kPi / 180.0;
  const double sinEl21 = std::sin(lat) * std::sin(dec21) + std::cos(lat) * std::cos(dec21) * std::cos(H21);
  d8test::Check(oh.ok && Near(sinEl21, 0.8958, 1e-3) && std::fabs(AnnualTiltedIrradiation(oh, 180, 0, 0.2) - 0.5 * sinEl21) < 0.005 * 0.5 * sinEl21, "annual irradiation: a single noon record uses the sun at the middle of its hour (0.4479 kWh/m2)");
  // Missing values (9999) of any of the three radiation columns drop the record: the diffuse-only year loses one hour of 80 Wh/m2 at tilt 60, albedo 0.2.
  auto gapG = [](const Hour& h, double& dry, double& ghi, double& dni, double& dhi) {
    dry = 10;
    ghi = (h.month == 3 && h.day == 3 && h.hour == 3) ? 9999 : 100;
    dni = 0;
    dhi = 100;
  };
  auto gapN = [](const Hour& h, double& dry, double& ghi, double& dni, double& dhi) {
    dry = 10;
    ghi = 100;
    dni = (h.month == 3 && h.day == 3 && h.hour == 3) ? 9999 : 0;
    dhi = 100;
  };
  auto gapD = [](const Hour& h, double& dry, double& ghi, double& dni, double& dhi) {
    dry = 10;
    ghi = 100;
    dni = 0;
    dhi = (h.month == 3 && h.day == 3 && h.hour == 3) ? 9999 : 100;
  };
  d8test::Check(Near(AnnualTiltedIrradiation(ParseEpw(Year(2001, false, gapG)), 180, 60, 0.2), 700.72, 1e-8) && Near(AnnualTiltedIrradiation(ParseEpw(Year(2001, false, gapN)), 180, 60, 0.2), 700.72, 1e-8) &&
                    Near(AnnualTiltedIrradiation(ParseEpw(Year(2001, false, gapD)), 180, 60, 0.2), 700.72, 1e-8),
                "annual irradiation: a record with a missing global, direct or diffuse value is skipped (700.72 instead of 700.8)");
  d8test::Check(std::fabs(annH - refH / 1000.0) < 0.02 * refH / 1000.0 && refH / 1000.0 > 900.0 && refH / 1000.0 < 1050.0, "annual irradiation: the beam on a horizontal plane at 47.38 N matches the textbook solar geometry within 2 %");
  d8test::Check(std::fabs(annS - refS / 1000.0) < 0.02 * refS / 1000.0 && annS > 0.0, "annual irradiation: the beam on a south wall matches the textbook solar geometry within 2 %");
  d8test::Check(annN < 0.35 * annS && annN > 0.0 && ann30 > annH && ann30 > annS, "annual irradiation: a north wall gets a fraction of a south wall, a 30 degree south plane more than horizontal or vertical");
}

}  // namespace
