// SQ28 splitcad: residual array rows of the cad-2d split family. Kernel code under test: include/dino8/kernel/cad2d_sq14_vars.h (RectItems, PathItemsDivide, PolarItems, ArrayObject,
// ApplyItem, PathCurve), cad2d_sq11_geom.h (ArrayRect3d) and cad2d_geom.h (PolarArray).
// Oracle: data/sq28_splitcad_data.h, produced by tools/xo/family_harness/gen_splitcad.py from the closed forms (axis rotation, arc length stations, Rodrigues rotation); the hand-worked
// scenarios of the edits are derived in the comments next to each check. Nothing is read back from the code under test.
#include <cmath>
#include <string>
#include <vector>

#include "data/sq28_splitcad_data.h"
#include "dino8/kernel/cad2d_geom.h"
#include "dino8/kernel/cad2d_sq11_geom.h"
#include "dino8/kernel/cad2d_sq14_vars.h"
#include "sq28_splitcad_support.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace sv = dino8::kernel::cad2d::sv;
using c2::P2;
using c2::V3;
using namespace dino8::kernel::cad2d::sq14;

std::vector<double> Flat(const std::vector<ArrayItem>& it, bool with_rot) {
  std::vector<double> v;
  for (const ArrayItem& i : it) {
    v.push_back(i.pos.x);
    v.push_back(i.pos.y);
    if (with_rot) v.push_back(i.rot_deg);
  }
  return v;
}
bool ObjIs(const Obj& o, std::vector<double> want, double tol = 1e-9) {
  std::vector<double> got;
  for (const P2& p : o) { got.push_back(p.x); got.push_back(p.y); }
  return sq28::NearVec(got, want, tol, nullptr);
}
}  // namespace

// D8-AUTOCAD-SPLIT-0026 (narrowed): the grid of a rectangular array and its edits.
D8_EXTRA_TEST(Sq28SplitcadRectArrayGridBaseSpacingAxisAndEdits) {
  // clause: D8-AUTOCAD-SPLIT-0026 1
  // Item (row r, column k) is the base point plus k x column distance along the array axis and r x row distance along the axis turned a quarter turn, row by row with the original first,
  // for any base point, signed and independent distances and axis angle; fewer than one row or column gives no items; every item keeps its orientation (rotation 0).
  for (const sq28data::RectCase& c : sq28data::kRect) {
    const std::vector<ArrayItem> it = RectItems({c.bx, c.by}, c.rows, c.cols, c.rd, c.cd, c.ang);
    bool no_turn = true;
    for (const ArrayItem& i : it) no_turn = no_turn && i.rot_deg == 0.0;
    sq28::ReportVec("rect grid", c.label, Flat(it, false), c.xy, 1e-12);
    sq28::Report("rect grid items keep their orientation", c.label, no_turn, "an item is turned");
  }
  // clause: D8-AUTOCAD-SPLIT-0026 2
  // A source segment (0,0)-(1,0) with base (0,0), 2 rows 5 apart and 3 columns 4 apart (associative): item 4 is row 1 column 1, the segment moved by (4,5): (4,5)-(5,5). The axis at 90 degrees:
  // 2 columns 3 apart puts item 1 at (0,3) and the segment stays horizontal: (0,3)-(1,3).
  sv::Store s(false);
  ArrayObject a = ArrayObject::MakeRect(s, {{{0, 0}, {1, 0}}}, {0, 0}, 2, 3, 5, 4, 0);
  sq28::Report("rect object", "6 items, associative", a.items().size() == 6 && a.associative(), "wrong count or flag");
  sq28::Report("rect object", "item 4 is the source moved by (4,5)", ObjIs(a.ItemObjects(4).at(0), {4, 5, 5, 5}), "wrong points");
  const ArrayObject turned = ArrayObject::MakeRect(s, {{{0, 0}, {1, 0}}}, {0, 0}, 1, 2, 1, 3, 90);
  sq28::Report("rect object", "axis at 90 degrees: item 1 at (0,3), still horizontal", ObjIs(turned.ItemObjects(1).at(0), {0, 3, 1, 3}), "wrong points");
  // A source with extent in both directions: the triangle (1,1),(3,1),(3,4) with base (1,1), 2 rows 10 apart and 2 columns 20 apart: item 3 (row 1, column 1) is moved by (20,10): (21,11),(23,11),(23,14);
  // item 1 (column 1 of row 0) is (21,1),(23,1),(23,4); item 2 (row 1) is (1,11),(3,11),(3,14).
  {
    const ArrayObject tri = ArrayObject::MakeRect(s, {{{1, 1}, {3, 1}, {3, 4}}}, {1, 1}, 2, 2, 10, 20, 0);
    sq28::Report("rect object", "a triangle source moves rigidly to every item", ObjIs(tri.ItemObjects(3).at(0), {21, 11, 23, 11, 23, 14}) && ObjIs(tri.ItemObjects(1).at(0), {21, 1, 23, 1, 23, 4}) && ObjIs(tri.ItemObjects(2).at(0), {1, 11, 3, 11, 3, 14}), "wrong points");
  }
  // clause: D8-AUTOCAD-SPLIT-0026 3
  // An associative array re-evaluates every item when its parameters are edited. Spacing (6,2): item 5 (row 1, column 2) moves by (2 x 2, 6) = (4,6): (4,6)-(5,6). Rows and columns (3,1): three items,
  // item 2 (row 2) moves by (0,12). Moving the base to (10,10) moves the source with it (11,10 for the far end) and item 1 (row 1 of the 3 x 1 grid, spacing 6) by (0,6): (10,16)-(11,16).
  sq28::Report("rect edit", "spacing (6,2) accepted", a.SetSpacing(6, 2) && a.items().size() == 6 && ObjIs(a.ItemObjects(5).at(0), {4, 6, 5, 6}), "not re-evaluated");
  sq28::Report("rect edit", "rows and columns (3,1) accepted", a.SetRowsCols(3, 1) && a.items().size() == 3 && ObjIs(a.ItemObjects(2).at(0), {0, 12, 1, 12}), "not re-evaluated");
  sq28::Report("rect edit", "a request for no items is refused and changes nothing", !a.SetRowsCols(0, 2) && !a.SetRowsCols(2, 0) && a.items().size() == 3 && ObjIs(a.ItemObjects(2).at(0), {0, 12, 1, 12}), "state changed");
  sq28::Report("rect edit", "moving the base moves the source and the items", a.MoveBase({10, 10}) && ObjIs(a.ItemObjects(1).at(0), {10, 16, 11, 16}) && ObjIs(a.ItemObjects(0).at(0), {10, 10, 11, 10}), "wrong points");
  // A second move, from (10,10) to (20,15), is by (10,5): the source becomes (20,15)-(21,15) and item 1 (20,21)-(21,21), then the third move back to (0,0) gives (0,0)-(1,0) and (0,6)-(1,6).
  sq28::Report("rect edit", "moving the base again is relative to the new base", a.MoveBase({20, 15}) && ObjIs(a.ItemObjects(0).at(0), {20, 15, 21, 15}) && ObjIs(a.ItemObjects(1).at(0), {20, 21, 21, 21}) &&
                                                                                    a.MoveBase({0, 0}) && ObjIs(a.ItemObjects(0).at(0), {0, 0, 1, 0}) && ObjIs(a.ItemObjects(1).at(0), {0, 6, 1, 6}), "wrong points");
  a.MoveBase({10, 10});
  // clause: D8-AUTOCAD-SPLIT-0026 4
  // An independent array (made with ARRAYASSOCIATIVITY 0, or detached) refuses every edit and keeps its items.
  a.Detach();
  sq28::Report("rect independent", "detached: not associative", !a.associative(), "still associative");
  sq28::Report("rect independent", "detached: every edit refused, items kept", !a.SetRowsCols(2, 2) && !a.SetSpacing(1, 1) && !a.MoveBase({0, 0}) && a.items().size() == 3 && ObjIs(a.ItemObjects(1).at(0), {10, 16, 11, 16}), "an edit was accepted");
  sv::Store off(false);
  off.SetNumber("ARRAYASSOCIATIVITY", 0);
  ArrayObject b = ArrayObject::MakeRect(off, {{{0, 0}, {1, 0}}}, {0, 0}, 2, 3, 5, 4, 0);
  sq28::Report("rect independent", "made with ARRAYASSOCIATIVITY 0: same items, edits refused", !b.associative() && b.items().size() == 6 && !b.SetSpacing(1, 1) && ObjIs(b.ItemObjects(4).at(0), {4, 5, 5, 5}), "wrong");
  // clause: D8-AUTOCAD-SPLIT-0026 5
  // The 3-D rectangular array adds levels: copy (level l, row r, column c) is the selection moved by c x column distance along the UCS X axis, r x row distance along Y and l x level distance
  // along Z (so the elevation increments by the level distance), level by level, then row by row; the UCS origin does not shift the copies; a count below 1 or an empty selection gives nothing.
  for (const sq28data::Rect3dCase& c : sq28data::kRect3d) {
    c2::sq11::Selection sel;
    for (std::size_t i = 0; i + 2 < c.sel.size(); i += 3) sel.push_back({c.sel[i], c.sel[i + 1], c.sel[i + 2]});
    c2::sq11::ArrayRect3dSpec sp;
    sp.rows = c.rows; sp.cols = c.cols; sp.levels = c.levels;
    sp.row_distance = c.rd; sp.col_distance = c.cd; sp.level_distance = c.ld;
    sp.ucs.origin = {c.ucs[0], c.ucs[1], c.ucs[2]};
    sp.ucs.x = {c.ucs[3], c.ucs[4], c.ucs[5]};
    sp.ucs.y = {c.ucs[6], c.ucs[7], c.ucs[8]};
    sp.ucs.z = {c.ucs[9], c.ucs[10], c.ucs[11]};
    std::string err;
    const std::vector<c2::sq11::Selection> copies = c2::sq11::ArrayRect3d(sel, sp, &err);
    std::vector<double> got;
    for (const c2::sq11::Selection& cp : copies)
      for (const V3& p : cp) { got.push_back(p.x); got.push_back(p.y); got.push_back(p.z); }
    sq28::ReportVec("rect 3d", c.label, got, c.out, 1e-12);
    if (c.out.empty()) sq28::Report("rect 3d refusal names its reason", c.label, !err.empty(), "no message");
  }
}

// D8-AUTOCAD-SPLIT-0027 (narrowed): path arrays by division on polylines, arcs and circles.
D8_EXTRA_TEST(Sq28SplitcadPathArrayStationsOnPolylinesArcsAndCircles) {
  // clause: D8-AUTOCAD-SPLIT-0027 1
  // `count` items at evenly divided arc-length stations from the start: on an open path the last item is at the end (spacing length / (count - 1)), on a closed path all round (length / count);
  // with alignment an item turns by the change of direction of the path since the start (a station on a vertex takes the direction of the piece ending there), otherwise it is only moved;
  // one item stays at the start; no items for a count below 1, a path without length, an arc of zero radius or of zero or negative sweep.
  for (const sq28data::PathCase& c : sq28data::kPath) {
    PathCurve p;
    p.arc = c.arc;
    for (std::size_t i = 0; i + 1 < c.pts.size(); i += 2) p.pts.push_back({c.pts[i], c.pts[i + 1]});
    p.closed = c.closed;
    p.c = {c.cx, c.cy};
    p.r = c.r;
    p.a0_deg = c.a0;
    p.sweep_deg = c.sweep;
    sq28::ReportVec("path stations", c.label, Flat(PathItemsDivide(p, c.count, c.align), true), c.items, 1e-9);
  }
  // clause: D8-AUTOCAD-SPLIT-0027 2
  // The path curve: a two-point path with its closed flag set is open, a three-point one is closed; a sweep of 360 or more is closed, 359.9 is open; lengths: an arc of radius 3 and sweep 90 is
  // 3 x pi/2; a closed triangle 3-4-5 is 12, open 7.
  PathCurve tri;
  tri.pts = {{0, 0}, {3, 0}, {3, 4}};
  sq28::Report("path curve", "open 3-4 polyline has length 7 and is open", sq28::Near(tri.Length(), 7) && !tri.Closed(), "wrong length or flag");
  tri.closed = true;
  sq28::Report("path curve", "closed 3-4-5 triangle has length 12 and is closed", sq28::Near(tri.Length(), 12) && tri.Closed(), "wrong length or flag");
  PathCurve two;
  two.pts = {{0, 0}, {6, 8}};
  two.closed = true;
  sq28::Report("path curve", "a closed flag on two points: length 10, not closed", sq28::Near(two.Length(), 10) && !two.Closed(), "wrong length or flag");
  PathCurve arc;
  arc.arc = true;
  arc.r = 3;
  arc.sweep_deg = 90;
  sq28::Report("path curve", "arc of radius 3 and sweep 90 has length 4.712389 and is open", sq28::Near(arc.Length(), 3 * 3.14159265358979323846 / 2) && !arc.Closed(), "wrong length or flag");
  arc.sweep_deg = 359.9;
  const bool open_359 = !arc.Closed();
  arc.sweep_deg = 360;
  const bool closed_360 = arc.Closed();
  arc.sweep_deg = 450;
  sq28::Report("path curve", "sweep 359.9 open, 360 and 450 closed", open_359 && closed_360 && arc.Closed(), "wrong flag");
  // The point and direction of travel at a distance along the path (degrees): on the L (0,0)-(10,0)-(10,10) distance 0 is (0,0) heading 0, 10 (and up to 1e-12 more) is the corner still heading 0 (the piece that
  // ends there), 10 + 2e-12 is on the second piece heading 90, 15 is (10,5), 20 is (10,10) and 25 stays at the end; on the closed square of side 8 the distance 28 is (0,4) heading -90 and 40 stays at (0,0);
  // on the arc about (1,2) of radius 5 from 30 degrees the distance 5 pi / 3 (60 degrees along) is (1,7) heading 180 and the start is (1 + 5 cos 30, 2 + 2.5) heading 120; one point, no point, a radius of 0 or less
  // give no position.
  {
    struct At { double s; double x, y, h; };
    PathCurve el;
    el.pts = {{0, 0}, {10, 0}, {10, 10}};
    const std::vector<At> ats = {{0, 0, 0, 0}, {10, 10, 0, 0}, {10 + 1e-12, 10, 0, 0}, {10 + 2e-12, 10, 2e-12, 90}, {15, 10, 5, 90}, {20, 10, 10, 90}, {25, 10, 10, 90}};
    for (const At& a : ats) {
      P2 p;
      double h = -999;
      sq28::Report("path at", ("L at " + std::to_string(a.s)).c_str(), el.At(a.s, p, h) && sq28::Near(p.x, a.x, 1e-9) && sq28::Near(p.y, a.y, 1e-9) && sq28::Near(h, a.h, 1e-9), "wrong point or direction");
    }
    PathCurve sqr;
    sqr.pts = {{0, 0}, {8, 0}, {8, 8}, {0, 8}};
    sqr.closed = true;
    P2 p;
    double h = 0;
    sq28::Report("path at", "closed square at 28", sqr.At(28, p, h) && sq28::Near(p.x, 0) && sq28::Near(p.y, 4) && sq28::Near(h, -90), "wrong");
    sq28::Report("path at", "closed square at 40 stays at the end", sqr.At(40, p, h) && sq28::Near(p.x, 0) && sq28::Near(p.y, 0) && sq28::Near(h, -90), "wrong");
    PathCurve ar;
    ar.arc = true;
    ar.c = {1, 2};
    ar.r = 5;
    ar.a0_deg = 30;
    ar.sweep_deg = 90;
    const double pi = 3.14159265358979323846;
    sq28::Report("path at", "arc at 60 degrees along", ar.At(5 * pi / 3, p, h) && sq28::Near(p.x, 1) && sq28::Near(p.y, 7) && sq28::Near(h, 180), "wrong");
    sq28::Report("path at", "arc at the start", ar.At(0, p, h) && sq28::Near(p.x, 1 + 5 * std::sqrt(3.0) / 2) && sq28::Near(p.y, 4.5) && sq28::Near(h, 120), "wrong");
    PathCurve one;
    one.pts = {{3, 3}};
    PathCurve none;
    PathCurve flat;
    flat.arc = true;
    flat.r = 0;
    PathCurve neg;
    neg.arc = true;
    neg.r = -2;
    sq28::Report("path at", "one point, no point, radius 0 and a negative radius give no position", !one.At(0, p, h) && !none.At(0, p, h) && !flat.At(0, p, h) && !neg.At(0, p, h), "a position was given");
  }
  // Closed polygons whose first vertex is not at the origin: the triangle (1,1),(4,5),(4,1) has sides 5, 4, 3 (length 12, closing side from (4,1) back to (1,1)); the rhombus (2,2),(5,6),(8,2),(5,-2)
  // has four sides of 5 (length 20); the square (5,3),(13,3),(13,11),(5,11) has length 32. At 12 on the triangle is the start (1,1) heading 180 (the closing side), at 9 it is (4,1) (heading -90).
  {
    PathCurve tri;
    tri.pts = {{1, 1}, {4, 5}, {4, 1}};
    tri.closed = true;
    PathCurve rh;
    rh.pts = {{2, 2}, {5, 6}, {8, 2}, {5, -2}};
    rh.closed = true;
    PathCurve sq;
    sq.pts = {{5, 3}, {13, 3}, {13, 11}, {5, 11}};
    sq.closed = true;
    sq28::Report("path curve", "closed polygons away from the origin have the full perimeter and are closed", sq28::Near(tri.Length(), 12) && sq28::Near(rh.Length(), 20) && sq28::Near(sq.Length(), 32) && tri.Closed() && rh.Closed() && sq.Closed(), "wrong length or flag");
    P2 p;
    double h = 0;
    sq28::Report("path at", "triangle at 12 is back at the start heading 180", tri.At(12, p, h) && sq28::Near(p.x, 1) && sq28::Near(p.y, 1) && sq28::Near(std::fabs(h), 180), "wrong");
    sq28::Report("path at", "triangle at 11 is on the closing side", tri.At(11, p, h) && sq28::Near(p.x, 2) && sq28::Near(p.y, 1) && sq28::Near(std::fabs(h), 180), "wrong");
    sq28::Report("path at", "triangle at 9 is the corner (4,1)", tri.At(9, p, h) && sq28::Near(p.x, 4) && sq28::Near(p.y, 1) && sq28::Near(h, -90), "wrong");
    // the rhombus: sides end at distances 5, 10, 15, 20; the third side runs (8,2) to (5,-2): at 12.5 the middle (6.5,0) heading atan2(-4,-3) = -126.869898 degrees; the fourth runs (5,-2) to (2,2), at 17.5 (3.5,0).
    sq28::Report("path at", "rhombus at 12.5 and 17.5", rh.At(12.5, p, h) && sq28::Near(p.x, 6.5) && sq28::Near(p.y, 0) && sq28::Near(h, -126.86989764584402, 1e-7) && rh.At(17.5, p, h) && sq28::Near(p.x, 3.5) && sq28::Near(p.y, 0), "wrong");
  }
  // clause: D8-AUTOCAD-SPLIT-0027 3
  // An associative path array re-evaluates when its count or its path is edited: along (0,0)-(12,0) five items are at x = 0, 3, 6, 9, 12; three items at 0, 6, 12; the path replaced by (0,0)-(0,8) puts
  // three items at y = 0, 4, 8 (translated only: the array was made without alignment); a count of 0 or a path without length is refused and changes nothing; an independent array refuses every edit.
  sv::Store s(false);
  PathCurve line;
  line.pts = {{0, 0}, {12, 0}};
  ArrayObject a = ArrayObject::MakePath(s, {{{0, 0}, {1, 0}}}, {0, 0}, line, 5, false);
  sq28::ReportVec("path edit", "five items along the line", Flat(a.items(), true), {0, 0, 0, 3, 0, 0, 6, 0, 0, 9, 0, 0, 12, 0, 0}, 1e-12);
  sq28::Report("path edit", "count 3: items at 0, 6, 12", a.SetCount(3) && sq28::NearVec(Flat(a.items(), false), {0, 0, 6, 0, 12, 0}, 1e-12, nullptr), "not re-evaluated");
  PathCurve up;
  up.pts = {{0, 0}, {0, 8}};
  sq28::Report("path edit", "path replaced: items at y = 0, 4, 8", a.SetPath(up) && sq28::NearVec(Flat(a.items(), false), {0, 0, 0, 4, 0, 8}, 1e-12, nullptr) && ObjIs(a.ItemObjects(1).at(0), {0, 4, 1, 4}), "not re-evaluated");
  PathCurve none;
  none.pts = {{1, 1}, {1, 1}};
  sq28::Report("path edit", "a count of 0 or a path without length is refused", !a.SetCount(0) && !a.SetPath(none) && sq28::NearVec(Flat(a.items(), false), {0, 0, 0, 4, 0, 8}, 1e-12, nullptr), "state changed");
  a.Detach();
  sq28::Report("path edit", "independent: edits refused", !a.SetCount(2) && !a.SetPath(line) && a.items().size() == 3, "an edit was accepted");
  // an aligned array turns the source about its base point: along (0,0)-(4,0)-(4,4) three items are at (0,0), (4,0) (the corner, direction 0) and (4,4) (direction 90): the segment (2,1)-(3,1) with
  // base point (2,1) becomes (0,0)-(1,0) in item 0, (4,0)-(5,0) in item 1 and (4,4)-(4,5) in item 2 (the second end is one unit along the source direction, turned a quarter turn).
  PathCurve el;
  el.pts = {{0, 0}, {4, 0}, {4, 4}};
  const ArrayObject al = ArrayObject::MakePath(s, {{{2, 1}, {3, 1}}}, {2, 1}, el, 3, true);
  // A triangle source (2,1),(3,1),(3,3) with base (2,1): item 1 (position (4,0), no turn) is (4,0),(5,0),(5,2); item 2 (position (4,4), turned 90 degrees: (x,y) becomes (-y,x) about the base) is (4,4),(4,5),(2,5).
  const ArrayObject alt = ArrayObject::MakePath(s, {{{2, 1}, {3, 1}, {3, 3}}}, {2, 1}, el, 3, true);
  sq28::Report("path object", "a triangle source is turned rigidly in item 2 and not in item 1", ObjIs(alt.ItemObjects(1).at(0), {4, 0, 5, 0, 5, 2}) && ObjIs(alt.ItemObjects(2).at(0), {4, 4, 4, 5, 2, 5}), "wrong points");
  sq28::Report("path object", "aligned item 2 is turned by 90 degrees", ObjIs(al.ItemObjects(2).at(0), {4, 4, 4, 5}) && ObjIs(al.ItemObjects(1).at(0), {4, 0, 5, 0}) && ObjIs(al.ItemObjects(0).at(0), {0, 0, 1, 0}), "wrong points");
}

// D8-AUTOCAD-SPLIT-0039 (narrowed): polar arrays by item count, fill angle and centre.
D8_EXTRA_TEST(Sq28SplitcadPolarArrayItemsAngleAndCentre) {
  // clause: D8-AUTOCAD-SPLIT-0039 1
  // The 2-D polar array: `count` items about the centre; over a fill of 360 (within 1e-9) the step is fill / count (no item at the end), otherwise fill / (count - 1) (first to last); the sign of the fill
  // gives the sense; one item stays on the base point; with rotation the items turn by k x step, without they are only moved; no items for a count below 1.
  for (const sq28data::Polar2Case& c : sq28data::kPolar2)
    sq28::ReportVec("polar 2d", c.label, Flat(PolarItems({c.bx, c.by}, {c.cx, c.cy}, c.count, c.fill, c.rotate), true), c.items, 1e-9);
  // clause: D8-AUTOCAD-SPLIT-0039 2
  // As an array object: the source segment (4,1)-(5,1) with base (4,1) about (0,0), four items over 360: item 1 turns by 90 degrees and its base goes to (-1,4): the segment becomes (-1,4)-(-1,5);
  // item 2 (180 degrees): base (-4,-1), segment (-4,-1)-(-5,-1). Without rotation the segment stays horizontal: item 1 is (-1,4)-(0,4). Editing the count to 2 leaves items at 0 and 180 degrees;
  // a count of 0 is refused.
  sv::Store s(false);
  ArrayObject a = ArrayObject::MakePolar(s, {{{4, 1}, {5, 1}}}, {4, 1}, {0, 0}, 4, 360, true);
  sq28::Report("polar object", "item 1 turned by 90", a.items().size() == 4 && ObjIs(a.ItemObjects(1).at(0), {-1, 4, -1, 5}), "wrong points");
  // A triangle source (4,1),(5,1),(5,3) with base (4,1): item 1 (90 degrees, base to (-1,4)) is (-1,4),(-1,5),(-3,5); item 2 (180 degrees, base to (-4,-1)) is (-4,-1),(-5,-1),(-5,-3).
  const ArrayObject pt = ArrayObject::MakePolar(s, {{{4, 1}, {5, 1}, {5, 3}}}, {4, 1}, {0, 0}, 4, 360, true);
  sq28::Report("polar object", "a triangle source is turned rigidly", ObjIs(pt.ItemObjects(1).at(0), {-1, 4, -1, 5, -3, 5}) && ObjIs(pt.ItemObjects(2).at(0), {-4, -1, -5, -1, -5, -3}), "wrong points");
  sq28::Report("polar object", "item 2 turned by 180", ObjIs(a.ItemObjects(2).at(0), {-4, -1, -5, -1}), "wrong points");
  const ArrayObject fixed = ArrayObject::MakePolar(s, {{{4, 1}, {5, 1}}}, {4, 1}, {0, 0}, 4, 360, false);
  sq28::Report("polar object", "not rotated: item 1 stays horizontal", ObjIs(fixed.ItemObjects(1).at(0), {-1, 4, 0, 4}), "wrong points");
  sq28::Report("polar object", "count 2: items at 0 and 180 degrees", a.SetCount(2) && a.items().size() == 2 && ObjIs(a.ItemObjects(1).at(0), {-4, -1, -5, -1}), "not re-evaluated");
  sq28::Report("polar object", "count 0 refused, nothing changed", !a.SetCount(0) && a.items().size() == 2, "state changed");
  a.Detach();
  sq28::Report("polar object", "an independent polar array refuses every edit", !a.SetCount(3) && a.items().size() == 2 && !a.associative(), "an edit was accepted");
  // clause: D8-AUTOCAD-SPLIT-0039 3
  // The 3-D polar array about a vertical axis through the centre or about a two-point axis: items level by level, row by row (rows outward from the axis), then by angle; the angle between items may be
  // given instead of the fill; refusals (with a message): count, rows or levels below 1, coincident axis points, a zero step for several items, rows with the original on the axis.
  for (const sq28data::Polar3Case& c : sq28data::kPolar3) {
    c2::PolarSpec sp;
    sp.centre = {c.centre[0], c.centre[1], c.centre[2]};
    sp.use_axis = c.use_axis;
    sp.axis_a = {c.axa[0], c.axa[1], c.axa[2]};
    sp.axis_b = {c.axb[0], c.axb[1], c.axb[2]};
    sp.count = c.count;
    sp.fill_deg = c.fill;
    sp.has_between = c.has_between;
    sp.between_deg = c.between;
    sp.rows = c.rows;
    sp.row_distance = c.rowd;
    sp.levels = c.levels;
    sp.level_distance = c.leveld;
    sp.rotate_items = c.rotate;
    std::string err;
    const std::vector<c2::PolarItem> out = c2::PolarArray({c.base[0], c.base[1], c.base[2]}, sp, &err);
    std::vector<double> got;
    for (const c2::PolarItem& i : out) {
      got.insert(got.end(), {i.pos.x, i.pos.y, i.pos.z, i.rot_deg, static_cast<double>(i.k), static_cast<double>(i.row), static_cast<double>(i.level)});
    }
    sq28::ReportVec("polar 3d", c.label, got, c.items, 1e-9);
    if (!c.ok) sq28::Report("polar 3d refusal names its reason", c.label, out.empty() && !err.empty(), "no message or items");
  }
}
