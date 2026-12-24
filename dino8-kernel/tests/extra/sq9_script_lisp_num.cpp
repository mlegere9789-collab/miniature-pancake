// SQ9 script squad, numeric functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary).
// Each test is one Parity Register row. Expected values are worked out in the comments from the language definition and arithmetic
// (never from running the interpreter); every test has negative controls (wrong types, wrong counts, boundaries).
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq8_script_harness.h"

#include <cmath>

namespace {

using namespace sq8;

// D8-AUTOCAD-LISP-0233: "(max [number ...]) returns the largest argument, as a real if any argument is real and as an integer otherwise, with 0 for no arguments."
// Clauses: largest wins wherever it stands (first, middle, last); negatives; ties; one argument; all-integer result is an integer;
// any real argument (first, middle or last, also when it is not the largest) makes the result a real; no argument gives the integer 0;
// non-numbers (string, symbol, nil, list, T) are refused wherever they stand.
// Oracle (ordering of the reals on the number line):
//   max(4.07, -144) = 4.07;  max(-88, 19, 5, 2) = 19;  max(2.1, 4, 8) = 8 shown as the real 8.0 (a real is present although the largest is an integer);
//   max(3, 9, 1) = 9, max(9, 3, 1) = 9, max(1, 3, 9) = 9;  max(-3, -7) = -3, max(-7, -3) = -3;  max(5) = 5, max(5.5) = 5.5, max(-2) = -2;
//   max(3, 3) = 3;  max(3, 3.0) = 3.0 (real);  max(1, 2, 3.5) = 3.5, max(7, 2, 3.5) = 7.0, max(7, 3.5, 2) = 7.0, max(3.5, 7, 2) = 7.0.
D8_EXTRA_TEST(Sq9ScriptLisp0233Max) {
  Interp in;
  const char* row = "LISP-0233 max";
  ExpectReal(in, row, "(max 4.07 -144)", 4.07, 1e-12);
  ExpectInt(in, row, "(max -88 19 5 2)", 19);
  ExpectReal(in, row, "(max 2.1 4 8)", 8.0, 1e-12);
  ExpectInt(in, row, "(max 3 9 1)", 9);
  ExpectInt(in, row, "(max 9 3 1)", 9);
  ExpectInt(in, row, "(max 1 3 9)", 9);
  ExpectInt(in, row, "(max -3 -7)", -3);
  ExpectInt(in, row, "(max -7 -3)", -3);
  ExpectInt(in, row, "(max 5)", 5);
  ExpectReal(in, row, "(max 5.5)", 5.5, 1e-12);
  ExpectInt(in, row, "(max -2)", -2);
  ExpectInt(in, row, "(max 3 3)", 3);
  ExpectReal(in, row, "(max 3 3.0)", 3.0, 1e-12);
  ExpectReal(in, row, "(max 3.0 3)", 3.0, 1e-12);
  ExpectReal(in, row, "(max 1 2 3.5)", 3.5, 1e-12);
  ExpectReal(in, row, "(max 7 2 3.5)", 7.0, 1e-12);
  ExpectReal(in, row, "(max 7 3.5 2)", 7.0, 1e-12);
  ExpectReal(in, row, "(max 3.5 7 2)", 7.0, 1e-12);
  ExpectReal(in, row, "(max 3.5 2 7)", 7.0, 1e-12);
  ExpectReal(in, row, "(max -1.5 -2)", -1.5, 1e-12);
  ExpectReal(in, row, "(max -2 -1.5)", -1.5, 1e-12);
  ExpectInt(in, row, "(max)", 0);
  ExpectError(in, row, "(max \"a\" 1)");
  ExpectError(in, row, "(max 1 \"a\")");
  ExpectError(in, row, "(max 1 2 'a)");
  ExpectError(in, row, "(max 1 nil)");
  ExpectError(in, row, "(max '(1 2))");
  ExpectError(in, row, "(max 1 T)");
  ExpectError(in, row, "(max \"5\")");
}

// D8-AUTOCAD-LISP-0238: "(min [number ...]) returns the smallest argument, as a real if any argument is real and as an integer otherwise, with 0 for no arguments."
// Oracle (number line): min(683, -10.0) = -10.0 (real); min(73, 2, 48, 5) = 2; min(2, 4, 6.7) = 2 shown as the real 2.0 (a real is present);
//   min(3, 9, 1) = 1, min(9, 3, 1) = 1, min(1, 3, 9) = 1; min(-3, -7) = -7, min(-7, -3) = -7; min(5) = 5, min(5.5) = 5.5, min(-2) = -2;
//   min(3, 3) = 3; min(3, 3.0) = 3.0; min(5, 7, 3.5) = 3.5; min(1, 2, 3.5) = 1.0; min(1, 3.5, 2) = 1.0; min(3.5, 1, 2) = 1.0; min(-1.5, -2) = -2.0.
D8_EXTRA_TEST(Sq9ScriptLisp0238Min) {
  Interp in;
  const char* row = "LISP-0238 min";
  ExpectReal(in, row, "(min 683 -10.0)", -10.0, 1e-12);
  ExpectInt(in, row, "(min 73 2 48 5)", 2);
  ExpectReal(in, row, "(min 2 4 6.7)", 2.0, 1e-12);
  ExpectInt(in, row, "(min 3 9 1)", 1);
  ExpectInt(in, row, "(min 9 3 1)", 1);
  ExpectInt(in, row, "(min 1 3 9)", 1);
  ExpectInt(in, row, "(min -3 -7)", -7);
  ExpectInt(in, row, "(min -7 -3)", -7);
  ExpectInt(in, row, "(min 5)", 5);
  ExpectReal(in, row, "(min 5.5)", 5.5, 1e-12);
  ExpectInt(in, row, "(min -2)", -2);
  ExpectInt(in, row, "(min 3 3)", 3);
  ExpectReal(in, row, "(min 3 3.0)", 3.0, 1e-12);
  ExpectReal(in, row, "(min 3.0 3)", 3.0, 1e-12);
  ExpectReal(in, row, "(min 5 7 3.5)", 3.5, 1e-12);
  ExpectReal(in, row, "(min 1 2 3.5)", 1.0, 1e-12);
  ExpectReal(in, row, "(min 1 3.5 2)", 1.0, 1e-12);
  ExpectReal(in, row, "(min 3.5 1 2)", 1.0, 1e-12);
  ExpectReal(in, row, "(min -1.5 -2)", -2.0, 1e-12);
  ExpectReal(in, row, "(min -2 -1.5)", -2.0, 1e-12);
  ExpectInt(in, row, "(min)", 0);
  ExpectError(in, row, "(min \"a\" 1)");
  ExpectError(in, row, "(min 1 \"a\")");
  ExpectError(in, row, "(min 1 2 'a)");
  ExpectError(in, row, "(min 1 nil)");
  ExpectError(in, row, "(min '(1 2))");
  ExpectError(in, row, "(min 1 T)");
  ExpectError(in, row, "(min \"5\")");
}

// Reference cosine written for this test: the argument is reduced to [-pi, pi] with the long double value of 2 pi and the Maclaurin series
// cos x = sum (-1)^k x^(2k) / (2k)! is summed in long double (it does not call the library cosine the interpreter uses).
long double RefCos(long double x) {
  const long double kTwoPi = 6.283185307179586476925286766559005768L;
  x -= kTwoPi * std::floor(x / kTwoPi + 0.5L);
  long double term = 1.0L, sum = 1.0L;
  for (int k = 1; k < 40; ++k) {
    term *= -x * x / (static_cast<long double>(2 * k - 1) * static_cast<long double>(2 * k));
    sum += term;
  }
  return static_cast<double>(sum);
}

// D8-AUTOCAD-LISP-0140: "(cos ang) returns the cosine of an angle given in radians as a real."
// Clauses: radians (not degrees), the result is always a real (also for an integer argument), the standard values, negative / large arguments, wrong arguments refused.
// Oracle: cos 0 = 1, cos pi = -1, cos(pi/2) = 0 (|result| < 1e-15), cos(pi/3) = 1/2, cos(pi/4) = sqrt(2)/2, cos(2 pi) = 1, cos(-x) = cos(x);
// the integer arguments 1, 2, 3, 90 and 1000 (radians, so cos 90 is not 0 and not -0.0) come from the Maclaurin reference RefCos above; a degree reading would give cos(90) = 0.
// Negative controls: a string, a symbol, nil, a list, no argument and two arguments are errors.
D8_EXTRA_TEST(Sq9ScriptLisp0140Cos) {
  Interp in;
  const char* row = "LISP-0140 cos";
  ExpectReal(in, row, "(cos 0.0)", 1.0, 1e-15);
  ExpectReal(in, row, "(cos 3.141592653589793)", -1.0, 1e-15);
  ExpectReal(in, row, "(cos 1.5707963267948966)", 0.0, 1e-15);
  ExpectReal(in, row, "(cos 1.0471975511965976)", 0.5, 1e-15);
  ExpectReal(in, row, "(cos 0.7853981633974483)", std::sqrt(2.0) / 2.0, 1e-15);
  ExpectReal(in, row, "(cos 6.283185307179586)", 1.0, 1e-15);
  ExpectReal(in, row, "(cos -1.0471975511965976)", 0.5, 1e-15);
  ExpectReal(in, row, "(cos 4.71238898038469)", 0.0, 1e-15);
  ExpectReal(in, row, "(cos 0)", 1.0, 1e-15);   // an integer argument still gives a real
  for (int k : {1, 2, 3, 90, 1000}) {
    ExpectReal(in, row, "(cos " + std::to_string(k) + ")", static_cast<double>(RefCos(k)), 1e-12);
    ExpectReal(in, row, "(cos " + std::to_string(k) + ".0)", static_cast<double>(RefCos(k)), 1e-12);
  }
  ExpectReal(in, row, "(cos -2.5)", static_cast<double>(RefCos(2.5L)), 1e-12);
  ExpectReal(in, row, "(cos 0.1)", static_cast<double>(RefCos(0.1L)), 1e-12);
  ExpectReal(in, row, "(cos 0.5)", static_cast<double>(RefCos(0.5L)), 1e-12);
  ExpectError(in, row, "(cos \"0\")");
  ExpectError(in, row, "(cos 'x)");
  ExpectError(in, row, "(cos nil)");
  ExpectError(in, row, "(cos '(1.0))");
  ExpectError(in, row, "(cos)");
  ExpectError(in, row, "(cos 1.0 2.0)");
}

// D8-AUTOCAD-LISP-0123: "(atoi str) parses a string into an integer and discards any fractional part of the text."
// Clauses: whole numbers; a fractional part is dropped (toward zero, so the sign is kept and -3.9 gives -3); text after the leading number is ignored;
// text that does not begin with a number, and the empty string, give 0; the result is always an integer; a non-string argument is refused.
// Oracle: "97" -> 97, "3.9" -> 3 (the characters after the point are the fractional part), "-3.9" -> -3, "0.9" -> 0, ".5" -> 0 (no integer digits), "007" -> 7,
// "12abc" -> 12, "abc" -> 0, "" -> 0, "-17" -> -17, "-0" -> 0, "2147483647" -> 2147483647, "1 2" -> 1.
// Negative controls: an integer, a real, nil, a symbol, no argument and two arguments are errors.
D8_EXTRA_TEST(Sq9ScriptLisp0123Atoi) {
  Interp in;
  const char* row = "LISP-0123 atoi";
  ExpectInt(in, row, "(atoi \"97\")", 97);
  ExpectInt(in, row, "(atoi \"3.9\")", 3);
  ExpectInt(in, row, "(atoi \"-3.9\")", -3);
  ExpectInt(in, row, "(atoi \"0.9\")", 0);
  ExpectInt(in, row, "(atoi \".5\")", 0);
  ExpectInt(in, row, "(atoi \"007\")", 7);
  ExpectInt(in, row, "(atoi \"12abc\")", 12);
  ExpectInt(in, row, "(atoi \"abc\")", 0);
  ExpectInt(in, row, "(atoi \"\")", 0);
  ExpectInt(in, row, "(atoi \"-17\")", -17);
  ExpectInt(in, row, "(atoi \"-0\")", 0);
  ExpectInt(in, row, "(atoi \"2147483647\")", 2147483647LL);
  ExpectInt(in, row, "(atoi \"1 2\")", 1);
  ExpectInt(in, row, "(atoi \"5.0\")", 5);
  ExpectInt(in, row, "(atoi \"123456.789\")", 123456);
  ExpectError(in, row, "(atoi 97)");
  ExpectError(in, row, "(atoi 3.9)");
  ExpectError(in, row, "(atoi nil)");
  ExpectError(in, row, "(atoi 'x)");
  ExpectError(in, row, "(atoi)");
  ExpectError(in, row, "(atoi \"1\" \"2\")");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
