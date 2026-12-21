// SQ14 ux squad: recent-file count, frame-cache memory limit, backup versions on save, journal recording, high-contrast theme and line weight
// (ux_settings.h, ux_limits.h, ux_journal.h, ux_theme.h, ux_tools.h).
//
// Oracles: the recent-file list and the frame cache are compared with a plain reference model written in this file (a vector, a linear search) over a
// few hundred pseudo-random operations; file checks use a bitwise CRC-32 written here (the check value of "123456789" is 0xCBF43926); contrast uses the WCAG 2
// luminance formula written here.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "dino8/kernel/ux_journal.h"
#include "dino8/kernel/ux_limits.h"
#include "dino8/kernel/ux_settings.h"
#include "dino8/kernel/ux_theme.h"
#include "dino8/kernel/ux_tools.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using Strings = std::vector<std::string>;
namespace fs = std::filesystem;

std::string Temp(const std::string& leaf) { return (fs::temp_directory_path() / ("d8_sq14_" + leaf)).string(); }

std::string ReadFile(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

void WriteFile(const std::string& path, const std::string& text) {
  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  f << text;
}

// Bitwise CRC-32 (IEEE 802.3, reflected, polynomial 0xEDB88320).
std::uint32_t RefCrc(const std::string& s) {
  std::uint32_t c = 0xFFFFFFFFu;
  for (unsigned char b : s) {
    c ^= b;
    for (int i = 0; i < 8; ++i) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

std::string Hex8(std::uint32_t v) {
  char buf[16];
  std::snprintf(buf, sizeof buf, "%08x", static_cast<unsigned>(v));
  return buf;
}

// The saved form of a document: the content, then the footer line.
std::string Saved(const std::string& content) { return content + "#dino8-save length=" + std::to_string(content.size()) + " crc32=" + Hex8(RefCrc(content)) + "\n"; }

struct Lcg {
  std::uint32_t s;
  int Next(int n) { s = s * 1664525u + 1013904223u; return static_cast<int>((s >> 8) % static_cast<std::uint32_t>(n)); }
};

// D8-BLENDER-CENSUS-1190: the number of recent files.
D8_EXTRA_TEST(Sq14UxRecentFilesCountModel) {
  d8test::Check(RecentFileList::kMaxCapacity == 50 && RecentFileList::kDefaultCapacity == 10 && RecentFileList().Capacity() == 10, "the setting runs 0 to 50 and starts at 10");
  RecentFileList list;
  Strings model;       // newest first
  int cap = 10;
  Lcg rng{777};
  bool same = true;
  int refused_ok = 0;
  for (int step = 0; step < 1500 && same; ++step) {
    const int op = rng.Next(10);
    if (op < 6) {
      const std::string p = "/d/f" + std::to_string(rng.Next(14));
      list.Add(p);
      model.erase(std::remove(model.begin(), model.end(), p), model.end());
      model.insert(model.begin(), p);
      if (static_cast<int>(model.size()) > cap) model.resize(static_cast<size_t>(cap));
    } else if (op == 6) {
      list.Add("");
    } else if (op == 7) {
      const int n = rng.Next(60) - 4;   // -4 .. 55
      const bool ok = list.SetCapacity(n);
      const bool want = n >= 0 && n <= 50;
      if (ok != want) same = false;
      if (want) {
        cap = n;
        if (static_cast<int>(model.size()) > cap) model.resize(static_cast<size_t>(cap));
      } else {
        ++refused_ok;
      }
    } else if (op == 8) {
      const std::string p = "/d/f" + std::to_string(rng.Next(14));
      const bool had = std::find(model.begin(), model.end(), p) != model.end();
      if (list.Remove(p) != had) same = false;
      model.erase(std::remove(model.begin(), model.end(), p), model.end());
    } else {
      RecentFileList back;
      if (!RecentFileList::FromText(list.ToText(), back) || back.Entries() != model || back.Capacity() != cap) same = false;
    }
    if (list.Entries() != model || list.Capacity() != cap) same = false;
  }
  d8test::Check(same && refused_ok > 10, "1500 random operations (open, empty path, set the number from -4 to 55, remove, save and reload) always leave the same list and number as a plain reference list; the out-of-range numbers were refused");
  // Hand-checked anchor cases (the reference model above could share a misunderstanding): 12 files with the default capacity keep f3 .. f12.
  RecentFileList r;
  for (int i = 1; i <= 12; ++i) r.Add("f" + std::to_string(i));
  d8test::Check(r.Entries().size() == 10 && r.Entries().front() == "f12" && r.Entries().back() == "f3", "12 files opened keep the newest 10: f12 down to f3");
  RecentFileList u;
  u.Add("keep");
  d8test::Check(!RecentFileList::FromText("recent=a\n", u) && !RecentFileList::FromText("recent_capacity=51\nrecent=a\n", u) && !RecentFileList::FromText("recent_capacity=-1\n", u) && !RecentFileList::FromText("recent_capacity=abc\n", u) && u.Entries() == Strings({"keep"}) && u.Capacity() == 10, "saved text without a valid capacity (missing, 51, -1, not a number) is refused and leaves the list as it was");
  d8test::Check(!RecentFileList::FromText("recent_capacity=\n", u) && !RecentFileList::FromText("recent_capacity=-\n", u) && !RecentFileList::FromText("recent_capacity=1x\n", u) && !RecentFileList::FromText("recent_capacity=x1\n", u) && !RecentFileList::FromText("recent_capacity=5 5\n", u) && u.Entries() == Strings({"keep"}) && u.Capacity() == 10, "an empty, sign-only, partly numeric or spaced number is refused and leaves the list as it was");
  RecentFileList v;
  d8test::Check(RecentFileList::FromText("  # a comment line\n \n  recent_capacity =  3  \nrecent=a\n", v) && v.Capacity() == 3 && v.Entries() == Strings({"a"}), "lines without an equals sign and blanks around the key and the number are ignored: capacity 3 with file a");
  d8test::Check(RecentFileList::FromText("recent_capacity=2\nrecent=a\nrecent=b\nrecent=a\nrecent=c\n", v) && v.Entries() == Strings({"a", "b"}) && v.Capacity() == 2 && RecentFileList::FromText("recent_capacity=3\nrecent=a\nrecent=b\nrecent=a\nrecent=c\nrecent=d\n", v) && v.Entries() == Strings({"a", "b", "c"}) && RecentFileList::FromText("recent_capacity=0\nrecent=a\n", v) && v.Entries().empty() && RecentFileList::FromText("recent_capacity=50\n", v) && v.Capacity() == 50, "reading text with more files than the capacity or a repeat keeps the first ones without repeats; capacities 0 and 50 are accepted");
  d8test::Check(r.SetCapacity(2) && r.Entries() == Strings({"f12", "f11"}) && !r.SetCapacity(51) && !r.SetCapacity(-1) && r.Capacity() == 2 && r.SetCapacity(0) && r.Entries().empty() && r.SetCapacity(50) && r.Capacity() == 50, "lowering to 2 drops the oldest at once, 51 and -1 are refused, 0 and 50 are allowed");
}

// D8-BLENDER-CENSUS-1172: the memory limit of cached data.
D8_EXTRA_TEST(Sq14UxCacheMemoryLimitModel) {
  d8test::Check(FrameBytes(1920, 1080, 4, 1) == 8294400 && FrameBytes(100, 50, 3, 2) == 30000 && FrameBytes(0, 50, 3, 2) == 0 && FrameBytes(100, -1, 3, 2) == 0 && FrameBytes(100, 50, 0, 2) == 0 && FrameBytes(100, 50, 3, 0) == 0, "a frame takes width x height x channels x bytes: 1920 x 1080 x 4 x 1 = 8,294,400; 100 x 50 x 3 x 2 = 30,000; a zero or negative factor gives 0");
  d8test::Check(FramesThatFit(1000, 300) == 3 && FramesThatFit(1000, 1000) == 1 && FramesThatFit(999, 1000) == 0 && FramesThatFit(1000, 0) == 0 && FramesThatFit(0, 5) == 0, "frames that fit in the limit: floor(1000 / 300) = 3, 1 for an exact fit, 0 for 999 / 1000, 0 for a frame size of 0");
  // Model: oldest first.
  struct Item { int frame; std::uint64_t bytes; };
  std::vector<Item> model;
  std::uint64_t limit = 1000;
  FrameCache cache(limit);
  auto total = [&] { std::uint64_t t = 0; for (const Item& i : model) t += i.bytes; return t; };
  auto trim = [&] { while (total() > limit) model.erase(model.begin()); };
  Lcg rng{4242};
  bool same = true, within = true;
  int too_large = 0, replaced = 0;
  for (int step = 0; step < 700 && same; ++step) {
    const int op = rng.Next(12);
    if (op < 6) {
      const int frame = rng.Next(12);
      const std::uint64_t bytes = 50 + static_cast<std::uint64_t>(rng.Next(400));
      const auto res = cache.Put(frame, bytes);
      auto it = std::find_if(model.begin(), model.end(), [&](const Item& i) { return i.frame == frame; });
      if (bytes > limit) {
        if (res != FrameCache::PutResult::TooLarge) same = false;
        ++too_large;
      } else {
        const bool had = it != model.end();
        if (had) model.erase(it);
        model.push_back({frame, bytes});
        trim();
        if (res != (had ? FrameCache::PutResult::Replaced : FrameCache::PutResult::Stored)) same = false;
        if (had) ++replaced;
      }
    } else if (op < 8) {
      const int frame = rng.Next(12);
      auto it = std::find_if(model.begin(), model.end(), [&](const Item& i) { return i.frame == frame; });
      const bool had = it != model.end();
      if (cache.Get(frame) != had) same = false;
      if (had) { const Item x = *it; model.erase(it); model.push_back(x); }
    } else if (op == 8) {
      const int frame = rng.Next(12);
      auto it = std::find_if(model.begin(), model.end(), [&](const Item& i) { return i.frame == frame; });
      const bool had = it != model.end();
      if (cache.Evict(frame) != had) same = false;
      if (had) model.erase(it);
    } else if (op == 9) {
      limit = 100 + static_cast<std::uint64_t>(rng.Next(1500));
      cache.SetLimit(limit);
      trim();
    } else if (op == 10) {
      const int frame = rng.Next(12);
      auto it = std::find_if(model.begin(), model.end(), [&](const Item& i) { return i.frame == frame; });
      if (cache.Contains(frame) != (it != model.end())) same = false;
    } else if (rng.Next(6) == 0) {
      cache.Clear();
      model.clear();
    }
    std::vector<int> order;
    for (const Item& i : model) order.push_back(i.frame);
    if (cache.FramesOldestFirst() != order || cache.Usage() != total() || cache.Count() != model.size() || cache.Limit() != limit) same = false;
    if (cache.Usage() > cache.Limit()) within = false;
  }
  d8test::Check(same && within && too_large > 5 && replaced > 5, "700 random operations (put, get, evict, contains, new limit, clear) always leave the same frames in the same least-recently-used order, the same byte total and a total within the limit as a plain reference list");
  // Anchor by hand: limit 1000; frames of 400: put 1, 2 (800), put 3 evicts 1 (800), get 2, put 4 evicts 3 (not 2).
  FrameCache c(1000);
  c.Put(1, 400);
  c.Put(2, 400);
  c.Put(3, 400);
  d8test::Check(c.FramesOldestFirst() == std::vector<int>({2, 3}) && c.Usage() == 800 && !c.Contains(1), "limit 1000, three frames of 400: the least recently used (1) is dropped, 800 bytes stay");
  c.Get(2);
  c.Put(4, 400);
  d8test::Check(c.FramesOldestFirst() == std::vector<int>({2, 4}) && c.Usage() == 800, "after a read of 2 the next frame pushes out 3, not 2");
  d8test::Check(c.Put(9, 1001) == FrameCache::PutResult::TooLarge && c.Count() == 2 && c.Put(9, 1000) == FrameCache::PutResult::Stored && c.Count() == 1 && c.Usage() == 1000, "a frame of 1001 is refused and changes nothing; a frame of exactly 1000 fits and pushes everything else out");
  c.SetLimit(500);
  d8test::Check(c.Count() == 0 && c.Usage() == 0, "lowering the limit below the only frame drops it at once");
}

// D8-SKETCHUP-CENSUS-0258: keep a previous version of the file when saving.
D8_EXTRA_TEST(Sq14UxSaveKeepsPreviousVersion) {
  const std::string path = Temp("backup.d8");
  auto clean = [&] { for (const char* sfx : {"", ".tmp", ".v1", ".v2", ".v3"}) std::remove((path + sfx).c_str()); };
  clean();
  // The footer is checked against the bitwise CRC written in this file; the check value of "123456789" first.
  d8test::Check(RefCrc("123456789") == 0xCBF43926u && Crc32("123456789") == 0xCBF43926u, "setup: the CRC-32 of 123456789 is CBF43926 in both implementations");
  // Keep 1: the first save has nothing to back up; the second keeps the first as .v1; the third keeps the second.
  d8test::Check(SafeSave(path, "first", 1) && ReadFile(path) == Saved("first") && !fs::exists(path + ".v1") && !fs::exists(path + ".tmp"), "the first save writes the file with its footer and makes no backup");
  d8test::Check(SafeSave(path, "second", 1) && ReadFile(path) == Saved("second") && ReadFile(path + ".v1") == Saved("first") && !fs::exists(path + ".v2"), "the second save keeps the first version as .v1 (content and footer exactly as it was)");
  d8test::Check(SafeSave(path, "third", 1) && ReadFile(path) == Saved("third") && ReadFile(path + ".v1") == Saved("second") && !fs::exists(path + ".v2") && !fs::exists(path + ".tmp"), "the third save keeps the second as .v1; with one backup there is no .v2");
  // Keep 0: no backup at all.
  clean();
  d8test::Check(SafeSave(path, "a", 0) && SafeSave(path, "b", 0) && ReadFile(path) == Saved("b") && !fs::exists(path + ".v1") && !fs::exists(path + ".tmp"), "with no backup kept, saving twice leaves only the newest file");
  // Keep 2: v1 newest backup, v2 the one before.
  clean();
  SafeSave(path, "one", 2);
  SafeSave(path, "two", 2);
  SafeSave(path, "three", 2);
  SafeSave(path, "four", 2);
  d8test::Check(ReadFile(path) == Saved("four") && ReadFile(path + ".v1") == Saved("three") && ReadFile(path + ".v2") == Saved("two") && !fs::exists(path + ".v3"), "keeping 2 backups after four saves: file = four, .v1 = three, .v2 = two (one has gone)");
  const Recovered good = RecoverFile(path);
  d8test::Check(good.found && good.content == "four" && good.source == "file", "with the file intact, recovery returns the file itself (source file), not a backup");
  // A damaged current file is not kept as a backup.
  clean();
  SafeSave(path, "good1", 2);
  SafeSave(path, "good2", 2);
  WriteFile(path, "garbage without a footer");
  d8test::Check(SafeSave(path, "good3", 2) && ReadFile(path) == Saved("good3") && ReadFile(path + ".v1") == Saved("good1") && !fs::exists(path + ".v2"), "a damaged current file is replaced and not copied to .v1: the backups stay as they were");
  // Refused numbers of backups leave everything as it was.
  d8test::Check(!SafeSave(path, "x", 21) && !SafeSave(path, "x", -1) && ReadFile(path) == Saved("good3") && !fs::exists(path + ".tmp"), "21 and -1 backups are refused and the file is untouched");
  // Recovery uses the backup when the file is damaged.
  WriteFile(path, "damaged");
  const Recovered rec = RecoverFile(path);
  d8test::Check(rec.found && rec.content == "good1" && rec.source == "v1", "with the file damaged, recovery finds the previous version .v1");
  clean();
  // Recovery and damaged files: nothing there, a wrong length, a wrong CRC, a leftover temporary file, the oldest possible backup.
  const Recovered none = RecoverFile(path);
  d8test::Check(!none.found && none.content.empty() && none.source.empty(), "with no file and no backup recovery finds nothing");
  const std::string crc_abc = Hex8(RefCrc("abc"));
  WriteFile(path, "abc#dino8-save length=4 crc32=" + crc_abc + "\n");
  d8test::Check(!RecoverFile(path).found, "a footer with the wrong length is not accepted, though the CRC is right");
  WriteFile(path, "abc#dino8-save length=3 crc32=" + Hex8(RefCrc("abd")) + "\n");
  d8test::Check(!RecoverFile(path).found, "a footer with the wrong CRC is not accepted, though the length is right");
  WriteFile(path, "abc#dino8-save length=3 crc32=" + crc_abc + "\n");
  const Recovered okfile = RecoverFile(path);
  d8test::Check(okfile.found && okfile.content == "abc" && okfile.source == "file", "the same footer with the right length and CRC is accepted");
  WriteFile(path + ".tmp", "half written");
  RecoverFile(path);
  d8test::Check(!fs::exists(path + ".tmp"), "recovery removes a leftover temporary file");
  clean();
  WriteFile(path + ".v20", Saved("oldest"));
  const Recovered v20 = RecoverFile(path);
  d8test::Check(v20.found && v20.content == "oldest" && v20.source == "v20", "the oldest possible backup, .v20, is found when nothing newer is there");
  std::remove((path + ".v20").c_str());
  WriteFile(path + ".v21", Saved("too old"));
  d8test::Check(!RecoverFile(path).found, "a .v21 file is not a backup");
  std::remove((path + ".v21").c_str());
  // Saving where the file cannot be written fails.
  const std::string nowhere = (fs::temp_directory_path() / "d8_sq14_no_such_dir" / "doc.d8").string();
  d8test::Check(!SafeSave(nowhere, "x", 1) && !SafeSave(nowhere, "x", 0) && !fs::exists(nowhere), "saving into a folder that does not exist fails and leaves nothing");
  clean();
}

// D8-REVIT-CENSUS-1163: recording actions in a journal file.
D8_EXTRA_TEST(Sq14UxJournalRecordsActions) {
  const std::string path = Temp("journal.log");
  std::remove(path.c_str());
  const std::string doc = "saved document text";
  EditJournal j(path);
  d8test::Check(!j.Read().exists, "before a journal is started there is no file");
  d8test::Check(j.Begin(doc), "begin");
  EditJournal::Contents c = EditJournal(path).Read();
  d8test::Check(c.exists && c.header_ok && c.base_crc == RefCrc(doc) && c.entries.empty() && !c.damaged_tail, "a started journal names the document it belongs to by its CRC-32 and holds no action yet");
  // Every action is on disk when Append returns: read through a second object while the first is still open.
  d8test::Check(j.Append("move wall 3") && EditJournal(path).Read().entries == Strings({"move wall 3"}), "an action is in the file as soon as it is recorded");
  d8test::Check(j.Append("") && j.Append("two\nlines") && j.Append("tab\tand  blanks ") && EditJournal(path).Read().entries == Strings({"move wall 3", "", "two\nlines", "tab\tand  blanks "}) && !EditJournal(path).Read().damaged_tail, "an empty action, line breaks, tabs and blanks inside an action are recorded as they are, in order");
  // The record format: "H <8 hex>\n" then "E <length> <crc>\n<payload>\n" per action.
  const std::string text = ReadFile(path);
  const std::string expect = "H " + Hex8(RefCrc(doc)) + "\n" + "E 11 " + Hex8(RefCrc("move wall 3")) + "\nmove wall 3\n" + "E 0 " + Hex8(RefCrc("")) + "\n\n" + "E 9 " + Hex8(RefCrc("two\nlines")) + "\ntwo\nlines\n" + "E 16 " + Hex8(RefCrc("tab\tand  blanks ")) + "\ntab\tand  blanks \n";
  d8test::Check(text == expect, "the file is the header line and one record per action: E, length, CRC-32, the action");
  // A cut-off record (power loss) and a changed byte: the good actions before it still read.
  WriteFile(path, text.substr(0, text.size() - 4));
  c = EditJournal(path).Read();
  d8test::Check(c.header_ok && c.damaged_tail && c.entries == Strings({"move wall 3", "", "two\nlines"}), "with the last record cut short the first three actions read and the damage is reported");
  WriteFile(path, text.substr(0, text.size() - 1));
  c = EditJournal(path).Read();
  d8test::Check(c.header_ok && c.damaged_tail && c.entries == Strings({"move wall 3", "", "two\nlines"}), "a last record that is complete but lacks its line end is cut off too: three actions read, damage reported");
  std::string flipped = text;
  const size_t at = flipped.find("two\nlines");
  flipped[at] = 'T';
  WriteFile(path, flipped);
  c = EditJournal(path).Read();
  d8test::Check(c.damaged_tail && c.entries == Strings({"move wall 3", ""}), "a changed byte in the third action stops the reading before it: the first two read, the rest is ignored");
  // The header of the last record cut short (no line end), garbage lines, and a length that is not a number.
  const size_t last_rec = text.rfind("E 16 ");
  WriteFile(path, text.substr(0, last_rec + 6));
  c = EditJournal(path).Read();
  d8test::Check(c.header_ok && c.damaged_tail && c.entries == Strings({"move wall 3", "", "two\nlines"}), "a record whose first line is cut short is damaged: three actions read");
  WriteFile(path, text.substr(0, last_rec) + "garbage line\n");
  c = EditJournal(path).Read();
  d8test::Check(c.header_ok && c.damaged_tail && c.entries == Strings({"move wall 3", "", "two\nlines"}), "a line that is not a record is damaged: three actions read");
  WriteFile(path, text.substr(0, last_rec) + "E 1x " + Hex8(RefCrc("A")) + "\nA\n");
  c = EditJournal(path).Read();
  d8test::Check(c.header_ok && c.damaged_tail && c.entries == Strings({"move wall 3", "", "two\nlines"}), "a length that is not a number (1x) is damaged even when the CRC fits the next line: three actions read");
  WriteFile(path, text.substr(0, last_rec) + "X 5 " + Hex8(RefCrc("hello")) + "\nhello\n");
  c = EditJournal(path).Read();
  d8test::Check(c.header_ok && c.damaged_tail && c.entries == Strings({"move wall 3", "", "two\nlines"}), "a record that does not start with E is damaged even when its length and CRC fit: three actions read");
  WriteFile(path, text + "x");
  c = EditJournal(path).Read();
  d8test::Check(c.header_ok && c.damaged_tail && c.entries.size() == 4, "a stray character after the last record is reported as damage; the four actions still read");
  WriteFile(path, "H zzzzzzzz\n");
  c = EditJournal(path).Read();
  d8test::Check(c.exists && !c.header_ok && c.entries.empty(), "a header whose CRC is not hexadecimal is no header, though the file exists");
  WriteFile(path, "X 00000000\n");
  c = EditJournal(path).Read();
  d8test::Check(c.exists && !c.header_ok && c.entries.empty(), "a file without the header is not a journal");
  // Begin replaces an old journal; End removes the file.
  WriteFile(path, text);
  d8test::Check(j.Begin("another document") && EditJournal(path).Read().entries.empty() && EditJournal(path).Read().base_crc == RefCrc("another document"), "beginning again discards the old actions and names the new document");
  j.Append("x");
  j.End();
  d8test::Check(!fs::exists(path) && !EditJournal(path).Read().exists, "a clean close deletes the journal");
  // The journal is used at the next start: actions of a journal for the document found are offered, one for another document is stale.
  const std::string docpath = Temp("journal_doc.d8");
  std::remove(docpath.c_str());
  SafeSave(docpath, doc, 1);
  EditJournal k(path);
  k.Begin(doc);
  k.Append("a1");
  k.Append("a2");
  SessionRecovery s = RecoverSession(docpath, path);
  d8test::Check(s.found && s.base == doc && s.source == "file" && s.edits == Strings({"a1", "a2"}) && s.offer && !s.journal_stale, "at the next start the document and its two recorded actions are offered (source: the file)");
  WriteFile(path, "not a journal\n");
  s = RecoverSession(docpath, path);
  d8test::Check(s.found && s.base == doc && s.source == "file" && s.edits.empty() && !s.offer && !s.journal_stale, "a file that is not a journal offers nothing, the saved document is still found");
  k.Begin(doc);
  k.Append("a1");
  k.Append("a2");
  k.Begin(doc);
  s = RecoverSession(docpath, path);
  d8test::Check(s.found && s.base == doc && s.edits.empty() && !s.offer && !s.journal_stale, "a journal with no recorded action offers nothing and is not stale");
  k.Append("a1");
  k.Begin("some other state");
  k.Append("b1");
  s = RecoverSession(docpath, path);
  d8test::Check(s.found && s.edits.empty() && !s.offer && s.journal_stale, "a journal started for another document state is stale: its actions are not offered");
  std::remove(path.c_str());
  std::remove(docpath.c_str());
  std::remove((docpath + ".v1").c_str());
}

// Relative luminance and contrast ratio as WCAG 2 defines them, written out here.
double Lin(double c8) {
  const double c = c8 / 255.0;
  return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}
double Lum(Rgb c) { return 0.2126 * Lin(c.r) + 0.7152 * Lin(c.g) + 0.0722 * Lin(c.b); }
double Ratio(Rgb a, Rgb b) {
  const double la = Lum(a), lb = Lum(b);
  return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

// D8-BLENDER-REQ-0041: a high-contrast theme with adjustable line weight and scale.
D8_EXTRA_TEST(Sq14UxHighContrastThemeLineWeightScale) {
  // Every surface of the high-contrast preset: text 7:1 (WCAG AAA) and border 3:1 on the background, by the formula written in this file.
  const Theme hc = Theme::FromPreset(ThemePreset::HighContrast);
  bool aaa = true;
  double worst_text = 100, worst_border = 100;
  for (int i = 0; i < kSurfaceCount; ++i) {
    const SurfaceColours& sc = hc.Colours(static_cast<Surface>(i));
    worst_text = std::min(worst_text, Ratio(sc.text, sc.background));
    worst_border = std::min(worst_border, Ratio(sc.border, sc.background));
  }
  aaa = worst_text >= 7.0 && worst_border >= 3.0;
  d8test::Check(aaa, "every one of the six surfaces of the high-contrast theme has text at 7:1 or better and a border at 3:1 or better against its background");
  d8test::Check(hc.ContrastShortfalls(7.0, 3.0).empty(), "the theme's own contrast check lists no shortfall at 7 and 3");
  // The check is not vacuous: the independent ratio of black on white is 21, of a mid grey on white is below 4.5, and a custom theme with a weak
  // pair is reported.
  d8test::Check(std::fabs(Ratio({0, 0, 0}, {255, 255, 255}) - 21.0) < 1e-9 && Ratio({150, 150, 150}, {255, 255, 255}) < 3.0, "setup: black on white is 21:1 and grey 150 on white is below 3:1");
  Theme weak = hc;
  weak.SetColour(Surface::Menu, "text", {150, 150, 150});
  weak.SetColour(Surface::Menu, "background", {255, 255, 255});
  const auto sf = weak.ContrastShortfalls(7.0, 3.0);
  d8test::Check(sf.size() >= 1 && sf[0].surface == Surface::Menu && sf[0].role == "text", "control: a menu with grey text on white is reported as a text shortfall");
  Theme exact = hc;
  for (int i = 0; i < kSurfaceCount; ++i) {
    exact.SetColour(static_cast<Surface>(i), "background", {255, 255, 255});
    exact.SetColour(static_cast<Surface>(i), "text", {0, 0, 0});
    exact.SetColour(static_cast<Surface>(i), "border", {0, 0, 0});
  }
  d8test::Check(exact.ContrastShortfalls(21.0, 21.0).empty() && exact.ContrastShortfalls(21.5, 3.0).size() == static_cast<size_t>(kSurfaceCount), "black on white is exactly 21:1: no shortfall at a target of 21, a shortfall on every surface at 21.5");
  Theme faint = hc;
  faint.SetColour(Surface::Dialog, "border", {0, 0, 0});   // the dialog background is black: border invisible
  const auto fs = faint.ContrastShortfalls(7.0, 3.0);
  d8test::Check(fs.size() == 1 && fs[0].surface == Surface::Dialog && fs[0].role == "border" && fs[0].required == 3.0 && std::fabs(fs[0].ratio - 1.0) < 1e-12, "control: an invisible dialog border (black on black, ratio 1) is the one reported shortfall, with its required 3");
  // The theme's own luminance and contrast ratio agree with the formula written in this file, over a spread of colours (tolerance 1e-9).
  const Rgb samples[] = {{0, 0, 0}, {255, 255, 255}, {10, 10, 10}, {10, 20, 10}, {255, 255, 0}, {0, 255, 255}, {128, 128, 128}, {118, 118, 118}, {200, 30, 90}, {5, 90, 250}, {250, 250, 250}, {10, 11, 12}};
  bool agree = true;
  for (const Rgb& a : samples) {
    if (std::fabs(RelativeLuminance(a) - Lum(a)) > 1e-9) agree = false;
    for (const Rgb& b : samples) if (std::fabs(ContrastRatio(a, b) - Ratio(a, b)) > 1e-9) agree = false;
  }
  d8test::Check(agree, "the theme's relative luminance and contrast ratio equal the WCAG 2 formula written in this file for 12 colours and all their pairs");
  d8test::Check(hc.Name() == "high-contrast" && Theme::FromPreset(ThemePreset::Light).Name() == "light" && Theme::FromPreset(ThemePreset::Dark).Name() == "dark", "the presets are named high-contrast, light and dark");
  Theme edit = hc;
  d8test::Check(edit.SetColour(Surface::Panel, "text", {1, 2, 3}) && edit.Colours(Surface::Panel).text == Rgb{1, 2, 3} && !edit.SetColour(Surface::Panel, "shadow", {9, 9, 9}) && edit.Colours(Surface::Panel).text == Rgb{1, 2, 3}, "a colour of a surface can be set (the setting is reported) and a role that does not exist is refused");
  // The system asks for high contrast: follow-the-system picks it; an explicit choice does not.
  d8test::Check(ChoosePreset(ThemeChoice::FollowSystem, false, true) == ThemePreset::HighContrast && ChoosePreset(ThemeChoice::FollowSystem, true, true) == ThemePreset::HighContrast && ChoosePreset(ThemeChoice::FollowSystem, false, false) == ThemePreset::Light && ChoosePreset(ThemeChoice::FollowSystem, true, false) == ThemePreset::Dark && ChoosePreset(ThemeChoice::Dark, false, true) == ThemePreset::Dark && ChoosePreset(ThemeChoice::Light, true, true) == ThemePreset::Light, "following the system gives high contrast when the system asks for it (also when it prefers dark); light and dark are taken as chosen");
  ThemePreset p = ThemePreset::Light;
  d8test::Check(ParsePreset("High-Contrast", p) && p == ThemePreset::HighContrast && ParsePreset(" LIGHT", p) && p == ThemePreset::Light && ParsePreset("Dark ", p) && p == ThemePreset::Dark && !ParsePreset("contrast", p) && p == ThemePreset::Dark && std::string(PresetName(ThemePreset::HighContrast)) == "high-contrast", "the preset is named high-contrast");
  // The line weight and the interface scale together set the thickness of the lines (the setting itself is pinned by Sq14UxLineWeightSetting).
  LineWeight lw;
  UiScale scale;
  lw.SetPercent(200);
  scale.SetPercent(150);
  d8test::Check(lw.Pixels(1, scale) == 3 && lw.Pixels(2, scale) == 6, "a high-contrast setup of weight 200 % and scale 150 %: a 1 px line is 3 px thick, a 2 px line 6 px");
}

// D8-BLENDER-CENSUS-1064: the interface line width setting.
D8_EXTRA_TEST(Sq14UxLineWeightSetting) {
  // Line weight: 50 to 400, default 100.
  LineWeight w;
  d8test::Check(w.Percent() == 100 && LineWeight::kMinPercent == 50 && LineWeight::kMaxPercent == 400, "the line weight is 100 percent, within 50 to 400");
  d8test::Check(w.SetPercent(50) && w.Percent() == 50 && w.SetPercent(400) && w.Percent() == 400 && !w.SetPercent(49) && !w.SetPercent(401) && !w.SetPercent(0) && !w.SetPercent(-100) && w.Percent() == 400, "50 and 400 are allowed; 49, 401, 0 and -100 are refused and change nothing");
  // Pixels: base x weight / 100 x scale / 100, nearest whole pixel (halves up), at least 1.
  UiScale scale;
  LineWeight lw;
  d8test::Check(lw.Pixels(1, scale) == 1 && lw.Pixels(2, scale) == 2 && lw.Pixels(1.5, scale) == 2 && lw.Pixels(1.4, scale) == 1, "at 100 % and 100 %: a 1 px line is 1, 2 px is 2, 1.5 px is 2 (halves up), 1.4 px is 1");
  lw.SetPercent(200);
  d8test::Check(lw.Pixels(1, scale) == 2 && lw.Pixels(2, scale) == 4 && lw.Pixels(1.25, scale) == 3, "at 200 %: 1 px -> 2, 2 px -> 4, 1.25 px -> 2.5 -> 3");
  scale.SetPercent(150);
  lw.SetPercent(100);
  d8test::Check(lw.Pixels(1, scale) == 2 && lw.Pixels(2, scale) == 3 && lw.Pixels(1.2, scale) == 2, "at scale 150 %: 1 px -> 1.5 -> 2, 2 px -> 3, 1.2 px -> 1.8 -> 2");
  lw.SetPercent(150);
  scale.SetPercent(200);
  d8test::Check(lw.Pixels(2, scale) == 6 && lw.Pixels(1, scale) == 3, "weight 150 % at scale 200 %: 2 px -> 6, 1 px -> 3 (the two factors multiply)");
  lw.SetPercent(50);
  scale.SetPercent(75);
  d8test::Check(lw.Pixels(1, scale) == 1 && lw.Pixels(4, scale) == 2 && lw.Pixels(10, scale) == 4, "weight 50 % at scale 75 %: 1 px stays at least 1; 4 px -> 1.5 -> 2; 10 px -> 3.75 -> 4");
  lw.SetPercent(400);
  scale.SetPercent(300);
  d8test::Check(lw.Pixels(1, scale) == 12 && lw.Pixels(0.5, scale) == 6, "the largest weight and scale: 1 px -> 12, 0.5 px -> 6");
  d8test::Check(lw.Pixels(0, scale) == 0 && lw.Pixels(-1, scale) == 0 && lw.Pixels(std::nan(""), scale) == 0 && lw.Pixels(INFINITY, scale) == 0, "a base thickness of 0 or less, NaN or infinity gives 0");
  // Text.
  lw.SetPercent(175);
  LineWeight back;
  d8test::Check(lw.ToText() == "line_weight_percent=175\n" && LineWeight::FromText(lw.ToText(), back) && back.Percent() == 175, "the weight is saved as line_weight_percent=175 and reads back");
  LineWeight keep;
  keep.SetPercent(120);
  d8test::Check(!LineWeight::FromText("", keep) && !LineWeight::FromText("line_weight_percent=49\n", keep) && !LineWeight::FromText("line_weight_percent=401\n", keep) && !LineWeight::FromText("line_weight_percent=abc\n", keep) && !LineWeight::FromText("line_weight_percent=\n", keep) && !LineWeight::FromText("line_weight_percent=100\nline_weight_percent=100\n", keep) && !LineWeight::FromText("other=1\n", keep) && !LineWeight::FromText("line_weight_percent=-5\n", keep) && LineWeight::FromText(" line_weight_percent=50 \n", keep) && keep.Percent() == 50 && LineWeight::FromText("\n  \nline_weight_percent=120\n\n", keep) && keep.Percent() == 120, "missing, repeated, unknown, non-numeric or out-of-range text is refused; blanks around the line and blank lines before and after it are ignored; 50 and 120 read");
}

}  // namespace
