// SQ14 drafting: system-variable rows with behaviour of their own: arrays (ARRAYASSOCIATIVITY and the three array kinds), FILL / FILLMODE, SNAPBASE, DIMTFAC,
// DIMFXLON, and the read-only environment variables (include/dino8/kernel/cad2d_sq14_vars.h). Every expected value is worked out on paper in the comment above its
// test from the closed form of the shape or the plain arithmetic of the rule; none is read back from the code under test.
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq11_snap.h"
#include "dino8/kernel/cad2d_sq14_vars.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace sv = dino8::kernel::cad2d::sv;
using c2::P2;
using namespace dino8::kernel::cad2d::sq14;

bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
bool NearP(P2 p, double x, double y, double t = 1e-9) { return Near(p.x, x, t) && Near(p.y, y, t); }

// The item positions of every kind of array, from the paper values of the comment of Sq14ArraysRectPathPolar, for arrays made with the variable in `s`. The items are the same whether
// the arrays are associative or independent. Source objects: the segment (0,0)-(1,0) and the corner (0,0)-(0,2)-(1,2) with the base point (0,0) (and, for the polar kind, the same two objects
// standing at its base point (10,0)).
void CheckArrayGeometry(const sv::Store& s, const std::string& tag) {
  const std::vector<Obj> src{{{0, 0}, {1, 0}}, {{0, 0}, {0, 2}, {1, 2}}};
  auto ok = [&](bool c, const char* what) { d8test::Check(c, (tag + ": " + what).c_str()); };
  ArrayObject r = ArrayObject::MakeRect(s, src, {0, 0}, 2, 3, 5, 2, 90);
  ok(r.items().size() == 6, "rectangular 2 x 3: six items");
  const std::vector<Obj> i5 = r.ItemObjects(5);
  ok(NearP(r.items()[5].pos, -5, 4) && i5.size() == 2 && NearP(i5[0][0], -5, 4) && NearP(i5[0][1], -4, 4) && NearP(i5[1][0], -5, 4) && NearP(i5[1][1], -5, 6) && NearP(i5[1][2], -4, 6),
     "item (row 1, column 2) at (-5,4) holds both objects, each unturned");
  ok(NearP(r.items()[0].pos, 0, 0) && NearP(r.items()[1].pos, 0, 2) && NearP(r.items()[3].pos, -5, 0), "the original, the next column (0,2) and the next row (-5,0)");
  ok(ArrayObject::MakeRect(s, src, {0, 0}, 0, 3, 1, 1, 0).items().empty() && ArrayObject::MakeRect(s, src, {0, 0}, 2, 0, 1, 1, 0).items().empty(), "no rows or no columns make no items");
  ArrayObject r2 = ArrayObject::MakeRect(s, src, {1, 1}, 2, 3, 4, 5, 0);
  ok(r2.items().size() == 6 && NearP(r2.items()[0].pos, 1, 1) && NearP(r2.items()[2].pos, 11, 1) && NearP(r2.items()[3].pos, 1, 5) && NearP(r2.items()[5].pos, 11, 5), "rectangular on the X axis from (1,1): (1,1) (11,1) (1,5) (11,5)");

  ArrayObject rb = ArrayObject::MakeRect(s, {{{1, 1}, {2, 3}}}, {1, 1}, 1, 2, 0, 5, 0);
  ok(rb.items().size() == 2 && NearP(rb.ItemObjects(0)[0][0], 1, 1) && NearP(rb.ItemObjects(0)[0][1], 2, 3) && NearP(rb.ItemObjects(1)[0][0], 6, 1) && NearP(rb.ItemObjects(1)[0][1], 7, 3),
     "an object standing at the base (1,1): the second item is the object moved by (5,0)");
  PathCurve sq;
  sq.pts = {{0, 0}, {10, 0}, {10, 10}, {0, 10}};
  sq.closed = true;
  ArrayObject c = ArrayObject::MakePath(s, src, {0, 0}, sq, 4, false);
  ok(c.items().size() == 4 && NearP(c.items()[0].pos, 0, 0) && NearP(c.items()[1].pos, 10, 0) && NearP(c.items()[2].pos, 10, 10) && NearP(c.items()[3].pos, 0, 10), "closed square, 4 items: the corners, none repeated at the start");
  PathCurve sq2;
  sq2.pts = {{5, 5}, {15, 5}, {15, 15}, {5, 15}};
  sq2.closed = true;
  ArrayObject c5 = ArrayObject::MakePath(s, src, {5, 5}, sq2, 5, false);
  ok(c5.items().size() == 5 && NearP(c5.items()[0].pos, 5, 5) && NearP(c5.items()[1].pos, 13, 5) && NearP(c5.items()[2].pos, 15, 11) && NearP(c5.items()[3].pos, 11, 15) && NearP(c5.items()[4].pos, 5, 13),
     "closed square (5,5)-(15,15) of length 40, 5 items 8 apart: (5,5) (13,5) (15,11) (11,15) (5,13): the closing side counts");
  PathCurve tri;
  tri.pts = {{0, 0}, {6, 0}, {0, 8}};
  tri.closed = true;
  ArrayObject ct = ArrayObject::MakePath(s, src, {0, 0}, tri, 4, true);
  ok(ct.items().size() == 4 && NearP(ct.items()[0].pos, 0, 0) && NearP(ct.items()[1].pos, 6, 0) && NearP(ct.items()[2].pos, 2.4, 4.8) && NearP(ct.items()[3].pos, 0, 6), "closed triangle (0,0),(6,0),(0,8), length 24, 4 items at 0, 6, 12, 18: (0,0) (6,0) (2.4,4.8) (0,6)");
  ok(Near(ct.items()[1].rot_deg, 0) && Near(ct.items()[2].rot_deg, 180 - 53.13010235415598) && Near(ct.items()[3].rot_deg, -90), "aligned along the closed triangle: 0 on the base, 126.87 on the hypotenuse, -90 on the closing side");
  PathCurve two;
  two.pts = {{0, 0}, {6, 0}};
  two.closed = true;
  const ArrayObject t2 = ArrayObject::MakePath(s, src, {0, 0}, two, 3, false);
  ok(t2.items().size() == 3 && NearP(t2.items()[1].pos, 3, 0) && NearP(t2.items()[2].pos, 6, 0), "a 'closed' polyline of two points is the segment of length 6: three items at 0, 3, 6");
  PathCurve open;
  open.pts = {{0, 0}, {10, 0}, {10, 10}};
  ArrayObject o3 = ArrayObject::MakePath(s, src, {0, 0}, open, 3, false);
  ArrayObject o2 = ArrayObject::MakePath(s, src, {0, 0}, open, 2, false);
  ArrayObject o1 = ArrayObject::MakePath(s, src, {0, 0}, open, 1, false);
  ok(o3.items().size() == 3 && NearP(o3.items()[1].pos, 10, 0) && NearP(o3.items()[2].pos, 10, 10) && o2.items().size() == 2 && NearP(o2.items()[1].pos, 10, 10) && o1.items().size() == 1 && NearP(o1.items()[0].pos, 0, 0),
     "open path: 3 items reach the end; 2 items are the two ends; 1 item is the start");
  ArrayObject o5 = ArrayObject::MakePath(s, src, {0, 0}, open, 5, true);
  ok(o5.items().size() == 5 && NearP(o5.items()[2].pos, 10, 0) && Near(o5.items()[2].rot_deg, 0) && NearP(o5.items()[3].pos, 10, 5) && Near(o5.items()[3].rot_deg, 90) && Near(o5.items()[1].rot_deg, 0) && Near(o5.items()[4].rot_deg, 90),
     "aligned items turn with the path: 0 on the first leg, 90 on the second");
  PathCurve circle;
  circle.arc = true;
  circle.c = {0, 0};
  circle.r = 10;
  ArrayObject cc = ArrayObject::MakePath(s, src, {0, 0}, circle, 4, true);
  ok(cc.items().size() == 4 && NearP(cc.items()[0].pos, 10, 0) && NearP(cc.items()[1].pos, 0, 10) && NearP(cc.items()[2].pos, -10, 0) && NearP(cc.items()[3].pos, 0, -10) && Near(cc.items()[1].rot_deg, 90) && Near(cc.items()[2].rot_deg, 180) &&
         Near(cc.items()[3].rot_deg, 270),
     "a circle as the path, 4 items aligned: (10,0) (0,10) (-10,0) (0,-10) turned 0, 90, 180, 270");
  ok(NearP(cc.ItemObjects(1)[0][0], 0, 10) && NearP(cc.ItemObjects(1)[0][1], 0, 11), "the segment of item 1 stands on the circle: (0,10)-(0,11)");
  PathCurve circle2 = circle;
  circle2.c = {3, -2};
  circle2.r = 4;
  circle2.a0_deg = 90;
  ArrayObject c3 = ArrayObject::MakePath(s, src, {0, 0}, circle2, 3, false);
  ok(c3.items().size() == 3 && NearP(c3.items()[0].pos, 3, 2) && NearP(c3.items()[1].pos, 3 + 4 * std::cos(210 * 3.14159265358979323846 / 180), -2 + 4 * std::sin(210 * 3.14159265358979323846 / 180)) &&
         NearP(c3.items()[2].pos, 3 + 4 * std::cos(330 * 3.14159265358979323846 / 180), -2 + 4 * std::sin(330 * 3.14159265358979323846 / 180)),
     "a circle about (3,-2), radius 4, starting at 90 degrees, 3 items: (3,2), then 120 degrees apart");
  ArrayObject cn = ArrayObject::MakePath(s, src, {0, 0}, circle, 4, false);
  ok(NearP(cn.ItemObjects(1)[0][1], 1, 10) && Near(cn.items()[1].rot_deg, 0), "not aligned: the same item keeps its direction (0,10)-(1,10)");
  PathCurve quarter = circle;
  quarter.sweep_deg = 90;
  ArrayObject qa = ArrayObject::MakePath(s, src, {0, 0}, quarter, 3, true);
  const double h = 10 * std::sqrt(0.5);
  ok(qa.items().size() == 3 && NearP(qa.items()[0].pos, 10, 0) && NearP(qa.items()[1].pos, h, h) && NearP(qa.items()[2].pos, 0, 10) && Near(qa.items()[1].rot_deg, 45) && Near(qa.items()[2].rot_deg, 90),
     "a quarter arc, 3 items: 0, 45, 90 degrees, turned by the same");
  PathCurve dot;
  dot.pts = {{3, 3}};
  PathCurve flat;
  flat.arc = true;
  ok(ArrayObject::MakePath(s, src, {0, 0}, dot, 3, false).items().empty() && ArrayObject::MakePath(s, src, {0, 0}, flat, 3, false).items().empty() && ArrayObject::MakePath(s, src, {0, 0}, open, 0, false).items().empty(),
     "a path of one point, an arc of radius 0 and a count of 0 make no items");

  const std::vector<Obj> src_p{{{10, 0}, {11, 0}}, {{10, 0}, {10, 2}, {11, 2}}};  // the same two objects standing at the base point (10,0)
  ArrayObject po = ArrayObject::MakePolar(s, src_p, {10, 0}, {0, 0}, 3, 180, true);
  ok(po.items().size() == 3 && NearP(po.items()[0].pos, 10, 0) && NearP(po.items()[1].pos, 0, 10) && NearP(po.items()[2].pos, -10, 0) && Near(po.items()[2].rot_deg, 180) && Near(po.items()[1].rot_deg, 90), "polar, 3 items over 180 degrees");
  ok(NearP(po.ItemObjects(1)[0][0], 0, 10) && NearP(po.ItemObjects(1)[0][1], 0, 11) && NearP(po.ItemObjects(1)[1][1], -2, 10) && NearP(po.ItemObjects(1)[1][2], -2, 11),
     "rotating items: item 1 holds the segment (0,10)-(0,11) and the corner (0,10)-(-2,10)-(-2,11), both turned 90 degrees");
  ArrayObject pn = ArrayObject::MakePolar(s, src_p, {10, 0}, {0, 0}, 3, 180, false);
  ok(NearP(pn.ItemObjects(1)[0][1], 1, 10) && NearP(pn.ItemObjects(1)[1][2], 1, 12) && Near(pn.items()[1].rot_deg, 0), "items that do not rotate keep their direction: (0,10)-(1,10)");
  ArrayObject pf = ArrayObject::MakePolar(s, src, {10, 0}, {0, 0}, 4, 360, true);
  ok(pf.items().size() == 4 && NearP(pf.items()[3].pos, 0, -10), "a full circle of 4 items: the items do not repeat the original");
  ArrayObject pc = ArrayObject::MakePolar(s, src, {7, 5}, {3, 2}, 4, 360, true);
  ok(pc.items().size() == 4 && NearP(pc.items()[0].pos, 7, 5) && NearP(pc.items()[1].pos, 0, 6) && NearP(pc.items()[2].pos, -1, -1) && NearP(pc.items()[3].pos, 6, -2), "about the centre (3,2) from (7,5): (7,5) (0,6) (-1,-1) (6,-2)");
  ArrayObject ps = ArrayObject::MakePolar(s, src, {10, 0}, {0, 0}, 1, 360, true);
  ok(ps.items().size() == 1 && NearP(ps.items()[0].pos, 10, 0), "one item is the original");
  ok(ArrayObject::MakePolar(s, src, {10, 0}, {0, 0}, 0, 360, true).items().empty(), "a count of zero makes no items");
}

// D8-AUTOCAD-CENSUS-0204: "Dino 8 provides the ARRAYASSOCIATIVITY system variable, which holds or controls: new arrays are associative by default."
// The variable is 0 or 1 and is 1 in a new drawing (imperial and metric): 2, -1 and 0.5 and words are refused, the value stays. Every new array (rectangular, path and polar)
// follows it. With 1 the array is associative: editing the item count (or rows and columns, or the base point) re-evaluates the items. With 0 it is an independent set
// of copies: every edit is refused and the items stay. Paper: rectangular 2 rows x 3 columns at spacing 4 (rows) and 5 (columns) from (1,1): (1,1) (6,1) (11,1) (1,5) (6,5) (11,5);
// as 3 x 3: nine items, the ninth (11,9). Path (0,0)-(10,0)-(10,10), 3 items: length 20, step 10: (0,0) (10,0) (10,10); 5 items: step 5: (0,0) (5,0) (10,0) (10,5) (10,10).
// Polar about the origin from (10,0), 4 items: (10,0) (0,10) (-10,0) (0,-10); 6 items: step 60 degrees, the second (5, 8.66025). The items of every kind (also aligned paths, circles
// and arcs) are the same in both modes (CheckArrayGeometry).
D8_EXTRA_TEST(Sq14ArrayAssociativityVariable) {
  d8test::Check(sv::Store(false).Num("ARRAYASSOCIATIVITY") == 1 && sv::Store(true).Num("ARRAYASSOCIATIVITY") == 1, "ARRAYASSOCIATIVITY is 1 in a new drawing, imperial and metric");
  sv::Store s(false);
  d8test::Check(s.SetNumber("ARRAYASSOCIATIVITY", 0) == sv::Res::Ok && s.Num("ARRAYASSOCIATIVITY") == 0 && s.SetNumber("ARRAYASSOCIATIVITY", 1) == sv::Res::Ok && s.Num("ARRAYASSOCIATIVITY") == 1, "0 and 1 are accepted");
  d8test::Check(s.SetNumber("ARRAYASSOCIATIVITY", 2) == sv::Res::OutOfRange && s.SetNumber("ARRAYASSOCIATIVITY", -1) == sv::Res::OutOfRange && s.SetText("ARRAYASSOCIATIVITY", "0.5") == sv::Res::BadType &&
                    s.SetText("ARRAYASSOCIATIVITY", "yes") == sv::Res::BadType && s.Num("ARRAYASSOCIATIVITY") == 1,
                "2, -1, 0.5 and a word are refused and the value stays");
  const std::vector<Obj> src{{{0, 0}, {1, 0}}};
  PathCurve path;
  path.pts = {{0, 0}, {10, 0}, {10, 10}};
  for (int mode = 1; mode >= 0; --mode) {
    s.SetNumber("ARRAYASSOCIATIVITY", mode);
    CheckArrayGeometry(s, mode ? "ARRAYASSOCIATIVITY 1" : "ARRAYASSOCIATIVITY 0");
    ArrayObject r = ArrayObject::MakeRect(s, src, {1, 1}, 2, 3, 4, 5, 0);
    ArrayObject p = ArrayObject::MakePath(s, src, {0, 0}, path, 3, false);
    ArrayObject q = ArrayObject::MakePolar(s, src, {10, 0}, {0, 0}, 4, 360, true);
    const std::string w = mode ? "ARRAYASSOCIATIVITY 1: " : "ARRAYASSOCIATIVITY 0: ";
    d8test::Check(r.associative() == (mode == 1) && p.associative() == (mode == 1) && q.associative() == (mode == 1), (w + "new arrays of all three kinds follow the variable").c_str());
    d8test::Check(r.items().size() == 6 && NearP(r.items()[0].pos, 1, 1) && NearP(r.items()[2].pos, 11, 1) && NearP(r.items()[3].pos, 1, 5) && NearP(r.items()[5].pos, 11, 5), (w + "rectangular items before editing").c_str());
    d8test::Check(p.items().size() == 3 && NearP(p.items()[1].pos, 10, 0) && NearP(p.items()[2].pos, 10, 10), (w + "path items before editing").c_str());
    d8test::Check(q.items().size() == 4 && NearP(q.items()[1].pos, 0, 10) && NearP(q.items()[2].pos, -10, 0) && NearP(q.items()[3].pos, 0, -10), (w + "polar items before editing").c_str());
    const bool a = r.SetRowsCols(3, 3), b = p.SetCount(5), c = q.SetCount(6);
    d8test::Check(a == (mode == 1) && b == (mode == 1) && c == (mode == 1), (w + "editing is accepted only for an associative array").c_str());
    if (mode == 1) {
      d8test::Check(r.items().size() == 9 && NearP(r.items()[8].pos, 11, 9), "associative rectangular array: 3 x 3, the ninth item (11,9)");
      d8test::Check(p.items().size() == 5 && NearP(p.items()[1].pos, 5, 0) && NearP(p.items()[3].pos, 10, 5), "associative path array: five items");
      d8test::Check(q.items().size() == 6 && NearP(q.items()[1].pos, 5, 10 * std::sin(60 * 3.14159265358979323846 / 180)), "associative polar array: six items 60 degrees apart");
    } else {
      d8test::Check(r.items().size() == 6 && p.items().size() == 3 && q.items().size() == 4 && NearP(r.items()[5].pos, 11, 5), "independent arrays: nothing changed");
      d8test::Check(!r.MoveBase({3, 3}) && !p.SetPath(path) && !r.SetSpacing(9, 9) && NearP(r.items()[0].pos, 1, 1), "independent arrays: every other edit is refused too");
    }
  }
  // An associative array made independent keeps its items and refuses edits.
  s.SetNumber("ARRAYASSOCIATIVITY", 1);
  ArrayObject d = ArrayObject::MakeRect(s, src, {1, 1}, 2, 3, 4, 5, 0);
  d.Detach();
  d8test::Check(!d.associative() && !d.SetCount(2) && d.items().size() == 6, "a detached array refuses edits");
}

// D8-AUTOCAD-MODIFY-0081: "Dino 8 must create associative rectangular, path and polar arrays of objects or blocks, where each array item may contain several objects and
// path arrays follow any open or closed curve-type path object."
// Source: two objects, the segment (0,0)-(1,0) and the corner (0,0)-(0,2)-(1,2); the base point is (0,0).
// Rectangular, 2 rows x 3 columns, column spacing 2, row spacing 5, axis at 90 degrees (columns go up, rows go left): u = (0,1), v = (-1,0); item (row 1, column 2) at 2*2*u + 5*v =
// (-5,4): the segment becomes (-5,4)-(-4,4) (the axis turns the array, not the items: each object keeps its own direction), the corner (-5,4)-(-5,6)-(-4,6).
// Path array (all with the base point on the path start): the closed square (0,0),(10,0),(10,10),(0,10) has length 40; 4 items: step 10: (0,0) (10,0) (10,10) (0,10) (no item repeated at the
// start). The closed triangle (0,0),(6,0),(0,8) has length 6 + 10 + 8 = 24: 4 items at 0, 6, 12, 18 along it: (0,0); (6,0); 6 along the hypotenuse (direction (-0.6,0.8)) from (6,0): (2.4,4.8); 2 along
// the closing side up from (0,8) down: (0,6); aligned they turn by 0, 0, 126.87 (the hypotenuse) and -90 (the closing side). A polyline of two points is the segment itself even when marked closed.
// The open path (0,0),(10,0),(10,10), 3 items: (0,0) (10,0) (10,10); 2 items: the ends (0,0) (10,10); 1 item: the start. Circle about (0,0), radius 10, 4 items: (10,0) (0,10) (-10,0) (0,-10),
// aligned the item turns by 0, 90, 180, 270: the segment of item 1 becomes (0,10)-(0,11). A circle about (3,-2), radius 4, starting at 90 degrees, 3 items 120 degrees apart. The quarter arc of the
// first circle (0 to 90 degrees), 3 items: 0, 45, 90 degrees: (10,0) (7.07107,7.07107) (0,10); aligned the second turns by 45. Items on a straight stretch have the turn of that stretch:
// path (0,0),(10,0),(10,10), 5 items: the 3rd item (10,0) is the end of the first leg (turn 0), the 4th (10,5) turn 90.
// Polar about the origin from (10,0), 3 items over 180 degrees: step 90: (10,0) (0,10) (-10,0); the segment of item 1 turns with the array: (0,10)-(0,11); not rotating: (0,10)-(1,10).
// Associative: moving the base point by (2,2) shifts a rectangular array by (2,2); an edit that would give no items (0 rows, count 0, a path of one point) is refused and changes nothing.
D8_EXTRA_TEST(Sq14ArraysRectPathPolar) {
  sv::Store s(false);
  CheckArrayGeometry(s, "arrays");
  const std::vector<Obj> src{{{0, 0}, {1, 0}}, {{0, 0}, {0, 2}, {1, 2}}};
  ArrayObject r = ArrayObject::MakeRect(s, src, {0, 0}, 2, 3, 5, 2, 90);
  d8test::Check(r.associative(), "arrays made in a new drawing are associative");
  d8test::Check(r.MoveBase({2, 2}) && NearP(r.items()[0].pos, 2, 2) && NearP(r.items()[5].pos, -3, 6) && NearP(r.ItemObjects(5)[0][1], -2, 6), "associative: moving the base point by (2,2) moves every item and object by (2,2)");
  d8test::Check(r.MoveBase({5, 1}) && NearP(r.items()[0].pos, 5, 1) && NearP(r.items()[5].pos, 0, 5) && NearP(r.ItemObjects(5)[0][1], 1, 5), "moved again from (2,2) to (5,1): everything moves by (3,-1)");
  d8test::Check(!r.SetRowsCols(0, 3) && r.items().size() == 6 && !r.SetRowsCols(2, 0) && r.items().size() == 6, "no rows or no columns: refused, nothing changes");
  d8test::Check(r.SetRowsCols(1, 4) && r.items().size() == 4 && NearP(r.items()[3].pos, 5, 7) && r.SetSpacing(5, 3) && NearP(r.items()[3].pos, 5, 10), "rows and columns, then the spacing, re-evaluate the items");
  PathCurve open;
  open.pts = {{0, 0}, {10, 0}, {10, 10}};
  ArrayObject o3 = ArrayObject::MakePath(s, src, {0, 0}, open, 3, false);
  d8test::Check(o3.SetCount(5) && o3.items().size() == 5 && NearP(o3.items()[1].pos, 5, 0) && !o3.SetCount(0) && o3.items().size() == 5, "associative: the count of a path array can change; zero is refused");
  PathCurve dot;
  dot.pts = {{3, 3}};
  d8test::Check(!o3.SetPath(dot) && o3.items().size() == 5 && NearP(o3.items()[4].pos, 10, 10), "a path of one point is refused");
  PathCurve other;
  other.pts = {{0, 0}, {0, 20}};
  d8test::Check(o3.SetPath(other) && NearP(o3.items()[4].pos, 0, 20) && NearP(o3.items()[1].pos, 0, 5), "a new path re-evaluates the items");
  ArrayObject po = ArrayObject::MakePolar(s, src, {10, 0}, {0, 0}, 3, 180, true);
  d8test::Check(po.SetCount(5) && po.items().size() == 5 && NearP(po.items()[1].pos, 10 * std::cos(45 * 3.14159265358979323846 / 180), 10 * std::sin(45 * 3.14159265358979323846 / 180)) && !po.SetCount(0) && po.items().size() == 5,
                "associative polar array: 5 items over 180 degrees are 45 degrees apart; a count of 0 is refused");
  d8test::Check(po.MoveBase({0, 10}) && NearP(po.items()[0].pos, 0, 10) && NearP(po.items()[4].pos, 0, -10), "moving the base point of a polar array re-evaluates the items");
}

// D8-AUTOCAD-HATCH-0023: "The program must provide FILL with On and Off options that switch hatches, 2D solid objects, and wide polylines between solid rendering and
// outline-only rendering on screen and in plots, taking effect on existing objects after a regen and leaving lineweight display unaffected."
// FILL On / Off (any case; Off may be cut to OF) set FILLMODE 1 / 0; anything else is refused and leaves it. A screen view keeps the fill state of its last regeneration: after FILL Off
// the hatch, solid and wide polyline still show solid until Regen, then as outlines; FILL On and Regen make them solid again. A plain line is never filled. A plot regenerates, so
// it follows the current FILLMODE at once. FILL changes FILLMODE and no other variable written into the drawing (so not the lineweight settings either).
D8_EXTRA_TEST(Sq14FillOnOffRegen) {
  sv::Store s(false);
  FillView v(s);
  const FillKind solids[3] = {FillKind::Hatch, FillKind::Solid2D, FillKind::WidePolyline};
  d8test::Check(s.Num("FILLMODE") == 1 && v.ShowsSolid(FillKind::Hatch) && PlotShowsSolid(s, FillKind::Solid2D), "fill is on at the start: hatches, solids, wide polylines show solid");
  // Every variable of the registry, whatever its type, as text.
  auto snapshot = [](const sv::Store& st) {
    std::string out;
    for (const sv::Def& d : sv::Table()) {
      char b[96];
      if (d.type == sv::Type::Text) out += d.name + "=" + st.Str(d.name) + ";";
      else if (d.type == sv::Type::Point) { double x = 0, y = 0; st.GetPoint(d.name, x, y); std::snprintf(b, sizeof b, "%.17g,%.17g", x, y); out += d.name + "=" + b + ";"; }
      else { std::snprintf(b, sizeof b, "%.17g", st.Num(d.name)); out += d.name + "=" + b + ";"; }
    }
    return out;
  };
  const std::string before = snapshot(s);
  d8test::Check(!v.ShowsSolid(FillKind::Line) && !PlotShowsSolid(s, FillKind::Line) && v.ShowsSolid(FillKind::Hatch), "with fill on a plain line is still a line");
  d8test::Check(FillCommand(s, "Off") && s.Num("FILLMODE") == 0, "FILL Off sets FILLMODE 0");
  for (FillKind k : solids) d8test::Check(v.ShowsSolid(k), "existing objects still show solid on screen until the regeneration");
  for (FillKind k : solids) d8test::Check(!PlotShowsSolid(s, k), "a plot after FILL Off shows outlines");
  v.Regen(s);
  for (FillKind k : solids) d8test::Check(!v.ShowsSolid(k), "after the regeneration the screen shows outlines");
  d8test::Check(!v.ShowsSolid(FillKind::Line) && !PlotShowsSolid(s, FillKind::Line), "a plain line is no fill either way");
  // Only FILLMODE changed, among every variable of the registry (so no lineweight setting either).
  std::string after = snapshot(s);
  const size_t fm = after.find("FILLMODE=0;");
  d8test::Check(fm != std::string::npos && after.replace(fm, 11, "FILLMODE=1;") == before, "FILL changed FILLMODE and no other variable");
  d8test::Check(FillCommand(s, "on") && s.Num("FILLMODE") == 1 && !v.ShowsSolid(FillKind::Hatch), "FILL On: the screen waits for the regeneration");
  v.Regen(s);
  for (FillKind k : solids) d8test::Check(v.ShowsSolid(k) && PlotShowsSolid(s, k), "after FILL On and a regeneration everything is solid again");
  d8test::Check(snapshot(s) == before, "FILL On brought every variable back to its first value, and changed no other");
  d8test::Check(FillCommand(s, "of") && s.Num("FILLMODE") == 0 && FillCommand(s, " OFF ") && s.Num("FILLMODE") == 0, "OF and OFF with spaces are Off");
  for (const char* bad : {"", "O", "maybe", "ONN", "1"}) d8test::Check(!FillCommand(s, bad) && s.Num("FILLMODE") == 0, (std::string("FILL '") + bad + "' is refused, FILLMODE stays").c_str());
  d8test::Check(FillView(s).ShowsSolid(FillKind::Hatch) == false, "a view made while fill is off starts with outlines");
}

// D8-AUTOCAD-CENSUS-0536: "Dino 8 provides the SNAPBASE system variable, which holds or controls: snap and grid origin."
// SNAPBASE is a point, (0,0) in a new drawing; "0.25,0.1" sets it; one number or a word is refused. With SNAPUNIT (0.5,0.5) the snap points are 0.25 + 0.5 i and 0.1 + 0.5 j: the cursor
// (1.3,1.2) snaps to x: (1.3 - 0.25)/0.5 = 2.1 -> i = 2 -> 1.25, y: (1.2 - 0.1)/0.5 = 2.2 -> j = 2 -> 1.1: (1.25,1.1); (-0.4,-0.3): (-0.65)/0.5 = -1.3 -> -1 -> -0.25, (-0.4)/0.5 = -0.8 -> -1 -> -0.4:
// (-0.25,-0.4). With the default origin the same cursor (1.3,1.2) snaps to (1.5,1.0). The grid lines of a direction run from the same origin: spacing 1 from 0.25 over 0 to 3: 0.25, 1.25, 2.25.
// Each viewport has its own SNAPBASE (viewport 2 stays (0,0) when viewport 1 is set).
D8_EXTRA_TEST(Sq14SnapBaseOrigin) {
  sv::Store s(false);
  double bx = 9, by = 9, ox = 0, oy = 0;
  d8test::Check(s.GetPoint("SNAPBASE", bx, by) && bx == 0 && by == 0 && SnapPointOf(s, 1.3, 1.2, ox, oy) && Near(ox, 1.5) && Near(oy, 1.0), "default origin (0,0): the cursor (1.3,1.2) snaps to (1.5,1)");
  d8test::Check(s.SetText("SNAPBASE", "0.25,0.1") == sv::Res::Ok && s.GetPoint("SNAPBASE", bx, by) && bx == 0.25 && by == 0.1, "0.25,0.1 is accepted");
  d8test::Check(SnapPointOf(s, 1.3, 1.2, ox, oy) && Near(ox, 1.25) && Near(oy, 1.1), "origin (0.25,0.1): the cursor (1.3,1.2) snaps to (1.25,1.1)");
  d8test::Check(SnapPointOf(s, -0.4, -0.3, ox, oy) && Near(ox, -0.25) && Near(oy, -0.4), "origin (0.25,0.1): (-0.4,-0.3) snaps to (-0.25,-0.4)");
  d8test::Check(s.SetText("SNAPUNIT", "0.5,0.25") == sv::Res::Ok && SnapPointOf(s, 1.3, 1.3, ox, oy) && Near(ox, 1.25) && Near(oy, 1.35), "with the spacing (0.5,0.25) the cursor (1.3,1.3) from (0.25,0.1) snaps to (1.25,1.35): each direction has its own spacing");
  s.SetText("SNAPUNIT", "0.5,0.5");
  d8test::Check(s.SetText("SNAPBASE", "7") == sv::Res::BadType && s.SetText("SNAPBASE", "a,b") == sv::Res::BadType && s.GetPoint("SNAPBASE", bx, by) && bx == 0.25 && by == 0.1, "one number and letters are refused");
  const std::vector<c2::sq11::GridLine> g = c2::sq11::GridLines(0, 3, bx, 1, 5);
  d8test::Check(g.size() == 3 && Near(g[0].pos, 0.25) && Near(g[1].pos, 1.25) && Near(g[2].pos, 2.25), "grid lines of spacing 1 run from the same origin: 0.25, 1.25, 2.25");
  s.SetCurrentViewport(2);
  d8test::Check(s.GetPoint("SNAPBASE", bx, by) && bx == 0 && by == 0, "another viewport has its own origin");
  s.SetCurrentViewport(1);
  d8test::Check(s.GetPoint("SNAPBASE", bx, by) && bx == 0.25, "the first viewport kept its own");
}

// D8-AUTOCAD-CENSUS-0315: "Dino 8 provides the DIMTFAC system variable, which holds or controls: scale of tolerance text height."
// The tolerance text height is DIMTFAC x the dimension text height (DIMTXT x DIMSCALE). Style with DIMTXT 0.25: DIMTFAC 0.5 gives 0.125; with DIMSCALE 2 it is 0.5 x 0.25 x 2 = 0.25; DIMTFAC 1
// gives the text height itself (0.25, 0.5 with DIMSCALE 2); DIMTFAC 1.5 gives 0.375. A DIMTFAC override on one dimension changes that dimension only (0.8 x 0.25 = 0.2). Zero, a negative value
// and NaN are refused and the style keeps its value.
D8_EXTRA_TEST(Sq14DimTfacToleranceTextHeight) {
  std::map<std::string, c2::DimStyle> styles;
  c2::DimStyle st;
  st.name = "STD";
  st.vars = c2::DimDefaults(false);
  styles["STD"] = st;
  c2::Dimension a, b;
  a.style = b.style = "STD";
  d8test::Check(c2::SetDimVar(styles["STD"].vars, "DIMTXT", 0.25) && c2::SetDimVar(styles["STD"].vars, "DIMTFAC", 0.5), "DIMTXT 0.25 and DIMTFAC 0.5 are accepted");
  d8test::Check(Near(DimToleranceTextHeight(styles, a), 0.125), "0.5 x 0.25 = 0.125");
  c2::SetDimVar(styles["STD"].vars, "DIMSCALE", 2);
  d8test::Check(Near(DimToleranceTextHeight(styles, a), 0.25), "with DIMSCALE 2: 0.5 x 0.25 x 2 = 0.25");
  c2::SetDimVar(styles["STD"].vars, "DIMTFAC", 1);
  d8test::Check(Near(DimToleranceTextHeight(styles, a), 0.5), "DIMTFAC 1 gives the text height itself (0.5 with DIMSCALE 2)");
  c2::SetDimVar(styles["STD"].vars, "DIMTFAC", 1.5);
  d8test::Check(Near(DimToleranceTextHeight(styles, a), 0.75), "1.5 x 0.25 x 2 = 0.75");
  std::vector<c2::Dimension*> sel{&b};
  d8test::Check(c2::DimOverrideSet(sel, "DIMTFAC", 0.8) && Near(DimToleranceTextHeight(styles, b), 0.8 * 0.25 * 2) && Near(DimToleranceTextHeight(styles, a), 0.75), "an override changes only the dimension it is on");
  d8test::Check(!c2::SetDimVar(styles["STD"].vars, "DIMTFAC", 0) && !c2::SetDimVar(styles["STD"].vars, "DIMTFAC", -1) && !c2::SetDimVar(styles["STD"].vars, "DIMTFAC", std::nan("")) && Near(DimToleranceTextHeight(styles, a), 0.75),
                "zero, negative and NaN are refused and the style keeps 1.5");
  d8test::Check(!c2::DimOverrideSet(sel, "DIMTFAC", -2) && Near(DimToleranceTextHeight(styles, b), 0.4), "a refused override changes nothing");
  c2::DimOverrideClear(sel);
  d8test::Check(Near(DimToleranceTextHeight(styles, b), 0.75), "after clearing the override the dimension follows its style again");
  // A style written before the variable existed has no DIMTFAC: its tolerance text is the text height (factor 1): 0.25 x 2 = 0.5.
  c2::DimStyle old_style = styles["STD"];
  old_style.name = "OLD";
  old_style.vars.erase("DIMTFAC");
  styles["OLD"] = old_style;
  c2::Dimension c;
  c.style = "OLD";
  d8test::Check(Near(DimToleranceTextHeight(styles, c), 0.5), "a style without DIMTFAC gives tolerance text of the text height");
}

// D8-AUTOCAD-CENSUS-0297: "Dino 8 provides the DIMFXLON system variable, which holds or controls: enables fixed length extension lines."
// DIMFXLON is 0 or 1 (2, -1, 0.5 refused). Dimension with DIMEXO 0.1, DIMEXE 0.2, DIMFXL 2, the dimension line at (0,5) above the origin (0,0): off, the extension line runs from DIMEXO past the origin
// to DIMEXE past the dimension line: (0,0.1) to (0,5.2), length 5.1. On, it starts DIMFXL = 2 back from the dimension line whatever the origin distance and ends DIMEXE past it: (0,3) to (0,5.2), length 2.2;
// the same with the origin at (0,40) (the line then points down): from (0,7) to (0,4.8). With DIMSCALE 2 every length doubles: on, (0,1) to (0,5.4); off, (0,0.2) to (0,5.4). Origin on the line: refused.
D8_EXTRA_TEST(Sq14DimFixedLengthExtensionLines) {
  std::map<std::string, c2::DimStyle> styles;
  c2::DimStyle st;
  st.name = "STD";
  st.vars = c2::DimDefaults(false);
  styles["STD"] = st;
  c2::Dimension d;
  d.style = "STD";
  auto& v = styles["STD"].vars;
  d8test::Check(c2::SetDimVar(v, "DIMEXO", 0.1) && c2::SetDimVar(v, "DIMEXE", 0.2) && c2::SetDimVar(v, "DIMFXL", 2) && c2::SetDimVar(v, "DIMFXLON", 0) && c2::SetDimVar(v, "DIMFXLON", 1) && c2::SetDimVar(v, "DIMFXLON", 0),
                "DIMFXLON 0 and 1 are accepted");
  d8test::Check(!c2::SetDimVar(v, "DIMFXLON", 2) && !c2::SetDimVar(v, "DIMFXLON", -1) && !c2::SetDimVar(v, "DIMFXLON", 0.5) && v["DIMFXLON"] == 0, "2, -1 and 0.5 are refused");
  P2 a, b;
  d8test::Check(ExtensionLineEnds(styles, d, {0, 0}, {0, 5}, a, b) && NearP(a, 0, 0.1) && NearP(b, 0, 5.2), "off: from DIMEXO past the origin to DIMEXE past the line, (0,0.1)-(0,5.2)");
  c2::SetDimVar(v, "DIMFXLON", 1);
  d8test::Check(ExtensionLineEnds(styles, d, {0, 0}, {0, 5}, a, b) && NearP(a, 0, 3) && NearP(b, 0, 5.2), "on: DIMFXL = 2 back from the dimension line, (0,3)-(0,5.2)");
  d8test::Check(ExtensionLineEnds(styles, d, {0, 40}, {0, 5}, a, b) && NearP(a, 0, 7) && NearP(b, 0, 4.8), "on, origin far away and above: (0,7)-(0,4.8), the same length");
  d8test::Check(ExtensionLineEnds(styles, d, {0, 1}, {0, 5}, a, b) && NearP(a, 0, 3) && NearP(b, 0, 5.2), "on, origin near: the fixed length does not depend on the distance to the origin");
  c2::SetDimVar(v, "DIMSCALE", 2);
  d8test::Check(ExtensionLineEnds(styles, d, {0, 0}, {0, 5}, a, b) && NearP(a, 0, 1) && NearP(b, 0, 5.4), "on, DIMSCALE 2: (0,1)-(0,5.4)");
  c2::SetDimVar(v, "DIMFXLON", 0);
  d8test::Check(ExtensionLineEnds(styles, d, {0, 0}, {0, 5}, a, b) && NearP(a, 0, 0.2) && NearP(b, 0, 5.4), "off, DIMSCALE 2: (0,0.2)-(0,5.4)");
  std::vector<c2::Dimension*> sel{&d};
  c2::SetDimVar(v, "DIMSCALE", 1);
  d8test::Check(c2::DimOverrideSet(sel, "DIMFXLON", 1) && ExtensionLineEnds(styles, d, {0, 0}, {0, 5}, a, b) && NearP(a, 0, 3), "an override on the dimension turns the fixed length on for it");
  d8test::Check(!ExtensionLineEnds(styles, d, {3, 3}, {3, 3}, a, b), "an origin on the dimension line gives no extension line");
  // A slanted extension line: origin (1,1), foot (4,5) (length 5, direction (0.6,0.8)). Off: from (1.06,1.08) (DIMEXO 0.1) to (4.12,5.16) (DIMEXE 0.2). On with DIMFXL 2: from (4,5) - 2 x (0.6,0.8) = (2.8,3.4)
  // to (4.12,5.16). A horizontal one: origin (3,2), foot (9,2): off (3.1,2) to (9.2,2); on (7,2) to (9.2,2). Origin 1 from the foot: (0,4) to (0,5): off (0,4.1) to (0,5.2); on (0,3) to (0,5.2).
  c2::SetDimVar(v, "DIMFXLON", 0);
  d.overrides.clear();
  d8test::Check(ExtensionLineEnds(styles, d, {1, 1}, {4, 5}, a, b) && NearP(a, 1.06, 1.08) && NearP(b, 4.12, 5.16), "slanted, off: (1.06,1.08)-(4.12,5.16)");
  d8test::Check(ExtensionLineEnds(styles, d, {3, 2}, {9, 2}, a, b) && NearP(a, 3.1, 2) && NearP(b, 9.2, 2), "horizontal, off: (3.1,2)-(9.2,2)");
  d8test::Check(ExtensionLineEnds(styles, d, {0, 4}, {0, 5}, a, b) && NearP(a, 0, 4.1) && NearP(b, 0, 5.2), "origin 1 from the foot, off: (0,4.1)-(0,5.2)");
  c2::SetDimVar(v, "DIMFXLON", 1);
  d8test::Check(ExtensionLineEnds(styles, d, {1, 1}, {4, 5}, a, b) && NearP(a, 2.8, 3.4) && NearP(b, 4.12, 5.16), "slanted, on: (2.8,3.4)-(4.12,5.16)");
  d8test::Check(ExtensionLineEnds(styles, d, {3, 2}, {9, 2}, a, b) && NearP(a, 7, 2) && NearP(b, 9.2, 2), "horizontal, on: (7,2)-(9.2,2)");
  d8test::Check(ExtensionLineEnds(styles, d, {0, 4}, {0, 5}, a, b) && NearP(a, 0, 3) && NearP(b, 0, 5.2), "origin 1 from the foot, on: (0,3)-(0,5.2), longer than the distance to the origin");
  // A style written before the variables existed has no DIMFXLON: the extension line is the ordinary one.
  c2::DimStyle old_style = styles["STD"];
  old_style.name = "OLD";
  old_style.vars.erase("DIMFXLON");
  old_style.vars.erase("DIMFXL");
  styles["OLD"] = old_style;
  c2::Dimension od;
  od.style = "OLD";
  d8test::Check(ExtensionLineEnds(styles, od, {1, 1}, {4, 5}, a, b) && NearP(a, 1.06, 1.08) && NearP(b, 4.12, 5.16), "a style without DIMFXLON gives the ordinary extension line");
}

// D8-AUTOCAD-SYSVAR-0037: "The program must expose read-only LOCALE (code for the current product language), MENUNAME (path and name of the current customization file) and CPROFILE (name of
// the current user profile) as environment information."
// The application records the three; the user's attempts to set any of them by text, number or point are refused as read-only and the value stays; they are not written into the drawing and a
// drawing file that names them does not change them. A writable text variable (SAVEFILEPATH) takes the same call, so the refusal is the variable's, not the call's. A name that does not exist is unknown.
D8_EXTRA_TEST(Sq14EnvironmentVariablesReadOnly) {
  sv::Store s(false);
  RecordEnvironment(s, "en-US", "C:/Dino8/Support/main.cuix", "Default Profile");
  d8test::Check(s.Str("LOCALE") == "en-US" && s.Str("MENUNAME") == "C:/Dino8/Support/main.cuix" && s.Str("CPROFILE") == "Default Profile", "the three values the application recorded are readable");
  for (const char* n : {"LOCALE", "MENUNAME", "CPROFILE"}) {
    const std::string before = s.Str(n);
    d8test::Check(s.SetText(n, "x") == sv::Res::ReadOnly && s.SetNumber(n, 1) == sv::Res::ReadOnly && s.SetPoint(n, 1, 2) == sv::Res::ReadOnly && s.Str(n) == before, (std::string(n) + ": set by text, number or point is refused as read-only").c_str());
  }
  d8test::Check(s.SetText("locale", "de-DE") == sv::Res::ReadOnly && s.Str("LOCALE") == "en-US", "lower-case name: the same refusal");
  d8test::Check(s.SaveDrawing().find("LOCALE") == std::string::npos && s.SaveDrawing().find("MENUNAME") == std::string::npos && s.SaveDrawing().find("CPROFILE") == std::string::npos, "the environment variables are not written into the drawing");
  s.LoadDrawing("LOCALE=fr-FR\nMENUNAME=other.cuix\nCPROFILE=Other\n");
  d8test::Check(s.Str("LOCALE") == "en-US" && s.Str("MENUNAME") == "C:/Dino8/Support/main.cuix" && s.Str("CPROFILE") == "Default Profile", "a drawing that names them does not change them");
  RecordEnvironment(s, "ja-JP", "D:/m.cuix", "Work");
  d8test::Check(s.Str("LOCALE") == "ja-JP" && s.Str("MENUNAME") == "D:/m.cuix" && s.Str("CPROFILE") == "Work", "the application can record new values");
  d8test::Check(s.SetText("SAVEFILEPATH", "C:/tmp") == sv::Res::Ok && s.Str("SAVEFILEPATH") == "C:/tmp", "negative control: a writable text variable takes the same call");
  d8test::Check(s.SetText("NOSUCHVAR", "x") == sv::Res::Unknown, "an unknown name is unknown, not read-only");
}

}  // namespace
