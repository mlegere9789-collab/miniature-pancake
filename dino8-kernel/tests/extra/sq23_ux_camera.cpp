// SQ23 ux squad: view changes that never touch model data (ux_sq23.h).
//   D8-REVIT-CENSUS-0772 reset the target of a perspective view, D8-BLENDER-VIEW3D-0064 zoom the view by a factor,
//   D8-BLENDER-VIEW3D-0055 lock the view to the active object, D8-BLENDER-VIEW3D-0054 clear the view lock,
//   D8-FORMA-CENSUS-0006 zoom to the selection with a margin.
//
// Oracle: the camera numbers are chosen so that distances are whole (a 6-8-... triple, 3-4-5 and 10-10-5 with length 15) and every expected eye and target is
// worked out by hand in the comment above its check; the framing distances come from the closed form r (1 + margin) / sin(fov / 2) with sin 30 degrees = 1/2.
#include <cmath>
#include <vector>

#include "dino8/kernel/ux_sq23.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

bool Near(const Point3d& p, double x, double y, double z, double tol = 1e-12) { return std::fabs(p.x - x) <= tol && std::fabs(p.y - y) <= tol && std::fabs(p.z - z) <= tol; }
bool NearV(const Vector3d& p, double x, double y, double z, double tol = 1e-12) { return std::fabs(p.x - x) <= tol && std::fabs(p.y - y) <= tol && std::fabs(p.z - z) <= tol; }
double Dist(const Point3d& a, const Point3d& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }

bool SameCamera(const ViewCamera& a, const ViewCamera& b) {
  return a.eye == b.eye && a.target == b.target && a.up == b.up && a.orthographic == b.orthographic && a.fov_degrees == b.fov_degrees && a.ortho_half_height == b.ortho_half_height;
}

ViewCamera Persp() {
  ViewCamera v;
  v.eye = Point3d(10, 10, 5);
  v.target = Point3d(4, 2, 1);
  v.up = Vector3d(0, 0, 1);
  v.fov_degrees = 40.0;
  return v;
}

ViewCamera Ortho() {
  ViewCamera v;
  v.eye = Point3d(0, -10, 0);
  v.target = Point3d(0, 0, 0);
  v.up = Vector3d(0, 0, 1);
  v.orthographic = true;
  v.ortho_half_height = 4.0;
  return v;
}

}  // namespace

D8_EXTRA_TEST(Sq23UxResetTargetOfAPerspectiveView) {
  const ViewCamera a = Persp();
  const ViewCamera keep = a;
  // The default target is the world origin: the eye (10, 10, 5) is 15 away from it (100 + 100 + 25 = 225), so the new viewing direction is (-10, -10, -5) / 15.
  const auto r = ResetViewTarget(a);
  d8test::Check(r && Near(r->target, 0, 0, 0) && Near(r->eye, 10, 10, 5) && r->fov_degrees == 40.0 && !r->orthographic && r->up == Vector3d(0, 0, 1), "the target goes back to the origin; eye, field of view, projection and up stay");
  d8test::Check(r && std::fabs(Dist(r->eye, r->target) - 15.0) < 1e-12 && NearV((r->target - r->eye) / 15.0, -2.0 / 3.0, -2.0 / 3.0, -1.0 / 3.0), "the new viewing direction points from the eye to the origin: (-2/3, -2/3, -1/3) at distance 15");
  d8test::Check(SameCamera(a, keep), "the camera that was passed in is not changed");
  // An explicit point is honoured, and the origin spelled out is the same as the default.
  const auto p = ResetViewTarget(a, Point3d(2, 3, 4));
  d8test::Check(p && Near(p->target, 2, 3, 4) && Near(p->eye, 10, 10, 5), "an explicit point (2, 3, 4) becomes the target");
  const auto o = ResetViewTarget(a, Point3d(0, 0, 0));
  d8test::Check(o && SameCamera(*o, *r), "the origin given explicitly is the default");
  // A target that is already there changes nothing but the camera comes back valid.
  ViewCamera at_origin = a;
  at_origin.target = Point3d(0, 0, 0);
  const auto same = ResetViewTarget(at_origin);
  d8test::Check(same && SameCamera(*same, at_origin), "a view that already looks at the origin comes back unchanged");
  // Refusals. The eye cannot be the target; a point straight above or below the eye puts the viewing direction along the up direction (10, 10, -5) is below it.
  d8test::Check(!ResetViewTarget(a, Point3d(10, 10, 5)) && !ResetViewTarget(a, Point3d(10, 10, -5)) && !ResetViewTarget(a, Point3d(10, 10, 50)), "the eye itself, and points straight below and above it, are refused");
  d8test::Check(!ResetViewTarget(a, Point3d(std::nan(""), 0, 0)) && !ResetViewTarget(a, Point3d(0, INFINITY, 0)) && !ResetViewTarget(a, Point3d(0, 0, -INFINITY)), "a point that is not finite is refused");
  // An orthographic view has no target to reset in this sense: refused; the same camera as perspective is accepted (control).
  ViewCamera ortho = a;
  ortho.orthographic = true;
  ortho.ortho_half_height = 3.0;
  d8test::Check(!ResetViewTarget(ortho) && ResetViewTarget(a), "an orthographic view is refused, the perspective one is not");
  // A camera that is not valid is refused: field of view 0 or 180 (or beyond), eye equal to the target, a zero up direction, an up direction along the view.
  ViewCamera bad = a;
  bad.fov_degrees = 0;
  const bool f0 = !ResetViewTarget(bad);
  bad.fov_degrees = 180;
  const bool f180 = !ResetViewTarget(bad);
  bad.fov_degrees = 40;
  bad.eye = bad.target;
  const bool same_pt = !ResetViewTarget(bad);
  bad = a;
  bad.up = Vector3d(0, 0, 0);
  const bool no_up = !ResetViewTarget(bad);
  bad = a;
  bad.eye = Point3d(4, 2, 9);   // straight above the target: the view runs along the up direction
  const bool along = !ResetViewTarget(bad, Point3d(4, 2, 1));
  d8test::Check(f0 && f180 && same_pt && no_up && along, "invalid cameras (fov 0, fov 180, eye on target, zero up, up along the view) are refused");
  // A close view (eye 0.5 from the target, a camera need not be far away) is valid: eye (0.3, 0.4, 0), target (0.1, 0.1, 0.0) reset to the origin leaves the eye 0.5 from it.
  ViewCamera close = a;
  close.eye = Point3d(0.3, 0.4, 0.0);
  close.target = Point3d(0.1, 0.1, 0.0);
  const auto rc = ResetViewTarget(close);
  d8test::Check(rc && Near(rc->target, 0, 0, 0) && Near(rc->eye, 0.3, 0.4, 0.0) && std::fabs(Dist(rc->eye, rc->target) - 0.5) < 1e-12, "a view whose eye is 0.5 from the new target (closer than 1) is valid");
  // The up direction need not be a unit vector: (0, 0, 3) is still along a view that runs straight down, so that point is refused, and a slanted view is fine.
  ViewCamera tall = a;
  tall.up = Vector3d(0, 0, 3);
  d8test::Check(!ResetViewTarget(tall, Point3d(10, 10, -5)) && !ResetViewTarget(tall, Point3d(10, 10, 50)) && ResetViewTarget(tall, Point3d(0, 0, 0)) && ResetViewTarget(tall, Point3d(10, 11, 5)), "with up (0, 0, 3) a point straight below or above the eye is still refused and a slanted view is accepted");
}

D8_EXTRA_TEST(Sq23UxZoomViewByAFactor) {
  const ViewCamera a = Persp();
  const ViewCamera keep = a;
  // target (4, 2, 1), eye (10, 10, 5): the eye is (6, 8, 4) from the target. Factor 2 halves that to (3, 4, 2): eye (7, 6, 3). Factor 0.5 doubles it: (16, 18, 9).
  // Factor 4 gives (1.5, 2, 1): eye (5.5, 4, 2). Factor 1 changes nothing.
  const auto z2 = ZoomView(a, 2.0), zh = ZoomView(a, 0.5), z4 = ZoomView(a, 4.0), z1 = ZoomView(a, 1.0);
  d8test::Check(z2 && Near(z2->eye, 7, 6, 3) && Near(z2->target, 4, 2, 1), "factor 2: the eye moves to (7, 6, 3), the target stays");
  d8test::Check(zh && Near(zh->eye, 16, 18, 9) && Near(zh->target, 4, 2, 1), "factor 0.5: the eye moves out to (16, 18, 9)");
  d8test::Check(z4 && Near(z4->eye, 5.5, 4, 2), "factor 4: the eye is at (5.5, 4, 2)");
  d8test::Check(z1 && SameCamera(*z1, a), "factor 1 changes nothing");
  d8test::Check(z2 && z2->fov_degrees == 40.0 && z2->up == a.up && !z2->orthographic && z2->ortho_half_height == a.ortho_half_height, "field of view, up direction and projection are not changed");
  d8test::Check(SameCamera(a, keep), "the camera that was passed in is not changed");
  // The distance is d / factor and the direction does not turn.
  const double d0 = Dist(a.eye, a.target);   // sqrt(116)
  bool dist_ok = true, dir_ok = true;
  for (double f : {0.1, 0.5, 2.0, 10.0, 1000.0}) {
    const auto z = ZoomView(a, f);
    if (!z) { dist_ok = dir_ok = false; continue; }
    if (std::fabs(Dist(z->eye, z->target) - d0 / f) > 1e-12 * d0 / f) dist_ok = false;
    const Vector3d u0 = (a.eye - a.target) / d0, u1 = (z->eye - z->target) / Dist(z->eye, z->target);
    if (!NearV(u1, u0.x, u0.y, u0.z, 1e-12)) dir_ok = false;
  }
  d8test::Check(dist_ok && dir_ok, "for factors 0.1 to 1000 the distance is the old distance over the factor and the direction does not turn");
  // Zooming in and out by the same factor comes back.
  const auto in = ZoomView(a, 3.0);
  const auto out = in ? ZoomView(*in, 1.0 / 3.0) : std::nullopt;
  d8test::Check(out && Near(out->eye, 10, 10, 5, 1e-12), "zooming in by 3 and out by 1/3 gives the original eye");
  // Orthographic: the eye stays, the visible half height 4 becomes 4 / factor.
  const ViewCamera o = Ortho();
  const auto o4 = ZoomView(o, 4.0), oq = ZoomView(o, 0.25);
  d8test::Check(o4 && o4->ortho_half_height == 1.0 && Near(o4->eye, 0, -10, 0) && oq && oq->ortho_half_height == 16.0 && Near(oq->eye, 0, -10, 0) && o4->orthographic, "orthographic: factor 4 gives half height 1 and factor 0.25 gives 16, the eye stays");
  // Refusals: factor 0, negative, NaN, infinite; an invalid camera.
  d8test::Check(!ZoomView(a, 0.0) && !ZoomView(a, -2.0) && !ZoomView(a, std::nan("")) && !ZoomView(a, INFINITY) && !ZoomView(a, -INFINITY) && !ZoomView(o, 0.0) && !ZoomView(o, -1.0), "a factor of 0 or less, NaN or infinity is refused for both projections");
  ViewCamera bad = a;
  bad.fov_degrees = 200;
  ViewCamera bad_o = o;
  bad_o.ortho_half_height = 0.0;
  d8test::Check(!ZoomView(bad, 2.0) && !ZoomView(bad_o, 2.0), "an invalid camera (fov 200, orthographic half height 0) is refused");
  // A view 0.5 from the target is valid (eye (0.3, 0.4, 0) over target (0, 0, 0)): zoom 2 puts the eye at (0.15, 0.2, 0). A tall up direction (0, 0, 3) on a view that
  // runs straight down is along the view and refused; a slanted view with that up direction is fine.
  ViewCamera close = a;
  close.eye = Point3d(0.3, 0.4, 0.0);
  close.target = Point3d(0, 0, 0);
  const auto zc = ZoomView(close, 2.0);
  ViewCamera tall = a;
  tall.up = Vector3d(0, 0, 3);
  ViewCamera down = tall;
  down.eye = Point3d(4, 2, 9);
  d8test::Check(zc && Near(zc->eye, 0.15, 0.2, 0.0) && ZoomView(tall, 2.0) && !ZoomView(down, 2.0), "a view 0.5 from the target zooms to (0.15, 0.2, 0); with up (0, 0, 3) a slanted view is fine and a view straight above the target is refused");
  // Orthographic with an infinite or NaN half height is not valid.
  ViewCamera inf_o = o;
  inf_o.ortho_half_height = INFINITY;
  ViewCamera nan_o = o;
  nan_o.ortho_half_height = std::nan("");
  d8test::Check(!ZoomView(inf_o, 2.0) && !ZoomView(nan_o, 2.0) && ZoomView(o, 2.0), "an orthographic half height that is infinite or NaN is refused (the finite one is fine)");
}

D8_EXTRA_TEST(Sq23UxViewLockToTheActiveObject) {
  const ViewCamera a = Persp();
  ViewLock lock;
  d8test::Check(!lock.Locked(), "no lock at the start");
  // Nothing active: refused; and a view with no lock does not follow.
  d8test::Check(!lock.LockToActive(std::nullopt) && !lock.Locked() && SameCamera(lock.Follow(a, 7, Point3d(1, 2, 3), Point3d(4, 6, 3)), a), "with no active object the lock is refused and the view does not follow");
  // Lock to object 7: it moves from (1, 2, 3) to (4, 6, 3), by (3, 4, 0); eye (10, 10, 5) -> (13, 14, 5), target (4, 2, 1) -> (7, 6, 1).
  d8test::Check(lock.LockToActive(7) && lock.Locked() && *lock.Locked() == 7, "locking to the active object 7");
  const ViewCamera f = lock.Follow(a, 7, Point3d(1, 2, 3), Point3d(4, 6, 3));
  d8test::Check(Near(f.eye, 13, 14, 5) && Near(f.target, 7, 6, 1) && f.up == a.up && f.fov_degrees == a.fov_degrees && !f.orthographic, "the view follows object 7 by (3, 4, 0): eye (13, 14, 5), target (7, 6, 1), up and fov stay");
  d8test::Check(std::fabs(Dist(f.eye, f.target) - Dist(a.eye, a.target)) < 1e-12, "distance and direction of the view are kept");
  // Another object moves: no change. The same move with from == to: no change.
  d8test::Check(SameCamera(lock.Follow(a, 8, Point3d(1, 2, 3), Point3d(4, 6, 3)), a) && SameCamera(lock.Follow(a, 7, Point3d(1, 2, 3), Point3d(1, 2, 3)), a) && SameCamera(lock.Follow(a, -7, Point3d(1, 2, 3), Point3d(4, 6, 3)), a), "a move of another object (8, -7) or no move gives the same view");
  // Two moves compose: (1,2,3) -> (4,6,3) -> (4,6,10) is the same as (1,2,3) -> (4,6,10).
  const ViewCamera f2 = lock.Follow(f, 7, Point3d(4, 6, 3), Point3d(4, 6, 10));
  const ViewCamera direct = lock.Follow(a, 7, Point3d(1, 2, 3), Point3d(4, 6, 10));
  d8test::Check(Near(f2.eye, direct.eye.x, direct.eye.y, direct.eye.z) && Near(f2.target, 7, 6, 8), "two moves of the object give the same view as one move: target (7, 6, 8)");
  // A point that is not finite is ignored.
  d8test::Check(SameCamera(lock.Follow(a, 7, Point3d(1, 2, 3), Point3d(std::nan(""), 6, 3)), a) && SameCamera(lock.Follow(a, 7, Point3d(INFINITY, 2, 3), Point3d(4, 6, 3)), a), "a point that is not finite does not move the view");
  // Locking to another object replaces the lock; with nobody active the lock stays.
  d8test::Check(lock.LockToActive(9) && *lock.Locked() == 9 && SameCamera(lock.Follow(a, 7, Point3d(1, 2, 3), Point3d(4, 6, 3)), a) && Near(lock.Follow(a, 9, Point3d(0, 0, 0), Point3d(0, 0, 1)).target, 4, 2, 2), "locking to object 9 replaces the lock on 7: only 9 moves the view now");
  d8test::Check(!lock.LockToActive(std::nullopt) && lock.Locked() && *lock.Locked() == 9, "asking for a lock with no active object keeps the lock on 9");
  // An orthographic view follows too, its half height is kept.
  const ViewCamera o = Ortho();
  const ViewCamera fo = lock.Follow(o, 9, Point3d(0, 0, 0), Point3d(5, 0, -2));
  d8test::Check(Near(fo.eye, 5, -10, -2) && Near(fo.target, 5, 0, -2) && fo.ortho_half_height == 4.0 && fo.orthographic, "an orthographic view moves by (5, 0, -2) and keeps its half height 4");
}

D8_EXTRA_TEST(Sq23UxViewLockClear) {
  const ViewCamera a = Persp();
  ViewLock lock;
  // Clearing with no lock: false, nothing happens.
  d8test::Check(!lock.Clear() && !lock.Locked(), "clearing when there is no lock reports false");
  d8test::Check(!lock.LockToActive(std::nullopt) && !lock.Locked(), "a lock request with no active object makes no lock");
  lock.LockToActive(7);
  const ViewCamera moved = lock.Follow(a, 7, Point3d(0, 0, 0), Point3d(2, 0, 0));
  d8test::Check(Near(moved.eye, 12, 10, 5), "while locked the view follows (setup: eye 12, 10, 5)");
  // The move is the difference of the two points: object 7 from (1, 1, 1) to (3, 1, 1) is (2, 0, 0), and a move with a point that is not finite is ignored.
  const ViewCamera diff = lock.Follow(a, 7, Point3d(1, 1, 1), Point3d(3, 1, 1));
  d8test::Check(Near(diff.eye, 12, 10, 5) && Near(diff.target, 6, 2, 1) && SameCamera(lock.Follow(a, 7, Point3d(std::nan(""), 1, 1), Point3d(3, 1, 1)), a) && SameCamera(lock.Follow(a, 7, Point3d(1, 1, 1), Point3d(INFINITY, 1, 1)), a), "a move from (1, 1, 1) to (3, 1, 1) is (2, 0, 0); a start or end point that is not finite moves nothing");
  // Clear: true, no lock; the view that was moved stays where it is (the lock has no hold on the camera we kept), and the object moving again changes nothing.
  d8test::Check(lock.Clear() && !lock.Locked(), "clearing a lock reports true and leaves no lock");
  const ViewCamera after = lock.Follow(moved, 7, Point3d(2, 0, 0), Point3d(9, 9, 9));
  d8test::Check(SameCamera(after, moved) && Near(after.eye, 12, 10, 5) && Near(after.target, 6, 2, 1), "after clearing, moving object 7 leaves the view where it was: eye (12, 10, 5), target (6, 2, 1)");
  d8test::Check(!lock.Clear(), "clearing twice: the second reports false");
  // A new lock can be made after a clear.
  d8test::Check(lock.LockToActive(3) && *lock.Locked() == 3 && Near(lock.Follow(a, 3, Point3d(0, 0, 0), Point3d(0, 0, 1)).eye, 10, 10, 6), "locking again after a clear works (object 3 moves the view up by 1)");
  // Clearing the lock on object 3 does not stop another lock: lock 4, clear, lock 4 again each give the right state.
  d8test::Check(lock.Clear() && lock.LockToActive(4) && lock.Clear() && !lock.Locked() && SameCamera(lock.Follow(a, 4, Point3d(0, 0, 0), Point3d(1, 1, 1)), a), "lock, clear, lock, clear leaves no lock and a view that does not follow");
}

D8_EXTRA_TEST(Sq23UxZoomToSelectionWithAMargin) {
  // A perspective view with fov 60 (sin 30 = 1/2) looking along +y from (0, -10, 0).
  ViewCamera v;
  v.eye = Point3d(0, -10, 0);
  v.target = Point3d(0, 0, 0);
  v.up = Vector3d(0, 0, 1);
  v.fov_degrees = 60.0;
  const ViewCamera keep = v;
  // One box (0,0,0)-(2,2,2): centre (1, 1, 1), diagonal sqrt(12), radius sqrt(3). With margin 0.1 the distance is sqrt(3) x 1.1 / 0.5 = 2.2 sqrt(3); the eye is
  // behind the target on the old viewing line: (1, 1 - d, 1).
  const std::vector<Box3> one{{0, 0, 0, 2, 2, 2}};
  const double r1 = std::sqrt(3.0);
  const auto a = FrameSelection(v, one, 0.1);
  d8test::Check(a && Near(a->target, 1, 1, 1) && Near(a->eye, 1, 1 - 2.2 * r1, 1, 1e-12) && a->fov_degrees == 60.0, "one box with margin 0.1: target (1, 1, 1), eye (1, 1 - 2.2 sqrt 3, 1)");
  // The margin leaves a tenth of the radius free: the sphere of radius r (1 + 0.1) just fits the angle of view, r (1 + m) / d = sin(fov / 2).
  d8test::Check(a && std::fabs(r1 * 1.1 / Dist(a->eye, a->target) - 0.5) < 1e-12, "the enlarged sphere r (1 + 0.1) just fits: its radius over the distance is sin 30 degrees = 0.5");
  // Margin 0: d = r / 0.5 = 2 r. Margin 1: d = 4 r. Margin 0.5: d = 3 r.
  const auto m0 = FrameSelection(v, one, 0.0), m1 = FrameSelection(v, one, 1.0), m5 = FrameSelection(v, one, 0.5);
  d8test::Check(m0 && std::fabs(Dist(m0->eye, m0->target) - 2 * r1) < 1e-12 && m1 && std::fabs(Dist(m1->eye, m1->target) - 4 * r1) < 1e-12 && m5 && std::fabs(Dist(m5->eye, m5->target) - 3 * r1) < 1e-12, "margin 0, 0.5 and 1 give the distances 2 r, 3 r and 4 r");
  // Two boxes: (0,0,0)-(1,1,1) and (4,0,0)-(5,3,1): union (0,0,0)-(5,3,1), centre (2.5, 1.5, 0.5), diagonal sqrt(25 + 9 + 1) = sqrt 35, r = sqrt(35) / 2.
  const std::vector<Box3> two{{0, 0, 0, 1, 1, 1}, {4, 0, 0, 5, 3, 1}};
  const double r2 = std::sqrt(35.0) / 2.0;
  const auto b = FrameSelection(v, two, 0.2);
  d8test::Check(b && Near(b->target, 2.5, 1.5, 0.5) && std::fabs(Dist(b->eye, b->target) - r2 * 1.2 / 0.5) < 1e-12, "two boxes: target (2.5, 1.5, 0.5), distance 2.4 r with r = sqrt(35) / 2");
  // The viewing direction is kept: a view along (0.6, 0.8, 0) from the target puts the eye at target + d (0.6, 0.8, 0).
  ViewCamera w = v;
  w.eye = Point3d(3, 4, 0);   // 5 from the target, along (0.6, 0.8, 0)
  const auto c = FrameSelection(w, one, 0.1);
  const double d = 2.2 * r1;
  d8test::Check(c && Near(c->eye, 1 + 0.6 * d, 1 + 0.8 * d, 1, 1e-12), "the eye stays on the old line of sight: (1 + 0.6 d, 1 + 0.8 d, 1)");
  // A larger margin is farther.
  const auto m2 = FrameSelection(v, one, 0.2);
  d8test::Check(a && m2 && Dist(m2->eye, m2->target) > Dist(a->eye, a->target), "margin 0.2 is farther away than margin 0.1");
  // Orthographic: the eye keeps its distance 10 (to the new target) and the half height is r (1 + margin).
  ViewCamera o = Ortho();
  o.ortho_half_height = 1.0;
  const auto ob = FrameSelection(o, one, 0.1);
  d8test::Check(ob && ob->orthographic && std::fabs(ob->ortho_half_height - r1 * 1.1) < 1e-12 && Near(ob->target, 1, 1, 1) && Near(ob->eye, 1, 1 - 10, 1, 1e-12), "orthographic: half height sqrt(3) x 1.1, the eye stays 10 from the new target");
  d8test::Check(SameCamera(v, keep), "the camera that was passed in is not changed");
  // An orthographic camera whose half height is infinite, NaN, 0 or negative is not valid: refused (the finite one above is fine).
  ViewCamera oi = o, on = o, oz = o, om = o;
  oi.ortho_half_height = INFINITY;
  on.ortho_half_height = std::nan("");
  oz.ortho_half_height = 0.0;
  om.ortho_half_height = -1.0;
  d8test::Check(!FrameSelection(oi, one, 0.1) && !FrameSelection(on, one, 0.1) && !FrameSelection(oz, one, 0.1) && !FrameSelection(om, one, 0.1), "an orthographic camera with an infinite, NaN, zero or negative half height is refused");
  // Refusals: no boxes, a box with min above max (any axis), a box of no size, a number that is not finite, a margin outside 0..1 or not a number, a bad camera.
  const std::vector<Box3> none, inverted{{0, 0, 0, 2, 2, -2}}, inverted_x{{3, 0, 0, 2, 2, 2}}, point{{1, 1, 1, 1, 1, 1}}, nan_box{{0, 0, 0, std::nan(""), 2, 2}}, inf_box{{0, 0, 0, 2, INFINITY, 2}};
  d8test::Check(!FrameSelection(v, none, 0.1) && !FrameSelection(v, inverted, 0.1) && !FrameSelection(v, inverted_x, 0.1) && !FrameSelection(v, point, 0.1) && !FrameSelection(v, nan_box, 0.1) && !FrameSelection(v, inf_box, 0.1), "no boxes, inverted boxes, a box of no size and non-finite boxes are refused");
  d8test::Check(!FrameSelection(v, one, -0.001) && !FrameSelection(v, one, 1.001) && !FrameSelection(v, one, std::nan("")) && !FrameSelection(v, one, INFINITY), "a margin below 0, above 1, NaN or infinite is refused");
  ViewCamera bad = v;
  bad.fov_degrees = 0.0;
  d8test::Check(!FrameSelection(bad, one, 0.1), "an invalid camera is refused");
  ViewCamera tall = v;
  tall.up = Vector3d(0, 0, 3);
  ViewCamera down = tall;
  down.eye = Point3d(0, 0, 9);
  ViewCamera close = v;
  close.eye = Point3d(0, -0.5, 0);
  const auto fc = FrameSelection(close, one, 0.1);
  d8test::Check(FrameSelection(tall, one, 0.1) && !FrameSelection(down, one, 0.1) && fc && Near(fc->eye, 1, 1 - 2.2 * r1, 1, 1e-12), "a tall up direction is fine on a slanted view and refused on a view straight above the target; a view 0.5 from its old target is framed like any other");
  // A box away from the origin with different extents on the three axes: (1, 2, 3)-(4, 6, 8) has sides 3, 4, 5, diagonal sqrt(50), radius sqrt(50) / 2, centre (2.5, 4, 5.5).
  // The view looks from (4, 5, 1) at (1, 1, 1): the eye is (3, 4, 0) from its target, direction (0.6, 0.8, 0), and moves to centre + d (0.6, 0.8, 0) with d = 2 r (1 + 0.5).
  ViewCamera off = v;
  off.eye = Point3d(4, 5, 1);
  off.target = Point3d(1, 1, 1);
  const std::vector<Box3> shifted{{1, 2, 3, 4, 6, 8}};
  const double r3 = std::sqrt(50.0) / 2.0, d3 = 2.0 * r3 * 1.5;
  const auto sh = FrameSelection(off, shifted, 0.5);
  d8test::Check(sh && Near(sh->target, 2.5, 4, 5.5) && Near(sh->eye, 2.5 + 0.6 * d3, 4 + 0.8 * d3, 5.5, 1e-12), "a box (1, 2, 3)-(4, 6, 8) seen from (4, 5, 1) at (1, 1, 1): target (2.5, 4, 5.5), eye on the old line of sight at 3 r");
  // The field of view must be inside 0 to 180 degrees (exclusive); 179 is fine. The eye must not be on the target even away from the origin.
  ViewCamera wide = v, flat_fov = v, huge_fov = v, same_pt = v;
  wide.fov_degrees = 179.0;
  flat_fov.fov_degrees = 180.0;
  huge_fov.fov_degrees = 200.0;
  same_pt.eye = Point3d(1, 1, 1);
  same_pt.target = Point3d(1, 1, 1);
  d8test::Check(FrameSelection(wide, one, 0.1) && !FrameSelection(flat_fov, one, 0.1) && !FrameSelection(huge_fov, one, 0.1) && !FrameSelection(same_pt, one, 0.1), "a field of view of 179 degrees is accepted, 180 and 200 are refused, an eye on its target away from the origin is refused");
  // A flat box (zero thickness) still has a radius.
  const std::vector<Box3> flat{{0, 0, 0, 4, 3, 0}};
  const auto fl = FrameSelection(v, flat, 0.0);
  d8test::Check(fl && Near(fl->target, 2, 1.5, 0) && std::fabs(Dist(fl->eye, fl->target) - 5.0) < 1e-12, "a flat 4 x 3 box has diagonal 5, radius 2.5, distance 5 at margin 0");
}
