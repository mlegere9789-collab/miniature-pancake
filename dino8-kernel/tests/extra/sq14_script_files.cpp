// SQ14 script squad, directory functions, the DBMOD stack and the node segment size of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled
// into this binary). One test per Parity Register row. Directories and files are made, listed and removed by the test with std::filesystem / std::ofstream
// (independent of the interpreter); the DBMOD rows are driven through a host whose system variable is a plain integer; expected values are worked out in the
// comments from the POSIX directory definitions and from the last-in-first-out definition of a stack, never from a run of the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace {

using namespace sq12;
namespace fs = std::filesystem;

struct Dirs {
  fs::path root;
  Interp in;
  explicit Dirs(const std::string& tag) {
    root = fs::canonical(fs::temp_directory_path()) / ("d8_sq14_files_" + tag);   // a fixed name (removed and made afresh below): the printed expressions then repeat from run to run
    fs::remove_all(root);
    fs::create_directories(root);
    const std::string r = root.string();
    in.host.drawing_dir = [r]() { return r; };
  }
  ~Dirs() { std::error_code ec; fs::remove_all(root, ec); }
  fs::path P(const std::string& n) const { return root / n; }
  void Put(const std::string& n, const std::string& bytes) const { std::ofstream f(P(n), std::ios::binary | std::ios::trunc); f << bytes; }
  std::string Get(const std::string& n) const { std::ifstream f(P(n), std::ios::binary); return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()); }
  bool IsDir(const std::string& n) const { std::error_code ec; return fs::is_directory(P(n), ec); }
  bool Has(const std::string& n) const { std::error_code ec; return fs::exists(P(n), ec); }
};

// Moves the process to `to` for the life of the object (a relative name is then taken from there when no drawing directory is known).
struct CwdGuard {
  fs::path old;
  explicit CwdGuard(const fs::path& to) : old(fs::current_path()) { fs::current_path(to); }
  ~CwdGuard() { std::error_code ec; fs::current_path(old, ec); }
};

// A relative name with no drawing directory callback, and with a callback that answers an empty text, is taken from the current directory.
template <class F, class G> void CheckNoDrawingDir(const Dirs& d, const char* row, const std::string& expr_none, F after_none, const std::string& expr_blank, G after_blank) {
  const CwdGuard g(d.root);
  Interp none;
  ExpectT(none, row, expr_none);
  d8test::Check(after_none(), (std::string(row) + ": with no drawing directory callback a relative name is taken from the current directory").c_str());
  Interp blank;
  blank.host.drawing_dir = []() { return std::string(); };
  ExpectT(blank, row, expr_blank);
  d8test::Check(after_blank(), (std::string(row) + ": a callback answering an empty text leaves the relative name as it is (current directory)").c_str());
}

std::string Q(const std::string& t) {
  std::string o = "\"";
  for (char ch : t) { if (ch == '"' || ch == '\\') o += '\\'; o += ch; }
  return o + "\"";
}

// D8-AUTOCAD-LISP-0341: "vl-mkdir, which creates the named directory (Unicode names supported) and returns T on success, or nil when the directory already
// exists or creation fails."
// Clauses: a new directory is created and T is returned (relative names are taken from the drawing directory, absolute names as they are); the answer is the
// symbol T (not a number); a second call for the same name gives nil and leaves the directory and its content alone; a name already used by a regular file
// gives nil and the file keeps its bytes; a directory below a missing folder is not made (the creation fails: nil, and the missing folder stays missing); only
// the last name is created, one level per call; names with spaces and with non-ASCII characters (UTF-8) are created under exactly those bytes; a trailing
// separator does not matter; a non-string argument and a wrong argument count are refused.
// Oracle: after each call the test asks std::filesystem whether the directory exists; the expected answers follow from mkdir(2): EEXIST and ENOENT fail.
// clause: D8-AUTOCAD-LISP-0341 c1
// clause: D8-AUTOCAD-LISP-0341 c2
// clause: D8-AUTOCAD-LISP-0341 c3
// clause: D8-AUTOCAD-LISP-0341 c4
// clause: D8-AUTOCAD-LISP-0341 c5
// clause: D8-AUTOCAD-LISP-0341 c6
// clause: D8-AUTOCAD-LISP-0341 c7
// clause: D8-AUTOCAD-LISP-0341 c8
// clause: D8-AUTOCAD-LISP-0341 c9
D8_EXTRA_TEST(Sq14ScriptLisp0341VlMkdir) {
  Dirs d("vlmkdir");
  const char* row = "LISP-0341 vl-mkdir";
  ExpectT(d.in, row, "(vl-mkdir \"newdir\")");
  d8test::Check(d.IsDir("newdir"), "LISP-0341: the directory exists after the call");
  d8test::Check(fs::is_empty(d.P("newdir")), "LISP-0341: and it is empty");
  ExpectPrinted(d.in, row, "(vl-mkdir \"second\")", "T");
  // the same name again
  d.Put("newdir/keep.txt", "kept");
  ExpectNil(d.in, row, "(vl-mkdir \"newdir\")");
  d8test::Check(d.Get("newdir/keep.txt") == "kept", "LISP-0341: an existing directory is left as it was (nil answer)");
  // a name used by a regular file
  d.Put("afile", "file bytes");
  ExpectNil(d.in, row, "(vl-mkdir \"afile\")");
  d8test::Check(!d.IsDir("afile") && d.Get("afile") == "file bytes", "LISP-0341: a file of that name stays a file");
  // a missing parent folder: creation fails
  ExpectNil(d.in, row, "(vl-mkdir \"nofolder/child\")");
  d8test::Check(!d.Has("nofolder"), "LISP-0341: a directory below a missing folder is not made, and neither is the folder");
  ExpectT(d.in, row, "(vl-mkdir \"nofolder\")");
  ExpectT(d.in, row, "(vl-mkdir \"nofolder/child\")");
  d8test::Check(d.IsDir("nofolder/child"), "LISP-0341: once the parent exists the child can be made");
  // absolute names
  ExpectT(d.in, row, "(vl-mkdir " + Q(d.P("abs dir").string()) + ")");
  d8test::Check(d.IsDir("abs dir"), "LISP-0341: an absolute name with a space is created");
  ExpectNil(d.in, row, "(vl-mkdir " + Q(d.P("abs dir").string()) + ")");
  // Unicode names (UTF-8 bytes): e-acute is C3 A9, the Japanese word for Japan is E6 97 A5 E6 9C AC
  const std::string uni = "caf\xC3\xA9_\xE6\x97\xA5\xE6\x9C\xAC";
  ExpectT(d.in, row, "(vl-mkdir " + Q(uni) + ")");
  bool found = false;
  for (const auto& e : fs::directory_iterator(d.root)) if (e.path().filename().string() == uni && e.is_directory()) found = true;
  d8test::Check(found, "LISP-0341: a Unicode name is created under exactly its UTF-8 bytes");
  ExpectNil(d.in, row, "(vl-mkdir " + Q(uni) + ")");
  // a trailing separator names the same directory
  ExpectT(d.in, row, "(vl-mkdir \"trail/\")");
  d8test::Check(d.IsDir("trail"), "LISP-0341: a trailing separator is accepted");
  ExpectNil(d.in, row, "(vl-mkdir \"trail\")");
  // argument checks
  ExpectErrorHas(d.in, row, "(vl-mkdir 5)", "bad argument type: stringp: 5 in vl-mkdir");
  ExpectErrorHas(d.in, row, "(vl-mkdir nil)", "bad argument type: stringp: nil in vl-mkdir");
  ExpectErrorHas(d.in, row, "(vl-mkdir)", "too few arguments to vl-mkdir");
  ExpectErrorHas(d.in, row, "(vl-mkdir (list \"a\"))", "bad argument type: stringp: (\"a\") in vl-mkdir");   // the offending value is shown as it is written (quoted strings)
  ExpectErrorHas(d.in, row, "(vl-mkdir \"a\" \"b\")", "too many arguments to vl-mkdir");
  d8test::Check(!d.Has("b"), "LISP-0341: a refused call creates nothing");
  // a relative name without a known drawing directory is taken from the current directory; an empty name names nothing
  CheckNoDrawingDir(d, row, "(vl-mkdir \"cwd_a\")", [&] { return d.IsDir("cwd_a"); }, "(vl-mkdir \"cwd_b\")", [&] { return d.IsDir("cwd_b"); });
  ExpectNil(d.in, row, "(vl-mkdir \"\")");
}

// D8-AUTOCAD-LISP-0519: "acet-file-mkdir, which creates a directory and returns T on success."
// Clauses: T and an existing empty directory for a new name (relative to the drawing directory, or absolute); nil and no change when the name exists as a
// directory (its content stays) or as a file; nil when the parent folder is missing (nothing made); a name with a space is created as written; non-string
// and wrong counts are refused.
// Oracle: std::filesystem asked by the test after each call; mkdir(2) semantics.
// clause: D8-AUTOCAD-LISP-0519 c1
// clause: D8-AUTOCAD-LISP-0519 c2
// clause: D8-AUTOCAD-LISP-0519 c3
// clause: D8-AUTOCAD-LISP-0519 c4
// clause: D8-AUTOCAD-LISP-0519 c5
D8_EXTRA_TEST(Sq14ScriptLisp0519FileMkdir) {
  Dirs d("mkdir");
  const char* row = "LISP-0519 acet-file-mkdir";
  ExpectT(d.in, row, "(acet-file-mkdir \"newdir\")");
  d8test::Check(d.IsDir("newdir") && fs::is_empty(d.P("newdir")), "LISP-0519: the new directory exists and is empty");
  ExpectT(d.in, row, "(acet-file-mkdir " + Q(d.P("abs one").string()) + ")");
  d8test::Check(d.IsDir("abs one"), "LISP-0519: an absolute name with a space");
  d.Put("newdir/inside.txt", "x");
  ExpectNil(d.in, row, "(acet-file-mkdir \"newdir\")");
  d8test::Check(d.Get("newdir/inside.txt") == "x", "LISP-0519: an existing directory is left alone");
  d.Put("afile", "bytes");
  ExpectNil(d.in, row, "(acet-file-mkdir \"afile\")");
  d8test::Check(!d.IsDir("afile") && d.Get("afile") == "bytes", "LISP-0519: a file of that name stays a file");
  ExpectNil(d.in, row, "(acet-file-mkdir \"up/down\")");
  d8test::Check(!d.Has("up"), "LISP-0519: no parent folder: nothing is made");
  ExpectT(d.in, row, "(acet-file-mkdir \"up\")");
  ExpectT(d.in, row, "(acet-file-mkdir \"up/down\")");
  d8test::Check(d.IsDir("up/down"), "LISP-0519: below an existing folder it works");
  ExpectErrorHas(d.in, row, "(acet-file-mkdir 5)", "bad argument type: stringp: 5 in acet-file-mkdir");
  ExpectErrorHas(d.in, row, "(acet-file-mkdir)", "too few arguments to acet-file-mkdir");
  ExpectErrorHas(d.in, row, "(acet-file-mkdir (list \"a\"))", "bad argument type: stringp: (\"a\") in acet-file-mkdir");   // the offending value is shown as it is written (quoted strings)
  ExpectErrorHas(d.in, row, "(acet-file-mkdir \"a\" \"b\")", "too many arguments to acet-file-mkdir");
  CheckNoDrawingDir(d, row, "(acet-file-mkdir \"cwd_a\")", [&] { return d.IsDir("cwd_a"); }, "(acet-file-mkdir \"cwd_b\")", [&] { return d.IsDir("cwd_b"); });
  ExpectNil(d.in, row, "(acet-file-mkdir \"\")");
}

// D8-AUTOCAD-LISP-0522: "acet-file-rmdir, which removes the named directory and returns T on success."
// Clauses: an empty directory is removed and T is returned; a directory that still holds a file or a folder is NOT removed (nil, content intact); a missing
// name gives nil; a regular file is not removed by rmdir (nil, the file survives); only the named directory goes (its parent and siblings stay); relative
// and absolute names; non-string and wrong counts are refused.
// Oracle: std::filesystem asked by the test before and after each call; rmdir(2) fails with ENOTEMPTY / ENOENT / ENOTDIR.
// clause: D8-AUTOCAD-LISP-0522 c1
// clause: D8-AUTOCAD-LISP-0522 c2
// clause: D8-AUTOCAD-LISP-0522 c3
// clause: D8-AUTOCAD-LISP-0522 c4
// clause: D8-AUTOCAD-LISP-0522 c5
// clause: D8-AUTOCAD-LISP-0522 c6
// clause: D8-AUTOCAD-LISP-0522 c7
D8_EXTRA_TEST(Sq14ScriptLisp0522FileRmdir) {
  Dirs d("rmdir");
  const char* row = "LISP-0522 acet-file-rmdir";
  ExpectNil(d.in, row, "(acet-file-rmdir \"\")");   // an empty name names nothing (not the drawing directory itself, which is empty here)
  d8test::Check(fs::exists(d.root), "LISP-0522: the drawing directory is still there after an empty name");
  fs::create_directories(d.P("empty"));
  fs::create_directories(d.P("sibling"));
  ExpectT(d.in, row, "(acet-file-rmdir \"empty\")");
  d8test::Check(!d.Has("empty"), "LISP-0522: the empty directory is gone");
  d8test::Check(d.IsDir("sibling") && fs::exists(d.root), "LISP-0522: its sibling and parent remain");
  ExpectNil(d.in, row, "(acet-file-rmdir \"empty\")");   // now missing
  fs::create_directories(d.P("full"));
  d.Put("full/f.txt", "inside");
  ExpectNil(d.in, row, "(acet-file-rmdir \"full\")");
  d8test::Check(d.Get("full/f.txt") == "inside", "LISP-0522: a directory with a file is not removed");
  fs::create_directories(d.P("nest/inner"));
  ExpectNil(d.in, row, "(acet-file-rmdir \"nest\")");
  d8test::Check(d.IsDir("nest/inner"), "LISP-0522: a directory with a folder is not removed");
  ExpectT(d.in, row, "(acet-file-rmdir \"nest/inner\")");
  d8test::Check(!d.Has("nest/inner") && d.IsDir("nest"), "LISP-0522: only the inner directory goes");
  ExpectT(d.in, row, "(acet-file-rmdir \"nest\")");
  d8test::Check(!d.Has("nest"), "LISP-0522: and then the now empty outer one");
  d.Put("plain.txt", "keep me");
  ExpectNil(d.in, row, "(acet-file-rmdir \"plain.txt\")");
  d8test::Check(d.Get("plain.txt") == "keep me", "LISP-0522: a regular file is not removed");
  fs::create_directories(d.P("abs"));
  ExpectT(d.in, row, "(acet-file-rmdir " + Q(d.P("abs").string()) + ")");
  d8test::Check(!d.Has("abs"), "LISP-0522: an absolute name works");
  ExpectErrorHas(d.in, row, "(acet-file-rmdir 5)", "bad argument type: stringp: 5 in acet-file-rmdir");
  ExpectErrorHas(d.in, row, "(acet-file-rmdir)", "too few arguments to acet-file-rmdir");
  ExpectErrorHas(d.in, row, "(acet-file-rmdir (list \"a\"))", "bad argument type: stringp: (\"a\") in acet-file-rmdir");   // the offending value is shown as it is written (quoted strings)
  ExpectErrorHas(d.in, row, "(acet-file-rmdir \"a\" \"b\")", "too many arguments to acet-file-rmdir");
  fs::create_directories(d.P("cwd_a"));
  fs::create_directories(d.P("cwd_b"));
  CheckNoDrawingDir(d, row, "(acet-file-rmdir \"cwd_a\")", [&] { return !d.Has("cwd_a"); }, "(acet-file-rmdir \"cwd_b\")", [&] { return !d.Has("cwd_b"); });
}

// D8-AUTOCAD-LISP-0520: "acet-file-move, which moves or renames a file or location and returns T on success." (the runtime also refuses to replace a name that
// is taken: nil, both stay as they were)
// Clauses: a rename in the same folder: the old name is gone, the new name holds the exact bytes (binary with NUL, a long file) and T is returned; a move
// into another existing directory keeps the bytes; a directory is moved with everything below it; a missing source gives nil and creates nothing; a taken
// destination name gives nil and both files keep their bytes; a destination in a missing folder gives nil and the source stays; non-string and wrong counts
// are refused.
// Oracle: bytes written and read back by the test with std::ofstream / std::ifstream; rename(2) semantics.
D8_EXTRA_TEST(Sq14ScriptLisp0520FileMove) {
  Dirs d("move");
  const char* row = "LISP-0520 acet-file-move";
  std::string big;
  for (int i = 0; i < 9000; ++i) big += static_cast<char>((i * 13) % 251);
  const std::string bin = std::string("\0\1abc\xFF\n\r", 8) + big;
  d.Put("a.txt", bin);
  ExpectT(d.in, row, "(acet-file-move \"a.txt\" \"b.txt\")");
  d8test::Check(!d.Has("a.txt"), "LISP-0520: the old name is gone");
  d8test::Check(d.Get("b.txt") == bin, "LISP-0520: the new name holds the exact bytes");
  fs::create_directories(d.P("sub"));
  ExpectT(d.in, row, "(acet-file-move \"b.txt\" \"sub/c.txt\")");
  d8test::Check(!d.Has("b.txt") && d.Get("sub/c.txt") == bin, "LISP-0520: moved into another directory");
  fs::create_directories(d.P("tree/deep"));
  d.Put("tree/deep/leaf.txt", "leaf");
  d.Put("tree/top.txt", "top");
  ExpectT(d.in, row, "(acet-file-move \"tree\" \"moved\")");
  d8test::Check(!d.Has("tree") && d.Get("moved/deep/leaf.txt") == "leaf" && d.Get("moved/top.txt") == "top", "LISP-0520: a directory moves with everything below it");
  // nothing to move
  ExpectNil(d.in, row, "(acet-file-move \"missing.txt\" \"nowhere.txt\")");
  d8test::Check(!d.Has("nowhere.txt"), "LISP-0520: a missing source creates nothing");
  // a taken destination
  d.Put("one.txt", "ONE");
  d.Put("two.txt", "TWO");
  ExpectNil(d.in, row, "(acet-file-move \"one.txt\" \"two.txt\")");
  d8test::Check(d.Get("one.txt") == "ONE" && d.Get("two.txt") == "TWO", "LISP-0520: a taken destination name: nothing changes");
  // a destination in a missing folder
  ExpectNil(d.in, row, "(acet-file-move \"one.txt\" \"nofolder/one.txt\")");
  d8test::Check(d.Get("one.txt") == "ONE" && !d.Has("nofolder"), "LISP-0520: the source stays when the destination folder is missing");
  // absolute names
  ExpectT(d.in, row, "(acet-file-move " + Q(d.P("one.txt").string()) + " " + Q(d.P("abs one.txt").string()) + ")");
  d8test::Check(d.Get("abs one.txt") == "ONE" && !d.Has("one.txt"), "LISP-0520: absolute names");
  ExpectError(d.in, row, "(acet-file-move \"a\")");
  ExpectError(d.in, row, "(acet-file-move)");
  ExpectError(d.in, row, "(acet-file-move 1 \"b\")");
  ExpectError(d.in, row, "(acet-file-move \"a\" 2)");
  ExpectError(d.in, row, "(acet-file-move \"a\" \"b\" \"c\")");
}

// A host with one integer system variable DBMOD (anything else is unknown).
using dino8::lisp::DxfItem;

struct DbmodHost {
  long long dbmod = 0;
  bool refuse = false;
  int sets = 0;
  DxfItem::K last_kind = DxfItem::K::Str;   // the kind and both numeric fields of the last value the runtime handed to setvar
  long long last_i = -1;
  double last_x = -1;
  void Attach(Interp& in) {
    in.host.getvar = [this](const std::string& name, dino8::lisp::DxfItem& out) {
      if (name != "DBMOD") return false;
      out.k = dino8::lisp::DxfItem::K::Int;
      out.i = dbmod;
      return true;
    };
    in.host.setvar = [this](const std::string& name, const dino8::lisp::DxfItem& v) -> std::string {
      if (name != "DBMOD") return "unknown";
      ++sets;
      last_kind = v.k;
      last_i = v.i;
      last_x = v.x;
      if (refuse) return "read-only";
      dbmod = v.i;
      return "";
    };
  }
};

// D8-AUTOCAD-LISP-0098 (narrowed to the interpreter given a host that reports DBMOD): "acad-push-dbmod saves the host's current DBMOD value on a stack and
// always returns T" (the part that makes a saved drawing stay unmodified is the separate row D8-AUTOCAD-SPLIT-7601).
// Clauses: the answer is T every time; each call adds one entry that holds the DBMOD value of that moment (read back through acad-pop-dbmod in last-in
// first-out order: 3 pushes at DBMOD 0, 4 and 6 are popped as 6, 4, 0); the call does not change DBMOD itself; with no host DBMOD (no host at all, or a
// host that does not know the variable) it still answers T and still stacks an entry; arguments are refused.
// Oracle: a stack gives back what was put on it, newest first; the three values are chosen by the test.
D8_EXTRA_TEST(Sq14ScriptLisp0098PushDbmod) {
  Interp in;
  DbmodHost h;
  h.Attach(in);
  const char* row = "LISP-0098 acad-push-dbmod";
  h.dbmod = 0;
  ExpectT(in, row, "(acad-push-dbmod)");
  h.dbmod = 4;
  ExpectT(in, row, "(acad-push-dbmod)");
  d8test::Check(h.dbmod == 4 && h.sets == 0, "LISP-0098: pushing does not change DBMOD");
  h.dbmod = 6;
  ExpectT(in, row, "(acad-push-dbmod)");
  h.dbmod = 99;
  ExpectT(in, row, "(acad-pop-dbmod)");
  d8test::Check(h.dbmod == 6, "LISP-0098: the newest entry holds the value at the third push (6)");
  ExpectT(in, row, "(acad-pop-dbmod)");
  d8test::Check(h.dbmod == 4, "LISP-0098: the second entry holds 4");
  ExpectT(in, row, "(acad-pop-dbmod)");
  d8test::Check(h.dbmod == 0, "LISP-0098: the first entry holds 0");
  ExpectNil(in, row, "(acad-pop-dbmod)");   // exactly three entries were stacked
  // the answer does not depend on the host
  Interp bare;
  ExpectT(bare, row, "(acad-push-dbmod)");
  ExpectT(bare, row, "(acad-push-dbmod)");
  ExpectError(bare, row, "(acad-push-dbmod 1)");
  ExpectError(bare, row, "(acad-push-dbmod nil)");
  Interp other;
  other.host.getvar = [](const std::string&, dino8::lisp::DxfItem&) { return false; };
  long long restored = -1;
  other.host.setvar = [&restored](const std::string& name, const dino8::lisp::DxfItem& v) -> std::string { restored = name == "DBMOD" ? v.i : -2; return ""; };
  ExpectT(other, row, "(acad-push-dbmod)");
  ExpectT(other, row, "(acad-pop-dbmod)");
  d8test::Check(restored == 0, "LISP-0098: a host that does not know DBMOD stacks the value 0 (restored as 0 under the name DBMOD)");
  // the stack of `bare` holds two entries (the refused call stacked none), but without a host variable nothing can be restored: the pop answers nil
  ExpectNil(bare, row, "(acad-pop-dbmod)");
}

// D8-AUTOCAD-LISP-0097 (narrowed to the interpreter given a host that reports and accepts DBMOD): "acad-pop-dbmod restores the DBMOD value saved by the latest
// acad-push-dbmod and returns T, or nil when the stack is empty" (also nil when the host refuses the restore; the drawing-level effect is the separate row
// D8-AUTOCAD-SPLIT-7601).
// Clauses: with an empty stack the answer is nil and DBMOD is not touched; after a push the pop answers T and sets DBMOD back to the saved value whatever it
// became meanwhile; pops follow last-in first-out (nested push 0, push 1, push 3 with changes in between); a second pop after one push answers nil and does
// not set anything; a pop restores the value of its own push even when the value is 0 and the current one is not; a host that refuses the restore gives nil;
// arguments are refused.
// Oracle: stack discipline (the pushed values 0, 1, 3 are chosen by the test); the host variable is a plain integer the test reads.
D8_EXTRA_TEST(Sq14ScriptLisp0097PopDbmod) {
  Interp in;
  DbmodHost h;
  h.Attach(in);
  const char* row = "LISP-0097 acad-pop-dbmod";
  h.dbmod = 7;
  ExpectNil(in, row, "(acad-pop-dbmod)");
  d8test::Check(h.dbmod == 7 && h.sets == 0, "LISP-0097: nothing to pop: DBMOD is untouched");
  h.dbmod = 0;
  Run(in, "(acad-push-dbmod)");
  h.dbmod = 5;   // the routine changes the drawing
  ExpectT(in, row, "(acad-pop-dbmod)");
  d8test::Check(h.dbmod == 0 && h.sets == 1, "LISP-0097: DBMOD is back to the saved 0 (one setting made)");
  d8test::Check(h.last_kind == DxfItem::K::Int && h.last_i == 0 && h.last_x == 0.0, "LISP-0097: the host receives the value as an integer (kind Int, integer and real fields 0)");
  ExpectNil(in, row, "(acad-pop-dbmod)");
  d8test::Check(h.sets == 1, "LISP-0097: the second pop sets nothing");
  // nesting
  h.dbmod = 0;
  Run(in, "(acad-push-dbmod)");
  h.dbmod = 1;
  Run(in, "(acad-push-dbmod)");
  h.dbmod = 3;
  Run(in, "(acad-push-dbmod)");
  h.dbmod = 8;
  ExpectT(in, row, "(acad-pop-dbmod)");
  d8test::Check(h.dbmod == 3, "LISP-0097: the innermost push is undone first (3)");
  d8test::Check(h.last_kind == DxfItem::K::Int && h.last_i == 3 && h.last_x == 3.0, "LISP-0097: the restored 3 reaches the host as an integer with both numeric fields 3");
  ExpectT(in, row, "(acad-pop-dbmod)");
  d8test::Check(h.dbmod == 1, "LISP-0097: then 1");
  ExpectT(in, row, "(acad-pop-dbmod)");
  d8test::Check(h.dbmod == 0, "LISP-0097: then 0");
  ExpectNil(in, row, "(acad-pop-dbmod)");
  // the value is a snapshot: a later change of the host variable between push and pop is overwritten, an unchanged one stays
  h.dbmod = 2;
  Run(in, "(acad-push-dbmod)");
  ExpectT(in, row, "(acad-pop-dbmod)");
  d8test::Check(h.dbmod == 2, "LISP-0097: pop without a change in between keeps 2");
  // a host that refuses the restore
  Run(in, "(acad-push-dbmod)");
  h.dbmod = 9;
  h.refuse = true;
  ExpectNil(in, row, "(acad-pop-dbmod)");
  d8test::Check(h.dbmod == 9, "LISP-0097: a refused restore leaves the variable as it was");
  // the function works through an expression too
  h.refuse = false;
  Run(in, "(acad-push-dbmod)");
  h.dbmod = 4;
  ExpectPrinted(in, row, "(if (acad-pop-dbmod) 'restored 'empty)", "RESTORED");
  ExpectPrinted(in, row, "(if (acad-pop-dbmod) 'restored 'empty)", "EMPTY");
  ExpectError(in, row, "(acad-pop-dbmod 1)");
  ExpectError(in, row, "(acad-pop-dbmod nil)");
}

// D8-AUTOCAD-LISP-0109 (narrowed: the use of the setting by expand is the separate row D8-AUTOCAD-SPLIT-7602): "alloc sets the node segment size to the
// given positive integer and returns the previous setting."
// Clauses: the answer is an integer (the earlier setting, positive); each call returns exactly the number the previous successful call set (100 then 200
// then 50 then 50 again give back, in order, the initial value, 100, 200, 50); a size below 1, a real, a string, nil and a list are refused and leave the
// setting unchanged (checked by the next call returning the last good value); wrong argument counts are refused.
// Oracle: the definition of "previous setting" as a chain; the sizes are chosen by the test.
D8_EXTRA_TEST(Sq14ScriptLisp0109Alloc) {
  Interp in;
  const char* row = "LISP-0109 alloc";
  const Outcome first = Run(in, "(alloc 100)");
  Report(!first.threw && first.v.t == Value::T::Int && first.v.i >= 1, row, "(alloc 100)", "a positive integer (the initial setting)", Show(first));
  ExpectInt(in, row, "(alloc 200)", 100);
  ExpectInt(in, row, "(alloc 50)", 200);
  ExpectInt(in, row, "(alloc 50)", 50);
  ExpectInt(in, row, "(alloc 1)", 50);
  ExpectInt(in, row, "(alloc 2147483647)", 1);
  ExpectError(in, row, "(alloc 0)");
  ExpectError(in, row, "(alloc -5)");
  ExpectError(in, row, "(alloc 7.5)");
  ExpectError(in, row, "(alloc \"8\")");
  ExpectError(in, row, "(alloc nil)");
  ExpectError(in, row, "(alloc '(8))");
  ExpectError(in, row, "(alloc)");
  ExpectError(in, row, "(alloc 1 2)");
  ExpectInt(in, row, "(alloc 64)", 2147483647);   // none of the refused calls changed the setting
  ExpectInt(in, row, "(alloc 9)", 64);
  // each interpreter has its own setting: a fresh one starts again from the initial value
  Interp other;
  const Outcome again = Run(other, "(alloc 3)");
  Report(!again.threw && again.v.t == Value::T::Int && again.v.i == first.v.i, row, "(alloc 3) on a new interpreter", "the same initial setting as the first call", Show(again));
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
