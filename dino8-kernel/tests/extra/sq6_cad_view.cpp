// SQ6 cad squad: views, snaps and annotations (kernel header cad2d_view.h): per-viewport coordinate systems, the insertion snap and the snap target box, keynotes, closing inactive views, and a camera
// placed from a plan. The expected values are worked out in the comments (what is restored when a viewport becomes current, pixel to unit conversions, the 3-4-5 triangle).
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_view.h"
#include "test_registry.h"

namespace {

namespace c2 = dino8::kernel::cad2d;
using c2::V3;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool Near3(V3 p, double x, double y, double z, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }

// D8-AUTOCAD-LAYOUT-0011: "Let each viewport store its own UCS independent of other viewports when UCSVP is 1, and maintain its own view direction per viewport."
// Viewports 1 and 2 have UCSVP on, viewport 3 has it off. In viewport 1 the UCS is turned (origin (1,2,3)); viewport 2 still has the world UCS when it becomes current (its own, untouched by viewport 1)
// and is then raised to z = 5; going back to 1 restores the turned UCS. Viewport 3 (UCSVP off) keeps whatever UCS is in force when it becomes current (the turned one), a UCS set there is not saved
// with it: back in 1 the turned UCS returns and viewport 3's saved UCS is still the world one. Switching UCSVP on in the current viewport 3 saves the UCS in force (the turned one): after a visit to
// viewport 2 and back to 3 it is restored. Switching UCSVP off for viewport 1 means the UCS in force (the raised one of viewport 2) stays when 1 becomes current. Each viewport keeps its own view
// direction: changing viewport 2 to look along (1,0,-1) (unit vector (0.7071,0,-0.7071)) leaves 1 (0,0,-1) and 3 (1,0,0) alone.
D8_EXTRA_TEST(Sq6CadUcsvpPerViewport) {
  c2::ViewportSet set;
  const int a = set.Add(true, {0, 0, -1}), b = set.Add(true, {0, -1, 0}), c = set.Add(false, {1, 0, 0});
  c2::Ucs turned;
  turned.origin = {1, 2, 3};
  turned.x = {std::cos(c2::kPi / 6), std::sin(c2::kPi / 6), 0};
  turned.y = {-std::sin(c2::kPi / 6), std::cos(c2::kPi / 6), 0};
  c2::Ucs raised;
  raised.origin = {0, 0, 5};
  d8test::Check(a == 1 && b == 2 && c == 3 && set.current() == 1 && set.SetCurrent(1) && Near3(set.CurrentUcs().origin, 0, 0, 0), "UCSVP: three viewports, the first is current with the world UCS");
  d8test::Check(set.SetUcs(turned) && Near3(set.CurrentUcs().origin, 1, 2, 3) && Near3(set.Find(1)->ucs.origin, 1, 2, 3), "UCSVP: a UCS set in viewport 1 is saved with viewport 1");
  d8test::Check(set.SetCurrent(2) && Near3(set.CurrentUcs().origin, 0, 0, 0), "UCSVP: viewport 2 has its own (world) UCS, untouched by the change in viewport 1");
  d8test::Check(set.SetUcs(raised) && set.SetCurrent(1) && Near3(set.CurrentUcs().origin, 1, 2, 3) && Near(set.CurrentUcs().x.x, std::cos(c2::kPi / 6)), "UCSVP: going back to viewport 1 restores its turned UCS");
  d8test::Check(set.SetCurrent(3) && Near3(set.CurrentUcs().origin, 1, 2, 3), "UCSVP: viewport 3 (UCSVP off) takes the UCS in force when it becomes current");
  d8test::Check(set.SetUcs(raised) && Near3(set.CurrentUcs().origin, 0, 0, 5) && Near3(set.Find(3)->ucs.origin, 0, 0, 0) && set.SetCurrent(1) && Near3(set.CurrentUcs().origin, 1, 2, 3), "UCSVP: a UCS set in viewport 3 is not saved with it; viewport 1 still restores its own");
  d8test::Check(set.SetCurrent(3) && set.SetUcsvp(3, true) && Near3(set.Find(3)->ucs.origin, 1, 2, 3) && set.SetCurrent(2) && Near3(set.CurrentUcs().origin, 0, 0, 5) && set.SetCurrent(3) && Near3(set.CurrentUcs().origin, 1, 2, 3),
                "UCSVP: switching it on for the current viewport saves the UCS in force, which is restored later");
  d8test::Check(set.SetUcsvp(1, false) && set.SetCurrent(2) && set.SetCurrent(1) && Near3(set.CurrentUcs().origin, 0, 0, 5), "UCSVP: with UCSVP off, viewport 1 keeps the UCS in force instead of restoring its own");
  d8test::Check(set.SetViewDirection(2, {1, 0, -1}) && Near3(set.Find(2)->view_dir, std::sqrt(0.5), 0, -std::sqrt(0.5)) && Near3(set.Find(1)->view_dir, 0, 0, -1) && Near3(set.Find(3)->view_dir, 1, 0, 0), "UCSVP: each viewport keeps its own view direction");
  c2::Ucs bad;
  bad.x = {2, 0, 0};
  d8test::Check(!set.SetCurrent(99) && !set.SetUcs(bad) && !set.SetViewDirection(1, {0, 0, 0}) && !set.SetUcsvp(99, true) && Near3(set.Find(1)->view_dir, 0, 0, -1), "UCSVP: an unknown viewport, a UCS that is not a frame and a zero view direction are refused");
}

// D8-AUTOCAD-SNAP-0010: "Snap to the insertion points of blocks, text and attributes." D8-AUTOCAD-SNAP-0036: "The program must allow the object snap target box, which APBOX shows or hides, to have its
// pixel size set independently of the selection pickbox."
// Objects: a block at (10,5), text at (20,5), an attribute at (30,5), multiline text at (40,5), hidden text at (50,5), and a line whose stored point (10.1,5.1) is nearer to the cursor than the
// block (a line has no insertion point). One pixel is 0.1 units. With the cursor at (10.3,5.1) and a 10 pixel box (1 unit) the block at distance 0.316 is found; the line is ignored. At (15,5)
// nothing is within 1 unit. With a 70 pixel box (7 units) at (26,5) the text (distance 6) and the attribute (distance 4) are both inside and the attribute, being nearer, wins. The hidden text is
// never found: at (49.9,5) nothing. APERTURE: 10 by default, 1 to 50 allowed; PICKBOX: 3 by default, 0 to 50 allowed; APBOX off by default, 0 or 1. Setting one leaves the other: pickbox 20 keeps aperture 50,
// aperture 5 keeps pickbox 20. A point 0.5 units (5 pixels) away is inside the default snap box (10 px) and outside the default pickbox (3 px).
D8_EXTRA_TEST(Sq6CadInsertionSnapAndAperture) {
  std::vector<c2::SnapObject> objs(6);
  objs[0].kind = c2::SnapObject::Block;     objs[0].insertion = {10, 5, 0};
  objs[1].kind = c2::SnapObject::Text;      objs[1].insertion = {20, 5, 0};
  objs[2].kind = c2::SnapObject::Attribute; objs[2].insertion = {30, 5, 0};
  objs[3].kind = c2::SnapObject::MText;     objs[3].insertion = {40, 5, 0};
  objs[4].kind = c2::SnapObject::Text;      objs[4].insertion = {50, 5, 0}; objs[4].visible = false;
  objs[5].kind = c2::SnapObject::Line;      objs[5].insertion = {10.1, 5.1, 0};
  V3 out;
  d8test::Check(c2::NearestInsertionSnap(objs, {10.3, 5.1, 0}, 10, 0.1, out) && Near3(out, 10, 5, 0), "insertion snap: the block's insertion point is found within the 10 pixel box; the nearer line is ignored");
  d8test::Check(c2::NearestInsertionSnap(objs, {19.8, 5, 0}, 10, 0.1, out) && Near3(out, 20, 5, 0) && c2::NearestInsertionSnap(objs, {30.5, 5, 0}, 10, 0.1, out) && Near3(out, 30, 5, 0) && c2::NearestInsertionSnap(objs, {40, 5.5, 0}, 10, 0.1, out) && Near3(out, 40, 5, 0),
                "insertion snap: text, attribute and multiline text insertion points are found");
  d8test::Check(!c2::NearestInsertionSnap(objs, {15, 5, 0}, 10, 0.1, out) && !c2::NearestInsertionSnap(objs, {49.9, 5, 0}, 10, 0.1, out), "insertion snap: nothing in the box, and a hidden object, give no snap");
  d8test::Check(c2::NearestInsertionSnap(objs, {26, 5, 0}, 70, 0.1, out) && Near3(out, 30, 5, 0), "insertion snap: of two insertion points in the box the nearer wins");
  c2::SnapSettings s;
  d8test::Check(s.aperture == 10 && s.pickbox == 3 && !s.apbox, "snap box: defaults APERTURE 10, PICKBOX 3, APBOX off");
  d8test::Check(!c2::SetAperture(s, 0) && !c2::SetAperture(s, 51) && !c2::SetPickbox(s, -1) && !c2::SetPickbox(s, 51) && !c2::SetApbox(s, 2) && s.aperture == 10 && s.pickbox == 3 && c2::SetAperture(s, 1) && c2::SetAperture(s, 50) && c2::SetPickbox(s, 0) && c2::SetPickbox(s, 50) && c2::SetApbox(s, 1) && s.apbox,
                "snap box: APERTURE outside 1..50, PICKBOX outside 0..50 and APBOX other than 0/1 are refused; the end values are accepted");
  c2::SnapSettings t;
  c2::SetAperture(t, 50);
  c2::SetPickbox(t, 20);
  const bool keeps_aperture = t.aperture == 50;
  c2::SetAperture(t, 5);
  d8test::Check(keeps_aperture && t.pickbox == 20 && t.aperture == 5, "snap box: the aperture and the pickbox are set independently");
  c2::SnapSettings u;
  d8test::Check(c2::InBox(0.5, u.aperture, 0.1) && !c2::InBox(0.5, u.pickbox, 0.1) && !c2::InBox(1.5, u.aperture, 0.1), "snap box: a point 5 pixels away is inside the 10 pixel snap box, outside the 3 pixel pickbox; 15 pixels away is outside both");
}

// D8-REVIT-ANNOT-0025 (element keynote) and D8-REVIT-ANNOT-0026 (material keynote): the keynote value stored on the clicked element or material is looked up in the keynote table; when nothing is
// stored the user is asked to choose one from the table. (Narrowed: style, leader and orientation options are separate rows.)
// Table: "03 30 00" is "Cast-in-place concrete", "04 20 00" is "Unit masonry". An element storing "04 20 00" gets that keynote with no question; one storing nothing is asked, and choosing "03 30 00" places
// "Cast-in-place concrete"; a cancelled question places nothing; a stored key missing from the table, or a chosen key outside it, places nothing. The same for a material: Concrete stores "03 30 00",
// Brick stores nothing and the user picks "04 20 00".
D8_EXTRA_TEST(Sq6CadElementKeynote) {
  const std::map<std::string, std::string> table = {{"03 30 00", "Cast-in-place concrete"}, {"04 20 00", "Unit masonry"}};
  int asked = 0;
  auto pick = [&](const std::string& k) { return [&asked, k](std::string& out) { ++asked; out = k; return true; }; };
  c2::KeynoteResult r = c2::PlaceKeynote("04 20 00", table, pick("03 30 00"));
  d8test::Check(r.ok && !r.prompted && r.key == "04 20 00" && r.text == "Unit masonry" && asked == 0, "element keynote: the value stored on the element is used without asking");
  r = c2::PlaceKeynote("", table, pick("03 30 00"));
  d8test::Check(r.ok && r.prompted && r.key == "03 30 00" && r.text == "Cast-in-place concrete" && asked == 1, "element keynote: an element without a value asks, and the chosen keynote is placed");
  r = c2::PlaceKeynote("", table, [](std::string&) { return false; });
  d8test::Check(!r.ok && r.prompted && r.text.empty(), "element keynote: a cancelled question places nothing");
  d8test::Check(!c2::PlaceKeynote("99 99 99", table, pick("03 30 00")).ok && !c2::PlaceKeynote("", table, pick("11 11 11")).ok && !c2::PlaceKeynote("", table, nullptr).ok, "element keynote: a stored or chosen key that is not in the table places nothing");
}

D8_EXTRA_TEST(Sq6CadMaterialKeynote) {
  const std::map<std::string, std::string> table = {{"03 30 00", "Cast-in-place concrete"}, {"04 20 00", "Unit masonry"}};
  const std::map<std::string, std::string> stored = {{"Concrete", "03 30 00"}, {"Brick", ""}};
  auto place = [&](const std::string& material, const std::string& chosen) {
    return c2::PlaceKeynote(stored.at(material), table, [chosen](std::string& out) { out = chosen; return true; });
  };
  const c2::KeynoteResult concrete = place("Concrete", "04 20 00"), brick = place("Brick", "04 20 00");
  d8test::Check(concrete.ok && !concrete.prompted && concrete.text == "Cast-in-place concrete" && brick.ok && brick.prompted && brick.key == "04 20 00" && brick.text == "Unit masonry",
                "material keynote: Concrete uses its stored value, Brick (nothing stored) is asked and takes the table entry the user picks");
  d8test::Check(!place("Brick", "00 00 00").ok && place("Concrete", "00 00 00").ok, "material keynote: a pick outside the table fails only for the material that needed it");
}

// D8-REVIT-VIEW-0023: "Close all open views except the active one in each tile (views moved outside the main window stay open), reducing memory use."
// Tile 0 holds A (active), B, C; tile 1 holds D and E (active); F and G are outside the main window (F inactive). Closing keeps A, E, F and G, in that order. A tile with no active view (tile 2: H, I)
// keeps its first view H. When every view is active nothing closes, and an empty list stays empty.
D8_EXTRA_TEST(Sq6CadCloseInactiveViews) {
  std::vector<c2::OpenView> v = {{"A", 0, false, true}, {"B", 0, false, false}, {"C", 0, false, false}, {"D", 1, false, false}, {"E", 1, false, true}, {"F", 0, true, false}, {"G", 0, true, true}};
  auto names = [](const std::vector<c2::OpenView>& k) { std::string s; for (const auto& x : k) s += x.name; return s; };
  d8test::Check(names(c2::CloseInactiveViews(v)) == "AEFG", "close inactive views: A, E, F and G stay; B, C and D close");
  std::vector<c2::OpenView> w = {{"H", 2, false, false}, {"I", 2, false, false}, {"P", 3, false, true}};
  d8test::Check(names(c2::CloseInactiveViews(w)) == "HP", "close inactive views: a tile without an active view keeps its first view");
  std::vector<c2::OpenView> all = {{"X", 0, false, true}, {"Y", 1, false, true}};
  d8test::Check(names(c2::CloseInactiveViews(all)) == "XY" && c2::CloseInactiveViews({}).empty() && c2::CloseInactiveViews(v).size() == 4 && v.size() == 7, "close inactive views: nothing closes when every tile has just its active view; the input list is not changed");
}

// D8-REVIT-VIEW-0002: "Place a perspective camera from a plan, section or elevation view by clicking an eye point and a target point, with a level-relative height offset; the field of view is adjusted
// afterwards ..." (Narrowed to a camera placed from a plan; section and elevation views and the field of view are separate rows.)
// Eye (0,0) and target (3,4) in plan, 5 horizontal apart. On a level at 3.0 the eye is 1.5 above it (z = 4.5) and the target 6.5 above it (z = 9.5): the rise is 5, so the pitch is atan(5/5) = 45 degrees,
// the distance sqrt(25 + 25) = 7.0711, the heading atan2(4,3) = 53.1301 degrees, the direction (3,4,5)/7.0711. Moving the level up by 10 moves both points by 10 and changes neither direction nor pitch.
// Equal heights give pitch 0. The same place for eye and target in plan is refused.
D8_EXTRA_TEST(Sq6CadCameraFromPlan) {
  const c2::Camera cam = c2::PlaceCameraFromPlan({0, 0}, {3, 4}, 3.0, 1.5, 6.5);
  const double l = std::sqrt(50.0);
  d8test::Check(cam.ok && Near3(cam.eye, 0, 0, 4.5) && Near3(cam.target, 3, 4, 9.5) && Near(cam.distance, l) && Near(cam.pitch_deg, 45.0, 1e-9) && Near(cam.heading_deg, 53.13010235415598, 1e-9) && Near3(cam.direction, 3 / l, 4 / l, 5 / l),
                "camera: eye (0,0,4.5), target (3,4,9.5), pitch 45 degrees, heading 53.13 degrees, distance sqrt 50");
  const c2::Camera up = c2::PlaceCameraFromPlan({0, 0}, {3, 4}, 13.0, 1.5, 6.5);
  d8test::Check(up.ok && Near3(up.eye, 0, 0, 14.5) && Near3(up.target, 3, 4, 19.5) && Near(up.pitch_deg, cam.pitch_deg) && Near3(up.direction, cam.direction.x, cam.direction.y, cam.direction.z), "camera: a level 10 higher moves the camera and target by 10 and keeps the direction");
  const c2::Camera level = c2::PlaceCameraFromPlan({0, 0}, {3, 4}, 0.0, 1.7, 1.7);
  d8test::Check(level.ok && Near(level.pitch_deg, 0) && Near(level.direction.z, 0) && !c2::PlaceCameraFromPlan({2, 2}, {2, 2}, 0, 1.7, 5).ok, "camera: equal heights look level; the same place in plan for eye and target is refused");
}

}  // namespace
