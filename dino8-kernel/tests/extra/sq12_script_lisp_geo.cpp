// SQ12 script squad, planar and spatial geometry functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary):
// angle, distance and inters, and read. One test per Parity Register row. Expected values come from plane geometry (the unit circle, the Pythagorean
// theorem, line equations solved by hand), never from a run of the interpreter. Every test has negative controls (the opposite direction, missing
// intersections, wrong types, wrong argument counts).
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

#include <cmath>

namespace {

using namespace sq12;

constexpr double kPi = 3.14159265358979323846;

// D8-AUTOCAD-LISP-0111: "angle, which returns, in radians, the counterclockwise angle between the X axis of the active construction plane and the line
// joining two points, with 3D points projected onto that plane."
// Clauses: radians; measured counterclockwise from +X (a point above the first has a positive angle below pi, a point below gives more than pi: the result
// lies in [0, 2 pi)); the direction is from the first point to the second (swapping the points adds or removes pi); only the offset between the points
// matters; z is ignored (3D points are projected on the XY plane, mixed 2D and 3D points are accepted); the result is a real; a non-list point, a point
// with one coordinate, a non-number coordinate and a wrong argument count are refused.
// Oracle (unit circle): direction (1,0) is 0; (0,1) is pi/2; (-1,0) is pi; (0,-1) is 3pi/2; (1,1) is pi/4; (-1,1) is 3pi/4; (-1,-1) is 5pi/4; (1,-1) is
// 7pi/4; offset (3,4) is atan(4/3) = 0.9272952180016122 (3-4-5 triangle, published value); the sketch values (angle '(1.0 1.0) '(1.0 4.0)) = pi/2 and
// (angle '(5.0 1.33) '(2.4 1.33)) = pi.
D8_EXTRA_TEST(Sq12ScriptLisp0111Angle) {
  Interp in;
  const char* row = "LISP-0111 angle";
  const double h = 1e-12;
  ExpectReal(in, row, "(angle '(1.0 1.0) '(1.0 4.0))", kPi / 2, h);
  ExpectReal(in, row, "(angle '(5.0 1.33) '(2.4 1.33))", kPi, h);
  ExpectReal(in, row, "(angle '(0 0) '(1 0))", 0.0, h);
  ExpectReal(in, row, "(angle '(0 0) '(0 1))", kPi / 2, h);
  ExpectReal(in, row, "(angle '(0 0) '(-1 0))", kPi, h);
  ExpectReal(in, row, "(angle '(0 0) '(0 -1))", 3 * kPi / 2, h);
  ExpectReal(in, row, "(angle '(0 0) '(1 1))", kPi / 4, h);
  ExpectReal(in, row, "(angle '(0 0) '(-1 1))", 3 * kPi / 4, h);
  ExpectReal(in, row, "(angle '(0 0) '(-1 -1))", 5 * kPi / 4, h);
  ExpectReal(in, row, "(angle '(0 0) '(1 -1))", 7 * kPi / 4, h);
  ExpectReal(in, row, "(angle '(2 3) '(5 7))", 0.9272952180016122, h);
  ExpectReal(in, row, "(angle '(5 7) '(2 3))", 0.9272952180016122 + kPi, h);
  ExpectReal(in, row, "(angle '(-2 -3) '(1 1))", 0.9272952180016122, h);
  ExpectReal(in, row, "(angle '(10 10) '(10 20))", kPi / 2, h);
  ExpectReal(in, row, "(angle '(10 10) '(10 0))", 3 * kPi / 2, h);
  ExpectReal(in, row, "(angle '(1 1) '(1 4))", kPi / 2, h);
  ExpectReal(in, row, "(angle '(0.0 0.0) '(0.5 0.8660254037844386))", kPi / 3, h);
  // 3D points are projected on the plane: z does not matter
  ExpectReal(in, row, "(angle '(0 0 5) '(1 1 -3))", kPi / 4, h);
  ExpectReal(in, row, "(angle '(0 0 0) '(0 3 9))", kPi / 2, h);
  ExpectReal(in, row, "(angle '(0 0) '(0 3 9))", kPi / 2, h);
  ExpectReal(in, row, "(angle '(0 0 7) '(-2 0))", kPi, h);
  // refusals
  ExpectError(in, row, "(angle 5 '(1 1))");
  ExpectError(in, row, "(angle '(0 0) \"a\")");
  ExpectErrorHas(in, row, "(angle '(0) '(1 1))", "bad point argument");
  ExpectErrorHas(in, row, "(angle '(0 0) '(1))", "bad point argument");
  ExpectError(in, row, "(angle '(0 \"a\") '(1 1))");
  ExpectErrorHas(in, row, "(angle '(0 0))", "too few arguments");
  ExpectError(in, row, "(angle)");
  ExpectErrorHas(in, row, "(angle '(0 0) '(1 1) '(2 2))", "too many arguments");
  ExpectReal(in, row, "(angle '(0 0) '(0 2))", kPi / 2, h);
}

// D8-AUTOCAD-LISP-0151: "(distance pt1 pt2), returning the straight-line 3D separation of two points, or the 2D distance projected on the construction
// plane when either point is 2D."
// Clauses: two 3D points give the 3D distance; if either point has only two coordinates the third coordinate of the other point is ignored (so the 2D
// distance in the XY plane results), in both argument orders; symmetric in its arguments; zero for equal points; negative coordinates; integer
// coordinates give a real; a non-list point, a one-coordinate point, a non-number coordinate and a wrong argument count are refused.
// Oracle (Pythagoras): (1.0 2.5 3.0)-(7.7 2.5 3.0) is 6.7 (difference in X only); (1 2 0.5)-(3 4 0.5) is sqrt 8 = 2.8284271247461903; (0 0 0)-(3 4 12) is 13;
// (1 2 3)-(4 6 15) is sqrt(9+16+144) = 13; (1 2)-(4 6 9) is 5 (3-4-5 in the plane, the 9 ignored); (1 2 7)-(4 6) is 5; (-1 -1 -1)-(1 1 1) is sqrt 12.
D8_EXTRA_TEST(Sq12ScriptLisp0151Distance) {
  Interp in;
  const char* row = "LISP-0151 distance";
  const double h = 1e-12;
  ExpectReal(in, row, "(distance '(1.0 2.5 3.0) '(7.7 2.5 3.0))", 6.7, 1e-9);
  ExpectReal(in, row, "(distance '(1.0 2.0 0.5) '(3.0 4.0 0.5))", 2.8284271247461903, h);
  ExpectReal(in, row, "(distance '(0 0 0) '(3 4 12))", 13.0, h);
  ExpectReal(in, row, "(distance '(1 2 3) '(4 6 15))", 13.0, h);
  ExpectReal(in, row, "(distance '(4 6 15) '(1 2 3))", 13.0, h);
  ExpectReal(in, row, "(distance '(1 2) '(4 6))", 5.0, h);
  ExpectReal(in, row, "(distance '(1 2) '(4 6 9))", 5.0, h);
  ExpectReal(in, row, "(distance '(4 6 9) '(1 2))", 5.0, h);
  ExpectReal(in, row, "(distance '(1 2 7) '(4 6))", 5.0, h);
  ExpectReal(in, row, "(distance '(1 2 7) '(4 6 7))", 5.0, h);
  ExpectReal(in, row, "(distance '(0 0 0) '(0 0 5))", 5.0, h);
  ExpectReal(in, row, "(distance '(0 0 5) '(0 0 0))", 5.0, h);
  ExpectReal(in, row, "(distance '(0 0 0) '(0 3 0))", 3.0, h);
  ExpectReal(in, row, "(distance '(0 0 0) '(2 0 0))", 2.0, h);
  ExpectReal(in, row, "(distance '(2 3 4) '(2 3 4))", 0.0, h);
  ExpectReal(in, row, "(distance '(2 3) '(2 3))", 0.0, h);
  ExpectReal(in, row, "(distance '(-1 -1 -1) '(1 1 1))", std::sqrt(12.0), h);
  ExpectReal(in, row, "(distance '(-3 -4) '(0 0))", 5.0, h);
  ExpectReal(in, row, "(distance '(0.5 0.5 0.5) '(1.5 0.5 0.5))", 1.0, h);
  ExpectReal(in, row, "(distance '(1 1 1) '(2 2 2))", std::sqrt(3.0), h);
  ExpectError(in, row, "(distance 5 '(1 1))");
  ExpectError(in, row, "(distance '(0 0) \"a\")");
  ExpectErrorHas(in, row, "(distance '(0) '(1 1))", "bad point argument");
  ExpectErrorHas(in, row, "(distance '(0 0) '(1))", "bad point argument");
  ExpectError(in, row, "(distance '(0 \"a\") '(1 1))");
  ExpectErrorHas(in, row, "(distance '(0 0))", "too few arguments");
  ExpectError(in, row, "(distance)");
  ExpectErrorHas(in, row, "(distance '(0 0) '(1 1) '(2 2))", "too many arguments");
  ExpectReal(in, row, "(distance '(0 0) '(0 2))", 2.0, h);
}

// D8-AUTOCAD-LISP-0204: "(inters pt1 pt2 pt3 pt4 [onseg]) that returns the intersection point of two lines, restricted to lying on both segments unless
// onseg is nil (treating them as infinite), returns nil when they do not meet, checks 3D intersection only when all four points are 3D and otherwise
// projects onto the construction plane."
// Clauses: crossing segments give the crossing point (reals; two coordinates for 2D input, three for four 3D points); by default and with a non-nil onseg
// the point must lie on both segments, end points included (a T-junction and a shared end point count), otherwise nil; with onseg nil the lines are
// infinite, so the crossing beyond either segment is returned; parallel and collinear lines never meet (nil, also for onseg nil); with four 3D points the
// lines must really meet in space (skew lines give nil); when any point is 2D everything is projected on the XY plane (lines that are skew in space meet in
// the projection); wrong types, a point of one coordinate, and wrong argument counts are refused.
// Oracle (line equations solved by hand): the sketch (1 1)-(9 9) with (4 1)-(4 2): lines y=x and x=4 meet at (4 4), beyond the second segment (y 1..2):
// nil by default, (4.0 4.0) with onseg nil. (0 0)-(4 4) with (0 4)-(4 0): y=x and y=4-x give (2 2). (0 0)-(4 0) with (2 0)-(2 3): (2 0) is the end of the
// second segment. (0 0)-(2 2) with (2 2)-(4 0): shared end point (2 2). (0 0)-(2 0) with (3 -1)-(3 1): x=3 beyond the first segment (x 0..2). (0 0)-(1 1)
// with (0 10)-(1 9): y=x and y=10-x give (5 5). (0 0)-(3 1) with (0 1)-(3 0): x/3 = 1 - x/3 gives x = 1.5, y = 0.5. 3D: (t,t,t) with (s,2-s,s) meet at
// t = s = 1: (1 1 1); (t,t,t) (t in 0..2) with x=3,z=3 (y in 0..6) meet at (3 3 3) at t=3, beyond the first segment; the lines (x,0,0) and (1,y,1) are skew.
D8_EXTRA_TEST(Sq12ScriptLisp0204Inters) {
  Interp in;
  const char* row = "LISP-0204 inters";
  const double h = 1e-12;
  // the sketch of the row
  ExpectNil(in, row, "(inters '(1.0 1.0) '(9.0 9.0) '(4.0 1.0) '(4.0 2.0))");
  ExpectPoint(in, row, "(inters '(1.0 1.0) '(9.0 9.0) '(4.0 1.0) '(4.0 2.0) nil)", {4, 4}, h);
  ExpectNil(in, row, "(inters '(1.0 1.0) '(9.0 9.0) '(4.0 1.0) '(4.0 2.0) T)");
  ExpectNil(in, row, "(inters '(1.0 1.0) '(9.0 9.0) '(4.0 1.0) '(4.0 2.0) 1)");
  // crossing, touching, shared end points
  ExpectPoint(in, row, "(inters '(0 0) '(4 4) '(0 4) '(4 0))", {2, 2}, h);
  ExpectPoint(in, row, "(inters '(0 0) '(4 4) '(0 4) '(4 0) T)", {2, 2}, h);
  ExpectPoint(in, row, "(inters '(0 0) '(4 4) '(0 4) '(4 0) nil)", {2, 2}, h);
  ExpectPoint(in, row, "(inters '(0 0) '(4 0) '(2 0) '(2 3))", {2, 0}, h);
  ExpectPoint(in, row, "(inters '(0 0) '(4 0) '(2 3) '(2 0))", {2, 0}, h);
  ExpectPoint(in, row, "(inters '(0 0) '(2 2) '(2 2) '(4 0))", {2, 2}, h);
  ExpectPoint(in, row, "(inters '(0 0) '(2 2) '(4 0) '(2 2))", {2, 2}, h);
  ExpectPoint(in, row, "(inters '(2 2) '(0 0) '(4 0) '(2 2))", {2, 2}, h);
  ExpectPoint(in, row, "(inters '(0 0) '(3 1) '(0 1) '(3 0))", {1.5, 0.5}, h);
  ExpectPoint(in, row, "(inters '(-2 -2) '(2 2) '(-2 2) '(2 -2))", {0, 0}, h);
  ExpectPoint(in, row, "(inters '(0.5 0.25) '(2.5 0.25) '(1.5 0.0) '(1.5 1.0))", {1.5, 0.25}, h);
  // beyond a segment: nil by default, the crossing when the lines are infinite
  ExpectNil(in, row, "(inters '(0 0) '(2 0) '(3 -1) '(3 1))");
  ExpectPoint(in, row, "(inters '(0 0) '(2 0) '(3 -1) '(3 1) nil)", {3, 0}, h);
  ExpectNil(in, row, "(inters '(3 -1) '(3 1) '(0 0) '(2 0))");
  ExpectPoint(in, row, "(inters '(3 -1) '(3 1) '(0 0) '(2 0) nil)", {3, 0}, h);
  ExpectNil(in, row, "(inters '(0 0) '(10 0) '(5 1) '(5 3))");
  ExpectPoint(in, row, "(inters '(0 0) '(10 0) '(5 1) '(5 3) nil)", {5, 0}, h);
  ExpectNil(in, row, "(inters '(0 0) '(4 0) '(5 -1) '(5 1))");
  ExpectNil(in, row, "(inters '(0 0) '(1 1) '(0 10) '(1 9))");
  ExpectPoint(in, row, "(inters '(0 0) '(1 1) '(0 10) '(1 9) nil)", {5, 5}, h);
  ExpectNil(in, row, "(inters '(0 0) '(4 0) '(-1 -1) '(-1 1))");
  ExpectPoint(in, row, "(inters '(0 0) '(4 0) '(-1 -1) '(-1 1) nil)", {-1, 0}, h);
  // parallel and collinear lines never meet
  ExpectNil(in, row, "(inters '(0 0) '(1 0) '(0 1) '(1 1))");
  ExpectNil(in, row, "(inters '(0 0) '(1 0) '(0 1) '(1 1) nil)");
  ExpectNil(in, row, "(inters '(0 0) '(2 0) '(1 0) '(3 0))");
  ExpectNil(in, row, "(inters '(0 0) '(2 2) '(1 1) '(5 5) nil)");
  ExpectNil(in, row, "(inters '(0 0) '(1 2) '(5 5) '(7 9) nil)");
  // result shape: reals, two coordinates in the plane
  ExpectInt(in, row, "(length (inters '(0 0) '(4 4) '(0 4) '(4 0)))", 2);
  ExpectPrinted(in, row, "(type (car (inters '(0 0) '(4 4) '(0 4) '(4 0))))", "REAL");
  // four 3D points: a real intersection in space
  ExpectPoint(in, row, "(inters '(0 0 0) '(2 2 2) '(0 2 0) '(2 0 2))", {1, 1, 1}, h);
  ExpectNil(in, row, "(inters '(0 0 0) '(2 0 0) '(1 -1 1) '(1 1 1))");
  ExpectNil(in, row, "(inters '(0 0 0) '(2 0 0) '(1 -1 1) '(1 1 1) nil)");
  ExpectNil(in, row, "(inters '(0 0 0) '(2 2 2) '(3 0 3) '(3 6 3))");
  ExpectPoint(in, row, "(inters '(0 0 0) '(2 2 2) '(3 0 3) '(3 6 3) nil)", {3, 3, 3}, h);
  ExpectNil(in, row, "(inters '(0 0 0) '(1 0 0) '(0 0 1) '(1 0 1) nil)");
  ExpectPoint(in, row, "(inters '(0 0 5) '(4 4 5) '(0 4 5) '(4 0 5))", {2, 2, 5}, h);
  // scale: the X axis from 0 to 100 and the line x = 50 lifted by a gap g (long lines, so the coplanarity test must scale with the figure). With g = 1e-6 the lines are
  // skew (their distance is g, far above rounding noise) and give nil; with g = 1e-11 the gap is rounding noise for a figure of this size and the lines meet at (50 0 0).
  // (The size of the noise band is the runtime's choice; the row statement only requires that skew lines do not meet.)
  ExpectNil(in, row, "(inters '(0 0 0) '(100 0 0) '(50 -100 0.000001) '(50 100 0.000001))");
  ExpectPoint(in, row, "(inters '(0 0 0) '(100 0 0) '(50 -100 1e-11) '(50 100 1e-11))", {50, 0, 0}, h);
  // a 2D point among them: projected on the XY plane (the lines of the skew example meet in the projection at (1 0))
  ExpectPoint(in, row, "(inters '(0 0 0) '(2 0 0) '(1 -1) '(1 1))", {1, 0}, h);
  ExpectPoint(in, row, "(inters '(0 0 0) '(2 0 0) '(1 -1 1) '(1 1))", {1, 0}, h);
  // the z of the 3D line is dropped, not weighed in: (0 0 0)-(4 0 4) projects to the X axis from 0 to 4, so the line x = 1 is met at (1 0)
  ExpectPoint(in, row, "(inters '(0 0 0) '(4 0 4) '(1 -1) '(1 1))", {1, 0}, h);
  ExpectPoint(in, row, "(inters '(1 -1) '(1 1) '(0 0 0) '(4 0 4))", {1, 0}, h);
  ExpectPoint(in, row, "(inters '(0 0) '(2 0) '(1 -1 4) '(1 1 9))", {1, 0}, h);
  // refusals
  ExpectErrorHas(in, row, "(inters '(0 0) '(1 1) '(0 1))", "too few arguments");
  ExpectErrorHas(in, row, "(inters '(0 0) '(1 1))", "too few arguments");
  ExpectError(in, row, "(inters)");
  ExpectErrorHas(in, row, "(inters '(0 0) '(1 1) '(0 1) '(1 0) nil nil)", "too many arguments");
  ExpectError(in, row, "(inters 5 '(1 1) '(0 1) '(1 0))");
  ExpectError(in, row, "(inters '(0 0) '(1 1) \"a\" '(1 0))");
  ExpectErrorHas(in, row, "(inters '(0) '(1 1) '(0 1) '(1 0))", "bad point argument");
  ExpectErrorHas(in, row, "(inters '(0 0 0 0) '(1 1) '(0 1) '(1 0))", "bad point argument");
  ExpectErrorHas(in, row, "(inters '(0 0) '(1 1) '(0 1) '(1 0 0 0))", "bad point argument");
  ExpectError(in, row, "(inters '(0 0) '(1 \"a\") '(0 1) '(1 0))");
  ExpectPoint(in, row, "(inters '(0 0) '(2 2) '(0 2) '(2 0))", {1, 1}, h);
}

// D8-AUTOCAD-LISP-0260: "read, which parses the first list or atom from a string and returns it as the matching AutoLISP data type, returning nil when no
// argument is given and ignoring text after the first expression."
// Clauses: an integer, a real, a string (quotes removed), a symbol (upper case when printed), a list (nested lists kept) and nil come back as the matching
// types; text after the first expression is ignored; leading blanks are skipped; no argument gives nil; a non-string argument is refused; a wrong argument
// count is refused; the parsed list can be evaluated.
// Oracle (definition of the reader): "(1 2 3)" is the list (1 2 3); "12.5 foo" reads 12.5; "foo" reads the symbol FOO; "\"hi\" more" reads the string hi;
// "42" is the integer 42, "-3" the integer -3, "1e3" the real 1000.0; "(a b) (c d)" reads (A B); "((1 2) 3)" is kept nested; "nil" reads nil; evaluating
// the form read from "(+ 1 2)" gives 3.
D8_EXTRA_TEST(Sq12ScriptLisp0260Read) {
  Interp in;
  const char* row = "LISP-0260 read";
  ExpectPrinted(in, row, "(read \"(1 2 3)\")", "(1 2 3)");
  ExpectReal(in, row, "(read \"12.5 foo\")", 12.5, 0);
  ExpectNil(in, row, "(read)");
  ExpectPrinted(in, row, "(read \"foo\")", "FOO");
  ExpectPrinted(in, row, "(type (read \"foo\"))", "SYM");
  ExpectStr(in, row, "(read \"\\\"hi\\\" more\")", "hi");
  ExpectInt(in, row, "(read \"42\")", 42);
  ExpectInt(in, row, "(read \"-3\")", -3);
  ExpectReal(in, row, "(read \"1e3\")", 1000.0, 0);
  ExpectReal(in, row, "(read \"0.25\")", 0.25, 0);
  ExpectPrinted(in, row, "(read \"(a b) (c d)\")", "(A B)");
  ExpectPrinted(in, row, "(read \"((1 2) 3)\")", "((1 2) 3)");
  ExpectPrinted(in, row, "(read \"(1 \\\"x\\\" 2.5 y)\")", "(1 \"x\" 2.5 Y)");
  ExpectNil(in, row, "(read \"nil\")");
  ExpectPrinted(in, row, "(read \"a b\")", "A");
  ExpectInt(in, row, "(read \"  7\")", 7);
  ExpectInt(in, row, "(read \"7 8 9\")", 7);
  ExpectPrinted(in, row, "(type (read \"7\"))", "INT");
  ExpectPrinted(in, row, "(type (read \"7.0\"))", "REAL");
  ExpectPrinted(in, row, "(type (read \"(7)\"))", "LIST");
  ExpectPrinted(in, row, "(type (read \"\\\"7\\\"\"))", "STR");
  ExpectInt(in, row, "(eval (read \"(+ 1 2)\"))", 3);
  ExpectInt(in, row, "(length (read \"(1 2 3 4)\"))", 4);
  ExpectError(in, row, "(read 5)");
  ExpectError(in, row, "(read '(1 2))");
  ExpectError(in, row, "(read \"a\" \"b\")");
  ExpectInt(in, row, "(read \"1\")", 1);
}

}  // namespace

#endif
