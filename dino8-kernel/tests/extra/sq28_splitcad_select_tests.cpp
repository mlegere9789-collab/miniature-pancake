// SQ28 splitcad: the Fence, Window-polygon, Crossing-polygon and Last selection methods (row D8-AUTOCAD-SPLIT-0003, narrowed). Kernel code under test: cad2d_sq12_select.h (SelectionSession::Fence,
// WPolygon, CPolygon, Last and the segment, polygon and circle tests of sdetail they use).
// Oracle: data/sq28_splitcad_data.h from tools/xo/family_harness/gen_splitcad.py, which decides every case with exact rational geometry (segments meeting, closed-polygon membership by splitting at every
// boundary crossing, a circle meeting a segment when the segment's nearest distance is at most r and its farthest end at least r). The scene and the random queries are fixed by a seed in the generator.
#include <algorithm>
#include <string>
#include <vector>

#include "data/sq28_splitcad_data.h"
#include "dino8/kernel/cad2d_sq12_select.h"
#include "sq28_splitcad_support.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
using c2::P2;
using c2::sq12::SelObject;
using c2::sq12::SelectionSession;

void FillScene(SelectionSession& s) {
  for (const sq28data::ObjCase& o : sq28data::kScene) {
    SelObject ob;
    if (o.kind == 0) { ob.kind = SelObject::Line; ob.a = {o.a, o.b}; ob.b = {o.c, o.d}; }
    else if (o.kind == 1) { ob.kind = SelObject::Circle; ob.a = {o.a, o.b}; ob.r = o.r; }
    else { ob.kind = SelObject::Point; ob.a = {o.a, o.b}; }
    s.Add(ob);
  }
}
std::vector<P2> Pts(const std::vector<double>& v) {
  std::vector<P2> p;
  for (std::size_t i = 0; i + 1 < v.size(); i += 2) p.push_back({v[i], v[i + 1]});
  return p;
}
SelObject Seg(double x0, double y0, double x1, double y1) {
  SelObject o;
  o.kind = SelObject::Line;
  o.a = {x0, y0};
  o.b = {x1, y1};
  return o;
}
}  // namespace

D8_EXTRA_TEST(Sq28SplitcadSelectionFenceWindowPolygonCrossingPolygonAndLast) {
  // clause: D8-AUTOCAD-SPLIT-0003 1
  // Window polygon: the objects wholly inside the closed polygon (the boundary counts as inside; a line is inside when no part of it leaves the polygon, a circle when its whole disc fits, a point when
  // it is inside); a polygon of fewer than three points selects nothing.
  // clause: D8-AUTOCAD-SPLIT-0003 2
  // Crossing polygon: the objects inside the polygon or touching its boundary (a circle is taken when its curve meets the polygon, so a polygon wholly inside a circle misses it); fewer than three points selects nothing.
  // clause: D8-AUTOCAD-SPLIT-0003 3
  // Fence: the objects touched by the open polyline (lines meeting it, points on it, circles whose curve it meets; the closing side is not part of a fence), a one-point fence takes a point object at exactly that point.
  for (const sq28data::SelCase& c : sq28data::kSel) {
    SelectionSession s;
    FillScene(s);
    const std::vector<P2> poly = Pts(c.pts);
    const bool hit = c.kind == 0 ? s.WPolygon(poly) : (c.kind == 1 ? s.CPolygon(poly) : s.Fence(poly));
    std::vector<int> got = s.Selected();
    std::sort(got.begin(), got.end());
    std::string why = "selected ";
    for (int i : got) why += std::to_string(i) + " ";
    why += "instead of ";
    for (int i : c.ids) why += std::to_string(i) + " ";
    sq28::Report(c.kind == 0 ? "window polygon" : (c.kind == 1 ? "crossing polygon" : "fence"), c.label, got == c.ids && hit == !c.ids.empty(), why);
  }
  {
    SelectionSession s;
    FillScene(s);
    const bool two_w = s.WPolygon({{0, 0}, {20, 20}});
    const bool two_c = s.CPolygon({{0, 0}, {20, 20}});
    const bool none_w = s.WPolygon({});
    const bool none_c = s.CPolygon({});
    const bool no_fence = s.Fence({});
    sq28::Report("polygon methods", "fewer than three points select nothing", !two_w && !two_c && !none_w && !none_c && !no_fence && s.Selected().empty(), "something selected");
  }
  // clause: D8-AUTOCAD-SPLIT-0003 4
  // Last: the newest object (the highest number) alone is added; asking again changes nothing (false); objects added later move "last" on; in remove mode it takes the newest out of the set; an empty drawing
  // has no last object; Undo returns to the set before the last change.
  {
    SelectionSession s;
    sq28::Report("last", "an empty drawing has no last object", !s.Last() && s.Selected().empty(), "selected");
    s.Add(Seg(0, 0, 1, 0));
    s.Add(Seg(0, 1, 1, 1));
    s.Add(Seg(0, 2, 1, 2));
    sq28::Report("last", "the newest of three is number 3", s.Last() && s.Selected() == std::vector<int>({3}), "wrong set");
    sq28::Report("last", "asking again changes nothing", !s.Last() && s.Selected() == std::vector<int>({3}), "changed");
    s.Add(Seg(0, 3, 1, 3));
    sq28::Report("last", "a newer object moves last on and the set grows", s.Last() && s.Selected() == std::vector<int>({3, 4}), "wrong set");
    s.SetRemoveMode(true);
    sq28::Report("last", "remove mode takes the newest out", s.Last() && s.Selected() == std::vector<int>({3}), "wrong set");
    sq28::Report("last", "remove mode: already out changes nothing", !s.Last() && s.Selected() == std::vector<int>({3}), "changed");
    s.SetRemoveMode(false);
    sq28::Report("last", "Undo goes back one change at a time", s.Undo() && s.Selected() == std::vector<int>({3, 4}) && s.Undo() && s.Selected() == std::vector<int>({3}) && s.Undo() && s.Selected().empty() && !s.Undo(), "wrong history");
  }
  // clause: D8-AUTOCAD-SPLIT-0003 5
  // The methods add to the set (an object chosen twice stays once), work in remove mode and end a single-pick selection: a Window polygon around objects 1 and 2 then a Fence across objects 2 and 3 (bent: up x = 3 then along y = 4) gives
  // {1,2,3}; in remove mode the same fence takes 2 and 3 out again leaving {1}; in single mode the first successful method ends the selection and later ones return false.
  {
    SelectionSession s;
    s.Add(Seg(1, 1, 3, 1));   // 1
    s.Add(Seg(2, 3, 4, 3));   // 2
    s.Add(Seg(6, 0, 6, 5));   // 3
    const std::vector<P2> around = {{0, 0}, {5, 0}, {5, 4}, {0, 4}};
    sq28::Report("combine", "window polygon takes 1 and 2", s.WPolygon(around) && s.Selected() == std::vector<int>({1, 2}), "wrong set");
    const std::vector<P2> fence = {{3, 2}, {3, 4}, {7, 4}};  // crosses object 2 at (3,3) and object 3 at (6,4)
    sq28::Report("combine", "fence takes 3 and finds 2 already in", s.Fence(fence) && s.Selected() == std::vector<int>({1, 2, 3}), "wrong set");
    s.SetRemoveMode(true);
        sq28::Report("combine", "remove mode: a fence takes 2 and 3 out", s.Fence(fence) && s.Selected() == std::vector<int>({1}), "wrong set");
    sq28::Report("combine", "remove mode: a window polygon around nothing selected changes nothing", !s.CPolygon({{20, 20}, {30, 20}, {30, 30}}), "changed");
  }
  {
    SelectionSession s;
    s.Add(Seg(1, 1, 3, 1));
    s.Add(Seg(6, 0, 6, 5));
    s.SetSingle(true);
    sq28::Report("single", "the first method ends the selection, the next is refused", s.CPolygon({{0, 0}, {4, 0}, {4, 4}}) && s.Done() && !s.Last() && !s.Fence({{5, 2}, {7, 2}}) && s.Selected() == std::vector<int>({1}), "not ended");
  }
}
