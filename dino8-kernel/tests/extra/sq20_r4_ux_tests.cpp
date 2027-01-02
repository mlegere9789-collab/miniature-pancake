// SQ20 r4 test repair, shortcut rows (ux_settings.h). Expected values are derived by hand in the comments from the documented spelling rule of a chord: modifiers in the order Ctrl, Alt, Shift,
// Meta, then exactly one key; none is an output of the code under test.
#include <string>
#include <vector>

#include "dino8/kernel/ux_settings.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;

}  // namespace

// D8-REVIT-CENSUS-0978 (import of a shortcuts file), key spellings and bad keys. Each line below is worked out by hand (line numbers are the numbers of the import report):
//  1 "ctrl+1 = one"            a digit key: bound as Ctrl+1.            2 "ctrl+12 = twelve"   two digits are no key: bad.        3 "ctrl+ = empty"  no key after the +: bad.
//  4 "ins = a1"                Insert (alias of insert): bound.         5 "shift+insert = a2" Shift+Insert: bound.
//  6 "pgup = a3"               PageUp: bound.                           7 "alt+pageup = a4"   Alt+PageUp: bound.
//  8 "pgdn = a5"               PageDown: bound.                         9 "alt+pagedown = a6" Alt+PageDown: bound.
// 10 "del = a7"                Delete: bound.                          11 "alt+delete = a8"   Alt+Delete: bound.
// 12 "return = a9"             Enter: bound.                           13 "alt+enter = a10"   Alt+Enter: bound.
// 14 "escape = a11"            Esc: bound.                             15 "alt+esc = a12"     Alt+Esc: bound.
// 16 "f24 = a13"               F24: bound.                             17 "f25 = x" 18 "f0 = x" 19 "f05 = x": numbers outside 1 to 24 or with a leading zero: bad.
// 20 "ctrl+alt = x"            no key: bad.                            21 "a+b = x" two keys: bad.                              22 "ctrl+ctrl+a = x" repeated modifier: bad.
// 23 "cmd+k = a14"             Meta+K: bound.   24 "win+k = other": the same chord Meta+K with another command: conflict.   25 "super+k = a14": the same pair again: unchanged.
// 26 to 34: home, end, tab, space, backspace, up, down, left, right: nine more keys, bound.
// So bound = 15 (lines 1, 4 to 16, 23) + 9 = 24; bad lines 2, 3, 17, 18, 19, 20, 21, 22; conflict line 24; unchanged 1 (line 25); replaced 0; the map holds 24 chords.
D8_EXTRA_TEST(Sq20R4ShortcutImportReadsKeyNamesAliasesAndRefusesMalformedKeys) {
  const std::string text =
      "ctrl+1 = one\n"
      "ctrl+12 = twelve\n"
      "ctrl+ = empty\n"
      "ins = a1\n"
      "shift+insert = a2\n"
      "pgup = a3\n"
      "alt+pageup = a4\n"
      "pgdn = a5\n"
      "alt+pagedown = a6\n"
      "del = a7\n"
      "alt+delete = a8\n"
      "return = a9\n"
      "alt+enter = a10\n"
      "escape = a11\n"
      "alt+esc = a12\n"
      "f24 = a13\n"
      "f25 = x\n"
      "f0 = x\n"
      "f05 = x\n"
      "ctrl+alt = x\n"
      "a+b = x\n"
      "ctrl+ctrl+a = x\n"
      "cmd+k = a14\n"
      "win+k = other\n"
      "super+k = a14\n"
      "home = h\n"
      "end = e\n"
      "tab = t\n"
      "space = s\n"
      "backspace = b\n"
      "up = u\n"
      "down = d\n"
      "left = l\n"
      "right = r\n";
  ShortcutMap m;
  const ShortcutMap::ImportReport r = m.Import(text, false);
  d8test::Check(r.bound == 24 && r.replaced == 0 && r.unchanged == 1 && r.bad_lines == std::vector<int>({2, 3, 17, 18, 19, 20, 21, 22}) && r.conflict_lines == std::vector<int>({24}) && m.Size() == 24,
                "import of 34 lines: 24 bound, 1 repeat, bad lines 2, 3, 17 to 22, conflict line 24");
  d8test::Check(m.CommandFor("Ctrl+1") == "one" && m.CommandFor("Ctrl+12").empty() && m.CommandFor("Insert") == "a1" && m.CommandFor("Shift+Insert") == "a2", "Ctrl+1, Insert and Shift+Insert carry their commands; Ctrl+12 is not bound");
  d8test::Check(m.CommandFor("PageUp") == "a3" && m.CommandFor("Alt+PageUp") == "a4" && m.CommandFor("PageDown") == "a5" && m.CommandFor("Alt+PageDown") == "a6", "PageUp and PageDown, plain and with Alt");
  d8test::Check(m.CommandFor("Delete") == "a7" && m.CommandFor("Alt+Delete") == "a8" && m.CommandFor("Enter") == "a9" && m.CommandFor("Alt+Enter") == "a10" && m.CommandFor("Esc") == "a11" && m.CommandFor("Alt+Esc") == "a12" && m.CommandFor("F24") == "a13",
                "Delete, Enter, Esc, each plain and with Alt, and F24");
  d8test::Check(m.CommandFor("Meta+K") == "a14" && m.CommandFor("Home") == "h" && m.CommandFor("End") == "e" && m.CommandFor("Tab") == "t" && m.CommandFor("Space") == "s" && m.CommandFor("Backspace") == "b" && m.CommandFor("Up") == "u" && m.CommandFor("Down") == "d" &&
                    m.CommandFor("Left") == "l" && m.CommandFor("Right") == "r",
                "Meta+K keeps its first command; the nine named keys carry theirs");
}

// D8-SKETCHUP-CENSUS-0269 (removing a shortcut), every spelling. A chord is removed through any spelling that reads as the same chord: the key and modifier words are case-blind, blanks around a
// word are ignored (only the words are trimmed, so a blank at either end of the whole text is ignored too), and the aliases name the same key (del Delete, ins Insert, pgup PageUp, pgdn PageDown,
// return Enter, escape Esc, cmd/command/win/super/meta Meta, control Ctrl, option Alt). The canonical text is written Ctrl, Alt, Shift, Meta order then the key; each pair below is worked out
// from that rule. A spelling that is no chord (no key, two keys, a repeated modifier also through an alias, a function key outside F1 to F24 or with a leading zero or a stray letter, a two-digit
// key, an unknown word) removes nothing, binds nothing and a blank command binds nothing.
D8_EXTRA_TEST(Sq20R4ShortcutRemoveWorksThroughEverySpellingAndRefusesWhatIsNotAChord) {
  const struct { const char* spelling; const char* canonical; } pairs[] = {
      {" ctrl + a ", "Ctrl+A"}, {"  A", "A"}, {"A  ", "A"}, {" \t Ctrl+A", "Ctrl+A"}, {"CONTROL+ALT+DEL", "Ctrl+Alt+Delete"}, {"super+shift+ctrl+alt+Esc", "Ctrl+Alt+Shift+Meta+Esc"},
      {"cmd+return", "Meta+Enter"}, {"option+space", "Alt+Space"}, {"pgup", "PageUp"}, {"PgDn", "PageDown"}, {"ins", "Insert"}, {"win+1", "Meta+1"}, {"f24", "F24"}, {"F1", "F1"},
      {"f12", "F12"}, {"escape", "Esc"}, {"tab", "Tab"}, {"backspace", "Backspace"}, {"home", "Home"}, {"end", "End"}, {"up", "Up"}, {"down", "Down"}, {"left", "Left"},
      {"right", "Right"}, {"command+k", "Meta+K"}, {"meta+z", "Meta+Z"}, {"shift+f10", "Shift+F10"}, {"ctrl+9", "Ctrl+9"}, {"ctrl+0", "Ctrl+0"}, {"f2", "F2"}, {"f20", "F20"}, {"delete", "Delete"},
      {"insert", "Insert"}, {"pageup", "PageUp"}, {"pagedown", "PageDown"}, {"enter", "Enter"}, {"esc", "Esc"}, {"space", "Space"},
  };
  bool removed_all = true;
  for (const auto& p : pairs) {
    ShortcutMap m;
    const bool bound = m.Bind(p.canonical, "cmd") == ShortcutMap::BindResult::Bound && m.Size() == 1;
    const bool gone = m.Unbind(p.spelling) && m.Size() == 0 && m.CommandFor(p.canonical).empty();
    removed_all = removed_all && bound && gone;
  }
  d8test::Check(removed_all, "39 spellings each remove the chord they name");
  const char* not_chords[] = {"", "  ", "Ctrl", "Ctrl+", "+A", "A+B", "Ctrl+Ctrl+A", "Control+Ctrl+A", "alt+option+A", "shift+Shift+A", "Meta+Cmd+A", "Ctrl+Foo", "F25", "F0", "F05", "F100", "F1F2", "f1x",
                              "AB", "12", "Ctrl+12", "Ctrl++", "Shift+Alt"};
  bool refused = true;
  ShortcutMap keep;
  keep.Bind("F5", "stay");
  for (const char* s : not_chords) {
    refused = refused && !keep.Unbind(s) && keep.Bind(s, "cmd") == ShortcutMap::BindResult::Invalid && keep.CommandFor(s).empty() && keep.Size() == 1;
  }
  d8test::Check(refused && keep.CommandFor("F5") == "stay", "23 spellings that are no chord remove nothing, bind nothing and leave F5 alone");
  d8test::Check(keep.Bind("F6", "") == ShortcutMap::BindResult::Invalid && keep.Bind("F6", " \t ") == ShortcutMap::BindResult::Invalid && keep.Bind("Ctrl+Foo", "cmd") == ShortcutMap::BindResult::Invalid && keep.Size() == 1,
                "a good chord with a blank command, and a bad chord with a good command, bind nothing");
  // Binding the same chord twice never stores it twice, and removing a chord from the middle of a sorted list keeps the others in order.
  ShortcutMap m;
  d8test::Check(m.Bind("F5", "a") == ShortcutMap::BindResult::Bound && m.Bind("F5", "a") == ShortcutMap::BindResult::Unchanged && m.Bind("f5", "b") == ShortcutMap::BindResult::Conflict && m.Size() == 1, "the same chord twice is stored once");
  d8test::Check(m.Unbind("F5") && !m.Unbind("F5") && m.Size() == 0 && m.CommandFor("F5").empty(), "after one removal nothing of F5 is left");
  m.Bind("F3", "c3");
  m.Bind("F1", "c1");
  m.Bind("F2", "c2");
  d8test::Check(m.ToText() == "F1=c1\nF2=c2\nF3=c3\n" && m.Unbind("f2") && m.ToText() == "F1=c1\nF3=c3\n" && m.Unbind("F1") && m.ToText() == "F3=c3\n" && m.Unbind("F3") && m.ToText().empty(), "three chords bound out of order list sorted; removal from the middle, the front and the end keeps the rest");
}
