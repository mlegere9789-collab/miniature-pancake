// SQ16 script squad: functions added to the AutoLISP-style runtime in this wave (dino8-app/src/script/Lisp.cpp, compiled into this binary): ver, the
// text-screen calls, grclear and acet-str-replace. One test per Parity Register row. Expected values are worked out in the comments from the row
// statement and from the definition of string replacement, never from a run of the interpreter. Every test carries negative controls.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

#include <regex>

namespace {

using namespace sq12;

// D8-AUTOCAD-LISP-0305: "ver, which returns a string with the AutoLISP environment name, its version number and a two-letter language code."
// Clauses: the result is a string of the form "<environment name> <major>.<minor> (<xx>)": a non-empty name that has letters, a version of two numbers
// joined by a dot, and a two-letter lower-case language code in parentheses; two calls give the same text; it takes no argument.
// Oracle (the format of the row statement; the sketch is "Visual LISP 2.0 (en)"): a regular expression of that form.
D8_EXTRA_TEST(Sq16ScriptLisp0305Ver) {
  Interp in;
  const char* row = "LISP-0305 ver";
  const Outcome o = Run(in, "(ver)");
  const std::regex form("^([A-Za-z][A-Za-z0-9 ]*[A-Za-z0-9]) ([0-9]+)\\.([0-9]+) \\(([a-z]{2})\\)$");
  Report(!o.threw && o.v.t == Value::T::Str && std::regex_match(o.v.s, form), row, "(ver)", "a string like \"Name 1.0 (en)\"", Show(o));
  std::smatch m;
  const bool parsed = o.v.t == Value::T::Str && std::regex_match(o.v.s, m, form);
  Report(parsed && m[1].length() >= 2, row, "(ver) name part", "at least two characters", Show(o));
  ExpectT(in, row, "(= (ver) (ver))");
  ExpectT(in, row, "(= (type (ver)) 'STR)");
  ExpectT(in, row, "(> (strlen (ver)) 8)");
  ExpectError(in, row, "(ver 1)");
  ExpectError(in, row, "(ver \"en\")");
  // The negative control of the check itself: strings that are not of the form.
  Report(!std::regex_match(std::string("Visual LISP (en)"), form) && !std::regex_match(std::string("Name 1.0 (EN)"), form) &&
             !std::regex_match(std::string("Name 1.0 (eng)"), form) && !std::regex_match(std::string("1.0 (en)"), form) &&
             std::regex_match(std::string("Visual LISP 2.0 (en)"), form),
         row, "the form check", "accepts the sketch and refuses malformed strings", "wrong");
}

// A host that records which way the text screen was switched.
struct ScreenLog {
  std::vector<bool> calls;
  void Attach(Interp& in) { in.host.text_screen = [this](bool show_text) { calls.push_back(show_text); }; }
};

// D8-AUTOCAD-LISP-0300: "textscr, which moves focus away from the drawing area and onto the text screen and returns nil, and which is accepted without
// effect on platforms that have no text screen."
// Clauses: (textscr) tells the host to show the text screen and returns nil; each call is one such request; without a host function it is accepted
// and returns nil; it takes no argument.
// Oracle (the row statement): one text-screen request (true) per call, none for a refused call.
D8_EXTRA_TEST(Sq16ScriptLisp0300Textscr) {
  Interp in;
  ScreenLog log;
  const char* row = "LISP-0300 textscr";
  ExpectNil(in, row, "(textscr)");                       // no host function: accepted
  Report(log.calls.empty(), row, "no host", "nothing recorded", "recorded");
  log.Attach(in);
  ExpectNil(in, row, "(textscr)");
  Report(log.calls == std::vector<bool>{true}, row, "(textscr)", "one request to show the text screen", std::to_string(log.calls.size()));
  ExpectNil(in, row, "(textscr)");
  Report(log.calls == std::vector<bool>({true, true}), row, "(textscr) twice", "two requests", std::to_string(log.calls.size()));
  ExpectError(in, row, "(textscr 1)");
  ExpectError(in, row, "(textscr nil)");
  Report(log.calls.size() == 2, row, "refused calls", "no request", std::to_string(log.calls.size()));
}

// D8-AUTOCAD-LISP-0299: "textpage, an equivalent of textscr that switches to the text screen and returns nil, and may be accepted as a no-op on platforms
// without a separate text screen."
// Clauses: (textpage) asks the host for the text screen exactly as textscr does and returns nil; without a host function it is accepted; it takes no
// argument; it does not ask for the drawing screen.
D8_EXTRA_TEST(Sq16ScriptLisp0299Textpage) {
  Interp in;
  ScreenLog log;
  const char* row = "LISP-0299 textpage";
  ExpectNil(in, row, "(textpage)");
  Report(log.calls.empty(), row, "no host", "nothing recorded", "recorded");
  log.Attach(in);
  ExpectNil(in, row, "(textpage)");
  Report(log.calls == std::vector<bool>{true}, row, "(textpage)", "one request to show the text screen", std::to_string(log.calls.size()));
  ExpectNil(in, row, "(textscr)");
  ExpectNil(in, row, "(textpage)");
  Report(log.calls == std::vector<bool>({true, true, true}), row, "textscr and textpage alike", "all three ask for the text screen", std::to_string(log.calls.size()));
  ExpectError(in, row, "(textpage 1)");
  Report(log.calls.size() == 3, row, "refused call", "no request", std::to_string(log.calls.size()));
}

// D8-AUTOCAD-LISP-0192: "(graphscr) that switches from the text window back to the graphics screen, as the GRAPHSCR command does, always returning nil,
// and acting as a harmless no-op on platforms that have no separate text screen."
// Clauses: (graphscr) asks the host for the drawing screen (false, never the text screen) and returns nil, also when called again or when the text
// screen was not shown; without a host function it is accepted and returns nil; it takes no argument.
// Oracle (the row statement): after textscr then graphscr the host log is (true false); a second graphscr adds a request for the drawing screen only.
D8_EXTRA_TEST(Sq16ScriptLisp0192Graphscr) {
  Interp in;
  ScreenLog log;
  const char* row = "LISP-0192 graphscr";
  ExpectNil(in, row, "(graphscr)");
  Report(log.calls.empty(), row, "no host", "nothing recorded", "recorded");
  log.Attach(in);
  ExpectNil(in, row, "(textscr)");
  ExpectNil(in, row, "(graphscr)");
  Report(log.calls == std::vector<bool>({true, false}), row, "textscr then graphscr", "(true false)", std::to_string(log.calls.size()));
  ExpectNil(in, row, "(graphscr)");
  Report(log.calls == std::vector<bool>({true, false, false}), row, "graphscr again", "one more drawing-screen request", std::to_string(log.calls.size()));
  ExpectError(in, row, "(graphscr 1)");
  ExpectError(in, row, "(graphscr nil)");
  Report(log.calls.size() == 3, row, "refused calls", "no request", std::to_string(log.calls.size()));
}

// D8-AUTOCAD-LISP-0193: "the obsolete (grclear) call, which takes no arguments and always returns nil, for compatibility with legacy routines that wipe the
// current viewport."
// Clauses: (grclear) returns nil and raises no error, whatever the drawing and screen state, and may be repeated; it does not switch screens; it takes no
// argument.
D8_EXTRA_TEST(Sq16ScriptLisp0193Grclear) {
  Interp in;
  ScreenLog log;
  const char* row = "LISP-0193 grclear";
  ExpectNil(in, row, "(grclear)");
  log.Attach(in);
  ExpectNil(in, row, "(grclear)");
  ExpectNil(in, row, "(grclear)");
  ExpectNil(in, row, "(progn (textscr) (grclear))");
  Report(log.calls == std::vector<bool>{true}, row, "grclear", "no screen switch of its own", std::to_string(log.calls.size()));
  ExpectInt(in, row, "(progn (grclear) 5)", 5);            // the interpreter goes on
  ExpectError(in, row, "(grclear 1)");
  ExpectError(in, row, "(grclear nil)");
}

// D8-AUTOCAD-LISP-0541: "acet-str-replace, which replaces occurrences of a substring or regular expression in a string with a replacement, with optional
// case-insensitivity, regex mode and a count limiting replacements (zero or omitted replaces all)."
// Argument order (pattern replacement string [ignore-case [regex [count]]]); a non-nil ignore-case or regex switches that option on.
// Clauses: plain text pattern replaced literally (also when it holds regex or $ characters); all non-overlapping matches from the left; a count of n
// replaces only the first n, zero or nil or more than there are replaces all; the match is case-sensitive unless ignore-case; with regex the pattern is a
// regular expression (classes, repeats, anchors, groups with $1 in the replacement) and ignore-case still applies; the replacement may be empty or longer;
// no match gives the string unchanged; an empty pattern changes nothing; an invalid regular expression, a negative or real count, non-strings and a
// wrong argument count are refused.
// Oracle (string replacement definition): "banana" with a -> b is "bbnbnb"; with count 1 "bbnana"; count 2 "bbnbna"; "aaa" with "aa" -> b is "ba"
// (non-overlapping from the left); "BaNaNa" with "an" ignoring case -> "-" is "B--a"; [0-9]+ in "a12b345c" -> # is "a#b#c"; (a)(b) -> $2$1 on "abab" is "baba".
D8_EXTRA_TEST(Sq16ScriptLisp0541AcetStrReplace) {
  Interp in;
  const char* row = "LISP-0541 acet-str-replace";
  ExpectStr(in, row, "(acet-str-replace \"a\" \"b\" \"banana\")", "bbnbnb");
  ExpectStr(in, row, "(acet-str-replace \"a\" \"b\" \"banana\" nil nil 1)", "bbnana");
  ExpectStr(in, row, "(acet-str-replace \"a\" \"b\" \"banana\" nil nil 2)", "bbnbna");
  ExpectStr(in, row, "(acet-str-replace \"a\" \"b\" \"banana\" nil nil 3)", "bbnbnb");
  ExpectStr(in, row, "(acet-str-replace \"a\" \"b\" \"banana\" nil nil 0)", "bbnbnb");
  ExpectStr(in, row, "(acet-str-replace \"a\" \"b\" \"banana\" nil nil nil)", "bbnbnb");
  ExpectStr(in, row, "(acet-str-replace \"a\" \"b\" \"banana\" nil nil 10)", "bbnbnb");
  ExpectStr(in, row, "(acet-str-replace \"an\" \"\" \"banana\")", "ba");
  ExpectStr(in, row, "(acet-str-replace \"an\" \"\" \"banana\" nil nil 1)", "bana");
  ExpectStr(in, row, "(acet-str-replace \"a\" \"xyz\" \"cat\")", "cxyzt");
  ExpectStr(in, row, "(acet-str-replace \"aa\" \"b\" \"aaa\")", "ba");
  ExpectStr(in, row, "(acet-str-replace \"aa\" \"b\" \"aaaa\")", "bb");
  ExpectStr(in, row, "(acet-str-replace \"ab\" \"X\" \"ab ab ab\")", "X X X");
  ExpectStr(in, row, "(acet-str-replace \"ab\" \"X\" \"ab\")", "X");
  ExpectStr(in, row, "(acet-str-replace \"ab\" \"X\" \"zab\")", "zX");
  ExpectStr(in, row, "(acet-str-replace \"ab\" \"X\" \"abz\")", "Xz");
  // Case.
  ExpectStr(in, row, "(acet-str-replace \"A\" \"x\" \"banana\")", "banana");
  ExpectStr(in, row, "(acet-str-replace \"A\" \"x\" \"banana\" nil)", "banana");
  ExpectStr(in, row, "(acet-str-replace \"A\" \"x\" \"banana\" T)", "bxnxnx");
  ExpectStr(in, row, "(acet-str-replace \"an\" \"-\" \"BaNaNa\" T)", "B--a");
  ExpectStr(in, row, "(acet-str-replace \"an\" \"-\" \"BaNaNa\")", "BaNaNa");
  ExpectStr(in, row, "(acet-str-replace \"AN\" \"-\" \"banana\" T nil 1)", "b-ana");
  // Plain mode is literal.
  ExpectStr(in, row, "(acet-str-replace \"a+\" \"x\" \"a+a+\")", "xx");
  ExpectStr(in, row, "(acet-str-replace \".\" \"x\" \"a.b\")", "axb");
  ExpectStr(in, row, "(acet-str-replace \"a\" \"$1\" \"ab\")", "$1b");
  ExpectStr(in, row, "(acet-str-replace \"a\" \"$&\" \"ab\")", "$&b");
  // Nothing to do.
  ExpectStr(in, row, "(acet-str-replace \"z\" \"b\" \"banana\")", "banana");
  ExpectStr(in, row, "(acet-str-replace \"bananas\" \"b\" \"banana\")", "banana");
  ExpectStr(in, row, "(acet-str-replace \"a\" \"b\" \"\")", "");
  ExpectStr(in, row, "(acet-str-replace \"\" \"x\" \"abc\")", "abc");
  ExpectStr(in, row, "(acet-str-replace \"\" \"x\" \"\")", "");
  // Regular expressions.
  ExpectStr(in, row, "(acet-str-replace \"[0-9]+\" \"#\" \"a12b345c\" nil T)", "a#b#c");
  ExpectStr(in, row, "(acet-str-replace \"[0-9]+\" \"#\" \"a12b345c\" nil T 1)", "a#b345c");
  ExpectStr(in, row, "(acet-str-replace \"[0-9]+\" \"#\" \"a12b345c\" nil T 2)", "a#b#c");
  ExpectStr(in, row, "(acet-str-replace \"[0-9]\" \"#\" \"a12b345c\" nil T)", "a##b###c");
  ExpectStr(in, row, "(acet-str-replace \"[0-9]+\" \"#\" \"a12b345c\")", "a12b345c");   // not a regular expression without the flag
  ExpectStr(in, row, "(acet-str-replace \".\" \"x\" \"a.b\" nil T)", "xxx");
  ExpectStr(in, row, "(acet-str-replace \"(a)(b)\" \"$2$1\" \"abab\" nil T)", "baba");
  ExpectStr(in, row, "(acet-str-replace \"(a)(b)\" \"$2$1\" \"abab\" nil T 1)", "baab");
  ExpectStr(in, row, "(acet-str-replace \"b+\" \"[$&]\" \"abbc\" nil T)", "a[bb]c");
  ExpectStr(in, row, "(acet-str-replace \"^a\" \"x\" \"aaa\" nil T)", "xaa");          // the anchor holds only at the start of the string
  ExpectStr(in, row, "(acet-str-replace \"a$\" \"x\" \"aaa\" nil T)", "aax");
  ExpectStr(in, row, "(acet-str-replace \"B+\" \"-\" \"abBBc\" T T)", "a-c");
  ExpectStr(in, row, "(acet-str-replace \"B+\" \"-\" \"abBBc\" nil T)", "ab-c");
  ExpectStr(in, row, "(acet-str-replace \"b+\" \"-\" \"abBBc\" nil T)", "a-BBc");
  ExpectStr(in, row, "(acet-str-replace \"x*\" \"-\" \"abc\" nil T)", "abc");            // an empty match replaces nothing
  ExpectStr(in, row, "(acet-str-replace \"x*\" \"-\" \"axxb\" nil T)", "a-b");
  ExpectStr(in, row, "(acet-str-replace \"a|c\" \"_\" \"abcabc\" nil T)", "_b__b_");
  // Refusals.
  ExpectError(in, row, "(acet-str-replace \"(\" \"x\" \"a(b\" nil T)");                 // not a regular expression
  ExpectStr(in, row, "(acet-str-replace \"(\" \"x\" \"a(b\")", "axb");                  // but fine as plain text
  ExpectError(in, row, "(acet-str-replace \"a\" \"b\" \"banana\" nil nil -1)");
  ExpectError(in, row, "(acet-str-replace \"a\" \"b\" \"banana\" nil nil 1.0)");
  ExpectError(in, row, "(acet-str-replace \"a\" \"b\" \"banana\" nil nil \"1\")");
  ExpectError(in, row, "(acet-str-replace 1 \"b\" \"banana\")");
  ExpectError(in, row, "(acet-str-replace \"a\" 1 \"banana\")");
  ExpectError(in, row, "(acet-str-replace \"a\" \"b\" 1)");
  ExpectError(in, row, "(acet-str-replace \"a\" \"b\" nil)");
  ExpectErrorHas(in, row, "(acet-str-replace \"a\" \"b\")", "too few");
  ExpectErrorHas(in, row, "(acet-str-replace)", "too few");
  ExpectError(in, row, "(acet-str-replace)");
  ExpectErrorHas(in, row, "(acet-str-replace \"a\" \"b\" \"banana\" nil nil 1 2)", "too many");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
