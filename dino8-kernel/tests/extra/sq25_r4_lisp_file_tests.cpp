// SQ25 r4 test-repair squad, file functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary): rows D8-AUTOCAD-LISP-0247 (open), 0258 (read-char),
// 0259 (read-line), 0324 (vl-file-copy) and 0376 (write-char). They add what the earlier tests of the rows leave open: the read or write permission of a descriptor follows its mode,
// the encoding names and the byte order mark, the bytes of a malformed UTF-8 text (a byte that is not part of a well-formed sequence is one character with the byte's own value),
// the byte count that vl-file-copy returns, and the UTF-8 length boundaries of write-char. The files are made and read back with std::ofstream / std::ifstream, and every expected value
// is worked out in the comments from RFC 3629 and from the bytes written, never from a run of the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq8_script_harness.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

namespace {

using namespace sq8;
namespace fs = std::filesystem;

struct Dir25 {
  fs::path root;
  Interp in;
  explicit Dir25(const std::string& tag) {
    root = fs::temp_directory_path() / ("d8_sq25r4_file_" + tag + "_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::remove_all(root);
    fs::create_directories(root);
    const std::string d = root.string();
    in.host.drawing_dir = [d]() { return d; };
  }
  ~Dir25() {
    std::error_code ec;
    fs::remove_all(root, ec);
  }
  fs::path P(const std::string& n) const { return root / n; }
  void Put(const std::string& n, const std::string& bytes) const { std::ofstream f(P(n), std::ios::binary | std::ios::trunc); f << bytes; }
  std::string Get(const std::string& n) const { std::ifstream f(P(n), std::ios::binary); return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()); }
};

// D8-AUTOCAD-LISP-0247 / 0258 / 0259 / 0376: the mode letter of (open) decides what the descriptor may do. Oracle: the statement of (open) names reading, writing and appending as
// the three uses; a descriptor opened for reading cannot be written, one opened for writing or appending cannot be read. Each refused call is an error and changes nothing: the
// read-only file keeps its bytes "AB\n", the written file holds only what the allowed calls wrote ("x\n" and then "yz"), the appended file only the old "q" plus "r\n".
D8_EXTRA_TEST(Sq25R4TheModeOfADescriptorDecidesWhetherItReadsOrWrites) {
  Dir25 d("modes");
  const char* row = "LISP-0247 open modes";
  d.Put("ro.txt", "AB\n");
  d.Put("ap.txt", "q");
  Run(d.in, "(setq r (open \"ro.txt\" \"r\") w (open \"w.txt\" \"w\") a (open \"ap.txt\" \"a\"))");
  ExpectError(d.in, row, "(write-line \"no\" r)");
  ExpectError(d.in, row, "(write-char 65 r)");
  ExpectError(d.in, row, "(read-char w)");
  ExpectError(d.in, row, "(read-line w)");
  ExpectError(d.in, row, "(read-char a)");
  ExpectError(d.in, row, "(read-line a)");
  ExpectStr(d.in, row, "(write-line \"x\" w)", "x");
  ExpectInt(d.in, row, "(write-char 121 w)", 121);
  ExpectInt(d.in, row, "(write-char 122 w)", 122);
  ExpectStr(d.in, row, "(write-line \"r\" a)", "r");
  ExpectInt(d.in, row, "(read-char r)", 65);
  ExpectStr(d.in, row, "(read-line r)", "B");
  ExpectNil(d.in, row, "(read-line r)");
  Run(d.in, "(close r) (close w) (close a)");
  d8test::Check(d.Get("ro.txt") == "AB\n", "LISP-0247: the refused writes left the read-only file as it was");
  d8test::Check(d.Get("w.txt") == "x\nyz", "LISP-0247: the write descriptor holds exactly what the allowed calls wrote");
  d8test::Check(d.Get("ap.txt") == "qr\n", "LISP-0247: the append descriptor added only its own line to the old content");
}

// D8-AUTOCAD-LISP-0247: the optional encoding names. Oracle: "utf8" and "utf8-bom" are the two encodings of the statement; any other name is refused, and the refused call creates no
// file. The byte order mark of UTF-8 is EF BB BF (U+FEFF, RFC 3629 / Unicode): reading with "utf8-bom" skips it only when all three bytes are there at the start; without that
// encoding the mark is an ordinary character (code 65279 = 0xFEFF); a file that starts EF BB 41 has no mark, and "utf8-bom" must give its first bytes unchanged (a byte that is not part
// of a well-formed sequence is one character with its own value: 239, 187, then 65); a file shorter than the mark ("A") reads from its first byte. Writing or appending with "utf8-bom"
// to a file that does not exist or is empty starts it with EF BB BF; to one with content it adds none.
D8_EXTRA_TEST(Sq25R4OpenEncodingsAndTheByteOrderMark) {
  Dir25 d("enc");
  const char* row = "LISP-0247 open encodings";
  ExpectError(d.in, row, "(open \"u16.txt\" \"w\" \"utf16\")");
  ExpectError(d.in, row, "(open \"u16.txt\" \"w\" \"\")");
  ExpectError(d.in, row, "(open \"u16.txt\" \"r\" \"latin1\")");
  d8test::Check(!fs::exists(d.P("u16.txt")), "LISP-0247: a refused encoding creates no file");
  d.Put("bom.txt", "\xEF\xBB\xBF" "A");
  d.Put("fake.txt", "\xEF\xBB" "A");
  d.Put("short.txt", "A");
  d.Put("empty.txt", "");
  Run(d.in, "(setq f (open \"bom.txt\" \"r\"))");
  ExpectPrinted(d.in, row, "(list (read-char f) (read-char f) (read-char f))", "(65279 65 nil)");
  Run(d.in, "(close f) (setq f (open \"bom.txt\" \"r\" \"utf8\"))");
  ExpectPrinted(d.in, row, "(list (read-char f) (read-char f) (read-char f))", "(65279 65 nil)");
  Run(d.in, "(close f) (setq f (open \"bom.txt\" \"r\" \"utf8-bom\"))");
  ExpectPrinted(d.in, row, "(list (read-char f) (read-char f))", "(65 nil)");
  Run(d.in, "(close f) (setq f (open \"fake.txt\" \"r\" \"utf8-bom\"))");
  ExpectPrinted(d.in, row, "(list (read-char f) (read-char f) (read-char f) (read-char f))", "(239 187 65 nil)");
  Run(d.in, "(close f) (setq f (open \"short.txt\" \"r\" \"utf8-bom\"))");
  ExpectPrinted(d.in, row, "(list (read-char f) (read-char f))", "(65 nil)");
  Run(d.in, "(close f) (setq f (open \"empty.txt\" \"r\" \"utf8-bom\"))");
  ExpectNil(d.in, row, "(read-char f)");
  Run(d.in, "(close f) (setq f (open \"bom.txt\" \"r\" \"utf8-bom\"))");
  ExpectStr(d.in, row, "(read-line f)", "A");
  Run(d.in, "(close f)");
  Run(d.in, "(close (open \"newa.txt\" \"a\" \"utf8-bom\")) (close (open \"emptya.txt\" \"w\")) (close (open \"emptya.txt\" \"a\" \"utf8-bom\"))");
  d8test::Check(d.Get("newa.txt") == "\xEF\xBB\xBF", "LISP-0247: appending with utf8-bom to a missing file starts it with the mark");
  d8test::Check(d.Get("emptya.txt") == "\xEF\xBB\xBF", "LISP-0247: appending with utf8-bom to an empty file starts it with the mark");
  Run(d.in, "(close (open \"newa.txt\" \"a\" \"utf8-bom\")) (close (open \"neww.txt\" \"w\" \"utf8\"))");
  d8test::Check(d.Get("newa.txt") == "\xEF\xBB\xBF" && d.Get("neww.txt").empty(), "LISP-0247: a second append adds no second mark and utf8 writes none");
}

// D8-AUTOCAD-LISP-0258 / 0259: malformed and edge-case bytes. Oracle: the bytes written below, split by hand. A byte that is not part of a well-formed UTF-8 sequence is one
// character with the byte's own value: C3 then 'x' (a lead byte without its continuation) gives 195, 120; a three-byte lead E2 with only one continuation 82 at the end of the file gives 226
// and then 130 (the lone continuation byte); a lone continuation 80 gives 128 and then 'a' = 97; a CR at the very end of the file is the character 13 (nothing follows to make an end of
// line) and a pair CR LF CR LF is two ends of line, 10 and 10. read-line takes the same bytes whole: "C3 'x'" is the two bytes, "r" followed by CR LF CR LF gives "r" and "".
D8_EXTRA_TEST(Sq25R4ReadCharAndReadLineOnMalformedAndEdgeBytes) {
  Dir25 d("bytes");
  const char* row = "LISP-0258 read-char bytes";
  d.Put("lead.txt", "\xC3" "x");
  d.Put("cut3.txt", "\xE2\x82");
  d.Put("cont.txt", "\x80" "a");
  d.Put("crend.txt", "A\r");
  d.Put("crlf2.txt", "\r\n\r\n");
  d.Put("four.txt", "\xF0\x90\x80" "z");
  d.Put("lines.txt", "r\r\n\r\n");
  d.Put("raw.txt", "\xC3" "x\n");
  Run(d.in, "(setq f (open \"lead.txt\" \"r\"))");
  ExpectPrinted(d.in, row, "(list (read-char f) (read-char f) (read-char f))", "(195 120 nil)");
  Run(d.in, "(close f) (setq f (open \"cut3.txt\" \"r\"))");
  ExpectPrinted(d.in, row, "(list (read-char f) (read-char f) (read-char f))", "(226 130 nil)");
  Run(d.in, "(close f) (setq f (open \"cont.txt\" \"r\"))");
  ExpectPrinted(d.in, row, "(list (read-char f) (read-char f) (read-char f))", "(128 97 nil)");
  Run(d.in, "(close f) (setq f (open \"crend.txt\" \"r\"))");
  ExpectPrinted(d.in, row, "(list (read-char f) (read-char f) (read-char f))", "(65 13 nil)");
  Run(d.in, "(close f) (setq f (open \"crlf2.txt\" \"r\"))");
  ExpectPrinted(d.in, row, "(list (read-char f) (read-char f) (read-char f))", "(10 10 nil)");
  Run(d.in, "(close f) (setq f (open \"four.txt\" \"r\"))");
  ExpectPrinted(d.in, row, "(list (read-char f) (read-char f) (read-char f) (read-char f))", "(240 144 128 122)");
  Run(d.in, "(close f) (setq f (open \"lines.txt\" \"r\"))");
  ExpectPrinted(d.in, row, "(list (read-line f) (read-line f) (read-line f))", "(\"r\" \"\" nil)");
  Run(d.in, "(close f) (setq f (open \"raw.txt\" \"r\"))");
  ExpectStr(d.in, row, "(read-line f)", "\xC3" "x");
  ExpectNil(d.in, row, "(read-line f)");
  Run(d.in, "(close f)");
}

// D8-AUTOCAD-LISP-0324: the number vl-file-copy returns. Oracle: the statement says it returns a number on success; the number is the count of bytes copied, which for a copy to a new file
// is the size of the source: 5000 bytes (more than one 4096-byte block, so a copy that stops after one block, or counts blocks, is caught), 4 bytes, and 0 for an empty source (a number,
// not nil: 0 is a number). The copy of a source of exactly 4096 bytes and one of 4097 bytes give 4096 and 4097. The bytes copied are the whole source.
D8_EXTRA_TEST(Sq25R4FileCopyReturnsTheNumberOfBytesCopied) {
  Dir25 d("copycount");
  const char* row = "LISP-0324 vl-file-copy count";
  d.Put("a.bin", std::string(5000, 'a'));
  d.Put("b.bin", "BETA");
  d.Put("e.bin", "");
  d.Put("full.bin", std::string(4096, 'f'));
  d.Put("over.bin", std::string(4097, 'o'));
  ExpectInt(d.in, row, "(vl-file-copy \"a.bin\" \"a2.bin\")", 5000);
  ExpectInt(d.in, row, "(vl-file-copy \"b.bin\" \"b2.bin\")", 4);
  ExpectInt(d.in, row, "(vl-file-copy \"e.bin\" \"e2.bin\")", 0);
  ExpectInt(d.in, row, "(vl-file-copy \"full.bin\" \"full2.bin\")", 4096);
  ExpectInt(d.in, row, "(vl-file-copy \"over.bin\" \"over2.bin\")", 4097);
  d8test::Check(d.Get("a2.bin") == std::string(5000, 'a') && d.Get("over2.bin") == std::string(4097, 'o') && d.Get("full2.bin") == std::string(4096, 'f') && d.Get("b2.bin") == "BETA" && fs::exists(d.P("e2.bin")),
                "LISP-0324: every copy holds the whole source");
  ExpectNil(d.in, row, "(vl-file-copy \"b.bin\" \"b2.bin\")");
  d8test::Check(d.Get("b2.bin") == "BETA", "LISP-0324: a refused copy changes nothing");
}

// D8-AUTOCAD-LISP-0376: the length of the UTF-8 form at each boundary of RFC 3629. Oracle: 127 = 0x7F is one byte 7F; 128 = 0x80 is C2 80; 2047 = 0x7FF is DF BF; 2048 = 0x800 is E0 A0 80;
// 65535 = 0xFFFF is EF BF BF; 65536 = 0x10000 is F0 90 80 80. Appended to an open file one after the other, the file holds the concatenation (6 forms, 1+2+2+3+3+4 = 15 bytes), and
// the call returns the code. A code in the range 1 to 65536 goes to a file opened for appending as well.
D8_EXTRA_TEST(Sq25R4WriteCharEncodesAtEachUtf8LengthBoundary) {
  Dir25 d("wcb");
  const char* row = "LISP-0376 write-char boundaries";
  Run(d.in, "(setq f (open \"b.txt\" \"w\"))");
  for (int code : {127, 128, 2047, 2048, 65535, 65536}) ExpectInt(d.in, row, "(write-char " + std::to_string(code) + " f)", code);
  Run(d.in, "(close f) (setq f (open \"b.txt\" \"a\"))");
  ExpectInt(d.in, row, "(write-char 66 f)", 66);
  Run(d.in, "(close f)");
  d8test::Check(d.Get("b.txt") == std::string("\x7F") + "\xC2\x80" + "\xDF\xBF" + "\xE0\xA0\x80" + "\xEF\xBF\xBF" + "\xF0\x90\x80\x80" + "B", "LISP-0376: each code is written with the number of bytes RFC 3629 gives it");
  ExpectInt(d.in, row, "(vl-file-size \"b.txt\")", 16);
}


// The number of files this process has open, from the directory of its descriptors (/proc/self/fd on Linux, /dev/fd on macOS); -1 where there is no such directory.
int OpenHandles25() {
  for (const char* dir : {"/proc/self/fd", "/dev/fd"}) {
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) continue;
    int n = 0;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) ++n;
    if (!ec) return n;
  }
  return -1;
}

// D8-AUTOCAD-LISP-0324 / 0328: the functions give their file handles back. Oracle: a call that opens a file to look at it must close it again, so after many calls the number of files the process
// has open is what it was before (the directory of the process's descriptors is read before and after 300 calls, where the system has one: Linux and macOS), and the results stay right: 1500
// sizes of the same 7-byte file must all be 7 and 1500 copies of it to 1500 new names must all return 7 and make a destination of 7 bytes (a function that left a handle open would also find the
// limit of the C runtime after a thousand calls on systems that set one, and fail).
D8_EXTRA_TEST(Sq25R4RepeatedFileCallsReleaseTheirHandles) {
  Dir25 d("handles");
  const char* row = "LISP-0324/0328 handles";
  d.Put("seven.txt", "1234567");
  const int before = OpenHandles25();
  bool sizes = true, copies = true;
  for (int i = 0; i < 300; ++i) {
    const Outcome o = Run(d.in, "(vl-file-size \"seven.txt\")");
    if (o.threw || o.v.t != Value::T::Int || o.v.i != 7) sizes = false;
  }
  const int afterSize = OpenHandles25();
  for (int i = 0; i < 300; ++i) {
    const Outcome o = Run(d.in, "(vl-file-copy \"seven.txt\" \"copy" + std::to_string(i) + ".txt\")");
    if (o.threw || o.v.t != Value::T::Int || o.v.i != 7) copies = false;
  }
  const int afterCopy = OpenHandles25();
  d8test::Check(sizes && copies && d.Get("copy299.txt") == "1234567" && d.Get("copy0.txt") == "1234567", "handles: 300 sizes all give 7 and 300 copies all return 7 and make a destination of 7 bytes");
  d8test::Check(before < 0 || (afterSize - before < 10 && afterCopy - before < 10), ("handles: the number of open files did not grow (before " + std::to_string(before) + ", after the sizes " + std::to_string(afterSize) + ", after the copies " + std::to_string(afterCopy) + ")").c_str());
  for (int i = 300; i < 1500; ++i) {
    const Outcome o = Run(d.in, "(vl-file-copy \"seven.txt\" \"copy" + std::to_string(i) + ".txt\")");
    if (o.threw || o.v.t != Value::T::Int || o.v.i != 7) copies = false;
  }
  d8test::Check(copies, "handles: 1500 copies all return 7");
  ExpectInt(d.in, row, "(vl-file-size \"copy777.txt\")", 7);
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
