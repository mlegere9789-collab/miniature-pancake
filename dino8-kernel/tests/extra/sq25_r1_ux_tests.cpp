// SQ25 repair squad r1: extra assertions for the interface rows whose gate survivors were real gaps (ux_sq23.h).
//   D8-REVIT-CENSUS-0772 (reset target), D8-BLENDER-VIEW3D-0064 (zoom view): a camera is valid only when every number is finite, whatever the
//     projection, and validity of the up direction does not depend on how long the up vector is (a direction has no length).
//   D8-AUTOCAD-CENSUS-0888 (incremental save percentage): the setting text is exactly one line; blank lines are refused; a whole number is a whole
//     number however many leading zeros it has.
//
// Oracle: hand-worked numbers. Camera: target (4, 2, 1), eye (10, 10, 5), so the eye is (6, 8, 4) from the target; zoom 2 halves that to (3, 4, 2),
// i.e. eye (7, 6, 3); a reset to the origin keeps the eye. Up (0, 0, s) for any s > 0 is the same direction as (0, 0, 1) and the view is slanted, so the
// camera is valid for every s; the eye straight above the target (4, 2, 9) puts the view exactly along that direction, whatever s is.
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "dino8/kernel/ux_sq23.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

bool Near(const Point3d& p, double x, double y, double z, double tol = 1e-9) { return std::fabs(p.x - x) <= tol && std::fabs(p.y - y) <= tol && std::fabs(p.z - z) <= tol; }

ViewCamera Persp() {
  ViewCamera v;
  v.eye = Point3d(10, 10, 5);
  v.target = Point3d(4, 2, 1);
  v.up = Vector3d(0, 0, 1);
  v.fov_degrees = 40.0;
  return v;
}

// One view operation under test with the eye it must give for the camera Persp(): reset target to the origin keeps the eye (10, 10, 5); zoom 2 puts it at
// (7, 6, 3) (the eye is (6, 8, 4) from the target (4, 2, 1); half of that is (3, 4, 2)).
struct Op {
  const char* name;
  std::optional<ViewCamera> (*run)(const ViewCamera&);
  double ex, ey, ez;
};
std::optional<ViewCamera> DoReset(const ViewCamera& v) { return ResetViewTarget(v, Point3d(0, 0, 0)); }
std::optional<ViewCamera> DoZoom(const ViewCamera& v) { return ZoomView(v, 2.0); }
const Op kReset = {"reset target", DoReset, 10, 10, 5};
const Op kZoom = {"zoom", DoZoom, 7, 6, 3};

void UpLengthIsNoPartOfValidity(const Op& op) {
  // A direction has no length: the same slanted view with up (0, 0, s) is valid for every s > 0 from 1e-12 to 1e12.
  for (double s : {1e-12, 1e-9, 1e-6, 1e-3, 1.0, 1e3, 1e6, 1e12}) {
    ViewCamera a = Persp();
    a.up = Vector3d(0, 0, s);
    const auto r = op.run(a);
    const std::string tag = std::string(op.name) + ", up length " + std::to_string(s);
    d8test::Check(r && Near(r->eye, op.ex, op.ey, op.ez), ("the slanted view is accepted: " + tag).c_str());
    // The eye straight above the target: the view runs exactly along the up direction, so it is refused at every length of the vector.
    ViewCamera along = a;
    along.eye = Point3d(4, 2, 9);
    d8test::Check(!op.run(along), ("a view exactly along the up direction is refused: " + tag).c_str());
  }
  // A view that leans away from the up direction by a sine of 1e-7 is not along it (its cross product is not zero): valid, at every length of up.
  for (double s : {1e-3, 1.0, 1e3}) {
    ViewCamera lean = Persp();
    lean.up = Vector3d(0, 0, s);
    lean.target = Point3d(0, 0, 0);
    lean.eye = Point3d(1e-7 * 5, 0, 5.0 * std::sqrt(1.0 - 1e-14));   // distance 5, sine of the angle to +z is 1e-7
    const auto r = op.run(lean);
    d8test::Check(r.has_value(), (std::string("a view 1e-7 off the up direction is valid: ") + op.name + ", up length " + std::to_string(s)).c_str());
  }
}

void EveryNumberMustBeFinite(const Op& op) {
  const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
  // The orthographic half height is a number of the camera whatever the projection: a perspective camera that carries a NaN or infinite one is not valid.
  bool refused_h = true;
  for (double h : {nan, inf, -inf}) {
    ViewCamera v = Persp();
    v.ortho_half_height = h;
    if (op.run(v)) refused_h = false;
  }
  d8test::Check(refused_h, (std::string(op.name) + ": a perspective camera with a NaN or infinite half height is refused").c_str());
  ViewCamera ok = Persp();
  ok.ortho_half_height = 7.5;
  const auto r = op.run(ok);
  d8test::Check(r && Near(r->eye, op.ex, op.ey, op.ez), (std::string(op.name) + ": the same camera with a finite half height is accepted").c_str());
  // Every other number: NaN or infinity in the eye, target, up or field of view is refused.
  int refused = 0, tried = 0;
  for (double bad : {nan, inf}) {
    for (int k = 0; k < 6; ++k) {
      ViewCamera v = Persp();
      switch (k) {
        case 0: v.eye.x = bad; break;
        case 1: v.eye.z = bad; break;
        case 2: v.target.y = bad; break;
        case 3: v.up.z = bad; break;
        case 4: v.up.x = bad; break;
        default: v.fov_degrees = bad; break;
      }
      ++tried;
      if (!op.run(v)) ++refused;
    }
  }
  d8test::Check(tried == 12 && refused == 12, (std::string(op.name) + ": NaN or infinity in the eye, target, up direction or field of view is refused").c_str());
}

void FieldOfViewIsStrictlyBetweenZeroAndOneEighty(const Op& op) {
  const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
  int refused = 0, tried = 0;
  for (double fov : {0.0, -0.0, -1e-9, -10.0, 180.0, 180.0001, 181.0, 360.0, -180.0, nan, inf, -inf}) {
    ViewCamera v = Persp();
    v.fov_degrees = fov;
    ++tried;
    if (!op.run(v)) ++refused;
  }
  d8test::Check(tried == 12 && refused == 12, (std::string(op.name) + ": a field of view of 0, 180 or more, below 0 or not finite is refused").c_str());
  for (double fov : {0.001, 1.0, 89.999, 90.0, 179.0, 179.999}) {
    ViewCamera v = Persp();
    v.fov_degrees = fov;
    const auto r = op.run(v);
    d8test::Check(r && Near(r->eye, op.ex, op.ey, op.ez) && r->fov_degrees == fov, (std::string(op.name) + ": a field of view of " + std::to_string(fov) + " degrees is valid").c_str());
  }
}

}  // namespace

// Camera validity as seen by reset target (D8-REVIT-CENSUS-0772): the up vector's length is no part of it, every number must be finite, the field of view is
// strictly between 0 and 180 degrees.
D8_EXTRA_TEST(Sq25R1ResetTargetAcceptsAnyLengthOfUpAndRefusesTheOneAlongTheView) { UpLengthIsNoPartOfValidity(kReset); }
D8_EXTRA_TEST(Sq25R1ResetTargetRefusesAnyCameraNumberThatIsNotFinite) { EveryNumberMustBeFinite(kReset); }
D8_EXTRA_TEST(Sq25R1ResetTargetRefusesAFieldOfViewOutsideZeroToOneEightyDegrees) { FieldOfViewIsStrictlyBetweenZeroAndOneEighty(kReset); }

// The same three clauses for zoom view (D8-BLENDER-VIEW3D-0064).
D8_EXTRA_TEST(Sq25R1ZoomViewAcceptsAnyLengthOfUpAndRefusesTheOneAlongTheView) { UpLengthIsNoPartOfValidity(kZoom); }
D8_EXTRA_TEST(Sq25R1ZoomViewRefusesAnyCameraNumberThatIsNotFinite) { EveryNumberMustBeFinite(kZoom); }
D8_EXTRA_TEST(Sq25R1ZoomViewRefusesAFieldOfViewOutsideZeroToOneEightyDegrees) { FieldOfViewIsStrictlyBetweenZeroAndOneEighty(kZoom); }

D8_EXTRA_TEST(Sq25R1IncrementalSaveTextIsOneLineAndReadsLeadingZeros) {
  IncrementalSavePolicy r;
  r.SetPercent(33);
  // "a final line break is allowed, blank lines are not": any further line break is refused, wherever the digits are, and the value stays 33.
  const char* bad[] = {"incremental_save_percent=5\n\n", "incremental_save_percent=\n5", "incremental_save_percent=5\n \n", "\nincremental_save_percent=5", "incremental_save_percent=\n5\n",
                       "incremental_save_percent=\n\n5", "incremental_save_percent=5\r\n\r\n", "incremental_save_percent=\n"};
  bool all_refused = true;
  for (const char* b : bad) {
    if (IncrementalSavePolicy::FromText(b, r) || r.Percent() != 33) { all_refused = false; d8test::Check(false, (std::string("must be refused: ") + b).c_str()); }
  }
  d8test::Check(all_refused, "text with a blank line or a line break inside is refused and leaves the value");
  // One line with its final break is fine (control for the loop above), also with blanks.
  d8test::Check(IncrementalSavePolicy::FromText("incremental_save_percent=5\n", r) && r.Percent() == 5, "one line and its final line break is read");
  // Leading zeros keep the whole number (007 is 7, 050 is 50, 100 spelled 0100 is 100): nine digits are fine and the value is what the digits say.
  d8test::Check(IncrementalSavePolicy::FromText("incremental_save_percent=007", r) && r.Percent() == 7 && IncrementalSavePolicy::FromText("incremental_save_percent=050\n", r) && r.Percent() == 50 && IncrementalSavePolicy::FromText("incremental_save_percent=0100", r) && r.Percent() == 100, "leading zeros are read: 007 is 7, 050 is 50, 0100 is 100");
  d8test::Check(IncrementalSavePolicy::FromText("incremental_save_percent=000000050", r) && r.Percent() == 50 && IncrementalSavePolicy::FromText("incremental_save_percent=00000007\n", r) && r.Percent() == 7 && IncrementalSavePolicy::FromText("incremental_save_percent=000000100", r) && r.Percent() == 100, "eight and nine digits with leading zeros are read as the number they spell");
  // Out of range stays refused however it is spelled.
  r.SetPercent(33);
  d8test::Check(!IncrementalSavePolicy::FromText("incremental_save_percent=000000101", r) && !IncrementalSavePolicy::FromText("incremental_save_percent=0101", r) && r.Percent() == 33, "101 with leading zeros is still refused");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-RHINO-PAIN-0071 (popup placement): the nearest monitor of a pointer outside all of them, by the distance to the rectangle (right and bottom edges are the
// last pixel x + w - 1 and y + h - 1; ties to the earlier monitor), and popups and monitors of size 1.
//
// Oracle (squared pixel distances worked out by hand). Monitors A = (0, 0, 10, 10) covering x 0..9, y 0..9 and B = (17, 10, 10, 10) covering x 17..26, y 10..19.
// Pointer (12, 13): to A dx = 12 - 9 = 3 and dy = 13 - 9 = 4 so 9 + 16 = 25; to B dx = 17 - 12 = 5 and dy = 0 (13 is within 10..19) so 25: a tie, the earlier one wins.
// Pointer (12, 14): A 9 + 25 = 34 against B 25: B. Pointer (12, 12): A 9 + 9 = 18 against B 25: A.
D8_EXTRA_TEST(Sq25R1PointerBelowAMonitorIsMeasuredToItsLastRowAndTiesGoToTheEarlierMonitor) {
  const PopupRect a{0, 0, 10, 10}, b{17, 10, 10, 10};
  const std::vector<PopupRect> ab{a, b}, ba{b, a};
  const auto tie_ab = ActiveMonitor(12, 13, ab), tie_ba = ActiveMonitor(12, 13, ba);
  d8test::Check(tie_ab && *tie_ab == 0, "a tie of 25 and 25 between A (first) and B goes to the first: A");
  d8test::Check(tie_ba && *tie_ba == 0, "the same tie with B listed first goes to the first: B");
  const auto nb_ab = ActiveMonitor(12, 14, ab), nb_ba = ActiveMonitor(12, 14, ba);
  d8test::Check(nb_ab && *nb_ab == 1 && nb_ba && *nb_ba == 0, "pointer (12, 14): 34 against 25, B is nearer in either order");
  const auto na_ab = ActiveMonitor(12, 12, ab), na_ba = ActiveMonitor(12, 12, ba);
  d8test::Check(na_ab && *na_ab == 0 && na_ba && *na_ba == 1, "pointer (12, 12): 18 against 25, A is nearer in either order");
  // The same on the other axis: A' = (0, 0, 10, 10) and B' = (10, 17, 10, 10) (x 10..19, y 17..26); pointer (13, 12): A' 16 + 9 = 25, B' 0 + 25 = 25: a tie.
  const PopupRect a2{0, 0, 10, 10}, b2{10, 17, 10, 10};
  const std::vector<PopupRect> v1{a2, b2}, v2{b2, a2};
  const auto t1 = ActiveMonitor(13, 12, v1), t2 = ActiveMonitor(13, 12, v2);
  d8test::Check(t1 && *t1 == 0 && t2 && *t2 == 0, "the tie on the other axis goes to the first monitor in either order");
  const auto m1 = ActiveMonitor(14, 12, v1), m2 = ActiveMonitor(14, 12, v2);
  d8test::Check(m1 && *m1 == 1 && m2 && *m2 == 0, "pointer (14, 12): A' is 25 + 9 = 34 away, B' 0 + 25 = 25: B' is nearer in either order");
}

D8_EXTRA_TEST(Sq25R1PopupsAndMonitorsOneBySizeAreValid) {
  // A monitor one pixel wide or high is a monitor (only a size of 0 or less is refused), and so is a popup one pixel wide or high.
  const PopupRect one{5, 6, 1, 1}, tall{0, 0, 1, 100}, wide{0, 0, 100, 1}, big{0, 0, 100, 100};
  const auto p1 = PlacePopup(5, 6, 1, 1, one);
  d8test::Check(p1 && p1->x == 5 && p1->y == 6 && p1->w == 1 && p1->h == 1, "a 1 x 1 popup at the pointer of a 1 x 1 monitor sits on it");
  const auto p2 = PlacePopup(5, 6, 3, 3, one);
  d8test::Check(p2 && p2->x == 5 && p2->y == 6 && p2->w == 1 && p2->h == 1, "a 3 x 3 popup on a 1 x 1 monitor is cut to 1 x 1");
  const auto p3 = PlacePopup(100, 100, 1, 1, one);
  d8test::Check(p3 && p3->x == 5 && p3->y == 6 && p3->w == 1 && p3->h == 1, "a pointer far from the 1 x 1 monitor puts the popup on it");
  const auto p4 = PlacePopup(0, 10, 1, 5, tall);
  d8test::Check(p4 && p4->x == 0 && p4->y == 10 && p4->w == 1 && p4->h == 5, "a 1 x 5 popup in a monitor one pixel wide stays where the pointer is");
  const auto p5 = PlacePopup(10, 0, 5, 1, wide);
  d8test::Check(p5 && p5->x == 10 && p5->y == 0 && p5->w == 5 && p5->h == 1, "a 5 x 1 popup in a monitor one pixel high stays where the pointer is");
  const auto p6 = PlacePopup(10, 10, 1, 1, big), p7 = PlacePopup(10, 10, 5, 1, big), p8 = PlacePopup(10, 10, 1, 5, big);
  d8test::Check(p6 && p6->x == 10 && p6->y == 10 && p6->w == 1 && p6->h == 1 && p7 && p7->w == 5 && p7->h == 1 && p7->x == 10 && p7->y == 10 && p8 && p8->w == 1 && p8->h == 5 && p8->x == 10 && p8->y == 10, "popups of 1 x 1, 5 x 1 and 1 x 5 open at the pointer in a large monitor");
  // Size 0 (or less) is refused, for the popup and for the monitor.
  d8test::Check(!PlacePopup(10, 10, 0, 1, big) && !PlacePopup(10, 10, 1, 0, big) && !PlacePopup(10, 10, -1, 1, big) && !PlacePopup(10, 10, 1, -1, big) && !PlacePopup(5, 6, 1, 1, PopupRect{5, 6, 0, 1}) && !PlacePopup(5, 6, 1, 1, PopupRect{5, 6, 1, 0}) && !PlacePopup(5, 6, 1, 1, PopupRect{5, 6, -1, 1}) && !PlacePopup(5, 6, 1, 1, PopupRect{5, 6, 1, -1}), "a popup or monitor of width or height 0 or below is refused");
  // The monitor of the pointer: a 1 x 1 monitor contains its own pixel and nothing else; a monitor of width 0 beside it is ignored.
  const auto am = ActiveMonitor(5, 6, std::vector<PopupRect>{PopupRect{5, 6, 0, 10}, one});
  const auto an = ActiveMonitor(6, 6, std::vector<PopupRect>{one});
  d8test::Check(am && *am == 1 && an && *an == 0, "a 1 x 1 monitor holds its pixel (the empty monitor before it is ignored); a pointer one pixel right of it still maps to it (the only one)");
  const auto d = PlacePopupOnDisplays(5, 6, 3, 3, std::vector<PopupRect>{PopupRect{5, 6, 0, 10}, one});
  d8test::Check(d && d->monitor == 1 && d->rect.x == 5 && d->rect.y == 6 && d->rect.w == 1 && d->rect.h == 1, "placed on the displays: the 1 x 1 monitor is the one and the popup is cut to it");
}

// Monitors of no size are ignored whichever side is empty, and stacked monitors meet at a seam row: the row y + h - 1 belongs to the upper one and the next row to the lower one.
// Oracle: A = (0, 0, 10, 10) covers y 0..9 and B = (0, 10, 10, 10) covers y 10..19, so pointer (5, 9) is on A and (5, 10) on B, (5, 19) on B and (5, 20) is 1 below B (nearest B).
// An empty monitor E = (0, 0, 100, 0) (height 0) and E2 = (0, 0, 0, 100) (width 0) hold no pixel: the pointer (50, 0) is nearer to E (distance 1 row) than to the real monitor
// R = (200, 200, 10, 10) (far), but E is ignored, so R is the answer.
D8_EXTRA_TEST(Sq25R1StackedMonitorsMeetAtTheSeamRowAndEmptyMonitorsOfEitherSideAreIgnored) {
  const PopupRect a{0, 0, 10, 10}, b{0, 10, 10, 10};
  const std::vector<PopupRect> ab{a, b};
  const auto at9 = ActiveMonitor(5, 9, ab), at10 = ActiveMonitor(5, 10, ab), at19 = ActiveMonitor(5, 19, ab), at20 = ActiveMonitor(5, 20, ab);
  d8test::Check(at9 && *at9 == 0 && at10 && *at10 == 1 && at19 && *at19 == 1 && at20 && *at20 == 1, "the last row of the upper monitor is its own, the next row is the lower monitor's; one row below the lower one still maps to it");
  const std::vector<PopupRect> ba{b, a};
  const auto r10 = ActiveMonitor(5, 10, ba), r9 = ActiveMonitor(5, 9, ba), r11 = ActiveMonitor(5, 11, ba);
  d8test::Check(r10 && *r10 == 0 && r9 && *r9 == 1 && r11 && *r11 == 0, "the same seam with the lower monitor listed first");
  // Two rows below the upper monitor with a gap: A = (0, 0, 10, 10), B2 = (0, 12, 10, 10); pointer (5, 11) is 2 below A (distance 4) and 1 above B2 (distance 1): B2.
  const PopupRect b2{0, 12, 10, 10};
  const auto gap = ActiveMonitor(5, 11, std::vector<PopupRect>{a, b2}), gap2 = ActiveMonitor(5, 10, std::vector<PopupRect>{a, b2});
  d8test::Check(gap && *gap == 1 && gap2 && *gap2 == 0, "with a gap of two rows, row 11 is nearer the lower monitor (1 against 2) and row 10 the upper one (1 against 2)");
  // The same side by side: C = (10, 0, 10, 10) covers x 10..19, so (9, 5) is on A, (10, 5) on C, (19, 5) on C and (20, 5) is 1 right of C; with a gap of two columns
  // (C2 = (12, 0, 10, 10)) column 11 is nearer C2 (1 against 2) and column 10 nearer A (1 against 2).
  const PopupRect c{10, 0, 10, 10}, c2{12, 0, 10, 10};
  const std::vector<PopupRect> ac{a, c}, ca{c, a};
  const auto h9 = ActiveMonitor(9, 5, ac), h10 = ActiveMonitor(10, 5, ac), h19 = ActiveMonitor(19, 5, ac), h20 = ActiveMonitor(20, 5, ac);
  d8test::Check(h9 && *h9 == 0 && h10 && *h10 == 1 && h19 && *h19 == 1 && h20 && *h20 == 1, "the last column of the left monitor is its own, the next column is the right monitor's; one column right of the right one still maps to it");
  const auto q10 = ActiveMonitor(10, 5, ca), q9 = ActiveMonitor(9, 5, ca);
  d8test::Check(q10 && *q10 == 0 && q9 && *q9 == 1, "the same seam with the right monitor listed first");
  const auto hg = ActiveMonitor(11, 5, std::vector<PopupRect>{a, c2}), hg2 = ActiveMonitor(10, 5, std::vector<PopupRect>{a, c2});
  d8test::Check(hg && *hg == 1 && hg2 && *hg2 == 0, "with a gap of two columns, column 11 is nearer the right monitor and column 10 the left one");
  const PopupRect empty_h{0, 0, 100, 0}, empty_w{0, 0, 0, 100}, real{200, 200, 10, 10};
  const auto e1 = ActiveMonitor(50, 0, std::vector<PopupRect>{empty_h, real}), e2 = ActiveMonitor(0, 50, std::vector<PopupRect>{empty_w, real});
  d8test::Check(e1 && *e1 == 1 && e2 && *e2 == 1, "a monitor of height 0 or of width 0 is ignored even when the pointer is next to it");
  d8test::Check(!ActiveMonitor(5, 5, std::vector<PopupRect>{empty_h, empty_w, PopupRect{0, 0, -5, 10}, PopupRect{0, 0, 10, -5}}) && !ActiveMonitor(5, 5, std::vector<PopupRect>{}), "with only empty monitors, or none, there is no monitor");
}
