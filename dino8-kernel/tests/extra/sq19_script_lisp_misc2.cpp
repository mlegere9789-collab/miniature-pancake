// SQ19 script squad, second file: trace and untrace, vl-registry-descendents, vl-file-systime and the clean-up of the names vl-filename-mktemp hands out, in the
// AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary). One test per Parity Register row. Expected values are worked out in the
// comments from the row statements and from civil-calendar arithmetic (the days-from-civil algorithm written in the test, no library date function), never from a
// run of the interpreter. Every test has negative controls.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

#include <cstdio>
#include <cstdlib>
#include <ctime>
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

long Pid() {
#ifdef _WIN32
  return 0;
#else
  return static_cast<long>(::getpid());
#endif
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// trace and untrace
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// Collects every finished output line.
struct Lines {
  std::vector<std::string> v;
  void Attach(Interp& in) { in.host.print = [this](const std::string& s) { v.push_back(s); }; }
};

// D8-AUTOCAD-LISP-0301 (narrowed to the functions the program defines): "trace sets the trace flag on the named functions (the names are not evaluated) and returns
// the last name, nil when called without names; a traced function prints 'Entering (NAME arg ...)' before and 'Result: value' after each call, both lines indented
// by two spaces for each traced call that is still running."
// Clauses: (trace f) returns the symbol F; the first call then prints the entry line with the arguments as the command line shows them (strings in quotes) and
// the result line, and the value is still the function's value; a call with no argument prints '(NAME)'; the result line shows nil results; calls through
// mapcar and apply print too; nested traced calls are indented by two more spaces per level, also for recursion; a function that fails prints its entry line and no
// result line and leaves the indent at zero for the next call; several names at once, the value being the last one; (trace) returns nil and traces nothing; a
// function that is not traced prints nothing; a name that is not a symbol (a number, a string) is refused.
// Oracle (the statement; the recursion written out by hand): (defun f (n) (if (< n 1) 0 (+ n (f (- n 1))))) and (f 2) print "Entering (F 2)", "  Entering (F 1)",
// "    Entering (F 0)", "    Result: 0", "  Result: 1", "Result: 3".
D8_EXTRA_TEST(Sq19ScriptLisp0301Trace) {
  Interp in;
  Lines out;
  out.Attach(in);
  const char* row = "LISP-0301 trace";
  Run(in, "(defun foo (x) (* x 2))");
  Run(in, "(defun bar (y) (+ (foo y) 1))");
  Run(in, "(defun baz () nil)");
  Run(in, "(defun two (a b) (strcat a b))");
  Run(in, "(defun boom (x) (/ x 0))");
  Run(in, "(defun f (n) (if (< n 1) 0 (+ n (f (- n 1)))))");
  ExpectInt(in, row, "(foo 3)", 6);
  Report(out.v.empty(), row, "before (trace)", "no trace output", std::to_string(out.v.size()));
  ExpectPrinted(in, row, "(trace foo)", "FOO");
  ExpectInt(in, row, "(foo 3)", 6);
  Report(out.v == std::vector<std::string>({"Entering (FOO 3)", "Result: 6"}), row, "(foo 3)", "Entering (FOO 3) / Result: 6", std::to_string(out.v.size()));
  out.v.clear();
  ExpectInt(in, row, "(bar 3)", 7);                                               // bar is not traced, foo is
  Report(out.v == std::vector<std::string>({"Entering (FOO 3)", "Result: 6"}), row, "untraced caller", "only foo prints, at depth 0", std::to_string(out.v.size()));
  out.v.clear();
  ExpectPrinted(in, row, "(trace bar baz two)", "TWO");                           // several names: the last one
  ExpectInt(in, row, "(bar 3)", 7);
  Report(out.v == std::vector<std::string>({"Entering (BAR 3)", "  Entering (FOO 3)", "  Result: 6", "Result: 7"}), row, "nesting", "foo indented two spaces inside bar", std::to_string(out.v.size()));
  out.v.clear();
  ExpectNil(in, row, "(baz)");
  Report(out.v == std::vector<std::string>({"Entering (BAZ)", "Result: nil"}), row, "no arguments, nil result", "Entering (BAZ) / Result: nil", std::to_string(out.v.size()));
  out.v.clear();
  ExpectStr(in, row, "(two \"a\" \"b\")", "ab");
  Report(out.v == std::vector<std::string>({"Entering (TWO \"a\" \"b\")", "Result: \"ab\""}), row, "string arguments", "quoted strings", std::to_string(out.v.size()));
  out.v.clear();
  ExpectPrinted(in, row, "(mapcar 'foo '(1 2))", "(2 4)");
  Report(out.v == std::vector<std::string>({"Entering (FOO 1)", "Result: 2", "Entering (FOO 2)", "Result: 4"}), row, "mapcar", "one pair of lines per call", std::to_string(out.v.size()));
  out.v.clear();
  ExpectInt(in, row, "(apply 'foo '(5))", 10);
  Report(out.v == std::vector<std::string>({"Entering (FOO 5)", "Result: 10"}), row, "apply", "one pair of lines", std::to_string(out.v.size()));
  out.v.clear();
  ExpectPrinted(in, row, "(trace f)", "F");
  ExpectInt(in, row, "(f 2)", 3);
  Report(out.v == std::vector<std::string>({"Entering (F 2)", "  Entering (F 1)", "    Entering (F 0)", "    Result: 0", "  Result: 1", "Result: 3"}), row, "recursion",
         "indent grows two spaces per level", std::to_string(out.v.size()));
  out.v.clear();
  // A failing function: the entry line, no result line, no leftover indent.
  ExpectPrinted(in, row, "(trace boom)", "BOOM");
  ExpectError(in, row, "(boom 4)");
  Report(out.v == std::vector<std::string>({"Entering (BOOM 4)"}), row, "failing call", "only the entry line", std::to_string(out.v.size()));
  out.v.clear();
  ExpectInt(in, row, "(foo 1)", 2);
  Report(out.v == std::vector<std::string>({"Entering (FOO 1)", "Result: 2"}), row, "after the failure", "indent back to zero", std::to_string(out.v.size()));
  out.v.clear();
  // (trace) with no name.
  ExpectNil(in, row, "(trace)");
  ExpectInt(in, row, "(foo 2)", 4);
  Report(out.v.size() == 2, row, "(trace) changes nothing", "foo is still traced", std::to_string(out.v.size()));
  out.v.clear();
  // A function that was never traced prints nothing; the traced flag is per function.
  Run(in, "(defun quiet (x) x)");
  ExpectInt(in, row, "(quiet 1)", 1);
  Report(out.v.empty(), row, "untraced function", "no output", std::to_string(out.v.size()));
  // Refusals.
  ExpectError(in, row, "(trace 5)");
  ExpectError(in, row, "(trace \"foo\")");
  ExpectError(in, row, "(trace foo 5)");
  ExpectError(in, row, "(trace '(foo))");
  ExpectError(in, row, "(defun trace (x) x)");
}

// D8-AUTOCAD-LISP-0304 (narrowed to the functions the program defines): "untrace clears the trace flag of the named functions (the names are not evaluated) and returns
// the last name, nil when called without names."
// Clauses: (untrace f) returns the symbol F and the next call of f prints nothing; the value of the call is the same; only the named functions are cleared (the others
// still print); several names at once return the last; a name that was not traced is accepted and returned; (untrace) returns nil and clears nothing; tracing again
// switches the output on again; a name that is not a symbol is refused.
// Oracle (the row sketch): after (trace foo) (untrace foo) the value is FOO and calling foo prints no trace lines.
D8_EXTRA_TEST(Sq19ScriptLisp0304Untrace) {
  Interp in;
  Lines out;
  out.Attach(in);
  const char* row = "LISP-0304 untrace";
  Run(in, "(defun foo (x) (* x 2))");
  Run(in, "(defun bar (y) (+ y 1))");
  Run(in, "(defun baz (z) z)");
  Run(in, "(trace foo bar baz)");
  ExpectPrinted(in, row, "(untrace foo)", "FOO");
  ExpectInt(in, row, "(foo 3)", 6);
  Report(out.v.empty(), row, "(foo 3) after untrace", "no trace output", std::to_string(out.v.size()));
  ExpectInt(in, row, "(bar 3)", 4);                                               // bar is still traced
  Report(out.v == std::vector<std::string>({"Entering (BAR 3)", "Result: 4"}), row, "other function", "bar still prints", std::to_string(out.v.size()));
  out.v.clear();
  ExpectNil(in, row, "(untrace)");                                                // clears nothing
  ExpectInt(in, row, "(bar 1)", 2);
  Report(out.v == std::vector<std::string>({"Entering (BAR 1)", "Result: 2"}), row, "(untrace) with no name", "bar still prints", std::to_string(out.v.size()));
  out.v.clear();
  ExpectPrinted(in, row, "(untrace bar baz)", "BAZ");                             // the last name
  ExpectInt(in, row, "(bar 1)", 2);
  ExpectInt(in, row, "(baz 7)", 7);
  Report(out.v.empty(), row, "both cleared", "no trace output", std::to_string(out.v.size()));
  ExpectPrinted(in, row, "(untrace foo)", "FOO");                                  // not traced any more: accepted
  ExpectPrinted(in, row, "(untrace never-defined)", "NEVER-DEFINED");
  ExpectPrinted(in, row, "(trace foo)", "FOO");                                    // switched on again
  ExpectInt(in, row, "(foo 4)", 8);
  Report(out.v == std::vector<std::string>({"Entering (FOO 4)", "Result: 8"}), row, "traced again", "foo prints again", std::to_string(out.v.size()));
  // The function that is still traced prints its lines in the form of trace: nested calls indented by two spaces, string arguments and results in quotes.
  Run(in, "(defun greet (name) (strcat \"hi \" name))");
  Run(in, "(defun outer (name) (greet name))");
  Run(in, "(trace outer greet)");
  out.v.clear();
  ExpectStr(in, row, "(outer \"bob\")", "hi bob");
  Report(out.v == std::vector<std::string>({"Entering (OUTER \"bob\")", "  Entering (GREET \"bob\")", "  Result: \"hi bob\"", "Result: \"hi bob\""}), row, "nested traced calls",
         "indent of two spaces, strings in quotes", std::to_string(out.v.size()));
  ExpectPrinted(in, row, "(untrace outer)", "OUTER");
  out.v.clear();
  ExpectStr(in, row, "(outer \"al\")", "hi al");
  Report(out.v == std::vector<std::string>({"Entering (GREET \"al\")", "Result: \"hi al\""}), row, "after untrace of the outer function", "only the inner call prints, at depth 0", std::to_string(out.v.size()));
  ExpectError(in, row, "(untrace 5)");
  ExpectError(in, row, "(untrace \"foo\")");
  ExpectError(in, row, "(untrace foo 7)");
  ExpectError(in, row, "(defun untrace (x) x)");
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// vl-registry-descendents
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// D8-AUTOCAD-LISP-0347: "vl-registry-descendents, which returns a list of strings naming a key's subkeys, or its value names when requested, and nil on failure."
// Clauses: the immediate subkeys of a key (not deeper ones, each once, not the keys of a sibling whose name only begins with the same text); the named values with
// the second argument non-nil (the unnamed default value is not a name); the names are the upper-case names of the store, sorted; the key path is compared without
// regard to letter case and a final backslash does not matter; nil for a key that does not exist, for a key without subkeys, for a key without named values; a nil
// second argument is the same as none; a key that is not a string and a wrong argument count are errors.
// Oracle (the row sketch and the statement): after writing the values under D8Test\Sub1 and D8Test\Sub2\Deep, the listing of D8Test is (SUB1 SUB2), that of
// D8Test\Sub1 with the flag gives its value names, and D8Test2 (a sibling) is not among the subkeys of D8Test.
D8_EXTRA_TEST(Sq19ScriptLisp0347VlRegistryDescendents) {
  Interp in;
  const char* row = "LISP-0347 vl-registry-descendents";
  const std::string base = "HKEY_CURRENT_USER\\\\Software\\\\D8Test";
  Run(in, "(vl-registry-write \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Sub2\\\\Deep\" \"d\" \"1\")");
  Run(in, "(vl-registry-write \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Sub1\" \"v1\" \"x\")");
  Run(in, "(vl-registry-write \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Sub1\" \"Alpha\" \"y\")");
  Run(in, "(vl-registry-write \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Sub1\" \"\" \"default\")");       // the unnamed value
  Run(in, "(vl-registry-write \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Sub1\\\\Deeper\" \"w\" \"1\")");
  Run(in, "(vl-registry-write \"HKEY_CURRENT_USER\\\\Software\\\\D8Test2\" \"s\" \"z\")");                    // a sibling with the same beginning
  Run(in, "(vl-registry-write \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Sub3\" \"\" \"only a default\")");
  ExpectPrinted(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\")", "(\"SUB1\" \"SUB2\" \"SUB3\")");
  ExpectPrinted(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\" nil)", "(\"SUB1\" \"SUB2\" \"SUB3\")");
  ExpectPrinted(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\\")", "(\"SUB1\" \"SUB2\" \"SUB3\")");
  ExpectPrinted(in, row, "(vl-registry-descendents \"hkey_current_user\\\\software\\\\d8test\")", "(\"SUB1\" \"SUB2\" \"SUB3\")");
  ExpectPrinted(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\")", "(\"D8TEST\" \"D8TEST2\")");
  ExpectPrinted(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Sub1\")", "(\"DEEPER\")");
  ExpectPrinted(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Sub2\")", "(\"DEEP\")");
  ExpectPrinted(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Sub1\" T)", "(\"ALPHA\" \"V1\")");
  ExpectPrinted(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Sub1\" 1)", "(\"ALPHA\" \"V1\")");
  ExpectPrinted(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Sub2\\\\Deep\" T)", "(\"D\")");
  ExpectPrinted(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\\\\D8Test2\" T)", "(\"S\")");
  ExpectNil(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Sub3\" T)");         // only the unnamed value
  ExpectNil(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Sub3\")");           // no subkeys
  ExpectNil(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Sub2\\\\Deep\")");
  ExpectNil(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Missing\")");
  ExpectNil(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Missing\" T)");
  ExpectNil(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\\\\D8Tes\")");                     // a prefix of a name is not a key
  ExpectNil(in, row, "(vl-registry-descendents \"Software\\\\D8Test\")");                                      // a key needs its HKEY_ root (it is not taken below the current user)
  ExpectNil(in, row, "(vl-registry-descendents \"Software\\\\D8Test\" T)");
  ExpectNil(in, row, "(vl-registry-descendents \"\")");
  // A value added later and a key deleted later show in the listing.
  Run(in, "(vl-registry-write \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Sub1\" \"Beta\" \"z\")");
  ExpectPrinted(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Sub1\" T)", "(\"ALPHA\" \"BETA\" \"V1\")");
  Run(in, "(vl-registry-delete \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\\\\Sub3\")");
  ExpectPrinted(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\\\\D8Test\")", "(\"SUB1\" \"SUB2\")");
  ExpectError(in, row, "(vl-registry-descendents 5)");
  ExpectError(in, row, "(vl-registry-descendents nil)");
  ExpectError(in, row, "(vl-registry-descendents)");
  ExpectError(in, row, "(vl-registry-descendents \"HKEY_CURRENT_USER\\\\Software\" T 1)");
  (void)base;
}

#ifndef _WIN32
// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// vl-file-systime
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// Days from 1970-01-01 to the civil date (proleptic Gregorian), by the well-known days-from-civil algorithm: shift the year to start in March, count 146097 days per 400 years.
long long DaysFromCivil(long long y, unsigned m, unsigned d) {
  y -= m <= 2;
  const long long era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<long long>(doe) - 719468;
}

// The modification time of the file set to the UTC instant of the civil date and time.
void SetMtimeUtc(const std::filesystem::path& p, long long y, unsigned mo, unsigned d, unsigned h, unsigned mi, unsigned s) {
  const long long t = DaysFromCivil(y, mo, d) * 86400 + h * 3600 + mi * 60 + s;
  utimbuf ub;
  ub.actime = static_cast<time_t>(t);
  ub.modtime = static_cast<time_t>(t);
  utime(p.string().c_str(), &ub);
}

// Sets the time zone of the process for a scope: "UTC0" or a POSIX rule such as "XYZ-5" (five hours east of UTC); restores the old one.
struct ScopedTz {
  std::string old;
  bool had = false;
  explicit ScopedTz(const char* tz) {
    if (const char* o = std::getenv("TZ")) { old = o; had = true; }
    ::setenv("TZ", tz, 1);
    tzset();
  }
  ~ScopedTz() {
    if (had) ::setenv("TZ", old.c_str(), 1); else ::unsetenv("TZ");
    tzset();
  }
};

// D8-AUTOCAD-LISP-0329: "vl-file-systime, which returns a file's last modification time as a list of year, month, weekday (Monday = 1), day, hours, minutes and
// seconds, or nil if the file does not exist."
// Clauses: seven integers in that order; the time is the local time (the zone of the process, east or west of UTC, with the date moving across midnight); the month
// counts from 1, the weekday from Monday = 1 to Sunday = 7; a leap day; the year change; a relative name is taken from the drawing directory; a file that does not
// exist is nil; a name that is not a string and a wrong argument count are errors.
// Oracle (calendar arithmetic): 2024-03-18 13:45:07 UTC (a Monday) -> (2024 3 1 18 13 45 7); 2000-01-01 00:00:00 (a Saturday) -> (2000 1 6 1 0 0 0); 2023-12-31 23:59:59
// (a Sunday) -> (2023 12 7 31 23 59 59); 2024-02-29 12:00:00 (a Thursday) -> (2024 2 4 29 12 0 0); in a zone five hours east of UTC the instant 2023-12-31 22:30:00 UTC is
// 2024-01-01 03:30:00 local, a Monday -> (2024 1 1 1 3 30 0); in a zone three hours west the instant 2024-03-01 01:15:00 UTC is 2024-02-29 22:15:00 local, a Thursday.
D8_EXTRA_TEST(Sq19ScriptLisp0329VlFileSystime) {
  Interp in;
  const char* row = "LISP-0329 vl-file-systime";
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / ("sq19_systime_" + std::to_string(Pid()));
  fs::create_directories(dir);
  const fs::path f = dir / "a.txt";
  { std::ofstream o(f); o << "x"; }
  const std::string q = "\"" + f.string() + "\"";
  {
    ScopedTz tz("UTC0");
    SetMtimeUtc(f, 2024, 3, 18, 13, 45, 7);
    ExpectPrinted(in, row, "(vl-file-systime " + q + ")", "(2024 3 1 18 13 45 7)");
    ExpectInt(in, row, "(length (vl-file-systime " + q + "))", 7);
    ExpectT(in, row, "(eq (type (nth 0 (vl-file-systime " + q + "))) 'INT)");
    SetMtimeUtc(f, 2000, 1, 1, 0, 0, 0);
    ExpectPrinted(in, row, "(vl-file-systime " + q + ")", "(2000 1 6 1 0 0 0)");
    SetMtimeUtc(f, 2023, 12, 31, 23, 59, 59);
    ExpectPrinted(in, row, "(vl-file-systime " + q + ")", "(2023 12 7 31 23 59 59)");
    SetMtimeUtc(f, 2024, 2, 29, 12, 0, 0);
    ExpectPrinted(in, row, "(vl-file-systime " + q + ")", "(2024 2 4 29 12 0 0)");
    SetMtimeUtc(f, 2024, 1, 2, 3, 4, 5);                                          // a Tuesday: every field different
    ExpectPrinted(in, row, "(vl-file-systime " + q + ")", "(2024 1 2 2 3 4 5)");
    // A relative name is taken from the drawing directory.
    in.host.drawing_dir = [dir]() { return dir.string(); };
    ExpectPrinted(in, row, "(vl-file-systime \"a.txt\")", "(2024 1 2 2 3 4 5)");
    ExpectNil(in, row, "(vl-file-systime \"missing.txt\")");
  }
  {
    ScopedTz tz("XYZ-5");                                                         // five hours east of UTC
    SetMtimeUtc(f, 2023, 12, 31, 22, 30, 0);
    ExpectPrinted(in, row, "(vl-file-systime " + q + ")", "(2024 1 1 1 3 30 0)");
  }
  {
    ScopedTz tz("XYZ3");                                                          // three hours west of UTC
    SetMtimeUtc(f, 2024, 3, 1, 1, 15, 0);
    ExpectPrinted(in, row, "(vl-file-systime " + q + ")", "(2024 2 4 29 22 15 0)");
  }
  ExpectNil(in, row, "(vl-file-systime \"" + (dir / "nothing.txt").string() + "\")");
  ExpectError(in, row, "(vl-file-systime 5)");
  ExpectError(in, row, "(vl-file-systime nil)");
  ExpectError(in, row, "(vl-file-systime)");
  ExpectError(in, row, "(vl-file-systime " + q + " 1)");
  std::error_code ec;
  fs::remove_all(dir, ec);
}
#endif

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// vl-filename-mktemp clean-up
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// D8-AUTOCAD-SPLIT-5310 (narrowed): "Dino 8's AutoLISP interpreter deletes every file name vl-filename-mktemp generated when the interpreter ends (the application
// ends its interpreter when it exits is the separate row)."
// Clauses: the names handed out are in the given directory, with the pattern's base name, five upper-case hex digits and the extension, and differ from each other
// and from existing files; while the interpreter lives the files made under those names stay; when it ends every such file is deleted, those of an earlier call as
// well as of the last; a name that no file was ever made for is no problem; a file that was not generated by the call (a file the program made itself in the same
// directory, a file of the same name pattern) is not touched; a second interpreter deletes only its own names.
// Oracle (the statement): the files created under the generated names by the test are gone after the interpreter is destroyed, the other file is still there.
D8_EXTRA_TEST(Sq19ScriptSplit5310MktempDeletedAtEnd) {
  namespace fs = std::filesystem;
  const char* row = "SPLIT-5310 mktemp clean-up";
  const fs::path dir = fs::temp_directory_path() / ("sq19_mktemp_" + std::to_string(Pid()));
  fs::create_directories(dir);
  const std::string d = dir.generic_string();
  const fs::path keep = dir / "keep.tmp";
  { std::ofstream o(keep); o << "mine"; }
  // Names that exist before the interpreter starts must not be handed out.
  const fs::path taken0 = dir / "sq19v00000.tmp", taken1 = dir / "sq19v00001.tmp";
  { std::ofstream o(taken0); o << "t"; }
  { std::ofstream o(taken1); o << "t"; }
  auto make = [&](const std::string& s) { std::ofstream o(s); o << "tmp"; };
  const std::regex tail_tmp("^/sq19x[0-9A-F]{5}\\.tmp$"), tail_dat("^/sq19x[0-9A-F]{5}\\.dat$");
  auto in_dir = [&](const std::string& n) { return n.compare(0, d.size(), d) == 0; };
  auto tail = [&](const std::string& n) { return n.substr(d.size()); };
  std::string n1, n2, n3, nb, skip;
  std::vector<std::string> many;
  {
    Interp in;
    const Outcome sk = Run(in, "(vl-filename-mktemp \"sq19v\" \"" + d + "\" \".tmp\")");   // the first call: suffixes 00000 and 00001 are taken
    const Outcome a = Run(in, "(vl-filename-mktemp \"sq19x\" \"" + d + "\" \".tmp\")");
    const Outcome b = Run(in, "(vl-filename-mktemp \"sq19x.dat\" \"" + d + "\")");
    const Outcome c = Run(in, "(vl-filename-mktemp \"sq19x\" \"" + d + "\" \".tmp\")");
    const Outcome unused = Run(in, "(vl-filename-mktemp \"neverused\" \"" + d + "\" \".tmp\")");
    Report(!a.threw && !b.threw && !c.threw && !unused.threw && !sk.threw && a.v.t == Value::T::Str && b.v.t == Value::T::Str && c.v.t == Value::T::Str, row,
           "names", "strings", Show(a));
    n1 = a.v.s; n2 = b.v.s; n3 = c.v.s; nb = unused.v.s; skip = sk.v.s;
    Report(in_dir(n1) && std::regex_match(tail(n1), tail_tmp), row, "name 1", "dir/sq19x<5 hex>.tmp", n1);
    Report(in_dir(n2) && std::regex_match(tail(n2), tail_dat), row, "name 2", "dir/sq19x<5 hex>.dat (extension of the pattern)", n2);
    Report(in_dir(n3) && std::regex_match(tail(n3), tail_tmp), row, "name 3", "dir/sq19x<5 hex>.tmp", n3);
    Report(n1 != n3 && n1 != n2 && n3 != nb && skip != n1, row, "names differ", "all different", n1 + " " + n3);
    Report(!fs::exists(n1) && !fs::exists(n2) && !fs::exists(n3) && !fs::exists(skip), row, "names are new", "no such file yet", "exists");
    Report(skip != taken0.generic_string() && skip != taken1.generic_string() && in_dir(skip), row,
           "existing files are skipped", "neither taken name is handed out", skip);
    // Many names: all of the form with five upper-case hex digits (a letter shows up among sixteen), all different, none an existing file.
    {
      std::set<std::string> seen;
      bool letter = false, form_ok = true;
      for (int k = 0; k < 16; ++k) {
        const Outcome m = Run(in, "(vl-filename-mktemp \"sq19x\" \"" + d + "\" \".tmp\")");
        const bool ok = !m.threw && m.v.t == Value::T::Str && in_dir(m.v.s) && std::regex_match(tail(m.v.s), tail_tmp) && !fs::exists(m.v.s);
        form_ok = form_ok && ok;
        if (ok) { seen.insert(m.v.s); letter = letter || std::regex_search(tail(m.v.s), std::regex("[A-F]\\.tmp$")); }
        make(m.v.s);
        many.push_back(m.v.s);
      }
      Report(form_ok && seen.size() == 16 && letter, row, "sixteen names", "dir/sq19x<5 upper-case hex>.tmp, all different, a letter among them", std::to_string(seen.size()));
    }
    make(n1); make(n2); make(n3); make(skip);
    ExpectInt(in, row, "(+ 1 2)", 3);
    Report(fs::exists(n1) && fs::exists(n2) && fs::exists(n3) && fs::exists(skip), row, "while the interpreter lives", "the files stay", "deleted");
    // A second interpreter deletes only its own names.
    std::string theirs;
    {
      Interp other;
      const Outcome o2 = Run(other, "(vl-filename-mktemp \"sq19z\" \"" + d + "\" \".tmp\")");
      theirs = o2.v.s;
      make(theirs);
      Report(!o2.threw && fs::exists(theirs), row, "other interpreter", "a file of its own", Show(o2));
    }
    Report(!fs::exists(theirs), row, "other interpreter ended", "its file is deleted", "left");
    Report(fs::exists(n1) && fs::exists(n2) && fs::exists(n3) && fs::exists(skip) && fs::exists(keep), row, "other interpreter ended", "the files of the first stay", "deleted");
  }
  Report(!fs::exists(n1) && !fs::exists(n2) && !fs::exists(n3) && !fs::exists(skip), row, "interpreter ended", "all generated files are deleted", "left");
  {
    bool gone = !many.empty();
    for (const std::string& m : many) gone = gone && !fs::exists(m);
    Report(gone, row, "interpreter ended", "the sixteen further files are deleted too", "left");
  }
  Report(!fs::exists(nb), row, "a name without a file", "nothing to delete, no error", "exists");
  Report(fs::exists(keep) && fs::exists(taken0) && fs::exists(taken1), row, "files the program made itself", "not touched", "deleted");
  std::error_code ec;
  fs::remove_all(dir, ec);
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
