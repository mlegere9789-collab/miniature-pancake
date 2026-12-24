// SQ25 r4 test-repair squad: the schedule engine of include/dino8/kernel/bimdoc_calc.h behind the Register rows D8-ARCHICAD-SPLIT-0023 (field order and sort kinds), D8-ARCHICAD-SPLIT-0030
// (embodied energy), D8-ARCHICAD-SPLIT-0034 (line breaks in merged lists) and D8-REVIT-SPLIT-0040 (three sort levels). Those four tests build schedules; what they print passes through the formula
// evaluator, the number formatter, the value order and the cell and total texts, which the earlier tests only touch. These tests check each of those on its own, with expected values worked
// out by hand in the comments (arithmetic, the printf conversions of the C standard, the order of the byte values), never taken from a run of the code.
#include <cmath>
#include <initializer_list>
#include <string>
#include <vector>

#include "dino8/kernel/bimdoc_calc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bimdoc;

bool Near25(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

enum class Res { Syntax, Undef, Num, Str };
struct Out { Res res = Res::Syntax; double n = 0; std::string s; };
Out Ev(const std::string& text, const Record& rec) {
  Out o;
  Value v;
  if (!Formula::Eval(text, rec, v)) return o;
  o.res = v.kind == Value::Num ? Res::Num : v.kind == Value::Str ? Res::Str : Res::Undef;
  o.n = v.n;
  o.s = v.s;
  return o;
}
}  // namespace

// Formulas. Oracle: school arithmetic. ^ binds tighter than the unary minus and is right associative (2^3^2 = 2^9 = 512, -2^2 = -4), * and / bind tighter than + and - and all of them
// associate to the left (10-4-3 = 3, 100/10/5 = 2, 8/4/2 = 1), a comparison is the loosest (1+1=2 is 1), comparisons give 1 or 0, the functions are sqrt abs round (one argument; round
// takes .5 away from zero: 2.5 -> 3, -2.5 -> -3), min max and or (two or more), if (three: the second when the first is not zero, else the third). A division by zero, an unknown name, a text
// where a number is needed and the square root of a negative number leave the result undefined (not evaluated); anything that is not a well-formed expression is refused.
D8_EXTRA_TEST(Sq25R4FormulaEvaluatesTheArithmeticOfItsText) {
  Record rec;
  rec["a"] = Value::Of(3.0);
  rec["b"] = Value::Of(4.0);
  rec["s"] = Value::Of("x");
  rec["x_1"] = Value::Of(2.0);
  struct Num { const char* text; double want; };
  const Num nums[] = {{"1+2*3", 7}, {"(1+2)*3", 9}, {"10-4-3", 3}, {"100/10/5", 2}, {"8/4/2", 1}, {"2*3/4", 1.5}, {"2^3^2", 512}, {"-2^2", -4}, {"2^-1", 0.5}, {"--3", 3}, {"-(1+2)", -3}, {"2*-3", -6},
                      {"1.5+.5", 2}, {".5*4", 2}, {"007+1", 8}, {"a*b", 12}, {"a+b*2", 11}, {"a-b", -1}, {"  a \t + \t b  ", 7}, {"x_1^2", 4}, {"0/5", 0}, {"2^0.5*2^0.5", 2},
                      {"a<b", 1}, {"a>b", 0}, {"b>=3", 1}, {"a<=4", 1}, {"a<=a", 1}, {"b>=b", 1}, {"a>=b", 0}, {"b<=a", 0}, {"b>3", 1}, {"a<4", 1}, {"b>=a", 1}, {"a<=b", 1}, {"b<>a", 1}, {"b=4", 1}, {"a<=3", 1}, {"a<=2", 0}, {"a>=4", 0}, {"a>=3", 1}, {"a=3", 1}, {"a=b", 0}, {"a<>3", 0}, {"a<>4", 1}, {"1+1=2", 1}, {"(a<b)+1", 2}, {"3<3", 0}, {"3>3", 0},
                      {"sqrt(16)", 4}, {"sqrt ( 4 )", 2}, {"sqrt(a*a+b*b)", 5}, {"abs(-3)", 3}, {"abs(2)", 2}, {"round(2.5)", 3}, {"round(-2.5)", -3}, {"round(2.4)", 2}, {"round(-2.4)", -2},
                      {"min(3,1,2)", 1}, {"max(3,1,2)", 3}, {"min(a,b)", 3}, {"max(a,b)", 4}, {"min(5,5)", 5}, {"and(1,1)", 1}, {"and(1,0)", 0}, {"and(0,1)", 0}, {"and(2,3)", 1}, {"and(1,1,0)", 0},
                      {"or(0,0)", 0}, {"or(0,2)", 1}, {"or(2,0)", 1}, {"or(0,0,1)", 1}, {"or(0,0,0)", 0}, {"if(1,10,20)", 10}, {"if(0,10,20)", 20}, {"if(a>b,1,2)", 2}, {"if(a<b,a,b)", 3},
                      {"if(-1,10,20)", 10}, {"max(1,2)+min(3,4)", 5}};
  for (const Num& c : nums) {
    const Out o = Ev(c.text, rec);
    d8test::Check(o.res == Res::Num && Near25(o.n, c.want), (std::string("formula: ") + c.text + " = " + std::to_string(c.want)).c_str());
  }
  for (const char* t : {"1/0", "zzz+1", "zzz", "s+1", "sqrt(-1)", "if(zzz,1,2)", "max(1,zzz)", "1+zzz*2", "round(zzz)", "a/(b-4)", "-zzz", "2^zzz", "a<zzz", "s*2", "abs(s)", "min(s,1)", "zzz=zzz"}) {
    const Out o = Ev(t, rec);
    d8test::Check(o.res == Res::Undef, (std::string("formula: ") + t + " is not evaluated").c_str());
  }
  const Out str = Ev("s", rec);
  d8test::Check(str.res == Res::Str && str.s == "x", "formula: a name that holds a text gives the text");
  for (const char* t : {"", "   ", "1+", "(1+2", "1+2)", "1 2", "*3", "3 $", "sqrt(1,2)", "sqrt()", "abs(1,2)", "round(1,2)", "min(1)", "max(1)", "and(1)", "or(1)", "if(1,2)", "if(1,2,3,4)", "foo(1)", "max(1;2)", "min(1,", "(", ")", "1+*2", "2^", "a b", "-", "1+(2", "sqrt(4", "if(1,2,3"}) {
    d8test::Check(Ev(t, rec).res == Res::Syntax, (std::string("formula: '") + t + "' is refused").c_str());
  }
  // a text value cannot take part in a comparison, but two numbers can; the result of a comparison is a number (1 or 0) that can be added
  d8test::Check(Ev("(a<b)+(b<a)", rec).res == Res::Num && Near25(Ev("(a<b)+(b<a)", rec).n, 1.0), "formula: a comparison is the number 1 or 0");
  d8test::Check(Ev("12345678.5", rec).n == 12345678.5 && Ev("0.000125", rec).n == 0.000125, "formula: decimal numbers are read exactly");
}

// Numbers and texts. Oracle: the conversions of the C standard (%.Nf rounds to N places, %.10g prints at most ten significant digits and drops the trailing zeros) and school rounding:
// RoundTo(1234.5678, 2) = 1234.57, 0 places 1235, 3 places 1234.568, -2 places 1200; half is taken away from zero (2.5 -> 3, -2.5 -> -3, 0.125 to 2 places = 0.13 as 12.5 is exact).
// FormatNumber: 1234.5678 with 2 places "1234.57", with 0 places "1235", 5 with 3 places "5.000", with no places given (below 0) the shortest ten-digit form "1234.5678", 0.1 + 0.2 is
// "0.3", 1e-11 is "1e-11", 123456789012 is "1.23456789e+11"; a negative zero is written 0 ("-0" becomes "0": -0.4 with 0 places), but -0.001 with 2 places stays "-0.00".
// KeyText: the text a value is grouped by: "n" and the number with 17 places, "s" and the text, "u" for undefined. Order of values: undefined before numbers before texts; numbers by
// size, texts by byte value ("B" before "a", "a" before "ab"); equal values give 0.
D8_EXTRA_TEST(Sq25R4NumberFormatsKeysAndTheOrderOfValues) {
  d8test::Check(Near25(RoundTo(1234.5678, 2), 1234.57) && Near25(RoundTo(1234.5678, 0), 1235.0) && Near25(RoundTo(1234.5678, 3), 1234.568) && Near25(RoundTo(1234.5678, -2), 1200.0, 1e-6), "round: places 2, 0, 3 and -2");
  d8test::Check(RoundTo(2.5, 0) == 3.0 && RoundTo(-2.5, 0) == -3.0 && Near25(RoundTo(0.125, 2), 0.13) && RoundTo(0.4, 0) == 0.0 && RoundTo(0.6, 0) == 1.0 && RoundTo(0.0, 5) == 0.0, "round: half away from zero");
  d8test::Check(FormatNumber(1234.5678, 2) == "1234.57" && FormatNumber(1234.5678, 0) == "1235" && FormatNumber(5.0, 3) == "5.000" && FormatNumber(1234.5678, 1) == "1234.6" && FormatNumber(0.0, 2) == "0.00", "format: places 2, 0, 3, 1");
  d8test::Check(FormatNumber(1234.5678, -1) == "1234.5678" && FormatNumber(0.1 + 0.2, -1) == "0.3" && FormatNumber(1e-11, -1) == "1e-11" && FormatNumber(123456789012.0, -1) == "1.23456789e+11" && FormatNumber(100.0, -1) == "100" && FormatNumber(-2.5, -1) == "-2.5", "format: no places gives the shortest ten-digit form");
  d8test::Check(FormatNumber(-0.4, 0) == "0" && FormatNumber(-0.0, -1) == "0" && FormatNumber(-0.001, 2) == "-0.00" && FormatNumber(-1.5, 1) == "-1.5", "format: -0 is written 0");
  d8test::Check(detail::KeyText(Value::Of(1.5)) == "n1.50000000000000000" && detail::KeyText(Value::Of(0.0)) == "n0.00000000000000000" && detail::KeyText(Value::Of("ab")) == "sab" && detail::KeyText(Value()) == "u" && detail::KeyText(Value::Of("")) == "s", "key text: n and 17 places, s and the text, u");
  d8test::Check(detail::KeyText(Value::Of(1.0)) != detail::KeyText(Value::Of("1")) && detail::KeyText(Value::Of(0.1)) != detail::KeyText(Value::Of(0.1 + 1e-15)), "key text: a number and a text are different keys, and numbers 1e-15 apart too");
  const Value und, n1 = Value::Of(1.0), n2 = Value::Of(2.0), sa = Value::Of("a"), sb = Value::Of("b"), sab = Value::Of("ab"), sB = Value::Of("B");
  d8test::Check(detail::CompareValues(und, n1) == -1 && detail::CompareValues(n1, und) == 1 && detail::CompareValues(n1, sa) == -1 && detail::CompareValues(sa, n1) == 1 && detail::CompareValues(und, sa) == -1 && detail::CompareValues(sa, und) == 1 && detail::CompareValues(und, Value()) == 0, "order: undefined, then numbers, then texts");
  d8test::Check(detail::CompareValues(n1, n2) == -1 && detail::CompareValues(n2, n1) == 1 && detail::CompareValues(n2, n2) == 0 && detail::CompareValues(Value::Of(-3.0), Value::Of(-2.0)) == -1, "order: numbers by size");
  d8test::Check(detail::CompareValues(sa, sb) == -1 && detail::CompareValues(sb, sa) == 1 && detail::CompareValues(sa, sa) == 0 && detail::CompareValues(sa, sab) == -1 && detail::CompareValues(sab, sa) == 1 && detail::CompareValues(sB, sa) == -1 && detail::CompareValues(Value::Of(""), sa) == -1, "order: texts by byte value");
}

// Cell and total texts. Oracle: the field's own settings applied in the order the Field comments give: the shown value is the stored value times the scale, written with the given places
// and the unit when the unit is shown; an undefined value shows the not-evaluated text ("-" unless set); a text shows as it is; a value that rounds to zero at the places shown (at
// ten places when none are given) shows the zero text when there is one. 0.256 with scale 100 and one place is 25.6; with the unit "m2" shown "25.6m2". 0.004 with two places is 0.00, which
// is zero, and 0.006 is 0.01, which is not. A total is the prefix, the number and the unit, and the suffix; a zero total shows the total's zero text (a grand total the grand zero text); a
// zero without its own text is written as a number. FindField gives the field of that name, or nothing.
D8_EXTRA_TEST(Sq25R4CellAndTotalTextsFollowTheFieldSettings) {
  Field f;
  f.name = "A";
  d8test::Check(detail::Plain(Value(), f) == "-" && detail::Plain(Value::Of("txt"), f) == "txt" && detail::Plain(Value::Of(2.5), f) == "2.5", "cell: not evaluated shows -, text as it is, a number in the shortest form");
  f.notEvaluated = "n/a";
  d8test::Check(detail::Plain(Value(), f) == "n/a" && detail::Plain(Value::Of(""), f).empty(), "cell: the not-evaluated text is the field's");
  Field g;
  g.scale = 100.0; g.decimals = 1;
  d8test::Check(detail::Plain(Value::Of(0.256), g) == "25.6" && detail::Plain(Value::Of(0.0), g) == "0.0" && detail::Plain(Value::Of(-0.256), g) == "-25.6", "cell: scale 100 and one place");
  g.unit = "m2";
  d8test::Check(detail::Plain(Value::Of(0.256), g) == "25.6", "cell: the unit is not shown unless asked");
  g.showUnit = true;
  d8test::Check(detail::Plain(Value::Of(0.256), g) == "25.6m2" && detail::Plain(Value::Of("txt"), g) == "txt" && detail::Plain(Value(), g) == "-", "cell: the unit follows a number only");
  Field z;
  z.decimals = 2;
  d8test::Check(detail::Plain(Value::Of(0.004), z) == "0.00" && detail::Plain(Value::Of(0.0), z) == "0.00", "cell: a zero is written as a number without a zero text");
  z.zeroValueText = true; z.zeroValue = "none";
  d8test::Check(detail::Plain(Value::Of(0.004), z) == "none" && detail::Plain(Value::Of(0.0), z) == "none" && detail::Plain(Value::Of(-0.004), z) == "none" && detail::Plain(Value::Of(0.006), z) == "0.01" && detail::Plain(Value::Of(-0.006), z) == "-0.01", "cell: what rounds to zero at the places shown gives the zero text");
  d8test::Check(detail::Plain(Value::Of("0"), z) == "0" && detail::Plain(Value(), z) == "-", "cell: the zero text is for numbers only");
  Field zn;
  zn.zeroValueText = true; zn.zeroValue = "none";
  d8test::Check(detail::Plain(Value::Of(1e-12), zn) == "none" && detail::Plain(Value::Of(1e-9), zn) == "1e-09" && detail::Plain(Value::Of(0.5), zn) == "0.5", "cell: with no places given zero is judged at ten places");
  Field t;
  t.decimals = 1; t.totalPrefix = "= "; t.totalSuffix = " tot";
  d8test::Check(detail::TotalText(12.5, t, false) == "= 12.5 tot" && detail::TotalText(12.5, t, true) == "= 12.5 tot" && detail::TotalText(-3.5, t, false) == "= -3.5 tot", "total: prefix, number, suffix");
  t.scale = 2.0; t.unit = "kg"; t.showUnit = true;
  d8test::Check(detail::TotalText(12.5, t, false) == "= 25.0kg tot", "total: the scale, then the unit before the suffix");
  Field tz;
  tz.decimals = 0;
  d8test::Check(detail::TotalText(0.0, tz, false) == "0" && detail::TotalText(0.0, tz, true) == "0" && detail::TotalText(0.4, tz, false) == "0", "total: a zero without zero texts is a number");
  tz.zeroTotalText = true; tz.zeroTotal = "no total";
  d8test::Check(detail::TotalText(0.0, tz, false) == "no total" && detail::TotalText(0.4, tz, false) == "no total" && detail::TotalText(0.0, tz, true) == "0" && detail::TotalText(0.6, tz, false) == "1", "total: the total's zero text is not used for a grand total");
  tz.zeroTotalText = false; tz.zeroGrandText = true; tz.zeroGrand = "no grand";
  d8test::Check(detail::TotalText(0.0, tz, true) == "no grand" && detail::TotalText(0.4, tz, true) == "no grand" && detail::TotalText(0.0, tz, false) == "0" && detail::TotalText(0.6, tz, true) == "1", "total: the grand zero text is not used for a total");
  tz.zeroTotalText = true;
  d8test::Check(detail::TotalText(0.0, tz, true) == "no grand" && detail::TotalText(0.0, tz, false) == "no total", "total: both zero texts side by side");
  Field tn;
  tn.zeroTotalText = true; tn.zeroTotal = "none";
  d8test::Check(detail::TotalText(1e-12, tn, false) == "none" && detail::TotalText(1e-9, tn, false) == "1e-09", "total: with no places given zero is judged at ten places");
  ScheduleDef d;
  Field p, q; p.name = "P"; q.name = "Q";
  d.fields = {p, q};
  d8test::Check(FindField(d, "Q") == &d.fields[1] && FindField(d, "P") == &d.fields[0] && FindField(d, "R") == nullptr && FindField(d, "") == nullptr, "find field: by name, nothing for an unknown name");
}

namespace {
using dino8::kernel::bimdoc::Aggregate;
using dino8::kernel::bimdoc::BuildSchedule;
using dino8::kernel::bimdoc::Condition;
using dino8::kernel::bimdoc::Op;
using dino8::kernel::bimdoc::Prepare;
using dino8::kernel::bimdoc::Row;
using dino8::kernel::bimdoc::ScheduleDef;
using dino8::kernel::bimdoc::ScheduleResult;
using dino8::kernel::bimdoc::SortKey;
using dino8::kernel::bimdoc::MergeShow;

Field Pf(const std::string& n, int decimals = -1) { Field f; f.name = n; f.decimals = decimals; return f; }
Record Rc(std::initializer_list<std::pair<const char*, Value>> kv) {
  Record r;
  for (const auto& p : kv) r[p.first] = p.second;
  return r;
}
Value Sv(const char* s) { return Value::Of(s); }
Value Nv(double d) { return Value::Of(d); }
std::string Join(const Row& r) {
  std::string o;
  for (size_t i = 0; i < r.cells.size(); ++i) o += (i ? "|" : "") + r.cells[i];
  return o;
}
std::string Rows(const ScheduleResult& s) {
  std::string o;
  for (const Row& r : s.rows) o += Join(r) + ";";
  return o;
}
}  // namespace

// Rows that are merged (itemize off). Oracle: rows whose fields agree (the fields marked "ignored when deciding" and the count excepted) are one row, in the order of the first record; the
// row shows a field's value when the records agree, nothing when they do not (Uniform), the sum for Sum (a record without a number makes the sum not evaluated), or the list of the distinct
// values in order of first appearance, each with its number in brackets, joined by the list separator (List). Records (Type, W, H, Id): (A,2,3,d1) (A,2,3,d2) (B,1,2,d3) (B,5,-,d4).
// Merged by Type, W, H: three rows: A|2|3 with count 2, B|1|2 with 1, B|5|- with 1 (the missing H is the not-evaluated text; a row of one record shows its plain value, here d3 and d4); Id as a list: "d1 (1), d2 (1)", with the quantity off and the separator
// "; " "d1; d2", two equal values "d1 (2)", values d1 d2 d1 "d1 (2), d2 (1)".
D8_EXTRA_TEST(Sq25R4MergedRowsShowUniformSumAndListValues) {
  std::vector<Record> recs = {Rc({{"Type", Sv("A")}, {"W", Nv(2)}, {"H", Nv(3)}, {"Id", Sv("d1")}}), Rc({{"Type", Sv("A")}, {"W", Nv(2)}, {"H", Nv(3)}, {"Id", Sv("d2")}}),
                              Rc({{"Type", Sv("B")}, {"W", Nv(1)}, {"H", Nv(2)}, {"Id", Sv("d3")}}), Rc({{"Type", Sv("B")}, {"W", Nv(5)}, {"Id", Sv("d4")}})};
  ScheduleDef d;
  d.itemize = false;
  Field id = Pf("Id"); id.mergeAny = true; id.mergeShow = MergeShow::List;
  Field n = Pf("N"); n.kind = FieldKind::Count;
  d.fields = {Pf("Type"), Pf("W"), Pf("H"), id, n};
  SortKey k; k.field = "Type";
  d.sort = {k};
  ScheduleResult r = BuildSchedule(d, recs);
  d8test::Check(r.ok && Rows(r) == "A|2|3|d1 (1), d2 (1)|2;B|1|2|d3|1;B|5|-|d4|1;", ("merged rows: " + Rows(r)).c_str());
  d8test::Check(r.rows.size() == 3 && r.rows[0].count == 2 && r.rows[1].count == 1 && r.rows[0].recordIdx.size() == 2 && r.rows[0].recordIdx[0] == 0 && r.rows[0].recordIdx[1] == 1, "merged rows: the row counts and lists its records");
  d.fields[3].mergeAppendQuantity = false; d.fields[3].listSeparator = "; ";
  d8test::Check(Rows(BuildSchedule(d, recs)) == "A|2|3|d1; d2|2;B|1|2|d3|1;B|5|-|d4|1;", "merged rows: list without the quantity and with a separator");
  d.fields[3].mergeAppendQuantity = true; d.fields[3].listSeparator = ", ";
  recs[1]["Id"] = Sv("d1");
  d8test::Check(Rows(BuildSchedule(d, recs)).rfind("A|2|3|d1 (2)|2;", 0) == 0, "merged rows: two equal values are one entry with 2");
  recs.push_back(Rc({{"Type", Sv("A")}, {"W", Nv(2)}, {"H", Nv(3)}, {"Id", Sv("d2")}}));
  recs.push_back(Rc({{"Type", Sv("A")}, {"W", Nv(2)}, {"H", Nv(3)}, {"Id", Sv("d1")}}));
  d8test::Check(Rows(BuildSchedule(d, recs)).rfind("A|2|3|d1 (3), d2 (1)|4;", 0) == 0, "merged rows: d1 d1 d2 d1 is d1 (3), d2 (1), in order of first appearance");
  // Sum and Uniform for a field that is ignored when records are compared
  std::vector<Record> w = {Rc({{"Type", Sv("A")}, {"W", Nv(2)}}), Rc({{"Type", Sv("A")}, {"W", Nv(3)}}), Rc({{"Type", Sv("A")}, {"W", Nv(4.5)}})};
  ScheduleDef s;
  s.itemize = false;
  Field ws = Pf("W", 1); ws.mergeAny = true; ws.mergeShow = MergeShow::Sum;
  s.fields = {Pf("Type"), ws};
  d8test::Check(Rows(BuildSchedule(s, w)) == "A|9.5;", ("merged rows: the sum of 2, 3 and 4.5 is 9.5: " + Rows(BuildSchedule(s, w))).c_str());
  s.fields[1].mergeShow = MergeShow::Uniform;
  d8test::Check(Rows(BuildSchedule(s, w)) == "A|;", "merged rows: values that differ show nothing in Uniform mode");
  w[1]["W"] = Nv(2); w[2]["W"] = Nv(2);
  d8test::Check(Rows(BuildSchedule(s, w)) == "A|2.0;", "merged rows: values that agree show as one value");
  s.fields[1].mergeShow = MergeShow::Sum;
  w[2].erase("W");
  d8test::Check(Rows(BuildSchedule(s, w)) == "A|-;", "merged rows: a record without a number makes the sum not evaluated");
  // a different value of a field that counts means two rows
  w[2]["Type"] = Sv("B"); w[2]["W"] = Nv(7);
  d8test::Check(Rows(BuildSchedule(s, w)) == "A|4.0;B|7.0;", "merged rows: other Type, other row; the sum is by row");
}

// Totals. Oracle: sums by hand. Records (Floor, Area): (1,10) (1,5) (2,7) (3,-). Sorted by Floor with footers and a grand total; Area has one place: footers: floor 1 total 15.0 / min 5.0 / max 10.0 / min-max
// "5.0 - 10.0"; floor 2 total 7.0 and min-max "7.0 - 7.0"; floor 3 has no number, so "-" (not evaluated); the grand total 22.0 (min 5.0, max 10.0, min-max "5.0 - 10.0") with the count of all four
// records. A field without an aggregate has an empty cell in footers and totals, a hidden field has no cell, the count field has an empty cell. Rounded grand totals: three records of 0.4 with no
// places: the footer is the sum 1.2 shown "1" but with rounded grand totals every value is first rounded to 0, so the grand total is "0"; with the scale 2 and the values 0.3 (shown 0.6) the rounded
// values are 1 each (0.6 -> 1, taken back as 0.5), 1.5 in all, shown 3, while unrounded 0.9 is shown 1.8 -> "2".
D8_EXTRA_TEST(Sq25R4FootersAndGrandTotalsAggregateTheShownValues) {
  std::vector<Record> recs = {Rc({{"Floor", Nv(1)}, {"Area", Nv(10)}}), Rc({{"Floor", Nv(1)}, {"Area", Nv(5)}}), Rc({{"Floor", Nv(2)}, {"Area", Nv(7)}}), Rc({{"Floor", Nv(3)}})};
  const Aggregate aggs[] = {Aggregate::Total, Aggregate::Min, Aggregate::Max, Aggregate::MinMax};
  const char* floor1[] = {"15.0", "5.0", "10.0", "5.0 - 10.0"};
  const char* floor2[] = {"7.0", "7.0", "7.0", "7.0 - 7.0"};
  const char* grand[] = {"22.0", "5.0", "10.0", "5.0 - 10.0"};
  for (int a = 0; a < 4; ++a) {
    ScheduleDef d;
    Field area = Pf("Area", 1); area.aggregate = aggs[a];
    d.fields = {Pf("Floor"), area};
    SortKey k; k.field = "Floor"; k.footer = true;
    d.sort = {k};
    d.grandTotal = true;
    ScheduleResult r = BuildSchedule(d, recs);
    d8test::Check(r.rows.size() == 8, "footers: four data rows, three footers and a grand total");
    if (r.rows.size() != 8) continue;
    d8test::Check(r.rows[2].kind == Row::GroupFooter && r.rows[2].label == "1" && r.rows[2].count == 2 && r.rows[2].cells[0].empty() && r.rows[2].cells[1] == floor1[a], (std::string("footers: floor 1, aggregate ") + std::to_string(a) + ": " + Join(r.rows[2])).c_str());
    d8test::Check(r.rows[4].kind == Row::GroupFooter && r.rows[4].label == "2" && r.rows[4].count == 1 && r.rows[4].cells[1] == floor2[a], (std::string("footers: floor 2, aggregate ") + std::to_string(a)).c_str());
    d8test::Check(r.rows[6].kind == Row::GroupFooter && r.rows[6].label == "3" && r.rows[6].cells[1] == "-", "footers: a floor with no number shows not evaluated");
    d8test::Check(r.rows[7].kind == Row::GrandTotal && r.rows[7].label == "Grand total" && r.rows[7].count == 4 && r.rows[7].cells[1] == grand[a] && r.rows[7].cells[0].empty(), (std::string("footers: grand total, aggregate ") + std::to_string(a) + ": " + Join(r.rows[7])).c_str());
  }
  // no aggregate, hidden and count fields
  ScheduleDef d;
  Field none = Pf("Area", 1);
  Field hid = Pf("Floor"); hid.hidden = true; hid.aggregate = Aggregate::Total;
  Field cnt = Pf("N"); cnt.kind = FieldKind::Count; cnt.aggregate = Aggregate::Total;
  d.fields = {hid, none, cnt};
  SortKey k; k.field = "Floor"; k.footer = true;
  d.sort = {k};
  d.grandTotal = true;
  ScheduleResult r = BuildSchedule(d, recs);
  d8test::Check(r.rows.size() == 8 && r.rows[0].cells.size() == 2 && r.rows[2].cells.size() == 2 && r.rows[2].cells[0].empty() && r.rows[2].cells[1].empty() && r.rows[7].cells.size() == 2, "footers: a hidden field has no cell and a field without an aggregate has an empty one");
  d8test::Check(r.rows[0].cells[0] == "10.0" && r.rows[0].cells[1] == "1" && r.rows[7].cells[1].empty(), "footers: data cells of a count field give the number of records in the row");
  // rounded grand totals
  std::vector<Record> tiny = {Rc({{"Floor", Nv(1)}, {"Area", Nv(0.4)}}), Rc({{"Floor", Nv(1)}, {"Area", Nv(0.4)}}), Rc({{"Floor", Nv(1)}, {"Area", Nv(0.4)}})};
  ScheduleDef t;
  Field ta = Pf("Area", 0); ta.aggregate = Aggregate::Total;
  t.fields = {Pf("Floor"), ta};
  SortKey fk; fk.field = "Floor"; fk.footer = true;
  t.sort = {fk};
  t.grandTotal = true;
  ScheduleResult t1 = BuildSchedule(t, tiny);
  d8test::Check(t1.rows.size() == 5 && t1.rows[3].cells[1] == "1" && t1.rows[4].cells[1] == "1", "totals: unrounded the footer and the grand total are 1.2, shown 1");
  t.roundedGrandTotals = true;
  ScheduleResult t2 = BuildSchedule(t, tiny);
  d8test::Check(t2.rows.size() == 5 && t2.rows[3].cells[1] == "1" && t2.rows[4].cells[1] == "0", "totals: with rounded grand totals the footer stays 1 and the grand total is 0");
  std::vector<Record> scaled = {Rc({{"Floor", Nv(1)}, {"Area", Nv(0.3)}}), Rc({{"Floor", Nv(1)}, {"Area", Nv(0.3)}}), Rc({{"Floor", Nv(1)}, {"Area", Nv(0.3)}})};
  t.fields[1].scale = 2.0;
  d8test::Check(BuildSchedule(t, scaled).rows[4].cells[1] == "3", "totals: scale 2, rounded grand total of three 0.3 is 3");
  t.roundedGrandTotals = false;
  d8test::Check(BuildSchedule(t, scaled).rows[4].cells[1] == "2", "totals: scale 2, unrounded grand total of three 0.3 is 1.8, shown 2");
  t.roundedGrandTotals = true; t.fields[1].decimals = -1;
  d8test::Check(BuildSchedule(t, scaled).rows[4].cells[1] == "1.8", "totals: with no places given nothing is rounded: 1.8");
}

// Percentages, filters, sheets and selections. Oracle: arithmetic and the field descriptions. Records (Zone, Area): (A,10) (A,30) (B,5) (C,0). A share is 100 x the value over the sum of the
// group (all filtered records when no group is named): by zone A 25.0 and 75.0, B 100.0, C not evaluated (sum 0); over the whole schedule 10/45 = 22.2, 66.7, 11.1 and 0 -> 0.0 (the sum is 45).
// Filters keep the records for which all conditions hold (Area > 6 keeps 10 and 30; a ninth filter is refused with at most 8); the sheet filter keeps a record whose Sheets list ("A101;A102") holds the sheet as a whole
// entry ("A102" is in it, "A10" and "A1020" are not); a selection keeps the records whose id field is selected (ids that are numbers are compared as their shortest text: 12 is "12").
D8_EXTRA_TEST(Sq25R4PercentFiltersSheetsAndSelectionsPickTheRecords) {
  std::vector<Record> recs = {Rc({{"Zone", Sv("A")}, {"Area", Nv(10)}, {"Id", Sv("a1")}, {"Sheets", Sv("A101;A102")}}), Rc({{"Zone", Sv("A")}, {"Area", Nv(30)}, {"Id", Sv("a2")}, {"Sheets", Sv("A1020")}}),
                              Rc({{"Zone", Sv("B")}, {"Area", Nv(5)}, {"Id", Nv(12)}, {"Sheets", Sv("A10")}}), Rc({{"Zone", Sv("C")}, {"Area", Nv(0)}, {"Id", Sv("c1")}})};
  ScheduleDef d;
  Field share = Pf("Share", 1); share.kind = FieldKind::Percent; share.percentOf = "Area"; share.percentBy = "Zone";
  d.fields = {Pf("Zone"), Pf("Area"), share};
  d8test::Check(Rows(BuildSchedule(d, recs)) == "A|10|25.0;A|30|75.0;B|5|100.0;C|0|-;", ("percent by zone: " + Rows(BuildSchedule(d, recs))).c_str());
  d.fields[2].percentBy.clear();
  d8test::Check(Rows(BuildSchedule(d, recs)) == "A|10|22.2;A|30|66.7;B|5|11.1;C|0|0.0;", ("percent of the whole: " + Rows(BuildSchedule(d, recs))).c_str());
  Condition big; big.field = "Area"; big.op = Op::Gt; big.value = Nv(6);
  d.filters = {big};
  d8test::Check(Rows(BuildSchedule(d, recs)) == "A|10|25.0;A|30|75.0;", ("the filter keeps what is above 6 and the shares count the kept ones only: " + Rows(BuildSchedule(d, recs))).c_str());
  ScheduleDef plain;
  plain.fields = {Pf("Zone")};
  plain.filters.assign(8, big);
  ScheduleResult eight = BuildSchedule(plain, recs);
  d8test::Check(eight.ok && eight.rows.size() == 2, "filters: eight filters are accepted");
  plain.filters.assign(9, big);
  ScheduleResult nine = BuildSchedule(plain, recs);
  d8test::Check(!nine.ok && nine.error == "at most 8 filters" && nine.rows.empty(), "filters: nine are refused with the error 'at most 8 filters'");
  Condition zoneA; zoneA.field = "Zone"; zoneA.op = Op::Eq; zoneA.value = Sv("A");
  plain.filters = {big, zoneA};
  d8test::Check(Rows(BuildSchedule(plain, recs)) == "A;A;", "filters: all of them must hold");
  plain.filters = {zoneA, big};
  d8test::Check(BuildSchedule(plain, recs).rows.size() == 2, "filters: the order does not matter");
  plain.filters.clear();
  plain.filterBySheet = true; plain.sheet = "A102";
  d8test::Check(Rows(BuildSchedule(plain, recs)) == "A;", "sheet: only the record that lists A102 as a whole entry");
  plain.sheet = "A10";
  d8test::Check(Rows(BuildSchedule(plain, recs)) == "B;", "sheet: A10 is the entry of one record and not a prefix match");
  plain.sheet = "A1020";
  d8test::Check(Rows(BuildSchedule(plain, recs)) == "A;", "sheet: A1020");
  plain.sheet = "A101";
  d8test::Check(Rows(BuildSchedule(plain, recs)) == "A;", "sheet: the first entry of a list is found");
  plain.sheet = "A1";
  d8test::Check(BuildSchedule(plain, recs).rows.empty(), "sheet: a part of an entry is not found");
  plain.filterBySheet = false; plain.selectedOnly = true; plain.selection = {"a2", "12"};
  d8test::Check(Rows(BuildSchedule(plain, recs)) == "A;B;", "selection: a2 and the number 12 (as the text 12)");
  plain.selection = {"c1"};
  d8test::Check(Rows(BuildSchedule(plain, recs)) == "C;", "selection: c1");
  plain.selection.clear();
  d8test::Check(BuildSchedule(plain, recs).rows.empty(), "selection: nothing selected, nothing kept");
  plain.idField = "Zone"; plain.selection = {"B"};
  d8test::Check(Rows(BuildSchedule(plain, recs)) == "B;", "selection: another id field");
}

// Computed fields. Oracle: the field descriptions of the engine and arithmetic. Fields in order: Width (2), Height (3) given, Area formula Width*Height = 6, Label combined: the parts Width (one place,
// prefix "w=") and Height (no places, prefix "h=") joined by " x " is "w=2.0 x h=3". A formula may use a formula field declared later: F1 = F2 + 1 with F2 = 2 Width is 2 x 4 + 1 = 9 for Width 4 (and
// 2 x 4 = 8 for F2); a field that depends on itself never gets a value (shown "-"); a formula whose own name the record already holds reads that value (Area 99 with the formula Area/3 gives 33). The number of
// formula evaluations is counted: F1, F2 in the first pass (2), then F1 again (1) when it was not defined, and nothing more (3 in all for one record); the self-dependent field G is tried in the first pass and once more (2).
D8_EXTRA_TEST(Sq25R4FormulaAndCombinedFieldsAreEvaluatedInOrder) {
  std::vector<Record> recs = {Rc({{"Width", Nv(2)}, {"Height", Nv(3)}})};
  ScheduleDef d;
  Field area = Pf("Area"); area.kind = FieldKind::Formula; area.formula = "Width*Height";
  Field label = Pf("Label"); label.kind = FieldKind::Combined; label.separator = " x ";
  CombinedPart pw; pw.field = "Width"; pw.prefix = "w="; pw.suffix = ""; pw.decimals = 1;
  CombinedPart ph; ph.field = "Height"; ph.prefix = "h="; ph.suffix = "!"; ph.decimals = 0;
  label.parts = {pw, ph};
  d.fields = {Pf("Width"), Pf("Height"), area, label};
  d8test::Check(Rows(BuildSchedule(d, recs)) == "2|3|6|w=2.0 x h=3!;", ("formula and combined fields: " + Rows(BuildSchedule(d, recs))).c_str());
  std::vector<Record> w = {Rc({{"Width", Nv(4)}})};
  ScheduleDef later;
  Field f1 = Pf("F1"); f1.kind = FieldKind::Formula; f1.formula = "F2+1";
  Field f2 = Pf("F2"); f2.kind = FieldKind::Formula; f2.formula = "Width*2";
  later.fields = {f1, f2};
  int evals = 0;
  std::vector<Record> out = Prepare(later, w, &evals);
  d8test::Check(out.size() == 1 && out[0]["F1"].kind == Value::Num && out[0]["F1"].n == 9.0 && out[0]["F2"].n == 8.0, "formula fields: F1 = F2 + 1 uses the later field: 9 and 8");
  d8test::Check(evals == 3, ("formula fields: three evaluations in all, got " + std::to_string(evals)).c_str());
  ScheduleDef self;
  Field g = Pf("G"); g.kind = FieldKind::Formula; g.formula = "G+1";
  self.fields = {g};
  evals = 0;
  out = Prepare(self, w, &evals);
  d8test::Check(!out[0]["G"].Defined() && evals == 2 && Rows(BuildSchedule(self, w)) == "-;", "formula fields: a field that depends on itself stays not evaluated");
  std::vector<Record> held = {Rc({{"Area", Nv(99)}})};
  ScheduleDef own;
  Field oa = Pf("Area"); oa.kind = FieldKind::Formula; oa.formula = "Area/3";
  own.fields = {oa};
  out = Prepare(own, held, &evals);
  d8test::Check(out[0]["Area"].n == 33.0, "formula fields: the field's own name is read as the value the record holds and replaced once");
  Field bad = Pf("Bad"); bad.kind = FieldKind::Formula; bad.formula = "1+";
  ScheduleDef broken;
  broken.fields = {bad};
  d8test::Check(Rows(BuildSchedule(broken, w)) == "-;", "formula fields: a formula that is not well formed gives not evaluated");
  // the combined field is declared after a formula that uses it: the formula does not see it
  Field comb = Pf("C"); comb.kind = FieldKind::Combined; comb.separator = ""; CombinedPart pc; pc.field = "Width"; pc.decimals = 0; comb.parts = {pc};
  Field useC = Pf("U"); useC.kind = FieldKind::Formula; useC.formula = "C";
  ScheduleDef order;
  order.fields = {useC, comb};
  d8test::Check(Rows(BuildSchedule(order, w)) == "-|4;", ("a combined field declared later is not visible to the formula: " + Rows(BuildSchedule(order, w))).c_str());
  order.fields = {comb, useC};
  d8test::Check(Rows(BuildSchedule(order, w)) == "4|4;", ("a combined field declared before is visible: " + Rows(BuildSchedule(order, w))).c_str());
}
