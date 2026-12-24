// SQ12 ux squad: undo history (ux_history.h) for D8-GH-REQ-0024 (searchable timeline with multi-step jumps saved with the document) and
// D8-BLENDER-PAIN-0018 (undo stored as deltas: cost follows the size of the change).
//
// Oracles. Timeline: the numbering is fixed by hand (state k is the document after edit k; state 0 before any edit), every search result is listed by
// hand from the labels, and the saved text is written out literally. Delta store: the byte cost of an edit is derived in the comments as
// key + old + new sizes of the entries that really changed; the document after each undo and redo is compared with snapshots (copies) that the test takes
// itself with its own reference edit routine, never read back from the store under test.
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "dino8/kernel/ux_history.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using Doc = std::map<std::string, std::string>;

std::string Key(int i) {
  std::string s = std::to_string(i);
  return "obj" + std::string(5 - s.size(), '0') + s;   // "obj00042": 8 bytes
}

}  // namespace

D8_EXTRA_TEST(Sq12UxTimelineRecordAndSearch) {
  UndoTimeline t;
  d8test::Check(t.Count() == 0 && t.Position() == 0 && t.Search("").empty() && !t.Undo() && !t.Redo(), "an empty timeline has no edits, sits at state 0 and cannot undo or redo");
  d8test::Check(t.Record("Move wall") == 1 && t.Record("  Delete Door \n") == 2 && t.Record("") == 3 && t.Record("Paste\nWall") == 4 && t.Record("MOVE column") == 5, "recording returns the new state number 1 to 5");
  d8test::Check(t.Count() == 5 && t.Position() == 5, "five edits, at the newest state");
  d8test::Check(t.LabelOfEdit(1) == "Move wall" && t.LabelOfEdit(2) == "Delete Door" && t.LabelOfEdit(3) == "Edit" && t.LabelOfEdit(4) == "Paste Wall" && t.LabelOfEdit(5) == "MOVE column",
                "labels are trimmed, an empty one becomes Edit, a line break becomes a blank");
  // Search: letter case ignored, substring, edit numbers ascending.
  auto eq = [](const std::vector<int>& a, std::initializer_list<int> b) { return a == std::vector<int>(b); };
  d8test::Check(eq(t.Search("move"), {1, 5}) && eq(t.Search("MOVE"), {1, 5}) && eq(t.Search("Move W"), {1}), "move finds edits 1 and 5 in any letter case; 'Move W' only edit 1");
  d8test::Check(eq(t.Search("wall"), {1, 4}) && eq(t.Search("oor"), {2}) && eq(t.Search("e"), {1, 2, 3, 4, 5}), "wall finds 1 and 4, a middle part 'oor' finds 2, 'e' finds all five");
  d8test::Check(eq(t.Search(" edit "), {3}) && eq(t.Search("  wall"), {1, 4}), "blanks around the query are ignored");
  d8test::Check(t.Search("window").empty() && t.Search("Paste Wall x").empty(), "no match gives an empty list");
  d8test::Check(eq(t.Search(""), {1, 2, 3, 4, 5}) && eq(t.Search("   "), {1, 2, 3, 4, 5}), "an empty or blank query matches every edit");
  // Recording after undo drops the redo part.
  d8test::Check(t.JumpTo(2).has_value() && t.Position() == 2 && t.Count() == 5, "at state 2 three edits are redoable");
  d8test::Check(t.Record("Rotate") == 3 && t.Count() == 3 && t.Position() == 3 && t.LabelOfEdit(3) == "Rotate" && t.LabelOfEdit(2) == "Delete Door", "a new edit at state 2 ends the redo part: three edits, the last one Rotate");
  d8test::Check(eq(t.Search("move"), {1}) && t.Search("paste").empty(), "the dropped edits are gone from the search");
  // Undo / Redo one step at a time.
  d8test::Check(t.Undo() && t.Position() == 2 && t.Undo() && t.Position() == 1 && t.Undo() && t.Position() == 0 && !t.Undo() && t.Position() == 0, "undo steps down to state 0 and then refuses");
  d8test::Check(t.Redo() && t.Position() == 1 && t.Redo() && t.Redo() && t.Position() == 3 && !t.Redo() && t.Position() == 3, "redo steps up to the newest state and then refuses");
}

D8_EXTRA_TEST(Sq12UxTimelineJumps) {
  UndoTimeline t;
  const char* names[] = {"a", "b", "c", "d", "e", "f", "g"};
  for (const char* n : names) t.Record(n);
  // Every state can be reached from every state in one jump, with the signed distance as the result.
  bool all = true;
  for (int from = 0; from <= 7; ++from) {
    for (int to = 0; to <= 7; ++to) {
      t.JumpTo(from);
      const std::optional<int> moved = t.JumpTo(to);
      all = all && moved.has_value() && *moved == to - from && t.Position() == to && t.Count() == 7;
    }
  }
  d8test::Check(all, "all 64 jumps between states 0..7 land on the target with the signed distance, and no edit is lost");
  t.JumpTo(3);
  d8test::Check(!t.JumpTo(-1).has_value() && !t.JumpTo(8).has_value() && !t.JumpTo(100).has_value() && t.Position() == 3 && t.Count() == 7, "states -1 and 8 are outside 0..7: refused, nothing changes");
  d8test::Check(t.JumpTo(7).has_value() && !t.JumpTo(8).has_value() && t.JumpTo(0).has_value() && !t.JumpTo(-1).has_value(), "the first and last states are inside, one beyond either end is not");
  // A search result is a state to jump to: jump to the edit found.
  const std::vector<int> hit = t.Search("e");
  d8test::Check(hit == std::vector<int>{5} && t.JumpTo(hit[0]).value_or(-99) == 5 && t.Position() == 5 && t.LabelOfEdit(t.Position()) == "e", "searching 'e' finds edit 5; jumping there from state 0 moves 5 and sits right after that edit");
  // A jump keeps the edits after it for redo, and a record after it drops them.
  d8test::Check(t.JumpTo(2).value_or(99) == -3 && t.Redo() && t.Position() == 3, "after jumping back to 2 the later edits can be redone one by one");
  t.JumpTo(1);
  t.Record("z");
  d8test::Check(t.Count() == 2 && t.Position() == 2 && t.LabelOfEdit(2) == "z" && t.Search("g").empty(), "a record after a jump to state 1 leaves two edits, the second z");
}

D8_EXTRA_TEST(Sq12UxTimelineSavedWithDocument) {
  UndoTimeline t;
  t.Record("Move wall");
  t.Record("a=b: c");
  t.Record("position=9");
  t.Record("Delete");
  t.JumpTo(2);
  const std::string text = t.ToText();
  d8test::Check(text == "position=2\nedit=Move wall\nedit=a=b: c\nedit=position=9\nedit=Delete\n", "the saved text lists the position and the four labels, oldest first");
  UndoTimeline u;
  u.Record("junk");
  d8test::Check(UndoTimeline::FromText(text, u), "the text reads back");
  d8test::Check(u.Count() == 4 && u.Position() == 2 && u.LabelOfEdit(1) == "Move wall" && u.LabelOfEdit(2) == "a=b: c" && u.LabelOfEdit(3) == "position=9" && u.LabelOfEdit(4) == "Delete", "with the same labels, the same position, and the old content replaced");
  d8test::Check(u.ToText() == text, "saving again gives the same text");
  d8test::Check(u.Redo() && u.Position() == 3 && u.Redo() && u.Position() == 4, "the redo part saved with the document can still be redone");
  bool every = true;
  for (int to : {0, 4, 1, 3, 2, 0, 2, 4}) every = every && u.JumpTo(to).has_value() && u.Position() == to;
  d8test::Check(every && !u.JumpTo(5).has_value(), "any of the five states can be returned to after reloading, and no sixth");
  UndoTimeline v;
  UndoTimeline::FromText(text, v);
  v.Record("new");
  d8test::Check(v.Count() == 3 && v.Position() == 3 && v.LabelOfEdit(3) == "new", "recording after a reload at state 2 drops the saved redo part");
  UndoTimeline empty;
  d8test::Check(UndoTimeline::FromText("position=0\n", empty) && empty.Count() == 0 && empty.Position() == 0 && UndoTimeline().ToText() == "position=0\n", "an empty timeline is the single line position=0");
  d8test::Check(UndoTimeline::FromText("position=4\nedit=a\nedit=b\nedit=c\nedit=d\n", empty) && empty.Position() == 4, "a position equal to the number of edits is valid");
  // Refusals leave the target alone.
  UndoTimeline keep;
  keep.Record("keep");
  const char* bad[] = {"", "edit=a\n", "position=2\nedit=a\n", "position=-1\nedit=a\n", "position=x\nedit=a\n", "position=\n", "position=1\nposition=1\nedit=a\n",
                       "position=1\nedit=a\nfoo\n", "position=1\nedits=a\n", "position=1234567890\nedit=a\n", "position=123456789012\nedit=a\n", "position=99999999999999999999\nedit=a\n"};
  bool refused = true;
  for (const char* b : bad) {
    UndoTimeline x = keep;
    refused = refused && !UndoTimeline::FromText(b, x) && x.Count() == 1 && x.LabelOfEdit(1) == "keep";
  }
  d8test::Check(refused, "a missing, repeated, negative, non-numeric or too large position, a position past the edits, or a stray line is refused");
}

D8_EXTRA_TEST(Sq12UxDeltaCostFollowsTheChange) {
  // Two scenes of very different size: 100 and 20000 entries of 8-byte keys and 40-byte values.
  for (int n : {100, 20000}) {
    DeltaDocument d;
    for (int i = 0; i < n; ++i) d.Load(Key(i), std::string(40, 'a'));
    const std::string tag = " in a scene of " + std::to_string(n);
    // One value replaced by 10 bytes: the record holds key 8 + old 40 + new 10 = 58 bytes, one entry.
    const auto c1 = d.Apply("edit one", {{Key(5), std::string(10, 'b')}});
    d8test::Check(c1.entries == 1 && c1.bytes == 58, ("one value replaced costs 8 + 40 + 10 = 58 bytes" + tag).c_str());
    d8test::Check(d.HistoryBytes() == 58 && d.UndoDepth() == 1, ("the history holds exactly that" + tag).c_str());
    // Three keys: one replaced (8 + 40 + 1), one removed (8 + 40 + 0), one added (8 + 0 + 6): 49 + 48 + 14 = 111.
    const auto c3 = d.Apply("edit three", {{Key(6), std::string(1, 'c')}, {Key(7), std::nullopt}, {"new00001", std::string(6, 'd')}});
    d8test::Check(c3.entries == 3 && c3.bytes == 111, ("a replace, a removal and an addition cost 49 + 48 + 14 = 111 bytes" + tag).c_str());
    d8test::Check(d.HistoryBytes() == 58 + 111, ("the history is the sum of the records" + tag).c_str());
    // Writing the value an entry already has changes nothing: nothing is recorded.
    const auto same = d.Apply("same", {{Key(8), std::string(40, 'a')}, {Key(9), std::string(40, 'a')}});
    d8test::Check(same.entries == 0 && same.bytes == 0 && d.UndoDepth() == 2 && d.HistoryBytes() == 169, ("an edit that writes the existing values records nothing" + tag).c_str());
    // Removing something that is not there changes nothing either.
    const auto none = d.Apply("none", {{"absent01", std::nullopt}});
    d8test::Check(none.entries == 0 && none.bytes == 0 && d.UndoDepth() == 2, ("removing a missing entry records nothing" + tag).c_str());
    // A key named twice in one edit: counted once, old value of the start and new value of the end: 8 + 40 + 3 = 51.
    const auto twice = d.Apply("twice", {{Key(10), std::string(2, 'x')}, {Key(10), std::string(3, 'y')}});
    d8test::Check(twice.entries == 1 && twice.bytes == 51 && d.Contents().at(Key(10)) == "yyy", ("a key named twice is one entry with the last value" + tag).c_str());
    // A key set and put back inside one edit is not a change.
    const auto back = d.Apply("back", {{Key(11), std::string(2, 'x')}, {Key(11), std::string(40, 'a')}});
    d8test::Check(back.entries == 0 && back.bytes == 0 && d.UndoDepth() == 3, ("a key changed and restored within one edit records nothing" + tag).c_str());
    // An edit that mixes entries that do not change with one that does records only that one: 8 + 40 + 10 = 58 bytes, and undo restores it.
    const std::uint64_t held = d.HistoryBytes();
    const auto mixed = d.Apply("mixed", {{Key(9), std::string(40, 'a')}, {Key(12), std::string(10, 'z')}, {Key(13), std::string(40, 'a')}});
    d8test::Check(mixed.entries == 1 && mixed.bytes == 58 && d.HistoryBytes() == held + 58 && d.UndoDepth() == 4 && d.Contents().at(Key(12)) == std::string(10, 'z'), ("an edit mixing unchanged entries with one change records only that change" + tag).c_str());
    d8test::Check(d.Undo() && d.Contents().at(Key(12)) == std::string(40, 'a') && d.Redo() && d.Contents().at(Key(12)) == std::string(10, 'z'), ("and undo and redo restore that entry" + tag).c_str());
  }
  // 1000 single-value edits in the large scene: the history is 1000 records of 8 + 40 + 40 = 88 bytes, not a multiple of the scene.
  DeltaDocument big;
  for (int i = 0; i < 20000; ++i) big.Load(Key(i), std::string(40, 'a'));
  for (int i = 0; i < 1000; ++i) big.Apply("e", {{Key(i * 7), std::string(40, 'b')}});
  d8test::Check(big.UndoDepth() == 1000 && big.HistoryBytes() == 1000u * 88u, "1000 edits of one value each hold 88000 bytes in a 20000 entry scene");
  d8test::Check(big.Contents().size() == 20000, "and the scene is as large as before");
}

D8_EXTRA_TEST(Sq12UxDeltaUndoRedoRestoresExactState) {
  // The reference: the test applies the same edits to its own map and keeps a copy of every state.
  DeltaDocument d;
  Doc ref;
  std::vector<Doc> states;
  auto load = [&](const std::string& k, const std::string& v) { d.Load(k, v); ref[k] = v; };
  for (int i = 0; i < 6; ++i) load(Key(i), "v" + std::to_string(i));
  states.push_back(ref);
  struct Step { std::string label; std::vector<DeltaDocument::Change> ch; };
  const std::vector<Step> steps = {
      {"rename", {{Key(1), std::string("one")}}},
      {"delete two", {{Key(2), std::nullopt}, {Key(3), std::nullopt}}},
      {"add", {{"extra", std::string("e")}, {Key(2), std::string("back")}}},
      {"swap values", {{Key(0), std::string("v4")}, {Key(4), std::string("v0")}}},
      {"clear all", {{Key(0), std::nullopt}, {Key(1), std::nullopt}, {Key(2), std::nullopt}, {Key(4), std::nullopt}, {Key(5), std::nullopt}, {"extra", std::nullopt}}},
  };
  for (const Step& s : steps) {
    d.Apply(s.label, s.ch);
    for (const auto& c : s.ch) {
      if (c.value) ref[c.key] = *c.value;
      else ref.erase(c.key);
    }
    states.push_back(ref);
    d8test::Check(d.Contents() == ref && d.LastUndoLabel() == s.label, ("after '" + s.label + "' the document is the reference state").c_str());
  }
  d8test::Check(d.UndoDepth() == 5 && d.RedoDepth() == 0 && d.Contents().empty(), "five edits recorded; the last one emptied the document");
  // Undo back through every state, then redo forward through every state.
  bool down = true;
  for (int k = 4; k >= 0; --k) down = down && d.Undo() && d.Contents() == states[static_cast<size_t>(k)];
  d8test::Check(down && d.UndoDepth() == 0 && d.RedoDepth() == 5, "five undos pass through every earlier state exactly and end at the loaded one");
  d8test::Check(!d.Undo() && d.Contents() == states[0], "a sixth undo is refused");
  bool up = true;
  for (int k = 1; k <= 5; ++k) up = up && d.Redo() && d.Contents() == states[static_cast<size_t>(k)];
  d8test::Check(up && !d.Redo() && d.UndoDepth() == 5 && d.RedoDepth() == 0, "five redos pass through every later state exactly");
  // History bytes shrink and grow with undo and redo? They are the same records either way (held in undo or in redo).
  const std::uint64_t all = d.HistoryBytes();
  d.Undo();
  d.Undo();
  d8test::Check(d.HistoryBytes() == all && d.UndoDepth() == 3 && d.RedoDepth() == 2, "moving records between undo and redo does not change what is held");
  // A new edit ends the redo chain and its records are freed.
  d.Apply("fresh", {{"fresh", std::string("f")}});
  Doc after = states[3];
  after["fresh"] = "f";
  d8test::Check(d.Contents() == after && d.RedoDepth() == 0 && d.UndoDepth() == 4 && !d.Redo(), "a new edit after two undos ends the redo chain");
  d8test::Check(d.Undo() && d.Contents() == states[3] && d.Undo() && d.Contents() == states[2], "and undoes back through the surviving history");
  // An edit that changes nothing must not end the redo chain.
  d.Apply("no-op", {{Key(0), d.Contents().count(Key(0)) ? std::optional<std::string>(d.Contents().at(Key(0))) : std::nullopt}});
  d8test::Check(d.RedoDepth() == 2, "a no-op edit leaves the redo chain alone");
}

// The measured clause of D8-GH-REQ-0024: undo and redo for at least 1000 steps, and the history persists across save, close and reopen with full fidelity.
D8_EXTRA_TEST(Sq12UxTimelineThousandStepsPersist) {
  UndoTimeline t;
  const int n = 1500;
  for (int i = 1; i <= n; ++i) t.Record("edit " + std::to_string(i));
  d8test::Check(t.Count() == n && t.Position() == n, "1500 edits recorded");
  int undone = 0;
  while (t.Undo()) ++undone;
  d8test::Check(undone == n && t.Position() == 0, "all 1500 can be undone one at a time");
  int redone = 0;
  while (t.Redo()) ++redone;
  d8test::Check(redone == n && t.Position() == n, "and redone one at a time");
  // Save in the middle, close, reopen: every label, the count and the position come back, and the redo part still works.
  t.JumpTo(700);
  const std::string text = t.ToText();
  UndoTimeline u;
  d8test::Check(UndoTimeline::FromText(text, u) && u.Count() == n && u.Position() == 700, "the saved history reads back with 1500 edits at position 700");
  bool same = true;
  for (int i = 1; i <= n; ++i) same = same && u.LabelOfEdit(i) == "edit " + std::to_string(i);
  d8test::Check(same, "all 1500 labels are identical after the reload");
  d8test::Check(u.ToText() == text, "saving the reloaded history gives the same text");
  int redo_after = 0;
  while (u.Redo()) ++redo_after;
  d8test::Check(redo_after == n - 700 && u.Position() == n, "the 800 edits after the saved position can still be redone after the reload");
  d8test::Check(u.JumpTo(1).value_or(0) == 1 - n && u.Position() == 1 && u.Search("edit 1499") == std::vector<int>({1499}) && u.Search("edit 15").size() == 12, "a jump of 1499 steps back works; searching 'edit 1499' finds one edit and 'edit 15' finds the 12 labels 15, 150-159 and 1500");
}
