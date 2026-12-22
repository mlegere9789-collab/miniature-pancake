// SQ23 ux squad: the backup copy written with each save and the incremental save percentage (ux_sq23.h).
//   D8-AUTOCAD-CENSUS-0890 backup copy with each save (the .bak file), D8-AUTOCAD-CENSUS-0888 incremental save percentage.
//
// Oracle (backup): real files in a temporary folder; after each save the exact bytes of the file and of its .bak are compared with the contents the sequence
// of saves must have left (the .bak holds the version before the latest save, nothing else). Oracle (percentage): the definition "unused space is more than
// P percent of the file" evaluated in floating point as unused x 100 / total > P on small whole numbers (where the quotient is exact when it is whole), plus
// hand-picked boundary cases.
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "dino8/kernel/ux_sq23.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
namespace fs = std::filesystem;

std::string Slurp(const std::string& path, bool* exists = nullptr) {
  std::ifstream in(path, std::ios::binary);
  if (exists) *exists = static_cast<bool>(in);
  if (!in) return "";
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

bool Exists(const std::string& path) { std::error_code ec; return fs::exists(path, ec); }

fs::path TempDir(const char* leaf) {
  fs::path p = fs::temp_directory_path() / (std::string("dino8_sq23_") + leaf);
  std::error_code ec;
  fs::remove_all(p, ec);
  fs::create_directories(p, ec);
  return p;
}

}  // namespace

D8_EXTRA_TEST(Sq23UxBackupCopyWithEachSave) {
  const fs::path dir = TempDir("backup");
  const std::string f = (dir / "model.d8").string(), bak = f + ".bak";
  // First save: no earlier file, so no backup; the file holds exactly the content.
  d8test::Check(SaveWithBackup(f, "one", true) && Slurp(f) == "one" && !Exists(bak), "the first save writes the file and no .bak (there was nothing to back up)");
  // Second save: the .bak holds the first version, the file the second.
  d8test::Check(SaveWithBackup(f, "two", true) && Slurp(f) == "two" && Slurp(bak) == "one", "the second save leaves the first version in the .bak");
  // Third: the .bak is replaced by the second version (not the first, not appended).
  d8test::Check(SaveWithBackup(f, "three", true) && Slurp(f) == "three" && Slurp(bak) == "two", "the third save replaces the .bak with the second version");
  // A save with the backup off leaves the .bak alone (still "two", not "three") and replaces the file.
  d8test::Check(SaveWithBackup(f, "four", false) && Slurp(f) == "four" && Slurp(bak) == "two", "a save with the backup off replaces the file and leaves the .bak as it was");
  // Back on: the .bak is the version just before (four).
  d8test::Check(SaveWithBackup(f, "five", true) && Slurp(f) == "five" && Slurp(bak) == "four", "with the backup on again the .bak is the version before the save");
  // A shorter file after a longer one leaves nothing of the old bytes behind in either file.
  d8test::Check(SaveWithBackup(f, "6", true) && Slurp(f) == "6" && Slurp(bak) == "five" && fs::file_size(f) == 1 && fs::file_size(bak) == 4, "a shorter new version leaves no old bytes in the file (size 1) and the .bak is exactly the old version (size 4)");
  // Exact bytes: NUL, CRLF and bytes above 127 pass through unchanged in both files.
  const std::string raw = std::string("a\0b\r\n\xff\x80z", 8);
  const std::string raw2 = std::string("\0\0\n", 3);
  d8test::Check(SaveWithBackup(f, raw, true) && SaveWithBackup(f, raw2, true) && Slurp(f) == raw2 && Slurp(bak) == raw && Slurp(bak).size() == 8, "NUL, CRLF and high bytes are written exactly in the file and in the .bak");
  // An empty content is a valid version; an empty earlier version is backed up as an empty .bak.
  d8test::Check(SaveWithBackup(f, "", true) && Slurp(f).empty() && Slurp(bak) == raw2 && SaveWithBackup(f, "after-empty", true) && Slurp(f) == "after-empty" && Exists(bak) && Slurp(bak).empty(), "an empty content can be saved and an empty version is backed up as an empty .bak");
  // No backup when off and there was no file yet: no .bak appears.
  const std::string g = (dir / "other.d8").string();
  d8test::Check(SaveWithBackup(g, "x", false) && Slurp(g) == "x" && !Exists(g + ".bak") && SaveWithBackup(g, "y", false) && Slurp(g) == "y" && !Exists(g + ".bak"), "with the backup off no .bak is ever made");
  // Other files in the folder are untouched, and no other file appears (no .tmp left behind).
  int files = 0;
  for (const auto& e : fs::directory_iterator(dir)) { (void)e; ++files; }
  d8test::Check(files == 3, "the folder holds exactly model.d8, model.d8.bak and other.d8");
  // A path in a folder that does not exist: refused, nothing created, with the backup on or off.
  const std::string nope = (dir / "missing" / "m.d8").string();
  d8test::Check(!SaveWithBackup(nope, "x", true) && !SaveWithBackup(nope, "x", false) && !Exists(nope) && !Exists(nope + ".bak") && !Exists((dir / "missing").string()), "a path in a folder that does not exist is refused and nothing is created");
  // The .bak cannot be written (a folder is in its place): the save is refused and the file is as it was.
  const std::string h = (dir / "locked.d8").string();
  SaveWithBackup(h, "keep-me", false);
  std::error_code ec;
  fs::create_directory(h + ".bak", ec);
  d8test::Check(!SaveWithBackup(h, "new", true) && Slurp(h) == "keep-me", "when the .bak cannot be written the save is refused and the file keeps its content");
  // With the backup off the same save works (control: the failure was the backup).
  d8test::Check(SaveWithBackup(h, "new", false) && Slurp(h) == "new", "control: with the backup off the same save works");
  fs::remove_all(dir, ec);
}

D8_EXTRA_TEST(Sq23UxIncrementalSavePercentage) {
  IncrementalSavePolicy p;
  d8test::Check(p.Percent() == 50 && IncrementalSavePolicy::kDefaultPercent == 50, "the default is 50 percent");
  // Range 0..100 inclusive; refusals leave the value as it was.
  d8test::Check(p.SetPercent(0) && p.Percent() == 0 && p.SetPercent(100) && p.Percent() == 100 && p.SetPercent(25) && p.Percent() == 25, "0, 100 and 25 are accepted");
  d8test::Check(!p.SetPercent(-1) && p.Percent() == 25 && !p.SetPercent(101) && p.Percent() == 25 && !p.SetPercent(1000) && !p.SetPercent(-100) && p.Percent() == 25, "-1, 101, 1000 and -100 are refused and the value stays 25");
  // At 25 percent: a file of 200 bytes may hold up to 50 unused bytes (50 x 100 = 5000 = 25 x 200: exactly at the limit is fine), 51 is too much.
  d8test::Check(p.NeedsFullSave(50, 200) == std::optional<bool>(false) && p.NeedsFullSave(51, 200) == std::optional<bool>(true) && p.NeedsFullSave(49, 200) == std::optional<bool>(false) && p.NeedsFullSave(0, 200) == std::optional<bool>(false) && p.NeedsFullSave(200, 200) == std::optional<bool>(true), "at 25 percent of 200 bytes: 49 and 50 unused are fine, 51 and 200 need a full save");
  // The percentage is of the whole file: 1 of 3 is 33.3 percent (above 25, below 50); 1 of 4 is exactly 25.
  d8test::Check(p.NeedsFullSave(1, 3) == std::optional<bool>(true) && p.NeedsFullSave(1, 4) == std::optional<bool>(false) && p.NeedsFullSave(1, 5) == std::optional<bool>(false), "1 of 3 (33.3 percent) needs a full save at 25 percent; 1 of 4 (exactly 25) and 1 of 5 do not");
  // Percent 0: any unused byte forces a full save; none does not. Percent 100: never (unused cannot exceed the total).
  IncrementalSavePolicy zero, hundred;
  zero.SetPercent(0);
  hundred.SetPercent(100);
  d8test::Check(zero.NeedsFullSave(1, 1000000) == std::optional<bool>(true) && zero.NeedsFullSave(0, 1000000) == std::optional<bool>(false) && hundred.NeedsFullSave(1000, 1000) == std::optional<bool>(false) && hundred.NeedsFullSave(0, 1000) == std::optional<bool>(false), "at 0 percent one unused byte needs a full save and none does not; at 100 percent never");
  // The default (50): 50 of 100 fine, 51 of 100 not.
  const IncrementalSavePolicy d;
  d8test::Check(d.NeedsFullSave(50, 100) == std::optional<bool>(false) && d.NeedsFullSave(51, 100) == std::optional<bool>(true) && d.NeedsFullSave(1, 2) == std::optional<bool>(false) && d.NeedsFullSave(2, 3) == std::optional<bool>(true), "default 50 percent: 50 of 100 and 1 of 2 are fine; 51 of 100 and 2 of 3 are not");
  // An empty file needs nothing; sizes that make no sense are refused.
  d8test::Check(d.NeedsFullSave(0, 0) == std::optional<bool>(false) && !d.NeedsFullSave(1, 0) && !d.NeedsFullSave(-1, 10) && !d.NeedsFullSave(5, -10) && !d.NeedsFullSave(11, 10) && !d.NeedsFullSave(-1, -1), "an empty file needs no full save; a negative size or unused space above the total is refused");
  // Large files: 4e9 of 1e10 is 40 percent; 5e9 + 1 of 1e10 is above 50; sizes of 2^50 do not overflow.
  const long long big = 1LL << 50;
  d8test::Check(d.NeedsFullSave(4000000000LL, 10000000000LL) == std::optional<bool>(false) && d.NeedsFullSave(5000000001LL, 10000000000LL) == std::optional<bool>(true) && d.NeedsFullSave(big / 2, big) == std::optional<bool>(false) && d.NeedsFullSave(big / 2 + 1, big) == std::optional<bool>(true) && d.NeedsFullSave(big, big) == std::optional<bool>(true), "40 percent of 1e10 is fine, 50 percent + 1 byte is not; the same at 2^50 bytes");
  // A sweep against unused x 100 / total > P: totals 1..40, every unused count, six percentages.
  bool all = true;
  int n = 0;
  for (int pct : {0, 1, 25, 50, 99, 100}) {
    IncrementalSavePolicy q;
    q.SetPercent(pct);
    for (int total = 1; total <= 40; ++total)
      for (int unused = 0; unused <= total; ++unused) {
        const bool want = unused * 100.0 / total > pct;
        ++n;
        if (q.NeedsFullSave(unused, total) != std::optional<bool>(want)) all = false;
      }
  }
  d8test::Check(n == 6 * 860 && all, "5160 combinations of percentage, file size and unused space agree with unused x 100 / total > percentage");
  // Text.
  IncrementalSavePolicy t;
  t.SetPercent(25);
  d8test::Check(t.ToText() == "incremental_save_percent=25\n" && IncrementalSavePolicy().ToText() == "incremental_save_percent=50\n", "the text is incremental_save_percent=25 and a line break (50 by default)");
  IncrementalSavePolicy r;
  d8test::Check(IncrementalSavePolicy::FromText("incremental_save_percent=25\n", r) && r.Percent() == 25 && IncrementalSavePolicy::FromText("incremental_save_percent=0", r) && r.Percent() == 0 && IncrementalSavePolicy::FromText("incremental_save_percent=100\n", r) && r.Percent() == 100 && IncrementalSavePolicy::FromText(" incremental_save_percent = 7 ", r) && r.Percent() == 7, "the text reads back: 25, 0, 100, and 7 with blanks around");
  d8test::Check(IncrementalSavePolicy::FromText("incremental_save_percent=9\n", r) && r.Percent() == 9 && IncrementalSavePolicy::FromText("incremental_save_percent=19", r) && r.Percent() == 19 && IncrementalSavePolicy::FromText("incremental_save_percent=99\n", r) && r.Percent() == 99 && IncrementalSavePolicy::FromText("incremental_save_percent=50", r) && r.Percent() == 50 && IncrementalSavePolicy::FromText("incremental_save_percent=80", r) && r.Percent() == 80, "every digit is read: 9, 19, 99, 50 and 80");
  r.SetPercent(33);
  const char* bad[] = {"incremental_save_percent=101", "incremental_save_percent=-1", "incremental_save_percent=abc", "incremental_save_percent=5.5", "incremental_save_percent=", "incremental_save_percent=1e1", "incremental_save_percent=+5", "other=5", "", "\n", "incremental_save_percent=5\nincremental_save_percent=6\n", "incremental_save_percent=5\nx=1\n", "x\nincremental_save_percent=5", "incremental_save_percent=1 0", "incremental_save_percent=99999999999"};
  bool refused = true;
  for (const char* b : bad) if (IncrementalSavePolicy::FromText(b, r) || r.Percent() != 33) { refused = false; d8test::Check(false, (std::string("must be refused: ") + b).c_str()); }
  d8test::Check(refused, "values outside 0..100, non-numbers, missing keys, repeated or extra lines are refused and leave the value as it was");
}
