// SQ9 script squad, transcendental, conversion, string and list functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary).
// Each test is one Parity Register row. The expected values are worked out in the comments from the definition of the function and from arithmetic; the transcendental
// functions are compared against series written in this file (Maclaurin sums in long double), never against the library function the interpreter calls.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq8_script_harness.h"

#include <cmath>
#include <string>

namespace {

using namespace sq8;

const long double kPiL = 3.141592653589793238462643383279502884L;

long double RefSin(long double x) {
  const long double two_pi = 2 * kPiL;
  x -= two_pi * std::floor(x / two_pi + 0.5L);   // into [-pi, pi]
  long double term = x, sum = x;
  for (int k = 1; k < 40; ++k) {
    term *= -x * x / (static_cast<long double>(2 * k) * static_cast<long double>(2 * k + 1));
    sum += term;
  }
  return sum;
}
// exp by its Maclaurin series; a negative argument through 1 / exp(-x) so that no term cancels.
long double RefExp(long double x) {
  if (x < 0) return 1.0L / RefExp(-x);
  long double term = 1.0L, sum = 1.0L;
  for (int n = 1; n < 120; ++n) { term *= x / n; sum += term; }
  return sum;
}
// ln x = k ln 2 + ln m with x = m 2^k, m in [0.75, 1.5); ln m = 2 (z + z^3/3 + z^5/5 + ...), z = (m - 1) / (m + 1).
long double RefLnSeries(long double m) {
  const long double z = (m - 1) / (m + 1), z2 = z * z;
  long double term = z, sum = 0;
  for (int k = 0; k < 200; ++k) { sum += term / (2 * k + 1); term *= z2; }
  return 2 * sum;
}
long double RefLog(long double x) {
  int k = 0;
  long double m = std::frexp(x, &k);   // x = m 2^k with m in [0.5, 1)
  if (m < 0.75L) { m *= 2; --k; }      // m in [0.75, 1.5)
  return k * RefLnSeries(2.0L) + RefLnSeries(m);
}
// Euler's series atan x = sum 2^2n (n!)^2 / (2n+1)! x^(2n+1) / (1+x^2)^(n+1); large arguments through atan x = pi/2 - atan (1/x).
long double RefAtan(long double x) {
  if (x < 0) return -RefAtan(-x);
  if (x > 1) return kPiL / 2 - RefAtan(1 / x);
  const long double q = x * x / (1 + x * x);
  long double term = x / (1 + x * x), sum = 0;
  for (int n = 0; n < 300; ++n) { sum += term; term *= (2.0L * n + 2) / (2.0L * n + 3) * q; }
  return sum;
}
// atan2 (y, x) from the quadrant rules: x > 0 -> atan(y/x); x < 0 -> atan(y/x) +- pi by the sign of y; x = 0 -> +-pi/2.
long double RefAtan2(long double y, long double x) {
  if (x > 0) return RefAtan(y / x);
  if (x < 0) return RefAtan(y / x) + (y >= 0 ? kPiL : -kPiL);
  return y > 0 ? kPiL / 2 : -kPiL / 2;
}

// D8-AUTOCAD-LISP-0276: "sin returns the sine of an angle given in radians as a real number."
// Clauses: radians (sin 90 is not 1), real result also for integer arguments, the exact zero, the standard values, odd symmetry, wrong arguments refused.
// Oracle: sin 0 = 0 (a real), sin(pi/2) = 1, sin(pi) = 0 (|result| < 1e-15), sin(pi/6) = 1/2, sin(pi/4) = sqrt 2 / 2, sin(-x) = -sin x, sin(3 pi/2) = -1; the integer and large
// arguments 1, 2, 3, 90, 1000 and the reals 0.1, 0.5, -2.5 from the Maclaurin reference RefSin above; a degree reading would give sin 90 = 1.
D8_EXTRA_TEST(Sq9ScriptLisp0276Sin) {
  Interp in;
  const char* row = "LISP-0276 sin";
  ExpectReal(in, row, "(sin 0.0)", 0.0, 1e-15);
  ExpectReal(in, row, "(sin 0)", 0.0, 1e-15);
  ExpectReal(in, row, "(sin 1.5707963267948966)", 1.0, 1e-15);
  ExpectReal(in, row, "(sin 3.141592653589793)", 0.0, 1e-15);
  ExpectReal(in, row, "(sin 0.5235987755982988)", 0.5, 1e-15);
  ExpectReal(in, row, "(sin 0.7853981633974483)", std::sqrt(2.0) / 2.0, 1e-15);
  ExpectReal(in, row, "(sin -0.5235987755982988)", -0.5, 1e-15);
  ExpectReal(in, row, "(sin 4.71238898038469)", -1.0, 1e-15);
  for (int k : {1, 2, 3, 90, 1000}) {
    ExpectReal(in, row, "(sin " + std::to_string(k) + ")", static_cast<double>(RefSin(k)), 1e-12);
    ExpectReal(in, row, "(sin " + std::to_string(k) + ".0)", static_cast<double>(RefSin(k)), 1e-12);
  }
  ExpectReal(in, row, "(sin 0.1)", static_cast<double>(RefSin(0.1L)), 1e-12);
  ExpectReal(in, row, "(sin 0.5)", static_cast<double>(RefSin(0.5L)), 1e-12);
  ExpectReal(in, row, "(sin -2.5)", static_cast<double>(RefSin(-2.5L)), 1e-12);
  ExpectError(in, row, "(sin \"0\")");
  ExpectError(in, row, "(sin 'x)");
  ExpectError(in, row, "(sin nil)");
  ExpectError(in, row, "(sin '(1.0))");
  ExpectError(in, row, "(sin)");
  ExpectError(in, row, "(sin 1.0 2.0)");
}

// D8-AUTOCAD-LISP-0121: "atan returns the arctangent in radians of one number or of the quotient of two, with plus or minus half pi when the divisor is zero, in the range -pi/2 to pi/2 for one argument."
// Clauses: one argument gives the principal value in (-pi/2, pi/2) (never outside it, also for huge arguments); two arguments (atan y x) give the angle of the point (x, y) in all four
// quadrants (so the range is -pi to pi); the divisor zero gives +pi/2 for a positive and -pi/2 for a negative dividend; a zero dividend gives 0 for a positive and pi for a negative divisor;
// the result is a real (also for integer arguments); strings, nil, no argument and three arguments are errors.
// Oracle: atan 1 = pi/4, atan 0 = 0, atan -1 = -pi/4, atan(sqrt 3) = pi/3, atan(1/sqrt 3) = pi/6; atan 1e10 = pi/2 - 1e-10 (below pi/2); (atan 1 1) = pi/4, (atan 1 -1) = 3 pi/4,
// (atan -1 -1) = -3 pi/4, (atan -1 1) = -pi/4; (atan 2.0 -3.0) = pi - atan(2/3) = 2.5535900500422257 from Euler's series RefAtan2; (atan 1.0 0.0) = pi/2, (atan -1.0 0.0) = -pi/2, (atan 5 0) = pi/2;
// (atan 0 5) = 0, (atan 0 -5) = pi; quotients of different size with the same quotient (atan 2 4) = (atan 1 2) = atan 0.5.
D8_EXTRA_TEST(Sq9ScriptLisp0121Atan) {
  Interp in;
  const char* row = "LISP-0121 atan";
  const double kPi = static_cast<double>(kPiL);
  ExpectReal(in, row, "(atan 1)", kPi / 4, 1e-14);
  ExpectReal(in, row, "(atan 1.0)", kPi / 4, 1e-14);
  ExpectReal(in, row, "(atan 0)", 0.0, 1e-15);
  ExpectReal(in, row, "(atan -1)", -kPi / 4, 1e-14);
  ExpectReal(in, row, "(atan 1.7320508075688772)", kPi / 3, 1e-14);
  ExpectReal(in, row, "(atan 0.5773502691896257)", kPi / 6, 1e-14);
  ExpectReal(in, row, "(atan 1e10)", static_cast<double>(kPiL / 2 - 1e-10L), 1e-14);
  ExpectReal(in, row, "(atan -1e10)", static_cast<double>(-kPiL / 2 + 1e-10L), 1e-14);
  ExpectReal(in, row, "(atan 0.5)", static_cast<double>(RefAtan(0.5L)), 1e-14);
  ExpectReal(in, row, "(atan 3)", static_cast<double>(RefAtan(3.0L)), 1e-14);
  ExpectReal(in, row, "(atan 1 1)", kPi / 4, 1e-14);
  ExpectReal(in, row, "(atan 1 -1)", 3 * kPi / 4, 1e-14);
  ExpectReal(in, row, "(atan -1 -1)", -3 * kPi / 4, 1e-14);
  ExpectReal(in, row, "(atan -1 1)", -kPi / 4, 1e-14);
  ExpectReal(in, row, "(atan 2.0 -3.0)", static_cast<double>(RefAtan2(2.0L, -3.0L)), 1e-14);
  ExpectReal(in, row, "(atan 2.0 -3.0)", 2.5535900500422257, 1e-9);
  ExpectReal(in, row, "(atan -2.0 3.0)", static_cast<double>(RefAtan2(-2.0L, 3.0L)), 1e-14);
  ExpectReal(in, row, "(atan 1.0 0.0)", kPi / 2, 1e-14);
  ExpectReal(in, row, "(atan -1.0 0.0)", -kPi / 2, 1e-14);
  ExpectReal(in, row, "(atan 5 0)", kPi / 2, 1e-14);
  ExpectReal(in, row, "(atan 0 5)", 0.0, 1e-15);
  ExpectReal(in, row, "(atan 0 -5)", kPi, 1e-14);
  ExpectReal(in, row, "(atan 2 4)", static_cast<double>(RefAtan(0.5L)), 1e-14);
  ExpectReal(in, row, "(atan 1 2)", static_cast<double>(RefAtan(0.5L)), 1e-14);
  ExpectReal(in, row, "(atan 3 4)", static_cast<double>(RefAtan2(3.0L, 4.0L)), 1e-14);
  ExpectReal(in, row, "(atan -3 -4)", static_cast<double>(RefAtan2(-3.0L, -4.0L)), 1e-14);
  ExpectError(in, row, "(atan \"1\")");
  ExpectError(in, row, "(atan 1 \"1\")");
  ExpectError(in, row, "(atan nil)");
  ExpectError(in, row, "(atan 'x)");
  ExpectError(in, row, "(atan)");
  ExpectError(in, row, "(atan 1 2 3)");
}

// D8-AUTOCAD-LISP-0167: "(exp num) returns e raised to the given power as a real."
// Oracle: exp 0 = 1 (a real, also for the integer 0); exp 1 = e = 2.718281828459045; exp 2 = e^2 = 7.38905609893065; exp -1 = 1/e = 0.36787944117144233; exp -0.4 = 0.6703200460356393;
// exp 10 = 22026.465794806718; every other value from the Maclaurin series RefExp above; exp(a + b) = exp a * exp b is checked at (0.3, 0.4); the result is positive for a negative argument.
// Negative controls: a string, nil, a symbol, no argument and two arguments are errors.
D8_EXTRA_TEST(Sq9ScriptLisp0167Exp) {
  Interp in;
  const char* row = "LISP-0167 exp";
  ExpectReal(in, row, "(exp 0)", 1.0, 1e-15);
  ExpectReal(in, row, "(exp 0.0)", 1.0, 1e-15);
  ExpectReal(in, row, "(exp 1)", 2.718281828459045, 1e-14);
  ExpectReal(in, row, "(exp 1.0)", 2.718281828459045, 1e-14);
  ExpectReal(in, row, "(exp 2.0)", 7.38905609893065, 1e-12);
  ExpectReal(in, row, "(exp -1.0)", 0.36787944117144233, 1e-15);
  ExpectReal(in, row, "(exp -0.4)", 0.6703200460356393, 1e-15);
  ExpectReal(in, row, "(exp 10.0)", 22026.465794806718, 1e-8);
  for (double x : {0.1, 0.5, 3.3, -2.5, -7.0}) {
    char b[32];
    std::snprintf(b, sizeof b, "%.17g", x);
    const double want = static_cast<double>(RefExp(x));
    ExpectReal(in, row, std::string("(exp ") + b + ")", want, 1e-12 * (1 + want));
  }
  ExpectReal(in, row, "(* (exp 0.3) (exp 0.4))", static_cast<double>(RefExp(0.7L)), 1e-14);
  ExpectReal(in, row, "(exp 0.7)", static_cast<double>(RefExp(0.7L)), 1e-14);
  ExpectError(in, row, "(exp \"1\")");
  ExpectError(in, row, "(exp nil)");
  ExpectError(in, row, "(exp 'x)");
  ExpectError(in, row, "(exp)");
  ExpectError(in, row, "(exp 1 2)");
}

// D8-AUTOCAD-LISP-0228: "(log num) returns the natural logarithm of a positive number as a real."
// Oracle: log 1 = 0 (real); log e = 1; log 10 = 2.302585092994046; log 2 = 0.6931471805599453; log 0.5 = -ln 2; log 4.5 = 1.5040773967762742 and log 1.22 = 0.19885085874516517 (series RefLog
// above: ln x = k ln 2 + 2 atanh((m-1)/(m+1)) for x = m 2^k); log 1000000 = 6 ln 10 = 13.815510557964274; log(a b) = log a + log b at (3, 7); an integer argument works as well.
// Negative controls: zero and negative numbers have no real logarithm (errors), also a string, nil, no argument, two arguments.
D8_EXTRA_TEST(Sq9ScriptLisp0228Log) {
  Interp in;
  const char* row = "LISP-0228 log";
  ExpectReal(in, row, "(log 1)", 0.0, 1e-15);
  ExpectReal(in, row, "(log 1.0)", 0.0, 1e-15);
  ExpectReal(in, row, "(log 2.718281828459045)", 1.0, 1e-14);
  ExpectReal(in, row, "(log 10)", 2.302585092994046, 1e-14);
  ExpectReal(in, row, "(log 2)", 0.6931471805599453, 1e-14);
  ExpectReal(in, row, "(log 0.5)", -0.6931471805599453, 1e-14);
  ExpectReal(in, row, "(log 4.5)", 1.5040773967762742, 1e-14);
  ExpectReal(in, row, "(log 1.22)", 0.19885085874516517, 1e-14);
  ExpectReal(in, row, "(log 1000000)", 13.815510557964274, 1e-12);
  for (double x : {0.001, 0.3, 1.5, 3.0, 7.0, 21.0, 12345.678}) {
    char b[32];
    std::snprintf(b, sizeof b, "%.17g", x);
    ExpectReal(in, row, std::string("(log ") + b + ")", static_cast<double>(RefLog(x)), 1e-12);
  }
  ExpectReal(in, row, "(+ (log 3) (log 7))", static_cast<double>(RefLog(21.0L)), 1e-12);
  ExpectError(in, row, "(log 0)");
  ExpectError(in, row, "(log 0.0)");
  ExpectError(in, row, "(log -1)");
  ExpectError(in, row, "(log -2.5)");
  ExpectError(in, row, "(log \"2\")");
  ExpectError(in, row, "(log nil)");
  ExpectError(in, row, "(log)");
  ExpectError(in, row, "(log 2 3)");
}

// D8-AUTOCAD-LISP-0278: "sqrt yields the real-number square root of its numeric argument."
// Oracle: the squares 4, 9, 0.25, 2.25, 1e10 give 2, 3, 0.5, 1.5, 1e5 (as reals, also for the integers 4 and 9); sqrt 0 = 0.0; sqrt 2 = 1.4142135623730951; sqrt 3 = 1.7320508075688772;
// every result r satisfies r >= 0 and r * r = x within 1e-15 relative (checked for 2, 3, 7, 0.1, 123456.789); a negative argument has no real root (error), also a string, nil, no argument, two arguments.
D8_EXTRA_TEST(Sq9ScriptLisp0278Sqrt) {
  Interp in;
  const char* row = "LISP-0278 sqrt";
  ExpectReal(in, row, "(sqrt 4)", 2.0, 1e-15);
  ExpectReal(in, row, "(sqrt 9)", 3.0, 1e-15);
  ExpectReal(in, row, "(sqrt 4.0)", 2.0, 1e-15);
  ExpectReal(in, row, "(sqrt 0.25)", 0.5, 1e-15);
  ExpectReal(in, row, "(sqrt 2.25)", 1.5, 1e-15);
  ExpectReal(in, row, "(sqrt 1e10)", 1e5, 1e-9);
  ExpectReal(in, row, "(sqrt 0)", 0.0, 1e-300);
  ExpectReal(in, row, "(sqrt 0.0)", 0.0, 1e-300);
  ExpectReal(in, row, "(sqrt 1)", 1.0, 1e-15);
  ExpectReal(in, row, "(sqrt 2.0)", 1.4142135623730951, 1e-15);
  ExpectReal(in, row, "(sqrt 3)", 1.7320508075688772, 1e-15);
  for (double x : {2.0, 3.0, 7.0, 0.1, 123456.789}) {
    char b[32];
    std::snprintf(b, sizeof b, "%.17g", x);
    const Outcome o = Run(in, std::string("(sqrt ") + b + ")");
    const bool ok = !o.threw && o.v.t == Value::T::Real && o.v.r >= 0 && std::fabs(o.v.r * o.v.r - x) <= 1e-15 * x * 4;
    Report(ok, row, std::string("(sqrt ") + b + ")", "r >= 0 and r*r = x", Show(o));
  }
  ExpectError(in, row, "(sqrt -4)");
  ExpectError(in, row, "(sqrt -0.5)");
  ExpectError(in, row, "(sqrt \"4\")");
  ExpectError(in, row, "(sqrt nil)");
  ExpectError(in, row, "(sqrt)");
  ExpectError(in, row, "(sqrt 4 9)");
}

// D8-AUTOCAD-LISP-0206: "(itoa int) converts an integer, positive or negative, to its decimal string form."
// Oracle (decimal notation by hand): 33 -> "33", -17 -> "-17", 0 -> "0", 7 -> "7", 100 -> "100", 2147483647 -> "2147483647", -2147483648 -> "-2147483648", 10 -> "10", -5 -> "-5".
// Negative controls: a real (even a whole one), a string, nil, a symbol, no argument and two arguments are errors.
D8_EXTRA_TEST(Sq9ScriptLisp0206Itoa) {
  Interp in;
  const char* row = "LISP-0206 itoa";
  ExpectStr(in, row, "(itoa 33)", "33");
  ExpectStr(in, row, "(itoa -17)", "-17");
  ExpectStr(in, row, "(itoa 0)", "0");
  ExpectStr(in, row, "(itoa 7)", "7");
  ExpectStr(in, row, "(itoa 100)", "100");
  ExpectStr(in, row, "(itoa 10)", "10");
  ExpectStr(in, row, "(itoa -5)", "-5");
  ExpectStr(in, row, "(itoa 2147483647)", "2147483647");
  ExpectStr(in, row, "(itoa -2147483648)", "-2147483648");
  ExpectInt(in, row, "(atoi (itoa 4711))", 4711);
  ExpectError(in, row, "(itoa 3.0)");
  ExpectError(in, row, "(itoa 3.5)");
  ExpectError(in, row, "(itoa \"3\")");
  ExpectError(in, row, "(itoa nil)");
  ExpectError(in, row, "(itoa 'x)");
  ExpectError(in, row, "(itoa)");
  ExpectError(in, row, "(itoa 1 2)");
}

// D8-AUTOCAD-LISP-0122: "(atof str) turns a numeric string into a real, so that integer-looking text such as "3" yields 3.0."
// Oracle (decimal notation by hand): "97.1" -> 97.1, "3" -> 3.0 (a real, not the integer 3), "3.9" -> 3.9, "-2.5" -> -2.5, ".5" -> 0.5, "0.1" -> 0.1, "12abc" -> 12.0 (text after the number is ignored),
// "abc" -> 0.0, "" -> 0.0, "-0" -> 0.0, "1000000" -> 1e6, "0.000125" -> 1.25e-4.
// Negative controls: an integer, a real, nil, a symbol, no argument and two arguments are errors.
D8_EXTRA_TEST(Sq9ScriptLisp0122Atof) {
  Interp in;
  const char* row = "LISP-0122 atof";
  ExpectReal(in, row, "(atof \"97.1\")", 97.1, 1e-12);
  ExpectReal(in, row, "(atof \"3\")", 3.0, 1e-15);
  ExpectReal(in, row, "(atof \"3.9\")", 3.9, 1e-12);
  ExpectReal(in, row, "(atof \"-2.5\")", -2.5, 1e-15);
  ExpectReal(in, row, "(atof \".5\")", 0.5, 1e-15);
  ExpectReal(in, row, "(atof \"0.1\")", 0.1, 1e-15);
  ExpectReal(in, row, "(atof \"12abc\")", 12.0, 1e-15);
  ExpectReal(in, row, "(atof \"abc\")", 0.0, 1e-300);
  ExpectReal(in, row, "(atof \"\")", 0.0, 1e-300);
  ExpectReal(in, row, "(atof \"-0\")", 0.0, 1e-300);
  ExpectReal(in, row, "(atof \"1000000\")", 1e6, 1e-9);
  ExpectReal(in, row, "(atof \"0.000125\")", 1.25e-4, 1e-18);
  ExpectError(in, row, "(atof 3)");
  ExpectError(in, row, "(atof 3.5)");
  ExpectError(in, row, "(atof nil)");
  ExpectError(in, row, "(atof 'x)");
  ExpectError(in, row, "(atof)");
  ExpectError(in, row, "(atof \"1\" \"2\")");
}

// D8-AUTOCAD-LISP-0289: "strcat joins any number of strings into one and returns an empty string when called with no arguments."
// Oracle (concatenation by hand): ("a" "bout") -> "about"; ("a" "" "c") -> "ac"; () -> ""; ("x") -> "x"; ("" "") -> ""; five pieces "1" "2" "3" "4" "5" -> "12345"; text with a space and UTF-8 stays byte for byte:
// ("ab " "cd") -> "ab cd", ("caf" "é") -> "café". Negative controls: a number, nil, a symbol, a list anywhere among the arguments are errors.
D8_EXTRA_TEST(Sq9ScriptLisp0289Strcat) {
  Interp in;
  const char* row = "LISP-0289 strcat";
  ExpectStr(in, row, "(strcat \"a\" \"bout\")", "about");
  ExpectStr(in, row, "(strcat \"a\" \"\" \"c\")", "ac");
  ExpectStr(in, row, "(strcat)", "");
  ExpectStr(in, row, "(strcat \"x\")", "x");
  ExpectStr(in, row, "(strcat \"\" \"\")", "");
  ExpectStr(in, row, "(strcat \"1\" \"2\" \"3\" \"4\" \"5\")", "12345");
  ExpectStr(in, row, "(strcat \"ab \" \"cd\")", "ab cd");
  ExpectStr(in, row, "(strcat \"caf\" \"\xC3\xA9\")", "caf\xC3\xA9");
  ExpectError(in, row, "(strcat \"a\" 5)");
  ExpectError(in, row, "(strcat 5 \"a\")");
  ExpectError(in, row, "(strcat \"a\" nil)");
  ExpectError(in, row, "(strcat \"a\" 'b)");
  ExpectError(in, row, "(strcat \"a\" '(\"b\"))");
  ExpectError(in, row, "(strcat \"a\" \"b\" 2.5)");
}

// D8-AUTOCAD-LISP-0288: "strcase returns the string converted to uppercase, or to lowercase when the second argument is T."
// Oracle: ("Sample") -> "SAMPLE"; ("Sample" T) -> "sample"; ("Sample" nil) -> "SAMPLE" (nil means the default); ("ALREADY") -> "ALREADY"; ("already" T) -> "already"; digits, punctuation and spaces
// stay: ("a1-B_c d") -> "A1-B_C D", with T -> "a1-b_c d"; the empty string stays empty. Negative controls: a number, nil and a symbol as the string, no argument, three arguments are errors.
D8_EXTRA_TEST(Sq9ScriptLisp0288Strcase) {
  Interp in;
  const char* row = "LISP-0288 strcase";
  ExpectStr(in, row, "(strcase \"Sample\")", "SAMPLE");
  ExpectStr(in, row, "(strcase \"Sample\" T)", "sample");
  ExpectStr(in, row, "(strcase \"Sample\" nil)", "SAMPLE");
  ExpectStr(in, row, "(strcase \"ALREADY\")", "ALREADY");
  ExpectStr(in, row, "(strcase \"already\" T)", "already");
  ExpectStr(in, row, "(strcase \"ALREADY\" T)", "already");
  ExpectStr(in, row, "(strcase \"already\" nil)", "ALREADY");
  ExpectStr(in, row, "(strcase \"a1-B_c d\")", "A1-B_C D");
  ExpectStr(in, row, "(strcase \"a1-B_c d\" T)", "a1-b_c d");
  ExpectStr(in, row, "(strcase \"\")", "");
  ExpectStr(in, row, "(strcase \"\" T)", "");
  ExpectError(in, row, "(strcase 5)");
  ExpectError(in, row, "(strcase nil)");
  ExpectError(in, row, "(strcase 'abc)");
  ExpectError(in, row, "(strcase)");
  ExpectError(in, row, "(strcase \"a\" T T)");
}

// D8-AUTOCAD-LISP-0292: "substr returns the part of a string starting at a one-based position for an optional length (to the end if omitted)."
// Clauses: the start is one-based; the length counts characters from the start; no length runs to the end; a length longer than the rest is cut at the end; length 0 and a start past the end
// give the empty string; a start of 0 or below, a negative length, a real start or length, and non-strings are errors; wrong argument counts are errors.
// Oracle (counting characters of "abcde" as 1 a, 2 b, 3 c, 4 d, 5 e): (2 3) -> "bcd"; (4) -> "de"; (1) -> "abcde"; (1 1) -> "a"; (5 1) -> "e"; (5) -> "e"; (3 0) -> ""; (2 100) -> "bcde"; (6) -> "";
// (7 2) -> ""; (1 5) -> "abcde"; (1 4) -> "abcd".
D8_EXTRA_TEST(Sq9ScriptLisp0292Substr) {
  Interp in;
  const char* row = "LISP-0292 substr";
  ExpectStr(in, row, "(substr \"abcde\" 2 3)", "bcd");
  ExpectStr(in, row, "(substr \"abcde\" 4)", "de");
  ExpectStr(in, row, "(substr \"abcde\" 1)", "abcde");
  ExpectStr(in, row, "(substr \"abcde\" 1 1)", "a");
  ExpectStr(in, row, "(substr \"abcde\" 5 1)", "e");
  ExpectStr(in, row, "(substr \"abcde\" 5)", "e");
  ExpectStr(in, row, "(substr \"abcde\" 3 0)", "");
  ExpectStr(in, row, "(substr \"abcde\" 2 100)", "bcde");
  ExpectStr(in, row, "(substr \"abcde\" 6)", "");
  ExpectStr(in, row, "(substr \"abcde\" 7 2)", "");
  ExpectStr(in, row, "(substr \"abcde\" 1 5)", "abcde");
  ExpectStr(in, row, "(substr \"abcde\" 1 4)", "abcd");
  ExpectStr(in, row, "(substr \"\" 1)", "");
  ExpectError(in, row, "(substr \"abcde\" 0)");
  ExpectError(in, row, "(substr \"abcde\" -1)");
  ExpectError(in, row, "(substr \"abcde\" 2 -1)");
  ExpectError(in, row, "(substr \"abcde\" 2.0)");
  ExpectError(in, row, "(substr \"abcde\" 2 1.0)");
  ExpectError(in, row, "(substr 5 1)");
  ExpectError(in, row, "(substr nil 1)");
  ExpectError(in, row, "(substr \"abcde\")");
  ExpectError(in, row, "(substr \"abcde\" 1 2 3)");
}

// D8-AUTOCAD-LISP-0265: "reverse returns a new list containing the elements of the argument in reverse order, leaving nested lists intact."
// Oracle: ((a) b c) -> (c b (a)); (1 2 3 4) -> (4 3 2 1); (a) -> (a); nil -> nil; ((1 2) (3 4)) -> ((3 4) (1 2)) (the inner lists keep their own order); the argument itself is unchanged
// (a new list); reversing twice gives the original. Negative controls: a number, a string, a symbol, no argument and two arguments are errors.
D8_EXTRA_TEST(Sq9ScriptLisp0265Reverse) {
  Interp in;
  const char* row = "LISP-0265 reverse";
  ExpectPrinted(in, row, "(reverse '((a) b c))", "(C B (A))");
  ExpectPrinted(in, row, "(reverse '(1 2 3 4))", "(4 3 2 1)");
  ExpectPrinted(in, row, "(reverse '(a))", "(A)");
  ExpectNil(in, row, "(reverse nil)");
  ExpectNil(in, row, "(reverse '())");
  ExpectPrinted(in, row, "(reverse '((1 2) (3 4)))", "((3 4) (1 2))");
  ExpectPrinted(in, row, "(reverse '(1 \"two\" 3.5))", "(3.5 \"two\" 1)");
  Run(in, "(setq l '(a b c))");
  ExpectPrinted(in, row, "(reverse l)", "(C B A)");
  ExpectPrinted(in, row, "l", "(A B C)");
  ExpectPrinted(in, row, "(reverse (reverse l))", "(A B C)");
  ExpectError(in, row, "(reverse 5)");
  ExpectError(in, row, "(reverse \"abc\")");
  ExpectError(in, row, "(reverse 'a)");
  ExpectError(in, row, "(reverse)");
  ExpectError(in, row, "(reverse '(1) '(2))");
}

// D8-AUTOCAD-LISP-0244: "(nth n lst) returns the element at zero-based position n of a list, or nil when n lies beyond the last element."
// Oracle (positions of (a b c d e): 0 a, 1 b, 2 c, 3 d, 4 e): (nth 3 ..) -> d; (nth 0 ..) -> a; (nth 4 ..) -> e; (nth 5 ..) -> nil; (nth 100 ..) -> nil; nested element ((1 2) 3): (nth 0 ..) -> (1 2);
// (nth 0 nil) -> nil; (nth 2 '(a b)) -> nil (just beyond). Negative controls: a string or symbol index, a real index, a non-list second argument, wrong counts are errors.
D8_EXTRA_TEST(Sq9ScriptLisp0244Nth) {
  Interp in;
  const char* row = "LISP-0244 nth";
  ExpectPrinted(in, row, "(nth 3 '(a b c d e))", "D");
  ExpectPrinted(in, row, "(nth 0 '(a b c d e))", "A");
  ExpectPrinted(in, row, "(nth 1 '(a b c d e))", "B");
  ExpectPrinted(in, row, "(nth 4 '(a b c d e))", "E");
  ExpectNil(in, row, "(nth 5 '(a b c d e))");
  ExpectNil(in, row, "(nth 100 '(a b c d e))");
  ExpectPrinted(in, row, "(nth 0 '((1 2) 3))", "(1 2)");
  ExpectInt(in, row, "(nth 1 '((1 2) 3))", 3);
  ExpectNil(in, row, "(nth 0 nil)");
  ExpectNil(in, row, "(nth 2 '(a b))");
  ExpectPrinted(in, row, "(nth 1 '(a b))", "B");
  ExpectError(in, row, "(nth \"1\" '(a b))");
  ExpectError(in, row, "(nth 'x '(a b))");
  ExpectError(in, row, "(nth 1.0 '(a b))");
  ExpectError(in, row, "(nth 1 5)");
  ExpectError(in, row, "(nth 1 \"ab\")");
  ExpectError(in, row, "(nth 1)");
  ExpectError(in, row, "(nth 1 '(a) '(b))");
}

// D8-AUTOCAD-LISP-0208: "(last lst) returns the final element of a list, whether atom or nested list."
// Oracle: (a b c d e) -> e; (a b c (d e)) -> (d e); (a) -> a; ((1 2)) -> (1 2); (1 2.5 "s") -> "s"; nil -> nil. Negative controls: a number, a string, a symbol, no argument, two arguments are errors.
D8_EXTRA_TEST(Sq9ScriptLisp0208Last) {
  Interp in;
  const char* row = "LISP-0208 last";
  ExpectPrinted(in, row, "(last '(a b c d e))", "E");
  ExpectPrinted(in, row, "(last '(a b c (d e)))", "(D E)");
  ExpectPrinted(in, row, "(last '(a))", "A");
  ExpectPrinted(in, row, "(last '((1 2)))", "(1 2)");
  ExpectStr(in, row, "(last '(1 2.5 \"s\"))", "s");
  ExpectNil(in, row, "(last nil)");
  ExpectNil(in, row, "(last '())");
  ExpectInt(in, row, "(last '(5 6 7))", 7);
  ExpectPrinted(in, row, "(last '(a (b) c))", "C");
  ExpectError(in, row, "(last 5)");
  ExpectError(in, row, "(last \"abc\")");
  ExpectError(in, row, "(last 'a)");
  ExpectError(in, row, "(last)");
  ExpectError(in, row, "(last '(1) '(2))");
}

// D8-AUTOCAD-LISP-0235: "(member expr lst) returns the tail of the list starting at the first element equal to expr, or nil if it does not occur."
// Oracle: (member c (a b c d e)) -> (c d e); (member q ..) -> nil; the first of several: (member a (a b a)) -> (a b a); the last element: (member e (a b c d e)) -> (e); strings compare as text:
// (member "b" ("a" "b" "c")) -> ("b" "c"); case matters ("B" is not "b"); numbers: (member 2 (1 2 3)) -> (2 3); a list element: (member (1 2) ((0) (1 2) (3))) -> ((1 2) (3)); an empty list -> nil.
// Negative controls: a non-list second argument, wrong counts are errors.
D8_EXTRA_TEST(Sq9ScriptLisp0235Member) {
  Interp in;
  const char* row = "LISP-0235 member";
  ExpectPrinted(in, row, "(member 'c '(a b c d e))", "(C D E)");
  ExpectNil(in, row, "(member 'q '(a b c d e))");
  ExpectPrinted(in, row, "(member 'a '(a b a))", "(A B A)");
  ExpectPrinted(in, row, "(member 'e '(a b c d e))", "(E)");
  ExpectPrinted(in, row, "(member 'a '(a b c d e))", "(A B C D E)");
  ExpectPrinted(in, row, "(member \"b\" '(\"a\" \"b\" \"c\"))", "(\"b\" \"c\")");
  ExpectNil(in, row, "(member \"B\" '(\"a\" \"b\" \"c\"))");
  ExpectPrinted(in, row, "(member 2 '(1 2 3))", "(2 3)");
  ExpectNil(in, row, "(member 4 '(1 2 3))");
  ExpectPrinted(in, row, "(member '(1 2) '((0) (1 2) (3)))", "((1 2) (3))");
  ExpectPrinted(in, row, "(member '(1 2) '((1 3) (1 2)))", "((1 2))");   // a list that differs in its last element only is skipped
  ExpectNil(in, row, "(member '(1 2) '((1 3) (1 2 0)))");
  ExpectNil(in, row, "(member 'a nil)");
  ExpectNil(in, row, "(member 'a '())");
  ExpectPrinted(in, row, "(member 2.5 '(1 2.5 3))", "(2.5 3)");
  ExpectError(in, row, "(member 'a 5)");
  ExpectError(in, row, "(member 'a \"abc\")");
  ExpectError(in, row, "(member 'a)");
  ExpectError(in, row, "(member)");
  ExpectError(in, row, "(member 'a '(a) '(b))");
}

// D8-AUTOCAD-LISP-0291: "subst returns a copy of a list with every occurrence of the old item replaced by the new item, and returns the list unchanged when the old item is absent."
// Oracle: (subst x b (a b c b)) -> (a x c x) (both occurrences); (subst x z (a b)) -> (a b); the new item may be any value: (subst 5 b (a b)) -> (a 5); the old item may be a list:
// (subst 9 (1 2) ((1 2) 3 (1 2))) -> (9 3 9); (subst x a nil) -> nil; the original list is unchanged; strings are compared as text. Negative controls: a non-list third argument, wrong counts are errors.
D8_EXTRA_TEST(Sq9ScriptLisp0291Subst) {
  Interp in;
  const char* row = "LISP-0291 subst";
  ExpectPrinted(in, row, "(subst 'x 'b '(a b c b))", "(A X C X)");
  ExpectPrinted(in, row, "(subst 'x 'z '(a b))", "(A B)");
  ExpectPrinted(in, row, "(subst 5 'b '(a b))", "(A 5)");
  ExpectPrinted(in, row, "(subst 9 '(1 2) '((1 2) 3 (1 2)))", "(9 3 9)");
  ExpectPrinted(in, row, "(subst 9 '(1 2) '((1 2) 3 (1 3)))", "(9 3 (1 3))");   // a list that differs in its last element only is not the old item
  ExpectPrinted(in, row, "(subst 9 '(1 2) '((1 2 0) 3))", "((1 2 0) 3)");     // nor is a longer list
  ExpectNil(in, row, "(subst 'x 'a nil)");
  ExpectPrinted(in, row, "(subst 'x nil '(a b))", "(A B)");   // no element is nil, so none is replaced
  ExpectPrinted(in, row, "(subst 'x nil '(a nil b))", "(A X B)");
  ExpectPrinted(in, row, "(subst \"new\" \"old\" '(\"old\" \"keep\" \"old\"))", "(\"new\" \"keep\" \"new\")");
  ExpectPrinted(in, row, "(subst 'x 'a '(a))", "(X)");
  ExpectPrinted(in, row, "(subst 'x 'a '(b a))", "(B X)");
  ExpectPrinted(in, row, "(subst 'x 2 '(1 2 3))", "(1 X 3)");
  ExpectPrinted(in, row, "(subst 'x 2.5 '(2.0 2.5 3.0))", "(2.0 X 3.0)");
  ExpectPrinted(in, row, "(subst 0 'a '(a 1 a 2 a))", "(0 1 0 2 0)");
  Run(in, "(setq l '(a b c))");
  ExpectPrinted(in, row, "(subst 'q 'b l)", "(A Q C)");
  ExpectPrinted(in, row, "l", "(A B C)");
  ExpectError(in, row, "(subst 'x 'b 5)");
  ExpectError(in, row, "(subst 'x 'b \"b\")");
  ExpectError(in, row, "(subst 'x 'b)");
  ExpectError(in, row, "(subst 'x)");
  ExpectError(in, row, "(subst 'x 'b '(b) '(c))");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
