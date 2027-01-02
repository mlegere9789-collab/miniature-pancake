// SQ20 repair squad r1: added assertions for rows put on QC hold by the mutation gate (script runtime). Expectations are written from the row statements.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

#include <cmath>
#include <cstdio>

namespace {

using namespace sq12;

// D8-AUTOCAD-LISP-0302 trans: the refusal of a coordinate system code says which kind of code was refused. An integer other than 0 or 1 is named as an
// unsupported system (the code is part of the text); anything that is neither an integer nor an extrusion vector of three numbers is a type error that shows
// the offending value as the command line prints it (a string keeps its quotes, a short list keeps its two numbers).
D8_EXTRA_TEST(Sq20R1TransRefusalNamesTheOffendingCode) {
  Interp in;
  const char* row = "LISP-0302 trans (SQ20)";
  ExpectErrorHas(in, row, "(trans '(1 2 3) 2 0)", "coordinate system 2 is not supported");
  ExpectErrorHas(in, row, "(trans '(1 2 3) 0 -1)", "coordinate system -1 is not supported");
  ExpectErrorHas(in, row, "(trans '(1 2 3) 5 0)", "coordinate system 5 is not supported");
  ExpectErrorHas(in, row, "(trans '(1 2 3) \"0\" 0)", "extrusion vector in trans: \"0\"");
  ExpectErrorHas(in, row, "(trans '(1 2 3) 0 '(7 8))", "extrusion vector in trans: (7 8)");
  ExpectErrorHas(in, row, "(trans '(1 2 3) 0 '(0 0 0))", "zero extrusion vector");
  // The valid codes are not refused by that path.
  ExpectPoint(in, row, "(trans '(1 2 3) 0 1)", {1, 2, 3}, 1e-12);
}

// D8-AUTOCAD-LISP-0136 command and D8-AUTOCAD-LISP-0314 vl-cmdf: a command line that refuses the input is an error that names the command (the first piece) and
// not an argument; the numbers handed over keep 12 significant digits (a real of 16 digits is rounded to 12, an integer is written in full).
D8_EXTRA_TEST(Sq20R1CommandRefusalNamesTheCommandAndPiecesKeepTwelveDigits) {
  Interp in;
  const char* row = "LISP-0136/0314 command (SQ20)";
  std::vector<std::vector<std::string>> calls;
  bool accept = false;
  in.host.command = [&calls, &accept](const std::vector<std::string>& parts) {
    calls.push_back(parts);
    return accept;
  };
  ExpectErrorHas(in, row, "(command \"._line\" '(0 0) '(3 4))", "command failed: ._line");
  ExpectErrorHas(in, row, "(vl-cmdf \"_.circle\" '(5 4) 2)", "command failed: _.circle");
  ExpectErrorHas(in, row, "(command \"regen\")", "command failed: regen");
  accept = true;
  calls.clear();
  ExpectNil(in, row, "(command \"_.circle\" 123456789012345 0.1234567890123456 '(1.0000000000004 2))");
  Report(calls.size() == 1 && calls[0].size() == 4 && calls[0][1] == "123456789012345" && calls[0][2] == "0.123456789012" && calls[0][3] == "1,2",
         row, "digits", "the integer in full, 12 significant digits for a real (0.123456789012), the point 1,2 (1.0000000000004 rounds to 1 at 12 digits)", calls.empty() ? "no call" : calls[0][1] + " " + calls[0][2] + " " + calls[0][3]);
  // A bad value is refused with its printed form in the text, and starts nothing; a symbol is printed in upper case, as the command line prints symbols.
  calls.clear();
  ExpectErrorHas(in, row, "(command \"._circle\" 'center)", "CENTER");
  ExpectErrorHas(in, row, "(vl-cmdf \"._circle\" 'center)", "CENTER");
  Report(calls.empty(), row, "bad argument", "the command line was not called", std::to_string(calls.size()));
}

// D8-AUTOCAD-LISP-0302 trans: the arbitrary axis rule switches at 1/64 = 0.015625 of the UNIT extrusion vector's x and y components. For N = (a, 0, c) and (0, a, c) with
// a^2 + c^2 = 1: below the threshold (a = 0.0156) X = Wy x N, above it (a = 0.0157) X = Wz x N. Wy x (a,0,c) = (c, 0, -a) and Wz x (a,0,c) = (0, a, 0), unit length 1 after normalising
// (0,1,0); Wy x (0,a,c) = (c, 0, 0) and Wz x (0,a,c) = (-a, 0, 0) -> (-1, 0, 0). The point (1 0 0) of the object system is the X axis in world coordinates.
D8_EXTRA_TEST(Sq20R1TransAxisRuleSwitchesAtOneSixtyFourthOfTheUnitVector) {
  Interp in;
  const char* row = "LISP-0302 trans (SQ20)";
  auto fmt = [](double v) { char b[64]; std::snprintf(b, sizeof b, "%.17g", v); return std::string(b); };
  for (int pass = 0; pass < 2; ++pass) {
    const double lo = 0.0156, hi = 0.0157;
    for (int which = 0; which < 2; ++which) {
      const double a = which == 0 ? lo : hi, c = std::sqrt(1.0 - a * a);
      const std::string n = pass == 0 ? "'(" + fmt(a) + " 0 " + fmt(c) + ")" : "'(0 " + fmt(a) + " " + fmt(c) + ")";
      const std::string expr = "(trans '(1 0 0) " + n + " 0)";
      if (pass == 0) {
        if (which == 0) ExpectPoint(in, row, expr, {c, 0, -a}, 1e-12);
        else ExpectPoint(in, row, expr, {0, 1, 0}, 1e-12);
      } else {
        if (which == 0) ExpectPoint(in, row, expr, {1, 0, 0}, 1e-12);
        else ExpectPoint(in, row, expr, {-1, 0, 0}, 1e-12);
      }
    }
  }
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
