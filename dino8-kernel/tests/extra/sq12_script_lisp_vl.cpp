// SQ12 script squad, the Visual LISP list and error-catching functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this
// binary): vl-position, vl-remove, vl-remove-if-not, vl-member-if, vl-some, vl-every, vl-sort, vl-list* and vl-catch-all-apply with its two error
// accessors. One test per Parity Register row. Expected values are worked out in the comments from the definitions of the operations (index of the
// first match, filtering, quantifiers over the shortest list, ordering by a predicate) and arithmetic, never from a run of the interpreter. Every test has
// negative controls (absent items, failing predicates, wrong types, wrong argument counts).
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

namespace {

using namespace sq12;

// D8-AUTOCAD-LISP-0342: "vl-position, which returns the zero-based index of an item in a true list, or nil when the item is absent."
// Clauses: the index counts from zero (first element 0, last element n-1); the first occurrence wins when the item repeats; items of any type are found
// (string, symbol, number, a nested list, nil); the comparison is by value and case-sensitive for strings; an absent item and an empty list give nil;
// the result is an integer; a non-list second argument and a wrong argument count are refused.
// Oracle (definition): with stuff = ("a" "b" "c" "d" "e"): "c" is at 2, "z" is absent; "a" is at 0, "e" at 4; in (1 2 3 2) the item 2 is first at 1.
D8_EXTRA_TEST(Sq12ScriptLisp0342VlPosition) {
  Interp in;
  const char* row = "LISP-0342 vl-position";
  Run(in, "(setq stuff '(\"a\" \"b\" \"c\" \"d\" \"e\"))");
  ExpectInt(in, row, "(vl-position \"c\" stuff)", 2);
  ExpectNil(in, row, "(vl-position \"z\" stuff)");
  ExpectInt(in, row, "(vl-position \"a\" stuff)", 0);
  ExpectInt(in, row, "(vl-position \"e\" stuff)", 4);
  ExpectInt(in, row, "(vl-position \"b\" stuff)", 1);
  ExpectInt(in, row, "(vl-position \"d\" stuff)", 3);
  ExpectNil(in, row, "(vl-position \"C\" stuff)");
  ExpectNil(in, row, "(vl-position \"cc\" stuff)");
  ExpectNil(in, row, "(vl-position \"\" stuff)");
  ExpectInt(in, row, "(vl-position 2 '(1 2 3 2))", 1);
  ExpectInt(in, row, "(vl-position 'b '(a b c))", 1);
  ExpectNil(in, row, "(vl-position 'z '(a b c))");
  ExpectInt(in, row, "(vl-position '(1 2) '((0) (1 2) (3)))", 1);
  ExpectNil(in, row, "(vl-position '(1 3) '((0) (1 2) (3)))");
  ExpectInt(in, row, "(vl-position nil '(1 nil 3))", 1);
  ExpectInt(in, row, "(vl-position 7 '(7))", 0);
  ExpectInt(in, row, "(vl-position 3.5 '(1 2 3.5))", 2);
  // numbers match by value across integer and real, as in equal: 1 is found as 1.0 and 2.0 as 2
  ExpectInt(in, row, "(vl-position 1.0 '(5 1))", 1);
  ExpectInt(in, row, "(vl-position 2 '(1.0 2.0))", 1);
  ExpectNil(in, row, "(vl-position 1.5 '(1 2))");
  ExpectNil(in, row, "(vl-position 1 nil)");
  ExpectNil(in, row, "(vl-position 1 '())");
  ExpectNil(in, row, "(vl-position 4 '(1 2 3))");
  ExpectError(in, row, "(vl-position 1 5)");
  ExpectError(in, row, "(vl-position 1 \"abc\")");
  ExpectError(in, row, "(vl-position 1)");
  ExpectError(in, row, "(vl-position)");
  ExpectError(in, row, "(vl-position 1 '(1) '(2))");
  ExpectInt(in, row, "(vl-position 9 '(8 9))", 1);
}

// D8-AUTOCAD-LISP-0350: "vl-remove, which returns a copy of a list with every element equal to the given value removed."
// Clauses: every matching element is removed, not only the first; the remaining elements keep their order; nothing matching leaves the list as it is;
// removing everything gives nil; an empty list gives nil; matching is by value (strings case-sensitive, nested lists, nil); the original list is not
// changed; a non-list argument and a wrong argument count are refused.
// Oracle (definition): (vl-remove pi (list pi t 0 "abc")) is (T 0 "abc"); removing 1 from (1 2 1 3 1) leaves (2 3); removing "a" from ("a" "b" "A") leaves
// ("b" "A"); removing (1) from ((1) 2 (1) (3)) leaves (2 (3)); removing nil from (1 nil 2 nil) leaves (1 2).
D8_EXTRA_TEST(Sq12ScriptLisp0350VlRemove) {
  Interp in;
  const char* row = "LISP-0350 vl-remove";
  ExpectPrinted(in, row, "(vl-remove pi (list pi t 0 \"abc\"))", "(T 0 \"abc\")");
  ExpectPrinted(in, row, "(vl-remove 1 '(1 2 1 3 1))", "(2 3)");
  ExpectPrinted(in, row, "(vl-remove 2 '(1 2 3))", "(1 3)");
  ExpectPrinted(in, row, "(vl-remove 2 '(1 2.0 3))", "(1 3)");   // numbers match by value across integer and real
  ExpectPrinted(in, row, "(vl-remove 9 '(1 2))", "(1 2)");
  ExpectNil(in, row, "(vl-remove 1 '(1 1 1))");
  ExpectNil(in, row, "(vl-remove 1 nil)");
  ExpectNil(in, row, "(vl-remove 1 '())");
  ExpectNil(in, row, "(vl-remove 1 '(1))");
  ExpectPrinted(in, row, "(vl-remove \"a\" '(\"a\" \"b\" \"A\"))", "(\"b\" \"A\")");
  ExpectPrinted(in, row, "(vl-remove '(1) '((1) 2 (1) (3)))", "(2 (3))");
  ExpectPrinted(in, row, "(vl-remove nil '(1 nil 2 nil))", "(1 2)");
  ExpectPrinted(in, row, "(vl-remove 'b '(a b c b d))", "(A C D)");
  ExpectPrinted(in, row, "(vl-remove 5 '(5 4 5 3 5 2))", "(4 3 2)");
  ExpectPrinted(in, row, "(vl-remove 0 '(1 2 3))", "(1 2 3)");
  Run(in, "(setq l '(1 2 1))");
  ExpectPrinted(in, row, "(vl-remove 1 l)", "(2)");
  ExpectPrinted(in, row, "l", "(1 2 1)");
  ExpectError(in, row, "(vl-remove 1 5)");
  ExpectError(in, row, "(vl-remove 1 \"1\")");
  ExpectError(in, row, "(vl-remove 1)");
  ExpectError(in, row, "(vl-remove)");
  ExpectError(in, row, "(vl-remove 1 '(1) '(2))");
  ExpectPrinted(in, row, "(vl-remove 2 '(2 3))", "(3)");
}

// D8-AUTOCAD-LISP-0352: "vl-remove-if-not, which returns the elements of a list for which the single-argument predicate returns non-nil."
// Clauses: only elements that pass are kept, in their original order; the predicate may be a quoted symbol, a quoted lambda or a function form; any non-nil
// result counts as passing (not only T); none passing gives nil; all passing gives the whole list; an empty list gives nil; the predicate is called once per
// element, front to back; the original list is not changed; a non-list, a non-function and a wrong argument count are refused.
// Oracle (definition): (vl-remove-if-not 'vl-symbolp (list pi t 0 "abc")) is (T); keeping the negative numbers of (1 -2 3 -4) gives (-2 -4); keeping those
// above 2 in (1 2 3 4) gives (3 4); the identity predicate keeps the non-nil elements of (1 nil 2) as (1 2).
D8_EXTRA_TEST(Sq12ScriptLisp0352VlRemoveIfNot) {
  Interp in;
  const char* row = "LISP-0352 vl-remove-if-not";
  ExpectPrinted(in, row, "(vl-remove-if-not 'vl-symbolp (list pi t 0 \"abc\"))", "(T)");
  ExpectPrinted(in, row, "(vl-remove-if-not 'minusp '(1 -2 3 -4))", "(-2 -4)");
  ExpectPrinted(in, row, "(vl-remove-if-not '(lambda (x) (> x 2)) '(1 2 3 4))", "(3 4)");
  ExpectPrinted(in, row, "(vl-remove-if-not (function (lambda (x) (< x 3))) '(1 2 3 4))", "(1 2)");
  ExpectPrinted(in, row, "(vl-remove-if-not '(lambda (x) x) '(1 nil 2))", "(1 2)");
  ExpectPrinted(in, row, "(vl-remove-if-not '(lambda (x) (* 2 x)) '(1 0 2))", "(1 0 2)");
  ExpectNil(in, row, "(vl-remove-if-not 'minusp '(1 2 3))");
  ExpectPrinted(in, row, "(vl-remove-if-not 'numberp '(1 2 3))", "(1 2 3)");
  ExpectNil(in, row, "(vl-remove-if-not 'numberp nil)");
  ExpectNil(in, row, "(vl-remove-if-not 'numberp '())");
  ExpectPrinted(in, row, "(vl-remove-if-not 'numberp '(\"a\" 1 b 2.5 \"c\"))", "(1 2.5)");
  ExpectPrinted(in, row, "(vl-remove-if-not 'atom '(1 (2) 3 (4 5)))", "(1 3)");
  ExpectPrinted(in, row, "(vl-remove-if-not 'listp '(1 (2) 3 (4 5)))", "((2) (4 5))");
  ExpectPrinted(in, row, "(vl-remove-if-not 'numberp '(7))", "(7)");
  // one call per element, front to back
  Run(in, "(setq seen nil)");
  ExpectPrinted(in, row, "(vl-remove-if-not '(lambda (x) (setq seen (cons x seen)) (> x 1)) '(1 2 3))", "(2 3)");
  ExpectPrinted(in, row, "seen", "(3 2 1)");
  Run(in, "(setq l '(1 -2 3))");
  ExpectPrinted(in, row, "(vl-remove-if-not 'minusp l)", "(-2)");
  ExpectPrinted(in, row, "l", "(1 -2 3)");
  ExpectError(in, row, "(vl-remove-if-not 'minusp 5)");
  ExpectError(in, row, "(vl-remove-if-not 5 '(1 2))");
  ExpectError(in, row, "(vl-remove-if-not 'nosuchfunctionxyz '(1 2))");
  ExpectError(in, row, "(vl-remove-if-not 'minusp)");
  ExpectError(in, row, "(vl-remove-if-not)");
  ExpectError(in, row, "(vl-remove-if-not 'minusp '(1) '(2))");
  ExpectPrinted(in, row, "(vl-remove-if-not 'minusp '(-1 1))", "(-1)");
}

// D8-AUTOCAD-LISP-0339: "vl-member-if, which applies a single-argument predicate to each list element and returns the tail of the list starting at the
// first element that passes, or nil if none does."
// Clauses: the result is the tail beginning with the first passing element (the whole list when the first one passes, a one-element tail when the last
// one is the first to pass); later passing elements do not matter; none passing and an empty list give nil; evaluation stops at the first passing element;
// the predicate may be a symbol, a quoted lambda or a function form; a non-list, a non-function and a wrong argument count are refused.
// Oracle (definition): (vl-member-if 'minusp '(1 2 -3 4)) is (-3 4); on (1 2) it is nil; on (-1 2 -3) it is the whole list; on (1 2 -3) it is (-3).
D8_EXTRA_TEST(Sq12ScriptLisp0339VlMemberIf) {
  Interp in;
  const char* row = "LISP-0339 vl-member-if";
  ExpectPrinted(in, row, "(vl-member-if 'minusp '(1 2 -3 4))", "(-3 4)");
  ExpectNil(in, row, "(vl-member-if 'minusp '(1 2))");
  ExpectPrinted(in, row, "(vl-member-if 'minusp '(-1 2 -3))", "(-1 2 -3)");
  ExpectPrinted(in, row, "(vl-member-if 'minusp '(1 2 -3))", "(-3)");
  ExpectPrinted(in, row, "(vl-member-if 'numberp '(1 2))", "(1 2)");
  ExpectPrinted(in, row, "(vl-member-if 'numberp '(a \"s\" 5 6))", "(5 6)");
  ExpectPrinted(in, row, "(vl-member-if '(lambda (x) (> x 2)) '(1 2 3 4))", "(3 4)");
  ExpectPrinted(in, row, "(vl-member-if (function (lambda (x) (= x 2))) '(1 2 3 2))", "(2 3 2)");
  ExpectPrinted(in, row, "(vl-member-if '(lambda (x) x) '(nil nil 7 nil))", "(7 nil)");
  ExpectNil(in, row, "(vl-member-if 'minusp nil)");
  ExpectNil(in, row, "(vl-member-if 'minusp '())");
  ExpectPrinted(in, row, "(vl-member-if 'minusp '(-5))", "(-5)");
  ExpectNil(in, row, "(vl-member-if 'minusp '(5))");
  ExpectPrinted(in, row, "(vl-member-if 'listp '(1 (2) 3))", "((2) 3)");
  Run(in, "(setq seen nil)");
  ExpectPrinted(in, row, "(vl-member-if '(lambda (x) (setq seen (cons x seen)) (> x 1)) '(1 2 3))", "(2 3)");
  ExpectPrinted(in, row, "seen", "(2 1)");
  ExpectError(in, row, "(vl-member-if 'minusp 5)");
  ExpectError(in, row, "(vl-member-if 5 '(1 2))");
  ExpectError(in, row, "(vl-member-if 'nosuchfunctionxyz '(1 2))");
  ExpectError(in, row, "(vl-member-if 'minusp)");
  ExpectError(in, row, "(vl-member-if)");
  ExpectError(in, row, "(vl-member-if 'minusp '(1) '(2))");
  ExpectPrinted(in, row, "(vl-member-if 'minusp '(0 -1))", "(-1)");
}

// D8-AUTOCAD-LISP-0353: "vl-some, which applies a predicate to successive element combinations across one or more lists, stops at the first non-nil result
// or the shortest list, and returns that predicate value or nil."
// Clauses: the predicate gets the i-th element of every list (one, two or three lists); the first non-nil result is returned as it is (a value other than T
// is returned unchanged); all nil gives nil; evaluation stops at the first non-nil result; the loop ends with the shortest list (elements beyond it are never
// looked at); an empty list gives nil; a non-list, a non-function and a missing list are refused.
// Oracle (definition): with nlst = (0 2 pi pi 4) the pair test = over nlst and its cdr finds the equal neighbours pi pi: T; on the increasing (1 2 3 4) the same
// test gives nil; (vl-some 'minusp '(1 -2 3)) is T; a lambda returning ten times x when x > 1 gives 20 on (1 2 3) (the first hit, not T); with (1 2 3 4) and
// (9 8 3) the pair (3 3) at index 2 is found, with (1 2 3 9) and (9 8 7) the only candidate lies beyond the shortest list.
D8_EXTRA_TEST(Sq12ScriptLisp0353VlSome) {
  Interp in;
  const char* row = "LISP-0353 vl-some";
  Run(in, "(setq nlst (list 0 2 pi pi 4) inc '(1 2 3 4))");
  ExpectT(in, row, "(vl-some '= nlst (cdr nlst))");
  ExpectNil(in, row, "(vl-some '= inc (cdr inc))");
  ExpectT(in, row, "(vl-some 'minusp '(1 -2 3))");
  ExpectNil(in, row, "(vl-some 'minusp '(1 2 3))");
  ExpectInt(in, row, "(vl-some '(lambda (x) (if (> x 1) (* x 10))) '(1 2 3))", 20);
  ExpectPrinted(in, row, "(vl-some '(lambda (x) (if (> x 1) (list x))) '(1 5 3))", "(5)");
  ExpectT(in, row, "(vl-some '(lambda (a b) (= a b)) '(1 2 3 4) '(9 8 3))");
  ExpectNil(in, row, "(vl-some '(lambda (a b) (= a b)) '(1 2 3 9) '(9 8 7))");
  // long lists: the hit may sit at the fifth position, beyond any fixed small limit
  ExpectT(in, row, "(vl-some 'minusp '(1 2 3 4 -5))");
  ExpectNil(in, row, "(vl-some 'minusp '(1 2 3 4 5 6 7))");
  ExpectInt(in, row, "(vl-some '(lambda (a b) (if (= a b) (* a 10))) '(1 2 3 4 5 6) '(0 0 0 0 0 6 7))", 60);
  ExpectNil(in, row, "(vl-some '(lambda (a b) (= a b)) '(9 8 7) '(1 2 3 9))");
  ExpectT(in, row, "(vl-some '(lambda (a b c) (= (+ a b) c)) '(1 5) '(1 5) '(9 10))");
  ExpectNil(in, row, "(vl-some '(lambda (a b c) (= (+ a b) c)) '(1 5) '(1 5) '(9 11))");
  ExpectNil(in, row, "(vl-some 'minusp nil)");
  ExpectNil(in, row, "(vl-some '= nil '(1 2))");
  ExpectNil(in, row, "(vl-some '= '(1 2) nil)");
  ExpectT(in, row, "(vl-some 'numberp '(a b 3))");
  ExpectInt(in, row, "(vl-some '1+ '(4))", 5);
  ExpectInt(in, row, "(vl-some '(lambda (x) x) '(nil nil 6 7))", 6);
  Run(in, "(setq seen nil)");
  ExpectT(in, row, "(vl-some '(lambda (x) (setq seen (cons x seen)) (> x 1)) '(1 2 3))");
  ExpectPrinted(in, row, "seen", "(2 1)");
  Run(in, "(setq seen nil)");
  ExpectNil(in, row, "(vl-some '(lambda (x) (setq seen (cons x seen)) nil) '(1 2 3))");
  ExpectPrinted(in, row, "seen", "(3 2 1)");
  ExpectError(in, row, "(vl-some 'minusp 5)");
  ExpectError(in, row, "(vl-some '= '(1) 5)");
  ExpectError(in, row, "(vl-some 5 '(1 2))");
  ExpectError(in, row, "(vl-some 'nosuchfunctionxyz '(1 2))");
  ExpectError(in, row, "(vl-some 'minusp)");
  ExpectError(in, row, "(vl-some)");
  ExpectT(in, row, "(vl-some 'minusp '(-1))");
}

// D8-AUTOCAD-LISP-0321: "vl-every, which applies a predicate (symbol, quoted lambda or function form) to successive element combinations across one or more
// lists, stops at the shortest list, and returns T only if every call gives a non-nil result."
// Clauses: T when the predicate passes for every combination (one, two or three lists); nil when it fails anywhere (first, middle, last); the result is T
// itself, not the last predicate value; evaluation stops at the first failure; the loop ends with the shortest list, so a failing element beyond it is
// never examined; an empty list gives T (nothing fails); the predicate may be a symbol, a quoted lambda or a function form; a non-list, a non-function and
// a missing list are refused.
// Oracle (definition): (vl-every '< '(1 2 3) '(2 3 4)) is T; with (1 5 3) it is nil; (1 2 0) against (2 3) is T because the third pair does not exist;
// (vl-every 'numberp '(1 2.0 3)) is T and with "a" among them nil; the identity predicate over (1 2) gives T and not 2; a counting lambda over (1 5 2) with
// the test < 3 stops after its second call.
D8_EXTRA_TEST(Sq12ScriptLisp0321VlEvery) {
  Interp in;
  const char* row = "LISP-0321 vl-every";
  ExpectT(in, row, "(vl-every '< '(1 2 3) '(2 3 4))");
  ExpectNil(in, row, "(vl-every '< '(1 5 3) '(2 3 4))");
  ExpectNil(in, row, "(vl-every '< '(5 2 3) '(2 3 4))");
  ExpectNil(in, row, "(vl-every '< '(1 2 5) '(2 3 4))");
  ExpectT(in, row, "(vl-every '< '(1 2 3) '(2 3))");
  // long lists: a failure at the fifth position is still found, and a success over six pairs is T
  ExpectNil(in, row, "(vl-every 'numberp '(1 2 3 4 \"x\" 6))");
  ExpectT(in, row, "(vl-every 'numberp '(1 2 3 4 5 6))");
  ExpectNil(in, row, "(vl-every '< '(1 2 3 4 5 6) '(2 3 4 5 6 6))");
  ExpectT(in, row, "(vl-every '< '(1 2 0) '(2 3))");
  ExpectT(in, row, "(vl-every '< '(1 2) '(2 3 -9))");
  ExpectT(in, row, "(vl-every 'numberp '(1 2.0 3))");
  ExpectNil(in, row, "(vl-every 'numberp '(1 \"a\"))");
  ExpectNil(in, row, "(vl-every 'numberp '(\"a\" 1))");
  ExpectT(in, row, "(vl-every '(lambda (x) x) '(1 2))");
  ExpectNil(in, row, "(vl-every '(lambda (x) x) '(1 nil 2))");
  ExpectT(in, row, "(vl-every 'numberp nil)");
  ExpectT(in, row, "(vl-every '< nil '(1 2))");
  ExpectT(in, row, "(vl-every '< '(1 2) nil)");
  ExpectT(in, row, "(vl-every 'minusp '(-1))");
  ExpectNil(in, row, "(vl-every 'minusp '(1))");
  ExpectT(in, row, "(vl-every (function (lambda (x) (> x 0))) '(1 2 3))");
  ExpectT(in, row, "(vl-every '(lambda (a b c) (= (+ a b) c)) '(1 2) '(1 2) '(2 4))");
  ExpectNil(in, row, "(vl-every '(lambda (a b c) (= (+ a b) c)) '(1 2) '(1 2) '(2 5))");
  Run(in, "(setq n 0)");
  ExpectNil(in, row, "(vl-every '(lambda (x) (setq n (1+ n)) (< x 3)) '(1 5 2))");
  ExpectInt(in, row, "n", 2);
  Run(in, "(setq n 0)");
  ExpectT(in, row, "(vl-every '(lambda (x) (setq n (1+ n)) (< x 9)) '(1 5 2))");
  ExpectInt(in, row, "n", 3);
  ExpectError(in, row, "(vl-every 'numberp 5)");
  ExpectError(in, row, "(vl-every '< '(1) 5)");
  ExpectError(in, row, "(vl-every 5 '(1 2))");
  ExpectError(in, row, "(vl-every 'nosuchfunctionxyz '(1 2))");
  ExpectError(in, row, "(vl-every 'numberp)");
  ExpectError(in, row, "(vl-every)");
  ExpectT(in, row, "(vl-every 'numberp '(1))");
}

// D8-AUTOCAD-LISP-0354: "vl-sort, which orders a list with a user-supplied two-argument comparison (symbol, quoted lambda or function form); every element
// is kept (duplicates are not dropped) and elements that compare equal stay in their original order."
// Clauses: ascending with <, descending with >; strings by < ; a lambda comparing one field (second coordinate of 2D points) orders by that field; a
// function form works; duplicates are all kept; elements that tie under the predicate keep their input order; already sorted, reversed, empty and
// single-element lists; lists longer than a few elements (merge widths 1, 2, 4, 8) come out fully ordered; mixed integer and real numbers order by
// value; the original list is not changed; a non-list, a missing predicate and an undefined predicate function are refused.
// Oracle (definition of ordering): (3 1 2) ascending is (1 2 3), descending (3 2 1); ("pear" "apple" "fig") ascending is ("apple" "fig" "pear"); the points
// (1 5) (2 3) (3 4) by their Y are (2 3) (3 4) (1 5); (3 2 1 3) ascending keeps both threes: (1 2 3 3); ties by the first field of ((1 a) (1 b) (0 c)) give
// ((0 C) (1 A) (1 B)); the numbers 9 8 7 6 5 4 3 2 1 give 1..9 and 5 3 9 1 7 2 8 4 6 10 give 1..10; (2 1.5 -1 0) gives (-1 0 1.5 2).
D8_EXTRA_TEST(Sq12ScriptLisp0354VlSort) {
  Interp in;
  const char* row = "LISP-0354 vl-sort";
  ExpectPrinted(in, row, "(vl-sort '(3 1 2) '<)", "(1 2 3)");
  ExpectPrinted(in, row, "(vl-sort '(3 1 2) '>)", "(3 2 1)");
  ExpectPrinted(in, row, "(vl-sort '(\"pear\" \"apple\" \"fig\") '<)", "(\"apple\" \"fig\" \"pear\")");
  ExpectPrinted(in, row, "(vl-sort '((1 5) (2 3) (3 4)) '(lambda (a b) (< (cadr a) (cadr b))))", "((2 3) (3 4) (1 5))");
  ExpectPrinted(in, row, "(vl-sort '((1 5) (2 3) (3 4)) (function (lambda (a b) (> (cadr a) (cadr b)))))", "((1 5) (3 4) (2 3))");
  ExpectPrinted(in, row, "(vl-sort '(3 2 1 3) '<)", "(1 2 3 3)");
  ExpectPrinted(in, row, "(vl-sort '(2 2 2) '<)", "(2 2 2)");
  ExpectPrinted(in, row, "(vl-sort '((1 a) (1 b) (0 c)) '(lambda (p q) (< (car p) (car q))))", "((0 C) (1 A) (1 B))");
  ExpectPrinted(in, row, "(vl-sort '((1 a) (1 b) (0 c)) '(lambda (p q) (> (car p) (car q))))", "((1 A) (1 B) (0 C))");
  ExpectPrinted(in, row, "(vl-sort '(1 2 3 4) '<)", "(1 2 3 4)");
  ExpectPrinted(in, row, "(vl-sort '(4 3 2 1) '<)", "(1 2 3 4)");
  ExpectPrinted(in, row, "(vl-sort '(9 8 7 6 5 4 3 2 1) '<)", "(1 2 3 4 5 6 7 8 9)");
  ExpectPrinted(in, row, "(vl-sort '(5 3 9 1 7 2 8 4 6 10) '<)", "(1 2 3 4 5 6 7 8 9 10)");
  ExpectPrinted(in, row, "(vl-sort '(5 3 9 1 7 2 8 4 6 10) '>)", "(10 9 8 7 6 5 4 3 2 1)");
  ExpectPrinted(in, row, "(vl-sort '(2 1.5 -1 0) '<)", "(-1 0 1.5 2)");
  ExpectPrinted(in, row, "(vl-sort '(-3 -10 5 0) '<)", "(-10 -3 0 5)");
  ExpectPrinted(in, row, "(vl-sort '(7) '<)", "(7)");
  ExpectNil(in, row, "(vl-sort nil '<)");
  ExpectNil(in, row, "(vl-sort '() '<)");
  ExpectPrinted(in, row, "(vl-sort '(\"b\" \"a\" \"B\" \"A\") '<)", "(\"A\" \"B\" \"a\" \"b\")");
  Run(in, "(setq l '(3 1 2))");
  ExpectPrinted(in, row, "(vl-sort l '<)", "(1 2 3)");
  ExpectPrinted(in, row, "l", "(3 1 2)");
  ExpectError(in, row, "(vl-sort 5 '<)");
  ExpectError(in, row, "(vl-sort '(2 1) 5)");
  ExpectError(in, row, "(vl-sort '(2 1) 'nosuchfunctionxyz)");
  ExpectErrorHas(in, row, "(vl-sort '(1 2))", "too few arguments");
  ExpectError(in, row, "(vl-sort)");
  ExpectErrorHas(in, row, "(vl-sort '(1 2) '< '<)", "too many arguments");
  ExpectPrinted(in, row, "(vl-sort '(2 1) '<)", "(1 2)");
}

// D8-AUTOCAD-LISP-0334: "vl-list*, which builds a list like list but places the last argument in the final cdr, giving an atom for one atom, a dotted pair
// for all atoms, and an appended list when the last argument is a list."
// Clauses: one argument comes back unchanged (atom, list, nil); a trailing list (or nil) is spliced onto the preceding items; a trailing atom after exactly
// one item makes a dotted pair; the arguments are evaluated first; the earlier arguments stay elements (a list among them is not flattened); no argument is
// refused.
// Oracle (definition): (vl-list* 1) is 1; (vl-list* 0 "text") is the pair (0 . "text"); (vl-list* 1 2 '(3 4)) is (1 2 3 4); (vl-list* 'a '(b c)) is (A B C);
// (vl-list* 1 nil) is (1); (vl-list* '(1) '(2)) is ((1) 2); (vl-list* nil) is nil; with a = 5 the call (vl-list* a (+ a 1) '(7)) is (5 6 7).
D8_EXTRA_TEST(Sq12ScriptLisp0334VlListStar) {
  Interp in;
  const char* row = "LISP-0334 vl-list*";
  ExpectInt(in, row, "(vl-list* 1)", 1);
  ExpectStr(in, row, "(vl-list* \"s\")", "s");
  ExpectPrinted(in, row, "(vl-list* '(1 2))", "(1 2)");
  ExpectNil(in, row, "(vl-list* nil)");
  ExpectPrinted(in, row, "(vl-list* 0 \"text\")", "(0 . \"text\")");
  ExpectPrinted(in, row, "(vl-list* 'a 2.5)", "(A . 2.5)");
  ExpectPrinted(in, row, "(vl-list* 1 2)", "(1 . 2)");
  ExpectPrinted(in, row, "(vl-list* 1 2 '(3 4))", "(1 2 3 4)");
  ExpectPrinted(in, row, "(vl-list* 'a '(b c))", "(A B C)");
  ExpectPrinted(in, row, "(vl-list* 1 nil)", "(1)");
  ExpectPrinted(in, row, "(vl-list* 1 2 nil)", "(1 2)");
  ExpectPrinted(in, row, "(vl-list* '(1) '(2))", "((1) 2)");
  ExpectPrinted(in, row, "(vl-list* 1 '(2) '(3 4))", "(1 (2) 3 4)");
  ExpectPrinted(in, row, "(vl-list* 1 2 3 '(4))", "(1 2 3 4)");
  ExpectPrinted(in, row, "(vl-list* nil '(1))", "(nil 1)");
  Run(in, "(setq a 5)");
  ExpectPrinted(in, row, "(vl-list* a (+ a 1) '(7))", "(5 6 7)");
  ExpectInt(in, row, "(length (vl-list* 1 2 3 '(4 5)))", 5);
  ExpectInt(in, row, "(cdr (vl-list* 'k 9))", 9);
  ExpectError(in, row, "(vl-list*)");
  ExpectPrinted(in, row, "(vl-list* 1 '(2))", "(1 2)");
}

// D8-AUTOCAD-LISP-0311: "vl-catch-all-apply, which calls a function with an argument list and returns either its result or an error object when the call
// fails, instead of aborting the routine."
// Clauses: a call that succeeds returns the function's own result (value and type) for a built-in name, a user function and a lambda; a call that fails
// (division by zero, wrong argument type, an error call, an undefined function, a wrong argument count) returns an error object instead of aborting, and the
// forms after it still run; the error object is its own type; an error raised deep inside a user function is caught too; the arguments are the list given.
// Oracle (definition): (vl-catch-all-apply '+ '(1 2)) is 3; (vl-catch-all-apply '/ '(50 0)) is an error object (division by zero); a lambda doubling 21 gives
// 42; (error "boom") through the catcher is an error object; the next form after a caught failure returns its normal value.
D8_EXTRA_TEST(Sq12ScriptLisp0311VlCatchAllApply) {
  Interp in;
  const char* row = "LISP-0311 vl-catch-all-apply";
  ExpectInt(in, row, "(vl-catch-all-apply '+ '(1 2))", 3);
  ExpectReal(in, row, "(vl-catch-all-apply '* '(2 2.5))", 5.0, 0);
  ExpectStr(in, row, "(vl-catch-all-apply 'strcat '(\"a\" \"b\"))", "ab");
  ExpectInt(in, row, "(vl-catch-all-apply '(lambda (x) (* x 2)) '(21))", 42);
  ExpectPrinted(in, row, "(vl-catch-all-apply 'list '(1 2))", "(1 2)");
  ExpectNil(in, row, "(vl-catch-all-apply 'car '(nil))");
  Run(in, "(defun d8sq12good (a b) (- a b))");
  ExpectInt(in, row, "(vl-catch-all-apply 'd8sq12good '(10 4))", 6);
  // failures come back as error objects
  ExpectPrinted(in, row, "(type (vl-catch-all-apply '/ '(50 0)))", "VL-CATCH-ALL-APPLY-ERROR");
  ExpectPrinted(in, row, "(type (vl-catch-all-apply '+ '(1 \"a\")))", "VL-CATCH-ALL-APPLY-ERROR");
  ExpectPrinted(in, row, "(type (vl-catch-all-apply 'error '(\"boom\")))", "VL-CATCH-ALL-APPLY-ERROR");
  ExpectPrinted(in, row, "(type (vl-catch-all-apply 'nosuchfunctionxyz '(1)))", "VL-CATCH-ALL-APPLY-ERROR");
  ExpectPrinted(in, row, "(type (vl-catch-all-apply 'car '(1 2)))", "VL-CATCH-ALL-APPLY-ERROR");
  Run(in, "(defun d8sq12bad (x) (list 1 (/ x 0)))");
  ExpectPrinted(in, row, "(type (vl-catch-all-apply 'd8sq12bad '(5)))", "VL-CATCH-ALL-APPLY-ERROR");
  ExpectPrinted(in, row, "(type (vl-catch-all-apply '(lambda () (d8sq12bad 3)) nil))", "VL-CATCH-ALL-APPLY-ERROR");
  // the routine is not aborted: later forms run and see the caught result
  ExpectPrinted(in, row, "(progn (setq r (vl-catch-all-apply '/ '(1 0))) 'after)", "AFTER");
  ExpectPrinted(in, row, "(type r)", "VL-CATCH-ALL-APPLY-ERROR");
  ExpectInt(in, row, "(+ 1 (if (vl-catch-all-error-p (vl-catch-all-apply '/ '(1 0))) 1 0))", 2);
  // nesting: an inner catcher handles the failure, the outer call succeeds
  ExpectInt(in, row, "(vl-catch-all-apply '(lambda () (if (vl-catch-all-error-p (vl-catch-all-apply '/ '(1 0))) 7 8))  nil)", 7);
  ExpectError(in, row, "(vl-catch-all-apply '+)");
  ExpectError(in, row, "(vl-catch-all-apply)");
  ExpectError(in, row, "(vl-catch-all-apply '+ '(1) '(2))");
  ExpectInt(in, row, "(vl-catch-all-apply '+ '(4 5))", 9);
}

// D8-AUTOCAD-LISP-0312: "vl-catch-all-error-message, which returns the message text from an error object produced by vl-catch-all-apply."
// Clauses: the text of a division error is "divide by zero"; the text given to (error "...") is returned verbatim; the text of other failures names the
// failing condition (a wrong argument type mentions the bad argument type, an undefined function mentions the function); the result is a string; anything
// that is not an error object, and a wrong argument count, are refused.
// Oracle (definition): the message of (vl-catch-all-apply '/ '(50 0)) is "divide by zero"; of (error "my text 123") is "my text 123"; the substring
// search below finds "bad argument type" at position 0 and the function name in the undefined-function message.
D8_EXTRA_TEST(Sq12ScriptLisp0312VlCatchAllErrorMessage) {
  Interp in;
  const char* row = "LISP-0312 vl-catch-all-error-message";
  Run(in, "(setq catchit (vl-catch-all-apply '/ '(50 0)))");
  ExpectStr(in, row, "(vl-catch-all-error-message catchit)", "divide by zero");
  ExpectStr(in, row, "(vl-catch-all-error-message (vl-catch-all-apply 'error '(\"my text 123\")))", "my text 123");
  ExpectStr(in, row, "(vl-catch-all-error-message (vl-catch-all-apply 'error '(\"\")))", "");
  ExpectStr(in, row, "(vl-catch-all-error-message (vl-catch-all-apply '(lambda () (error \"inner failure\")) nil))", "inner failure");
  ExpectInt(in, row, "(vl-string-search \"bad argument type\" (vl-catch-all-error-message (vl-catch-all-apply '+ '(1 \"a\"))))", 0);
  ExpectPrinted(in, row, "(type (vl-string-search \"NOSUCHFUNCTIONXYZ\" (strcase (vl-catch-all-error-message (vl-catch-all-apply 'nosuchfunctionxyz '(1))))))", "INT");
  ExpectPrinted(in, row, "(type (vl-catch-all-error-message catchit))", "STR");
  // two different failures give two different messages
  ExpectNil(in, row, "(equal (vl-catch-all-error-message catchit) (vl-catch-all-error-message (vl-catch-all-apply 'error '(\"other\"))))");
  // not an error object
  ExpectErrorHas(in, row, "(vl-catch-all-error-message 5)", "5 in vl-catch-all-error-message");
  ExpectErrorHas(in, row, "(vl-catch-all-error-message \"abc\")", "\"abc\" in vl-catch-all-error-message");   // the offending value is shown as written (a string with its quotes)
  ExpectError(in, row, "(vl-catch-all-error-message nil)");
  ExpectError(in, row, "(vl-catch-all-error-message '(1))");
  ExpectErrorHas(in, row, "(vl-catch-all-error-message)", "too few arguments");
  ExpectErrorHas(in, row, "(vl-catch-all-error-message catchit catchit)", "too many arguments");
  ExpectStr(in, row, "(vl-catch-all-error-message catchit)", "divide by zero");
}

// D8-AUTOCAD-LISP-0313: "vl-catch-all-error-p, which returns T when its argument is an error object produced by vl-catch-all-apply and nil for any other
// value."
// Clauses: T for the object of a failed vl-catch-all-apply (several kinds of failure); nil for the result of a successful call (number, list, string, nil),
// for numbers, strings, symbols, T, nil, lists, and for a string that merely looks like a message; the result is T itself; a wrong argument count is
// refused.
// Oracle (definition): with catchit from (vl-catch-all-apply '/ '(50 0)), (vl-catch-all-error-p catchit) is T and (vl-catch-all-error-p 5) is nil.
D8_EXTRA_TEST(Sq12ScriptLisp0313VlCatchAllErrorP) {
  Interp in;
  const char* row = "LISP-0313 vl-catch-all-error-p";
  Run(in, "(setq catchit (vl-catch-all-apply '/ '(50 0)))");
  ExpectT(in, row, "(vl-catch-all-error-p catchit)");
  ExpectNil(in, row, "(vl-catch-all-error-p 5)");
  ExpectT(in, row, "(vl-catch-all-error-p (vl-catch-all-apply 'error '(\"boom\")))");
  ExpectT(in, row, "(vl-catch-all-error-p (vl-catch-all-apply '+ '(1 \"a\")))");
  ExpectT(in, row, "(vl-catch-all-error-p (vl-catch-all-apply 'nosuchfunctionxyz '(1)))");
  ExpectNil(in, row, "(vl-catch-all-error-p (vl-catch-all-apply '+ '(1 2)))");
  ExpectNil(in, row, "(vl-catch-all-error-p (vl-catch-all-apply 'list '(1 2)))");
  ExpectNil(in, row, "(vl-catch-all-error-p (vl-catch-all-apply 'car '(nil)))");
  ExpectNil(in, row, "(vl-catch-all-error-p (vl-catch-all-apply 'strcat '(\"a\")))");
  ExpectNil(in, row, "(vl-catch-all-error-p 0)");
  ExpectNil(in, row, "(vl-catch-all-error-p 2.5)");
  ExpectNil(in, row, "(vl-catch-all-error-p \"divide by zero\")");
  ExpectNil(in, row, "(vl-catch-all-error-p 'catchit)");
  ExpectNil(in, row, "(vl-catch-all-error-p T)");
  ExpectNil(in, row, "(vl-catch-all-error-p nil)");
  ExpectNil(in, row, "(vl-catch-all-error-p '())");
  ExpectNil(in, row, "(vl-catch-all-error-p '(1 2))");
  ExpectNil(in, row, "(vl-catch-all-error-p (list catchit))");
  ExpectNil(in, row, "(vl-catch-all-error-p (vl-catch-all-error-message catchit))");
  ExpectError(in, row, "(vl-catch-all-error-p)");
  ExpectError(in, row, "(vl-catch-all-error-p catchit catchit)");
  ExpectT(in, row, "(vl-catch-all-error-p catchit)");
}

}  // namespace

#endif
