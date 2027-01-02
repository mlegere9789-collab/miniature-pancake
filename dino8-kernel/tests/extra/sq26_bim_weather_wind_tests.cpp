// SQ26 bim: hourly wind series from weather files, D8-GH-SPLITB-1607 (EPW file) and D8-GH-SPLITB-1606 (EPW and CSV, several years);
// include/dino8/kernel/sq26_bim_climate.h, src/sq26_bim_climate.cpp.
// File-format oracle: the EnergyPlus weather file format (EPW): 8 header lines, the first "LOCATION,city,state,country,source,WMO,latitude,
// longitude,time zone,elevation"; then comma separated hourly records whose 1-based fields are 1 year, 2 month, 3 day, 4 hour (1..24), 5 minute,
// 6 data source flags, 7 dry bulb ... 21 wind direction (degrees from north, 999 missing), 22 wind speed (m/s, 999 missing), then 12 more fields.
// ERA5-style components: u is the eastward and v the northward wind, so the wind blows towards (u, v); it comes from the bearing atan2(-u, -v):
// (0, -5) blows south = from north 0; (-5, 0) blows west = from east 90; (0, 5) from south 180; (5, 0) from west 270; (3, 4) speed 5, from
// 180 + atan(3/4) = 216.8699 degrees.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/sq26_bim_climate.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

std::string EpwHeader(int lines = 8) {
  const char* h[8] = {"LOCATION,Testville,ST,XYZ,Synthetic,123456,-33.5,151.25,10.0,42.5", "DESIGN CONDITIONS,0", "TYPICAL/EXTREME PERIODS,0", "GROUND TEMPERATURES,0", "HOLIDAYS/DAYLIGHT SAVING,No,0,0,0", "COMMENTS 1,none", "COMMENTS 2,none", "DATA PERIODS,1,1,Data,Sunday, 1/ 1,12/31"};
  std::string s;
  for (int i = 0; i < lines; ++i) s += std::string(h[i]) + "\n";
  return s;
}
// One record: fields 1..6 as given, 7..20 filler (values 7..20 times 10 so that a misplaced read gives a wrong number), 21 direction, 22 speed, 23..34 filler.
std::string Rec(const char* y, const char* mo, const char* d, const char* h, const char* dir, const char* spd) {
  std::string s = std::string(y) + "," + mo + "," + d + "," + h + ",60,A7A7";
  for (int k = 7; k <= 20; ++k) s += "," + std::to_string(k * 10);
  s += std::string(",") + dir + "," + spd;
  for (int k = 23; k <= 34; ++k) s += "," + std::to_string(k * 10);
  return s + "\n";
}
}  // namespace

// D8-GH-SPLITB-1607: "reading the weather file and taking the hourly wind series out of it."
// File: records (1999-01-01 hour 1, from 90, 4.5), (1999-01-01 hour 24, from 360, 0.0), (2000-02-29 hour 12, direction 999 = missing), (2000-02-29 hour 13,
// speed 999 = missing), (2000-12-31 hour 24, from 225, 12.25). Result: three hours, two missing; hours 0, 23, 23 (EPW hour N is the interval from
// N-1:00); a direction of 360 is north = 0; the years stay as written; location Testville, ST, XYZ, Synthetic, 123456, latitude -33.5, longitude 151.25,
// time zone 10, elevation 42.5. Line numbers: header lines 1..8, records on lines 9..13.
D8_EXTRA_TEST(Sq26EpwWindSeriesFromTheFile) {
  const std::string file = EpwHeader() + Rec("1999", "1", "1", "1", "90", "4.5") + Rec("1999", "1", "1", "24", "360", "0.0") + Rec("2000", "2", "29", "12", "999", "3") + Rec("2000", "2", "29", "13", "270", "999") + Rec("2000", "12", "31", "24", "225", "12.25");
  const WindSeries w = ReadEpwWind(file);
  d8test::Check(w.ok && w.hours.size() == 3 && w.missing == 2, "epw: 5 records, 3 with a wind value and 2 with a missing one");
  d8test::Check(w.location.city == "Testville" && w.location.state == "ST" && w.location.country == "XYZ" && w.location.source == "Synthetic" && w.location.wmo == "123456", "epw: city, state, country, source and WMO number of the LOCATION line");
  d8test::Check(Near(w.location.latitude, -33.5) && Near(w.location.longitude, 151.25) && Near(w.location.time_zone, 10.0) && Near(w.location.elevation, 42.5), "epw: latitude -33.5, longitude 151.25, time zone 10, elevation 42.5");
  d8test::Check(w.hours.size() == 3 && w.hours[0].year == 1999 && w.hours[0].month == 1 && w.hours[0].day == 1 && w.hours[0].hour == 0 && Near(w.hours[0].direction, 90.0) && Near(w.hours[0].speed, 4.5), "epw: the first record is 1999-01-01 hour 0, from 90, 4.5 m/s (direction is field 21, speed field 22)");
  d8test::Check(w.hours.size() == 3 && w.hours[1].hour == 23 && w.hours[1].direction == 0.0 && w.hours[1].speed == 0.0 && w.hours[1].year == 1999, "epw: hour 24 is hour index 23, a direction of 360 is north (0), a calm hour is kept");
  d8test::Check(w.hours.size() == 3 && w.hours[2].year == 2000 && w.hours[2].month == 12 && w.hours[2].day == 31 && w.hours[2].hour == 23 && Near(w.hours[2].direction, 225.0) && Near(w.hours[2].speed, 12.25), "epw: the year 2000 record keeps its date; missing records are skipped, not zero-filled");
  const std::vector<WindSample> smp = ToWindSamples(w.hours);
  d8test::Check(smp.size() == 3 && smp[0].month == 1 && smp[2].month == 12 && Near(smp[2].speed, 12.25) && Near(smp[0].direction, 90.0), "epw: samples for the wind statistics carry month, speed and direction");
  // CRLF line ends, a trailing blank line, a header-only trailing comment
  std::string crlf;
  for (char c : EpwHeader() + Rec("2001", "6", "15", "7", "180", "2.0") + "\n") {
    if (c == '\n') crlf += '\r';
    crlf += c;
  }
  const WindSeries c = ReadEpwWind(crlf);
  d8test::Check(c.ok && c.hours.size() == 1 && c.hours[0].hour == 6 && Near(c.hours[0].speed, 2.0) && Near(c.hours[0].direction, 180.0) && c.location.wmo == "123456", "epw: CRLF line ends and a blank last line are accepted");
  const WindSeries only_missing = ReadEpwWind(EpwHeader() + Rec("2001", "6", "15", "7", "999", "999"));
  d8test::Check(only_missing.ok && only_missing.hours.empty() && only_missing.missing == 1, "epw: a file whose only record is missing is valid and empty");
  // refusals: one malformed file each, the message names the line
  const WindSeries e1 = ReadEpwWind("HEADER,x\n" + EpwHeader(7));
  d8test::Check(!e1.ok && e1.error.find("line 1") != std::string::npos && e1.hours.empty(), "epw refused: the first line is not LOCATION (line 1)");
  const WindSeries e2 = ReadEpwWind(EpwHeader(7));
  d8test::Check(!e2.ok && e2.error.find("header") != std::string::npos, "epw refused: only 7 header lines (the message names the header)");
  const WindSeries e3 = ReadEpwWind(EpwHeader());
  d8test::Check(!e3.ok && !e3.error.empty() && e3.error != e2.error, "epw refused: a file without any data line");
  const std::string good = EpwHeader() + Rec("2001", "6", "15", "7", "180", "2.0");
  const WindSeries e4 = ReadEpwWind(good + "2001,6,15,8,60,A7A7,1,2,3\n");
  d8test::Check(!e4.ok && e4.error.find("line 10") != std::string::npos, "epw refused: a data line with fewer than 22 fields (line 10)");
  std::string short21 = "2001,6,15,8,60,A7A7";
  for (int k = 7; k <= 20; ++k) short21 += "," + std::to_string(k * 10);
  const WindSeries s21 = ReadEpwWind(good + short21 + ",180\n");
  const WindSeries s22 = ReadEpwWind(good + short21 + ",180,3.5\n");
  d8test::Check(!s21.ok && s21.error.find("line 10") != std::string::npos && s22.ok && s22.hours.size() == 2 && Near(s22.hours[1].speed, 3.5) && Near(s22.hours[1].direction, 180.0) && s22.hours[1].hour == 7, "epw: a record with 21 fields is refused, one with exactly 22 fields (the speed last) is read");
  const WindSeries e5 = ReadEpwWind(good + Rec("2001", "6", "15", "0", "180", "2.0"));
  const WindSeries e6 = ReadEpwWind(good + Rec("2001", "6", "15", "25", "180", "2.0"));
  d8test::Check(!e5.ok && e5.error.find("line 10") != std::string::npos && !e6.ok && e6.error.find("line 10") != std::string::npos, "epw refused: hour 0 and hour 25 (EPW hours are 1 to 24)");
  const WindSeries e7 = ReadEpwWind(good + Rec("2001", "13", "15", "7", "180", "2.0"));
  const WindSeries e8 = ReadEpwWind(good + Rec("2001", "6", "32", "7", "180", "2.0"));
  const WindSeries e9 = ReadEpwWind(good + Rec("2001", "0", "15", "7", "180", "2.0"));
  const WindSeries e9b = ReadEpwWind(good + Rec("2001", "6", "0", "7", "180", "2.0"));
  d8test::Check(!e7.ok && !e8.ok && !e9.ok && !e9b.ok, "epw refused: month 13 and 0, day 32 and 0");
  const WindSeries e10 = ReadEpwWind(good + Rec("2001", "6", "15", "7", "180", "-0.5"));
  const WindSeries e11 = ReadEpwWind(good + Rec("2001", "6", "15", "7", "180", "99.5"));
  const WindSeries e12 = ReadEpwWind(good + Rec("2001", "6", "15", "7", "361", "2.0"));
  const WindSeries e13 = ReadEpwWind(good + Rec("2001", "6", "15", "7", "-1", "2.0"));
  d8test::Check(!e10.ok && !e11.ok && !e12.ok && !e13.ok, "epw refused: speed -0.5 and 99.5, direction 361 and -1");
  d8test::Check(ReadEpwWind(good + Rec("2001", "6", "15", "7", "0", "99")).ok && ReadEpwWind(good + Rec("2001", "6", "15", "7", "360", "0")).ok && ReadEpwWind(good + Rec("2001", "6", "15", "24", "0", "0")).ok && ReadEpwWind(good + Rec("2001", "12", "31", "1", "0", "0")).ok && ReadEpwWind(good + Rec("2001", "1", "1", "1", "0", "0")).ok, "epw: speed 99, direction 360, hour 24 and the dates 1 Jan and 31 Dec are accepted");
  const WindSeries e14 = ReadEpwWind(good + Rec("2001", "6", "15", "7", "abc", "2.0"));
  const WindSeries e15 = ReadEpwWind(good + Rec("2001", "6", "15", "7", "180", "fast"));
  const WindSeries e16 = ReadEpwWind(good + Rec("x", "6", "15", "7", "180", "2.0"));
  const WindSeries e17 = ReadEpwWind(good + Rec("2001", "6", "15", "7", "180", "2.0x"));
  d8test::Check(!e14.ok && !e15.ok && !e16.ok && !e17.ok, "epw refused: a field that is not a number (direction, speed, year, speed with trailing text)");
  // padded fields: spaces around every number and around the LOCATION text are ignored
  std::string padded = EpwHeader();
  padded.replace(padded.find("Testville"), 9, "  Testville  ");
  padded.replace(padded.find("-33.5"), 5, " -33.5 ");
  std::string prec = " 2001 , 6 , 15 , 8 ,60,A7A7";
  for (int k = 7; k <= 20; ++k) prec += "," + std::to_string(k * 10);
  prec += " , 135 , 6.5 ";
  for (int k = 23; k <= 34; ++k) prec += "," + std::to_string(k * 10);
  const WindSeries pd = ReadEpwWind(padded + prec + "\n");
  d8test::Check(pd.ok && pd.hours.size() == 1 && pd.hours[0].year == 2001 && pd.hours[0].month == 6 && pd.hours[0].day == 15 && pd.hours[0].hour == 7 && Near(pd.hours[0].direction, 135.0) && Near(pd.hours[0].speed, 6.5) && pd.location.city == "Testville" && Near(pd.location.latitude, -33.5), "epw: spaces around fields and around the city name are ignored");
  const WindSeries em1 = ReadEpwWind(good + Rec("", "6", "15", "7", "180", "2.0"));
  const WindSeries em2 = ReadEpwWind(good + Rec("2001", "6", "15", "7", "", "2.0"));
  const WindSeries em3 = ReadEpwWind(good + Rec("2001", "6", "15", "7", "180", ""));
  const WindSeries em4 = ReadEpwWind(good + Rec("2001", "6", "15", "7", "180", "   "));
  d8test::Check(!em1.ok && !em2.ok && !em3.ok && !em4.ok && em1.error.find("line 10") != std::string::npos && em2.error.find("line 10") != std::string::npos && em3.error.find("line 10") != std::string::npos, "epw refused: an empty year, direction or speed field, or one with only spaces (line 10)");
  d8test::Check(e5.error.find("hour") != std::string::npos && e6.error.find("hour") != std::string::npos && e7.error.find("date") != std::string::npos && e8.error.find("date") != std::string::npos && e9.error.find("date") != std::string::npos && e9b.error.find("date") != std::string::npos, "epw refused: the messages say hour or date");
  d8test::Check(e10.error.find("speed") != std::string::npos && e11.error.find("speed") != std::string::npos && e12.error.find("direction") != std::string::npos && e13.error.find("direction") != std::string::npos && e14.error.find("numeric") != std::string::npos && e15.error.find("numeric") != std::string::npos && e16.error.find("numeric") != std::string::npos && e17.error.find("numeric") != std::string::npos, "epw refused: the messages say speed, direction or not numeric");
  std::string badloc = EpwHeader();
  badloc.replace(badloc.find("-33.5"), 5, "south");
  const WindSeries e18 = ReadEpwWind(badloc + Rec("2001", "6", "15", "7", "180", "2.0"));
  const WindSeries e19 = ReadEpwWind("LOCATION,a,b\n" + EpwHeader(7).substr(EpwHeader(7).find('\n') + 1) + Rec("2001", "6", "15", "7", "180", "2.0"));
  d8test::Check(!e18.ok && e18.error.find("line 1") != std::string::npos && !e19.ok && e19.error.find("line 1") != std::string::npos, "epw refused: a LOCATION line with a non-numeric latitude or with fewer than 10 fields");
  const WindSeries e20 = ReadEpwWind(EpwHeader() + "\n\n" + Rec("2001", "6", "15", "7", "180", "2.0"));
  d8test::Check(e20.ok && e20.hours.size() == 1, "epw: blank lines between the header and the data are skipped");
  const WindSeries e21 = ReadEpwWind("");
  d8test::Check(!e21.ok && e21.error.find("line 1") != std::string::npos, "epw refused: an empty file");
}

// D8-GH-SPLITB-1606: "importing multi-year hourly wind data from EPW and CSV files" (several years kept apart; ERA5-style u and v components).
// CSV 1 (polar, header spelled with capitals and spaces): 2019-12-31 hour 23 speed 3.0 from 350; 2020-01-01 hour 0 speed 5.0 from -10 (= 350);
// 2020-01-01 hour 1 empty speed (missing); 2020-01-01 hour 2 NaN direction (missing); 2021-07-04 hour 12 speed 0 from 720 (= 0).
// CSV 2 (components, extra column and v before u): rows (u, v) = (0,-5) from 0, (-5,0) from 90, (0,5) from 180, (5,0) from 270, (3,4) speed 5 from
// 216.8699, (0,0) speed 0 from 0, (-3,-4) speed 5 from 36.8699.
D8_EXTRA_TEST(Sq26WindCsvMultiYearAndComponents) {
  const std::string polar = "Year, Month ,Day,HOUR,Speed,Direction\n2019,12,31,23,3.0,350\n2020,1,1,0,5.0,-10\n2020,1,1,1,,45\n2020,1,1,2,4.0,NaN\n2021,7,4,12,0,720\n\n";
  const WindSeries p = ReadWindCsv(polar);
  d8test::Check(p.ok && p.hours.size() == 3 && p.missing == 2, "csv polar: 5 rows, 3 valid and 2 missing (empty speed, NaN direction)");
  d8test::Check(p.hours.size() == 3 && p.hours[0].year == 2019 && p.hours[0].month == 12 && p.hours[0].day == 31 && p.hours[0].hour == 23 && Near(p.hours[0].speed, 3.0) && Near(p.hours[0].direction, 350.0), "csv polar: the 2019 row keeps its year, date and hour (0..23)");
  d8test::Check(p.hours.size() == 3 && p.hours[1].year == 2020 && p.hours[1].hour == 0 && Near(p.hours[1].speed, 5.0) && Near(p.hours[1].direction, 350.0), "csv polar: the direction -10 is the bearing 350");
  d8test::Check(p.hours.size() == 3 && p.hours[2].year == 2021 && p.hours[2].month == 7 && p.hours[2].hour == 12 && p.hours[2].speed == 0.0 && Near(p.hours[2].direction, 0.0), "csv polar: the direction 720 is 0, a speed of 0 is kept");
  const std::string comp = "v,note,year,month,day,hour,u\n-5,a,2022,3,1,0,0\n0,b,2022,3,1,1,-5\n5,c,2022,3,1,2,0\n0,d,2022,3,1,3,5\n4,e,2022,3,1,4,3\n0,f,2022,3,1,5,0\n-4,g,2022,3,1,6,-3\n";
  const WindSeries c = ReadWindCsv(comp);
  const double want_dir[7] = {0.0, 90.0, 180.0, 270.0, 216.86989764584402, 0.0, 36.86989764584402};
  const double want_spd[7] = {5.0, 5.0, 5.0, 5.0, 5.0, 0.0, 5.0};
  bool ok = c.ok && c.hours.size() == 7 && c.missing == 0;
  for (int i = 0; ok && i < 7; ++i) ok = Near(c.hours[i].speed, want_spd[i]) && Near(c.hours[i].direction, want_dir[i], 1e-8) && c.hours[i].hour == i && c.hours[i].year == 2022;
  d8test::Check(ok, "csv components: speed sqrt(u^2 + v^2) and the bearing the wind comes from: 0, 90, 180, 270, 216.87, calm 0, 36.87 (columns found by name)");
  d8test::Check(ReadWindCsv("year,month,day,hour,u,v\n2020,1,1,0,,\n2020,1,1,1,1,\n2020,1,1,2,nan,2\n2020,1,1,3,3,4\n").missing == 3, "csv components: an empty or NaN component makes the row missing");
  const std::vector<WindSample> smp = ToWindSamples(p.hours);
  d8test::Check(smp.size() == 3 && smp[0].month == 12 && smp[1].month == 1 && smp[2].month == 7 && Near(smp[1].direction, 350.0), "csv: samples for the wind statistics carry the month, speed and direction");
  // polar columns win over components when both exist; speed must not be negative
  const WindSeries both = ReadWindCsv("year,month,day,hour,speed,direction,u,v\n2020,1,1,0,2,100,9,9\n");
  d8test::Check(both.ok && both.hours.size() == 1 && Near(both.hours[0].speed, 2.0) && Near(both.hours[0].direction, 100.0), "csv: with both speed/direction and u/v present, speed and direction are used");
  // refusals
  const std::string head = "year,month,day,hour,speed,direction\n";
  const WindSeries r1 = ReadWindCsv("");
  const WindSeries r2 = ReadWindCsv("year,month,day,speed,direction\n2020,1,1,3,4\n");
  const WindSeries r3 = ReadWindCsv("year,month,day,hour,speed\n2020,1,1,0,3\n");
  const WindSeries r4 = ReadWindCsv("year,month,day,hour,u\n2020,1,1,0,3\n");
  d8test::Check(!r1.ok && !r2.ok && !r3.ok && !r4.ok && !r1.error.empty() && !r2.error.empty() && !r3.error.empty(), "csv refused: an empty file, a missing hour column, speed without direction, u without v");
  d8test::Check(r1.error == "line 1: empty file" && r2.error == "line 1: the header lacks year, month, day or hour" && r3.error == "line 1: the header needs speed and direction, or u and v" && r4.error == r3.error, "csv refused: the exact messages of the empty file and the header errors");
  const WindSeries r5 = ReadWindCsv(head + "2020,1,1,0,3.0,10\n2020,1,1,1,3.0\n");
  d8test::Check(!r5.ok && r5.error == "line 3: too few fields" && r5.hours.empty(), "csv refused: a row with too few fields (line 3)");
  const WindSeries r6 = ReadWindCsv(head + "2020,13,1,0,3.0,10\n");
  const WindSeries r7 = ReadWindCsv(head + "2020,1,0,0,3.0,10\n");
  const WindSeries r8 = ReadWindCsv(head + "2020,1,1,24,3.0,10\n");
  const WindSeries r9 = ReadWindCsv(head + "2020,1,1,-1,3.0,10\n");
  d8test::Check(!r6.ok && !r7.ok && !r8.ok && !r9.ok && r6.error == "line 2: the date is out of range" && r7.error == r6.error && r8.error == "line 2: the hour must be 0 to 23" && r9.error == r8.error, "csv refused: month 13, day 0, hour 24 and hour -1 (the messages say date or hour and name line 2)");
  d8test::Check(ReadWindCsv(head + "2020,12,31,23,3.0,10\n").ok && ReadWindCsv(head + "2020,1,1,0,0,0\n").ok, "csv: 31 December hour 23 and 1 January hour 0 are accepted");
  const WindSeries r10 = ReadWindCsv(head + "2020,1,1,0,-2.0,10\n");
  const WindSeries r11 = ReadWindCsv(head + "2020,1,1,0,fast,10\n");
  const WindSeries r12 = ReadWindCsv(head + "20x0,1,1,0,2.0,10\n");
  d8test::Check(!r10.ok && !r11.ok && !r12.ok && r10.error != r11.error && r10.error == "line 2: the wind speed is negative" && r11.error == "line 2: the wind value is not numeric" && r12.error == "line 2: the date or hour is not numeric", "csv refused: a negative speed, a non-numeric speed, a non-numeric year");
  const WindSeries pad = ReadWindCsv(" year , month ,day,hour , speed , direction \n  2020 , 3 , 4 , 5 ,  7.5 , 270 \n");
  d8test::Check(pad.ok && pad.hours.size() == 1 && pad.hours[0].year == 2020 && pad.hours[0].month == 3 && pad.hours[0].day == 4 && pad.hours[0].hour == 5 && Near(pad.hours[0].speed, 7.5) && Near(pad.hours[0].direction, 270.0), "csv: spaces around header names and values are ignored");
  const WindSeries emp = ReadWindCsv(head + ",1,1,0,3.0,10\n");
  d8test::Check(!emp.ok && emp.error.find("numeric") != std::string::npos, "csv refused: an empty year field");
  const WindSeries r13 = ReadWindCsv("year,month,day,hour,speed,direction\n2020,1,1,0,3.0,10");
  d8test::Check(r13.ok && r13.hours.size() == 1, "csv: the last line needs no line end");
}
