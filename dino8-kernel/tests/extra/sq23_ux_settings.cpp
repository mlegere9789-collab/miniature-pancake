// SQ23 ux squad: settings and list logic of the interface.
//   D8-BLENDER-REQ-0048 warn when a hotkey is bound twice and help resolve it (ux_settings.h ShortcutMap),
//   D8-AUTOCAD-CENSUS-0248 the dark or light interface theme setting (ThemeChoice),
//   D8-ARCHICAD-CENSUS-0225 the time between automatic backups (AutosaveInterval),
//   D8-RHINO-CENSUS-0040 the number of grid divisions between major grid lines (DisplayColours::ThickEvery),
//   D8-RHINO-PAIN-0018 a long layer list draws only the visible rows (VirtualList).
//
// Oracle: every expected value is written out by hand from the plain description of the setting. The conflict test compares the text of the whole map before and
// after each refused binding; the visible rows are checked against a brute force that tests every row against the window; the backup times against the
// definition elapsed >= interval; the grid against the definition "line k is major when k is a multiple of N".
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/ux_layout.h"
#include "dino8/kernel/ux_prefs.h"
#include "dino8/kernel/ux_settings.h"
#include "dino8/kernel/ux_sq19.h"
#include "dino8/kernel/ux_theme.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;

}  // namespace

D8_EXTRA_TEST(Sq23UxShortcutConflictWarnsAndHelpsResolve) {
  ShortcutMap m;
  std::string other;
  // A first binding is made; a different command on the same chord is a conflict that names the command already there, and changes nothing.
  d8test::Check(m.Bind("Ctrl+Shift+V", "paste.special", false, &other) == ShortcutMap::BindResult::Bound && other.empty() && m.CommandFor("Ctrl+Shift+V") == "paste.special" && m.Size() == 1u, "a free chord is bound (no warning, nothing reported as existing)");
  const std::string before = m.ToText();
  d8test::Check(before == "Ctrl+Shift+V=paste.special\n", "setup: the map is the one line Ctrl+Shift+V=paste.special");
  d8test::Check(m.Bind("Ctrl+Shift+V", "view.paste", false, &other) == ShortcutMap::BindResult::Conflict && other == "paste.special", "a second command on the same chord warns (Conflict) and names paste.special");
  d8test::Check(m.ToText() == before && m.CommandFor("Ctrl+Shift+V") == "paste.special" && m.ChordsFor("view.paste").empty() && m.Size() == 1u, "the warning changes nothing: the map is the same text, the chord still has the first command");
  // The warning does not need the pointer for the other command (existing is optional).
  d8test::Check(m.Bind("Ctrl+Shift+V", "view.paste") == ShortcutMap::BindResult::Conflict && m.ToText() == before, "a conflict is reported without asking for the existing command, too");
  // Other spellings of the same chord conflict too.
  d8test::Check(m.Bind("ctrl+shift+v", "x.one") == ShortcutMap::BindResult::Conflict && m.Bind("CONTROL + SHIFT + V", "x.two") == ShortcutMap::BindResult::Conflict && m.Bind("Shift+Ctrl+V", "x.three") == ShortcutMap::BindResult::Conflict && m.Bind(" Ctrl+Shift+v ", "x.four") == ShortcutMap::BindResult::Conflict && m.ToText() == before, "ctrl+shift+v, CONTROL + SHIFT + V, Shift+Ctrl+V and a padded spelling are the same chord and conflict");
  // Chords that differ in a modifier or the key do not conflict.
  d8test::Check(m.Bind("Ctrl+V", "edit.paste") == ShortcutMap::BindResult::Bound && m.Bind("Ctrl+Alt+Shift+V", "x.five") == ShortcutMap::BindResult::Bound && m.Bind("Ctrl+Shift+B", "x.six") == ShortcutMap::BindResult::Bound && m.Bind("Shift+V", "x.seven") == ShortcutMap::BindResult::Bound && m.Size() == 5u, "Ctrl+V, Ctrl+Alt+Shift+V, Ctrl+Shift+B and Shift+V are different chords: no warning");
  // The same pair again is not a conflict.
  d8test::Check(m.Bind("ctrl+shift+v", "paste.special") == ShortcutMap::BindResult::Unchanged && m.Size() == 5u, "binding the same command to the same chord again is Unchanged, not a conflict");
  // One command may have several chords: that is no conflict, both are listed (sorted).
  d8test::Check(m.Bind("F5", "view.refresh") == ShortcutMap::BindResult::Bound && m.Bind("Ctrl+R", "view.refresh") == ShortcutMap::BindResult::Bound && m.ChordsFor("view.refresh") == std::vector<std::string>({"Ctrl+R", "F5"}), "a command on two chords: no warning, both chords listed in order");
  // Resolving by replacing: the new command takes the chord, the old command loses it, the old command's name came back in `existing`.
  other.clear();
  d8test::Check(m.Bind("Ctrl+Shift+V", "view.paste", true, &other) == ShortcutMap::BindResult::Replaced && other == "paste.special" && m.CommandFor("Ctrl+Shift+V") == "view.paste" && m.ChordsFor("paste.special").empty() && m.ChordsFor("view.paste") == std::vector<std::string>({"Ctrl+Shift+V"}) && m.Size() == 7u, "replacing: view.paste now has the chord, paste.special has none, the old command is reported");
  // Resolving by removing the other binding first.
  d8test::Check(m.Bind("F5", "view.reload") == ShortcutMap::BindResult::Conflict && m.Unbind("f5") && m.Bind("F5", "view.reload") == ShortcutMap::BindResult::Bound && m.ChordsFor("view.refresh") == std::vector<std::string>({"Ctrl+R"}) && m.CommandFor("F5") == "view.reload", "unbinding the other binding (any spelling) makes room: the same bind then works");
  // Invalid input is not a conflict.
  d8test::Check(m.Bind("Ctrl+Ctrl+V", "x") == ShortcutMap::BindResult::Invalid && m.Bind("Ctrl+", "x") == ShortcutMap::BindResult::Invalid && m.Bind("Ctrl+Shift+B", "") == ShortcutMap::BindResult::Invalid && m.Bind("Ctrl+Shift+B", "   ") == ShortcutMap::BindResult::Invalid && m.Bind("Nonsense", "x") == ShortcutMap::BindResult::Invalid && m.CommandFor("Ctrl+Shift+B") == "x.six", "a bad chord, or an empty command on a bound chord, is Invalid and nothing changes");
  // A command name is compared exactly: x.six and X.SIX are different commands, so the second one conflicts on Ctrl+Shift+B.
  d8test::Check(m.Bind("Ctrl+Shift+B", "X.SIX") == ShortcutMap::BindResult::Conflict && m.CommandFor("Ctrl+Shift+B") == "x.six", "command names are compared as written: X.SIX conflicts with x.six");
  // Import: a file that binds a chord twice. Line numbers are 1-based; comments and blank lines count as lines.
  ShortcutMap f;
  f.Bind("Ctrl+K", "link.insert");
  const std::string text = "# my keys\nCtrl+K = other.thing\nF9 = a.b\n\nF9 = c.d\nCtrl+K = link.insert\nbad line\nAlt+X = e.f\nShift+F3=no.blank\n";
  const ShortcutMap::ImportReport rep = f.Import(text, false);
  d8test::Check(rep.conflict_lines == std::vector<int>({2, 5}) && rep.bad_lines == std::vector<int>({7}) && rep.bound == 3 && rep.replaced == 0 && rep.unchanged == 1, "importing without replacing: lines 2 and 5 are conflicts, line 7 is bad, 3 lines bound (F9, Alt+X, Shift+F3 written without blanks), 1 repeated line");
  d8test::Check(f.CommandFor("Ctrl+K") == "link.insert" && f.CommandFor("F9") == "a.b" && f.CommandFor("Alt+X") == "e.f" && f.CommandFor("Shift+F3") == "no.blank" && f.Size() == 4u, "the conflicting lines were skipped: Ctrl+K keeps link.insert, F9 keeps a.b");
  // The same file importing with replacement: the later line wins and the counts say how many were replaced.
  ShortcutMap g;
  g.Bind("Ctrl+K", "link.insert");
  const ShortcutMap::ImportReport rep2 = g.Import(text, true);
  d8test::Check(rep2.conflict_lines.empty() && rep2.bad_lines == std::vector<int>({7}) && rep2.replaced == 3 && rep2.bound == 3 && rep2.unchanged == 0 && g.CommandFor("Shift+F3") == "no.blank" && g.CommandFor("Ctrl+K") == "link.insert" && g.CommandFor("F9") == "c.d", "importing with replacement: no conflicts, 3 replaced (lines 2, 5, 6), the last line for each chord wins (F9 is c.d, Ctrl+K is link.insert again)");
}

// The same chord in other spellings is the same binding; different chords are not. The oracle is the canonical spelling written out by hand for each pair.
D8_EXTRA_TEST(Sq23UxShortcutChordSpellingsAreOneBinding) {
  struct Same { const char* a; const char* b; const char* canonical; };
  const Same same[] = {
      {"Ctrl+A", "control+a", "Ctrl+A"}, {"Alt+B", "Option+b", "Alt+B"}, {"Meta+C", "Cmd+c", "Meta+C"}, {"Meta+D", "Command+D", "Meta+D"}, {"Meta+E", "Win+E", "Meta+E"},
      {"Meta+F", "Super+F", "Meta+F"}, {"Esc", "Escape", "Esc"}, {"Enter", "Return", "Enter"}, {"Delete", "Del", "Delete"}, {"Insert", "Ins", "Insert"},
      {"PageUp", "PgUp", "PageUp"}, {"PageDown", "PgDn", "PageDown"}, {"Tab", "tab", "Tab"}, {"Space", "SPACE", "Space"}, {"Backspace", "backspace", "Backspace"},
      {"Home", "home", "Home"}, {"End", "END", "End"}, {"Up", "up", "Up"}, {"Down", "DOWN", "Down"}, {"Left", "left", "Left"}, {"Right", "rIGHT", "Right"},
      {"F1", "f1", "F1"}, {"F9", "f9", "F9"}, {"F10", "f10", "F10"}, {"F19", "F19", "F19"}, {"F24", "f24", "F24"}, {"5", "5", "5"}, {"0", " 0 ", "0"}, {"z", "Z", "Z"},
      {"Ctrl+Alt+Shift+Meta+Z", "Meta+Shift+Alt+Ctrl+z", "Ctrl+Alt+Shift+Meta+Z"}, {"Shift + 7", " shift+7 ", "Shift+7"}, {"Shift+Ctrl+Home", "ctrl + shift + HOME", "Ctrl+Shift+Home"},
      {"Alt+Meta+Q", "cmd+option+q", "Alt+Meta+Q"}};
  bool spelled = true, conflicts = true, canon = true;
  for (const Same& c : same) {
    ShortcutMap m;
    if (m.Bind(c.a, "x.one") != ShortcutMap::BindResult::Bound) spelled = false;
    if (m.Bind(c.b, "x.two") != ShortcutMap::BindResult::Conflict) { conflicts = false; d8test::Check(false, (std::string("must conflict: ") + c.a + " and " + c.b).c_str()); }
    if (m.ToText() != std::string(c.canonical) + "=x.one\n" || m.CommandFor(c.b) != "x.one" || m.ChordsFor("x.one") != std::vector<std::string>({c.canonical})) { canon = false; d8test::Check(false, (std::string("canonical spelling of ") + c.a).c_str()); }
  }
  d8test::Check(spelled && conflicts && canon, "34 pairs of spellings (aliases, letter case, modifier order, blanks) are one chord: the second conflicts, and the text holds the canonical spelling");
  // Different chords never conflict: both are bound.
  const char* diff[][2] = {{"Home", "End"}, {"Up", "Down"}, {"Left", "Right"}, {"PageUp", "PageDown"}, {"Delete", "Insert"}, {"Esc", "Enter"}, {"Tab", "Space"}, {"Backspace", "Delete"}, {"F1", "F11"}, {"F2", "F12"}, {"F1", "F2"}, {"F23", "F24"}, {"A", "B"}, {"1", "2"}, {"0", "9"}, {"Ctrl+A", "Alt+A"}, {"Alt+A", "Shift+A"}, {"Shift+A", "Meta+A"}, {"Ctrl+A", "Meta+A"}, {"Ctrl+A", "A"}, {"Ctrl+Alt+A", "Ctrl+Shift+A"}, {"Ctrl+A", "Ctrl+Alt+A"}, {"F", "F6"}};
  bool distinct = true;
  for (const auto& d : diff) {
    ShortcutMap m;
    if (m.Bind(d[0], "x.one") != ShortcutMap::BindResult::Bound || m.Bind(d[1], "x.two") != ShortcutMap::BindResult::Bound || m.Size() != 2u || m.CommandFor(d[0]) != "x.one" || m.CommandFor(d[1]) != "x.two") {
      distinct = false;
      d8test::Check(false, (std::string("must be different chords: ") + d[0] + " and " + d[1]).c_str());
    }
  }
  d8test::Check(distinct, "23 pairs of different chords (other key, other modifier, an extra modifier) are both bound without a warning");
  // Spellings that are no chord are Invalid (never a conflict): numbers of function keys outside 1..24, repeated modifiers, two keys, no key, empty parts, unknown words.
  const char* invalid[] = {"F0", "F25", "F01", "F100", "F1x", "Ctrl+Ctrl+A", "Alt+Option+A", "Shift+Shift+A", "Meta+Cmd+A", "Control+Ctrl+A", "Ctrl+A+B", "A+B", "Ctrl", "Ctrl+Alt", "+", "Ctrl++A", "", "  ", "Foo", "AB", "ctrl+", "+A", "Page Up", "FF1", "Esc2", "Ctrl+Foo", "12", "Win+Super+A"};
  bool bad = true;
  for (const char* t : invalid) {
    ShortcutMap m;
    m.Bind("A", "x.one");
    m.Bind("F1", "x.two");
    if (m.Bind(t, "y") != ShortcutMap::BindResult::Invalid || m.Size() != 2u) { bad = false; d8test::Check(false, (std::string("must be invalid: ") + t).c_str()); }
  }
  d8test::Check(bad, "28 spellings that are not a chord (F0, F25, F01, repeated modifiers, two keys, no key, empty parts, unknown words) are Invalid and change nothing");
  // A spelling that is no chord is not found either.
  ShortcutMap m;
  m.Bind("Ctrl+K", "link.insert");
  d8test::Check(m.CommandFor("Ctrl+K") == "link.insert" && m.CommandFor("control+k") == "link.insert" && m.CommandFor("Ctrl+L").empty() && m.CommandFor("Ctrl+Ctrl+K").empty() && m.CommandFor("").empty() && !m.Unbind("Ctrl+Ctrl+K") && !m.Unbind("Ctrl+L") && m.Unbind(" CONTROL+k ") && m.Size() == 0u, "lookup and removal read the same spellings: control+k finds and removes Ctrl+K; Ctrl+L, a bad spelling and an empty text find nothing");
}

D8_EXTRA_TEST(Sq23UxColourThemeSettingLightDarkSystem) {
  // The three values are named light, dark, system; read in any letter case with blanks around; anything else is refused and leaves the value alone.
  d8test::Check(std::string(ThemeName(ThemeChoice::Light)) == "light" && std::string(ThemeName(ThemeChoice::Dark)) == "dark" && std::string(ThemeName(ThemeChoice::FollowSystem)) == "system", "the names are light, dark and system");
  ThemeChoice t = ThemeChoice::Light;
  d8test::Check(ParseTheme("dark", t) && t == ThemeChoice::Dark && ParseTheme(" SYSTEM\t", t) && t == ThemeChoice::FollowSystem && ParseTheme("Light", t) && t == ThemeChoice::Light && ParseTheme("DaRk", t) && t == ThemeChoice::Dark, "dark, ' SYSTEM ', Light and DaRk are read");
  t = ThemeChoice::FollowSystem;
  d8test::Check(!ParseTheme("", t) && !ParseTheme("darker", t) && !ParseTheme("da rk", t) && !ParseTheme("follow", t) && !ParseTheme("0", t) && !ParseTheme("1", t) && !ParseTheme("ligh", t) && t == ThemeChoice::FollowSystem, "empty, darker, 'da rk', follow, 0, 1 and ligh are refused and the choice stays");
  // Which colours are used: light never dark, dark always dark, system as the system says.
  d8test::Check(!UseDarkColours(ThemeChoice::Light, false) && !UseDarkColours(ThemeChoice::Light, true) && UseDarkColours(ThemeChoice::Dark, false) && UseDarkColours(ThemeChoice::Dark, true) && !UseDarkColours(ThemeChoice::FollowSystem, false) && UseDarkColours(ThemeChoice::FollowSystem, true), "light is never dark, dark is always dark, system follows what the system prefers");
  // The preset in force: light and dark as chosen even when the system asks for high contrast; system: high contrast first, else the preference.
  d8test::Check(ChoosePreset(ThemeChoice::Light, true, true) == ThemePreset::Light && ChoosePreset(ThemeChoice::Dark, false, true) == ThemePreset::Dark && ChoosePreset(ThemeChoice::Dark, false, false) == ThemePreset::Dark && ChoosePreset(ThemeChoice::Light, true, false) == ThemePreset::Light, "light and dark are taken as chosen, whatever the system says");
  d8test::Check(ChoosePreset(ThemeChoice::FollowSystem, false, true) == ThemePreset::HighContrast && ChoosePreset(ThemeChoice::FollowSystem, true, true) == ThemePreset::HighContrast && ChoosePreset(ThemeChoice::FollowSystem, true, false) == ThemePreset::Dark && ChoosePreset(ThemeChoice::FollowSystem, false, false) == ThemePreset::Light, "system gives high contrast when asked, else dark when preferred, else light");
  // The text: one line theme=<name>; it reads back for all three; other text is refused.
  d8test::Check(ThemeToText(ThemeChoice::Dark) == "theme=dark\n" && ThemeToText(ThemeChoice::Light) == "theme=light\n" && ThemeToText(ThemeChoice::FollowSystem) == "theme=system\n", "the text is theme=dark, theme=light, theme=system and a line break");
  ThemeChoice r = ThemeChoice::Light;
  d8test::Check(ThemeFromText("theme=dark\n", r) && r == ThemeChoice::Dark && ThemeFromText("theme=system", r) && r == ThemeChoice::FollowSystem && ThemeFromText("theme = LIGHT \n", r) && r == ThemeChoice::Light, "the text reads back, with any case and blanks");
  r = ThemeChoice::Dark;
  d8test::Check(!ThemeFromText("", r) && !ThemeFromText("theme=blue\n", r) && !ThemeFromText("colour=dark\n", r) && !ThemeFromText("theme=\n", r) && !ThemeFromText("dark\n", r) && r == ThemeChoice::Dark, "an empty text, theme=blue, a wrong key, an empty value and a bare word are refused and the choice stays");
  // The theme line is found among the other lines of a settings file: lines without an equals sign are skipped, the first theme line decides (a later one is not
  // looked at even when the first is unknown), a file with no theme line is refused, and a theme name as a value of another key is not a theme line.
  r = ThemeChoice::FollowSystem;
  d8test::Check(ThemeFromText("ui_scale_percent=150\nnot a setting\ntheme=dark\nrecent=x\n", r) && r == ThemeChoice::Dark && ThemeFromText("theme=light\ntheme=dark\n", r) && r == ThemeChoice::Light && ThemeFromText("# comment\n\n  theme = system  \n", r) && r == ThemeChoice::FollowSystem, "a settings file with other lines gives the theme of its first theme line");
  r = ThemeChoice::Dark;
  d8test::Check(!ThemeFromText("ui_scale_percent=150\nrecent=a\n", r) && !ThemeFromText("other=theme\n", r) && !ThemeFromText("theme=blue\ntheme=dark\n", r) && !ThemeFromText("themes=dark\n", r) && !ThemeFromText("xtheme=dark\n", r) && r == ThemeChoice::Dark, "no theme line, a theme name under another key, an unknown first theme line and near-miss keys are refused and the choice stays");
  // Round trip for each value.
  bool trip = true;
  for (ThemeChoice c : {ThemeChoice::Light, ThemeChoice::Dark, ThemeChoice::FollowSystem}) {
    ThemeChoice back = c == ThemeChoice::Dark ? ThemeChoice::Light : ThemeChoice::Dark;
    if (!ThemeFromText(ThemeToText(c), back) || back != c) trip = false;
  }
  d8test::Check(trip, "each choice reads back from its own text");
}

D8_EXTRA_TEST(Sq23UxBackupIntervalSetting) {
  AutosaveInterval a;
  // The time between automatic backups: default 10 minutes, 0 for none, up to 1440 (a day).
  d8test::Check(a.Minutes() == 10 && AutosaveInterval::kDefaultMinutes == 10 && AutosaveInterval::kMaxMinutes == 1440, "the default is 10 minutes and the longest 1440");
  d8test::Check(a.SetMinutes(0) && a.Minutes() == 0 && a.SetMinutes(1) && a.Minutes() == 1 && a.SetMinutes(1440) && a.Minutes() == 1440 && a.SetMinutes(30) && a.Minutes() == 30, "0, 1, 1440 and 30 are accepted");
  d8test::Check(!a.SetMinutes(-1) && !a.SetMinutes(1441) && !a.SetMinutes(100000) && !a.SetMinutes(-1440) && a.Minutes() == 30, "-1, 1441, 100000 and -1440 are refused and the interval stays 30");
  // Due: at 30 minutes with unsaved changes: 29.99 no, 30 yes (exactly the interval counts), 31 yes.
  d8test::Check(!a.Due(29.99, true) && a.Due(30.0, true) && a.Due(30.01, true) && a.Due(1e9, true) && !a.Due(0.0, true) && !a.Due(-5.0, true), "with changes: 29.99 minutes is not due, exactly 30 is, more is; 0 and a negative time are not");
  // Nothing to back up, or NaN: never due.
  d8test::Check(!a.Due(30.0, false) && !a.Due(1e9, false) && !a.Due(std::nan(""), true) && !a.Due(std::nan(""), false), "with no unsaved changes, or a NaN time, a backup is never due");
  // Off: never due.
  AutosaveInterval off;
  off.SetMinutes(0);
  d8test::Check(!off.Due(0, true) && !off.Due(1e9, true) && !off.Due(1e9, false), "with the interval 0 a backup is never due");
  // Minutes left.
  d8test::Check(a.MinutesLeft(12.5, true) == std::optional<double>(17.5) && a.MinutesLeft(0.0, true) == std::optional<double>(30.0) && a.MinutesLeft(30.0, true) == std::optional<double>(0.0) && a.MinutesLeft(45.0, true) == std::optional<double>(0.0) && a.MinutesLeft(-7.0, true) == std::optional<double>(30.0), "minutes left at 30: 12.5 gone leaves 17.5, nothing gone 30, 30 or more gone 0, a negative time counts as 0");
  d8test::Check(!a.MinutesLeft(12.5, false) && !off.MinutesLeft(12.5, true) && !a.MinutesLeft(std::nan(""), true), "no minutes left are given when nothing is unsaved, when backups are off, or for a NaN time");
  // A sweep: intervals 1, 10, 60, 1440; elapsed time in steps of 0.25 minutes up to two intervals; due exactly when elapsed >= interval, and then no time is left.
  bool ok = true;
  for (int iv : {1, 10, 60, 1440}) {
    AutosaveInterval s;
    s.SetMinutes(iv);
    for (int i = 0; i <= 8 * iv; ++i) {
      const double e = i * 0.25;
      const bool due = e >= iv;
      const auto left = s.MinutesLeft(e, true);
      if (s.Due(e, true) != due || !left || (due ? *left != 0.0 : *left != iv - e)) ok = false;
    }
  }
  d8test::Check(ok, "for 1, 10, 60 and 1440 minutes: due exactly when the time since the last save reaches the interval, at every quarter minute up to twice the interval");
  // Text.
  d8test::Check(a.ToText() == "autosave_minutes=30\n" && AutosaveInterval().ToText() == "autosave_minutes=10\n" && off.ToText() == "autosave_minutes=0\n", "the text is autosave_minutes=30 and a line break (10 by default, 0 for off)");
  AutosaveInterval r;
  d8test::Check(AutosaveInterval::FromText("autosave_minutes=45\n", r) && r.Minutes() == 45 && AutosaveInterval::FromText("autosave_minutes=0", r) && r.Minutes() == 0 && AutosaveInterval::FromText("autosave_minutes=1440\n", r) && r.Minutes() == 1440, "the text reads back: 45, 0 and 1440");
  d8test::Check(AutosaveInterval::FromText(" autosave_minutes = 20 ", r) && r.Minutes() == 20 && AutosaveInterval::FromText("\tautosave_minutes=\t15\t\n", r) && r.Minutes() == 15 && AutosaveInterval::FromText("autosave_minutes=5\r\n", r) && r.Minutes() == 5 && AutosaveInterval::FromText("autosave_minutes=007", r) && r.Minutes() == 7, "blanks, tabs and a carriage return around the key and the number are fine; 007 is 7");
  r.SetMinutes(7);
  const char* bad[] = {"AUTOSAVE_MINUTES=5", " =5", "autosave_minutes=5\n\n", "autosave_minutes=\n5", "autosave_minutes=1441", "autosave_minutes=-1", "autosave_minutes=ten", "autosave_minutes=1.5", "autosave_minutes=", "backup_minutes=5", "", "autosave_minutes=5\nautosave_minutes=6\n", "autosave_minutes=12345", "autosave_minutes=+5"};
  bool refused = true;
  for (const char* b : bad) if (AutosaveInterval::FromText(b, r) || r.Minutes() != 7) { refused = false; d8test::Check(false, (std::string("must be refused: ") + b).c_str()); }
  d8test::Check(refused, "values outside 0..1440, words, decimals, empty values, a wrong key and repeated lines are refused and leave the interval as it was");
}

D8_EXTRA_TEST(Sq23UxGridDivisionsBetweenMajorLines) {
  DisplayColours d;
  const Rgb major = d.ThickGridLine(), minor = d.ThinGridLine();
  d8test::Check(!(major == minor), "setup: the major and minor grid colours differ");
  // The default is 5 divisions: lines 0 and 5 are major, 1 to 4 are minor.
  d8test::Check(d.ThickEvery() == 5 && d.GridLineColour(0) == major && d.GridLineColour(5) == major && d.GridLineColour(10) == major && d.GridLineColour(1) == minor && d.GridLineColour(4) == minor && d.GridLineColour(6) == minor && d.GridLineColour(9) == minor && d.GridLineColour(11) == minor, "the default is 5: lines 0, 5 and 10 are major, 1 to 4, 6 to 9 and 11 are minor");
  // For each N: the major lines are exactly the multiples of N, so between two neighbouring major lines there are N divisions (N - 1 minor lines).
  bool ok = true, gaps = true;
  for (int n : {1, 2, 3, 4, 5, 7, 10, 25, 99, 100}) {
    d8test::Check(d.SetThickEvery(n) && d.ThickEvery() == n, (std::string("N = ") + std::to_string(n) + " is accepted").c_str());
    int last_major = -1, minors_between = 0;
    for (int k = 0; k <= 400; ++k) {
      const bool is_major = d.GridLineColour(k) == major;
      if (is_major != (k % n == 0)) ok = false;
      if (is_major) {
        if (last_major >= 0 && (k - last_major != n || minors_between != n - 1)) gaps = false;
        last_major = k;
        minors_between = 0;
      } else if (!(d.GridLineColour(k) == minor)) {
        ok = false;
      } else {
        ++minors_between;
      }
    }
  }
  d8test::Check(ok && gaps, "for N = 1, 2, 3, 4, 5, 7, 10, 25, 99, 100 the major lines are exactly the multiples of N on lines 0 to 400, N divisions apart with N - 1 minor lines between");
  // N = 1: every line is major.
  d.SetThickEvery(1);
  bool every = true;
  for (int k = 0; k < 20; ++k) if (!(d.GridLineColour(k) == major)) every = false;
  d8test::Check(every, "N = 1 makes every line major");
  // Refused: 0, negative, above 100; the value stays.
  d.SetThickEvery(8);
  d8test::Check(!d.SetThickEvery(0) && !d.SetThickEvery(-5) && !d.SetThickEvery(101) && !d.SetThickEvery(1000) && d.ThickEvery() == 8, "0, -5, 101 and 1000 are refused and the value stays 8");
  // The value is saved with the display colours and read back; a text with a value outside 1..100 is refused as a whole.
  const std::string text = d.ToText();
  d8test::Check(text.find("grid.thick_every=8\n") != std::string::npos, "the saved text has the line grid.thick_every=8");
  DisplayColours back;
  d8test::Check(DisplayColours::FromText(text, back) && back.ThickEvery() == 8 && back.GridLineColour(8) == major && back.GridLineColour(7) == minor, "the text reads back: every 8th line is major");
  std::string bad = text;
  bad.replace(bad.find("grid.thick_every=8"), 18, "grid.thick_every=0");
  DisplayColours keep;
  d8test::Check(!DisplayColours::FromText(bad, keep) && keep.ThickEvery() == 5, "a text with grid.thick_every=0 is refused and the value stays");
  bad = text;
  bad.replace(bad.find("grid.thick_every=8"), 18, "grid.thick_every=101");
  d8test::Check(!DisplayColours::FromText(bad, keep) && keep.ThickEvery() == 5, "a text with grid.thick_every=101 is refused too");
}

D8_EXTRA_TEST(Sq23UxLongLayerListDrawsOnlyTheVisibleRows) {
  // 100000 layers, rows 20 pixels high, a window 600 pixels high (30 rows), 2 rows drawn beyond each edge.
  const VirtualList big(100000, 20, 600, 2);
  const VirtualList::Range top = big.Visible(0);
  d8test::Check(top.first == 0 && top.last == 32, "at the top rows 0 to 31 are drawn (30 visible + 2 overscan below): 32 of 100000");
  // Scrolled to the row 1000 exactly: rows 1000..1029 intersect the window (20000 .. 20600), overscan gives 998 .. 1031: first 998, last (one past) 1032.
  const VirtualList::Range mid = big.Visible(20000);
  d8test::Check(mid.first == 998 && mid.last == 1032, "scrolled to row 1000: rows 998 to 1031 are drawn");
  // A quarter of a row further: the window 20005 .. 20605 touches rows 1000..1030: 998 .. 1032 -> last 1033.
  const VirtualList::Range part = big.Visible(20005);
  d8test::Check(part.first == 998 && part.last == 1033, "scrolled 5 pixels into row 1000: rows 998 to 1032 are drawn (row 1030 is touched)");
  // The number drawn does not depend on the number of rows: for 1 million rows at 7 different places it never exceeds ceil(600 / 20) + 1 + 2 x 2 = 35.
  const VirtualList huge(1000000, 20, 600, 2);
  bool bounded = true;
  for (long long s : {0LL, 1LL, 19LL, 20LL, 12345678LL, 19999000LL, 1LL << 40}) {
    const auto r = huge.Visible(s);
    if (r.last - r.first > 35 || r.last - r.first < 30) bounded = false;
  }
  d8test::Check(bounded, "for a million layers at 7 scroll places between 30 and 35 rows are drawn, never more");
  // Limits: far beyond the end is held to the last full window; negative is the top.
  const VirtualList::Range end = big.Visible(1LL << 40);
  d8test::Check(big.MaxScroll() == 100000LL * 20 - 600 && end.first == 99968 && end.last == 100000 && big.Visible(-500).first == 0 && big.Visible(-500).last == 32, "past the end the window is held to the last rows (99968 to 99999, overscan included); a negative scroll is the top");
  // Short lists and empty lists.
  const VirtualList small(10, 20, 600, 2);
  const VirtualList none(0, 20, 600, 2);
  d8test::Check(small.MaxScroll() == 0 && small.Visible(0).first == 0 && small.Visible(0).last == 10 && small.Visible(999).last == 10 && none.Visible(0).first == 0 && none.Visible(0).last == 0 && none.MaxScroll() == 0, "a list shorter than the window is drawn whole, an empty list draws nothing");
  // No overscan: exactly the rows that touch the window. Scroll 40 (row 2) shows rows 2..31 = 30 rows; scroll 25 shows 1..31.
  const VirtualList plain(1000, 20, 600, 0);
  d8test::Check(plain.Visible(40).first == 2 && plain.Visible(40).last == 32 && plain.Visible(25).first == 1 && plain.Visible(25).last == 32 && plain.Visible(0).last == 30, "without overscan scroll 40 draws rows 2 to 31, scroll 25 draws 1 to 31, scroll 0 draws 0 to 29");
  // Brute force: for every scroll from 0 to the maximum in steps of 7 pixels, the rows that intersect the window [s, s + 600) found by testing each of the 500
  // rows, widened by the overscan and held to the list, are what Visible gives.
  bool brute = true;
  for (int overscan : {0, 1, 3}) {
    const VirtualList v(500, 23, 600, overscan);
    for (long long s = 0; s <= v.MaxScroll(); s += 7) {
      int lo = -1, hi = -1;
      for (int i = 0; i < 500; ++i) {
        if (static_cast<long long>(i) * 23 < s + 600 && static_cast<long long>(i + 1) * 23 > s) { if (lo < 0) lo = i; hi = i; }
      }
      lo = lo - overscan < 0 ? 0 : lo - overscan;
      hi = hi + overscan >= 500 ? 499 : hi + overscan;
      const auto r = v.Visible(s);
      if (r.first != lo || r.last != hi + 1) brute = false;
    }
  }
  d8test::Check(brute, "for rows of 23 pixels and overscan 0, 1 and 3 the drawn rows equal the brute force for every scroll in steps of 7 pixels");
  // Row heights below 1 count as 1; negative sizes count as 0.
  const VirtualList odd(100, 0, 10, 0);
  d8test::Check(odd.Visible(0).first == 0 && odd.Visible(0).last == 10 && odd.MaxScroll() == 90 && VirtualList(-5, 20, 600, 0).Visible(0).last == 0 && VirtualList(100, 20, -600, -2).Visible(0).last == 0, "a row height of 0 counts as 1; a negative row count, window or overscan counts as 0");
  // What to redraw after a change: only the changed rows that are drawn. 10 layers renamed; the window shows rows 0..31.
  std::vector<std::string> a(100000), b;
  for (int i = 0; i < 100000; ++i) a[static_cast<size_t>(i)] = "Layer " + std::to_string(i);
  b = a;
  b[5] = "Walls";
  b[31] = "Doors";
  b[32] = "outside by one";
  b[50000] = "far away";
  d8test::Check(VirtualList::ChangedRows(a, b) == std::vector<int>({5, 31, 32, 50000}), "the changed rows are 5, 31, 32 and 50000");
  d8test::Check(big.RowsToRedraw(a, b, 0) == std::vector<int>({5, 31}), "at the top only rows 5 and 31 are redrawn (32 is one past the drawn rows, 50000 is far away)");
  d8test::Check(big.RowsToRedraw(a, b, 20000).empty() && big.RowsToRedraw(a, b, 20u * 50000 - 100) == std::vector<int>({50000}), "scrolled to row 1000 nothing is redrawn; scrolled near row 50000 only that row is");
  // The first row counts as well: renaming row 0 is a changed row and is redrawn at the top, not when scrolled far down.
  std::vector<std::string> renamed = a;
  renamed[0] = "Top layer";
  d8test::Check(VirtualList::ChangedRows(a, renamed) == std::vector<int>({0}) && big.RowsToRedraw(a, renamed, 0) == std::vector<int>({0}) && big.RowsToRedraw(a, renamed, 20000).empty(), "renaming row 0 is a changed row, redrawn at the top and not when scrolled to row 1000");
  // Rows added at the end count as changed; a shorter list counts the missing rows as changed.
  std::vector<std::string> longer = a;
  longer.push_back("new layer");
  d8test::Check(VirtualList::ChangedRows(a, longer) == std::vector<int>({100000}) && VirtualList::ChangedRows(longer, a) == std::vector<int>({100000}) && VirtualList::ChangedRows(a, a).empty(), "a row added at the end (or removed) is a changed row; equal lists have none");
}
