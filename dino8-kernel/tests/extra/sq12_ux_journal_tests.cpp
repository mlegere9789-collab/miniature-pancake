// SQ12 ux squad: crash-safe saving (ux_journal.h) for D8-AUTOCAD-PAIN-0015 (atomic saves, rolling snapshots, the last good state restored) and
// D8-SKETCHUP-PAIN-0045 (every edit journalled, recovery offered at the next start, a rolling set of versions).
//
// Oracles. CRC-32: the published check value 0xCBF43926 of "123456789" and the hand-derivable CRC of the empty text (0) and of one byte. File states: a
// crash is simulated at every step of the save and the file left behind is compared with what the step order allows (the old version or the new one, never
// a mixture); damage is made by the test itself (truncating or flipping a byte of a file on disk); the expected versions after n saves are listed by hand.
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "dino8/kernel/ux_journal.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
namespace fs = std::filesystem;

struct TempDir {
  fs::path dir;
  TempDir() {
    static int counter = 0;
    dir = fs::temp_directory_path() / ("d8sq12_journal_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "_" + std::to_string(reinterpret_cast<std::uintptr_t>(&counter) & 0xffffff) + "_" + std::to_string(++counter));
    fs::remove_all(dir);
    fs::create_directories(dir);
  }
  ~TempDir() { std::error_code ec; fs::remove_all(dir, ec); }
  std::string P(const std::string& name) const { return (dir / name).string(); }
};

std::string Slurp(const std::string& p) {
  std::ifstream in(p, std::ios::binary);
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}
void Put(const std::string& p, const std::string& t) {
  std::ofstream out(p, std::ios::binary | std::ios::trunc);
  out.write(t.data(), static_cast<std::streamsize>(t.size()));
}
bool Exists(const std::string& p) { return fs::exists(p); }

}  // namespace

D8_EXTRA_TEST(Sq12UxJournalCrcAndFooter) {
  d8test::Check(Crc32("123456789") == 0xCBF43926u, "the CRC-32 check value of 123456789 is CBF43926");
  d8test::Check(Crc32("") == 0u && Crc32("a") == 0xE8B7BE43u && Crc32("abc") == 0x352441C2u, "CRC-32 of the empty text, of a and of abc (published: 00000000, E8B7BE43, 352441C2)");
  d8test::Check(Crc32(std::string("\0", 1)) == 0xD202EF8Du && Crc32(std::string(4, '\0')) == 0x2144DF1Cu, "CRC-32 of one zero byte and of four zero bytes (published: D202EF8D, 2144DF1C)");
  const std::string f = WithFooter("hello\nworld");
  d8test::Check(f.rfind("hello\nworld#dino8-save length=11 crc32=", 0) == 0 && f.size() == 11 + std::string("#dino8-save length=11 crc32=").size() + 9 && f.back() == '\n', "the footer is the line #dino8-save length=11 crc32=<8 hex digits> after the 11 bytes");
  std::string c;
  d8test::Check(CheckFooter(f, c) && c == "hello\nworld", "a footer that matches gives the content back");
  d8test::Check(CheckFooter(WithFooter(""), c) && c.empty(), "empty content is valid");
  const std::string withnl = std::string("a\n\nb\n");
  d8test::Check(CheckFooter(WithFooter(withnl), c) && c == withnl, "content that ends with line breaks is kept exactly");
  const std::string bin = std::string("x\0y\xFF\n#dino8-save length=1 crc32=00000000\n", 40);
  d8test::Check(CheckFooter(WithFooter(bin), c) && c == bin, "binary content, even one that contains a footer-like line, is kept exactly");
  // Every kind of damage is noticed.
  c = "keep";
  bool bad = true;
  std::string flip = f;
  flip[2] = 'X';
  bad = bad && !CheckFooter(flip, c);                                       // content byte changed
  std::string cut = f.substr(0, f.size() - 3);
  bad = bad && !CheckFooter(cut, c);                                        // truncated footer
  bad = bad && !CheckFooter(f.substr(0, 5), c);                             // truncated inside the content
  bad = bad && !CheckFooter("", c) && !CheckFooter("hello", c);             // no footer
  std::string lenwrong = f;
  lenwrong.replace(lenwrong.find("length=11"), 9, "length=12");
  bad = bad && !CheckFooter(lenwrong, c);                                   // length does not match
  std::string crcwrong = f;
  crcwrong[crcwrong.size() - 2] = crcwrong[crcwrong.size() - 2] == '0' ? '1' : '0';
  bad = bad && !CheckFooter(crcwrong, c);                                   // crc does not match
  bad = bad && !CheckFooter(f.substr(0, f.size() - 1), c);                  // no final line break
  bad = bad && !CheckFooter("hello#dino8-save length=5 crc32=zzzzzzzz\n", c) && !CheckFooter("hello#dino8-save length= crc32=00000000\n", c);
  bad = bad && !CheckFooter("hello" + std::string("#dino8-save length=5 crc32=0000000\n"), c);   // seven digits
  std::string trailing = f;
  trailing.back() = 'X';                                                      // a stray byte where the footer's line break should be
  bad = bad && !CheckFooter(trailing, c) && !CheckFooter(f + "\n", c) && !CheckFooter(f + "x\n", c);
  d8test::Check(bad && c == "keep", "a changed byte, a cut, a missing footer, a wrong length or crc, or a malformed footer is refused and the content is left alone");
}

D8_EXTRA_TEST(Sq12UxJournalAtomicSaveAndSnapshots) {
  TempDir t;
  const std::string p = t.P("model.d8");
  d8test::Check(!SafeSave(p, "x", -1) && !SafeSave(p, "x", 21) && !Exists(p), "a keep count outside 0..20 is refused and writes nothing");
  d8test::Check(SafeSave(p, "v1", 3) && Exists(p) && !Exists(p + ".tmp") && !Exists(p + ".v1"), "the first save writes the file, leaves no temporary file and has no earlier version to keep");
  std::string c;
  d8test::Check(CheckFooter(Slurp(p), c) && c == "v1", "the file holds the content with a valid footer");
  // Saves 2..5 with three versions kept: after the fifth save the file is v5 and v1..v3 hold v4, v3, v2.
  for (int i = 2; i <= 5; ++i) d8test::Check(SafeSave(p, "v" + std::to_string(i), 3), "save");
  d8test::Check(CheckFooter(Slurp(p), c) && c == "v5", "after five saves the file is the fifth");
  d8test::Check(CheckFooter(Slurp(p + ".v1"), c) && c == "v4" && CheckFooter(Slurp(p + ".v2"), c) && c == "v3" && CheckFooter(Slurp(p + ".v3"), c) && c == "v2", "and the three versions are the fourth, third and second (newest first)");
  d8test::Check(!Exists(p + ".v4") && !Exists(p + ".tmp"), "no fourth version and no temporary file");
  // keep = 1: one version only; keep = 0: none; existing versions are not touched by a keep-0 save.
  TempDir u;
  const std::string q = u.P("a.d8");
  SafeSave(q, "one", 1);
  SafeSave(q, "two", 1);
  SafeSave(q, "three", 1);
  d8test::Check(CheckFooter(Slurp(q), c) && c == "three" && CheckFooter(Slurp(q + ".v1"), c) && c == "two" && !Exists(q + ".v2"), "keep 1: the file and one earlier version");
  SafeSave(q, "four", 0);
  d8test::Check(CheckFooter(Slurp(q), c) && c == "four" && CheckFooter(Slurp(q + ".v1"), c) && c == "two", "keep 0 saves without touching the versions");
  // Keep 20 reaches 20 versions and no more.
  TempDir v;
  const std::string r = v.P("m.d8");
  for (int i = 0; i < 23; ++i) SafeSave(r, "s" + std::to_string(i), 20);
  d8test::Check(CheckFooter(Slurp(r + ".v20"), c) && c == "s2" && CheckFooter(Slurp(r + ".v1"), c) && c == "s21" && CheckFooter(Slurp(r), c) && c == "s22" && !Exists(r + ".v21"), "keep 20: after 23 saves the file is s22, v1 is s21 and v20 is s2");
  // A damaged current file is not made a version: the versions stay as they are.
  TempDir w;
  const std::string s = w.P("d.d8");
  SafeSave(s, "good1", 2);
  SafeSave(s, "good2", 2);                                  // file good2, v1 good1
  Put(s, WithFooter("good2").substr(0, 10));                // the file is torn
  SafeSave(s, "good3", 2);
  d8test::Check(CheckFooter(Slurp(s), c) && c == "good3" && CheckFooter(Slurp(s + ".v1"), c) && c == "good1" && !Exists(s + ".v2"), "saving over a damaged file keeps the older versions (v1 is still good1) instead of shifting the damaged file in");
  // A save that cannot write fails and says so; a version that cannot be shifted aborts the save with the old file intact.
  TempDir y;
  d8test::Check(!SafeSave(y.P("no_such_dir/m.d8"), "x", 2) && !Exists(y.P("no_such_dir")), "a save into a folder that does not exist fails and creates nothing");
  EditJournal nowhere(y.P("no_such_dir/j.journal"));
  d8test::Check(!nowhere.Begin("x") && !nowhere.Append("e") && !nowhere.Read().exists, "a journal that cannot be written reports failure from Begin and from Append");
  const std::string blocked = y.P("b.d8");
  SafeSave(blocked, "one", 3);
  SafeSave(blocked, "two", 3);
  SafeSave(blocked, "three", 3);                                   // file three, v1 two, v2 one
  fs::create_directories(blocked + ".v3");
  Put(blocked + ".v3/keep.txt", "occupied");                       // v3 is now a folder that is not empty: v2 cannot move onto it
  d8test::Check(!SafeSave(blocked, "four", 3) && CheckFooter(Slurp(blocked), c) && c == "three", "when an older version cannot be moved the save fails and the file is still the old version");
  // The content may be large and binary.
  std::string big(300000, 'q');
  big[1234] = '\0';
  big[200000] = '\n';
  TempDir x;
  d8test::Check(SafeSave(x.P("b.d8"), big, 2) && CheckFooter(Slurp(x.P("b.d8")), c) && c == big, "a 300000 byte binary content is saved and read back exactly");
}

D8_EXTRA_TEST(Sq12UxJournalCrashLeavesOldOrNew) {
  // For a power loss at each step the file left behind is the old good version (or nothing before the first save), never a mixture, and recovery says so.
  for (SaveCrash crash : {SaveCrash::MidTempWrite, SaveCrash::AfterTempWrite, SaveCrash::AfterRotate}) {
    TempDir t;
    const std::string p = t.P("m.d8");
    SafeSave(p, "old1", 3);
    SafeSave(p, "old2", 3);
    d8test::Check(!SafeSave(p, "NEW", 3, crash), "a simulated crash reports failure");
    std::string c;
    d8test::Check(CheckFooter(Slurp(p), c) && c == "old2", "after a crash during a save the file is still the old version, complete");
    const Recovered r = RecoverFile(p);
    d8test::Check(r.found && r.content == "old2" && r.source == "file", "recovery returns the old version from the file");
    d8test::Check(!Exists(p + ".tmp"), "and removes the temporary file that was never committed");
    // The next save works normally afterwards.
    d8test::Check(SafeSave(p, "next", 3) && CheckFooter(Slurp(p), c) && c == "next" && CheckFooter(Slurp(p + ".v1"), c) && c == "old2", "a later save succeeds; the version before it is old2");
  }
  // The temporary file of a crash in the middle is a half file; one after completion is a whole file, and neither is taken for the document.
  TempDir u;
  const std::string q = u.P("m.d8");
  SafeSave(q, "base", 2);
  SafeSave(q, "will be lost", 2, SaveCrash::MidTempWrite);
  d8test::Check(Exists(q + ".tmp") && Slurp(q + ".tmp").size() == WithFooter("will be lost").size() / 2, "a crash in the middle leaves half of the new file as the temporary file");
  std::string c;
  d8test::Check(!CheckFooter(Slurp(q + ".tmp"), c), "and that half does not check out");
  SafeSave(q, "complete but unrenamed", 2, SaveCrash::AfterTempWrite);
  d8test::Check(Exists(q + ".tmp") && CheckFooter(Slurp(q + ".tmp"), c) && c == "complete but unrenamed", "a crash after the write leaves a whole temporary file");
  d8test::Check(RecoverFile(q).content == "base", "recovery still returns the committed document, not the uncommitted temporary file");
  // The very first save: a crash leaves nothing to recover.
  TempDir first;
  const std::string f = first.P("n.d8");
  SafeSave(f, "x", 2, SaveCrash::AfterTempWrite);
  d8test::Check(!Exists(f) && !RecoverFile(f).found && !Exists(f + ".tmp"), "a crash during the first save leaves no document; recovery finds nothing and cleans up");
}

D8_EXTRA_TEST(Sq12UxJournalRecoverFromRollingVersions) {
  TempDir t;
  const std::string p = t.P("m.d8");
  for (int i = 1; i <= 4; ++i) SafeSave(p, "rev" + std::to_string(i), 3);   // file rev4, v1 rev3, v2 rev2, v3 rev1
  auto rec = [&p]() { const Recovered r = RecoverFile(p); return r.found ? r.source + ":" + r.content : std::string("none"); };
  d8test::Check(rec() == "file:rev4", "intact: the file itself");
  // A torn file (cut at half) falls back to the newest version.
  const std::string good = Slurp(p);
  Put(p, good.substr(0, good.size() / 2));
  d8test::Check(rec() == "v1:rev3", "a half-written file falls back to the newest version (v1, rev3)");
  // One flipped byte in the file is noticed too.
  std::string flipped = good;
  flipped[1] = static_cast<char>(flipped[1] ^ 0x01);
  Put(p, flipped);
  d8test::Check(rec() == "v1:rev3", "a single flipped bit in the file falls back to v1");
  // A zero length file.
  Put(p, "");
  d8test::Check(rec() == "v1:rev3", "an empty file falls back to v1");
  // A missing file.
  fs::remove(p);
  d8test::Check(rec() == "v1:rev3", "a missing file falls back to v1");
  // The newest version damaged as well: v2.
  Put(p + ".v1", "garbage");
  d8test::Check(rec() == "v2:rev2", "when v1 is damaged too the next version is used (v2, rev2)");
  Put(p + ".v2", WithFooter("rev2").substr(0, 5));
  d8test::Check(rec() == "v3:rev1", "then v3");
  Put(p + ".v3", "");
  d8test::Check(rec() == "none", "with everything damaged nothing is found");
  d8test::Check(RecoverFile(p).content.empty() && !RecoverFile(p).found && RecoverFile(p).source.empty(), "and the result is empty");
  // A version beyond v3 is reached as well (up to v20).
  TempDir u;
  const std::string q = u.P("m.d8");
  SafeSave(q, "deep", 0);
  Put(q + ".v20", WithFooter("old twenty"));
  Put(q, "damaged");
  const Recovered r = RecoverFile(q);
  d8test::Check(r.found && r.source == "v20" && r.content == "old twenty", "versions are searched up to v20");
  Put(q + ".v20", "damaged");
  Put(q + ".v21", WithFooter("beyond"));
  d8test::Check(!RecoverFile(q).found, "but v21 is not a version");
}

D8_EXTRA_TEST(Sq12UxJournalEditsRecordedAsTheyHappen) {
  TempDir t;
  const std::string jp = t.P("m.journal");
  EditJournal j(jp);
  d8test::Check(!j.Read().exists, "no journal file at the start");
  d8test::Check(j.Begin("document text"), "begin a journal for the saved document");
  EditJournal::Contents c = j.Read();
  d8test::Check(c.exists && c.header_ok && c.base_crc == Crc32("document text") && c.entries.empty() && !c.damaged_tail, "it holds the header with the document's CRC and no edits");
  const std::vector<std::string> edits = {"move 3 1,2,3", "text with\nnewline\n", std::string("bin\0ary\xFF", 8), "", "x"};
  size_t before = 0;
  for (const std::string& e : edits) {
    d8test::Check(j.Append(e), "append an edit");
    const std::string disk = Slurp(jp);
    d8test::Check(disk.size() > before, "the edit is on disk as soon as Append returns");
    before = disk.size();
  }
  c = j.Read();
  d8test::Check(c.exists && c.header_ok && c.entries == edits && !c.damaged_tail, "all five edits read back exactly, including newlines, a zero byte and an empty edit");
  // The record format: header line then "E <len> <crc>\n<payload>\n".
  char buf[16];
  EditJournal k(t.P("fmt.journal"));
  k.Begin("document text");
  k.Append("ab");
  std::snprintf(buf, sizeof buf, "%08x", static_cast<unsigned>(Crc32("document text")));
  std::string expect = std::string("H ") + buf + "\nE 2 ";
  std::snprintf(buf, sizeof buf, "%08x", static_cast<unsigned>(Crc32("ab")));
  expect += std::string(buf) + "\nab\n";
  d8test::Check(Slurp(t.P("fmt.journal")) == expect, "the file is H <crc>, then E <length> <crc> and the payload, each line ended by a line break");
  // A torn last record (power loss while writing it): cut inside the payload, inside the header line, and right after the previous record.
  const std::string full = Slurp(jp);
  for (size_t cut : {full.size() - 1, full.size() - 2, full.size() - 3}) {
    Put(jp, full.substr(0, cut));
    c = j.Read();
    d8test::Check(c.entries.size() == 4 && c.damaged_tail && c.entries[3] == "", "a journal cut inside its last record keeps the four complete edits and reports a damaged tail");
  }
  const size_t before_last = full.size() - std::string("E 1 ........\nx\n").size();
  Put(jp, full.substr(0, before_last));
  c = j.Read();
  d8test::Check(c.entries.size() == 4 && !c.damaged_tail, "a journal cut exactly between records is complete with four edits and no damage");
  Put(jp, full.substr(0, before_last + 3));
  c = j.Read();
  d8test::Check(c.entries.size() == 4 && c.damaged_tail, "a cut inside the last record's header line is a damaged tail");
  // A corrupted middle record: everything from it on is dropped, the edits before it survive.
  std::string corrupt = full;
  const size_t at = corrupt.find("text with");
  corrupt[at] = 'T';
  Put(jp, corrupt);
  c = j.Read();
  d8test::Check(c.entries.size() == 1 && c.entries[0] == "move 3 1,2,3" && c.damaged_tail, "a changed byte in the second edit drops it and every later edit; the first stays");
  // Damaged headers.
  Put(jp, "H zzzzzzzz\nE 1 00000000\nx\n");
  d8test::Check(j.Read().exists && !j.Read().header_ok && j.Read().entries.empty(), "a header that is not hex is no header");
  Put(jp, "");
  d8test::Check(j.Read().exists && !j.Read().header_ok, "an empty file is an existing journal without a header");
  Put(jp, "H 1234");
  d8test::Check(!j.Read().header_ok, "a header cut short is no header");
  // A record with a length that runs past the end.
  Put(jp, "H 00000000\nE 99 00000000\nxyz\n");
  c = j.Read();
  d8test::Check(c.header_ok && c.entries.empty() && c.damaged_tail, "a record that claims 99 bytes in a file that has 3 is a damaged tail");
  Put(jp, "H 00000000\nX 1 00000000\nx\n");
  c = j.Read();
  d8test::Check(c.entries.empty() && c.damaged_tail, "a record that does not start with E is a damaged tail");
  // The header must be "H " + 8 hex digits + a line break; the records "E " + length + crc.
  Put(jp, "H 00000000X");
  d8test::Check(j.Read().exists && !j.Read().header_ok, "a header without its line break is no header");
  Put(jp, "X 00000000\nE 0 00000000\n\n");
  d8test::Check(!j.Read().header_ok && j.Read().entries.empty(), "a header that does not start with H is no header");
  char good[16];
  std::snprintf(good, sizeof good, "%08x", static_cast<unsigned>(Crc32("x")));
  Put(jp, std::string("H 00000000\nX 1 ") + good + "\nx\n");
  c = j.Read();
  d8test::Check(c.header_ok && c.entries.empty() && c.damaged_tail, "a record with a good length and checksum but not starting with E is a damaged tail");
  Put(jp, std::string("H 00000000\nE 1x ") + good + "\nx\n");
  c = j.Read();
  d8test::Check(c.header_ok && c.entries.empty() && c.damaged_tail, "a record whose length is not all digits is a damaged tail");
  Put(jp, std::string("H 00000000\nE 1 ") + good + "\nx\n");
  c = j.Read();
  d8test::Check(c.header_ok && c.entries == std::vector<std::string>({"x"}) && !c.damaged_tail, "the same record written correctly reads back (control)");
  // A clean close deletes the journal; beginning again replaces an old one.
  j.Begin("a");
  j.Append("one");
  j.Begin("b");
  c = j.Read();
  d8test::Check(c.entries.empty() && c.base_crc == Crc32("b"), "beginning again replaces the old journal");
  j.End();
  d8test::Check(!j.Read().exists && !Exists(jp), "a clean close deletes the journal");
  j.End();
  d8test::Check(!Exists(jp), "closing twice is harmless");
}

D8_EXTRA_TEST(Sq12UxJournalRecoveryOfferedAtNextStart) {
  TempDir t;
  const std::string doc = t.P("m.d8"), jp = t.P("m.journal");
  // Nothing saved, nothing journalled.
  SessionRecovery s = RecoverSession(doc, jp);
  d8test::Check(!s.found && !s.offer && s.edits.empty() && !s.journal_stale, "no document and no journal: nothing found, nothing offered");
  // A document saved and a clean session: no journal, no offer.
  SafeSave(doc, "base text", 3);
  EditJournal j(jp);
  j.Begin("base text");
  s = RecoverSession(doc, jp);
  d8test::Check(s.found && s.base == "base text" && s.source == "file" && s.edits.empty() && !s.offer && !s.journal_stale, "a journal with no edits: the document is found and there is nothing to offer");
  // Three edits and a crash (no End): offered, with the edits in order.
  j.Append("e1");
  j.Append("e2");
  j.Append("e3");
  s = RecoverSession(doc, jp);
  d8test::Check(s.found && s.offer && s.edits == std::vector<std::string>({"e1", "e2", "e3"}) && !s.journal_stale && s.base == "base text", "after a crash the three journalled edits are offered on top of the saved document, oldest first");
  // Offered every time: the same answer at every start until the session is closed cleanly.
  for (int i = 0; i < 3; ++i) {
    s = RecoverSession(doc, jp);
    d8test::Check(s.offer && s.edits.size() == 3, "the offer is made again at each start while the journal exists");
  }
  // A torn last record: the edits before it are offered.
  const std::string full = Slurp(jp);
  Put(jp, full.substr(0, full.size() - 2));
  s = RecoverSession(doc, jp);
  d8test::Check(s.offer && s.edits == std::vector<std::string>({"e1", "e2"}), "a record torn by the crash is left out: two edits offered");
  Put(jp, full);
  // The document torn: the previous version is the base, but the journal belongs to the torn one: stale, not applied.
  SafeSave(doc, "second text", 3);
  j.Begin("second text");
  j.Append("f1");
  s = RecoverSession(doc, jp);
  d8test::Check(s.found && s.base == "second text" && s.edits == std::vector<std::string>({"f1"}) && s.offer, "after a second save and a new journal the offer is for the second document");
  Put(doc, WithFooter("second text").substr(0, 8));
  s = RecoverSession(doc, jp);
  d8test::Check(s.found && s.base == "base text" && s.source == "v1" && s.journal_stale && !s.offer && s.edits.empty(), "if the document file is destroyed the previous version is recovered, and the journal made for the destroyed one is reported stale, not applied");
  // A save that finished but whose journal was not restarted (crash between): journal names the old content, document is the new: stale.
  TempDir u;
  const std::string doc2 = u.P("m.d8"), jp2 = u.P("m.journal");
  SafeSave(doc2, "A", 2);
  EditJournal j2(jp2);
  j2.Begin("A");
  j2.Append("edit-after-A");
  SafeSave(doc2, "B", 2);   // the edit was saved into B; the crash came before the journal was restarted
  s = RecoverSession(doc2, jp2);
  d8test::Check(s.found && s.base == "B" && s.journal_stale && !s.offer && s.edits.empty(), "a journal for the previous save is not applied to the newer document");
  // A journal with a broken header is ignored.
  Put(jp2, "junk");
  s = RecoverSession(doc2, jp2);
  d8test::Check(s.found && !s.offer && !s.journal_stale && s.edits.empty(), "a journal without a valid header offers nothing");
  // Journal but no document at all: stale.
  TempDir v;
  EditJournal j3(v.P("m.journal"));
  j3.Begin("lost");
  j3.Append("x");
  s = RecoverSession(v.P("m.d8"), v.P("m.journal"));
  d8test::Check(!s.found && s.journal_stale && !s.offer, "edits with no document to apply them to are not offered");
  // Clean end.
  j.End();
  s = RecoverSession(doc, jp);
  d8test::Check(!s.offer && s.edits.empty() && !s.journal_stale, "after a clean close nothing is offered");
}

namespace {
struct Rnd {
  unsigned long long s;
  unsigned Next(unsigned n) { s = s * 6364136223846793005ULL + 1442695040888963407ULL; return static_cast<unsigned>((s >> 33) % n); }
};
}  // namespace

// The measured clause of D8-AUTOCAD-PAIN-0015: the process is killed at 1000 random points during a save; every time the file is either readable (the old
// or the new version, whole) or the previous version is restored, and the checksum is verified on every open.
D8_EXTRA_TEST(Sq12UxJournalThousandRandomKillsDuringSave) {
  Rnd rnd{4242};
  int bad = 0, old_back = 0, new_back = 0, from_version = 0, nothing = 0;
  TempDir t;
  for (int trial = 0; trial < 1000; ++trial) {
    const std::string p = t.P("m" + std::to_string(trial % 10) + ".d8");
    fs::remove(p);
    fs::remove(p + ".tmp");
    for (int k = 1; k <= 3; ++k) fs::remove(p + ".v" + std::to_string(k));
    std::string old1(40 + rnd.Next(200), 'a'), old2(40 + rnd.Next(200), 'b'), next(40 + rnd.Next(400), 'c');
    old1[3] = '\n';
    SafeSave(p, old1, 3);
    SafeSave(p, old2, 3);
    // Kill at a random point of the third save: in the middle of the temporary file at a random byte, after it, or after the versions were rotated.
    const unsigned pick = rnd.Next(4);
    bool completed = false;
    if (pick == 0) SafeSave(p, next, 3, SaveCrash::MidTempWrite, rnd.Next(static_cast<unsigned>(WithFooter(next).size() + 1)));
    else if (pick == 1) SafeSave(p, next, 3, SaveCrash::AfterTempWrite);
    else if (pick == 2) SafeSave(p, next, 3, SaveCrash::AfterRotate);
    else completed = SafeSave(p, next, 3);
    // And on some trials the main file itself is torn at a random byte afterwards (a file system that does not rename atomically).
    const bool tear = rnd.Next(4) == 0;
    if (tear) {
      const std::string full = Slurp(p);
      Put(p, full.substr(0, rnd.Next(static_cast<unsigned>(full.size()))));
    }
    const Recovered r = RecoverFile(p);
    // Expected: untouched file -> old2 (killed) or next (completed); torn file -> the newest whole version, v1: old2 if the save completed or had rotated the versions, else old1.
    std::string want;
    if (!tear) want = completed ? next : old2;
    else want = (completed || pick == 2) ? old2 : old1;   // the torn file is dropped; v1 holds the version before it (old2 once the versions were rotated)
    if (!r.found || r.content != want) ++bad;
    else if (!tear && completed) ++new_back;
    else if (!tear) ++old_back;
    else ++from_version;
    if (!r.found) ++nothing;
  }
  d8test::Check(bad == 0, "in 1000 random kills (and random tears of the file) recovery returns exactly the version the save order allows, whole, every time");
  d8test::Check(nothing == 0, "and never nothing");
  d8test::Check(old_back > 100 && new_back > 100 && from_version > 100, "the trials covered the old version back, the new version, and a version restored after the file was torn");
}

// The measured clause of D8-SKETCHUP-PAIN-0045: 100 kills at random moments: the session is recovered up to the last whole edit, the offer appears every
// time there is something to recover, and 10 prior versions can be restored.
D8_EXTRA_TEST(Sq12UxJournalHundredRandomKillsRecoverAllWholeEdits) {
  Rnd rnd{99};
  int bad = 0, offers_wrong = 0;
  TempDir t;
  for (int trial = 0; trial < 100; ++trial) {
    const std::string doc = t.P("d" + std::to_string(trial) + ".d8"), jp = t.P("d" + std::to_string(trial) + ".journal");
    SafeSave(doc, "saved document " + std::to_string(trial), 10);
    EditJournal j(jp);
    j.Begin("saved document " + std::to_string(trial));
    const int n = static_cast<int>(rnd.Next(30));   // 0..29 edits
    std::vector<std::string> edits;
    size_t size = std::string("H 00000000\n").size();
    std::vector<size_t> ends;   // file size after each whole record
    for (int i = 0; i < n; ++i) {
      std::string e = "edit " + std::to_string(i) + std::string(rnd.Next(40), static_cast<char>('a' + i % 26));
      if (rnd.Next(5) == 0) e += "\nsecond line";
      edits.push_back(e);
      j.Append(e);
      size += std::string("E ").size() + std::to_string(e.size()).size() + 1 + 8 + 1 + e.size() + 1;
      ends.push_back(size);
    }
    // The kill: cut the journal at a random byte (anywhere from the first byte of the header to the end).
    const std::string full = Slurp(jp);
    const size_t cut = rnd.Next(static_cast<unsigned>(full.size() + 1));
    Put(jp, full.substr(0, cut));
    // Independent expectation: the edits whose whole record lies inside the cut (a cut inside the header leaves no journal to apply).
    std::vector<std::string> want;
    if (cut >= std::string("H 00000000\n").size()) {
      for (int i = 0; i < n; ++i) if (ends[static_cast<size_t>(i)] <= cut) want.push_back(edits[static_cast<size_t>(i)]);
    }
    const SessionRecovery r = RecoverSession(doc, jp);
    if (!r.found || r.base != "saved document " + std::to_string(trial) || r.edits != want) ++bad;
    if (r.offer != !want.empty()) ++offers_wrong;
  }
  d8test::Check(bad == 0, "100 kills at random bytes: the saved document and every whole journalled edit come back, nothing partial");
  d8test::Check(offers_wrong == 0, "and the recovery is offered exactly when at least one edit survived, every time");
  // Ten prior versions can be restored.
  TempDir u;
  const std::string p = u.P("v.d8");
  for (int i = 1; i <= 15; ++i) SafeSave(p, "rev" + std::to_string(i), 10);
  bool versions = true;
  for (int k = 1; k <= 10; ++k) {
    std::string c;
    versions = versions && CheckFooter(Slurp(p + ".v" + std::to_string(k)), c) && c == "rev" + std::to_string(15 - k);
  }
  d8test::Check(versions && !Exists(p + ".v11"), "after 15 saves ten prior versions (rev14 down to rev5) are on disk, whole, and no eleventh");
  // Each of them can be restored in turn when the newer ones are damaged.
  bool restore = true;
  for (int k = 1; k <= 10; ++k) {
    Put(p, "damaged");
    for (int j = 1; j < k; ++j) Put(p + ".v" + std::to_string(j), "damaged");
    const Recovered r = RecoverFile(p);
    restore = restore && r.found && r.source == "v" + std::to_string(k) && r.content == "rev" + std::to_string(15 - k);
  }
  d8test::Check(restore, "with the file and the newer versions damaged, each of the ten versions is the one restored in turn");
}
