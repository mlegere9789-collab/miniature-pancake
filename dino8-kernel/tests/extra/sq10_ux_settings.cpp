// SQ10 ux squad: angle snap increment, undo step limit, shortcut files (export / save / conflict warning) (ux_settings.h).
//
// Oracles: expected values are literal tables or integer arithmetic worked out in the comments: angle snapping is checked against integer
// rounding of whole quarter-degrees (no floating point division), the undo and shortcut cases are hand-worked states of literal sequences, and
// the shortcut files are compared byte for byte with literal text.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "dino8/kernel/ux_settings.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using Strings = std::vector<std::string>;

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-SKETCHUP-CENSUS-0236: angle snap increments.
D8_EXTRA_TEST(Sq10UxAngleSnapIncrement) {
  AngleSnap a;
  d8test::Check(a.Increment() == 15.0, "the default angle snap increment is 15 degrees");
  const std::vector<double> want_presets = {90, 45, 30, 15, 10, 5, 1};
  d8test::Check(AngleSnap::Presets() == want_presets, "the presets are 90, 45, 30, 15, 10, 5 and 1 degrees, largest first");
  // Every preset and 0 are accepted; everything else is refused and leaves the increment alone.
  bool all_ok = true;
  for (double p : want_presets) all_ok = all_ok && a.SetIncrement(p) && a.Increment() == p;
  d8test::Check(all_ok, "each preset can be chosen");
  a.SetIncrement(5.0);
  bool refused = true;
  for (double bad : {20.0, -15.0, 0.5, 91.0, 89.99, 2.0, 360.0, 1e-9, -1.0, 15.0000001}) refused = refused && !a.SetIncrement(bad) && a.Increment() == 5.0;
  d8test::Check(refused, "20, -15, 0.5, 91, 89.99, 2, 360, 1e-9, -1 and 15.0000001 are refused and the increment stays 5");
  d8test::Check(!a.SetIncrement(std::nan("")) && a.Increment() == 5.0, "NaN is refused");
  d8test::Check(a.SetIncrement(0.0) && a.Increment() == 0.0, "0 (no angle snapping) is accepted");

  // Hand-worked table at 15 degrees: multiples n x 15; halves (7.5 + 15 k) go away from zero.
  a.SetIncrement(15.0);
  struct Case { double in, out; };
  const Case at15[] = {{0, 0}, {7.4, 0}, {7.5, 15}, {7.6, 15}, {22.4, 15}, {22.5, 30}, {37.5, 45}, {44.9, 45}, {45, 45}, {90, 90}, {179.9, 180}, {360, 360}, {361, 360},
                       {-7.4, 0}, {-7.5, -15}, {-22.4, -15}, {-22.5, -30}, {-37.5, -45}, {-45, -45}, {-181, -180}, {-360, -360}, {1000, 1005}};
  bool t15 = true;
  for (const Case& c : at15) t15 = t15 && std::fabs(a.Snap(c.in) - c.out) < 1e-9;
  d8test::Check(t15, "at 15 degrees: 7.4 -> 0, 7.5 -> 15, 22.5 -> 30, -7.5 -> -15, -22.5 -> -30, 44.9 -> 45, -181 -> -180, 1000 -> 1005 (halves away from zero)");
  a.SetIncrement(5.0);
  const Case at5[] = {{2.4, 0}, {2.5, 5}, {7.4, 5}, {7.5, 10}, {-2.5, -5}, {-2.4, 0}, {12.5, 15}, {-12.5, -15}, {89.9, 90}, {0.0, 0}};
  bool t5 = true;
  for (const Case& c : at5) t5 = t5 && std::fabs(a.Snap(c.in) - c.out) < 1e-9;
  d8test::Check(t5, "at 5 degrees: 2.4 -> 0, 2.5 -> 5, 7.4 -> 5, 7.5 -> 10, -2.5 -> -5, 12.5 -> 15, -12.5 -> -15");
  a.SetIncrement(1.0);
  d8test::Check(std::fabs(a.Snap(0.5) - 1.0) < 1e-12 && std::fabs(a.Snap(0.49) - 0.0) < 1e-12 && std::fabs(a.Snap(-0.5) + 1.0) < 1e-12 && std::fabs(a.Snap(33.5) - 34.0) < 1e-12 && std::fabs(a.Snap(33.49) - 33.0) < 1e-12,
                "at 1 degree: 0.5 -> 1, 0.49 -> 0, -0.5 -> -1, 33.5 -> 34, 33.49 -> 33");
  a.SetIncrement(90.0);
  d8test::Check(std::fabs(a.Snap(44.9) - 0.0) < 1e-12 && std::fabs(a.Snap(45.0) - 90.0) < 1e-12 && std::fabs(a.Snap(-45.0) + 90.0) < 1e-12 && std::fabs(a.Snap(134.9) - 90.0) < 1e-12 && std::fabs(a.Snap(135.0) - 180.0) < 1e-12,
                "at 90 degrees: 44.9 -> 0, 45 -> 90, -45 -> -90, 134.9 -> 90, 135 -> 180");

  // Property against integer arithmetic: an angle of n quarter-degrees at an increment of I whole degrees (4 I quarter-degrees) snaps to
  // sign(n) x floor((2 |n| + 4 I) / (8 I)) x 4 I quarter-degrees (round half away from zero), and is at most half an increment away.
  bool prop = true, near_half = true;
  for (double inc : want_presets) {
    a.SetIncrement(inc);
    const long long I4 = static_cast<long long>(inc) * 4;
    for (long long n = -1600; n <= 1600; ++n) {
      const long long an = n < 0 ? -n : n;
      const long long k = (2 * an + I4) / (2 * I4);
      const long long expect_q = (n < 0 ? -1 : 1) * k * I4;
      const double got = a.Snap(static_cast<double>(n) / 4.0);
      prop = prop && std::fabs(got * 4.0 - static_cast<double>(expect_q)) < 1e-6;
      near_half = near_half && std::fabs(got - static_cast<double>(n) / 4.0) <= inc / 2.0 + 1e-9;
    }
  }
  d8test::Check(prop, "for every preset and every quarter-degree from -400 to 400 the snapped angle is the integer-rounded multiple (halves away from zero)");
  d8test::Check(near_half, "the snapped angle is never more than half an increment from the angle");
  // A multiple of the increment is unchanged.
  a.SetIncrement(30.0);
  d8test::Check(a.Snap(0.0) == 0.0 && a.Snap(30.0) == 30.0 && a.Snap(-60.0) == -60.0 && a.Snap(330.0) == 330.0, "a multiple of the increment is unchanged");
  // 0 turns snapping off: the angle comes back as it is.
  a.SetIncrement(0.0);
  d8test::Check(a.Snap(7.3) == 7.3 && a.Snap(-123.456) == -123.456 && a.Snap(0.0) == 0.0, "with no snapping the angle is returned unchanged");

  // Persistence.
  AngleSnap w;
  d8test::Check(w.ToText() == "angle_snap_degrees=15\n", "the default is saved as angle_snap_degrees=15");
  w.SetIncrement(1.0);
  d8test::Check(w.ToText() == "angle_snap_degrees=1\n", "1 degree is saved as angle_snap_degrees=1");
  w.SetIncrement(0.0);
  d8test::Check(w.ToText() == "angle_snap_degrees=0\n", "no snapping is saved as angle_snap_degrees=0");
  bool rt = true;
  for (double p : {90.0, 45.0, 30.0, 15.0, 10.0, 5.0, 1.0, 0.0}) {
    AngleSnap s, r;
    s.SetIncrement(p);
    rt = rt && AngleSnap::FromText(s.ToText(), r) && r.Increment() == p;
  }
  d8test::Check(rt, "every preset and 0 read back from their saved text");
  AngleSnap keep;
  keep.SetIncrement(45.0);
  bool bad = true;
  for (const char* text : {"", "angle_snap_degrees=\n", "angle_snap_degrees=20\n", "angle_snap_degrees=abc\n", "angle_snap_degrees=15x\n", "angle_snap_degrees=-15\n", "angle_snap=15\n", "angle_snap_degrees=0.5\n", "theme=dark\n"})
    bad = bad && !AngleSnap::FromText(text, keep) && keep.Increment() == 45.0;
  d8test::Check(bad, "missing, empty, unknown, non-numeric, negative or fractional text is refused and leaves the increment alone");
  AngleSnap blanks;
  d8test::Check(AngleSnap::FromText("other=1\n angle_snap_degrees = 30 \n", blanks) && blanks.Increment() == 30.0 && AngleSnap::FromText("angle_snap_degrees=15.0\n", blanks) && blanks.Increment() == 15.0 &&
                    AngleSnap::FromText("a line without a sign\nother=1\nangle_snap_degrees=45\n", blanks) && blanks.Increment() == 45.0,
                "blanks around the key and value are ignored, other lines (also without an = sign) skipped, and 15.0 reads as 15");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-1173: the number of undo steps.
Strings Labels(const UndoHistory& h) { return h.UndoLabels(); }

D8_EXTRA_TEST(Sq10UxUndoStepLimit) {
  UndoHistory h(1000000);
  d8test::Check(h.MaxSteps() == UndoHistory::kUnlimitedSteps && UndoHistory::kUnlimitedSteps == -1 && UndoHistory::kMaxStepsSetting == 256, "by default the number of steps is unlimited (-1) and the largest setting is 256");
  for (int i = 1; i <= 40; ++i) h.Push("e" + std::to_string(i), 1);
  d8test::Check(h.UndoDepth() == 40, "without a step limit 40 small edits are all kept");
  // The setting range: -1 (unlimited) and 0..256.
  d8test::Check(!h.SetMaxSteps(-2) && !h.SetMaxSteps(257) && !h.SetMaxSteps(1000) && !h.SetMaxSteps(-100) && h.MaxSteps() == -1 && h.UndoDepth() == 40, "-2, 257, 1000 and -100 are refused and change nothing");
  d8test::Check(h.SetMaxSteps(256) && h.MaxSteps() == 256 && h.UndoDepth() == 40, "256 is the largest allowed and drops nothing here");
  // Lowering applies at once and drops the oldest first.
  d8test::Check(h.SetMaxSteps(3) && h.MaxSteps() == 3 && h.UndoDepth() == 3 && Labels(h) == Strings({"e38", "e39", "e40"}), "lowering the limit to 3 keeps the newest three edits at once");
  // Raising does not bring back what was dropped.
  d8test::Check(h.SetMaxSteps(10) && h.UndoDepth() == 3 && Labels(h) == Strings({"e38", "e39", "e40"}), "raising the limit does not restore dropped steps");
  // New edits push the oldest out past the limit.
  h.SetMaxSteps(3);
  d8test::Check(h.Push("e41", 1) == UndoHistory::PushResult::Stored && Labels(h) == Strings({"e39", "e40", "e41"}), "a fourth edit at a limit of 3 drops the oldest");
  // Undo and redo within the limit; redo entries are not counted against it.
  std::string label;
  d8test::Check(h.Undo(&label) && label == "e41" && h.Undo(&label) && label == "e40" && h.UndoDepth() == 1 && h.RedoDepth() == 2, "two undos leave 1 undo and 2 redo entries");
  d8test::Check(h.SetMaxSteps(1) && h.UndoDepth() == 1 && h.RedoDepth() == 2, "a limit of 1 with one undo entry drops nothing and does not count the redo entries");
  d8test::Check(h.SetMaxSteps(2) && h.Redo(&label) && label == "e40" && h.Redo(&label) && label == "e41" && h.UndoDepth() == 2 && Labels(h) == Strings({"e40", "e41"}) && h.RedoDepth() == 0,
                "redo never lifts the undo list above the limit: with a limit of 2, two redos on top of e39 leave only the newest two, e40 and e41");
  // A new edit ends the redo chain.
  h.Undo();
  d8test::Check(h.RedoDepth() == 1 && h.Push("n", 1) == UndoHistory::PushResult::Stored && h.RedoDepth() == 0 && Labels(h) == Strings({"e40", "n"}), "a new edit after an undo ends the redo chain");
  // Zero steps: nothing is kept.
  d8test::Check(h.SetMaxSteps(0) && h.MaxSteps() == 0 && h.UndoDepth() == 0, "a limit of 0 clears the undo list");
  d8test::Check(h.Push("z", 1) == UndoHistory::PushResult::Disabled && h.UndoDepth() == 0 && h.RedoDepth() == 0 && !h.Undo() && h.Usage() == 0, "with a limit of 0 an edit is not kept and cannot be undone");
  d8test::Check(h.SetMaxSteps(-1) && h.Push("a", 1) == UndoHistory::PushResult::Stored && h.UndoDepth() == 1, "back to unlimited, edits are kept again");
  // Limit 0 still ends a redo chain.
  UndoHistory r(1000);
  r.Push("a", 1);
  r.Push("b", 1);
  r.Undo();
  r.SetMaxSteps(0);
  d8test::Check(r.RedoDepth() == 1, "setting the limit to 0 keeps the redo entry");
  d8test::Check(r.Push("c", 1) == UndoHistory::PushResult::Disabled && r.RedoDepth() == 0, "but an edit at limit 0 ends the redo chain");

  // The step limit and the byte budget both apply. Budget 100.
  UndoHistory b(100);
  b.SetMaxSteps(3);
  for (int i = 1; i <= 5; ++i) b.Push("s" + std::to_string(i), 10);
  d8test::Check(b.UndoDepth() == 3 && Labels(b) == Strings({"s3", "s4", "s5"}) && b.Usage() == 30, "five 10-byte edits at 3 steps and budget 100 keep 3 (steps bind first)");
  UndoHistory c(100);
  c.SetMaxSteps(3);
  for (int i = 1; i <= 3; ++i) c.Push("t" + std::to_string(i), 40);
  d8test::Check(c.UndoDepth() == 2 && Labels(c) == Strings({"t2", "t3"}) && c.Usage() == 80, "three 40-byte edits at 3 steps and budget 100 keep 2 (the budget binds first)");
  d8test::Check(c.Push("big", 101) == UndoHistory::PushResult::TooLarge && c.UndoDepth() == 0, "an edit above the budget is still TooLarge and clears the history");
  UndoHistory exact(100);
  d8test::Check(exact.Push("x", 100) == UndoHistory::PushResult::Stored && exact.UndoDepth() == 1 && exact.Usage() == 100, "an edit exactly at the budget is stored and kept (usage 100 of 100)");
  // With nothing to redo Redo says so; lowering the budget when only redo entries are left drops the farthest redo entry first.
  UndoHistory redo_only(1000);
  d8test::Check(!redo_only.Redo() && !redo_only.Undo(), "with nothing to undo or redo both report false");
  redo_only.Push("a", 40);
  redo_only.Push("b", 40);
  redo_only.Undo();
  redo_only.Undo();
  d8test::Check(redo_only.UndoDepth() == 0 && redo_only.RedoDepth() == 2 && redo_only.Usage() == 80, "setup: two undos leave two redo entries (80 bytes)");
  redo_only.SetBudget(50);
  std::string next;
  d8test::Check(redo_only.RedoDepth() == 1 && redo_only.Usage() == 40 && redo_only.Redo(&next) && next == "a", "lowering the budget to 50 drops the farthest redo entry (b) and keeps the next one (a)");
  redo_only.SetBudget(10);
  d8test::Check(redo_only.UndoDepth() == 0 && redo_only.RedoDepth() == 0 && redo_only.Usage() == 0, "a budget of 10 drops the rest");
  // Redo plus undo at the 256 boundary: 300 edits at the largest setting keep the newest 256.
  UndoHistory big(1000000);
  big.SetMaxSteps(256);
  for (int i = 1; i <= 300; ++i) big.Push("k" + std::to_string(i), 1);
  d8test::Check(big.UndoDepth() == 256 && big.UndoLabels().front() == "k45" && big.UndoLabels().back() == "k300", "300 edits at 256 steps keep k45 to k300");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Shortcut files.
std::string ReadAll(const std::string& path, bool* exists = nullptr) {
  std::ifstream in(path, std::ios::binary);
  if (exists) *exists = static_cast<bool>(in);
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

void WriteAll(const std::string& path, const std::string& text) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  out << text;
}

bool Exists(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return static_cast<bool>(in);
}

ShortcutMap SampleMap() {
  ShortcutMap m;
  m.Bind("ctrl+s", "File: Save");
  m.Bind("Control+Shift+Z", "Edit: Redo");
  m.Bind("del", "Edit: Delete");
  m.Bind("Cmd+K", "Set Scale=2");   // a command may contain '='
  m.Bind("alt+F4", "App: Quit");
  return m;
}

// D8-REVIT-CENSUS-0979: export shortcuts to a file.
D8_EXTRA_TEST(Sq10UxShortcutExportFile) {
  const std::string path = "sq10_ux_shortcuts_export.txt";
  std::remove(path.c_str());
  const ShortcutMap m = SampleMap();
  // Canonical chords sorted by text: Alt+F4, Ctrl+S, Ctrl+Shift+Z, Delete, Meta+K ('A' < 'C' < 'D' < 'M'; "Ctrl+S" < "Ctrl+Shift+Z" since 'S' = 'S', then
  // '+' (43) is after the end of "Ctrl+S"... the shorter string sorts first).
  const std::string want = "Alt+F4=App: Quit\nCtrl+S=File: Save\nCtrl+Shift+Z=Edit: Redo\nDelete=Edit: Delete\nMeta+K=Set Scale=2\n";
  d8test::Check(m.SaveFile(path), "the shortcuts save");
  bool exists = false;
  const std::string got = ReadAll(path, &exists);
  d8test::Check(exists && got == want, "the file holds one chord=command line per binding, chords in canonical spelling sorted, ending in a newline, and nothing else");
  d8test::Check(got.find('\r') == std::string::npos && !Exists(path + ".tmp"), "the lines end in a bare newline and no temporary file is left behind");
  // The file reads back into an identical map.
  ShortcutMap back;
  ShortcutMap::ImportReport rep;
  d8test::Check(back.ImportFile(path, false, rep) && rep.bound == 5 && rep.replaced == 0 && rep.unchanged == 0 && rep.bad_lines.empty() && rep.conflict_lines.empty() && back.ToText() == want && back.CommandFor("meta+k") == "Set Scale=2" && back.Size() == 5,
                "the exported file imports into a fresh map as the same five bindings, the command with an = sign intact");
  // Saving replaces an existing longer file completely.
  WriteAll(path, std::string(500, 'x'));
  ShortcutMap one;
  one.Bind("F1", "Help");
  d8test::Check(one.SaveFile(path) && ReadAll(path) == "F1=Help\n", "saving over an existing longer file leaves exactly the new text, nothing of the old one");
  // An empty map is an empty file.
  ShortcutMap empty;
  d8test::Check(empty.SaveFile(path) && Exists(path) && ReadAll(path).empty(), "an empty map is saved as an empty file");
  // A path in a directory that does not exist cannot be written: false, nothing created.
  d8test::Check(!m.SaveFile("sq10_no_such_dir/sub/shortcuts.txt") && !Exists("sq10_no_such_dir/sub/shortcuts.txt") && !Exists("sq10_no_such_dir/sub/shortcuts.txt.tmp"), "a path in a missing directory is refused and no file appears");
  // A write that cannot be completed leaves the existing file as it was: here the temporary file next to it (<path>.tmp) cannot be created because a directory has that name.
  WriteAll(path, "OLD=Old command\n");
  std::filesystem::create_directory(path + ".tmp");
  d8test::Check(!m.SaveFile(path) && ReadAll(path) == "OLD=Old command\n", "a save that fails leaves the old file exactly as it was");
  std::filesystem::remove(path + ".tmp");
  // Saving onto a path that is a directory fails, and no temporary file is left behind.
  const std::string dir = "sq10_ux_shortcuts_dir";
  std::filesystem::create_directory(dir);
  d8test::Check(!m.SaveFile(dir) && std::filesystem::is_directory(dir) && !Exists(dir + ".tmp"), "saving onto a directory fails and leaves no temporary file");
  std::filesystem::remove(dir);
  d8test::Check(m.SaveFile(path) && ReadAll(path) == want, "after the failures the same save works again");
  // UTF-8 command names survive byte for byte.
  ShortcutMap u;
  u.Bind("ctrl+u", "Ansicht: Gr\xC3\xB6\xC3\x9F" "e \xE2\x82\xAC");
  ShortcutMap u2;
  ShortcutMap::ImportReport r2;
  d8test::Check(u.SaveFile(path) && ReadAll(path) == "Ctrl+U=Ansicht: Gr\xC3\xB6\xC3\x9F" "e \xE2\x82\xAC\n" && u2.ImportFile(path, false, r2) && u2.CommandFor("Ctrl+U") == "Ansicht: Gr\xC3\xB6\xC3\x9F" "e \xE2\x82\xAC", "a command with non-ASCII letters is written and read back byte for byte");
  // Exporting does not change the map.
  const std::string before = m.ToText();
  m.SaveFile(path);
  d8test::Check(m.ToText() == before && m.Size() == 5, "exporting leaves the map as it was");
  // ImportFile of a missing file fails and changes nothing.
  ShortcutMap keep;
  keep.Bind("F2", "Rename");
  ShortcutMap::ImportReport untouched;
  untouched.bound = 77;
  d8test::Check(!keep.ImportFile("sq10_no_such_file.txt", true, untouched) && untouched.bound == 77 && keep.Size() == 1 && keep.CommandFor("F2") == "Rename", "importing a missing file reports failure and changes neither the map nor the report");
  std::remove(path.c_str());
}

// D8-SKETCHUP-CENSUS-0272: save shortcuts to a file.
D8_EXTRA_TEST(Sq10UxShortcutSaveToFile) {
  const std::string a = "sq10_ux_shortcuts_a.txt", b = "sq10_ux_shortcuts_b.txt";
  std::remove(a.c_str());
  std::remove(b.c_str());
  // A user file with comments, blanks, odd spelling and a bad line; saving what was loaded writes the normalised form.
  const std::string user = "# my keys\n\n  ctrl + s  =  File: Save \nPGUP=Page up\nnot a line\nF13=Macro 13\n";
  ShortcutMap m;
  const ShortcutMap::ImportReport rep = m.Import(user, false);
  d8test::Check(rep.bound == 3 && rep.bad_lines == std::vector<int>({5}), "setup: three good lines load and line 5 is bad");
  d8test::Check(m.SaveFile(a) && ReadAll(a) == "Ctrl+S=File: Save\nF13=Macro 13\nPageUp=Page up\n", "the saved file holds only the bindings, comments, blanks and the bad line dropped, spelling canonical, sorted");
  // Two different maps give two different files; saving one never touches the other.
  ShortcutMap n;
  n.Bind("Esc", "Cancel");
  d8test::Check(n.SaveFile(b) && ReadAll(b) == "Esc=Cancel\n" && ReadAll(a) == "Ctrl+S=File: Save\nF13=Macro 13\nPageUp=Page up\n", "a second map saves to its own file and the first file is untouched");
  // Saving twice gives the same bytes.
  const std::string first = ReadAll(a);
  d8test::Check(m.SaveFile(a) && ReadAll(a) == first, "saving the same map twice gives the same file");
  // Loading the saved file through ImportFile with replace: conflicts become replacements.
  ShortcutMap other;
  other.Bind("Ctrl+S", "Something else");
  other.Bind("F5", "Refresh");
  ShortcutMap::ImportReport r2;
  d8test::Check(other.ImportFile(a, false, r2) && r2.bound == 2 && r2.conflict_lines == std::vector<int>({1}) && other.CommandFor("ctrl+s") == "Something else" && other.Size() == 4,
                "importing the file without replace skips the line whose chord is taken (line 1) and adds the other two");
  ShortcutMap::ImportReport r3;
  d8test::Check(other.ImportFile(a, true, r3) && r3.replaced == 1 && r3.unchanged == 2 && r3.bound == 0 && other.CommandFor("ctrl+s") == "File: Save" && other.CommandFor("F5") == "Refresh", "importing it with replace overwrites that one binding and keeps the others");
  // A file that cannot be created: a directory of that name.
  d8test::Check(!m.SaveFile("sq10_no_such_dir/x.txt"), "an unwritable location gives false");
  // Saved file name keeps whatever path text is given, including relative components in an existing place.
  d8test::Check(m.SaveFile("./" + b) && ReadAll(b) == first, "a path with a leading ./ is written there");
  std::remove(a.c_str());
  std::remove(b.c_str());
}

// D8-BLENDER-PAIN-0082: a conflicting binding is reported, not silently accepted.
D8_EXTRA_TEST(Sq10UxShortcutConflictWarning) {
  ShortcutMap m;
  d8test::Check(m.Bind("Ctrl+S", "File: Save") == ShortcutMap::BindResult::Bound, "setup: Ctrl+S saves");
  std::string existing = "untouched";
  d8test::Check(m.Bind("Ctrl+S", "Scene: Solo", false, &existing) == ShortcutMap::BindResult::Conflict && existing == "File: Save", "binding Ctrl+S to another command is a Conflict that names the command already using it");
  d8test::Check(m.CommandFor("Ctrl+S") == "File: Save" && m.Size() == 1 && m.ChordsFor("Scene: Solo").empty(), "the conflicting request changes nothing: only one binding, still the first command");
  // Another spelling of the same chord conflicts too.
  existing.clear();
  d8test::Check(m.Bind("control + s", "Scene: Solo", false, &existing) == ShortcutMap::BindResult::Conflict && existing == "File: Save" && m.Size() == 1, "another spelling of the same chord (control + s) is the same conflict");
  d8test::Check(m.Bind("S+Ctrl", "Scene: Solo") == ShortcutMap::BindResult::Conflict && m.Bind("Ctrl+s", "Scene: Solo") == ShortcutMap::BindResult::Conflict && m.Size() == 1, "the modifier order and the letter case of the key do not make a different chord");
  // No warning without a real conflict.
  d8test::Check(m.Bind("Ctrl+S", "File: Save") == ShortcutMap::BindResult::Unchanged && m.Size() == 1, "binding the same chord to the same command again is Unchanged, not a conflict");
  d8test::Check(m.Bind("Ctrl+Shift+S", "Scene: Solo") == ShortcutMap::BindResult::Bound && m.Bind("F2", "File: Save") == ShortcutMap::BindResult::Bound && m.ChordsFor("File: Save") == Strings({"Ctrl+S", "F2"}), "a different chord for any command, and a second chord for a command that has one, are no conflict");
  d8test::Check(m.Bind("Ctrl+Shift+S", "Scene: Solo") == ShortcutMap::BindResult::Unchanged && m.Bind("alt+s", "") == ShortcutMap::BindResult::Invalid && m.Bind("alt+s+d", "X") == ShortcutMap::BindResult::Invalid, "an empty command or an invalid chord is Invalid, not a conflict");
  // Digits and the Insert key are chords like any other, in every spelling: Ctrl+1 / Control + 1, Shift+Insert / shift+Ins.
  d8test::Check(m.Bind("ctrl+1", "View: One") == ShortcutMap::BindResult::Bound && m.Bind("Control + 1", "View: Other", false, &existing) == ShortcutMap::BindResult::Conflict && existing == "View: One" && m.CommandFor("CTRL+1") == "View: One", "the digit chord Ctrl+1 conflicts with Control + 1");
  d8test::Check(m.Bind("shift+insert", "Edit: Paste") == ShortcutMap::BindResult::Bound && m.Bind("Shift+Ins", "Edit: Other", false, &existing) == ShortcutMap::BindResult::Conflict && existing == "Edit: Paste" && m.Bind("Ctrl+12", "x") == ShortcutMap::BindResult::Invalid && m.Unbind("shift+insert") && m.Unbind("ctrl+1") && m.Size() == 3, "Shift+Insert conflicts with Shift+Ins; a two-digit key is no key");
  d8test::Check(!m.Unbind("alt+s+d") && !m.Unbind("Ctrl+Q") && m.Size() == 3 && m.CommandFor("Ctrl+S") == "File: Save", "removing an invalid chord or one that is not bound reports false and changes nothing");
  // Resolving: replace.
  existing.clear();
  d8test::Check(m.Bind("ctrl+s", "Scene: Solo", true, &existing) == ShortcutMap::BindResult::Replaced && existing == "File: Save", "with replace allowed the chord moves to the new command (Replaced) and the old command is still named");
  d8test::Check(m.CommandFor("Ctrl+S") == "Scene: Solo" && m.ChordsFor("File: Save") == Strings({"F2"}) && m.ChordsFor("Scene: Solo") == Strings({"Ctrl+S", "Ctrl+Shift+S"}) && m.Size() == 3, "afterwards the chord runs the new command, the old command keeps its other chord F2 and loses Ctrl+S");
  // Replace on a free chord is a plain bind.
  d8test::Check(m.Bind("F9", "X", true) == ShortcutMap::BindResult::Bound && m.Size() == 4, "replace allowed on a free chord simply binds it");
  // An import reports conflicts per line and skips them unless replacing.
  ShortcutMap i;
  i.Bind("Ctrl+A", "Select All");
  i.Bind("Ctrl+B", "Bold");
  const std::string file = "Ctrl+A=Archive\nCtrl+C=Copy\nctrl+b = Bold\nCtrl+B=Bookmark\n";
  ShortcutMap j = i;
  const ShortcutMap::ImportReport r = j.Import(file, false);
  d8test::Check(r.conflict_lines == std::vector<int>({1, 4}) && r.bound == 1 && r.unchanged == 1 && r.replaced == 0 && r.bad_lines.empty() && j.CommandFor("Ctrl+A") == "Select All" && j.CommandFor("Ctrl+B") == "Bold" && j.CommandFor("Ctrl+C") == "Copy",
                "importing without replace lists the conflicting lines (1 and 4), skips them, adds Ctrl+C and sees line 3 as already bound");
  ShortcutMap k = i;
  const ShortcutMap::ImportReport r2 = k.Import(file, true);
  d8test::Check(r2.conflict_lines.empty() && r2.replaced == 2 && r2.bound == 1 && r2.unchanged == 1 && k.CommandFor("Ctrl+A") == "Archive" && k.CommandFor("Ctrl+B") == "Bookmark", "importing with replace resolves both conflicts: Ctrl+A -> Archive and Ctrl+B -> Bookmark (the later line wins)");
}

}  // namespace
