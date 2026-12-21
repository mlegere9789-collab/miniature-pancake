// SQ18 r4 test repair: added assertions for drafting rows whose mutation gate left survivors. Each expected value is derived in the comment above its check from closed
// forms (trigonometry of a 3-4-5 style construction, the cross-product line equation, the definition of a unit frame); none comes from the code under test.
#include <cmath>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_geom.h"
#include "dino8/kernel/cad2d_model.h"
#include "dino8/kernel/cad2d_text.h"
#include "dino8/kernel/cad2d_view.h"
#include "test_registry.h"

namespace {

namespace c2 = dino8::kernel::cad2d;
using c2::V3;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
double Rad(double deg) { return deg * c2::kPi / 180.0; }
double Cross2(double ax, double ay, double bx, double by) { return ax * by - ay * bx; }

// D8-AUTOCAD-DIM-0037 (DIMEDIT Oblique). A dimension measured along 30 degrees from X (u = (cos30, sin30)) between (0,0) and (10,2): the measured value is the projection of the
// vector (10,2) on u, 10 cos30 + 2 sin30 = 5 sqrt3 + 1 = 9.660254. Its dimension line passes through (0,5); the extension lines slant at 120 degrees (e = (-1/2, sqrt3/2)).
// A foot is on the dimension line when cross(foot - line_pt, u) = 0 and on its extension line when cross(foot - p, e) = 0 (both conditions are the definition of the construction,
// they do not use the formula of the implementation). The drawn length is the distance between the two feet, which are both on the dimension line, so it equals |t1 - t0| where
// t = (foot - line_pt).u.
D8_EXTRA_TEST(Sq18R4DimeditObliqueOnADiagonalDimensionLine) {
  const c2::P2 p0{0, 0}, p1{10, 2}, lp{0, 5};
  const double ux = std::cos(Rad(30)), uy = std::sin(Rad(30)), ex = std::cos(Rad(120)), ey = std::sin(Rad(120));
  const c2::ObliqueDim o = c2::ObliqueLinearDimension(p0, p1, lp, 30, 120);
  d8test::Check(o.ok && Near(o.measured, 5.0 * std::sqrt(3.0) + 1.0), "oblique diagonal: the measured value is the projection of (10,2) on 30 degrees, 5 sqrt3 + 1");
  const bool on_line0 = Near(Cross2(o.foot0.x - lp.x, o.foot0.y - lp.y, ux, uy), 0.0), on_line1 = Near(Cross2(o.foot1.x - lp.x, o.foot1.y - lp.y, ux, uy), 0.0);
  d8test::Check(on_line0 && on_line1, "oblique diagonal: both feet lie on the dimension line through (0,5) at 30 degrees");
  const bool on_ext0 = Near(Cross2(o.foot0.x - p0.x, o.foot0.y - p0.y, ex, ey), 0.0), on_ext1 = Near(Cross2(o.foot1.x - p1.x, o.foot1.y - p1.y, ex, ey), 0.0);
  d8test::Check(on_ext0 && on_ext1, "oblique diagonal: each foot lies on the extension line from its point at 120 degrees");
  const double t0 = (o.foot0.x - lp.x) * ux + (o.foot0.y - lp.y) * uy, t1 = (o.foot1.x - lp.x) * ux + (o.foot1.y - lp.y) * uy;
  d8test::Check(Near(o.drawn, std::fabs(t1 - t0)) && Near(o.foot0.z, 0.0) && Near(o.foot1.z, 0.0), "oblique diagonal: the drawn length is the distance between the feet along the dimension line");
  // The same dimension measured the other way round (points swapped) is as long, and measured against 120 degrees (u = (-1/2, sqrt3/2)): 10 * -1/2 + 2 * sqrt3/2 = -5 + sqrt3,
  // so 3.267949 in absolute value.
  const c2::ObliqueDim s = c2::ObliqueLinearDimension(p1, p0, lp, 30, 120);
  const c2::ObliqueDim w = c2::ObliqueLinearDimension(p0, p1, lp, 120, 30);
  d8test::Check(s.ok && Near(s.measured, 5.0 * std::sqrt(3.0) + 1.0) && w.ok && Near(w.measured, 5.0 - std::sqrt(3.0)), "oblique diagonal: swapped points measure the same; along 120 degrees the value is |-5 + sqrt3|");
}

// D8-REVIT-VIEW-0002 (camera from a plan). Placing a camera needs the eye and the target to be different places in plan; a horizontal offset of 1e-10 is a different place (the
// two clicks are not the same), so the camera exists, looks along +X (heading 0, direction (1,0,0)) and is level (pitch 0 when both heights are equal). The refusal applies only to the
// identical place.
D8_EXTRA_TEST(Sq18R4CameraFromPlanAcceptsAVerySmallPlanOffset) {
  const c2::Camera tiny = c2::PlaceCameraFromPlan({0, 0}, {1e-10, 0}, 0.0, 1.5, 1.5);
  d8test::Check(tiny.ok && Near(tiny.heading_deg, 0.0) && Near(tiny.pitch_deg, 0.0) && Near(tiny.direction.x, 1.0) && Near(tiny.direction.y, 0.0) && Near(tiny.distance / 1e-10, 1.0, 1e-6),
                "camera: a plan offset of 1e-10 is still two different places; heading 0, level, direction +X");
  // Eye and target one apart in plan by 1e-10 along Y with the target raised 1: the camera looks up almost vertically: pitch atan2(1, 1e-10) = 90 degrees to within 1e-8, heading 90.
  const c2::Camera up = c2::PlaceCameraFromPlan({0, 0}, {0, 1e-10}, 0.0, 0.0, 1.0);
  d8test::Check(up.ok && Near(up.heading_deg, 90.0) && Near(up.pitch_deg, 90.0, 1e-6) && Near(up.direction.z, 1.0, 1e-9), "camera: a tiny plan offset with a rise of 1 looks straight up, heading 90");
  d8test::Check(!c2::PlaceCameraFromPlan({3, 4}, {3, 4}, 0.0, 1.0, 2.0).ok, "camera: identical eye and target in plan are still refused");
}

// D8-AUTOCAD-LAYOUT-0017 (PLAN). A UCS frame is refused when an axis is not of unit length or two axes are not at right angles. Hand-built frames: x = (1 + 1e-7, 0, 0) has length
// 1.0000001, not a unit vector; y tilted by 1e-7 radians out of perpendicular has dot(x,y) = sin(1e-7) = 1e-7, not at a right angle; both are refused although the error is small. The
// exact frame and one with the axes built from cos and sin of 30 degrees are accepted.
D8_EXTRA_TEST(Sq18R4PlanRefusesAFrameThatIsOnlySlightlyOffTheUnitRightHandedForm) {
  c2::UcsTable t;
  t.current.origin = {1, 2, 3};
  c2::ViewBasis v;
  d8test::Check(c2::PlanCommand(t, "", v) && Near(v.target.x, 1.0) && Near(v.target.y, 2.0) && Near(v.target.z, 3.0), "PLAN: the exact frame is accepted");
  c2::UcsTable longx = t;
  longx.current.x = {1.0 + 1e-7, 0, 0};
  c2::UcsTable longy = t;
  longy.current.y = {0, 1.0 + 1e-7, 0};
  c2::UcsTable longz = t;
  longz.current.z = {0, 0, 1.0 + 1e-7};
  c2::ViewBasis keep;
  keep.target = {7, 7, 7};
  d8test::Check(!c2::PlanCommand(longx, "", keep) && !c2::PlanCommand(longy, "", keep) && !c2::PlanCommand(longz, "", keep) && Near(keep.target.x, 7.0), "PLAN: an axis longer than one by 1e-7 is not a unit vector, refused, the result is left alone");
  c2::UcsTable shortx = t;
  shortx.current.x = {1.0 - 1e-7, 0, 0};
  d8test::Check(!c2::PlanCommand(shortx, "", keep), "PLAN: an axis shorter than one by 1e-7 is refused");
  const double s = std::sin(1e-7), c = std::cos(1e-7);
  c2::UcsTable skewxy = t;
  skewxy.current.y = {s, c, 0};  // dot(x, y) = s = 1e-7
  c2::UcsTable skewxz = t;
  skewxz.current.z = {s, 0, c};  // dot(x, z) = s
  c2::UcsTable skewyz = t;
  skewyz.current.z = {0, s, c};  // dot(y, z) = s
  d8test::Check(!c2::PlanCommand(skewxy, "", keep) && !c2::PlanCommand(skewxz, "", keep) && !c2::PlanCommand(skewyz, "", keep), "PLAN: axes off the right angle by 1e-7 radians are refused (xy, xz and yz pairs)");
  // Named frames take the same test.
  c2::UcsTable named = t;
  named.named["Slack"] = longx.current;
  named.named["Exact"] = t.current;
  d8test::Check(!c2::PlanCommand(named, "slack", keep) && c2::PlanCommand(named, "exact", keep), "PLAN: a named frame is checked the same way");
}


// D8-REVIT-ANNOT-0035 (colour fill by value). Two entries match a value when they differ by less than 1e-9 (strictly: a difference of exactly 1e-9 is outside). With entries at 0 and at
// 1e-9 the scheme is valid (the two values differ by exactly the tolerance, they are not within it) and 1e-9 itself is coloured by the entry at 1e-9 only: the value 1e-9 is 1e-9 away
// from the entry 0 (not matched) and 0 away from the entry 1e-9 (matched). A value -5e-10 is 5e-10 from 0 and 1.5e-9 from 1e-9, so only 0 matches it, and 3e-9 matches neither; the legend labels read "0" and "1e-09" (the %g form of the entries).
D8_EXTRA_TEST(Sq18R4ColourFillValueToleranceIsStrictAtOneNanoUnit) {
  c2::ColorScheme v;
  v.attribute = "Flow";
  v.entries = {{1e-9, 0, 0x00FF00}, {0.0, 0, 0xFF0000}};
  d8test::Check(c2::SchemeValid(v) && c2::ColorOfValue(v, 1e-9) == 0x00FF00 && c2::ColorOfValue(v, 0.0) == 0xFF0000 && c2::ColorOfValue(v, -5e-10) == 0xFF0000 && c2::ColorOfValue(v, 3e-9) == -1,
                "colour fill: entries exactly 1e-9 apart are two valid values and each colours only its own value");
  c2::ColorScheme only0;
  only0.attribute = "Flow";
  only0.entries = {{0.0, 0, 0xFF0000}};
  d8test::Check(c2::ColorOfValue(only0, 1e-9) == -1 && c2::ColorOfValue(only0, -1e-9) == -1 && c2::ColorOfValue(only0, 9e-10) == 0xFF0000 && c2::ColorOfValue(only0, -9e-10) == 0xFF0000,
                "colour fill: a value exactly 1e-9 from the entry is not matched, 9e-10 either side is");
  const auto lg = c2::LegendRows(v);
  d8test::Check(lg.size() == 2 && lg[0].label == "0" && lg[0].rgb == 0xFF0000 && lg[1].label == "1e-09" && lg[1].rgb == 0x00FF00, "colour fill: the legend lists 0 before 1e-09");
}

// D8-REVIT-ANNOT-0026 (material keynote): a material that stores no keynote value is asked for one; when there is nobody to ask (no chooser is available) nothing is placed and the question
// still counts as asked and cancelled. A material that stores a value needs no chooser at all. Table: "03 30 00" is "Cast-in-place concrete".
D8_EXTRA_TEST(Sq18R4MaterialKeynoteWithoutAChooserPlacesNothingUnlessAValueIsStored) {
  const std::map<std::string, std::string> table = {{"03 30 00", "Cast-in-place concrete"}, {"04 20 00", "Unit masonry"}};
  const c2::KeynoteResult none = c2::PlaceKeynote("", table, nullptr);
  d8test::Check(!none.ok && none.prompted && none.text.empty() && none.key.empty() && none.error == "cancelled", "material keynote: nothing stored and nobody to ask: nothing is placed, the question was cancelled");
  const c2::KeynoteResult empty_fn = c2::PlaceKeynote("", table, std::function<bool(std::string&)>());
  d8test::Check(!empty_fn.ok && empty_fn.prompted && empty_fn.text.empty(), "material keynote: an empty chooser function is the same as no chooser");
  const c2::KeynoteResult stored = c2::PlaceKeynote("04 20 00", table, nullptr);
  d8test::Check(stored.ok && !stored.prompted && stored.key == "04 20 00" && stored.text == "Unit masonry", "material keynote: a stored value is placed without any chooser");
}

// D8-AUTOCAD-CMDLINE-0119 (AutoLISP loaded with a customization file): each file is loaded once, whatever the case it is written in, and the first spelling is the one kept. Every file exists
// for these checks. The customization file is "dir/Menu.cuix", so its MNL file is "dir/Menu.mnl" (the name of the customization file with the last extension changed). By hand:
//  * a LISP Files node listing "LISP/A.LSP" and then "lisp/a.lsp" (the same file twice in different case) loads "dir/LISP/A.LSP" once: the plan is MNL, "dir/LISP/A.LSP";
//  * a node listing "menu.mnl" (the MNL file in another case) adds nothing, the MNL file has been loaded already: the plan is just "dir/Menu.mnl";
//  * in the LT edition there is no MNL, so "menu.mnl" listed in the node is an ordinary file and is loaded: the plan is "dir/menu.mnl";
//  * a listed file that exists is loaded once however often it is listed, and a missing file is reported and not loaded.
D8_EXTRA_TEST(Sq18R4CuixLispIsLoadedOnceWhateverTheCaseOfTheName) {
  const auto any_file = [](const std::string&) { return true; };
  const c2::LispLoadPlan twice = c2::PlanCustomizationLisp("dir/Menu.cuix", {"LISP/A.LSP", "lisp/a.lsp"}, false, any_file);
  d8test::Check(twice.files == std::vector<std::string>({"dir/Menu.mnl", "dir/LISP/A.LSP"}) && twice.missing.empty(), "CUIx loading: the same LSP file listed twice in different case is loaded once, with its first spelling");
  const c2::LispLoadPlan mnl_again = c2::PlanCustomizationLisp("dir/Menu.cuix", {"menu.mnl"}, false, any_file);
  d8test::Check(mnl_again.files == std::vector<std::string>({"dir/Menu.mnl"}), "CUIx loading: the MNL file listed again in another case is not loaded twice");
  const c2::LispLoadPlan lt = c2::PlanCustomizationLisp("dir/Menu.cuix", {"menu.mnl"}, true, any_file);
  d8test::Check(lt.files == std::vector<std::string>({"dir/menu.mnl"}), "CUIx loading: in the LT edition a listed menu.mnl is an ordinary file and is loaded");
  const auto only_a = [](const std::string& p) { return p == "dir/a.lsp"; };
  const c2::LispLoadPlan miss = c2::PlanCustomizationLisp("dir/m.cuix", {"a.lsp", "b.lsp", "a.lsp"}, true, only_a);
  d8test::Check(miss.files == std::vector<std::string>({"dir/a.lsp"}) && miss.missing == std::vector<std::string>({"dir/b.lsp"}), "CUIx loading: the file that exists is loaded once, the missing one is reported");
}

}  // namespace
