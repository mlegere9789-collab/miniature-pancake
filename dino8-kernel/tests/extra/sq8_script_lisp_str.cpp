// SQ8 script squad, string functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary).
// Each test is one Parity Register row; expected values are worked out in the comments (character codes from the Unicode code charts, positions counted by hand,
// trims by walking the string), never taken from a run of the interpreter. Every test has negative controls (wrong types, wrong counts, absent patterns, boundaries).
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq8_script_harness.h"

namespace {

using namespace sq8;

const std::string kEAcute = "\xC3\xA9";       // U+00E9, 2 bytes in UTF-8
const std::string kEuro = "\xE2\x82\xAC";     // U+20AC, 3 bytes
const std::string kRi = "\xE6\x97\xA5";       // U+65E5
const std::string kBen = "\xE6\x9C\xAC";      // U+672C
const std::string kATilde = "\xC3\xA3";       // U+00E3: shares its first byte with U+00E9
const std::string kU10000 = "\xF0\x90\x80\x80";   // U+10000 = 65536, 4 bytes

// D8-AUTOCAD-LISP-0356: "vl-string->list converts a string to a list of its Unicode character codes, so characters beyond 255 return their full code."
// Oracle: ASCII codes from the ASCII table (a 97, b 98, c 99, space 32, LF 10); Unicode scalar values from the code charts: U+00E9 = 233, U+20AC = 8364 (0x20AC =
// 2*4096 + 0xAC), U+65E5 = 26085 and U+672C = 26412 (6*4096 + 5*256 + 0xE5, and 6*4096 + 7*256 + 0x2C), U+10000 = 65536; the empty string gives nil.
// Negative controls: a number, nil, wrong argument counts.
D8_EXTRA_TEST(Sq8ScriptLisp0356StringToList) {
  Interp in;
  const char* row = "LISP-0356 vl-string->list";
  ExpectPrinted(in, row, "(vl-string->list \"abc\")", "(97 98 99)");
  ExpectPrinted(in, row, "(vl-string->list \"1" + kEuro + "\")", "(49 8364)");
  ExpectPrinted(in, row, "(vl-string->list \"" + kEAcute + "\")", "(233)");
  ExpectPrinted(in, row, "(vl-string->list \"" + kRi + kBen + "\")", "(26085 26412)");
  ExpectPrinted(in, row, "(vl-string->list \"" + kU10000 + "\")", "(65536)");
  ExpectPrinted(in, row, "(vl-string->list \"a b\\n\")", "(97 32 98 10)");
  ExpectNil(in, row, "(vl-string->list \"\")");
  ExpectInt(in, row, "(length (vl-string->list \"a" + kEuro + "b" + kEAcute + "\"))", 4);
  ExpectError(in, row, "(vl-string->list 5)");
  ExpectError(in, row, "(vl-string->list nil)");
  ExpectError(in, row, "(vl-string->list)");
  ExpectError(in, row, "(vl-string->list \"a\" \"b\")");
}

// D8-AUTOCAD-LISP-0335: "vl-list->string converts a list of character codes in the range 1 to 65536 into the corresponding Unicode string."
// Oracle: UTF-8 encoding of each scalar value (RFC 3629): codes below 128 are one byte; 128..2047 two bytes 110xxxxx 10xxxxxx; 2048..65535 three bytes; 65536 is the
// four-byte U+10000 = F0 90 80 80. Worked out: 233 = 0xE9 -> C3 A9; 8364 = 0x20AC -> E2 82 AC; 127 -> 7F; 128 = 0x80 -> C2 80; 2047 = 0x7FF -> DF BF;
// 2048 = 0x800 -> E0 A0 80; 65535 = 0xFFFF -> EF BF BF; 26085 = 0x65E5 -> E6 97 A5. Boundary controls: 0 and 65537 are refused, so are negative numbers, reals,
// strings, nil elements and a non-list argument; the empty list gives the empty string.
D8_EXTRA_TEST(Sq8ScriptLisp0335ListToString) {
  Interp in;
  const char* row = "LISP-0335 vl-list->string";
  ExpectStr(in, row, "(vl-list->string '(97 98 99))", "abc");
  ExpectStr(in, row, "(vl-list->string '(49 8364))", "1" + kEuro);
  ExpectStr(in, row, "(vl-list->string '(233))", kEAcute);
  ExpectStr(in, row, "(vl-list->string '(26085 26412))", kRi + kBen);
  ExpectStr(in, row, "(vl-list->string '(1))", std::string(1, '\x01'));
  ExpectStr(in, row, "(vl-list->string '(127 128))", std::string("\x7F") + "\xC2\x80");
  ExpectStr(in, row, "(vl-list->string '(2047 2048))", std::string("\xDF\xBF") + "\xE0\xA0\x80");
  ExpectStr(in, row, "(vl-list->string '(65535))", "\xEF\xBF\xBF");
  ExpectStr(in, row, "(vl-list->string '(65536))", kU10000);
  ExpectStr(in, row, "(vl-list->string nil)", "");
  ExpectError(in, row, "(vl-list->string '(97 0))");
  ExpectError(in, row, "(vl-list->string '(0))");
  ExpectError(in, row, "(vl-list->string '(97 65537))");
  ExpectError(in, row, "(vl-list->string '(-5))");
  ExpectError(in, row, "(vl-list->string '(97.0))");
  ExpectError(in, row, "(vl-list->string '(97 \"b\"))");
  ExpectError(in, row, "(vl-list->string (list 97 nil))");
  ExpectError(in, row, "(vl-list->string 5)");
  ExpectError(in, row, "(vl-list->string \"abc\")");
  ExpectError(in, row, "(vl-list->string)");
}

// D8-AUTOCAD-LISP-0360: "vl-string-position finds the offset of the first character with a given code in a string from an optional start position, optionally
// searching backward from the end, returning nil if absent."
// Oracle: positions counted by hand in "a/b/c" (a0 /1 b2 /3 c4; 47 is the code of the slash): forward from 0 gives 1, from 1 gives 1 (the start is inclusive), from 2 gives 3,
// from 4 and from 5 (the length) nothing; searching from the end gives 3, and with a start of 3 still 3 (inclusive), with a start of 4 nothing (the last slash is before it).
// In "a<euro>b<euro>" positions count characters: the euro (8364) is at 1 first and at 3 last, b (98) is at 2; c (99) is the last character at 4, found forward, from 4 and from the end. A nil start means the start of the string, a nil from-end flag
// means forward. Negative controls: absent code, empty string, a string where a code is expected, a start that is not a number.
D8_EXTRA_TEST(Sq8ScriptLisp0360StringPosition) {
  Interp in;
  const char* row = "LISP-0360 vl-string-position";
  ExpectInt(in, row, "(vl-string-position (ascii \"/\") \"a/b/c\")", 1);
  ExpectInt(in, row, "(vl-string-position 47 \"a/b/c\" 0 T)", 3);
  ExpectInt(in, row, "(vl-string-position 47 \"a/b/c\" nil T)", 3);
  ExpectInt(in, row, "(vl-string-position 47 \"a/b/c\" 0 nil)", 1);
  ExpectInt(in, row, "(vl-string-position 47 \"a/b/c\" 1)", 1);
  ExpectInt(in, row, "(vl-string-position 47 \"a/b/c\" 2)", 3);
  ExpectNil(in, row, "(vl-string-position 47 \"a/b/c\" 4)");
  ExpectNil(in, row, "(vl-string-position 47 \"a/b/c\" 5)");
  ExpectNil(in, row, "(vl-string-position 47 \"a/b/c\" 99)");
  ExpectInt(in, row, "(vl-string-position 99 \"a/b/c\")", 4);
  ExpectInt(in, row, "(vl-string-position 99 \"a/b/c\" 4)", 4);
  ExpectInt(in, row, "(vl-string-position 99 \"a/b/c\" 0 T)", 4);
  ExpectInt(in, row, "(vl-string-position 47 \"a/b/c\" 3 T)", 3);
  ExpectInt(in, row, "(vl-string-position 47 \"a/b/c\" 2 T)", 3);
  ExpectNil(in, row, "(vl-string-position 47 \"a/b/c\" 4 T)");
  ExpectInt(in, row, "(vl-string-position 97 \"a/b/c\" 0 T)", 0);
  ExpectNil(in, row, "(vl-string-position 122 \"a/b/c\")");
  ExpectNil(in, row, "(vl-string-position 122 \"a/b/c\" 0 T)");
  ExpectNil(in, row, "(vl-string-position 47 \"\")");
  ExpectNil(in, row, "(vl-string-position 47 \"\" 0 T)");
  ExpectInt(in, row, "(vl-string-position 8364 \"a" + kEuro + "b" + kEuro + "\")", 1);
  ExpectInt(in, row, "(vl-string-position 8364 \"a" + kEuro + "b" + kEuro + "\" 0 T)", 3);
  ExpectInt(in, row, "(vl-string-position 98 \"a" + kEuro + "b\")", 2);
  ExpectError(in, row, "(vl-string-position \"/\" \"a/b\")");
  ExpectError(in, row, "(vl-string-position 47 5)");
  ExpectError(in, row, "(vl-string-position 47 \"a/b\" \"x\")");
  ExpectError(in, row, "(vl-string-position 47)");
}

// D8-AUTOCAD-LISP-0362: "vl-string-search returns the zero-based position of the first occurrence of a pattern in a string from an optional start position, or nil
// when not found, with Unicode-aware positions."
// Oracle: positions counted by hand. "abcdcd": cd at 2 and 4, so from 0 -> 2, from 2 -> 2 (inclusive), from 3 -> 4, from 4 -> 4, from 5 -> nil, from 6 (the length) and beyond -> nil;
// the pattern is case-sensitive; the pattern equal to the whole string is at 0; a longer pattern is not found; "aaa" has "aa" at 0, and from 1 at 1.
// Positions count characters: in "<e-acute><euro>c" the c is at 2 (not at byte 5) and the euro at 1; in "<e-acute><euro>c<euro>" the euro from 2 is at 3.
// Negative controls: absent pattern, a number as pattern or string, a start that is not a number, a missing string.
D8_EXTRA_TEST(Sq8ScriptLisp0362StringSearch) {
  Interp in;
  const char* row = "LISP-0362 vl-string-search";
  ExpectInt(in, row, "(vl-string-search \"cd\" \"abcdcd\")", 2);
  ExpectInt(in, row, "(vl-string-search \"cd\" \"abcdcd\" 0)", 2);
  ExpectInt(in, row, "(vl-string-search \"cd\" \"abcdcd\" 2)", 2);
  ExpectInt(in, row, "(vl-string-search \"cd\" \"abcdcd\" 3)", 4);
  ExpectInt(in, row, "(vl-string-search \"cd\" \"abcdcd\" 4)", 4);
  ExpectNil(in, row, "(vl-string-search \"cd\" \"abcdcd\" 5)");
  ExpectNil(in, row, "(vl-string-search \"cd\" \"abcdcd\" 6)");
  ExpectNil(in, row, "(vl-string-search \"cd\" \"abcdcd\" 7)");
  ExpectNil(in, row, "(vl-string-search \"zz\" \"abc\")");
  ExpectNil(in, row, "(vl-string-search \"CD\" \"abcd\")");
  ExpectInt(in, row, "(vl-string-search \"abc\" \"abc\")", 0);
  ExpectNil(in, row, "(vl-string-search \"abcd\" \"abc\")");
  ExpectInt(in, row, "(vl-string-search \"aa\" \"aaa\")", 0);
  ExpectInt(in, row, "(vl-string-search \"aa\" \"aaa\" 1)", 1);
  ExpectInt(in, row, "(vl-string-search \"c\" \"" + kEAcute + kEuro + "c\")", 2);
  ExpectInt(in, row, "(vl-string-search \"" + kEuro + "\" \"" + kEAcute + kEuro + "c\")", 1);
  ExpectInt(in, row, "(vl-string-search \"" + kEuro + "\" \"" + kEAcute + kEuro + "c" + kEuro + "\" 2)", 3);
  ExpectError(in, row, "(vl-string-search 5 \"abc\")");
  ExpectError(in, row, "(vl-string-search \"a\" 5)");
  ExpectError(in, row, "(vl-string-search \"a\" \"abc\" \"x\")");
  ExpectError(in, row, "(vl-string-search \"a\")");
}

// D8-AUTOCAD-LISP-0363: "vl-string-subst replaces only the first case-sensitive occurrence of a pattern found from an optional start position with a new string and
// returns the resulting string."
// Oracle: by hand on "banana" (b0 a1 n2 a3 n4 a5): the first a is replaced -> bXnana; from 1 -> bXnana (inclusive); from 2 or 3 -> banXna; from 4 or 5 -> bananX; from 6 (the
// length) or beyond nothing is replaced. "A" is not "a". "an" (at 1 first) replaced by ZZZ gives b ZZZ ana = bZZZana, by the empty string gives b ana = bana. "aaa" with b gives baa.
// The argument string itself is not changed. Negative controls: a pattern that is absent or longer than the string, wrong types, a start that is not a number.
D8_EXTRA_TEST(Sq8ScriptLisp0363StringSubst) {
  Interp in;
  const char* row = "LISP-0363 vl-string-subst";
  ExpectStr(in, row, "(vl-string-subst \"X\" \"a\" \"banana\")", "bXnana");
  ExpectStr(in, row, "(vl-string-subst \"X\" \"A\" \"banana\")", "banana");
  ExpectStr(in, row, "(vl-string-subst \"X\" \"a\" \"banana\" 0)", "bXnana");
  ExpectStr(in, row, "(vl-string-subst \"X\" \"a\" \"banana\" 1)", "bXnana");
  ExpectStr(in, row, "(vl-string-subst \"X\" \"a\" \"banana\" 2)", "banXna");
  ExpectStr(in, row, "(vl-string-subst \"X\" \"a\" \"banana\" 3)", "banXna");
  ExpectStr(in, row, "(vl-string-subst \"X\" \"a\" \"banana\" 4)", "bananX");
  ExpectStr(in, row, "(vl-string-subst \"X\" \"a\" \"banana\" 5)", "bananX");
  ExpectStr(in, row, "(vl-string-subst \"X\" \"a\" \"banana\" 6)", "banana");
  ExpectStr(in, row, "(vl-string-subst \"X\" \"a\" \"banana\" 99)", "banana");
  ExpectStr(in, row, "(vl-string-subst \"ZZZ\" \"an\" \"banana\")", "bZZZana");
  ExpectStr(in, row, "(vl-string-subst \"\" \"an\" \"banana\")", "bana");
  ExpectStr(in, row, "(vl-string-subst \"b\" \"a\" \"aaa\")", "baa");
  ExpectStr(in, row, "(vl-string-subst \"X\" \"zz\" \"banana\")", "banana");
  ExpectStr(in, row, "(vl-string-subst \"X\" \"bananas\" \"banana\")", "banana");
  ExpectStr(in, row, "(vl-string-subst \"e\" \"" + kEAcute + "\" \"caf" + kEAcute + "\")", "cafe");
  Run(in, "(setq s \"banana\")");
  ExpectStr(in, row, "(vl-string-subst \"X\" \"a\" s)", "bXnana");
  ExpectStr(in, row, "s", "banana");
  ExpectError(in, row, "(vl-string-subst 1 \"a\" \"banana\")");
  ExpectError(in, row, "(vl-string-subst \"X\" 1 \"banana\")");
  ExpectError(in, row, "(vl-string-subst \"X\" \"a\" 1)");
  ExpectError(in, row, "(vl-string-subst \"X\" \"a\" \"banana\" \"1\")");
  ExpectError(in, row, "(vl-string-subst \"X\" \"a\")");
}

// D8-AUTOCAD-LISP-0358: "vl-string-left-trim removes any leading characters belonging to a given character set from a string."
// Oracle: walk the string from the left while the character is in the set. "12463CPO is not R2D2" with set 1,2,4,5,6,7,8,9: 1, 2, 4, 6 are removed, 3 is not in the
// set, so "3CPO is not R2D2" (the characters at the end are not touched: "123x9" gives "3x9"); the order of the set does not matter; a string made only of set members
// gives ""; the interior is never trimmed; a set member is matched exactly (case-sensitive); an empty set removes nothing. A multibyte set member removes whole
// characters only: set e-acute strips "<e-acute><e-acute>x" to "x" but leaves a-tilde (same first byte) alone. Negative controls: numbers as arguments, wrong counts.
D8_EXTRA_TEST(Sq8ScriptLisp0358LeftTrim) {
  Interp in;
  const char* row = "LISP-0358 vl-string-left-trim";
  ExpectStr(in, row, "(vl-string-left-trim \"12456789\" \"12463CPO is not R2D2\")", "3CPO is not R2D2");
  ExpectStr(in, row, "(vl-string-left-trim \"12456789\" \"123x9\")", "3x9");
  ExpectStr(in, row, "(vl-string-left-trim \"98\" \"89x\")", "x");
  ExpectStr(in, row, "(vl-string-left-trim \"ab\" \"abba\")", "");
  ExpectStr(in, row, "(vl-string-left-trim \"xyz\" \"abc\")", "abc");
  ExpectStr(in, row, "(vl-string-left-trim \"\" \"abc\")", "abc");
  ExpectStr(in, row, "(vl-string-left-trim \"abc\" \"\")", "");
  ExpectStr(in, row, "(vl-string-left-trim \"a\" \"Aab\")", "Aab");
  ExpectStr(in, row, "(vl-string-left-trim \"a\" \"bab\")", "bab");
  ExpectStr(in, row, "(vl-string-left-trim \"a\" \"aab\")", "b");
  ExpectStr(in, row, "(vl-string-left-trim \"" + kEAcute + "\" \"" + kEAcute + kEAcute + "x\")", "x");
  ExpectStr(in, row, "(vl-string-left-trim \"" + kEAcute + "\" \"" + kATilde + "x\")", kATilde + "x");
  ExpectError(in, row, "(vl-string-left-trim 1 \"a\")");
  ExpectError(in, row, "(vl-string-left-trim \"a\" 1)");
  ExpectError(in, row, "(vl-string-left-trim \"a\")");
  ExpectError(in, row, "(vl-string-left-trim \"a\" \"b\" \"c\")");
}

// D8-AUTOCAD-LISP-0361: "vl-string-right-trim removes any trailing characters belonging to a given character set from a string."
// Oracle: walk the string from the right while the character is in the set. "3CPO is not R2D267891" with set 1,3,5,6,7,8,9: 1, 9, 8, 7, 6 are removed, then the 2 is not in the
// set, so "3CPO is not R2D2" (the leading 3 is in the set but is not touched); the other controls mirror the left trim: set order, all removed, nothing to remove,
// interior untouched ("bab"), case-sensitive, empty set, multibyte members as whole characters (a-tilde keeps its first byte), wrong types and counts.
D8_EXTRA_TEST(Sq8ScriptLisp0361RightTrim) {
  Interp in;
  const char* row = "LISP-0361 vl-string-right-trim";
  ExpectStr(in, row, "(vl-string-right-trim \"1356789\" \"3CPO is not R2D267891\")", "3CPO is not R2D2");
  ExpectStr(in, row, "(vl-string-right-trim \"123\" \"9x123\")", "9x");
  ExpectStr(in, row, "(vl-string-right-trim \"98\" \"x89\")", "x");
  ExpectStr(in, row, "(vl-string-right-trim \"ab\" \"abba\")", "");
  ExpectStr(in, row, "(vl-string-right-trim \"xyz\" \"abc\")", "abc");
  ExpectStr(in, row, "(vl-string-right-trim \"\" \"abc\")", "abc");
  ExpectStr(in, row, "(vl-string-right-trim \"abc\" \"\")", "");
  ExpectStr(in, row, "(vl-string-right-trim \"a\" \"baA\")", "baA");
  ExpectStr(in, row, "(vl-string-right-trim \"a\" \"bab\")", "bab");
  ExpectStr(in, row, "(vl-string-right-trim \"a\" \"baa\")", "b");
  ExpectStr(in, row, "(vl-string-right-trim \"" + kEAcute + "\" \"x" + kEAcute + kEAcute + "\")", "x");
  ExpectStr(in, row, "(vl-string-right-trim \"" + kEAcute + "\" \"x" + kATilde + "\")", "x" + kATilde);
  ExpectError(in, row, "(vl-string-right-trim 1 \"a\")");
  ExpectError(in, row, "(vl-string-right-trim \"a\" 1)");
  ExpectError(in, row, "(vl-string-right-trim \"a\")");
  ExpectError(in, row, "(vl-string-right-trim \"a\" \"b\" \"c\")");
}

// D8-AUTOCAD-LISP-0365: "vl-string-trim strips any characters from a given set off both ends of a string."
// Oracle: strip from the left and from the right while the character is in the set; the interior stays. " \t\n STR \n\t " with the set space, tab, newline gives "STR";
// "1x21" with set 1,2 gives "x"; "abcba" with set a,b gives "c"; "aba" with set a gives "b" (the interior b is not touched; "bab" is unchanged); all-set strings give "";
// the set is case-sensitive; empty set; a multibyte set member removes whole characters (a-tilde is kept); wrong types and counts are errors.
D8_EXTRA_TEST(Sq8ScriptLisp0365Trim) {
  Interp in;
  const char* row = "LISP-0365 vl-string-trim";
  ExpectStr(in, row, "(vl-string-trim \" \\t\\n\" \" \\t\\n STR \\n\\t \")", "STR");
  ExpectStr(in, row, "(vl-string-trim \"12\" \"1x21\")", "x");
  ExpectStr(in, row, "(vl-string-trim \"ab\" \"abcba\")", "c");
  ExpectStr(in, row, "(vl-string-trim \"a\" \"aba\")", "b");
  ExpectStr(in, row, "(vl-string-trim \"a\" \"bab\")", "bab");
  ExpectStr(in, row, "(vl-string-trim \"ab\" \"abba\")", "");
  ExpectStr(in, row, "(vl-string-trim \"xyz\" \"abc\")", "abc");
  ExpectStr(in, row, "(vl-string-trim \"\" \" abc \")", " abc ");
  ExpectStr(in, row, "(vl-string-trim \"abc\" \"\")", "");
  ExpectStr(in, row, "(vl-string-trim \"a\" \"AaA\")", "AaA");
  ExpectStr(in, row, "(vl-string-trim \"a\" \"aab\")", "b");
  ExpectStr(in, row, "(vl-string-trim \"a\" \"baa\")", "b");
  ExpectStr(in, row, "(vl-string-trim \"" + kEAcute + "\" \"" + kEAcute + "x" + kEAcute + "\")", "x");
  ExpectStr(in, row, "(vl-string-trim \"" + kEAcute + "\" \"" + kATilde + "x" + kATilde + "\")", kATilde + "x" + kATilde);
  ExpectError(in, row, "(vl-string-trim 1 \"a\")");
  ExpectError(in, row, "(vl-string-trim \"a\" 1)");
  ExpectError(in, row, "(vl-string-trim \"a\")");
  ExpectError(in, row, "(vl-string-trim \"a\" \"b\" \"c\")");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
