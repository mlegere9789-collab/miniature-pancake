// SQ20 repair squad r1: added assertions for AutoLISP runtime rows put on QC hold by the mutation gate (dino8-app/src/script/Lisp.cpp, compiled into this binary).
// Expected values are written from the function definitions in the comments, never from a run of the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq8_script_harness.h"

namespace {

using namespace sq8;

}  // namespace

// D8-AUTOCAD-LISP-0335 vl-list->string takes exactly one list: a second argument is refused (the list of codes is the only argument), and a list of two lists of codes
// is not a list of codes.
D8_EXTRA_TEST(Sq20R1ListToStringTakesExactlyOneList) {
  Interp in;
  const char* row = "LISP-0335 vl-list->string (SQ20)";
  ExpectError(in, row, "(vl-list->string '(97) '(98))");
  ExpectError(in, row, "(vl-list->string '(97 98 99) nil)");
  ExpectError(in, row, "(vl-list->string '((97) (98)))");
  ExpectStr(in, row, "(vl-list->string '(104 105))", "hi");   // h = 104, i = 105 in the Unicode code charts
}

// D8-AUTOCAD-LISP-0362 vl-string-search: the arguments are the pattern, the string and one optional start; a fourth argument is refused, a start of 0 is the whole string
// ("banana": the first "a" is at offset 1), and a negative start is refused (it is not a position).
D8_EXTRA_TEST(Sq20R1StringSearchTakesAtMostAStartAndRefusesNegativeStarts) {
  Interp in;
  const char* row = "LISP-0362 vl-string-search (SQ20)";
  ExpectError(in, row, "(vl-string-search \"a\" \"banana\" 0 0)");
  ExpectInt(in, row, "(vl-string-search \"a\" \"banana\" 0)", 1);
  ExpectInt(in, row, "(vl-string-search \"a\" \"banana\" 2)", 3);
  ExpectError(in, row, "(vl-string-search \"a\" \"banana\" -1)");
  // the empty pattern is found at every offset from 0 to the length of the string, and nowhere beyond ("abc" has length 3)
  ExpectInt(in, row, "(vl-string-search \"\" \"abc\" 3)", 3);
  ExpectInt(in, row, "(vl-string-search \"\" \"abc\" 0)", 0);
  ExpectNil(in, row, "(vl-string-search \"\" \"abc\" 4)");
}

// D8-AUTOCAD-LISP-0363 vl-string-subst: the arguments are the new text, the pattern, the string and one optional start; a fifth argument is refused, a start of 0 is the
// whole string ("banana" with the first "a" replaced by "X": "bXnana"), and a negative start is refused.
D8_EXTRA_TEST(Sq20R1StringSubstTakesAtMostAStartAndRefusesNegativeStarts) {
  Interp in;
  const char* row = "LISP-0363 vl-string-subst (SQ20)";
  ExpectError(in, row, "(vl-string-subst \"X\" \"a\" \"banana\" 0 0)");
  ExpectStr(in, row, "(vl-string-subst \"X\" \"a\" \"banana\" 0)", "bXnana");
  ExpectStr(in, row, "(vl-string-subst \"X\" \"a\" \"banana\" 2)", "banXna");
  ExpectError(in, row, "(vl-string-subst \"X\" \"a\" \"banana\" -1)");
}

// D8-AUTOCAD-LISP-0360 vl-string-position: the arguments are the code, the string, an optional start and an optional backward flag; a fifth argument is refused, a start
// of 0 is the whole string ("a/b": code 47 is at offset 1), and a negative start is refused.
D8_EXTRA_TEST(Sq20R1StringPositionTakesAtMostFourArgumentsAndRefusesNegativeStarts) {
  Interp in;
  const char* row = "LISP-0360 vl-string-position (SQ20)";
  ExpectError(in, row, "(vl-string-position 47 \"a/b\" 0 nil nil)");
  ExpectInt(in, row, "(vl-string-position 47 \"a/b\" 0)", 1);
  ExpectInt(in, row, "(vl-string-position 47 \"a/b\" 0 T)", 1);
  ExpectError(in, row, "(vl-string-position 47 \"a/b\" -1)");
}

#endif  // DINO8_TEST_HAS_APP_DRAFTING
