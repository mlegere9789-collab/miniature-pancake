// SQ12 script squad, core predicates, special forms and list primitives of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this
// binary). One test per Parity Register row. Expected values are worked out in the comments from the language definition (nil is both the empty list
// and false, everything else is true; car/cdr algebra; evaluation order) and arithmetic, never from a run of the interpreter. Every test has negative
// controls (the other branch, the wrong type, the wrong argument count).
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

#include <chrono>
#include <cstdio>
#include <filesystem>

namespace {

using namespace sq12;

// D8-AUTOCAD-LISP-0124: "(atom item), returning nil for a list and T for anything else, including symbols, numbers and strings."
// Clauses: nil for a non-empty list of any content (flat, nested, a list value held in a variable, one built by list or cons-less quote); T for a quoted
// symbol, an integer, a real, a string (also ""), T itself and nil (nil is not a list cell); a variable is evaluated first (a holds a list: nil; b holds
// the symbol A: T); a wrong argument count is refused.
// Oracle (definition): after (setq a '(x y z) b 'a): (atom 'a) T, (atom a) nil, (atom b) T, (atom '(a b c)) nil.
D8_EXTRA_TEST(Sq12ScriptLisp0124Atom) {
  Interp in;
  const char* row = "LISP-0124 atom";
  Run(in, "(setq a '(x y z) b 'a)");
  ExpectT(in, row, "(atom 'a)");
  ExpectNil(in, row, "(atom a)");
  ExpectT(in, row, "(atom b)");
  ExpectNil(in, row, "(atom '(a b c))");
  ExpectNil(in, row, "(atom '(1))");
  ExpectNil(in, row, "(atom '((1 2) 3))");
  ExpectNil(in, row, "(atom (list 1 2))");
  ExpectNil(in, row, "(atom '(nil))");
  ExpectNil(in, row, "(atom '(1 . 2))");
  ExpectT(in, row, "(atom 5)");
  ExpectT(in, row, "(atom -5)");
  ExpectT(in, row, "(atom 2.5)");
  ExpectT(in, row, "(atom \"text\")");
  ExpectT(in, row, "(atom \"\")");
  ExpectT(in, row, "(atom T)");
  ExpectT(in, row, "(atom nil)");
  ExpectT(in, row, "(atom (car '(7 8)))");
  ExpectNil(in, row, "(atom (cdr '(7 8)))");
  ExpectError(in, row, "(atom)");
  ExpectError(in, row, "(atom 1 2)");
  ExpectT(in, row, "(atom 1)");
}

// D8-AUTOCAD-LISP-0226: "(listp item) that returns T for any list including nil and nil for atoms such as symbols, numbers and strings."
// Clauses: T for a non-empty list, for nil, for the empty list, for a list built by list and by cdr of a one-element list, for a dotted pair; nil for a
// symbol, an integer, a real, a string, T; a variable is evaluated first; a wrong argument count is refused.
// Oracle (definition): (listp '(a b c)) T, (listp nil) T, (listp 'a) nil, (listp 4.343) nil.
D8_EXTRA_TEST(Sq12ScriptLisp0226Listp) {
  Interp in;
  const char* row = "LISP-0226 listp";
  ExpectT(in, row, "(listp '(a b c))");
  ExpectT(in, row, "(listp nil)");
  ExpectT(in, row, "(listp '())");
  ExpectT(in, row, "(listp (list))");
  ExpectT(in, row, "(listp (list 1))");
  ExpectT(in, row, "(listp (cdr '(1)))");
  ExpectT(in, row, "(listp '((1) (2)))");
  ExpectT(in, row, "(listp '(1 . 2))");
  ExpectNil(in, row, "(listp 'a)");
  ExpectNil(in, row, "(listp 4.343)");
  ExpectNil(in, row, "(listp 4)");
  ExpectNil(in, row, "(listp 0)");
  ExpectNil(in, row, "(listp \"string\")");
  ExpectNil(in, row, "(listp \"\")");
  ExpectNil(in, row, "(listp T)");
  Run(in, "(setq a '(1 2) b 'a c 7)");
  ExpectT(in, row, "(listp a)");
  ExpectNil(in, row, "(listp b)");
  ExpectNil(in, row, "(listp c)");
  ExpectError(in, row, "(listp)");
  ExpectError(in, row, "(listp 1 2)");
  ExpectT(in, row, "(listp '(1))");
}

// D8-AUTOCAD-LISP-0243: "(not item) that returns T if the item evaluates to nil (including the empty list) and nil for every other value."
// Clauses: T for nil, the empty list, a variable holding nil; nil for an integer (also 0), a real (also 0.0), a string (also ""), a symbol, T, a list
// holding nil, a non-empty list; the argument is evaluated; double negation; a wrong argument count is refused.
// Oracle (definition): with a = 123, b = "string", c = nil: (not a) nil, (not b) nil, (not c) T, (not '()) T.
D8_EXTRA_TEST(Sq12ScriptLisp0243Not) {
  Interp in;
  const char* row = "LISP-0243 not";
  Run(in, "(setq a 123 b \"string\" c nil)");
  ExpectNil(in, row, "(not a)");
  ExpectNil(in, row, "(not b)");
  ExpectT(in, row, "(not c)");
  ExpectT(in, row, "(not '())");
  ExpectT(in, row, "(not nil)");
  ExpectNil(in, row, "(not 0)");
  ExpectNil(in, row, "(not 0.0)");
  ExpectNil(in, row, "(not \"\")");
  ExpectNil(in, row, "(not T)");
  ExpectNil(in, row, "(not 'x)");
  ExpectNil(in, row, "(not '(nil))");
  ExpectNil(in, row, "(not '(1 2))");
  ExpectT(in, row, "(not (cdr '(1)))");
  ExpectT(in, row, "(not (= 1 2))");
  ExpectNil(in, row, "(not (= 1 1))");
  ExpectT(in, row, "(not (not 5))");
  ExpectNil(in, row, "(not (not nil))");
  ExpectError(in, row, "(not)");
  ExpectError(in, row, "(not 1 2)");
  ExpectT(in, row, "(not nil)");
}

// D8-AUTOCAD-LISP-0245: "(null item) that returns T when the item evaluates to nil, including the empty list, and nil otherwise."
// Clauses and oracle as for not: with c bound to nil, (null c) and (null '()) are T while (null 123) and (null "string") are nil; also 0, 0.0, "", T, a
// symbol and lists (also a list holding nil) are not null; an evaluated empty result is null; wrong argument counts are refused.
D8_EXTRA_TEST(Sq12ScriptLisp0245Null) {
  Interp in;
  const char* row = "LISP-0245 null";
  Run(in, "(setq c nil d 5)");
  ExpectT(in, row, "(null c)");
  ExpectT(in, row, "(null '())");
  ExpectT(in, row, "(null nil)");
  ExpectNil(in, row, "(null 123)");
  ExpectNil(in, row, "(null \"string\")");
  ExpectNil(in, row, "(null d)");
  ExpectNil(in, row, "(null 0)");
  ExpectNil(in, row, "(null 0.0)");
  ExpectNil(in, row, "(null \"\")");
  ExpectNil(in, row, "(null T)");
  ExpectNil(in, row, "(null 'a)");
  ExpectNil(in, row, "(null '(nil))");
  ExpectNil(in, row, "(null '(1))");
  ExpectT(in, row, "(null (cdr '(1)))");
  ExpectT(in, row, "(null (assoc 'z '((a 1))))");
  ExpectNil(in, row, "(null (assoc 'a '((a 1))))");
  ExpectError(in, row, "(null)");
  ExpectError(in, row, "(null 1 2)");
  ExpectT(in, row, "(null nil)");
}

// D8-AUTOCAD-LISP-0246: "(numberp item) that returns T when the item evaluates to an integer or real and nil for any other type."
// Clauses: T for integers (positive, negative, zero) and reals (positive, negative, zero, large); nil for a string (also one that looks like a number),
// a symbol, nil, T, a list (also a list of numbers); a variable is evaluated first (b holds the symbol A so (numberp b) is nil, (numberp (eval b)) is T when
// A holds a number); a wrong argument count is refused.
// Oracle (definition): (numberp 4) T, (numberp 3.8348) T, (numberp "Howdy") nil.
D8_EXTRA_TEST(Sq12ScriptLisp0246Numberp) {
  Interp in;
  const char* row = "LISP-0246 numberp";
  ExpectT(in, row, "(numberp 4)");
  ExpectT(in, row, "(numberp 3.8348)");
  ExpectT(in, row, "(numberp -17)");
  ExpectT(in, row, "(numberp 0)");
  ExpectT(in, row, "(numberp 0.0)");
  ExpectT(in, row, "(numberp -0.5)");
  ExpectT(in, row, "(numberp 1e10)");
  ExpectT(in, row, "(numberp (+ 1 2))");
  ExpectNil(in, row, "(numberp \"Howdy\")");
  ExpectNil(in, row, "(numberp \"5\")");
  ExpectNil(in, row, "(numberp 'a)");
  ExpectNil(in, row, "(numberp nil)");
  ExpectNil(in, row, "(numberp T)");
  ExpectNil(in, row, "(numberp '(1 2))");
  ExpectNil(in, row, "(numberp '(1))");
  Run(in, "(setq a 12.5 b 'a)");
  ExpectNil(in, row, "(numberp b)");
  ExpectT(in, row, "(numberp (eval b))");
  ExpectT(in, row, "(numberp a)");
  ExpectError(in, row, "(numberp)");
  ExpectError(in, row, "(numberp 1 2)");
  ExpectT(in, row, "(numberp 1)");
}

// D8-AUTOCAD-LISP-0239: "(minusp num) that returns T when the integer or real is negative and nil otherwise."
// Clauses: T for negative integers and reals (also tiny ones); nil for positive ones, for 0 and 0.0 (zero is not negative); a non-number (string, symbol,
// nil, list) is refused; a wrong argument count is refused.
// Oracle (definition of sign): -1 < 0, -4.293 < 0, 830.2 > 0, -1e-9 < 0, 1e-9 > 0, 0 is neither.
D8_EXTRA_TEST(Sq12ScriptLisp0239Minusp) {
  Interp in;
  const char* row = "LISP-0239 minusp";
  ExpectT(in, row, "(minusp -1)");
  ExpectT(in, row, "(minusp -4.293)");
  ExpectT(in, row, "(minusp -1e-9)");
  ExpectT(in, row, "(minusp -100000)");
  ExpectNil(in, row, "(minusp 830.2)");
  ExpectNil(in, row, "(minusp 1)");
  ExpectNil(in, row, "(minusp 1e-9)");
  ExpectNil(in, row, "(minusp 0)");
  ExpectNil(in, row, "(minusp 0.0)");
  ExpectT(in, row, "(minusp (- 3 5))");
  ExpectNil(in, row, "(minusp (- 5 3))");
  ExpectError(in, row, "(minusp \"a\")");
  ExpectError(in, row, "(minusp 'a)");
  ExpectError(in, row, "(minusp nil)");
  ExpectError(in, row, "(minusp '(1))");
  ExpectError(in, row, "(minusp)");
  ExpectError(in, row, "(minusp 1 2)");
  ExpectT(in, row, "(minusp -3)");
}

// D8-AUTOCAD-LISP-0380: "(zerop number), returning T when an integer or real argument equals zero and nil otherwise."
// Clauses: T for 0 and 0.0 (and a computed zero); nil for any non-zero number however small or negative; a non-number is refused; a wrong argument count is
// refused.
// Oracle (definition): 0 and 0.0 equal zero; 0.0001, -0.0001, 1e-300 (a nonzero double), 1, -1 do not.
D8_EXTRA_TEST(Sq12ScriptLisp0380Zerop) {
  Interp in;
  const char* row = "LISP-0380 zerop";
  ExpectT(in, row, "(zerop 0)");
  ExpectT(in, row, "(zerop 0.0)");
  ExpectT(in, row, "(zerop (- 5 5))");
  ExpectT(in, row, "(zerop (- 2.5 2.5))");
  ExpectNil(in, row, "(zerop 0.0001)");
  ExpectNil(in, row, "(zerop -0.0001)");
  ExpectNil(in, row, "(zerop 1e-300)");
  ExpectNil(in, row, "(zerop 1)");
  ExpectNil(in, row, "(zerop -1)");
  ExpectNil(in, row, "(zerop 1000000)");
  ExpectError(in, row, "(zerop \"0\")");
  ExpectError(in, row, "(zerop 'a)");
  ExpectError(in, row, "(zerop nil)");
  ExpectError(in, row, "(zerop '(0))");
  ExpectError(in, row, "(zerop)");
  ExpectError(in, row, "(zerop 0 0)");
  ExpectT(in, row, "(zerop 0)");
}

// D8-AUTOCAD-LISP-0248: "(or [expr ...]) that evaluates arguments left to right, stopping at the first non-nil one and returning T, or returning nil if
// all are nil or none are given."
// Clauses: T (not the value of the argument) when some argument is non-nil; nil when all are nil, when the empty list is the only content, and with no
// argument; 0, "" and a list holding nil count as non-nil; arguments are evaluated left to right and evaluation stops at the first non-nil one (a later
// argument is not evaluated); every argument is evaluated when all are nil.
// Oracle (definition): (or nil 45 '()) is T, (or nil '()) is nil, (or) is nil, (or 5) is T (not 5); in (or (setq n 1) (setq n 2)) only the first setq
// runs, so n is 1; with all-nil arguments each logged step runs, newest first: after steps 1, 2, 3 the log is (3 2 1).
D8_EXTRA_TEST(Sq12ScriptLisp0248Or) {
  Interp in;
  const char* row = "LISP-0248 or";
  ExpectT(in, row, "(or nil 45 '())");
  ExpectNil(in, row, "(or nil '())");
  ExpectNil(in, row, "(or)");
  ExpectT(in, row, "(or 5)");
  ExpectNil(in, row, "(or nil)");
  ExpectT(in, row, "(or T)");
  ExpectT(in, row, "(or nil nil 7)");
  ExpectT(in, row, "(or 0)");
  ExpectT(in, row, "(or \"\")");
  ExpectT(in, row, "(or '(nil))");
  ExpectT(in, row, "(or (= 1 2) (= 2 2))");
  ExpectNil(in, row, "(or (= 1 2) (= 2 3))");
  ExpectNil(in, row, "(or (cdr '(1)) (assoc 'z '((a 1))))");
  ExpectT(in, row, "(or 'a)");
  Run(in, "(setq n 0)");
  ExpectT(in, row, "(or (setq n 1) (setq n 2))");
  ExpectInt(in, row, "n", 1);
  Run(in, "(setq lg nil)");
  ExpectNil(in, row, "(or (progn (setq lg (cons 1 lg)) nil) (progn (setq lg (cons 2 lg)) nil) (progn (setq lg (cons 3 lg)) nil))");
  ExpectPrinted(in, row, "lg", "(3 2 1)");
  Run(in, "(setq lg nil)");
  ExpectT(in, row, "(or (progn (setq lg (cons 1 lg)) nil) (progn (setq lg (cons 2 lg)) 9) (progn (setq lg (cons 3 lg)) 8))");
  ExpectPrinted(in, row, "lg", "(2 1)");
}

// D8-AUTOCAD-LISP-0200: "the special form (if testexpr thenexpr [elseexpr]) that evaluates only the then branch when the test is non-nil, otherwise only
// the else branch, and returns that value, or nil when the test is nil and no else branch is given."
// Clauses: non-nil test -> then value; nil test -> else value; nil test without else -> nil; the unused branch is never evaluated (counted by side effects);
// 0, "" and a list holding nil are non-nil tests; the test is evaluated exactly once; the value of the chosen branch is returned even if it is nil; a
// missing then branch, and more than three arguments, are refused.
// Oracle (definition): (if (= 1 3) "YES!!" "no.") is "no."; (if (= 2 (+ 1 1)) "YES!!") is "YES!!"; (if (= 2 (+ 3 4)) "YES!!") is nil; counters tc and ec
// count how often the then and else branches ran: a true test leaves (tc ec) = (1 0), a following false test makes it (1 1).
D8_EXTRA_TEST(Sq12ScriptLisp0200If) {
  Interp in;
  const char* row = "LISP-0200 if";
  ExpectStr(in, row, "(if (= 1 3) \"YES!!\" \"no.\")", "no.");
  ExpectStr(in, row, "(if (= 2 (+ 1 1)) \"YES!!\")", "YES!!");
  ExpectNil(in, row, "(if (= 2 (+ 3 4)) \"YES!!\")");
  ExpectStr(in, row, "(if (= 2 2) \"then\" \"else\")", "then");
  ExpectInt(in, row, "(if T 1 2)", 1);
  ExpectInt(in, row, "(if nil 1 2)", 2);
  ExpectInt(in, row, "(if '() 1 2)", 2);
  ExpectInt(in, row, "(if 0 1 2)", 1);
  ExpectInt(in, row, "(if \"\" 1 2)", 1);
  ExpectInt(in, row, "(if '(nil) 1 2)", 1);
  ExpectInt(in, row, "(if 0.0 1 2)", 1);
  ExpectNil(in, row, "(if T nil 5)");
  ExpectNil(in, row, "(if nil 5 nil)");
  ExpectNil(in, row, "(if nil 5)");
  ExpectReal(in, row, "(if T 2.5 7)", 2.5, 0);
  Run(in, "(setq tc 0 ec 0)");
  ExpectInt(in, row, "(if T (setq tc (1+ tc)) (setq ec (1+ ec)))", 1);
  ExpectPrinted(in, row, "(list tc ec)", "(1 0)");
  ExpectInt(in, row, "(if nil (setq tc (1+ tc)) (setq ec (1+ ec)))", 1);
  ExpectPrinted(in, row, "(list tc ec)", "(1 1)");
  ExpectNil(in, row, "(if nil (setq tc (1+ tc)))");
  ExpectPrinted(in, row, "(list tc ec)", "(1 1)");
  Run(in, "(setq cnt 0)");
  ExpectInt(in, row, "(if (setq cnt (1+ cnt)) 10 20)", 10);
  ExpectInt(in, row, "cnt", 1);
  ExpectInt(in, row, "(if (if nil T) 1 2)", 2);
  ExpectInt(in, row, "(if (if T T) 1 2)", 1);
  ExpectError(in, row, "(if)");
  ExpectError(in, row, "(if T)");
  ExpectError(in, row, "(if T 1 2 3)");
  ExpectInt(in, row, "(if T 4 5)", 4);
}

// D8-AUTOCAD-LISP-0272: "setq, which assigns each unevaluated symbol the value of its evaluated expression, pairwise and in order, and returns the last
// value assigned."
// Clauses: the symbol is not evaluated and the expression is; the value assigned is returned; with several pairs the last value is returned and earlier
// pairs are visible to later expressions; reassignment replaces the value (also with a different type); assigning nil leaves the symbol nil; each
// expression is evaluated once; symbols are case-insensitive; a non-symbol target and a missing value are refused.
// Oracle (definition): (setq a 5 b (+ a 1)) returns 6 with a = 5 and b = 6; (setq p 1 q (+ p 1) r (+ q 1)) gives r = 3 and returns 3.
D8_EXTRA_TEST(Sq12ScriptLisp0272Setq) {
  Interp in;
  const char* row = "LISP-0272 setq";
  ExpectInt(in, row, "(setq a 5 b (+ a 1))", 6);
  ExpectInt(in, row, "a", 5);
  ExpectInt(in, row, "b", 6);
  ExpectInt(in, row, "(setq p 1 q (+ p 1) r (+ q 1))", 3);
  ExpectPrinted(in, row, "(list p q r)", "(1 2 3)");
  ExpectInt(in, row, "(setq x 1 y 2 z 3)", 3);
  ExpectPrinted(in, row, "(list x y z)", "(1 2 3)");
  ExpectStr(in, row, "(setq s \"text\")", "text");
  ExpectStr(in, row, "s", "text");
  ExpectPrinted(in, row, "(setq l '(1 2))", "(1 2)");
  ExpectReal(in, row, "(setq w 2.5)", 2.5, 0);
  // reassignment replaces the value and may change its type
  ExpectInt(in, row, "(setq a 100)", 100);
  ExpectInt(in, row, "a", 100);
  ExpectStr(in, row, "(setq a \"now a string\")", "now a string");
  ExpectStr(in, row, "a", "now a string");
  // the symbol is not evaluated: assigning to c (which holds the symbol A) changes c, not a
  Run(in, "(setq c 'a)");
  ExpectInt(in, row, "(setq c 7)", 7);
  ExpectStr(in, row, "a", "now a string");
  // nil
  ExpectNil(in, row, "(setq n nil)");
  ExpectNil(in, row, "n");
  ExpectNil(in, row, "(setq n 1 m nil)");
  ExpectInt(in, row, "n", 1);
  // the expression runs once
  Run(in, "(setq cnt 0)");
  ExpectInt(in, row, "(setq v (setq cnt (1+ cnt)))", 1);
  ExpectInt(in, row, "cnt", 1);
  // a pair is evaluated fully before the next: swap through a temporary
  Run(in, "(setq u 1 t2 2)");
  ExpectInt(in, row, "(setq u t2 t2 (+ u 10))", 12);
  ExpectPrinted(in, row, "(list u t2)", "(2 12)");
  // case-insensitive symbol names
  ExpectInt(in, row, "(setq FooBar 9)", 9);
  ExpectInt(in, row, "foobar", 9);
  // refusals
  ExpectErrorHas(in, row, "(setq 5 1)", "5");
  ExpectErrorHas(in, row, "(setq \"abc\" 1)", "\"abc\"");   // the offending target is shown as written
  ExpectError(in, row, "(setq \"a\" 1)");
  ExpectError(in, row, "(setq '(a) 1)");
  ExpectError(in, row, "(setq a)");
  ExpectError(in, row, "(setq a 1 b)");
  ExpectError(in, row, "(setq)");
  ExpectInt(in, row, "(setq k 3)", 3);
}

std::string TempFileName() {
  return (std::filesystem::temp_directory_path() / ("d8_sq12_type_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".txt")).string();
}

// D8-AUTOCAD-LISP-0303: "type, which returns a symbol naming the data type of a value (such as INT, REAL, STR, LIST, SYM, PICKSET, FILE, SUBR, USUBR or
// VLA-OBJECT) and nil for items evaluating to nil."
// Clauses: INT for integers, REAL for reals, STR for strings (also ""), LIST for non-empty lists (and dotted pairs), SYM for a quoted symbol and for T,
// nil for nil and the empty list, PICKSET for a selection set, FILE for an open file descriptor, SUBR for a built-in function (evaluated by name),
// USUBR for a function the program defined with defun, VLA-OBJECT for an automation object, the error-object type of vl-catch-all-apply; the argument
// is evaluated (a variable gives the type of its value); a wrong argument count is refused.
// Oracle (definition of the type names): 1 is INT, 1.5 REAL, "a" STR, '(1) LIST, 'a SYM, nil nil, (ssadd) an empty PICKSET, an opened file FILE, + SUBR,
// a defun'd function USUBR, the application object VLA-OBJECT.
D8_EXTRA_TEST(Sq12ScriptLisp0303Type) {
  Interp in;
  const char* row = "LISP-0303 type";
  ExpectPrinted(in, row, "(type 1)", "INT");
  ExpectPrinted(in, row, "(type -1)", "INT");
  ExpectPrinted(in, row, "(type 0)", "INT");
  ExpectPrinted(in, row, "(type 1.5)", "REAL");
  ExpectPrinted(in, row, "(type 0.0)", "REAL");
  ExpectPrinted(in, row, "(type (/ 1.0 4))", "REAL");
  ExpectPrinted(in, row, "(type (/ 4 2))", "INT");
  ExpectPrinted(in, row, "(type \"a\")", "STR");
  ExpectPrinted(in, row, "(type \"\")", "STR");
  ExpectPrinted(in, row, "(type '(1))", "LIST");
  ExpectPrinted(in, row, "(type '(1 2 3))", "LIST");
  ExpectPrinted(in, row, "(type '((1) 2))", "LIST");
  ExpectPrinted(in, row, "(type '(a . b))", "LIST");
  ExpectPrinted(in, row, "(type (list 1 2))", "LIST");
  ExpectPrinted(in, row, "(type 'a)", "SYM");
  ExpectPrinted(in, row, "(type T)", "SYM");
  ExpectNil(in, row, "(type nil)");
  ExpectNil(in, row, "(type '())");
  ExpectNil(in, row, "(type (cdr '(1)))");
  ExpectPrinted(in, row, "(type (ssadd))", "PICKSET");
  ExpectPrinted(in, row, "(type +)", "SUBR");
  ExpectPrinted(in, row, "(type car)", "SUBR");
  ExpectPrinted(in, row, "(type (vlax-get-acad-object))", "VLA-OBJECT");
  Run(in, "(defun d8sq12fn (x) x)");
  ExpectPrinted(in, row, "(type d8sq12fn)", "USUBR");
  ExpectPrinted(in, row, "(type 'd8sq12fn)", "SYM");
  ExpectPrinted(in, row, "(type (vl-catch-all-apply '/ '(1 0)))", "VL-CATCH-ALL-APPLY-ERROR");
  // the argument is evaluated
  Run(in, "(setq vi 3 vr 3.5 vs \"s\" vl '(1) vn nil)");
  ExpectPrinted(in, row, "(type vi)", "INT");
  ExpectPrinted(in, row, "(type vr)", "REAL");
  ExpectPrinted(in, row, "(type vs)", "STR");
  ExpectPrinted(in, row, "(type vl)", "LIST");
  ExpectNil(in, row, "(type vn)");
  ExpectNil(in, row, "(type undefinedsymbolxyz)");
  // an open file
  const std::string path = TempFileName();
  std::string lit = "\"";
  for (char ch : path) { if (ch == '\\' || ch == '"') lit += '\\'; lit += ch; }
  lit += "\"";
  ExpectPrinted(in, row, "(type (setq fh (open " + lit + " \"w\")))", "FILE");
  Run(in, "(close fh)");
  std::remove(path.c_str());
  ExpectError(in, row, "(type)");
  ExpectError(in, row, "(type 1 2)");
  ExpectPrinted(in, row, "(type 1)", "INT");
}

// D8-AUTOCAD-LISP-0129: "(boundp sym), returning T only when the symbol has a non-nil value bound, returning nil for nil-bound symbols, and creating an
// undefined symbol bound to nil as a side effect."
// Clauses: T for a symbol with a non-nil value (a number, 0, a string, a list, a defined function, a built-in function name); nil for a symbol holding
// nil, nil for the empty list value, nil for a symbol never used; asking about a never-used symbol creates it (it then shows in the symbol table, which
// atoms-family reports, while an untouched one does not); a symbol set back to nil is unbound again; case-insensitive; a non-symbol argument and a wrong
// argument count are refused.
// Oracle (definition): after (setq a 2 b nil) (boundp 'a) is T and (boundp 'b) is nil; atoms-family given the string "zzq" answers nil (not in the table)
// before (boundp 'zzq) and the symbol ZZQ after it, while "zzq2" stays nil.
D8_EXTRA_TEST(Sq12ScriptLisp0129Boundp) {
  Interp in;
  const char* row = "LISP-0129 boundp";
  Run(in, "(setq a 2 b nil)");
  ExpectT(in, row, "(boundp 'a)");
  ExpectNil(in, row, "(boundp 'b)");
  ExpectPrinted(in, row, "(atoms-family 0 '(\"zzq\"))", "(nil)");   // never used: not in the table yet
  ExpectNil(in, row, "(boundp 'zzq)");
  ExpectPrinted(in, row, "(atoms-family 0 '(\"zzq\"))", "(ZZQ)");
  ExpectPrinted(in, row, "(atoms-family 0 '(\"zzq2\"))", "(nil)");
  ExpectNil(in, row, "(boundp 'zzq)");   // still bound to nil
  Run(in, "(setq z0 0 zs \"\" zl '(1) zn '() zf 1.5)");
  ExpectT(in, row, "(boundp 'z0)");
  ExpectT(in, row, "(boundp 'zs)");
  ExpectT(in, row, "(boundp 'zl)");
  ExpectNil(in, row, "(boundp 'zn)");
  ExpectT(in, row, "(boundp 'zf)");
  ExpectT(in, row, "(boundp 'A)");   // case-insensitive
  Run(in, "(defun d8sq12bf (x) x)");
  ExpectT(in, row, "(boundp 'd8sq12bf)");
  ExpectT(in, row, "(boundp 'car)");
  ExpectT(in, row, "(boundp 'pi)");
  Run(in, "(setq a nil)");
  ExpectNil(in, row, "(boundp 'a)");
  Run(in, "(setq a 1)");
  ExpectT(in, row, "(boundp 'a)");
  ExpectErrorHas(in, row, "(boundp 5)", "5 in boundp");
  ExpectErrorHas(in, row, "(boundp \"abc\")", "\"abc\" in boundp");
  ExpectError(in, row, "(boundp \"a\")");
  ExpectError(in, row, "(boundp)");
  ExpectError(in, row, "(boundp 'a 'b)");
  ExpectT(in, row, "(boundp 'a)");
}

// D8-AUTOCAD-LISP-0225: "(list [expr ...]) that evaluates its arguments and returns them as a new list of any mix of types, returning nil when called with
// none, and quote must give the equivalent literal list."
// Clauses: the arguments are evaluated and kept in order; mixed types and nested lists are kept; no argument gives nil; one argument gives a one-element
// list (also (list nil) is a one-element list holding nil); the quoted literal prints and types the same as the built list; each call builds a separate
// list.
// Oracle (definition): (list 'a '(b c) 'd) is (A (B C) D); (list 3.9 6.7) is the list 3.9 6.7 (equal to '(3.9 6.7)); (list) is nil; with x = 5 the call
// (list x (+ x 1) "s" 2.5) is (5 6 "s" 2.5).
D8_EXTRA_TEST(Sq12ScriptLisp0225List) {
  Interp in;
  const char* row = "LISP-0225 list";
  ExpectPrinted(in, row, "(list 'a '(b c) 'd)", "(A (B C) D)");
  ExpectPrinted(in, row, "(list 3.9 6.7)", "(3.9 6.7)");
  ExpectPrinted(in, row, "'(3.9 6.7)", "(3.9 6.7)");
  ExpectNil(in, row, "(list)");
  ExpectPrinted(in, row, "(list nil)", "(nil)");
  ExpectPrinted(in, row, "(list 1)", "(1)");
  ExpectInt(in, row, "(length (list nil nil))", 2);
  ExpectInt(in, row, "(length (list 1 2 3 4 5))", 5);
  ExpectInt(in, row, "(length (list))", 0);
  Run(in, "(setq x 5)");
  ExpectPrinted(in, row, "(list x (+ x 1) \"s\" 2.5)", "(5 6 \"s\" 2.5)");
  ExpectPrinted(in, row, "(list (list 1 2) (list))", "((1 2) nil)");
  ExpectPrinted(in, row, "(list 'x x)", "(X 5)");
  ExpectPrinted(in, row, "(list 3 2 1)", "(3 2 1)");
  ExpectPrinted(in, row, "(list T nil)", "(T nil)");
  ExpectPrinted(in, row, "(list (list (list 1)))", "(((1)))");
  // element types survive
  ExpectPrinted(in, row, "(mapcar 'type (list 1 2.5 \"s\" 'q '(1)))", "(INT REAL STR SYM LIST)");
  // quote gives the equivalent literal
  ExpectPrinted(in, row, "(quote (a b))", "(A B)");
  ExpectPrinted(in, row, "(list 'a 'b)", "(A B)");
  ExpectT(in, row, "(equal (list 1 2 3) '(1 2 3))");
  ExpectNil(in, row, "(equal (list 1 2 3) '(1 2 4))");
  // a list built twice is two separate lists
  ExpectNil(in, row, "(eq (list 1 2) (list 1 2))");
  // the arguments are evaluated in order
  Run(in, "(setq lg nil)");
  ExpectPrinted(in, row, "(list (progn (setq lg (cons 'a lg)) 1) (progn (setq lg (cons 'b lg)) 2))", "(1 2)");
  ExpectPrinted(in, row, "lg", "(B A)");
  // lists built by list pass through the list helpers unchanged in content: length, reverse and equal (with its optional tolerance) on them
  ExpectInt(in, row, "(length (list 1 2 3))", 3);
  ExpectInt(in, row, "(length (list))", 0);
  ExpectPrinted(in, row, "(reverse (list 1 \"b\" 'c))", "(C \"b\" 1)");
  ExpectT(in, row, "(equal (list 1 2) '(1 2))");
  ExpectNil(in, row, "(equal (list 1 2) '(2 1))");
  ExpectT(in, row, "(equal 1.0 1.4 0.5)");
  ExpectNil(in, row, "(equal 1.0 1.6 0.5)");
  ExpectErrorHas(in, row, "(length)", "too few arguments");
  ExpectErrorHas(in, row, "(length '(1) '(2))", "too many arguments");
  ExpectErrorHas(in, row, "(reverse)", "too few arguments");
  ExpectErrorHas(in, row, "(reverse '(1) '(2))", "too many arguments");
  ExpectErrorHas(in, row, "(equal 1)", "too few arguments");
  ExpectErrorHas(in, row, "(equal 1 2 3 4)", "too many arguments");
}

// D8-AUTOCAD-LISP-0139: "cons, taking a new first element and a list or atom, which puts that element at the front of a list or, if the second argument is
// an atom, constructs a dotted pair."
// Clauses: element then list gives the list with the element in front (also when the element is a list or nil, and when the list is nil: a one-element
// list); an atom second argument (number, string, symbol) gives a dotted pair whose car is the first and whose cdr is the second; the original list is
// not changed; wrong argument counts are refused.
// Oracle (definition): (cons 'a '(b c d)) is (A B C D); (cons '(a) '(b c d)) is ((A) B C D); (cons 'a 2) is the dotted pair (A . 2).
D8_EXTRA_TEST(Sq12ScriptLisp0139Cons) {
  Interp in;
  const char* row = "LISP-0139 cons";
  ExpectPrinted(in, row, "(cons 'a '(b c d))", "(A B C D)");
  ExpectPrinted(in, row, "(cons '(a) '(b c d))", "((A) B C D)");
  ExpectPrinted(in, row, "(cons 'a 2)", "(A . 2)");
  ExpectPrinted(in, row, "(cons 'a nil)", "(A)");
  ExpectPrinted(in, row, "(cons 1 '())", "(1)");
  ExpectPrinted(in, row, "(cons nil '(1))", "(nil 1)");
  ExpectPrinted(in, row, "(cons nil nil)", "(nil)");
  ExpectPrinted(in, row, "(cons 0 '(1 2))", "(0 1 2)");
  ExpectPrinted(in, row, "(cons 1 (cons 2 nil))", "(1 2)");
  ExpectPrinted(in, row, "(cons '(1 2) '((3)))", "((1 2) (3))");
  ExpectPrinted(in, row, "(cons 1 \"s\")", "(1 . \"s\")");
  ExpectPrinted(in, row, "(cons \"a\" 2.5)", "(\"a\" . 2.5)");
  ExpectPrinted(in, row, "(cons 'k 'v)", "(K . V)");
  // the pair is taken apart again
  ExpectPrinted(in, row, "(car (cons 'a 2))", "A");
  ExpectInt(in, row, "(cdr (cons 'a 2))", 2);
  ExpectPrinted(in, row, "(cdr (cons 'x '(y z)))", "(Y Z)");
  ExpectInt(in, row, "(length (cons 1 '(2 3)))", 3);
  ExpectInt(in, row, "(length (cons 1 nil))", 1);
  // the original is untouched
  Run(in, "(setq l '(b c))");
  ExpectPrinted(in, row, "(cons 'a l)", "(A B C)");
  ExpectPrinted(in, row, "l", "(B C)");
  // a dotted pair as the new first element is an ordinary head; a dotted pair as the tail cannot be represented and is refused (a deliberate limit, not a clause)
  ExpectPrinted(in, row, "(cons '(1 . 2) '(3))", "((1 . 2) 3)");
  ExpectPrinted(in, row, "(cons '(1 . 2) nil)", "((1 . 2))");
  ExpectPrinted(in, row, "(cons '(1 . 2) 5)", "((1 . 2) . 5)");
  ExpectErrorHas(in, row, "(cons 1 '(2 . 3))", "dotted pair");
  ExpectErrorHas(in, row, "(cons 1)", "too few arguments");
  ExpectErrorHas(in, row, "(cons)", "too few arguments");
  ExpectErrorHas(in, row, "(cons 1 2 3)", "too many arguments");
  ExpectPrinted(in, row, "(cons 1 '(2))", "(1 2)");
}

// D8-AUTOCAD-LISP-0131: "(cadr list), returning the second list element (typically the Y of a point) or nil when the list is empty or has one element."
// Clauses: the second element of lists of 2, 3 and more elements (a real stays real); a nested second element is returned whole; nil for nil, for a
// one-element list and when the second element itself is nil; a non-list is refused; a wrong argument count is refused.
// Oracle (definition): cadr is the car of the cdr: (cadr '(5.25 1.0)) is 1.0, (cadr '(5.25 1.0 3.0)) is 1.0, (cadr '(4.0)) is nil.
D8_EXTRA_TEST(Sq12ScriptLisp0131Cadr) {
  Interp in;
  const char* row = "LISP-0131 cadr";
  ExpectReal(in, row, "(cadr '(5.25 1.0))", 1.0, 0);
  ExpectReal(in, row, "(cadr '(5.25 1.0 3.0))", 1.0, 0);
  ExpectNil(in, row, "(cadr '(4.0))");
  ExpectNil(in, row, "(cadr nil)");
  ExpectNil(in, row, "(cadr '())");
  ExpectInt(in, row, "(cadr '(1 2 3 4))", 2);
  ExpectPrinted(in, row, "(cadr '(1 (2 3) 4))", "(2 3)");
  ExpectPrinted(in, row, "(cadr '(a b))", "B");
  ExpectStr(in, row, "(cadr '(\"x\" \"y\"))", "y");
  ExpectNil(in, row, "(cadr '(1 nil 3))");
  ExpectInt(in, row, "(cadr (list 10 20))", 20);
  ExpectReal(in, row, "(cadr '(1.5 -2.5 0.0))", -2.5, 0);
  ExpectError(in, row, "(cadr 5)");
  ExpectError(in, row, "(cadr \"ab\")");
  ExpectError(in, row, "(cadr 'a)");
  ExpectError(in, row, "(cadr)");
  ExpectError(in, row, "(cadr '(1 2) '(3 4))");
  ExpectInt(in, row, "(cadr '(7 8))", 8);
}

// D8-AUTOCAD-LISP-0130: "(caddr list), returning the third list element (typically the Z of a point) or nil if the list has fewer than three elements."
// Clauses: the third element of lists of 3 and more elements (a real stays real); a nested third element is returned whole; nil for nil, for one- and
// two-element lists and when the third element is nil; a non-list is refused; a wrong argument count is refused.
// Oracle (definition): caddr is the car of the cdr of the cdr: (caddr '(5.25 1.0 3.0)) is 3.0, (caddr '(5.25 1.0)) is nil, (caddr '(1 2 3 4)) is 3.
D8_EXTRA_TEST(Sq12ScriptLisp0130Caddr) {
  Interp in;
  const char* row = "LISP-0130 caddr";
  ExpectReal(in, row, "(caddr '(5.25 1.0 3.0))", 3.0, 0);
  ExpectNil(in, row, "(caddr '(5.25 1.0))");
  ExpectNil(in, row, "(caddr '(1))");
  ExpectNil(in, row, "(caddr nil)");
  ExpectInt(in, row, "(caddr '(1 2 3 4))", 3);
  ExpectPrinted(in, row, "(caddr '(a b (c d)))", "(C D)");
  ExpectPrinted(in, row, "(caddr '(a b c))", "C");
  ExpectNil(in, row, "(caddr '(1 2 nil 4))");
  ExpectStr(in, row, "(caddr '(\"x\" \"y\" \"z\"))", "z");
  ExpectReal(in, row, "(caddr (list 1.0 2.0 -7.5))", -7.5, 0);
  ExpectError(in, row, "(caddr 5)");
  ExpectError(in, row, "(caddr \"abc\")");
  ExpectError(in, row, "(caddr 'a)");
  ExpectError(in, row, "(caddr)");
  ExpectError(in, row, "(caddr '(1 2 3) '(4 5 6))");
  ExpectInt(in, row, "(caddr '(7 8 9))", 9);
}

// D8-AUTOCAD-LISP-0133: "(cdr list), returning the list minus its first element, nil for an empty list, and the bare second value (not a one-item list)
// when given a dotted pair."
// Clauses: the tail of a list of 2, 3, 4 elements; nil for a one-element list, for nil and for the empty list; nested first elements are dropped whole;
// a dotted pair gives its bare second value (symbol, string, number); a non-list is refused; a wrong argument count is refused.
// Oracle (definition): (cdr '(a b c)) is (B C), (cdr '()) is nil, (cdr '(a . b)) is B, (cdr '(1 . "Text")) is "Text".
D8_EXTRA_TEST(Sq12ScriptLisp0133Cdr) {
  Interp in;
  const char* row = "LISP-0133 cdr";
  ExpectPrinted(in, row, "(cdr '(a b c))", "(B C)");
  ExpectNil(in, row, "(cdr '())");
  ExpectNil(in, row, "(cdr nil)");
  ExpectPrinted(in, row, "(cdr '(a . b))", "B");
  ExpectStr(in, row, "(cdr '(1 . \"Text\"))", "Text");
  ExpectInt(in, row, "(cdr '(1 . 2))", 2);
  ExpectNil(in, row, "(cdr '(a))");
  ExpectPrinted(in, row, "(cdr '(1 2))", "(2)");
  ExpectPrinted(in, row, "(cdr '(1 2 3 4))", "(2 3 4)");
  ExpectPrinted(in, row, "(cdr '((1 2) 3))", "(3)");
  ExpectPrinted(in, row, "(cdr '(1 (2 3)))", "((2 3))");
  ExpectPrinted(in, row, "(cdr '(nil 5))", "(5)");
  ExpectPrinted(in, row, "(cdr (list 1 2 3))", "(2 3)");
  ExpectPrinted(in, row, "(cdr (cdr '(1 2 3)))", "(3)");
  ExpectNil(in, row, "(cdr (cdr '(1 2)))");
  Run(in, "(setq l '(1 2 3))");
  ExpectPrinted(in, row, "(cdr l)", "(2 3)");
  ExpectPrinted(in, row, "l", "(1 2 3)");
  ExpectError(in, row, "(cdr 5)");
  ExpectError(in, row, "(cdr \"ab\")");
  ExpectError(in, row, "(cdr 'a)");
  ExpectError(in, row, "(cdr)");
  ExpectError(in, row, "(cdr '(1) '(2))");
  ExpectPrinted(in, row, "(cdr '(1 2))", "(2)");
}

// D8-AUTOCAD-LISP-0165: "(eval expr), evaluating an AutoLISP expression and returning its result, so that evaluating a symbol that names another symbol
// yields the second symbol's value."
// Clauses: an atom evaluates to itself (a real stays real, a string, an integer); an already evaluated argument is evaluated once more: a symbol gives the
// variable's value, a quoted form gives that form's result, a constructed list is run as code; side effects of the evaluated form happen; the double
// indirection (a variable holding the symbol of another variable) reaches the second value; an undefined symbol gives nil; a wrong argument count is
// refused.
// Oracle (definition): after (setq a 123 b 'a): (eval 4.0) is 4.0, (eval (abs -10)) is 10, (eval b) is 123, (eval 'a) is 123, (eval '(+ 1 2)) is 3,
// (eval (list '+ 1 2 3)) is 6, (eval (read "(* 2 21)")) is 42.
D8_EXTRA_TEST(Sq12ScriptLisp0165Eval) {
  Interp in;
  const char* row = "LISP-0165 eval";
  Run(in, "(setq a 123 b 'a)");
  ExpectReal(in, row, "(eval 4.0)", 4.0, 0);
  ExpectInt(in, row, "(eval (abs -10))", 10);
  ExpectInt(in, row, "(eval b)", 123);
  ExpectInt(in, row, "(eval 'a)", 123);
  ExpectInt(in, row, "(eval a)", 123);
  ExpectPrinted(in, row, "b", "A");
  ExpectInt(in, row, "(eval '(+ 1 2))", 3);
  ExpectInt(in, row, "(eval (list '+ 1 2 3))", 6);
  ExpectInt(in, row, "(eval (read \"(* 2 21)\"))", 42);
  ExpectStr(in, row, "(eval \"s\")", "s");
  ExpectInt(in, row, "(eval 7)", 7);
  ExpectNil(in, row, "(eval nil)");
  ExpectNil(in, row, "(eval 'undefinedsymbolxyz)");
  ExpectPrinted(in, row, "(eval ''x)", "X");
  ExpectPrinted(in, row, "(eval '(list 1 2))", "(1 2)");
  ExpectInt(in, row, "(eval '(setq z 9))", 9);
  ExpectInt(in, row, "z", 9);
  ExpectInt(in, row, "(eval (list 'setq 'y '(+ z 1)))", 10);
  ExpectInt(in, row, "y", 10);
  ExpectInt(in, row, "(eval '(if (> a 100) 1 2))", 1);
  ExpectError(in, row, "(eval)");
  ExpectError(in, row, "(eval 1 2)");
  ExpectError(in, row, "(eval '(nosuchfunctionxyz 1))");
  ExpectInt(in, row, "(eval 5)", 5);
}

// D8-AUTOCAD-LISP-0207: "(lambda arguments expr ...) to create an anonymous function that yields whatever its final expression evaluates to and can be
// passed to apply and mapcar, with the body able to update variables from the enclosing scope."
// Clauses: the parameters are bound to the arguments; the value is that of the last body expression (earlier ones run for effect); it can be applied
// with apply, mapcar (one and two lists), called in function position, and given as (function (lambda ...)); the body updates a variable of the enclosing
// scope; parameters and the names after / are local to the call (an outer variable of the same name is untouched afterwards); a parameter list that is
// not a list is refused.
// Oracle (definition): (apply '(lambda (x y z) (* x (- y z))) '(5 20 14)) is 5*(20-14) = 30; mapcar of a counting lambda over (1 2 -3 5.5) returns
// (10 20 -30 55.0) and leaves the counter at 4; running totals of (1 2 3) are (1 3 6) with total 6; ((lambda (x) (* x 2)) 21) is 42.
D8_EXTRA_TEST(Sq12ScriptLisp0207Lambda) {
  Interp in;
  const char* row = "LISP-0207 lambda";
  ExpectInt(in, row, "(apply '(lambda (x y z) (* x (- y z))) '(5 20 14))", 30);
  Run(in, "(setq counter 0)");
  ExpectPrinted(in, row, "(mapcar '(lambda (v) (setq counter (1+ counter)) (* 10 v)) '(1 2 -3 5.5))", "(10 20 -30 55.0)");
  ExpectInt(in, row, "counter", 4);
  Run(in, "(setq total 0)");
  ExpectPrinted(in, row, "(mapcar '(lambda (v) (setq total (+ total v))) '(1 2 3))", "(1 3 6)");
  ExpectInt(in, row, "total", 6);
  ExpectInt(in, row, "((lambda (x) (* x 2)) 21)", 42);
  ExpectInt(in, row, "((lambda () 7))", 7);
  ExpectPrinted(in, row, "(mapcar (function (lambda (x) (* x x))) '(1 2 3))", "(1 4 9)");
  ExpectPrinted(in, row, "(mapcar '(lambda (x y) (list y x)) '(1 2) '(a b))", "((A 1) (B 2))");
  // the value is the last expression
  ExpectInt(in, row, "((lambda (x) (setq side x) (+ x 1) (* x 3)) 4)", 12);
  ExpectInt(in, row, "side", 4);
  ExpectNil(in, row, "((lambda (x) x nil) 5)");
  ExpectNil(in, row, "((lambda (x) (if nil x)) 5)");
  // parameters and / locals are local to the call
  Run(in, "(setq x 100 tmp 'outer)");
  ExpectInt(in, row, "((lambda (x) (+ x 1)) 5)", 6);
  ExpectInt(in, row, "x", 100);
  ExpectInt(in, row, "((lambda (a / tmp) (setq tmp (* a 2)) (+ tmp 1)) 5)", 11);
  ExpectPrinted(in, row, "tmp", "OUTER");
  // an update of a non-parameter stays after the call
  Run(in, "(setq acc nil)");
  Run(in, "(foreach e '(1 2 3) ((lambda (v) (setq acc (cons v acc))) e))");
  ExpectPrinted(in, row, "acc", "(3 2 1)");
  // a lambda bound to a name through defun-less setq of a quoted form
  Run(in, "(setq f '(lambda (n) (* n n n)))");
  ExpectInt(in, row, "(apply f '(3))", 27);
  ExpectPrinted(in, row, "(mapcar f '(1 2))", "(1 8)");
  ExpectError(in, row, "(apply '(lambda 5 x) '(1))");
  ExpectError(in, row, "(lambda)");
  ExpectErrorHas(in, row, "(lambda 5 1)", "parameter list");
  ExpectErrorHas(in, row, "(lambda \"x\" 1)", "parameter list");
  ExpectErrorHas(in, row, "(lambda)", "parameter list");
  ExpectInt(in, row, "(apply '(lambda (q) q) '(9))", 9);
  // arity: fewer arguments than parameters leave the missing ones nil, more arguments than parameters are refused
  ExpectPrinted(in, row, "((lambda (a b) (list a b)) 1)", "(1 nil)");
  ExpectPrinted(in, row, "((lambda (a b) (list a b)))", "(nil nil)");
  ExpectPrinted(in, row, "((lambda (a b) (list a b)) 1 2)", "(1 2)");
  ExpectErrorHas(in, row, "((lambda (a) a) 1 2)", "too many arguments");
  ExpectErrorHas(in, row, "((lambda () 1) 5)", "too many arguments");
  ExpectErrorHas(in, row, "(apply '(lambda (a) a) '(1 2))", "too many arguments");
  // names after the slash are locals, not parameters: they take no argument
  ExpectErrorHas(in, row, "((lambda (a / tmp) a) 1 2)", "too many arguments");
  ExpectInt(in, row, "((lambda (a / tmp) (setq tmp 3) (+ a tmp)) 1)", 4);
}

// D8-AUTOCAD-LISP-0115: "apply, calling a function given as a quoted symbol or lambda expression with the elements of a list as its arguments and
// returning that function's result."
// Clauses: a quoted built-in name, a user-defined function name, a lambda and a (function ...) form all work; the elements of the list become the
// arguments in order ((apply '- '(10 3)) is 7, not -7); an empty list calls with no arguments; the result of the function is returned unchanged
// (type and value); a non-list argument list, an undefined function, a non-function and a wrong argument count are refused.
// Oracle (definition of apply): (apply '+ '(1 2 3)) is 6; (apply 'strcat '("a" "b" "c")) is "abc"; (apply '- '(10 3 2)) is 5; (apply '+ nil) is the
// no-argument sum 0; (apply 'max '(3 9 4)) is 9; (apply '* '(2 2.5)) is 5.0; a defun'd square called on (4) gives 16; (apply 'list '(1 2)) is (1 2).
D8_EXTRA_TEST(Sq12ScriptLisp0115Apply) {
  Interp in;
  const char* row = "LISP-0115 apply";
  ExpectInt(in, row, "(apply '+ '(1 2 3))", 6);
  ExpectStr(in, row, "(apply 'strcat '(\"a\" \"b\" \"c\"))", "abc");
  ExpectInt(in, row, "(apply '- '(10 3))", 7);
  ExpectInt(in, row, "(apply '- '(10 3 2))", 5);
  ExpectInt(in, row, "(apply '+ nil)", 0);
  ExpectInt(in, row, "(apply '+ '())", 0);
  ExpectInt(in, row, "(apply 'max '(3 9 4))", 9);
  ExpectReal(in, row, "(apply '* '(2 2.5))", 5.0, 0);
  ExpectPrinted(in, row, "(apply 'list '(1 2))", "(1 2)");
  ExpectPrinted(in, row, "(apply 'list nil)", "nil");
  ExpectInt(in, row, "(apply 'length '((1 2 3)))", 3);
  ExpectInt(in, row, "(apply (function +) '(1 2))", 3);
  ExpectInt(in, row, "(apply '(lambda (a b) (- a b)) '(10 4))", 6);
  ExpectInt(in, row, "(apply '(lambda () 5) nil)", 5);
  Run(in, "(defun d8sq12sq (x) (* x x))");
  ExpectInt(in, row, "(apply 'd8sq12sq '(4))", 16);
  Run(in, "(setq lst '(1 2 3) fn '+)");
  ExpectInt(in, row, "(apply fn lst)", 6);
  ExpectInt(in, row, "(apply 'car '((7 8)))", 7);
  ExpectNil(in, row, "(apply 'car '(nil))");
  // refusals
  ExpectError(in, row, "(apply '+ 5)");
  ExpectError(in, row, "(apply '+ \"a\")");
  ExpectError(in, row, "(apply 'nosuchfunctionxyz '(1))");
  ExpectError(in, row, "(apply 5 '(1))");
  ExpectError(in, row, "(apply \"+\" '(1 2))");
  ExpectError(in, row, "(apply '+)");
  ExpectError(in, row, "(apply)");
  ExpectError(in, row, "(apply '+ '(1) '(2))");
  ExpectError(in, row, "(apply '+ '(1 \"a\"))");
  ExpectInt(in, row, "(apply '+ '(2 2))", 4);
}

// D8-AUTOCAD-LISP-0163: "(eq expr1 expr2), returning T only when both arguments are the very same object, so equal-valued but separately created lists
// compare as not eq."
// Clauses: a list compared with itself or with another variable holding the same list is eq; two separately created lists with equal contents are not eq
// (quoted literals written twice, two calls of list); a list and a modified copy (consed on) are not eq; symbols are eq when they are the same symbol;
// nil is eq nil; different atoms are not eq (symbol against string, integer against real, two different integers); a wrong argument count is refused.
// Oracle (definition of identity): after (setq f1 '(a b c) f2 '(a b c) f3 f2): (eq f1 f3) is nil, (eq f3 f2) is T; (eq 'a 'a) is T; (eq 'a 'b) is nil;
// (eq 1 1.0) is nil (different object types); after (setq l2 l1) the two names are eq, after (setq l1 (cons 0 l1)) they are not.
D8_EXTRA_TEST(Sq12ScriptLisp0163Eq) {
  Interp in;
  const char* row = "LISP-0163 eq";
  Run(in, "(setq f1 '(a b c) f2 '(a b c) f3 f2)");
  ExpectNil(in, row, "(eq f1 f3)");
  ExpectT(in, row, "(eq f3 f2)");
  ExpectNil(in, row, "(eq f1 f2)");
  ExpectT(in, row, "(eq f1 f1)");
  ExpectT(in, row, "(eq f2 f3)");
  ExpectNil(in, row, "(eq '(a b c) '(a b c))");
  ExpectNil(in, row, "(eq (list 1 2) (list 1 2))");
  ExpectT(in, row, "(eq 'a 'a)");
  ExpectNil(in, row, "(eq 'a 'b)");
  ExpectT(in, row, "(eq nil nil)");
  ExpectT(in, row, "(eq nil '())");
  ExpectT(in, row, "(eq T T)");
  ExpectNil(in, row, "(eq T nil)");
  ExpectNil(in, row, "(eq 'a \"a\")");
  ExpectNil(in, row, "(eq 1 1.0)");
  ExpectT(in, row, "(eq 7 7)");   // the same integer is the same atom
  ExpectT(in, row, "(eq \"s\" (car (list \"s\")))");
  ExpectNil(in, row, "(eq 1 2)");
  ExpectNil(in, row, "(eq f1 nil)");
  ExpectNil(in, row, "(eq nil f1)");
  ExpectNil(in, row, "(eq f1 'a)");
  ExpectNil(in, row, "(eq '(1) 1)");
  Run(in, "(setq l1 (list 1 2) l2 l1)");
  ExpectT(in, row, "(eq l1 l2)");
  Run(in, "(setq l1 (cons 0 l1))");
  ExpectNil(in, row, "(eq l1 l2)");
  ExpectError(in, row, "(eq 1)");
  ExpectError(in, row, "(eq)");
  ExpectError(in, row, "(eq 1 2 3)");
  ExpectT(in, row, "(eq 'q 'q)");
}

}  // namespace

#endif
