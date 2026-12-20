// SQ11 script squad, list and selection-set functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary).
// One test per Parity Register row. Expected values are worked out in the comments from the language definition (never from a run of the
// interpreter); every test has negative controls (wrong types, wrong counts, empty inputs, boundaries).
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq11_script_harness.h"

namespace {

using namespace sq11;

// D8-AUTOCAD-LISP-0232: "(mapcar function list1 ... listn) applies a function to successive elements of one or more lists (arity matching the number of
// lists, lambda allowed) and returns the list of results."
// Clauses: one list; two and three lists (the function receives the i-th element of each list, in list order); the results come back in element order;
// a quoted function name, a lambda and a user function all work; an empty list gives nil; a result that is nil is kept in the list; the function
// is called once per element, in order (side effects show the order); a function that takes fewer arguments than there are lists is an error; a non-function, a non-list argument and a missing list are errors; an error inside the function propagates.
// Oracle (definition): (1+ 1 2 3) mapped = (2 3 4); + over (1 2 3) and (10 20 30) = (11 22 33); with three lists (1 2) (10 20) (100 200) = (111 222);
// squares of (1 2 3) = (1 4 9); (list x y) over (1 2) and (a b) = ((1 a) (2 b)); strcat over ("a" "b") and ("x" "y") = ("ax" "by"); minusp over
// (-1 2 -3) = (T nil T); consing each element onto a list leaves them reversed: (3 2 1).
D8_EXTRA_TEST(Sq11ScriptLisp0232Mapcar) {
  Interp in;
  const char* row = "LISP-0232 mapcar";
  ExpectPrinted(in, row, "(mapcar '1+ '(1 2 3))", "(2 3 4)");
  ExpectPrinted(in, row, "(mapcar '+ '(1 2 3) '(10 20 30))", "(11 22 33)");
  ExpectPrinted(in, row, "(mapcar '- '(10 20 30) '(1 2 3))", "(9 18 27)");
  ExpectPrinted(in, row, "(mapcar '+ '(1 2) '(10 20) '(100 200))", "(111 222)");
  ExpectPrinted(in, row, "(mapcar '(lambda (x) (* x x)) '(1 2 3))", "(1 4 9)");
  ExpectPrinted(in, row, "(mapcar '(lambda (x y) (- x y)) '(5 7 9) '(1 2 3))", "(4 5 6)");
  ExpectPrinted(in, row, "(mapcar '(lambda (x y z) (list z y x)) '(1 2) '(3 4) '(5 6))", "((5 3 1) (6 4 2))");
  ExpectPrinted(in, row, "(mapcar 'list '(1 2) '(a b))", "((1 A) (2 B))");
  ExpectPrinted(in, row, "(mapcar 'strcat '(\"a\" \"b\") '(\"x\" \"y\"))", "(\"ax\" \"by\")");
  ExpectPrinted(in, row, "(mapcar 'minusp '(-1 2 -3))", "(T nil T)");
  ExpectPrinted(in, row, "(mapcar '(lambda (x) nil) '(1 2))", "(nil nil)");
  ExpectPrinted(in, row, "(mapcar 'car '((1 2) (3 4) (5 6)))", "(1 3 5)");
  ExpectPrinted(in, row, "(mapcar '1+ '(7))", "(8)");
  ExpectNil(in, row, "(mapcar '1+ nil)");
  ExpectNil(in, row, "(mapcar '+ nil nil)");
  Run(in, "(defun dbl (x) (* 2 x))");
  ExpectPrinted(in, row, "(mapcar 'dbl '(1 2 3))", "(2 4 6)");
  ExpectPrinted(in, row, "(mapcar (function dbl) '(5))", "(10)");
  // the order of the calls
  ExpectNil(in, row, "(setq acc nil)");
  ExpectPrinted(in, row, "(mapcar '(lambda (x) (setq acc (cons x acc)) x) '(1 2 3))", "(1 2 3)");
  ExpectPrinted(in, row, "acc", "(3 2 1)");
  // arity must match the number of lists
  ExpectError(in, row, "(mapcar '(lambda (x) x) '(1 2) '(3 4))");
  ExpectError(in, row, "(mapcar '1+ '(1 2) '(3 4))");
  // refusals
  ExpectError(in, row, "(mapcar '1+)");
  ExpectError(in, row, "(mapcar)");
  ExpectError(in, row, "(mapcar '1+ 5)");
  ExpectError(in, row, "(mapcar '1+ \"abc\")");
  ExpectError(in, row, "(mapcar 5 '(1 2))");
  ExpectError(in, row, "(mapcar 'no-such-function-xyz '(1 2))");
  ExpectError(in, row, "(mapcar 'car '(1 2))");
  ExpectError(in, row, "(mapcar '1+ '(1 \"a\"))");
}

// D8-AUTOCAD-LISP-0132: "(car list) returns the head element of a list (the X of a point) or nil for an empty list, with nested lists returned intact."
// Clauses: first element of a list of any element type; the X of a 2D and 3D point; nil for nil and for the empty list; a nested first element is
// returned whole (all its levels); the list itself is not changed; a non-list argument and a wrong argument count are errors.
// Oracle (definition): car (1 2 3) = 1; car ("a" 2) = "a"; car (2.5 3.5) = 2.5; car (1 2 3) used as a 3D point = 1; car ((1 2) 3) = (1 2);
// car (((1)) 2) = ((1)); car ((a b) (c d)) = (A B); car of a dotted pair (a . b) = A; car nil = nil; car '() = nil.
D8_EXTRA_TEST(Sq11ScriptLisp0132Car) {
  Interp in;
  const char* row = "LISP-0132 car";
  ExpectInt(in, row, "(car '(1 2 3))", 1);
  ExpectStr(in, row, "(car '(\"a\" 2))", "a");
  ExpectReal(in, row, "(car '(2.5 3.5))", 2.5, 0);
  ExpectReal(in, row, "(car (list 7.25 8.0 9.0))", 7.25, 0);
  ExpectInt(in, row, "(car '(-4 5 6))", -4);
  ExpectPrinted(in, row, "(car '((1 2) 3))", "(1 2)");
  ExpectPrinted(in, row, "(car '(((1)) 2))", "((1))");
  ExpectPrinted(in, row, "(car '((a b) (c d)))", "(A B)");
  ExpectPrinted(in, row, "(car '((1 \"x\" 2.5) 9))", "(1 \"x\" 2.5)");
  ExpectPrinted(in, row, "(car '(a . b))", "A");
  ExpectPrinted(in, row, "(car '(nil 5))", "nil");
  ExpectNil(in, row, "(car nil)");
  ExpectNil(in, row, "(car '())");
  ExpectNil(in, row, "(car (cdr '(1)))");
  ExpectInt(in, row, "(car (list (+ 1 1) 5))", 2);
  Run(in, "(setq lst '(1 2 3))");
  ExpectInt(in, row, "(car lst)", 1);
  ExpectPrinted(in, row, "lst", "(1 2 3)");
  ExpectError(in, row, "(car 5)");
  ExpectError(in, row, "(car 2.5)");
  ExpectError(in, row, "(car \"abc\")");
  ExpectError(in, row, "(car 'a)");
  ExpectError(in, row, "(car T)");
  ExpectError(in, row, "(car)");
  ExpectError(in, row, "(car '(1) '(2))");
}

// D8-AUTOCAD-LISP-0174: "(foreach name list [expr...]) binds the variable to each list element in turn while evaluating the body, and returns the last
// expression's value or nil when there is no body."
// Clauses: the variable takes every element in order (numbers, strings, nested lists); the body runs once per element, all body expressions in order; the
// value is that of the last body expression for the last element; no body gives nil; an empty list or nil gives nil and runs the body zero times; a
// non-list, a non-symbol variable and a missing list are errors; nesting works.
// Oracle (definition): summing 1 2 3 gives 6; accumulating by cons gives the reverse (c b a); the value of (foreach x '(1 2 3) (setq last-seen x) (* x 10))
// is 30 and last-seen is 3; a body of two expressions runs both each time (counter ends at 3 for three elements); nested (foreach i (1 2) (foreach j (10 20)
// (setq s (+ s (* i j))))) adds (1+2)*(10+20) = 90; foreach over a list of lists binds whole sublists (the lengths 2, 1, 3 sum to 6).
D8_EXTRA_TEST(Sq11ScriptLisp0174Foreach) {
  Interp in;
  const char* row = "LISP-0174 foreach";
  Run(in, "(setq s 0)");
  ExpectInt(in, row, "(foreach x '(1 2 3) (setq s (+ s x)))", 6);
  ExpectInt(in, row, "s", 6);
  Run(in, "(setq acc nil)");
  ExpectPrinted(in, row, "(foreach x '(a b c) (setq acc (cons x acc)))", "(C B A)");
  ExpectPrinted(in, row, "acc", "(C B A)");
  ExpectInt(in, row, "(foreach x '(1 2 3) (setq seen x) (* x 10))", 30);
  ExpectInt(in, row, "seen", 3);
  Run(in, "(setq n 0)");
  ExpectInt(in, row, "(foreach x '(7 8 9) (setq n (1+ n)) (setq m (* n 2)))", 6);
  ExpectInt(in, row, "n", 3);
  ExpectNil(in, row, "(foreach x '(1 2 3))");
  ExpectNil(in, row, "(foreach x '() (setq ran 1))");
  ExpectNil(in, row, "(boundp 'ran)");
  ExpectNil(in, row, "(foreach x nil (setq ran2 1) 5)");
  ExpectNil(in, row, "(boundp 'ran2)");
  ExpectStr(in, row, "(foreach x '(\"p\" \"q\") (strcat x \"!\"))", "q!");
  ExpectPrinted(in, row, "(foreach x '((1 2) (3)) x)", "(3)");
  Run(in, "(setq s 0)");
  ExpectInt(in, row, "(foreach x '((1 2) (3) (4 5 6)) (setq s (+ s (length x))))", 6);
  Run(in, "(setq s 0)");
  ExpectInt(in, row, "(foreach i '(1 2) (foreach j '(10 20) (setq s (+ s (* i j)))))", 90);
  Run(in, "(setq vals nil)");
  Run(in, "(foreach x '(1 2.5 \"s\") (setq vals (append vals (list (type x)))))");
  ExpectPrinted(in, row, "vals", "(INT REAL STR)");
  ExpectError(in, row, "(foreach x 5 x)");
  ExpectError(in, row, "(foreach x \"abc\" x)");
  ExpectError(in, row, "(foreach 5 '(1 2) 1)");
  ExpectError(in, row, "(foreach \"x\" '(1 2) 1)");
  ExpectError(in, row, "(foreach x)");
  ExpectError(in, row, "(foreach)");
  ExpectError(in, row, "(foreach x '(1 0) (/ 10 x))");
}

// D8-AUTOCAD-LISP-0351: "vl-remove-if returns the elements of a list for which the single-argument predicate returns nil."
// Clauses: elements whose predicate value is nil are kept, the others dropped, order preserved; any non-nil value (0, T, a string) counts as true; a
// quoted function, a lambda and a user function work; the source list is not changed; an empty list, nil, a predicate true for all (nil result) and
// a predicate true for none (the whole list) behave; the predicate is called with exactly one argument per element; a non-list list argument, a wrong
// argument count and an error in the predicate are errors.
// Oracle (definition): removing the negatives from (-1 2 -3 4) leaves (2 4); removing the numbers from (1 "a" 2 "b") leaves ("a" "b"); removing evens
// from (1 2 3 4 5 6) leaves (1 3 5); removing what is true for all leaves nil; (vl-remove-if 'minusp '(1 2)) = (1 2); a predicate returning 0 is
// true (0 is not nil) so every element is removed.
D8_EXTRA_TEST(Sq11ScriptLisp0351VlRemoveIf) {
  Interp in;
  const char* row = "LISP-0351 vl-remove-if";
  ExpectPrinted(in, row, "(vl-remove-if 'minusp '(-1 2 -3 4))", "(2 4)");
  ExpectPrinted(in, row, "(vl-remove-if 'numberp '(1 \"a\" 2 \"b\"))", "(\"a\" \"b\")");
  ExpectPrinted(in, row, "(vl-remove-if '(lambda (x) (= 0 (rem x 2))) '(1 2 3 4 5 6))", "(1 3 5)");
  ExpectPrinted(in, row, "(vl-remove-if 'minusp '(1 2))", "(1 2)");
  ExpectPrinted(in, row, "(vl-remove-if '(lambda (x) (> x 2)) '(5 1 4 2 3 0))", "(1 2 0)");
  ExpectPrinted(in, row, "(vl-remove-if '(lambda (x) (= x 3)) '(3 3 1 3 2 3))", "(1 2)");
  ExpectNil(in, row, "(vl-remove-if 'numberp '(1 2 3))");
  ExpectNil(in, row, "(vl-remove-if 'minusp nil)");
  ExpectNil(in, row, "(vl-remove-if 'minusp '())");
  ExpectNil(in, row, "(vl-remove-if '(lambda (x) 0) '(1 2 3))");
  ExpectNil(in, row, "(vl-remove-if '(lambda (x) \"yes\") '(1 2 3))");
  ExpectNil(in, row, "(vl-remove-if '(lambda (x) T) '(1 2 3))");
  ExpectPrinted(in, row, "(vl-remove-if '(lambda (x) nil) '(1 2 3))", "(1 2 3)");
  ExpectPrinted(in, row, "(vl-remove-if 'atom '((1 2) 3 (4) 5))", "((1 2) (4))");
  Run(in, "(defun big (x) (> x 10))");
  ExpectPrinted(in, row, "(vl-remove-if 'big '(5 15 10 11 3))", "(5 10 3)");
  Run(in, "(setq src '(1 -2 3))");
  ExpectPrinted(in, row, "(vl-remove-if 'minusp src)", "(1 3)");
  ExpectPrinted(in, row, "src", "(1 -2 3)");
  // each element is passed once, in order
  Run(in, "(setq seen nil)");
  ExpectPrinted(in, row, "(vl-remove-if '(lambda (x) (setq seen (cons x seen)) nil) '(1 2 3))", "(1 2 3)");
  ExpectPrinted(in, row, "seen", "(3 2 1)");
  ExpectError(in, row, "(vl-remove-if 'minusp 5)");
  ExpectError(in, row, "(vl-remove-if 'minusp \"abc\")");
  ExpectError(in, row, "(vl-remove-if 'minusp)");
  ExpectError(in, row, "(vl-remove-if)");
  ExpectError(in, row, "(vl-remove-if 'minusp '(1) '(2))");
  ExpectError(in, row, "(vl-remove-if 'minusp '(1 \"a\"))");
  ExpectError(in, row, "(vl-remove-if '(lambda () nil) '(1 2))");
  ExpectError(in, row, "(vl-remove-if 5 '(1 2))");
}

// D8-AUTOCAD-LISP-0284: "ssname returns the entity name at a zero-based index of a selection set (the index may be real for positions past 32,767), and nil
// when the index is negative or beyond the end."
// Clauses: zero-based position (0 is the first, count-1 the last); the entity name that was stored at that position; a real index selects the same
// position as the integer of equal value, also past 32,767; an index equal to the count, or larger, gives nil; a negative index (integer or real)
// gives nil; a non-number index, a non-list set and a wrong argument count are errors.
// Oracle (definition): a set built with ssadd from 7 then 8 then 9 holds (7 8 9): index 0 -> 7, 1 -> 8, 2 -> 9, 3 -> nil, 100 -> nil, -1 -> nil, 1.0 -> 8,
// 2.0 -> 9, 3.0 -> nil, -1.0 -> nil. A set of 40000 entities named 1000, 1001, ... (name = 1000 + position) has name 1000 + i at index i: i = 32767 -> 33767,
// 32768 (integer or real) -> 33768, 39999 (integer or real) -> 40999, 40000 (integer or real) -> nil, -1 -> nil.
D8_EXTRA_TEST(Sq11ScriptLisp0284Ssname) {
  Interp in;
  const char* row = "LISP-0284 ssname";
  Run(in, "(setq ss (ssadd 7))");
  Run(in, "(ssadd 8 ss)");
  Run(in, "(ssadd 9 ss)");
  ExpectInt(in, row, "(sslength ss)", 3);
  ExpectInt(in, row, "(ssname ss 0)", 7);
  ExpectInt(in, row, "(ssname ss 1)", 8);
  ExpectInt(in, row, "(ssname ss 2)", 9);
  ExpectNil(in, row, "(ssname ss 3)");
  ExpectNil(in, row, "(ssname ss 100)");
  ExpectNil(in, row, "(ssname ss -1)");
  ExpectNil(in, row, "(ssname ss -100)");
  ExpectInt(in, row, "(ssname ss 0.0)", 7);
  ExpectInt(in, row, "(ssname ss 1.0)", 8);
  ExpectInt(in, row, "(ssname ss 2.0)", 9);
  ExpectNil(in, row, "(ssname ss 3.0)");
  ExpectNil(in, row, "(ssname ss -1.0)");
  ExpectNil(in, row, "(ssname ss -0.5)");
  ExpectNil(in, row, "(ssname ss -0.9)");
  ExpectNil(in, row, "(ssname (ssadd) 0)");
  ExpectError(in, row, "(ssname ss \"0\")");
  ExpectError(in, row, "(ssname ss 'a)");
  ExpectError(in, row, "(ssname ss nil)");
  ExpectError(in, row, "(ssname 5 0)");
  ExpectError(in, row, "(ssname \"ss\" 0)");
  ExpectError(in, row, "(ssname ss)");
  ExpectError(in, row, "(ssname)");
  ExpectError(in, row, "(ssname ss 0 1)");

  Interp big;
  big.host.all_entities = [] {
    std::vector<long long> ids;
    for (long long k = 0; k < 40000; ++k) ids.push_back(1000 + k);
    return ids;
  };
  Run(big, "(setq b (ssget \"X\"))");
  ExpectInt(big, row, "(sslength b)", 40000);
  ExpectInt(big, row, "(ssname b 0)", 1000);
  ExpectInt(big, row, "(ssname b 32767)", 33767);
  ExpectInt(big, row, "(ssname b 32767.0)", 33767);
  ExpectInt(big, row, "(ssname b 32768)", 33768);
  ExpectInt(big, row, "(ssname b 32768.0)", 33768);
  ExpectInt(big, row, "(ssname b 39999)", 40999);
  ExpectInt(big, row, "(ssname b 39999.0)", 40999);
  ExpectNil(big, row, "(ssname b 40000)");
  ExpectNil(big, row, "(ssname b 40000.0)");
  ExpectNil(big, row, "(ssname b 70000.0)");
  ExpectNil(big, row, "(ssname b -1)");
  ExpectNil(big, row, "(ssname b -32769.0)");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
