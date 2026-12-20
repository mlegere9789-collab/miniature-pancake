// SQ8 script squad, file functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary): open, close, write-line, read-char
// and the vl-file-* helpers. Each test is one Parity Register row. The files the functions touch are made and read back here with std::ofstream / std::ifstream /
// std::filesystem (an oracle independent of the interpreter), the expected sizes and contents are worked out in the comments, and a relative name must resolve
// against the default drawing directory (host.drawing_dir) and not against the process's current directory (which each test moves to another folder).
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq8_script_harness.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>

namespace {

using namespace sq8;
namespace fs = std::filesystem;

// A scratch folder with a drawing directory and a different current directory; both are removed (and the current directory restored) on exit.
struct Fixture {
  fs::path root, drawing, other, old_cwd;
  Interp in;
  std::vector<std::string> printed;
  explicit Fixture(const std::string& tag) {
    root = fs::temp_directory_path() / ("d8_sq8_script_" + tag + "_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::remove_all(root);
    drawing = root / "drawing";
    other = root / "elsewhere";
    fs::create_directories(drawing);
    fs::create_directories(other);
    old_cwd = fs::current_path();
    fs::current_path(other);
    const std::string d = drawing.string();
    in.host.drawing_dir = [d]() { return d; };
    in.host.print = [this](const std::string& line) { printed.push_back(line); };
  }
  ~Fixture() {
    std::error_code ec;
    fs::current_path(old_cwd, ec);
    fs::remove_all(root, ec);
  }
  fs::path D(const std::string& name) const { return drawing / name; }
};

void Put(const fs::path& p, const std::string& bytes) {
  std::ofstream f(p, std::ios::binary | std::ios::trunc);
  f << bytes;
}
std::string Get(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}
std::string Q(const std::string& s) { return "\"" + s + "\""; }   // a path as a Lisp string (the scratch paths hold no quote or backslash)

// D8-AUTOCAD-LISP-0328 (narrowed to: "vl-file-size returns a file's size in bytes, 0 for a directory or empty file, and nil when the file does not exist"):
// Oracle: the test writes the bytes itself, so the sizes are known: 10 bytes (with a NUL and a CR LF inside, so it is bytes and not text lines) -> 10, 1 byte -> 1, 4097 bytes
// (one more than a 4096-byte buffer) -> 4097, an empty file -> 0, a directory -> 0 (never its on-disk entry size), a missing name -> nil; an absolute name and a bare name in
// the drawing directory are the same file, and a bare name present only in the process's current directory is not found. Wrong types and counts are errors.
D8_EXTRA_TEST(Sq8ScriptLisp0328FileSize) {
  Fixture fx("size");
  const char* row = "LISP-0328 vl-file-size";
  Put(fx.D("ten.bin"), std::string("ab\0cd\r\nefg", 10));
  Put(fx.D("one.txt"), "x");
  Put(fx.D("big.bin"), std::string(4097, 'q'));
  Put(fx.D("empty.txt"), "");
  fs::create_directories(fx.D("sub"));
  Put(fx.other / "cwdonly.txt", "12345");
  ExpectInt(fx.in, row, "(vl-file-size \"ten.bin\")", 10);
  ExpectInt(fx.in, row, "(vl-file-size \"one.txt\")", 1);
  ExpectInt(fx.in, row, "(vl-file-size \"big.bin\")", 4097);
  ExpectInt(fx.in, row, "(vl-file-size " + Q(fx.D("ten.bin").string()) + ")", 10);
  ExpectInt(fx.in, row, "(vl-file-size \"empty.txt\")", 0);
  ExpectInt(fx.in, row, "(vl-file-size \"sub\")", 0);
  ExpectInt(fx.in, row, "(vl-file-size " + Q(fx.D("sub").string()) + ")", 0);
  ExpectNil(fx.in, row, "(vl-file-size \"missing.txt\")");
  ExpectNil(fx.in, row, "(vl-file-size \"cwdonly.txt\")");
  ExpectNil(fx.in, row, "(vl-file-size " + Q((fx.drawing / "nodir" / "x.txt").string()) + ")");
  ExpectError(fx.in, row, "(vl-file-size 5)");
  ExpectError(fx.in, row, "(vl-file-size nil)");
  ExpectError(fx.in, row, "(vl-file-size)");
  ExpectError(fx.in, row, "(vl-file-size \"a\" \"b\")");
}

// D8-AUTOCAD-LISP-0326: "vl-file-directory-p returns T when the given name refers to a directory (relative names resolve only in the default drawing directory) and nil otherwise."
// Oracle: the test makes the folders and files itself. "sub" (made in the drawing directory) is a directory, also with a trailing slash and as an absolute name; a regular file,
// a missing name and a path through a missing folder are not; "onlyhere" exists only as a folder of the process's current directory, so a bare name must not find it
// (negative control for the resolution rule). Wrong types and counts are errors.
D8_EXTRA_TEST(Sq8ScriptLisp0326FileDirectoryP) {
  Fixture fx("dirp");
  const char* row = "LISP-0326 vl-file-directory-p";
  fs::create_directories(fx.D("sub"));
  fs::create_directories(fx.other / "onlyhere");
  Put(fx.D("plain.txt"), "x");
  ExpectT(fx.in, row, "(vl-file-directory-p \"sub\")");
  ExpectT(fx.in, row, "(vl-file-directory-p \"sub/\")");
  ExpectT(fx.in, row, "(vl-file-directory-p " + Q(fx.D("sub").string()) + ")");
  ExpectT(fx.in, row, "(vl-file-directory-p " + Q(fx.drawing.string()) + ")");
  ExpectNil(fx.in, row, "(vl-file-directory-p \"plain.txt\")");
  ExpectNil(fx.in, row, "(vl-file-directory-p " + Q(fx.D("plain.txt").string()) + ")");
  ExpectNil(fx.in, row, "(vl-file-directory-p \"nothing\")");
  ExpectNil(fx.in, row, "(vl-file-directory-p \"sub/deeper\")");
  ExpectNil(fx.in, row, "(vl-file-directory-p \"onlyhere\")");
  ExpectT(fx.in, row, "(vl-file-directory-p " + Q((fx.other / "onlyhere").string()) + ")");
  ExpectError(fx.in, row, "(vl-file-directory-p 5)");
  ExpectError(fx.in, row, "(vl-file-directory-p)");
  ExpectError(fx.in, row, "(vl-file-directory-p \"a\" \"b\")");
}

// D8-AUTOCAD-LISP-0325: "vl-file-delete deletes the named file (relative names resolve in the default drawing directory, Unicode names supported) and returns T on success or nil on failure."
// (Narrowed: the dependence of Unicode names on the LISPSYS setting is a separate row.)
// Oracle: the test makes the files and checks with std::filesystem: after (vl-file-delete "gone.txt") the file is absent, the neighbour file is untouched, a second call gives nil,
// a missing name gives nil, a directory is not deleted (nil, still there), a file named with the UTF-8 text "caf<e-acute>.txt" is deleted, an absolute name works, and a bare
// name that exists only in the process's current directory is neither found nor deleted. Wrong types and counts are errors.
D8_EXTRA_TEST(Sq8ScriptLisp0325FileDelete) {
  Fixture fx("del");
  const char* row = "LISP-0325 vl-file-delete";
  const std::string uni = "caf\xC3\xA9.txt";
  Put(fx.D("gone.txt"), "x");
  Put(fx.D("keep.txt"), "y");
  Put(fx.D(uni), "z");
  Put(fx.D("abs.txt"), "w");
  Put(fx.other / "cwdonly.txt", "c");
  fs::create_directories(fx.D("sub"));
  ExpectT(fx.in, row, "(vl-file-delete \"gone.txt\")");
  d8test::Check(!fs::exists(fx.D("gone.txt")) && fs::exists(fx.D("keep.txt")) && Get(fx.D("keep.txt")) == "y", "LISP-0325: the named file is gone and its neighbour is untouched");
  ExpectNil(fx.in, row, "(vl-file-delete \"gone.txt\")");
  ExpectNil(fx.in, row, "(vl-file-delete \"never-there.txt\")");
  ExpectNil(fx.in, row, "(vl-file-delete \"sub\")");
  d8test::Check(fs::is_directory(fx.D("sub")), "LISP-0325: a directory is not deleted");
  ExpectT(fx.in, row, "(vl-file-delete \"" + uni + "\")");
  d8test::Check(!fs::exists(fx.D(uni)), "LISP-0325: a file with a non-ASCII name is deleted");
  ExpectT(fx.in, row, "(vl-file-delete " + Q(fx.D("abs.txt").string()) + ")");
  d8test::Check(!fs::exists(fx.D("abs.txt")), "LISP-0325: an absolute name is deleted");
  ExpectNil(fx.in, row, "(vl-file-delete \"cwdonly.txt\")");
  d8test::Check(fs::exists(fx.other / "cwdonly.txt"), "LISP-0325: a bare name is not taken from the current directory");
  ExpectError(fx.in, row, "(vl-file-delete 5)");
  ExpectError(fx.in, row, "(vl-file-delete)");
  ExpectError(fx.in, row, "(vl-file-delete \"a\" \"b\")");
}

// D8-AUTOCAD-LISP-0327: "vl-file-rename renames a file (relative names resolve in the default drawing directory), returns T on success and nil on failure, and fails when the
// target name already exists."
// Oracle: the test makes the files and checks with std::filesystem: after (vl-file-rename "a.txt" "b.txt") a.txt is absent and b.txt holds a.txt's bytes; renaming onto an existing
// name gives nil with both files unchanged (a file renamed to its own name is also refused, the name exists); a missing source gives nil and creates nothing; a target in a missing
// folder gives nil and the source stays; absolute names work; a bare source that exists only in the current directory is not found. Wrong types and counts are errors.
D8_EXTRA_TEST(Sq8ScriptLisp0327FileRename) {
  Fixture fx("ren");
  const char* row = "LISP-0327 vl-file-rename";
  Put(fx.D("a.txt"), "AAA");
  Put(fx.D("c.txt"), "CCC");
  Put(fx.D("d.txt"), "DDD");
  Put(fx.other / "cwdonly.txt", "c");
  ExpectT(fx.in, row, "(vl-file-rename \"a.txt\" \"b.txt\")");
  d8test::Check(!fs::exists(fx.D("a.txt")) && fs::exists(fx.D("b.txt")) && Get(fx.D("b.txt")) == "AAA", "LISP-0327: the old name is gone and the new name holds the content");
  ExpectNil(fx.in, row, "(vl-file-rename \"c.txt\" \"b.txt\")");
  d8test::Check(Get(fx.D("c.txt")) == "CCC" && Get(fx.D("b.txt")) == "AAA", "LISP-0327: renaming onto an existing name changes neither file");
  ExpectNil(fx.in, row, "(vl-file-rename \"c.txt\" \"c.txt\")");
  d8test::Check(Get(fx.D("c.txt")) == "CCC", "LISP-0327: renaming a file to its own name is refused and changes nothing");
  ExpectNil(fx.in, row, "(vl-file-rename \"nothere.txt\" \"x.txt\")");
  d8test::Check(!fs::exists(fx.D("x.txt")), "LISP-0327: a missing source creates nothing");
  ExpectNil(fx.in, row, "(vl-file-rename \"c.txt\" \"nodir/c2.txt\")");
  d8test::Check(Get(fx.D("c.txt")) == "CCC", "LISP-0327: a target in a missing folder fails and the source stays");
  ExpectT(fx.in, row, "(vl-file-rename " + Q(fx.D("d.txt").string()) + " " + Q(fx.D("e.txt").string()) + ")");
  d8test::Check(!fs::exists(fx.D("d.txt")) && Get(fx.D("e.txt")) == "DDD", "LISP-0327: absolute names work");
  ExpectNil(fx.in, row, "(vl-file-rename \"cwdonly.txt\" \"z.txt\")");
  d8test::Check(fs::exists(fx.other / "cwdonly.txt") && !fs::exists(fx.D("z.txt")) && !fs::exists(fx.other / "z.txt"), "LISP-0327: a bare name is not taken from the current directory");
  ExpectError(fx.in, row, "(vl-file-rename 1 \"b\")");
  ExpectError(fx.in, row, "(vl-file-rename \"a\" 2)");
  ExpectError(fx.in, row, "(vl-file-rename \"a\")");
}

// D8-AUTOCAD-LISP-0324: "vl-file-copy copies a source file to a destination (relative names resolve against the default drawing directory) or appends to it when the third argument
// is non-nil, returning a number on success and nil when the source is unreadable or a directory, the destination exists without append, or it cannot be opened."
// (Narrowed: "unreadable" is tested as "missing"; a permission-denied source is a separate row.)
// Oracle: the test makes the files and compares bytes with std::ifstream. Copy a.bin (5000 bytes with NUL, CR LF and every byte value in a fixed pattern) to b.bin: a number is returned
// and b.bin equals a.bin byte for byte, a.bin is unchanged. Copying again without append gives nil and b.bin is unchanged; with the third argument nil explicitly the same. With T the
// source bytes are added after the existing ones: b.bin = a.bin + c.bin (c.bin "BETA"). Appending to a name that does not exist creates it with the source bytes. A missing source, a
// directory as the source, and a destination in a missing folder give nil. An empty source copies (a number, empty destination). Wrong types and counts are errors.
D8_EXTRA_TEST(Sq8ScriptLisp0324FileCopy) {
  Fixture fx("copy");
  const char* row = "LISP-0324 vl-file-copy";
  std::string pattern;
  for (int i = 0; i < 5000; ++i) pattern += static_cast<char>((i * 7 + 3) % 256);
  Put(fx.D("a.bin"), pattern);
  Put(fx.D("c.bin"), "BETA");
  Put(fx.D("empty.bin"), "");
  fs::create_directories(fx.D("sub"));
  ExpectT(fx.in, row, "(numberp (vl-file-copy \"a.bin\" \"b.bin\"))");
  d8test::Check(Get(fx.D("b.bin")) == pattern && Get(fx.D("a.bin")) == pattern, "LISP-0324: the copy has the same 5000 bytes and the source is unchanged");
  ExpectNil(fx.in, row, "(vl-file-copy \"c.bin\" \"b.bin\")");
  ExpectNil(fx.in, row, "(vl-file-copy \"c.bin\" \"b.bin\" nil)");
  d8test::Check(Get(fx.D("b.bin")) == pattern, "LISP-0324: a destination that exists is not changed without append");
  ExpectT(fx.in, row, "(numberp (vl-file-copy \"c.bin\" \"b.bin\" T))");
  d8test::Check(Get(fx.D("b.bin")) == pattern + "BETA" && Get(fx.D("c.bin")) == "BETA", "LISP-0324: with append the source bytes follow the existing ones");
  ExpectT(fx.in, row, "(numberp (vl-file-copy \"c.bin\" \"new.bin\" T))");
  d8test::Check(Get(fx.D("new.bin")) == "BETA", "LISP-0324: appending to a name that does not exist creates it");
  ExpectNil(fx.in, row, "(vl-file-copy \"missing.bin\" \"m.bin\")");
  d8test::Check(!fs::exists(fx.D("m.bin")), "LISP-0324: a missing source creates no destination");
  ExpectNil(fx.in, row, "(vl-file-copy \"sub\" \"s.bin\")");
  d8test::Check(!fs::exists(fx.D("s.bin")), "LISP-0324: a directory as the source creates no destination");
  ExpectNil(fx.in, row, "(vl-file-copy \"a.bin\" \"nodir/x.bin\")");
  ExpectT(fx.in, row, "(numberp (vl-file-copy \"empty.bin\" \"e2.bin\"))");
  d8test::Check(fs::exists(fx.D("e2.bin")) && Get(fx.D("e2.bin")).empty(), "LISP-0324: an empty source copies to an empty file");
  ExpectT(fx.in, row, "(numberp (vl-file-copy " + Q(fx.D("c.bin").string()) + " " + Q(fx.D("abs.bin").string()) + "))");
  d8test::Check(Get(fx.D("abs.bin")) == "BETA", "LISP-0324: absolute names work");
  Put(fx.other / "cwdonly.bin", "zz");
  ExpectNil(fx.in, row, "(vl-file-copy \"cwdonly.bin\" \"q.bin\")");
  d8test::Check(!fs::exists(fx.D("q.bin")) && !fs::exists(fx.other / "q.bin"), "LISP-0324: a bare name is not taken from the current directory");
  ExpectError(fx.in, row, "(vl-file-copy 1 \"b\")");
  ExpectError(fx.in, row, "(vl-file-copy \"a\" 2)");
  ExpectError(fx.in, row, "(vl-file-copy \"a\")");
}

// D8-AUTOCAD-LISP-0247: "open filename mode [encoding] opens a file for reading, writing (create or overwrite, flushed on close) or appending, with a case-insensitive mode letter and
// optional utf8 or utf8-bom encoding, resolving bare names against the default drawing directory and returning a file descriptor, or nil if a file opened for reading does not exist."
// Oracle: the test makes and reads the files itself. "r" of a missing file is nil; "w" returns a descriptor (type FILE) and the file exists at once; "W" and "A" and "R" work as the lower
// case letters; "w" on a file holding "old content" leaves it empty and a written line "x" reads back as "x\n"; "a" on a file holding "abc" adds after it ("abc" + "def\n") and creates
// a missing file; "r" reads the first character (65 for "A"); "utf8-bom" for writing puts the three bytes EF BB BF before the text, "utf8" does not, appending with "utf8-bom" to a file that
// already has content does not add a second mark, reading with "utf8-bom" skips a leading mark (the first character is 65, not 65279); two opens are two different descriptors; a bare name
// is created in the drawing directory and not in the current directory. A mode other than r, w, a, and non-string arguments are errors.
D8_EXTRA_TEST(Sq8ScriptLisp0247Open) {
  Fixture fx("open");
  const char* row = "LISP-0247 open";
  Put(fx.D("old.txt"), "old content");
  Put(fx.D("abc.txt"), "abc");
  Put(fx.D("bom.txt"), "\xEF\xBB\xBF" "A\n");
  Put(fx.D("a.txt"), "A\n");
  ExpectNil(fx.in, row, "(open \"nosuch.fil\" \"r\")");
  ExpectNil(fx.in, row, "(open \"NOSUCH.FIL\" \"R\")");
  ExpectNil(fx.in, row, "(open \"nosuch.fil\" \"r\" \"utf8\")");
  d8test::Check(!fs::exists(fx.D("nosuch.fil")), "LISP-0247: opening a missing file for reading does not create it");
  ExpectPrinted(fx.in, row, "(type (setq f1 (open \"new.tst\" \"w\")))", "FILE");
  d8test::Check(fs::exists(fx.D("new.tst")) && !fs::exists(fx.other / "new.tst"), "LISP-0247: a bare name is created in the drawing directory, not the current directory");
  ExpectNil(fx.in, row, "(close f1)");
  ExpectPrinted(fx.in, row, "(type (setq f2 (open \"upper.tst\" \"W\")))", "FILE");
  ExpectPrinted(fx.in, row, "(write-line \"x\" f2)", "\"x\"");
  ExpectNil(fx.in, row, "(close f2)");
  d8test::Check(Get(fx.D("upper.tst")) == "x\n", "LISP-0247: mode W writes like w");
  ExpectPrinted(fx.in, row, "(type (setq f3 (open \"old.txt\" \"w\")))", "FILE");
  ExpectNil(fx.in, row, "(close f3)");
  d8test::Check(fs::exists(fx.D("old.txt")) && Get(fx.D("old.txt")).empty(), "LISP-0247: writing replaces the old content");
  ExpectPrinted(fx.in, row, "(type (setq f4 (open \"abc.txt\" \"a\")))", "FILE");
  ExpectPrinted(fx.in, row, "(write-line \"def\" f4)", "\"def\"");
  ExpectNil(fx.in, row, "(close f4)");
  d8test::Check(Get(fx.D("abc.txt")) == "abcdef\n", "LISP-0247: appending positions at the end of the existing content");
  ExpectPrinted(fx.in, row, "(type (setq f5 (open \"fresh.txt\" \"A\")))", "FILE");
  ExpectNil(fx.in, row, "(close f5)");
  d8test::Check(fs::exists(fx.D("fresh.txt")) && Get(fx.D("fresh.txt")).empty(), "LISP-0247: appending to a missing file creates it");
  ExpectPrinted(fx.in, row, "(type (setq f6 (open \"a.txt\" \"R\")))", "FILE");
  ExpectInt(fx.in, row, "(read-char f6)", 65);
  ExpectNil(fx.in, row, "(close f6)");
  ExpectPrinted(fx.in, row, "(type (setq f7 (open \"bomw.txt\" \"w\" \"utf8-bom\")))", "FILE");
  ExpectPrinted(fx.in, row, "(write-line \"x\" f7)", "\"x\"");
  ExpectNil(fx.in, row, "(close f7)");
  d8test::Check(Get(fx.D("bomw.txt")) == std::string("\xEF\xBB\xBF") + "x\n", "LISP-0247: utf8-bom puts the byte order mark before the text");
  ExpectPrinted(fx.in, row, "(type (setq f8 (open \"plainw.txt\" \"w\" \"utf8\")))", "FILE");
  ExpectPrinted(fx.in, row, "(write-line \"x\" f8)", "\"x\"");
  ExpectNil(fx.in, row, "(close f8)");
  d8test::Check(Get(fx.D("plainw.txt")) == "x\n", "LISP-0247: utf8 writes no byte order mark");
  ExpectPrinted(fx.in, row, "(type (setq f9 (open \"abc.txt\" \"a\" \"utf8-bom\")))", "FILE");
  ExpectNil(fx.in, row, "(close f9)");
  d8test::Check(Get(fx.D("abc.txt")) == "abcdef\n", "LISP-0247: appending with utf8-bom to a file with content adds no second mark");
  ExpectPrinted(fx.in, row, "(type (setq f10 (open \"bom.txt\" \"r\" \"utf8-bom\")))", "FILE");
  ExpectInt(fx.in, row, "(read-char f10)", 65);
  ExpectNil(fx.in, row, "(close f10)");
  Run(fx.in, "(setq g1 (open \"g1.txt\" \"w\") g2 (open \"g2.txt\" \"w\"))");
  ExpectNil(fx.in, row, "(eq g1 g2)");
  Run(fx.in, "(write-line \"one\" g1) (write-line \"two\" g2) (close g1) (close g2)");
  d8test::Check(Get(fx.D("g1.txt")) == "one\n" && Get(fx.D("g2.txt")) == "two\n", "LISP-0247: two open files are two different descriptors");
  ExpectError(fx.in, row, "(open \"x.txt\" \"x\")");
  ExpectError(fx.in, row, "(open \"x.txt\" \"rw\")");
  ExpectError(fx.in, row, "(open \"x.txt\" 1)");
  ExpectError(fx.in, row, "(open 1 \"r\")");
  ExpectError(fx.in, row, "(open \"x.txt\")");
}

// D8-AUTOCAD-LISP-0135: "(close file-desc) flushes and closes a file opened with open, returning nil for a valid descriptor and raising an error otherwise, after which the descriptor
// is no longer usable."
// Oracle: after (close f) on a file written with 100 lines of 99 characters (100 bytes each with the newline) the file on disk is exactly those 10000 bytes; the call returns nil for
// write, append and read descriptors; afterwards writing or reading through the old descriptor and closing it again are errors; closing one descriptor leaves another file's descriptor
// working; a number, a string, nil, a missing argument, an extra argument are errors.
D8_EXTRA_TEST(Sq8ScriptLisp0135Close) {
  Fixture fx("close");
  const char* row = "LISP-0135 close";
  Put(fx.D("in.txt"), "A\n");
  Run(fx.in, "(setq w (open \"w.txt\" \"w\") r (open \"in.txt\" \"r\") a (open \"ap.txt\" \"a\") other (open \"other.txt\" \"w\"))");
  const std::string line99(99, 'k');
  Run(fx.in, "(setq i 0) (while (< i 100) (write-line \"" + line99 + "\" w) (setq i (1+ i)))");
  ExpectNil(fx.in, row, "(close w)");
  d8test::Check(fs::exists(fx.D("w.txt")) && fs::file_size(fx.D("w.txt")) == 10000 && Get(fx.D("w.txt")).substr(0, 100) == line99 + "\n", "LISP-0135: after close the 100 written lines (10000 bytes) are on disk");
  ExpectNil(fx.in, row, "(close r)");
  ExpectNil(fx.in, row, "(close a)");
  ExpectError(fx.in, row, "(write-line \"late\" w)");
  ExpectError(fx.in, row, "(read-char r)");
  ExpectError(fx.in, row, "(close w)");
  ExpectError(fx.in, row, "(close r)");
  d8test::Check(fs::file_size(fx.D("w.txt")) == 10000, "LISP-0135: a refused write to a closed descriptor changes nothing");
  ExpectPrinted(fx.in, row, "(write-line \"still\" other)", "\"still\"");
  ExpectNil(fx.in, row, "(close other)");
  d8test::Check(Get(fx.D("other.txt")) == "still\n", "LISP-0135: closing one descriptor leaves the others working");
  ExpectError(fx.in, row, "(close 5)");
  ExpectError(fx.in, row, "(close \"w.txt\")");
  ExpectError(fx.in, row, "(close nil)");
  ExpectError(fx.in, row, "(close)");
  Run(fx.in, "(setq z (open \"z.txt\" \"w\"))");
  ExpectError(fx.in, row, "(close z z)");
  ExpectNil(fx.in, row, "(close z)");
}

// D8-AUTOCAD-LISP-0377 (narrowed: file output, the screen text and the returned string; how the returned string is echoed quoted at the command line is a separate row):
// "write-line writes a string followed by a newline to the screen or an open file and returns the string."
// Oracle: after writing "hello" to an open file and closing it the file holds exactly "hello\n" (6 bytes), the call returns the string "hello"; a second call appends "world\n" after it;
// the empty string writes just "\n"; a string with an escaped newline writes both lines; non-ASCII text is written as its UTF-8 bytes. With no file the text goes to the screen
// output as one line "hello" (the host's print callback receives "hello"). A number, nil, a closed descriptor, a number in place of the descriptor, no argument and three arguments are errors.
D8_EXTRA_TEST(Sq8ScriptLisp0377WriteLine) {
  Fixture fx("wl");
  const char* row = "LISP-0377 write-line";
  Run(fx.in, "(setq f (open \"out.txt\" \"w\"))");
  ExpectStr(fx.in, row, "(write-line \"hello\" f)", "hello");
  ExpectStr(fx.in, row, "(write-line \"world\" f)", "world");
  ExpectStr(fx.in, row, "(write-line \"\" f)", "");
  ExpectStr(fx.in, row, "(write-line \"p\\nq\" f)", "p\nq");
  ExpectStr(fx.in, row, "(write-line \"caf\xC3\xA9 \xE2\x82\xAC\" f)", "caf\xC3\xA9 \xE2\x82\xAC");
  Run(fx.in, "(close f)");
  d8test::Check(Get(fx.D("out.txt")) == "hello\nworld\n\np\nq\ncaf\xC3\xA9 \xE2\x82\xAC\n", "LISP-0377: the file holds each string followed by a newline, in order, unquoted");
  d8test::Check(fx.printed.empty(), "LISP-0377: writing to a file prints nothing on the screen");
  ExpectStr(fx.in, row, "(write-line \"hello\")", "hello");
  d8test::Check(fx.printed.size() == 1 && fx.printed[0] == "hello", "LISP-0377: without a file the text goes to the screen as one line");
  ExpectError(fx.in, row, "(write-line 5 f)");
  ExpectError(fx.in, row, "(write-line 5)");
  ExpectError(fx.in, row, "(write-line nil)");
  ExpectError(fx.in, row, "(write-line \"late\" f)");
  ExpectError(fx.in, row, "(write-line \"x\" 5)");
  ExpectError(fx.in, row, "(write-line)");
  Run(fx.in, "(setq g (open \"g.txt\" \"w\"))");
  ExpectError(fx.in, row, "(write-line \"x\" g g)");
  d8test::Check(Get(fx.D("out.txt")).size() == 6 + 6 + 1 + 4 + 10, "LISP-0377: the refused calls wrote nothing to the first file");
}

// D8-AUTOCAD-LISP-0258 (narrowed to the open-file form; the keyboard-buffer form is a separate row): "read-char returns the character code of the next character from an open file
// descriptor, yielding code 10 for an end of line."
// Oracle: the test writes the bytes and the expected sequence follows from the text. "A\n" gives 65, 10 and then nil (and nil again); "A\r\nB" gives 65, 10 (CR LF is one end of
// line), 66, nil; "ab\ncd" gives 97, 98, 10, 99, 100, nil; an empty file gives nil at once; "Z" without a newline gives 90 then nil. UTF-8 text gives the Unicode code: the euro sign
// 8364, e-acute 233, and "a<euro>b" gives 97, 8364, 98; the four-byte U+10000 gives 65536; a CR that is not followed by LF is the character 13 ("A\rB" gives 65, 13, 66, nil). A number, a closed descriptor, no argument and two arguments are errors.
D8_EXTRA_TEST(Sq8ScriptLisp0258ReadChar) {
  Fixture fx("rc");
  const char* row = "LISP-0258 read-char";
  Put(fx.D("a.txt"), "A\n");
  Put(fx.D("crlf.txt"), "A\r\nB");
  Put(fx.D("two.txt"), "ab\ncd");
  Put(fx.D("empty.txt"), "");
  Put(fx.D("z.txt"), "Z");
  Put(fx.D("uni.txt"), "a\xE2\x82\xAC" "b\xC3\xA9");
  Put(fx.D("cr.txt"), "A\rB");
  Put(fx.D("astral.txt"), "\xF0\x90\x80\x80" "z");
  Run(fx.in, "(setq f (open \"a.txt\" \"r\"))");
  ExpectInt(fx.in, row, "(read-char f)", 65);
  ExpectInt(fx.in, row, "(read-char f)", 10);
  ExpectNil(fx.in, row, "(read-char f)");
  ExpectNil(fx.in, row, "(read-char f)");
  Run(fx.in, "(close f) (setq f (open \"crlf.txt\" \"r\"))");
  ExpectPrinted(fx.in, row, "(list (read-char f) (read-char f) (read-char f) (read-char f))", "(65 10 66 nil)");
  Run(fx.in, "(close f) (setq f (open \"two.txt\" \"r\"))");
  ExpectPrinted(fx.in, row, "(list (read-char f) (read-char f) (read-char f) (read-char f) (read-char f) (read-char f))", "(97 98 10 99 100 nil)");
  Run(fx.in, "(close f) (setq f (open \"empty.txt\" \"r\"))");
  ExpectNil(fx.in, row, "(read-char f)");
  Run(fx.in, "(close f) (setq f (open \"z.txt\" \"r\"))");
  ExpectPrinted(fx.in, row, "(list (read-char f) (read-char f))", "(90 nil)");
  Run(fx.in, "(close f) (setq f (open \"uni.txt\" \"r\"))");
  ExpectPrinted(fx.in, row, "(list (read-char f) (read-char f) (read-char f) (read-char f) (read-char f))", "(97 8364 98 233 nil)");
  Run(fx.in, "(close f) (setq f (open \"cr.txt\" \"r\"))");
  ExpectPrinted(fx.in, row, "(list (read-char f) (read-char f) (read-char f) (read-char f))", "(65 13 66 nil)");
  Run(fx.in, "(close f) (setq f (open \"astral.txt\" \"r\"))");
  ExpectPrinted(fx.in, row, "(list (read-char f) (read-char f) (read-char f))", "(65536 122 nil)");
  Run(fx.in, "(close f)");
  ExpectError(fx.in, row, "(read-char f)");
  ExpectError(fx.in, row, "(read-char 5)");
  ExpectError(fx.in, row, "(read-char nil)");
  ExpectError(fx.in, row, "(read-char)");
  Run(fx.in, "(setq g (open \"a.txt\" \"r\"))");
  ExpectError(fx.in, row, "(read-char g g)");
  Run(fx.in, "(close g)");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
