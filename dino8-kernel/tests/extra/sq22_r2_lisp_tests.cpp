// SQ22 r2: extra assertions for AutoLISP-style file functions (dino8-app/src/script/Lisp.cpp, compiled into this binary). Expected values are worked out in the comments
// from the language definition and from independent std::filesystem / std::ifstream facts, never from a run of the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq8_script_harness.h"

#include <chrono>
#include <filesystem>
#include <fstream>

namespace {

using namespace sq8;
namespace fs = std::filesystem;

struct Fix22 {
  fs::path root, drawing, old_cwd;
  Interp in;
  explicit Fix22(const std::string& tag) {
    root = fs::temp_directory_path() / ("d8_sq22r2_lisp_" + tag + "_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::remove_all(root);
    drawing = root / "drawing";
    fs::create_directories(drawing);
    fs::create_directories(root / "elsewhere");
    old_cwd = fs::current_path();
    fs::current_path(root / "elsewhere");
    const std::string d = drawing.string();
    in.host.drawing_dir = [d]() { return d; };
  }
  ~Fix22() {
    std::error_code ec;
    fs::permissions(drawing / "locked.bin", fs::perms::owner_all, ec);
    fs::current_path(old_cwd, ec);
    fs::remove_all(root, ec);
  }
};

}  // namespace

// D8-AUTOCAD-LISP-0328 (a file that is there but cannot be read). Statement: vl-file-size returns a file's size in bytes, 0 for a directory or empty file, and nil when the
// file does not exist. Oracle: a 7 byte file whose permissions are removed is "there" but may not be openable; whether the process can open it is asked from std::ifstream
// (independent of the interpreter): when it opens, the size is 7; when it does not, the function reports nil (the size of a file that cannot be read is not given). The same
// file made readable again reports 7 in both cases, so the expectation is never vacuous.
D8_EXTRA_TEST(Sq22R2FileSizeOfAFileThatCannotBeOpenedIsNilAndOfAReadableOneIsItsLength) {
  Fix22 fx("size");
  const char* row = "LISP-0328 vl-file-size (unreadable)";
  const fs::path p = fx.drawing / "locked.bin";
  {
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    f << "1234567";
  }
  std::error_code ec;
  fs::permissions(p, fs::perms::none, ec);
  bool openable;
  {
    std::ifstream probe(p, std::ios::binary);
    openable = probe.good();
  }
  if (openable)
    ExpectInt(fx.in, row, "(vl-file-size \"locked.bin\")", 7);
  else
    ExpectNil(fx.in, row, "(vl-file-size \"locked.bin\")");
  fs::permissions(p, fs::perms::owner_read | fs::perms::owner_write, ec);
  ExpectInt(fx.in, row, "(vl-file-size \"locked.bin\")", 7);
}

// D8-AUTOCAD-LISP-0327 (arity). Statement: vl-file-rename renames a file and returns T on success, nil on failure, and fails when the target name already exists. Oracle: the function takes
// exactly the old and the new name; a call with a third argument (or none) is an error and must not rename anything (a.txt stays, the new name is not created).
D8_EXTRA_TEST(Sq22R2FileRenameTakesExactlyTwoArgumentsAndTouchesNothingOtherwise) {
  Fix22 fx("ren");
  const char* row = "LISP-0327 vl-file-rename (arity)";
  {
    std::ofstream f(fx.drawing / "a.txt", std::ios::binary);
    f << "AAA";
  }
  ExpectError(fx.in, row, "(vl-file-rename \"a.txt\" \"b.txt\" \"c.txt\")");
  ExpectError(fx.in, row, "(vl-file-rename)");
  d8test::Check(fs::exists(fx.drawing / "a.txt") && !fs::exists(fx.drawing / "b.txt") && !fs::exists(fx.drawing / "c.txt"), "LISP-0327: a call with the wrong number of arguments renames nothing");
  ExpectT(fx.in, row, "(vl-file-rename \"a.txt\" \"b.txt\")");
  d8test::Check(!fs::exists(fx.drawing / "a.txt") && fs::exists(fx.drawing / "b.txt"), "LISP-0327: the two-argument call renames");
}

// Argument counts of the file and string functions of the AutoLISP-style runtime (rows D8-AUTOCAD-LISP-0135, 0247, 0258, 0259, 0324, 0325, 0326, 0327, 0328, 0343, 0344, 0356,
// 0358, 0360, 0361, 0362, 0363, 0365, 0376, 0377). Oracle: the signatures of the functions as the rows state them: (close fd) 1; (open name mode [encoding]) 2 to 3; (read-char fd) 1 and
// (read-line fd) 1 (the statements read from an open descriptor); (write-char code [fd]) 1 to 2; (write-line string [fd]) 1 to 2; (vl-file-copy from to [append]) 2 to 3;
// (vl-file-delete name), (vl-file-directory-p name), (vl-file-size name) 1; (vl-file-rename old new) 2; (vl-princ-to-string x), (vl-prin1-to-string x), (vl-string->list s) 1;
// (vl-string-left-trim set s), (vl-string-right-trim set s), (vl-string-trim set s) 2; (vl-string-search pattern s [start]) 2 to 3; (vl-string-subst new pattern s [start]) 3 to 4;
// (vl-string-position code s [start [from-end]]) 2 to 4. One argument fewer than the minimum is the error "too few arguments", one more than the maximum "too many arguments"
// (the usual AutoLISP wording), and neither call has an effect.
D8_EXTRA_TEST(Sq22R2FileAndStringFunctionsRefuseOneArgumentTooFewAndOneTooMany) {
  Fix22 fx("arity");
  struct Sig { const char* name; int lo, hi; };
  const Sig sigs[] = {{"close", 1, 1}, {"open", 2, 3}, {"read-char", 1, 1}, {"read-line", 1, 1}, {"write-char", 1, 2}, {"write-line", 1, 2}, {"vl-file-copy", 2, 3}, {"vl-file-delete", 1, 1},
                      {"vl-file-directory-p", 1, 1}, {"vl-file-rename", 2, 2}, {"vl-file-size", 1, 1}, {"vl-princ-to-string", 1, 1}, {"vl-prin1-to-string", 1, 1}, {"vl-string->list", 1, 1},
                      {"vl-string-left-trim", 2, 2}, {"vl-string-right-trim", 2, 2}, {"vl-string-trim", 2, 2}, {"vl-string-search", 2, 3}, {"vl-string-subst", 3, 4}, {"vl-string-position", 2, 4}};
  for (const Sig& sg : sigs) {
    for (int count : {sg.lo - 1, sg.hi + 1}) {
      if (count < 0) continue;
      std::string call = std::string("(") + sg.name;
      for (int k = 0; k < count; ++k) call += " \"x\"";
      call += ")";
      const Outcome o = Run(fx.in, call);
      const char* want = count < sg.lo ? "too few arguments" : "too many arguments";
      d8test::Check(o.threw && o.what.find(want) != std::string::npos, (std::string("LISP arity: ") + call + " is the error '" + want + "' [got " + Show(o) + "]").c_str());
    }
  }
  d8test::Check(fs::is_empty(fx.drawing), "LISP arity: the refused calls created no file");
}

// D8-AUTOCAD-LISP-0247 (types of the mode and the encoding). Statement: (open filename mode [encoding]) with the mode letter and the optional encoding utf8 or utf8-bom. Oracle: the mode
// and the encoding are strings; a number in their place is the usual AutoLISP "bad argument type: stringp" error (not a complaint about the value of a mode), and nothing is created.
D8_EXTRA_TEST(Sq22R2OpenRefusesAModeOrEncodingThatIsNotAStringWithTheTypeError) {
  Fix22 fx("opentype");
  const Outcome m = Run(fx.in, "(open \"t.txt\" 5)");
  d8test::Check(m.threw && m.what.find("bad argument type: stringp") != std::string::npos, ("LISP-0247: (open \"t.txt\" 5) is the type error for the mode [got " + Show(m) + "]").c_str());
  const Outcome e = Run(fx.in, "(open \"t.txt\" \"w\" 5)");
  d8test::Check(e.threw && e.what.find("bad argument type: stringp") != std::string::npos, ("LISP-0247: (open \"t.txt\" \"w\" 5) is the type error for the encoding [got " + Show(e) + "]").c_str());
  const Outcome n = Run(fx.in, "(open 5 \"w\")");
  d8test::Check(n.threw && n.what.find("bad argument type: stringp") != std::string::npos, ("LISP-0247: (open 5 \"w\") is the type error for the file name [got " + Show(n) + "]").c_str());
  d8test::Check(fs::is_empty(fx.drawing), "LISP-0247: the refused calls created no file");
}

#endif  // DINO8_TEST_HAS_APP_DRAFTING
