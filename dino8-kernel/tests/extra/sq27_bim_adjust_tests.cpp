// SQ27 bim: tests of include/dino8/kernel/sq27_bim_adjust.h for the Register row D8-ARCHICAD-STRUCT-0018 (ordered adjustment rules connecting analytical members).
// Expected values are plane and space geometry on small binary-exact coordinates, worked out by hand next to each check.
#include <cmath>
#include <cstddef>
#include <vector>

#include "dino8/kernel/sq27_bim_adjust.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq27;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool At(const AV& p, double x, double y, double z, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }
const AxisMember kColumn{{5, 0, -1}, {5, 0, 3}};   // a vertical column axis at x = 5, y = 0

// D8-ARCHICAD-STRUCT-0018: "Apply ordered adjustment rules (offset, stretch, cutback, snap) with maximum distances between two member groups to connect analytical members into
// a continuous model without altering the physical model."
// Clauses: (1) stretch moves the end forward along its own axis to the target axis if the extension is within the maximum (inclusive); (2) cutback moves it back along the axis to the
// target crossing inside the member; (3) snap moves only the end to the closest point of the target; (4) offset shifts the whole member by the vector to the closest point; (5) rules
// are tried in order, the first usable one wins, the nearest target wins, an end already on a target is left alone; (6) a gap above the maximum stays unconnected; (7) the input members
// are not changed; (8) refusals.
// Hand values: beam (0,0,0)-(4.75,0,0) and the column at x = 5: the gap is 0.25 along the axis. A beam (0,0,-3)-(3,0,0) ends 2 away from the column axis (closest point (5,0,0)),
// its axis meets the column at (5,0,2) after 2 sqrt 2 = 2.8284 of extension.
D8_EXTRA_TEST(Sq27BimAdjustmentRulesConnectMembers) {
  const std::vector<AxisMember> targets = {kColumn};
  const std::vector<AxisMember> beam = {{{0, 0, 0}, {4.75, 0, 0}}};
  const AdjustResult st = AdjustMembers(beam, targets, {{AdjustKind::Stretch, 0.25}});
  d8test::Check(st.ok && st.adjusted.size() == 1 && At(st.adjusted[0].b, 5, 0, 0) && At(st.adjusted[0].a, 0, 0, 0) && st.ends[0][1].connected && st.ends[0][1].rule == 0 && st.ends[0][1].target == 0 && Near(st.ends[0][1].distance, 0.25) && !st.ends[0][0].connected && st.connected_ends == 1,
                "stretch with a maximum of 0.25: the beam end 0.25 short of the column moves to (5,0,0) (the limit is inclusive); the far end finds nothing");
  const AdjustResult no = AdjustMembers(beam, targets, {{AdjustKind::Stretch, 0.2499}});
  d8test::Check(no.ok && At(no.adjusted[0].b, 4.75, 0, 0) && !no.ends[0][1].connected && no.ends[0][1].rule == -1 && no.ends[0][1].target == -1 && no.connected_ends == 0, "a maximum of 0.2499 leaves the 0.25 gap open: the end stays at 4.75 and is not connected");
  const AdjustResult over = AdjustMembers({{{0, 0, 0}, {5.25, 0, 0}}}, targets, {{AdjustKind::Cutback, 0.25}});
  d8test::Check(over.ok && At(over.adjusted[0].b, 5, 0, 0) && over.ends[0][1].connected && Near(over.ends[0][1].distance, 0.25) && AdjustMembers({{{0, 0, 0}, {5.25, 0, 0}}}, targets, {{AdjustKind::Cutback, 0.2499}}).connected_ends == 0 && AdjustMembers({{{0, 0, 0}, {5.25, 0, 0}}}, targets, {{AdjustKind::Stretch, 5.0}}).connected_ends == 0,
                "cutback: a beam running 0.25 past the column is cut back to (5,0,0) within 0.25 but not within 0.2499; stretch does not apply to an overshoot");
  d8test::Check(AdjustMembers(beam, targets, {{AdjustKind::Cutback, 5.0}}).connected_ends == 0, "cutback does not apply to a beam that stops short of the column");
  // cutback must stay inside the member: a 1 m beam from (0,0,0) to (1,0,0) with a target crossing at x = 0.5: end a is cut back to 0.5, then the 0.5 m member cannot be cut back by its whole length at end b
  const std::vector<AxisMember> mid = {{{0.5, -1, 0}, {0.5, 1, 0}}};
  const AdjustResult cb = AdjustMembers({{{0, 0, 0}, {1, 0, 0}}}, mid, {{AdjustKind::Cutback, 0.5}});
  d8test::Check(cb.ok && cb.ends[0][0].connected && At(cb.adjusted[0].a, 0.5, 0, 0) && Near(cb.ends[0][0].distance, 0.5) && !cb.ends[0][1].connected && At(cb.adjusted[0].b, 1, 0, 0) && cb.ends[0][1].rule == -1 && cb.connected_ends == 1,
                "a target crossing the middle: end a is cut back to x = 0.5; end b would then have to be cut back by the whole remaining length 0.5, which is not allowed (the movement must be less than the member length)");
  const AdjustResult snap = AdjustMembers({{{0, 0.1, 0.2}, {4.875, 0.125, 0.25}}}, targets, {{AdjustKind::Snap, 0.25}});
  // end b = (4.875, 0.125, 0.25): closest point of the column axis (5,0,0.25), distance sqrt(0.125^2 + 0.125^2) = 0.17678
  d8test::Check(snap.ok && At(snap.adjusted[0].b, 5, 0, 0.25) && At(snap.adjusted[0].a, 0, 0.1, 0.2) && snap.ends[0][1].connected && Near(snap.ends[0][1].distance, std::sqrt(2.0) * 0.125) && !snap.ends[0][0].connected,
                "snap: end b (4.875, 0.125, 0.25) moves to (5, 0, 0.25), 0.1768 away; end a does not move");
  d8test::Check(AdjustMembers({{{0, 0.1, 0.2}, {4.875, 0.125, 0.25}}}, targets, {{AdjustKind::Snap, 0.17}}).connected_ends == 0 && AdjustMembers({{{0, 0.1, 0.2}, {4.875, 0.125, 0.25}}}, targets, {{AdjustKind::Snap, 0.1768}}).connected_ends == 1,
                "snap within 0.1768 connects, within 0.17 does not");
  const AdjustResult off = AdjustMembers({{{0, 0.25, 0}, {5, 0.25, 0}}}, targets, {{AdjustKind::Offset, 0.25}});
  d8test::Check(off.ok && At(off.adjusted[0].a, 0, 0, 0) && At(off.adjusted[0].b, 5, 0, 0) && off.ends[0][1].connected && off.ends[0][1].rule == 0 && Near(off.ends[0][1].distance, 0.25) && !off.ends[0][0].connected && off.connected_ends == 1,
                "offset: the whole beam (0,0.25,0)-(5,0.25,0) shifts by (0,-0.25,0) to lie on the column's y; end a, now at (0,0,0), has nothing near it");
  d8test::Check(AdjustMembers({{{0, 0.25, 0}, {5, 0.25, 0}}}, targets, {{AdjustKind::Offset, 0.24}}).connected_ends == 0, "offset within 0.24 does not reach");
  // ordered rules on the inclined beam
  const std::vector<AxisMember> inc = {{{0, 0, -3}, {3, 0, 0}}};
  const AdjustResult r1 = AdjustMembers(inc, targets, {{AdjustKind::Snap, 2.5}, {AdjustKind::Stretch, 3.0}});
  const AdjustResult r2 = AdjustMembers(inc, targets, {{AdjustKind::Stretch, 3.0}, {AdjustKind::Snap, 2.5}});
  d8test::Check(r1.ok && At(r1.adjusted[0].b, 5, 0, 0) && r1.ends[0][1].rule == 0 && Near(r1.ends[0][1].distance, 2.0) && r2.ok && At(r2.adjusted[0].b, 5, 0, 2) && r2.ends[0][1].rule == 0 && Near(r2.ends[0][1].distance, 2.0 * std::sqrt(2.0)),
                "rule order: snap first puts the end at (5,0,0) (2 away), stretch first puts it at (5,0,2) (2.828 along the axis)");
  const AdjustResult r3 = AdjustMembers(inc, targets, {{AdjustKind::Stretch, 2.5}, {AdjustKind::Snap, 2.5}});
  d8test::Check(r3.ok && At(r3.adjusted[0].b, 5, 0, 0) && r3.ends[0][1].rule == 1 && AdjustMembers(inc, targets, {{AdjustKind::Stretch, 2.5}}).connected_ends == 0, "a stretch limited to 2.5 cannot reach (2.83 needed): the next rule, snap, is used (rule index 1)");
  // several targets: the nearest wins, a tie goes to the lower index
  const std::vector<AxisMember> two = {{{5, 0, -1}, {5, 0, 3}}, {{4.875, 0, -1}, {4.875, 0, 3}}, {{4.875, 0, -2}, {4.875, 0, 4}}};
  const AdjustResult n1 = AdjustMembers({{{0, 0, 0}, {4.75, 0, 0}}}, two, {{AdjustKind::Stretch, 1.0}});
  d8test::Check(n1.ok && At(n1.adjusted[0].b, 4.875, 0, 0) && n1.ends[0][1].target == 1 && Near(n1.ends[0][1].distance, 0.125), "two or three targets ahead: the nearest (x = 4.875, distance 0.125) wins and a tie between targets 1 and 2 goes to the lower index 1");
  const AdjustResult n2 = AdjustMembers({{{0, 0, 0}, {4.75, 0, 0}}}, {two[2], two[1], two[0]}, {{AdjustKind::Stretch, 1.0}});
  d8test::Check(n2.ok && n2.ends[0][1].target == 0, "the tie is decided by index: with the order reversed the first of the equal targets (index 0) is chosen");
  // already connected, parallel, ends on both sides
  const AdjustResult on = AdjustMembers({{{0, 0, 0}, {5, 0, 0}}}, targets, {{AdjustKind::Offset, 1.0}});
  d8test::Check(on.ok && At(on.adjusted[0].b, 5, 0, 0) && on.ends[0][1].connected && on.ends[0][1].rule == -1 && on.ends[0][1].target == 0 && Near(on.ends[0][1].distance, 0.0) && on.connected_ends == 1, "an end already on the column is connected, left alone and uses no rule even with an offset rule available");
  const AdjustResult nearon = AdjustMembers({{{0, 0, 0}, {5 - 1e-10, 0, 0}}}, targets, {{AdjustKind::Offset, 1.0}});
  d8test::Check(nearon.ends[0][1].rule == -1 && nearon.ends[0][1].connected && At(nearon.adjusted[0].b, 5 - 1e-10, 0, 0, 1e-15), "an end 1e-10 from the column counts as connected (tolerance 1e-9)");
  const AdjustResult par = AdjustMembers({{{5, 0, 3.5}, {5, 0, 6}}}, targets, {{AdjustKind::Stretch, 5.0}, {AdjustKind::Cutback, 5.0}});
  d8test::Check(par.ok && !par.ends[0][0].connected && !par.ends[0][1].connected && At(par.adjusted[0].a, 5, 0, 3.5) && AdjustMembers({{{5, 0, 3.5}, {5, 0, 6}}}, targets, {{AdjustKind::Snap, 0.5}}).ends[0][0].connected, "a member collinear with the column (above it) cannot be stretched or cut back to it, but its lower end snaps 0.5 down to (5,0,3)");
  // the target is a segment, not an infinite line: a beam above or below the column's ends, or missing it by a small margin, does not connect
  d8test::Check(AdjustMembers({{{0, 0, 5}, {4.75, 0, 5}}}, targets, {{AdjustKind::Stretch, 1.0}}).connected_ends == 0 && AdjustMembers({{{0, 0, -4}, {4.75, 0, -4}}}, targets, {{AdjustKind::Stretch, 1.0}}).connected_ends == 0 && AdjustMembers({{{0, 0, 3}, {4.75, 0, 3}}}, targets, {{AdjustKind::Stretch, 1.0}}).connected_ends == 1 &&
                    AdjustMembers({{{0, 0, -1}, {4.75, 0, -1}}}, targets, {{AdjustKind::Stretch, 1.0}}).connected_ends == 1 && AdjustMembers({{{0, 0.0005, 0}, {4.75, 0.0005, 0}}}, targets, {{AdjustKind::Stretch, 1.0}}).connected_ends == 0 && AdjustMembers({{{0, 0, 5}, {4.75, 0, 5}}}, targets, {{AdjustKind::Snap, 2.02}}).connected_ends == 1 && AdjustMembers({{{0, 0, 5}, {4.75, 0, 5}}}, targets, {{AdjustKind::Snap, 2.01}}).connected_ends == 0,
                "stretch reaches the column only where the column is: a beam 2 above its top end or 3 below its foot does not connect, one at the end points (z = 3 and -1) does; a lateral miss of 0.0005 does not connect; snap finds the top end (5,0,3), 2.0156 away, with 2.02 but not with 2.01");
  const AdjustResult close = AdjustMembers({{{0, 0, 0}, {4.9995, 0, 0}}}, targets, {{AdjustKind::Snap, 1.0}});
  d8test::Check(close.ok && close.ends[0][1].rule == 0 && Near(close.ends[0][1].distance, 0.0005, 1e-12) && At(close.adjusted[0].b, 5, 0, 0), "an end 0.0005 from the column is not connected yet (tolerance 1e-9): the snap rule moves it onto the column");
  // both ends of one beam, between two columns
  const std::vector<AxisMember> cols = {{{0, 0, -1}, {0, 0, 3}}, {{5, 0, -1}, {5, 0, 3}}};
  const AdjustResult both = AdjustMembers({{{0.125, 0, 1}, {4.875, 0, 1}}}, cols, {{AdjustKind::Stretch, 0.125}});
  d8test::Check(both.ok && At(both.adjusted[0].a, 0, 0, 1) && At(both.adjusted[0].b, 5, 0, 1) && both.ends[0][0].target == 0 && both.ends[0][1].target == 1 && both.connected_ends == 2, "a beam 0.125 short at both ends is stretched at both ends onto the columns at x = 0 and 5");
  const std::vector<AxisMember> keep = {{{0.125, 0, 1}, {4.875, 0, 1}}};
  AdjustMembers(keep, cols, {{AdjustKind::Offset, 1.0}});
  d8test::Check(At(keep[0].a, 0.125, 0, 1) && At(keep[0].b, 4.875, 0, 1) && AdjustMembers(keep, cols, {}).ok && AdjustMembers(keep, cols, {}).connected_ends == 0 && At(AdjustMembers(keep, cols, {}).adjusted[0].b, 4.875, 0, 1), "the input members are unchanged after adjusting; no rules change nothing");
  d8test::Check(!AdjustMembers(beam, targets, {{AdjustKind::Snap, -0.1}}).ok && !AdjustMembers(beam, targets, {{AdjustKind::Snap, std::nan("")}}).ok && !AdjustMembers({{{1, 1, 1}, {1, 1, 1}}}, targets, {{AdjustKind::Snap, 1}}).ok && !AdjustMembers({{{0, 0, 0}, {std::nan(""), 0, 0}}}, targets, {{AdjustKind::Snap, 1}}).ok &&
                    !AdjustMembers(beam, {{{0, 0, 0}, {INFINITY, 0, 0}}}, {{AdjustKind::Snap, 1}}).ok && AdjustMembers(beam, {}, {{AdjustKind::Snap, 1}}).ok && AdjustMembers(beam, {}, {{AdjustKind::Snap, 1}}).connected_ends == 0 && AdjustMembers({}, targets, {{AdjustKind::Snap, 1}}).adjusted.empty() &&
                    AdjustMembers(beam, targets, {{AdjustKind::Snap, 0.0}}).ok,
                "refused: a negative or NaN maximum, a member of no length, a NaN or infinite coordinate; no targets or no members are fine, a maximum of 0 is fine");
  d8test::Check(AdjustMembers(beam, targets, {{AdjustKind::Snap, 0.0}}).connected_ends == 0 && AdjustMembers({{{0, 0, 0}, {5, 0, 0}}}, targets, {{AdjustKind::Snap, 0.0}}).connected_ends == 1, "a maximum of 0 moves nothing: only ends already on a target are connected");
  d8test::Check(!AdjustMembers(beam, targets, {{AdjustKind::Snap, -1.0}}).error.empty() && !AdjustMembers({{{1, 1, 1}, {1, 1, 1}}}, targets, {{AdjustKind::Snap, 1}}).error.empty() && !AdjustMembers(beam, {{{0, 0, 0}, {INFINITY, 0, 0}}}, {{AdjustKind::Snap, 1}}).error.empty() && AdjustMembers(beam, targets, {{AdjustKind::Snap, 1}}).error.empty() &&
                    AdjustMembers({{{1, 1, 1}, {1, 1, 1}}}, targets, {{AdjustKind::Snap, 1}}).adjusted.empty(),
                "adjustment refusals carry a message and no members");
}

}  // namespace
