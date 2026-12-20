// SQ8 bim: table cell formulas and data formats of include/dino8/kernel/bim8_table.h. Expected values are hand arithmetic written next to each
// check; the dates were counted with an independent calendar (serial 25569 = 1970-01-01, 45292 = 2024-01-01, 45351 = 2024-02-29).
#include <cmath>
#include <string>

#include "dino8/kernel/bim8_table.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim8;

bool Num(const Table& t, const char* ref, double want, double tol = 1e-12) {
  const CellValue v = t.Value(ref);
  return v.kind == CellValue::Number && std::fabs(v.num - want) <= tol;
}
bool Err(const Table& t, const char* ref, const char* code) {
  const CellValue v = t.Value(ref);
  return v.kind == CellValue::Error && v.text == code;
}

// D8-AUTOCAD-TEXT-0023 (narrowed): "Allow table cells to contain formulas (sum, average, count, cell references such as A1, ranges, and + - * /
// operators), with a data type and format such as angle, date, decimal number or text." (live fields in cells are open row D8-AUTOCAD-SPLIT-7501)
// Oracle by hand, table with column C = 1, 2, 3 (rows 2..4) and a header text in C1:
//  1 SUM(C2:C4) = 6; after C3 is edited to 5 it is 1 + 5 + 3 = 9 (recomputed); AVERAGE of 1, 5, 3 = 3; COUNT(C1:C4) = 3 (the header text is not counted)
//  2 A1 = 2, B1 = 3: A1+B1*4 = 14, (A1+B1)*4 = 20, A1-B1-1 = -2, 8/4/2 = 1, -A1 = -2, A1/B1 = 0.6667; blanks in a formula are ignored
//  3 range corners in any order (C4:C2 = C2:C4), a two-dimensional range A1:B2 sums its four cells (2+3+4+5 = 14), function names in any letter case,
//    several arguments: SUM(A1, B1, 10) = 15, SUM(A1:B1, 10*2) = 25, SUM() = 0
//  4 an empty cell is 0 in arithmetic: K19+1 = 1; an empty range has COUNT 0 and SUM 0
//  5 errors: A1/0 = #DIV/0; AVERAGE of an empty range = #DIV/0; a cell outside the table = #REF; an unknown function = #NAME; "=1+" = #SYNTAX; A1+C1 (text) =
//    #VALUE; a cell that refers to itself = #CYCLE, also through two cells; an error operand is the result: A1+(1/0) = #DIV/0; SUM over a range with an error cell
//  6 content outside the table (AA1, A99, 1A) is refused
//  7 a chain A = 1, B = A + 1, C = B + 1 gives 3; changing A to 10 gives 12
//  8 formats: decimal 2 of 2/3 = "0.67", decimal 3 of 6 = "6.000", decimal 0 of 2.6 = "3", a tiny negative with 2 decimals = "0.00"; angle with 1 decimal of 45.5 =
//    "45.5" + degree sign; general 6 = "6" and 0.1 + 0.2 = "0.3"; date: 45292 = "2024-01-01", pattern "dd MMM yyyy" of 45351 = "29 Feb 2024", "dd/MM/yy" = "29/02/24",
//    25569 = "1970-01-01", 36526 = "2000-01-01", a formula C2 + 30 over 45292 = 45322 = "2024-01-31"; a text cell shows its text; an error cell shows its code
D8_EXTRA_TEST(Sq8BimTableCellFormulas) {
  Table t(20, 6);
  t.Set("C1", "Weight");
  t.Set("C2", "1");
  t.Set("C3", "2");
  t.Set("C4", "3");
  t.Set("C5", "=Sum(C2:C4)");
  d8test::Check(Num(t, "C5", 6.0), "table: SUM(C2:C4) over 1, 2, 3 is 6");
  t.Set("C3", "5");
  d8test::Check(Num(t, "C5", 9.0) && t.Display("C5") == "9", "table: editing C3 to 5 recomputes the sum (1 + 5 + 3 = 9)");
  t.Set("D1", "=AVERAGE(C2:C4)");
  t.Set("D2", "=COUNT(C1:C4)");
  d8test::Check(Num(t, "D1", 3.0) && Num(t, "D2", 3.0), "table: AVERAGE of 1, 5, 3 is 3; COUNT of the header and three numbers is 3");
  Table a(20, 12);
  a.Set("A1", "2");
  a.Set("B1", "3");
  a.Set("A2", "4");
  a.Set("B2", "5");
  a.Set("E1", "=A1+B1*4");
  a.Set("E2", "=(A1+B1)*4");
  a.Set("E3", "=A1-B1-1");
  a.Set("E4", "=8/4/2");
  a.Set("E5", "=-A1");
  a.Set("E6", "=A1/B1");
  a.Set("E7", "=  A1 +  B1  ");
  d8test::Check(Num(a, "E1", 14.0) && Num(a, "E2", 20.0) && Num(a, "E3", -2.0) && Num(a, "E4", 1.0) && Num(a, "E5", -2.0) && Num(a, "E6", 2.0 / 3.0) && Num(a, "E7", 5.0), "table: precedence and association: 14, 20, -2, 1, -2, 0.6667, 5");
  a.Set("F1", "=SUM(A1:B2)");
  a.Set("F2", "=SUM(B2:A1)");
  a.Set("F3", "=sum(A1, B1, 10)");
  a.Set("F4", "=SUM(A1:B1, 10*2)");
  a.Set("F5", "=SUM()");
  a.Set("F6", "=Average(A1:B1)");
  d8test::Check(Num(a, "F1", 14.0) && Num(a, "F2", 14.0) && Num(a, "F3", 15.0) && Num(a, "F4", 25.0) && Num(a, "F5", 0.0) && Num(a, "F6", 2.5), "table: 2-D range 14, reversed corners 14, SUM(A1, B1, 10) 15, SUM(A1:B1, 10*2) 25, SUM() 0, AVERAGE 2.5");
  a.Set("E8", "=K19+1");
  a.Set("E9", "=SUM(D1:D3)");
  a.Set("E10", "=COUNT(D1:D3)");
  a.Set("E11", "=AVERAGE(D1:D3)");
  d8test::Check(Num(a, "E8", 1.0) && Num(a, "E9", 0.0) && Num(a, "E10", 0.0) && Err(a, "E11", "#DIV/0"), "table: an empty cell is 0 in arithmetic; an empty range sums 0, counts 0 and has no average");
  a.Set("C1", "label");
  a.Set("G1", "=A1/0");
  a.Set("G2", "=A99");
  a.Set("G3", "=Foo(A1)");
  a.Set("G4", "=1+");
  a.Set("G5", "=A1+C1");
  a.Set("G6", "=G6+1");
  a.Set("G7", "=G8");
  a.Set("G8", "=G7");
  a.Set("G9", "=A1+(1/0)");
  a.Set("G10", "=SUM(G1:G2)");
  a.Set("G11", "=(A1+2");
  a.Set("G12", "=A1 B1");
  d8test::Check(Err(a, "G1", "#DIV/0") && Err(a, "G2", "#REF") && Err(a, "G3", "#NAME") && Err(a, "G4", "#SYNTAX") && Err(a, "G5", "#VALUE"), "table: #DIV/0, #REF, #NAME, #SYNTAX and #VALUE");
  d8test::Check(Err(a, "G6", "#CYCLE") && Err(a, "G7", "#CYCLE") && Err(a, "G8", "#CYCLE") && Err(a, "G9", "#DIV/0") && Err(a, "G10", "#DIV/0") && Err(a, "G11", "#SYNTAX") && Err(a, "G12", "#SYNTAX"), "table: a cell that refers to itself, or through another, is #CYCLE; an error operand is the result");
  d8test::Check(!a.Set("AA1", "1") && !a.Set("A99", "1") && !a.Set("1A", "1") && !a.Set("", "1") && !a.Set("A0", "1") && !a.Set("M1", "1") && !a.Set("A21", "1") && a.Set("L20", "1") && a.Set("A1", "2"), "table: cells outside the table are refused; the last cell is accepted");
  Table c(20, 6);
  c.Set("A1", "1");
  c.Set("B1", "=A1+1");
  c.Set("C1", "=B1+1");
  c.Set("D1", "=B1+C1");
  const bool first = Num(c, "C1", 3.0) && Num(c, "D1", 5.0);
  c.Set("A1", "10");
  d8test::Check(first && Num(c, "C1", 12.0) && Num(c, "D1", 23.0), "table: a chain of formulas follows the edited cell: 3, then 12; a cell reached twice (B1 and through C1) is not a cycle: 5, then 23");
  // typed content
  Table ty(20, 6);
  ty.Set("A1", "1e3"); ty.Set("A2", "12abc"); ty.Set("A3", "-5"); ty.Set("A4", "0.25"); ty.Set("A5", "x"); ty.Set("A6", "0x10");
  ty.Set("B1", "7"); ty.Set("B1", "");
  d8test::Check(Num(ty, "A1", 1000.0) && ty.Value("A2").kind == CellValue::Text && ty.Value("A2").text == "12abc" && Num(ty, "A3", -5.0) && Num(ty, "A4", 0.25) && ty.Value("A5").kind == CellValue::Text && ty.Value("A6").kind == CellValue::Text && ty.Value("B1").kind == CellValue::Empty, "table: typed content: 1e3, -5 and 0.25 are numbers; 12abc, x and 0x10 are text; an emptied cell is empty");
  // formats
  Table f(20, 6);
  f.Set("A1", "=2/3");
  f.Set("A2", "6");
  f.Set("A3", "2.6");
  f.Set("A4", "-0.001");
  f.Set("A5", "45.5");
  f.Set("A6", "=0.1+0.2");
  CellFormat d2; d2.type = CellType::Decimal; d2.decimals = 2;
  CellFormat d3 = d2; d3.decimals = 3;
  CellFormat d0 = d2; d0.decimals = 0;
  CellFormat an; an.type = CellType::Angle; an.decimals = 1;
  f.SetFormat("A1", d2); f.SetFormat("A2", d3); f.SetFormat("A3", d0); f.SetFormat("A4", d2); f.SetFormat("A5", an);
  d8test::Check(f.Display("A1") == "0.67" && f.Display("A2") == "6.000" && f.Display("A3") == "3" && f.Display("A4") == "0.00", "table: decimal number formats 0.67, 6.000, 3 and 0.00 (not -0.00)");
  d8test::Check(f.Display("A5") == "45.5\xC2\xB0" && f.Display("A2") != "6" && f.Display("A6") == "0.3", "table: angle 45.5 with the degree sign; general 0.1 + 0.2 reads 0.3");
  Table g(20, 6);
  g.Set("B1", "45292");
  g.Set("B2", "45351");
  g.Set("B3", "25569");
  g.Set("B4", "36526");
  g.Set("B5", "=B1+30");
  g.Set("B6", "plain text");
  g.Set("B7", "=1/0");
  CellFormat dt; dt.type = CellType::Date;
  CellFormat dt2 = dt; dt2.date_pattern = "dd MMM yyyy";
  CellFormat dt3 = dt; dt3.date_pattern = "dd/MM/yy";
  g.SetFormat("B1", dt); g.SetFormat("B2", dt2); g.SetFormat("B3", dt); g.SetFormat("B4", dt); g.SetFormat("B5", dt);
  d8test::Check(g.Display("B1") == "2024-01-01" && g.Display("B2") == "29 Feb 2024" && g.Display("B3") == "1970-01-01" && g.Display("B4") == "2000-01-01" && g.Display("B5") == "2024-01-31", "table: date formats 2024-01-01, 29 Feb 2024, 1970-01-01, 2000-01-01, and a formula result 2024-01-31");
  g.SetFormat("B2", dt3);
  CellFormat tx; tx.type = CellType::Text;
  g.SetFormat("B6", tx);
  d8test::Check(g.Display("B2") == "29/02/24" && g.Display("B6") == "plain text" && g.Display("B7") == "#DIV/0" && g.Display("B9").empty(), "table: pattern dd/MM/yy gives 29/02/24; a text cell shows its text; an error cell its code; an empty cell nothing");
  CellFormat bad = d2; bad.decimals = 9;
  CellFormat nopat = dt; nopat.date_pattern = "";
  d8test::Check(!f.SetFormat("A1", bad) && !f.SetFormat("A1", nopat) && !f.SetFormat("ZZ", d2) && f.Display("A1") == "0.67", "table: a format with 9 decimals or no date pattern, or for a missing cell, is refused");
}

}  // namespace
