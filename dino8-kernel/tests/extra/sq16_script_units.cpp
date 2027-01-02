// SQ16 script squad: number formatting of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary): rtos. The expected strings
// are worked out in the comments from the definition of each linear-units mode (scientific, decimal, engineering, architectural, fractional; the drawing
// unit of modes 3 to 5 is the inch) and never taken from a run of the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

#include "sq11_script_harness.h"

namespace {

using namespace sq12;

// D8-AUTOCAD-LISP-0266: "rtos, which converts a number to a string using a linear-units mode (1 scientific, 2 decimal, 3 engineering, 4 architectural,
// 5 fractional) and precision, defaulting to the current LUNITS and LUPREC."
// Clauses: mode 1 is mantissa and a two-digit signed exponent with the precision as digits after the point; mode 2 is fixed decimals; mode 3 is whole
// feet and decimal inches (12 inches to a foot) with the precision as decimals of an inch; mode 4 is feet, inches and a reduced fraction of an inch with
// denominators of 2^precision; mode 5 is units and a reduced fraction of 2^precision; negative numbers carry a leading minus (also zero rounding away
// the sign); rounding carries over (11.999 inches to two decimals is a whole foot); with no mode or no precision (or nil) the system variables LUNITS and
// LUPREC apply, 2 and 4 when the host has none; a mode outside 1 to 5, a precision outside 0 to 16 (outside 0 to 8 for modes 4 and 5), a non-number and a
// wrong argument count are refused.
// Oracle (the definitions, worked by hand):
//   1 scientific: 17.5 = 1.75 * 10^1 -> "1.75E+01" (two decimals); 0.0005 = 5 * 10^-4 -> "5.00E-04"; 12345.678 = 1.2345678 * 10^4 -> "1.235E+04" (three);
//   2 decimal: 17.5 -> "17.50"; -3.14159 -> "-3.142" (three decimals); 2.6 -> "3" and 2.4 -> "2" (no decimals);
//   3 engineering: 17.5 in = 1 ft 5.5 in -> "1'-5.50\""; 12 in -> "1'-0.00\""; 144.25 in = 12 ft 0.25 in -> "12'-0.25\""; 11.999 in = 12.00 in -> "1'-0.00\"";
//   4 architectural: 17.5 in = 1 ft 5 2/4 in -> "1'-5 1/2\"" (quarters); 17.25 -> "1'-5 1/4\""; 17 -> "1'-5\""; 100 in = 8 ft 4 in -> "8'-4\"";
//     0.5 in (halves) -> "0'-0 1/2\""; 17.6 with no fractions (precision 0) is 18 in -> "1'-6\""; 17.1 with eighths (precision 3) -> 137/8 = 17 1/8 -> "1'-5 1/8\"";
//   5 fractional: 17.5 -> "17 1/2"; 17 -> "17"; 0.25 -> "1/4"; 17.125 with eighths (precision 3) -> "17 1/8".
D8_EXTRA_TEST(Sq16ScriptLisp0266Rtos) {
  Interp in;
  const char* row = "LISP-0266 rtos";
  // Mode 1.
  ExpectStr(in, row, "(rtos 17.5 1 2)", "1.75E+01");
  ExpectStr(in, row, "(rtos 0.0005 1 2)", "5.00E-04");
  ExpectStr(in, row, "(rtos 12345.678 1 3)", "1.235E+04");
  ExpectStr(in, row, "(rtos -17.5 1 2)", "-1.75E+01");
  ExpectStr(in, row, "(rtos 0 1 2)", "0.00E+00");
  ExpectStr(in, row, "(rtos 7 1 0)", "7E+00");
  ExpectStr(in, row, "(rtos 1e100 1 1)", "1.0E+100");
  // Mode 2.
  ExpectStr(in, row, "(rtos 17.5 2 2)", "17.50");
  ExpectStr(in, row, "(rtos -3.14159 2 3)", "-3.142");
  ExpectStr(in, row, "(rtos 2.6 2 0)", "3");
  ExpectStr(in, row, "(rtos 2.4 2 0)", "2");
  ExpectStr(in, row, "(rtos 0 2 3)", "0.000");
  ExpectStr(in, row, "(rtos 5 2 1)", "5.0");                              // an integer argument works
  ExpectStr(in, row, "(rtos 0.125 2 3)", "0.125");
  // Mode 3.
  ExpectStr(in, row, "(rtos 17.5 3 2)", "1'-5.50\"");
  ExpectStr(in, row, "(rtos 12 3 2)", "1'-0.00\"");
  ExpectStr(in, row, "(rtos 144.25 3 2)", "12'-0.25\"");
  ExpectStr(in, row, "(rtos 11.999 3 2)", "1'-0.00\"");
  ExpectStr(in, row, "(rtos 0.5 3 1)", "0'-0.5\"");
  ExpectStr(in, row, "(rtos 17.6 3 0)", "1'-6\"");
  ExpectStr(in, row, "(rtos -17.5 3 2)", "-1'-5.50\"");
  ExpectStr(in, row, "(rtos 6 3 3)", "0'-6.000\"");
  // Mode 4.
  ExpectStr(in, row, "(rtos 17.5 4 2)", "1'-5 1/2\"");
  ExpectStr(in, row, "(rtos 17.25 4 2)", "1'-5 1/4\"");
  ExpectStr(in, row, "(rtos 17 4 2)", "1'-5\"");
  ExpectStr(in, row, "(rtos 100 4 2)", "8'-4\"");
  ExpectStr(in, row, "(rtos 0.5 4 1)", "0'-0 1/2\"");
  ExpectStr(in, row, "(rtos 17.6 4 0)", "1'-6\"");
  ExpectStr(in, row, "(rtos 17.125 4 3)", "1'-5 1/8\"");
  ExpectStr(in, row, "(rtos 17.75 4 2)", "1'-5 3/4\"");
  ExpectStr(in, row, "(rtos -17.5 4 2)", "-1'-5 1/2\"");
  ExpectStr(in, row, "(rtos 0 4 2)", "0'-0\"");
  // Mode 5.
  ExpectStr(in, row, "(rtos 17.5 5 2)", "17 1/2");
  ExpectStr(in, row, "(rtos 17 5 2)", "17");
  ExpectStr(in, row, "(rtos 0.25 5 2)", "1/4");
  ExpectStr(in, row, "(rtos 17.125 5 3)", "17 1/8");
  ExpectStr(in, row, "(rtos 17.3 5 1)", "17 1/2");                       // halves: 17.3 * 2 = 34.6 -> 35 -> 17 1/2
  ExpectStr(in, row, "(rtos -0.25 5 2)", "-1/4");
  ExpectStr(in, row, "(rtos 0 5 2)", "0");
  // A negative number that rounds to zero loses its sign (modes 3 to 5).
  ExpectStr(in, row, "(rtos -0.001 3 2)", "0'-0.00\"");
  ExpectStr(in, row, "(rtos -0.001 4 2)", "0'-0\"");
  ExpectStr(in, row, "(rtos -0.001 5 2)", "0");
  // Precision up to 8 (a 256th) for the fractional modes.
  ExpectStr(in, row, "(rtos 17.5 4 8)", "1'-5 1/2\"");
  ExpectStr(in, row, "(rtos 17.5 5 8)", "17 1/2");
  ExpectStr(in, row, "(rtos 17.00390625 5 8)", "17 1/256");
  ExpectError(in, row, "(rtos 17.5 4 9)");
  ExpectError(in, row, "(rtos 17.5 5 9)");
  // Defaults: LUNITS 2 and LUPREC 4 without a host.
  ExpectStr(in, row, "(rtos 17.5)", "17.5000");
  ExpectStr(in, row, "(rtos 17.5 nil)", "17.5000");
  ExpectStr(in, row, "(rtos 17.5 nil nil)", "17.5000");
  ExpectStr(in, row, "(rtos 17.5 1)", "1.7500E+01");
  ExpectStr(in, row, "(rtos 17.5 2 nil)", "17.5000");
  ExpectStr(in, row, "(rtos 17.5 nil 1)", "17.5");
  // The system variables apply when the host has them.
  sq11::SysVars vars;
  vars.vars["LUNITS"] = 4;
  vars.vars["LUPREC"] = 2;
  vars.Attach(in);
  ExpectStr(in, row, "(rtos 17.5)", "1'-5 1/2\"");
  ExpectStr(in, row, "(rtos 17.5 nil nil)", "1'-5 1/2\"");
  ExpectStr(in, row, "(rtos 17.5 2)", "17.50");                           // the mode given, the precision from LUPREC
  ExpectStr(in, row, "(rtos 17.5 nil 1)", "1'-5 1/2\"");                  // the precision given (halves), the mode from LUNITS
  ExpectStr(in, row, "(rtos 17.3 nil 1)", "1'-5 1/2\"");                  // 17.3 to halves: 34.6 -> 35 -> 1'-5 1/2"
  ExpectStr(in, row, "(rtos 17.5 3)", "1'-5.50\"");
  vars.vars["LUNITS"] = 1;
  vars.vars["LUPREC"] = 3;
  ExpectStr(in, row, "(rtos 17.5)", "1.750E+01");
  // Refusals.
  ExpectError(in, row, "(rtos 17.5 0 2)");
  ExpectError(in, row, "(rtos 17.5 6 2)");
  ExpectError(in, row, "(rtos 17.5 -1 2)");
  ExpectError(in, row, "(rtos 17.5 2 -1)");
  ExpectError(in, row, "(rtos 17.5 2 17)");
  ExpectStr(in, row, "(rtos 17.5 2 16)", "17.5000000000000000");
  ExpectError(in, row, "(rtos \"17.5\" 2 2)");
  ExpectError(in, row, "(rtos nil 2 2)");
  ExpectError(in, row, "(rtos 17.5 2.0 2)");
  ExpectError(in, row, "(rtos 17.5 2 2.0)");
  ExpectError(in, row, "(rtos 17.5 \"2\" 2)");
  ExpectErrorHas(in, row, "(rtos)", "too few");
  ExpectError(in, row, "(rtos 17.5 2 2 1)");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
