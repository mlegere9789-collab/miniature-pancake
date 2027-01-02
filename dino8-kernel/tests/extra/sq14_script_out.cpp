// SQ14 script squad, the output functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary): princ, print, terpri and
// prompt. One test per Parity Register row. The command line is captured through the host's line printer (a finished line is one call); text after the last
// newline is a partial line that FlushOutput hands over. File output is read back by the test with std::ifstream. Expected texts are worked out from the
// definitions (princ: display form, no newline; print: newline, machine-readable form, space; terpri: newline; prompt: a line of prompt text), never from a
// run of the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace {

using namespace sq12;
namespace fs = std::filesystem;

struct Console {
  Interp in;
  std::vector<std::string> lines;
  fs::path root;
  Console() {
    in.host.print = [this](const std::string& s) { lines.push_back(s); };
    root = fs::canonical(fs::temp_directory_path()) / ("d8_sq14_out_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(root);
    const std::string r = root.string();
    in.host.drawing_dir = [r]() { return r; };
  }
  ~Console() { std::error_code ec; fs::remove_all(root, ec); }
  // Evaluates and returns the Outcome; the command line text so far is `lines` plus, after Flush, the partial line.
  Outcome Do(const std::string& e) { return Run(in, e); }
  void Flush() { in.FlushOutput(); }
  std::string File(const std::string& n) const { std::ifstream f(root / n, std::ios::binary); return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()); }
  std::string Open(const std::string& n, const char* mode) { return "(open " + std::string("\"") + (root / n).string() + "\" \"" + mode + "\")"; }
  void Clear() { lines.clear(); }
};

bool Lines(const Console& c, const std::vector<std::string>& want) { return c.lines == want; }
std::string Join(const std::vector<std::string>& v) {
  std::string s = "[";
  for (const std::string& x : v) s += "\"" + x + "\",";
  return s + "]";
}
void CheckLines(const Console& c, const char* row, const std::string& what, const std::vector<std::string>& want) {
  d8test::Check(Lines(c, want), (std::string(row) + ": " + what + " -> " + Join(want) + (Lines(c, want) ? "" : "   [got " + Join(c.lines) + "]")).c_str());
}

// D8-AUTOCAD-LISP-0252: "princ, which prints the expression in display form (strings without quotes, no newline) to the command line or an open file and
// returns it, and when called with no arguments it prints nothing so it can end a routine silently."
// Clauses: a string prints without its quotes and the result is that string; no newline is added (two calls continue one line); numbers print as their text
// (5 as 5, 2.5 as 2.5); nil prints nil and T prints T; a list prints its elements in display form (strings inside a list also lose their quotes; symbols
// print in upper case); the returned value is the argument itself (type kept: integer, real, string, list); with an open file descriptor the text goes into
// the file, not to the command line; several calls to one file append; (princ) prints nothing and returns nil, also as the last form of a function; a closed or
// read-only file descriptor, a non-file second argument and three arguments are refused.
// Oracle: the AutoLISP display form of each value (written in the test): "hi" -> hi, (1 "a" b) -> (1 a B), nil -> nil.
D8_EXTRA_TEST(Sq14ScriptLisp0252Princ) {
  Console c;
  const char* row = "LISP-0252 princ";
  Outcome o = c.Do("(princ \"hi\")");
  Report(!o.threw && o.v.t == Value::T::Str && o.v.s == "hi", row, "(princ \"hi\")", "string hi returned", Show(o));
  c.Flush();
  CheckLines(c, row, "(princ \"hi\") shows hi without quotes", {"hi"});
  c.Clear();
  // no newline: two calls make one line
  c.Do("(princ \"ab\")");
  c.Do("(princ \"cd\")");
  CheckLines(c, row, "no newline after the text (nothing finished yet)", {});
  c.Flush();
  CheckLines(c, row, "two princ calls are one line", {"abcd"});
  c.Clear();
  // numbers, nil, T
  o = c.Do("(princ 5)");
  Report(!o.threw && o.v.t == Value::T::Int && o.v.i == 5, row, "(princ 5)", "integer 5 returned", Show(o));
  o = c.Do("(princ 2.5)");
  Report(!o.threw && o.v.t == Value::T::Real && o.v.r == 2.5, row, "(princ 2.5)", "real 2.5 returned", Show(o));
  o = c.Do("(princ nil)");
  Report(!o.threw && o.v.t == Value::T::Nil, row, "(princ nil)", "nil returned", Show(o));
  o = c.Do("(princ T)");
  Report(!o.threw && o.v.t == Value::T::True, row, "(princ T)", "T returned", Show(o));
  c.Flush();
  CheckLines(c, row, "5, 2.5, nil, T in display form", {"52.5nilT"});
  c.Clear();
  // a list: display form of the elements
  o = c.Do("(princ '(1 \"a\" b (2 \"c d\")))");
  Report(!o.threw && Interp::Format(o.v, true) == "(1 \"a\" B (2 \"c d\"))", row, "(princ '(1 \"a\" b (2 \"c d\")))", "the list itself returned", Show(o));
  c.Flush();
  CheckLines(c, row, "a list prints its strings without quotes", {"(1 a B (2 c d))"});
  c.Clear();
  // the empty string prints nothing; the text with an embedded space stays one line
  ExpectStr(c.in, row, "(princ \"\")", "");
  c.Do("(princ \"x y\")");
  c.Flush();
  CheckLines(c, row, "an empty string adds nothing", {"x y"});
  c.Clear();
  // (princ) is silent and nil, also at the end of a function
  ExpectNil(c.in, row, "(princ)");
  Run(c.in, "(defun quiet () (princ \"loud\") (princ))");
  ExpectNil(c.in, row, "(quiet)");
  c.Flush();
  CheckLines(c, row, "(princ) at the end adds nothing, so only the earlier text shows", {"loud"});
  c.Clear();
  // to a file
  o = c.Do("(setq f " + c.Open("p.txt", "w") + ")");
  Report(!o.threw && o.v.t == Value::T::File, row, "(setq f (open \"p.txt\" \"w\"))", "a file descriptor", Show(o));
  ExpectStr(c.in, row, "(princ \"to file\" f)", "to file");
  ExpectInt(c.in, row, "(princ 42 f)", 42);
  Run(c.in, "(princ '(a \"b\") f)");
  Run(c.in, "(close f)");
  d8test::Check(c.File("p.txt") == "to file42(A b)", "LISP-0252: the file holds the display text of the three calls");
  c.Flush();
  CheckLines(c, row, "nothing of it reached the command line", {});
  // negative controls: refused file arguments
  ExpectError(c.in, row, "(princ \"x\" f)");   // closed
  Run(c.in, "(setq g " + c.Open("p.txt", "r") + ")");
  ExpectError(c.in, row, "(princ \"x\" g)");   // opened for reading
  Run(c.in, "(close g)");
  ExpectError(c.in, row, "(princ \"x\" 5)");
  ExpectErrorHas(c.in, row, "(princ \"x\" \"p.txt\")", "\"p.txt\"");   // the refusal shows the offending value (a string with its quotes)
  ExpectErrorHas(c.in, row, "(princ \"x\" 5)", "in princ");
  ExpectError(c.in, row, "(princ \"x\" nil)");
  ExpectError(c.in, row, "(princ \"x\" f f)");
  d8test::Check(c.File("p.txt") == "to file42(A b)", "LISP-0252: refused calls wrote nothing");
}

// D8-AUTOCAD-LISP-0253: "print, which writes the expression in quoted form preceded by a newline and followed by a space, to the command line or to an open
// file descriptor, and returns the expression."
// Clauses: the text is newline + machine-readable form + one space (a string with its quotes, with an embedded quote written \" and a backslash doubled;
// numbers as their text; nil as nil; a list with quoted strings and upper-case symbols); the result is the expression; on the command line the newline ends
// whatever line was open (princ "x" then print "a" gives the lines x and "a" ) and the space is the last character of the line; with an open file the file
// receives exactly \n + text + space for each call, appended, and the command line gets nothing; a closed or read-only descriptor, a non-file second
// argument, no argument and three arguments are refused.
// Oracle: the definition of print in the statement applied by hand; the expected file bytes are written out in the test.
D8_EXTRA_TEST(Sq14ScriptLisp0253Print) {
  Console c;
  const char* row = "LISP-0253 print";
  Outcome o = c.Do("(print \"a\")");
  Report(!o.threw && o.v.t == Value::T::Str && o.v.s == "a", row, "(print \"a\")", "string a returned", Show(o));
  c.Flush();
  CheckLines(c, row, "(print \"a\") shows the quoted text and one trailing space", {"\"a\" "});
  c.Clear();
  // the newline comes first: it ends the open line
  c.Do("(princ \"x\")");
  c.Do("(print 5)");
  c.Flush();
  CheckLines(c, row, "text before print stays a line of its own; 5 and a space follow", {"x", "5 "});
  c.Clear();
  // two prints: each starts a new line
  c.Do("(print 1)");
  c.Do("(print 2.5)");
  c.Flush();
  CheckLines(c, row, "two prints are two lines, each ending in a space", {"1 ", "2.5 "});
  c.Clear();
  o = c.Do("(print '(1 \"a\" b))");
  Report(!o.threw && Interp::Format(o.v, true) == "(1 \"a\" B)", row, "(print '(1 \"a\" b))", "the list returned", Show(o));
  c.Flush();
  CheckLines(c, row, "a list in quoted form", {"(1 \"a\" B) "});
  c.Clear();
  o = c.Do("(print nil)");
  Report(!o.threw && o.v.t == Value::T::Nil, row, "(print nil)", "nil returned", Show(o));
  c.Flush();
  CheckLines(c, row, "nil prints as nil", {"nil "});
  c.Clear();
  // strings with quote and backslash
  ExpectStr(c.in, row, "(print \"q\\\"z\")", "q\"z");
  c.Flush();
  CheckLines(c, row, "an embedded quote is written escaped", {"\"q\\\"z\" "});
  c.Clear();
  ExpectStr(c.in, row, "(print \"p\\\\q\")", "p\\q");
  c.Flush();
  CheckLines(c, row, "a backslash is written doubled", {"\"p\\\\q\" "});
  c.Clear();
  // to a file: exact bytes
  Run(c.in, "(setq f " + c.Open("pr.txt", "w") + ")");
  ExpectStr(c.in, row, "(print \"a\" f)", "a");
  ExpectInt(c.in, row, "(print 5 f)", 5);
  Run(c.in, "(print '(x \"y\") f)");
  Run(c.in, "(close f)");
  d8test::Check(c.File("pr.txt") == "\n\"a\" \n5 \n(X \"y\") ", "LISP-0253: the file holds newline + text + space for each call");
  c.Flush();
  CheckLines(c, row, "nothing of the file output reached the command line", {});
  // refused arguments
  ExpectError(c.in, row, "(print \"x\" f)");   // closed
  Run(c.in, "(setq g " + c.Open("pr.txt", "r") + ")");
  ExpectError(c.in, row, "(print \"x\" g)");   // read-only descriptor
  Run(c.in, "(close g)");
  ExpectErrorHas(c.in, row, "(print \"x\" \"pr.txt\")", "\"pr.txt\"");
  ExpectErrorHas(c.in, row, "(print \"x\" 5)", "in print");
  ExpectError(c.in, row, "(print \"x\" nil)");
  ExpectError(c.in, row, "(print)");
  ExpectError(c.in, row, "(print 1 f f)");
  d8test::Check(c.File("pr.txt") == "\n\"a\" \n5 \n(X \"y\") ", "LISP-0253: refused calls wrote nothing");
}

// D8-AUTOCAD-LISP-0297: "terpri, which outputs a newline at the command line and returns nil; it has no effect on file output."
// Clauses: the newline ends the open command-line line (the text before it is delivered as a finished line at once, text after it starts a new one); the
// result is nil; with a file open for writing (terpri) puts nothing into it (the bytes written before and after it follow each other directly); two
// calls in a row add nothing visible beyond one line end (blank lines are not delivered); arguments are refused.
// Oracle: princ "a", terpri, princ "b" gives the two lines a and b; the file receives x and y with nothing between.
D8_EXTRA_TEST(Sq14ScriptLisp0297Terpri) {
  Console c;
  const char* row = "LISP-0297 terpri";
  c.Do("(princ \"a\")");
  CheckLines(c, row, "before terpri the line is still open", {});
  ExpectNil(c.in, row, "(terpri)");
  CheckLines(c, row, "terpri finishes the line a", {"a"});
  c.Do("(princ \"b\")");
  c.Flush();
  CheckLines(c, row, "the text after terpri is a second line", {"a", "b"});
  c.Clear();
  // two in a row, with text between
  c.Do("(princ \"c\")");
  c.Do("(terpri)");
  c.Do("(terpri)");
  c.Do("(princ \"d\")");
  c.Do("(terpri)");
  CheckLines(c, row, "c and d are separate lines", {"c", "d"});
  c.Clear();
  // inside a function, with nothing open
  Run(c.in, "(defun two () (princ \"u\") (terpri) (princ \"v\") (terpri) (princ \"w\"))");
  c.Do("(two)");
  c.Flush();
  CheckLines(c, row, "three pieces, two terpri", {"u", "v", "w"});
  c.Clear();
  // file output is not affected
  Run(c.in, "(setq f " + c.Open("t.txt", "w") + ")");
  Run(c.in, "(princ \"x\" f)");
  ExpectNil(c.in, row, "(terpri)");
  Run(c.in, "(princ \"y\" f)");
  Run(c.in, "(close f)");
  d8test::Check(c.File("t.txt") == "xy", "LISP-0297: the file holds xy, terpri added nothing to it");
  CheckLines(c, row, "nothing reached the command line from the file writes", {});
  ExpectError(c.in, row, "(terpri 1)");
  ExpectError(c.in, row, "(terpri nil)");
  ExpectError(c.in, row, "(terpri f)");
}

// D8-AUTOCAD-LISP-0255 (narrowed: the display on every screen of a multi-screen setup is the separate row D8-AUTOCAD-SPLIT-7603): "prompt displays a string in
// the command prompt area and always returns nil."
// Clauses: the string is shown exactly as given, as a line of the command-line output (spaces and a trailing colon kept; multi-byte text kept); each call is
// a separate line; the answer is nil, whatever the text; an empty string shows nothing; a non-string argument (number, nil, symbol, list), no argument and two
// arguments are refused and show nothing.
// Oracle: the text in the call is the text shown (written in the test).
D8_EXTRA_TEST(Sq14ScriptLisp0255Prompt) {
  Console c;
  const char* row = "LISP-0255 prompt";
  ExpectNil(c.in, row, "(prompt \"New value: \")");
  CheckLines(c, row, "(prompt \"New value: \") shows New value: with its space", {"New value: "});
  ExpectNil(c.in, row, "(prompt \"Second\")");
  ExpectNil(c.in, row, "(prompt \"caf\xC3\xA9 \xE6\x97\xA5\")");
  CheckLines(c, row, "three calls, three lines", {"New value: ", "Second", "caf\xC3\xA9 \xE6\x97\xA5"});
  c.Clear();
  ExpectNil(c.in, row, "(prompt \"\")");
  CheckLines(c, row, "an empty string shows nothing", {});
  Run(c.in, "(setq s \"from a variable\")");
  ExpectNil(c.in, row, "(prompt s)");
  ExpectNil(c.in, row, "(prompt (strcat \"a\" \"b\"))");
  c.Flush();
  CheckLines(c, row, "the argument is evaluated", {"from a variable", "ab"});
  c.Clear();
  ExpectError(c.in, row, "(prompt 5)");
  ExpectError(c.in, row, "(prompt nil)");
  ExpectError(c.in, row, "(prompt 'abc)");
  ExpectError(c.in, row, "(prompt '(\"a\"))");
  ExpectError(c.in, row, "(prompt)");
  ExpectError(c.in, row, "(prompt \"a\" \"b\")");
  c.Flush();
  CheckLines(c, row, "the refused calls showed nothing", {});
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
