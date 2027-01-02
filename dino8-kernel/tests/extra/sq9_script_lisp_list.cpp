// SQ9 script squad, list and comparison functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary).
// Each test is one Parity Register row; expected values are written from the language definition (never from running the interpreter) and every test has
// negative controls: arguments of the wrong type, wrong counts, empty and boundary arguments.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq8_script_harness.h"

namespace {

using namespace sq8;

// D8-AUTOCAD-LISP-0114: "append concatenates any number of lists into one list and returns nil when given no arguments."
// Clauses: two lists joined in order; any number of lists (one, three, five); no argument is nil; nil counts as the empty list wherever it stands;
// elements are kept as they are (nested lists are not flattened, strings keep their text, numbers their type); the arguments are not changed;
// an argument that is not a list is refused wherever it stands.
// Oracle (concatenation of the element sequences): (a b)+(c d) = (a b c d); (a)+(b)+(c) = (a b c); (a b) alone = (a b); nil+(a) = (a); (a)+nil = (a); nil+nil = nil;
// ((1 2))+(3) = ((1 2) 3); (1 2.0 "s")+(x) = (1 2.0 "s" X); (1)+()+(2) = (1 2); five lists (1)(2 3)(4)(5 6 7)(8) = (1 2 3 4 5 6 7 8).
D8_EXTRA_TEST(Sq9ScriptLisp0114Append) {
  Interp in;
  const char* row = "LISP-0114 append";
  ExpectPrinted(in, row, "(append '(a b) '(c d))", "(A B C D)");
  ExpectNil(in, row, "(append)");
  ExpectPrinted(in, row, "(append '(a b))", "(A B)");
  ExpectPrinted(in, row, "(append '(a) '(b) '(c))", "(A B C)");
  ExpectPrinted(in, row, "(append '(1) '(2 3) '(4) '(5 6 7) '(8))", "(1 2 3 4 5 6 7 8)");
  ExpectPrinted(in, row, "(append nil '(a))", "(A)");
  ExpectPrinted(in, row, "(append '(a) nil)", "(A)");
  ExpectNil(in, row, "(append nil nil)");
  ExpectNil(in, row, "(append nil)");
  ExpectNil(in, row, "(append '())");
  ExpectPrinted(in, row, "(append '(1) nil '(2))", "(1 2)");
  ExpectPrinted(in, row, "(append '((1 2)) '(3))", "((1 2) 3)");
  ExpectPrinted(in, row, "(append '((a)) '(b))", "((A) B)");
  ExpectPrinted(in, row, "(append '(a) '((b)) '((c)))", "(A (B) (C))");
  ExpectPrinted(in, row, "(append '(1 2.0 \"s\") '(x))", "(1 2.0 \"s\" X)");
  ExpectPrinted(in, row, "(append '(a) '((b c)))", "(A (B C))");
  Run(in, "(setq l1 '(a b) l2 '(c))");
  ExpectPrinted(in, row, "(append l1 l2)", "(A B C)");
  ExpectPrinted(in, row, "(list l1 l2)", "((A B) (C))");
  ExpectInt(in, row, "(length (append l1 l1 l1))", 6);
  ExpectError(in, row, "(append '(a) 5)");
  ExpectError(in, row, "(append 5 '(a))");
  ExpectError(in, row, "(append '(a) \"b\")");
  ExpectError(in, row, "(append '(a) 'b)");
  ExpectError(in, row, "(append '(a) '(b) 3.5)");
  ExpectError(in, row, "(append '(a) T)");
}

// D8-AUTOCAD-LISP-0120: "assoc searches an association list for an entry whose key matches an element and returns that whole entry, or nil if none exists."
// Clauses: the whole entry comes back (a list with its values, or a dotted pair); the first entry with the key wins when several share it; keys of every kind match
// (symbol, string, integer, real, list); a string key is case-sensitive; no entry, an empty list and nil give nil; only the key position counts (a value equal to the element
// does not match); a bare atom in the list is not an entry; a non-list second argument and wrong argument counts are errors.
// Oracle (the list written out by hand): al = ((name box) (size 4.7263) (size 9) (tag . 7)); assoc size -> the first (SIZE 4.7263); assoc name -> (NAME BOX);
// assoc tag -> the dotted pair (TAG . 7); assoc box -> nil (BOX is only a value); assoc weight -> nil; string keys: ("a" . 1) ("b" . 2), key "b" -> ("b" . 2), key "B" -> nil;
// integer keys ((1 a) (2 b)): 2 -> (2 B); real keys ((1.5 x) (2.5 y)): 2.5 -> (2.5 Y); list key: (((1 2) p) ((3 4) q)): '(3 4) -> ((3 4) Q).
D8_EXTRA_TEST(Sq9ScriptLisp0120Assoc) {
  Interp in;
  const char* row = "LISP-0120 assoc";
  Run(in, "(setq al '((name box) (size 4.7263) (size 9) (tag . 7)))");
  ExpectPrinted(in, row, "(assoc 'size al)", "(SIZE 4.7263)");
  ExpectPrinted(in, row, "(assoc 'name al)", "(NAME BOX)");
  ExpectPrinted(in, row, "(assoc 'tag al)", "(TAG . 7)");
  ExpectNil(in, row, "(assoc 'box al)");
  ExpectNil(in, row, "(assoc 'weight al)");
  ExpectNil(in, row, "(assoc 4.7263 al)");
  ExpectPrinted(in, row, "(assoc \"b\" '((\"a\" . 1) (\"b\" . 2)))", "(\"b\" . 2)");
  ExpectNil(in, row, "(assoc \"B\" '((\"a\" . 1) (\"b\" . 2)))");
  ExpectPrinted(in, row, "(assoc 2 '((1 a) (2 b)))", "(2 B)");
  ExpectNil(in, row, "(assoc 3 '((1 a) (2 b)))");
  ExpectPrinted(in, row, "(assoc 2.5 '((1.5 x) (2.5 y)))", "(2.5 Y)");
  ExpectNil(in, row, "(assoc 3.5 '((1.5 x) (2.5 y)))");
  ExpectPrinted(in, row, "(assoc '(3 4) '(((1 2) p) ((3 4) q)))", "((3 4) Q)");
  ExpectNil(in, row, "(assoc '(5 6) '(((1 2) p) ((3 4) q)))");
  ExpectNil(in, row, "(assoc '(3 5) '(((1 2) p) ((3 4) q)))");   // differs in the last element only
  ExpectNil(in, row, "(assoc '(3) '(((1 2) p) ((3 4) q)))");     // a shorter list is not the key
  ExpectPrinted(in, row, "(assoc 'a '(a (a 1)))", "(A 1)");
  ExpectPrinted(in, row, "(assoc 'b '((a 1) (b 2) (c 3)))", "(B 2)");
  ExpectPrinted(in, row, "(assoc 'c '((a 1) (b 2) (c 3)))", "(C 3)");
  ExpectPrinted(in, row, "(assoc 'a '((a 1) (b 2) (c 3)))", "(A 1)");
  ExpectNil(in, row, "(assoc 'a nil)");
  ExpectNil(in, row, "(assoc 'a '())");
  ExpectPrinted(in, row, "(cdr (assoc 'size al))", "(4.7263)");
  ExpectError(in, row, "(assoc 'a 5)");
  ExpectError(in, row, "(assoc 'a \"abc\")");
  ExpectError(in, row, "(assoc 'a)");
  ExpectError(in, row, "(assoc)");
  ExpectError(in, row, "(assoc 'a '((a 1)) 3)");
}

// D8-AUTOCAD-LISP-0164: "(equal expr1 expr2 [fuzz]) returns T when two expressions evaluate to the same value, with an optional tolerance for comparing reals and point lists,
// such that anything eq finds identical is also equal."
// Clauses: identical atoms and lists are T; different values are nil; strings compare case-sensitively; reals compare exactly when no fuzz is given; the fuzz is the largest
// difference still counted as equal (a difference equal to the fuzz is equal, a larger one is not); the fuzz applies to every number inside a list and to nested lists;
// lists of different length, or with one coordinate beyond the fuzz, are not equal; a value that eq finds identical is equal (a list compared with itself, a symbol, nil);
// the wrong number of arguments and a non-numeric fuzz are errors.
// Oracle (exact binary fractions so that the boundary is exact): 1.0 vs 1.5 differ by 0.5: fuzz 0.5 -> T, fuzz 0.25 -> nil, fuzz 0.4999 -> nil, fuzz 0.6 -> T;
// 1.0 vs 1.0000001 differ by 1e-7: no fuzz -> nil, fuzz 0.001 -> T, fuzz 1e-9 -> nil; (1.0 2.0 3.0) vs (1.0004 2.0 2.9996) differ by 4e-4 per coordinate: fuzz 0.001 -> T, 0.0001 -> nil;
// (1.0 2.0) vs (1.0 2.01): fuzz 0.001 -> nil, 0.05 -> T; ((1.0) 2.0) nested within 0.001; "a" vs "a" T, "a" vs "A" nil; a vs a T, a vs b nil, nil vs nil T, nil vs 0 nil, 5 vs 5 T, 5 vs 6 nil.
D8_EXTRA_TEST(Sq9ScriptLisp0164Equal) {
  Interp in;
  const char* row = "LISP-0164 equal";
  ExpectT(in, row, "(equal '(1.0 2.0) '(1.0 2.0))");
  ExpectT(in, row, "(equal 1.0 1.0)");
  ExpectNil(in, row, "(equal 1.0 1.1)");
  ExpectNil(in, row, "(equal 1.0 1.0000001)");
  ExpectT(in, row, "(equal 1.0 1.0000001 0.001)");
  ExpectNil(in, row, "(equal 1.0 1.0000001 1e-9)");
  ExpectT(in, row, "(equal 1.0 1.5 0.5)");
  ExpectNil(in, row, "(equal 1.0 1.5 0.25)");
  ExpectNil(in, row, "(equal 1.0 1.5 0.4999)");
  ExpectT(in, row, "(equal 1.0 1.5 0.6)");
  ExpectT(in, row, "(equal 1.5 1.0 0.5)");
  ExpectNil(in, row, "(equal 1.5 1.0 0.25)");
  ExpectT(in, row, "(equal '(1.0 2.0 3.0) '(1.0004 2.0 2.9996) 0.001)");
  ExpectNil(in, row, "(equal '(1.0 2.0 3.0) '(1.0004 2.0 2.9996) 0.0001)");
  ExpectNil(in, row, "(equal '(1.0 2.0 3.0) '(1.0004 2.0 2.9996))");
  ExpectNil(in, row, "(equal '(1.0 2.0) '(1.0 2.01) 0.001)");
  ExpectT(in, row, "(equal '(1.0 2.0) '(1.0 2.01) 0.05)");
  ExpectNil(in, row, "(equal '(1.0 2.0) '(1.0 2.0 3.0) 0.5)");
  ExpectNil(in, row, "(equal '(1.0 2.0 3.0) '(1.0 2.0) 0.5)");
  ExpectT(in, row, "(equal '((1.0) 2.0) '((1.0004) 2.0) 0.001)");
  ExpectNil(in, row, "(equal '((1.0) 2.0) '((1.01) 2.0) 0.001)");
  ExpectT(in, row, "(equal \"a\" \"a\")");
  ExpectNil(in, row, "(equal \"a\" \"A\")");
  ExpectNil(in, row, "(equal \"a\" \"ab\")");
  ExpectT(in, row, "(equal 'a 'a)");
  ExpectNil(in, row, "(equal 'a 'b)");
  ExpectNil(in, row, "(equal 'a \"a\")");
  ExpectT(in, row, "(equal nil nil)");
  ExpectT(in, row, "(equal nil '())");
  ExpectNil(in, row, "(equal nil 0)");
  ExpectNil(in, row, "(equal nil '(1))");
  ExpectNil(in, row, "(equal '(1) nil)");
  ExpectT(in, row, "(equal 5 5)");
  ExpectNil(in, row, "(equal 5 6)");
  ExpectNil(in, row, "(equal 5 \"5\")");
  ExpectNil(in, row, "(equal '(1 2) '(2 1))");
  ExpectT(in, row, "(equal T T)");
  ExpectNil(in, row, "(equal T nil)");
  // whatever eq finds identical is also equal
  Run(in, "(setq l '(1 2 3) s 'sym)");
  ExpectT(in, row, "(eq l l)");
  ExpectT(in, row, "(equal l l)");
  ExpectT(in, row, "(eq s s)");
  ExpectT(in, row, "(equal s s)");
  ExpectT(in, row, "(equal l '(1 2 3))");
  ExpectError(in, row, "(equal 1)");
  ExpectError(in, row, "(equal)");
  ExpectError(in, row, "(equal 1 2 3 4)");
  ExpectError(in, row, "(equal 1.0 1.5 \"0.5\")");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
