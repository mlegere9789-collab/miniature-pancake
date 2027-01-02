// SQ23 drafting: shape-file text, shape fonts, pen shifts for superscripts, and shape definitions made from geometry (cad2d_sq23_shape.h).
// Rows: D8-AUTOCAD-TEXT-0050 (SHP text fonts: shape numbers are character codes, shape 0 gives name, above, below and modes 0 or 2, shape 10 is the line feed that
// sets the line spacing), D8-AUTOCAD-TEXT-0057 (shapes that shift the pen up or down and scale the font, with the reverse codes, make superscripts and subscripts)
// and D8-AUTOCAD-EXPRESS-0038 (a shape made from lines and polylines, split into sub-shapes at the size limit, points and zero-length segments ignored).
// Oracle: the layout of shape-file text ("*number,bytes,name" and the bytes, a leading 0 for hexadecimal, (x,y) pairs, last byte 0) and of shape bytes (see
// sq23_drafting_shape_codes_tests.cpp), with every position and byte worked out by hand in the comments before the check.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq23_shape.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::cad2d;
using namespace dino8::kernel::cad2d::sq23;

bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
bool At(P2 p, double x, double y, double t = 1e-9) { return Near(p.x, x, t) && Near(p.y, y, t); }

// Shape 0: above 21, below 7, modes 2 (horizontal or vertical); A is a box 3 by 3 and an advance of 5 (hexadecimal vectors 030 034 038 03C = east, north, west, south by 3);
// B is one stroke east 3 and an advance of 5 in all; C goes up 5 first when the text is vertical, then east 3; the line feed (shape 10) moves 10 down.
std::string FontText(int drop = 10, int modes = 2) {
  return "; a test font\n"
         "*0,4,TESTFONT\n21,7," +
         std::to_string(modes) +
         ",0\n"
         "*65,9,A\n030,034,038,03C,2,8,(5,0),0\n"
         "*66,6,B\n030,2,8,(2,0),0\n"
         "*67,6,C\n14,8,(0,5),030,0\n"
         "*10,5,lf\n2,8,(0," +
         std::to_string(-drop) + "),0\n";
}

// TEXT-0050: reading the text, shape 0, shape numbers are character codes, modes.
D8_EXTRA_TEST(Sq23ShpFontReadsShapeZeroAndCharacterShapes) {
  // clause: D8-AUTOCAD-TEXT-0050 1
  const ShpFont f = LoadShpFont(FontText());
  d8test::Check(f.ok && f.name == "TESTFONT" && f.above == 21 && f.below == 7 && f.modes == 2, "shape 0 gives the name TESTFONT, above 21, below 7 and modes 2");
  d8test::Check(f.lib.count(65) == 1 && f.lib.count(66) == 1 && f.lib.count(10) == 1 && f.lib.count(0) == 1 && f.lib.size() == 5, "the shapes read are 0, 10, 65, 66 and 67");
  // Hexadecimal and pairs: shape 65 is 9 bytes: 0x30 0x34 0x38 0x3C 2 8 5 0 0.
  const ShpBytes want{0x30, 0x34, 0x38, 0x3C, 2, 8, 5, 0, 0};
  d8test::Check(f.lib.at(65).bytes == want && f.lib.at(65).name == "A", "shape 65 'A' reads as 0x30 0x34 0x38 0x3C 2 8 5 0 0");
  d8test::Check(f.lib.at(10).bytes == ShpBytes({2, 8, 0, 246, 0}), "shape 10 reads as 2 8 0 246(-10) 0");
  // Shape number = character code: 'A' draws shape 65, 'B' shape 66; a character without a shape is left out and listed (D is 68).
  ShpLayout l = LayoutShpText(f, "AB", 21);
  d8test::Check(l.ok && l.glyphs.size() == 2 && l.glyphs[0].drawn && l.glyphs[1].drawn && l.missing.empty(), "A and B are drawn by their shapes");
  d8test::Check(l.pieces.size() == 5 && At(l.glyphs[1].origin, 5, 0) && At(l.end, 10, 0), "A has four sides and advances 5, B starts at x = 5 and ends at x = 10");
  l = LayoutShpText(f, "ADB", 21);
  d8test::Check(l.ok && l.missing.size() == 1 && l.missing[0] == 'D' && !l.glyphs[1].drawn && At(l.glyphs[2].origin, 5, 0), "D has no shape: it is listed, nothing is drawn and the next character stays at x = 5");
  // Moving the shape of A to 97 draws it for 'a' and not for 'A'.
  std::string t = FontText();
  const size_t at = t.find("*65,9,A");
  t.replace(at, 7, "*97,9,A");
  const ShpFont g = LoadShpFont(t);
  l = LayoutShpText(g, "aA", 21);
  d8test::Check(g.ok && l.glyphs[0].drawn && !l.glyphs[1].drawn && l.missing.size() == 1 && l.missing[0] == 'A', "shape 97 is the character a and no longer A");
  // The text height: height 42 is twice the above value 21, so everything is twice as large; height 10.5 half as large.
  l = LayoutShpText(f, "AB", 42);
  d8test::Check(At(l.glyphs[1].origin, 10, 0) && At(l.end, 20, 0) && Near(l.pieces[0].b.x, 6), "height 42 doubles all lengths: B starts at x = 10, the first side is 6 long");
  l = LayoutShpText(f, "AB", 10.5);
  d8test::Check(At(l.glyphs[1].origin, 2.5, 0) && At(l.end, 5, 0), "height 10.5 halves all lengths");
  // Modes: 0 is horizontal text only, 2 allows vertical text too; other modes are not a font.
  const ShpFont h = LoadShpFont(FontText(10, 0));
  d8test::Check(h.ok && h.modes == 0 && LayoutShpText(h, "A", 21).ok && !LayoutShpText(h, "A", 21, true).ok, "modes 0: horizontal text works, vertical text is refused");
  d8test::Check(LayoutShpText(f, "A", 21, true).ok, "modes 2: vertical text works");
  d8test::Check(!LoadShpFont(FontText(10, 1)).ok && !LoadShpFont(FontText(10, 3)).ok, "modes 1 and 3 are refused");
  // Vertical text runs the commands behind code 14: C is east 3 horizontally, up 5 and east 3 vertically.
  l = LayoutShpText(f, "C", 21);
  d8test::Check(l.ok && At(l.end, 3, 0) && l.pieces.size() == 1, "horizontal C: east 3");
  l = LayoutShpText(f, "C", 21, true);
  d8test::Check(l.ok && At(l.end, 3, 5) && l.pieces.size() == 2, "vertical C: up 5, then east 3");
  // Shape 0 is required and is exactly four bytes: above, below, modes, 0.
  d8test::Check(!LoadShpFont("*65,9,A\n030,034,038,03C,2,8,(5,0),0\n").ok, "no shape 0: not a font");
  d8test::Check(!LoadShpFont("*0,5,F\n21,7,2,0,0\n").ok, "a shape 0 of five bytes is not a font");
  d8test::Check(!LoadShpFont("*0,4,F\n0,7,2,0\n").ok, "above 0 is not a font");
  d8test::Check(LoadShpFont("*0,4,F\n21,0,0,0\n").ok, "below 0 is fine");
  // Faults in the text: the byte count has to match, the last byte has to be 0, a number has to be a byte.
  ShpLib lib;
  std::vector<std::string> errors;
  d8test::Check(ParseShpSource("*7,4,X\n1,2,0\n", lib, &errors) == 1 && lib.empty() && errors.size() == 1, "a count of 4 with three bytes is one fault and the shape is not stored");
  lib.clear();
  d8test::Check(ParseShpSource("*7,3,X\n1,2,3\n", lib) == 1 && lib.empty(), "a last byte that is not 0 is a fault");
  lib.clear();
  d8test::Check(ParseShpSource("*7,3,X\n1,2,0\n*8,2,Y\n300,0\n", lib) == 1 && lib.count(7) == 1 && lib.count(8) == 0, "300 is not a byte; the good shape before it is kept");
  lib.clear();
  d8test::Check(ParseShpSource("*7,6,X\n1,2\n(3,4),\n0\n", lib) == 1 && lib.empty(), "a count of 6 with five bytes over three lines is a fault");
  lib.clear();
  d8test::Check(ParseShpSource("*7,5,X\n1,2\n(3,4),\n0\n", lib) == 0 && lib.at(7).bytes == ShpBytes({1, 2, 3, 4, 0}), "bytes over several lines, a pair counts as two bytes");
  lib.clear();
  d8test::Check(ParseShpSource("*7,3,X\n010,0FF,0\n", lib) == 0 && lib.at(7).bytes == ShpBytes({16, 255, 0}), "a leading 0 makes a number hexadecimal: 010 is 16 and 0FF is 255");
  lib.clear();
  d8test::Check(ParseShpSource("  *7,3,  Name  \r\n  9 , 0 ,\t0  \r\n", lib) == 0 && lib.count(7) == 1 && lib.at(7).name == "Name" && lib.at(7).bytes == ShpBytes({9, 0, 0}), "blanks and a carriage return round lines and numbers are skipped, also round the name");
  lib.clear();
  d8test::Check(ParseShpSource("junk\n*7,2,X\n9,0\n", lib) == 1 && lib.count(7) == 1, "bytes before any header are a fault; the shape after them is read");
}

// TEXT-0050: the line feed shape 10 sets the line spacing.
D8_EXTRA_TEST(Sq23ShpFontLineFeedSetsLineSpacing) {
  // Text A, line feed, B at height 21 (scale 1): A advances to (5,0); the line feed moves 10 down and back to x = 0: B starts at (0,-10), its stroke is (0,-10)-(3,-10).
  ShpFont f = LoadShpFont(FontText(10));
  ShpLayout l = LayoutShpText(f, "A\nB", 21);
  d8test::Check(l.ok && l.glyphs.size() == 3 && At(l.glyphs[2].origin, 0, -10) && At(l.end, 5, -10), "line feed with a drop of 10: the next line starts 10 below x = 0");
  d8test::Check(At(l.pieces.back().a, 0, -10) && At(l.pieces.back().b, 3, -10), "the second line is drawn at y = -10");
  // A drop of 14: 14 below.
  f = LoadShpFont(FontText(14));
  l = LayoutShpText(f, "A\nB", 21);
  d8test::Check(l.ok && At(l.glyphs[2].origin, 0, -14) && At(l.end, 5, -14), "line feed with a drop of 14: 14 below");
  // Two line feeds: 28 below. Height 42 doubles the spacing: 28 for one line feed with a drop of 14.
  l = LayoutShpText(f, "A\n\nB", 21);
  d8test::Check(l.ok && At(l.glyphs[3].origin, 0, -28), "two line feeds with a drop of 14: 28 below");
  l = LayoutShpText(f, "A\nB", 42);
  d8test::Check(l.ok && At(l.glyphs[2].origin, 0, -28), "height 42: the spacing doubles to 28");
  // The first line is not moved by the line feed shape; the second line starts at the x of the first (not at its end).
  l = LayoutShpText(f, "B\nB", 21);
  d8test::Check(At(l.glyphs[0].origin, 0, 0) && At(l.glyphs[2].origin, 0, -14), "both lines start at x = 0");
  // A font without shape 10 cannot break lines.
  const ShpFont n = LoadShpFont("*0,4,F\n21,7,0,0\n*65,3,A\n030,0,0\n");
  d8test::Check(n.ok && LayoutShpText(n, "A", 21).ok && !LayoutShpText(n, "A\nA", 21).ok, "without shape 10 a line feed in the text is an error, text without one is fine");
  // A line feed shape that also moves sideways: (4,-10) puts the next line 4 to the right of the line start.
  const ShpFont s = LoadShpFont("*0,4,F\n21,7,0,0\n*66,6,B\n030,2,8,(2,0),0\n*10,5,lf\n2,8,(4,-10),0\n");
  l = LayoutShpText(s, "B\nB", 21);
  d8test::Check(l.ok && At(l.glyphs[2].origin, 4, -10), "the next line starts at the x of the line start plus the sideways move of shape 10");
  // Bad height.
  d8test::Check(!LayoutShpText(f, "A", 0).ok && !LayoutShpText(f, "A", -3).ok, "a height of 0 or less is refused");
}

// TEXT-0057: pen shifts and scale changes in shapes give superscripts and subscripts.
D8_EXTRA_TEST(Sq23ShpPenShiftAndScaleMakeSuperscripts) {
  // clause: D8-AUTOCAD-TEXT-0057 1
  // '[' (91): pen up, 12 up, then half scale. ']' (93): double the scale, pen up, 12 down. '(' (40): pen up, 6 down, half scale. ')' (41): double, pen up, 6 up.
  const std::string text = FontText() +
                           "*91,7,sup\n2,8,(0,12),3,2,0\n"
                           "*93,7,supend\n4,2,2,8,(0,-12),0\n"
                           "*40,7,sub\n2,8,(0,-6),3,2,0\n"
                           "*41,7,subend\n4,2,2,8,(0,6),0\n";
  const ShpFont f = LoadShpFont(text);
  d8test::Check(f.ok, "the font with the four shift shapes loads");
  // A [ B ] A: A advances to x = 5; '[' stays at x = 5 and goes to y = 12 at half scale; B at half size: stroke 1.5 long from (5,12), advance 5 * 0.5 = 2.5 -> x = 7.5
  // (the sideways part of its advance is 2 * 0.5 = 1 after the 1.5 stroke); ']' at (7.5,12) goes back to y = 0 at full scale; the last A starts at (7.5,0) with full-size sides.
  ShpLayout l = LayoutShpText(f, "A[B]A", 21);
  d8test::Check(l.ok && l.glyphs.size() == 5 && At(l.glyphs[1].origin, 5, 0) && At(l.glyphs[2].origin, 5, 12) && At(l.glyphs[3].origin, 7.5, 12) && At(l.glyphs[4].origin, 7.5, 0),
                "superscript: the shifted character starts 12 up, the end shape brings the pen back to y = 0");
  d8test::Check(At(l.end, 12.5, 0), "after the last A the pen is at x = 12.5");
  // B's stroke is at half size, the two A boxes are at full size (3 per side): B piece (5,12)-(6.5,12); last A first side (7.5,0)-(10.5,0).
  bool bhalf = false, alast = false;
  for (const ShpPiece& p : l.pieces) {
    if (At(p.a, 5, 12) && At(p.b, 6.5, 12)) bhalf = true;
    if (At(p.a, 7.5, 0) && At(p.b, 10.5, 0)) alast = true;
  }
  d8test::Check(bhalf && alast, "the raised B is half size, the A after the end shape is full size again");
  // Subscript: A ( B ) A: B starts at (5,-6) at half size, ')' at (7.5,-6) goes back up to y = 0 and full scale.
  l = LayoutShpText(f, "A(B)A", 21);
  d8test::Check(l.ok && At(l.glyphs[2].origin, 5, -6) && At(l.glyphs[3].origin, 7.5, -6) && At(l.glyphs[4].origin, 7.5, 0) && At(l.end, 12.5, 0), "subscript: 6 down at half size, then back");
  // Without the end shape the shift and the size stay: A [ B A: the last A starts at (7.5,12) and its sides are 1.5 long.
  l = LayoutShpText(f, "A[BA", 21);
  d8test::Check(l.ok && At(l.glyphs[3].origin, 7.5, 12) && Near(l.pieces.back().b.y, 12) && At(l.end, 10, 12), "without ']' the pen stays raised and the size stays half");
  // Nested: the second '[' at half scale rises 6 and halves again: B at (5,18) with a quarter-size stroke 0.75.
  l = LayoutShpText(f, "A[[B", 21);
  d8test::Check(l.ok && At(l.glyphs[3].origin, 5, 18) && At(l.pieces.back().a, 5, 18) && At(l.pieces.back().b, 5.75, 18), "two raises: 12 + 6 up at a quarter of the size");
  // The shapes move with the text height: at height 42 everything is doubled.
  l = LayoutShpText(f, "A[B]A", 42);
  d8test::Check(At(l.glyphs[2].origin, 10, 24) && At(l.glyphs[4].origin, 15, 0) && At(l.end, 25, 0), "height 42 doubles the raise and the advances: the pen ends at x = 25");
  bool b2 = false, a2 = false;
  for (const ShpPiece& p : l.pieces) {
    if (At(p.a, 10, 24) && At(p.b, 13, 24)) b2 = true;
    if (At(p.a, 15, 0) && At(p.b, 21, 0)) a2 = true;
  }
  d8test::Check(b2 && a2 && l.pieces.size() == 9, "height 42: the raised B runs (10,24)-(13,24), the last A (15,0)-(21,0), nine pieces in all (two boxes of four and the B)");
  // Upper and lower script together: A [ B ] ( B ) A: back at y = 0 between them.
  l = LayoutShpText(f, "[B](B)", 21);
  d8test::Check(l.ok && At(l.glyphs[0].origin, 0, 0) && At(l.glyphs[1].origin, 0, 12) && At(l.glyphs[2].origin, 2.5, 12) && At(l.glyphs[3].origin, 2.5, 0) && At(l.glyphs[4].origin, 2.5, -6) && At(l.end, 5, 0),
                "a raised and a lowered character in a row each return the pen to the baseline");
}

// EXPRESS-0038 (a): the bytes made from geometry.
D8_EXTRA_TEST(Sq23ShpMakeShapeBytesAndIgnoredGeometry) {
  // clause: D8-AUTOCAD-EXPRESS-0038 1
  // A polyline (0,0) (10,0) (10,5) starts at the origin, so there is no pen-up move: 9, (10,0), (0,5), (0,0), end.
  MadeShape m = MakeShapeFromStrokes({{{0, 0}, {10, 0}, {10, 5}}}, 200, "SQ");
  d8test::Check(m.ok && m.first == 200 && m.numbers == std::vector<int>({200}) && m.lib.at(200).bytes == ShpBytes({9, 10, 0, 0, 5, 0, 0, 0}) && m.lib.at(200).name == "SQ", "polyline from the origin: 9 (10,0) (0,5) (0,0) 0");
  // A line (3,4)-(3,9): pen up, 9 (3,4) (0,0); pen down, 9 (0,5) (0,0); end.
  m = MakeShapeFromStrokes({{{3, 4}, {3, 9}}}, 200, "L");
  d8test::Check(m.ok && m.lib.at(200).bytes == ShpBytes({2, 9, 3, 4, 0, 0, 1, 9, 0, 5, 0, 0, 0}), "line away from the origin: pen up, move (3,4), pen down, (0,5)");
  // Two strokes: (0,0)-(5,0) and (5,5)-(0,5): down (5,0); up (0,5); down (-5,0) = 251,0.
  m = MakeShapeFromStrokes({{{0, 0}, {5, 0}}, {{5, 5}, {0, 5}}}, 200, "T");
  d8test::Check(m.ok && m.lib.at(200).bytes == ShpBytes({9, 5, 0, 0, 0, 2, 9, 0, 5, 0, 0, 1, 9, 251, 0, 0, 0, 0}), "two strokes: draw, pen up move, draw back");
  // The text of the shape: *200,<count>,name and the bytes.
  d8test::Check(m.text == "*200,18,T\n9,5,0,0,0,2,9,0,5,0,0,1,9,251,0,0,0,0\n", "the shape-file text of the two strokes");
  // The text reads back to the same bytes and name.
  ShpLib back;
  d8test::Check(ParseShpSource(m.text, back) == 0 && back.at(200).bytes == m.lib.at(200).bytes && back.at(200).name == "T", "the made text is valid shape-file text with the same bytes");
  // Points and zero-length segments are ignored and counted: a stroke of one point; (0,0) (0,0) (4,0) drops its first (zero-length) segment; (2,2) (2,2) is nothing.
  m = MakeShapeFromStrokes({{{7, 7}}, {{0, 0}, {0, 0}, {4, 0}}, {{2, 2}, {2, 2}}}, 200, "Z");
  d8test::Check(m.ok && m.ignored_points == 1 && m.ignored_segments == 2 && m.lib.at(200).bytes == ShpBytes({9, 4, 0, 0, 0, 0}), "a point and two zero-length segments are ignored: only (4,0) is drawn");
  // Zero length once rounded to whole units: (0,0) to (0.3,0.2).
  m = MakeShapeFromStrokes({{{0, 0}, {0.3, 0.2}}}, 200, "Z");
  d8test::Check(m.ok && m.ignored_segments == 1 && m.lib.at(200).bytes == ShpBytes({0}), "a segment shorter than half a unit rounds to nothing and is ignored");
  // No geometry at all is a shape that does nothing.
  m = MakeShapeFromStrokes({}, 200, "E");
  d8test::Check(m.ok && m.lib.at(200).bytes == ShpBytes({0}), "no geometry: a shape of the single byte 0");
  // Units: 10 units per drawing unit turn (0,0)-(1.5,0) into 15.
  m = MakeShapeFromStrokes({{{0, 0}, {1.5, 0}}}, 200, "U", 10.0);
  d8test::Check(m.ok && m.lib.at(200).bytes == ShpBytes({9, 15, 0, 0, 0, 0}), "10 units per drawing unit: 1.5 is 15");
  // A displacement beyond 127 is split: 300 = 127 + 127 + 46; -200 = -127 - 73.
  m = MakeShapeFromStrokes({{{0, 0}, {300, 0}}}, 200, "W");
  d8test::Check(m.ok && m.lib.at(200).bytes == ShpBytes({9, 127, 0, 127, 0, 46, 0, 0, 0, 0}), "a move of 300 is 127, 127 and 46");
  m = MakeShapeFromStrokes({{{0, 0}, {-200, 0}}}, 200, "W");
  d8test::Check(m.ok && m.lib.at(200).bytes == ShpBytes({9, 129, 0, 183, 0, 0, 0, 0}), "a move of -200 is -127 and -73 (bytes 129 and 183)");
  m = MakeShapeFromStrokes({{{0, 0}, {0, -200}}}, 200, "W");
  d8test::Check(m.ok && m.lib.at(200).bytes == ShpBytes({9, 0, 129, 0, 183, 0, 0, 0}), "a vertical move of -200 is -127 and -73 as well");
  m = MakeShapeFromStrokes({{{0, 0}, {0, 300}}}, 200, "W");
  d8test::Check(m.ok && m.lib.at(200).bytes == ShpBytes({9, 0, 127, 0, 127, 0, 46, 0, 0, 0}), "a vertical move of 300 is 127, 127 and 46");
  m = MakeShapeFromStrokes({{{0, 0}, {-300, 200}}}, 200, "W");
  d8test::Check(m.ok && m.lib.at(200).bytes == ShpBytes({9, 129, 127, 129, 73, 210, 0, 0, 0, 0}), "a move of (-300,200) is (-127,127), (-127,73) and (-46,0)");
  // Running the shape reproduces the drawn segments exactly; the pen up move is not drawn.
  m = MakeShapeFromStrokes({{{1, 1}, {4, 1}, {4, 5}}, {{-2, 3}, {6, -2}}}, 201, "R");
  ShpState st = ShpStart();
  ShpRun r = InterpretShape(m.lib, 201, st);
  d8test::Check(r.ok && r.pieces.size() == 3 && At(r.pieces[0].a, 1, 1) && At(r.pieces[0].b, 4, 1) && At(r.pieces[1].a, 4, 1) && At(r.pieces[1].b, 4, 5) && At(r.pieces[2].a, -2, 3) && At(r.pieces[2].b, 6, -2),
                "running the made shape draws (1,1)-(4,1)-(4,5) and (-2,3)-(6,-2) and nothing between them");
  // Refusals.
  d8test::Check(!MakeShapeFromStrokes({{{0, 0}, {1, 0}}}, 0, "X").ok && !MakeShapeFromStrokes({{{0, 0}, {1, 0}}}, 256, "X").ok, "a shape number of 0 or 256 is refused");
  d8test::Check(!MakeShapeFromStrokes({{{0, 0}, {1, 0}}}, 5, "X", 0.0).ok && !MakeShapeFromStrokes({{{0, 0}, {1, 0}}}, 5, "X", 1.0, 11).ok, "units of 0 or a limit below 12 bytes is refused");
  d8test::Check(MakeShapeFromStrokes({{{0, 0}, {1, 0}}}, 255, "X").ok, "255 is the largest shape number");
}

// EXPRESS-0038 (b): sub-shapes when the size limit is exceeded.
D8_EXTRA_TEST(Sq23ShpMakeShapeSplitsAtTheSizeLimit) {
  // A staircase of 100 unit steps east/north alternating: a polyline from the origin of 100 segments.
  std::vector<P2> pl{{0, 0}};
  for (int i = 0; i < 100; ++i) pl.push_back({pl.back().x + (i % 2 == 0 ? 1 : 0), pl.back().y + (i % 2 == 0 ? 0 : 1)});
  // All in one shape at the default limit: 9 + 100 pairs + (0,0) + 0 = 1 + 200 + 2 + 1 = 204 bytes.
  MadeShape m = MakeShapeFromStrokes({pl}, 100, "S");
  d8test::Check(m.ok && m.numbers.size() == 1 && m.lib.at(100).bytes.size() == 204 && m.lib.at(100).bytes.back() == 0, "100 segments fit one shape of 204 bytes at the default limit");
  // Limit 50: each shape holds 22 pairs: 1 + 44 + 2 + 3 = 50 bytes (list code, pairs, closing (0,0), call 7 n and the end); 100 pairs make shapes of 22, 22, 22, 22 and 12 pairs.
  m = MakeShapeFromStrokes({pl}, 100, "S", 1.0, 50);
  d8test::Check(m.ok && m.numbers == std::vector<int>({100, 101, 102, 103, 104}), "limit 50: the shapes are 100 and the sub-shapes 101 to 104");
  bool ok = true;
  for (int n : m.numbers) ok = ok && m.lib.at(n).bytes.size() <= 50 && m.lib.at(n).bytes.back() == 0;
  d8test::Check(ok && m.lib.at(100).bytes.size() == 50 && m.lib.at(103).bytes.size() == 50 && m.lib.at(104).bytes.size() == 1 + 24 + 2 + 1, "every shape is within 50 bytes: four of exactly 50 and a last of 28");
  // Limit 49: each shape holds 21 pairs (1 + 42 + 2 + 3 = 48 bytes; a 22nd pair would make 50): 100 pairs are 21, 21, 21, 21 and 16 pairs.
  MadeShape m49 = MakeShapeFromStrokes({pl}, 100, "S", 1.0, 49);
  ok = m49.ok && m49.numbers == std::vector<int>({100, 101, 102, 103, 104});
  for (int n : m49.numbers) ok = ok && m49.lib.at(n).bytes.size() <= 49;
  d8test::Check(ok && m49.lib.at(100).bytes.size() == 48 && m49.lib.at(103).bytes.size() == 48 && m49.lib.at(104).bytes.size() == 1 + 32 + 2 + 1, "limit 49: five shapes, none above 49 bytes: four of 48 and a last of 36");
  // The first shape ends by calling shape 101 (7, 101, 0); the last one has no call.
  const ShpBytes& first = m.lib.at(100).bytes;
  d8test::Check(first[first.size() - 3] == 7 && first[first.size() - 2] == 101 && first[first.size() - 1] == 0, "the first shape ends with 7, 101, 0");
  const ShpBytes& last = m.lib.at(104).bytes;
  d8test::Check(!(last.size() >= 3 && last[last.size() - 3] == 7), "the last shape calls nothing");
  // Names: the sub-shapes are the name with 1, 2, ...
  d8test::Check(m.lib.at(100).name == "S" && m.lib.at(101).name == "S1" && m.lib.at(104).name == "S4", "sub-shapes are named S1 to S4");
  // Running shape 100 draws all 100 segments in order, as if there were one shape.
  ShpState st = ShpStart();
  ShpRun r = InterpretShape(m.lib, 100, st);
  bool same = r.ok && r.pieces.size() == 100;
  for (size_t i = 0; same && i < 100; ++i) same = At(r.pieces[i].a, pl[i].x, pl[i].y) && At(r.pieces[i].b, pl[i + 1].x, pl[i + 1].y);
  d8test::Check(same && At(r.pos, pl.back().x, pl.back().y), "the split shape draws the 100 segments exactly as they were given");
  // The text of all the shapes reads back to the same bytes.
  ShpLib back;
  d8test::Check(ParseShpSource(m.text, back) == 0 && back.size() == 5 && back.at(102).bytes == m.lib.at(102).bytes, "the text of the five shapes is valid and reads back");
  // The pen state crosses a split: strokes with pen-up moves in between, a limit of 20 bytes, round trip.
  std::vector<std::vector<P2>> strokes;
  for (int i = 0; i < 12; ++i) strokes.push_back({{i * 10.0, 0.0}, {i * 10.0 + 4, 3.0}, {i * 10.0 + 8, 0.0}});
  m = MakeShapeFromStrokes(strokes, 50, "P", 1.0, 20);
  ok = m.ok && m.numbers.size() > 3;
  for (int n : m.numbers) ok = ok && m.lib.at(n).bytes.size() <= 20 && m.lib.at(n).bytes.back() == 0;
  st = ShpStart();
  r = InterpretShape(m.lib, 50, st);
  d8test::Check(ok && r.ok && r.pieces.size() == 24, "twelve two-segment strokes with a limit of 20 bytes: every shape within 20 bytes, 24 pieces drawn");
  bool exact = r.pieces.size() == 24;
  for (int i = 0; exact && i < 12; ++i) exact = At(r.pieces[2 * i].a, i * 10.0, 0) && At(r.pieces[2 * i].b, i * 10.0 + 4, 3) && At(r.pieces[2 * i + 1].a, i * 10.0 + 4, 3) && At(r.pieces[2 * i + 1].b, i * 10.0 + 8, 0);
  d8test::Check(exact, "every stroke is drawn where it was, the pen-up moves between them are not drawn");
  // A big shape at the default limit: 1000 pairs are 2004 bytes in one piece, so two shapes; the first holds 997 pairs and is exactly 2000 bytes.
  std::vector<P2> big{{0, 0}};
  for (int i = 0; i < 1000; ++i) big.push_back({big.back().x + (i % 2 == 0 ? 1 : 0), big.back().y + (i % 2 == 0 ? 0 : 1)});
  m = MakeShapeFromStrokes({big}, 10, "B");
  d8test::Check(m.ok && m.numbers == std::vector<int>({10, 11}) && m.lib.at(10).bytes.size() == 2000 && m.lib.at(11).bytes.size() == 1 + 6 + 2 + 1, "1000 segments at the default limit of 2000: two shapes of 2000 and 10 bytes");
  // Too many sub-shapes for the shape numbers: first 255 with a split is refused.
  m = MakeShapeFromStrokes({pl}, 254, "S", 1.0, 50);
  d8test::Check(!m.ok, "sub-shape numbers past 255 are refused");
  m = MakeShapeFromStrokes({pl}, 251, "S", 1.0, 50);
  d8test::Check(m.ok && m.numbers.size() == 5 && m.numbers.back() == 255, "sub-shape numbers up to 255 are fine");
}

}  // namespace
