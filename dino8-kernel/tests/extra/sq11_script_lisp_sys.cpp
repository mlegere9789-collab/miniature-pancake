// SQ11 script squad, environment, working-directory, file, shell and function-definition functions of the AutoLISP-style runtime
// (dino8-app/src/script/Lisp.cpp, compiled into this binary). One test per Parity Register row. Files and directories are made and read back with
// std::ofstream / std::ifstream / std::filesystem / POSIX calls here (independent of the interpreter) and the expected values are worked out in the
// comments from the POSIX and file-name definitions, never from a run of the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq11_script_harness.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>

#include <sys/stat.h>
#include <unistd.h>

namespace {

using namespace sq11;
namespace fs = std::filesystem;

struct Scratch {
  fs::path root;
  Interp in;
  fs::path old_cwd;
  explicit Scratch(const std::string& tag) {
    old_cwd = fs::current_path();
    root = fs::canonical(fs::temp_directory_path()) / ("d8_sq11_script_" + tag + "_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::remove_all(root);
    fs::create_directories(root);
  }
  ~Scratch() {
    std::error_code ec;
    fs::current_path(old_cwd, ec);
    for (const auto& e : fs::recursive_directory_iterator(root, ec)) ::chmod(e.path().c_str(), 0755);
    fs::remove_all(root, ec);
  }
  fs::path P(const std::string& n) const { return root / n; }
  void Put(const std::string& n, const std::string& bytes) const { std::ofstream f(P(n), std::ios::binary | std::ios::trunc); f << bytes; }
  std::string Get(const std::string& n) const { std::ifstream f(P(n), std::ios::binary); return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()); }
  bool Has(const std::string& n) const { std::error_code ec; return fs::exists(P(n), ec); }
  void ReadOnly(const std::string& n) const { ::chmod(P(n).c_str(), 0444); }
  void UseAsDrawingDir() { const std::string d = root.string(); in.host.drawing_dir = [d]() { return d; }; }
};

// An AutoLISP string literal for arbitrary text (backslash and quote escaped).
std::string Lit(const std::string& t) {
  std::string o = "\"";
  for (char ch : t) { if (ch == '"' || ch == '\\') o += '\\'; o += ch; }
  return o + "\"";
}

std::string CWD() {
  char buf[4096];
  return ::getcwd(buf, sizeof buf) ? std::string(buf) : std::string("?");
}

// D8-AUTOCAD-LISP-0269: "setenv sets a named environment variable of the program to a string value and returns that string."
// Clauses: the variable has the value afterwards, as the C library reads it (getenv) and as the runtime's own getenv reads it; the string given comes
// back; a second call replaces the value; an empty string is a valid value; other variables are untouched; backslashes, semicolons and spaces survive;
// refusals: a non-string name or value, a wrong argument count, an empty name, a name containing '='.
// Oracle: std::getenv of the C library (the test reads the process environment itself): after (setenv "D8_SQ11_A" "alpha") the C library sees "alpha"; after
// a second call with "beta" it sees "beta"; the value "C:\\Acad;D:\\x y" is read back byte for byte.
D8_EXTRA_TEST(Sq11ScriptLisp0269Setenv) {
  Interp in;
  const char* row = "LISP-0269 setenv";
  ::unsetenv("D8_SQ11_A");
  ::unsetenv("D8_SQ11_B");
  d8test::Check(std::getenv("D8_SQ11_A") == nullptr, "LISP-0269: the variable starts unset (negative control)");
  ExpectNil(in, row, "(getenv \"D8_SQ11_A\")");
  ExpectStr(in, row, "(setenv \"D8_SQ11_A\" \"alpha\")", "alpha");
  const char* got = std::getenv("D8_SQ11_A");
  d8test::Check(got && std::string(got) == "alpha", "LISP-0269: the C library sees the new value");
  ExpectStr(in, row, "(getenv \"D8_SQ11_A\")", "alpha");
  ExpectStr(in, row, "(setenv \"D8_SQ11_A\" \"beta\")", "beta");
  got = std::getenv("D8_SQ11_A");
  d8test::Check(got && std::string(got) == "beta", "LISP-0269: a second call replaces the value");
  ExpectStr(in, row, "(getenv \"D8_SQ11_A\")", "beta");
  ExpectStr(in, row, "(setenv \"D8_SQ11_B\" \"\")", "");
  got = std::getenv("D8_SQ11_B");
  d8test::Check(got && std::string(got).empty(), "LISP-0269: an empty value is set (the variable exists and is empty)");
  got = std::getenv("D8_SQ11_A");
  d8test::Check(got && std::string(got) == "beta", "LISP-0269: another variable is untouched");
  ExpectStr(in, row, "(setenv \"D8_SQ11_B\" \"C:\\\\Acad;D:\\\\x y\")", "C:\\Acad;D:\\x y");
  got = std::getenv("D8_SQ11_B");
  d8test::Check(got && std::string(got) == "C:\\Acad;D:\\x y", "LISP-0269: backslashes, semicolons and spaces are kept");
  ExpectStr(in, row, "(setenv \"D8_SQ11_B\" (strcat \"x\" \"y\"))", "xy");
  ExpectError(in, row, "(setenv \"D8_SQ11_B\")");
  ExpectError(in, row, "(setenv)");
  ExpectError(in, row, "(setenv \"D8_SQ11_B\" \"a\" \"b\")");
  ExpectError(in, row, "(setenv 5 \"a\")");
  ExpectError(in, row, "(setenv \"D8_SQ11_B\" 5)");
  ExpectError(in, row, "(setenv \"D8_SQ11_B\" nil)");
  ExpectError(in, row, "(setenv nil \"a\")");
  ExpectError(in, row, "(setenv \"\" \"a\")");
  ExpectError(in, row, "(setenv \"A=B\" \"a\")");
  got = std::getenv("D8_SQ11_B");
  d8test::Check(got && std::string(got) == "xy", "LISP-0269: refused calls change nothing");
  ::unsetenv("D8_SQ11_A");
  ::unsetenv("D8_SQ11_B");
}

// D8-AUTOCAD-LISP-0175: "(gc) returns nil, takes no arguments and leaves every variable and function intact" (narrowed from "forcing garbage collection to free
// unused memory and returning nil"; the memory-release clause is row D8-AUTOCAD-SPLIT-6301).
// Clauses: the value is nil; the call takes no argument (any argument is refused); a variable (integer, string, list) and a user function defined earlier
// are unchanged and callable afterwards; calling it repeatedly gives nil every time.
// Oracle (definition): variables set to 42, "keep" and (1 2 (3)) before the call have the same values after it; (sq 7) = 49 before and after.
D8_EXTRA_TEST(Sq11ScriptLisp0175Gc) {
  Interp in;
  const char* row = "LISP-0175 gc";
  Run(in, "(setq n 42 s \"keep\" l '(1 2 (3)))");
  Run(in, "(defun sq (x) (* x x))");
  ExpectInt(in, row, "(sq 7)", 49);
  ExpectNil(in, row, "(gc)");
  ExpectNil(in, row, "(gc)");
  ExpectInt(in, row, "n", 42);
  ExpectStr(in, row, "s", "keep");
  ExpectPrinted(in, row, "l", "(1 2 (3))");
  ExpectInt(in, row, "(sq 7)", 49);
  ExpectNil(in, row, "(progn (gc) (gc))");
  ExpectError(in, row, "(gc 1)");
  ExpectError(in, row, "(gc nil)");
  ExpectError(in, row, "(gc \"x\")");
  ExpectInt(in, row, "n", 42);
}

// D8-AUTOCAD-LISP-0517: "acet-file-cwd takes no arguments and returns the current working directory as a string."
// Clauses: the string is the process's working directory (the directory chdir(2) last set), a different answer after the directory changes; it is a string;
// no argument is accepted.
// Oracle: the test creates two directories and moves the process into each with std::filesystem::current_path; the expected text is fs::canonical (realpath(3)).
D8_EXTRA_TEST(Sq11ScriptLisp0517FileCwd) {
  Scratch sc("cwd");
  const char* row = "LISP-0517 acet-file-cwd";
  fs::create_directories(sc.P("one"));
  fs::create_directories(sc.P("two words"));
  fs::current_path(sc.P("one"));
  ExpectStr(sc.in, row, "(acet-file-cwd)", fs::canonical(sc.P("one")).string());
  fs::current_path(sc.P("two words"));
  ExpectStr(sc.in, row, "(acet-file-cwd)", fs::canonical(sc.P("two words")).string());
  fs::current_path(sc.root);
  ExpectStr(sc.in, row, "(acet-file-cwd)", sc.root.string());
  ExpectPrinted(sc.in, row, "(type (acet-file-cwd))", "STR");
  ExpectError(sc.in, row, "(acet-file-cwd 1)");
  ExpectError(sc.in, row, "(acet-file-cwd \".\")");
}

// D8-AUTOCAD-LISP-0515: "acet-file-chdir changes the current working directory and returns the expanded full path of the new directory as a string."
// Clauses: after the call the process's working directory is the named one (read with getcwd(3)); a relative name is taken from the current directory and the
// answer is the full absolute path; an absolute name works; ".." goes up; the answer is the new directory itself (no trailing separator, no "." parts);
// a name that is not a directory (missing, or a file) leaves the working directory unchanged and does not return a path; non-strings are refused.
// Oracle: fs::canonical (realpath(3)) of the directory the test made, and getcwd(3) after the call; in the failing cases getcwd equals the earlier value.
D8_EXTRA_TEST(Sq11ScriptLisp0515FileChdir) {
  Scratch sc("chdir");
  const char* row = "LISP-0515 acet-file-chdir";
  fs::create_directories(sc.P("sub/deeper"));
  sc.Put("afile.txt", "x");
  fs::current_path(sc.root);
  const std::string root = sc.root.string();
  ExpectStr(sc.in, row, "(acet-file-chdir \"sub\")", (sc.root / "sub").string());
  d8test::Check(CWD() == (sc.root / "sub").string(), "LISP-0515: the working directory is sub afterwards");
  ExpectStr(sc.in, row, "(acet-file-chdir \"deeper\")", (sc.root / "sub" / "deeper").string());
  d8test::Check(CWD() == (sc.root / "sub" / "deeper").string(), "LISP-0515: and then sub/deeper");
  ExpectStr(sc.in, row, "(acet-file-chdir \"..\")", (sc.root / "sub").string());
  d8test::Check(CWD() == (sc.root / "sub").string(), "LISP-0515: .. goes up one level");
  ExpectStr(sc.in, row, "(acet-file-chdir " + Lit(root) + ")", root);
  d8test::Check(CWD() == root, "LISP-0515: an absolute name works");
  ExpectStr(sc.in, row, "(acet-file-chdir \"sub/deeper/..\")", (sc.root / "sub").string());
  ExpectStr(sc.in, row, "(acet-file-chdir " + Lit(root + "/sub/") + ")", (sc.root / "sub").string());
  ExpectStr(sc.in, row, "(acet-file-chdir \"./deeper\")", (sc.root / "sub" / "deeper").string());
  // failures leave the directory alone
  const std::string before = CWD();
  ExpectNil(sc.in, row, "(acet-file-chdir \"no-such-dir\")");
  d8test::Check(CWD() == before, "LISP-0515: a missing directory leaves the working directory unchanged");
  ExpectNil(sc.in, row, "(acet-file-chdir " + Lit((sc.root / "afile.txt").string()) + ")");
  d8test::Check(CWD() == before, "LISP-0515: a file is not a directory: unchanged");
  ExpectError(sc.in, row, "(acet-file-chdir 5)");
  ExpectError(sc.in, row, "(acet-file-chdir nil)");
  ExpectError(sc.in, row, "(acet-file-chdir)");
  ExpectError(sc.in, row, "(acet-file-chdir \"a\" \"b\")");
  d8test::Check(CWD() == before, "LISP-0515: refused calls change nothing");
}

// D8-AUTOCAD-LISP-0516: "acet-file-copy copies a file from a source name to a destination name, overwriting an existing destination only when the optional force
// argument is non-nil and never overwriting a read-only file" (the runtime answers T when the file was copied and nil when nothing was copied).
// Clauses: a new destination is created with the source's bytes (binary content with NUL and 0xFF bytes, an empty file, a file longer than one buffer); the
// source is unchanged; an existing destination is NOT replaced without force (absent or nil) and the answer is nil; with force (any non-nil value) it is replaced
// byte for byte; a read-only destination is never replaced, with or without force, and keeps its bytes; a missing source, a directory as source and a
// destination in a missing folder copy nothing and answer nil; relative names are taken from the drawing directory; non-strings and wrong counts are refused.
// Oracle: the bytes are written and read back by the test with std::ofstream / std::ifstream; a 10000-byte pattern i*7 mod 256 (longer than any 4096-byte buffer).
D8_EXTRA_TEST(Sq11ScriptLisp0516FileCopy) {
  Scratch sc("copy");
  sc.UseAsDrawingDir();
  const char* row = "LISP-0516 acet-file-copy";
  std::string big;
  for (int i = 0; i < 10000; ++i) big += static_cast<char>((i * 7) % 256);
  const std::string bin = std::string("\0\1\2abc\xFF\xFE\n\r\0", 11);
  sc.Put("src.bin", bin);
  sc.Put("big.dat", big);
  sc.Put("empty.txt", "");
  ExpectT(sc.in, row, "(acet-file-copy \"src.bin\" \"dst.bin\")");
  d8test::Check(sc.Get("dst.bin") == bin, "LISP-0516: the copy has the bytes of the source (binary)");
  d8test::Check(sc.Get("src.bin") == bin, "LISP-0516: the source is unchanged");
  ExpectT(sc.in, row, "(acet-file-copy \"big.dat\" \"big2.dat\")");
  d8test::Check(sc.Get("big2.dat") == big, "LISP-0516: a long file is copied whole");
  ExpectT(sc.in, row, "(acet-file-copy \"empty.txt\" \"empty2.txt\")");
  d8test::Check(sc.Has("empty2.txt") && sc.Get("empty2.txt").empty(), "LISP-0516: an empty file gives an empty file");
  // an existing destination
  sc.Put("old.txt", "old contents");
  sc.Put("new.txt", "NEW");
  ExpectNil(sc.in, row, "(acet-file-copy \"new.txt\" \"old.txt\")");
  d8test::Check(sc.Get("old.txt") == "old contents", "LISP-0516: no force: the destination keeps its bytes");
  ExpectNil(sc.in, row, "(acet-file-copy \"new.txt\" \"old.txt\" nil)");
  d8test::Check(sc.Get("old.txt") == "old contents", "LISP-0516: force nil: the destination keeps its bytes");
  ExpectT(sc.in, row, "(acet-file-copy \"new.txt\" \"old.txt\" T)");
  d8test::Check(sc.Get("old.txt") == "NEW", "LISP-0516: force T: the destination is replaced");
  sc.Put("old.txt", "old contents");
  ExpectT(sc.in, row, "(acet-file-copy \"new.txt\" \"old.txt\" 1)");
  d8test::Check(sc.Get("old.txt") == "NEW", "LISP-0516: force 1 (non-nil): the destination is replaced");
  sc.Put("old.txt", "a much longer old content than the new file");
  ExpectT(sc.in, row, "(acet-file-copy \"new.txt\" \"old.txt\" \"yes\")");
  d8test::Check(sc.Get("old.txt") == "NEW", "LISP-0516: a longer destination is cut to the new length");
  // a read-only destination
  sc.Put("ro.txt", "protected");
  sc.ReadOnly("ro.txt");
  ExpectNil(sc.in, row, "(acet-file-copy \"new.txt\" \"ro.txt\")");
  ExpectNil(sc.in, row, "(acet-file-copy \"new.txt\" \"ro.txt\" T)");
  d8test::Check(sc.Get("ro.txt") == "protected", "LISP-0516: a read-only destination is never overwritten, even with force");
  // a read-only SOURCE can be copied
  ExpectT(sc.in, row, "(acet-file-copy \"ro.txt\" \"fromro.txt\")");
  d8test::Check(sc.Get("fromro.txt") == "protected", "LISP-0516: a read-only source is copied");
  // nothing to copy
  ExpectNil(sc.in, row, "(acet-file-copy \"missing.txt\" \"x1.txt\")");
  d8test::Check(!sc.Has("x1.txt"), "LISP-0516: a missing source creates no destination");
  fs::create_directories(sc.P("adir"));
  ExpectNil(sc.in, row, "(acet-file-copy \"adir\" \"x2.txt\")");
  d8test::Check(!sc.Has("x2.txt"), "LISP-0516: a directory as source copies nothing");
  ExpectNil(sc.in, row, "(acet-file-copy \"new.txt\" \"nofolder/x3.txt\")");
  d8test::Check(!sc.Has("nofolder"), "LISP-0516: a destination in a missing folder copies nothing");
  ExpectNil(sc.in, row, "(acet-file-copy \"new.txt\" \"adir\" T)");
  d8test::Check(fs::is_directory(sc.P("adir")), "LISP-0516: a directory is not replaced by a file");
  // absolute names
  ExpectT(sc.in, row, "(acet-file-copy " + Lit(sc.P("new.txt").string()) + " " + Lit(sc.P("abs.txt").string()) + ")");
  d8test::Check(sc.Get("abs.txt") == "NEW", "LISP-0516: absolute names work");
  ExpectError(sc.in, row, "(acet-file-copy \"new.txt\")");
  ExpectError(sc.in, row, "(acet-file-copy)");
  ExpectError(sc.in, row, "(acet-file-copy 1 \"a\")");
  ExpectError(sc.in, row, "(acet-file-copy \"a\" 2)");
  ExpectError(sc.in, row, "(acet-file-copy \"a\" \"b\" T T)");
}

// D8-AUTOCAD-LISP-0521: "acet-file-remove deletes all files matching a wildcard specification (read-only ones only when force is non-nil) and returns the integer
// count of files deleted."
// Clauses: * matches any run of characters (also none), ? exactly one; only files whose whole name matches are deleted; the count is exactly the number deleted
// (an integer; 0 when nothing matches or the folder is missing); a directory whose name matches is neither deleted nor counted; a read-only file survives and
// is not counted unless force is non-nil, then it is deleted and counted; an exact name deletes that one file; non-strings and wrong counts are refused.
// Oracle: the test makes the files and lists the folder with std::filesystem afterwards. Folder: a1.txt a2.txt b.txt c.dat x1.log x2.log xx1.log plus the directory
// d.txt. "*.txt" deletes a1 a2 b = 3 (d.txt stays); "x?.log" deletes x1 x2 = 2 (xx1.log stays: two characters before ".log"); "c.dat" = 1; "*.zzz" = 0.
D8_EXTRA_TEST(Sq11ScriptLisp0521FileRemove) {
  Scratch sc("remove");
  sc.UseAsDrawingDir();
  const char* row = "LISP-0521 acet-file-remove";
  for (const char* n : {"a1.txt", "a2.txt", "b.txt", "c.dat", "x1.log", "x2.log", "xx1.log"}) sc.Put(n, "data");
  fs::create_directories(sc.P("d.txt"));
  const std::string abs = sc.root.string() + "/";
  ExpectInt(sc.in, row, "(acet-file-remove " + Lit(abs + "*.zzz") + ")", 0);
  d8test::Check(sc.Has("a1.txt") && sc.Has("c.dat"), "LISP-0521: no match deletes nothing");
  ExpectInt(sc.in, row, "(acet-file-remove " + Lit(abs + "*.txt") + ")", 3);
  d8test::Check(!sc.Has("a1.txt") && !sc.Has("a2.txt") && !sc.Has("b.txt"), "LISP-0521: the three .txt files are gone");
  d8test::Check(fs::is_directory(sc.P("d.txt")), "LISP-0521: the directory d.txt is not deleted");
  d8test::Check(sc.Has("c.dat") && sc.Has("x1.log") && sc.Has("xx1.log"), "LISP-0521: other files stay");
  ExpectInt(sc.in, row, "(acet-file-remove " + Lit(abs + "*.txt") + ")", 0);
  ExpectInt(sc.in, row, "(acet-file-remove " + Lit(abs + "x?.log") + ")", 2);
  d8test::Check(!sc.Has("x1.log") && !sc.Has("x2.log") && sc.Has("xx1.log"), "LISP-0521: ? matches exactly one character");
  ExpectInt(sc.in, row, "(acet-file-remove " + Lit(abs + "c.dat") + ")", 1);
  d8test::Check(!sc.Has("c.dat") && sc.Has("xx1.log"), "LISP-0521: an exact name deletes that one file");
  ExpectInt(sc.in, row, "(acet-file-remove " + Lit(abs + "c.dat") + ")", 0);
  ExpectInt(sc.in, row, "(acet-file-remove " + Lit(sc.root.string() + "/nofolder/*.txt") + ")", 0);
  ExpectInt(sc.in, row, "(acet-file-remove " + Lit(abs + "xx*") + ")", 1);
  d8test::Check(!sc.Has("xx1.log"), "LISP-0521: * can match a long tail");
  sc.Put("tail", "t");
  ExpectInt(sc.in, row, "(acet-file-remove " + Lit(abs + "tail*") + ")", 1);
  d8test::Check(!sc.Has("tail"), "LISP-0521: a trailing * also matches nothing at all");
  // relative to the drawing directory
  sc.Put("rel1.tmp", "1");
  sc.Put("rel2.tmp", "2");
  ExpectInt(sc.in, row, "(acet-file-remove \"rel*.tmp\")", 2);
  d8test::Check(!sc.Has("rel1.tmp") && !sc.Has("rel2.tmp"), "LISP-0521: a relative specification is taken from the drawing directory");
  // read-only files
  sc.Put("r1.old", "1");
  sc.Put("r2.old", "2");
  sc.Put("w1.old", "3");
  sc.ReadOnly("r1.old");
  sc.ReadOnly("r2.old");
  ExpectInt(sc.in, row, "(acet-file-remove " + Lit(abs + "*.old") + ")", 1);
  d8test::Check(sc.Has("r1.old") && sc.Has("r2.old") && !sc.Has("w1.old"), "LISP-0521: read-only files stay without force; the writable one goes");
  ExpectInt(sc.in, row, "(acet-file-remove " + Lit(abs + "*.old") + " nil)", 0);
  d8test::Check(sc.Has("r1.old") && sc.Has("r2.old"), "LISP-0521: force nil: read-only files stay");
  ExpectInt(sc.in, row, "(acet-file-remove " + Lit(abs + "r1.old") + " T)", 1);
  d8test::Check(!sc.Has("r1.old") && sc.Has("r2.old"), "LISP-0521: force T removes the read-only file named");
  ExpectInt(sc.in, row, "(acet-file-remove " + Lit(abs + "*.old") + " 1)", 1);
  d8test::Check(!sc.Has("r2.old"), "LISP-0521: force 1 (non-nil) removes the other read-only file");
  // several read-only files among many writable ones: every writable one goes whatever the order the folder lists them in
  for (int k = 0; k < 4; ++k) { sc.Put("m" + std::to_string(k) + ".ro", "r"); sc.ReadOnly("m" + std::to_string(k) + ".ro"); }
  for (int k = 0; k < 8; ++k) sc.Put("m" + std::to_string(k) + ".rw", "w");
  ExpectInt(sc.in, row, "(acet-file-remove " + Lit(abs + "m*.r?") + ")", 8);
  int left_ro = 0, left_rw = 0;
  for (int k = 0; k < 8; ++k) { if (sc.Has("m" + std::to_string(k) + ".ro")) ++left_ro; if (sc.Has("m" + std::to_string(k) + ".rw")) ++left_rw; }
  d8test::Check(left_ro == 4 && left_rw == 0, "LISP-0521: all eight writable files deleted, all four read-only files kept");
  ExpectInt(sc.in, row, "(acet-file-remove " + Lit(abs + "m*.ro") + " T)", 4);
  ExpectError(sc.in, row, "(acet-file-remove)");
  ExpectError(sc.in, row, "(acet-file-remove 5)");
  ExpectError(sc.in, row, "(acet-file-remove nil)");
  ExpectError(sc.in, row, "(acet-file-remove \"a\" T T)");
}

// D8-AUTOCAD-LISP-0544: "acet-sys-command runs a command string in the system shell, waits for it to finish and returns its integer exit code, or -1 on error."
// Clauses: the shell runs the command (its side effects exist afterwards); the answer is the shell's exit status as an integer (0, 1, 3, 42, 255); the call waits for
// the command to finish (a command that sleeps then writes a file has written it when the call returns); a command the shell cannot find gives the shell's
// 127; a command killed by a signal gives -1; a non-string argument and a wrong argument count are refused.
// Oracle (POSIX shell, XCU 2.8.2 and exit): "exit N" ends the shell with status N; an unknown command gives 127; "kill -9 $$" ends the shell by SIGKILL (no exit
// status, so -1); "sleep 1; echo done > f" takes at least 1 s, so the file exists and the call took >= 0.9 s.
D8_EXTRA_TEST(Sq11ScriptLisp0544SysCommand) {
  Scratch sc("syscmd");
  const char* row = "LISP-0544 acet-sys-command";
  ExpectInt(sc.in, row, "(acet-sys-command \"exit 0\")", 0);
  ExpectInt(sc.in, row, "(acet-sys-command \"exit 1\")", 1);
  ExpectInt(sc.in, row, "(acet-sys-command \"exit 3\")", 3);
  ExpectInt(sc.in, row, "(acet-sys-command \"exit 42\")", 42);
  ExpectInt(sc.in, row, "(acet-sys-command \"exit 255\")", 255);
  ExpectInt(sc.in, row, "(acet-sys-command \"true\")", 0);
  ExpectInt(sc.in, row, "(acet-sys-command \"false\")", 1);
  ExpectInt(sc.in, row, "(acet-sys-command \"d8_sq11_no_such_command_xyz 2>/dev/null\")", 127);
  ExpectInt(sc.in, row, "(acet-sys-command \"kill -9 $$\")", -1);
  const std::string f = sc.P("ran.txt").string();
  ExpectInt(sc.in, row, "(acet-sys-command " + Lit("echo ran > '" + f + "'") + ")", 0);
  d8test::Check(sc.Has("ran.txt") && sc.Get("ran.txt") == "ran\n", "LISP-0544: the command ran (its file exists with its output)");
  const std::string g = sc.P("slow.txt").string();
  const auto t0 = std::chrono::steady_clock::now();
  ExpectInt(sc.in, row, "(acet-sys-command " + Lit("sleep 1; echo done > '" + g + "'; exit 7") + ")", 7);
  const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  d8test::Check(sc.Has("slow.txt") && sc.Get("slow.txt") == "done\n", "LISP-0544: the call waited for the command to finish");
  d8test::Check(secs >= 0.9, "LISP-0544: the call took as long as the command (>= 0.9 s)");
  ExpectPrinted(sc.in, row, "(type (acet-sys-command \"exit 2\"))", "INT");
  ExpectError(sc.in, row, "(acet-sys-command 5)");
  ExpectError(sc.in, row, "(acet-sys-command nil)");
  ExpectError(sc.in, row, "(acet-sys-command)");
  ExpectError(sc.in, row, "(acet-sys-command \"exit 0\" \"exit 1\")");
}

// Collects a list of strings into a sorted vector (nil is the empty vector); false when the value is not a list of strings.
bool Names(Interp& in, const std::string& expr, std::vector<std::string>& out, bool& threw) {
  out.clear();
  const Outcome o = Run(in, expr);
  threw = o.threw;
  if (o.threw) return false;
  if (o.v.t == Value::T::Nil) return true;
  if (o.v.t != Value::T::List || !o.v.l) return false;
  for (const Value& v : *o.v.l) {
    if (v.t != Value::T::Str) return false;
    if (v.s == "." || v.s == "..") continue;   // the dot entries are not part of the clauses
    out.push_back(v.s);
  }
  return true;
}
void ExpectNames(Interp& in, const char* row, const std::string& expr, std::vector<std::string> want) {
  std::vector<std::string> got;
  bool threw = false;
  const bool ok = Names(in, expr, got, threw);
  std::sort(want.begin(), want.end());
  std::sort(got.begin(), got.end());
  bool nodup = std::adjacent_find(got.begin(), got.end()) == got.end();
  bool nopath = true;
  for (const std::string& s : got) if (s.find('/') != std::string::npos || s.find('\\') != std::string::npos) nopath = false;
  std::string w, g;
  for (const std::string& s : want) w += s + ",";
  for (const std::string& s : got) g += s + ",";
  Report(ok && got == want && nodup && nopath, row, expr, "{" + w + "}", threw ? "error" : "{" + g + "}");
}

// D8-AUTOCAD-LISP-0316: "vl-directory-files lists entries of a directory (current directory when omitted) filtered by a wildcard pattern (default all) and by a mode
// of -1 directories only, 0 both, or 1 files only, returning nil when nothing matches, with Unicode names handled correctly."
// Clauses: the names (no path) of the entries of the given directory, once each; the working directory when the directory is omitted or nil; pattern: * any run,
// ? exactly one character (one code point, so "caf?" matches a name whose fourth character is a two-byte letter and "caf??" does not), whole name must match;
// default pattern lists every name (also names without a dot); mode 1 files only, -1 directories only, 0 or nil both; nil when nothing matches or the directory
// does not exist; a bad mode, a non-string directory and too many arguments are refused.
// Oracle: the test makes the entries. Files: a.txt b.dat noext .hidden and "café.txt" (U+00E9 is two bytes); directories: sub1, sub2.d. Both together: 8 names. Files
// only 6... (a.txt b.dat noext .hidden café.txt = 5 files); directories only 2. "*.txt" = a.txt, café.txt; "?.txt" = a.txt (café has four characters); "caf?.txt" = café.txt;
// "caf??.txt" = nothing; "sub*" in mode -1 = sub1, sub2.d; "sub*" in mode 1 = nil; "*.dat" = b.dat; "*.zzz" = nil.
D8_EXTRA_TEST(Sq11ScriptLisp0316VlDirectoryFiles) {
  Scratch sc("dirfiles");
  const char* row = "LISP-0316 vl-directory-files";
  for (const char* n : {"a.txt", "b.dat", "noext", ".hidden", "caf\xC3\xA9.txt"}) sc.Put(n, "x");
  fs::create_directories(sc.P("sub1"));
  fs::create_directories(sc.P("sub2.d"));
  const std::string d = Lit(sc.root.string());
  const std::vector<std::string> files = {"a.txt", "b.dat", "noext", ".hidden", "caf\xC3\xA9.txt"};
  std::vector<std::string> both = files;
  both.push_back("sub1");
  both.push_back("sub2.d");
  ExpectNames(sc.in, row, "(vl-directory-files " + d + ")", both);
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " nil nil)", both);
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"*\" 0)", both);
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " nil 1)", files);
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"*\" 1)", files);
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " nil -1)", {"sub1", "sub2.d"});
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"*.txt\")", {"a.txt", "caf\xC3\xA9.txt"});
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"?.txt\")", {"a.txt"});
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"caf?.txt\")", {"caf\xC3\xA9.txt"});
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"caf??.txt\")", {});
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"caf*\")", {"caf\xC3\xA9.txt"});
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"*.dat\" 1)", {"b.dat"});
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"*.dat\" -1)", {});
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"sub*\" -1)", {"sub1", "sub2.d"});
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"sub*\" 1)", {});
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"sub*\")", {"sub1", "sub2.d"});
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"sub?\")", {"sub1"});
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"*d\")", {"sub2.d"});
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"noext\")", {"noext"});
  // a trailing * also matches nothing at all
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"noext*\")", {"noext"});
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"a.txt**\")", {"a.txt"});
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"sub1*\" -1)", {"sub1"});
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"noext?\")", {});
  ExpectNames(sc.in, row, "(vl-directory-files " + d + " \"*.zzz\")", {});
  ExpectNil(sc.in, row, "(vl-directory-files " + d + " \"*.zzz\")");
  ExpectNil(sc.in, row, "(vl-directory-files " + d + " \"sub*\" 1)");
  ExpectNil(sc.in, row, "(vl-directory-files " + Lit(sc.root.string() + "/nonexistent") + ")");
  // the working directory when the directory is omitted or nil
  fs::current_path(sc.root);
  ExpectNames(sc.in, row, "(vl-directory-files)", both);
  ExpectNames(sc.in, row, "(vl-directory-files nil \"*.dat\")", {"b.dat"});
  ExpectNames(sc.in, row, "(vl-directory-files nil nil 1)", files);
  // the working directory, not the drawing directory, is what an omitted directory means
  {
    const std::string other = sc.P("sub2.d").string();
    sc.in.host.drawing_dir = [other]() { return other; };
    ExpectNames(sc.in, row, "(vl-directory-files)", both);
    ExpectNames(sc.in, row, "(vl-directory-files nil \"*.dat\")", {"b.dat"});
    sc.in.host.drawing_dir = nullptr;
  }
  fs::current_path(sc.P("sub1"));
  ExpectNil(sc.in, row, "(vl-directory-files)");
  ExpectNil(sc.in, row, "(vl-directory-files nil \"*.dat\")");
  fs::current_path(sc.root);
  ExpectError(sc.in, row, "(vl-directory-files " + d + " \"*\" 2)");
  ExpectError(sc.in, row, "(vl-directory-files " + d + " \"*\" -2)");
  ExpectError(sc.in, row, "(vl-directory-files " + d + " \"*\" \"1\")");
  ExpectError(sc.in, row, "(vl-directory-files 5)");
  ExpectError(sc.in, row, "(vl-directory-files " + d + " 5)");
  ExpectError(sc.in, row, "(vl-directory-files " + d + " \"*\" 1 1)");
}

// D8-AUTOCAD-LISP-0144: "defun-q is a legacy form defining a function whose definition remains accessible as a list (arguments, optional / local variables, body)."
// Clauses: (defun-q name (params [/ locals]) body...) defines a function that can be called (parameters bound, locals not leaking, result = last body value);
// (defun-q-list-ref 'name) returns the definition as the list ((params [/ locals]) body...), with an empty parameter list as nil; nil for a name with no definition;
// (defun-q-list-set 'name list) defines or redefines a function from such a list, so editing the list and setting it back changes the behaviour; a list from -ref
// set under another name behaves like the original; a built-in name cannot be redefined; wrong arguments are refused.
// Oracle (definition of the list form): (defun-q f (x / y) (setq y (* x 2)) (+ y 1)) gives f 5 = 11 and the list ((X / Y) (SETQ Y (* X 2)) (+ Y 1)); (defun-q g () 7) gives
// g = 7 and (nil 7); after (defun-q-list-set 'f '((x) (* x 3))) f 2 = 6; h set from the list of f gives h 5 = 11.
D8_EXTRA_TEST(Sq11ScriptLisp0144DefunQ) {
  Interp in;
  const char* row = "LISP-0144 defun-q";
  ExpectPrinted(in, row, "(defun-q f (x / y) (setq y (* x 2)) (+ y 1))", "F");
  ExpectInt(in, row, "(f 5)", 11);
  ExpectInt(in, row, "(f 0)", 1);
  ExpectInt(in, row, "(f -3)", -5);
  ExpectNil(in, row, "(boundp 'y)");
  ExpectNil(in, row, "(boundp 'x)");
  ExpectPrinted(in, row, "(defun-q-list-ref 'f)", "((X / Y) (SETQ Y (* X 2)) (+ Y 1))");
  ExpectPrinted(in, row, "(defun-q g () 7)", "G");
  ExpectInt(in, row, "(g)", 7);
  ExpectPrinted(in, row, "(defun-q-list-ref 'g)", "(nil 7)");
  ExpectPrinted(in, row, "(defun-q add (a b) (+ a b))", "ADD");
  ExpectInt(in, row, "(add 3 4)", 7);
  ExpectPrinted(in, row, "(defun-q-list-ref 'add)", "((A B) (+ A B))");
  ExpectNil(in, row, "(defun-q-list-ref 'no-such-function-xyz)");
  ExpectPrinted(in, row, "(defun-q-list-set 'f '((x) (* x 3)))", "F");
  ExpectInt(in, row, "(f 2)", 6);
  ExpectPrinted(in, row, "(defun-q-list-ref 'f)", "((X) (* X 3))");
  ExpectPrinted(in, row, "(defun-q-list-set 'h (defun-q-list-ref 'add))", "H");
  ExpectInt(in, row, "(h 10 20)", 30);
  ExpectPrinted(in, row, "(defun-q-list-set 'k (list nil 99))", "K");
  ExpectInt(in, row, "(k)", 99);
  // the list can be edited as data: replace the body of add
  ExpectPrinted(in, row, "(defun-q-list-set 'add2 (list (car (defun-q-list-ref 'add)) '(* a b)))", "ADD2");
  ExpectInt(in, row, "(add2 3 4)", 12);
  ExpectInt(in, row, "(add 3 4)", 7);
  ExpectError(in, row, "(defun-q car (x) x)");
  ExpectError(in, row, "(defun-q-list-set 'car '((x) x))");
  ExpectError(in, row, "(defun-q-list-set 'z nil)");
  ExpectError(in, row, "(defun-q-list-set 'z 5)");
  ExpectError(in, row, "(defun-q-list-set 'z \"abc\")");
  ExpectError(in, row, "(defun-q-list-set 'z '(5 6))");
  ExpectError(in, row, "(defun-q-list-ref 5)");
  ExpectError(in, row, "(defun-q-list-ref)");
  ExpectError(in, row, "(defun-q-list-ref 'f 'g)");
  ExpectError(in, row, "(defun-q-list-set 'z)");
  ExpectError(in, row, "(defun-q-list-set 'z '((x) x) 1)");
  // a name bound to something that is not a function has no definition list
  Run(in, "(setq notfn 5)");
  ExpectNil(in, row, "(defun-q-list-ref 'notfn)");
  // the name must be a symbol, and the special-form names cannot be redefined either
  ExpectError(in, row, "(defun-q 5 (x) x)");
  ExpectError(in, row, "(defun-q \"f\" (x) x)");
  ExpectError(in, row, "(defun-q function (x) x)");
  ExpectError(in, row, "(defun-q quote (x) x)");
  ExpectError(in, row, "(defun-q if (x) x)");
  ExpectError(in, row, "(defun-q defun-q (x) x)");
  ExpectInt(in, row, "(f 2)", 6);
  ExpectError(in, row, "(defun-q)");
  ExpectError(in, row, "(defun-q f)");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
