// Squad "flow", wave 13: text utilities (Find in String, Slice String) and the date and time components (Construct Date,
// Construct Time, Interpolate Date, Date). One test per Register row. Each builds a real Flow graph around the component, solves it
// headlessly, saves it to .dflow text, reloads and solves again. Expected values are hand-worked tables (counted characters,
// slices counted by hand) and, for dates, Python's datetime module (a third-party library: date.toordinal, datetime arithmetic)
// evaluated at the listed inputs. Nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

// Each component documents itself: the palette entry carries a description of what it does and which corners it settles.
bool Documented(const std::string& type) {
  const NodeDef* d = Palette(type);
  return d && d->description.size() > 60;
}

// Days since 1970-01-01 of a Gregorian date by the integer formula of Fliegel and Van Flandern (1968) for the Julian day number, JDN(1970-01-01) = 2440588.
long long RefDays(long long Y, long long M, long long D) {
  const long long t = (M - 14) / 12;
  const long long jdn = (1461 * (Y + 4800 + t)) / 4 + (367 * (M - 2 - 12 * t)) / 12 - (3 * ((Y + 4900 + t) / 100)) / 4 + D - 32075;
  return jdn - 2440588;
}
bool RefLeap(long long y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }
int RefMonthLength(long long y, int m) { static const int dm[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; return m == 2 && RefLeap(y) ? 29 : dm[m - 1]; }

std::string Show(const std::vector<std::string>& v) {
  std::string s = "[";
  for (size_t i = 0; i < v.size(); ++i) s += (i ? "|" : "") + v[i];
  return s + "]";
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0430 Find in String: locate text in a string.
// Clauses: (1) First Found is the index, counted in characters (Unicode code points) from 0, of the first occurrence of Search, -1 when there is none;
// (2) Count is the number of non-overlapping occurrences found left to right; (3) case sensitive; (4) an empty Search gives -1 and 0, an empty String with a non-empty Search gives -1 and 0;
// (5) the outputs are integers; (6) a list of strings gives a pair of values for each; (7) the values survive the .dflow save.
// Oracle (counted by hand): "hello world" / "o": first 4, count 2 (positions 4 and 7); "aaaa" / "aa": 0 and 2 (positions 0 and 2, not 1);
// "aaa" / "aa": 0 and 1; "abcabc" / "bc": 1 and 2; "xxab" / "ab": 2, 1; "abc" / "abc": 0, 1; "ab" / "abc": -1, 0; "Hello" / "h": -1, 0 (case);
// CJK "nihongo ni hon" (3-byte characters): U+65E5 U+672C U+8A9E U+65E5 U+672C searching U+672C: first 1 (byte offset 3), count 2;
// "a" e-acute euro "b" (1+2+3+1 bytes) searching "b": first 3 (byte offset 6); e-acute e-acute searching e-acute: 0 and 2; "abab" / "aba": 0 and 1 (the second a is already used).
D8_EXTRA_TEST(Sq13FlowFindInStringLocatesAndCounts) {
  Chk(InPalette("Find in String", "Blender Geometry", "Text"), "Find in String is in the palette under Blender Geometry > Text");
  Chk(Documented("Find in String"), "Find in String carries a description in the palette");
  const std::string kEacute = "\xC3\xA9", kEuro = "\xE2\x82\xAC", kNi = "\xE6\x97\xA5", kHon = "\xE6\x9C\xAC", kGo = "\xE8\xAA\x9E";
  struct Row { std::string s, q; long long first, count; };
  const std::vector<Row> rows = {
      {"hello world", "o", 4, 2},
      {"aaaa", "aa", 0, 2},
      {"aaa", "aa", 0, 1},
      {"abcabc", "bc", 1, 2},
      {"xxab", "ab", 2, 1},
      {"abc", "abc", 0, 1},
      {"ab", "abc", -1, 0},
      {"Hello", "h", -1, 0},
      {"Hello", "H", 0, 1},
      {kNi + kHon + kGo + kNi + kHon, kHon, 1, 2},
      {"a" + kEacute + kEuro + "b", "b", 3, 1},
      {kEacute + kEacute, kEacute, 0, 2},
      {"abab", "aba", 0, 1},
      {"", "a", -1, 0},
      {"abc", "", -1, 0},
      {"", "", -1, 0},
      {"banana", "ana", 1, 1},
      {"banana", "a", 1, 3},
      {"mississippi", "ss", 2, 2},
      {"mississippi", "issi", 1, 1},
  };
  Rig r("Find in String");
  if (!r.node) { Chk(false, "Find in String can be added to a graph"); return; }
  std::vector<Value> ss, qs;
  for (const Row& w : rows) { ss.push_back(T(w.s)); qs.push_back(T(w.q)); }
  r.FeedList(0, ss);
  r.FeedList(1, qs);
  BothWays(r, "Find in String table", [&](Rig& x, const std::string& w) {
    const std::vector<Value> f = x.Items(0), c = x.Items(1);
    Chk(f.size() == rows.size() && c.size() == rows.size(), w + ": a pair of values per string (" + std::to_string(f.size()) + ", " + std::to_string(c.size()) + ")");
    for (size_t i = 0; i < rows.size() && i < f.size() && i < c.size(); ++i) {
      Chk(f[i].kind == Kind::Integer && c[i].kind == Kind::Integer, w + ": integer outputs, row " + std::to_string(i));
      Chk(static_cast<long long>(f[i].num) == rows[i].first, w + ": row " + std::to_string(i) + " first found " + std::to_string(rows[i].first) + " (got " + std::to_string(static_cast<long long>(f[i].num)) + ")");
      Chk(static_cast<long long>(c[i].num) == rows[i].count, w + ": row " + std::to_string(i) + " count " + std::to_string(rows[i].count) + " (got " + std::to_string(static_cast<long long>(c[i].num)) + ")");
    }
  });
  // a typed pair
  Rig t("Find in String");
  t.Set(0, T("one two one")); t.Set(1, T("one"));
  BothWays(t, "Find in String typed", [&](Rig& x, const std::string& w) {
    Chk(x.Num(0) == 0 && x.Num(1) == 2, w + ": 'one' in 'one two one': first 0, count 2");
  });
  Rig u("Find in String");
  u.Set(0, T("one two one")); u.Set(1, T("two"));
  u.Solve();
  Chk(u.Num(0) == 4 && u.Num(1) == 1, "'two' in 'one two one': first 4, count 1");
  // nothing typed: empty string, empty search
  Rig d("Find in String");
  d.Solve();
  Chk(d.Num(0) == -1 && d.Num(1) == 0, "defaults (two empty strings): -1 and 0");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0431 Slice String: take part of a string.
// Clauses: (1) Length characters from character Position (Unicode code points, from 0); (2) a Position below 0 counts as 0 and one at or past the end gives ""; (3) a Length of 0 or less gives "", and a Length past the end stops at the end;
// (4) defaults Position 0, Length 10, also for a position or length that is not a number; (5) multi-byte characters are never cut in the middle; (6) .dflow save.
// Oracle (counted by hand): "hello world" (11 chars): (0,5) "hello", (6,5) "world", (6,100) "world", (11,3) "", (20,3) "", (-3,2) "he", (4,3) "o w", (10,5) "d", (10,1) "d", (3,0) "", (3,-4) "";
// "hello": (1,3) "ell", (4,1) "o", (5,1) "", (0,5) "hello", (0,6) "hello"; "" (0,5) ""; CJK 7 characters U+65E5 U+672C U+8A9E U+30C6 U+30AD U+30B9 U+30C8, (1,3) = characters 1..3; "a" e-acute euro "b": (1,2) e-acute euro, (2,5) euro "b", (3,1) "b", (0,1) "a";
// emoji (4 bytes) between x and y: (1,1) the emoji; the 16-letter "abcdefghijklmnop" with only the string typed gives its first 10 letters "abcdefghij".
D8_EXTRA_TEST(Sq13FlowSliceStringTakesCharacters) {
  Chk(InPalette("Slice String", "Blender Geometry", "Text"), "Slice String is in the palette under Blender Geometry > Text");
  Chk(Documented("Slice String"), "Slice String carries a description in the palette");
  const std::string eac = "\xC3\xA9", eur = "\xE2\x82\xAC", emo = "\xF0\x9F\x98\x80";
  const std::string cjk = std::string("\xE6\x97\xA5") + "\xE6\x9C\xAC" + "\xE8\xAA\x9E" + "\xE3\x83\x86" + "\xE3\x82\xAD" + "\xE3\x82\xB9" + "\xE3\x83\x88";
  const std::string cjk13 = std::string("\xE6\x9C\xAC") + "\xE8\xAA\x9E" + "\xE3\x83\x86";
  struct Row { std::string s; long long pos, len; std::string want; };
  const std::vector<Row> rows = {
      {"hello world", 0, 5, "hello"},
      {"hello world", 6, 5, "world"},
      {"hello world", 6, 100, "world"},
      {"hello world", 11, 3, ""},
      {"hello world", 20, 3, ""},
      {"hello world", -3, 2, "he"},
      {"hello world", 4, 3, "o w"},
      {"hello world", 10, 5, "d"},
      {"hello world", 10, 1, "d"},
      {"hello world", 3, 0, ""},
      {"hello world", 3, -4, ""},
      {"hello", 1, 3, "ell"},
      {"hello", 4, 1, "o"},
      {"hello", 5, 1, ""},
      {"hello", 0, 5, "hello"},
      {"hello", 0, 6, "hello"},
      {"", 0, 5, ""},
      {cjk, 1, 3, cjk13},
      {"a" + eac + eur + "b", 1, 2, eac + eur},
      {"a" + eac + eur + "b", 2, 5, eur + "b"},
      {"a" + eac + eur + "b", 3, 1, "b"},
      {"a" + eac + eur + "b", 0, 1, "a"},
      {"x" + emo + "y", 1, 1, emo},
      {"x" + emo + "y", 2, 9, "y"},
      {"abc", 3, 1, ""},
      {"abc", 2, 1, "c"},
      {"abc", 1, 1, "b"},
  };
  Rig r("Slice String");
  if (!r.node) { Chk(false, "Slice String can be added to a graph"); return; }
  std::vector<Value> ss, ps, ls;
  for (const Row& w : rows) { ss.push_back(T(w.s)); ps.push_back(I(w.pos)); ls.push_back(I(w.len)); }
  r.FeedList(0, ss); r.FeedList(1, ps); r.FeedList(2, ls);
  BothWays(r, "Slice String table", [&](Rig& x, const std::string& w) {
    const std::vector<std::string> got = x.Texts(0);
    Chk(got.size() == rows.size(), w + ": one slice per row (" + std::to_string(got.size()) + ")");
    for (size_t i = 0; i < rows.size() && i < got.size(); ++i)
      Chk(got[i] == rows[i].want, w + ": row " + std::to_string(i) + " (" + std::to_string(rows[i].pos) + "," + std::to_string(rows[i].len) + ") want '" + rows[i].want + "' got '" + got[i] + "'");
  });
  // defaults: position 0, length 10
  Rig d("Slice String");
  d.Set(0, T("abcdefghijklmnop"));
  BothWays(d, "Slice String defaults", [&](Rig& x, const std::string& w) {
    Chk(x.Texts(0) == std::vector<std::string>{"abcdefghij"}, w + ": the first ten letters (got " + Show(x.Texts(0)) + ")");
  });
  // a Position or Length that is not a number counts as its default (0 and 10)
  Rig bad("Slice String");
  bad.Set(0, T("abcdefghijklmnop")); bad.Set(1, T("z")); bad.Set(2, T("z"));
  bad.Solve();
  Chk(bad.Texts(0) == std::vector<std::string>{"abcdefghij"}, "a position and a length that are not numbers count as 0 and 10 (got " + Show(bad.Texts(0)) + ")");
  Rig e("Slice String");
  e.Set(0, T("abc"));
  e.Solve();
  Chk(e.Texts(0) == std::vector<std::string>{"abc"}, "a short string comes back whole with the default length");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0053 Construct Date: date from year, month and day.
// Clauses: (1) a valid date gives the ISO text YYYY-MM-DDT00:00:00 (4-digit year, 2-digit others); (2) Days is the count of days since 1970-01-01, negative before it: 37 dates checked against
// Python's date.toordinal() - 719163 (the proleptic Gregorian calendar), including 1970-01-01 (0), 1969-12-31 (-1), 2000-01-01 (10957, hand: 30 x 365 + 7 leap days), 0001-01-01 (-719162), 9999-12-31 (2932896);
// (3) the leap rule: 2028-02-29, 2024-02-29, 2000-02-29, 1600-02-29, 2400-02-29 and 0004-02-29 exist; 2027-02-29, 1900-02-29, 2100-02-29, 2023-02-29 do not; (4) every other impossible date is flagged with no output: month 0 and 13, day 0 and 32, 31 April, year 0 and 10000 and -5,
// a fractional year, month or day; (5) the day before 2000-03-01 is 2000-02-29 and before 1900-03-01 is 1900-02-28 (consecutive days differ by 1); (6) .dflow save.
D8_EXTRA_TEST(Sq13FlowConstructDateIsCalendarCorrect) {
  Chk(InPalette("Construct Date", "Maths", "Time"), "Construct Date is in the palette under Maths > Time");
  Chk(Documented("Construct Date"), "Construct Date carries a description in the palette");
  struct Row { long long y; int m, d; long long days; };
  const Row rows[] = {
      {1970,1,1,0LL}, {1969,12,31,-1LL}, {2000,1,1,10957LL}, {2000,2,28,11015LL}, {2000,2,29,11016LL}, {2000,3,1,11017LL}, {1900,2,28,-25509LL}, {1900,3,1,-25508LL},
      {2100,2,28,47540LL}, {2100,3,1,47541LL}, {2024,2,29,19782LL}, {2028,2,29,21243LL}, {2023,12,31,19722LL}, {2024,12,31,20088LL}, {1600,2,29,-135081LL}, {1600,3,1,-135080LL},
      {1,1,1,-719162LL}, {1,3,1,-719103LL}, {4,2,29,-718008LL}, {9999,12,31,2932896LL}, {9999,2,28,2932590LL}, {1582,10,15,-141427LL}, {1999,12,31,10956LL}, {2038,1,19,24855LL},
      {1234,5,6,-268693LL}, {2400,2,29,157113LL}, {2001,9,9,11574LL}, {1969,7,20,-165LL}, {1800,1,1,-62091LL}, {2025,6,30,20269LL}, {1987,11,11,6523LL}, {1001,10,10,-353638LL},
      {3000,7,4,376384LL}, {2024,1,31,19753LL}, {2024,3,31,19813LL}, {2023,2,28,19416LL}, {2023,3,1,19417LL},
  };
  auto text = [](const Row& w) {
    char b[48];
    std::snprintf(b, sizeof b, "%04lld-%02d-%02dT00:00:00", w.y, w.m, w.d);
    return std::string(b);
  };
  Rig r("Construct Date");
  if (!r.node) { Chk(false, "Construct Date can be added to a graph"); return; }
  std::vector<Value> ys, ms, ds;
  for (const Row& w : rows) { ys.push_back(I(w.y)); ms.push_back(I(w.m)); ds.push_back(I(w.d)); }
  r.FeedList(0, ys); r.FeedList(1, ms); r.FeedList(2, ds);
  BothWays(r, "Construct Date table", [&](Rig& x, const std::string& w) {
    const std::vector<std::string> t = x.Texts(0);
    const std::vector<Value> dd = x.Items(1);
    Chk(t.size() == sizeof rows / sizeof rows[0] && dd.size() == t.size(), w + ": one date per row (" + std::to_string(t.size()) + ")");
    for (size_t i = 0; i < t.size() && i < dd.size(); ++i) {
      Chk(t[i] == text(rows[i]), w + ": row " + std::to_string(i) + " text " + text(rows[i]) + " (got " + t[i] + ")");
      Chk(dd[i].kind == Kind::Integer && static_cast<long long>(dd[i].num) == rows[i].days, w + ": row " + std::to_string(i) + " days " + std::to_string(rows[i].days) + " (got " + std::to_string(static_cast<long long>(dd[i].num)) + ")");
    }
  });
  // consecutive days differ by 1 across the leap rule
  auto days_of = [](long long y, int m, int d) {
    Rig q("Construct Date");
    q.Set(0, I(y)); q.Set(1, I(m)); q.Set(2, I(d));
    q.Solve();
    return q.Items(1).size() == 1 ? static_cast<long long>(q.Num(1)) : -999999999LL;
  };
  Chk(days_of(2000, 3, 1) - days_of(2000, 2, 29) == 1 && days_of(2000, 2, 29) - days_of(2000, 2, 28) == 1, "2000 is a leap year: Feb 28, Feb 29, Mar 1 are consecutive days");
  Chk(days_of(1900, 3, 1) - days_of(1900, 2, 28) == 1, "1900 is not a leap year: Mar 1 follows Feb 28");
  Chk(days_of(2100, 3, 1) - days_of(2100, 2, 28) == 1 && days_of(2400, 3, 1) - days_of(2400, 2, 28) == 2, "2100 is not a leap year, 2400 is");
  Chk(days_of(2028, 2, 29) != -999999999LL && days_of(2024, 2, 29) != -999999999LL && days_of(1600, 2, 29) != -999999999LL && days_of(4, 2, 29) != -999999999LL, "29 February exists in 2028, 2024, 1600 and 4");
  // impossible dates
  struct Bad { double y, m, d; };
  const Bad bad[] = {{2027, 2, 29}, {1900, 2, 29}, {2100, 2, 29}, {2023, 2, 29}, {2024, 0, 1}, {2024, 13, 1}, {2024, 1, 0}, {2024, 1, 32}, {2024, 4, 31}, {2024, 6, 31}, {2024, 11, 31}, {0, 1, 1}, {10000, 1, 1}, {-5, 1, 1},
                     {2024.5, 1, 1}, {2024, 1.5, 1}, {2024, 1, 1.5}, {2024, -1, 1}, {2024, 1, -1}, {2024, 2, 30}, {1e18, 1, 1}};
  for (const Bad& b : bad) {
    Rig q("Construct Date");
    q.Set(0, N(b.y)); q.Set(1, N(b.m)); q.Set(2, N(b.d));
    q.Solve();
    Chk(!q.node->error.empty() && q.Out(0).ItemCount() == 0 && q.Out(1).ItemCount() == 0, "not a date " + Join({b.y, b.m, b.d}) + " is flagged and gives no output");
  }
  // valid last days of the long and short months do exist
  const int last[12] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  for (int m = 1; m <= 12; ++m) {
    Rig q("Construct Date"), p("Construct Date");
    q.Set(0, I(2024)); q.Set(1, I(m)); q.Set(2, I(last[m - 1]));
    p.Set(0, I(2024)); p.Set(1, I(m)); p.Set(2, I(last[m - 1] + 1));
    q.Solve(); p.Solve();
    Chk(q.node->error.empty() && q.Items(0).size() == 1, "the last day of month " + std::to_string(m) + " of 2024 exists");
    Chk(!p.node->error.empty() && p.Items(0).empty(), "the day after the last of month " + std::to_string(m) + " of 2024 does not exist");
  }
  // a year, month or day that is not a number counts as its default (1970, 1, 1)
  {
    Rig a("Construct Date"), b("Construct Date"), c("Construct Date");
    a.Set(0, N(2024)); a.Set(1, T("x")); a.Set(2, N(15));
    b.Set(0, T("y")); b.Set(1, N(3)); b.Set(2, N(4));
    c.Set(0, N(2024)); c.Set(1, N(5)); c.Set(2, T("z"));
    a.Solve(); b.Solve(); c.Solve();
    Chk(a.Texts(0) == std::vector<std::string>{"2024-01-15T00:00:00"}, "a month that is not a number counts as 1 (got " + Show(a.Texts(0)) + ")");
    Chk(b.Texts(0) == std::vector<std::string>{"1970-03-04T00:00:00"}, "a year that is not a number counts as 1970 (got " + Show(b.Texts(0)) + ")");
    Chk(c.Texts(0) == std::vector<std::string>{"2024-05-01T00:00:00"}, "a day that is not a number counts as 1 (got " + Show(c.Texts(0)) + ")");
  }
  // the calendar over the whole range: the first and last day of every month of 120 years spread from 1 to 9999 (2880 dates), days from the JDN formula of Fliegel and Van Flandern
  {
    std::vector<Value> ys, ms, ds;
    std::vector<long long> days;
    std::vector<std::string> texts;
    for (long long y = 1; y <= 9999; y += 83) {
      for (int m = 1; m <= 12; ++m)
        for (int which = 0; which < 2; ++which) {
          const int d = which == 0 ? 1 : RefMonthLength(y, m);
          ys.push_back(I(y)); ms.push_back(I(m)); ds.push_back(I(d));
          days.push_back(RefDays(y, m, d));
          char b[48];
          std::snprintf(b, sizeof b, "%04lld-%02d-%02dT00:00:00", y, m, d);
          texts.push_back(b);
        }
    }
    Rig big("Construct Date");
    big.FeedList(0, ys); big.FeedList(1, ms); big.FeedList(2, ds);
    big.Solve();
    const std::vector<std::string> t = big.Texts(0);
    const std::vector<Value> dd = big.Items(1);
    bool all_text = t.size() == texts.size(), all_days = dd.size() == days.size();
    for (size_t i = 0; all_text && i < t.size(); ++i) all_text = t[i] == texts[i];
    for (size_t i = 0; all_days && i < dd.size(); ++i) all_days = static_cast<long long>(dd[i].num) == days[i];
    Chk(all_text, "all " + std::to_string(texts.size()) + " dates are written back with their own year, month and day");
    Chk(all_days, "all " + std::to_string(days.size()) + " day counts equal the JDN formula");
    // and the Date parameter reads those texts and writes the same texts (seconds = days x 86400)
    Rig back("Date");
    std::vector<Value> tv;
    for (const std::string& x : texts) tv.push_back(T(x));
    back.FeedList(0, tv);
    back.Solve();
    const std::vector<std::string> bt = back.Texts(0);
    const std::vector<Value> bs = back.Items(1);
    bool ok_t = bt.size() == texts.size(), ok_s = bs.size() == days.size();
    for (size_t i = 0; ok_t && i < bt.size(); ++i) ok_t = bt[i] == texts[i];
    for (size_t i = 0; ok_s && i < bs.size(); ++i) ok_s = static_cast<long long>(bs[i].num) == days[i] * 86400;
    Chk(ok_t, "the Date parameter writes back the same 2880 texts");
    Chk(ok_s, "the Date parameter's seconds are the JDN days x 86400 for all 2880 dates");
  }
  // defaults: 1970-01-01
  Rig d("Construct Date");
  d.Solve();
  Chk(d.Texts(0) == std::vector<std::string>{"1970-01-01T00:00:00"} && d.Num(1) == 0, "defaults give 1970-01-01");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0055 Construct Time: time of day from hour, minute and second.
// Clauses: (1) the text hh:mm:ss with two digits each; (2) Seconds = hour x 3600 + minute x 60 + second (hand: 12:34:56 = 43200 + 2040 + 56 = 45296; 23:59:59 = 86399; 01:02:03 = 3723; 00:00:00 = 0; 09:05:07 = 32400 + 300 + 7 = 32707);
// (3) hour 0..23, minute 0..59 and second 0..59 are the whole valid range: 24, -1, 60, 61 and fractions are flagged with no output; (4) the seconds convert back to the same components (round trip by integer division in the test);
// (5) .dflow save; (6) defaults 00:00:00.
D8_EXTRA_TEST(Sq13FlowConstructTimeComponents) {
  Chk(InPalette("Construct Time", "Maths", "Time"), "Construct Time is in the palette under Maths > Time");
  Chk(Documented("Construct Time"), "Construct Time carries a description in the palette");
  struct Row { int h, m, s; const char* text; long long secs; };
  const Row rows[] = {{0, 0, 0, "00:00:00", 0}, {23, 59, 59, "23:59:59", 86399}, {12, 34, 56, "12:34:56", 45296}, {1, 2, 3, "01:02:03", 3723}, {9, 5, 7, "09:05:07", 32707},
                      {12, 0, 0, "12:00:00", 43200}, {0, 59, 0, "00:59:00", 3540}, {0, 0, 59, "00:00:59", 59}, {23, 0, 0, "23:00:00", 82800}, {10, 10, 10, "10:10:10", 36610}};
  Rig r("Construct Time");
  if (!r.node) { Chk(false, "Construct Time can be added to a graph"); return; }
  std::vector<Value> hs, ms, ss;
  for (const Row& w : rows) { hs.push_back(I(w.h)); ms.push_back(I(w.m)); ss.push_back(I(w.s)); }
  r.FeedList(0, hs); r.FeedList(1, ms); r.FeedList(2, ss);
  BothWays(r, "Construct Time table", [&](Rig& x, const std::string& w) {
    const std::vector<std::string> t = x.Texts(0);
    const std::vector<Value> sec = x.Items(1);
    Chk(t.size() == 10 && sec.size() == 10, w + ": one time per row");
    for (size_t i = 0; i < t.size() && i < sec.size() && i < 10; ++i) {
      Chk(t[i] == rows[i].text, w + ": row " + std::to_string(i) + " text " + rows[i].text + " (got " + t[i] + ")");
      Chk(sec[i].kind == Kind::Integer && static_cast<long long>(sec[i].num) == rows[i].secs, w + ": row " + std::to_string(i) + " seconds " + std::to_string(rows[i].secs));
      const long long s = static_cast<long long>(sec[i].num);
      Chk(s / 3600 == rows[i].h && s % 3600 / 60 == rows[i].m && s % 60 == rows[i].s, w + ": row " + std::to_string(i) + " seconds convert back to the components");
    }
  });
  struct Bad { double h, m, s; };
  const Bad bad[] = {{24, 0, 0}, {-1, 0, 0}, {0, 60, 0}, {0, -1, 0}, {0, 0, 60}, {0, 0, 61}, {0, 0, -1}, {1.5, 0, 0}, {0, 2.5, 0}, {0, 0, 0.5}, {99, 99, 99}};
  for (const Bad& b : bad) {
    Rig q("Construct Time");
    q.Set(0, N(b.h)); q.Set(1, N(b.m)); q.Set(2, N(b.s));
    q.Solve();
    Chk(!q.node->error.empty() && q.Out(0).ItemCount() == 0 && q.Out(1).ItemCount() == 0, "not a time " + Join({b.h, b.m, b.s}) + " is flagged and gives no output");
  }
  Rig d("Construct Time");
  d.Solve();
  Chk(d.Texts(0) == std::vector<std::string>{"00:00:00"} && d.Num(1) == 0, "defaults give 00:00:00");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0057 Interpolate Date: date between two dates.
// Clauses: (1) the result is A + t (B - A) counted in seconds, rounded to the nearest whole second with halves rounding up (toward later); (2) t is clamped to 0..1: t = 0 and below gives A, t = 1 and above gives B;
// (3) A and B accept YYYY-MM-DD (midnight) and YYYY-MM-DDThh:mm:ss, mixed; (4) the calendar is honoured (leap day; 28 Feb to 1 Mar is 2 days in 2000 and 1 day in 2001); (5) A after B runs backwards; (6) the result is YYYY-MM-DDThh:mm:ss;
// (7) an A or B that is not a real date is flagged with no output; (8) a list of t values gives a date each; (9) .dflow save.
// Oracle: Python datetime arithmetic with the same rounding (floor(x + 0.5)) at 18 listed cases, among them 2024-01-01 .. 2024-01-03 at 0.5 = 2024-01-02; 3 seconds apart at 0.5 -> 1.5 s -> 2 s, at 0.25 -> 0.75 -> 1, at 0.1 -> 0.3 -> 0;
// 0001-01-01 .. 9999-12-31T23:59:59 at 0.5 = 5000-07-02T12:00:00 (sum of the two second counts / 2 = 95633351999.5, rounded up).
D8_EXTRA_TEST(Sq13FlowInterpolateDateBetweenTwoDates) {
  Chk(InPalette("Interpolate Date", "Maths", "Time"), "Interpolate Date is in the palette under Maths > Time");
  Chk(Documented("Interpolate Date"), "Interpolate Date carries a description in the palette");
  struct Row { const char* a; const char* b; double t; const char* want; };
  const Row rows[] = {
      {"2024-01-01", "2024-01-03", 0.5, "2024-01-02T00:00:00"},
      {"2000-02-28", "2000-03-01", 0.5, "2000-02-29T00:00:00"},
      {"2001-02-28", "2001-03-01", 0.5, "2001-02-28T12:00:00"},
      {"2024-01-01T00:00:00", "2024-01-01T00:00:03", 0.5, "2024-01-01T00:00:02"},
      {"2024-01-01T00:00:00", "2024-01-01T00:00:03", 0.25, "2024-01-01T00:00:01"},
      {"2024-01-01T00:00:00", "2024-01-01T00:00:03", 0.10000000000000001, "2024-01-01T00:00:00"},
      {"2024-01-01T00:00:00", "2024-01-01T00:00:03", 0.33333333333333331, "2024-01-01T00:00:01"},
      {"1969-12-31T23:59:58", "1970-01-01T00:00:01", 0.5, "1970-01-01T00:00:00"},
      {"2024-01-03", "2024-01-01", 0.25, "2024-01-02T12:00:00"},
      {"2024-01-01", "2024-01-01T12:00:00", 0.5, "2024-01-01T06:00:00"},
      {"0001-01-01", "9999-12-31T23:59:59", 0.5, "5000-07-02T12:00:00"},
      {"2024-01-31", "2024-03-31", 0.5, "2024-03-01T00:00:00"},
      {"2024-01-01", "2024-12-31", 0.75, "2024-09-30T18:00:00"},
      {"2020-05-05T10:00:00", "2020-05-05T10:00:10", 0.34999999999999998, "2020-05-05T10:00:04"},
      {"2020-05-05T10:00:00", "2020-05-05T10:00:10", 0.050000000000000003, "2020-05-05T10:00:01"},
      {"2020-05-05T10:00:00", "2020-05-05T10:00:10", 0.94999999999999996, "2020-05-05T10:00:10"},
      {"1999-12-31", "2000-01-01", 0.5, "1999-12-31T12:00:00"},
      {"1999-12-31", "2000-01-01", 0.999, "1999-12-31T23:58:34"},
      // clamping
      {"2024-01-01", "2024-01-03", 0, "2024-01-01T00:00:00"},
      {"2024-01-01", "2024-01-03", 1, "2024-01-03T00:00:00"},
      {"2024-01-01", "2024-01-03", -1, "2024-01-01T00:00:00"},
      {"2024-01-01", "2024-01-03", 2, "2024-01-03T00:00:00"},
      {"2024-01-01", "2024-01-03", -1e300, "2024-01-01T00:00:00"},
  };
  Rig all("Interpolate Date");
  if (!all.node) { Chk(false, "Interpolate Date can be added to a graph"); return; }
  std::vector<Value> as, bs, ts;
  for (const Row& w : rows) { as.push_back(T(w.a)); bs.push_back(T(w.b)); ts.push_back(N(w.t)); }
  all.FeedList(0, as); all.FeedList(1, bs); all.FeedList(2, ts);
  BothWays(all, "Interpolate Date table", [&](Rig& x, const std::string& w) {
    const std::vector<std::string> got = x.Texts(0);
    Chk(got.size() == sizeof rows / sizeof rows[0], w + ": one date per row (" + std::to_string(got.size()) + ")");
    for (size_t i = 0; i < got.size() && i < sizeof rows / sizeof rows[0]; ++i)
      Chk(got[i] == rows[i].want, w + ": row " + std::to_string(i) + " " + rows[i].a + " .. " + rows[i].b + " at " + std::to_string(rows[i].t) + " want " + rows[i].want + " got " + got[i]);
  });
  // a single typed row (the typed values survive the save)
  Rig one("Interpolate Date");
  one.Set(0, T("2024-01-01")); one.Set(1, T("2024-01-03")); one.Set(2, N(0.5));
  BothWays(one, "Interpolate Date typed", [&](Rig& x, const std::string& w) {
    Chk(x.Texts(0) == std::vector<std::string>{"2024-01-02T00:00:00"}, w + ": the midpoint of two days");
  });
  // defaults: A 1970-01-01, B 1970-01-02, t 0.5 (the midpoint, noon of the first day); one default at a time
  {
    Rig d("Interpolate Date");
    d.Solve();
    Chk(d.Texts(0) == std::vector<std::string>{"1970-01-01T12:00:00"}, "nothing typed: the midpoint of 1970-01-01 and 1970-01-02 (got " + Show(d.Texts(0)) + ")");
    Rig a("Interpolate Date");
    a.Set(0, T("1970-01-03"));
    a.Solve();
    Chk(a.Texts(0) == std::vector<std::string>{"1970-01-02T12:00:00"}, "only A typed (1970-01-03): halfway to the default B 1970-01-02 is 1970-01-02T12:00:00 (got " + Show(a.Texts(0)) + ")");
    Rig tt("Interpolate Date");
    tt.Set(0, T("2024-01-01")); tt.Set(1, T("2024-01-03")); tt.Set(2, T("x"));
    tt.Solve();
    Chk(tt.Texts(0) == std::vector<std::string>{"2024-01-02T00:00:00"}, "a t that is not a number counts as 0.5 (got " + Show(tt.Texts(0)) + ")");
    Rig b("Interpolate Date");
    b.Set(1, T("1970-01-03"));
    b.Solve();
    Chk(b.Texts(0) == std::vector<std::string>{"1970-01-02T00:00:00"}, "only B typed (1970-01-03): halfway from the default A 1970-01-01 is 1970-01-02T00:00:00 (got " + Show(b.Texts(0)) + ")");
  }
  // invalid inputs
  const char* bad[] = {"2024-13-01", "garbage", "", "2023-02-29", "2024-01-01T24:00:00", "2024-01-01 12:00:00", "20240101", "2024-1-1"};
  for (const char* b : bad) {
    Rig qa("Interpolate Date"), qb("Interpolate Date");
    qa.Set(0, T(b)); qa.Set(1, T("2024-01-01")); qa.Set(2, N(0.5));
    qb.Set(0, T("2024-01-01")); qb.Set(1, T(b)); qb.Set(2, N(0.5));
    qa.Solve(); qb.Solve();
    Chk(!qa.node->error.empty() && qa.Out(0).ItemCount() == 0, std::string("A = '") + b + "' is flagged and gives no output");
    Chk(!qb.node->error.empty() && qb.Out(0).ItemCount() == 0, std::string("B = '") + b + "' is flagged and gives no output");
  }
  // t as a list: three dates
  Rig l("Interpolate Date");
  l.Set(0, T("2024-01-01")); l.Set(1, T("2024-01-03"));
  l.FeedNums(2, {0, 0.5, 1});
  l.Solve();
  Chk(l.Texts(0) == std::vector<std::string>({"2024-01-01T00:00:00", "2024-01-02T00:00:00", "2024-01-03T00:00:00"}), "a list of t gives a date for each (got " + Show(l.Texts(0)) + ")");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-PARAMS-0030 Date parameter: date and time value read from and written as ISO 8601 text.
// Clauses: (1) YYYY-MM-DD and YYYY-MM-DDThh:mm:ss are read and written in the normal form YYYY-MM-DDThh:mm:ss (the date alone is midnight); (2) Seconds is the count of seconds since 1970-01-01T00:00:00, negative before it, checked at 11 instants against Python
// datetime arithmetic (among them 2001-09-09T01:46:40 = 1000000000, 2038-01-19T03:14:08 = 2147483648, 1969-12-31T23:59:59 = -1, 0001-01-01T00:00:00 = -62135596800, 9999-12-31T23:59:59 = 253402300799);
// (3) the text written can be read back to the same date (round trip, the output of a Construct Date wired in gives Days x 86400 seconds); (4) a text that is not a real date and time is flagged with no output: month 13, 29 February in a common year, hour 24, minute 60, second 60,
// missing zero padding, a space instead of T, no seconds, a trailing Z, year 0000, empty text, digits only, letters; (5) .dflow save; (6) default 1970-01-01T00:00:00 with 0 seconds.
D8_EXTRA_TEST(Sq13FlowDateParameterRoundTripsIso8601) {
  Chk(InPalette("Date", "Params", "Primitive"), "Date is in the palette under Params > Primitive");
  Chk(Documented("Date"), "Date carries a description in the palette");
  struct Row { const char* iso; long long secs; };
  const Row rows[] = {{"2028-02-29T00:00:00", 1835395200LL}, {"2028-02-29T23:59:59", 1835481599LL}, {"1970-01-01T00:00:00", 0LL}, {"1969-12-31T23:59:59", -1LL}, {"2001-09-09T01:46:40", 1000000000LL},
                      {"2038-01-19T03:14:08", 2147483648LL}, {"0001-01-01T00:00:00", -62135596800LL}, {"9999-12-31T23:59:59", 253402300799LL}, {"1999-12-31T12:30:45", 946643445LL},
                      {"1600-02-29T06:07:08", -11670976372LL}, {"2024-07-04T00:00:01", 1720051201LL}};
  Rig all("Date");
  if (!all.node) { Chk(false, "Date can be added to a graph"); return; }
  std::vector<Value> ts;
  for (const Row& w : rows) ts.push_back(T(w.iso));
  all.FeedList(0, ts);
  BothWays(all, "Date table", [&](Rig& x, const std::string& w) {
    const std::vector<std::string> t = x.Texts(0);
    const std::vector<Value> s = x.Items(1);
    Chk(t.size() == 11 && s.size() == 11, w + ": one date per text");
    for (size_t i = 0; i < t.size() && i < s.size() && i < 11; ++i) {
      Chk(t[i] == rows[i].iso, w + ": row " + std::to_string(i) + " text " + rows[i].iso + " (got " + t[i] + ")");
      Chk(s[i].kind == Kind::Integer && static_cast<long long>(s[i].num) == rows[i].secs, w + ": row " + std::to_string(i) + " seconds " + std::to_string(rows[i].secs) + " (got " + std::to_string(static_cast<long long>(s[i].num)) + ")");
    }
  });
  // a date alone is midnight
  {
    Rig r("Date");
    r.Set(0, T("2028-02-29"));
    BothWays(r, "Date alone", [&](Rig& x, const std::string& w) {
      Chk(x.Texts(0) == std::vector<std::string>{"2028-02-29T00:00:00"} && x.Num(1) == 1835395200LL, w + ": midnight, 1835395200 seconds");
    });
  }
  // default
  {
    Rig d("Date");
    d.Solve();
    Chk(d.Texts(0) == std::vector<std::string>{"1970-01-01T00:00:00"} && d.Num(1) == 0, "default is the epoch");
  }
  // round trip: Construct Date -> Date parameter: the seconds are the days x 86400
  {
    const long long ymd[][3] = {{2028, 2, 29}, {1969, 12, 31}, {2000, 1, 1}, {1, 1, 1}, {9999, 12, 31}, {1900, 3, 1}};
    const long long days[] = {21243, -1, 10957, -719162, 2932896, -25508};
    for (int i = 0; i < 6; ++i) {
      Rig dr("Date");
      Node* cd = dr.g.Add("Construct Date", -300, 0);
      for (int k = 0; k < 3; ++k) { cd->inputs[static_cast<size_t>(k)].user_value = I(ymd[i][k]); cd->inputs[static_cast<size_t>(k)].has_user_value = true; }
      dr.g.Connect(cd->id, 0, dr.node->id, 0);
      dr.Solve();
      Chk(dr.Num(1) == static_cast<double>(days[i]) * 86400.0, "Construct Date -> Date: seconds are days x 86400 for " + std::to_string(ymd[i][0]) + "-" + std::to_string(ymd[i][1]) + "-" + std::to_string(ymd[i][2]) + " (got " + std::to_string(static_cast<long long>(dr.Num(1))) + ")");
    }
  }
  // invalid texts
  const char* bad[] = {"2027-02-29", "2024-13-01", "2024-00-10", "2024-01-00", "2024-01-32", "2024-04-31", "2024-01-01T24:00:00", "2024-01-01T12:60:00", "2024-01-01T12:00:60", "2024-1-1", "2024-01-01 12:00:00",
                       "2024-01-01T12:00", "2024-01-01T12:00:00Z", "20240101", "", "abcd-ef-gh", "0000-01-01", "2024-01-01T1:00:00", "2024/01/01", "-2024-01-01", " 2024-01-01", "2024-01-01t12:00:00", "2024-01-01T12-00-00",
                       "2024-01-01Txx:00:00", "2024-01-01T12:xx:00", "2024-01-01T12:00:xx", "2024-xx-01", "xxxx-01-01", "2024-01-xx", "2024-01-01T12:00:0x"};
  for (const char* b : bad) {
    Rig q("Date");
    q.Set(0, T(b));
    q.Solve();
    Chk(!q.node->error.empty() && q.Out(0).ItemCount() == 0 && q.Out(1).ItemCount() == 0, std::string("'") + b + "' is flagged and gives no output");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
