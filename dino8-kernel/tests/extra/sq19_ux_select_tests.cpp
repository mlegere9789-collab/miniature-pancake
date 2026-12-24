// SQ19 ux squad: deselect all, additive selection and selection by query (ux_select.h, ux_sq16.h).
//
// Oracles, none taken from the code under test: counts and sets are worked out by hand for the small scenes, and the generated scenes are checked against a
// brute-force reference written in this file straight from the statement of each row (a plain loop over the objects with no shared code).
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/ux_select.h"
#include "dino8/kernel/ux_sq16.h"
#include "test_registry.h"

namespace {

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }

using namespace dino8::kernel::ux;

SceneObject Obj(ObjectKind kind, const std::string& category, const std::string& type, double x = 0, double y = 0) {
  SceneObject o;
  o.kind = kind;
  o.category = category;
  o.type = type;
  o.min_x = x;
  o.min_y = y;
  o.max_x = x + 1;
  o.max_y = y + 1;
  return o;
}

std::vector<int> Sorted(const std::set<int>& s) { return std::vector<int>(s.begin(), s.end()); }

// A small deterministic generator (a 64 bit linear congruential generator, the high bits used).
struct Lcg {
  std::uint64_t s;
  explicit Lcg(std::uint64_t seed) : s(seed) {}
  unsigned Next(unsigned n) {
    s = s * 6364136223846793005ULL + 1442695040888963407ULL;
    return static_cast<unsigned>((s >> 33) % n);
  }
};

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-ARCHICAD-CENSUS-0018: Deselect All.
D8_EXTRA_TEST(Sq19UxDeselectAllClearsOnlyTheSelection) {
  SelectionModel m;
  Chk(m.DeselectAll() == 0 && m.Selected().empty(), "on an empty model nothing is selected and 0 is returned");
  Chk(m.Add(Obj(ObjectKind::Curve, "Walls", "W1")) == 1, "the first object added is number 1");        // 1
  Chk(m.Add(Obj(ObjectKind::Curve, "Walls", "W2")) == 2, "the second is number 2");                    // 2
  Chk(m.Add(Obj(ObjectKind::Mesh, "Slabs", "S1")) == 3, "the third is number 3");                      // 3
  m.Add(Obj(ObjectKind::Light, "Lamps", "L1"));      // 4
  m.Add(Obj(ObjectKind::Block, "Doors", "D1"));      // 5
  m.Add(Obj(ObjectKind::Annotation, "Notes", "N1")); // 6
  Chk(m.DeselectAll() == 0, "objects but no selection: 0 is returned");
  Chk(m.Pick({1, 2, 3, 4, 5, 6}) == 6 && m.Selected() == std::set<int>({1, 2, 3, 4, 5, 6}), "six objects are selected");
  Chk(!m.Connect(1, 1) && !m.Connect(1, 99) && !m.Connect(99, 1) && m.Connect(1, 2) && !m.Connect(2, 1), "a part cannot be joined to itself or to an unknown one, and a joined pair is joined once");
  m.HidePermanently({99, 5});
  Chk(!m.IsVisible(5) && m.Selected() == std::set<int>({1, 2, 3, 4, 6}), "hiding for good (an unknown id is skipped) takes 5 out of the selection");
  m.HideObjects({99, 6});
  Chk(!m.IsVisible(6) && m.Selected() == std::set<int>({1, 2, 3, 4}), "hiding for now takes 6 out of the selection");
  m.SetCategoryFilter("Walls");
  m.SetTypeFilter("W1");
  m.SetKindFilter(kAllKinds & ~KindBit(ObjectKind::Light));
  m.SetRevealHidden(true);
  SelectionSets sets;
  sets.StoreCurrent("keep", m);
  Chk(sets.Members("keep") == std::vector<int>({1, 2, 3, 4}), "a named set holds the four");
  Chk(m.DeselectAll() == 4, "Deselect All returns the 4 objects that were selected");
  Chk(m.Selected().empty(), "the selection is empty");
  Chk(m.Count() == 6 && m.Find(3) != nullptr && m.Find(3)->category == "Slabs", "no object was removed or changed");
  Chk(!m.IsVisible(5) && !m.IsVisible(6) && m.IsVisible(1) && m.IsVisible(3), "visibility is as it was: 5 hidden for good, 6 hidden for now");
  Chk(m.Indicator().active && m.Indicator().label == "Temporary Hide" && m.Indicator().hidden_count == 1, "the temporary hide indicator is still on, with 1 object");
  Chk(m.RevealHidden(), "the reveal setting is as it was");
  Chk(m.KindFilter() == (kAllKinds & ~KindBit(ObjectKind::Light)), "the kind filter is as it was (every kind but lights)");
  Chk(sets.Members("keep") == std::vector<int>({1, 2, 3, 4}), "a stored selection set is not touched");
  m.SetRevealHidden(false);
  Chk(m.Pick({1, 2, 3, 5}) == 1 && m.Selected() == std::set<int>({1}), "the Walls and W1 filters still hold: of 1, 2, 3 and 5 only the wall of type W1 is picked");
  m.DeselectAll();
  m.SetTypeFilter("");
  Chk(m.QuickSelect(1) == 2 && m.Selected() == std::set<int>({1, 2}), "the connection 1-2 is still there: QuickSelect of 1 selects 1 and 2");
  Chk(m.QuickSelect(99) == 0, "QuickSelect of an unknown id selects nothing");
  Chk(m.DeselectAll() == 2 && m.DeselectAll() == 0 && m.Selected().empty(), "a second Deselect All returns 0");
  Chk(sets.Recall(m, "keep") == 2 && m.Selected() == std::set<int>({1, 2}), "the stored set can be recalled afterwards (the two walls pass the filter)");

  // Connections between other parts stay too, and parts that are not joined are not pulled in: 1-2 and 3-4, no filters.
  SelectionModel j;
  for (int i = 0; i < 4; ++i) j.Add(Obj(ObjectKind::Curve, "A", "t", i, 0));
  j.Connect(1, 2);
  j.Connect(3, 4);
  Chk(j.QuickSelect(3) == 2 && j.Selected() == std::set<int>({3, 4}), "QuickSelect of 3 selects the joined pair 3 and 4 only");
  Chk(j.DeselectAll() == 2 && j.QuickSelect(3) == 2 && j.Selected() == std::set<int>({3, 4}), "after Deselect All the joined pair is still joined");
  // The temporary state that is not hiding: isolating keeps its label and the model is not left in a hiding state when nothing was hidden.
  j.HideObjects({99});
  Chk(!j.Indicator().active && j.Indicator().label.empty(), "hiding an unknown object starts no temporary state");
  j.IsolateObjects({1, 2});
  Chk(j.Indicator().active && j.Indicator().label == "Temporary Isolate" && j.Indicator().hidden_count == 2, "isolating 1 and 2 hides 3 and 4: label Temporary Isolate, 2 hidden");
  Chk(j.Selected().empty(), "isolating 1 and 2 takes the hidden 3 and 4 out of the selection");
  j.DeselectAll();
  Chk(j.Indicator().active && j.Indicator().label == "Temporary Isolate" && j.Indicator().hidden_count == 2 && !j.IsVisible(3), "Deselect All leaves the isolate state as it was");

  // A large selection.
  SelectionModel big;
  for (int i = 0; i < 1000; ++i) big.Add(Obj(ObjectKind::Curve, "A", "t", i, 0));
  Criteria all;
  Chk(big.SelectMatching(all) == 1000 && big.Selected().size() == 1000, "1000 objects selected");
  Chk(big.DeselectAll() == 1000 && big.Selected().empty() && big.Count() == 1000, "all 1000 are deselected, none removed");
}

// D8-AUTOCAD-CENSUS-1316: the setting that makes a plain pick add to the selection.
D8_EXTRA_TEST(Sq19UxPickAddSwitchesAdditiveSelection) {
  SelectionModel m;
  for (int i = 0; i < 3; ++i) m.Add(Obj(ObjectKind::Curve, "A", "t", i * 10, 0));   // 1, 2, 3
  m.Add(Obj(ObjectKind::Curve, "A", "t", 40, 0));                                   // 4: hidden
  m.Add(Obj(ObjectKind::Mesh, "A", "t", 50, 0));                                    // 5: not a curve
  m.HidePermanently({4});
  m.SetKindFilter(KindBit(ObjectKind::Curve));

  // Plain pick replaces (shift_adds = true: the setting is off, a pick with Shift adds).
  Chk(m.Click(1, false, true) && m.Selected() == std::set<int>({1}), "replace mode: click 1 gives {1}");
  Chk(m.Click(2, false, true) && m.Selected() == std::set<int>({2}), "replace mode: click 2 replaces by {2}");
  Chk(!m.Click(2, false, true) && m.Selected() == std::set<int>({2}), "replace mode: click 2 again changes nothing");
  Chk(m.Click(3, true, true) && m.Selected() == std::set<int>({2, 3}), "replace mode: Shift+click 3 adds: {2, 3}");
  Chk(m.Click(1, true, true) && m.Selected() == std::set<int>({1, 2, 3}), "replace mode: Shift+click 1 adds: {1, 2, 3}");
  Chk(!m.Click(3, true, true) && m.Selected() == std::set<int>({1, 2, 3}), "replace mode: Shift+click on a selected object keeps it");
  Chk(m.Click(3, false, true) && m.Selected() == std::set<int>({3}), "replace mode: a plain click on 3 leaves {3}");
  // Picks that cannot select anything leave the selection alone, even in replace mode.
  m.Click(1, true, true);
  Chk(!m.Click(4, false, true) && m.Selected() == std::set<int>({1, 3}), "a hidden object (4) cannot be picked: no change, nothing cleared");
  Chk(!m.Click(5, false, true) && m.Selected() == std::set<int>({1, 3}), "an object of a kind that is filtered out (5) cannot be picked");
  Chk(!m.Click(99, false, true) && !m.Click(0, false, true) && !m.Click(-1, true, true) && m.Selected() == std::set<int>({1, 3}), "ids 99, 0 and -1 do not exist");
  m.SetRevealHidden(true);
  Chk(m.Click(4, false, true) && m.Selected() == std::set<int>({4}), "with hidden objects revealed the hidden object 4 is picked and replaces");
  Chk(!m.Click(99, false, true) && !m.Click(0, false, false) && m.Selected() == std::set<int>({4}), "with hidden objects revealed an id that does not exist is still not picked");
  m.SetRevealHidden(false);

  // Additive mode (shift_adds = false: the setting is on): a plain pick adds, a pick with Shift removes.
  m.Clear();
  Chk(m.Click(1, false, false) && m.Selected() == std::set<int>({1}), "additive mode: click 1 gives {1}");
  Chk(m.Click(2, false, false) && m.Selected() == std::set<int>({1, 2}), "additive mode: click 2 adds: {1, 2}");
  Chk(m.Click(3, false, false) && m.Selected() == std::set<int>({1, 2, 3}), "additive mode: click 3 adds: {1, 2, 3}");
  Chk(!m.Click(3, false, false) && m.Selected() == std::set<int>({1, 2, 3}), "additive mode: click on a selected object changes nothing");
  Chk(m.Click(2, true, false) && m.Selected() == std::set<int>({1, 3}), "additive mode: Shift+click 2 removes it: {1, 3}");
  Chk(!m.Click(2, true, false) && m.Selected() == std::set<int>({1, 3}), "additive mode: Shift+click on an unselected object changes nothing");
  Chk(m.Click(1, true, false) && m.Click(3, true, false) && m.Selected().empty(), "additive mode: Shift+click on the rest empties the selection");
  Chk(!m.Click(4, false, false) && !m.Click(5, false, false) && !m.Click(99, false, false) && m.Selected().empty(), "additive mode: hidden, filtered and unknown objects are not added");
  m.Pick({1});
  Chk(!m.Click(4, true, false) && !m.Click(99, true, false) && m.Selected() == std::set<int>({1}), "additive mode: Shift+click on those changes nothing");

  // A reference model written from the statement, against 600 random clicks in each mode on 8 objects (ids 1 to 8; 7 hidden, 8 not a curve; ids 0 and 9 do not exist).
  for (bool shift_adds : {true, false}) {
    SelectionModel r;
    for (int i = 0; i < 6; ++i) r.Add(Obj(ObjectKind::Curve, "A", "t", i, 0));
    r.Add(Obj(ObjectKind::Curve, "A", "t", 6, 0));
    r.Add(Obj(ObjectKind::Mesh, "A", "t", 7, 0));
    r.HidePermanently({7});
    r.SetKindFilter(KindBit(ObjectKind::Curve));
    std::set<int> ref;
    Lcg g(shift_adds ? 11 : 12);
    int mismatches = 0, changes = 0;
    for (int n = 0; n < 600; ++n) {
      const int id = static_cast<int>(g.Next(10));        // 0 to 9
      const bool shift = g.Next(2) == 1;
      const bool pickable = id >= 1 && id <= 6;            // 1..6 visible curves
      bool changed = false;
      if (pickable) {
        const std::set<int> before = ref;
        if (shift_adds) {
          if (!shift) ref.clear();
          ref.insert(id);
        } else if (shift) {
          ref.erase(id);
        } else {
          ref.insert(id);
        }
        changed = ref != before;
      }
      const bool got = r.Click(id, shift, shift_adds);
      if (got != changed || r.Selected() != ref) ++mismatches;
      if (changed) ++changes;
    }
    Chk(mismatches == 0 && changes > 100, std::string("600 random clicks match the reference selection in ") + (shift_adds ? "replace" : "additive") + " mode");
  }
}

// D8-RHINO-REQ-0010: select any object by query, outliner or filter, off screen too.
D8_EXTRA_TEST(Sq19UxSelectByQueryOutlinerOrFilterReachesOffScreenObjects) {
  const char* cats[] = {"Walls", "Slabs", "Doors", "Lamps"};
  const char* types[] = {"t0", "t1", "t2", "t3", "t4", "t5"};
  const char* mats[] = {"", "Concrete", "Steel"};
  int off_screen_selected = 0, scenes_with_matches = 0, queries = 0, outliner_picks = 0, off_screen_outliner = 0;
  double worst_ms = 0.0;
  for (int scene = 0; scene < 100; ++scene) {
    Lcg g(1000 + static_cast<std::uint64_t>(scene));
    SelectionModel m;
    struct Ref { ObjectKind kind; int cat, type, mat; std::optional<std::uint32_t> display, diffuse; bool hidden; bool off_screen; };
    std::vector<Ref> ref;
    for (int i = 0; i < 150; ++i) {
      Ref r;
      r.kind = static_cast<ObjectKind>(g.Next(12));
      r.cat = static_cast<int>(g.Next(4));
      r.type = static_cast<int>(g.Next(6));
      r.mat = static_cast<int>(g.Next(3));
      if (g.Next(3) == 0) r.display = 0x100000u * (1 + g.Next(3));
      if (g.Next(3) == 0) r.diffuse = 0x100u * (1 + g.Next(3));
      r.hidden = g.Next(10) == 0;
      // The screen shows x and y from 0 to 100; objects are placed anywhere from -1e5 to 1e5, most of them far outside.
      const double x = static_cast<double>(g.Next(200001)) - 100000.0, y = static_cast<double>(g.Next(200001)) - 100000.0;
      r.off_screen = x < -1 || x > 100 || y < -1 || y > 100;
      SceneObject o = Obj(r.kind, cats[r.cat], types[r.type], x, y);
      o.display_rgb = r.display;
      o.diffuse_rgb = r.diffuse;
      o.material = mats[r.mat];
      m.Add(o);
      ref.push_back(r);
    }
    std::vector<int> hide, hide_for_now;
    for (size_t i = 0; i < ref.size(); ++i) if (ref[i].hidden) hide.push_back(static_cast<int>(i) + 1);
    m.HidePermanently(hide);
    // A few more objects are hidden temporarily; they are out of reach of the query and the outliner just the same.
    for (size_t i = 0; i < ref.size(); ++i) {
      if (!ref[i].hidden && g.Next(12) == 0) {
        ref[i].hidden = true;
        hide_for_now.push_back(static_cast<int>(i) + 1);
      }
    }
    m.HideObjects(hide_for_now);
    // The filter: a kind mask (never empty), maybe a category.
    const unsigned mask = 1u + g.Next(kAllKinds);
    const int filter_cat = static_cast<int>(g.Next(5)) - 1;   // -1: none
    const int filter_type = g.Next(4) == 0 ? static_cast<int>(g.Next(3)) : -1;   // a type filter (t0, t1 or t2) in a quarter of the scenes
    m.SetKindFilter(mask);
    if (filter_cat >= 0) m.SetCategoryFilter(cats[filter_cat]);
    if (filter_type >= 0) m.SetTypeFilter(types[filter_type]);
    auto passes_filter = [&](const Ref& r) { return (mask & KindBit(r.kind)) != 0 && (filter_cat < 0 || r.cat == filter_cat) && (filter_type < 0 || r.type == filter_type); };

    // The query.
    Criteria c;
    c.kinds = 1u + g.Next(kAllKinds);
    if (g.Next(2)) c.category = cats[g.Next(4)];
    if (g.Next(2)) c.type = types[g.Next(6)];
    if (g.Next(4) == 0) c.display_rgb = 0x100000u * (1 + g.Next(3));
    if (g.Next(4) == 0) c.diffuse_rgb = 0x100u * (1 + g.Next(3));
    if (g.Next(3) == 0) c.material = mats[1 + g.Next(2)];
    std::vector<int> want_match;
    std::set<int> want_selected;
    for (size_t i = 0; i < ref.size(); ++i) {
      const Ref& r = ref[i];
      bool match = (c.kinds & KindBit(r.kind)) != 0;
      if (!c.category.empty() && c.category != cats[r.cat]) match = false;
      if (!c.type.empty() && c.type != types[r.type]) match = false;
      if (c.display_rgb && !(r.display && *r.display == *c.display_rgb)) match = false;
      if (c.diffuse_rgb && !(r.diffuse && *r.diffuse == *c.diffuse_rgb)) match = false;
      if (!c.material.empty() && c.material != mats[r.mat]) match = false;
      if (!match) continue;
      want_match.push_back(static_cast<int>(i) + 1);
      if (!r.hidden && passes_filter(r)) want_selected.insert(static_cast<int>(i) + 1);
    }
    const auto t0 = std::chrono::steady_clock::now();
    const std::vector<int> got_match = m.Match(c);
    const int n = m.SelectMatching(c);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    worst_ms = std::max(worst_ms, ms);
    ++queries;
    Chk(got_match == want_match, "scene " + std::to_string(scene) + ": the query matches exactly the objects of the reference");
    Chk(m.Selected() == want_selected && n == static_cast<int>(want_selected.size()), "scene " + std::to_string(scene) + ": the selection is the visible matches that pass the filters");
    if (!want_selected.empty()) ++scenes_with_matches;
    for (int id : want_selected) if (ref[static_cast<size_t>(id) - 1].off_screen) ++off_screen_selected;

    // The outliner: a list of ids, some unknown, some repeated.
    m.DeselectAll();
    std::vector<int> ids;
    std::set<int> want_ids;
    for (int k = 0; k < 40; ++k) {
      const int id = static_cast<int>(g.Next(170));   // 0 to 169: 0 and 151 and above do not exist
      ids.push_back(id);
      if (id >= 1 && id <= 150 && !ref[static_cast<size_t>(id) - 1].hidden && passes_filter(ref[static_cast<size_t>(id) - 1])) want_ids.insert(id);
    }
    const int added = m.Pick(ids);
    Chk(m.Selected() == want_ids && added == static_cast<int>(want_ids.size()), "scene " + std::to_string(scene) + ": picking from the outliner list gives the known, visible objects that pass the filters");
    outliner_picks += added;
    for (int id : want_ids) if (ref[static_cast<size_t>(id) - 1].off_screen) ++off_screen_outliner;
  }
  Chk(queries == 100, "100 scenes were queried");
  Chk(scenes_with_matches >= 30, "most scenes select something (" + std::to_string(scenes_with_matches) + " of 100)");
  Chk(off_screen_selected > 150, "off-screen objects are selected by the query (" + std::to_string(off_screen_selected) + " of them)");
  Chk(off_screen_outliner > 100 && outliner_picks > 100, "off-screen objects are selected from the outliner list too");
  Chk(worst_ms < 100.0, "the slowest query of 150 objects took under 100 ms");

  // The filter alone, with a hidden object revealed: a hidden off-screen wall can then be picked, and a filter excludes the rest.
  SelectionModel h;
  h.Add(Obj(ObjectKind::Curve, "Walls", "w", 5e6, -5e6));
  h.Add(Obj(ObjectKind::Mesh, "Walls", "w", 6e6, 6e6));
  h.HidePermanently({1});
  Chk(h.Pick({1, 2}) == 1 && h.Selected() == std::set<int>({2}), "a hidden object is out of reach until hidden objects are revealed");
  h.DeselectAll();
  h.SetRevealHidden(true);
  Chk(h.Pick({1, 2, 99, 0, -5, 3}) == 2 && h.Selected() == std::set<int>({1, 2}), "unknown ids in the list are skipped, with hidden objects revealed too");
  h.DeselectAll();
  Chk(h.Pick({1, 2}) == 2 && h.Selected() == std::set<int>({1, 2}), "revealed, the far off-screen hidden wall is picked too");
  h.DeselectAll();
  h.SetKindFilter(KindBit(ObjectKind::Mesh));
  Chk(h.Pick({1, 2}) == 1 && h.Selected() == std::set<int>({2}), "a kind filter for meshes leaves only the mesh");
  Criteria none;
  none.category = "Nothing";
  Chk(h.SelectMatching(none) == 0 && h.Match(none).empty(), "a query that matches nothing selects nothing");
}
