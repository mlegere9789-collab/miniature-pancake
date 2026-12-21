// Squad "flow", wave 15: the calendar components Deconstruct Date and Date Range. Each test builds a real Flow graph, solves it headlessly,
// saves it to .dflow text and reloads it. Expected values come from published calendar facts (the Gregorian leap rule, known weekdays)
// and from a separate calendar written in this file (Sakamoto's weekday formula, a day-by-day walk), never from the node.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cstdio>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

// ---- the reference calendar (proleptic Gregorian) -------------------------------------------------------------------
bool RefLeap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }
int RefMonthDays(int y, int m) {
  static const int len[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return (m == 2 && RefLeap(y)) ? 29 : len[m - 1];
}
// Sakamoto's weekday formula: 0 = Sunday ... 6 = Saturday; returned as ISO 1 = Monday ... 7 = Sunday.
int RefWeekday(int y, int m, int d) {
  static const int t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (m < 3) y -= 1;
  const int dow = (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
  return dow == 0 ? 7 : dow;
}
int RefDayOfYear(int y, int m, int d) {
  int n = d;
  for (int i = 1; i < m; ++i) n += RefMonthDays(y, i);
  return n;
}
struct Ymd { int y, m, d; };
Ymd RefNext(Ymd a) {
  if (a.d < RefMonthDays(a.y, a.m)) return {a.y, a.m, a.d + 1};
  if (a.m < 12) return {a.y, a.m + 1, 1};
  return {a.y + 1, 1, 1};
}
std::string Iso(Ymd a) {
  char b[24];
  std::snprintf(b, sizeof b, "%04d-%02d-%02dT00:00:00", a.y, a.m, a.d);
  return b;
}
std::string Day(Ymd a) {
  char b[24];
  std::snprintf(b, sizeof b, "%04d-%02d-%02d", a.y, a.m, a.d);
  return b;
}
bool Flagged(Rig& r) { return !r.node->error.empty() && r.Out(0).ItemCount() == 0; }
long long IntOut(Rig& r, int port) {
  const Value v = r.Item(port);
  return v.kind == Kind::Integer ? static_cast<long long>(v.num) : -999999999LL;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0054 Deconstruct Date: a date taken apart into year, month, day, hour, minute, second, weekday and day of the year.
// Clauses: (1) year, month, day, hour, minute, second are the fields of the ISO text (with and without the time part; no time part is 00:00:00);
// (2) Weekday counts 1 (Monday) to 7 (Sunday): known facts 1970-01-01 Thursday 4, 2000-01-01 Saturday 6, 2024-02-29 Thursday 4, 1900-01-01 Monday 1, 0001-01-01 Monday 1, 9999-12-31 Friday 5, 2023-12-31 Sunday 7,
// and every day of 11 chosen years against Sakamoto's formula; (3) Day of Year counts from 1 and is 366 on 31 December of a leap year (2024, 2000, 1600), 365 otherwise (2023, 1900, 2100), every day of the chosen years against a month-length sum;
// (4) 29 February exists in 2024, 2000, 1600, 4, but not in 2023, 1900, 2100, 100; (5) bad text is flagged with no output: month 0 and 13, day 0 and 32, 30 February, hour 24, minute 60, second 60, year 0, wrong separators, wrong lengths, letters, empty text, a time zone suffix;
// (6) nothing connected is 1970-01-01 (Thursday, day 1); (7) a list of dates gives lists in order; (8) .dflow save.
D8_EXTRA_TEST(Sq15FlowDeconstructDateGivesFieldsWeekdayAndDayOfYear) {
  Chk(InPalette("Deconstruct Date", "Maths", "Time"), "Deconstruct Date is in the palette under Maths > Time");
  Chk(Palette("Deconstruct Date") && PortSignature(Palette("Deconstruct Date")->inputs) == "Date:Text:item" && PortSignature(Palette("Deconstruct Date")->outputs) == "Year:Integer:item, Month:Integer:item, Day:Integer:item, Hour:Integer:item, Minute:Integer:item, Second:Integer:item, Weekday:Integer:item, Day of Year:Integer:item", "Deconstruct Date: the ports, in order, with their kinds");
  {
    const NodeDef* d = Palette("Deconstruct Date");
    Chk(d && PortSignature(d->outputs).find("Weekday") != std::string::npos && d->description.size() > 100, "Deconstruct Date carries a description and a Weekday output");
  }
  // (1) the fields, with distinct digits in every place
  struct Case { const char* text; long long y, mo, d, h, mi, s, wd, doy; };
  const Case cases[] = {
      {"2024-07-15T21:43:57", 2024, 7, 15, 21, 43, 57, 1, 197},   // 31+29+31+30+31+30 = 182, +15 = 197; a Monday
      {"2024-07-15", 2024, 7, 15, 0, 0, 0, 1, 197},
      {"1970-01-01", 1970, 1, 1, 0, 0, 0, 4, 1},
      {"2000-01-01", 2000, 1, 1, 0, 0, 0, 6, 1},
      {"2024-02-29", 2024, 2, 29, 0, 0, 0, 4, 60},
      {"1900-01-01", 1900, 1, 1, 0, 0, 0, 1, 1},
      {"0001-01-01", 1, 1, 1, 0, 0, 0, 1, 1},
      {"9999-12-31", 9999, 12, 31, 0, 0, 0, 5, 365},
      {"2023-12-31T23:59:59", 2023, 12, 31, 23, 59, 59, 7, 365},
      {"2024-12-31", 2024, 12, 31, 0, 0, 0, 2, 366},
      {"2000-12-31", 2000, 12, 31, 0, 0, 0, 7, 366},
      {"1900-12-31", 1900, 12, 31, 0, 0, 0, 1, 365},
      {"2100-12-31", 2100, 12, 31, 0, 0, 0, 5, 365},
      {"1600-12-31", 1600, 12, 31, 0, 0, 0, 7, 366},
      {"2023-03-01", 2023, 3, 1, 0, 0, 0, 3, 60},
      {"1999-09-09T09:09:09", 1999, 9, 9, 9, 9, 9, 4, 252},
      {"2001-02-03T04:05:06", 2001, 2, 3, 4, 5, 6, 6, 34},
  };
  for (const Case& c : cases) {
    Rig r("Deconstruct Date");
    if (!r.node) { Chk(false, "Deconstruct Date can be added to a graph"); return; }
    r.Set(0, T(c.text));
    BothWays(r, std::string("Deconstruct Date ") + c.text, [&](Rig& x, const std::string& what) {
      const long long got[8] = {IntOut(x, 0), IntOut(x, 1), IntOut(x, 2), IntOut(x, 3), IntOut(x, 4), IntOut(x, 5), IntOut(x, 6), IntOut(x, 7)};
      const long long want[8] = {c.y, c.mo, c.d, c.h, c.mi, c.s, c.wd, c.doy};
      const char* names[8] = {"year", "month", "day", "hour", "minute", "second", "weekday", "day of year"};
      for (int i = 0; i < 8; ++i) Chk(got[i] == want[i], what + ": " + names[i] + " " + std::to_string(want[i]) + " (got " + std::to_string(got[i]) + ")");
    });
  }
  // (2)(3) every day of 11 years against the reference calendar, as one list
  {
    const int years[] = {1, 4, 100, 400, 1600, 1900, 1999, 2000, 2024, 2100, 9999};
    std::vector<Value> texts;
    std::vector<Ymd> days;
    for (int y : years)
      for (Ymd a{y, 1, 1}; a.y == y; a = RefNext(a)) { texts.push_back(T(Iso(a))); days.push_back(a); }
    Rig r("Deconstruct Date");
    r.FeedList(0, texts);
    r.Solve();
    int bad = 0;
    std::string first;
    const std::vector<Value> ys = r.Items(0), ms = r.Items(1), ds = r.Items(2), ws = r.Items(6), ns = r.Items(7);
    for (size_t i = 0; i < days.size() && i < ys.size() && i < ms.size() && i < ds.size() && i < ws.size() && i < ns.size(); ++i) {
      const Ymd a = days[i];
      const bool ok = ys[i].num == a.y && ms[i].num == a.m && ds[i].num == a.d && ws[i].num == RefWeekday(a.y, a.m, a.d) && ns[i].num == RefDayOfYear(a.y, a.m, a.d);
      if (!ok && ++bad == 1) first = Day(a);
    }
    Chk(ys.size() == days.size() && ns.size() == days.size(), "a list of " + std::to_string(days.size()) + " dates gives lists of the same length");
    Chk(bad == 0, "every day of the 11 chosen years agrees with the reference calendar (" + std::to_string(bad) + " differ, first " + first + ")");
  }
  // (4) 29 February
  {
    const char* leap[] = {"2024-02-29", "2000-02-29", "1600-02-29", "0004-02-29"};
    const char* flat[] = {"2023-02-29", "1900-02-29", "2100-02-29", "0100-02-29"};
    for (const char* t : leap) { Rig r("Deconstruct Date"); r.Set(0, T(t)); r.Solve(); Chk(r.node->error.empty() && IntOut(r, 2) == 29 && IntOut(r, 7) == 60, std::string(t) + " exists and is day 60 of its year"); }
    for (const char* t : flat) { Rig r("Deconstruct Date"); r.Set(0, T(t)); r.Solve(); Chk(Flagged(r), std::string(t) + " does not exist: flagged, no output"); }
  }
  // (5) bad text
  {
    const char* bad[] = {"2024-00-10", "2024-13-10", "2024-01-00", "2024-01-32", "2024-04-31", "2024-02-30", "2024-06-15T24:00:00", "2024-06-15T12:60:00", "2024-06-15T12:00:60", "0000-01-01",
                         "2024/01/10", "2024-01-10 10:00:00", "2024-1-10", "24-01-10", "2024-01-10T10:00", "2024-01-1a", "abcd-01-10", "", "2024-01-10Z", "2024-01-10T10:00:00Z", "2024-01-10T1:00:00", "+024-01-10",
                         "2024-01-10T10-00-00", "2024-01-10t10:00:00", "2024-01-10T10:00:0x"};
    for (const char* t : bad) {
      Rig r("Deconstruct Date");
      r.Set(0, T(t));
      r.Solve();
      Chk(Flagged(r), std::string("the text \"") + t + "\" is not a date: flagged, no output");
    }
  }
  // (6) default
  {
    Rig r("Deconstruct Date");
    r.Solve();
    Chk(IntOut(r, 0) == 1970 && IntOut(r, 1) == 1 && IntOut(r, 2) == 1 && IntOut(r, 6) == 4 && IntOut(r, 7) == 1, "nothing connected: 1970-01-01, a Thursday, day 1");
  }
  // (7) the last day of every month in a leap year and a common year (day of year = cumulative month lengths)
  {
    const long long cum_leap[12] = {31, 60, 91, 121, 152, 182, 213, 244, 274, 305, 335, 366};
    for (int m = 1; m <= 12; ++m) {
      char t[24];
      Rig a("Deconstruct Date");
      std::snprintf(t, sizeof t, "2024-%02d-%02d", m, RefMonthDays(2024, m));
      a.Set(0, T(t));
      a.Solve();
      Chk(IntOut(a, 7) == cum_leap[m - 1], std::string(t) + ": day of year " + std::to_string(cum_leap[m - 1]));
      Rig b("Deconstruct Date");
      std::snprintf(t, sizeof t, "2023-%02d-%02d", m, RefMonthDays(2023, m));
      b.Set(0, T(t));
      b.Solve();
      Chk(IntOut(b, 7) == cum_leap[m - 1] - (m >= 2 ? 1 : 0), std::string(t) + ": day of year one less than in 2024 from February on");
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0056 Date Range: the dates from Start to End, one every Step days, ends included when the step lands on them.
// Clauses: (1) Start .. End with step 1 counts the days inclusively: 2024-02-27..2024-03-02 is 5 dates (27, 28, 29 February, 1, 2 March), the same in 2023 is 4, 1900 is 4, 2000 is 5, a single day (Start = End) is 1, across a year end 2023-12-30..2024-01-02 is 4;
// (2) Step n gives Start, Start + n days ...: 2024-01-01..2024-02-05 step 7 is 6 dates ending on 02-05, End 02-04 gives 5, step 2 over 01-01..01-10 gives 1,3,5,7,9;
// (3) the time of day of Start is kept and compared with End: 2024-03-09T13:30:00 to 03-12T13:30:00 is 4 dates, to 13:29:59 is 3; (4) the long ranges against a day-by-day walk: 1970-01-01..2024-12-31 (20089 days) and 2000 (366) and 2001 (365), step 3 over 2000;
// (5) End before Start gives no dates, Count 0 and a warning, no error; (6) Step 0, -1, 1.5, 4000001 and a bad date (16 kinds, 29 February of 2023, 1900 and 2100 among them) are flagged with no output, Step 4000000 and 29 February of 2024, 2000, 1600 and 4 typed as Start or End are fine; the default Step is 1; (7) at most 100000 dates: exactly 100000 is fine, 100001 is flagged;
// (8) Count is the number of dates; the dates are YYYY-MM-DDThh:mm:ss text; (9) .dflow save.
D8_EXTRA_TEST(Sq15FlowDateRangeCountsInclusivelyByStep) {
  Chk(InPalette("Date Range", "Maths", "Time"), "Date Range is in the palette under Maths > Time");
  Chk(Palette("Date Range") && PortSignature(Palette("Date Range")->inputs) == "Start:Text:item, End:Text:item, Step:Integer:item" && PortSignature(Palette("Date Range")->outputs) == "Dates:Text:item, Count:Integer:item", "Date Range: the ports, in order, with their kinds");
  Chk(Palette("Date Range") && Palette("Date Range")->description.size() > 100, "Date Range carries a description in the palette");
  struct Case { const char* name; const char* a; const char* b; long long step; std::vector<std::string> want; };
  const std::vector<Case> cases = {
      {"leap Feb", "2024-02-27", "2024-03-02", 1, {"2024-02-27T00:00:00", "2024-02-28T00:00:00", "2024-02-29T00:00:00", "2024-03-01T00:00:00", "2024-03-02T00:00:00"}},
      {"common Feb", "2023-02-27", "2023-03-02", 1, {"2023-02-27T00:00:00", "2023-02-28T00:00:00", "2023-03-01T00:00:00", "2023-03-02T00:00:00"}},
      {"1900 has no 29 Feb", "1900-02-27", "1900-03-02", 1, {"1900-02-27T00:00:00", "1900-02-28T00:00:00", "1900-03-01T00:00:00", "1900-03-02T00:00:00"}},
      {"2000 has 29 Feb", "2000-02-27", "2000-03-02", 1, {"2000-02-27T00:00:00", "2000-02-28T00:00:00", "2000-02-29T00:00:00", "2000-03-01T00:00:00", "2000-03-02T00:00:00"}},
      {"single day", "2024-05-05", "2024-05-05", 1, {"2024-05-05T00:00:00"}},
      {"year end", "2023-12-30", "2024-01-02", 1, {"2023-12-30T00:00:00", "2023-12-31T00:00:00", "2024-01-01T00:00:00", "2024-01-02T00:00:00"}},
      {"step 7 lands on End", "2024-01-01", "2024-02-05", 7, {"2024-01-01T00:00:00", "2024-01-08T00:00:00", "2024-01-15T00:00:00", "2024-01-22T00:00:00", "2024-01-29T00:00:00", "2024-02-05T00:00:00"}},
      {"step 7 stops short", "2024-01-01", "2024-02-04", 7, {"2024-01-01T00:00:00", "2024-01-08T00:00:00", "2024-01-15T00:00:00", "2024-01-22T00:00:00", "2024-01-29T00:00:00"}},
      {"step 2", "2024-01-01", "2024-01-10", 2, {"2024-01-01T00:00:00", "2024-01-03T00:00:00", "2024-01-05T00:00:00", "2024-01-07T00:00:00", "2024-01-09T00:00:00"}},
      {"step larger than the range", "2024-01-01", "2024-01-05", 30, {"2024-01-01T00:00:00"}},
      {"time kept, 4 dates", "2024-03-09T13:30:00", "2024-03-12T13:30:00", 1, {"2024-03-09T13:30:00", "2024-03-10T13:30:00", "2024-03-11T13:30:00", "2024-03-12T13:30:00"}},
      {"time kept, End one second short", "2024-03-09T13:30:00", "2024-03-12T13:29:59", 1, {"2024-03-09T13:30:00", "2024-03-10T13:30:00", "2024-03-11T13:30:00"}},
      {"end of month roll", "2024-01-30T23:59:59", "2024-03-01T23:59:59", 15, {"2024-01-30T23:59:59", "2024-02-14T23:59:59", "2024-02-29T23:59:59"}},
  };
  for (const Case& c : cases) {
    Rig r("Date Range");
    if (!r.node) { Chk(false, "Date Range can be added to a graph"); return; }
    r.Set(0, T(c.a));
    r.Set(1, T(c.b));
    r.Set(2, I(c.step));
    BothWays(r, std::string("Date Range ") + c.name, [&](Rig& x, const std::string& what) {
      const std::vector<std::string> got = x.Texts(0);
      Chk(got == c.want, what + ": the dates (got " + std::to_string(got.size()) + ", want " + std::to_string(c.want.size()) + (got.empty() ? "" : ", first " + got.front() + ", last " + got.back()) + ")");
      Chk(IntOut(x, 1) == static_cast<long long>(c.want.size()), what + ": Count " + std::to_string(c.want.size()));
      Chk(x.Item(1).kind == Kind::Integer, what + ": Count is a whole number");
      Chk(x.node->error.empty(), what + ": no error");
    });
  }
  // default Step
  {
    Rig r("Date Range");
    r.Set(0, T("2024-02-28"));
    r.Set(1, T("2024-03-01"));
    r.Solve();
    Chk(r.Texts(0) == std::vector<std::string>({"2024-02-28T00:00:00", "2024-02-29T00:00:00", "2024-03-01T00:00:00"}), "the default Step is 1 day");
    Rig n("Date Range");
    n.Solve();
    Chk(n.Texts(0) == std::vector<std::string>({"1970-01-01T00:00:00", "1970-01-02T00:00:00"}) && IntOut(n, 1) == 2, "nothing typed: 1970-01-01 to 1970-01-02, two dates");
  }
  // (4) long ranges against a day-by-day walk
  {
    struct Long { Ymd a, b; int step; };
    const Long longs[] = {{{1970, 1, 1}, {2024, 12, 31}, 1}, {{2000, 1, 1}, {2000, 12, 31}, 1}, {{2001, 1, 1}, {2001, 12, 31}, 1}, {{2000, 1, 1}, {2000, 12, 31}, 3}, {{1999, 12, 31}, {2001, 1, 1}, 1}};
    for (const Long& L : longs) {
      std::vector<std::string> want;
      int k = 0;
      for (Ymd a = L.a;; a = RefNext(a), ++k) {
        if (k % L.step == 0) want.push_back(Iso(a));
        if (a.y == L.b.y && a.m == L.b.m && a.d == L.b.d) break;
      }
      Rig r("Date Range");
      r.Set(0, T(Day(L.a)));
      r.Set(1, T(Day(L.b)));
      r.Set(2, I(L.step));
      r.Solve();
      const std::vector<std::string> got = r.Texts(0);
      Chk(got == want, "range " + Day(L.a) + " .. " + Day(L.b) + " step " + std::to_string(L.step) + " is " + std::to_string(want.size()) + " dates (got " + std::to_string(got.size()) + ")");
      Chk(IntOut(r, 1) == static_cast<long long>(want.size()), "its Count is " + std::to_string(want.size()));
    }
  }
  // (5) End before Start
  {
    Rig r("Date Range");
    r.Set(0, T("2024-03-02"));
    r.Set(1, T("2024-03-01"));
    r.Solve();
    Chk(r.Items(0).empty() && IntOut(r, 1) == 0 && r.node->error.empty() && !r.node->warning.empty(), "End before Start: no dates, Count 0, a warning and no error");
    Rig s("Date Range");
    s.Set(0, T("2024-03-01T00:00:01"));
    s.Set(1, T("2024-03-01"));
    s.Solve();
    Chk(s.Items(0).empty() && IntOut(s, 1) == 0, "End one second before Start: no dates");
  }
  // (6) bad Step and bad dates
  {
    const double steps[] = {0, -1, 1.5, 0.5, -7};
    for (double st : steps) {
      Rig r("Date Range");
      r.Set(0, T("2024-01-01"));
      r.Set(1, T("2024-01-10"));
      r.Set(2, N(st));
      r.Solve();
      Chk(Flagged(r), "Step " + std::to_string(st) + " is flagged, no dates");
    }
    const char* bad[] = {"2024-02-30", "x", "", "2024-01-01T25:00:00", "0000-01-01", "2024-13-01", "2024-00-10", "2024-01-00", "2024-04-31", "2024-01-01T12:60:00", "2024-01-01T12:00:60", "2023-02-29", "1900-02-29", "2100-02-29",
                         "2024/01/01", "2024-01-01 10:00:00"};
    for (const char* b : bad) {
      Rig s("Date Range");
      s.Set(0, T(b));
      s.Set(1, T("2024-03-01"));
      s.Solve();
      Chk(Flagged(s) && s.node->error.find("Start and End must be dates") != std::string::npos, std::string("a bad Start \"") + b + "\" is flagged as a bad date");
      Rig e("Date Range");
      e.Set(0, T("2024-01-01"));
      e.Set(1, T(b));
      e.Solve();
      Chk(Flagged(e) && e.node->error.find("Start and End must be dates") != std::string::npos, std::string("a bad End \"") + b + "\" is flagged as a bad date");
    }
    // 29 February typed as Start or End exists in leap years only
    const char* leap[] = {"2024-02-29", "2000-02-29", "1600-02-29", "0004-02-29"};
    for (const char* t : leap) {
      Rig s("Date Range");
      s.Set(0, T(t)); s.Set(1, T("9999-12-31")); s.Set(2, I(4000000));
      s.Solve();
      Chk(s.node->error.empty() && IntOut(s, 1) == 1 && s.Texts(0).size() == 1 && s.Texts(0)[0] == std::string(t) + "T00:00:00", std::string(t) + " typed as Start exists: one date");
      Rig e("Date Range");
      e.Set(0, T("0001-01-01")); e.Set(1, T(t)); e.Set(2, I(4000000));
      e.Solve();
      Chk(e.node->error.empty() && IntOut(e, 1) == 1, std::string(t) + " typed as End exists");
    }
    // the largest Step is 4000000 days
    {
      Rig ok("Date Range");
      ok.Set(0, T("2024-01-01")); ok.Set(1, T("2024-01-02")); ok.Set(2, I(4000000));
      ok.Solve();
      Chk(ok.node->error.empty() && IntOut(ok, 1) == 1, "Step 4000000 is allowed");
      Rig no("Date Range");
      no.Set(0, T("2024-01-01")); no.Set(1, T("2024-01-02")); no.Set(2, I(4000001));
      no.Solve();
      Chk(Flagged(no), "Step 4000001 is flagged");
    }
  }
  // (7) the limit of 100000 dates
  {
    Ymd a{2000, 1, 1}, last = a;
    for (int i = 1; i < 100000; ++i) last = RefNext(last);   // the 100000th date
    Ymd over = RefNext(last);
    Rig ok("Date Range");
    ok.Set(0, T(Day(a)));
    ok.Set(1, T(Day(last)));
    ok.Solve();
    Chk(ok.node->error.empty() && IntOut(ok, 1) == 100000 && ok.Items(0).size() == 100000 && ok.Texts(0).back() == Iso(last), "exactly 100000 dates is allowed, ending on " + Day(last));
    Rig no("Date Range");
    no.Set(0, T(Day(a)));
    no.Set(1, T(Day(over)));
    no.Solve();
    Chk(Flagged(no), "100001 dates is flagged, no output");
    Rig st("Date Range");
    st.Set(0, T(Day(a)));
    st.Set(1, T(Day(over)));
    st.Set(2, I(2));
    st.Solve();
    Chk(st.node->error.empty() && IntOut(st, 1) == 50001, "the same range with Step 2 is 50001 dates");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
