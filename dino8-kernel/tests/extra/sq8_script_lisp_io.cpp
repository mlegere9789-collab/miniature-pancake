// SQ8 script squad, character and line output/input and the text forms of values (dino8-app/src/script/Lisp.cpp, compiled into this binary). Each test is one
// Parity Register row; the files are made and read back here with std::ofstream / std::ifstream (independent of the interpreter) and the expected values are worked out in the
// comments (UTF-8 encoding from RFC 3629, line splitting by walking the bytes by hand).
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq8_script_harness.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace {

using namespace sq8;
namespace fs = std::filesystem;

struct Dir {
  fs::path root;
  Interp in;
  std::vector<std::string> printed;
  explicit Dir(const std::string& tag) {
    root = fs::temp_directory_path() / ("d8_sq8_script_" + tag + "_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::remove_all(root);
    fs::create_directories(root);
    const std::string d = root.string();
    in.host.drawing_dir = [d]() { return d; };
    in.host.print = [this](const std::string& line) { printed.push_back(line); };
  }
  ~Dir() {
    std::error_code ec;
    fs::remove_all(root, ec);
  }
  fs::path P(const std::string& n) const { return root / n; }
  void Put(const std::string& n, const std::string& bytes) const { std::ofstream f(P(n), std::ios::binary | std::ios::trunc); f << bytes; }
  std::string Get(const std::string& n) const { std::ifstream f(P(n), std::ios::binary); return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()); }
};

// D8-AUTOCAD-LISP-0376: "write-char outputs a single character specified by a Unicode code in the range 1-65536 either to the screen or to an open file descriptor and returns
// the code it wrote."
// Oracle: UTF-8 (RFC 3629) of the code: 65 -> "A"; 233 = 0xE9 -> C3 A9; 8364 = 0x20AC -> E2 82 AC; 65536 = U+10000 -> F0 90 80 80; 10 -> LF; 1 -> 01. Written one after another to an open
// file and closed, the file holds exactly the concatenation; each call returns its own code. To the screen, a character followed by a newline appears as one output line
// ("B" for 66 then 10). Boundary controls: 0, 65537 and -1 are refused, so are a real, a string, nil, a closed or non-descriptor second argument, no argument and three arguments.
D8_EXTRA_TEST(Sq8ScriptLisp0376WriteChar) {
  Dir d("wc");
  const char* row = "LISP-0376 write-char";
  Run(d.in, "(setq f (open \"c.txt\" \"w\" \"utf8\"))");
  ExpectInt(d.in, row, "(write-char 65 f)", 65);
  ExpectInt(d.in, row, "(write-char 233 f)", 233);
  ExpectInt(d.in, row, "(write-char 8364 f)", 8364);
  ExpectInt(d.in, row, "(write-char 65536 f)", 65536);
  ExpectInt(d.in, row, "(write-char 10 f)", 10);
  ExpectInt(d.in, row, "(write-char 1 f)", 1);
  ExpectError(d.in, row, "(write-char 0 f)");
  ExpectError(d.in, row, "(write-char 65537 f)");
  ExpectError(d.in, row, "(write-char -1 f)");
  ExpectError(d.in, row, "(write-char 65.0 f)");
  ExpectError(d.in, row, "(write-char \"A\" f)");
  ExpectError(d.in, row, "(write-char nil f)");
  ExpectError(d.in, row, "(write-char 65 5)");
  ExpectError(d.in, row, "(write-char)");
  ExpectError(d.in, row, "(write-char 65 f f)");
  Run(d.in, "(close f)");
  d8test::Check(d.Get("c.txt") == std::string("A") + "\xC3\xA9" + "\xE2\x82\xAC" + "\xF0\x90\x80\x80" + "\n" + "\x01", "LISP-0376: the file holds the UTF-8 bytes of the six codes in order and nothing from the refused calls");
  ExpectError(d.in, row, "(write-char 65 f)");
  d8test::Check(d.printed.empty(), "LISP-0376: writing to a file prints nothing on the screen");
  ExpectInt(d.in, row, "(write-char 66)", 66);
  ExpectInt(d.in, row, "(write-char 10)", 10);
  d8test::Check(d.printed.size() == 1 && d.printed[0] == "B", "LISP-0376: without a file the character goes to the screen");
}

// D8-AUTOCAD-LISP-0259 (narrowed to the open-file form; reading the keyboard buffer is a separate row): "read-line returns the next line of text (without its line terminator) from an
// open file descriptor, and nil at end of file."
// Oracle: split the bytes by hand. "one\ntwo\n" -> "one", "two", nil; "a\nb" (no final newline) -> "a", "b", nil; "a\n\nb\n" -> "a", "", "b", nil (an empty line is the empty string,
// not nil); "x\r\ny\r\n" -> "x", "y", nil (a CR LF terminator is removed whole); "\n" -> "", nil; an empty file -> nil at once; 8000 characters on one line come back whole (the line is longer than
// any 4096-byte buffer); UTF-8 text comes back unchanged; after (read-char) took the "a" of "abc\ndef" the rest of the line is "bc"; a CR that is not part of a CR LF stays in the text ("p<CR>q\nr<CR>" gives "p<CR>q", "r<CR>", nil) and only one CR before the LF is part of the terminator ("x<CR><CR>\ny" gives "x<CR>", "y"). A number, a closed descriptor, no argument and two arguments are errors.
D8_EXTRA_TEST(Sq8ScriptLisp0259ReadLine) {
  Dir d("rl");
  const char* row = "LISP-0259 read-line";
  d.Put("two.txt", "one\ntwo\n");
  d.Put("nonl.txt", "a\nb");
  d.Put("blank.txt", "a\n\nb\n");
  d.Put("crlf.txt", "x\r\ny\r\n");
  d.Put("nl.txt", "\n");
  d.Put("empty.txt", "");
  d.Put("long.txt", std::string(8000, 'w') + "\nend\n");
  d.Put("uni.txt", "caf\xC3\xA9 \xE2\x82\xAC\n");
  d.Put("mix.txt", "abc\ndef\n");
  d.Put("cr.txt", "p\rq\nr\r");
  d.Put("crcr.txt", "x\r\r\ny");
  Run(d.in, "(setq f (open \"two.txt\" \"r\"))");
  ExpectPrinted(d.in, row, "(list (read-line f) (read-line f) (read-line f) (read-line f))", "(\"one\" \"two\" nil nil)");
  Run(d.in, "(close f) (setq f (open \"nonl.txt\" \"r\"))");
  ExpectPrinted(d.in, row, "(list (read-line f) (read-line f) (read-line f))", "(\"a\" \"b\" nil)");
  Run(d.in, "(close f) (setq f (open \"blank.txt\" \"r\"))");
  ExpectPrinted(d.in, row, "(list (read-line f) (read-line f) (read-line f) (read-line f))", "(\"a\" \"\" \"b\" nil)");
  Run(d.in, "(close f) (setq f (open \"crlf.txt\" \"r\"))");
  ExpectPrinted(d.in, row, "(list (read-line f) (read-line f) (read-line f))", "(\"x\" \"y\" nil)");
  Run(d.in, "(close f) (setq f (open \"nl.txt\" \"r\"))");
  ExpectPrinted(d.in, row, "(list (read-line f) (read-line f))", "(\"\" nil)");
  Run(d.in, "(close f) (setq f (open \"empty.txt\" \"r\"))");
  ExpectNil(d.in, row, "(read-line f)");
  Run(d.in, "(close f) (setq f (open \"long.txt\" \"r\"))");
  ExpectInt(d.in, row, "(strlen (setq l (read-line f)))", 8000);
  ExpectStr(d.in, row, "(read-line f)", "end");
  Run(d.in, "(close f) (setq f (open \"uni.txt\" \"r\"))");
  ExpectStr(d.in, row, "(read-line f)", "caf\xC3\xA9 \xE2\x82\xAC");
  Run(d.in, "(close f) (setq f (open \"cr.txt\" \"r\"))");
  ExpectStr(d.in, row, "(read-line f)", "p\rq");
  ExpectStr(d.in, row, "(read-line f)", "r\r");
  ExpectNil(d.in, row, "(read-line f)");
  Run(d.in, "(close f) (setq f (open \"crcr.txt\" \"r\"))");
  ExpectStr(d.in, row, "(read-line f)", "x\r");
  ExpectStr(d.in, row, "(read-line f)", "y");
  ExpectNil(d.in, row, "(read-line f)");
  Run(d.in, "(close f) (setq f (open \"mix.txt\" \"r\"))");
  ExpectInt(d.in, row, "(read-char f)", 97);
  ExpectStr(d.in, row, "(read-line f)", "bc");
  ExpectStr(d.in, row, "(read-line f)", "def");
  ExpectNil(d.in, row, "(read-line f)");
  Run(d.in, "(close f)");
  ExpectError(d.in, row, "(read-line f)");
  ExpectError(d.in, row, "(read-line 5)");
  ExpectError(d.in, row, "(read-line nil)");
  Run(d.in, "(setq g (open \"two.txt\" \"r\"))");
  ExpectError(d.in, row, "(read-line g g)");
  Run(d.in, "(close g)");
}

// D8-AUTOCAD-LISP-0343: "vl-prin1-to-string returns the text that prin1 would print for any AutoLISP data, including quotes and escaped backslashes for strings."
// Oracle: the prin1 notation written out by hand: a string in double quotes with an embedded quote as \" and a backslash as \\ ("a\b" holds one backslash and prints as "a\\b" with two);
// a symbol in upper case; integers in decimal; the reals 2.5 and 3.0 as 2.5 and 3.0; nil as nil and the true symbol as T; a list in parentheses with one space between the printed
// elements (strings inside it are quoted too); a dotted pair as (1 . 2); the empty list is nil. Negative controls: no argument and two arguments are errors.
D8_EXTRA_TEST(Sq8ScriptLisp0343Prin1ToString) {
  Interp in;
  const char* row = "LISP-0343 vl-prin1-to-string";
  ExpectStr(in, row, "(vl-prin1-to-string \"abc\")", "\"abc\"");
  ExpectStr(in, row, "(vl-prin1-to-string \"\")", "\"\"");
  ExpectStr(in, row, "(vl-prin1-to-string \"a\\\\b\")", "\"a\\\\b\"");
  ExpectStr(in, row, "(vl-prin1-to-string \"say \\\"hi\\\"\")", "\"say \\\"hi\\\"\"");
  ExpectStr(in, row, "(vl-prin1-to-string 'my-var)", "MY-VAR");
  ExpectStr(in, row, "(vl-prin1-to-string 42)", "42");
  ExpectStr(in, row, "(vl-prin1-to-string -7)", "-7");
  ExpectStr(in, row, "(vl-prin1-to-string 2.5)", "2.5");
  ExpectStr(in, row, "(vl-prin1-to-string 3.0)", "3.0");
  ExpectStr(in, row, "(vl-prin1-to-string nil)", "nil");
  ExpectStr(in, row, "(vl-prin1-to-string T)", "T");
  ExpectStr(in, row, "(vl-prin1-to-string '(1 \"a\" b))", "(1 \"a\" B)");
  ExpectStr(in, row, "(vl-prin1-to-string '(1 (2 \"x\")))", "(1 (2 \"x\"))");
  ExpectStr(in, row, "(vl-prin1-to-string '(1 . 2))", "(1 . 2)");
  ExpectStr(in, row, "(vl-prin1-to-string '())", "nil");
  ExpectError(in, row, "(vl-prin1-to-string)");
  ExpectError(in, row, "(vl-prin1-to-string 1 2)");
}

// D8-AUTOCAD-LISP-0344: "vl-princ-to-string returns the text that princ would print for any AutoLISP data, without surrounding quotes on strings."
// Oracle: the princ (display) notation by hand: strings without quotes and without escaping (a backslash stays one backslash, a quote stays a quote), also inside a list; symbols upper case;
// numbers, nil, T, lists and dotted pairs as in the prin1 notation. Negative controls: no argument and two arguments are errors.
D8_EXTRA_TEST(Sq8ScriptLisp0344PrincToString) {
  Interp in;
  const char* row = "LISP-0344 vl-princ-to-string";
  ExpectStr(in, row, "(vl-princ-to-string \"abc\")", "abc");
  ExpectStr(in, row, "(vl-princ-to-string \"\")", "");
  ExpectStr(in, row, "(vl-princ-to-string \"a\\\\b\")", "a\\b");
  ExpectStr(in, row, "(vl-princ-to-string \"say \\\"hi\\\"\")", "say \"hi\"");
  ExpectStr(in, row, "(vl-princ-to-string 'my-var)", "MY-VAR");
  ExpectStr(in, row, "(vl-princ-to-string 42)", "42");
  ExpectStr(in, row, "(vl-princ-to-string 2.5)", "2.5");
  ExpectStr(in, row, "(vl-princ-to-string nil)", "nil");
  ExpectStr(in, row, "(vl-princ-to-string T)", "T");
  ExpectStr(in, row, "(vl-princ-to-string '(1 \"a\" b))", "(1 a B)");
  ExpectStr(in, row, "(vl-princ-to-string '(1 (2 \"x\")))", "(1 (2 x))");
  ExpectStr(in, row, "(vl-princ-to-string '(\"p\" . 2))", "(p . 2)");
  ExpectError(in, row, "(vl-princ-to-string)");
  ExpectError(in, row, "(vl-princ-to-string 1 2)");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
