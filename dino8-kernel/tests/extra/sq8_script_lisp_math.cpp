// SQ8 script squad, numeric and list functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary).
// Each test is one Parity Register row. The expected values are worked out in the comments from the language definition and from arithmetic
// (never from running the interpreter), and every test carries negative controls: arguments of the wrong type, wrong counts, boundaries.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq8_script_harness.h"

namespace {

using namespace sq8;

// D8-AUTOCAD-LISP-0263: "rem returns the remainder of dividing the first number by the next ones left to right, giving a real if any argument
// is real, 0 with no arguments, and the number itself for one argument."
// Oracle (truncating remainder, the sign follows the dividend, as the C and AutoLISP definition of the remainder):
//   9 = 2*4 + 1 -> 1;  20 rem 7 = 6 (20 = 2*7 + 6), 6 rem 2 = 0;  23 rem 7 = 2 (23 = 3*7 + 2), 2 rem 3 = 2 (right to left it would be 23 rem (7 rem 3 = 1) = 0);
//   -9 = -2*4 - 1 -> -1;  9 = -2*-4 + 1 -> 1;  -9 rem -4 = -1;  7.5 = 3*2 + 1.5 -> 1.5;  -7.5 -> -1.5;  3 rem 5 = 3;  4 rem 4 = 0.
// Negative controls: division by zero (integer and real, also in a later position), arguments that are not numbers.
D8_EXTRA_TEST(Sq8ScriptLisp0263Rem) {
  Interp in;
  const char* row = "LISP-0263 rem";
  ExpectInt(in, row, "(rem 9 4)", 1);
  ExpectReal(in, row, "(rem 9 4.0)", 1.0, 1e-12);
  ExpectReal(in, row, "(rem 9.0 4)", 1.0, 1e-12);
  ExpectInt(in, row, "(rem 20 7 2)", 0);
  ExpectInt(in, row, "(rem 23 7 3)", 2);
  ExpectInt(in, row, "(rem)", 0);
  ExpectInt(in, row, "(rem 5)", 5);
  ExpectInt(in, row, "(rem -3)", -3);
  ExpectReal(in, row, "(rem 5.5)", 5.5, 1e-12);
  ExpectInt(in, row, "(rem -9 4)", -1);
  ExpectInt(in, row, "(rem 9 -4)", 1);
  ExpectInt(in, row, "(rem -9 -4)", -1);
  ExpectReal(in, row, "(rem 7.5 2)", 1.5, 1e-12);
  ExpectReal(in, row, "(rem -7.5 2)", -1.5, 1e-12);
  ExpectInt(in, row, "(rem 3 5)", 3);
  ExpectInt(in, row, "(rem 4 4)", 0);
  ExpectInt(in, row, "(rem 0 5)", 0);
  ExpectReal(in, row, "(rem 20 7 2.0)", 0.0, 1e-12);       // a real in the last place makes the result real
  ExpectReal(in, row, "(rem 23 7 3.5)", 2.0, 1e-12);       // 23 rem 7 = 2; 2 rem 3.5 = 2
  ExpectReal(in, row, "(rem 23 7.0 3)", 2.0, 1e-12);       // a real in the middle place: 23 rem 7.0 = 2.0; 2.0 rem 3 = 2.0
  ExpectError(in, row, "(rem 5 0)");
  ExpectError(in, row, "(rem 5.0 0.0)");
  ExpectError(in, row, "(rem 20 7 0)");
  ExpectError(in, row, "(rem \"a\" 2)");
  ExpectError(in, row, "(rem 5 \"a\")");
  ExpectError(in, row, "(rem \"a\")");
}

// D8-AUTOCAD-LISP-0169: "(expt number power) raises a number to a power and returns an integer when both arguments are integers and a real otherwise."
// Oracle: 2^4 = 16, 2^10 = 1024, 3^2 = 9 but 2^3 = 8 (the arguments are base then power), 7^0 = 1, 5^1 = 5, (-2)^3 = -8, 0^3 = 0, 9^0.5 = 3,
// 2^0.5 = sqrt 2 = 1.4142135623730951, 8^(1/3) = 2, 2.0^3 = 8.0 and 2^3.0 = 8.0 as reals. Negative controls: strings, wrong argument counts.
D8_EXTRA_TEST(Sq8ScriptLisp0169Expt) {
  Interp in;
  const char* row = "LISP-0169 expt";
  ExpectInt(in, row, "(expt 2 4)", 16);
  ExpectInt(in, row, "(expt 2 10)", 1024);
  ExpectInt(in, row, "(expt 2 3)", 8);
  ExpectInt(in, row, "(expt 3 2)", 9);
  ExpectInt(in, row, "(expt 7 0)", 1);
  ExpectInt(in, row, "(expt 5 1)", 5);
  ExpectInt(in, row, "(expt -2 3)", -8);
  ExpectInt(in, row, "(expt -2 2)", 4);
  ExpectInt(in, row, "(expt 0 3)", 0);
  ExpectReal(in, row, "(expt 3.0 2.0)", 9.0, 1e-12);
  ExpectReal(in, row, "(expt 2.0 3)", 8.0, 1e-12);
  ExpectReal(in, row, "(expt 2 3.0)", 8.0, 1e-12);
  ExpectReal(in, row, "(expt 9 0.5)", 3.0, 1e-12);
  ExpectReal(in, row, "(expt 2 0.5)", 1.4142135623730951, 1e-12);
  ExpectReal(in, row, "(expt 8 (/ 1.0 3))", 2.0, 1e-12);
  ExpectReal(in, row, "(expt 2.5 2)", 6.25, 1e-12);
  ExpectError(in, row, "(expt \"2\" 3)");
  ExpectError(in, row, "(expt 2 \"3\")");
  ExpectError(in, row, "(expt 2)");
  ExpectError(in, row, "(expt 2 3 4)");
  ExpectError(in, row, "(expt)");
}

// D8-AUTOCAD-LISP-0172: "(fix number) truncates a number toward its integer part by dropping the fraction and returns a truncated real when the value
// exceeds the 32-bit integer range."
// Oracle: toward zero: 3.7 -> 3, -3.7 -> -3, 0.9 -> 0, -0.9 -> 0, an integer is itself. The 32-bit signed range is [-2^31, 2^31 - 1] = [-2147483648, 2147483647]:
// 2147483647.0 and 2147483647.9 are inside (integers), 2147483648.0 is the first value outside above (real), -2147483648.0 and -2147483648.9 are inside
// (the truncation is -2147483648), -2147483649.0 is outside below (real). 12345678901.5 truncates to 12345678901.0 as a real.
D8_EXTRA_TEST(Sq8ScriptLisp0172Fix) {
  Interp in;
  const char* row = "LISP-0172 fix";
  ExpectInt(in, row, "(fix 3.7)", 3);
  ExpectInt(in, row, "(fix 3)", 3);
  ExpectInt(in, row, "(fix -3.7)", -3);
  ExpectInt(in, row, "(fix 0.9)", 0);
  ExpectInt(in, row, "(fix -0.9)", 0);
  ExpectInt(in, row, "(fix -3)", -3);
  ExpectInt(in, row, "(fix 2147483647.0)", 2147483647LL);
  ExpectInt(in, row, "(fix 2147483647.9)", 2147483647LL);
  ExpectReal(in, row, "(fix 2147483648.0)", 2147483648.0, 0);
  ExpectInt(in, row, "(fix -2147483648.0)", -2147483648LL);
  ExpectInt(in, row, "(fix -2147483648.9)", -2147483648LL);
  ExpectReal(in, row, "(fix -2147483649.0)", -2147483649.0, 0);
  ExpectReal(in, row, "(fix 12345678901.5)", 12345678901.0, 0);
  ExpectReal(in, row, "(fix 3000000000)", 3000000000.0, 0);
  ExpectError(in, row, "(fix \"3\")");
  ExpectError(in, row, "(fix nil)");
  ExpectError(in, row, "(fix)");
  ExpectError(in, row, "(fix 1 2)");
}

// D8-AUTOCAD-LISP-0173: "(float number) converts an integer or real to a real number."
// Oracle: the value is the same number as a real: 3 -> 3.0, 3.75 -> 3.75, -2 -> -2.0, 0 -> 0.0. 16777217 = 2^24 + 1 is not representable in single precision but
// is in double precision, so a real that is exactly 16777217.0 shows the conversion is not through a 32-bit float; 2147483647 is exact in double.
// Negative controls: a string, nil, wrong argument counts. (An integer result would fail the "real" type check.)
D8_EXTRA_TEST(Sq8ScriptLisp0173Float) {
  Interp in;
  const char* row = "LISP-0173 float";
  ExpectReal(in, row, "(float 3)", 3.0, 0);
  ExpectReal(in, row, "(float 3.75)", 3.75, 0);
  ExpectReal(in, row, "(float -2)", -2.0, 0);
  ExpectReal(in, row, "(float 0)", 0.0, 0);
  ExpectReal(in, row, "(float 16777217)", 16777217.0, 0);
  ExpectReal(in, row, "(float 2147483647)", 2147483647.0, 0);
  ExpectReal(in, row, "(float -0.5)", -0.5, 0);
  ExpectError(in, row, "(float \"3\")");
  ExpectError(in, row, "(float nil)");
  ExpectError(in, row, "(float)");
  ExpectError(in, row, "(float 1 2)");
}

// D8-AUTOCAD-LISP-0224: "(length lst) returns the integer count of top-level elements in a list, with the empty list giving 0."
// Oracle: count the elements by hand: (a b c d) = 4; (a b (c d)) = 3 (a nested list is one element); (nil nil) = 2 (nil elements count); '() and nil = 0;
// ((1 2) (3 4) (5 6)) = 3; (cons 1 '(2 3)) = (1 2 3) = 3; ten items = 10. Negative controls: a string, a number, wrong argument counts.
D8_EXTRA_TEST(Sq8ScriptLisp0224Length) {
  Interp in;
  const char* row = "LISP-0224 length";
  ExpectInt(in, row, "(length '(a b c d))", 4);
  ExpectInt(in, row, "(length '(a b (c d)))", 3);
  ExpectInt(in, row, "(length '())", 0);
  ExpectInt(in, row, "(length nil)", 0);
  ExpectInt(in, row, "(length '(7))", 1);
  ExpectInt(in, row, "(length '(nil nil))", 2);
  ExpectInt(in, row, "(length '((1 2) (3 4) (5 6)))", 3);
  ExpectInt(in, row, "(length (cons 1 '(2 3)))", 3);
  ExpectInt(in, row, "(length (list 1 2 3 4 5 6 7 8 9 10))", 10);
  ExpectError(in, row, "(length \"abc\")");
  ExpectError(in, row, "(length 5)");
  ExpectError(in, row, "(length)");
  ExpectError(in, row, "(length '(1) '(2))");
}

// D8-AUTOCAD-LISP-0290: "strlen returns the character count of a string, the sum of the lengths when several strings are given, and 0 for no arguments or
// an empty string."
// Oracle: count characters by hand: "abcd" 4; "ab" + "cde" 2 + 3 = 5; "a" "" "bc" 1 + 0 + 2 = 3; a space is 1; the escape \n is one character so "a\nb" is 3 and
// "a\\b" (a, backslash, b) is 3. Characters are counted, not bytes: U+00E9 (2 bytes in UTF-8) is 1, U+20AC (3 bytes) is 1, U+65E5 U+672C (3 bytes each) is 2.
// Negative controls: a number, nil, a number in a later position.
D8_EXTRA_TEST(Sq8ScriptLisp0290Strlen) {
  Interp in;
  const char* row = "LISP-0290 strlen";
  const std::string e_acute = "\xC3\xA9", euro = "\xE2\x82\xAC", ri = "\xE6\x97\xA5", ben = "\xE6\x9C\xAC";
  ExpectInt(in, row, "(strlen \"abcd\")", 4);
  ExpectInt(in, row, "(strlen \"ab\" \"cde\")", 5);
  ExpectInt(in, row, "(strlen \"a\" \"\" \"bc\")", 3);
  ExpectInt(in, row, "(strlen)", 0);
  ExpectInt(in, row, "(strlen \"\")", 0);
  ExpectInt(in, row, "(strlen \"\" \"\")", 0);
  ExpectInt(in, row, "(strlen \" \")", 1);
  ExpectInt(in, row, "(strlen \"a\\nb\")", 3);
  ExpectInt(in, row, "(strlen \"a\\\\b\")", 3);
  ExpectInt(in, row, "(strlen \"" + e_acute + "\")", 1);
  ExpectInt(in, row, "(strlen \"a" + euro + "b\")", 3);
  ExpectInt(in, row, "(strlen \"" + ri + ben + "\")", 2);
  ExpectInt(in, row, "(strlen \"" + e_acute + "\" \"" + euro + "\")", 2);
  ExpectError(in, row, "(strlen 5)");
  ExpectError(in, row, "(strlen nil)");
  ExpectError(in, row, "(strlen \"a\" 5)");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
