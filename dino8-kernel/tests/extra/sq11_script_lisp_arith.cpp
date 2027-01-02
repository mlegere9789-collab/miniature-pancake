// SQ11 script squad, arithmetic and logic functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary).
// One test per Parity Register row. Expected values are worked out in the comments from the language definition and arithmetic (never from
// a run of the interpreter); every test has negative controls (wrong types, wrong counts, zero divisors, unequal values).
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq11_script_harness.h"

#include <cmath>

namespace {

using namespace sq11;

constexpr double kPi = 3.14159265358979323846;

// D8-AUTOCAD-LISP-0250: "polar takes a 2D or 3D point, an angle in radians measured counterclockwise from the world X axis, and a distance, and returns
// a point of the same dimension offset accordingly."
// Clauses: angle in radians (not degrees); counterclockwise from +X (positive angle turns towards +Y); the distance scales the offset and a negative
// distance reverses it; the result is the base point plus d*(cos a, sin a); a 2D point gives a 2D point; a 3D point gives a 3D point with z unchanged;
// integer arguments are accepted (x and y come back as reals); bad arguments are refused (count, non-list point, one-coordinate point, string
// angle / distance / coordinate).
// Oracle (unit circle, Pythagoras): a = 0 gives (d, 0); pi/2 gives (0, d); pi gives (-d, 0); 3pi/2 gives (0, -d); -pi/2 gives (0, -d);
// pi/6 with d = 2 gives (sqrt 3, 1); pi/4 with d = sqrt 2 gives (1, 1); the angle atan(3/4) = 0.6435011087932844 with d = 5 gives the 3-4-5 triangle
// (4, 3); one radian (not degree) with d = 1 gives (cos 1, sin 1) = (0.5403023058681398, 0.8414709848078965) (published constants), where a degree
// reading of "1" would give (0.99985, 0.01745); d = 0 gives the base point; d = -2 at a = 0 gives (-2, 0); the base point is added: (1 2) at 0, 5 -> (6 2).
D8_EXTRA_TEST(Sq11ScriptLisp0250Polar) {
  Interp in;
  const char* row = "LISP-0250 polar";
  const double h = 1e-12;
  ExpectPoint(in, row, "(polar '(0 0) 0 5)", {5, 0}, h);
  ExpectPoint(in, row, "(polar '(0 0) 1.5707963267948966 5)", {0, 5}, h);
  ExpectPoint(in, row, "(polar '(0 0) 3.141592653589793 5)", {-5, 0}, h);
  ExpectPoint(in, row, "(polar '(0 0) 4.71238898038469 5)", {0, -5}, h);
  ExpectPoint(in, row, "(polar '(0 0) -1.5707963267948966 5)", {0, -5}, h);
  ExpectPoint(in, row, "(polar '(0 0) 6.283185307179586 5)", {5, 0}, h);
  ExpectPoint(in, row, "(polar '(0 0) 0.5235987755982988 2)", {std::sqrt(3.0), 1.0}, h);
  ExpectPoint(in, row, "(polar '(0 0) 0.7853981633974483 1.4142135623730951)", {1, 1}, h);
  ExpectPoint(in, row, "(polar '(0 0) 0.6435011087932844 5)", {4, 3}, h);
  ExpectPoint(in, row, "(polar '(0 0) 1 1)", {0.5403023058681398, 0.8414709848078965}, h);
  ExpectPoint(in, row, "(polar '(7 -3) 0.5 0)", {7, -3}, h);
  ExpectPoint(in, row, "(polar '(0 0) 0 -2)", {-2, 0}, h);
  ExpectPoint(in, row, "(polar '(0 0) 1.5707963267948966 -2)", {0, -2}, h);
  ExpectPoint(in, row, "(polar '(1 2) 0 5)", {6, 2}, h);
  ExpectPoint(in, row, "(polar '(-3 4) 3.141592653589793 1)", {-4, 4}, h);
  ExpectPoint(in, row, "(polar '(1.5 -2.5) 1.5707963267948966 0.5)", {1.5, -2.0}, h);
  // integer angle and distance arguments
  ExpectPoint(in, row, "(polar '(1 1) 0 1)", {2, 1}, h);
  ExpectPoint(in, row, "(polar (list 10 20) 0 -10)", {0, 20}, h);
  // the dimension of the result follows the point: two coordinates in, two out; three in, three out with z untouched
  ExpectPoint(in, row, "(polar '(1 2) 0 5)", {6, 2}, h);
  ExpectPoint(in, row, "(polar '(1 2 3) 0 5)", {6, 2, 3}, h, true);
  ExpectPoint(in, row, "(polar '(1 2 3) 1.5707963267948966 4)", {1, 6, 3}, h);
  ExpectPoint(in, row, "(polar '(1.0 2.0 -7.5) 3.141592653589793 1)", {0, 2, -7.5}, h);
  ExpectPoint(in, row, "(polar '(0 0 0) 0 1)", {1, 0, 0}, h);
  ExpectInt(in, row, "(length (polar '(4 5) 0 1))", 2);
  ExpectInt(in, row, "(length (polar '(4 5 6) 0 1))", 3);
  // refusals
  ExpectError(in, row, "(polar '(0 0) 0)");
  ExpectError(in, row, "(polar '(0 0))");
  ExpectError(in, row, "(polar)");
  ExpectError(in, row, "(polar '(0 0) 0 1 2)");
  ExpectError(in, row, "(polar 5 0 1)");
  ExpectError(in, row, "(polar \"ab\" 0 1)");
  ExpectError(in, row, "(polar '(1) 0 1)");
  ExpectError(in, row, "(polar nil 0 1)");
  ExpectError(in, row, "(polar '(0 0) \"0\" 1)");
  ExpectError(in, row, "(polar '(0 0) 0 \"1\")");
  ExpectError(in, row, "(polar '(0 0) nil 1)");
  ExpectError(in, row, "(polar '(0 \"a\") 0 1)");
  ExpectError(in, row, "(polar '(\"a\" 0) 0 1)");
}

// D8-AUTOCAD-LISP-0078: "/ divides the leading number by the product of all the following numbers, performs integer division if every argument is an
// integer, returns a lone argument unchanged, and returns 0 when called with no arguments."
// Clauses: first / (product of the rest); all-integer arguments give an integer quotient truncated toward zero; any real argument gives a real; one
// argument comes back unchanged (integer stays integer, real stays real); no argument gives the integer 0; a zero divisor (integer or real, anywhere
// after the first argument) is an error; non-numbers are refused wherever they stand.
// Oracle (arithmetic): 100 / (2*5) = 10; 100 / (3*3) = 11.1 -> 11; 100 / (3*4) = 8.33 -> 8; 17 / (2*2) = 4.25 -> 4; 8 / (2*2*2) = 1; 7/2 = 3.5 -> 3;
// 1/2 -> 0; -7/2 = -3.5 -> -3 (truncation toward zero, as the C integer division of the original); 7/-2 -> -3; -7/-2 -> 3; 6/3 = 2; 0/5 = 0;
// 7 / 2.0 = 3.5; 7.0 / 2 = 3.5; 1 / (2*4.0) = 0.125; 100 / (0.5*0.5) = 400.0; 7.5 / 2.5 = 3.0; 1/3.0 = 0.333...; 1.0 / (4*5) = 0.05; 60.0 / (2*3) = 10.0;
// (/ 5) = 5, (/ 2.5) = 2.5, (/ -3) = -3, (/ 0) = 0; (/) = 0.
D8_EXTRA_TEST(Sq11ScriptLisp0078Divide) {
  Interp in;
  const char* row = "LISP-0078 /";
  ExpectInt(in, row, "(/ 100 2 5)", 10);
  ExpectInt(in, row, "(/ 100 3 3)", 11);
  ExpectInt(in, row, "(/ 100 3 4)", 8);
  ExpectInt(in, row, "(/ 17 2 2)", 4);
  ExpectInt(in, row, "(/ 8 2 2 2)", 1);
  ExpectInt(in, row, "(/ 7 2)", 3);
  ExpectInt(in, row, "(/ 1 2)", 0);
  ExpectInt(in, row, "(/ -7 2)", -3);
  ExpectInt(in, row, "(/ 7 -2)", -3);
  ExpectInt(in, row, "(/ -7 -2)", 3);
  ExpectInt(in, row, "(/ 6 3)", 2);
  ExpectInt(in, row, "(/ 0 5)", 0);
  ExpectInt(in, row, "(/ (+ 3 4) 2)", 3);
  ExpectReal(in, row, "(/ 7 2.0)", 3.5, 1e-15);
  ExpectReal(in, row, "(/ 7.0 2)", 3.5, 1e-15);
  ExpectReal(in, row, "(/ 1 2 4.0)", 0.125, 1e-15);
  ExpectReal(in, row, "(/ 1 2.0 4)", 0.125, 1e-15);
  ExpectReal(in, row, "(/ 1.0 4 5)", 0.05, 1e-15);
  ExpectReal(in, row, "(/ 60.0 2 3)", 10.0, 1e-15);
  ExpectReal(in, row, "(/ 100 0.5 0.5)", 400.0, 1e-12);
  ExpectReal(in, row, "(/ 7.5 2.5)", 3.0, 1e-15);
  ExpectReal(in, row, "(/ 1 3.0)", 1.0 / 3.0, 1e-15);
  ExpectReal(in, row, "(/ -9.0 4)", -2.25, 1e-15);
  ExpectReal(in, row, "(/ 0.0 5)", 0.0, 1e-15);
  ExpectInt(in, row, "(/ 5)", 5);
  ExpectReal(in, row, "(/ 2.5)", 2.5, 1e-15);
  ExpectInt(in, row, "(/ -3)", -3);
  ExpectInt(in, row, "(/ 0)", 0);
  ExpectInt(in, row, "(/)", 0);
  ExpectError(in, row, "(/ 5 0)");
  ExpectError(in, row, "(/ 5.0 0)");
  ExpectError(in, row, "(/ 5 0.0)");
  ExpectError(in, row, "(/ 0 0)");
  ExpectError(in, row, "(/ 100 5 0)");
  ExpectError(in, row, "(/ 100 0 5)");
  ExpectError(in, row, "(/ \"a\" 2)");
  ExpectError(in, row, "(/ 6 \"2\")");
  ExpectError(in, row, "(/ 6 'a)");
  ExpectError(in, row, "(/ 6 nil)");
  ExpectError(in, row, "(/ '(1 2) 2)");
  ExpectError(in, row, "(/ \"5\")");
}

// D8-AUTOCAD-LISP-0077: "+ returns the sum of any number of integers and reals, returning 0 for no arguments, returning the single argument unchanged,
// and yielding a real when any argument is real."
// Clauses: sum of any count; no argument gives the integer 0; one argument comes back unchanged (type kept); a real anywhere (first, middle, last)
// makes the result a real even when the sum is whole or zero; all-integer sums stay integers; negatives; non-numbers are refused wherever they stand
// (also as the single argument).
// Oracle (arithmetic): 1+2+3+4+5 = 15; 1+...+10 = 55; -3+8 = 5; 10-3-7 = 0; 100000+200000 = 300000; 1+2.0 = 3.0; 1+2+3.0+4 = 10.0; 0.5+0.25 = 0.75;
// 0.1+0.2 = 0.3 within 1e-15; 1.5-1.5 = 0.0 real; 3-3.0 = 0.0 real.
D8_EXTRA_TEST(Sq11ScriptLisp0077Plus) {
  Interp in;
  const char* row = "LISP-0077 +";
  ExpectInt(in, row, "(+ 1 2 3 4 5)", 15);
  ExpectInt(in, row, "(+ 1 2 3 4 5 6 7 8 9 10)", 55);
  ExpectInt(in, row, "(+ -3 8)", 5);
  ExpectInt(in, row, "(+ 10 -3 -7)", 0);
  ExpectInt(in, row, "(+ 100000 200000)", 300000);
  ExpectInt(in, row, "(+ 4 5)", 9);
  ExpectInt(in, row, "(+)", 0);
  ExpectInt(in, row, "(+ 7)", 7);
  ExpectInt(in, row, "(+ -2)", -2);
  ExpectInt(in, row, "(+ 0)", 0);
  ExpectReal(in, row, "(+ 7.5)", 7.5, 1e-15);
  ExpectReal(in, row, "(+ -0.25)", -0.25, 1e-15);
  ExpectReal(in, row, "(+ 1 2.0)", 3.0, 1e-15);
  ExpectReal(in, row, "(+ 1.0 2)", 3.0, 1e-15);
  ExpectReal(in, row, "(+ 1 2 3.0 4)", 10.0, 1e-15);
  ExpectReal(in, row, "(+ 1 2 3 4.5)", 10.5, 1e-15);
  ExpectReal(in, row, "(+ 2.5 1 1)", 4.5, 1e-15);
  ExpectReal(in, row, "(+ 0.5 0.25)", 0.75, 1e-15);
  ExpectReal(in, row, "(+ 0.1 0.2)", 0.3, 1e-15);
  ExpectReal(in, row, "(+ 1.5 -1.5)", 0.0, 1e-15);
  ExpectReal(in, row, "(+ 3 -3.0)", 0.0, 1e-15);
  ExpectError(in, row, "(+ 1 \"2\")");
  ExpectError(in, row, "(+ \"1\" 2)");
  ExpectError(in, row, "(+ 1 nil)");
  ExpectError(in, row, "(+ nil 1)");
  ExpectError(in, row, "(+ 1 'a)");
  ExpectError(in, row, "(+ '(1) 2)");
  ExpectError(in, row, "(+ 1 2 T)");
  ExpectError(in, row, "(+ \"5\")");
  ExpectError(in, row, "(+ nil)");
}

// D8-AUTOCAD-LISP-0092: "1- returns its integer or real argument reduced by one, preserving the numeric type."
// Clauses: n-1 for integers and reals, including zero, negatives and the step across zero; an integer stays an integer, a real stays a real (also when
// the result is whole); exactly one argument; non-numbers refused.
// Oracle (arithmetic): 5-1 = 4; 0-1 = -1; -3-1 = -4; 1-1 = 0; 100000-1 = 99999; 5.5-1 = 4.5; 0.0-1 = -1.0; -17.5-1 = -18.5; 1.0-1 = 0.0 (real); 0.25-1 = -0.75.
D8_EXTRA_TEST(Sq11ScriptLisp0092OneMinus) {
  Interp in;
  const char* row = "LISP-0092 1-";
  ExpectInt(in, row, "(1- 5)", 4);
  ExpectInt(in, row, "(1- 0)", -1);
  ExpectInt(in, row, "(1- -3)", -4);
  ExpectInt(in, row, "(1- 1)", 0);
  ExpectInt(in, row, "(1- 100000)", 99999);
  ExpectReal(in, row, "(1- 5.5)", 4.5, 1e-15);
  ExpectReal(in, row, "(1- 0.0)", -1.0, 1e-15);
  ExpectReal(in, row, "(1- -17.5)", -18.5, 1e-15);
  ExpectReal(in, row, "(1- 1.0)", 0.0, 1e-15);
  ExpectReal(in, row, "(1- 0.25)", -0.75, 1e-15);
  ExpectInt(in, row, "(1- (1- 3))", 1);
  ExpectError(in, row, "(1- \"a\")");
  ExpectError(in, row, "(1- nil)");
  ExpectError(in, row, "(1- 'a)");
  ExpectError(in, row, "(1- '(1))");
  ExpectError(in, row, "(1-)");
  ExpectError(in, row, "(1- 1 2)");
}

// D8-AUTOCAD-LISP-0090: "= returns T when all arguments are numerically or textually equal, treating integer and real of the same value as equal,
// with T for a single argument."
// Clauses: numbers compare by value (integer 4 = real 4.0, either order); different numbers give nil in both orders; strings compare by text, case-
// sensitively, and a prefix is not equal; more than two arguments: T only when every one equals the next (a difference anywhere gives nil); a single
// argument gives T.
// Oracle (definition of equality): 4 = 4, 4 = 4.0, 4.0 = 4, 2.5 = 2.5; 20 != 388, 3 != 4, 4 != 3, 2.5 != 2.6; "me" = "me", "" = "", "a" != "A",
// "abc" != "abd", "ab" != "abc", "abc" != "ab"; (3 3 3) all equal; (3 3 4), (4 3 3), (3 4 3) not; (3 3.0 3) equal; ("a" "a" "a") equal, ("a" "a" "b") not.
D8_EXTRA_TEST(Sq11ScriptLisp0090Equal) {
  Interp in;
  const char* row = "LISP-0090 =";
  ExpectT(in, row, "(= 4 4)");
  ExpectT(in, row, "(= 4 4.0)");
  ExpectT(in, row, "(= 4.0 4)");
  ExpectT(in, row, "(= 2.5 2.5)");
  ExpectT(in, row, "(= -6 -6)");
  ExpectNil(in, row, "(= 20 388)");
  ExpectNil(in, row, "(= 3 4)");
  ExpectNil(in, row, "(= 4 3)");
  ExpectNil(in, row, "(= 2.5 2.6)");
  ExpectNil(in, row, "(= 4 4.5)");
  ExpectNil(in, row, "(= 6 -6)");
  ExpectT(in, row, "(= \"me\" \"me\")");
  ExpectT(in, row, "(= \"\" \"\")");
  ExpectNil(in, row, "(= \"me\" \"you\")");
  ExpectNil(in, row, "(= \"a\" \"A\")");
  ExpectNil(in, row, "(= \"abc\" \"abd\")");
  ExpectNil(in, row, "(= \"ab\" \"abc\")");
  ExpectNil(in, row, "(= \"abc\" \"ab\")");
  ExpectT(in, row, "(= 3 3 3)");
  ExpectNil(in, row, "(= 3 3 4)");
  ExpectNil(in, row, "(= 4 3 3)");
  ExpectNil(in, row, "(= 3 4 3)");
  ExpectT(in, row, "(= 3 3.0 3)");
  ExpectT(in, row, "(= 3 3 3 3 3 3)");
  ExpectNil(in, row, "(= 3 3 3 3 4)");
  ExpectNil(in, row, "(= 3 3 3 3 3 4)");
  ExpectNil(in, row, "(= 3 3 3 4 3)");
  ExpectT(in, row, "(= \"a\" \"a\" \"a\")");
  ExpectNil(in, row, "(= \"a\" \"a\" \"b\")");
  ExpectNil(in, row, "(= \"b\" \"a\" \"a\")");
  ExpectError(in, row, "(=)");
  // a number never equals a string, whatever the text: the answer is never T (nil, or a type error)
  for (const char* e : {"(= 0 \"\")", "(= \"\" 0)", "(= 1 \"1\")", "(= \"1\" 1)", "(= 0.0 \"0\")", "(= \"0\" 0.0)", "(= 5 \"five\" 5)"}) {
    const Outcome o = Run(in, e);
    Report(o.threw || o.v.t == Value::T::Nil, row, e, "nil or an error (a number is not equal to a string)", Show(o));
  }
  ExpectT(in, row, "(= 5)");
  ExpectT(in, row, "(= 0)");
  ExpectT(in, row, "(= 2.5)");
  ExpectT(in, row, "(= \"x\")");
  ExpectT(in, row, "(= (+ 1 1) 2)");
  ExpectT(in, row, "(= (strcat \"a\" \"b\") \"ab\")");
}

// D8-AUTOCAD-LISP-0110: "and returns nil as soon as any argument evaluates to nil, otherwise T, and T when called with no arguments."
// Clauses: no argument gives T; all non-nil arguments give T itself (not the last value); a nil anywhere (first, middle, last) gives nil; the arguments
// are evaluated left to right and evaluation stops at the first nil (later arguments have no effect and cannot raise errors); zero, the empty string
// and a number are non-nil.
// Oracle (definition): (and) = T; (and 1 2 3) = T although the last value is 3; (and 5) = T; (and 0) = T; (and "") = T; (and nil 1), (and 1 nil 1),
// (and 1 nil) = nil; (and (setq a 1) nil (setq b 2)) = nil with a = 1 and b still unbound; (and nil (/ 1 0)) = nil, while (and T (/ 1 0)) is an error;
// (and (setq a 1) (setq b 2)) = T with a = 1 and b = 2 (both evaluated, in order).
D8_EXTRA_TEST(Sq11ScriptLisp0110And) {
  Interp in;
  const char* row = "LISP-0110 and";
  ExpectT(in, row, "(and)");
  ExpectT(in, row, "(and T)");
  ExpectT(in, row, "(and 1 2 3)");
  ExpectT(in, row, "(and 5)");
  ExpectT(in, row, "(and 0)");
  ExpectT(in, row, "(and \"\")");
  ExpectT(in, row, "(and 2.5 \"abc\" '(1 2))");
  ExpectT(in, row, "(and (= 1 1) (< 1 2))");
  ExpectNil(in, row, "(and nil)");
  ExpectNil(in, row, "(and nil 1)");
  ExpectNil(in, row, "(and 1 nil 1)");
  ExpectNil(in, row, "(and 1 2 nil)");
  ExpectNil(in, row, "(and '())");
  ExpectNil(in, row, "(and (= 1 2) (< 1 2))");
  ExpectNil(in, row, "(and (= 1 1) (> 1 2))");
  ExpectNil(in, row, "(and (setq a 1) nil (setq b 2))");
  ExpectInt(in, row, "a", 1);
  ExpectNil(in, row, "(boundp 'b)");
  ExpectT(in, row, "(and (setq a 5) (setq b 2))");
  ExpectInt(in, row, "a", 5);
  ExpectInt(in, row, "b", 2);
  ExpectNil(in, row, "(and nil (/ 1 0))");
  ExpectError(in, row, "(and T (/ 1 0))");
  ExpectT(in, row, "(and (progn (setq order '(1)) T) (progn (setq order (append order '(2))) T))");
  ExpectPrinted(in, row, "order", "(1 2)");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
