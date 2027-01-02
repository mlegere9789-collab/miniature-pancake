// SQ9 script squad, output, string-ordering, environment, temporary-name, file-search and load functions of the AutoLISP-style runtime
// (dino8-app/src/script/Lisp.cpp, compiled into this binary). Each test is one Parity Register row; the files are made and read back here with std::ofstream /
// std::ifstream / std::filesystem (independent of the interpreter) and the expected values are worked out in the comments, never from running the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq8_script_harness.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>

namespace {

using namespace sq8;
namespace fs = std::filesystem;

struct Dir {
  fs::path root;
  Interp in;
  std::vector<std::string> printed;
  explicit Dir(const std::string& tag) {
    root = fs::temp_directory_path() / ("d8_sq9_script_" + tag + "_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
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

// Sets (or unsets, value == nullptr) an environment variable for the life of the object and restores the earlier state.
struct EnvVar {
  std::string name;
  bool had = false;
  std::string old;
  EnvVar(const std::string& n, const char* value) : name(n) {
    if (const char* o = std::getenv(n.c_str())) { had = true; old = o; }
    Set(value);
  }
  void Set(const char* value) const {
#ifdef _WIN32
    _putenv_s(name.c_str(), value ? value : "");
#else
    if (value) setenv(name.c_str(), value, 1); else unsetenv(name.c_str());
#endif
  }
  ~EnvVar() { Set(had ? old.c_str() : nullptr); }
};

// An AutoLISP string literal for arbitrary text (backslash and quote escaped).
std::string Lit(const std::string& t) {
  std::string o = "\"";
  for (char ch : t) { if (ch == '"' || ch == '\\') o += '\\'; o += ch; }
  return o + "\"";
}

// D8-AUTOCAD-LISP-0251: "prin1 prints the evaluated expression in its machine-readable (quoted, escaped) form with no trailing newline to the command line or to an open file
// descriptor, and returns that expression; with no arguments it returns a null symbol."
// Clauses: the printed form is the quoted-and-escaped one (strings in double quotes with \" and \\ and \n escapes, symbols in upper case, reals with a decimal point, lists in parentheses);
// the expression is evaluated first; nothing is added after the text (two calls run together on one line; a file holds the plain concatenation); the text goes to the screen without a
// descriptor and to the file with one (and then not to the screen); the returned value is the expression (also for a file); no argument prints nothing and returns nil;
// a closed descriptor, a non-descriptor, a file open for reading and three arguments are errors.
// Oracle (written by hand): "a" -> "a" with quotes; the string  q"b\c  (quote and backslash inside) -> "q\"b\\c"; the string a<LF>b -> "a\nb" (backslash n); 'sym -> SYM; 2.5 -> 2.5; 3.0 -> 3.0;
// (+ 1 2) -> 3 (evaluated); '(1 "x" 2.5) -> (1 "x" 2.5); nil -> nil; T -> T.
D8_EXTRA_TEST(Sq9ScriptLisp0251Prin1) {
  Dir d("prin1");
  const char* row = "LISP-0251 prin1";
  // to the screen
  ExpectStr(d.in, row, "(prin1 \"a\")", "a");
  d.in.FlushOutput();
  d8test::Check(d.printed.size() == 1 && d.printed[0] == "\"a\"", "LISP-0251: (prin1 \"a\") shows the quoted text");
  d.printed.clear();
  Run(d.in, "(prin1 \"a\") (prin1 \"b\")");
  d8test::Check(d.printed.empty(), "LISP-0251: prin1 adds no newline, so nothing is complete yet");
  d.in.FlushOutput();
  d8test::Check(d.printed.size() == 1 && d.printed[0] == "\"a\"\"b\"", "LISP-0251: two prin1 calls end up on one line");
  d.printed.clear();
  const struct { const char* expr; const char* shown; } kScreen[] = {
      {"(prin1 \"q\\\"b\\\\c\")", "\"q\\\"b\\\\c\""},
      {"(prin1 \"a\\nb\")", "\"a\\nb\""},
      {"(prin1 'sym)", "SYM"},
      {"(prin1 2.5)", "2.5"},
      {"(prin1 3.0)", "3.0"},
      {"(prin1 (+ 1 2))", "3"},
      {"(prin1 '(1 \"x\" 2.5))", "(1 \"x\" 2.5)"},
      {"(prin1 nil)", "nil"},
      {"(prin1 T)", "T"},
      {"(prin1 \"\")", "\"\""},
      {"(prin1 '(1 . 2))", "(1 . 2)"},
      {"(prin1 (ssadd))", "<Selection set: 0>"},
      {"(prin1 '(\"a\" . \"b\"))", "(\"a\" . \"b\")"},
  };
  for (const auto& c : kScreen) {
    Run(d.in, c.expr);
    d.in.FlushOutput();
    d8test::Check(d.printed.size() == 1 && d.printed[0] == c.shown, (std::string("LISP-0251: ") + c.expr + " shows " + c.shown).c_str());
    d.printed.clear();
  }
  // the returned value is the expression
  ExpectInt(d.in, row, "(prin1 (+ 1 2))", 3);
  ExpectReal(d.in, row, "(prin1 2.5)", 2.5, 1e-12);
  ExpectPrinted(d.in, row, "(prin1 '(a \"b\"))", "(A \"b\")");
  ExpectNil(d.in, row, "(prin1)");
  d.in.FlushOutput();
  d.printed.clear();
  Run(d.in, "(prin1)");
  d.in.FlushOutput();
  d8test::Check(d.printed.empty(), "LISP-0251: (prin1) with no argument prints nothing");
  // to a file
  Run(d.in, "(setq f (open \"p.txt\" \"w\"))");
  ExpectStr(d.in, row, "(prin1 \"a\\\"b\" f)", "a\"b");
  ExpectInt(d.in, row, "(prin1 12 f)", 12);
  ExpectPrinted(d.in, row, "(prin1 'sym f)", "SYM");
  ExpectPrinted(d.in, row, "(prin1 '(1 \"x\" 2.5) f)", "(1 \"x\" 2.5)");
  ExpectNil(d.in, row, "(prin1 nil f)");
  ExpectStr(d.in, row, "(prin1 \"a\\nb\" f)", "a\nb");
  ExpectError(d.in, row, "(prin1 \"x\" 5)");
  ExpectError(d.in, row, "(prin1 \"x\" nil)");
  ExpectError(d.in, row, "(prin1 \"x\" f f)");
  Run(d.in, "(close f)");
  d8test::Check(d.Get("p.txt") == "\"a\\\"b\"12SYM(1 \"x\" 2.5)nil\"a\\nb\"", "LISP-0251: the file holds the escaped texts one right after the other, no newline, nothing from refused calls");
  d.in.FlushOutput();
  d8test::Check(d.printed.empty(), "LISP-0251: writing to a file prints nothing on the screen");
  ExpectError(d.in, row, "(prin1 \"x\" f)");
  Run(d.in, "(setq g (open \"p.txt\" \"r\"))");
  ExpectError(d.in, row, "(prin1 \"x\" g)");
  Run(d.in, "(close g)");
  d8test::Check(d.Get("p.txt") == "\"a\\\"b\"12SYM(1 \"x\" 2.5)nil\"a\\nb\"", "LISP-0251: a refused write leaves the file as it was");
  Run(d.in, "(setq h (open \"p.txt\" \"a\"))");
  Run(d.in, "(prin1 \"+\" h)");
  Run(d.in, "(close h)");
  d8test::Check(d.Get("p.txt") == "\"a\\\"b\"12SYM(1 \"x\" 2.5)nil\"a\\nb\"\"+\"", "LISP-0251: an appending file receives the text after the old content");
}

// D8-AUTOCAD-LISP-0537 (narrowed to the code point order of the text, ASCII letters folded; the code-page-aware collation is the separate row D8-AUTOCAD-SPLIT-5302): "acet-str-collate
// compares two strings for sort order and returns -1, 0 or 1 for less, equal or greater, ignoring case unless matchCase is non-nil, and reports its usage when an argument is not a string."
// Clauses: -1 / 0 / 1 for before / equal / after; the first difference decides; a proper prefix sorts first; the empty string sorts first; case ignored without the third argument or with nil;
// case kept when matchCase is non-nil (T, an integer or a string: any non-nil value, 0 included); digits compare as characters; non-ASCII text by code point; a non-string argument,
// a missing argument and four arguments report the usage in an error message.
// Oracle (character codes, ASCII chart: 0-9 are 48-57, A-Z 65-90, a-z 97-122): ("a","B") ignoring case compares a(97->a) with b -> a < b -> -1; ("B","a") -> 1; ("a","A") -> 0;
// ("abc","ABD") -> c < d -> -1; ("abc","ABC") -> 0; ("ab","abc") -> -1; ("abc","ab") -> 1; ("","") -> 0; ("","a") -> -1; ("a","") -> 1; ("10","9") -> '1' < '9' -> -1; ("a1","a2") -> -1;
// with matchCase the codes are compared as they are: ("a","A") 97 > 65 -> 1; ("A","a") -> -1; ("a","a") -> 0; ("a","B") 97 > 66 -> 1 (it is -1 ignoring case); ("B","a") -> -1;
// the letters fold to lower case, so the characters between Z and a rank below the letters: ("_","a") -> '_' is 95 and a is 97 -> -1, ("[","a") -> -1, ("Z","_") -> z is 122 above 95 -> 1, ("a","_") -> 1;
// U+00E9 (C3 A9 in UTF-8) is above "z" (7A): ("é","z") -> 1 whatever the case rule.
D8_EXTRA_TEST(Sq9ScriptLisp0537StrCollate) {
  Interp in;
  const char* row = "LISP-0537 acet-str-collate";
  const struct { const char* a; const char* b; const char* mc; int want; } kCases[] = {
      {"a", "B", nullptr, -1}, {"B", "a", nullptr, 1}, {"a", "A", nullptr, 0}, {"abc", "ABD", nullptr, -1}, {"abc", "ABC", nullptr, 0}, {"ab", "abc", nullptr, -1}, {"abc", "ab", nullptr, 1},
      {"", "", nullptr, 0}, {"", "a", nullptr, -1}, {"a", "", nullptr, 1}, {"10", "9", nullptr, -1}, {"a1", "a2", nullptr, -1}, {"Z", "a", nullptr, 1}, {"z", "A", nullptr, 1},
      {"a", "A", "nil", 0}, {"a", "B", "nil", -1},
      {"a", "A", "T", 1}, {"A", "a", "T", -1}, {"a", "a", "T", 0}, {"a", "B", "T", 1}, {"B", "a", "T", -1}, {"a", "A", "0", 1}, {"a", "A", "\"x\"", 1}, {"a", "A", "1", 1},
      {"ab", "AB", "T", 1}, {"AB", "ab", "T", -1}, {"Ab", "AB", "T", 1},
      {"_", "a", nullptr, -1}, {"[", "a", nullptr, -1}, {"Z", "_", nullptr, 1}, {"a", "_", nullptr, 1}, {"_", "A", nullptr, -1}, {"_", "A", "T", 1}, {"A", "_", "T", -1},
      {"\xC3\xA9", "z", nullptr, 1}, {"\xC3\xA9", "z", "T", 1}, {"z", "\xC3\xA9", nullptr, -1},
  };
  for (const auto& c : kCases) {
    const std::string expr = "(acet-str-collate " + Lit(c.a) + " " + Lit(c.b) + (c.mc ? std::string(" ") + c.mc : std::string()) + ")";
    ExpectInt(in, row, expr, c.want);
  }
  for (const char* bad : {"(acet-str-collate 1 \"a\")", "(acet-str-collate \"a\" 1)", "(acet-str-collate \"a\" nil)", "(acet-str-collate nil \"a\")", "(acet-str-collate \"a\")",
                          "(acet-str-collate)", "(acet-str-collate \"a\" \"b\" T T)", "(acet-str-collate 'a 'b)"}) {
    const Outcome o = Run(in, bad);
    Report(o.threw && o.what.find("acet-str-collate") != std::string::npos, row, bad, "an error that names the usage", Show(o));
  }
}

// D8-AUTOCAD-LISP-0182 (narrowed to environment variables; registry variables are the separate row D8-AUTOCAD-SPLIT-5303): "(getenv variable-name) returns the string value of an
// exact-case environment variable, or nil if it does not exist."
// Clauses: the value comes back as a string exactly as set (spaces, semicolons, backslashes, non-ASCII bytes kept); a variable that is not set is nil, also one that was removed;
// two variables keep their own values; the name matches in exact case (a different case is a different, unset, variable) on platforms with case-sensitive names; a non-string argument and
// the wrong number of arguments are errors.
// Oracle: the test sets the variables itself with setenv before the call and unsets them after: value "C:\Acad;D:\x y" comes back identical; "plain" identical; an unset name gives nil.
D8_EXTRA_TEST(Sq9ScriptLisp0182Getenv) {
  Interp in;
  const char* row = "LISP-0182 getenv";
  EnvVar a("D8SQ9_GETENV_A", "C:\\Acad;D:\\x y");
  EnvVar b("D8SQ9_GETENV_B", "plain");
  EnvVar u("D8SQ9_GETENV_UTF", "caf\xC3\xA9");
  EnvVar none("D8SQ9_GETENV_NONE", nullptr);
  ExpectStr(in, row, "(getenv \"D8SQ9_GETENV_A\")", "C:\\Acad;D:\\x y");
  ExpectStr(in, row, "(getenv \"D8SQ9_GETENV_B\")", "plain");
  ExpectStr(in, row, "(getenv \"D8SQ9_GETENV_UTF\")", "caf\xC3\xA9");
  ExpectNil(in, row, "(getenv \"D8SQ9_GETENV_NONE\")");
  ExpectNil(in, row, "(getenv \"D8SQ9_GETENV_NEVER_SET\")");
  ExpectNil(in, row, "(getenv \"\")");
#ifndef _WIN32
  ExpectNil(in, row, "(getenv \"d8sq9_getenv_b\")");
#endif
  b.Set(nullptr);
  ExpectNil(in, row, "(getenv \"D8SQ9_GETENV_B\")");
  ExpectStr(in, row, "(getenv \"D8SQ9_GETENV_A\")", "C:\\Acad;D:\\x y");
  b.Set("second");
  ExpectStr(in, row, "(getenv \"D8SQ9_GETENV_B\")", "second");
  ExpectError(in, row, "(getenv 5)");
  ExpectError(in, row, "(getenv nil)");
  ExpectError(in, row, "(getenv 'D8SQ9_GETENV_A)");
  ExpectError(in, row, "(getenv)");
  ExpectError(in, row, "(getenv \"a\" \"b\")");
}

// D8-AUTOCAD-LISP-0333 (narrowed: only the directory and the form of the result are pinned, not a host-specific suffix): "vl-filename-mktemp returns a unique temporary file name built from an
// optional pattern (default "$VL~~"), directory (falling back to pattern directory, TMP, TEMP, then current directory) and extension, and deletes all names it generated when the application exits."
// Clauses: the default pattern is $VL~~; the directory argument wins over the directory in the pattern, which wins over TMP, which wins over TEMP, which wins over the current directory;
// the extension argument is appended (and replaces a pattern extension; a pattern extension is kept when no argument is given); the name starts with directory, a separator and the pattern base
// and has a suffix of letters and digits that makes it unique (no two calls equal, none equal to an existing file); files created under the generated names disappear when the
// interpreter ends and unrelated files do not; a non-string argument and four arguments are errors.
// Oracle: names are checked against their parts written here: start == dir + "/" + base, end == extension, the middle is non-empty and alphanumeric; uniqueness by set membership and by pre-creating
// files named like the first candidates; the current directory comes from std::filesystem::current_path.
D8_EXTRA_TEST(Sq9ScriptLisp0333FilenameMktemp) {
  Dir d("mk");
  const std::string tmp = d.P("tmpdir").string(), temp = d.P("tempdir").string(), pdir = d.P("patdir").string(), adir = d.P("argdir").string();
  for (const std::string& s : {tmp, temp, pdir, adir}) fs::create_directories(s);
  const char* row = "LISP-0333 vl-filename-mktemp";
  auto check_name = [&](const std::string& expr, const std::string& prefix, const std::string& suffix, const char* what) {
    const Outcome o = Run(d.in, expr);
    bool ok = !o.threw && o.v.t == Value::T::Str;
    std::string name = ok ? o.v.s : std::string();
    ok = ok && name.size() > prefix.size() + suffix.size() && name.compare(0, prefix.size(), prefix) == 0 && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0;
    if (ok) {
      const std::string mid = name.substr(prefix.size(), name.size() - prefix.size() - suffix.size());
      for (char c : mid) ok = ok && std::isalnum(static_cast<unsigned char>(c));
      std::error_code ec;
      ok = ok && !fs::exists(name, ec);
    }
    Report(ok, row, expr, std::string(what) + ": starts " + prefix + " ends " + suffix, Show(o));
    return name;
  };
  {
    EnvVar t("TMP", tmp.c_str());
    EnvVar e("TEMP", temp.c_str());
    check_name("(vl-filename-mktemp)", tmp + "/$VL~~", "", "default pattern, TMP, no extension");
    check_name("(vl-filename-mktemp nil)", tmp + "/$VL~~", "", "nil pattern is the default");
    check_name("(vl-filename-mktemp \"abc\")", tmp + "/abc", "", "pattern, TMP wins over TEMP");
    check_name("(vl-filename-mktemp \"abc\" nil \".dat\")", tmp + "/abc", ".dat", "extension argument");
    check_name("(vl-filename-mktemp \"abc\" " + Lit(adir) + " \".dat\")", adir + "/abc", ".dat", "directory argument");
    check_name("(vl-filename-mktemp \"abc\" " + Lit(adir + "/") + " \".dat\")", adir + "/abc", ".dat", "directory argument with a trailing separator");
    check_name("(vl-filename-mktemp " + Lit(pdir + "/xyz") + ")", pdir + "/xyz", "", "pattern directory wins over TMP");
    check_name("(vl-filename-mktemp " + Lit(pdir + "/xyz") + " " + Lit(adir) + ")", adir + "/xyz", "", "directory argument wins over the pattern directory");
    check_name("(vl-filename-mktemp \"abc.tmp\")", tmp + "/abc", ".tmp", "pattern extension kept");
    check_name("(vl-filename-mktemp \"a.t\")", tmp + "/a", ".t", "short pattern with an extension");
    check_name("(vl-filename-mktemp \"abc.tmp\" nil \".dat\")", tmp + "/abc", ".dat", "extension argument replaces the pattern extension");
    check_name("(vl-filename-mktemp nil nil \".log\")", tmp + "/$VL~~", ".log", "default pattern with extension");
  }
  {
    EnvVar t("TMP", nullptr);
    EnvVar e("TEMP", temp.c_str());
    check_name("(vl-filename-mktemp \"abc\")", temp + "/abc", "", "TEMP when TMP is not set");
  }
  {
    EnvVar t("TMP", nullptr);
    EnvVar e("TEMP", nullptr);
    check_name("(vl-filename-mktemp \"abc\")", fs::current_path().string() + "/abc", "", "current directory when neither is set");
  }
  {
    EnvVar t("TMP", tmp.c_str());
    // uniqueness: many calls, all different; names that exist already are never handed out
    std::set<std::string> seen;
    bool all_new = true;
    for (int k = 0; k < 40; ++k) {
      const Outcome o = Run(d.in, "(vl-filename-mktemp \"u\")");
      all_new = all_new && !o.threw && o.v.t == Value::T::Str && seen.insert(o.v.s).second;
      if (!o.threw && k % 2 == 0) { std::ofstream(o.v.s) << "x"; }   // half of the names get created, like a caller that uses them
    }
    d8test::Check(all_new && seen.size() == 40, "LISP-0333: forty calls give forty different names");
    // a directory that already holds files named like the first candidates still gets a free name
    Dir d2("mk2");
    d2.in.host.print = nullptr;
    fs::create_directories(d2.P("t"));
    for (int k = 0; k < 64; ++k) {
      char hex[16];
      std::snprintf(hex, sizeof hex, "%05X", k);
      std::ofstream(d2.P("t") / (std::string("p") + hex)) << "x";
    }
    const Outcome o = Run(d2.in, "(vl-filename-mktemp \"p\" " + Lit(d2.P("t").string()) + ")");
    std::error_code ec;
    d8test::Check(!o.threw && o.v.t == Value::T::Str && !fs::exists(o.v.s, ec) && o.v.s.compare(0, d2.P("t").string().size() + 2, d2.P("t").string() + "/p") == 0,
                  "LISP-0333: a name that already exists is never returned");
  }
  // names disappear with the interpreter, other files stay
  std::string made1, made2;
  const std::string keep = d.P("argdir/keep.dat").string();
  {
    Interp in2;
    const Outcome a = Run(in2, "(vl-filename-mktemp \"gone\" " + Lit(adir) + " \".dat\")");
    const Outcome b = Run(in2, "(vl-filename-mktemp \"gone\" " + Lit(adir) + " \".dat\")");
    made1 = a.v.s;
    made2 = b.v.s;
    std::ofstream(made1) << "temp1";
    std::ofstream(made2) << "temp2";
    std::ofstream(keep) << "keep";
    std::error_code ec;
    d8test::Check(fs::exists(made1, ec) && fs::exists(made2, ec) && made1 != made2 && !made1.empty(), "LISP-0333: the generated files exist while the interpreter lives");
  }
  std::error_code ec;
  d8test::Check(!fs::exists(made1, ec) && !fs::exists(made2, ec), "LISP-0333: every generated name is deleted when the interpreter ends");
  d8test::Check(fs::exists(keep, ec), "LISP-0333: a file the interpreter did not name is left alone");
  ExpectError(d.in, row, "(vl-filename-mktemp 5)");
  ExpectError(d.in, row, "(vl-filename-mktemp \"a\" 5)");
  ExpectError(d.in, row, "(vl-filename-mktemp \"a\" nil 5)");
  ExpectError(d.in, row, "(vl-filename-mktemp \"a\" nil \".x\" \"extra\")");
}

// D8-AUTOCAD-LISP-0170 (narrowed to the directories the host lists as its support and trusted paths): "(findfile filename) searches the support library and trusted paths (or only the given
// directory when a path prefix is supplied) for a file or directory, returning its fully qualified name or nil."
// Clauses: a bare name is looked for in each listed directory in order and the first hit is returned as a full (absolute) name; a directory is found like a file; a name found nowhere is nil;
// a name with a directory part is looked for only there (an absolute one as given, a relative one from the drawing directory, never in the listed directories) and returned in full when it exists;
// with no directories listed a bare name is nil; the empty name is nil; a non-string argument and the wrong number of arguments are errors.
// Oracle: the layout is built here with std::filesystem: lib1/only1.lsp, lib2/only2.lsp, lib1/both.lsp and lib2/both.lsp (different text), lib2/subdir/, drawing/rel/x.lsp, lib1/rel/y.lsp;
// the expected names are the directory path joined with the file name (fs::path operator/), normalised lexically.
D8_EXTRA_TEST(Sq9ScriptLisp0170Findfile) {
  Dir d("ff");
  const char* row = "LISP-0170 findfile";
  const fs::path lib1 = d.P("lib1"), lib2 = d.P("lib2"), drawing = d.P("drawing");
  fs::create_directories(lib1 / "rel");
  fs::create_directories(lib2 / "subdir");
  fs::create_directories(drawing / "rel");
  d.Put("lib1/only1.lsp", "1");
  d.Put("lib2/only2.lsp", "2");
  d.Put("lib1/both.lsp", "b1");
  d.Put("lib2/both.lsp", "b2");
  d.Put("lib1/rel/y.lsp", "y");
  d.Put("drawing/rel/x.lsp", "x");
  d.Put("drawing/local.lsp", "l");
  const std::string dd = drawing.string();
  d.in.host.drawing_dir = [dd]() { return dd; };
  const std::string l1 = lib1.string(), l2 = lib2.string();
  d.in.host.support_dirs = [l1, l2]() { return std::vector<std::string>{l1, l2}; };
  auto full = [](const fs::path& p) { return p.lexically_normal().string(); };
  ExpectStr(d.in, row, "(findfile \"only1.lsp\")", full(lib1 / "only1.lsp"));
  {  // a listed directory written with a dot-dot comes back as a clean full name
    const std::string odd = (lib1 / ".." / "lib1").string();
    d.in.host.support_dirs = [odd, l2x = lib2.string()]() { return std::vector<std::string>{odd, l2x}; };
    ExpectStr(d.in, row, "(findfile \"only1.lsp\")", full(lib1 / "only1.lsp"));
    const std::string a1 = lib1.string(), a2 = lib2.string();
    d.in.host.support_dirs = [a1, a2]() { return std::vector<std::string>{a1, a2}; };
  }
  ExpectStr(d.in, row, "(findfile \"only2.lsp\")", full(lib2 / "only2.lsp"));
  ExpectStr(d.in, row, "(findfile \"both.lsp\")", full(lib1 / "both.lsp"));
  ExpectStr(d.in, row, "(findfile \"subdir\")", full(lib2 / "subdir"));
  ExpectNil(d.in, row, "(findfile \"missing.lsp\")");
  ExpectNil(d.in, row, "(findfile \"local.lsp\")");   // the drawing directory is not a listed directory
  ExpectNil(d.in, row, "(findfile \"\")");
  ExpectNil(d.in, row, "(findfile \"ONLY1.LSP\")");
#ifndef _WIN32
  ExpectNil(d.in, row, "(findfile \"Only1.lsp\")");
#endif
  // a name with a directory part: only there
  ExpectStr(d.in, row, "(findfile " + Lit((lib2 / "only2.lsp").string()) + ")", full(lib2 / "only2.lsp"));
  ExpectNil(d.in, row, "(findfile " + Lit((lib2 / "only1.lsp").string()) + ")");
  ExpectStr(d.in, row, "(findfile \"rel/x.lsp\")", full(drawing / "rel" / "x.lsp"));
  ExpectNil(d.in, row, "(findfile \"rel/y.lsp\")");   // exists under a listed directory but not under the drawing directory
  ExpectNil(d.in, row, "(findfile \"rel/nothing.lsp\")");
  ExpectStr(d.in, row, "(findfile " + Lit((lib2 / "subdir").string()) + ")", full(lib2 / "subdir"));
  // no directories listed
  Interp bare;
  ExpectNil(bare, row, "(findfile \"only1.lsp\")");
  ExpectError(d.in, row, "(findfile 5)");
  ExpectError(d.in, row, "(findfile nil)");
  ExpectError(d.in, row, "(findfile)");
  ExpectError(d.in, row, "(findfile \"a\" \"b\")");
}

// D8-AUTOCAD-LISP-0040 (narrowed to the interpreter's load: no startup-file search order): "Dino 8 must abandon the remainder of a startup LISP file when an error occurs, fail on missing files, and support
// load's onfailure argument that gets returned (and so lets loading continue) instead of raising an error."
// Clauses: the forms of the file before an error keep their effect and the forms after it never run; the error reaches the caller; a missing file is an error; with onfailure a missing file
// returns the onfailure value instead and the caller's later forms still run; a file that fails half-way with onfailure given returns it too (rest of that file still abandoned);
// a file without an extension is found as .lsp; a good file returns the value of its last form; the next load after a failure works.
// Oracle (the files are strings given by hand): startup = "(setq a 1) (error \"boom\") (setq b 2)" -> a is 1, b stays unbound (nil), the load raises "boom"; load of a missing name raises;
// (load "missing" "MSG") -> "MSG"; the caller "(setq r (load \"missing\" \"MSG\")) (setq after 1)" -> r = "MSG", after = 1; "(load \"half\" \"FAILED\")" -> "FAILED" with c = 1 and d unbound;
// "good" = "(setq g 5) 42" -> 42 with g = 5; "(load \"good\")" (no extension asked for "good.lsp") finds "good.lsp"; "dir.d/tool" finds "dir.d/tool.lsp" (the period is in the directory),
// "other.txt" does not find "other.txt.lsp" (the name has an extension).
D8_EXTRA_TEST(Sq9ScriptLisp0040LoadFailure) {
  Interp in;
  const char* row = "LISP-0040 load";
  std::map<std::string, std::string> files = {
      {"startup.lsp", "(setq a 1) (error \"boom\") (setq b 2)"},
      {"half.lsp", "(setq c 1) (car 5) (setq d 2)"},
      {"good.lsp", "(setq g 5) 42"},
      {"caller.lsp", "(setq r (load \"missing\" \"MSG\")) (setq after 1)"},
      {"caller2.lsp", "(setq r2 (load \"missing2\")) (setq after2 1)"},
      {"dir.d/tool.lsp", "(setq tl 7) 8"},
      {"other.txt.lsp", "(setq ot 1) 9"},
  };
  in.host.read_file = [&files](const std::string& path, std::string& text) {
    auto it = files.find(path);
    if (it == files.end()) return false;
    text = it->second;
    return true;
  };
  Outcome o = Run(in, "(load \"startup.lsp\")");
  Report(o.threw && o.what.find("boom") != std::string::npos, row, "(load \"startup.lsp\")", "the error boom reaches the caller", Show(o));
  ExpectInt(in, row, "a", 1);
  ExpectNil(in, row, "b");
  o = Run(in, "(load \"missing.lsp\")");
  Report(o.threw, row, "(load \"missing.lsp\")", "an error for a missing file", Show(o));
  ExpectStr(in, row, "(load \"missing.lsp\" \"MSG\")", "MSG");
  ExpectInt(in, row, "(load \"missing.lsp\" 7)", 7);
  ExpectNil(in, row, "(load \"missing.lsp\" nil)");
  ExpectStr(in, row, "(load \"half.lsp\" \"FAILED\")", "FAILED");
  ExpectInt(in, row, "c", 1);
  ExpectNil(in, row, "d");
  o = Run(in, "(load \"half.lsp\")");
  Report(o.threw, row, "(load \"half.lsp\")", "an error from the failing form", Show(o));
  ExpectInt(in, row, "(load \"good.lsp\")", 42);
  ExpectInt(in, row, "g", 5);
  ExpectInt(in, row, "(load \"good\")", 42);
  ExpectInt(in, row, "(load \"good.lsp\" \"unused\")", 42);
  ExpectInt(in, row, "(load \"dir.d/tool\")", 8);   // a period in the directory part is not an extension: .lsp is still tried
  ExpectInt(in, row, "tl", 7);
  o = Run(in, "(load \"other.txt\")");   // a name with an extension of its own gets no .lsp added
  Report(o.threw, row, "(load \"other.txt\")", "an error: only other.txt.lsp exists", Show(o));
  ExpectNil(in, row, "ot");
  // a failed load does not stop the next one, and a load that returned its onfailure value lets the caller go on
  ExpectInt(in, row, "(load \"caller.lsp\")", 1);
  ExpectStr(in, row, "r", "MSG");
  ExpectInt(in, row, "after", 1);
  o = Run(in, "(load \"caller2.lsp\")");
  Report(o.threw, row, "(load \"caller2.lsp\")", "an error: no onfailure given", Show(o));
  ExpectNil(in, row, "r2");
  ExpectNil(in, row, "after2");
  ExpectInt(in, row, "(load \"good.lsp\")", 42);
  ExpectError(in, row, "(load)");
  ExpectError(in, row, "(load 5)");
  ExpectError(in, row, "(load \"a\" \"b\" \"c\")");
}

// D8-AUTOCAD-LISP-0108 (narrowed to the message and the return value; the modal dialog box and the shortening of over-long text are the separate row D8-AUTOCAD-SPLIT-5304): "alert shows a message
// string (newlines allowed) and always returns nil."
// Clauses: the message is handed to the host's message output as written, a newline starting a new line; the result is nil whatever the text (empty, long, non-ASCII, many lines); a
// non-string argument and the wrong number of arguments are errors that show nothing.
// Oracle: "That function<LF>is not available." is two lines "That function" and "is not available."; a single-line text is one line; "a<LF>b<LF>c" is three; UTF-8 text is passed byte for byte;
// a 1000-character text arrives whole (the shortening is not part of this row).
D8_EXTRA_TEST(Sq9ScriptLisp0108Alert) {
  Dir d("alert");
  const char* row = "LISP-0108 alert";
  ExpectNil(d.in, row, "(alert \"One line.\")");
  d8test::Check(d.printed == std::vector<std::string>{"One line."}, "LISP-0108: a one-line message arrives as one line");
  d.printed.clear();
  ExpectNil(d.in, row, "(alert \"That function\\nis not available.\")");
  d8test::Check(d.printed == std::vector<std::string>({"That function", "is not available."}), "LISP-0108: a newline starts a new line of the message");
  d.printed.clear();
  ExpectNil(d.in, row, "(alert \"a\\nb\\nc\")");
  d8test::Check(d.printed == std::vector<std::string>({"a", "b", "c"}), "LISP-0108: three lines");
  d.printed.clear();
  ExpectNil(d.in, row, "(alert \"caf\xC3\xA9 \xE2\x82\xAC\")");
  d8test::Check(d.printed == std::vector<std::string>{"caf\xC3\xA9 \xE2\x82\xAC"}, "LISP-0108: UTF-8 text arrives byte for byte");
  d.printed.clear();
  const std::string longtext(1000, 'x');
  ExpectNil(d.in, row, "(alert " + Lit(longtext) + ")");
  d8test::Check(d.printed == std::vector<std::string>{longtext}, "LISP-0108: a long message arrives whole");
  d.printed.clear();
  ExpectNil(d.in, row, "(alert \"\")");
  ExpectNil(d.in, row, "(progn (alert \"x\") (setq z 3) nil)");
  d.printed.clear();
  ExpectError(d.in, row, "(alert 5)");
  ExpectError(d.in, row, "(alert nil)");
  ExpectError(d.in, row, "(alert 'abc)");
  ExpectError(d.in, row, "(alert '(\"a\"))");
  ExpectError(d.in, row, "(alert)");
  ExpectError(d.in, row, "(alert \"a\" \"b\")");
  d8test::Check(d.printed.empty(), "LISP-0108: refused calls show nothing");
}

// D8-AUTOCAD-LISP-0084 (narrowed to the call of *error*; (command) with no arguments in the handler and vl-exit-with-value are the separate row D8-AUTOCAD-SPLIT-5305): "Dino 8's AutoLISP runtime must
// call a user-defined *error* function with a description string whenever an AutoLISP error occurs."
// Clauses: after (defun *error* (msg) ...) every error at top level calls it exactly once with a string; (error "text") gives "text" and a division by zero gives "divide by zero"; the rest of
// the failed input is abandoned (earlier forms keep their effect) and the interpreter carries on with the next input; an error nested in a called function reaches the handler too; an error caught
// by vl-catch-all-apply does not; with no handler (or a handler that is not a function) the error is raised to the caller instead; an error inside the handler itself is raised, not handled again.
// Oracle: the handler stores its argument in msg and adds 1 to n; "(setq x 1) (error "boom") (setq y 2)" leaves x = 1, y unbound, msg = "boom", n = 1; "(/ 1 0)" leaves msg = "divide by zero".
D8_EXTRA_TEST(Sq9ScriptLisp0084ErrorHandler) {
  Interp in;
  const char* row = "LISP-0084 *error*";
  ExpectError(in, row, "(error \"before\")");   // no handler yet: the error is raised
  Run(in, "(setq n 0)");
  Run(in, "(defun *error* (m) (setq msg m) (setq n (1+ n)))");
  Outcome o = Run(in, "(setq x 1) (error \"boom\") (setq y 2)");
  Report(!o.threw, row, "(error \"boom\") with a handler", "no error reaches the caller", Show(o));
  ExpectStr(in, row, "msg", "boom");
  ExpectInt(in, row, "n", 1);
  ExpectInt(in, row, "x", 1);
  ExpectNil(in, row, "y");
  Run(in, "(/ 1 0)");
  ExpectStr(in, row, "msg", "divide by zero");
  ExpectInt(in, row, "n", 2);
  Run(in, "(car 5)");
  ExpectInt(in, row, "n", 3);
  o = Run(in, "msg");
  Report(!o.threw && o.v.t == Value::T::Str && !o.v.s.empty(), row, "msg after (car 5)", "a non-empty string", Show(o));
  Run(in, "(defun deep (a) (if (> a 0) (deep (1- a)) (error \"deep failure\")))");
  Run(in, "(deep 3)");
  ExpectStr(in, row, "msg", "deep failure");
  ExpectInt(in, row, "n", 4);
  Run(in, "(setq r (vl-catch-all-apply '/ '(1 0)))");
  ExpectInt(in, row, "n", 4);   // caught inside: the handler is not called
  ExpectT(in, row, "(vl-catch-all-error-p r)");
  Run(in, "(error \"again\")");
  ExpectStr(in, row, "msg", "again");
  ExpectInt(in, row, "n", 5);
  Run(in, "(setq z 9)");
  ExpectInt(in, row, "z", 9);   // the next input runs normally
  ExpectInt(in, row, "n", 5);   // and no error means no call
  Run(in, "(setq n3 0)");   // a runaway loop hits the evaluation step limit; the handler still gets a fresh step budget and runs to its end
  Run(in, "(defun *error* (m) (setq msg3 m) (setq n3 (1+ n3)))");
  o = Run(in, "(while T (setq zz 1))");
  Report(!o.threw, row, "(while T ...) with a handler", "the step limit error goes to the handler", Show(o));
  ExpectInt(in, row, "n3", 1);
  o = Run(in, "msg3");
  Report(!o.threw && o.v.t == Value::T::Str && !o.v.s.empty(), row, "msg3", "a non-empty string", Show(o));
  Run(in, "(defun *error* (m) (setq msg m) (setq n (1+ n)))");
  Run(in, "(setq *error* 5)");   // a handler that is not a function: the error is raised
  ExpectError(in, row, "(error \"raised\")");
  Run(in, "(defun *error* (m) (car 5))");   // a handler that fails itself: the failure is raised
  ExpectError(in, row, "(error \"first\")");
  in.host.read_file = [](const std::string& path, std::string& text) { if (path != "bad.lsp") return false; text = "(car 5)"; return true; };
  Run(in, "(setq calls 0)");
  Run(in, "(defun *error* (m) (setq calls (1+ calls)) (load \"bad.lsp\"))");   // a failing load inside the handler is raised, the handler is not entered again
  ExpectError(in, row, "(error \"second\")");
  ExpectInt(in, row, "calls", 1);
  Run(in, "(defun *error* (m) (setq msg2 m))");   // a fresh handler works again
  Run(in, "(error \"fresh\")");
  ExpectStr(in, row, "msg2", "fresh");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
