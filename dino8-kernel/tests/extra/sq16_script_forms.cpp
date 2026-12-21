// SQ16 script squad: numeric functions and special forms of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary).
// One test per Parity Register row. Expected values are worked out in the comments from the language definition (nil is both the empty list and
// false, everything else is true; evaluation order; arithmetic) and never from a run of the interpreter. Every test carries negative controls: the
// other branch, the wrong type, the wrong argument count, the boundary count.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

namespace {

using namespace sq12;

// D8-AUTOCAD-LISP-0093: "1+ returning its integer or real argument increased by one, preserving the numeric type."
// Clauses: n+1 for integers (positive, zero, negative, crossing zero) and reals; an integer stays an integer, a real stays a real even when the
// result is whole; the argument is evaluated first (a variable, a nested call); exactly one argument; a non-number is refused.
// Oracle (arithmetic): 5+1 = 6; 0+1 = 1; -1+1 = 0; -17.5+1 = -16.5; 2.5+1 = 3.5; -1.0+1 = 0.0 (real); 0.25+1 = 1.25; 99999+1 = 100000.
D8_EXTRA_TEST(Sq16ScriptLisp0093OnePlus) {
  Interp in;
  const char* row = "LISP-0093 1+";
  ExpectInt(in, row, "(1+ 5)", 6);
  ExpectInt(in, row, "(1+ 0)", 1);
  ExpectInt(in, row, "(1+ -1)", 0);
  ExpectInt(in, row, "(1+ -8)", -7);
  ExpectInt(in, row, "(1+ 99999)", 100000);
  ExpectReal(in, row, "(1+ -17.5)", -16.5, 1e-15);
  ExpectReal(in, row, "(1+ 2.5)", 3.5, 1e-15);
  ExpectReal(in, row, "(1+ -1.0)", 0.0, 1e-15);
  ExpectReal(in, row, "(1+ 0.0)", 1.0, 1e-15);
  ExpectReal(in, row, "(1+ 0.25)", 1.25, 1e-15);
  Run(in, "(setq k 41 r 0.5)");
  ExpectInt(in, row, "(1+ k)", 42);
  ExpectReal(in, row, "(1+ r)", 1.5, 1e-15);
  ExpectInt(in, row, "(1+ (1+ 3))", 5);
  ExpectInt(in, row, "(1+ (* 2 3))", 7);
  ExpectInt(in, row, "k", 41);   // the variable itself is not changed
  ExpectError(in, row, "(1+ \"a\")");
  ExpectError(in, row, "(1+ nil)");
  ExpectError(in, row, "(1+ 'a)");
  ExpectError(in, row, "(1+ '(1))");
  ExpectErrorHas(in, row, "(1+)", "too few");
  ExpectError(in, row, "(1+ 1 2)");
}

// D8-AUTOCAD-LISP-0094: "abs returning the absolute value of an integer or real, preserving the numeric type."
// Clauses: |n| for negative and positive integers and reals, 0 and 0.0; the type is kept (an integer stays an integer, a real stays a real, also 0.0);
// the argument is evaluated; exactly one argument; a non-number is refused.
// Oracle (definition of the absolute value): |-100| = 100; |7| = 7; |0| = 0; |-99.25| = 99.25; |99.25| = 99.25; |-0.0| = 0.0; |-1e-9| = 1e-9; |-1|=1.
D8_EXTRA_TEST(Sq16ScriptLisp0094Abs) {
  Interp in;
  const char* row = "LISP-0094 abs";
  ExpectInt(in, row, "(abs -100)", 100);
  ExpectInt(in, row, "(abs 7)", 7);
  ExpectInt(in, row, "(abs 0)", 0);
  ExpectInt(in, row, "(abs -1)", 1);
  ExpectInt(in, row, "(abs 123456)", 123456);
  ExpectReal(in, row, "(abs -99.25)", 99.25, 1e-15);
  ExpectReal(in, row, "(abs 99.25)", 99.25, 1e-15);
  ExpectReal(in, row, "(abs 0.0)", 0.0, 0.0);
  ExpectReal(in, row, "(abs -0.0)", 0.0, 0.0);
  ExpectReal(in, row, "(abs -1e-9)", 1e-9, 1e-24);
  ExpectReal(in, row, "(abs -3.0)", 3.0, 1e-15);
  Run(in, "(setq d -12 e -0.5)");
  ExpectInt(in, row, "(abs d)", 12);
  ExpectReal(in, row, "(abs e)", 0.5, 1e-15);
  ExpectInt(in, row, "(abs (- 3 10))", 7);
  ExpectInt(in, row, "(abs (abs -4))", 4);
  ExpectInt(in, row, "d", -12);
  ExpectError(in, row, "(abs \"a\")");
  ExpectError(in, row, "(abs nil)");
  ExpectError(in, row, "(abs 'x)");
  ExpectError(in, row, "(abs '(1))");
  ExpectErrorHas(in, row, "(abs)", "too few");
  ExpectError(in, row, "(abs 1 2)");
}

// D8-AUTOCAD-LISP-0138: "the cond special form, evaluating each clause's test in order, returning what the final expression yields in the first clause
// whose test is non-nil (or the test value itself if the clause has only a test), and nil if none match."
// Clauses: the first clause with a non-nil test wins and later tests are not evaluated; its expressions are evaluated in order and the last one is the
// value; a clause holding only a test returns the test's own value; no clause matching gives nil (also for (cond) and for a clause list of failing
// tests); any non-nil value counts as true (0, 0.0, "", a list); nil as the value of the last expression is returned as nil.
// Oracle (definition): with a = -10: (cond ((minusp a) (- a)) (t a)) is 10; with a = 4 it is 4. (cond ((+ 1 2))) is 3, (cond (nil 1) ((list 5 6))) is (5 6).
D8_EXTRA_TEST(Sq16ScriptLisp0138Cond) {
  Interp in;
  const char* row = "LISP-0138 cond";
  Run(in, "(setq a -10)");
  ExpectInt(in, row, "(cond ((minusp a) (- a)) (t a))", 10);
  Run(in, "(setq a 4)");
  ExpectInt(in, row, "(cond ((minusp a) (- a)) (t a))", 4);
  ExpectInt(in, row, "(cond ((+ 1 2)))", 3);                       // a lone test returns its own value
  ExpectPrinted(in, row, "(cond (nil 1) ((list 5 6)))", "(5 6)");
  ExpectT(in, row, "(cond ((= 1 2) 'a) ((= 1 1)))");
  ExpectNil(in, row, "(cond (nil 1) ((= 1 2) 2))");                  // nothing matches
  ExpectNil(in, row, "(cond)");
  ExpectNil(in, row, "(cond (nil))");
  ExpectNil(in, row, "(cond (t nil))");                             // the last expression yields nil
  ExpectNil(in, row, "(cond (t 1 nil))");
  ExpectInt(in, row, "(cond (nil 1) (t 2 3))", 3);                  // the last expression of the clause
  ExpectInt(in, row, "(cond (0 7))", 7);                            // zero is true
  ExpectInt(in, row, "(cond (0.0 8))", 8);
  ExpectInt(in, row, "(cond (\"\" 9))", 9);
  ExpectPrinted(in, row, "(cond ((= 1 2) 'one) ((= 2 2) 'two) ((= 3 3) 'three))", "TWO");   // the first match, not the last
  // Side effects: only the winning clause's expressions run, in order, and no test after the winner is evaluated.
  Run(in, "(setq t1 0 t2 0 t3 0 b1 0 b2 0 trail nil)");
  ExpectInt(in, row, "(cond ((progn (setq t1 1) nil) (setq b1 1)) ((progn (setq t2 1) t) (setq trail (cons 'x trail)) (setq b2 5)) ((progn (setq t3 1) t) 9))", 5);
  ExpectInt(in, row, "t1", 1);
  ExpectInt(in, row, "t2", 1);
  ExpectInt(in, row, "t3", 0);
  ExpectInt(in, row, "b1", 0);
  ExpectPrinted(in, row, "trail", "(X)");
  // A test is evaluated once.
  Run(in, "(setq n 0)");
  ExpectInt(in, row, "(cond ((setq n (1+ n))))", 1);
  ExpectInt(in, row, "n", 1);
  ExpectError(in, row, "(cond ((car 3) 1))");                      // an error in a test is not swallowed
  ExpectError(in, row, "(cond 5)");                                // a clause must be a list
  ExpectError(in, row, "(cond \"a\")");
}

// D8-AUTOCAD-LISP-0254: "progn, which evaluates its expressions sequentially and yields the last one's value, so that multiple expressions can occupy a
// position accepting just one (such as an if branch)."
// Clauses: all expressions run in order (a later one sees the effects of an earlier one); the value is the last expression's (nil included); (progn) is
// nil; it fills an if branch of both arms; an error stops the sequence at once.
// Oracle (definition): (progn (setq a 1) (setq b 2) (+ a b)) is 3 with a = 1, b = 2; (progn (setq a 1) (setq b (+ a 1)) b) is 2.
D8_EXTRA_TEST(Sq16ScriptLisp0254Progn) {
  Interp in;
  const char* row = "LISP-0254 progn";
  ExpectInt(in, row, "(progn (setq a 1) (setq b 2) (+ a b))", 3);
  ExpectInt(in, row, "a", 1);
  ExpectInt(in, row, "b", 2);
  ExpectInt(in, row, "(progn (setq a 10) (setq b (+ a 1)) b)", 11);   // order: b sees the new a
  ExpectNil(in, row, "(progn)");
  ExpectInt(in, row, "(progn 7)", 7);
  ExpectNil(in, row, "(progn 1 2 nil)");
  ExpectInt(in, row, "(progn nil 4)", 4);
  ExpectPrinted(in, row, "(progn 1 '(a b))", "(A B)");
  // In an if branch: the then arm and the else arm each run all their expressions.
  Run(in, "(setq p 0 q 0)");
  ExpectInt(in, row, "(if t (progn (setq p 1) (setq q 2) 30) (progn (setq p 100) 40))", 30);
  ExpectInt(in, row, "p", 1);
  ExpectInt(in, row, "q", 2);
  ExpectInt(in, row, "(if nil (progn (setq p 100) 30) (progn (setq p 5) (setq q 6) 40))", 40);
  ExpectInt(in, row, "p", 5);
  ExpectInt(in, row, "q", 6);
  // An error stops the sequence: the setq after it never runs.
  Run(in, "(setq z 1)");
  ExpectError(in, row, "(progn (setq z 2) (car 3) (setq z 3))");
  ExpectInt(in, row, "z", 2);
}

// D8-AUTOCAD-LISP-0257: "quote, which returns its single argument unevaluated, and the reader must accept the apostrophe shorthand as equivalent."
// Clauses: (quote x) gives x without evaluating it (a list is not called, a symbol is not looked up); 'x is the same as (quote x), on symbols (printed
// upper case), numbers, strings and nested lists; ''x is (quote x); the result of quote is the data itself (usable by car and length).
// Oracle (definition): (quote (a b)) prints (A B); 'a prints A even when a holds 5; '(+ 1 2) is the three-element list (+ 1 2), not 3; ''a is (QUOTE A).
D8_EXTRA_TEST(Sq16ScriptLisp0257Quote) {
  Interp in;
  const char* row = "LISP-0257 quote";
  ExpectPrinted(in, row, "(quote (a b))", "(A B)");
  ExpectPrinted(in, row, "(quote a)", "A");
  Run(in, "(setq a 5)");
  ExpectPrinted(in, row, "'a", "A");                    // no lookup of the value
  ExpectPrinted(in, row, "(quote a)", "A");
  ExpectInt(in, row, "a", 5);
  ExpectPrinted(in, row, "'(+ 1 2)", "(+ 1 2)");        // not evaluated
  ExpectInt(in, row, "(length '(+ 1 2))", 3);
  ExpectPrinted(in, row, "(quote (setq zz 9))", "(SETQ ZZ 9)");
  ExpectNil(in, row, "(boundp 'zz)");                   // the quoted setq never ran
  ExpectPrinted(in, row, "'(a (b c) \"s\" 2.5)", "(A (B C) \"s\" 2.5)");
  ExpectInt(in, row, "'12", 12);
  ExpectReal(in, row, "'-2.5", -2.5, 1e-15);
  ExpectStr(in, row, "'\"hello\"", "hello");
  ExpectPrinted(in, row, "''a", "(QUOTE A)");
  ExpectPrinted(in, row, "'(quote a)", "(QUOTE A)");
  ExpectPrinted(in, row, "(quote (quote a))", "(QUOTE A)");
  ExpectPrinted(in, row, "(car '(x y z))", "X");
  ExpectPrinted(in, row, "(car (quote (x y z)))", "X");
  ExpectNil(in, row, "'nil");
  ExpectNil(in, row, "'()");
  ExpectError(in, row, "(quote)");                     // exactly one argument
  ExpectError(in, row, "(quote a b)");
  ExpectT(in, row, "(equal '(a b) (quote (a b)))");
  ExpectT(in, row, "(equal 'a (quote a))");
  ExpectNil(in, row, "(equal 'a 'b)");
}

// D8-AUTOCAD-LISP-0264: "repeat, which evaluates its body forms a positive integer count of times and yields the value of the final form evaluated."
// Clauses: the body runs exactly count times (count read once, before the first pass); all body forms run each pass in order; the value is the last form
// of the last pass; a count of zero or less runs nothing and gives nil; the count must be an integer (a real or a string is refused); a missing count
// is refused.
// Oracle (definition): after (setq a 10 b 100), (repeat 4 (setq a (+ a 10)) (setq b (+ b 100))) returns 500 with a = 50; (repeat 3 (setq n (1+ n))) from 0
// gives n = 3 and value 3; (repeat 5 (setq s (* s 2))) from 1 gives 32.
D8_EXTRA_TEST(Sq16ScriptLisp0264Repeat) {
  Interp in;
  const char* row = "LISP-0264 repeat";
  Run(in, "(setq a 10 b 100)");
  ExpectInt(in, row, "(repeat 4 (setq a (+ a 10)) (setq b (+ b 100)))", 500);
  ExpectInt(in, row, "a", 50);
  ExpectInt(in, row, "b", 500);
  Run(in, "(setq n 0)");
  ExpectInt(in, row, "(repeat 3 (setq n (1+ n)))", 3);
  ExpectInt(in, row, "n", 3);
  Run(in, "(setq s 1)");
  ExpectInt(in, row, "(repeat 5 (setq s (* s 2)))", 32);
  Run(in, "(setq n 0)");
  ExpectInt(in, row, "(repeat 1 (setq n (1+ n)))", 1);                   // a count of one runs once
  ExpectInt(in, row, "n", 1);
  // The value is the last form of the LAST pass: a counter that is read after the update.
  Run(in, "(setq n 0 m 0)");
  ExpectInt(in, row, "(repeat 3 (setq n (1+ n)) (setq m (+ m n)))", 6);   // m: 1, 3, 6
  ExpectInt(in, row, "n", 3);
  // The count is read once: the body changing the variable does not change the number of passes.
  Run(in, "(setq c 3 runs 0)");
  ExpectInt(in, row, "(repeat c (setq c 10) (setq runs (1+ runs)))", 3);
  ExpectInt(in, row, "runs", 3);
  ExpectInt(in, row, "c", 10);
  // The count may be an expression.
  Run(in, "(setq n 0)");
  ExpectInt(in, row, "(repeat (+ 1 1) (setq n (+ n 5)))", 10);
  // Zero and negative counts: nothing runs, the value is nil.
  Run(in, "(setq n 0)");
  ExpectNil(in, row, "(repeat 0 (setq n 99))");
  ExpectInt(in, row, "n", 0);
  ExpectNil(in, row, "(repeat -2 (setq n 99))");
  ExpectInt(in, row, "n", 0);
  // The count expression is evaluated once, not once per pass.
  Run(in, "(setq z 0 n 0)");
  ExpectInt(in, row, "(repeat (progn (setq z (1+ z)) 3) (setq n (1+ n)))", 3);
  ExpectInt(in, row, "z", 1);
  ExpectInt(in, row, "n", 3);
  Run(in, "(setq n 0)");
  // An empty body has no final form to yield, so the value is nil (as for (progn)); the count alone is a complete form.
  ExpectNil(in, row, "(repeat 3)");
  ExpectNil(in, row, "(repeat 1)");
  // Refusals.
  ExpectError(in, row, "(repeat 2.0 (setq n 1))");
  ExpectError(in, row, "(repeat \"2\" (setq n 1))");
  ExpectError(in, row, "(repeat nil (setq n 1))");
  ExpectError(in, row, "(repeat)");
  ExpectInt(in, row, "n", 0);
}

// D8-AUTOCAD-LISP-0375: "while, which repeatedly evaluates its body expressions as long as the test expression is non-nil and returns the value of the
// last body expression evaluated."
// Clauses: the test runs before every pass (also the first, so a false test runs the body zero times and gives nil); all body forms run each pass in
// order; the value is the last body form of the last pass; the loop ends at the first nil test (the test value need not be T: a list or a number is
// true); a test that is never true gives nil; an empty body is allowed; an error inside stops the loop.
// Oracle (definition): from test = 1, (while (<= test 10) (setq test (1+ test))) returns 11 with test = 11; from l = (1 2 3),
// (while l (setq l (cdr l)) (length l)) runs 3 passes whose last body values are 2, 1, 0 so it returns 0.
D8_EXTRA_TEST(Sq16ScriptLisp0375While) {
  Interp in;
  const char* row = "LISP-0375 while";
  Run(in, "(setq test 1)");
  ExpectInt(in, row, "(while (<= test 10) (setq test (1+ test)))", 11);
  ExpectInt(in, row, "test", 11);
  Run(in, "(setq l '(1 2 3))");
  ExpectInt(in, row, "(while l (setq l (cdr l)) (length l))", 0);
  ExpectNil(in, row, "l");
  // The test is evaluated before the first pass: a nil test never runs the body and gives nil.
  Run(in, "(setq n 0)");
  ExpectNil(in, row, "(while nil (setq n 99))");
  ExpectInt(in, row, "n", 0);
  ExpectNil(in, row, "(while (< 5 1) (setq n 99) 7)");
  ExpectInt(in, row, "n", 0);
  // Body forms: all run each pass; the value is the last form of the last pass.
  Run(in, "(setq i 0 sum 0)");
  ExpectInt(in, row, "(while (< i 4) (setq i (1+ i)) (setq sum (+ sum i)))", 10);   // 1+2+3+4
  ExpectInt(in, row, "i", 4);
  ExpectInt(in, row, "sum", 10);
  // The test runs once per pass plus the final failing one: counted by a test with a side effect.
  Run(in, "(setq i 0 tests 0)");
  ExpectInt(in, row, "(while (progn (setq tests (1+ tests)) (< i 3)) (setq i (1+ i)))", 3);
  ExpectInt(in, row, "tests", 4);
  // A number is a true test value (0 included); the loop ends at the first nil. k: 2 -> 1 (true), 1 -> 0 (true: zero is not nil), then the test
  // gives nil. Two passes, so the value is the last body form of the second pass: passes = 2.
  Run(in, "(setq k 2 passes 0)");
  ExpectInt(in, row, "(while (setq k (if (> k 0) (1- k) nil)) (setq passes (1+ passes)))", 2);
  ExpectInt(in, row, "passes", 2);
  ExpectNil(in, row, "k");
  // An empty body is allowed: the test alone counts down, the value is nil.
  Run(in, "(setq c 3)");
  ExpectNil(in, row, "(while (> (setq c (1- c)) 0))");
  ExpectInt(in, row, "c", 0);
  ExpectError(in, row, "(while)");                                  // a test is required
  // An error stops the loop where it happens.
  Run(in, "(setq x 0)");
  ExpectError(in, row, "(while (< x 5) (setq x (1+ x)) (if (= x 3) (car 9)))");
  ExpectInt(in, row, "x", 3);
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
