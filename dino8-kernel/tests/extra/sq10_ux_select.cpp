// SQ10 ux squad: object-type selection filters for surfaces, polysurfaces, SubD objects, control points and point clouds (ux_select.h).
//
// Oracles: the scene is a literal list built here from per-kind counts (36 objects, 12 kinds, every count different from the others where it
// matters); every expected selection is computed by a plain loop over that list, never by SelectionModel::Match or PassesFilters.
// Scene objects are 1 x 1 squares on y in [0, 1] at x = 3 (id - 1) .. 3 (id - 1) + 1.
#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/ux_select.h"
#include "test_registry.h"

namespace {

using dino8::kernel::ux::KindBit;
using dino8::kernel::ux::ObjectKind;
using dino8::kernel::ux::SceneObject;
using dino8::kernel::ux::SelectionModel;
using Ids = std::set<int>;

struct KindCount {
  ObjectKind kind;
  int count;
};

// 36 objects: Point 2, Curve 3, Surface 4, Solid 1, Mesh 5, Annotation 3, Block 2, Light 4, PointCloud 3, SubD 2, ControlPoint 5, Polysurface 2.
const std::vector<KindCount> kCounts = {{ObjectKind::Point, 2},      {ObjectKind::Curve, 3},     {ObjectKind::Surface, 4},      {ObjectKind::Solid, 1},
                                        {ObjectKind::Mesh, 5},       {ObjectKind::Annotation, 3}, {ObjectKind::Block, 2},        {ObjectKind::Light, 4},
                                        {ObjectKind::PointCloud, 3}, {ObjectKind::SubD, 2},      {ObjectKind::ControlPoint, 5}, {ObjectKind::Polysurface, 2}};

// The kind of the object at position p (0-based): the sorted list of kinds is dealt out with a stride of 7 (7 and 36 share no factor, so every
// position gets exactly one kind).
std::vector<ObjectKind> SceneKinds() {
  std::vector<ObjectKind> sorted;
  for (const KindCount& c : kCounts) for (int i = 0; i < c.count; ++i) sorted.push_back(c.kind);
  std::vector<ObjectKind> out(sorted.size(), ObjectKind::Point);
  for (size_t i = 0; i < sorted.size(); ++i) out[(i * 7) % sorted.size()] = sorted[i];
  return out;
}

SelectionModel BuildScene(const std::vector<ObjectKind>& kinds) {
  SelectionModel m;
  bool ids_ok = true;
  for (size_t i = 0; i < kinds.size(); ++i) {
    SceneObject o;
    o.kind = kinds[i];
    o.category = (i % 2 == 0) ? "Even" : "Odd";
    static const char* const types[3] = {"T0", "T1", "T2"};
    o.type = types[i % 3];
    o.min_x = 3.0 * static_cast<double>(i);
    o.max_x = o.min_x + 1.0;
    o.min_y = 0.0;
    o.max_y = 1.0;
    const int id = m.Add(o);
    ids_ok = ids_ok && id == static_cast<int>(i) + 1 && m.Find(id) != nullptr && m.Find(id)->id == id && m.Find(id)->kind == kinds[i] && m.Find(id)->type == o.type;
  }
  const int n = static_cast<int>(kinds.size());
  ids_ok = ids_ok && m.Count() == kinds.size() && m.Find(0) == nullptr && m.Find(n + 1) == nullptr && m.Find(-3) == nullptr;
  d8test::Check(ids_ok, "setup: Add returns ids 1, 2, 3, ... and Find returns each object (and nothing for 0, -3 or one past the end)");
  // Unknown ids are never visible and do not stop a pick; hiding a selected object removes it from the selection.
  SelectionModel c = m;
  const bool unknown_ok = !c.IsVisible(0) && !c.IsVisible(-3) && !c.IsVisible(n + 1) && c.IsVisible(1) && c.Pick({0, 9999, 1}) == 1 && c.Selected().count(1) == 1;
  c.HidePermanently({1});
  d8test::Check(unknown_ok && c.Selected().empty() && !c.IsVisible(1), "setup: unknown ids are never visible and do not stop a pick; hiding a selected object removes it from the selection");
  return m;
}

Ids Sel(const SelectionModel& m) { return Ids(m.Selected().begin(), m.Selected().end()); }

Ids OfKinds(const std::vector<ObjectKind>& kinds, unsigned mask) {
  Ids s;
  for (size_t i = 0; i < kinds.size(); ++i) if ((mask & KindBit(kinds[i])) != 0) s.insert(static_cast<int>(i) + 1);
  return s;
}

int WindowAll(SelectionModel& m) { return m.BoxSelect(-1, -1, 200, 5, false); }

// The bit of every kind, from the definition: kinds in declaration order are bits 0, 1, 2, ... 11.
void CheckKindBits() {
  const ObjectKind order[12] = {ObjectKind::Point,     ObjectKind::Curve, ObjectKind::Surface,      ObjectKind::Solid,      ObjectKind::Mesh,    ObjectKind::Annotation,
                                ObjectKind::Block,     ObjectKind::Light, ObjectKind::PointCloud,   ObjectKind::SubD,       ObjectKind::ControlPoint, ObjectKind::Polysurface};
  bool bits = true;
  unsigned all = 0;
  for (unsigned i = 0; i < 12; ++i) {
    bits = bits && KindBit(order[i]) == (1u << i);
    all |= KindBit(order[i]);
  }
  d8test::Check(bits && all == 4095u && dino8::kernel::ux::kAllKinds == 4095u, "the twelve kinds have bits 1, 2, 4, ... 2048 in declaration order and kAllKinds is their union 4095");
}

// Every clause of "the selection filter for kind K restricts selection to objects of kind K".
void CheckKindFilter(ObjectKind k, ObjectKind other, const char* tag) {
  const std::string t = tag;
  const std::vector<ObjectKind> kinds = SceneKinds();
  const Ids all = OfKinds(kinds, dino8::kernel::ux::kAllKinds);
  const Ids want = OfKinds(kinds, KindBit(k));
  const Ids want_two = OfKinds(kinds, KindBit(k) | KindBit(other));
  d8test::Check(all.size() == 36 && !want.empty() && want.size() < 12 && want_two.size() > want.size(), (t + ": scene sanity").c_str());
  CheckKindBits();

  SelectionModel m = BuildScene(kinds);
  d8test::Check(m.KindFilter() == dino8::kernel::ux::kAllKinds, (t + ": by default every kind may be picked").c_str());
  d8test::Check(WindowAll(m) == 36 && Sel(m) == all, (t + ": with no restriction a window over the scene selects all 36 objects").c_str());

  m.Clear();
  m.SetKindFilter(KindBit(k));
  d8test::Check(m.KindFilter() == KindBit(k), (t + ": the restriction reads back").c_str());
  const int added = WindowAll(m);
  d8test::Check(Sel(m) == want && added == static_cast<int>(want.size()), (t + ": restricted to this kind a window over the scene selects exactly the objects of this kind and reports their number").c_str());
  d8test::Check(WindowAll(m) == 0 && Sel(m) == want, (t + ": selecting again adds nothing new (0 reported)").c_str());

  // Picking by id: every id offered, only this kind accepted.
  m.Clear();
  std::vector<int> every(all.begin(), all.end());
  d8test::Check(m.Pick(every) == static_cast<int>(want.size()) && Sel(m) == want, (t + ": picking every id accepts only the objects of this kind").c_str());
  m.Clear();
  bool each_foreign = true;
  for (int id : every) if (want.count(id) == 0) { each_foreign = each_foreign && m.Pick({id}) == 0 && m.Selected().empty(); }
  bool each_own = true;
  for (int id : want) { m.Clear(); each_own = each_own && m.Pick({id}) == 1 && Sel(m) == Ids({id}); }
  d8test::Check(each_foreign && each_own, (t + ": each object of another kind picked alone is refused, each object of this kind picked alone is taken").c_str());
  m.Clear();
  d8test::Check(m.Pick({999}) == 0 && m.Pick({0}) == 0 && m.Pick({-4}) == 0 && m.Selected().empty(), (t + ": ids that name no object are ignored").c_str());
  d8test::Check(m.Pick({999, *want.begin(), 0, -4}) == 1 && Sel(m) == Ids({*want.begin()}), (t + ": an unknown id before a valid one does not stop the pick").c_str());
  m.Clear();

  // Box edges. Object i (1-based) spans x = 3 (i - 1) .. 3 (i - 1) + 1, y 0 .. 1.
  const int lo = *want.begin(), hi = *want.rbegin();
  const double xs = 3.0 * (lo - 1), xe = 3.0 * (hi - 1) + 1.0;
  Ids no_lo = want, no_hi = want;
  no_lo.erase(lo);
  no_hi.erase(hi);
  m.Clear();
  m.BoxSelect(xs, -1, 200, 5, false);
  d8test::Check(Sel(m) == want, (t + ": a window whose left edge touches the first object of this kind takes it (edges included)").c_str());
  m.Clear();
  m.BoxSelect(xs + 0.0001, -1, 200, 5, false);
  d8test::Check(Sel(m) == no_lo, (t + ": a window 0.0001 inside that left edge leaves it out").c_str());
  m.Clear();
  m.BoxSelect(-1, -1, xe, 5, false);
  d8test::Check(Sel(m) == want, (t + ": a window whose right edge touches the last object of this kind takes it").c_str());
  m.Clear();
  m.BoxSelect(-1, -1, xe - 0.0001, 5, false);
  d8test::Check(Sel(m) == no_hi, (t + ": a window 0.0001 short of that right edge leaves it out").c_str());
  m.Clear();
  d8test::Check(m.BoxSelect(-1, 0.0001, 200, 1, false) == 0 && m.BoxSelect(-1, 0, 200, 0.9999, false) == 0 && m.BoxSelect(-1, 0, 200, 1, false) == static_cast<int>(want.size()), (t + ": a window must hold the whole height: y 0.0001..1 and 0..0.9999 take none, 0..1 takes them all").c_str());
  m.Clear();
  d8test::Check(m.BoxSelect(200, 5, -1, -1, false) == static_cast<int>(want.size()) && Sel(m) == want, (t + ": the box corners may be given in either order").c_str());
  m.Clear();
  m.BoxSelect(-1, 1.0, 200, 3, true);
  d8test::Check(Sel(m) == want, (t + ": a crossing box touching only the top edges (y = 1) takes every object of this kind").c_str());
  m.Clear();
  m.BoxSelect(-1, -3, 200, 0.0, true);
  d8test::Check(Sel(m) == want, (t + ": a crossing box touching only the bottom edges (y = 0) takes every object of this kind").c_str());
  m.Clear();
  d8test::Check(m.BoxSelect(-1, 1.0001, 200, 3, true) == 0 && m.BoxSelect(-1, -3, 200, -0.0001, true) == 0, (t + ": a crossing box 0.0001 clear above or below takes none").c_str());
  m.BoxSelect(xe, -1, xe + 0.5, 5, true);
  d8test::Check(Sel(m) == Ids({hi}), (t + ": a crossing box starting at the last object's right edge takes it").c_str());
  m.Clear();
  d8test::Check(m.BoxSelect(xe + 0.0001, -1, xe + 0.5, 5, true) == 0, (t + ": a crossing box starting 0.0001 beyond that edge takes nothing").c_str());
  m.BoxSelect(xs - 0.5, -1, xs, 5, true);
  d8test::Check(Sel(m) == Ids({lo}), (t + ": a crossing box ending at the first object's left edge takes it").c_str());
  m.Clear();
  d8test::Check(m.BoxSelect(xs - 0.5, -1, xs - 0.0001, 5, true) == 0, (t + ": a crossing box ending 0.0001 before that edge takes nothing").c_str());
  // A crossing box over the first three positions takes only the objects of this kind among them.
  m.BoxSelect(0.5, 0.5, 6.0, 0.6, true);
  Ids first_three;
  for (int id = 1; id <= 3; ++id) if (want.count(id) != 0) first_three.insert(id);
  d8test::Check(Sel(m) == first_three, (t + ": a crossing box reaching objects 1 to 3 takes only those of this kind").c_str());

  // Combined with category and type filters: all of them have to hold (category Even / Odd by position, type T0 / T1 / T2 by position mod 3).
  m.Clear();
  m.SetKindFilter(KindBit(k));
  Ids even_k, odd_t2_k, t1_k;
  for (int id : want) {
    if ((id - 1) % 2 == 0) even_k.insert(id);
    if ((id - 1) % 3 == 1) t1_k.insert(id);
    if ((id - 1) % 2 == 1 && (id - 1) % 3 == 2) odd_t2_k.insert(id);
  }
  m.SetCategoryFilter("Even");
  WindowAll(m);
  d8test::Check(Sel(m) == even_k && even_k.size() < want.size(), (t + ": kind and category filters together take the objects of this kind in that category").c_str());
  m.Clear();
  m.SetCategoryFilter("");
  m.SetTypeFilter("T1");
  WindowAll(m);
  d8test::Check(Sel(m) == t1_k, (t + ": kind and type filters together take the objects of this kind with that type").c_str());
  m.Clear();
  m.SetCategoryFilter("Odd");
  m.SetTypeFilter("T2");
  WindowAll(m);
  d8test::Check(Sel(m) == odd_t2_k, (t + ": kind, category and type all have to hold").c_str());
  m.SetCategoryFilter("");
  m.SetTypeFilter("");

  // Two kinds: the union; no kinds: nothing; all kinds again: everything.
  m.Clear();
  m.SetKindFilter(KindBit(k) | KindBit(other));
  WindowAll(m);
  d8test::Check(Sel(m) == want_two, (t + ": allowing a second kind adds exactly that kind").c_str());
  m.Clear();
  m.SetKindFilter(0);
  d8test::Check(WindowAll(m) == 0 && m.Pick(every) == 0 && m.Selected().empty(), (t + ": with no kind allowed nothing is picked").c_str());
  m.SetKindFilter(dino8::kernel::ux::kAllKinds & ~KindBit(k));
  WindowAll(m);
  d8test::Check(Sel(m) == OfKinds(kinds, dino8::kernel::ux::kAllKinds & ~KindBit(k)) && Sel(m).size() == 36 - want.size(), (t + ": allowing every kind but this one takes all the others and none of this kind").c_str());
  m.Clear();
  m.SetKindFilter(dino8::kernel::ux::kAllKinds);
  WindowAll(m);
  d8test::Check(Sel(m) == all, (t + ": allowing every kind again takes everything").c_str());

  // Hidden objects of this kind are not picked, unless hidden objects are revealed.
  m.Clear();
  m.SetKindFilter(KindBit(k));
  m.HidePermanently({lo});
  WindowAll(m);
  d8test::Check(Sel(m) == no_lo, (t + ": a hidden object of this kind is not picked").c_str());
  m.Clear();
  m.SetRevealHidden(true);
  WindowAll(m);
  d8test::Check(Sel(m) == want && m.RevealHidden(), (t + ": while hidden objects are revealed it is picked").c_str());
}

// D8-RHINO-CENSUS-0378 and the other kind rows.
D8_EXTRA_TEST(Sq10UxSelFilterSurfaces) { CheckKindFilter(ObjectKind::Surface, ObjectKind::Polysurface, "surfaces"); }
D8_EXTRA_TEST(Sq10UxSelFilterPolysurfaces) { CheckKindFilter(ObjectKind::Polysurface, ObjectKind::Solid, "polysurfaces"); }
D8_EXTRA_TEST(Sq10UxSelFilterSubDs) { CheckKindFilter(ObjectKind::SubD, ObjectKind::Mesh, "subds"); }
D8_EXTRA_TEST(Sq10UxSelFilterControlPoints) { CheckKindFilter(ObjectKind::ControlPoint, ObjectKind::Point, "control points"); }
D8_EXTRA_TEST(Sq10UxSelFilterPointClouds) { CheckKindFilter(ObjectKind::PointCloud, ObjectKind::Point, "point clouds"); }

}  // namespace
