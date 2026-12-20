// SQ11 drafting: ortho mode, OSNAPZ, the 3D object snap list and the GRID command of include/dino8/kernel/cad2d_sq11_snap.h. Every expected number
// is derived by hand in the comment above its test from projection on axes, planes parallel to a coordinate plane and multiples of a spacing.
#include <cmath>
#include <string>

#include "dino8/kernel/cad2d_sq11_snap.h"
#include "sq9_drafting_support.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::cad2d;
using namespace dino8::kernel::cad2d::sq11;
using sq9::Near;

bool NearV(V3 a, V3 b, double tol = 1e-12) { return Near(a.x, b.x, tol) && Near(a.y, b.y, tol) && Near(a.z, b.z, tol); }

// D8-AUTOCAD-SNAP-0047: "Ortho mode must restrict the cursor to horizontal and vertical directions relative to the UCS (plus up and down in 3D
// views), toggleable at any time and ignored when entering coordinates or using overrides."
// World UCS, base (1,1,0): cursor (5,2) offset (4,1) -> keeps the larger X part: (5,1); (2,6) offset (1,5) -> (1,6); (-3,2) offset (-4,1) -> (-3,1);
// a tie (3,3) offset (2,2) -> the first axis, X: (3,1).
// UCS turned 30 degrees about Z, origin and base (10,10,0): x = (cos30, sin30) = (0.8660254037844386, 0.5), y = (-0.5, 0.8660254037844386).
//   cursor at UCS coordinates (7,2): the larger part is 7 along x -> base + 7 x = (10 + 6.062177826491070, 10 + 3.5) = (16.06217782649107, 13.5)
//   cursor at UCS coordinates (2,-7): the larger part is -7 along y -> base - 7 y = (10 + 3.5, 10 - 6.06217782649107) = (13.5, 3.93782217350893)
//   horizontal in the world would give a different point: the world-axis answer for the first cursor is not (16.06, 13.5).
// 3D: base (1,1,0), cursor (1.5,1.2,-4): offset (0.5,0.2,-4) -> in a 3D view down along Z: (1,1,-4); in a plan view the same cursor keeps X: (1.5,1,0).
//   offset (1,1,5) in 3D -> (1,1,5) (up); in a plan view the tie between X and Y goes to X: (2,1,0).
// Not constrained: ortho off, typed coordinates, an override in force: the cursor itself. Toggling twice returns to the first state, at any moment.
D8_EXTRA_TEST(Sq11DraftingOrthoCursor) {
  const Ucs w;
  const V3 base{1, 1, 0};
  d8test::Check(NearV(OrthoCursor(w, base, {5, 2, 0}, true, false, CursorInput::Pointer, false), {5, 1, 0}), "ortho: (5,2) from (1,1) goes horizontal");
  d8test::Check(NearV(OrthoCursor(w, base, {2, 6, 0}, true, false, CursorInput::Pointer, false), {1, 6, 0}), "ortho: (2,6) from (1,1) goes vertical");
  d8test::Check(NearV(OrthoCursor(w, base, {-3, 2, 0}, true, false, CursorInput::Pointer, false), {-3, 1, 0}), "ortho: leftward stays horizontal");
  d8test::Check(NearV(OrthoCursor(w, base, {3, 3, 0}, true, false, CursorInput::Pointer, false), {3, 1, 0}), "ortho: a tie goes to the X axis");
  d8test::Check(NearV(OrthoCursor(w, base, {1.2, 0, 0}, true, false, CursorInput::Pointer, false), {1, 0, 0}), "ortho: downward is vertical");
  Ucs u;
  u.origin = {10, 10, 0};
  u.x = {0.8660254037844386, 0.5, 0};
  u.y = {-0.5, 0.8660254037844386, 0};
  const V3 ub{10, 10, 0};
  const V3 c1 = u.origin + 7.0 * u.x + 2.0 * u.y;
  const V3 c2 = u.origin + 2.0 * u.x + (-7.0) * u.y;
  d8test::Check(NearV(OrthoCursor(u, ub, c1, true, false, CursorInput::Pointer, false), {16.06217782649107, 13.5, 0}, 1e-9), "ortho in a rotated UCS: along the UCS X axis");
  d8test::Check(NearV(OrthoCursor(u, ub, c2, true, false, CursorInput::Pointer, false), {13.5, 3.93782217350893, 0}, 1e-9), "ortho in a rotated UCS: along the UCS Y axis");
  const V3 world_answer = OrthoCursor(w, ub, c1, true, false, CursorInput::Pointer, false);
  d8test::Check(!NearV(world_answer, {16.06217782649107, 13.5, 0}, 1e-3), "ortho relative to the UCS differs from the world answer");
  d8test::Check(NearV(OrthoCursor(w, base, {1.5, 1.2, -4}, true, true, CursorInput::Pointer, false), {1, 1, -4}), "ortho 3D: down along Z");
  d8test::Check(NearV(OrthoCursor(w, base, {1.5, 1.2, -4}, true, false, CursorInput::Pointer, false), {1.5, 1, 0}), "ortho in a plan view ignores Z");
  d8test::Check(NearV(OrthoCursor(w, base, {2, 2, 5}, true, true, CursorInput::Pointer, false), {1, 1, 5}), "ortho 3D: up along Z");
  d8test::Check(NearV(OrthoCursor(w, base, {2, 2, 5}, true, false, CursorInput::Pointer, false), {2, 1, 0}), "ortho in a plan view: the tie goes to X");
  d8test::Check(NearV(OrthoCursor(w, base, {2, 2, 1}, true, true, CursorInput::Pointer, false), {2, 1, 0}), "ortho 3D: the three-way tie goes to X");
  const V3 free_pt{5, 2, 3};
  d8test::Check(NearV(OrthoCursor(w, base, free_pt, false, true, CursorInput::Pointer, false), free_pt), "ortho off leaves the cursor");
  d8test::Check(NearV(OrthoCursor(w, base, free_pt, true, true, CursorInput::Typed, false), free_pt), "typed coordinates ignore ortho");
  d8test::Check(NearV(OrthoCursor(w, base, free_pt, true, true, CursorInput::Pointer, true), free_pt), "an override ignores ortho");
  bool on = false;
  ToggleOrtho(on);
  d8test::Check(on && NearV(OrthoCursor(w, base, {5, 2, 0}, on, false, CursorInput::Pointer, false), {5, 1, 0}), "toggled on: constrains");
  ToggleOrtho(on);
  d8test::Check(!on && NearV(OrthoCursor(w, base, {5, 2, 0}, on, false, CursorInput::Pointer, false), {5, 2, 0}), "toggled off again: free");
}

// D8-AUTOCAD-SNAP-0049: "Object snaps must work in 3D using the object's real Z value by default, with OSNAPZ projecting snaps onto the UCS XY
// plane or an ELEV plane."
// UCS: origin (0,0,10), x = (1,0,0), y = (0,0.6,0.8), z = x cross y = (0,-0.8,0.6) (unit, mutually perpendicular, right-handed).
// Snap point P = (3,4,15): P - origin = (3,4,5): local x = 3, local y = 0.6 x 4 + 0.8 x 5 = 6.4, local z = -0.8 x 4 + 0.6 x 5 = -0.2.
//   OSNAPZ 0: P itself (real Z).   OSNAPZ 1: local z set to 0: origin + 3 x + 6.4 y = (3, 3.84, 10 + 5.12) = (3, 3.84, 15.12); its local z is 0.
//   OSNAPZ 2 with ELEV 2.5: local z set to 2.5: (3, 3.84 - 2.0, 15.12 + 1.5) = (3, 1.84, 16.62); its local z is 2.5.
// In both projections the local x and y stay 3 and 6.4. Values outside 0 to 2 are refused (OSNAPZ keeps its value).
D8_EXTRA_TEST(Sq11DraftingOsnapZProjection) {
  Ucs u;
  u.origin = {0, 0, 10};
  u.x = {1, 0, 0};
  u.y = {0, 0.6, 0.8};
  u.z = {0, -0.8, 0.6};
  d8test::Check(UcsValid(u), "the test UCS is a right-handed frame");
  const V3 p{3, 4, 15};
  d8test::Check(NearV(ApplyOsnapZ(u, p, 0, 2.5), p), "OSNAPZ 0 keeps the real Z");
  const V3 q1 = ApplyOsnapZ(u, p, 1, 2.5);
  d8test::Check(NearV(q1, {3, 3.84, 15.12}), "OSNAPZ 1 projects onto the UCS XY plane");
  d8test::Check(Near(Dot(q1 - u.origin, u.z), 0.0) && Near(Dot(q1 - u.origin, u.x), 3.0) && Near(Dot(q1 - u.origin, u.y), 6.4), "OSNAPZ 1: local z is 0, local x and y unchanged");
  const V3 q2 = ApplyOsnapZ(u, p, 2, 2.5);
  d8test::Check(NearV(q2, {3, 1.84, 16.62}), "OSNAPZ 2 projects onto the plane at ELEV");
  d8test::Check(Near(Dot(q2 - u.origin, u.z), 2.5) && Near(Dot(q2 - u.origin, u.x), 3.0) && Near(Dot(q2 - u.origin, u.y), 6.4), "OSNAPZ 2: local z is ELEV, local x and y unchanged");
  d8test::Check(NearV(ApplyOsnapZ(u, p, 2, 0.0), q1), "ELEV 0 is the UCS XY plane");
  d8test::Check(NearV(ApplyOsnapZ(u, p, 7, 2.5), p) && NearV(ApplyOsnapZ(u, p, -1, 2.5), p), "an unknown mode leaves the point");
  const Ucs w;
  d8test::Check(NearV(ApplyOsnapZ(w, {1, 2, 9}, 1, 4), {1, 2, 0}) && NearV(ApplyOsnapZ(w, {1, 2, 9}, 2, 4), {1, 2, 4}), "world UCS: Z becomes 0 or ELEV");
  int mode = 0;
  d8test::Check(SetOsnapZ(mode, 2) && mode == 2, "OSNAPZ 2 accepted");
  d8test::Check(!SetOsnapZ(mode, 3) && mode == 2 && !SetOsnapZ(mode, -1) && mode == 2, "OSNAPZ 3 and -1 refused, value kept");
  d8test::Check(SetOsnapZ(mode, 0) && mode == 0, "OSNAPZ 0 accepted");
  sq9::ExpectDefault("OSNAPZ", 0, 0);
  sq9::ExpectRange("OSNAPZ", 0, 2, 1);
  sq9::ExpectDefault("ELEV", 0, 0);
  dino8::kernel::cad2d::sv::Store s(false);
  d8test::Check(s.SetNumber("ELEV", -2.5) == dino8::kernel::cad2d::sv::Res::Ok && Near(s.Num("ELEV"), -2.5), "ELEV takes a negative real");
}

// D8-AUTOCAD-SNAP-0034: "The program must provide a command-line version of 3D object snap setup that accepts a comma-separated list of the
// Z-prefixed modes (vertex, midpoint, center, knot, perpendicular, nearest) or NONe to clear all of them."
// The modes take bits 1, 2, 4, 8, 16, 32 in the order listed. "ZVERTEX" = 1; "ZVERtex,ZMIDpoint" = 3; "zcen,zkn" = 4 + 8 = 12; all six = 63;
// "ZPERPENDICULAR,ZNEAREST" = 48; " ZMIDPOINT , ZKNOT " = 10; a repeated mode counts once: "ZVERTEX,ZVERTEX" = 1; "NONe", "none", "NON" = 0.
// Refused (the mask stays 63): an empty list, an empty item, "ZV" (shorter than three letters), "ZFOO", "VERTEX" (no Z), "ZVERTEXX", "NONE,ZVERTEX".
D8_EXTRA_TEST(Sq11DraftingOsnap3dList) {
  unsigned m = 0;
  d8test::Check(ParseOsnap3d("ZVERTEX", m) && m == 1, "ZVERTEX is bit 1");
  d8test::Check(ParseOsnap3d("ZMIDPOINT", m) && m == 2, "ZMIDPOINT is bit 2");
  d8test::Check(ParseOsnap3d("ZCENTER", m) && m == 4, "ZCENTER is bit 4");
  d8test::Check(ParseOsnap3d("ZKNOT", m) && m == 8, "ZKNOT is bit 8");
  d8test::Check(ParseOsnap3d("ZPERPENDICULAR", m) && m == 16, "ZPERPENDICULAR is bit 16");
  d8test::Check(ParseOsnap3d("ZNEAREST", m) && m == 32, "ZNEAREST is bit 32");
  d8test::Check(ParseOsnap3d("ZVERtex,ZMIDpoint", m) && m == 3, "two modes");
  d8test::Check(ParseOsnap3d("zcen,zkn", m) && m == 12, "cut to three letters, any case");
  d8test::Check(ParseOsnap3d("ZVER,ZMID,ZCEN,ZKNO,ZPER,ZNEA", m) && m == 63, "all six, cut");
  d8test::Check(ParseOsnap3d("ZPERPENDICULAR,ZNEAREST", m) && m == 48, "perpendicular and nearest");
  d8test::Check(ParseOsnap3d(" ZMIDPOINT , ZKNOT ", m) && m == 10, "spaces around the items");
  d8test::Check(ParseOsnap3d("ZVERTEX,ZVERTEX", m) && m == 1, "a repeated mode counts once");
  d8test::Check(ParseOsnap3d("ZPE,ZNE", m) && m == 48, "three-letter forms of perpendicular and nearest");
  d8test::Check(ParseOsnap3d("ZVE,ZMI,ZCE,ZKN", m) && m == 15, "three-letter forms of the first four");
  m = 63;
  d8test::Check(ParseOsnap3d("NONe", m) && m == 0, "NONe clears all");
  m = 63;
  d8test::Check(ParseOsnap3d("none", m) && m == 0, "none clears all");
  m = 63;
  d8test::Check(ParseOsnap3d("NON", m) && m == 0, "NON clears all");
  const char* bad[] = {"", ",", "ZVERTEX,,ZMIDPOINT", "ZV", "ZFOO", "VERTEX", "ZVERTEXX", "NONE,ZVERTEX", "ZVERTEX,NONE", "NO", "Z", "ZVERTEX ZMIDPOINT", "ZCENTRE"};
  for (const char* b : bad) {
    m = 63;
    d8test::Check(!ParseOsnap3d(b, m) && m == 63, (std::string("refused, mask kept: '") + b + "'").c_str());
  }
}

// D8-AUTOCAD-SNAP-0038: "GRID controls the display of the drawing grid in the current viewport with options for spacing (value or multiple of
// snap interval via x), On, Off, Snap, Major line frequency, Adaptive density with optional subdivision when zoomed in, and separate X/Y
// Aspect spacing (not for isometric snap)." (Limits display and Follow dynamic UCS plane are in the split row of this row.)
// State: GRIDUNIT, GRIDMODE (per viewport), SNAPUNIT; the extras major (5), adaptive (on), subdivision (on).
//  "2" -> grid unit (2,2); "0.25" -> (0.25,0.25); with SNAPUNIT (0.25,0.5): "4x" -> (1,2), "SNAP" -> (0.25,0.5), "0.5x" -> (0.125,0.25);
//  "OFF" -> GRIDMODE 0, "ON" -> 1; "MAJOR 4" -> 4, "M 1" -> 1; "ADAPTIVE OFF", "SUBDIVISION OFF" and "AD ON", "SU ON" switch the flags;
//  "ASPECT 3 1.5" -> (3,1.5); with isometric snap ASPECT is refused (NotForIsometric) and nothing changes.
//  Refused with no change: "0", "-2", "0x", "x", "O", "MAJOR 0", "MAJOR 2.5", "MAJOR", "ADAPTIVE MAYBE", "ASPECT 3", "ASPECT 0 2", "FOO", "".
//  The grid unit belongs to the viewport: "3" in viewport 2 leaves viewport 1 alone.
D8_EXTRA_TEST(Sq11DraftingGridCommand) {
  using dino8::kernel::cad2d::sv::Store;
  Store s(false);
  GridExtras ex;
  auto unit = [&](double& x, double& y) { s.GetPoint("GRIDUNIT", x, y); };
  double x = 0, y = 0;
  d8test::Check(GridCommand(s, ex, "2", false) == GridRes::Ok, "grid 2 accepted");
  unit(x, y);
  d8test::Check(Near(x, 2) && Near(y, 2), "grid 2: spacing 2 in both directions");
  d8test::Check(GridCommand(s, ex, "0.25", false) == GridRes::Ok, "grid 0.25 accepted");
  unit(x, y);
  d8test::Check(Near(x, 0.25) && Near(y, 0.25), "grid 0.25: spacing 0.25");
  d8test::Check(s.SetPoint("SNAPUNIT", 0.25, 0.5) == sv::Res::Ok, "snap spacing set");
  d8test::Check(GridCommand(s, ex, "4x", false) == GridRes::Ok, "grid 4x accepted");
  unit(x, y);
  d8test::Check(Near(x, 1) && Near(y, 2), "grid 4x: four times the snap spacing (1,2)");
  d8test::Check(GridCommand(s, ex, "0.5X", false) == GridRes::Ok, "grid 0.5X accepted");
  unit(x, y);
  d8test::Check(Near(x, 0.125) && Near(y, 0.25), "grid 0.5x: half the snap spacing");
  d8test::Check(GridCommand(s, ex, "2", false) == GridRes::Ok && GridCommand(s, ex, "snap", false) == GridRes::Ok, "grid snap accepted");
  unit(x, y);
  d8test::Check(Near(x, 0.25) && Near(y, 0.5), "grid snap: the snap spacing");
  d8test::Check(GridCommand(s, ex, "OFF", false) == GridRes::Ok && Near(s.Num("GRIDMODE"), 0), "grid off");
  d8test::Check(GridCommand(s, ex, "on", false) == GridRes::Ok && Near(s.Num("GRIDMODE"), 1), "grid on");
  d8test::Check(GridCommand(s, ex, "MAJOR 4", false) == GridRes::Ok && ex.major == 4, "major 4");
  d8test::Check(GridCommand(s, ex, "m 1", false) == GridRes::Ok && ex.major == 1, "m 1");
  d8test::Check(GridCommand(s, ex, "ADAPTIVE OFF", false) == GridRes::Ok && !ex.adaptive && ex.subdivision, "adaptive off");
  d8test::Check(GridCommand(s, ex, "SUBDIVISION OFF", false) == GridRes::Ok && !ex.subdivision && !ex.adaptive, "subdivision off");
  d8test::Check(GridCommand(s, ex, "ad on", false) == GridRes::Ok && ex.adaptive && !ex.subdivision, "ad on");
  d8test::Check(GridCommand(s, ex, "SU ON", false) == GridRes::Ok && ex.subdivision, "su on");
  d8test::Check(GridCommand(s, ex, "ASPECT 3 1.5", false) == GridRes::Ok, "aspect accepted");
  unit(x, y);
  d8test::Check(Near(x, 3) && Near(y, 1.5), "aspect 3 1.5: separate spacings");
  d8test::Check(GridCommand(s, ex, "AS 4 2", true) == GridRes::NotForIsometric, "aspect with isometric snap is not allowed");
  unit(x, y);
  d8test::Check(Near(x, 3) && Near(y, 1.5), "the refused aspect changes nothing");
  d8test::Check(GridCommand(s, ex, "5", true) == GridRes::Ok, "a plain spacing is allowed with isometric snap");
  const char* bad[] = {"0", "-2", "0x", "x", "O", "MAJOR 0", "MAJOR 2.5", "MAJOR", "ADAPTIVE MAYBE", "SUBDIVISION MAYBE", "SU 1", "AD 2", "ASPECT 3", "ASPECT 0 2", "ASPECT 2 -1", "FOO", "", "ON OFF", "-1x"};
  const double mode_before = s.Num("GRIDMODE");
  unit(x, y);
  const int major_before = ex.major;
  for (const char* b : bad) {
    d8test::Check(GridCommand(s, ex, b, false) == GridRes::Refused, (std::string("grid refuses '") + b + "'").c_str());
  }
  double x2 = 0, y2 = 0;
  unit(x2, y2);
  d8test::Check(Near(x2, x) && Near(y2, y) && Near(s.Num("GRIDMODE"), mode_before) && ex.major == major_before && ex.adaptive && ex.subdivision, "refused entries changed nothing");
  s.SetCurrentViewport(2);
  d8test::Check(GridCommand(s, ex, "3", false) == GridRes::Ok, "grid 3 in viewport 2");
  unit(x2, y2);
  d8test::Check(Near(x2, 3) && Near(y2, 3), "viewport 2 has spacing 3");
  s.SetCurrentViewport(1);
  unit(x2, y2);
  d8test::Check(Near(x2, 5) && Near(y2, 5), "viewport 1 keeps spacing 5");
}

// Grid lines and the displayed spacing (part of the GRID row): positions origin + k x spacing for whole k inside lo..hi, ends included; every
// `major`-th line (k a multiple of it, k = 0 included, negative k too) is a major line.
//  lo -1, hi 2, origin 0, spacing 0.5, major 4: k = -2..4, positions -1, -0.5, 0, 0.5, 1, 1.5, 2: 7 lines, majors at 0 and 2.
//  lo 0, hi 3, origin 0.25, spacing 1, major 5: 0.25, 1.25, 2.25 (3.25 is outside), major only the first.
//  lo -5, hi -4, origin 0, spacing 1, major 5: -5 (k = -5, major) and -4.   lo = hi = 1, spacing 1: one line.   hi < lo, spacing 0: none.
// Displayed spacing (kMinGridPixels = 8): spacing 1, major 5: at 100 px per unit the lines are 100 px apart; subdividing by 5 gives 20 px (kept) and
// again 4 px (too close): 0.2. Zoomed out to 1 px per unit: 1 -> 5 (5 px) -> 25 (25 px): 25. Exactly 8 px stays; 7.9 px goes to 5. A subdivision
// that would give exactly 8 px is shown (spacing 0.2 at 40 px per unit), 7.98 px is not (39.9 px per unit keeps 1). Adaptive off, or major 1,
// never changes the spacing; subdivision off never makes it finer.
D8_EXTRA_TEST(Sq11DraftingGridLinesAndDensity) {
  auto lines = GridLines(-1, 2, 0, 0.5, 4);
  d8test::Check(lines.size() == 7, "grid -1..2 at 0.5: seven lines");
  const double pos[7] = {-1, -0.5, 0, 0.5, 1, 1.5, 2};
  const bool maj[7] = {false, false, true, false, false, false, true};
  for (size_t i = 0; i < lines.size() && i < 7; ++i) d8test::Check(Near(lines[i].pos, pos[i]) && lines[i].major == maj[i], ("grid line " + std::to_string(i)).c_str());
  lines = GridLines(0, 3, 0.25, 1, 5);
  d8test::Check(lines.size() == 3 && Near(lines[0].pos, 0.25) && lines[0].major && Near(lines[2].pos, 2.25) && !lines[1].major && !lines[2].major, "grid with an origin offset");
  lines = GridLines(-5, -4, 0, 1, 5);
  d8test::Check(lines.size() == 2 && Near(lines[0].pos, -5) && lines[0].major && Near(lines[1].pos, -4) && !lines[1].major, "grid on the negative side: -5 is major");
  lines = GridLines(1, 1, 0, 1, 5);
  d8test::Check(lines.size() == 1 && Near(lines[0].pos, 1), "a window as narrow as a line includes it");
  d8test::Check(GridLines(2, 1, 0, 1, 5).empty() && GridLines(0, 5, 0, 0, 5).empty() && GridLines(0, 5, 0, -1, 5).empty() && GridLines(0, 5, 0, 1, 0).empty(), "empty for hi < lo, spacing <= 0, major 0");
  lines = GridLines(0, 3, 0, 1, 1);
  d8test::Check(lines.size() == 4 && lines[0].major && lines[1].major && lines[3].major, "major 1 makes every line major");
  lines = GridLines(0.1, 0.9, 0, 0.5, 2);
  d8test::Check(lines.size() == 1 && Near(lines[0].pos, 0.5) && !lines[0].major, "only the line inside the window");
  d8test::Check(Near(DisplayedGridSpacing(1, 5, true, true, 100), 0.2), "zoomed in: subdivided once");
  d8test::Check(Near(DisplayedGridSpacing(1, 5, true, false, 100), 1.0), "subdivision off keeps 1");
  d8test::Check(Near(DisplayedGridSpacing(1, 5, false, true, 100), 1.0), "adaptive off keeps 1");
  d8test::Check(Near(DisplayedGridSpacing(1, 5, true, true, 1), 25.0), "zoomed out: 25");
  d8test::Check(Near(DisplayedGridSpacing(1, 5, true, false, 1), 25.0), "zoomed out without subdivision: 25");
  d8test::Check(Near(DisplayedGridSpacing(1, 5, false, false, 1), 1.0), "zoomed out with adaptive off: 1");
  d8test::Check(Near(DisplayedGridSpacing(1, 5, true, true, 8), 1.0), "exactly 8 px stays");
  d8test::Check(Near(DisplayedGridSpacing(1, 5, true, true, 7.9), 5.0), "7.9 px goes to 5");
  d8test::Check(Near(DisplayedGridSpacing(0.5, 5, true, true, 0), 0.5) && Near(DisplayedGridSpacing(0.5, 5, true, true, -3), 0.5), "no scale (0 or negative pixels per unit): the spacing is kept");
  d8test::Check(Near(DisplayedGridSpacing(1, 5, true, false, 8), 1.0) && Near(DisplayedGridSpacing(1, 5, true, false, 7.9), 5.0), "without subdivision exactly 8 px stays and 7.9 px goes to 5");
  d8test::Check(Near(DisplayedGridSpacing(1, 5, true, true, 40), 0.2), "a subdivision giving exactly 8 px is shown");
  d8test::Check(Near(DisplayedGridSpacing(1, 5, true, true, 39.9), 1.0), "a subdivision giving 7.98 px is not");
  d8test::Check(Near(DisplayedGridSpacing(1, 1, true, true, 0.001), 1.0) && Near(DisplayedGridSpacing(1, 1, true, true, 1000), 1.0), "major 1 cannot change the spacing");
  d8test::Check(Near(DisplayedGridSpacing(0.5, 4, true, true, 16), 0.5) && Near(DisplayedGridSpacing(0.5, 4, true, true, 2), 8.0), "major 4: 8 px stays, 1 px -> 4 px -> 16 px at spacing 8");
  d8test::Check(Near(DisplayedGridSpacing(0.5, 4, true, true, 100), 0.125), "major 4: 50 px -> 12.5 px -> 3.1 px stops at 0.125");
}

}  // namespace
