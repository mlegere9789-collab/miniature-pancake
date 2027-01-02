// SQ23 script squad, batch A: functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary) that gained their implementation
// in this wave: acet-str-equal, vl-doc-set, acet-sys-keystate, vlax-curve-getFirstDeriv, (command) / (vl-cmdf) without arguments and vl-exit-with-value inside
// an *error* function. One test per Parity Register row. Expected values are written from the row statements, from the definition of string equality, bit
// arithmetic and calculus (the derivative of a parametrised curve), never from a run of the interpreter. Every test has negative controls.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <map>

namespace {

using namespace sq12;

constexpr double kPi = 3.14159265358979323846;

// A Lisp string literal for the bytes of s (quotes and backslashes escaped).
std::string Lit(const std::string& s) {
  std::string o = "\"";
  for (char c : s) {
    if (c == '"' || c == '\\') o += '\\';
    o += c;
  }
  return o + "\"";
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-LISP-0538 acet-str-equal
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// D8-AUTOCAD-LISP-0538 (narrowed to the ASCII letters; letters outside ASCII are the row D8-AUTOCAD-SPLITB-1301): "acet-str-equal tests two strings for equality,
// comparing the ASCII letters without regard to case by default or with case when the optional matchCase argument is non-nil, and returns T or nil."
// Clauses: equal text gives T and different text gives nil; by default "ABC" and "abc" are equal in every mixture of cases; with matchCase non-nil (any value that
// is not nil: T, 0, a string, a list) they differ and equal text with the same case is still equal; matchCase nil is the default; strings of different length
// differ (a prefix is not equal), the empty string equals only the empty string; digits, spaces and punctuation are significant and have no case; the result is
// exactly T or nil; a non-string argument and a wrong argument count are refused.
// Oracle: the definition of equality of two byte strings, with the letters A-Z identified with a-z when case is ignored. A separate reference function (a
// bit trick: bytes are equal, or both are ASCII letters and differ only in bit 0x20) judges every pair of the 62 letters and digits, a space and a hyphen, in both
// modes.
bool RefEqual(const std::string& a, const std::string& b, bool match_case) {
  if (a.size() != b.size()) return false;
  for (size_t k = 0; k < a.size(); ++k) {
    const unsigned char x = static_cast<unsigned char>(a[k]), y = static_cast<unsigned char>(b[k]);
    if (x == y) continue;
    const bool letters = std::isalpha(x) && std::isalpha(y);
    if (!match_case && letters && (x ^ y) == 0x20) continue;
    return false;
  }
  return true;
}

D8_EXTRA_TEST(Sq23ScriptLisp0538StrEqual) {
  Interp in;
  const char* row = "LISP-0538 acet-str-equal";
  // The sketch of the row, then the clauses one by one.
  ExpectT(in, row, "(acet-str-equal \"ABC\" \"abc\")");
  ExpectNil(in, row, "(acet-str-equal \"ABC\" \"abc\" T)");
  ExpectT(in, row, "(acet-str-equal \"abc\" \"abc\" T)");
  ExpectT(in, row, "(acet-str-equal \"abc\" \"abc\")");
  ExpectT(in, row, "(acet-str-equal \"aBc\" \"AbC\")");
  ExpectT(in, row, "(acet-str-equal \"Hello World\" \"hELLO wORLD\")");
  ExpectNil(in, row, "(acet-str-equal \"Hello World\" \"hELLO wORLD\" T)");
  ExpectT(in, row, "(acet-str-equal \"Hello World\" \"Hello World\" T)");
  // matchCase: nil is the default; any other value turns the case on
  ExpectT(in, row, "(acet-str-equal \"ABC\" \"abc\" nil)");
  ExpectNil(in, row, "(acet-str-equal \"ABC\" \"abc\" 0)");
  ExpectNil(in, row, "(acet-str-equal \"ABC\" \"abc\" 1)");
  ExpectNil(in, row, "(acet-str-equal \"ABC\" \"abc\" \"yes\")");
  ExpectNil(in, row, "(acet-str-equal \"ABC\" \"abc\" '(1))");
  ExpectT(in, row, "(acet-str-equal \"ABC\" \"ABC\" 0)");
  // different text, different length, empty strings
  ExpectNil(in, row, "(acet-str-equal \"abc\" \"abd\")");
  ExpectNil(in, row, "(acet-str-equal \"abc\" \"abcd\")");
  ExpectNil(in, row, "(acet-str-equal \"abcd\" \"abc\")");
  ExpectNil(in, row, "(acet-str-equal \"abc\" \"\")");
  ExpectNil(in, row, "(acet-str-equal \"\" \"abc\")");
  ExpectT(in, row, "(acet-str-equal \"\" \"\")");
  ExpectT(in, row, "(acet-str-equal \"\" \"\" T)");
  // digits, spaces and punctuation have no case: they must match exactly
  ExpectNil(in, row, "(acet-str-equal \"a1\" \"a2\")");
  ExpectNil(in, row, "(acet-str-equal \"a b\" \"ab\")");
  ExpectNil(in, row, "(acet-str-equal \"a-b\" \"a_b\")");
  ExpectNil(in, row, "(acet-str-equal \"@\" \"`\")");   // 0x40 and 0x60 differ by 0x20 but are not letters
  ExpectNil(in, row, "(acet-str-equal \"[\" \"{\")");   // 0x5B and 0x7B likewise
  ExpectNil(in, row, "(acet-str-equal \"A\" \"a \")");
  ExpectT(in, row, "(acet-str-equal \"x+y=1\" \"X+Y=1\")");
  // text outside ASCII is compared byte for byte
  ExpectT(in, row, "(acet-str-equal \"\xC3\xA9t\xC3\xA9\" \"\xC3\xA9T\xC3\xA9\")");
  ExpectNil(in, row, "(acet-str-equal \"\xC3\xA9\" \"e\")");
  // the result is exactly T or nil
  ExpectT(in, row, "(eq (acet-str-equal \"a\" \"A\") T)");
  ExpectT(in, row, "(null (acet-str-equal \"a\" \"b\"))");
  // refusals: types and counts
  ExpectError(in, row, "(acet-str-equal 1 \"a\")");
  ExpectError(in, row, "(acet-str-equal \"a\" 1)");
  ExpectError(in, row, "(acet-str-equal nil \"a\")");
  ExpectError(in, row, "(acet-str-equal \"a\" nil)");
  ExpectError(in, row, "(acet-str-equal 'a 'a)");
  ExpectError(in, row, "(acet-str-equal '(\"a\") '(\"a\"))");
  ExpectError(in, row, "(acet-str-equal \"a\")");
  ExpectError(in, row, "(acet-str-equal)");
  ExpectError(in, row, "(acet-str-equal \"a\" \"a\" T T)");
  ExpectErrorThen(in, row, "(acet-str-equal 1 2)", "(acet-str-equal \"q\" \"Q\")", "T");
  // every pair of 64 characters against the reference, in both modes
  const std::string chars = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -";
  int bad = 0, equal_ci = 0, equal_cs = 0;
  for (char x : chars) {
    for (char y : chars) {
      const std::string a(1, x), b(1, y);
      const bool want_ci = RefEqual(a, b, false), want_cs = RefEqual(a, b, true);
      equal_ci += want_ci;
      equal_cs += want_cs;
      const Outcome ci = Run(in, "(acet-str-equal " + Lit(a) + " " + Lit(b) + ")");
      const Outcome cs = Run(in, "(acet-str-equal " + Lit(a) + " " + Lit(b) + " T)");
      if (ci.threw || (ci.v.t == Value::T::True) != want_ci || (!want_ci && ci.v.t != Value::T::Nil)) ++bad;
      if (cs.threw || (cs.v.t == Value::T::True) != want_cs || (!want_cs && cs.v.t != Value::T::Nil)) ++bad;
    }
  }
  Report(bad == 0, row, "all 64 x 64 one-character pairs, both modes", "0 disagreements with the reference", std::to_string(bad));
  // the reference itself: 64 equal pairs with case, 64 + 2 x 26 without
  Report(equal_cs == 64 && equal_ci == 64 + 52, row, "the reference counts", "64 and 116", std::to_string(equal_cs) + " and " + std::to_string(equal_ci));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-LISP-0320 vl-doc-set
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// D8-AUTOCAD-LISP-0320: "vl-doc-set assigns a value to a named variable in the current document's namespace, returns that value, and behaves like set when
// already running in a document namespace."
// Clauses: (vl-doc-set 'sym value) returns the value itself (integer, real, string, list, nil, T) and afterwards the variable holds it, as read by the plain
// symbol, by eval, by vl-symbol-value and inside a function; a second assignment replaces the first; symbol names are not case sensitive; the symbol may be
// computed (read, car of a list); an assignment inside a function whose local variable has that name reaches the local one (the dynamic binding, exactly as set
// does) and leaves the global one alone; the runtime runs in the document namespace, so every outcome equals the outcome of set for the same arguments, errors
// included; a first argument that is not a symbol (string, number, list, nil, T) is refused; a wrong argument count is refused; a built-in function name is
// refused and the built-in keeps working; the constant pi can be assigned (as with set).
// Oracle: the definition of set (AutoLISP reference, the row's own anchor) and of dynamic scope: each case is run through set and through vl-doc-set in separate
// fresh interpreters; the expected outcome is written in the table.
struct DocSetCase {
  const char* setup;       // evaluated first
  const char* body;        // the assignment, with the function name FN
  const char* want_body;   // its printed result, "ERR" for an error
  const char* probe;       // evaluated afterwards
  const char* want_probe;  // its printed form
};

D8_EXTRA_TEST(Sq23ScriptLisp0320VlDocSet) {
  const char* row = "LISP-0320 vl-doc-set";
  const DocSetCase cases[] = {
      {"", "(FN 'a 5)", "5", "a", "5"},
      {"", "(FN 'b 2.5)", "2.5", "b", "2.5"},
      {"", "(FN 'c \"txt\")", "\"txt\"", "c", "\"txt\""},
      {"", "(FN 'd '(1 2 3))", "(1 2 3)", "d", "(1 2 3)"},
      {"(setq e 9)", "(FN 'e nil)", "nil", "e", "nil"},
      {"", "(FN 'f T)", "T", "f", "T"},
      {"(setq g 1)", "(FN 'g 2)", "2", "g", "2"},
      {"", "(FN 'HeLLo 7)", "7", "hello", "7"},
      {"", "(FN (read \"rd\") 8)", "8", "rd", "8"},
      {"", "(FN (car '(cc)) 3)", "3", "cc", "3"},
      {"", "(FN 'pi 3)", "3", "pi", "3"},
      {"(setq x 1)", "((lambda (/ x) (FN 'x 7) x))", "7", "x", "1"},   // the local x is assigned, the global stays 1
      {"(setq y 1) (defun fy (/ y) (FN 'y 5) y)", "(fy)", "5", "y", "1"},
      {"(defun fz () (FN 'zz 4) zz)", "(fz)", "4", "zz", "4"},
      {"", "(FN \"s\" 5)", "ERR", "(+ 1 1)", "2"},
      {"", "(FN 5 5)", "ERR", "(+ 1 1)", "2"},
      {"", "(FN '(a) 5)", "ERR", "(+ 1 1)", "2"},
      {"", "(FN nil 5)", "ERR", "(+ 1 1)", "2"},
      {"", "(FN T 5)", "ERR", "(+ 1 1)", "2"},
      {"", "(FN 'a)", "ERR", "(+ 1 1)", "2"},
      {"", "(FN)", "ERR", "(+ 1 1)", "2"},
      {"", "(FN 'a 1 2)", "ERR", "(+ 1 1)", "2"},
      {"", "(FN 'car 5)", "ERR", "(car '(7 8))", "7"},
      {"", "(FN 'strcat 5)", "ERR", "(strcat \"a\" \"b\")", "\"ab\""},
  };
  int cmp = 0;
  for (const DocSetCase& c : cases) {
    std::string seen[2];
    for (int which = 0; which < 2; ++which) {
      Interp in;
      std::string body = c.body, setup = c.setup;
      const std::string fn = which == 0 ? "set" : "vl-doc-set";
      for (size_t at; (at = body.find("FN")) != std::string::npos;) body.replace(at, 2, fn);
      for (size_t at; (at = setup.find("FN")) != std::string::npos;) setup.replace(at, 2, fn);
      Run(in, setup);
      const Outcome o = Run(in, body);
      const Outcome p = Run(in, c.probe);
      const std::string got_body = o.threw ? "ERR" : Interp::Format(o.v, true);
      const std::string got_probe = p.threw ? "ERR" : Interp::Format(p.v, true);
      seen[which] = got_body + " / " + got_probe;
      Report(got_body == c.want_body && got_probe == c.want_probe, row + std::string(which == 0 ? " (set)" : ""), body + " then " + c.probe,
             std::string(c.want_body) + " / " + c.want_probe, seen[which]);
    }
    cmp += seen[0] == seen[1] ? 0 : 1;
  }
  Report(cmp == 0, row, "all cases", "set and vl-doc-set agree", std::to_string(cmp));
  // the value returned is the value assigned
  Interp in;
  ExpectInt(in, row, "(vl-doc-set 'r1 42)", 42);
  ExpectReal(in, row, "(vl-doc-set 'r2 0.25)", 0.25, 0);
  ExpectStr(in, row, "(vl-doc-set 'r3 \"v\")", "v");
  ExpectPrinted(in, row, "(vl-doc-set 'r4 '(1 (2) \"x\"))", "(1 (2) \"x\")");
  ExpectNil(in, row, "(vl-doc-set 'r5 nil)");
  ExpectT(in, row, "(vl-doc-set 'r6 T)");
  ExpectPrinted(in, row, "(list r1 r2 r3 r5)", "(42 0.25 \"v\" nil)");
  ExpectPrinted(in, row, "(eval 'r1)", "42");
  ExpectPrinted(in, row, "(vl-symbol-value 'r1)", "42");
  ExpectPrinted(in, row, "(progn (vl-doc-set 'r1 43) (vl-doc-set 'r1 44) r1)", "44");
  ExpectPrinted(in, row, "((lambda () (+ r1 1)))", "45");
  // an assignment is visible to a function defined before it
  ExpectPrinted(in, row, "(progn (defun rd () r7) (vl-doc-set 'r7 11) (rd))", "11");
  ExpectErrorThen(in, row, "(vl-doc-set \"r8\" 1)", "(vl-doc-set 'r8 5)", "5");
  // the refusal of a built-in name names it
  ExpectErrorHas(in, row, "(vl-doc-set 'car 5)", "CAR");
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-LISP-0546 acet-sys-keystate
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// A host with a table of 16-bit key states, which records the key codes it was asked about.
struct KeyHost {
  std::map<int, int> state;
  std::vector<int> asked;
  void Attach(Interp& in) {
    in.host.key_state = [this](int vk) {
      asked.push_back(vk);
      auto it = state.find(vk);
      return it == state.end() ? 0 : it->second;
    };
  }
};

// D8-AUTOCAD-LISP-0546: "acet-sys-keystate takes a virtual key code and returns an integer whose high-order bit means the key is down and low-order bit means it
// is toggled (such as Caps Lock)."
// Clauses: the argument is an integer virtual key code 1 to 254 that is handed to the host unchanged, once per call; the result is an integer with bit 15
// (0x8000, 32768) set exactly when the host reports the key down and bit 0 set exactly when it reports it toggled, and no other bit: down alone gives 32768,
// toggled alone 1, both 32769, neither 0; a state reported as a signed 16-bit value (the key down is then negative, 0x8000 sign-extended) gives the same
// result as the unsigned one; other bits of the host value are dropped; a host without key states gives 0; codes 0, 255 and above, negative codes, reals,
// strings, nil, symbols and a wrong argument count are refused and the host is not asked.
// Oracle: bit arithmetic of the row statement. Host values and expected results written as hexadecimal.
D8_EXTRA_TEST(Sq23ScriptLisp0546KeyState) {
  Interp in;
  const char* row = "LISP-0546 acet-sys-keystate";
  ExpectInt(in, row, "(acet-sys-keystate 20)", 0);   // no host: no key is down, none toggled
  KeyHost kh;
  kh.Attach(in);
  kh.state = {{20, 0x0001}, {16, 0x8000}, {17, 0x8001}, {65, 0x0000}, {1, 0x8000}, {254, 0x8001}, {13, 0x0100}, {27, 0x7FFE}, {32, static_cast<int>(0xFFFF8000u)}, {33, static_cast<int>(0xFFFF8001u)}, {34, -32768},
              {35, -32767}, {36, 0x4001}, {37, 0x00FF}};
  ExpectInt(in, row, "(acet-sys-keystate 20)", 1);        // Caps Lock: toggled on, key up
  ExpectInt(in, row, "(acet-sys-keystate 16)", 32768);    // shift: down
  ExpectInt(in, row, "(acet-sys-keystate 17)", 32769);    // down and toggled
  ExpectInt(in, row, "(acet-sys-keystate 65)", 0);        // neither
  ExpectInt(in, row, "(acet-sys-keystate 1)", 32768);     // the lowest code
  ExpectInt(in, row, "(acet-sys-keystate 254)", 32769);   // the highest code
  ExpectInt(in, row, "(acet-sys-keystate 13)", 0);        // bit 8 alone is neither flag
  ExpectInt(in, row, "(acet-sys-keystate 27)", 0);        // bits 1 to 14: neither flag
  ExpectInt(in, row, "(acet-sys-keystate 32)", 32768);    // signed 16-bit -32768 sign-extended: down
  ExpectInt(in, row, "(acet-sys-keystate 33)", 32769);    // -32767: down and toggled
  ExpectInt(in, row, "(acet-sys-keystate 34)", 32768);
  ExpectInt(in, row, "(acet-sys-keystate 35)", 32769);
  ExpectInt(in, row, "(acet-sys-keystate 36)", 1);        // bit 14 is dropped, bit 0 kept
  ExpectInt(in, row, "(acet-sys-keystate 37)", 1);        // low byte 0xFF: only bit 0 survives
  ExpectInt(in, row, "(acet-sys-keystate 99)", 0);        // an unknown key
  Report(kh.asked == std::vector<int>({20, 16, 17, 65, 1, 254, 13, 27, 32, 33, 34, 35, 36, 37, 99}), row, "the codes the host was asked", "each code once, in order",
         std::to_string(kh.asked.size()) + " calls");
  // bit tests with the interpreter's own arithmetic: down = (logand r 32768)
  ExpectInt(in, row, "(logand (acet-sys-keystate 17) 32768)", 32768);
  ExpectInt(in, row, "(logand (acet-sys-keystate 20) 32768)", 0);
  ExpectInt(in, row, "(logand (acet-sys-keystate 20) 1)", 1);
  ExpectInt(in, row, "(logand (acet-sys-keystate 16) 1)", 0);
  // refusals ask the host nothing
  kh.asked.clear();
  ExpectError(in, row, "(acet-sys-keystate 0)");
  ExpectError(in, row, "(acet-sys-keystate 255)");
  ExpectError(in, row, "(acet-sys-keystate 256)");
  ExpectError(in, row, "(acet-sys-keystate -1)");
  ExpectErrorHas(in, row, "(acet-sys-keystate 20.5)", "20.5");        // the message names the offending value and the expected type
  ExpectErrorHas(in, row, "(acet-sys-keystate 20.5)", "integerp");
  ExpectErrorHas(in, row, "(acet-sys-keystate \"abc\")", "\"abc\"");
  ExpectError(in, row, "(acet-sys-keystate 20.0)");
  ExpectError(in, row, "(acet-sys-keystate \"20\")");
  ExpectError(in, row, "(acet-sys-keystate nil)");
  ExpectError(in, row, "(acet-sys-keystate 'a)");
  ExpectError(in, row, "(acet-sys-keystate)");
  ExpectError(in, row, "(acet-sys-keystate 20 21)");
  Report(kh.asked.empty(), row, "refused calls", "the host is not asked", std::to_string(kh.asked.size()));
  ExpectInt(in, row, "(acet-sys-keystate 17)", 32769);   // still working after the refusals
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-LISP-0410 vlax-curve-getFirstDeriv
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// Entities of the curve host: 1 a straight line from A = (1, 2, 3) to B = (5, -2, 9) with the parameter t in [0, 10], P = A + (B - A) t / 10; 2 a circle of radius 2
// about (1, 1, 0), P = (1 + 2 cos t, 1 + 2 sin t, 0) with t in [0, 2 pi]; 3 a helix P = (cos t, sin t, t / 2) with t in [-pi, 3 pi]; 4 a parabola
// P = (t, t^2, t^3) with t in [-2, 3]; 5 a point that is not a curve.
struct DerivHost {
  std::vector<std::string> ops;   // every op asked
  bool fail_pointat = false;
  std::string Op(long long id, const std::string& op, const std::vector<double>& in, std::vector<double>& out) {
    out.clear();
    ops.push_back(op);
    if (id < 1 || id > 4) return "the entity is not a curve";
    const double t0 = id == 1 ? 0.0 : id == 2 ? 0.0 : id == 3 ? -kPi : -2.0;
    const double t1 = id == 1 ? 10.0 : id == 2 ? 2 * kPi : id == 3 ? 3 * kPi : 3.0;
    if (op == "startparam") { out = {t0}; return ""; }
    if (op == "endparam") { out = {t1}; return ""; }
    if (op == "pointat") {
      if (fail_pointat) return "refused";
      if (in.size() != 1 || in[0] < t0 || in[0] > t1) return "the parameter is outside the curve's domain";
      const double t = in[0];
      if (id == 1) out = {1 + 4 * t / 10, 2 - 4 * t / 10, 3 + 6 * t / 10};
      if (id == 2) out = {1 + 2 * std::cos(t), 1 + 2 * std::sin(t), 0};
      if (id == 3) out = {std::cos(t), std::sin(t), t / 2};
      if (id == 4) out = {t, t * t, t * t * t};
      return "";
    }
    return "unsupported";
  }
  void Attach(Interp& in) {
    in.host.curve_op = [this](long long id, const std::string& op, const std::vector<double>& i, std::vector<double>& o) { return Op(id, op, i, o); };
  }
};

// D8-AUTOCAD-LISP-0410: "(vlax-curve-getFirstDeriv curve-obj param) returning the WCS first-derivative vector of the curve at a parameter, or nil."
// Clauses: the result is a list of three reals, the derivative of the position with respect to the curve's own parameter (not per unit length): constant
// (0.4, -0.4, 0.6) along the line; (-2 sin t, 2 cos t, 0) on the circle; (-sin t, cos t, 1/2) on the helix, whose domain starts at a negative parameter; (1, 2t,
// 3 t^2) on the parabola; the value is right in the interior, exactly at the start parameter and at the end parameter and next to the ends; a parameter below
// the start or above the end gives nil; an entity that is not a curve gives nil; the entity may be given by a name that is an integer; an argument that is not an
// entity, a parameter that is not a number, an integer parameter (accepted as the number it is) and a wrong argument count: refusals (an integer parameter works).
// Oracle: calculus. Each expected vector is the analytic derivative of the host's parametrisation written above (d/dt of the formulas), evaluated by hand in the
// test with tolerance 1e-7.
D8_EXTRA_TEST(Sq23ScriptLisp0410GetFirstDeriv) {
  Interp in;
  DerivHost host;
  host.Attach(in);
  const char* row = "LISP-0410 vlax-curve-getFirstDeriv";
  const double tol = 1e-7;
  // the line: constant velocity, at several parameters including both ends and a point a hair inside the start
  for (double t : {0.0, 1e-9, 2.5, 5.0, 9.999999999, 10.0}) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.17g", t);
    ExpectPoint(in, row, std::string("(vlax-curve-getFirstDeriv 1 ") + buf + ")", {0.4, -0.4, 0.6}, tol, true);
  }
  ExpectPoint(in, row, "(vlax-curve-getFirstDeriv 1 5)", {0.4, -0.4, 0.6}, tol, true);   // an integer parameter
  // the circle: (-2 sin t, 2 cos t, 0)
  for (double t : {0.0, 0.5, kPi / 2, kPi, 4.0, 2 * kPi}) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.17g", t);
    ExpectPoint(in, row, std::string("(vlax-curve-getFirstDeriv 2 ") + buf + ")", {-2 * std::sin(t), 2 * std::cos(t), 0}, tol, true);
  }
  // the helix: start at -pi (the start), interior, end at 3 pi
  for (double t : {-kPi, -1.0, 0.0, 2.0, 3 * kPi}) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.17g", t);
    ExpectPoint(in, row, std::string("(vlax-curve-getFirstDeriv 3 ") + buf + ")", {-std::sin(t), std::cos(t), 0.5}, tol, true);
  }
  // the parabola on [-2, 3]: (1, 2t, 3 t^2)
  ExpectPoint(in, row, "(vlax-curve-getFirstDeriv 4 -2.0)", {1, -4, 12}, tol, true);
  ExpectPoint(in, row, "(vlax-curve-getFirstDeriv 4 -2)", {1, -4, 12}, tol, true);
  ExpectPoint(in, row, "(vlax-curve-getFirstDeriv 4 -1.5)", {1, -3, 6.75}, tol, true);
  ExpectPoint(in, row, "(vlax-curve-getFirstDeriv 4 0.0)", {1, 0, 0}, tol, true);
  ExpectPoint(in, row, "(vlax-curve-getFirstDeriv 4 1.0)", {1, 2, 3}, tol, true);
  ExpectPoint(in, row, "(vlax-curve-getFirstDeriv 4 2.9999999)", {1, 5.9999998, 3 * 2.9999999 * 2.9999999}, tol, true);
  ExpectPoint(in, row, "(vlax-curve-getFirstDeriv 4 3.0)", {1, 6, 27}, tol, true);
  ExpectPoint(in, row, "(vlax-curve-getFirstDeriv 4 3)", {1, 6, 27}, tol, true);
  // a parameter outside the domain: nil (just outside as well), also for a curve whose domain starts below zero
  ExpectNil(in, row, "(vlax-curve-getFirstDeriv 1 -0.001)");
  ExpectNil(in, row, "(vlax-curve-getFirstDeriv 1 10.001)");
  ExpectNil(in, row, "(vlax-curve-getFirstDeriv 1 100)");
  ExpectNil(in, row, "(vlax-curve-getFirstDeriv 2 -1.0)");
  ExpectNil(in, row, "(vlax-curve-getFirstDeriv 2 6.2831854)");   // 2 pi = 6.283185307: this is just above it
  ExpectNil(in, row, "(vlax-curve-getFirstDeriv 3 -3.2)");        // pi = 3.14159: below the start -pi
  ExpectNil(in, row, "(vlax-curve-getFirstDeriv 4 -2.001)");
  ExpectNil(in, row, "(vlax-curve-getFirstDeriv 4 3.001)");
  // not a curve
  ExpectNil(in, row, "(vlax-curve-getFirstDeriv 5 0.0)");
  ExpectNil(in, row, "(vlax-curve-getFirstDeriv 99 1.0)");
  // the host that cannot give a point gives nil, not a vector of zeros
  host.fail_pointat = true;
  ExpectNil(in, row, "(vlax-curve-getFirstDeriv 1 5.0)");
  ExpectNil(in, row, "(vlax-curve-getFirstDeriv 1 0.0)");
  ExpectNil(in, row, "(vlax-curve-getFirstDeriv 1 10.0)");
  host.fail_pointat = false;
  ExpectPoint(in, row, "(vlax-curve-getFirstDeriv 1 5.0)", {0.4, -0.4, 0.6}, tol, true);
  // the result is three reals
  ExpectT(in, row, "(= (length (vlax-curve-getFirstDeriv 4 1.0)) 3)");
  ExpectT(in, row, "(= (type (car (vlax-curve-getFirstDeriv 4 1.0))) 'REAL)");
  // refusals
  ExpectError(in, row, "(vlax-curve-getFirstDeriv \"e\" 1.0)");
  ExpectError(in, row, "(vlax-curve-getFirstDeriv nil 1.0)");
  ExpectError(in, row, "(vlax-curve-getFirstDeriv 1 \"1\")");
  ExpectError(in, row, "(vlax-curve-getFirstDeriv 1 nil)");
  ExpectError(in, row, "(vlax-curve-getFirstDeriv 1)");
  ExpectError(in, row, "(vlax-curve-getFirstDeriv)");
  ExpectError(in, row, "(vlax-curve-getFirstDeriv 1 1.0 2.0)");
  Interp bare;
  ExpectError(bare, row, "(vlax-curve-getFirstDeriv 1 1.0)");   // no curve access at all
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// (command) and (vl-cmdf) without arguments, and the *error* function
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// A host that records, in order, every printed line, every command line call and every cancel request.
struct EventHost {
  std::vector<std::string> events;
  int cancels = 0;
  void Attach(Interp& in, bool with_cancel = true) {
    in.host.print = [this](const std::string& line) { events.push_back("print:" + line); };
    in.host.command = [this](const std::vector<std::string>& parts) {
      std::string s = "command:";
      for (const std::string& p : parts) s += p + "|";
      events.push_back(s);
      return true;
    };
    if (with_cancel) in.host.cancel_command = [this]() { ++cancels; events.push_back("cancel"); };
  }
};

// D8-AUTOCAD-SPLIT-9928 (the part of D8-AUTOCAD-LISP-0136 not covered by its test): "called with no arguments, command cancels the active command (today the call is
// refused with an error)."
// Clauses: (command) with no argument asks the host to cancel the active command (the Esc key) exactly once per call, starts no command and gives nil; text
// printed before the call has reached the host before the cancel request; a call with arguments does not cancel; (command) in the middle of a program lets the
// rest of the program run; a host with no way to cancel refuses the call with an error saying it is not available (and the error is an error, not nil); after the
// refusal the interpreter works.
// Oracle: the row statement and the Esc convention of the command line: the event log of the host (print, command, cancel) in order.
D8_EXTRA_TEST(Sq23ScriptSplit9928CommandCancel) {
  Interp in;
  EventHost h;
  h.Attach(in);
  const char* row = "SPLIT-9928 command";
  ExpectNil(in, row, "(command)");
  Report(h.events == std::vector<std::string>{"cancel"}, row, "(command)", "one cancel and no command line call", std::to_string(h.events.size()) + " events");
  ExpectNil(in, row, "(command)");
  Report(h.cancels == 2, row, "(command) twice", "two cancels", std::to_string(h.cancels));
  h.events.clear();
  ExpectNil(in, row, "(command \"_line\" \"0,0\" \"\")");
  Report(h.events == std::vector<std::string>{"command:_line|0,0||"}, row, "(command ...) with arguments", "one command line call and no cancel", std::to_string(h.events.size()) + " events");
  Report(h.cancels == 2, row, "(command ...) with arguments", "no further cancel", std::to_string(h.cancels));
  // order: the text printed first reaches the host before the cancel
  h.events.clear();
  Run(in, "(princ \"before\") (command)");
  Report(h.events == std::vector<std::string>({"print:before", "cancel"}), row, "(princ \"before\") (command)", "the text, then the cancel", std::to_string(h.events.size()) + " events");
  // the program goes on after the cancel
  ExpectInt(in, row, "(progn (command) (+ 1 2))", 3);
  Report(h.cancels == 4, row, "two more calls", "four cancels in all", std::to_string(h.cancels));
  // a host with no cancel: refused
  Interp bare;
  EventHost g;
  g.Attach(bare, false);
  ExpectErrorHas(bare, row, "(command)", "not available");
  Report(g.events.empty() && g.cancels == 0, row, "refused (command)", "nothing reached the host", std::to_string(g.events.size()));
  ExpectErrorThen(bare, row, "(command)", "(+ 2 2)", "4");
  // no host at all
  Interp none;
  ExpectErrorHas(none, row, "(command)", "not available");
}

// D8-AUTOCAD-SPLIT-9927 (narrowed to the call without arguments; the entity-name clause is the row D8-AUTOCAD-SPLITB-1302): "the part of D8-AUTOCAD-LISP-0314
// (vl-cmdf) not covered by its test: with no arguments the call acts as Esc and cancels the active command."
// Clauses: (vl-cmdf) with no argument asks the host to cancel the active command exactly once per call, starts no command, and returns T (as vl-cmdf does when it
// ran); with arguments it does not cancel and returns T; a host with no way to cancel refuses the call with an error; text printed before the call has reached
// the host first.
// Oracle: the row statement; the host's event log.
D8_EXTRA_TEST(Sq23ScriptSplit9927VlCmdfCancel) {
  Interp in;
  EventHost h;
  h.Attach(in);
  const char* row = "SPLIT-9927 vl-cmdf";
  ExpectT(in, row, "(vl-cmdf)");
  Report(h.events == std::vector<std::string>{"cancel"}, row, "(vl-cmdf)", "one cancel and no command line call", std::to_string(h.events.size()) + " events");
  ExpectT(in, row, "(vl-cmdf)");
  Report(h.cancels == 2, row, "(vl-cmdf) twice", "two cancels", std::to_string(h.cancels));
  h.events.clear();
  ExpectT(in, row, "(vl-cmdf \"_circle\" \"1,1\" 2.5)");
  Report(h.events == std::vector<std::string>{"command:_circle|1,1|2.5|"}, row, "(vl-cmdf ...) with arguments", "one command line call, no cancel", std::to_string(h.events.size()) + " events");
  Report(h.cancels == 2, row, "(vl-cmdf ...) with arguments", "no further cancel", std::to_string(h.cancels));
  h.events.clear();
  Run(in, "(princ \"x\") (vl-cmdf)");
  Report(h.events == std::vector<std::string>({"print:x", "cancel"}), row, "(princ \"x\") (vl-cmdf)", "the text, then the cancel", std::to_string(h.events.size()) + " events");
  ExpectPrinted(in, row, "(list (vl-cmdf) (command))", "(T nil)");   // the two calls give different values: T and nil
  Interp bare;
  EventHost g;
  g.Attach(bare, false);
  ExpectErrorHas(bare, row, "(vl-cmdf)", "not available");
  Report(g.events.empty(), row, "refused (vl-cmdf)", "nothing reached the host", std::to_string(g.events.size()));
  ExpectErrorThen(bare, row, "(vl-cmdf)", "(+ 1 1)", "2");
}

// D8-AUTOCAD-SPLIT-5305: "Dino 8's *error* handler may call (command) with no arguments to cancel a pending command, and is treated as non-returning except
// through vl-exit-with-value."
// Clauses: an error at top level calls the user's *error* function once with the message; (command) with no arguments inside it cancels the pending command
// (one cancel request, no command line call); when *error* returns normally, control does not go back to the code that raised the error: the forms after the
// error are not evaluated and the evaluation gives nil whatever *error* returned; (vl-exit-with-value v) inside *error* ends it at that point (the forms after it
// in the function are not evaluated) and the evaluation that raised the error gives v (an integer, a string, a list, nil); the error handler is available again
// for the next error; vl-exit-with-value outside an *error* function, and with a wrong argument count, is an error; an error raised by *error* itself is not
// handled again and reaches the caller with its own message; an error from running out of evaluation steps reaches the handler as well, which then has a fresh
// step budget (it can run and exit with a value).
// Oracle: the row statement; the host's event log and counters kept by the handler (a global list the handler appends to).
D8_EXTRA_TEST(Sq23ScriptSplit5305ErrorHandlerExit) {
  const char* row = "SPLIT-5305 *error*";
  Interp in;
  EventHost h;
  h.Attach(in);
  // the handler records its message and cancels the pending command; returns normally with 99
  Run(in, "(setq elog nil) (defun *error* (m) (setq elog (cons m elog)) (command) 99)");
  ExpectNil(in, row, "(progn (error \"boom\") (setq after 1))");
  ExpectPrinted(in, row, "elog", "(\"boom\")");
  Report(h.events == std::vector<std::string>{"cancel"}, row, "the handler calls (command)", "one cancel, no command line call", std::to_string(h.events.size()) + " events");
  ExpectNil(in, row, "(if (boundp 'after) after nil)");   // the form after the error never ran
  ExpectNil(in, row, "(progn (setq after2 1) (error \"two\") (setq after3 1))");
  ExpectPrinted(in, row, "(list (boundp 'after2) (boundp 'after3) elog)", "(T nil (\"two\" \"boom\"))");
  Report(h.cancels == 2, row, "two errors", "two cancels", std::to_string(h.cancels));
  // a system error (not (error ...)) reaches the handler too, and a second form of the same text is not run
  ExpectNil(in, row, "(/ 1 0) (setq after4 1)");
  ExpectPrinted(in, row, "(list (length elog) (boundp 'after4))", "(3 nil)");
  // vl-exit-with-value
  Run(in, "(defun *error* (m) (setq elog (cons m elog)) (vl-exit-with-value 42) (setq not-reached 1))");
  ExpectInt(in, row, "(progn (error \"x1\") (setq after5 1))", 42);
  ExpectPrinted(in, row, "(list (car elog) (boundp 'not-reached) (boundp 'after5))", "(\"x1\" nil nil)");
  Run(in, "(defun *error* (m) (vl-exit-with-value \"text\"))");
  ExpectStr(in, row, "(error \"x2\")", "text");
  Run(in, "(defun *error* (m) (vl-exit-with-value '(1 \"two\" 3.5)))");
  ExpectPrinted(in, row, "(error \"x3\")", "(1 \"two\" 3.5)");
  Run(in, "(defun *error* (m) (vl-exit-with-value nil))");
  ExpectNil(in, row, "(error \"x4\")");
  // the handler is available again after an exit (the flag is reset) and a later normal return still ends the program
  Run(in, "(defun *error* (m) (vl-exit-with-value 7))");
  ExpectInt(in, row, "(error \"x5\")", 7);
  ExpectInt(in, row, "(error \"x6\")", 7);
  Run(in, "(defun *error* (m) 5)");
  ExpectNil(in, row, "(error \"x7\")");
  // outside an *error* function the call is an error with its own text, and the wrong argument count too
  Run(in, "(defun *error* (m) (vl-exit-with-value))");
  ExpectError(in, row, "(error \"x8\")");   // the handler's own error is not handled again
  Run(in, "(defun *error* (m) (vl-exit-with-value 1 2))");
  ExpectError(in, row, "(error \"x9\")");
  // an error inside the handler reaches the caller with the handler's message
  Run(in, "(defun *error* (m) (error \"inner\"))");
  ExpectErrorHas(in, row, "(error \"outer\")", "inner");
  // an error that comes from running out of evaluation steps (an endless loop) reaches the handler too, which runs with a fresh step budget
  Run(in, "(setq steplog nil) (defun *error* (m) (setq steplog m) (vl-exit-with-value 77))");
  ExpectInt(in, row, "(while T)", 77);
  ExpectT(in, row, "(and (= (type steplog) 'STR) (> (strlen steplog) 0))");
  ExpectInt(in, row, "(+ 1 2)", 3);
  // a handler that was removed gives the plain error again
  Run(in, "(setq *error* nil)");
  ExpectErrorHas(in, row, "(error \"plain\")", "plain");
  // outside an *error* function (no handler is running) the call is an error that names the *error* function
  ExpectErrorHas(in, row, "(vl-exit-with-value 1)", "*error*");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
