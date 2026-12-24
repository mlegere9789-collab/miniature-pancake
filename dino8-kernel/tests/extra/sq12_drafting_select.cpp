// SQ12 drafting: the object selection methods of D8-AUTOCAD-SPLIT-0035 (Box, Auto, Fence, WPolygon, CPolygon, Group, Last, Add and Remove, Shift
// toggle, Multiple, Undo and Single) on lines, circles and points; kernel header cad2d_sq12_select.h. Expected sets are worked out by hand from plane
// geometry in the comment above each test; none is read back from the code under test.
#include <vector>

#include "dino8/kernel/cad2d_sq12_select.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace s12 = dino8::kernel::cad2d::sq12;
using c2::P2;
using IDs = std::vector<int>;

s12::SelObject Ln(double x0, double y0, double x1, double y1) {
  s12::SelObject o;
  o.kind = s12::SelObject::Line;
  o.a = {x0, y0};
  o.b = {x1, y1};
  return o;
}
s12::SelObject Ci(double x, double y, double r) {
  s12::SelObject o;
  o.kind = s12::SelObject::Circle;
  o.a = {x, y};
  o.r = r;
  return o;
}
s12::SelObject Pt(double x, double y) {
  s12::SelObject o;
  o.kind = s12::SelObject::Point;
  o.a = {x, y};
  return o;
}
// The scene: 1 line (1,1)-(3,1); 2 line (3,3)-(6,3); 3 line (5,5)-(7,5); 4 circle (2,2) r 1; 5 circle (4,4) r 1; 6 point (0,0); 7 line (-2,2)-(-1,2);
// 8 circle (2,2) r 5 (it encloses the square 0..4 without touching it); 9 point (2,5.5).
s12::SelectionSession Scene() {
  s12::SelectionSession s;
  s.Add(Ln(1, 1, 3, 1));
  s.Add(Ln(3, 3, 6, 3));
  s.Add(Ln(5, 5, 7, 5));
  s.Add(Ci(2, 2, 1));
  s.Add(Ci(4, 4, 1));
  s.Add(Pt(0, 0));
  s.Add(Ln(-2, 2, -1, 2));
  s.Add(Ci(2, 2, 5));
  s.Add(Pt(2, 5.5));
  s.DefineGroup("WALLS", {1, 2, 3});
  s.DefineGroup("ROUND", {4, 5, 99});
  s.DefineGroup("BAD", {0, 99});
  return s;
}

// By hand, the square 0..4 x 0..4:
//  Window (wholly inside): line 1 yes; line 2 no (an end at x = 6); circle 4 (centre 2,2, nearest edge 2 away) yes; circle 5 (centre on the corner) no;
//   point 6 on the corner yes (the edge counts); circle 8 no (edges 2 away, radius 5): the set {1,4,6}.
//  Crossing (touching): also line 2 (it crosses x = 4 at (4,3)) and circle 5 (the edge x = 4 is 0 to 4 from its centre, radius 1 is in between);
//   not circle 8 (every edge is 2 to 2.83 from its centre, radius 5 is outside) and not lines 3 and 7 or point 9: {1,2,4,5,6}.
//  Box: the second corner to the right of the first is a Window, to the left a Crossing; above or below does not matter; the same x is a Crossing.
//   Box from (2,0) to (2,4): the vertical segment x = 2 touches line 1 (crosses at (2,1)) and circle 4 (it passes through the centre): {1,4}.
//  Auto: a point on an object (aperture 0.1) picks it; (1.5,1.03) is 0.03 from line 1 (circle 4 is 0.09 away): {1}. From (8,8) nothing is near, so it is a Box to (3,3) (to the
//   left: Crossing of 3..8 x 3..8): line 2 and line 3 are inside, circle 5 is inside (1 from the nearest edges), circle 8 touches the edge x = 3
//   (1.41 to 6.08 from its centre, radius 5): {2,3,5,8}. From (-1,-1) to (4.5,4.5) (to the right: Window): {1,4,6}.
D8_EXTRA_TEST(Sq12DraftingSelectBoxAuto) {
  s12::SelectionSession s = Scene();
  d8test::Check(s.Window({0, 0}, {4, 4}) && s.Selected() == IDs({1, 4, 6}), "Window 0..4: lines 1, circle 4, point 6");
  s = Scene();
  d8test::Check(s.Window({4, 4}, {0, 0}) && s.Selected() == IDs({1, 4, 6}), "the corners of a Window may be given in either order");
  s = Scene();
  d8test::Check(s.Crossing({0, 0}, {4, 4}) && s.Selected() == IDs({1, 2, 4, 5, 6}), "Crossing 0..4 adds the touching line 2 and circle 5, but not circle 8 that encloses the square");
  s = Scene();
  d8test::Check(s.Box({0, 0}, {4, 4}) && s.Selected() == IDs({1, 4, 6}), "Box to the right is a Window");
  s = Scene();
  d8test::Check(s.Box({4, 4}, {0, 0}) && s.Selected() == IDs({1, 2, 4, 5, 6}), "Box to the left is a Crossing");
  s = Scene();
  d8test::Check(s.Box({0, 4}, {4, 0}) && s.Selected() == IDs({1, 4, 6}), "Box to the right and downwards is a Window");
  s = Scene();
  d8test::Check(s.Box({4, 0}, {0, 4}) && s.Selected() == IDs({1, 2, 4, 5, 6}), "Box to the left and upwards is a Crossing");
  s = Scene();
  d8test::Check(s.Box({2, 0}, {2, 4}) && s.Selected() == IDs({1, 4}), "Box with the same x is a Crossing: line 1 and circle 4");
  s = Scene();
  d8test::Check(s.Auto({1.5, 1.03}, 0.1, {9, 9}) && s.Selected() == IDs({1}), "Auto on an object picks it and ignores the second corner");
  s = Scene();
  d8test::Check(s.Auto({8, 8}, 0.1, {3, 3}) && s.Selected() == IDs({2, 3, 5, 8}), "Auto on empty space to the left: a Crossing of 3..8");
  s = Scene();
  d8test::Check(s.Auto({-1, -1}, 0.1, {4.5, 4.5}) && s.Selected() == IDs({1, 4, 6}), "Auto on empty space to the right: a Window");
  s = Scene();
  d8test::Check(!s.Window({10, 10}, {12, 12}) && s.Selected().empty() && !s.Crossing({20, 20}, {21, 21}) && !s.Box({30, 30}, {31, 31}) && !s.Auto({40, 40}, 0.1, {41, 41}) && s.Selected().empty(), "regions with no object select nothing");
}

// By hand, the fence (0,1)-(2,1)-(2,6): line 1 lies along the first part; circle 4 (centre 2,2) is 0 to 4 from the second part (radius 1 is in between);
// point 9 at (2,5.5) is on the second part; circle 5 is 2 away (no); circle 8 is 1 to 2.24 and 0 to 4 away (radius 5 is outside both): {1,4,9}.
// Triangle (0,0),(5,0),(0,5) (hypotenuse x + y = 5): WPolygon (wholly inside): line 1 (its far end has x + y = 4) yes; circle 4 (centre x + y = 4, 0.71 from the
//  hypotenuse, radius 1) no; point 6 at a corner yes; circle 8 no; line 2 and circle 5 outside: {1,6}. CPolygon (touching): also circle 4 (0.71 to 3.6 from
//  its centre across the hypotenuse); circle 8 still not (every edge is 0.71 to 3.6 away, 2 to 3.6 for the legs; radius 5 is outside); line 2 starts at x + y = 6: {1,4,6}.
// U-shaped polygon (0,0),(6,0),(6,6),(4,6),(4,2),(2,2),(2,6),(0,6): its two arms are x in 0..2 and 4..6 above y = 2. Line A (1,5)-(5,5) has both ends in the arms but
//  crosses the gap at x = 2 and 4: touching, not wholly inside. Line B (0.5,0.5)-(5.5,0.5) is in the base: both. Line C (3,3)-(3,5) is in the gap: neither.
//  Circle D (3,4) r 0.5 is in the gap: neither. Circle E (1,5) r 0.5 is in the left arm, 1 from its edge: both. Circle F (2,4) r 1 has its centre on the edge x = 2:
//  touching only (the edge is 0 to 2 from the centre). WPolygon {B, E}; CPolygon {A, B, E, F}.
D8_EXTRA_TEST(Sq12DraftingSelectFenceAndPolygons) {
  s12::SelectionSession s = Scene();
  d8test::Check(s.Fence({{0, 1}, {2, 1}, {2, 6}}) && s.Selected() == IDs({1, 4, 9}), "Fence (0,1)-(2,1)-(2,6): line 1, circle 4, point 9");
  s = Scene();
  {  // the fence is open: the line from its last point back to its first is not part of it
    s12::SelectionSession f;
    f.Add(Pt(3, 0));
    f.Add(Pt(2, 1.5));
    f.Add(Pt(4, 2));
    d8test::Check(f.Fence({{0, 0}, {4, 0}, {4, 3}}) && f.Selected() == IDs({1, 3}), "fence (0,0)-(4,0)-(4,3): the points on its two parts, not (2,1.5) on the line from the last point back to the first");
  }
  d8test::Check(!s.Fence({{20, 20}, {30, 30}}) && !s.Fence({{2, 2}}) && !s.Fence({}) && s.Selected().empty(), "a fence that touches nothing, one with a single point and an empty one select nothing");
  s = Scene();
  d8test::Check(s.Fence({{0, 0}}) && s.Selected() == IDs({6}), "a fence of one point selects the point object at that place");
  s = Scene();
  {  // the region edges all count, the one that closes the outline too: the line (-1,2)-(1,2) touches only the left edge of the square and the closing edge of the triangle
    s12::SelectionSession e;
    e.Add(Ln(-1, 2, 1, 2));
    e.Add(Ln(2, 1, 2, 3));
    d8test::Check(e.Crossing({0, 0}, {4, 4}) && e.Selected() == IDs({1, 2}), "Crossing: the line that touches only the left edge is taken (and the line inside)");
    s12::SelectionSession e2;
    e2.Add(Ln(-1, 2, 1, 2));
    e2.Add(Ln(2, 1, 2, 3));
    d8test::Check(e2.CPolygon({{0, 0}, {5, 0}, {0, 5}}) && e2.Selected() == IDs({1, 2}), "CPolygon: the line that crosses only the closing edge of the triangle is taken");
    // a line with one end exactly on the window edge and the other end inside is wholly inside (the edge counts); one that goes through the edge is not
    s12::SelectionSession e5;
    e5.Add(Ln(0, 2, 2, 2));
    e5.Add(Ln(2, 3, 0, 3));
    e5.Add(Ln(-1, 1, 2, 1));
    d8test::Check(e5.Window({0, 0}, {4, 4}) && e5.Selected() == IDs({1, 2}), "Window: lines that end exactly on the window edge from inside are taken, the line that goes through the edge is not");
    s12::SelectionSession e6;
    e6.Add(Ln(0, 2, 1, 2));
    e6.Add(Ln(-1, 1, 1, 1));
    d8test::Check(e6.WPolygon({{0, 0}, {5, 0}, {0, 5}}) && e6.Selected() == IDs({1}), "WPolygon: a line with an end on the edge of the triangle from inside is taken, the line that goes through it is not");
    s12::SelectionSession e7;  // the same triangle written the other way round (clockwise): the result does not depend on the direction of the outline
    e7.Add(Ln(0, 2, 1, 2));
    e7.Add(Ln(-1, 1, 1, 1));
    d8test::Check(e7.WPolygon({{0, 0}, {0, 5}, {5, 0}}) && e7.Selected() == IDs({1}), "WPolygon, outline written clockwise: the same line is taken, the one through the edge is not");
    s12::SelectionSession e3;
    e3.Add(Ln(2, 1, 2, 3));
    d8test::Check(!e3.Fence({{0, 0}, {4, 0}}) && e3.Selected().empty(), "a fence along y = 0 does not take the line (2,1)-(2,3) that only points at it");
    d8test::Check(e3.Fence({{0, 2}, {4, 2}}) && e3.Selected() == IDs({1}), "a fence along y = 2 crosses it");
    s12::SelectionSession e4;
    e4.Add(Ln(2, 1, 2, 3));
    d8test::Check(!e4.Crossing({0, 4}, {4, 5}) && e4.Selected().empty(), "a square above the line that its sides point at does not touch it");
  }
  s = Scene();
  d8test::Check(s.WPolygon({{0, 0}, {5, 0}, {0, 5}}) && s.Selected() == IDs({1, 6}), "WPolygon triangle: line 1 and point 6");
  s = Scene();
  d8test::Check(s.CPolygon({{0, 0}, {5, 0}, {0, 5}}) && s.Selected() == IDs({1, 4, 6}), "CPolygon triangle: also circle 4, still not circle 8");
  s = Scene();
  d8test::Check(!s.WPolygon({{0, 0}, {5, 0}}) && !s.CPolygon({{0, 0}}) && !s.WPolygon({}) && s.Selected().empty(), "a polygon needs three points");
  const std::vector<P2> u = {{0, 0}, {6, 0}, {6, 6}, {4, 6}, {4, 2}, {2, 2}, {2, 6}, {0, 6}};
  auto scene_u = []() {
    s12::SelectionSession t;
    t.Add(Ln(1, 5, 5, 5));      // A
    t.Add(Ln(0.5, 0.5, 5.5, 0.5));  // B
    t.Add(Ln(3, 3, 3, 5));      // C
    t.Add(Ci(3, 4, 0.5));       // D
    t.Add(Ci(1, 5, 0.5));       // E
    t.Add(Ci(2, 4, 1));         // F
    return t;
  };
  s12::SelectionSession t = scene_u();
  d8test::Check(t.WPolygon(u) && t.Selected() == IDs({2, 5}), "U polygon, WPolygon: line B and circle E (line A leaves the polygon between the arms)");
  t = scene_u();
  d8test::Check(t.CPolygon(u) && t.Selected() == IDs({1, 2, 5, 6}), "U polygon, CPolygon: A, B, E and the touching circle F; not C and D in the gap");
}

// Scene groups: WALLS = 1,2,3; ROUND = 4,5 and the number 99 that is no object; BAD = 0 and 99. Last is the newest object, 9.
// A pick takes the nearest object within the aperture (a circle is its curve): (1.5,1.03) is 0.03 from line 1 and 0.09 from circle 4 (the nearer wins); (2,3.05) is 0.05 from circle 4's curve (circle 8 is 3.95 away);
// (2,2) is on no object within 0.1; of two points at the same place the newer one (2) is taken. Multiple picks in one operation: (1.5,1), (5.5,3) and (1.5,1) again give {1,2}.
// Add and Remove: Window 0..4 -> {1,4,6}; in Remove mode a Window 0.9..3.1 x 0.9..1.1 (only line 1 is wholly inside) takes 1 out: {4,6}; back in Add mode the same
//  Window puts it in again. Shift: a pick with Shift on a selected object takes it out, on a free object puts it in, whatever the mode.
// Undo goes back one operation that changed the set: Window {1,4,6}, Fence adds 9, Undo {1,4,6}, Undo {}, Undo nothing. An operation that changes nothing is not recorded.
// Single: the first operation that selects something ends the selection; later ones are ignored.
D8_EXTRA_TEST(Sq12DraftingSelectModes) {
  s12::SelectionSession s = Scene();
  {
    s12::SelectionSession n;
    d8test::Check(n.Add(Pt(0, 0)) == 1 && n.Add(Pt(1, 1)) == 2 && n.Add(Ln(0, 0, 1, 0)) == 3, "objects are numbered 1, 2, 3 in the order they are added");
  }
  d8test::Check(s.Group("WALLS") && s.Selected() == IDs({1, 2, 3}), "Group WALLS: 1, 2, 3");
  d8test::Check(!s.Group("NOPE") && !s.Group("BAD") && s.Selected() == IDs({1, 2, 3}), "an unknown group and a group without valid objects change nothing");
  d8test::Check(s.Group("ROUND") && s.Selected() == IDs({1, 2, 3, 4, 5}), "Group ROUND adds 4 and 5 (the number 99 is ignored)");
  s = Scene();
  d8test::Check(s.Last() && s.Selected() == IDs({9}), "Last selects the newest object");
  s12::SelectionSession empty;
  d8test::Check(!empty.Last() && empty.Selected().empty() && !empty.Pick({0, 0}, 1) && !empty.Window({0, 0}, {1, 1}), "an empty drawing has nothing to select");
  s = Scene();
  d8test::Check(s.Pick({1.5, 1.03}, 0.1) && s.Selected() == IDs({1}) && !s.Pick({1.5, 1.03}, 0.1) && s.Selected() == IDs({1}), "Pick near line 1; picking it again without Shift changes nothing");
  s = Scene();
  d8test::Check(s.Pick({2, 3.05}, 0.1) && s.Selected() == IDs({4}), "Pick near the curve of circle 4");
  s = Scene();
  d8test::Check(!s.Pick({2, 2}, 0.1) && s.Selected().empty() && !s.Pick({1.5, 1.03}, 0.01) && s.Selected().empty(), "no object within the aperture: nothing (the centre of a circle is not on it; 0.03 is outside 0.01)");
  s12::SelectionSession two;
  two.Add(Pt(1, 1));
  two.Add(Pt(1, 1));
  d8test::Check(two.Pick({1, 1}, 0.1) && two.Selected() == IDs({2}), "of two objects at the same distance the newer one is picked");
  s = Scene();
  d8test::Check(s.PickMultiple({{1.5, 1}, {5.5, 3}, {1.5, 1}}, 0.1) && s.Selected() == IDs({1, 2}), "Multiple: two objects in one operation, a repeated one once");
  d8test::Check(s.Undo() && s.Selected().empty(), "Multiple is one operation for Undo");
  s = Scene();
  d8test::Check(!s.PickMultiple({{50, 50}}, 0.1) && s.Selected().empty(), "Multiple with no hit changes nothing");
  // add and remove modes
  s = Scene();
  s.Window({0, 0}, {4, 4});
  s.SetRemoveMode(true);
  d8test::Check(s.Window({0.9, 0.9}, {3.1, 1.1}) && s.Selected() == IDs({4, 6}), "Remove mode: the Window takes line 1 out");
  d8test::Check(!s.Window({0.9, 0.9}, {3.1, 1.1}) && s.Selected() == IDs({4, 6}), "removing what is not selected changes nothing");
  d8test::Check(s.Group("ROUND") && s.Selected() == IDs({6}), "Remove mode applies to every method: Group ROUND takes out circle 4 (5 was not in)");
  s.SetRemoveMode(false);
  d8test::Check(s.Window({0.9, 0.9}, {3.1, 1.1}) && s.Selected() == IDs({1, 6}), "Add mode again: line 1 is back");
  // shift
  s = Scene();
  s.Window({0, 0}, {4, 4});
  d8test::Check(s.Pick({1.5, 1}, 0.1, true) && s.Selected() == IDs({4, 6}), "Shift on a selected object takes it out");
  d8test::Check(s.Pick({1.5, 1}, 0.1, true) && s.Selected() == IDs({1, 4, 6}), "Shift on a free object puts it in");
  s.SetRemoveMode(true);
  d8test::Check(s.Pick({4.5, 3}, 0.1, true) && s.Selected() == IDs({1, 2, 4, 6}), "Shift puts a free object in even in Remove mode");
  d8test::Check(s.Pick({1, 1}, 0.1) && s.Selected() == IDs({2, 4, 6}), "a plain pick in Remove mode takes the object out");
  d8test::Check(!s.Pick({50, 50}, 0.1, true), "Shift on empty space does nothing");
  // undo
  s = Scene();
  s.Window({0, 0}, {4, 4});
  d8test::Check(!s.Window({0, 0}, {4, 4}), "the same Window again changes nothing");
  d8test::Check(s.Fence({{0, 1}, {2, 1}, {2, 6}}) && s.Selected() == IDs({1, 4, 6, 9}), "the Fence adds point 9");
  d8test::Check(s.Undo() && s.Selected() == IDs({1, 4, 6}), "Undo takes the Fence back");
  d8test::Check(s.Undo() && s.Selected().empty(), "Undo takes the Window back (the repeated Window was not recorded)");
  d8test::Check(!s.Undo() && s.Selected().empty(), "nothing more to undo");
  // single
  s = Scene();
  s.SetSingle(true);
  d8test::Check(!s.Window({50, 50}, {51, 51}) && !s.Done(), "Single: an operation that selects nothing does not end it");
  d8test::Check(s.Window({0, 0}, {4, 4}) && s.Done() && s.Selected() == IDs({1, 4, 6}), "the first operation that selects something ends it");
  d8test::Check(!s.Fence({{0, 1}, {2, 1}, {2, 6}}) && !s.Group("WALLS") && !s.Pick({2, 1}, 0.1) && s.Selected() == IDs({1, 4, 6}), "later operations are ignored");
  d8test::Check(s.Undo() && !s.Done() && s.Selected().empty() && s.Fence({{0, 1}, {2, 1}, {2, 6}}) && s.Done() && s.Selected() == IDs({1, 4, 9}), "Undo takes the selection back and the selection is open again for one more operation");
}

}  // namespace
