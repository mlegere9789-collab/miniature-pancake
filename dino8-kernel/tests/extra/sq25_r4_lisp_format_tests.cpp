// SQ25 r4 test-repair squad, the text form of AutoLISP data (dino8-app/src/script/Lisp.cpp, compiled into this binary): rows D8-AUTOCAD-LISP-0343 (vl-prin1-to-string) and
// D8-AUTOCAD-LISP-0344 (vl-princ-to-string). They add the forms the earlier tests leave open: reals (six decimals, trailing zeros removed down to one decimal, negative zero prints as 0.0),
// large and negative integers, the escape of a newline inside a quoted string, nested and dotted lists with quoted strings, and the empty string inside a list. Expected values are
// the printf "%.6f" form (C standard) with the trailing zeros of the fraction removed but one, written out by hand below, never taken from a run of the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq8_script_harness.h"

namespace {

using namespace sq8;

// Hand values. 1/3 = 0.333333|33... prints 0.333333; 2/3 = 0.666666|67 rounds up to 0.666667; 0.1 = 0.100000 -> 0.1; 100.0 = 100.000000 -> 100.0; 10 000 000 000.0 -> 10000000000.0;
// 123456789.125 is exact in binary and prints 123456789.125; 1.23456789 rounds at the sixth decimal to 1.234568; 1e-7 is 0.000000|1 -> 0.000000 -> 0.0; -1e-7 is -0.000000 -> "-0.0"
// -> 0.0 (a negative zero is not shown); -2.5 -> -2.5; 0.5 -> 0.5; 12.0 -> 12.0 (the zero after the point stays). Integers print in decimal with a minus sign: 0, -1, 123456789012.
D8_EXTRA_TEST(Sq25R4RealsAndIntegersPrintInTheSixDecimalForm) {
  Interp in;
  const char* row = "LISP-0343/0344 numbers";
  for (const char* fn : {"vl-prin1-to-string", "vl-princ-to-string"}) {
    const std::string f(fn);
    ExpectStr(in, row, "(" + f + " (/ 1.0 3.0))", "0.333333");
    ExpectStr(in, row, "(" + f + " (/ 2.0 3.0))", "0.666667");
    ExpectStr(in, row, "(" + f + " 0.1)", "0.1");
    ExpectStr(in, row, "(" + f + " 100.0)", "100.0");
    ExpectStr(in, row, "(" + f + " 12.0)", "12.0");
    ExpectStr(in, row, "(" + f + " 10000000000.0)", "10000000000.0");
    ExpectStr(in, row, "(" + f + " 123456789.125)", "123456789.125");
    ExpectStr(in, row, "(" + f + " 1.23456789)", "1.234568");
    ExpectStr(in, row, "(" + f + " 0.0000001)", "0.0");
    ExpectStr(in, row, "(" + f + " -0.0000001)", "0.0");
    ExpectStr(in, row, "(" + f + " -2.5)", "-2.5");
    ExpectStr(in, row, "(" + f + " 0.5)", "0.5");
    ExpectStr(in, row, "(" + f + " 0)", "0");
    ExpectStr(in, row, "(" + f + " -1)", "-1");
    ExpectStr(in, row, "(" + f + " 123456789012)", "123456789012");
    ExpectStr(in, row, "(" + f + " '(1.5 -2 0.25))", "(1.5 -2 0.25)");
  }
}

// A newline inside a string is written as backslash n by prin1 (the usual AutoLISP escape of the quoted form) and stays a real newline for princ; a quote is \" and a backslash \\ in
// the quoted form only. Nested lists print element by element separated by single spaces, a dotted pair as (a . b) with both parts in the notation of the function (the string part
// quoted for prin1, bare for princ), the empty string as "" for prin1 and as nothing for princ.
D8_EXTRA_TEST(Sq25R4EscapesAndNestedFormsOfThePrintedText) {
  Interp in;
  const char* row = "LISP-0343/0344 text forms";
  ExpectStr(in, row, "(vl-prin1-to-string \"a\\nb\")", "\"a\\nb\"");
  ExpectStr(in, row, "(vl-princ-to-string \"a\\nb\")", "a\nb");
  ExpectStr(in, row, "(vl-prin1-to-string \"\\\\\\\"\")", "\"\\\\\\\"\"");
  ExpectStr(in, row, "(vl-princ-to-string \"\\\\\\\"\")", "\\\"");
  ExpectStr(in, row, "(vl-prin1-to-string '(\"\" ()))", "(\"\" nil)");
  ExpectStr(in, row, "(vl-princ-to-string '(\"\" ()))", "( nil)");
  ExpectStr(in, row, "(vl-prin1-to-string '((a . \"s\") (1 2 (3))))", "((A . \"s\") (1 2 (3)))");
  ExpectStr(in, row, "(vl-princ-to-string '((a . \"s\") (1 2 (3))))", "((A . s) (1 2 (3)))");
  ExpectStr(in, row, "(vl-prin1-to-string '(1 . (2 3)))", "(1 2 3)");
  ExpectStr(in, row, "(vl-prin1-to-string (cons 1 (cons 2 nil)))", "(1 2)");
  ExpectStr(in, row, "(vl-prin1-to-string (cons \"k\" 2.5))", "(\"k\" . 2.5)");
  ExpectStr(in, row, "(vl-princ-to-string (cons \"k\" 2.5))", "(k . 2.5)");
  ExpectStr(in, row, "(vl-prin1-to-string 'Abc)", "ABC");
  ExpectStr(in, row, "(vl-prin1-to-string \"caf\xC3\xA9\")", "\"caf\xC3\xA9\"");
  ExpectStr(in, row, "(vl-princ-to-string \"caf\xC3\xA9\")", "caf\xC3\xA9");
  ExpectError(in, row, "(vl-prin1-to-string 1 2 3)");
  ExpectError(in, row, "(vl-princ-to-string 1 2 3)");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
