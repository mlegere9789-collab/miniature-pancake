// SQ12 ux squad: which snaps are active (ux_snap_settings.h) for D8-SKETCHUP-REQ-0026 (disable snapping or enable only chosen snap types, with a
// toggle and a per-tool setting).
//
// Oracles. The scene is two lines: L1 (0,0,0)-(10,0,0) and L2 (5,-5,0)-(5,5,0), crossing at (5, 0, 0), plus one point object. Every expected hit is worked
// out by hand from that geometry in the comments; for the 100 trials the expected nearest point on the two lines is computed here with a plain
// point-to-segment projection (not by any snap function). The tolerance of the row: applying the toggle takes under 50 ms and the cursor lands on no
// disabled snap in 100 of 100 trials; the setting persists per tool (saved and read back).
#include <chrono>
#include <cstdio>
#include <cmath>
#include <string>
#include <vector>

#include "opennurbs.h"
#include "dino8/kernel/ux_snap_settings.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace dino8::kernel::ux;

NurbsCurve Line(Point3d a, Point3d b) { return NurbsCurve::FromControlPoints({a, b}, 1); }

SnapScene Scene() {
  SnapScene s;
  s.curves = {Line(Point3d(0, 0, 0), Point3d(10, 0, 0)), Line(Point3d(5, -5, 0), Point3d(5, 5, 0))};
  s.points = {Point3d(20, 20, 0)};
  return s;
}

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

// Distance from p to the segment a-b by projection (reference for the Near snap).
double SegDist(double px, double py, double ax, double ay, double bx, double by) {
  const double dx = bx - ax, dy = by - ay;
  double t = ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy);
  t = t < 0 ? 0 : t > 1 ? 1 : t;
  const double qx = ax + t * dx - px, qy = ay + t * dy - py;
  return std::sqrt(qx * qx + qy * qy);
}

struct Lcg {
  unsigned long long s;
  double Next() { s = s * 6364136223846793005ULL + 1442695040888963407ULL; return static_cast<double>((s >> 11) & ((1ULL << 53) - 1)) / static_cast<double>(1ULL << 53); }
};

}  // namespace

D8_EXTRA_TEST(Sq12UxSnapSettingsToggleAndKinds) {
  SnapSettings s;
  d8test::Check(s.Enabled() && s.ActiveKinds("any").size() == 12, "by default snapping is on and all twelve kinds are active for every tool");
  const SnapKind order[] = {SnapKind::Point, SnapKind::Vertex, SnapKind::End, SnapKind::Knot, SnapKind::Near, SnapKind::Center, SnapKind::Between, SnapKind::Quadrant,
                            SnapKind::Mid, SnapKind::Perpendicular, SnapKind::Tangent, SnapKind::Intersection};
  const char* names[] = {"point", "vertex", "end", "knot", "near", "center", "between", "quadrant", "mid", "perpendicular", "tangent", "intersection"};
  bool nm = true;
  for (int i = 0; i < 12; ++i) nm = nm && std::string(SnapKindName(order[i])) == names[i] && s.ActiveKinds("t")[static_cast<size_t>(i)] == order[i];
  d8test::Check(nm, "the kinds are named point, vertex, end, knot, near, center, between, quadrant, mid, perpendicular, tangent, intersection and listed in that order");
  // The master toggle.
  s.SetEnabled(false);
  bool off = !s.Enabled() && s.ActiveKinds("t").empty();
  for (SnapKind k : order) off = off && !s.Active("t", k);
  d8test::Check(off, "with snapping off no kind is active");
  s.SetEnabled(true);
  d8test::Check(s.ActiveKinds("t").size() == 12, "switching it on again restores all twelve");
  // One kind off in the default set.
  s.SetKind(SnapKind::End, false);
  d8test::Check(!s.Active("t", SnapKind::End) && !s.KindOn(SnapKind::End) && s.Active("t", SnapKind::Mid) && s.ActiveKinds("t").size() == 11, "switching End off leaves the other eleven");
  s.SetKind(SnapKind::Mid, false);
  d8test::Check(s.ActiveKinds("t").size() == 10 && !s.Active("other", SnapKind::Mid), "switching Mid off as well: ten, for every tool without its own set");
  s.SetKind(SnapKind::End, true);
  d8test::Check(s.Active("t", SnapKind::End) && !s.Active("t", SnapKind::Mid), "End can be switched on again");
  s.SetEnabled(false);
  s.SetKind(SnapKind::Mid, true);
  d8test::Check(s.ActiveKinds("t").empty(), "kinds changed while snapping is off stay off for use");
  s.SetEnabled(true);
  d8test::Check(s.Active("t", SnapKind::Mid) && s.ActiveKinds("t").size() == 12, "and are in force when it is on again");
  // Per tool.
  SnapSettings p;
  d8test::Check(p.SetToolKinds("move", {SnapKind::Point, SnapKind::End}) && p.HasToolSet("move") && !p.HasToolSet("line"), "move gets its own set");
  d8test::Check(p.Active("move", SnapKind::Point) && p.Active("move", SnapKind::End) && !p.Active("move", SnapKind::Mid) && p.ActiveKinds("move").size() == 2, "it holds exactly point and end");
  d8test::Check(p.Active("line", SnapKind::Mid) && p.ActiveKinds("line").size() == 12, "another tool still uses the default set");
  p.SetKind(SnapKind::Point, false);
  d8test::Check(p.Active("move", SnapKind::Point) && !p.Active("line", SnapKind::Point), "the default set does not change a tool that has its own set");
  p.SetEnabled(false);
  d8test::Check(p.ActiveKinds("move").empty() && p.ActiveKinds("line").empty(), "the master switch turns off tools with their own set as well");
  p.SetEnabled(true);
  d8test::Check(p.SetToolKinds("pan", {}) && p.ActiveKinds("pan").empty() && p.HasToolSet("pan"), "an empty own set switches every snap off for that tool only");
  d8test::Check(p.SetToolKinds("move", {SnapKind::Near, SnapKind::Near}) && p.ActiveKinds("move") == std::vector<SnapKind>({SnapKind::Near}), "a kind listed twice counts once; a new set replaces the old");
  d8test::Check(p.ClearTool("move") && !p.HasToolSet("move") && p.Active("move", SnapKind::End) && !p.Active("move", SnapKind::Point) && !p.ClearTool("move"), "clearing a tool's set returns it to the default set; clearing again reports false");
  d8test::Check(!p.SetToolKinds("", {}) && !p.SetToolKinds("a=b", {}) && !p.SetToolKinds("a,b", {}) && !p.SetToolKinds("a\nb", {}) && !p.SetToolKinds("a\rb", {}), "a tool name that is empty or has = , or a line break is refused");
}

D8_EXTRA_TEST(Sq12UxSnapSettingsPersistPerTool) {
  SnapSettings s;
  d8test::Check(s.ToText() == "snap.enabled=1\nsnap.kinds=point,vertex,end,knot,near,center,between,quadrant,mid,perpendicular,tangent,intersection\n", "the default settings as text");
  s.SetEnabled(false);
  s.SetKind(SnapKind::Near, false);
  s.SetKind(SnapKind::Center, false);
  s.SetToolKinds("move", {SnapKind::End, SnapKind::Point});
  s.SetToolKinds("arc", {});
  const std::string text = s.ToText();
  d8test::Check(text == "snap.enabled=0\nsnap.kinds=point,vertex,end,knot,between,quadrant,mid,perpendicular,tangent,intersection\nsnap.tool.arc=\nsnap.tool.move=point,end\n",
                "the switch, the default set, then the own sets sorted by tool name with their kinds in kind order");
  SnapSettings back;
  back.SetKind(SnapKind::Tangent, false);
  d8test::Check(SnapSettings::FromText(text, back), "the text reads back");
  d8test::Check(!back.Enabled() && !back.KindOn(SnapKind::Near) && !back.KindOn(SnapKind::Center) && back.KindOn(SnapKind::Tangent) && back.ToText() == text, "with the same switch, default set (Tangent is back on) and tool sets");
  back.SetEnabled(true);
  d8test::Check(back.Active("move", SnapKind::End) && back.Active("move", SnapKind::Point) && !back.Active("move", SnapKind::Mid) && back.ActiveKinds("arc").empty() && back.Active("line", SnapKind::Mid) && !back.Active("line", SnapKind::Near),
                "and behaves the same: move has end and point, arc has none, other tools use the default set without near and center");
  // Refusals leave the target alone.
  SnapSettings keep;
  keep.SetEnabled(false);
  auto refuses = [&keep](const std::string& t) {
    SnapSettings x = keep;
    return !SnapSettings::FromText(t, x) && !x.Enabled();
  };
  const std::string k = "snap.kinds=point,end\n";
  d8test::Check(refuses(""), "empty text is refused");
  d8test::Check(refuses(k) && refuses("snap.enabled=1\n"), "a missing enabled line or a missing kinds line is refused");
  d8test::Check(refuses("snap.enabled=1\nsnap.enabled=0\n" + k) && refuses("snap.enabled=1\n" + k + k), "a repeated enabled or kinds line is refused");
  d8test::Check(refuses("snap.enabled=2\n" + k) && refuses("snap.enabled=\n" + k) && refuses("snap.enabled=yes\n" + k), "an enabled value other than 0 or 1 is refused");
  d8test::Check(refuses("snap.enabled=1\nsnap.kinds=point,ends\n") && refuses("snap.enabled=1\nsnap.kinds=point,point\n") && refuses("snap.enabled=1\nsnap.kinds=point,\n") && refuses("snap.enabled=1\nsnap.kinds=,point\n") && refuses("snap.enabled=1\nsnap.kinds=Point\n"),
                "an unknown kind, a repeated kind, an empty item or a wrong letter case in a list is refused");
  d8test::Check(refuses("snap.enabled=1\n" + k + "snap.tool.a=point\nsnap.tool.a=end\n") && refuses("snap.enabled=1\n" + k + "snap.tool.=point\n") && refuses("snap.enabled=1\n" + k + "snap.tool.a=bogus\n"), "a repeated tool, an empty tool name or an unknown kind in a tool set is refused");
  d8test::Check(refuses("snap.enabled=1\n" + k + "other=1\n") && refuses("snap.enabled=1\n" + k + "garbage\n"), "an unknown or malformed line is refused");
  SnapSettings ok;
  d8test::Check(SnapSettings::FromText("snap.enabled=1\nsnap.kinds=\n", ok) && ok.ActiveKinds("t").empty() && ok.Enabled(), "an empty default set is valid: every snap off");
  SnapSettings gaps;
  d8test::Check(SnapSettings::FromText("\nsnap.enabled=0\n\nsnap.kinds=point,end\n\nsnap.tool.a=mid\n\n", gaps) && !gaps.Enabled() && gaps.KindOn(SnapKind::Point) && gaps.KindOn(SnapKind::End) && !gaps.KindOn(SnapKind::Mid) && gaps.HasToolSet("a"),
                "blank lines between and around the settings lines are ignored: all three settings after them are read");
}

D8_EXTRA_TEST(Sq12UxSnapSettingsCursorLandsOnNoDisabledSnap) {
  const SnapScene scene = Scene();
  SnapSettings s;
  // Cursor (3, 0.2, 0), radius 0.5: only the nearest-point snap reaches (3, 0, 0), 0.2 away (the ends are 3 and 7 away, the middle 2 away, the crossing 2).
  auto h = ResolveSnap(s, "line", scene, Point3d(3, 0.2, 0), 0.5);
  d8test::Check(h && h->kind == SnapKind::Near && Near(h->point.x, 3.0) && Near(h->point.y, 0.0) && Near(h->distance, 0.2), "with everything on the cursor at (3, 0.2) lands on the nearest point (3, 0, 0), 0.2 away");
  s.SetKind(SnapKind::Near, false);
  d8test::Check(!ResolveSnap(s, "line", scene, Point3d(3, 0.2, 0), 0.5), "with Near switched off the same cursor lands on nothing");
  s.SetKind(SnapKind::Near, true);
  s.SetEnabled(false);
  d8test::Check(!ResolveSnap(s, "line", scene, Point3d(3, 0.2, 0), 0.5) && !ResolveSnap(s, "line", scene, Point3d(0, 0, 0), 1.0), "with snapping switched off the cursor lands on nothing, even on an end point");
  s.SetEnabled(true);
  // Cursor (10.1, 0.1, 0): the end (10, 0, 0) is sqrt(0.02) = 0.1414 away; Near (10, 0, 0) the same; Knot the same. End, Knot and Near all give that point.
  h = ResolveSnap(s, "line", scene, Point3d(10.1, 0.1, 0), 0.5);
  d8test::Check(h && Near(h->point.x, 10.0) && Near(h->point.y, 0.0) && Near(h->distance, std::sqrt(0.02)), "near the end of L1 the hit is its end point (10, 0, 0)");
  s.SetKind(SnapKind::End, false);
  s.SetKind(SnapKind::Knot, false);
  h = ResolveSnap(s, "line", scene, Point3d(10.1, 0.1, 0), 0.5);
  d8test::Check(h && h->kind == SnapKind::Near && Near(h->point.x, 10.0), "with End and Knot off the nearest-point snap still reaches (10, 0, 0)");
  s.SetKind(SnapKind::Near, false);
  d8test::Check(!ResolveSnap(s, "line", scene, Point3d(10.1, 0.1, 0), 0.5), "with End, Knot and Near off nothing is hit there");
  // Only Point enabled: the point object at (20, 20, 0) only.
  SnapSettings only;
  only.SetToolKinds("pick", {SnapKind::Point});
  h = ResolveSnap(only, "pick", scene, Point3d(20.1, 20, 0), 0.5);
  d8test::Check(h && h->kind == SnapKind::Point && Near(h->point.x, 20.0) && Near(h->point.y, 20.0), "a tool that enables only Point hits the point object");
  d8test::Check(!ResolveSnap(only, "pick", scene, Point3d(10, 0.05, 0), 0.5) && ResolveSnap(only, "line", scene, Point3d(10, 0.05, 0), 0.5), "and not the end of L1, which another tool without that restriction does hit");
  // The crossing: cursor (5.1, 0.1): Near on L1 is (5.1, 0) 0.1 away and on L2 (5, 0.1) 0.1 away: Near wins at 0.1; without Near: Mid or Intersection at (5, 0, 0).
  // With everything on, cursor (5.3, 0.1): the nearest point of L1 is (5.3, 0, 0), 0.1 away; the crossing (5, 0, 0) is sqrt(0.09 + 0.01) = 0.316 away (as a midpoint
  // or an intersection) and L2's nearest point (5, 0.1, 0) is 0.3 away: the nearest of all, the nearest-point snap, wins.
  const SnapSettings everything;
  h = ResolveSnap(everything, "x", scene, Point3d(5.3, 0.1, 0), 0.5);
  d8test::Check(h && h->kind == SnapKind::Near && Near(h->distance, 0.1, 1e-9) && Near(h->point.x, 5.3, 1e-9) && Near(h->point.y, 0.0, 1e-9), "with all kinds on, of several snaps in reach the nearest wins: the nearest point (5.3, 0, 0) at 0.1, not the crossing 0.316 away");
  SnapSettings m;
  m.SetKind(SnapKind::Near, false);
  const auto hm = ResolveSnap(m, "x", scene, Point3d(5.1, 0.1, 0), 0.5);
  d8test::Check(hm && (hm->kind == SnapKind::Mid || hm->kind == SnapKind::Intersection) && Near(hm->point.x, 5.0, 1e-9) && Near(hm->point.y, 0.0, 1e-9) && Near(hm->distance, std::sqrt(0.02), 1e-9), "with Near off, the crossing (5, 0, 0) is hit as a midpoint or an intersection");
  m.SetKind(SnapKind::Mid, false);
  const auto hi = ResolveSnap(m, "x", scene, Point3d(5.1, 0.1, 0), 0.5);
  d8test::Check(hi && hi->kind == SnapKind::Intersection && Near(hi->point.x, 5.0, 1e-9), "with Mid off too it is the intersection");
  m.SetKind(SnapKind::Intersection, false);
  d8test::Check(!ResolveSnap(m, "x", scene, Point3d(5.1, 0.1, 0), 0.5), "with Intersection off as well (and Near, Mid) nothing is left near the crossing");
  m.SetKind(SnapKind::Mid, true);
  const auto hm2 = ResolveSnap(m, "x", scene, Point3d(5.1, 0.1, 0), 0.5);
  d8test::Check(hm2 && hm2->kind == SnapKind::Mid, "with only Mid left there it is the midpoint");
  // Perpendicular needs a base point: none given, no hit; given, the foot of the perpendicular on L1 from (3, 4, 0) is (3, 0, 0).
  SnapSettings perp;
  perp.SetToolKinds("p", {SnapKind::Perpendicular});
  d8test::Check(!ResolveSnap(perp, "p", scene, Point3d(3, 0.1, 0), 0.5), "perpendicular without a base point finds nothing");
  h = ResolveSnap(perp, "p", scene, Point3d(3, 0.1, 0), 0.5, Point3d(3, 4, 0));
  d8test::Check(h && h->kind == SnapKind::Perpendicular && Near(h->point.x, 3.0) && Near(h->point.y, 0.0), "from the base (3, 4, 0) the perpendicular foot on L1 is (3, 0, 0)");
}

D8_EXTRA_TEST(Sq12UxSnapSettingsHundredTrials) {
  const SnapScene scene = Scene();
  Lcg rng{777};
  // The disabled set: End, Knot, Mid, Intersection (the tool snaps only to the nearest point on the lines and to points).
  SnapSettings s;
  s.SetKind(SnapKind::End, false);
  s.SetKind(SnapKind::Knot, false);
  s.SetKind(SnapKind::Mid, false);
  s.SetKind(SnapKind::Intersection, false);
  SnapSettings all;
  int disabled_hits_when_all_on = 0, hits = 0, bad_kind = 0, bad_point = 0;
  double slowest_ms = 0.0;
  for (int t = 0; t < 100; ++t) {
    const double cx = rng.Next() * 14.0 - 2.0, cy = rng.Next() * 12.0 - 6.0;
    const Point3d cur(cx, cy, 0);
    // The toggle: switch the four kinds off for this trial (and on for the all-on run) and time it.
    const auto t0 = std::chrono::steady_clock::now();
    SnapSettings trial;
    trial.SetKind(SnapKind::End, false);
    trial.SetKind(SnapKind::Knot, false);
    trial.SetKind(SnapKind::Mid, false);
    trial.SetKind(SnapKind::Intersection, false);
    const auto h = ResolveSnap(trial, "tool", scene, cur, 0.8);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    slowest_ms = std::fmax(slowest_ms, ms);
    if (h) {
      ++hits;
      if (h->kind == SnapKind::End || h->kind == SnapKind::Knot || h->kind == SnapKind::Mid || h->kind == SnapKind::Intersection) ++bad_kind;
      // The only remaining snap is Near: the hit must be the nearest point of the two segments, at the distance a plain projection gives.
      const double d1 = SegDist(cx, cy, 0, 0, 10, 0), d2 = SegDist(cx, cy, 5, -5, 5, 5);
      if (!(h->kind == SnapKind::Near && Near(h->distance, std::fmin(d1, d2), 1e-9))) ++bad_point;
    } else {
      // No hit must mean both lines are farther than the radius.
      if (std::fmin(SegDist(cx, cy, 0, 0, 10, 0), SegDist(cx, cy, 5, -5, 5, 5)) <= 0.8) ++bad_point;
    }
    const auto g = ResolveSnap(all, "tool", scene, cur, 0.8);
    if (g && (g->kind == SnapKind::End || g->kind == SnapKind::Mid || g->kind == SnapKind::Intersection || g->kind == SnapKind::Knot)) ++disabled_hits_when_all_on;
  }
  d8test::Check(bad_kind == 0, "in 100 of 100 trials the cursor lands on no disabled snap (End, Knot, Mid, Intersection)");
  d8test::Check(bad_point == 0, "and every hit is the nearest point of the lines at the distance of a plain projection (a miss means both lines are out of reach)");
  d8test::Check(hits >= 10 && hits <= 60, "some trials hit and some do not, so both branches were checked");
  d8test::Check(slowest_ms < 50.0, "applying the setting and resolving the snap took under 50 ms in every trial");
  d8test::Check(disabled_hits_when_all_on > 0, "with all kinds on, some trial does land on one of those four snaps (the negative control: the switch matters)");
  // Master toggle in the same 100 trials: nothing at all with snapping off.
  SnapSettings off;
  off.SetEnabled(false);
  Lcg r2{778};
  int any = 0;
  for (int t = 0; t < 100; ++t) any += ResolveSnap(off, "tool", scene, Point3d(r2.Next() * 14 - 2, r2.Next() * 12 - 6, 0), 3.0).has_value();
  d8test::Check(any == 0, "with snapping off no trial lands on anything even with a radius of 3");
  // Per tool: two tools with different sets in the same scene.
  SnapSettings two;
  two.SetToolKinds("line", {SnapKind::End});
  two.SetToolKinds("move", {SnapKind::Near});
  int line_wrong = 0, move_wrong = 0;
  Lcg r3{779};
  for (int t = 0; t < 100; ++t) {
    const Point3d cur(r3.Next() * 14 - 2, r3.Next() * 12 - 6, 0);
    const auto a = ResolveSnap(two, "line", scene, cur, 1.0);
    const auto b = ResolveSnap(two, "move", scene, cur, 1.0);
    if (a && a->kind != SnapKind::End) ++line_wrong;
    if (b && b->kind != SnapKind::Near) ++move_wrong;
  }
  d8test::Check(line_wrong == 0 && move_wrong == 0, "100 trials with two tools: the line tool only ever lands on End, the move tool only on Near");
  SnapSettings reread;
  d8test::Check(SnapSettings::FromText(two.ToText(), reread), "saved and read back");
  int diff = 0;
  Lcg r4{779};
  for (int t = 0; t < 100; ++t) {
    const Point3d cur(r4.Next() * 14 - 2, r4.Next() * 12 - 6, 0);
    const auto a = ResolveSnap(two, "line", scene, cur, 1.0), b = ResolveSnap(reread, "line", scene, cur, 1.0);
    const auto c = ResolveSnap(two, "move", scene, cur, 1.0), d = ResolveSnap(reread, "move", scene, cur, 1.0);
    diff += (a.has_value() != b.has_value()) || (c.has_value() != d.has_value()) || (a && b && a->kind != b->kind) || (c && d && c->kind != d->kind);
  }
  d8test::Check(diff == 0, "and the re-read settings give the same answers for both tools in 100 trials: the setting persists per tool");
}
