// SQ25 r4 test-repair squad: table cells with formulas and data formats (include/dino8/kernel/bim8_table.h), Register row D8-AUTOCAD-TEXT-0023. The earlier test checks the arithmetic,
// functions, errors and the common formats; these add the edges of the table (which references are inside it), how a cell's text is typed, every error code of a malformed formula, and the
// day-count dates over the whole calendar. The serial days were counted with an independent calendar (Python's datetime, day 0 = 1899-12-30, 25569 = 1970-01-01); every other
// expected value is spreadsheet arithmetic worked out in the comment.
#include <cmath>
#include <cstdio>
#include <string>

#include "dino8/kernel/bim8_table.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim8;

bool IsNum25(const Table& t, const char* ref, double want, double tol = 1e-12) {
  const CellValue v = t.Value(ref);
  return v.kind == CellValue::Number && std::fabs(v.num - want) <= tol;
}
bool IsErr25(const Table& t, const char* ref, const char* code) {
  const CellValue v = t.Value(ref);
  return v.kind == CellValue::Error && v.text == code;
}
bool IsText25(const Table& t, const char* ref, const char* text) {
  const CellValue v = t.Value(ref);
  return v.kind == CellValue::Text && v.text == text;
}
}  // namespace

// The edges of the table. Oracle: a reference is one capital letter A to Z and a row number from 1, inside the table of the given size: in a table of 20 rows and 12 columns L20 is the last
// cell, M1 (column 13) and A21 (row 21) are outside, A0 is no row, A, a1 (lower case), 1A and A1x are no references; leading zeros of the row are digits (A01 is A1); a row number above
// 100000 is refused. A reference outside is refused by Set and SetFormat, reads as #REF and shows #REF. Empty content removes the cell. A format needs 0 to 8 decimals and a pattern.
D8_EXTRA_TEST(Sq25R4TableReferencesAndFormatsAreCheckedAgainstTheTableSize) {
  Table t(20, 12);
  d8test::Check(t.Set("A1", "1") && t.Set("L20", "2") && t.Set("L1", "3") && t.Set("A20", "4") && t.Set("A01", "5") && t.Set("Z1", "x") == false, "table size: the corners are inside, column Z of 12 is outside");
  d8test::Check(!t.Set("M1", "1") && !t.Set("A21", "1") && !t.Set("A0", "1") && !t.Set("A", "1") && !t.Set("", "1") && !t.Set("a1", "1") && !t.Set("1A", "1") && !t.Set("A1x", "1") && !t.Set("A-1", "1") && !t.Set("AA1", "1") && !t.Set("A100001", "1") && !t.Set("A999999999999", "1") && !t.Set("[1", "1"), "table size: references outside or malformed are refused");
  d8test::Check(IsNum25(t, "A1", 5.0) && IsNum25(t, "L20", 2.0) && IsNum25(t, "L1", 3.0) && IsNum25(t, "A20", 4.0), "table size: A01 is A1 (the later value 5 stands); the corners hold their values");
  d8test::Check(IsErr25(t, "M1", "#REF") && IsErr25(t, "A21", "#REF") && IsErr25(t, "A0", "#REF") && IsErr25(t, "", "#REF") && IsErr25(t, "B", "#REF") && t.Display("M1") == "#REF" && t.Display("A21") == "#REF" && t.Display("") == "#REF", "table size: a reference outside reads and shows #REF");
  Table compact(3, 2);
  d8test::Check(compact.Set("B3", "1") && !compact.Set("C1", "1") && !compact.Set("B4", "1") && compact.Set("A1", "2"), "table size: 3 rows and 2 columns: B3 is the last cell");
  d8test::Check(IsNum25(t, "A1", 5.0) && t.Set("A1", "") && t.Value("A1").kind == CellValue::Empty && t.Display("A1").empty(), "table: empty content removes the cell");
  CellFormat f;
  d8test::Check(t.SetFormat("A1", f) && !t.SetFormat("M1", f) && !t.SetFormat("A21", f) && !t.SetFormat("", f), "format: set on a cell of the table only");
  f.decimals = 0;
  d8test::Check(t.SetFormat("A2", f), "format: 0 decimals");
  f.decimals = 8;
  d8test::Check(t.SetFormat("A2", f), "format: 8 decimals");
  f.decimals = 9;
  d8test::Check(!t.SetFormat("A2", f), "format: 9 decimals refused");
  f.decimals = -1;
  d8test::Check(!t.SetFormat("A2", f), "format: -1 decimals refused");
  f.decimals = 2; f.date_pattern = "";
  d8test::Check(!t.SetFormat("A2", f), "format: an empty date pattern refused");
  f.date_pattern = "dd";
  d8test::Check(t.SetFormat("A2", f), "format: a pattern is enough");
}

// How a cell's content is typed. Oracle: content starting with = is a formula; otherwise it is a number when all of it reads as one (digits, a sign, a point, an exponent: 1e3 is 1000,
// +5 is 5, -2.5, .5, 5.), and text in every other case: a space before or after, two points (1.2.3), a lone sign or e, "inf" and "nan" (letters outside the number letters), a number too
// big for a double (1e999), a comma. A text cell shows its text; a number cell with the general format shows at most ten digits (1234567.891234 is 1234567.891).
D8_EXTRA_TEST(Sq25R4TableContentIsTypedAsNumberTextOrFormula) {
  Table t(30, 6);
  struct Case { const char* content; bool number; double num; };
  const Case cases[] = {{"1e3", true, 1000.0}, {"+5", true, 5.0}, {"-2.5", true, -2.5}, {".5", true, 0.5}, {"5.", true, 5.0}, {"007", true, 7.0}, {"0", true, 0.0}, {"-0", true, 0.0}, {"1E2", true, 100.0}, {"2e-2", true, 0.02},
                        {" 5", false, 0}, {"5 ", false, 0}, {"1.2.3", false, 0}, {"-", false, 0}, {"e", false, 0}, {"1e", false, 0}, {"inf", false, 0}, {"nan", false, 0}, {"1e999", false, 0}, {"1,5", false, 0}, {"abc", false, 0}, {"5m", false, 0}, {"0x10", false, 0}, {"--5", false, 0}};
  int row = 1;
  for (const Case& c : cases) {
    char ref[8];
    std::snprintf(ref, sizeof ref, "A%d", row++);
    t.Set(ref, c.content);
    const CellValue v = t.Value(ref);
    d8test::Check(c.number ? (v.kind == CellValue::Number && std::fabs(v.num - c.num) <= 1e-15) : (v.kind == CellValue::Text && v.text == c.content), (std::string("typing: ") + c.content + (c.number ? " is a number" : " is text")).c_str());
  }
  t.Set("B1", "1234567.891234");
  d8test::Check(t.Display("B1") == "1234567.891" && t.Display("A11") == " 5" && t.Display("A21") == "abc", "typing: ten digits in the general format; a text cell shows its text");
  t.Set("B2", "=A1");
  t.Set("B3", "=A11");
  d8test::Check(IsNum25(t, "B2", 1000.0) && IsText25(t, "B3", " 5"), "typing: a formula that is just a reference passes number and text on");
}

// Every error code. Oracle: the list in the header of the file. #SYNTAX: nothing after =, a missing operand (1+, 2*), an unclosed bracket ((1 and SUM(1), a closing bracket too many (1)), a
// stray reference range outside a function (A1:A2), an unknown character (1 $ 2, 1;2), a name that is not a function and not a reference (A, AB1, 1A). #NAME: a word followed by a bracket
// that is not SUM, AVERAGE or COUNT (FOO(1)). #REF: a reference outside the table (Z1 in 6 columns, A31 in 30 rows) also inside a function. #DIV/0: a division by zero (1/0, 0/0, 5/(2-2)) and
// the average of no number. #VALUE: a text cell used in + - * / or by the unary minus, or as a plain argument of a function (SUM(A1) with text in A1) while a range skips it. #CYCLE: a cell
// that refers to itself, directly or through another. An error is passed on by every operand that has it (2*(1/0) is #DIV/0; the first error of the left operand wins over the right one).
D8_EXTRA_TEST(Sq25R4TableFormulaErrorsCarryTheirCodes) {
  Table t(30, 6);
  t.Set("A1", "text");
  t.Set("A2", "4");
  t.Set("A3", "6");
  struct Case { const char* formula; const char* code; };
  const Case errs[] = {{"=", "#SYNTAX"}, {"= ", "#SYNTAX"}, {"=1+", "#SYNTAX"}, {"=2*", "#SYNTAX"}, {"=(1", "#SYNTAX"}, {"=SUM(1", "#SYNTAX"}, {"=1)", "#SYNTAX"}, {"=A2:A3", "#SYNTAX"}, {"=1 $ 2", "#SYNTAX"}, {"=1;2", "#SYNTAX"},
                       {"=SUM(1;2)", "#SYNTAX"}, {"=A", "#SYNTAX"}, {"=AB1", "#SYNTAX"}, {"=1 2", "#SYNTAX"}, {"=()", "#SYNTAX"}, {"=SUM(,1)", "#SYNTAX"}, {"=*2", "#SYNTAX"}, {"=SUM(1,)", "#SYNTAX"},
                       {"=FOO(1)", "#NAME"}, {"=sumx(1)", "#NAME"}, {"=A2+FOO(1)", "#NAME"},
                       {"=Z1", "#REF"}, {"=A31", "#REF"}, {"=A0", "#REF"}, {"=SUM(Z1)", "#REF"}, {"=SUM(A1:Z9)", "#REF"}, {"=SUM(Z1:A2)", "#REF"}, {"=SUM(A2:A31)", "#REF"},
                       {"=1/0", "#DIV/0"}, {"=0/0", "#DIV/0"}, {"=5/(2-2)", "#DIV/0"}, {"=AVERAGE(B1:B3)", "#DIV/0"}, {"=AVERAGE(A1)", "#VALUE"}, {"=AVERAGE(A1:A1)", "#DIV/0"}, {"=A2/(A3-A3)", "#DIV/0"},
                       {"=A1+1", "#VALUE"}, {"=1+A1", "#VALUE"}, {"=A1*2", "#VALUE"}, {"=2/A1", "#VALUE"}, {"=-A1", "#VALUE"}, {"=SUM(A1)", "#VALUE"}, {"=SUM(1,A1)", "#VALUE"}, {"=COUNT(A1+1)", "#VALUE"},
                       {"=2*(1/0)", "#DIV/0"}, {"=(1/0)+A1", "#DIV/0"}, {"=A1+(1/0)", "#DIV/0"}, {"=-(1/0)", "#DIV/0"}, {"=SUM(1/0)", "#DIV/0"}, {"=SUM(A2:A3,1/0)", "#DIV/0"}};
  for (const Case& c : errs) {
    Table u(30, 6);
    u.Set("A1", "text"); u.Set("A2", "4"); u.Set("A3", "6");
    u.Set("C4", c.formula);
    d8test::Check(IsErr25(u, "C4", c.code) && u.Display("C4") == c.code, (std::string("error: ") + c.formula + " is " + c.code).c_str());
  }
  // a range skips the text, a function over a cell with text is an error, COUNT counts only numbers
  d8test::Check(IsNum25(t, "A2", 4.0), "setup");
  t.Set("D1", "=SUM(A1:A3)"); t.Set("D2", "=COUNT(A1:A3)"); t.Set("D3", "=AVERAGE(A1:A3)"); t.Set("D4", "=SUM(A1:A3, 10)"); t.Set("D5", "=COUNT(A1, A2, 7)");
  d8test::Check(IsNum25(t, "D1", 10.0) && IsNum25(t, "D2", 2.0) && IsNum25(t, "D3", 5.0) && IsNum25(t, "D4", 20.0), "functions over a range skip text: SUM 10, COUNT 2, AVERAGE 5, SUM with 10 is 20");
  d8test::Check(IsErr25(t, "D5", "#VALUE"), "COUNT with a text cell as a plain argument is #VALUE");
  // cycles
  t.Set("E1", "=E1");
  t.Set("E2", "=E3+1"); t.Set("E3", "=E4*2"); t.Set("E4", "=E2");
  t.Set("E5", "=SUM(E5:E6)");
  t.Set("E7", "=E1+1");
  d8test::Check(IsErr25(t, "E1", "#CYCLE") && IsErr25(t, "E2", "#CYCLE") && IsErr25(t, "E3", "#CYCLE") && IsErr25(t, "E4", "#CYCLE") && IsErr25(t, "E5", "#CYCLE") && IsErr25(t, "E7", "#CYCLE"), "cycles: direct, through two cells, through a range, and a cell that reads a cell in a cycle");
  t.Set("E1", "5");
  d8test::Check(IsNum25(t, "E1", 5.0) && IsNum25(t, "E7", 6.0), "cycles: breaking the cycle gives the values back");
  // a number that is read twice in one formula is not a cycle
  t.Set("F1", "2"); t.Set("F2", "=F1*F1+F1");
  d8test::Check(IsNum25(t, "F2", 6.0), "a cell used twice is not a cycle: 2*2+2");
  // numbers inside formulas
  t.Set("F3", "=1e2+.5"); t.Set("F4", "=2.5*4"); t.Set("F5", "=-(2+3)*-2"); t.Set("F6", "=10-2-3"); t.Set("F7", "=2*3+4*5"); t.Set("F8", "=100/4/5"); t.Set("F9", "=-3--3");
  d8test::Check(IsNum25(t, "F3", 100.5) && IsNum25(t, "F4", 10.0) && IsNum25(t, "F5", 10.0) && IsNum25(t, "F6", 5.0) && IsNum25(t, "F7", 26.0) && IsNum25(t, "F8", 5.0) && IsNum25(t, "F9", 0.0), "formula numbers: 1e2+.5, 2.5*4, -(2+3)*-2, 10-2-3, 2*3+4*5, 100/4/5, -3--3");
  // function names in any letter case, spaces inside the brackets
  t.Set("F10", "=SuM( A2 , A3 )"); t.Set("F11", "=aVeRaGe( A2:A3 )");
  d8test::Check(IsNum25(t, "F10", 10.0) && IsNum25(t, "F11", 5.0), "functions: any letter case and spaces inside the brackets");
}

// Data types and dates. Oracle: the serial day counts below were counted with Python's datetime from 1899-12-30; the engine must write the same civil date with the pattern letters: yyyy four
// digits, yy the last two, MMM the English month abbreviation, MM two digits, dd two digits, any other character as it is. 0 is 1899-12-30, -1 is 1899-12-29, 2 is 1900-01-01, 60 is 1900-02-28, 61
// 1900-03-01 (1900 is not a leap year in the calendar the day count uses), 25568 is 1969-12-31, 25569 is 1970-01-01, 36525 is 1999-12-31, 36585 is 2000-02-29, 36586 2000-03-01, 38537
// 2005-07-04, 73109 and 73110 2100-02-28 and 2100-03-01 (2100 is not a leap year), 182682 and 182683 2400-02-29 and 2400-03-01; the fraction of a day is dropped (45292.9 is 2024-01-01);
// the month names of 2023-01-15 ... 2023-12-15 are the twelve names in order. Decimal and angle: rounded with printf; a negative that rounds to zero shows no minus sign ("0.00"), also for the angle.
D8_EXTRA_TEST(Sq25R4TableDatesAndNumberFormatsFollowTheCalendar) {
  Table t(40, 4);
  struct D { const char* serial; const char* pattern; const char* want; };
  const D dates[] = {{"0", "yyyy-MM-dd", "1899-12-30"}, {"-1", "yyyy-MM-dd", "1899-12-29"}, {"2", "yyyy-MM-dd", "1900-01-01"}, {"60", "yyyy-MM-dd", "1900-02-28"}, {"61", "yyyy-MM-dd", "1900-03-01"},
                     {"25568", "yyyy-MM-dd", "1969-12-31"}, {"25569", "yyyy-MM-dd", "1970-01-01"}, {"36525", "yyyy-MM-dd", "1999-12-31"}, {"36585", "yyyy-MM-dd", "2000-02-29"}, {"36586", "yyyy-MM-dd", "2000-03-01"},
                     {"38537", "dd/MM/yy", "04/07/05"}, {"38537", "yyyyMMdd", "20050704"}, {"38537", "dd MMM yyyy", "04 Jul 2005"}, {"38537", "MMM", "Jul"}, {"38537", "yy", "05"}, {"38537", "d-M", "d-M"},
                     {"73109", "yyyy-MM-dd", "2100-02-28"}, {"73110", "yyyy-MM-dd", "2100-03-01"}, {"182682", "yyyy-MM-dd", "2400-02-29"}, {"182683", "yyyy-MM-dd", "2400-03-01"}, {"45292.9", "yyyy-MM-dd", "2024-01-01"},
                     {"45351", "dd.MM.yyyy", "29.02.2024"}, {"25569", "yy", "70"}, {"36525", "yy", "99"}, {"-1", "yy", "99"}, {"45292", "yyyy/yy/MMM/MM/dd", "2024/24/Jan/01/01"}};
  int row = 1;
  for (const D& d : dates) {
    char ref[8];
    std::snprintf(ref, sizeof ref, "A%d", row++);
    t.Set(ref, d.serial);
    CellFormat f; f.type = CellType::Date; f.date_pattern = d.pattern;
    t.SetFormat(ref, f);
    d8test::Check(t.Display(ref) == d.want, (std::string("date: ") + d.serial + " as " + d.pattern + " is " + d.want).c_str());
  }
  const char* months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  const int serial[] = {44941, 44972, 45000, 45031, 45061, 45092, 45122, 45153, 45184, 45214, 45245, 45275};
  for (int m = 0; m < 12; ++m) {
    char ref[8];
    std::snprintf(ref, sizeof ref, "B%d", m + 1);
    t.Set(ref, std::to_string(serial[m]));
    CellFormat f; f.type = CellType::Date; f.date_pattern = "MMM dd";
    t.SetFormat(ref, f);
    d8test::Check(t.Display(ref) == std::string(months[m]) + " 15", (std::string("date: month ") + std::to_string(m + 1) + " is " + months[m]).c_str());
  }
  // a formula result as a date, a text and an error as they are
  t.Set("C1", "=B1+1");
  CellFormat df; df.type = CellType::Date; df.date_pattern = "dd/MM/yyyy";
  t.SetFormat("C1", df);
  t.Set("C2", "word"); t.SetFormat("C2", df);
  t.Set("C3", "=1/0"); t.SetFormat("C3", df);
  t.SetFormat("C4", df);
  d8test::Check(t.Display("C1") == "16/01/2023" && t.Display("C2") == "word" && t.Display("C3") == "#DIV/0" && t.Display("C4").empty(), "date: a formula result is formatted, text and errors as they are, an empty cell shows nothing");
  // decimal and angle
  CellFormat dec; dec.type = CellType::Decimal; dec.decimals = 2;
  CellFormat ang; ang.type = CellType::Angle; ang.decimals = 1;
  CellFormat dec0; dec0.type = CellType::Decimal; dec0.decimals = 0;
  t.Set("D1", "-0.001"); t.SetFormat("D1", dec);
  t.Set("D2", "-0.04"); t.SetFormat("D2", ang);
  t.Set("D3", "-0.6"); t.SetFormat("D3", dec0);
  t.Set("D4", "-0.4"); t.SetFormat("D4", dec0);
  t.Set("D5", "1234.5678"); t.SetFormat("D5", dec);
  t.Set("D6", "90"); t.SetFormat("D6", ang);
  t.Set("D7", "-12.34"); t.SetFormat("D7", dec);
  t.Set("D8", "0"); t.SetFormat("D8", dec);
  t.Set("D9", "7"); CellFormat gen; t.SetFormat("D9", gen);
  CellFormat txt; txt.type = CellType::Text; t.Set("D10", "3.5"); t.SetFormat("D10", txt);
  d8test::Check(t.Display("D1") == "0.00" && t.Display("D2") == "0.0\xC2\xB0" && t.Display("D3") == "-1" && t.Display("D4") == "0" && t.Display("D5") == "1234.57" && t.Display("D6") == "90.0\xC2\xB0" && t.Display("D7") == "-12.34" && t.Display("D8") == "0.00" && t.Display("D9") == "7" && t.Display("D10") == "3.5",
                "formats: a negative rounding to zero shows no minus; angle with the degree sign; -0.6 with no decimals is -1; the text type shows a number in the general form");
}
