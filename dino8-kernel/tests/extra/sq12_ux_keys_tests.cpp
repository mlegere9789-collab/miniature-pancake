// SQ12 ux squad: default keyboard shortcuts of the drawing window (ux_keys.h), one test per shortcut row:
//   D8-AUTOCAD-CENSUS-1383 F7 grid, -1384 F8 ortho, -1382 F6 dynamic UCS, -1377 F1 help, -1396 Ctrl+K hyperlink, -1395 Ctrl+R cycle viewports,
//   -1390 Ctrl+Shift+C copy with base point, -1386 Ctrl+4 sheet set palette.
//
// Oracle: the row statements say what each chord does; the state after every key press is written out by hand (toggles alternate, the viewport index
// follows i -> (i + 1) mod n, a paste moves every object by (target - base)). Each test also pins the whole default map as text, so a chord bound to the
// wrong command or an extra binding shows up, and runs the negative control of a nearby chord (Shift or Ctrl added, another function key) that must do nothing.
#include <string>
#include <vector>

#include "dino8/kernel/ux_keys.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using dino8::kernel::Point3d;

const char* kMapText =
    "Ctrl+4=palette.sheetset.toggle\n"
    "Ctrl+K=hyperlink.insert\n"
    "Ctrl+R=viewport.cycle\n"
    "Ctrl+Shift+C=clipboard.copy_base\n"
    "F1=help.open\n"
    "F6=ucs.dynamic.toggle\n"
    "F7=grid.toggle\n"
    "F8=ortho.toggle\n";

struct State {
  bool grid, ortho, ucs, help, sheet;
  int viewport;
  bool operator==(const State& o) const { return grid == o.grid && ortho == o.ortho && ucs == o.ucs && help == o.help && sheet == o.sheet && viewport == o.viewport; }
};
State Of(const DrawingWindow& w) { return State{w.GridOn(), w.OrthoOn(), w.DynamicUcsOn(), w.HelpOpen(), w.SheetSetOn(), w.ActiveViewport()}; }

void CheckMap(const std::string& chord, const std::string& command, const char* what) {
  d8test::Check(DefaultShortcuts().ToText() == kMapText, "the default shortcut map is exactly the eight chords");
  d8test::Check(DefaultShortcuts().CommandFor(chord) == command && DefaultShortcuts().ChordsFor(command) == std::vector<std::string>{chord}, what);
  // A chord bound to a command the window does not know does nothing and is not reported as run.
  ShortcutMap foreign;
  foreign.Bind(chord, "layer.freeze");
  DrawingWindow f(foreign, 3);
  const State before = Of(f);
  d8test::Check(f.Press(chord).empty() && Of(f) == before && !f.ClipboardHasBase() && f.HyperlinkOf(0).empty(), "a chord bound to a command the window does not know does nothing and is not reported as run");
}

// A toggle chord: pressing flips only `field` and returns the command; unrelated chords do nothing; a rebound map follows the user.
template <class Get>
void CheckToggle(const std::string& chord, const std::string& command, Get get, const std::vector<std::string>& spellings, const std::vector<std::string>& near_misses) {
  DrawingWindow w(DefaultShortcuts(), 3);
  d8test::Check(!get(w), (command + ": off at the start").c_str());
  State s = Of(w);
  bool alternate = true;
  for (int i = 0; i < 5; ++i) {
    const std::string ran = w.Press(chord);
    const bool expect_on = i % 2 == 0;
    alternate = alternate && ran == command && get(w) == expect_on;
  }
  d8test::Check(alternate, (command + ": five presses give on, off, on, off, on and each returns the command name").c_str());
  d8test::Check(get(w), (command + ": on after an odd number of presses").c_str());
  // Everything but the toggled field is as it was.
  DrawingWindow v(DefaultShortcuts(), 3);
  v.Press(chord);
  State t = Of(v);
  const State before = s;
  int differing = (t.grid != before.grid) + (t.ortho != before.ortho) + (t.ucs != before.ucs) + (t.help != before.help) + (t.sheet != before.sheet) + (t.viewport != before.viewport);
  d8test::Check(differing == 1, (command + ": one press changes exactly one piece of window state").c_str());
  // Spellings.
  bool spell = true;
  for (const std::string& sp : spellings) {
    DrawingWindow x(DefaultShortcuts(), 3);
    spell = spell && x.Press(sp) == command && get(x);
  }
  d8test::Check(spell, (command + ": other spellings of the chord work").c_str());
  // Near misses do nothing.
  bool nothing = true;
  for (const std::string& nm : near_misses) {
    DrawingWindow x(DefaultShortcuts(), 3);
    const State b = Of(x);
    nothing = nothing && x.Press(nm).empty() && Of(x) == b;
  }
  d8test::Check(nothing, (command + ": neighbouring chords are unbound and change nothing").c_str());
  // The user's map decides: without the binding nothing happens, and another chord bound to the command works.
  ShortcutMap own;
  own.Bind("Ctrl+Alt+9", command);
  DrawingWindow y(own, 3);
  d8test::Check(y.Press(chord).empty() && !get(y), (command + ": with the chord unbound in the user's map the key does nothing").c_str());
  d8test::Check(y.Press("ctrl+alt+9") == command && get(y), (command + ": and the chord the user chose does the job").c_str());
  ShortcutMap swapped;
  swapped.Bind(chord, "viewport.cycle");
  DrawingWindow z(swapped, 3);
  d8test::Check(z.Press(chord) == "viewport.cycle" && !get(z) && z.ActiveViewport() == 1, (command + ": the chord rebound to another command runs that command instead").c_str());
}

}  // namespace

D8_EXTRA_TEST(Sq12UxKeyF7TogglesGrid) {
  CheckMap("F7", "grid.toggle", "F7 is bound to grid.toggle and grid.toggle to F7 alone");
  CheckToggle("F7", "grid.toggle", [](const DrawingWindow& w) { return w.GridOn(); }, {"f7", " F7 "}, {"Shift+F7", "Ctrl+F7", "F9", "F10", "G", "Alt+F7"});
}

D8_EXTRA_TEST(Sq12UxKeyF8TogglesOrtho) {
  CheckMap("F8", "ortho.toggle", "F8 is bound to ortho.toggle and ortho.toggle to F8 alone");
  CheckToggle("F8", "ortho.toggle", [](const DrawingWindow& w) { return w.OrthoOn(); }, {"f8", "  f8"}, {"Shift+F8", "Ctrl+F8", "F9", "F11", "O"});
}

D8_EXTRA_TEST(Sq12UxKeyF6TogglesDynamicUcs) {
  CheckMap("F6", "ucs.dynamic.toggle", "F6 is bound to ucs.dynamic.toggle and that command to F6 alone");
  CheckToggle("F6", "ucs.dynamic.toggle", [](const DrawingWindow& w) { return w.DynamicUcsOn(); }, {"f6", "F6 "}, {"Shift+F6", "Ctrl+F6", "F5", "F9", "Alt+F6"});
}

D8_EXTRA_TEST(Sq12UxKeyCtrl4TogglesSheetSet) {
  CheckMap("Ctrl+4", "palette.sheetset.toggle", "Ctrl+4 is bound to palette.sheetset.toggle and that command to Ctrl+4 alone");
  CheckToggle("Ctrl+4", "palette.sheetset.toggle", [](const DrawingWindow& w) { return w.SheetSetOn(); }, {"ctrl+4", "Control+4", " CTRL + 4 "}, {"4", "Ctrl+3", "Ctrl+5", "Ctrl+Shift+4", "Alt+4"});
}

D8_EXTRA_TEST(Sq12UxKeyF1OpensHelp) {
  CheckMap("F1", "help.open", "F1 is bound to help.open and help.open to F1 alone");
  DrawingWindow w;
  d8test::Check(!w.HelpOpen() && w.HelpTopic().empty(), "help is closed at the start");
  d8test::Check(w.Press("F1") == "help.open" && w.HelpOpen() && w.HelpTopic() == "contents", "F1 with no command running opens help at the contents");
  w.SetRunningCommand("Fillet");
  d8test::Check(w.Press("f1") == "help.open" && w.HelpOpen() && w.HelpTopic() == "Fillet", "F1 while the Fillet command runs opens help on that command");
  w.SetRunningCommand("Extrude");
  w.Press("F1");
  d8test::Check(w.HelpOpen() && w.HelpTopic() == "Extrude", "pressing F1 again follows the running command (it stays open, it is not a toggle)");
  w.SetRunningCommand("");
  w.Press("F1");
  d8test::Check(w.HelpTopic() == "contents", "with the command finished the topic is the contents again");
  // Nothing else moves, and near misses do not open help.
  d8test::Check(!w.GridOn() && !w.OrthoOn() && !w.DynamicUcsOn() && !w.SheetSetOn() && w.ActiveViewport() == 0, "F1 changes nothing but the help");
  DrawingWindow x;
  d8test::Check(x.Press("Shift+F1").empty() && x.Press("Ctrl+F1").empty() && x.Press("F2").empty() && x.Press("H").empty() && !x.HelpOpen(), "Shift+F1, Ctrl+F1, F2 and H do not open help");
  ShortcutMap own;
  own.Bind("F2", "help.open");
  DrawingWindow y(own);
  d8test::Check(y.Press("F1").empty() && !y.HelpOpen() && y.Press("F2") == "help.open" && y.HelpOpen(), "help follows the user's map");
}

D8_EXTRA_TEST(Sq12UxKeyCtrlKInsertsHyperlink) {
  CheckMap("Ctrl+K", "hyperlink.insert", "Ctrl+K is bound to hyperlink.insert and that command to Ctrl+K alone");
  DrawingWindow w;
  w.SetSelection({3, 5, 5});
  const State before = Of(w);
  d8test::Check(w.Press("Ctrl+K") == "hyperlink.insert" && w.Press("ctrl+k") == "hyperlink.insert" && Of(w) == before, "Ctrl+K reports the command and changes no window state (the target is asked for)");
  d8test::Check(w.InsertHyperlink("  https://example.org/a  ") == 2, "linking a selection of objects 3, 5 and 5 again links 2 different objects");
  d8test::Check(w.HyperlinkOf(3) == "https://example.org/a" && w.HyperlinkOf(5) == "https://example.org/a", "both carry the target without the blanks around it");
  d8test::Check(w.HyperlinkOf(4).empty() && w.HyperlinkOf(1).empty() && w.HyperlinkOf(0).empty(), "an unselected object has no link");
  w.SetSelection({5, 6});
  d8test::Check(w.InsertHyperlink("file:///plans/p1.pdf") == 2 && w.HyperlinkOf(5) == "file:///plans/p1.pdf" && w.HyperlinkOf(6) == "file:///plans/p1.pdf" && w.HyperlinkOf(3) == "https://example.org/a",
                "a new link replaces the old one on object 5 and leaves object 3 alone");
  w.SetSelection({});
  d8test::Check(w.InsertHyperlink("https://x.example") == 0 && w.HyperlinkOf(3) == "https://example.org/a" && w.HyperlinkOf(6) == "file:///plans/p1.pdf", "with nothing selected nothing is linked");
  w.SetSelection({3});
  d8test::Check(w.InsertHyperlink("") == 0 && w.InsertHyperlink("   \t ") == 0 && w.HyperlinkOf(3) == "https://example.org/a", "an empty or blank target links nothing and removes nothing");
  d8test::Check(w.Press("Shift+Ctrl+K").empty() && w.Press("Ctrl+L").empty() && w.Press("K").empty(), "Ctrl+Shift+K, Ctrl+L and K are not the hyperlink chord");
  ShortcutMap own;
  own.Bind("Ctrl+H", "hyperlink.insert");
  DrawingWindow y(own);
  d8test::Check(y.Press("Ctrl+K").empty() && y.Press("Ctrl+H") == "hyperlink.insert", "the hyperlink chord follows the user's map");
}

D8_EXTRA_TEST(Sq12UxKeyCtrlRCyclesViewports) {
  CheckMap("Ctrl+R", "viewport.cycle", "Ctrl+R is bound to viewport.cycle and that command to Ctrl+R alone");
  DrawingWindow w(DefaultShortcuts(), 4);
  d8test::Check(w.ViewportCount() == 4 && w.ActiveViewport() == 0, "four viewports, the first active");
  std::vector<int> seen;
  for (int i = 0; i < 9; ++i) {
    d8test::Check(w.Press(i % 2 == 0 ? "Ctrl+R" : "ctrl+r") == "viewport.cycle", "each press returns viewport.cycle");
    seen.push_back(w.ActiveViewport());
  }
  d8test::Check(seen == std::vector<int>({1, 2, 3, 0, 1, 2, 3, 0, 1}), "nine presses visit 1, 2, 3, 0, 1, 2, 3, 0, 1: next viewport, wrapping from the last to the first");
  w.SetActiveViewport(2);
  w.Press("Ctrl+R");
  d8test::Check(w.ActiveViewport() == 3, "from viewport 2 the next is 3");
  w.SetActiveViewport(9);
  w.SetActiveViewport(-1);
  d8test::Check(w.ActiveViewport() == 3, "a viewport that does not exist cannot be made active");
  DrawingWindow one(DefaultShortcuts(), 1);
  d8test::Check(one.Press("Ctrl+R") == "viewport.cycle" && one.ActiveViewport() == 0, "with one viewport the cycle stays on it");
  DrawingWindow zero(DefaultShortcuts(), 0);
  d8test::Check(zero.ViewportCount() == 1 && zero.Press("Ctrl+R") == "viewport.cycle" && zero.ActiveViewport() == 0, "a count below 1 is taken as 1");
  DrawingWindow x(DefaultShortcuts(), 4);
  d8test::Check(x.Press("Ctrl+Shift+R").empty() && x.Press("R").empty() && x.Press("Ctrl+T").empty() && x.Press("Ctrl+Tab").empty() && x.ActiveViewport() == 0, "Ctrl+Shift+R, R, Ctrl+T and Ctrl+Tab do not cycle");
  d8test::Check(!x.GridOn() && !x.OrthoOn() && !x.DynamicUcsOn() && !x.SheetSetOn() && !x.HelpOpen(), "and nothing else changed");
  DrawingWindow y(DefaultShortcuts(), 4);
  y.Press("Ctrl+R");
  d8test::Check(!y.GridOn() && !y.OrthoOn() && !y.DynamicUcsOn() && !y.SheetSetOn() && !y.HelpOpen() && y.ActiveViewport() == 1, "cycling changes only the active viewport");
}

D8_EXTRA_TEST(Sq12UxKeyCtrlShiftCCopiesWithBasePoint) {
  CheckMap("Ctrl+Shift+C", "clipboard.copy_base", "Ctrl+Shift+C is bound to clipboard.copy_base and that command to that chord alone");
  DrawingWindow w;
  d8test::Check(!w.ClipboardHasBase() && w.PasteAt(Point3d(1, 2, 3)).empty(), "nothing copied: the clipboard has no base and a paste gives nothing");
  d8test::Check(w.Press("Ctrl+Shift+C") == "clipboard.copy_base" && w.Press("shift+ctrl+c") == "clipboard.copy_base" && w.Press("CTRL+SHIFT+C") == "clipboard.copy_base", "the chord in any order and case reports the command");
  w.CopyWithBase({{1, Point3d(1, 2, 3)}, {2, Point3d(-4, 0, 5)}}, Point3d(1, 1, 1));
  d8test::Check(w.ClipboardHasBase(), "after a copy the clipboard holds a base point");
  // Paste with the base point on (11, 1, 1): everything moves by (10, 0, 0): (11, 2, 3) and (6, 0, 5).
  auto p = w.PasteAt(Point3d(11, 1, 1));
  d8test::Check(p.size() == 2 && p[0].id == 1 && p[1].id == 2, "a paste returns the two objects, ids and order kept");
  d8test::Check(p.size() == 2 && p[0].position.x == 11 && p[0].position.y == 2 && p[0].position.z == 3 && p[1].position.x == 6 && p[1].position.y == 0 && p[1].position.z == 5, "moved by the vector from the base (1, 1, 1) to (11, 1, 1): (11, 2, 3) and (6, 0, 5)");
  // Paste in all three axes: base to (0, -3, 4) moves by (-1, -4, 3): (0, -2, 6) and (-5, -4, 8).
  p = w.PasteAt(Point3d(0, -3, 4));
  d8test::Check(p.size() == 2 && p[0].position.x == 0 && p[0].position.y == -2 && p[0].position.z == 6 && p[1].position.x == -5 && p[1].position.y == -4 && p[1].position.z == 8, "with the base on (0, -3, 4) the move is (-1, -4, 3): (0, -2, 6) and (-5, -4, 8)");
  p = w.PasteAt(Point3d(1, 1, 1));
  d8test::Check(p.size() == 2 && p[0].position.x == 1 && p[0].position.y == 2 && p[0].position.z == 3 && p[1].position.x == -4 && p[1].position.y == 0 && p[1].position.z == 5, "pasting the base on itself leaves the objects where they were");
  // The copy does not follow later edits to the arguments, and a second copy replaces the first.
  w.CopyWithBase({{9, Point3d(0, 0, 0)}}, Point3d(0, 0, 0));
  p = w.PasteAt(Point3d(5, 5, 5));
  d8test::Check(p.size() == 1 && p[0].id == 9 && p[0].position.x == 5 && p[0].position.y == 5 && p[0].position.z == 5, "a second copy replaces the first");
  w.CopyWithBase({}, Point3d(0, 0, 0));
  d8test::Check(w.ClipboardHasBase() && w.PasteAt(Point3d(1, 1, 1)).empty(), "copying an empty selection leaves a clipboard that pastes nothing");
  DrawingWindow x;
  d8test::Check(x.Press("Ctrl+C").empty() && x.Press("Ctrl+Shift+V").empty() && x.Press("Shift+C").empty() && x.Press("Ctrl+Alt+C").empty(), "Ctrl+C, Ctrl+Shift+V, Shift+C and Ctrl+Alt+C are not the copy-with-base chord");
  ShortcutMap own;
  own.Bind("Ctrl+B", "clipboard.copy_base");
  DrawingWindow y(own);
  d8test::Check(y.Press("Ctrl+Shift+C").empty() && y.Press("Ctrl+B") == "clipboard.copy_base", "the chord follows the user's map");
}
