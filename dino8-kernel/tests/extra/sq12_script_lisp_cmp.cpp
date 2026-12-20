// SQ12 script squad, comparison and arithmetic functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary):
// the chain comparisons < <= > >= /= and the variadic * and -. One test per Parity Register row. Every expected value is worked out here from the
// language definition (a comparison chain holds when each argument stands in the relation to the one on its right; strings compare by character
// code, as in ASCII) and from arithmetic, never from a run of the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

namespace {

using namespace sq12;

// One row of the hand-written truth table: the arguments as written after the operator, and the chain result for each of the five operators.
struct CmpCase {
  const char* args;
  bool lt, le, gt, ge, ne;
};

// Oracle (definition of a chain: each argument against its right neighbour, all of them must hold; for /= only neighbours are compared, so (1 2 1) differs):
//   pair a b:  a<b  a<=b  a>b  a>=b  a/=b
//   1 2:       T    T     nil  nil   T         2 1:   nil nil T T T         2 2:   nil T nil T nil
// longer chains work pair by pair (1 2 3 ascending, 3 2 1 descending, 1 3 2 broken in the second pair, 1 2 2 and 2 2 1 with one equal pair, 2 2 2 all equal,
// 1 2 1 and 1 2 3 1 never equal neighbours). Numbers compare by value whatever their type (1 against 1.0 is equal; 2 above 1.5). Strings compare by
// character code: "B" (66) is below "a" (97); a prefix is below the longer string; "" is below everything; "10" is below "9" (character 1 below 9, not numeric).
const CmpCase kCases[] = {
    {"1 2", true, true, false, false, true},
    {"2 1", false, false, true, true, true},
    {"2 2", false, true, false, true, false},
    {"1 2 3", true, true, false, false, true},
    {"3 2 1", false, false, true, true, true},
    {"1 2 2", false, true, false, false, false},
    {"2 2 1", false, false, false, true, false},
    {"1 3 2", false, false, false, false, true},
    {"3 1 2", false, false, false, false, true},
    {"2 2 2", false, true, false, true, false},
    {"1 2 1", false, false, false, false, true},
    {"1 2 3 1", false, false, false, false, true},
    {"1 2 3 4 5", true, true, false, false, true},
    {"5 4 3 2 1", false, false, true, true, true},
    {"5 4 3 2 2", false, false, false, true, false},
    {"1 1 2 3 4", false, true, false, false, false},
    {"4", true, true, true, true, true},
    {"-7", true, true, true, true, true},
    {"\"abc\"", true, true, true, true, true},
    {"1 1.0", false, true, false, true, false},
    {"2 1.5", false, false, true, true, true},
    {"1.5 2", true, true, false, false, true},
    {"-1 -2", false, false, true, true, true},
    {"-2 -1", true, true, false, false, true},
    {"0 -0.5", false, false, true, true, true},
    {"3.5 1792", true, true, false, false, true},
    {"357 33.2", false, false, true, true, true},
    {"77 4 2", false, false, true, true, true},
    {"77 4 4", false, false, false, true, false},
    {"77 4 9", false, false, false, false, true},
    {"2 3 88", true, true, false, false, true},
    {"2 3 4 4", false, true, false, false, false},
    {"2 9 9", false, true, false, false, false},
    {"2 9 4 5", false, false, false, false, true},
    {"10 20 10 20", false, false, false, false, true},
    {"10 20 10 20 20", false, false, false, false, false},
    {"\"a\" \"b\"", true, true, false, false, true},
    {"\"b\" \"a\"", false, false, true, true, true},
    {"\"b\" \"b\"", false, true, false, true, false},
    {"\"c\" \"b\"", false, false, true, true, true},
    {"\"c\" \"C\"", false, false, true, true, true},
    {"\"a\" \"B\"", false, false, true, true, true},
    {"\"B\" \"a\"", true, true, false, false, true},
    {"\"ab\" \"a\"", false, false, true, true, true},
    {"\"a\" \"ab\"", true, true, false, false, true},
    {"\"abc\" \"abd\"", true, true, false, false, true},
    {"\"abd\" \"abc\"", false, false, true, true, true},
    {"\"\" \"a\"", true, true, false, false, true},
    {"\"a\" \"\"", false, false, true, true, true},
    {"\"\" \"\"", false, true, false, true, false},
    {"\"10\" \"9\"", true, true, false, false, true},
    {"\"a\" \"b\" \"c\"", true, true, false, false, true},
    {"\"c\" \"b\" \"b\"", false, false, false, true, false},
    {"\"you\" \"you\"", false, true, false, true, false},
    {"\"you\" \"You\"", false, false, true, true, true},
};

enum class Op { Lt, Le, Gt, Ge, Ne };

void RunTable(const char* row, const char* sym, Op op) {
  Interp in;
  for (const CmpCase& c : kCases) {
    const bool want = op == Op::Lt ? c.lt : op == Op::Le ? c.le : op == Op::Gt ? c.gt : op == Op::Ge ? c.ge : c.ne;
    ExpectTruth(in, row, std::string("(") + sym + " " + c.args + ")", want);
  }
}

// The relations are refused for anything but numbers and strings, and for a number set against a string.
void RunRefusals(const char* row, const char* sym) {
  Interp in;
  const std::string s = sym;
  ExpectError(in, row, "(" + s + " 'a 'b)");
  ExpectError(in, row, "(" + s + " '(1) '(2))");
  ExpectError(in, row, "(" + s + " 1 \"a\")");
  ExpectError(in, row, "(" + s + " \"a\" 1)");
  ExpectError(in, row, "(" + s + " nil 1)");
  ExpectError(in, row, "(" + s + " 1 'a)");
  // a refusal leaves the interpreter usable
  ExpectTruth(in, row, "(" + s + " 2 1)", s == ">" || s == ">=");
}

// D8-AUTOCAD-LISP-0079: "> accepting numbers or strings and returning T only when every argument is greater than the one to its right, with T for a
// single argument."
// Clauses: every pair of neighbours must satisfy >, a pair that fails anywhere in the chain (first, middle, last) gives nil; equal neighbours fail (strict);
// T for one argument of any number or string; numbers compare by value across integer and real; strings compare by character code (ASCII), so a prefix is
// below its extension, "" is the smallest, upper case letters are below lower case; other types and number against string are refused.
// Oracle: the hand-written truth table above (kCases, column gt), derived from the definition of the relation and of ASCII order.
D8_EXTRA_TEST(Sq12ScriptLisp0079Greater) {
  RunTable("LISP-0079 >", ">", Op::Gt);
  RunRefusals("LISP-0079 >", ">");
}

// D8-AUTOCAD-LISP-0080: ">= accepting numbers or strings and returning T only when each argument is greater than or equal to its right neighbour, with T for
// a single argument." Clauses as for 0079 with equal neighbours allowed. Oracle: column ge of the truth table.
D8_EXTRA_TEST(Sq12ScriptLisp0080GreaterEqual) {
  RunTable("LISP-0080 >=", ">=", Op::Ge);
  RunRefusals("LISP-0080 >=", ">=");
}

// D8-AUTOCAD-LISP-0081: "< accepting numbers or strings and returning T only when each argument is less than the one to its right, with T for a single
// argument." Clauses as for 0079 mirrored. Oracle: column lt of the truth table.
D8_EXTRA_TEST(Sq12ScriptLisp0081Less) {
  RunTable("LISP-0081 <", "<", Op::Lt);
  RunRefusals("LISP-0081 <", "<");
}

// D8-AUTOCAD-LISP-0082: "<= accepting numbers or strings and returning T only when each argument is less than or equal to its right neighbour, with T for a
// single argument." Clauses as for 0081 with equal neighbours allowed. Oracle: column le of the truth table.
D8_EXTRA_TEST(Sq12ScriptLisp0082LessEqual) {
  RunTable("LISP-0082 <=", "<=", Op::Le);
  RunRefusals("LISP-0082 <=", "<=");
}

// D8-AUTOCAD-LISP-0089: "/= returning T only when no two successive arguments are equal (not when no two arguments anywhere are equal), working on numbers
// and strings, with T for a single argument."
// Clauses: only neighbours are compared ((1 2 1) is T, (10 20 10 20 20) is nil because the last two are equal); a single argument gives T; numbers compare
// by value across integer and real (1 and 1.0 are equal); strings by their characters, case sensitive ("you" and "You" differ).
// Oracle: column ne of the truth table.
D8_EXTRA_TEST(Sq12ScriptLisp0089NotEqual) {
  RunTable("LISP-0089 /=", "/=", Op::Ne);
  Interp in;
  const char* row = "LISP-0089 /=";
  ExpectT(in, row, "(/= 1 2)");   // usable
  // the complementary relation = on pairs and chains (every neighbour equal): the opposite answer to /= for two arguments
  ExpectT(in, row, "(= 2 2)");
  ExpectNil(in, row, "(= 1 2)");
  ExpectT(in, row, "(= 1 1.0)");
  ExpectT(in, row, "(= \"a\" \"a\")");
  ExpectNil(in, row, "(= \"a\" \"A\")");
  ExpectT(in, row, "(= 3 3 3)");
  ExpectNil(in, row, "(= 3 3 4)");
  ExpectNil(in, row, "(= 4 3 3)");
}

// D8-AUTOCAD-LISP-0083: "* returning the product of all arguments, the single argument unchanged, 0 for no arguments, and a real result when any argument is
// real."
// Clauses: the product of any number of arguments; integer arguments give an integer; one real argument anywhere makes a real; one argument comes back
// unchanged (an integer stays an integer, a real stays a real); no argument gives the integer 0; sign rules; a zero factor gives zero; non-numbers are refused.
// Oracle (arithmetic): 2*3*4.0 = 24.0; 3*-4.5 = -13.5; 2*3 = 6; 2*3*4 = 24; 2*2*2*2*2 = 32; -2*-3 = 6; -2*3 = -6; 0*5 = 0; 7*0.0 = 0.0; 1.5*2 = 3.0;
// 2*3.0*4 = 24.0; 10*10*10*10 = 10000; 0.5*0.5 = 0.25 (exact in binary); 100000*100000 = 10000000000 (needs 34 bits: a 64-bit integer result).
D8_EXTRA_TEST(Sq12ScriptLisp0083Times) {
  Interp in;
  const char* row = "LISP-0083 *";
  ExpectReal(in, row, "(* 2 3 4.0)", 24.0, 0);
  ExpectReal(in, row, "(* 3 -4.5)", -13.5, 0);
  ExpectInt(in, row, "(* 3)", 3);
  ExpectInt(in, row, "(* -3)", -3);
  ExpectInt(in, row, "(*)", 0);
  ExpectInt(in, row, "(* 2 3)", 6);
  ExpectInt(in, row, "(* 2 3 4)", 24);
  ExpectInt(in, row, "(* 2 2 2 2 2)", 32);
  ExpectInt(in, row, "(* -2 -3)", 6);
  ExpectInt(in, row, "(* -2 3)", -6);
  ExpectInt(in, row, "(* 0 5)", 0);
  ExpectInt(in, row, "(* 5 0 7)", 0);
  ExpectInt(in, row, "(* 10 10 10 10)", 10000);
  ExpectInt(in, row, "(* 100000 100000)", 10000000000LL);
  ExpectReal(in, row, "(* 2.5)", 2.5, 0);
  ExpectReal(in, row, "(* 7 0.0)", 0.0, 0);
  ExpectReal(in, row, "(* 1.5 2)", 3.0, 0);
  ExpectReal(in, row, "(* 2 1.5)", 3.0, 0);
  ExpectReal(in, row, "(* 2 3.0 4)", 24.0, 0);
  ExpectReal(in, row, "(* 2.0 3 4)", 24.0, 0);
  ExpectReal(in, row, "(* 0.5 0.5)", 0.25, 0);
  ExpectReal(in, row, "(* 2 3 4 0.5)", 12.0, 0);
  ExpectReal(in, row, "(* -1.5 -2)", 3.0, 0);
  // the arguments are evaluated, then multiplied left to right
  Run(in, "(setq k 6 m 7)");
  ExpectInt(in, row, "(* k m)", 42);
  ExpectInt(in, row, "(* (+ 1 2) (- 10 6))", 12);
  // refusals
  ExpectError(in, row, "(* \"a\" 2)");
  ExpectError(in, row, "(* 2 \"a\")");
  ExpectError(in, row, "(* 'a 2)");
  ExpectError(in, row, "(* nil 2)");
  ExpectError(in, row, "(* '(1) 2)");
  ExpectError(in, row, "(* \"3\")");
  ExpectInt(in, row, "(* 3 3)", 9);   // usable after the refusals
}

// D8-AUTOCAD-LISP-0088: "- subtracting the sum of the remaining numbers from the first, negating a single argument, returning 0 for no arguments, and
// yielding a real when any argument is real."
// Clauses: first minus the sum of the rest (not left-to-right differences of anything else: (- 100 1 2 3 4) is 90); one argument is negated (an integer
// stays an integer, a real stays a real); no argument gives the integer 0; a real anywhere gives a real; negative operands; non-numbers are refused.
// Oracle (arithmetic): 50-(40.0+2.5) = 7.5; -(8) = -8; 10-3 = 7; 10-3-2 = 5; 10-(-3) = 13; -(8.5) = -8.5; -(-4) = 4; 5-5 = 0; 1-2 = -1; 3-1.0 = 2.0; 1.0-1 = 0.0;
// 100-(1+2+3+4) = 90; 0-7 = -7; 7-0 = 7; 2.5-0.5-1 = 1.0; 1-0.25 = 0.75 (exact in binary).
D8_EXTRA_TEST(Sq12ScriptLisp0088Minus) {
  Interp in;
  const char* row = "LISP-0088 -";
  ExpectReal(in, row, "(- 50 40.0 2.5)", 7.5, 0);
  ExpectInt(in, row, "(- 8)", -8);
  ExpectInt(in, row, "(- -4)", 4);
  ExpectInt(in, row, "(-)", 0);
  ExpectReal(in, row, "(- 8.5)", -8.5, 0);
  ExpectInt(in, row, "(- 10 3)", 7);
  ExpectInt(in, row, "(- 10 3 2)", 5);
  ExpectInt(in, row, "(- 10 -3)", 13);
  ExpectInt(in, row, "(- 5 5)", 0);
  ExpectInt(in, row, "(- 1 2)", -1);
  ExpectInt(in, row, "(- 100 1 2 3 4)", 90);
  ExpectInt(in, row, "(- 0 7)", -7);
  ExpectInt(in, row, "(- 7 0)", 7);
  ExpectInt(in, row, "(- 0)", 0);
  ExpectReal(in, row, "(- 3 1.0)", 2.0, 0);
  ExpectReal(in, row, "(- 1.0 1)", 0.0, 0);
  ExpectReal(in, row, "(- 2.5 0.5 1)", 1.0, 0);
  ExpectReal(in, row, "(- 1 0.25)", 0.75, 0);
  ExpectReal(in, row, "(- 10 2 3 0.5)", 4.5, 0);
  ExpectReal(in, row, "(- 10 0.5 2 3)", 4.5, 0);
  Run(in, "(setq k 6 m 7)");
  ExpectInt(in, row, "(- k m)", -1);
  ExpectInt(in, row, "(- m)", -7);
  ExpectInt(in, row, "(- (* 2 5) (+ 1 2))", 7);
  // refusals
  ExpectError(in, row, "(- \"a\")");
  ExpectError(in, row, "(- 1 \"a\")");
  ExpectError(in, row, "(- \"a\" 1)");
  ExpectError(in, row, "(- 'a)");
  ExpectError(in, row, "(- nil)");
  ExpectError(in, row, "(- 5 '(1))");
  ExpectInt(in, row, "(- 9 3)", 6);
  // the decrement and increment shorthands go through the same arithmetic (one argument exactly)
  ExpectInt(in, row, "(1- 5)", 4);
  ExpectInt(in, row, "(1- 0)", -1);
  ExpectReal(in, row, "(1- 5.5)", 4.5, 0);
  ExpectInt(in, row, "(1+ 5)", 6);
  ExpectReal(in, row, "(1+ -0.5)", 0.5, 0);
  ExpectErrorHas(in, row, "(1- 1 2)", "too many arguments");
  ExpectErrorHas(in, row, "(1- )", "too few arguments");
  ExpectErrorHas(in, row, "(1+ 1 2)", "too many arguments");
  ExpectErrorHas(in, row, "(1+ )", "too few arguments");
  ExpectError(in, row, "(1- \"a\")");
}

}  // namespace

#endif
