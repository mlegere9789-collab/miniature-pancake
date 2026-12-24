// SQ9 ux squad: selection filters, criteria selection, subtract, hide / isolate and the temporary-state indicator (ux_select.h).
//
// Oracles: every scene below is a literal list (kind, category, type, box, colours) and every expected selection or visibility set is the
// answer worked out by hand from that list in the comment above the check, or computed here by a plain loop over the same literal list
// (never by SelectionModel::Match or PassesFilters).  Scene objects are 1 x 1 squares on the line y in [0, 1] at x = 3 (id - 1) .. 3 (id - 1) + 1.
#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/ux_select.h"
#include "test_registry.h"

namespace {

using dino8::kernel::ux::Criteria;
using dino8::kernel::ux::KindBit;
using dino8::kernel::ux::ObjectKind;
using dino8::kernel::ux::SceneObject;
using dino8::kernel::ux::SelectionModel;

using Ids = std::set<int>;

struct Row {
  ObjectKind kind;
  const char* category;
  const char* type;
  int disp;  // -1 none, else 0xRRGGBB
  int diff;
};

// Fills a model from the literal rows; id i + 1 is rows[i], placed at x = 3 i.
SelectionModel Build(const std::vector<Row>& rows) {
  SelectionModel m;
  bool ids_ok = true;
  for (size_t i = 0; i < rows.size(); ++i) {
    SceneObject o;
    o.kind = rows[i].kind;
    o.category = rows[i].category;
    o.type = rows[i].type;
    o.min_x = 3.0 * static_cast<double>(i);
    o.max_x = o.min_x + 1.0;
    o.min_y = 0.0;
    o.max_y = 1.0;
    if (rows[i].disp >= 0) o.display_rgb = static_cast<std::uint32_t>(rows[i].disp);
    if (rows[i].diff >= 0) o.diffuse_rgb = static_cast<std::uint32_t>(rows[i].diff);
    const int id = m.Add(o);
    ids_ok = ids_ok && id == static_cast<int>(i) + 1 && m.Find(id) != nullptr && m.Find(id)->id == id && m.Find(id)->type == rows[i].type && m.Find(id)->category == rows[i].category;
  }
  ids_ok = ids_ok && m.Count() == rows.size() && m.Find(0) == nullptr && m.Find(static_cast<int>(rows.size()) + 1) == nullptr && m.Find(-3) == nullptr;
  d8test::Check(ids_ok, "setup: Add returns ids 1, 2, 3, ... and Find returns each object (and nothing for 0, -3 or one past the end)");
  // Unknown ids: never visible, ignored by a pick (which goes on to the valid ids after them), and hiding a selected object drops it from the selection.
  SelectionModel c = m;
  const bool unknown_ok = !c.IsVisible(0) && !c.IsVisible(-3) && !c.IsVisible(static_cast<int>(rows.size()) + 1) && c.IsVisible(1) && c.Pick({0, 9999, 1}) == 1 && c.Selected().count(1) == 1;
  c.HidePermanently({1});
  d8test::Check(unknown_ok && c.Selected().empty() && !c.IsVisible(1), "setup: unknown ids are never visible and do not stop a pick; hiding a selected object removes it from the selection");
  return m;
}

// 24 objects: counts Point 2, Curve 3, Surface 4, Solid 1, Mesh 5, Annotation 3, Block 2, Light 4 (all different from each other).
const std::vector<Row>& KindScene() {
  static const std::vector<Row> rows = {
      {ObjectKind::Mesh, "", "", -1, -1},       {ObjectKind::Curve, "", "", -1, -1},      {ObjectKind::Light, "", "", -1, -1},
      {ObjectKind::Surface, "", "", -1, -1},    {ObjectKind::Annotation, "", "", -1, -1}, {ObjectKind::Mesh, "", "", -1, -1},
      {ObjectKind::Block, "", "", -1, -1},      {ObjectKind::Point, "", "", -1, -1},      {ObjectKind::Curve, "", "", -1, -1},
      {ObjectKind::Light, "", "", -1, -1},      {ObjectKind::Surface, "", "", -1, -1},    {ObjectKind::Solid, "", "", -1, -1},
      {ObjectKind::Mesh, "", "", -1, -1},       {ObjectKind::Annotation, "", "", -1, -1}, {ObjectKind::Light, "", "", -1, -1},
      {ObjectKind::Surface, "", "", -1, -1},    {ObjectKind::Mesh, "", "", -1, -1},       {ObjectKind::Block, "", "", -1, -1},
      {ObjectKind::Curve, "", "", -1, -1},      {ObjectKind::Annotation, "", "", -1, -1}, {ObjectKind::Point, "", "", -1, -1},
      {ObjectKind::Light, "", "", -1, -1},      {ObjectKind::Mesh, "", "", -1, -1},       {ObjectKind::Surface, "", "", -1, -1},
  };
  return rows;
}

// KindScene with a category (even / odd position) and a type (position modulo 3) on every object.
std::vector<Row> LabelledKindScene() {
  std::vector<Row> rows = KindScene();
  static const char* const types[3] = {"T0", "T1", "T2"};
  for (size_t i = 0; i < rows.size(); ++i) {
    rows[i].category = (i % 2 == 0) ? "Even" : "Odd";
    rows[i].type = types[i % 3];
  }
  return rows;
}

Ids IdsOfKinds(const std::vector<Row>& rows, unsigned mask) {
  Ids s;
  for (size_t i = 0; i < rows.size(); ++i) if ((mask & KindBit(rows[i].kind)) != 0) s.insert(static_cast<int>(i) + 1);
  return s;
}

Ids Sel(const SelectionModel& m) { return Ids(m.Selected().begin(), m.Selected().end()); }

// A filter probe for one object: its own kind, category and type let it be picked; any other kind, category or type refuse it.
void FilterProbe(const std::vector<Row>& rows, int id, const char* what) {
  const std::string w = what;
  SelectionModel m = Build(rows);
  const SceneObject* o = m.Find(id);
  d8test::Check(o != nullptr, (w + ": probe object exists").c_str());
  if (o == nullptr) return;
  m.SetKindFilter(KindBit(o->kind));
  const bool kind_in = m.Pick({id}) == 1;
  m.Clear();
  m.SetKindFilter(dino8::kernel::ux::kAllKinds & ~KindBit(o->kind));
  const bool kind_out = m.Pick({id}) == 0;
  m.Clear();
  m.SetKindFilter(dino8::kernel::ux::kAllKinds);
  bool cat_ok = true, type_ok = true;
  if (!o->category.empty()) {
    m.SetCategoryFilter(o->category);
    cat_ok = m.Pick({id}) == 1;
    m.Clear();
    m.SetCategoryFilter(o->category + "x");
    cat_ok = cat_ok && m.Pick({id}) == 0;
    m.Clear();
    m.SetCategoryFilter("");
  }
  if (!o->type.empty()) {
    m.SetTypeFilter(o->type);
    type_ok = m.Pick({id}) == 1;
    m.Clear();
    m.SetTypeFilter(o->type + "x");
    type_ok = type_ok && m.Pick({id}) == 0;
    m.Clear();
  }
  d8test::Check(kind_in && kind_out && cat_ok && type_ok, (w + ": the filters still apply to a pick: own kind, category and type accept the object, any other refuses it").c_str());
}

// The whole scene is inside x in [-1, 100], y in [-1, 5].
int WindowAll(SelectionModel& m) { return m.BoxSelect(-1, -1, 100, 5, false); }

// Every clause of "the selection filter for kind K restricts selection to objects of kind K".
void CheckKindFilter(ObjectKind k, ObjectKind other, const char* tag) {
  const std::string t = tag;
  const std::vector<Row> rows = LabelledKindScene();
  const Ids all = IdsOfKinds(rows, dino8::kernel::ux::kAllKinds);
  const Ids want = IdsOfKinds(rows, KindBit(k));
  const Ids want_two = IdsOfKinds(rows, KindBit(k) | KindBit(other));
  d8test::Check(all.size() == 24 && !want.empty() && want.size() < 24 && want_two.size() > want.size(), (t + ": scene sanity").c_str());

  SelectionModel m = Build(rows);
  d8test::Check(m.KindFilter() == dino8::kernel::ux::kAllKinds, (t + ": by default every kind may be picked").c_str());
  d8test::Check(WindowAll(m) == 24 && Sel(m) == all, (t + ": with no restriction a window over the scene selects all 24 objects").c_str());

  m.Clear();
  m.SetKindFilter(KindBit(k));
  const int added = WindowAll(m);
  d8test::Check(Sel(m) == want && added == static_cast<int>(want.size()), (t + ": restricted to this kind a window over the scene selects exactly the objects of this kind").c_str());

  // Picking by id: every object offered, only this kind accepted; an object of another kind alone gives nothing.
  m.Clear();
  std::vector<int> every(all.begin(), all.end());
  d8test::Check(m.Pick(every) == static_cast<int>(want.size()) && Sel(m) == want, (t + ": picking every id accepts only the objects of this kind").c_str());
  m.Clear();
  int foreign = 0;
  for (int id : every) if (want.count(id) == 0) { foreign = id; break; }
  d8test::Check(foreign != 0 && m.Pick({foreign}) == 0 && m.Selected().empty(), (t + ": an object of another kind picked alone is refused").c_str());
  d8test::Check(m.Pick({999}) == 0 && m.Pick({0}) == 0 && m.Selected().empty(), (t + ": ids that name no object are ignored").c_str());

  // A crossing box that touches only the left edge of object 1 (x = 0) and reaches object 3 (x = 6) but not 4 (x = 9): objects 1, 2, 3.
  m.Clear();
  const int crossed = m.BoxSelect(1.0, 0.5, 6.0, 0.6, true);   // object 1 spans x 0..1 (touched at x = 1), object 3 starts at x = 6 (touched)
  Ids expect_cross;
  for (int id = 1; id <= 3; ++id) if (want.count(id) != 0) expect_cross.insert(id);
  d8test::Check(Sel(m) == expect_cross && crossed == static_cast<int>(expect_cross.size()), (t + ": a crossing box reaching objects 1 to 3 (edges touching) takes only those of this kind").c_str());

  // A crossing box that only touches the top edge (y = 1) or the bottom edge (y = 0) of every object takes them all; 0.0001 beyond takes none; the same on the left edge of object 1.
  m.Clear();
  m.BoxSelect(-1, 1.0, 100, 3, true);
  d8test::Check(Sel(m) == want, (t + ": a crossing box touching only the top edges y = 1 takes every object of this kind").c_str());
  m.Clear();
  m.BoxSelect(-1, -3, 100, 0.0, true);
  d8test::Check(Sel(m) == want, (t + ": a crossing box touching only the bottom edges y = 0 takes every object of this kind").c_str());
  m.Clear();
  d8test::Check(m.BoxSelect(-1, 1.0001, 100, 3, true) == 0 && m.BoxSelect(-1, -3, 100, -0.0001, true) == 0 && m.BoxSelect(-5, 0, -0.0001, 1, true) == 0, (t + ": a crossing box 0.0001 clear of the objects takes none").c_str());
  m.BoxSelect(-5, 0, 0.0, 1, true);
  d8test::Check(Sel(m) == (want.count(1) ? Ids({1}) : Ids()), (t + ": a crossing box whose right edge is at x = 0 touches object 1 only").c_str());
  m.Clear();
  d8test::Check(m.BoxSelect(-1, 0.0001, 100, 1, false) == 0 && m.BoxSelect(-1, 0, 100, 0.9999, false) == 0 && m.BoxSelect(-1, 0, 100, 1, false) == static_cast<int>(want.size()), (t + ": a window must hold the whole object: y 0.0001..1 and 0..0.9999 take none, 0..1 takes them all").c_str());

  // Window and crossing edges at the first and last object of this kind (object i spans x = 3 (i - 1) .. 3 (i - 1) + 1).
  const int lo = *want.begin(), hi = *want.rbegin();
  const double xs = 3.0 * (lo - 1), xe = 3.0 * (hi - 1) + 1.0;
  Ids no_lo = want, no_hi = want;
  no_lo.erase(lo);
  no_hi.erase(hi);
  m.Clear();
  m.BoxSelect(xs, -1, 100, 5, false);
  d8test::Check(Sel(m) == want, (t + ": a window whose left edge touches the first object of this kind takes it (edges included)").c_str());
  m.Clear();
  m.BoxSelect(xs + 0.0001, -1, 100, 5, false);
  d8test::Check(Sel(m) == no_lo, (t + ": a window 0.0001 inside that left edge cuts the first object and leaves it out").c_str());
  m.Clear();
  m.BoxSelect(-1, -1, xe, 5, false);
  d8test::Check(Sel(m) == want, (t + ": a window whose right edge touches the last object of this kind takes it").c_str());
  m.Clear();
  m.BoxSelect(-1, -1, xe - 0.0001, 5, false);
  d8test::Check(Sel(m) == no_hi, (t + ": a window 0.0001 short of that right edge cuts the last object and leaves it out").c_str());
  m.Clear();
  m.BoxSelect(xe, -1, xe + 0.5, 5, true);
  d8test::Check(Sel(m) == Ids({hi}), (t + ": a crossing box starting at the last object's right edge touches only it").c_str());
  m.Clear();
  d8test::Check(m.BoxSelect(xe + 0.0001, -1, xe + 0.5, 5, true) == 0, (t + ": a crossing box starting 0.0001 beyond that edge touches nothing").c_str());
  m.BoxSelect(xs - 0.5, -1, xs, 5, true);
  d8test::Check(Sel(m) == Ids({lo}), (t + ": a crossing box ending at the first object's left edge touches only it").c_str());
  m.Clear();
  d8test::Check(m.BoxSelect(xs - 0.5, -1, xs - 0.0001, 5, true) == 0, (t + ": a crossing box ending 0.0001 before that edge touches nothing").c_str());
  // Unknown ids in the middle of a list do not stop the pick; hiding a selected object drops it from the selection.
  SelectionModel h2 = Build(rows);
  h2.SetKindFilter(KindBit(k));
  d8test::Check(h2.Pick({999, lo, 0}) == 1 && Sel(h2) == Ids({lo}), (t + ": an unknown id before a valid one does not stop the pick").c_str());
  h2.HidePermanently({lo});
  d8test::Check(h2.Selected().empty() && !h2.IsVisible(lo) && h2.IsVisible(hi) && !h2.IsVisible(999) && !h2.IsVisible(0) && !h2.IsVisible(-7), (t + ": hiding a selected object removes it from the selection").c_str());
  m.Clear();
  // The kind filter combines with a category filter and a type filter: the intersection (positions: even or odd; types T0, T1, T2 by position modulo 3).
  m.SetKindFilter(KindBit(k));
  Ids even_k, odd_k, t1_k, odd_t2_k;
  for (int id : want) {
    if ((id - 1) % 2 == 0) even_k.insert(id); else odd_k.insert(id);
    if ((id - 1) % 3 == 1) t1_k.insert(id);
    if ((id - 1) % 2 == 1 && (id - 1) % 3 == 2) odd_t2_k.insert(id);
  }
  m.SetCategoryFilter("Even");
  WindowAll(m);
  d8test::Check(Sel(m) == even_k && !even_k.empty() && even_k.size() < want.size(), (t + ": the kind filter and a category filter together take the objects of this kind in that category").c_str());
  m.Clear();
  m.SetCategoryFilter("Odd");
  WindowAll(m);
  d8test::Check(Sel(m) == odd_k && !odd_k.empty(), (t + ": the other category takes the remaining objects of this kind").c_str());
  m.Clear();
  m.SetCategoryFilter("");
  m.SetTypeFilter("T1");
  WindowAll(m);
  d8test::Check(Sel(m) == t1_k, (t + ": the kind filter and a type filter together take the objects of this kind with that type").c_str());
  m.Clear();
  m.SetCategoryFilter("Odd");
  m.SetTypeFilter("T2");
  WindowAll(m);
  d8test::Check(Sel(m) == odd_t2_k, (t + ": kind, category and type all have to hold").c_str());
  m.Clear();
  m.SetCategoryFilter("");
  m.SetTypeFilter("");
  m.SetKindFilter(KindBit(k));

  // Two kinds allowed: the union.
  m.Clear();
  m.SetKindFilter(KindBit(k) | KindBit(other));
  WindowAll(m);
  d8test::Check(Sel(m) == want_two, (t + ": allowing a second kind adds exactly that kind").c_str());

  // No kind allowed: nothing can be picked.
  m.Clear();
  m.SetKindFilter(0);
  d8test::Check(WindowAll(m) == 0 && m.Selected().empty(), (t + ": with no kind allowed nothing is picked").c_str());

  // Hidden objects of this kind are not picked.
  m.Clear();
  m.SetKindFilter(KindBit(k));
  const int first = *want.begin();
  m.HidePermanently({first});
  WindowAll(m);
  Ids without_first = want;
  without_first.erase(first);
  d8test::Check(Sel(m) == without_first, (t + ": a hidden object of this kind is not picked").c_str());
}

D8_EXTRA_TEST(Sq9UxSelFilterMeshes) { CheckKindFilter(ObjectKind::Mesh, ObjectKind::Curve, "meshes"); }
D8_EXTRA_TEST(Sq9UxSelFilterAnnotations) { CheckKindFilter(ObjectKind::Annotation, ObjectKind::Mesh, "annotations"); }
D8_EXTRA_TEST(Sq9UxSelFilterBlocks) { CheckKindFilter(ObjectKind::Block, ObjectKind::Light, "blocks"); }
D8_EXTRA_TEST(Sq9UxSelFilterCurves) { CheckKindFilter(ObjectKind::Curve, ObjectKind::Point, "curves"); }
D8_EXTRA_TEST(Sq9UxSelFilterPoints) { CheckKindFilter(ObjectKind::Point, ObjectKind::Solid, "points"); }
D8_EXTRA_TEST(Sq9UxSelFilterLights) { CheckKindFilter(ObjectKind::Light, ObjectKind::Block, "lights"); }

// A building-like scene: ids 1..5 Walls (W200: 1, 2, 3; W300: 4, 5), ids 6..8 Doors (D90: 6, 7; D100: 8), id 9 Windows (WIN1).
const std::vector<Row>& BuildingScene() {
  static const std::vector<Row> rows = {
      {ObjectKind::Solid, "Walls", "W200", -1, -1},   {ObjectKind::Solid, "Walls", "W200", -1, -1},   {ObjectKind::Solid, "Walls", "W200", -1, -1},
      {ObjectKind::Solid, "Walls", "W300", -1, -1},   {ObjectKind::Solid, "Walls", "W300", -1, -1},   {ObjectKind::Block, "Doors", "D90", -1, -1},
      {ObjectKind::Block, "Doors", "D90", -1, -1},    {ObjectKind::Block, "Doors", "D100", -1, -1},   {ObjectKind::Block, "Windows", "WIN1", -1, -1},
  };
  return rows;
}

// D8-REVIT-REQ-0039: the category and type filters before and during box selection.
D8_EXTRA_TEST(Sq9UxSelCategoryTypeFilterBeforeAndDuring) {
  SelectionModel m = Build(BuildingScene());
  // Before: category Walls, window over everything -> ids 1..5 only.
  m.SetCategoryFilter("Walls");
  d8test::Check(WindowAll(m) == 5 && Sel(m) == Ids({1, 2, 3, 4, 5}), "category filter Walls set before a window selection picks the 5 walls only");
  // During: switch to type D90 (category filter cleared) and box-select again: the walls stay, ids 6 and 7 are added, 8 and 9 are not.
  m.SetCategoryFilter("");
  m.SetTypeFilter("D90");
  d8test::Check(WindowAll(m) == 2 && Sel(m) == Ids({1, 2, 3, 4, 5, 6, 7}), "switching to type D90 during the selection adds the 2 D90 doors and keeps the walls");
  // Category and type together are an intersection.
  m.Clear();
  m.SetCategoryFilter("Walls");
  m.SetTypeFilter("W300");
  WindowAll(m);
  d8test::Check(Sel(m) == Ids({4, 5}), "category Walls and type W300 together pick ids 4 and 5");
  m.Clear();
  m.SetCategoryFilter("Doors");
  m.SetTypeFilter("W200");
  d8test::Check(WindowAll(m) == 0 && m.Selected().empty(), "category Doors with type W200 matches nothing");
  m.Clear();
  m.SetCategoryFilter("Roofs");
  m.SetTypeFilter("");
  d8test::Check(WindowAll(m) == 0, "a category with no objects picks nothing");
  // Both cleared: everything.
  m.SetCategoryFilter("");
  d8test::Check(WindowAll(m) == 9 && m.Selected().size() == 9, "with both filters cleared the window picks all 9");
  // The box: window takes objects inside (edges included), crossing takes touching ones. Object i spans x = 3(i-1)..3(i-1)+1.
  m.Clear();
  m.SetCategoryFilter("Doors");
  m.BoxSelect(15.0, 0.0, 22.0, 1.0, false);     // window x 15..22: doors 6 (15..16), 7 (18..19), 8 (21..22) inside, edges included
  d8test::Check(Sel(m) == Ids({6, 7, 8}), "window over x 15..22 with the Doors filter takes the 3 doors lying inside, touching edges included");
  m.Clear();
  m.BoxSelect(15.5, 0.0, 21.0, 1.0, false);    // window x 15.5..21: only door 7 (18..19) lies completely inside (6 starts at 15, 8 ends at 22)
  d8test::Check(Sel(m) == Ids({7}), "a window cutting through objects takes only the one lying completely inside");
  m.Clear();
  m.BoxSelect(16.0, 0.0, 17.0, 1.0, true);   // touches door 6 (15..16) at x = 16 only
  d8test::Check(Sel(m) == Ids({6}), "a crossing box whose left edge is at x = 16 touches door 6 (right edge 16)");
  m.Clear();
  d8test::Check(m.BoxSelect(16.0001, 0.0, 17.0, 1.0, true) == 0 && m.BoxSelect(15, 0.0001, 22, 1, false) == 0 && m.BoxSelect(15, 0, 22, 0.9999, false) == 0, "0.0001 clear of the door, or a window 0.0001 too small in y, takes nothing");
  m.BoxSelect(15.5, 0.0, 21.0, 1.0, false);
  m.BoxSelect(15.5, 0.0, 21.0, 1.0, true);    // crossing x 15.5..21: door 6 (to 16) overlaps, 7 inside, 8 (starts at 21) touches
  d8test::Check(Sel(m) == Ids({6, 7, 8}), "a crossing box takes objects it overlaps or touches");
  m.Clear();
  m.BoxSelect(15.0, 1.0, 22.0, 3.0, true);   // crossing, touching the top edges y = 1
  d8test::Check(Sel(m) == Ids({6, 7, 8}), "a crossing box that only touches the top edges (y = 1) of the doors takes them");
  m.Clear();
  m.BoxSelect(15.0, -3.0, 22.0, 0.0, true);   // crossing, touching the bottom edges y = 0
  d8test::Check(Sel(m) == Ids({6, 7, 8}), "a crossing box that only touches the bottom edges (y = 0) of the doors takes them");
  m.Clear();
  d8test::Check(m.BoxSelect(15.0, 1.0001, 22.0, 3.0, true) == 0 && m.BoxSelect(15.0, -3.0, 22.0, -0.0001, true) == 0 && m.BoxSelect(15.0, 0.0, 22.0, 0.9999, false) == 0, "0.0001 clear of the doors in y takes nothing; a window short of the top edge takes nothing");
  FilterProbe(BuildingScene(), 7, "building scene");
  m.Clear();
  m.BoxSelect(100, 5, -1, -1, false);     // corners given in the opposite order
  d8test::Check(Sel(m) == Ids({6, 7, 8}), "box corners may be given in either order");
}

// D8-ARCHICAD-CENSUS-0680: subtract the objects a criteria search matches from the selection.
D8_EXTRA_TEST(Sq9UxSelSubtractMatching) {
  // ids 1..9 as in the building scene; give 1 and 6 a red display colour.
  std::vector<Row> rows = BuildingScene();
  rows[0].disp = 0xFF0000;
  rows[5].disp = 0xFF0000;
  SelectionModel m = Build(rows);
  WindowAll(m);
  d8test::Check(m.Selected().size() == 9, "all 9 objects are selected to start with");
  Criteria c;
  c.type = "W200";
  d8test::Check(m.SubtractMatching(c) == 3 && Sel(m) == Ids({4, 5, 6, 7, 8, 9}), "subtracting type W200 removes ids 1, 2, 3 and returns 3");
  Criteria again = c;
  d8test::Check(m.SubtractMatching(again) == 0 && m.Selected().size() == 6, "subtracting the same matches again removes nothing");
  Criteria cat;
  cat.category = "Doors";
  cat.kinds = KindBit(ObjectKind::Block);
  d8test::Check(m.SubtractMatching(cat) == 3 && Sel(m) == Ids({4, 5, 9}), "category Doors with kind Block removes ids 6, 7, 8");
  Criteria red;
  red.display_rgb = 0xFF0000;
  d8test::Check(m.SubtractMatching(red) == 0 && Sel(m) == Ids({4, 5, 9}), "red matches ids 1 and 6, which are no longer selected: nothing changes");
  Criteria kind;
  kind.kinds = KindBit(ObjectKind::Solid);
  d8test::Check(m.SubtractMatching(kind) == 2 && Sel(m) == Ids({9}), "kind Solid removes the remaining walls 4 and 5");
  Criteria none;
  none.category = "Roofs";
  d8test::Check(m.SubtractMatching(none) == 0 && Sel(m) == Ids({9}), "criteria matching no object leave the selection alone");
  FilterProbe(BuildingScene(), 3, "building scene");
  // Only the selected ones are touched: a fresh selection of two objects, subtract a type that spans selected and unselected.
  m.Clear();
  m.Pick({1, 4});
  Criteria w;
  w.category = "Walls";
  d8test::Check(m.SubtractMatching(w) == 2 && m.Selected().empty(), "walls 1 and 4 selected: both removed, 3 other walls were not selected and count for nothing");
}

// D8-RHINO-SELECT-0025: select objects by display colour or by the diffuse colour of the material.
D8_EXTRA_TEST(Sq9UxSelByDisplayOrDiffuseColour) {
  // ids: 1 display red; 2 display red + diffuse blue; 3 diffuse blue; 4 none; 5 display green; 6 display black (0) explicitly; 7 diffuse red.
  const std::vector<Row> rows = {
      {ObjectKind::Curve, "", "", 0xFF0000, -1}, {ObjectKind::Curve, "", "", 0xFF0000, 0x0000FF}, {ObjectKind::Mesh, "", "", -1, 0x0000FF},
      {ObjectKind::Mesh, "", "", -1, -1},        {ObjectKind::Curve, "", "", 0x00FF00, -1},       {ObjectKind::Point, "", "", 0x000000, -1},
      {ObjectKind::Mesh, "", "", -1, 0xFF0000},
  };
  SelectionModel m = Build(rows);
  Criteria red_display;
  red_display.display_rgb = 0xFF0000;
  d8test::Check(m.SelectMatching(red_display) == 2 && Sel(m) == Ids({1, 2}), "display colour red selects ids 1 and 2, not id 7 whose diffuse colour is red");
  m.Clear();
  Criteria blue_diffuse;
  blue_diffuse.diffuse_rgb = 0x0000FF;
  d8test::Check(m.SelectMatching(blue_diffuse) == 2 && Sel(m) == Ids({2, 3}), "diffuse colour blue selects ids 2 and 3");
  m.Clear();
  Criteria both = red_display;
  both.diffuse_rgb = 0x0000FF;
  d8test::Check(m.SelectMatching(both) == 1 && Sel(m) == Ids({2}), "display red and diffuse blue together select only id 2");
  m.Clear();
  Criteria black;
  black.display_rgb = 0x000000;
  d8test::Check(m.SelectMatching(black) == 1 && Sel(m) == Ids({6}), "display colour black selects only the object that has black set, not those with no colour");
  m.Clear();
  Criteria absent;
  absent.display_rgb = 0x123456;
  d8test::Check(m.SelectMatching(absent) == 0 && m.Selected().empty(), "a colour no object has selects nothing");
  Criteria diffuse_red;
  diffuse_red.diffuse_rgb = 0xFF0000;
  d8test::Check(m.SelectMatching(diffuse_red) == 1 && Sel(m) == Ids({7}), "diffuse red selects id 7");
  // The kind filter and visibility still apply; the kind mask in the criteria narrows the match.
  m.Clear();
  m.SetKindFilter(KindBit(ObjectKind::Mesh));
  d8test::Check(m.SelectMatching(red_display) == 0 && m.Selected().empty(), "colour match for curves is refused while only meshes may be picked");
  m.SetKindFilter(dino8::kernel::ux::kAllKinds);
  m.HidePermanently({1});
  d8test::Check(m.SelectMatching(red_display) == 1 && Sel(m) == Ids({2}), "a hidden object with the colour is not selected");
  Criteria red_mp = red_display;
  red_mp.kinds = KindBit(ObjectKind::Mesh) | KindBit(ObjectKind::Point);
  m.Clear();
  d8test::Check(m.SelectMatching(red_mp) == 0, "display red restricted to meshes and points matches nothing");
  FilterProbe(rows, 3, "colour scene");
}

// A scene for hide / isolate: types A (ids 1, 2, 3), B (4, 5), C (6, 7, 8, 9).
const std::vector<Row>& TypeScene() {
  static const std::vector<Row> rows = {
      {ObjectKind::Mesh, "Cat", "A", -1, -1}, {ObjectKind::Mesh, "Cat", "A", -1, -1}, {ObjectKind::Mesh, "Cat", "A", -1, -1},
      {ObjectKind::Mesh, "Cat", "B", -1, -1}, {ObjectKind::Mesh, "Cat", "B", -1, -1}, {ObjectKind::Mesh, "Cat", "C", -1, -1},
      {ObjectKind::Mesh, "Cat", "C", -1, -1}, {ObjectKind::Mesh, "Cat", "C", -1, -1}, {ObjectKind::Mesh, "Cat", "C", -1, -1},
  };
  return rows;
}

Ids Visible(const SelectionModel& m) {
  Ids s;
  for (int id = 1; id <= static_cast<int>(m.Count()); ++id) if (m.IsVisible(id)) s.insert(id);
  return s;
}

// D8-REVIT-REQ-0040: hide or isolate every element of a type in one action, by selection too, restore, and unhide only the selection.
D8_EXTRA_TEST(Sq9UxHideIsolateByTypeAndSelection) {
  const Ids everyone = {1, 2, 3, 4, 5, 6, 7, 8, 9};
  SelectionModel m = Build(TypeScene());
  d8test::Check(Visible(m) == everyone, "everything is visible at the start");
  m.HideType("B");
  d8test::Check(Visible(m) == Ids({1, 2, 3, 6, 7, 8, 9}), "hiding type B in one action hides ids 4 and 5 and nothing else");
  m.ResetTemporary();
  d8test::Check(Visible(m) == everyone, "restoring brings type B back");
  m.IsolateType("C");
  d8test::Check(Visible(m) == Ids({6, 7, 8, 9}), "isolating type C leaves only ids 6 to 9 visible");
  m.ResetTemporary();
  d8test::Check(Visible(m) == everyone, "restoring after the isolate shows everything");
  // By selection.
  m.Pick({2, 6});
  m.HideSelection();
  d8test::Check(Visible(m) == Ids({1, 3, 4, 5, 7, 8, 9}) && m.Selected().empty(), "hiding the selection {2, 6} hides them and empties the selection");
  m.ResetTemporary();
  m.Pick({3, 7});
  m.IsolateSelection();
  d8test::Check(Visible(m) == Ids({3, 7}) && Sel(m) == Ids({3, 7}), "isolating the selection {3, 7} leaves only those two, still selected");
  m.ResetTemporary();
  // Unhide only the selection: hide A and C, reveal, select ids 1 and 2, unhide: 1 and 2 return, 3 and C stay hidden.
  m.Clear();
  m.HideType("A");
  m.HideType("C");
  d8test::Check(Visible(m) == Ids({4, 5}), "types A and C hidden: only B is visible");
  d8test::Check(m.Pick({1, 2}) == 0, "hidden objects cannot be picked while not revealed");
  m.SetRevealHidden(true);
  d8test::Check(m.Pick({1, 2}) == 2, "with hidden objects revealed they can be picked");
  d8test::Check(m.UnhideSelection() == 2, "unhiding the selection reports the two objects it unhid");
  d8test::Check(Visible(m) == Ids({1, 2, 4, 5}), "only the selected ids 1 and 2 are visible again; 3 and 6 to 9 stay hidden");
  m.SetRevealHidden(false);
  d8test::Check(m.Pick({3}) == 0, "an object still hidden cannot be picked once reveal is off");
  // Isolating a type removes the objects it hides from the selection; unhiding the selection also unhides a permanently hidden object.
  SelectionModel iso = Build(TypeScene());
  iso.Pick({1, 6});
  iso.IsolateType("C");
  d8test::Check(Sel(iso) == Ids({6}), "isolating type C hides id 1, which leaves the selection; id 6 stays selected");
  SelectionModel unh = Build(TypeScene());
  unh.HidePermanently({1, 2});
  unh.SetRevealHidden(true);
  unh.Pick({1});
  d8test::Check(unh.UnhideSelection() == 1 && Visible(unh) == Ids({1, 3, 4, 5, 6, 7, 8, 9}), "unhiding a selected permanently hidden object shows it; id 2 stays hidden");
  d8test::Check(unh.UnhideSelection() == 0, "unhiding a selection that is already visible changes nothing and reports 0");
  // Permanent hide is untouched by restore and by isolate.
  SelectionModel p = Build(TypeScene());
  p.HidePermanently({1});
  p.IsolateType("A");
  d8test::Check(Visible(p) == Ids({2, 3}), "isolating type A keeps the permanently hidden id 1 hidden");
  p.ResetTemporary();
  d8test::Check(Visible(p) == Ids({2, 3, 4, 5, 6, 7, 8, 9}), "restore brings back everything except the permanently hidden id 1");
  p.HideType("B");
  p.ApplyTemporary();
  p.ResetTemporary();
  d8test::Check(Visible(p) == Ids({2, 3, 6, 7, 8, 9}), "a temporary hide made permanent is not undone by restore");
  // A type with no objects hides nothing; unknown ids are ignored (and do not stop the ones after them); a state that hid nothing is no temporary state.
  SelectionModel q = Build(TypeScene());
  q.HideType("Z");
  q.HideObjects({0, 99});
  d8test::Check(Visible(q) == everyone && !q.Indicator().active && q.Indicator().hidden_count == 0, "a type or ids that match nothing hide nothing and leave no temporary state");
  q.HideObjects({0, 99, 4});
  d8test::Check(Visible(q) == Ids({1, 2, 3, 5, 6, 7, 8, 9}) && q.Indicator().hidden_count == 1 && !q.IsVisible(99) && !q.IsVisible(0) && !q.IsVisible(-1), "unknown ids before a valid one do not stop the hide; id 4 is hidden; unknown ids are never visible");
  // Hiding a selected object permanently also takes it out of the selection.
  SelectionModel hp = Build(TypeScene());
  hp.Pick({1, 2});
  hp.HidePermanently({1, 99});
  d8test::Check(Sel(hp) == Ids({2}) && !hp.IsVisible(1) && hp.IsVisible(2), "a permanent hide removes the object from the selection; unknown ids are ignored");
  FilterProbe(TypeScene(), 5, "typed scene");
}

// D8-REVIT-PAIN-0043: hide and isolate by type, per-selection restore, and the temporary-state indicator.
D8_EXTRA_TEST(Sq9UxTemporaryStateIndicator) {
  SelectionModel m = Build(TypeScene());
  auto ind = m.Indicator();
  d8test::Check(!ind.active && ind.label.empty() && ind.hidden_count == 0, "no temporary state: the indicator is off, empty and counts 0");
  m.HideType("B");
  ind = m.Indicator();
  d8test::Check(ind.active && ind.label == "Temporary Hide" && ind.hidden_count == 2, "after hiding type B the indicator reads Temporary Hide with 2 hidden");
  m.ResetTemporary();
  ind = m.Indicator();
  d8test::Check(!ind.active && ind.hidden_count == 0 && ind.label.empty(), "after restore the indicator is off again");
  m.IsolateType("C");
  ind = m.Indicator();
  d8test::Check(ind.active && ind.label == "Temporary Isolate" && ind.hidden_count == 5, "after isolating type C the indicator reads Temporary Isolate with 5 hidden");
  // Per-selection restore: reveal, select 1 and 2, unhide: count drops by 2, indicator stays on.
  m.SetRevealHidden(true);
  m.Pick({1, 2});
  d8test::Check(m.UnhideSelection() == 2, "restoring the selection {1, 2} unhides two");
  ind = m.Indicator();
  d8test::Check(ind.active && ind.hidden_count == 3 && ind.label == "Temporary Isolate", "3 objects are still hidden by the temporary state and the indicator stays on");
  // Unhide the rest one by one; when none is left hidden the indicator goes off.
  m.Clear();
  m.Pick({3, 4, 5});
  d8test::Check(m.UnhideSelection() == 3, "the last three come back");
  ind = m.Indicator();
  d8test::Check(!ind.active && ind.hidden_count == 0, "with nothing left hidden by it the temporary state ends and the indicator is off");
  // Hide after isolate takes over the label; a permanent hide is not a temporary state.
  SelectionModel n = Build(TypeScene());
  n.IsolateType("A");
  n.HideType("A");
  ind = n.Indicator();
  d8test::Check(ind.active && ind.label == "Temporary Hide" && ind.hidden_count == 9, "a hide after an isolate changes the label to Temporary Hide; all 9 are hidden");
  SelectionModel p = Build(TypeScene());
  p.HidePermanently({1, 2});
  ind = p.Indicator();
  d8test::Check(!ind.active && ind.hidden_count == 0, "a permanent hide does not switch the indicator on");
  p.HideType("B");
  p.ApplyTemporary();
  ind = p.Indicator();
  d8test::Check(!ind.active && ind.hidden_count == 0, "making the temporary state permanent switches the indicator off");
  SelectionModel e = Build(TypeScene());
  e.IsolateType("Z");
  ind = e.Indicator();
  d8test::Check(ind.active && ind.hidden_count == 9, "isolating a type with no objects hides all 9 and the indicator is on");
  // Isolating everything hides nothing but is still an isolate state; restoring an empty selection does not end it.
  SelectionModel all = Build(TypeScene());
  all.IsolateObjects({1, 2, 3, 4, 5, 6, 7, 8, 9});
  ind = all.Indicator();
  d8test::Check(ind.active && ind.label == "Temporary Isolate" && ind.hidden_count == 0, "isolating all 9 objects hides none, yet the indicator reads Temporary Isolate with 0 hidden");
  d8test::Check(all.UnhideSelection() == 0 && all.Indicator().active, "restoring an empty selection changes nothing and the isolate state stays");
  all.ResetTemporary();
  d8test::Check(!all.Indicator().active, "restore ends it");
  FilterProbe(TypeScene(), 2, "typed scene");
}

}  // namespace
