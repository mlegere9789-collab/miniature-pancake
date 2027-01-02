// SQ23 ux squad: preference edits that are one undo step (ux_sq23.h).
//   D8-BLENDER-PREFS-0026 restore one key map item to its default, D8-BLENDER-PREFS-0027 restore all key maps to the default,
//   D8-BLENDER-FILE-0028 reset the recent files list.
//
// Oracle: the default map is written out here as text (eight chords, as the default shortcuts of the drawing window are defined); every map after an edit or an
// undo is compared as whole text with the text written out by hand from the sequence of edits. The dependent result is the drawing window, which follows the map:
// pressing F7 must toggle the grid exactly when the map binds F7 to grid.toggle.
#include <string>

#include "dino8/kernel/ux_keys.h"
#include "dino8/kernel/ux_sq23.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;

const char* kDefault =
    "Ctrl+4=palette.sheetset.toggle\n"
    "Ctrl+K=hyperlink.insert\n"
    "Ctrl+R=viewport.cycle\n"
    "Ctrl+Shift+C=clipboard.copy_base\n"
    "F1=help.open\n"
    "F6=ucs.dynamic.toggle\n"
    "F7=grid.toggle\n"
    "F8=ortho.toggle\n";

std::string Text(const ShortcutEditor& e) { return e.Map().ToText(); }

std::string Joined(const RecentFileList& l) {
  std::string s;
  for (const auto& e : l.Entries()) s += e + ";";
  return s;
}

}  // namespace

D8_EXTRA_TEST(Sq23UxRestoreOneKeyMapItem) {
  ShortcutEditor ed(DefaultShortcuts());
  d8test::Check(Text(ed) == kDefault && ed.UndoDepth() == 0u, "setup: the editor starts from the default map and has no undo step");
  // Two user edits: F7 now freezes a layer, F9 is a new binding.
  d8test::Check(ed.Bind("F7", "layer.freeze") && ed.Bind("f9", "extra.command") && ed.UndoDepth() == 2u, "two edits are two undo steps");
  const std::string edited = std::string(kDefault).replace(std::string(kDefault).find("F7=grid.toggle"), 14, "F7=layer.freeze") + "F9=extra.command\n";
  d8test::Check(Text(ed) == edited, "the map is the default with F7 on layer.freeze and F9 on extra.command");
  // The window follows the map: F7 does not toggle the grid now.
  DrawingWindow before(ed.Map());
  d8test::Check(before.Press("F7").empty() && !before.GridOn(), "before the restore F7 does not toggle the grid");
  // Restore the item F7 (any spelling): F7 is grid.toggle again, F9 is untouched, one more undo step.
  d8test::Check(ed.RestoreItem(" f7 ") && ed.UndoDepth() == 3u && ed.RedoDepth() == 0u, "restoring F7 changes the map and is one more undo step");
  d8test::Check(Text(ed) == std::string(kDefault) + "F9=extra.command\n" && ed.Map().CommandFor("F7") == "grid.toggle" && ed.Map().CommandFor("F9") == "extra.command", "F7 is grid.toggle again, F9 still has its own command, the rest is the default");
  DrawingWindow after(ed.Map());
  d8test::Check(after.Press("F7") == "grid.toggle" && after.GridOn(), "after the restore F7 toggles the grid in the window that follows the map");
  // Restoring what already is the default changes nothing and is no step.
  d8test::Check(!ed.RestoreItem("F7") && !ed.RestoreItem("Ctrl+K") && ed.UndoDepth() == 3u, "restoring a binding that already is the default is no change and no step");
  // A chord the default map does not bind loses its binding.
  d8test::Check(ed.RestoreItem("F9") && ed.UndoDepth() == 4u && Text(ed) == kDefault && ed.Map().CommandFor("F9").empty(), "restoring F9, which the default map does not bind, removes it");
  // A chord that is not bound anywhere, and a text that is no chord: no change.
  d8test::Check(!ed.RestoreItem("F10") && !ed.RestoreItem("Ctrl+Ctrl+X") && !ed.RestoreItem("") && !ed.RestoreItem("nonsense") && ed.UndoDepth() == 4u && Text(ed) == kDefault, "a free chord and text that is not a chord are no change and no step");
  // One undo step puts back exactly the earlier map: undo the removal of F9, then the restore of F7.
  d8test::Check(ed.Undo() && Text(ed) == std::string(kDefault) + "F9=extra.command\n" && ed.Undo() && Text(ed) == edited && ed.UndoDepth() == 2u && ed.RedoDepth() == 2u, "one undo brings F9 back, the next brings F7 back to layer.freeze (the exact earlier texts)");
  DrawingWindow undone(ed.Map());
  d8test::Check(undone.Press("F7").empty() && !undone.GridOn(), "after the undo the window no longer toggles the grid on F7");
  // Redo goes forward again; a new edit ends the redo chain.
  d8test::Check(ed.Redo() && ed.Map().CommandFor("F7") == "grid.toggle" && ed.RedoDepth() == 1u && ed.Bind("F11", "another") && ed.RedoDepth() == 0u && !ed.Redo(), "redo restores F7 again; a new edit ends the redo chain");
  // A default chord that was removed comes back (Bound, not replaced): an editor that starts without F8.
  ShortcutMap without;
  without.Import(kDefault, false);
  without.Unbind("F8");
  ShortcutEditor ed2(without);
  d8test::Check(ed2.Map().CommandFor("F8").empty() && ed2.RestoreItem("F8") && ed2.Map().CommandFor("F8") == "ortho.toggle" && Text(ed2) == kDefault && ed2.UndoDepth() == 1u && ed2.Undo() && ed2.Map().CommandFor("F8").empty() && !ed2.Undo(), "a default chord that was removed is bound again by the restore, and one undo removes it again; undo with no steps is false");
  // A default command taken to another chord: the item F6 is restored without touching the user's other chord for the same command.
  ShortcutEditor ed3(DefaultShortcuts());
  ed3.Bind("Ctrl+F6", "ucs.dynamic.toggle");
  ed3.Bind("F6", "something.else");
  d8test::Check(ed3.RestoreItem("F6") && ed3.Map().CommandFor("F6") == "ucs.dynamic.toggle" && ed3.Map().CommandFor("Ctrl+F6") == "ucs.dynamic.toggle" && ed3.Map().ChordsFor("something.else").empty(), "restoring F6 gives it back to ucs.dynamic.toggle and leaves the user's Ctrl+F6 alone");
}

D8_EXTRA_TEST(Sq23UxRestoreAllKeyMaps) {
  ShortcutEditor ed(DefaultShortcuts());
  // Nothing to restore on the default map: no change, no step.
  d8test::Check(!ed.RestoreAll() && ed.UndoDepth() == 0u && Text(ed) == kDefault, "restoring the default map is no change and no step");
  // Customise: remove nothing (the editor has no remove), replace F7 and F8, move help, add three bindings.
  ed.Bind("F7", "my.grid");
  ed.Bind("F8", "my.ortho");
  ed.Bind("F1", "my.help");
  ed.Bind("Ctrl+Alt+Del", "my.quit");
  ed.Bind("F12", "my.snap");
  ed.Bind("Shift+F5", "my.refresh");
  const std::string custom = Text(ed);
  d8test::Check(ed.UndoDepth() == 6u && custom != kDefault && custom.find("my.grid") != std::string::npos && ed.Map().Size() == 11u, "setup: six edits, 11 bindings");
  // Restore all: the text is exactly the default (the three added bindings are gone, the three replaced ones are back), one more undo step.
  d8test::Check(ed.RestoreAll() && Text(ed) == kDefault && ed.Map().Size() == 8u && ed.UndoDepth() == 7u, "restoring all gives exactly the default text with 8 bindings, as one undo step");
  d8test::Check(ed.Map().CommandFor("F12").empty() && ed.Map().CommandFor("Shift+F5").empty() && ed.Map().CommandFor("Ctrl+Alt+Del").empty() && ed.Map().CommandFor("F7") == "grid.toggle" && ed.Map().CommandFor("F1") == "help.open", "the added bindings are gone and F7 and F1 are back");
  // The window follows: F7 toggles the grid, F8 ortho, F1 opens help.
  DrawingWindow w(ed.Map());
  d8test::Check(w.Press("F7") == "grid.toggle" && w.GridOn() && w.Press("F8") == "ortho.toggle" && w.OrthoOn() && w.Press("F1") == "help.open" && w.HelpOpen(), "the window that follows the restored map answers F7, F8 and F1 again");
  // One undo step puts back the exact earlier map.
  d8test::Check(ed.Undo() && Text(ed) == custom && ed.UndoDepth() == 6u && ed.RedoDepth() == 1u, "one undo brings back the custom map exactly (same text, six steps left)");
  DrawingWindow c(ed.Map());
  d8test::Check(c.Press("F7").empty() && !c.GridOn(), "after the undo F7 does not toggle the grid");
  // Redo gives the default again; restoring twice in a row is a change only the first time.
  d8test::Check(ed.Redo() && Text(ed) == kDefault && !ed.RestoreAll() && ed.UndoDepth() == 7u, "redo restores the default; a second restore is no change");
  // Restore after the user changed only one thing is one step too and undoes to that one change.
  ShortcutEditor one(DefaultShortcuts());
  one.Bind("F6", "other");
  d8test::Check(one.RestoreAll() && Text(one) == kDefault && one.Undo() && one.Map().CommandFor("F6") == "other" && one.Undo() && Text(one) == kDefault && !one.Undo(), "after a single change, restore all and undo each take exactly one step");
  // The restore does not depend on what the other maps hold: an editor started from an empty map gets all eight bindings.
  ShortcutEditor empty{ShortcutMap()};
  d8test::Check(empty.Map().Size() == 0u && empty.RestoreAll() && Text(empty) == kDefault && empty.Undo() && empty.Map().Size() == 0u, "from an empty map the restore gives the eight default bindings and undo gives the empty map back");
  // The default map itself is not changed by editing (the editor works on a copy).
  d8test::Check(DefaultShortcuts().ToText() == kDefault, "the default map is unchanged after all this");
}

D8_EXTRA_TEST(Sq23UxResetRecentFilesIsOneUndoStep) {
  RecentFileList start;
  start.SetCapacity(5);
  RecentFilesEditor ed(start);
  d8test::Check(!ed.Reset() && ed.UndoDepth() == 0u && ed.List().Entries().empty(), "resetting an empty list is no change and no step");
  d8test::Check(ed.Add("/a.d8") && ed.Add("/b.d8") && ed.Add("/c.d8") && ed.Add("/d.d8") && Joined(ed.List()) == "/d.d8;/c.d8;/b.d8;/a.d8;" && ed.UndoDepth() == 4u, "four files opened: newest first d, c, b, a, four undo steps");
  // Opening the newest file again, or an empty path, changes nothing; opening an older one moves it to the front (a step).
  d8test::Check(!ed.Add("/d.d8") && !ed.Add("") && ed.UndoDepth() == 4u && ed.Add("/b.d8") && Joined(ed.List()) == "/b.d8;/d.d8;/c.d8;/a.d8;" && ed.UndoDepth() == 5u, "opening the newest file again or an empty path is no step; opening b again moves it to the front");
  // Reset: the list is empty, the capacity stays 5, one more undo step.
  d8test::Check(ed.Reset() && ed.List().Entries().empty() && ed.List().Capacity() == 5 && ed.UndoDepth() == 6u && ed.List().ToText() == "recent_capacity=5\n", "the reset empties the list, keeps the capacity 5 and is one undo step");
  // The list that depends on it (the saved text) is empty too; new files can be opened and respect the capacity.
  d8test::Check(ed.Add("/x.d8") && Joined(ed.List()) == "/x.d8;" && ed.UndoDepth() == 7u && ed.Undo() && ed.List().Entries().empty(), "after the reset a file can be opened again (and that is undone with one step)");
  // One undo step brings back the entries in their order.
  d8test::Check(ed.Undo() && Joined(ed.List()) == "/b.d8;/d.d8;/c.d8;/a.d8;" && ed.List().Capacity() == 5 && ed.UndoDepth() == 5u, "one undo brings back b, d, c, a in that order with the capacity 5");
  // Redo resets again; a new edit ends the redo chain.
  d8test::Check(ed.Redo() && ed.List().Entries().empty() && ed.RedoDepth() == 1u && ed.Undo() && ed.Add("/z.d8") && ed.RedoDepth() == 0u && !ed.Redo() && Joined(ed.List()) == "/z.d8;/b.d8;/d.d8;/c.d8;/a.d8;", "redo resets again; after undo a new file ends the redo chain; the list is z, b, d, c, a");
  // The capacity bounds the list: a sixth file pushes the oldest (a) out; undo brings the list back with a.
  d8test::Check(ed.Add("/y.d8") && Joined(ed.List()) == "/y.d8;/z.d8;/b.d8;/d.d8;/c.d8;" && ed.Undo() && Joined(ed.List()) == "/z.d8;/b.d8;/d.d8;/c.d8;/a.d8;", "with capacity 5 a sixth file drops the oldest; undo brings it back");
  // Undo to the very start and one more: false; the start list is the empty one with capacity 5.
  int undone = 0;
  while (ed.Undo()) ++undone;
  d8test::Check(undone >= 5 && ed.List().Entries().empty() && ed.List().Capacity() == 5 && !ed.Undo(), "undoing every step gives the empty list again, and one more undo is false");
  // A list with capacity 0 keeps nothing, so a reset has nothing to do.
  RecentFileList zero;
  zero.SetCapacity(0);
  RecentFilesEditor z(zero);
  d8test::Check(!z.Add("/a.d8") && !z.Reset() && z.UndoDepth() == 0u, "with capacity 0 nothing is kept, so opening a file and a reset are no steps");
}
