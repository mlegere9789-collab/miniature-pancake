// SQ9 script squad, pattern and file-name string functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary).
// Each test is one Parity Register row; the expected values are derived by hand in the comments from the definition of the wildcard characters and of a file name
// (directory part up to the last separator, extension from the last period of the last component), never from running the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq8_script_harness.h"

#include <string>

namespace {

using namespace sq8;

// The documented casing of a file name result: upper case on Windows, as typed elsewhere.
std::string FileCaseOf(const std::string& s) {
#ifdef _WIN32
  std::string u = s;
  for (char& c : u) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return u;
#else
  return s;
#endif
}

// D8-AUTOCAD-LISP-0374 (narrowed: the 500-character limit is the separate row D8-AUTOCAD-SPLIT-5301): "wcmatch tests a string case-sensitively against a
// comma-separated list of wildcard patterns supporting #, @, ., *, ?, ~, [...] and [~...], and returns T on a match or nil otherwise."
// Clauses: # one digit; @ one letter; . one non-alphanumeric; ? one character of any kind; * any run including empty (start, middle, end, several); ~ as the first character
// negates the pattern; [abc] one of the listed; [~abc] one not listed; ranges [a-z] inside brackets; the back-quote makes the next character literal; a comma separates
// alternative patterns (any alternative matching gives T); the whole string has to match (not a part of it); letters compare case-sensitively; ~ elsewhere is an ordinary character;
// non-strings and wrong counts are errors.
// Oracle (walked through by hand; positions are one pattern character per string character unless a * stands in):
//   "ASHADE"/"A*" T, "a*" nil (case), "~A*" nil, "~B*" T;  "ab1"/"@@#" T, "@@@" nil, "###" nil;  "a1b"/"@@#" nil;  "ab12"/"@@#" nil (one character too many), "ab"/"@@#" nil (one too few);
//   "A-B"/"A.B" T, "A B"/"A.B" T, "AxB"/"A.B" nil, "A1B"/"A.B" nil;  "ABC"/"A?C" T, "A-C"/"A?C" T, "AC"/"A?C" nil, "ABBC"/"A?C" nil;
//   ""/"*" T, ""/"?" nil, "abc"/"*c" T, "*d" nil, "a*" T, "a*c" T, "ac"/"a*c" T, "*b*" T, "*d*" nil, "a**c" T, "*a*b*c*" T, "*c*a*" nil (order);  "abc"/"ab" nil, "bc" nil (the whole string);
//   sets: "b"/"[abc]" T, "d" nil, "d"/"[~abc]" T, "a"/"[~abc]" nil, "m"/"[a-z]" T, "M"/"[a-z]" nil, "5"/"[0-9]" T, "a"/"[0-9]" nil, "x"/"[~a-c]" T, "b"/"[~a-c]" nil, "a"/"[a-]" is not asserted;
//   "ab5"/"[a-c]*[0-9]" T, "ab"/"[a-c]*[0-9]" nil;  escape: "a*c"/"a`*c" T, "abc"/"a`*c" nil, "a?c"/"a`?c" T, "abc"/"a`?c" nil, "a#c"/"a`#c" T, "a1c"/"a`#c" nil, "a`c"/"a``c" T;
//   lists: "abc"/"xyz,abc" T, "xyz,ab" nil, "xyz,a*" T, "a*,xyz" T, "x,y,abc" T, "x,y,z" nil, "b"/"x,b,y" T (the middle alternative), "abc"/"x,abc,y" T, "abc"/"x,ab,y" nil, "c"/"[ab],c" T (a comma after a closed set splits), "d"/"[ab],c" nil, "]"/"[abc]" nil, "]"/"[~abc]" T;  a negated alternative: "abc"/"~x*" T, "~a*" nil;  "a~b"/"a~b" T (the tilde is only special first), "a~b"/"a~c" nil.
D8_EXTRA_TEST(Sq9ScriptLisp0374Wcmatch) {
  Interp in;
  const char* row = "LISP-0374 wcmatch";
  const struct { const char* s; const char* p; bool want; } kCases[] = {
      {"ASHADE", "A*", true}, {"ASHADE", "a*", false}, {"ASHADE", "~A*", false}, {"ASHADE", "~B*", true},
      {"ab1", "@@#", true}, {"ab1", "@@@", false}, {"ab1", "###", false}, {"a1b", "@@#", false}, {"ab12", "@@#", false}, {"ab", "@@#", false},
      {"A-B", "A.B", true}, {"A B", "A.B", true}, {"AxB", "A.B", false}, {"A1B", "A.B", false},
      {"ABC", "A?C", true}, {"A-C", "A?C", true}, {"AC", "A?C", false}, {"ABBC", "A?C", false},
      {"", "*", true}, {"", "?", false}, {"abc", "*c", true}, {"abc", "*d", false}, {"abc", "a*", true}, {"abc", "a*c", true}, {"ac", "a*c", true},
      {"abc", "*b*", true}, {"abc", "*d*", false}, {"abc", "a**c", true}, {"abc", "*a*b*c*", true}, {"abc", "*c*a*", false},
      {"abc", "ab", false}, {"abc", "bc", false}, {"abc", "abc", true}, {"abc", "abd", false},
      {"a", "[abc]", true}, {"c", "[abc]", true}, {"z", "[xyz]", true}, {"y", "[xyz]", true}, {"c", "[~abc]", false}, {"z", "[~xyz]", false}, {"w", "[~xyz]", true}, {"b", "[abc]", true}, {"d", "[abc]", false}, {"d", "[~abc]", true}, {"a", "[~abc]", false}, {"m", "[a-z]", true}, {"M", "[a-z]", false},
      {"5", "[0-9]", true}, {"a", "[0-9]", false}, {"x", "[~a-c]", true}, {"b", "[~a-c]", false}, {"a", "[a-c]", true}, {"c", "[a-c]", true}, {"d", "[a-c]", false},
      {"ab5", "[a-c]*[0-9]", true}, {"ab", "[a-c]*[0-9]", false},
      {"a*c", "a`*c", true}, {"abc", "a`*c", false}, {"a?c", "a`?c", true}, {"abc", "a`?c", false}, {"a#c", "a`#c", true}, {"a1c", "a`#c", false}, {"a`c", "a``c", true},
      {"abc", "xyz,abc", true}, {"abc", "xyz,ab", false}, {"abc", "xyz,a*", true}, {"abc", "a*,xyz", true}, {"abc", "x,y,abc", true}, {"b", "x,b,y", true}, {"c", "[ab],c", true}, {"b", "[ab],c", true}, {"d", "[ab],c", false}, {"]", "[abc]", false}, {"]", "[~abc]", true}, {"abc", "x,abc,y", true}, {"abc", "x,ab,y", false}, {"abc", "x,y,z", false},
      {"abc", "~x*", true}, {"abc", "~a*", false}, {"a~b", "a~b", true}, {"a~b", "a~c", false},
      {"7", "#", true}, {"x", "#", false}, {"x", "@", true}, {"7", "@", false}, {"7", ".", false}, {"-", ".", true}, {"x", "?", true},
  };
  for (const auto& c : kCases) {
    // build the expression with the string and the pattern as AutoLISP string literals (backslash and quote escaped)
    auto lit = [](const std::string& t) {
      std::string o = "\"";
      for (char ch : t) { if (ch == '"' || ch == '\\') o += '\\'; o += ch; }
      return o + "\"";
    };
    const std::string expr = "(wcmatch " + lit(c.s) + " " + lit(c.p) + ")";
    if (c.want) ExpectT(in, row, expr); else ExpectNil(in, row, expr);
  }
  ExpectError(in, row, "(wcmatch 5 \"a\")");
  ExpectError(in, row, "(wcmatch \"a\" 5)");
  ExpectError(in, row, "(wcmatch \"a\" nil)");
  ExpectError(in, row, "(wcmatch nil \"a\")");
  ExpectError(in, row, "(wcmatch \"a\")");
  ExpectError(in, row, "(wcmatch)");
  ExpectError(in, row, "(wcmatch \"a\" \"a\" \"a\")");
}

// D8-AUTOCAD-LISP-0374, second test: strings far longer than any short pattern are matched whole below the 500-character limit (the limit itself is D8-AUTOCAD-SPLIT-5301).
// Oracle: 400 letters a match "*" and the identical 400 letters; 399 letters do not match 400 (the whole string must match); 400 letters plus b do not match 400 letters;
// 400 letters a followed by b match "*b".
D8_EXTRA_TEST(Sq9ScriptLisp0374WcmatchLong) {
  Interp in;
  const char* row = "LISP-0374 wcmatch long";
  const std::string a400(400, 'a');
  ExpectT(in, row, "(wcmatch \"" + a400 + "\" \"*\")");
  ExpectT(in, row, "(wcmatch \"" + a400 + "\" \"" + a400 + "\")");
  ExpectNil(in, row, "(wcmatch \"" + a400 + "\" \"" + std::string(399, 'a') + "\")");
  ExpectNil(in, row, "(wcmatch \"" + a400 + "\" \"" + std::string(400, 'a') + "b\")");
  ExpectT(in, row, "(wcmatch \"" + a400 + "b\" \"*b\")");
}

// D8-AUTOCAD-LISP-0332: "vl-filename-extension returns the extension of a file name including the leading period (uppercased on Windows) or nil when the name has no extension."
// Clauses: the text from the last period of the last path component, period included; a period inside a directory name does not count; a name without a period is nil;
// both / and \ separate directories; with several periods the last one starts the extension; the file need not exist; the result is upper case on Windows and as written elsewhere;
// a non-string or the wrong number of arguments is an error.
// Oracle (split by hand): "c:\acadwin\output.txt" -> ".txt"; "output" -> nil; "c:\acadwin\output" -> nil; "c:\dir.d\file" -> nil (the period is in the directory); "/x.y/file" -> nil;
// "a.b.c" -> ".c"; "archive.tar.gz" -> ".gz"; "dir/sub.d/f.Dwg" -> ".Dwg" (case as written off Windows); "name." -> "." is not asserted (no clause); "" -> nil; "/p/q.r/" -> nil (the last component is empty).
D8_EXTRA_TEST(Sq9ScriptLisp0332FilenameExtension) {
  Interp in;
  const char* row = "LISP-0332 vl-filename-extension";
  ExpectStr(in, row, "(vl-filename-extension \"c:\\\\acadwin\\\\output.txt\")", FileCaseOf(".txt"));
  ExpectNil(in, row, "(vl-filename-extension \"output\")");
  ExpectNil(in, row, "(vl-filename-extension \"c:\\\\acadwin\\\\output\")");
  ExpectNil(in, row, "(vl-filename-extension \"c:\\\\dir.d\\\\file\")");
  ExpectNil(in, row, "(vl-filename-extension \"/x.y/file\")");
  ExpectStr(in, row, "(vl-filename-extension \"a.b.c\")", FileCaseOf(".c"));
  ExpectStr(in, row, "(vl-filename-extension \"archive.tar.gz\")", FileCaseOf(".gz"));
  ExpectStr(in, row, "(vl-filename-extension \"dir/sub.d/f.Dwg\")", FileCaseOf(".Dwg"));
  ExpectStr(in, row, "(vl-filename-extension \"c:/dir.d/f.lsp\")", FileCaseOf(".lsp"));
  ExpectStr(in, row, "(vl-filename-extension \"x.y\\\\z.w\")", FileCaseOf(".w"));
  ExpectStr(in, row, "(vl-filename-extension \"f.A\")", FileCaseOf(".A"));
  ExpectStr(in, row, "(vl-filename-extension \"/a.b\")", FileCaseOf(".b"));
  ExpectStr(in, row, "(vl-filename-extension \"\\\\a.b\")", FileCaseOf(".b"));
  ExpectNil(in, row, "(vl-filename-extension \"\")");
  ExpectNil(in, row, "(vl-filename-extension \"/p/q.r/\")");
  ExpectError(in, row, "(vl-filename-extension 5)");
  ExpectError(in, row, "(vl-filename-extension nil)");
  ExpectError(in, row, "(vl-filename-extension 'a)");
  ExpectError(in, row, "(vl-filename-extension)");
  ExpectError(in, row, "(vl-filename-extension \"a.b\" \"c\")");
}

// D8-AUTOCAD-LISP-0330: "vl-filename-base strips the directory and extension from a file name without checking existence and returns the remaining base name (uppercased on Windows,
// case preserved on Mac OS and web)."
// Clauses: the directory part (up to the last / or \) is removed; the extension (from the last period of the last component) is removed; a name with neither stays whole;
// several periods remove only the last extension; a period in a directory name is not an extension; the file need not exist; case follows the platform (upper on Windows); non-strings
// and wrong counts are errors.
// Oracle (split by hand): "c:\acadwin\acad.exe" -> "acad"; "c:\acadwin" -> "acadwin"; "/dir/file.txt" -> "file"; "file" -> "file"; "a.b.c" -> "a.b"; "archive.tar.gz" -> "archive.tar";
// "c:\dir.d\file" -> "file"; "c:/a\b.txt" -> "b" (mixed separators); "x.y/z" -> "z"; "Mixed.Case" -> "Mixed" (case as written off Windows); "" -> ""; "/p/q/" -> "".
D8_EXTRA_TEST(Sq9ScriptLisp0330FilenameBase) {
  Interp in;
  const char* row = "LISP-0330 vl-filename-base";
  ExpectStr(in, row, "(vl-filename-base \"c:\\\\acadwin\\\\acad.exe\")", FileCaseOf("acad"));
  ExpectStr(in, row, "(vl-filename-base \"c:\\\\acadwin\")", FileCaseOf("acadwin"));
  ExpectStr(in, row, "(vl-filename-base \"/dir/file.txt\")", FileCaseOf("file"));
  ExpectStr(in, row, "(vl-filename-base \"file\")", FileCaseOf("file"));
  ExpectStr(in, row, "(vl-filename-base \"a.b.c\")", FileCaseOf("a.b"));
  ExpectStr(in, row, "(vl-filename-base \"archive.tar.gz\")", FileCaseOf("archive.tar"));
  ExpectStr(in, row, "(vl-filename-base \"c:\\\\dir.d\\\\file\")", FileCaseOf("file"));
  ExpectStr(in, row, "(vl-filename-base \"c:/a\\\\b.txt\")", FileCaseOf("b"));
  ExpectStr(in, row, "(vl-filename-base \"x.y/z\")", FileCaseOf("z"));
  ExpectStr(in, row, "(vl-filename-base \"Mixed.Case\")", FileCaseOf("Mixed"));
  ExpectStr(in, row, "(vl-filename-base \"does/not/exist.dwg\")", FileCaseOf("exist"));
  ExpectStr(in, row, "(vl-filename-base \"\")", "");
  ExpectStr(in, row, "(vl-filename-base \"/p/q/\")", "");
  ExpectError(in, row, "(vl-filename-base 5)");
  ExpectError(in, row, "(vl-filename-base nil)");
  ExpectError(in, row, "(vl-filename-base)");
  ExpectError(in, row, "(vl-filename-base \"a\" \"b\")");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
