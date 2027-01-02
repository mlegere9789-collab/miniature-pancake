// SQ16 ux squad: keyboard shortcuts, command history, crosshair, selection sets and typed offsets (ux_sq16.h).
//
// Oracles, none taken from the code under test:
//  * shortcuts: the eight default chords are the table of ux_keys.h written out here; the reset report counts are worked out by hand for each scenario;
//  * two-letter sequences: every scenario is a hand-written key script with its expected statuses at the times given;
//  * history, crosshair: counts and lengths worked out by hand (percent of the viewport side, half on each side of the cursor);
//  * typed offsets: the 3-4-5 triangle (angle atan2(3, 4) = 36.8698976458 degrees), quarter turns, and offsets of a plane whose axes are written out;
//  * ortho: components along the view axes worked out by hand.
#include <cmath>
#include <limits>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/ux_keys.h"
#include "dino8/kernel/ux_select.h"
#include "dino8/kernel/ux_sq16.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

bool NearP(const std::optional<Point3d>& p, double x, double y, double z, double tol = 1e-9) {
  return p && std::fabs(p->x - x) <= tol && std::fabs(p->y - y) <= tol && std::fabs(p->z - z) <= tol;
}

const double kNaN = std::numeric_limits<double>::quiet_NaN();
const double kInf = std::numeric_limits<double>::infinity();

struct Def { const char* chord; const char* command; };
const Def kDefaults[] = {{"F1", "help.open"}, {"F6", "ucs.dynamic.toggle"}, {"F7", "grid.toggle"}, {"F8", "ortho.toggle"},
                         {"Ctrl+K", "hyperlink.insert"}, {"Ctrl+R", "viewport.cycle"}, {"Ctrl+Shift+C", "clipboard.copy_base"}, {"Ctrl+4", "palette.sheetset.toggle"}};

bool IsExactlyDefaults(const ShortcutMap& m) {
  if (m.Size() != 8) return false;
  for (const Def& d : kDefaults) {
    if (m.CommandFor(d.chord) != d.command) return false;
    if (m.ChordsFor(d.command) != std::vector<std::string>({d.chord})) return false;
  }
  return true;
}

ShortcutMap Defaults() {
  ShortcutMap m;
  for (const Def& d : kDefaults) m.Bind(d.chord, d.command);
  return m;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-SKETCHUP-CENSUS-0270: reset all shortcuts to the default keys.
D8_EXTRA_TEST(Sq16UxResetAllShortcuts) {
  // A map the user has changed: F1 unbound, F8 given to another command, a new chord, and a second chord for a default command.
  ShortcutMap m = Defaults();
  m.Unbind("f1");
  m.Bind("F8", "my.ortho", true);
  m.Bind("Ctrl+Shift+Z", "my.undo");
  m.Bind("Ctrl+G", "grid.toggle");
  d8test::Check(!IsExactlyDefaults(m) && m.Size() == 9 && m.CommandFor("F1").empty() && m.CommandFor("F8") == "my.ortho", "the changed map differs from the defaults");
  const ResetReport r = ResetShortcuts(m);
  // Before: F6 F7 Ctrl+K Ctrl+R Ctrl+Shift+C Ctrl+4 are default (6 kept); F8=my.ortho, Ctrl+Shift+Z and Ctrl+G are not (3 removed); F1 and F8=ortho.toggle are missing (2 restored).
  d8test::Check(r.kept == 6 && r.removed == 3 && r.restored == 2, "6 bindings kept, 3 removed (F8 to my.ortho, Ctrl+Shift+Z, Ctrl+G), 2 restored (F1 and F8 to ortho.toggle)");
  d8test::Check(IsExactlyDefaults(m), "afterwards the map holds exactly the 8 default chords and commands, nothing else");
  d8test::Check(m.CommandFor("Ctrl+Shift+Z").empty() && m.CommandFor("Ctrl+G").empty() && m.ChordsFor("grid.toggle") == std::vector<std::string>({"F7"}), "the user chords are gone, grid.toggle is on F7 only");

  // The map operations the scenarios above rely on: chords are read in any letter case and with blanks, equal chords are one chord, a second command needs a replace.
  using BR = ShortcutMap::BindResult;
  ShortcutMap u;
  d8test::Check(u.Bind("ctrl+k", "x") == BR::Bound && u.Bind("Ctrl+K", "x") == BR::Unchanged && u.Bind("CTRL + k", "y") == BR::Conflict && u.CommandFor("Ctrl+K") == "x" && u.Bind("ctrl+k", "y", true) == BR::Replaced && u.CommandFor("Ctrl+K") == "y" && u.Size() == 1,
                "binding the same chord again is unchanged, another command a conflict, with replace a replacement");
  const char* bad_chords[] = {"", "  ", "Ctrl+", "Ctrl", "A+B", "F0", "F25", "F01", "12", "F1+F2", "Ctrl+Ctrl+A", "Ctrl+A+"};
  bool refused = true;
  for (const char* c : bad_chords) refused = refused && u.Bind(c, "z") == BR::Invalid && u.CommandFor(c).empty() && !u.Unbind(c);
  d8test::Check(refused && u.Bind("F1", "") == BR::Invalid && u.Bind("F1", "  ") == BR::Invalid && u.Size() == 1, "an empty chord, a chord without a key or with two keys, F0, F25, F01 and an empty command are invalid and bind nothing");
  d8test::Check(u.Bind("F24", "a") == BR::Bound && u.Bind("f10", "b") == BR::Bound && u.Bind("q", "c") == BR::Bound && u.Bind("7", "d") == BR::Bound && u.Bind("esc", "e") == BR::Bound && u.CommandFor("F24") == "a" && u.CommandFor("F10") == "b" && u.CommandFor("Q") == "c" && u.CommandFor("7") == "d" && u.CommandFor("Esc") == "e",
                "F24, f10, a letter, a digit and Esc are valid chords");
  d8test::Check(u.Unbind("F24") && !u.Unbind("F24") && !u.Unbind("F23") && u.CommandFor("F24").empty() && u.CommandFor("F11").empty() && u.Size() == 5, "a bound chord is removed once; an unbound one is not found");
  // Alternative names of the same key and modifier give the same chord, so a map holds one binding for them: written out here.
  const struct { const char* alias; const char* canonical; } names[] = {
      {"escape", "Esc"}, {"esc", "Esc"}, {"return", "Enter"}, {"enter", "Enter"}, {"tab", "Tab"}, {"space", "Space"}, {"backspace", "Backspace"}, {"del", "Delete"}, {"delete", "Delete"}, {"ins", "Insert"}, {"insert", "Insert"},
      {"home", "Home"}, {"end", "End"}, {"pgup", "PageUp"}, {"pageup", "PageUp"}, {"pgdn", "PageDown"}, {"pagedown", "PageDown"}, {"up", "Up"}, {"down", "Down"}, {"left", "Left"}, {"right", "Right"},
      {"control+a", "Ctrl+A"}, {"option+a", "Alt+A"}, {"cmd+a", "Meta+A"}, {"command+a", "Meta+A"}, {"win+a", "Meta+A"}, {"super+a", "Meta+A"}, {"meta+a", "Meta+A"}, {"shift+ctrl+alt+meta+9", "Ctrl+Alt+Shift+Meta+9"}};
  bool alias_ok = true;
  for (const auto& n : names) {
    ShortcutMap one;
    alias_ok = alias_ok && one.Bind(n.alias, "cmd") == BR::Bound && one.CommandFor(n.canonical) == "cmd" && one.Bind(n.canonical, "cmd") == BR::Unchanged && one.Size() == 1;
  }
  d8test::Check(alias_ok, "every key name and modifier name has its alternative spelling (Esc/Escape, Enter/Return, Del/Delete, Ins/Insert, PgUp/PageUp, PgDn/PageDown, Ctrl/Control, Alt/Option, Meta/Cmd/Command/Win/Super) and the modifiers come in the order Ctrl, Alt, Shift, Meta");
  ShortcutMap order;
  order.Bind("B", "b");
  order.Bind("A", "a");
  d8test::Check(order.ToText() == "A=a\nB=b\n", "the text lists the chords sorted");

  // The window follows the map.
  DrawingWindow w(m);
  d8test::Check(w.Press("F8") == "ortho.toggle" && w.OrthoOn() && w.Press("F1") == "help.open" && w.HelpOpen(), "a window built on the reset map runs F8 as ortho and F1 as help again");

  // Already default: nothing to do.
  ShortcutMap same = Defaults();
  const ResetReport r0 = ResetShortcuts(same);
  d8test::Check(r0.kept == 8 && r0.removed == 0 && r0.restored == 0 && IsExactlyDefaults(same), "resetting the defaults keeps all 8 and changes nothing");
  // Empty map: everything is restored.
  ShortcutMap empty;
  const ResetReport re = ResetShortcuts(empty);
  d8test::Check(re.kept == 0 && re.removed == 0 && re.restored == 8 && IsExactlyDefaults(empty), "resetting an empty map restores all 8");
  // Only user bindings.
  ShortcutMap user;
  user.Bind("Ctrl+1", "a");
  user.Bind("Ctrl+2", "b");
  const ResetReport ru = ResetShortcuts(user);
  d8test::Check(ru.kept == 0 && ru.removed == 2 && ru.restored == 8 && IsExactlyDefaults(user), "two user-only bindings are removed and 8 defaults restored");
  // A default command moved to another chord: the new chord goes, the old one comes back.
  ShortcutMap moved = Defaults();
  moved.Unbind("Ctrl+K");
  moved.Bind("Ctrl+L", "hyperlink.insert");
  const ResetReport rm = ResetShortcuts(moved);
  d8test::Check(rm.kept == 7 && rm.removed == 1 && rm.restored == 1 && moved.CommandFor("Ctrl+K") == "hyperlink.insert" && moved.CommandFor("Ctrl+L").empty(), "a default command moved to Ctrl+L goes back to Ctrl+K");
  // The defaults themselves are untouched by a reset of another map.
  d8test::Check(DefaultShortcuts().Size() == 8 && DefaultShortcuts().CommandFor("F8") == "ortho.toggle", "the built-in default map itself is not changed");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-REVIT-CENSUS-0980: two-letter key sequences that start commands.
D8_EXTRA_TEST(Sq16UxTwoLetterShortcuts) {
  using R = SequenceShortcuts::BindResult;
  using S = SequenceShortcuts::KeyStatus;
  SequenceShortcuts q;
  d8test::Check(q.TimeoutMs() == 1500 && q.Size() == 0 && !q.IsPending(), "a new set is empty, nothing pending, timeout 1500 ms");
  d8test::Check(q.Bind("wa", "wall.draw") == R::Bound && q.Bind("DI", "dimension") == R::Bound && q.Size() == 2, "two sequences are bound");
  d8test::Check(q.CommandFor("WA") == "wall.draw" && q.CommandFor("wA") == "wall.draw" && q.CommandFor("di") == "dimension" && q.CommandFor("DA").empty() && q.CommandFor("W").empty(), "they are found in any letter case; unbound ones and wrong lengths give nothing");
  d8test::Check(q.Bind("Wa", "wall.draw") == R::Unchanged && q.Size() == 2, "binding the same pair again is unchanged");
  d8test::Check(q.Bind("WA", "wall.other") == R::Conflict && q.CommandFor("wa") == "wall.draw", "another command on a bound sequence is a conflict and changes nothing");
  d8test::Check(q.Bind("WA", "wall.other", true) == R::Replaced && q.CommandFor("wa") == "wall.other" && q.Size() == 2, "with replace the command changes");
  q.Bind("wa", "wall.draw", true);
  const char* bad[] = {"", "W", "WAL", "W1", "1W", "W ", " W", "w-", "\xC3\xA9"};
  bool refused = true;
  for (const char* b : bad) refused = refused && q.Bind(b, "x") == R::Invalid;
  d8test::Check(refused && q.Bind("QQ", "") == R::Invalid && q.Size() == 2, "anything but exactly two ASCII letters is invalid, so is an empty command; nothing is added");
  // The ends of the alphabet and the characters next to them in ASCII.
  d8test::Check(q.Bind("aZ", "edge.az") == R::Bound && q.CommandFor("AZ") == "edge.az" && q.CommandFor("az") == "edge.az" && q.Bind("za", "edge.za") == R::Bound && q.CommandFor("ZA") == "edge.za", "a and Z, z and A are letters");
  d8test::Check(q.Bind("@A", "x") == R::Invalid && q.Bind("A@", "x") == R::Invalid && q.Bind("[A", "x") == R::Invalid && q.Bind("A[", "x") == R::Invalid && q.Bind("`a", "x") == R::Invalid && q.Bind("a`", "x") == R::Invalid &&
                    q.Bind("{a", "x") == R::Invalid && q.Bind("a{", "x") == R::Invalid, "@ [ ` and { are not letters");
  d8test::Check(q.Press('a', 100000).status == S::Pending && q.Press('z', 100010).status == S::Run && q.Press('Z', 100100).status == S::Pending && q.Press('a', 100110).status == S::Run, "the keys a, z and Z, a type those sequences");
  d8test::Check(q.Press('@', 100200).status == S::NoMatch && q.Press('[', 100210).status == S::NoMatch && q.Press('`', 100220).status == S::NoMatch && q.Press('{', 100230).status == S::NoMatch && !q.IsPending(), "@ [ ` and { start nothing");
  d8test::Check(q.Unbind("AZ") && q.Unbind("za") && q.Size() == 2, "the two edge sequences are removed again");
  d8test::Check(q.ToText() == "DI=dimension\nWA=wall.draw\n", "the text lists the upper-case sequences sorted");

  // Typing: W then A runs the command.
  SequenceShortcuts::KeyResult k = q.Press('w', 0);
  d8test::Check(k.status == S::Pending && q.IsPending() && k.command.empty(), "W starts a sequence: pending");
  k = q.Press('a', 100);
  d8test::Check(k.status == S::Run && k.command == "wall.draw" && !q.IsPending(), "A completes it: wall.draw runs and nothing is pending");
  k = q.Press('D', 1000);
  d8test::Check(k.status == S::Pending, "capital D starts a sequence");
  k = q.Press('I', 1001);
  d8test::Check(k.status == S::Run && k.command == "dimension", "capital I completes it");
  // A key that starts no sequence.
  k = q.Press('z', 2000);
  d8test::Check(k.status == S::NoMatch && !q.IsPending(), "Z starts no sequence: no match, nothing pending");
  k = q.Press('a', 2001);
  d8test::Check(k.status == S::NoMatch && !q.IsPending(), "A alone does nothing");
  // A second key that does not complete a bound sequence ends the attempt and is not read again as a first key.
  q.Bind("XQ", "cmd.x");
  q.Press('w', 3000);
  k = q.Press('x', 3010);
  d8test::Check(k.status == S::NoMatch && !q.IsPending(), "W then X: WX is not bound, no match, nothing pending");
  k = q.Press('q', 3020);
  d8test::Check(k.status == S::NoMatch && k.command.empty(), "the X was dropped, so a following Q does not complete XQ");
  q.Press('w', 3100);
  k = q.Press('w', 3110);
  d8test::Check(k.status == S::NoMatch && !q.IsPending(), "W then W: WW is not bound, no match, and the second W is dropped as well");
  // A key that is not a letter cancels.
  q.Press('d', 4000);
  k = q.Press('1', 4010);
  d8test::Check(k.status == S::NoMatch && !q.IsPending(), "a digit after D cancels the sequence");
  k = q.Press('i', 4020);
  d8test::Check(k.status == S::NoMatch, "and the I that follows is a lone key");
  q.Press('d', 4100);
  k = q.Press(' ', 4101);
  d8test::Check(k.status == S::NoMatch && !q.IsPending(), "a space cancels as well");

  // The time allowed between the two keys: exactly 1500 ms still counts, 1501 does not.
  q.Press('d', 10000);
  k = q.Press('i', 11500);
  d8test::Check(k.status == S::Run && k.command == "dimension", "1500 ms after the first key the second still completes the sequence");
  q.Press('d', 20000);
  k = q.Press('i', 21501);
  d8test::Check(k.status == S::NoMatch && !q.IsPending(), "1501 ms later the attempt has timed out; the I is read as a first key and starts nothing");
  q.Press('d', 30000);
  k = q.Press('d', 31501);
  d8test::Check(k.status == S::Pending && q.IsPending(), "after a timeout the new key is read as a first key: D starts a new sequence");
  k = q.Press('i', 31600);
  d8test::Check(k.status == S::Run && k.command == "dimension", "which completes normally");
  d8test::Check(!q.SetTimeoutMs(199) && !q.SetTimeoutMs(10001) && !q.SetTimeoutMs(0) && !q.SetTimeoutMs(-5) && q.TimeoutMs() == 1500, "timeouts below 200 or above 10000 ms are refused");
  d8test::Check(q.SetTimeoutMs(200) && q.TimeoutMs() == 200, "200 ms is the shortest");
  q.Press('w', 40000);
  k = q.Press('a', 40200);
  d8test::Check(k.status == S::Run, "with 200 ms, 200 ms between keys still counts");
  q.Press('w', 50000);
  k = q.Press('a', 50201);
  d8test::Check(k.status == S::NoMatch, "and 201 ms does not");
  d8test::Check(q.SetTimeoutMs(10000) && q.TimeoutMs() == 10000, "10000 ms is the longest");
  q.Press('w', 60000);
  k = q.Press('a', 69999);
  d8test::Check(k.status == S::Run, "with 10000 ms, 9999 ms between keys counts");

  // Removal.
  d8test::Check(q.Unbind("wa") && !q.Unbind("WA") && !q.Unbind("W") && q.CommandFor("WA").empty() && q.Size() == 2, "a sequence can be removed once");
  k = q.Press('w', 70000);
  d8test::Check(k.status == S::NoMatch && !q.IsPending(), "W starts nothing once no sequence begins with it");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-CENSUS-0237: the number of lines kept in the command line history.
D8_EXTRA_TEST(Sq16UxPromptHistoryLines) {
  PromptHistory h;
  d8test::Check(h.Capacity() == 400 && h.Lines().empty(), "a new history keeps 400 lines and is empty");
  h.SetCapacity(5);
  for (int i = 1; i <= 7; ++i) h.Add("line" + std::to_string(i));
  d8test::Check(h.Lines() == std::vector<std::string>({"line3", "line4", "line5", "line6", "line7"}), "with room for 5, seven lines leave lines 3 to 7, oldest first");
  d8test::Check(h.Last(2) == std::vector<std::string>({"line6", "line7"}) && h.Last(5).size() == 5 && h.Last(99).size() == 5 && h.Last(0).empty() && h.Last(-3).empty(), "the last 2 lines, all 5, more than there are, none for 0 or a negative number");
  d8test::Check(h.Last(1) == std::vector<std::string>({"line7"}), "the last 1 line is the newest");
  d8test::Check(!h.SetCapacity(-1) && !h.SetCapacity(2049) && !h.SetCapacity(100000) && h.Capacity() == 5 && h.Lines().size() == 5, "-1 and 2049 and more are refused, nothing changes");
  d8test::Check(h.SetCapacity(2) && h.Lines() == std::vector<std::string>({"line6", "line7"}), "lowering to 2 keeps the 2 newest at once");
  d8test::Check(h.SetCapacity(4) && h.Lines().size() == 2, "raising it does not bring lines back");
  h.Add("a\nb\r\nc\n\n");
  d8test::Check(h.Lines() == std::vector<std::string>({"line7", "a", "b", "c"}), "a text with line breaks is stored one line per piece, empty pieces skipped");
  h.Add("");
  h.Add("\n");
  d8test::Check(h.Lines().size() == 4, "empty text adds nothing");
  h.Add("  spaced  ");
  d8test::Check(h.Lines().back() == "  spaced  " && h.Lines().front() == "a", "blanks inside a line are kept; the oldest line (line7) fell off");
  d8test::Check(h.SetCapacity(0) && h.Lines().empty(), "0 is allowed and empties the history");
  h.Add("x");
  d8test::Check(h.Lines().empty(), "with 0 lines nothing is kept");
  d8test::Check(h.SetCapacity(2048), "2048 is the largest count");
  for (int i = 0; i < 3000; ++i) h.Add("l" + std::to_string(i));
  d8test::Check(h.Lines().size() == 2048 && h.Lines().front() == "l952" && h.Lines().back() == "l2999", "3000 lines into 2048 leave l952 to l2999");

  PromptHistory p;
  p.SetCapacity(123);
  PromptHistory q;
  d8test::Check(p.ToText() == "prompt_history_lines=123\n" && PromptHistory::FromText(p.ToText(), q) && q.Capacity() == 123, "the count is saved as prompt_history_lines=123 and reads back");
  PromptHistory keep;
  keep.SetCapacity(77);
  d8test::Check(!PromptHistory::FromText("prompt_history_lines=2049\n", keep) && !PromptHistory::FromText("prompt_history_lines=-1\n", keep) && !PromptHistory::FromText("", keep) &&
                    !PromptHistory::FromText("prompt_history_lines=\n", keep) && !PromptHistory::FromText("prompt_history_lines=12x\n", keep) &&
                    !PromptHistory::FromText("prompt_history_lines=5\nprompt_history_lines=6\n", keep) && keep.Capacity() == 77,
                "2049, -1, no line, an empty value, a value with letters and a repeated line are refused, and the target keeps 77");
  d8test::Check(!PromptHistory::FromText("prompt_history_lines=99999999999\n", keep) && !PromptHistory::FromText("prompt_history_lines=+5\n", keep) && !PromptHistory::FromText("prompt_history_lines=5 6\n", keep) && keep.Capacity() == 77 &&
                    PromptHistory::FromText("prompt_history_lines=99\n", keep) && keep.Capacity() == 99 && PromptHistory::FromText("prompt_history_lines=0099\n", keep) && keep.Capacity() == 99, "a number too long for an int, a plus sign or a blank inside is refused; 99 and 0099 are read");
  d8test::Check(PromptHistory::FromText("prompt_history_lines=0\n", keep) && keep.Capacity() == 0 && PromptHistory::FromText(" prompt_history_lines = 2048 \n", keep) && keep.Capacity() == 2048, "0 and 2048 are accepted, blanks around key and value ignored");
  d8test::Check(PromptHistory::FromText("other=3\nnote only\nprompt_history_lines=31\nlater=4\n", keep) && keep.Capacity() == 31, "lines of other keys and a line without = around the key are ignored");
  PromptHistory shrink;
  shrink.Add("one");
  shrink.Add("two");
  PromptHistory::FromText("prompt_history_lines=1\n", shrink);
  d8test::Check(shrink.Lines() == std::vector<std::string>({"two"}), "reading a smaller count keeps only the newest line");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-CENSUS-0881: the length of the cursor crosshair lines.
D8_EXTRA_TEST(Sq16UxCrosshairSizePercent) {
  CrosshairSize c;
  d8test::Check(c.Percent() == 5, "the default size is 5 percent");
  d8test::Check(!c.SetPercent(0) && !c.SetPercent(101) && !c.SetPercent(-3) && !c.SetPercent(1000) && c.Percent() == 5, "0, 101 and negative sizes are refused");
  d8test::Check(c.SetPercent(1) && c.Percent() == 1 && c.SetPercent(100) && c.Percent() == 100 && c.SetPercent(5), "1 and 100 are the ends of the range");

  // 800 x 600 viewport, cursor in the middle: 5 percent is 40 px across and 30 px high.
  auto a = c.Arms(400, 300, 800, 600);
  d8test::Check(a && std::fabs(a->hx0 - 380) < 1e-9 && std::fabs(a->hx1 - 420) < 1e-9 && std::fabs(a->hy - 300) < 1e-9, "5 percent of 800 is a horizontal line from 380 to 420 at the cursor height");
  d8test::Check(a && std::fabs(a->vy0 - 285) < 1e-9 && std::fabs(a->vy1 - 315) < 1e-9 && std::fabs(a->vx - 400) < 1e-9, "5 percent of 600 is a vertical line from 285 to 315 at the cursor x");
  c.SetPercent(50);
  a = c.Arms(400, 300, 800, 600);
  d8test::Check(a && std::fabs(a->hx0 - 200) < 1e-9 && std::fabs(a->hx1 - 600) < 1e-9 && std::fabs(a->vy0 - 150) < 1e-9 && std::fabs(a->vy1 - 450) < 1e-9, "50 percent: x from 200 to 600, y from 150 to 450");
  c.SetPercent(1);
  a = c.Arms(100, 500, 800, 600);
  d8test::Check(a && std::fabs(a->hx0 - 96) < 1e-9 && std::fabs(a->hx1 - 104) < 1e-9 && std::fabs(a->vy0 - 497) < 1e-9 && std::fabs(a->vy1 - 503) < 1e-9 && std::fabs(a->hy - 500) < 1e-9 && std::fabs(a->vx - 100) < 1e-9,
                "1 percent at (100, 500): x from 96 to 104, y from 497 to 503, centred on the cursor");
  c.SetPercent(20);
  a = c.Arms(100, 500, 800, 600);
  d8test::Check(a && std::fabs(a->hx0 - 20) < 1e-9 && std::fabs(a->hx1 - 180) < 1e-9 && std::fabs(a->vy0 - 440) < 1e-9 && std::fabs(a->vy1 - 560) < 1e-9, "20 percent at (100, 500): x from 20 to 180, y from 440 to 560 (not moved to keep it centred)");
  c.SetPercent(20);
  a = c.Arms(10, 590, 800, 600);
  d8test::Check(a && std::fabs(a->hx0 + 70) < 1e-9 && std::fabs(a->hx1 - 90) < 1e-9 && std::fabs(a->vy0 - 530) < 1e-9 && std::fabs(a->vy1 - 650) < 1e-9, "20 percent at (10, 590) reaches outside the viewport: x from -70 to 90, y from 530 to 650 (not clipped)");
  c.SetPercent(99);
  a = c.Arms(400, 300, 800, 600);
  d8test::Check(a && std::fabs(a->hx0 - 4) < 1e-9 && std::fabs(a->hx1 - 796) < 1e-9 && std::fabs(a->vy0 - 3) < 1e-9 && std::fabs(a->vy1 - 597) < 1e-9, "99 percent still stops short of the edges: x from 4 to 796, y from 3 to 597");
  c.SetPercent(100);
  a = c.Arms(100, 500, 800, 600);
  d8test::Check(a && a->hx0 == 0 && a->hx1 == 800 && a->vy0 == 0 && a->vy1 == 600 && a->hy == 500 && a->vx == 100, "100 percent runs across the whole viewport wherever the cursor is");
  a = c.Arms(790, 10, 800, 600);
  d8test::Check(a && a->hx0 == 0 && a->hx1 == 800 && a->vy0 == 0 && a->vy1 == 600 && a->hy == 10 && a->vx == 790, "also near a corner");
  d8test::Check(!c.Arms(1, 1, 0, 600) && !c.Arms(1, 1, 800, 0) && !c.Arms(1, 1, -5, 600) && !c.Arms(kNaN, 1, 800, 600) && !c.Arms(1, kInf, 800, 600) && !c.Arms(1, 1, kNaN, 600), "a viewport side of 0 or less, or a number that is not finite, gives no lines");

  CrosshairSize t;
  t.SetPercent(37);
  CrosshairSize back;
  d8test::Check(t.ToText() == "crosshair_percent=37\n" && CrosshairSize::FromText(t.ToText(), back) && back.Percent() == 37, "the size is saved as crosshair_percent=37 and reads back");
  CrosshairSize keep;
  keep.SetPercent(9);
  d8test::Check(!CrosshairSize::FromText("crosshair_percent=0\n", keep) && !CrosshairSize::FromText("crosshair_percent=101\n", keep) && !CrosshairSize::FromText("", keep) && !CrosshairSize::FromText("crosshair_percent=4.5\n", keep) &&
                    !CrosshairSize::FromText("crosshair_percent=1\ncrosshair_percent=2\n", keep) && keep.Percent() == 9,
                "saved text with 0, 101, 4.5, no line or a repeated line is refused and the target keeps 9");
  d8test::Check(CrosshairSize::FromText("crosshair_percent=1\n", keep) && keep.Percent() == 1 && CrosshairSize::FromText("crosshair_percent=100\n", keep) && keep.Percent() == 100, "1 and 100 are accepted");
  d8test::Check(CrosshairSize::FromText("other=3\nnote only\ncrosshair_percent=42\nlater=4\n", keep) && keep.Percent() == 42, "lines of other keys and a line without = around the key are ignored");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-ARCHICAD-CENSUS-0646: recalling a stored selection set.
D8_EXTRA_TEST(Sq16UxSelectionSetRecall) {
  SelectionModel m;
  auto add = [&m](ObjectKind k, const char* cat) { SceneObject o; o.kind = k; o.category = cat; return m.Add(o); };
  const int c1 = add(ObjectKind::Curve, "Walls"), mesh2 = add(ObjectKind::Mesh, "Walls"), c3 = add(ObjectKind::Curve, "Doors"), s4 = add(ObjectKind::Surface, "Doors"), mesh5 = add(ObjectKind::Mesh, "Slabs"), c6 = add(ObjectKind::Curve, "Slabs");
  d8test::Check(c1 == 1 && mesh2 == 2 && c3 == 3 && s4 == 4 && mesh5 == 5 && c6 == 6, "six objects with ids 1 to 6");

  SelectionSets sets;
  m.Pick({1, 3, 5});
  d8test::Check(sets.StoreCurrent("walls", m) && sets.Has("walls") && sets.Members("walls") == std::vector<int>({1, 3, 5}), "the current selection {1, 3, 5} is stored as walls");
  m.Clear();
  m.Pick({2});
  const std::optional<int> n = sets.Recall(m, "walls");
  d8test::Check(n && *n == 3 && m.Selected() == std::set<int>({1, 3, 5}), "recalling walls replaces the selection {2} by {1, 3, 5} and returns 3");
  d8test::Check(!sets.Recall(m, "nothing") && m.Selected() == std::set<int>({1, 3, 5}), "an unknown name gives nothing and leaves the selection alone");
  d8test::Check(!sets.Recall(m, "WALLS") && !sets.Has("Walls"), "names are case sensitive");

  // The stored set is a copy: later selections do not change it.
  m.Clear();
  m.Pick({6});
  d8test::Check(sets.Members("walls") == std::vector<int>({1, 3, 5}), "a later selection does not change the stored set");

  // Hidden objects cannot be selected by a recall (unless hidden objects are revealed).
  m.HidePermanently({3});
  const std::optional<int> hidden = sets.Recall(m, "walls");
  d8test::Check(hidden && *hidden == 2 && m.Selected() == std::set<int>({1, 5}), "with object 3 hidden the recall selects {1, 5} and returns 2");
  m.SetRevealHidden(true);
  const std::optional<int> shown = sets.Recall(m, "walls");
  d8test::Check(shown && *shown == 3 && m.Selected() == std::set<int>({1, 3, 5}), "with hidden objects revealed it selects all three again");
  m.SetRevealHidden(false);

  // The picking filters apply.
  m.SetKindFilter(KindBit(ObjectKind::Curve));
  const std::optional<int> filtered = sets.Recall(m, "walls");
  d8test::Check(filtered && *filtered == 1 && m.Selected() == std::set<int>({1}), "with only curves pickable and 3 still hidden the recall selects {1}");
  m.SetKindFilter(kAllKinds);
  m.SetRevealHidden(true);
  m.SetKindFilter(KindBit(ObjectKind::Curve));
  const std::optional<int> filtered2 = sets.Recall(m, "walls");
  d8test::Check(filtered2 && *filtered2 == 2 && m.Selected() == std::set<int>({1, 3}), "revealed, with only curves pickable, it selects the curves {1, 3} (the mesh 5 is filtered out)");
  m.SetKindFilter(kAllKinds);
  m.SetRevealHidden(false);

  // Names: blanks around are removed, empty names refused, sorted listing, replace, remove.
  d8test::Check(!sets.Store("", {1}) && !sets.Store("   ", {1}) && !sets.Store("\t \n", {1}) && sets.Store("\tB2\n", {1}) && sets.Has("B2") && sets.Remove("B2"), "an empty or blank name (also tabs and line breaks) is refused; tabs and line breaks around a name are removed");
  d8test::Check(sets.Store("  B  ", {6, 2, 4}) && sets.Has("B") && sets.Members("B") == std::vector<int>({2, 4, 6}), "a name with blanks around is stored without them; members are listed ascending");
  sets.Store("a", {});
  d8test::Check(sets.Names() == std::vector<std::string>({"B", "a", "walls"}), "names are listed sorted (B before a before walls)");
  d8test::Check(sets.Store("walls", {2, 4}) && sets.Members("walls") == std::vector<int>({2, 4}) && sets.Names().size() == 3, "storing under an existing name replaces that set");
  const std::optional<int> e = sets.Recall(m, "a");
  d8test::Check(e && *e == 0 && m.Selected().empty(), "recalling the empty set a clears the selection and returns 0");
  sets.Store("ghost", {2, 99, 100});
  const std::optional<int> g = sets.Recall(m, " ghost ");
  d8test::Check(g && *g == 1 && m.Selected() == std::set<int>({2}), "ids that no longer exist are skipped: {2, 99, 100} selects only 2; the name is found with blanks around it");
  d8test::Check(sets.Remove("ghost") && !sets.Remove("ghost") && !sets.Has("ghost") && !sets.Recall(m, "ghost") && sets.Members("ghost").empty(), "a set can be removed once and cannot be recalled afterwards");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-RHINO-CENSUS-0128: polar coordinates, a distance and an angle.
D8_EXTRA_TEST(Sq16UxPolarCoordinateEntry) {
  const Point3d from(1, 2, 3);
  d8test::Check(NearP(PolarPoint("10<0", from), 11, 2, 3) && NearP(PolarPoint("10<90", from), 1, 12, 3) && NearP(PolarPoint("10<180", from), -9, 2, 3) && NearP(PolarPoint("10<270", from), 1, -8, 3), "10 at 0, 90, 180 and 270 degrees from (1, 2, 3) lie along +x, +y, -x and -y");
  d8test::Check(NearP(PolarPoint("5<36.8698976458", from), 5, 5, 3, 1e-8), "5 at 36.87 degrees is the 3-4-5 triangle: (1 + 4, 2 + 3, 3)");
  d8test::Check(NearP(PolarPoint("10<45", from), 1 + 10 * std::sqrt(0.5), 2 + 10 * std::sqrt(0.5), 3), "10 at 45 degrees moves 7.071 in x and y");
  d8test::Check(NearP(PolarPoint("10<-90", from), 1, -8, 3) && NearP(PolarPoint("10<360", from), 11, 2, 3) && NearP(PolarPoint("10<405", from), 1 + 10 * std::sqrt(0.5), 2 + 10 * std::sqrt(0.5), 3), "-90 degrees is the same as 270, 360 the same as 0, 405 the same as 45");
  d8test::Check(NearP(PolarPoint("-10<0", from), -9, 2, 3) && NearP(PolarPoint("-10<90", from), 1, -8, 3), "a negative distance goes the opposite way");
  d8test::Check(NearP(PolarPoint("0<45", from), 1, 2, 3) && NearP(PolarPoint("2.5<0", from), 3.5, 2, 3), "distance 0 stays put; 2.5 is a decimal distance");
  d8test::Check(NearP(PolarPoint(" 10 < 90 ", from), 1, 12, 3) && NearP(PolarPoint("1e1<9e1", from), 1, 12, 3) && NearP(PolarPoint("+10<+90", from), 1, 12, 3), "blanks around the parts, exponents and plus signs are read");

  d8test::Check(NearP(PolarPoint("\t10\t<\t90\n", from), 1, 12, 3) && NearP(PolarPoint("\n 10<90 \r\n", from), 1, 12, 3), "tabs and line breaks around the parts are blanks too");
  const char* bad[] = {"", "10", "<30", "10<", "10<30<40", "a<30", "10<b", "10,30", "nan<30", "inf<30", "10<nan", "10<inf", "0x10<0", "10<30deg", "1 0<30", "<", "10<<30", "--10<30", "1e999<30"};
  bool refused = true;
  for (const char* b : bad) refused = refused && !PolarPoint(b, from);
  d8test::Check(refused, "text without both parts, with a second '<', letters, hexadecimal, nan, inf or an overflow is refused");
  d8test::Check(!PolarPoint("10<30", Point3d(kNaN, 0, 0)) && !PolarPoint("10<30", Point3d(0, kInf, 0)), "a start point that is not finite gives nothing");

  // A plane turned a quarter turn: x runs along world y, y along world -x.
  const Vector3d px(0, 1, 0), py(-1, 0, 0);
  d8test::Check(NearP(PolarPoint("10<0", from, px, py), 1, 12, 3) && NearP(PolarPoint("10<90", from, px, py), -9, 2, 3) && NearP(PolarPoint("10<180", from, px, py), 1, -8, 3), "in a plane with x along world y: 0 degrees goes +y, 90 degrees goes -x, 180 degrees goes -y");
  // Axes of other lengths are read as directions only.
  d8test::Check(NearP(PolarPoint("10<90", from, Vector3d(3, 0, 0), Vector3d(0, 5, 0)), 1, 12, 3) && NearP(PolarPoint("10<0", from, Vector3d(3, 0, 0), Vector3d(0, 5, 0)), 11, 2, 3), "axes of length 3 and 5 give the same points as unit axes");
  // A plane standing up: x along world z, y along world y.
  d8test::Check(NearP(PolarPoint("10<0", from, Vector3d(0, 0, 1), Vector3d(0, 1, 0)), 1, 2, 13) && NearP(PolarPoint("10<90", from, Vector3d(0, 0, 1), Vector3d(0, 1, 0)), 1, 12, 3), "in a plane with x along world z, 0 degrees goes up");
  d8test::Check(NearP(PolarPoint("10<0", from, Vector3d(1, 0, 0), Vector3d(5e-10, 1, 0)), 11, 2, 3, 1e-8) && !PolarPoint("10<0", from, Vector3d(1, 0, 0), Vector3d(1.5e-9, 1, 0)) && !PolarPoint("10<0", from, Vector3d(1, 0, 0), Vector3d(1e-6, 1, 0)),
                "axes whose unit directions have a dot product of 5e-10 count as at right angles, 1.5e-9 and 1e-6 do not");
  d8test::Check(!PolarPoint("10<30", from, Vector3d(kInf, 0, 0), Vector3d(0, 1, 0)) && !PolarPoint("10<30", from, Vector3d(1, 0, 0), Vector3d(0, kNaN, 0)) && !PolarPoint("10<30", from, Vector3d(kNaN, 0, 0), Vector3d(0, 1, 0)) &&
                    !PolarPoint("10<30", from, Vector3d(1, 0, 0), Vector3d(0, kInf, 0)), "axes with an infinite or non-numeric length give nothing");
  d8test::Check(!PolarPoint("10<30", from, Vector3d(1, 0, 0), Vector3d(1, 1, 0)) && !PolarPoint("10<30", from, Vector3d(0, 0, 0), Vector3d(0, 1, 0)) && !PolarPoint("10<30", from, Vector3d(1, 0, 0), Vector3d(0, 0, 0)) &&
                    !PolarPoint("10<30", from, Vector3d(1, 0, 0), Vector3d(1, 0, 0)), "axes that are not at right angles, or zero, or equal give nothing");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-RHINO-CENSUS-0400: the From snap, an offset from a reference point.
D8_EXTRA_TEST(Sq16UxFromSnapOffset) {
  const Point3d ref(1, 2, 3);
  d8test::Check(NearP(SnapFromReference(ref, "4,5", Vector3d(1, 0, 0), Vector3d(0, 1, 0)), 5, 7, 3), "offset 4,5 from (1, 2, 3) is (5, 7, 3): z unchanged");
  d8test::Check(NearP(SnapFromReference(ref, "4,5,6"), 5, 7, 9), "offset 4,5,6 is (5, 7, 9)");
  d8test::Check(NearP(SnapFromReference(ref, " 4 , 5 , 6 "), 5, 7, 9) && NearP(SnapFromReference(ref, "-1.5,2e0"), -0.5, 4, 3) && NearP(SnapFromReference(ref, "0,0,0"), 1, 2, 3) && NearP(SnapFromReference(ref, "0,0,-3"), 1, 2, 0), "blanks, negative and decimal values, exponents, a zero offset and a downward offset");
  d8test::Check(NearP(SnapFromReference(ref, "10<90"), 1, 12, 3) && NearP(SnapFromReference(ref, "10<0"), 11, 2, 3) && NearP(SnapFromReference(ref, "5<36.8698976458"), 5, 5, 3, 1e-8), "a polar offset: 10 at 90 degrees, 10 at 0 degrees and the 3-4-5 triangle");
  d8test::Check(NearP(SnapFromReference(ref, " -10 < 90 "), 1, -8, 3), "a polar offset with blanks and a negative distance");

  // In a plane with x along world y and y along world -x the plane's z is x cross y = world z.
  const Vector3d px(0, 1, 0), py(-1, 0, 0);
  d8test::Check(NearP(SnapFromReference(ref, "1,2,3", px, py), -1, 3, 6), "1,2,3 in the turned plane: 1 along +y, 2 along -x, 3 along +z gives (1 - 2, 2 + 1, 3 + 3)");
  d8test::Check(NearP(SnapFromReference(ref, "10<0", px, py), 1, 12, 3), "a polar offset in the turned plane at 0 degrees goes along world y");
  // A plane whose z points down in the world: x along world x, y along world -y gives z = (1,0,0) x (0,-1,0) = (0,0,-1).
  d8test::Check(NearP(SnapFromReference(ref, "1,1,1", Vector3d(1, 0, 0), Vector3d(0, -1, 0)), 2, 1, 2), "in a plane with y down the world, z is down too: 1,1,1 gives (2, 1, 2)");
  d8test::Check(NearP(SnapFromReference(ref, "2,0,0", Vector3d(4, 0, 0), Vector3d(0, 9, 0)), 3, 2, 3), "axes of other lengths count as directions only");

  d8test::Check(NearP(SnapFromReference(ref, "0,2,0", Vector3d(4, 0, 0), Vector3d(0, 9, 0)), 1, 4, 3) && NearP(SnapFromReference(ref, "0,0,2", Vector3d(4, 0, 0), Vector3d(0, 9, 0)), 1, 2, 5), "axes of length 4 and 9: 0,2,0 moves 2 along y and 0,0,2 moves 2 along z");
  const char* bad[] = {"1e999,1", "1,1e999", "", "4", "4,5,6,7", "4,,6", "a,b", ",", "4,5,", ",4,5", "4;5", "4<", "4,5<30", "<30", "nan,1", "1,inf", "0x1,2", "1 2,3", "10<30<5"};
  bool refused = true;
  for (const char* b : bad) refused = refused && !SnapFromReference(ref, b);
  d8test::Check(refused, "one number, four numbers, empty parts, letters, a mixed form and non-finite numbers are refused");
  d8test::Check(!SnapFromReference(Point3d(kNaN, 0, 0), "1,2") && !SnapFromReference(ref, "1,2", Vector3d(1, 0, 0), Vector3d(1, 1, 0)) && !SnapFromReference(ref, "1,2", Vector3d(0, 0, 0), Vector3d(0, 1, 0)),
                "a reference point that is not finite, or axes that are not at right angles or zero, give nothing");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-RHINO-CENSUS-0014: the ortho constraint along the view axes.
D8_EXTRA_TEST(Sq16UxOrthoConstrainsToViewAxes) {
  const Vector3d rx(1, 0, 0), uy(0, 1, 0);
  const Point3d base(1, 1, 0);
  d8test::Check(NearP(OrthoConstrain(base, Point3d(5, 2, 0), rx, uy), 5, 1, 0), "(5, 2) from (1, 1): the horizontal offset 4 beats the vertical 1, so the point goes to (5, 1)");
  d8test::Check(NearP(OrthoConstrain(base, Point3d(2, 5, 0), rx, uy), 1, 5, 0), "(2, 5): the vertical offset 4 beats the horizontal 1, so the point goes to (1, 5)");
  d8test::Check(NearP(OrthoConstrain(base, Point3d(-3, -2, 0), rx, uy), -3, 1, 0), "(-3, -2): offsets -4 and -3, the horizontal wins: (-3, 1)");
  d8test::Check(NearP(OrthoConstrain(base, Point3d(-2, -6, 0), rx, uy), 1, -6, 0), "(-2, -6): offsets -3 and -7, the vertical wins: (1, -6)");
  d8test::Check(NearP(OrthoConstrain(base, Point3d(3, 3, 0), rx, uy), 3, 1, 0), "a tie (offsets 2 and 2) goes to the horizontal direction");
  d8test::Check(NearP(OrthoConstrain(base, Point3d(1, 1, 0), rx, uy), 1, 1, 0), "a point on the base stays there");
  d8test::Check(NearP(OrthoConstrain(Point3d(1, 1, 4), Point3d(5, 2, 9), rx, uy), 5, 1, 4), "the offset along the viewing direction (z, 5) is dropped: the result has the base z 4");
  d8test::Check(NearP(OrthoConstrain(base, Point3d(2, 5, 0), Vector3d(2, 0, 0), Vector3d(0, 7, 0)), 1, 5, 0), "view axes of other lengths count as directions only");
  // A front view: right along world y, up along world z (the viewing direction is world x).
  d8test::Check(NearP(OrthoConstrain(Point3d(0, 0, 0), Point3d(3, 7, 2), Vector3d(0, 1, 0), Vector3d(0, 0, 1)), 0, 7, 0), "front view: (3, 7, 2) from the origin goes to (0, 7, 0), along the view's horizontal axis");
  d8test::Check(NearP(OrthoConstrain(Point3d(0, 0, 0), Point3d(3, 2, 7), Vector3d(0, 1, 0), Vector3d(0, 0, 1)), 0, 0, 7), "front view: (3, 2, 7) goes to (0, 0, 7), along the view's vertical axis");
  // A turned view: right along (1, 1, 0) / sqrt 2, up along world z.
  d8test::Check(NearP(OrthoConstrain(Point3d(0, 0, 0), Point3d(4, 4, 1), Vector3d(1, 1, 0), Vector3d(0, 0, 1)), 4, 4, 0), "a view turned 45 degrees: (4, 4, 1) lies on the right axis and goes to (4, 4, 0)");
  d8test::Check(NearP(OrthoConstrain(Point3d(0, 0, 0), Point3d(2, 0, 0.5), Vector3d(1, 1, 0), Vector3d(0, 0, 1)), 1, 1, 0), "(2, 0, 0.5): the offset along the right axis is 2 x 0.707 = 1.414, so the point is (1, 1, 0)");
  d8test::Check(!OrthoConstrain(base, Point3d(5, 2, 0), Vector3d(1, 0, 0), Vector3d(1, 1, 0)) && !OrthoConstrain(base, Point3d(5, 2, 0), Vector3d(0, 0, 0), Vector3d(0, 1, 0)) && !OrthoConstrain(base, Point3d(5, 2, 0), rx, Vector3d(0, 0, 0)) &&
                    !OrthoConstrain(Point3d(kNaN, 0, 0), Point3d(5, 2, 0), rx, uy) && !OrthoConstrain(base, Point3d(5, kInf, 0), rx, uy),
                "axes not at right angles or zero, and points that are not finite, give nothing");
}
