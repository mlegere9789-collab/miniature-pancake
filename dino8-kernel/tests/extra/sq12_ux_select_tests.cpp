// SQ12 ux squad: selection logic (ux_select.h): D8-ARCHICAD-CENSUS-0673 (criterion building material), D8-ARCHICAD-CENSUS-0679 (add matches to the
// selection), D8-AUTOCAD-CENSUS-0960 (Shift for additive selection), D8-ARCHICAD-CENSUS-0054 (quick selection of connected parts).
//
// Oracles: the scene is a literal list of eight objects; every expected id set is read off that list by hand in the comment above the check (the model's own
// Match or PassesFilters never produces an expected value).
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/ux_select.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using Ids = std::set<int>;

// id: kind, category, type, material (box: a 1 x 1 square at x = 3 (id - 1))
//  1 Solid Walls W200 Brick      2 Solid Walls W200 Concrete   3 Solid Walls W300 Brick     4 Block Doors D90 Oak
//  5 Block Doors D90 Oak         6 Mesh  Roofs R1   Tile       7 Curve Lines L (none)       8 Solid Walls W200 Brick
SelectionModel Scene() {
  struct Row { ObjectKind kind; const char* cat; const char* type; const char* mat; };
  const Row rows[] = {{ObjectKind::Solid, "Walls", "W200", "Brick"}, {ObjectKind::Solid, "Walls", "W200", "Concrete"}, {ObjectKind::Solid, "Walls", "W300", "Brick"},
                      {ObjectKind::Block, "Doors", "D90", "Oak"},    {ObjectKind::Block, "Doors", "D90", "Oak"},      {ObjectKind::Mesh, "Roofs", "R1", "Tile"},
                      {ObjectKind::Curve, "Lines", "L", ""},          {ObjectKind::Solid, "Walls", "W200", "Brick"}};
  SelectionModel m;
  int i = 0;
  for (const Row& r : rows) {
    SceneObject o;
    o.kind = r.kind;
    o.category = r.cat;
    o.type = r.type;
    o.material = r.mat;
    o.min_x = 3.0 * i;
    o.max_x = 3.0 * i + 1;
    o.min_y = 0;
    o.max_y = 1;
    m.Add(o);
    ++i;
  }
  return m;
}

Ids Sel(const SelectionModel& m) { return m.Selected(); }
Ids FromVec(const std::vector<int>& v) { return Ids(v.begin(), v.end()); }

}  // namespace

D8_EXTRA_TEST(Sq12UxSelCriterionBuildingMaterial) {
  SelectionModel m = Scene();
  Criteria c;
  c.material = "Brick";
  d8test::Check(FromVec(m.Match(c)) == Ids({1, 3, 8}) && m.Match(c) == std::vector<int>({1, 3, 8}), "material Brick matches objects 1, 3 and 8, in id order");
  c.material = "Oak";
  d8test::Check(m.Match(c) == std::vector<int>({4, 5}), "material Oak matches the two doors 4 and 5");
  c.material = "Concrete";
  d8test::Check(m.Match(c) == std::vector<int>({2}), "material Concrete matches object 2 only");
  c.material = "Tile";
  d8test::Check(m.Match(c) == std::vector<int>({6}), "material Tile matches the roof 6 only");
  c.material = "brick";
  d8test::Check(m.Match(c).empty(), "material names are compared exactly: brick is not Brick");
  c.material = "Bric";
  d8test::Check(m.Match(c).empty(), "and not by a part of the name");
  c.material = "Steel";
  d8test::Check(m.Match(c).empty(), "a material no object has matches nothing");
  c.material = "";
  d8test::Check(m.Match(c).size() == 8, "an empty material criterion is not set: all eight objects match (also object 7, which has no material)");
  // Combined with the other criteria: every set field must match.
  c.material = "Brick";
  c.type = "W200";
  d8test::Check(m.Match(c) == std::vector<int>({1, 8}), "material Brick and type W200: objects 1 and 8");
  c.type = "";
  c.kinds = KindBit(ObjectKind::Block);
  d8test::Check(m.Match(c).empty(), "material Brick and kind Block: no brick door");
  c.kinds = KindBit(ObjectKind::Solid) | KindBit(ObjectKind::Mesh);
  c.material = "Tile";
  d8test::Check(m.Match(c) == std::vector<int>({6}), "material Tile with kinds Solid or Mesh: the roof");
  c = Criteria();
  c.material = "Oak";
  c.category = "Walls";
  d8test::Check(m.Match(c).empty(), "material Oak and category Walls: none");
  // Selecting by material.
  c = Criteria();
  c.material = "Brick";
  d8test::Check(m.SelectMatching(c) == 3 && Sel(m) == Ids({1, 3, 8}), "selecting by material Brick selects 1, 3 and 8");
  m.Clear();
  m.HidePermanently({3});
  d8test::Check(m.SelectMatching(c) == 2 && Sel(m) == Ids({1, 8}), "a hidden brick object (3) is not selected");
  m.Clear();
  m.SetTypeFilter("W300");
  d8test::Check(m.SelectMatching(c) == 0 && Sel(m).empty(), "the picking filters still apply (type filter W300 leaves only hidden 3)");
  m.SetTypeFilter("");
  m.Clear();
  m.SelectMatching(c);
  Criteria oak;
  oak.material = "Oak";
  d8test::Check(m.SubtractMatching(c) == 2 && Sel(m).empty(), "subtracting material Brick removes the two selected brick objects");
  m.SelectMatching(oak);
  d8test::Check(m.SubtractMatching(c) == 0 && Sel(m) == Ids({4, 5}), "and leaves the oak doors alone");
}

D8_EXTRA_TEST(Sq12UxSelAddMatchesToSelection) {
  SelectionModel m = Scene();
  m.Pick({6});
  Criteria brick;
  brick.material = "Brick";
  d8test::Check(m.SelectMatching(brick) == 3 && Sel(m) == Ids({1, 3, 6, 8}), "adding the matches of material Brick to the selection {6} gives {1, 3, 6, 8} and returns 3");
  d8test::Check(m.SelectMatching(brick) == 0 && Sel(m) == Ids({1, 3, 6, 8}), "adding the same matches again adds nothing and changes nothing");
  Criteria walls;
  walls.category = "Walls";
  d8test::Check(m.SelectMatching(walls) == 1 && Sel(m) == Ids({1, 2, 3, 6, 8}), "adding category Walls adds only object 2 (1, 3 and 8 were selected): returns 1");
  Criteria oak;
  oak.material = "Oak";
  d8test::Check(m.SelectMatching(oak) == 2 && Sel(m) == Ids({1, 2, 3, 4, 5, 6, 8}), "adding the oak doors keeps everything selected before");
  Criteria none;
  none.category = "Stairs";
  d8test::Check(m.SelectMatching(none) == 0 && Sel(m) == Ids({1, 2, 3, 4, 5, 6, 8}), "criteria that match nothing leave the selection alone");
  // Hidden matches are not added; a type filter restricts what may be added.
  SelectionModel h = Scene();
  h.HidePermanently({2});
  h.IsolateObjects({1, 2, 3, 4});   // temporary: 5, 6, 7, 8 hidden (2 was hidden already)
  Criteria all_solid;
  all_solid.kinds = KindBit(ObjectKind::Solid);
  d8test::Check(h.SelectMatching(all_solid) == 2 && Sel(h) == Ids({1, 3}), "among the solids 1, 2, 3, 8 only the visible 1 and 3 are added (2 is hidden for good, 8 temporarily)");
  SelectionModel f = Scene();
  f.SetKindFilter(KindBit(ObjectKind::Block));
  d8test::Check(f.SelectMatching(brick) == 0 && f.Selected().empty(), "with only blocks pickable no brick solid is added");
  f.SetKindFilter(kAllKinds);
  f.SetCategoryFilter("Doors");
  d8test::Check(f.SelectMatching(oak) == 2 && Sel(f) == Ids({4, 5}) && f.SelectMatching(brick) == 0, "with category Doors pickable the oak doors can be added and the bricks cannot");
  // Ids are handed out 1, 2, 3 ... and unknown ids are skipped without stopping the rest.
  SelectionModel u;
  SceneObject blank;
  d8test::Check(u.Add(blank) == 1 && u.Add(blank) == 2 && u.Add(blank) == 3 && u.Count() == 3 && u.Find(3) != nullptr && u.Find(3)->id == 3 && u.Find(4) == nullptr && u.Find(0) == nullptr, "Add returns the new ids 1, 2, 3; Find knows exactly those");
  d8test::Check(u.Pick({99, 0, -1, 2}) == 1 && Sel(u) == Ids({2}), "unknown ids in front of a known one do not stop the picking");
  d8test::Check(!u.IsVisible(0) && !u.IsVisible(4) && u.IsVisible(1), "an unknown id is never visible, a known unhidden one is");
  // Colour criteria (0xRRGGBB): display colour and diffuse colour must each equal the criterion when set; an object without the colour never matches.
  SelectionModel k;
  {
    SceneObject o;
    o.display_rgb = 0xFF0000u; o.diffuse_rgb = 0x00FF00u; k.Add(o);        // 1 red / green
    o.display_rgb = 0xFF0000u; o.diffuse_rgb = 0x0000FFu; k.Add(o);        // 2 red / blue
    o.display_rgb = 0x0000FFu; o.diffuse_rgb = 0x00FF00u; k.Add(o);        // 3 blue / green
    SceneObject n;                                                         // 4 no colours at all
    k.Add(n);
  }
  Criteria cc;
  cc.display_rgb = 0xFF0000u;
  d8test::Check(k.Match(cc) == std::vector<int>({1, 2}), "display colour red: objects 1 and 2");
  cc.display_rgb = 0x0000FFu;
  d8test::Check(k.Match(cc) == std::vector<int>({3}), "display colour blue: object 3 only");
  cc.display_rgb = std::nullopt;
  cc.diffuse_rgb = 0x00FF00u;
  d8test::Check(k.Match(cc) == std::vector<int>({1, 3}), "diffuse colour green: objects 1 and 3");
  cc.display_rgb = 0xFF0000u;
  d8test::Check(k.Match(cc) == std::vector<int>({1}), "display red and diffuse green together: object 1 only");
  cc.diffuse_rgb = 0x123456u;
  d8test::Check(k.Match(cc).empty(), "a colour no object has matches nothing");
  // A selected object that is then hidden for good, or hidden by isolating others, leaves the selection.
  SelectionModel q = Scene();
  q.Pick({1, 2, 3});
  q.HidePermanently({2});
  d8test::Check(Sel(q) == Ids({1, 3}), "hiding object 2 for good takes it out of the selection");
  q.IsolateObjects({1});
  d8test::Check(Sel(q) == Ids({1}) && q.Indicator().active && q.Indicator().hidden_count == 6, "isolating object 1 hides the others and takes the selected 3 out of the selection (7 hidden with the permanent one: 6 temporary)");
  SelectionModel w = Scene();
  w.IsolateObjects({1, 2, 3, 4, 5, 6, 7, 8});
  d8test::Check(w.Indicator().active && w.Indicator().label == "Temporary Isolate" && w.Indicator().hidden_count == 0, "isolating everything still starts the temporary isolate state, with nothing hidden");
  // Adding is not replacing: an earlier selection outside the matches survives, and removing is a separate command.
  SelectionModel r = Scene();
  r.Pick({7});
  r.SelectMatching(oak);
  d8test::Check(Sel(r) == Ids({4, 5, 7}), "an earlier selection outside the matches (7) survives");
  d8test::Check(r.SubtractMatching(oak) == 2 && Sel(r) == Ids({7}), "removing the matches is the separate command and takes only them");
}

D8_EXTRA_TEST(Sq12UxSelShiftForAdditiveSelection) {
  // Setting on: a click replaces the selection, Shift+click adds.
  SelectionModel m = Scene();
  d8test::Check(m.Click(1, false, true) && Sel(m) == Ids({1}), "on: a plain click selects object 1");
  d8test::Check(m.Click(4, false, true) && Sel(m) == Ids({4}), "on: a plain click on 4 replaces the selection by {4}");
  d8test::Check(m.Click(6, true, true) && Sel(m) == Ids({4, 6}), "on: Shift+click adds 6");
  d8test::Check(m.Click(7, true, true) && Sel(m) == Ids({4, 6, 7}), "on: Shift+click adds 7");
  d8test::Check(!m.Click(7, true, true) && Sel(m) == Ids({4, 6, 7}), "on: Shift+click on a selected object changes nothing (reports false)");
  d8test::Check(m.Click(7, false, true) && Sel(m) == Ids({7}), "on: a plain click on a selected object leaves just that one");
  d8test::Check(!m.Click(7, false, true) && Sel(m) == Ids({7}), "on: a plain click on the only selected object changes nothing");
  // Setting off: a click adds, Shift+click removes.
  SelectionModel o = Scene();
  d8test::Check(o.Click(1, false, false) && o.Click(2, false, false) && Sel(o) == Ids({1, 2}), "off: plain clicks add");
  d8test::Check(!o.Click(2, false, false) && Sel(o) == Ids({1, 2}), "off: a plain click on a selected object changes nothing");
  d8test::Check(o.Click(2, true, false) && Sel(o) == Ids({1}), "off: Shift+click removes 2");
  d8test::Check(!o.Click(5, true, false) && Sel(o) == Ids({1}), "off: Shift+click on an unselected object changes nothing");
  // Unknown, hidden and filtered objects.
  SelectionModel p = Scene();
  p.Click(1, false, true);
  d8test::Check(!p.Click(99, false, true) && !p.Click(0, true, true) && !p.Click(-1, false, false) && Sel(p) == Ids({1}), "an unknown id changes nothing, even a plain click that would replace the selection");
  p.HidePermanently({2});
  d8test::Check(!p.Click(2, false, true) && Sel(p) == Ids({1}), "a hidden object cannot be clicked: the selection stays");
  p.SetRevealHidden(true);
  d8test::Check(p.Click(2, false, true) && Sel(p) == Ids({2}), "unless hidden objects are revealed");
  p.SetRevealHidden(false);
  p.SetKindFilter(KindBit(ObjectKind::Block));
  d8test::Check(!p.Click(3, false, true) && Sel(p) == Ids({2}) && p.Click(4, true, true) && Sel(p) == Ids({2, 4}), "an object that fails the kind filter cannot be clicked; a block can");
}

D8_EXTRA_TEST(Sq12UxSelQuickSelectConnectedParts) {
  SelectionModel m = Scene();
  d8test::Check(m.Connect(1, 2) && m.Connect(3, 2) && m.Connect(5, 4), "connect 1-2, 3-2 and 5-4");
  d8test::Check(!m.Connect(1, 2) && !m.Connect(2, 1), "the same connection again (either way round) is not new");
  d8test::Check(!m.Connect(3, 3) && !m.Connect(1, 99) && !m.Connect(0, 1) && !m.Connect(-2, 2), "an object cannot connect to itself and unknown ids cannot connect");
  // 1 - 2 - 3 is one group (chain), 4 - 5 another, 6, 7 and 8 alone.
  d8test::Check(m.QuickSelect(1) == 3 && Sel(m) == Ids({1, 2, 3}), "touching 1 selects the whole chain 1, 2, 3 (2 links 1 and 3): returns 3");
  d8test::Check(m.QuickSelect(5) == 2 && Sel(m) == Ids({1, 2, 3, 4, 5}), "touching 5 adds its group 4, 5 to the selection");
  d8test::Check(m.QuickSelect(7) == 1 && Sel(m) == Ids({1, 2, 3, 4, 5, 7}), "an object with no connections selects itself");
  d8test::Check(m.QuickSelect(2) == 0 && Sel(m).size() == 6, "touching a group that is already selected adds nothing: returns 0");
  d8test::Check(m.QuickSelect(99) == 0 && m.QuickSelect(0) == 0 && Sel(m).size() == 6, "an unknown id selects nothing");
  m.Clear();
  d8test::Check(m.QuickSelect(3) == 3 && Sel(m) == Ids({1, 2, 3}), "starting from the other end of the chain gives the same group");
  m.Clear();
  d8test::Check(m.QuickSelect(5) == 2 && Sel(m) == Ids({4, 5}), "from an empty selection, touching 5 selects only its own group 4, 5 (the links 1-2 and 2-3 elsewhere add nothing)");
  m.Clear();
  d8test::Check(m.QuickSelect(8) == 1 && Sel(m) == Ids({8}), "from an empty selection, an object with no connections selects only itself although other links exist");
  // A ring does not loop forever and a longer chain is followed to its end.
  SelectionModel r = Scene();
  r.Connect(1, 2);
  r.Connect(2, 3);
  r.Connect(3, 1);
  r.Connect(3, 4);
  r.Connect(4, 5);
  r.Connect(5, 6);
  d8test::Check(r.QuickSelect(6) == 6 && Sel(r) == Ids({1, 2, 3, 4, 5, 6}), "a ring (1, 2, 3) with a tail 3-4-5-6: touching the tail's end selects all six");
  // Hidden parts: they still pass the link on but are not selected.
  SelectionModel h = Scene();
  h.Connect(1, 2);
  h.Connect(2, 3);
  h.HidePermanently({2});
  d8test::Check(h.QuickSelect(1) == 2 && Sel(h) == Ids({1, 3}), "with 2 hidden, touching 1 still reaches 3 through it, and selects 1 and 3 only");
  h.Clear();
  d8test::Check(h.QuickSelect(2) == 2 && Sel(h) == Ids({1, 3}), "touching a hidden part selects its visible connected parts");
  h.Clear();
  h.SetRevealHidden(true);
  d8test::Check(h.QuickSelect(1) == 3 && Sel(h) == Ids({1, 2, 3}), "with hidden objects revealed the hidden part is selected too");
  // Filters apply to what is selected.
  SelectionModel f = Scene();
  f.Connect(3, 4);
  f.Connect(4, 5);
  f.SetKindFilter(KindBit(ObjectKind::Block));
  d8test::Check(f.QuickSelect(3) == 2 && Sel(f) == Ids({4, 5}), "with only blocks pickable, touching wall 3 selects the connected doors 4 and 5 and not the wall");
}
