// SQ23 script squad, batch B: bitwise, list and string functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary): logand,
// logior, lsh, gcd, boole, vl-consp, vl-list-length, vl-member-if-not, vl-sort-i, acad_strlsort, vl-string-elt, vl-string-mismatch, vl-string-translate and
// vl-symbol-name. One test per Parity Register row. Expected values are worked out from the definitions (truth tables, divisibility, code point order), written
// in the comments before the checks and computed in the test by separate reference code, never from a run of the interpreter. Every test has negative controls.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

#include <cstdint>
#include <string>
#include <vector>

namespace {

using namespace sq12;

std::string Lit(const std::string& s) {
  std::string o = "\"";
  for (char c : s) {
    if (c == '"' || c == '\\') o += '\\';
    o += c;
  }
  return o + "\"";
}

// The integers every bitwise test combines: small, a power of two, negatives (two's complement), the 32-bit extremes.
const long long kInts[] = {0, 1, 2, 5, 10, 12, 15, 255, 1023, 65535, 2147483647, -1, -2, -8, -256, -2147483648LL};

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-LISP-0229 logand and D8-AUTOCAD-LISP-0230 logior
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// D8-AUTOCAD-LISP-0229: "(logand [int ...]) returns the bitwise AND of all its integer arguments, giving 0 when none are supplied."
// Clauses: no argument gives 0; one argument gives itself (negative too); with several arguments the result has a bit exactly where every argument has it (the
// sketch values: (logand 7 15 3) = 3, (logand 2 3 15) = 2, (logand 8 3 4) = 0); negative integers are taken in two's complement; the order of the arguments does
// not matter; the result is an integer; a real, a string, nil, a symbol or a list among the arguments is refused.
// Oracle: the truth table of AND, applied bit by bit: a reference function that tests each of the 33 bit positions separately (no use of the & operator), and
// the three hand-worked sketch values: 7 = 0111, 15 = 1111, 3 = 0011 share bits 0 and 1 = 3; 2 = 0010 & 3 = 0011 & 15 = 1111 = 0010 = 2; 8 = 1000, 3 = 0011, 4 = 0100 share none.
long long RefBitwise(long long a, long long b, bool is_and) {
  long long r = 0;
  for (int bit = 0; bit < 33; ++bit) {
    const bool x = ((a >> bit) & 1) != 0, y = ((b >> bit) & 1) != 0;   // arithmetic shift: the sign bits extend, as two's complement does
    if (is_and ? (x && y) : (x || y)) r |= 1LL << bit;
  }
  if (r & (1LL << 32)) r -= (1LL << 33);   // read the 33-bit pattern as a signed number
  return r;
}

D8_EXTRA_TEST(Sq23ScriptLisp0229Logand) {
  Interp in;
  const char* row = "LISP-0229 logand";
  ExpectInt(in, row, "(logand)", 0);
  ExpectInt(in, row, "(logand 5)", 5);
  ExpectInt(in, row, "(logand -5)", -5);
  ExpectInt(in, row, "(logand 0)", 0);
  ExpectInt(in, row, "(logand 7 15 3)", 3);
  ExpectInt(in, row, "(logand 2 3 15)", 2);
  ExpectInt(in, row, "(logand 8 3 4)", 0);
  ExpectInt(in, row, "(logand 12 10)", 8);
  ExpectInt(in, row, "(logand 255 -1)", 255);
  ExpectInt(in, row, "(logand -2 7)", 6);
  ExpectInt(in, row, "(logand -1 -1)", -1);
  ExpectInt(in, row, "(logand -8 -256)", -256);
  ExpectInt(in, row, "(logand 15 15 15 15 15)", 15);
  ExpectInt(in, row, "(logand 31 15 7 3 1)", 1);
  ExpectInt(in, row, "(logand 31 15 7 3 0)", 0);
  ExpectInt(in, row, "(logand 1 3 7 15 31 -1)", 1);
  ExpectInt(in, row, "(logand 12 10 6)", 0);   // a three-way AND is not a pairwise OR of ANDs: 12 & 10 = 8, 8 & 6 = 0
  ExpectInt(in, row, "(logand 2147483647 -1)", 2147483647);
  ExpectInt(in, row, "(logand -2147483648 -1)", -2147483648LL);
  ExpectInt(in, row, "(logand -2147483648 2147483647)", 0);
  ExpectT(in, row, "(= (type (logand 6 3)) 'INT)");
  // every pair of the grid, both orders, against the bit-by-bit reference
  int bad = 0;
  for (long long a : kInts) {
    for (long long b : kInts) {
      const Outcome o = Run(in, "(logand " + std::to_string(a) + " " + std::to_string(b) + ")");
      if (o.threw || o.v.t != Value::T::Int || o.v.i != RefBitwise(a, b, true)) ++bad;
    }
  }
  Report(bad == 0, row, "16 x 16 integer pairs", "0 disagreements with the bit-by-bit reference", std::to_string(bad));
  // refusals
  ExpectError(in, row, "(logand 1.0)");
  ExpectError(in, row, "(logand 7 3.0)");
  ExpectError(in, row, "(logand 7 \"3\")");
  ExpectError(in, row, "(logand 7 nil)");
  ExpectError(in, row, "(logand 7 'a)");
  ExpectError(in, row, "(logand 7 '(3))");
  ExpectError(in, row, "(logand 2.5 7)");
  ExpectErrorThen(in, row, "(logand 7 3.0)", "(logand 6 3)", "2");
}

// D8-AUTOCAD-LISP-0230: "(logior [int ...]) returns the bitwise inclusive OR of all its integer arguments, giving 0 when none are supplied."
// Clauses: no argument gives 0; one argument gives itself (negative too); with several arguments the result has a bit wherever any argument has it (sketch
// values: (logior 1 2 4) = 7, (logior 9 3) = 11); negative integers in two's complement; argument order does not matter; zero is the identity; the result is an
// integer; a real, string, nil, symbol or list among the arguments is refused.
// Oracle: the truth table of OR bit by bit (RefBitwise above), and by hand: 1 | 2 | 4 = 0111 = 7; 9 = 1001, 3 = 0011 -> 1011 = 11; 12 = 1100, 10 = 1010 -> 1110 = 14.
D8_EXTRA_TEST(Sq23ScriptLisp0230Logior) {
  Interp in;
  const char* row = "LISP-0230 logior";
  ExpectInt(in, row, "(logior)", 0);
  ExpectInt(in, row, "(logior 5)", 5);
  ExpectInt(in, row, "(logior -5)", -5);
  ExpectInt(in, row, "(logior 0)", 0);
  ExpectInt(in, row, "(logior 0 0)", 0);
  ExpectInt(in, row, "(logior 1 2 4)", 7);
  ExpectInt(in, row, "(logior 9 3)", 11);
  ExpectInt(in, row, "(logior 12 10)", 14);
  ExpectInt(in, row, "(logior 8 8)", 8);
  ExpectInt(in, row, "(logior 0 6)", 6);
  ExpectInt(in, row, "(logior 6 0)", 6);
  ExpectInt(in, row, "(logior 1 2 4 8 16 32)", 63);
  ExpectInt(in, row, "(logior -8 7)", -1);
  ExpectInt(in, row, "(logior -256 255)", -1);
  ExpectInt(in, row, "(logior -2 1)", -1);
  ExpectInt(in, row, "(logior -2147483648 2147483647)", -1);
  ExpectInt(in, row, "(logior 4 0 0 0 1)", 5);
  ExpectInt(in, row, "(logior 0 0 0 0 64)", 64);
  ExpectInt(in, row, "(logior 0 0 0 64 0)", 64);
  ExpectT(in, row, "(= (type (logior 6 3)) 'INT)");
  int bad = 0;
  for (long long a : kInts) {
    for (long long b : kInts) {
      const Outcome o = Run(in, "(logior " + std::to_string(a) + " " + std::to_string(b) + ")");
      if (o.threw || o.v.t != Value::T::Int || o.v.i != RefBitwise(a, b, false)) ++bad;
    }
  }
  Report(bad == 0, row, "16 x 16 integer pairs", "0 disagreements with the bit-by-bit reference", std::to_string(bad));
  ExpectError(in, row, "(logior 1.0)");
  ExpectError(in, row, "(logior 7 3.0)");
  ExpectError(in, row, "(logior 7 \"3\")");
  ExpectError(in, row, "(logior 7 nil)");
  ExpectError(in, row, "(logior 7 'a)");
  ExpectError(in, row, "(logior 7 '(3))");
  ExpectError(in, row, "(logior 2.5 7)");
  ExpectError(in, row, "(logior 1 2 4.0)");
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-LISP-0231 lsh
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// D8-AUTOCAD-LISP-0231: "(lsh int numbits) shifts a 32-bit integer left for a positive count or right for a negative one, filling with zero bits and discarding
// overflow, treating a missing count as no shift, returning 0 with no arguments, and wrapping on 32-bit boundaries unlike C-style shifts."
// Clauses: (lsh 2 1) = 4, (lsh 2 -1) = 1, (lsh 40 2) = 160, (lsh 40 -2) = 10; a count of zero or a missing count changes nothing; no argument gives 0; the word is 32
// bits: a left shift into bit 31 gives a negative integer ((lsh 1 31) = -2147483648), bits shifted past bit 31 are lost ((lsh 3 31) = -2147483648, (lsh 1 32) = 0);
// a right shift fills with zero bits, also for a negative integer ((lsh -1 -1) = 2147483647, (lsh -1 -31) = 1, (lsh -2147483648 -31) = 1) so the result of a
// right shift of a negative number is not negative unless the count is 0; a count of 32 or more in magnitude gives 0; a negative input is taken as its 32-bit
// pattern; the result is an integer; a real or a string among the arguments and more than two arguments are refused.
// Oracle: the arithmetic definition: the 32-bit pattern of x is u = x mod 2^32; a left shift by n gives (u * 2^n) mod 2^32, a right shift by n gives floor(u / 2^n);
// a pattern of 2^31 or more stands for the negative number u - 2^32. The reference loops with multiplications and halvings, without shift operators.
long long RefLsh(long long x, long long n) {
  const long long m = 4294967296LL;
  long long u = ((x % m) + m) % m;
  if (n >= 0) {
    for (long long k = 0; k < n && u != 0; ++k) u = (u * 2) % m;
  } else {
    for (long long k = 0; k < -n && u != 0; ++k) u /= 2;
  }
  return u >= 2147483648LL ? u - m : u;
}

D8_EXTRA_TEST(Sq23ScriptLisp0231Lsh) {
  Interp in;
  const char* row = "LISP-0231 lsh";
  ExpectInt(in, row, "(lsh)", 0);
  ExpectInt(in, row, "(lsh 2 1)", 4);
  ExpectInt(in, row, "(lsh 2 -1)", 1);
  ExpectInt(in, row, "(lsh 40 2)", 160);
  ExpectInt(in, row, "(lsh 40 -2)", 10);
  ExpectInt(in, row, "(lsh 5 0)", 5);
  ExpectInt(in, row, "(lsh 5)", 5);
  ExpectInt(in, row, "(lsh -5)", -5);
  ExpectInt(in, row, "(lsh 0 7)", 0);
  ExpectInt(in, row, "(lsh 1 31)", -2147483648LL);
  ExpectInt(in, row, "(lsh 1 30)", 1073741824);
  ExpectInt(in, row, "(lsh 3 31)", -2147483648LL);
  ExpectInt(in, row, "(lsh 3 30)", -1073741824);
  ExpectInt(in, row, "(lsh 1 32)", 0);
  ExpectInt(in, row, "(lsh 1 33)", 0);
  ExpectInt(in, row, "(lsh -1 1)", -2);
  ExpectInt(in, row, "(lsh -1 31)", -2147483648LL);
  ExpectInt(in, row, "(lsh -1 -1)", 2147483647);
  ExpectInt(in, row, "(lsh -1 -31)", 1);
  ExpectInt(in, row, "(lsh -1 -32)", 0);
  ExpectInt(in, row, "(lsh -2147483648 -31)", 1);
  ExpectInt(in, row, "(lsh -2147483648 -30)", 2);
  ExpectInt(in, row, "(lsh 2147483647 1)", -2);
  ExpectInt(in, row, "(lsh 2147483647 -31)", 0);
  ExpectInt(in, row, "(lsh 1 -1)", 0);
  ExpectInt(in, row, "(lsh 255 -4)", 15);
  ExpectInt(in, row, "(lsh 255 4)", 4080);
  ExpectInt(in, row, "(lsh 1 -34)", 0);
  ExpectT(in, row, "(= (type (lsh 6 1)) 'INT)");
  // the grid of the 16 integers against the reference, left and right counts around the word size
  int bad = 0;
  for (long long x : kInts) {
    for (long long n = -34; n <= 34; ++n) {
      const Outcome o = Run(in, "(lsh " + std::to_string(x) + " " + std::to_string(n) + ")");
      if (o.threw || o.v.t != Value::T::Int || o.v.i != RefLsh(x, n)) ++bad;
    }
  }
  Report(bad == 0, row, "16 integers x counts -34 to 34", "0 disagreements with the arithmetic reference", std::to_string(bad));
  ExpectError(in, row, "(lsh 1.0 1)");
  ExpectError(in, row, "(lsh 1 1.0)");
  ExpectError(in, row, "(lsh \"1\" 1)");
  ExpectError(in, row, "(lsh 1 \"1\")");
  ExpectError(in, row, "(lsh 1 1 1)");
  ExpectError(in, row, "(lsh nil 1)");
  ExpectErrorThen(in, row, "(lsh 1.5 1)", "(lsh 3 1)", "6");
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-LISP-0176 gcd
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// D8-AUTOCAD-LISP-0176: "(gcd int1 int2) returns the greatest common divisor of two positive integers."
// Clauses: the sketch values (gcd 81 57) = 3 and (gcd 12 20) = 4; equal arguments give that value; coprime arguments give 1; one argument dividing the other gives
// the smaller; the order does not matter; 1 with anything is 1; the result is an integer; zero, a negative number, a real, a string or nil are refused (the
// arguments must be positive integers), as are one argument and three arguments.
// Oracle: the definition, the largest d that divides both: a reference that tries every d from min(a, b) down to 1; and by hand: 81 = 3^4, 57 = 3 x 19 -> 3;
// 12 = 2^2 x 3, 20 = 2^2 x 5 -> 4; 48 and 180 -> 12; 17 and 31 are prime -> 1; 2^20 and 2^12 x 3 -> 4096.
long long RefGcd(long long a, long long b) {
  for (long long d = std::min(a, b); d >= 1; --d)
    if (a % d == 0 && b % d == 0) return d;
  return 0;
}

D8_EXTRA_TEST(Sq23ScriptLisp0176Gcd) {
  Interp in;
  const char* row = "LISP-0176 gcd";
  ExpectInt(in, row, "(gcd 81 57)", 3);
  ExpectInt(in, row, "(gcd 12 20)", 4);
  ExpectInt(in, row, "(gcd 20 12)", 4);
  ExpectInt(in, row, "(gcd 48 180)", 12);
  ExpectInt(in, row, "(gcd 7 7)", 7);
  ExpectInt(in, row, "(gcd 17 31)", 1);
  ExpectInt(in, row, "(gcd 5 25)", 5);
  ExpectInt(in, row, "(gcd 25 5)", 5);
  ExpectInt(in, row, "(gcd 1 1)", 1);
  ExpectInt(in, row, "(gcd 1 999)", 1);
  ExpectInt(in, row, "(gcd 999 1)", 1);
  ExpectInt(in, row, "(gcd 1048576 12288)", 4096);
  ExpectInt(in, row, "(gcd 2147483647 2147483646)", 1);
  ExpectInt(in, row, "(gcd 2147483646 2147483646)", 2147483646);
  ExpectT(in, row, "(= (type (gcd 4 6)) 'INT)");
  int bad = 0;
  for (long long a = 1; a <= 40; ++a) {
    for (long long b = 1; b <= 40; ++b) {
      const Outcome o = Run(in, "(gcd " + std::to_string(a) + " " + std::to_string(b) + ")");
      if (o.threw || o.v.t != Value::T::Int || o.v.i != RefGcd(a, b)) ++bad;
    }
  }
  Report(bad == 0, row, "all pairs 1..40 x 1..40", "0 disagreements with the divisor search", std::to_string(bad));
  ExpectError(in, row, "(gcd 0 5)");
  ExpectError(in, row, "(gcd 5 0)");
  ExpectError(in, row, "(gcd 0 0)");
  ExpectError(in, row, "(gcd -4 6)");
  ExpectError(in, row, "(gcd 4 -6)");
  ExpectError(in, row, "(gcd 4.0 6)");
  ExpectError(in, row, "(gcd 4 6.0)");
  ExpectError(in, row, "(gcd \"4\" 6)");
  ExpectError(in, row, "(gcd nil 6)");
  ExpectError(in, row, "(gcd 4)");
  ExpectError(in, row, "(gcd)");
  ExpectError(in, row, "(gcd 4 6 8)");
  ExpectErrorThen(in, row, "(gcd 0 5)", "(gcd 9 6)", "3");
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-LISP-0128 boole
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// D8-AUTOCAD-LISP-0128 (narrowed to the operators whose truth table treats the two arguments alike; the others are the row D8-AUTOCAD-SPLITB-1303): "(boole
// operator int1 [int2 ...]) applies one of the 16 two-variable bitwise Boolean functions selected by operator (0-15, one bit of the operator per truth table row;
// 1 AND, 6 XOR, 7 OR, 8 NOR) across successive integer arguments."
// Clauses: for the operators 0, 1, 6, 7, 8, 9, 14 and 15 (rows (1,1) = 1, (0,0) = 8, the two mixed rows together = 6): each bit of the result is the table entry
// of the pair of argument bits; the sketch values (boole 1 12 10) = 8, (boole 7 12 10) = 14, (boole 6 12 10) = 6; operator 0 gives 0, 15 gives -1 (all bits),
// 9 is the equality (XNOR), 14 is NAND; with more than two integers the function is applied from the left to the result so far and the next integer
// ((boole 6 12 10 5) = 3, (boole 8 12 10 5) = 10 because NOR is not associative); negative integers use two's complement; an operator outside 0 to 15, an operator
// or integer that is not an integer, and a call without an integer are refused.
// Oracle: the truth table of the row statement, evaluated bit by bit over the 33 low bit positions for each pair, with the table entries typed in the test
// (bit value 1 of the operator for the row 1 1, value 8 for the row 0 0, values 2 and 4 for the mixed rows); the left fold is a loop in the test. Hand check of the
// NOR fold: 12 NOR 10 = not (1110) = ...11110001 = -15; -15 NOR 5 = not (...11110001 or 0101) = not (...11110101) = 1010 = 10.
long long RefBoole(int op, long long a, long long b) {
  long long r = 0;
  for (int bit = 0; bit < 33; ++bit) {
    const int x = static_cast<int>((a >> bit) & 1), y = static_cast<int>((b >> bit) & 1);
    const int row_value = (x == 1 && y == 1) ? 1 : (x == 0 && y == 0) ? 8 : (x == 1 ? 2 : 4);   // the mixed rows: 2 is (1,0), 4 is (0,1); both are set or clear
    if (op & row_value) r |= 1LL << bit;
  }
  if (r & (1LL << 32)) r -= (1LL << 33);
  return r;
}

D8_EXTRA_TEST(Sq23ScriptLisp0128Boole) {
  Interp in;
  const char* row = "LISP-0128 boole";
  ExpectInt(in, row, "(boole 1 12 10)", 8);
  ExpectInt(in, row, "(boole 7 12 10)", 14);
  ExpectInt(in, row, "(boole 6 12 10)", 6);
  ExpectInt(in, row, "(boole 8 12 10)", -15);
  ExpectInt(in, row, "(boole 0 12 10)", 0);
  ExpectInt(in, row, "(boole 15 12 10)", -1);
  ExpectInt(in, row, "(boole 9 12 10)", -7);     // XNOR: not (12 xor 10) = not 6
  ExpectInt(in, row, "(boole 14 12 10)", -9);    // NAND: not (12 and 10) = not 8
  ExpectInt(in, row, "(boole 6 12 10 5)", 3);
  ExpectInt(in, row, "(boole 8 12 10 5)", 10);
  ExpectInt(in, row, "(boole 1 15 12 10 6)", 0);
  ExpectInt(in, row, "(boole 7 1 2 4 8)", 15);
  ExpectInt(in, row, "(boole 6 -1 -1)", 0);
  ExpectInt(in, row, "(boole 1 -1 255)", 255);
  ExpectInt(in, row, "(boole 7 -256 255)", -1);
  ExpectInt(in, row, "(boole 6 5 5)", 0);
  ExpectInt(in, row, "(boole 6 5 0)", 5);
  ExpectT(in, row, "(= (type (boole 1 6 3)) 'INT)");
  int bad = 0;
  for (int op : {0, 1, 6, 7, 8, 9, 14, 15}) {
    for (long long a : kInts) {
      for (long long b : kInts) {
        const Outcome o = Run(in, "(boole " + std::to_string(op) + " " + std::to_string(a) + " " + std::to_string(b) + ")");
        if (o.threw || o.v.t != Value::T::Int || o.v.i != RefBoole(op, a, b)) ++bad;
      }
    }
  }
  Report(bad == 0, row, "8 operators x 16 x 16 pairs", "0 disagreements with the truth table", std::to_string(bad));
  // folds of three and four integers against a loop over the reference
  bad = 0;
  const long long triple[][3] = {{12, 10, 5}, {255, -1, 1023}, {-8, 7, 2}, {1, 2, 4}, {-1, -2, -3}, {65535, 255, 15}};
  for (int op : {1, 6, 7, 8, 9, 14}) {
    for (const auto& t : triple) {
      const long long want = RefBoole(op, RefBoole(op, t[0], t[1]), t[2]);
      const Outcome o = Run(in, "(boole " + std::to_string(op) + " " + std::to_string(t[0]) + " " + std::to_string(t[1]) + " " + std::to_string(t[2]) + ")");
      if (o.threw || o.v.t != Value::T::Int || o.v.i != want) ++bad;
    }
  }
  Report(bad == 0, row, "left folds over three integers", "0 disagreements with the loop", std::to_string(bad));
  // refusals
  ExpectError(in, row, "(boole 16 1 2)");
  ExpectError(in, row, "(boole -1 1 2)");
  ExpectError(in, row, "(boole 1.0 1 2)");
  ExpectError(in, row, "(boole \"1\" 1 2)");
  ExpectError(in, row, "(boole 1 1.0 2)");
  ExpectError(in, row, "(boole 1 1 2.0)");
  ExpectError(in, row, "(boole 1 1 2 \"3\")");
  ExpectError(in, row, "(boole 1)");
  ExpectError(in, row, "(boole)");
  ExpectError(in, row, "(boole nil 1 2)");
  ExpectErrorThen(in, row, "(boole 16 1 2)", "(boole 7 1 2)", "3");
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-LISP-0315 vl-consp and D8-AUTOCAD-LISP-0336 vl-list-length
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// D8-AUTOCAD-LISP-0315: "vl-consp returns T only when its argument is a non-empty list and nil for nil, atoms and other types."
// Clauses: nil is not a cons; T is not; numbers (integer, real), strings, symbols, functions (a built-in as an argument, a lambda) are not; the empty list ('()
// and (list)) is not; a non-empty list is, of any length and with any elements (a list of nil, nested lists), and so is a dotted pair (cons 0 "LINE"); the
// result is exactly T or nil; a wrong argument count is refused.
// Oracle: the definition of a cons cell: a non-empty list or a dotted pair.
D8_EXTRA_TEST(Sq23ScriptLisp0315VlConsp) {
  Interp in;
  const char* row = "LISP-0315 vl-consp";
  ExpectNil(in, row, "(vl-consp nil)");
  ExpectNil(in, row, "(vl-consp t)");
  ExpectNil(in, row, "(vl-consp 5)");
  ExpectNil(in, row, "(vl-consp 0)");
  ExpectNil(in, row, "(vl-consp 2.5)");
  ExpectNil(in, row, "(vl-consp \"abc\")");
  ExpectNil(in, row, "(vl-consp \"\")");
  ExpectNil(in, row, "(vl-consp 'a)");
  ExpectNil(in, row, "(vl-consp 'car)");
  ExpectNil(in, row, "(vl-consp car)");
  ExpectNil(in, row, "(vl-consp (lambda (x) x))");
  ExpectNil(in, row, "(vl-consp '())");
  ExpectNil(in, row, "(vl-consp (list))");
  ExpectNil(in, row, "(vl-consp (cdr '(1)))");
  ExpectT(in, row, "(vl-consp '(1))");
  ExpectT(in, row, "(vl-consp '(1 2 3))");
  ExpectT(in, row, "(vl-consp (cons 0 \"LINE\"))");
  ExpectT(in, row, "(vl-consp (cons 1 2))");
  ExpectT(in, row, "(vl-consp '(nil))");
  ExpectT(in, row, "(vl-consp '((1 2) (3)))");
  ExpectT(in, row, "(vl-consp (list nil nil))");
  ExpectT(in, row, "(vl-consp '(\"a\"))");
  ExpectT(in, row, "(vl-consp (cons 'a nil))");
  ExpectT(in, row, "(vl-consp (append '(1) '(2 3)))");
  ExpectT(in, row, "(eq (vl-consp '(1)) T)");
  ExpectT(in, row, "(null (vl-consp 3))");
  ExpectError(in, row, "(vl-consp)");
  ExpectError(in, row, "(vl-consp 1 2)");
  ExpectErrorThen(in, row, "(vl-consp)", "(vl-consp '(1))", "T");
}

// D8-AUTOCAD-LISP-0336 (narrowed to a dotted pair; dotted lists of three or more terms cannot be written in this runtime and are the row D8-AUTOCAD-SPLITB-1304):
// "vl-list-length returns the length of a true list (0 for nil) and returns nil rather than raising an error for a dotted pair."
// Clauses: nil gives 0; a list of n elements gives n (1, 2, 10, lists holding nil, lists holding lists count only the top level); a dotted pair (cons 1 2) and
// '(1 . 2) give nil, with no error; the result is an integer; an argument that is neither a list nor nil (number, string, symbol) is refused with a type error;
// a wrong argument count is refused.
// Oracle: counting the elements of the literal by hand.
D8_EXTRA_TEST(Sq23ScriptLisp0336VlListLength) {
  Interp in;
  const char* row = "LISP-0336 vl-list-length";
  ExpectInt(in, row, "(vl-list-length nil)", 0);
  ExpectInt(in, row, "(vl-list-length '())", 0);
  ExpectInt(in, row, "(vl-list-length '(1))", 1);
  ExpectInt(in, row, "(vl-list-length '(1 2))", 2);
  ExpectInt(in, row, "(vl-list-length '(1 2 3))", 3);
  ExpectInt(in, row, "(vl-list-length '(1 2 3 4 5 6 7 8 9 10))", 10);
  ExpectInt(in, row, "(vl-list-length '(nil))", 1);
  ExpectInt(in, row, "(vl-list-length '(nil nil nil))", 3);
  ExpectInt(in, row, "(vl-list-length '((1 2 3) (4 5)))", 2);
  ExpectInt(in, row, "(vl-list-length '(\"a\" b 3 4.5))", 4);
  ExpectInt(in, row, "(vl-list-length (cdr '(1 2 3)))", 2);
  ExpectInt(in, row, "(vl-list-length (list 1 (list 2 3) 4))", 3);
  ExpectInt(in, row, "(vl-list-length (append '(1 2) '(3)))", 3);
  ExpectNil(in, row, "(vl-list-length (cons 1 2))");
  ExpectNil(in, row, "(vl-list-length '(1 . 2))");
  ExpectNil(in, row, "(vl-list-length (cons \"a\" \"b\"))");
  ExpectT(in, row, "(= (type (vl-list-length '(1 2))) 'INT)");
  ExpectErrorHas(in, row, "(vl-list-length 5)", "bad argument type");
  ExpectErrorHas(in, row, "(vl-list-length 5)", "listp");               // the message names the expected type and the offending value
  ExpectErrorHas(in, row, "(vl-list-length 12345)", "12345");
  ExpectErrorHas(in, row, "(vl-list-length \"abc\")", "\"abc\"");
  ExpectError(in, row, "(vl-list-length \"abc\")");
  ExpectError(in, row, "(vl-list-length 'a)");
  ExpectError(in, row, "(vl-list-length 2.5)");
  ExpectError(in, row, "(vl-list-length)");
  ExpectError(in, row, "(vl-list-length '(1) '(2))");
  ExpectErrorThen(in, row, "(vl-list-length 5)", "(vl-list-length '(1 2))", "2");
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-LISP-0340 vl-member-if-not
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// D8-AUTOCAD-LISP-0340: "vl-member-if-not applies a single-argument predicate to each list element and returns the tail starting at the first element that
// fails it, or nil if all pass."
// Clauses: (vl-member-if-not 'numberp '(1 2 "a" 4)) = ("a" 4); all elements passing gives nil; the empty list gives nil; the first element failing gives the whole
// list; the last element failing gives a one-element list; the first failure decides (a later failure is not looked at): predicate calls stop at the first
// failing element and go left to right with one argument each; a predicate result of nil is a failure and any non-nil result (T, 0, a list) is a pass; the
// predicate may be a quoted function name, a lambda expression or a function value; the list is not changed; a list argument that is not a list is refused.
// Oracle: the definition: the first position whose predicate value is nil, and the elements from there on; the call log of a counting predicate is the list of
// the elements it was given, which must be the prefix of the list up to and including the first failure.
D8_EXTRA_TEST(Sq23ScriptLisp0340VlMemberIfNot) {
  Interp in;
  const char* row = "LISP-0340 vl-member-if-not";
  ExpectPrinted(in, row, "(vl-member-if-not 'numberp '(1 2 \"a\" 4))", "(\"a\" 4)");
  ExpectNil(in, row, "(vl-member-if-not 'numberp '(1 2 3 4))");
  ExpectNil(in, row, "(vl-member-if-not 'numberp '())");
  ExpectNil(in, row, "(vl-member-if-not 'numberp nil)");
  ExpectPrinted(in, row, "(vl-member-if-not 'numberp '(\"x\" 1 2))", "(\"x\" 1 2)");
  ExpectPrinted(in, row, "(vl-member-if-not 'numberp '(1 2 \"z\"))", "(\"z\")");
  ExpectPrinted(in, row, "(vl-member-if-not 'numberp '(1 \"a\" 2 \"b\"))", "(\"a\" 2 \"b\")");
  ExpectPrinted(in, row, "(vl-member-if-not 'numberp '(\"a\"))", "(\"a\")");
  ExpectNil(in, row, "(vl-member-if-not 'numberp '(7))");
  ExpectPrinted(in, row, "(vl-member-if-not (function (lambda (x) (> x 2))) '(5 4 3 2 1))", "(2 1)");
  ExpectPrinted(in, row, "(vl-member-if-not '(lambda (x) (> x 2)) '(5 4 3 2 1))", "(2 1)");
  ExpectPrinted(in, row, "(vl-member-if-not (lambda (x) (= x 0)) '(0 0 1 0))", "(1 0)");
  // truth values: any non-nil result passes, nil fails
  ExpectNil(in, row, "(vl-member-if-not (lambda (x) 0) '(1 2 3))");
  ExpectNil(in, row, "(vl-member-if-not (lambda (x) '(nil)) '(1 2 3))");
  ExpectNil(in, row, "(vl-member-if-not (lambda (x) \"\") '(1 2 3))");
  ExpectPrinted(in, row, "(vl-member-if-not (lambda (x) nil) '(1 2 3))", "(1 2 3)");
  // the call log: only the elements up to the first failure are tested, in order
  Run(in, "(setq seen nil) (defun chk (x) (setq seen (cons x seen)) (/= x 3))");
  ExpectPrinted(in, row, "(vl-member-if-not 'chk '(1 2 3 4 5 3))", "(3 4 5 3)");
  ExpectPrinted(in, row, "seen", "(3 2 1)");
  Run(in, "(setq seen nil)");
  ExpectNil(in, row, "(vl-member-if-not 'chk '(1 2 4 5))");
  ExpectPrinted(in, row, "seen", "(5 4 2 1)");
  // the list is not changed; the result is a tail of it
  Run(in, "(setq src '(1 \"a\" 2))");
  ExpectPrinted(in, row, "(vl-member-if-not 'numberp src)", "(\"a\" 2)");
  ExpectPrinted(in, row, "src", "(1 \"a\" 2)");
  // refusals
  ExpectError(in, row, "(vl-member-if-not 'numberp 5)");
  ExpectError(in, row, "(vl-member-if-not 'numberp \"abc\")");
  ExpectError(in, row, "(vl-member-if-not 'numberp)");
  ExpectError(in, row, "(vl-member-if-not)");
  ExpectError(in, row, "(vl-member-if-not 'numberp '(1) '(2))");
  ExpectErrorThen(in, row, "(vl-member-if-not 'numberp 5)", "(vl-member-if-not 'numberp '(1 \"b\"))", "(\"b\")");
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-LISP-0355 vl-sort-i
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// D8-AUTOCAD-LISP-0355: "vl-sort-i sorts a list with a user-supplied comparison function but returns the original index numbers in sorted order, keeping duplicates."
// Clauses: the sketch (vl-sort-i '("a" "d" "f" "c") '>) = (2 1 3 0); with '< the same list gives (0 3 1 2); the indexes are zero-based positions in the original
// list; the list is not changed; a list with duplicate values returns as many indexes as it has elements, each position once, so that the values at the returned
// positions are in order; an empty list gives nil, a one-element list gives (0); an already sorted list gives (0 1 2 ...), a reversed one the reverse; the
// comparison function may be a symbol or a lambda and any "less than" test (here by string length); a first argument that is not a list is refused.
// Oracle: sorting by hand: "a" < "c" < "d" < "f" so ascending the original positions are 0 ("a"), 3 ("c"), 1 ("d"), 2 ("f"); descending 2, 1, 3, 0. For ten distinct
// numbers made by a linear congruential generator the reference orders the (value, index) pairs with a separate insertion sort in the test. For lists with
// duplicates the permutation property and the monotone values are checked.
D8_EXTRA_TEST(Sq23ScriptLisp0355VlSortI) {
  Interp in;
  const char* row = "LISP-0355 vl-sort-i";
  ExpectPrinted(in, row, "(vl-sort-i '(\"a\" \"d\" \"f\" \"c\") '>)", "(2 1 3 0)");
  ExpectPrinted(in, row, "(vl-sort-i '(\"a\" \"d\" \"f\" \"c\") '<)", "(0 3 1 2)");
  ExpectPrinted(in, row, "(vl-sort-i '(3 1 2) '<)", "(1 2 0)");
  ExpectPrinted(in, row, "(vl-sort-i '(3 1 2) '>)", "(0 2 1)");
  ExpectPrinted(in, row, "(vl-sort-i '(1 2 3 4) '<)", "(0 1 2 3)");
  ExpectPrinted(in, row, "(vl-sort-i '(4 3 2 1) '<)", "(3 2 1 0)");
  ExpectPrinted(in, row, "(vl-sort-i '(5) '<)", "(0)");
  ExpectNil(in, row, "(vl-sort-i '() '<)");
  ExpectNil(in, row, "(vl-sort-i nil '<)");
  ExpectPrinted(in, row, "(vl-sort-i '(2.5 -1 0 10) '<)", "(1 2 0 3)");
  ExpectPrinted(in, row, "(vl-sort-i '(\"ccc\" \"a\" \"bb\") (lambda (x y) (< (strlen x) (strlen y))))", "(1 2 0)");
  ExpectPrinted(in, row, "(vl-sort-i '(\"ccc\" \"a\" \"bb\") (function (lambda (x y) (> (strlen x) (strlen y)))))", "(0 2 1)");
  ExpectPrinted(in, row, "(vl-sort-i '(10 9 8 7 6 5 4 3 2 1 0) '<)", "(10 9 8 7 6 5 4 3 2 1 0)");
  // duplicates: every position exactly once, values ordered
  const struct { const char* list; const char* fn; } dup[] = {{"(3 1 3 2 1 3)", "<"}, {"(2 2 2 2)", "<"}, {"(5 1 5 1 5)", ">"}, {"(1 1)", "<"}, {"(4 3 4 3 2 2 1 1)", ">"}};
  for (const auto& d : dup) {
    const Outcome o = Run(in, std::string("(vl-sort-i '") + d.list + " '" + d.fn + ")");
    const Outcome vals = Run(in, std::string("'") + d.list);
    bool ok = !o.threw && o.v.t == Value::T::List && vals.v.t == Value::T::List && o.v.l->size() == vals.v.l->size();
    std::vector<int> seen(vals.v.l->size(), 0);
    double prev = 0;
    for (size_t k = 0; ok && k < o.v.l->size(); ++k) {
      const long long ix = (*o.v.l)[k].i;
      if ((*o.v.l)[k].t != Value::T::Int || ix < 0 || static_cast<size_t>(ix) >= seen.size() || seen[static_cast<size_t>(ix)]++) { ok = false; break; }
      const double v = static_cast<double>((*vals.v.l)[static_cast<size_t>(ix)].i);
      if (k > 0 && (d.fn[0] == '<' ? v < prev : v > prev)) ok = false;
      prev = v;
    }
    Report(ok, row, std::string("(vl-sort-i '") + d.list + " '" + d.fn + ")", "a permutation of the positions with ordered values", Show(o));
  }
  // ten distinct numbers from a linear congruential generator, ascending and descending, against an insertion sort of (value, index)
  std::vector<long long> v;
  std::string src = "(";
  long long x = 12345;
  for (int k = 0; k < 10; ++k) {
    x = (x * 1103515245LL + 12345LL) % 2147483648LL;
    v.push_back(x % 1000);
    src += std::to_string(v.back()) + " ";
  }
  src += ")";
  for (int asc = 0; asc < 2; ++asc) {
    std::vector<std::pair<long long, int>> pairs;
    for (int k = 0; k < 10; ++k) pairs.push_back({v[static_cast<size_t>(k)], k});
    for (size_t i = 1; i < pairs.size(); ++i) {   // insertion sort
      auto cur = pairs[i];
      size_t j = i;
      while (j > 0 && (asc ? pairs[j - 1].first > cur.first : pairs[j - 1].first < cur.first)) { pairs[j] = pairs[j - 1]; --j; }
      pairs[j] = cur;
    }
    std::string want = "(";
    for (size_t i = 0; i < pairs.size(); ++i) want += (i ? " " : "") + std::to_string(pairs[i].second);
    want += ")";
    bool distinct = true;
    for (size_t i = 0; i < v.size(); ++i) for (size_t j = i + 1; j < v.size(); ++j) if (v[i] == v[j]) distinct = false;
    if (distinct) ExpectPrinted(in, row, "(vl-sort-i '" + src + (asc ? " '<)" : " '>)"), want);
    else Report(true, row, "generated list has duplicates", "skipped", "");
  }
  // the list is untouched and the function is called with two elements each time
  Run(in, "(setq orig '(3 1 2)) (setq calls 0)");
  ExpectPrinted(in, row, "(vl-sort-i orig (lambda (a b) (setq calls (1+ calls)) (< a b)))", "(1 2 0)");
  ExpectPrinted(in, row, "orig", "(3 1 2)");
  ExpectT(in, row, "(> calls 0)");
  // refusals
  ExpectError(in, row, "(vl-sort-i 5 '<)");
  ExpectError(in, row, "(vl-sort-i \"abc\" '<)");
  ExpectError(in, row, "(vl-sort-i '(1 2))");
  ExpectError(in, row, "(vl-sort-i)");
  ExpectError(in, row, "(vl-sort-i '(1 2) '< 3)");
  ExpectErrorThen(in, row, "(vl-sort-i 5 '<)", "(vl-sort-i '(2 1) '<)", "(1 0)");
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-LISP-0099 acad_strlsort
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// D8-AUTOCAD-LISP-0099 (narrowed to the order of the code points of the text; a collation by language is not claimed): "acad_strlsort returns a list of strings
// sorted in code point (UTF-8 byte) order, so that every capital letter comes before every small letter, or nil if the argument is not a list of strings."
// Clauses: the sketch ("Jan" "Feb" "Mar") gives ("Feb" "Jan" "Mar"); the empty string comes first; a shorter string that is a prefix comes before the longer; capital
// letters come before small letters ("Zeta" before "alpha"); digits come before letters; equal strings are all kept (duplicates stay in the result); text
// outside ASCII follows the byte order of its UTF-8 form ("z" before "\xC3\xA9"); the input list is unchanged; nil and the empty list give nil; an argument that is not a
// list, or a list with any element that is not a string, gives nil (not an error); a wrong argument count is refused.
// Oracle: the lexicographic order of unsigned bytes, written out in the test as a comparison loop; the sketch is the calendar order of the three names F < J < M.
bool RefLess(const std::string& a, const std::string& b) {
  const size_t n = std::min(a.size(), b.size());
  for (size_t i = 0; i < n; ++i) {
    const unsigned char x = static_cast<unsigned char>(a[i]), y = static_cast<unsigned char>(b[i]);
    if (x != y) return x < y;
  }
  return a.size() < b.size();
}

D8_EXTRA_TEST(Sq23ScriptLisp0099AcadStrlsort) {
  Interp in;
  const char* row = "LISP-0099 acad_strlsort";
  ExpectPrinted(in, row, "(acad_strlsort '(\"Jan\" \"Feb\" \"Mar\"))", "(\"Feb\" \"Jan\" \"Mar\")");
  ExpectPrinted(in, row, "(acad_strlsort '(\"b\" \"a\"))", "(\"a\" \"b\")");
  ExpectPrinted(in, row, "(acad_strlsort '(\"a\" \"b\"))", "(\"a\" \"b\")");
  ExpectPrinted(in, row, "(acad_strlsort '(\"c\" \"\" \"a\"))", "(\"\" \"a\" \"c\")");
  ExpectPrinted(in, row, "(acad_strlsort '(\"abc\" \"ab\" \"a\"))", "(\"a\" \"ab\" \"abc\")");
  ExpectPrinted(in, row, "(acad_strlsort '(\"alpha\" \"Zeta\"))", "(\"Zeta\" \"alpha\")");
  ExpectPrinted(in, row, "(acad_strlsort '(\"b\" \"B\" \"a\" \"A\"))", "(\"A\" \"B\" \"a\" \"b\")");
  ExpectPrinted(in, row, "(acad_strlsort '(\"a1\" \"1a\" \"A1\"))", "(\"1a\" \"A1\" \"a1\")");
  ExpectPrinted(in, row, "(acad_strlsort '(\"x\" \"x\" \"a\" \"x\"))", "(\"a\" \"x\" \"x\" \"x\")");
  ExpectPrinted(in, row, "(acad_strlsort '(\"\xC3\xA9\" \"z\" \"e\"))", "(\"e\" \"z\" \"\xC3\xA9\")");
  ExpectPrinted(in, row, "(acad_strlsort '(\"b\"))", "(\"b\")");
  ExpectPrinted(in, row, "(acad_strlsort '(\"10\" \"9\" \"100\"))", "(\"10\" \"100\" \"9\")");
  ExpectNil(in, row, "(acad_strlsort nil)");
  ExpectNil(in, row, "(acad_strlsort '())");
  ExpectNil(in, row, "(acad_strlsort 5)");
  ExpectNil(in, row, "(acad_strlsort \"abc\")");
  ExpectNil(in, row, "(acad_strlsort 'a)");
  ExpectNil(in, row, "(acad_strlsort '(\"a\" 1))");
  ExpectNil(in, row, "(acad_strlsort '(1 \"a\"))");
  ExpectNil(in, row, "(acad_strlsort '(\"a\" nil))");
  ExpectNil(in, row, "(acad_strlsort '(\"a\" (\"b\")))");
  ExpectNil(in, row, "(acad_strlsort '(\"b\" \"a\" b))");
  Run(in, "(setq src '(\"q\" \"p\"))");
  ExpectPrinted(in, row, "(acad_strlsort src)", "(\"p\" \"q\")");
  ExpectPrinted(in, row, "src", "(\"q\" \"p\")");
  // a generated mixed list against the reference order
  const std::vector<std::string> words = {"zebra", "Zebra", "apple", "Apple", "apples", "app", "", "10", "9", "~", "!", "a b", "a_b", "a-b", "Ab", "aB", "\xC3\xA9", "\xE2\x82\xAC", "z", "Z"};
  std::string call = "(acad_strlsort '(";
  for (const std::string& w : words) call += Lit(w) + " ";
  call += "))";
  std::vector<std::string> ref = words;
  for (size_t i = 1; i < ref.size(); ++i) {   // insertion sort with RefLess
    std::string cur = ref[i];
    size_t j = i;
    while (j > 0 && RefLess(cur, ref[j - 1])) { ref[j] = ref[j - 1]; --j; }
    ref[j] = cur;
  }
  std::string want = "(";
  for (size_t i = 0; i < ref.size(); ++i) want += (i ? " " : "") + Lit(ref[i]);
  want += ")";
  ExpectPrinted(in, row, call, want);
  ExpectError(in, row, "(acad_strlsort)");
  ExpectError(in, row, "(acad_strlsort '(\"a\") '(\"b\"))");
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-LISP-0357 vl-string-elt, 0359 vl-string-mismatch, 0364 vl-string-translate, 0366 vl-symbol-name
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// D8-AUTOCAD-LISP-0357: "vl-string-elt returns the character code at a zero-based position in a string (Unicode range 1-65536) and raises an error when the
// position is outside the string."
// Clauses: the sketch (vl-string-elt "abc" 1) = 98; the first position 0 and the last position length-1 work; the code is the Unicode code point (U+00E9 gives
// 233, U+20AC gives 8364) and the position counts characters, not bytes ("a\xE2\x82\xAC" "b" has "b" at position 2); a position equal to the length, above it, or negative
// is refused, so is any position of the empty string; a position or string of the wrong type, and a wrong argument count, are refused; the result is an integer.
// Oracle: the ASCII table (a = 97, b = 98, c = 99, A = 65, space = 32) and the Unicode code charts (e acute U+00E9 = 233, euro sign U+20AC = 8364, greek small
// alpha U+03B1 = 945).
D8_EXTRA_TEST(Sq23ScriptLisp0357VlStringElt) {
  Interp in;
  const char* row = "LISP-0357 vl-string-elt";
  ExpectInt(in, row, "(vl-string-elt \"abc\" 1)", 98);
  ExpectInt(in, row, "(vl-string-elt \"abc\" 0)", 97);
  ExpectInt(in, row, "(vl-string-elt \"abc\" 2)", 99);
  ExpectInt(in, row, "(vl-string-elt \"A\" 0)", 65);
  ExpectInt(in, row, "(vl-string-elt \" \" 0)", 32);
  ExpectInt(in, row, "(vl-string-elt \"xyz0\" 3)", 48);
  ExpectInt(in, row, "(vl-string-elt \"\xC3\xA9\" 0)", 233);
  ExpectInt(in, row, "(vl-string-elt \"\xE2\x82\xAC\" 0)", 8364);
  ExpectInt(in, row, "(vl-string-elt \"\xCE\xB1\" 0)", 945);
  ExpectInt(in, row, "(vl-string-elt \"a\xE2\x82\xAC" "b\" 0)", 97);
  ExpectInt(in, row, "(vl-string-elt \"a\xE2\x82\xAC" "b\" 1)", 8364);
  ExpectInt(in, row, "(vl-string-elt \"a\xE2\x82\xAC" "b\" 2)", 98);
  ExpectInt(in, row, "(vl-string-elt \"\xC3\xA9\xC3\xA9\xC3\xA9\" 2)", 233);
  ExpectT(in, row, "(= (type (vl-string-elt \"abc\" 0)) 'INT)");
  ExpectError(in, row, "(vl-string-elt \"abc\" 5)");
  ExpectError(in, row, "(vl-string-elt \"abc\" 3)");
  ExpectError(in, row, "(vl-string-elt \"abc\" -1)");
  ExpectError(in, row, "(vl-string-elt \"a\xE2\x82\xAC" "b\" 3)");
  ExpectError(in, row, "(vl-string-elt \"\" 0)");
  ExpectError(in, row, "(vl-string-elt 5 0)");
  ExpectError(in, row, "(vl-string-elt \"abc\" 1.0)");
  ExpectError(in, row, "(vl-string-elt \"abc\" \"1\")");
  ExpectError(in, row, "(vl-string-elt nil 0)");
  ExpectError(in, row, "(vl-string-elt \"abc\")");
  ExpectError(in, row, "(vl-string-elt)");
  ExpectError(in, row, "(vl-string-elt \"abc\" 1 2)");
  ExpectErrorThen(in, row, "(vl-string-elt \"abc\" 9)", "(vl-string-elt \"abc\" 1)", "98");
}

// D8-AUTOCAD-LISP-0359: "vl-string-mismatch returns how many leading characters two strings share, comparing from optional start positions in each, with an
// optional flag for case-insensitive comparison and correct counting of Unicode characters."
// Clauses: the sketch (vl-string-mismatch "abcdef" "abcxyz") = 3; equal strings give the length; no common start gives 0; one string a prefix of the other gives the
// shorter length; either string empty gives 0; the third and fourth arguments are start positions (characters, from 0) in the first and the second string, nil
// meaning 0: ("xxabcd" "abcz" 2 0) = 3, ("abc" "xxabc" 0 2) = 3, both shifted; with the fifth argument non-nil the ASCII letters match without regard to case ("ABC"
// "abcd" 0 0 T) = 3, but without it they do not ("ABC" "abcd") = 0, and case is still compared when the flag is nil; characters are counted as characters, not bytes
// (two strings sharing "a" "e acute" "euro" give 3 not 6) and start positions count characters; a start position beyond the end of the string, or negative, is
// refused; a start position equal to the length gives 0; non-string arguments, a non-integer position and a wrong argument count are refused.
// Oracle: counting characters of the literals by hand.
D8_EXTRA_TEST(Sq23ScriptLisp0359VlStringMismatch) {
  Interp in;
  const char* row = "LISP-0359 vl-string-mismatch";
  ExpectInt(in, row, "(vl-string-mismatch \"abcdef\" \"abcxyz\")", 3);
  ExpectInt(in, row, "(vl-string-mismatch \"VL-FILE-DIRECTORY-P\" \"VL-FILE-SIZE\")", 8);
  ExpectInt(in, row, "(vl-string-mismatch \"abc\" \"abc\")", 3);
  ExpectInt(in, row, "(vl-string-mismatch \"abc\" \"xbc\")", 0);
  ExpectInt(in, row, "(vl-string-mismatch \"ab\" \"abcd\")", 2);
  ExpectInt(in, row, "(vl-string-mismatch \"abcd\" \"ab\")", 2);
  ExpectInt(in, row, "(vl-string-mismatch \"\" \"abc\")", 0);
  ExpectInt(in, row, "(vl-string-mismatch \"abc\" \"\")", 0);
  ExpectInt(in, row, "(vl-string-mismatch \"\" \"\")", 0);
  ExpectInt(in, row, "(vl-string-mismatch \"abcz\" \"abcy\")", 3);
  // start positions
  ExpectInt(in, row, "(vl-string-mismatch \"xxabcd\" \"abcz\" 2 0)", 3);
  ExpectInt(in, row, "(vl-string-mismatch \"abc\" \"xxabc\" 0 2)", 3);
  ExpectInt(in, row, "(vl-string-mismatch \"xabc\" \"yabc\" 1 1)", 3);
  ExpectInt(in, row, "(vl-string-mismatch \"xabc\" \"yabc\" 0 0)", 0);
  ExpectInt(in, row, "(vl-string-mismatch \"abcd\" \"abcd\" 1 0)", 0);
  ExpectInt(in, row, "(vl-string-mismatch \"abcabc\" \"abc\" 3 nil)", 3);
  ExpectInt(in, row, "(vl-string-mismatch \"abc\" \"xabc\" nil 1)", 3);
  ExpectInt(in, row, "(vl-string-mismatch \"abc\" \"abc\" 3 0)", 0);
  ExpectInt(in, row, "(vl-string-mismatch \"abc\" \"abc\" 0 3)", 0);
  ExpectInt(in, row, "(vl-string-mismatch \"abc\" \"abc\" 2 2)", 1);
  // case
  ExpectInt(in, row, "(vl-string-mismatch \"ABC\" \"abcd\" 0 0 T)", 3);
  ExpectInt(in, row, "(vl-string-mismatch \"ABC\" \"abcd\")", 0);
  ExpectInt(in, row, "(vl-string-mismatch \"ABC\" \"abcd\" 0 0 nil)", 0);
  ExpectInt(in, row, "(vl-string-mismatch \"ABC\" \"abc\" nil nil T)", 3);
  ExpectInt(in, row, "(vl-string-mismatch \"aBc\" \"AbC\" 0 0 T)", 3);
  ExpectInt(in, row, "(vl-string-mismatch \"aBc\" \"AbX\" 0 0 T)", 2);
  ExpectInt(in, row, "(vl-string-mismatch \"a1\" \"A2\" 0 0 T)", 1);
  ExpectInt(in, row, "(vl-string-mismatch \"@\" \"`\" 0 0 T)", 0);    // 0x40 and 0x60: not letters
  ExpectInt(in, row, "(vl-string-mismatch \"[\" \"{\" 0 0 T)", 0);
  ExpectInt(in, row, "(vl-string-mismatch \"Zz\" \"zZ\" 0 0 T)", 2);
  // Unicode characters are counted as characters
  ExpectInt(in, row, "(vl-string-mismatch \"a\xC3\xA9\xE2\x82\xAC" "x\" \"a\xC3\xA9\xE2\x82\xAC" "y\")", 3);
  ExpectInt(in, row, "(vl-string-mismatch \"\xC3\xA9\" \"\xC3\xA8\")", 0);
  ExpectInt(in, row, "(vl-string-mismatch \"\xC3\xA9\xC3\xA9\" \"\xC3\xA9\xC3\xA9\")", 2);
  ExpectInt(in, row, "(vl-string-mismatch \"a\xE2\x82\xAC" "b\" \"\xE2\x82\xAC" "b\" 1 0)", 2);
  ExpectInt(in, row, "(vl-string-mismatch \"\xE2\x82\xAC" "b\" \"c\xE2\x82\xAC" "b\" 0 1)", 2);
  ExpectInt(in, row, "(vl-string-mismatch \"\xE2\x82\xAC\xE2\x82\xAC\" \"\xE2\x82\xAC\" 1 0)", 1);
  // refusals
  ExpectError(in, row, "(vl-string-mismatch \"abc\" \"abc\" 4 0)");
  ExpectError(in, row, "(vl-string-mismatch \"abc\" \"abc\" 0 4)");
  ExpectError(in, row, "(vl-string-mismatch \"abc\" \"abc\" -1 0)");
  ExpectError(in, row, "(vl-string-mismatch \"abc\" \"abc\" 0 -1)");
  ExpectError(in, row, "(vl-string-mismatch \"a\xE2\x82\xAC\" \"a\" 3 0)");   // 2 characters long: position 3 is beyond the end
  ExpectError(in, row, "(vl-string-mismatch \"abc\" \"abc\" 1.0 0)");
  ExpectError(in, row, "(vl-string-mismatch 1 \"abc\")");
  ExpectError(in, row, "(vl-string-mismatch \"abc\" 1)");
  ExpectError(in, row, "(vl-string-mismatch \"abc\")");
  ExpectError(in, row, "(vl-string-mismatch)");
  ExpectError(in, row, "(vl-string-mismatch \"a\" \"a\" 0 0 T T)");
  ExpectErrorThen(in, row, "(vl-string-mismatch \"abc\" \"abc\" 9 0)", "(vl-string-mismatch \"abc\" \"abd\")", "2");
}

// D8-AUTOCAD-LISP-0364 (statement extended to say what happens when the destination set is shorter): "vl-string-translate replaces each character of a string found
// in a source set with the character at the same position in a destination set; a character whose position in the source set has no counterpart in a shorter
// destination set, and every character not in the source set, stays as it is."
// Clauses: the sketch (vl-string-translate "abc" "xyz" "aabbcc") = "xxyyzz"; characters not in the source set are unchanged; the empty string gives the empty
// string; an empty source set changes nothing; the replacement is one pass (the result of a replacement is not replaced again: "ab" to "bc" turns "a" into "b",
// not "c"); the comparison is case sensitive; a destination set shorter than the source set leaves the characters beyond it alone; extra characters in the
// destination set are unused; characters are Unicode characters, not bytes (an e acute is one character); non-string arguments and a wrong argument count are refused.
// Oracle: the definition position by position, written by hand for each literal.
D8_EXTRA_TEST(Sq23ScriptLisp0364VlStringTranslate) {
  Interp in;
  const char* row = "LISP-0364 vl-string-translate";
  ExpectStr(in, row, "(vl-string-translate \"abc\" \"xyz\" \"aabbcc\")", "xxyyzz");
  ExpectStr(in, row, "(vl-string-translate \"abc\" \"xyz\" \"cabbage-d\")", "zxyyxge-d");
  ExpectStr(in, row, "(vl-string-translate \"abc\" \"xyz\" \"hello\")", "hello");
  ExpectStr(in, row, "(vl-string-translate \"abc\" \"xyz\" \"\")", "");
  ExpectStr(in, row, "(vl-string-translate \"\" \"xyz\" \"abc\")", "abc");
  ExpectStr(in, row, "(vl-string-translate \".\" \"_\" \"a.b.c\")", "a_b_c");
  ExpectStr(in, row, "(vl-string-translate \"ab\" \"bc\" \"a\")", "b");
  ExpectStr(in, row, "(vl-string-translate \"ab\" \"bc\" \"ab\")", "bc");
  ExpectStr(in, row, "(vl-string-translate \"ab\" \"ba\" \"abab\")", "baba");
  ExpectStr(in, row, "(vl-string-translate \"a\" \"x\" \"A\")", "A");
  ExpectStr(in, row, "(vl-string-translate \"A\" \"x\" \"aAa\")", "axa");
  ExpectStr(in, row, "(vl-string-translate \"abc\" \"x\" \"abc\")", "xbc");
  ExpectStr(in, row, "(vl-string-translate \"abc\" \"\" \"abc\")", "abc");
  ExpectStr(in, row, "(vl-string-translate \"a\" \"xyz\" \"aaa\")", "xxx");
  ExpectStr(in, row, "(vl-string-translate \" \" \"_\" \"a b  c\")", "a_b__c");
  ExpectStr(in, row, "(vl-string-translate \"abc\" \"xyz\" \"abcabc\")", "xyzxyz");
  // Unicode characters
  ExpectStr(in, row, "(vl-string-translate \"\xC3\xA9\" \"e\" \"caf\xC3\xA9\")", "cafe");
  ExpectStr(in, row, "(vl-string-translate \"e\" \"\xC3\xA9\" \"cafe\")", "caf\xC3\xA9");
  ExpectStr(in, row, "(vl-string-translate \"\xC3\xA9\xE2\x82\xAC\" \"ab\" \"\xE2\x82\xAC\xC3\xA9\xE2\x82\xAC\")", "bab");
  ExpectError(in, row, "(vl-string-translate 1 \"xyz\" \"abc\")");
  ExpectError(in, row, "(vl-string-translate \"abc\" 1 \"abc\")");
  ExpectError(in, row, "(vl-string-translate \"abc\" \"xyz\" 1)");
  ExpectError(in, row, "(vl-string-translate \"abc\" \"xyz\" nil)");
  ExpectError(in, row, "(vl-string-translate \"abc\" \"xyz\")");
  ExpectError(in, row, "(vl-string-translate)");
  ExpectErrorThen(in, row, "(vl-string-translate 1 2 3)", "(vl-string-translate \"a\" \"b\" \"a\")", "\"b\"");
}

// D8-AUTOCAD-LISP-0366: "vl-symbol-name returns the uppercase name of a symbol as a string and raises a bad argument type error for non-symbols."
// Clauses: the sketch (vl-symbol-name 'my-var) = "MY-VAR"; a symbol written in any case gives the upper-case name; digits, hyphens, underscores, colons and asterisks
// in the name are kept; the symbol T gives "T"; the result is a string; a number, a string, a list and a built-in function value are refused with an error that says
// bad argument type and names symbolp; a wrong argument count is refused.
// Oracle: the language definition (symbol names are not case sensitive and are shown in upper case).
D8_EXTRA_TEST(Sq23ScriptLisp0366VlSymbolName) {
  Interp in;
  const char* row = "LISP-0366 vl-symbol-name";
  ExpectStr(in, row, "(vl-symbol-name 'my-var)", "MY-VAR");
  ExpectStr(in, row, "(vl-symbol-name 'a1)", "A1");
  ExpectStr(in, row, "(vl-symbol-name 't)", "T");
  ExpectStr(in, row, "(vl-symbol-name T)", "T");
  ExpectStr(in, row, "(vl-symbol-name 'AbC)", "ABC");
  ExpectStr(in, row, "(vl-symbol-name 'abc)", "ABC");
  ExpectStr(in, row, "(vl-symbol-name 'ABC)", "ABC");
  ExpectStr(in, row, "(vl-symbol-name 'c:foo)", "C:FOO");
  ExpectStr(in, row, "(vl-symbol-name '*error*)", "*ERROR*");
  ExpectStr(in, row, "(vl-symbol-name 'x_1-2)", "X_1-2");
  ExpectStr(in, row, "(vl-symbol-name 'z)", "Z");
  ExpectStr(in, row, "(vl-symbol-name (read \"hello\"))", "HELLO");
  ExpectStr(in, row, "(vl-symbol-name (car '(some-name other)))", "SOME-NAME");
  ExpectStr(in, row, "(vl-symbol-name 'car)", "CAR");
  ExpectT(in, row, "(= (type (vl-symbol-name 'a)) 'STR)");
  ExpectErrorHas(in, row, "(vl-symbol-name 1)", "bad argument type");
  ExpectErrorHas(in, row, "(vl-symbol-name 1)", "symbolp");
  ExpectErrorHas(in, row, "(vl-symbol-name \"abc\")", "bad argument type");
  ExpectErrorHas(in, row, "(vl-symbol-name 2.5)", "symbolp");
  ExpectErrorHas(in, row, "(vl-symbol-name '(a))", "bad argument type");
  ExpectError(in, row, "(vl-symbol-name)");
  ExpectError(in, row, "(vl-symbol-name 'a 'b)");
  ExpectErrorThen(in, row, "(vl-symbol-name 1)", "(vl-symbol-name 'ok)", "\"OK\"");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
