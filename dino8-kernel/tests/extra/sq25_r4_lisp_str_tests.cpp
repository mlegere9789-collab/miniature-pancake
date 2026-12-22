// SQ25 r4 test-repair squad, string functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary): rows D8-AUTOCAD-LISP-0358, 0360, 0361, 0362,
// 0363 and 0365. They add the argument checks the earlier tests of the rows leave open (a start position is a non-negative whole number) and the results for the empty cases that follow
// from the definitions in the statements. Expected values are worked out by hand in the comments, never taken from a run of the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq8_script_harness.h"

namespace {

using namespace sq8;

// D8-AUTOCAD-LISP-0360 / 0362 / 0363: the optional start position is an offset into the string, so it is a whole number of zero or more; a negative number, a real and a string are
// refused with an error and nothing is changed (the argument string stays as it was), while 0 and nil (for position) mean the start. Oracle: "banana" has "an" first at 1; a start
// of 0 is the whole string. A start that is a real (1.0) is not a position. A negative character code is no character.
D8_EXTRA_TEST(Sq25R4StartPositionsAreNonNegativeWholeNumbers) {
  Interp in;
  const char* row = "LISP-0360/0362/0363 start positions";
  Run(in, "(setq s \"banana\")");
  ExpectError(in, row, "(vl-string-search \"an\" s -1)");
  ExpectError(in, row, "(vl-string-search \"an\" s 1.0)");
  ExpectError(in, row, "(vl-string-search \"an\" s \"1\")");
  ExpectError(in, row, "(vl-string-search \"an\" s nil)");
  ExpectError(in, row, "(vl-string-subst \"X\" \"an\" s -1)");
  ExpectError(in, row, "(vl-string-subst \"X\" \"an\" s 1.0)");
  ExpectError(in, row, "(vl-string-subst \"X\" \"an\" s nil)");
  ExpectError(in, row, "(vl-string-position 97 s -1)");
  ExpectError(in, row, "(vl-string-position 97 s 1.0)");
  ExpectError(in, row, "(vl-string-position 97 s 0 T T)");
  ExpectError(in, row, "(vl-string-position -1 s)");
  ExpectError(in, row, "(vl-string-position 97.0 s)");
  ExpectInt(in, row, "(vl-string-search \"an\" s 0)", 1);
  ExpectStr(in, row, "(vl-string-subst \"X\" \"an\" s 0)", "bXana");
  ExpectInt(in, row, "(vl-string-position 97 s 0)", 1);
  ExpectInt(in, row, "(vl-string-position 97 s nil)", 1);
  ExpectInt(in, row, "(vl-string-position 97 s nil T)", 5);
  ExpectStr(in, row, "s", "banana");
}

// D8-AUTOCAD-LISP-0358 / 0361 / 0365: a trim only shortens, so what is left is always a run of the original string. Oracle: left-trim then right-trim of the same set is the
// two-sided trim (done by hand on "xxaxbxx" with set x: left gives "axbxx", right gives "xxaxb", both give "axb"); the set may repeat a character; the trimmed text is the same
// whether the set is written "xy" or "yxx". The argument strings are not changed.
D8_EXTRA_TEST(Sq25R4OneSidedTrimsComposeToTheTwoSidedTrim) {
  Interp in;
  const char* row = "LISP-0358/0361/0365 trim composition";
  Run(in, "(setq s \"xxaxbxx\")");
  ExpectStr(in, row, "(vl-string-left-trim \"x\" s)", "axbxx");
  ExpectStr(in, row, "(vl-string-right-trim \"x\" s)", "xxaxb");
  ExpectStr(in, row, "(vl-string-trim \"x\" s)", "axb");
  ExpectStr(in, row, "(vl-string-right-trim \"x\" (vl-string-left-trim \"x\" s))", "axb");
  ExpectStr(in, row, "(vl-string-left-trim \"x\" (vl-string-right-trim \"x\" s))", "axb");
  ExpectStr(in, row, "(vl-string-trim \"xx\" s)", "axb");
  ExpectStr(in, row, "(vl-string-trim \"xy\" \"yxayx\")", "a");
  ExpectStr(in, row, "(vl-string-trim \"yxx\" \"yxayx\")", "a");
  ExpectStr(in, row, "(vl-string-left-trim \"xy\" \"yxayx\")", "ayx");
  ExpectStr(in, row, "(vl-string-right-trim \"xy\" \"yxayx\")", "yxa");
  ExpectStr(in, row, "(vl-string-trim \"x\" \"x\")", "");
  ExpectStr(in, row, "(vl-string-left-trim \"x\" \"x\")", "");
  ExpectStr(in, row, "(vl-string-right-trim \"x\" \"x\")", "");
  ExpectStr(in, row, "(vl-string-trim \"x\" \"xx\")", "");
  ExpectStr(in, row, "(vl-string-trim \"x\" \"a\")", "a");
  ExpectStr(in, row, "(vl-string-trim \"a\" \"a b a\")", " b ");
  ExpectStr(in, row, "s", "xxaxbxx");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
