// SQ19 script squad: functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary) that gained or changed their implementation in
// this wave: trans, command and vl-cmdf, exit and quit, getcfg and setcfg, trace and untrace, vl-registry-descendents, vl-file-systime and the clean-up of the names
// vl-filename-mktemp hands out. One test per Parity Register row. Expected values are worked out in the comments from the row statements, from linear algebra (the
// arbitrary axis algorithm of the DXF reference) and from civil-calendar arithmetic, never from a run of the interpreter. Every test has negative controls.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#ifndef _WIN32
#include <unistd.h>
#include <utime.h>
#endif

namespace {

using namespace sq12;

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// trans
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// A host user coordinate system: origin O and the directions of the X and Y axes in world coordinates.
struct UcsHost {
  std::array<double, 3> o{0, 0, 0}, x{1, 0, 0}, y{0, 1, 0};
  bool give = true;
  void Attach(Interp& in) {
    in.host.ucs = [this](std::array<double, 3>& oo, std::array<double, 3>& xx, std::array<double, 3>& yy) {
      if (!give) return false;
      oo = o; xx = x; yy = y;
      return true;
    };
  }
};

// D8-AUTOCAD-LISP-0302 (narrowed): "trans converts a point, or with a non-nil displacement flag a displacement vector, between the world coordinate system (code 0),
// the user coordinate system (code 1: the one the host supplies, the world system when it supplies none) and the object coordinate system of an extrusion vector
// (a list of three numbers: the arbitrary axis algorithm), and refuses any other system code."
// Clauses: world to world is the identity; a point of two numbers has Z = 0; the result is three reals; without a user system code 1 is the world system; with a
// user system a point converts as O + x X + y Y + z Z (user to world) and the inverse (world to user); a displacement converts without the translation; the flag
// is any non-nil value (nil is the same as leaving it out); an extrusion (0 0 1) is the world system; (0 0 -1) mirrors X and Z; (1 0 0) takes X = world Y, Y = world Z,
// Z = world X; the extrusion vector need not be a unit vector; the 1/64 rule: both |Nx| and |Ny| below 1/64 choose X = Wy x N, otherwise X = Wz x N; two
// object systems convert through the world system; a code other than 0, 1 or a three-number list (2, 3, 5, -1, a string, a list of two numbers), a zero
// extrusion vector, a bad point and a wrong argument count are refused.
// Oracle (linear algebra, written out): UCS with origin (10 20 0), X = (0 1 0), Y = (-1 0 0) (a quarter turn about Z), Z = X x Y = (0 0 1): the user point (1 0 0)
// is world (10 21 0), (2 3 4) is (10 + 3*(-1), 20 + 2, 4) = (7 22 4); the displacement (1 0 0) is (0 1 0). UCS with origin (1 2 3), X = (1 0 0), Y = (0 0 1),
// Z = X x Y = (0 -1 0): the user point (5 6 7) is (1 + 5, 2 - 7, 3 + 6) = (6 -5 9). Extrusion (0 0 -1): X = Wy x N = (-1 0 0), Y = N x X = (0 1 0): OCS (x y z) is
// world (-x y -z). Extrusion (1 0 0): X = Wz x N = (0 1 0), Y = N x X = (0 0 1): OCS (x y z) is world (z x y), world (1 2 3) is OCS (2 3 1).
D8_EXTRA_TEST(Sq19ScriptLisp0302Trans) {
  Interp in;
  const char* row = "LISP-0302 trans";
  const double tol = 1e-12;
  // World to world, a 2D point, the result type.
  ExpectPoint(in, row, "(trans '(1 2 3) 0 0)", {1, 2, 3}, tol);
  ExpectPoint(in, row, "(trans '(1.5 -2 0.25) 0 0)", {1.5, -2, 0.25}, tol);
  ExpectPoint(in, row, "(trans '(4 5) 0 0)", {4, 5, 0}, tol);
  ExpectPoint(in, row, "(trans '(1 2 3) 1 0)", {1, 2, 3}, tol);                 // no host user system: the world system
  ExpectPoint(in, row, "(trans '(1 2 3) 0 1)", {1, 2, 3}, tol);
  ExpectPoint(in, row, "(trans '(1 2 3) 1 1)", {1, 2, 3}, tol);
  // A rotated user system.
  UcsHost u;
  u.o = {10, 20, 0}; u.x = {0, 1, 0}; u.y = {-1, 0, 0};
  u.Attach(in);
  ExpectPoint(in, row, "(trans '(1 0 0) 1 0)", {10, 21, 0}, tol);
  ExpectPoint(in, row, "(trans '(2 3 4) 1 0)", {7, 22, 4}, tol);
  ExpectPoint(in, row, "(trans '(1 0 0) 1 0 T)", {0, 1, 0}, tol);              // a displacement is not translated
  ExpectPoint(in, row, "(trans '(1 0 0) 1 0 nil)", {10, 21, 0}, tol);           // a nil flag is no flag
  ExpectPoint(in, row, "(trans '(1 0 0) 1 0 5)", {0, 1, 0}, tol);               // any non-nil value is the flag
  ExpectPoint(in, row, "(trans '(7 22 4) 0 1)", {2, 3, 4}, tol);                // the inverse
  ExpectPoint(in, row, "(trans '(10 21 0) 0 1)", {1, 0, 0}, tol);
  ExpectPoint(in, row, "(trans '(0 1 0) 0 1 T)", {1, 0, 0}, tol);
  ExpectPoint(in, row, "(trans '(0 0 0) 1 0)", {10, 20, 0}, tol);               // the user origin is the world point (10 20 0)
  ExpectPoint(in, row, "(trans '(10 20 0) 0 1)", {0, 0, 0}, tol);
  ExpectPoint(in, row, "(trans '(5 6) 1 0)", {10 - 6, 20 + 5, 0}, tol);         // a 2D point has z = 0
  u.o = {1, 2, 3}; u.x = {1, 0, 0}; u.y = {0, 0, 1};
  ExpectPoint(in, row, "(trans '(5 6 7) 1 0)", {6, -5, 9}, tol);
  ExpectPoint(in, row, "(trans '(6 -5 9) 0 1)", {5, 6, 7}, tol);
  ExpectPoint(in, row, "(trans '(5 6 7) 1 0 T)", {5, -7, 6}, tol);
  ExpectPoint(in, row, "(trans '(5 -7 6) 0 1 T)", {5, 6, 7}, tol);
  u.give = false;                                                                 // a host that has no user system: the world system
  ExpectPoint(in, row, "(trans '(5 6 7) 1 0)", {5, 6, 7}, tol);
  u.give = true;
  // Object systems of an extrusion vector.
  ExpectPoint(in, row, "(trans '(1 2 3) 0 '(0 0 1))", {1, 2, 3}, tol);
  ExpectPoint(in, row, "(trans '(1 2 3) '(0 0 1) 0)", {1, 2, 3}, tol);
  ExpectPoint(in, row, "(trans '(1 2 3) '(0 0 -1) 0)", {-1, 2, -3}, tol);
  ExpectPoint(in, row, "(trans '(1 2 3) 0 '(0 0 -1))", {-1, 2, -3}, tol);
  ExpectPoint(in, row, "(trans '(1 2 3) '(0 0 -5) 0)", {-1, 2, -3}, tol);       // not a unit vector
  ExpectPoint(in, row, "(trans '(1 2 3) '(1 0 0) 0)", {3, 1, 2}, tol);
  ExpectPoint(in, row, "(trans '(1 2 3) 0 '(1 0 0))", {2, 3, 1}, tol);
  ExpectPoint(in, row, "(trans '(1 2 3) '(0 0 -1) '(1 0 0))", {2, -3, -1}, tol);   // through the world system: (-1 2 -3) then OCS of (1 0 0)
  ExpectPoint(in, row, "(trans '(1 2 3) '(1 0 0) 1)", {2, -1, 1}, tol);        // OCS (1 2 3) is world (3 1 2); with the user system O = (1 2 3), X = (1 0 0), Y = (0 0 1), Z = (0 -1 0): (2 -1 -1) . axes = (2 -1 1)
  // The 1/64 rule: N = (0.015 0 1) takes X = Wy x N = (Nz 0 -Nx) = (1 0 -0.015) / |.|; N = (0.016 0 1) takes X = Wz x N = (-Ny Nx 0) = (0 1 0).
  {
    const double len = std::sqrt(1 + 0.015 * 0.015);
    ExpectPoint(in, row, "(trans '(1 0 0) '(0.015 0 1) 0)", {1 / len, 0, -0.015 / len}, 1e-12);
    ExpectPoint(in, row, "(trans '(1 0 0) '(0.016 0 1) 0)", {0, 1, 0}, 1e-12);
    ExpectPoint(in, row, "(trans '(1 0 0) '(0 0.015 1) 0)", {1, 0, 0}, 1e-12);      // Wy x N = (Nz 0 -Nx) = (1 0 0)
    ExpectPoint(in, row, "(trans '(1 0 0) '(0 0.016 1) 0)", {-1, 0, 0}, 1e-12);
    // Both components must be small: N = (0.1 0.015 1) is not close to Z, X = Wz x N = (-0.015 0.1 0) normalized.
    const double l2 = std::sqrt(0.015 * 0.015 + 0.1 * 0.1);
    ExpectPoint(in, row, "(trans '(1 0 0) '(0.1 0.015 1) 0)", {-0.015 / l2, 0.1 / l2, 0}, 1e-12);
    ExpectPoint(in, row, "(trans '(1 0 0) '(0.015 0.1 1) 0)", {-0.1 / l2, 0.015 / l2, 0}, 1e-12);
  }
  // Refusals.
  ExpectError(in, row, "(trans '(1 2 3) 2 0)");                                   // the display systems are not supported
  ExpectError(in, row, "(trans '(1 2 3) 0 3)");
  ExpectError(in, row, "(trans '(1 2 3) 5 0)");
  ExpectError(in, row, "(trans '(1 2 3) 0 -1)");
  ExpectError(in, row, "(trans '(1 2 3) \"0\" 0)");
  ExpectError(in, row, "(trans '(1 2 3) 0 '(0 0))");                              // an extrusion vector has three numbers
  ExpectError(in, row, "(trans '(1 2 3) 0 '(0 0 0))");
  ExpectError(in, row, "(trans '(1 2 3) '(0 0 \"1\") 0)");
  ExpectError(in, row, "(trans '(1) 0 0)");
  ExpectError(in, row, "(trans '(1 2 3 4) 0 0)");
  ExpectError(in, row, "(trans '(1 \"2\" 3) 0 0)");
  ExpectError(in, row, "(trans 5 0 0)");
  ExpectError(in, row, "(trans nil 0 0)");
  ExpectError(in, row, "(trans '(1 2 3) 0)");
  ExpectError(in, row, "(trans '(1 2 3) 0 0 T 1)");
  ExpectError(in, row, "(trans)");
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// command and vl-cmdf
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// A host command line that records every call and answers with `accept`.
struct CmdHost {
  std::vector<std::vector<std::string>> calls;
  bool accept = true;
  void Attach(Interp& in) {
    in.host.command = [this](const std::vector<std::string>& parts) {
      calls.push_back(parts);
      return accept;
    };
  }
};

// A command line piece that is a number: its value (the whole piece must be consumed).
bool PieceNumber(const std::string& s, double& out) {
  char* end = nullptr;
  out = std::strtod(s.c_str(), &end);
  return !s.empty() && end == s.c_str() + s.size();
}
// A point piece "x,y" or "x,y,z": its numbers.
std::vector<double> PiecePoint(const std::string& s) {
  std::vector<double> out;
  size_t start = 0;
  for (;;) {
    const size_t comma = s.find(',', start);
    double v = 0;
    if (!PieceNumber(s.substr(start, comma == std::string::npos ? std::string::npos : comma - start), v)) return {};
    out.push_back(v);
    if (comma == std::string::npos) break;
    start = comma + 1;
  }
  return out;
}


// Output the program has written (without a final line break) reaches the screen before the command line runs the command.
void CheckOutputBeforeCommand(Interp& in, CmdHost& h, const char* row, const char* fn) {
  std::vector<std::string> printed;
  std::vector<size_t> printed_at_call;
  in.host.print = [&printed](const std::string& line) { printed.push_back(line); };
  in.host.command = [&h, &printed, &printed_at_call](const std::vector<std::string>& parts) {
    printed_at_call.push_back(printed.size());
    h.calls.push_back(parts);
    return h.accept;
  };
  h.calls.clear();
  Run(in, std::string("(princ \"partial text\") (") + fn + " \"regen\")");
  Report(printed_at_call == std::vector<size_t>({1}) && printed == std::vector<std::string>({"partial text"}), row, "output before the command", "the text is shown before the command runs",
         std::to_string(printed.size()) + " lines, command saw " + std::to_string(printed_at_call.empty() ? 99 : printed_at_call[0]));
  in.host.print = nullptr;
  h.Attach(in);
}

// D8-AUTOCAD-LISP-0314 (narrowed): "vl-cmdf evaluates every argument first, runs the named command with the strings, numbers and points (two or three coordinates)
// supplied, a nil or empty string standing for Enter, and returns T; if an argument is bad (it fails to evaluate, or it is a list that is not a point) the command is not started at
// all; a command line that refuses the input is an error."
// Clauses: one call to the command line with the pieces in argument order; strings as written; integers and reals as numbers that read back to the value; a 2D
// point "x,y" and a 3D point "x,y,z"; "" and nil as the Enter piece ""; the result is T; an argument that fails to evaluate (division by zero), a one-number list, a
// four-number list, a list with a string, a symbol, a first argument that is not a non-empty string, and no argument at all start nothing (the command line is not
// called); a command line that answers no is an error; without a command line the call is refused.
// Oracle (the statement and the sketch): (vl-cmdf "._line" '(0 0) '(10 5) "") gives the pieces ._line, 0,0, 10,5 and the empty string; a number piece converts back with strtod.
// clause: D8-AUTOCAD-LISP-0314 c1
// clause: D8-AUTOCAD-LISP-0314 c2
// clause: D8-AUTOCAD-LISP-0314 c3
// clause: D8-AUTOCAD-LISP-0314 c4
// clause: D8-AUTOCAD-LISP-0314 c5
// clause: D8-AUTOCAD-LISP-0314 c6
D8_EXTRA_TEST(Sq19ScriptLisp0314VlCmdf) {
  Interp in;
  const char* row = "LISP-0314 vl-cmdf";
  ExpectError(in, row, "(vl-cmdf \"._line\")");                                   // no command line yet
  CmdHost h;
  h.Attach(in);
  ExpectT(in, row, "(vl-cmdf \"._line\" '(0 0) '(10 5) \"\")");
  Report(h.calls.size() == 1 && h.calls[0].size() == 4 && h.calls[0][0] == "._line" && PiecePoint(h.calls[0][1]) == std::vector<double>({0, 0}) &&
             PiecePoint(h.calls[0][2]) == std::vector<double>({10, 5}) && h.calls[0][3].empty(),
         row, "line, two points, Enter", "one call with the four pieces", std::to_string(h.calls.size()));
  h.calls.clear();
  ExpectT(in, row, "(vl-cmdf \"_.circle\" '(5.5 -4 2) \"_d\" 2.75 7 nil)");
  Report(h.calls.size() == 1 && h.calls[0].size() == 6, row, "circle", "six pieces", std::to_string(h.calls.empty() ? 0 : h.calls[0].size()));
  if (h.calls.size() == 1 && h.calls[0].size() == 6) {
    const std::vector<std::string>& c = h.calls[0];
    double d = 0;
    Report(c[0] == "_.circle", row, "name", "_.circle", c[0]);
    Report(PiecePoint(c[1]) == std::vector<double>({5.5, -4, 2}), row, "3D point", "x,y,z", c[1]);
    Report(c[2] == "_d", row, "option", "_d", c[2]);
    Report(PieceNumber(c[3], d) && d == 2.75, row, "real", "2.75", c[3]);
    Report(PieceNumber(c[4], d) && d == 7, row, "integer", "7", c[4]);
    Report(c[5].empty(), row, "nil", "Enter (the empty piece)", c[5]);
  }
  h.calls.clear();
  ExpectT(in, row, "(vl-cmdf \"_.line\" (list (+ 1 1) (/ 9 2.0)) \"-0.0000001\" 1e-7)");
  Report(h.calls.size() == 1 && h.calls[0].size() == 4 && PiecePoint(h.calls[0][1]) == std::vector<double>({2, 4.5}), row, "expressions are evaluated", "the point 2,4.5", "?");
  {
    double d = 0;
    Report(h.calls.size() == 1 && h.calls[0].size() == 4 && PieceNumber(h.calls[0][3], d) && d == 1e-7, row, "small real", "reads back as 1e-7", h.calls.empty() ? "" : h.calls[0].back());
  }
  // A real with many digits reads back to the same value (to 12 digits), also inside a point.
  h.calls.clear();
  ExpectT(in, row, "(vl-cmdf \"_.circle\" '(3.14159265358979 -2.71828182845905) 1234567.891)");
  Report(h.calls.size() == 1 && h.calls[0].size() == 3, row, "many digits", "three pieces", "?");
  if (h.calls.size() == 1 && h.calls[0].size() == 3) {
    const std::vector<double> pt = PiecePoint(h.calls[0][1]);
    double d = 0;
    Report(pt.size() == 2 && std::fabs(pt[0] - 3.14159265358979) < 1e-11 && std::fabs(pt[1] + 2.71828182845905) < 1e-11, row, "point digits", "x,y to 12 digits", h.calls[0][1]);
    Report(PieceNumber(h.calls[0][2], d) && std::fabs(d - 1234567.891) < 1e-6, row, "real digits", "1234567.891", h.calls[0][2]);
  }
  // Bad arguments start nothing.
  h.calls.clear();
  ExpectError(in, row, "(vl-cmdf \"._line\" '(0) '(1 1) \"\")");                   // a point needs two or three numbers
  ExpectError(in, row, "(vl-cmdf \"._line\" '(0 0) '(1 2 3 4) \"\")");
  ExpectError(in, row, "(vl-cmdf \"._line\" '(0 \"x\") \"\")");
  ExpectError(in, row, "(vl-cmdf \"._circle\" '(5 4) (/ 1 0))");                  // the evaluation of an argument fails
  ExpectError(in, row, "(vl-cmdf \"._circle\" (car 5) '(5 4))");
  ExpectError(in, row, "(vl-cmdf \"._circle\" 'center)");                          // a symbol is not a piece
  ExpectError(in, row, "(vl-cmdf \"\" '(0 0))");                                   // the first argument names the command
  ExpectError(in, row, "(vl-cmdf '(0 0) \"x\")");
  ExpectError(in, row, "(vl-cmdf 5)");
  ExpectErrorHas(in, row, "(vl-cmdf 5 \"x\")", "command failed: 5");                // the text names the first argument, as printed
  ExpectErrorHas(in, row, "(vl-cmdf '(\"a\") \"x\")", "command failed: (\"a\")");    // a string inside it keeps its quotes
  ExpectError(in, row, "(vl-cmdf nil)");
  ExpectError(in, row, "(vl-cmdf)");
  Report(h.calls.empty(), row, "bad arguments", "the command line was never called", std::to_string(h.calls.size()));
  // A refused command line.
  h.accept = false;
  ExpectError(in, row, "(vl-cmdf \"._line\" '(0 0))");
  Report(h.calls.size() == 1, row, "refused command", "the command line was called once", std::to_string(h.calls.size()));
  // The refusal names the command (the first piece), not a later piece.
  ExpectErrorHas(in, row, "(vl-cmdf \"._line\" '(0 0))", "command failed: ._line");
  h.accept = true;
  h.calls.clear();
  CheckOutputBeforeCommand(in, h, row, "vl-cmdf");
  h.calls.clear();
  // The result is T for a one-piece call too, and the interpreter goes on.
  ExpectT(in, row, "(vl-cmdf \"regen\")");
  Report(h.calls.size() == 1 && h.calls[0] == std::vector<std::string>({"regen"}), row, "one piece", "(regen)", "?");
  ExpectInt(in, row, "(+ 1 2)", 3);
}

// D8-AUTOCAD-LISP-0136 (narrowed): "(command arg ...) feeds the command name, strings (options), numbers and points of two or three coordinates as the successive
// responses of one command line call, a nil or empty string standing for Enter, and always returns nil; a bad argument starts nothing and a command line that refuses
// the input is an error."
// Clauses: as for vl-cmdf but the result is nil whatever the command; (command) with no argument is refused (the cancel of the active command is the split row).
// Oracle (the row sketch): (command "_.circle" "5,4" "_d" 2.75) gives the pieces _.circle, 5,4, _d, 2.75; a point list gives "x,y".
// clause: D8-AUTOCAD-LISP-0136 c1
// clause: D8-AUTOCAD-LISP-0136 c2
// clause: D8-AUTOCAD-LISP-0136 c3
// clause: D8-AUTOCAD-LISP-0136 c4
// clause: D8-AUTOCAD-LISP-0136 c5
// clause: D8-AUTOCAD-LISP-0136 c6
D8_EXTRA_TEST(Sq19ScriptLisp0136Command) {
  Interp in;
  const char* row = "LISP-0136 command";
  ExpectError(in, row, "(command \"_.circle\")");                                 // no command line
  CmdHost h;
  h.Attach(in);
  ExpectNil(in, row, "(command \"_.circle\" \"5,4\" \"_d\" 2.75)");
  Report(h.calls.size() == 1 && h.calls[0].size() == 4 && h.calls[0][0] == "_.circle" && h.calls[0][1] == "5,4" && h.calls[0][2] == "_d", row, "circle", "one call", "?");
  double d = 0;
  Report(h.calls.size() == 1 && h.calls[0].size() == 4 && PieceNumber(h.calls[0][3], d) && d == 2.75, row, "diameter", "2.75", "?");
  h.calls.clear();
  ExpectNil(in, row, "(command \"._line\" '(0 0) '(3 4 5) \"\" nil)");
  Report(h.calls.size() == 1 && h.calls[0].size() == 5 && PiecePoint(h.calls[0][1]) == std::vector<double>({0, 0}) &&
             PiecePoint(h.calls[0][2]) == std::vector<double>({3, 4, 5}) && h.calls[0][3].empty() && h.calls[0][4].empty(),
         row, "points and Enter", "the pieces ._line 0,0 3,4,5 '' ''", "?");
  h.calls.clear();
  ExpectNil(in, row, "(command \"_.circle\" '(3.14159265358979 -2.71828182845905) 1234567.891)");
  if (h.calls.size() == 1 && h.calls[0].size() == 3) {
    const std::vector<double> pt = PiecePoint(h.calls[0][1]);
    double d2 = 0;
    Report(pt.size() == 2 && std::fabs(pt[0] - 3.14159265358979) < 1e-11 && std::fabs(pt[1] + 2.71828182845905) < 1e-11, row, "point digits", "x,y to 12 digits", h.calls[0][1]);
    Report(PieceNumber(h.calls[0][2], d2) && std::fabs(d2 - 1234567.891) < 1e-6, row, "real digits", "1234567.891", h.calls[0][2]);
  } else {
    Report(false, row, "many digits", "three pieces", std::to_string(h.calls.size()));
  }
  h.calls.clear();
  ExpectNil(in, row, "(command \"_.zoom\" \"_e\")");
  Report(h.calls.size() == 1 && h.calls[0] == std::vector<std::string>({"_.zoom", "_e"}), row, "options", "(_.zoom _e)", "?");
  h.calls.clear();
  ExpectError(in, row, "(command \"._line\" '(0) \"\")");
  ExpectError(in, row, "(command \"._line\" '(1 2 3 4))");
  ExpectError(in, row, "(command \"._line\" '(\"a\" 1))");
  ExpectError(in, row, "(command \"._circle\" (/ 1 0))");
  ExpectError(in, row, "(command \"\" \"x\")");
  ExpectError(in, row, "(command 5 \"x\")");
  ExpectErrorHas(in, row, "(command 5 \"x\")", "command failed: 5");                   // the text names the first argument, as printed
  ExpectErrorHas(in, row, "(command '(\"a\") \"x\")", "command failed: (\"a\")");  // a string inside it keeps its quotes
  ExpectError(in, row, "(command \"._circle\" 'center)");
  ExpectError(in, row, "(command)");
  Report(h.calls.empty(), row, "bad arguments", "the command line was never called", std::to_string(h.calls.size()));
  h.accept = false;
  ExpectError(in, row, "(command \"._line\" \"0,0\")");
  // The refusal names the command (the first piece), not a later piece.
  ExpectErrorHas(in, row, "(command \"._circle\" \"5,4\" \"_d\")", "command failed: ._circle");
  h.accept = true;
  CheckOutputBeforeCommand(in, h, row, "command");
  ExpectNil(in, row, "(command \"regen\")");
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// exit and quit
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// The behaviour shared by exit and quit: the program stops where the call is, the error text is "quit / exit abort", an *error* function is called with it, it can be
// caught, the interpreter goes on afterwards, and the call takes no argument.
void CheckAbortFunction(const char* row, const char* fn) {
  Interp in;
  const std::string call = std::string("(") + fn + ")";
  Run(in, std::string("(defun f () (setq a 1) ") + call + " (setq b 2))");
  const Outcome o = Run(in, "(f)");
  Report(o.threw && o.what == "quit / exit abort", row, "(f)", "the error \"quit / exit abort\"", Show(o));
  ExpectInt(in, row, "a", 1);                                                      // what ran before the call took effect
  ExpectNil(in, row, "b");                                                         // the form after it did not run
  ExpectInt(in, row, "(+ 1 2)", 3);                                                // the interpreter is usable afterwards
  ExpectErrorHas(in, row, std::string("(progn (setq c 1) ") + call + " (setq c 2))", "quit / exit abort");
  ExpectInt(in, row, "c", 1);
  ExpectStr(in, row, std::string("(vl-catch-all-error-message (vl-catch-all-apply '") + fn + " nil))", "quit / exit abort");
  ExpectT(in, row, std::string("(vl-catch-all-error-p (vl-catch-all-apply '") + fn + " nil))");
  // Refusals: the call takes no argument.
  ExpectErrorHas(in, row, std::string("(") + fn + " 1)", "too many");
  ExpectErrorHas(in, row, std::string("(") + fn + " nil)", "too many");
  // An *error* function receives the text and the program stops quietly at the top level.
  Run(in, "(defun *error* (msg) (setq got msg))");
  ExpectNil(in, row, "(f)");
  ExpectStr(in, row, "got", "quit / exit abort");
  ExpectNil(in, row, "b");
  // The error handler of a function that did not abort is not called.
  Run(in, "(setq got nil)");
  ExpectInt(in, row, "(+ 2 2)", 4);
  ExpectNil(in, row, "got");
}

// D8-AUTOCAD-LISP-0166: "(exit), which aborts the running application, prints the quit/exit abort message and returns to the Command prompt."
// Clauses: see CheckAbortFunction (the later forms of the routine do not run; the message is "quit / exit abort"; the interpreter is usable afterwards).
D8_EXTRA_TEST(Sq19ScriptLisp0166Exit) { CheckAbortFunction("LISP-0166 exit", "exit"); }

// D8-AUTOCAD-LISP-0256: "quit, which aborts the running routine, reports the message quit/exit abort and returns control to the command prompt."
D8_EXTRA_TEST(Sq19ScriptLisp0256Quit) { CheckAbortFunction("LISP-0256 quit", "quit"); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// getcfg and setcfg
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// D8-AUTOCAD-LISP-0268: "setcfg, which stores a string under a configuration path AppData/application/section[/parameter...] (496 characters at most, no empty part,
// the first part AppData in any letter case, at least three parts) and returns the value written; nil for a path that is not valid."
// Clauses: the value written is returned; a second write to the same path (any letter case) replaces the value; paths of three and of four parts are separate
// entries; the empty string is a value; 496 characters are accepted, 497 refused; a path without the AppData first part, with fewer than three parts, with an
// empty part (a double or a trailing slash, a leading slash) or empty is refused with nil and stores nothing; a value or path that is not a string and a wrong
// argument count are errors.
// Oracle (the row sketch): (setcfg "AppData/TestApp/Setting" "x") returns "x" and getcfg then reads "x".
D8_EXTRA_TEST(Sq19ScriptLisp0268Setcfg) {
  Interp in;
  const char* row = "LISP-0268 setcfg";
  ExpectStr(in, row, "(setcfg \"AppData/TestApp/Setting\" \"x\")", "x");
  ExpectStr(in, row, "(getcfg \"AppData/TestApp/Setting\")", "x");
  ExpectStr(in, row, "(setcfg \"AppData/TestApp/Setting\" \"y\")", "y");
  ExpectStr(in, row, "(getcfg \"AppData/TestApp/Setting\")", "y");
  ExpectStr(in, row, "(setcfg \"appdata/testapp/setting\" \"z\")", "z");               // the same entry in another letter case
  ExpectStr(in, row, "(getcfg \"AppData/TestApp/Setting\")", "z");
  ExpectStr(in, row, "(setcfg \"APPDATA/TESTAPP/SETTING\" \"\")", "");                 // the empty string is a value
  ExpectStr(in, row, "(getcfg \"AppData/TestApp/Setting\")", "");
  ExpectStr(in, row, "(setcfg \"AppData/TestApp/Sec/Param\" \"four\")", "four");
  ExpectStr(in, row, "(setcfg \"AppData/TestApp/Sec\" \"three\")", "three");
  ExpectStr(in, row, "(getcfg \"AppData/TestApp/Sec/Param\")", "four");
  ExpectStr(in, row, "(getcfg \"AppData/TestApp/Sec\")", "three");
  ExpectStr(in, row, "(setcfg \"AppData/Other/Setting\" \"o\")", "o");
  ExpectStr(in, row, "(getcfg \"AppData/TestApp/Setting\")", "");                      // another application's entry is separate
  // The length limit: 496 characters are fine.
  Run(in, "(setq p490 \"AppData/a/\")");                                          // 10 characters, then 48 times 10
  Run(in, "(repeat 48 (setq p490 (strcat p490 \"0123456789\")))");
  ExpectInt(in, row, "(strlen p490)", 490);   // 10 + 480
  Run(in, "(setq p496 (strcat p490 \"yyyyyy\"))");
  Run(in, "(setq p497 (strcat p496 \"z\"))");
  ExpectInt(in, row, "(strlen p496)", 496);
  ExpectInt(in, row, "(strlen p497)", 497);
  ExpectStr(in, row, "(setcfg p496 \"long\")", "long");
  ExpectStr(in, row, "(getcfg p496)", "long");
  ExpectNil(in, row, "(setcfg p497 \"toolong\")");
  ExpectNil(in, row, "(getcfg p497)");
  // Invalid paths.
  ExpectNil(in, row, "(setcfg \"\" \"v\")");
  ExpectNil(in, row, "(setcfg \"TestApp/Setting\" \"v\")");                           // no AppData part
  ExpectNil(in, row, "(setcfg \"AppDat/TestApp/Setting\" \"v\")");
  ExpectNil(in, row, "(setcfg \"AppDataX/TestApp/Setting\" \"v\")");
  ExpectNil(in, row, "(setcfg \"AppData\" \"v\")");                                   // fewer than three parts
  ExpectNil(in, row, "(setcfg \"AppData/TestApp\" \"v\")");
  ExpectNil(in, row, "(setcfg \"AppData//Setting\" \"v\")");                          // an empty part
  ExpectNil(in, row, "(setcfg \"AppData/TestApp//\" \"v\")");
  ExpectNil(in, row, "(setcfg \"AppData/TestApp/Setting/\" \"v\")");
  ExpectNil(in, row, "(setcfg \"/AppData/TestApp/Setting\" \"v\")");
  ExpectNil(in, row, "(getcfg \"AppData/TestApp\")");                                 // nothing was stored by the refused calls
  ExpectNil(in, row, "(getcfg \"TestApp/Setting\")");
  // Errors.
  ExpectError(in, row, "(setcfg \"AppData/TestApp/Setting\" 8)");
  ExpectError(in, row, "(setcfg \"AppData/TestApp/Setting\" nil)");
  ExpectError(in, row, "(setcfg 'AppData/TestApp/Setting \"v\")");
  ExpectError(in, row, "(setcfg nil \"v\")");
  ExpectError(in, row, "(setcfg \"AppData/TestApp/Setting\")");
  ExpectError(in, row, "(setcfg \"AppData/TestApp/Setting\" \"v\" \"w\")");
  ExpectError(in, row, "(setcfg)");
  // Each interpreter has its own store.
  Interp other;
  ExpectNil(other, row, "(getcfg \"AppData/TestApp/Setting\")");
}

// D8-AUTOCAD-LISP-0178: "(getcfg cfgname) as an obsolete accessor for application data stored in the configuration file's AppData section (path of the form
// AppData/app/section/param, max 496 chars), returning the string or nil."
// Clauses: the string stored by setcfg under the path (compared without regard to letter case) is returned; a path never set is nil; a path that is not valid
// (no AppData first part, fewer than three parts, an empty part, empty, over 496 characters) is nil; an earlier value is replaced by a later one; a path that is
// not a string and a wrong argument count are errors.
// Oracle (the row sketch): after (setcfg "AppData/ArchStuff/WallThk" "8") the read gives "8" and an invalid name gives nil.
D8_EXTRA_TEST(Sq19ScriptLisp0178Getcfg) {
  Interp in;
  const char* row = "LISP-0178 getcfg";
  ExpectNil(in, row, "(getcfg \"AppData/ArchStuff/WallThk\")");                      // never set
  Run(in, "(setcfg \"AppData/ArchStuff/WallThk\" \"8\")");
  ExpectStr(in, row, "(getcfg \"AppData/ArchStuff/WallThk\")", "8");
  ExpectStr(in, row, "(getcfg \"APPDATA/ARCHSTUFF/WALLTHK\")", "8");
  ExpectStr(in, row, "(getcfg \"appdata/archstuff/wallthk\")", "8");
  ExpectNil(in, row, "(getcfg \"AppData/ArchStuff/WallThick\")");                    // another parameter
  ExpectNil(in, row, "(getcfg \"AppData/ArchStuff/Wall\")");
  ExpectNil(in, row, "(getcfg \"AppData/Other/WallThk\")");                          // another application
  Run(in, "(setcfg \"AppData/ArchStuff/WallThk\" \"12.5\")");
  ExpectStr(in, row, "(getcfg \"AppData/ArchStuff/WallThk\")", "12.5");
  Run(in, "(setcfg \"AppData/ArchStuff/Sec/Param\" \"deep\")");
  ExpectStr(in, row, "(getcfg \"AppData/ArchStuff/Sec/Param\")", "deep");
  ExpectNil(in, row, "(getcfg \"AppData/ArchStuff/Sec\")");                          // the longer path does not define the shorter one
  // A path that is not valid reads as nil even when a write to it was tried (setcfg refuses it): checked for each kind of invalid path.
  const char* invalid[] = {"ArchStuff/WallThk", "AppData/ArchStuff", "AppData", "AppData//WallThk", "AppData/ArchStuff//", "AppData/ArchStuff/WallThk/", "/AppData/ArchStuff/WallThk",
                           "AppDat/ArchStuff/WallThk", "Other/ArchStuff/WallThk", "", "AppData/"};
  for (const char* bad : invalid) {
    const std::string path = std::string("\"") + bad + "\"";
    Run(in, "(setcfg " + path + " \"v\")");
    ExpectNil(in, row, "(getcfg " + path + ")");
  }
  ExpectNil(in, row, "(getcfg \"AppData/ArchStuff/WallThk/Extra\")");
  Run(in, "(setq p \"AppData/a/\")");
  Run(in, "(repeat 48 (setq p (strcat p \"0123456789\")))");                         // 490 characters
  Run(in, "(setcfg (strcat p \"abcdef\") \"v\")");                                  // 496 characters: valid
  ExpectStr(in, row, "(getcfg (strcat p \"abcdef\"))", "v");
  Run(in, "(setcfg (strcat p \"abcdefg\") \"w\")");                                 // 497 characters: not valid, not stored
  ExpectNil(in, row, "(getcfg (strcat p \"abcdefg\"))");
  ExpectNil(in, row, "(getcfg (strcat p \"abcde\"))");                             // 495: valid, never set
  ExpectError(in, row, "(getcfg 5)");
  ExpectError(in, row, "(getcfg nil)");
  ExpectError(in, row, "(getcfg 'AppData)");
  ExpectError(in, row, "(getcfg)");
  ExpectError(in, row, "(getcfg \"AppData/ArchStuff/WallThk\" 1)");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
