// SQ12 ux squad: dialog key rules (ux_dialog.h, D8-RHINO-PAIN-0074), the benchmark regression gate (ux_perf.h, D8-GH-PAIN-0019) and the point snap
// spatial index (ux_snap_index.h, D8-RHINO-PAIN-0022).
//
// Oracles. Dialog: the focus order, the outcome of every key and the wrap-around are worked out by hand for each layout in the comments. Gate: the median
// and the slowdown are small decimals worked out by hand (the 5 percent edge is 1.00 -> 1.05). Index: a brute-force scan of a plain array that the test keeps
// itself (the nearest of the points within the radius, the lower id on an exact tie); the "never a scan" clause is a bound on the number of points a query
// looks at, taken from the cell geometry in the comment.
#include <cmath>
#include <optional>
#include <string>
#include <vector>

#include "opennurbs.h"
#include "dino8/kernel/ux_dialog.h"
#include "dino8/kernel/ux_perf.h"
#include "dino8/kernel/ux_snap_index.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using dino8::kernel::Point3d;
using A = DialogOutcome::Action;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

DialogControl C(const std::string& id, ControlKind k, bool enabled = true, bool visible = true, bool def = false) {
  DialogControl c;
  c.id = id;
  c.kind = k;
  c.enabled = enabled;
  c.visible = visible;
  c.is_default = def;
  return c;
}

}  // namespace

D8_EXTRA_TEST(Sq12UxDialogEnterEscapeTabRules) {
  // Dialog 1, in order: label "intro", text line "name", disabled text line "id", check box "snap", hidden button "help", button "apply", default button "ok", button "cancel".
  // Focusable, in order: name, snap, apply, ok, cancel.
  auto make1 = [] {
    DialogKeys d;
    d.Add(C("intro", ControlKind::Label));
    d.Add(C("name", ControlKind::TextLine));
    d.Add(C("id", ControlKind::TextLine, false));
    d.Add(C("snap", ControlKind::CheckBox));
    d.Add(C("help", ControlKind::Button, true, false));
    d.Add(C("apply", ControlKind::Button));
    d.Add(C("ok", ControlKind::Button, true, true, true));
    d.Add(C("cancel", ControlKind::Button));
    return d;
  };
  DialogKeys d = make1();
  d8test::Check(d.Focused().empty(), "a new dialog has nothing focused");
  // Tab from nothing goes to the first focusable control, skipping the label.
  auto o = d.Press(DialogKey::Tab);
  d8test::Check(o.action == A::MoveFocus && o.target == "name" && d.Focused() == "name", "Tab from nothing focuses the first control that can take it (name), not the label");
  o = d.Press(DialogKey::Tab);
  d8test::Check(o.target == "snap" && d.Focused() == "snap", "Tab skips the disabled field (id)");
  o = d.Press(DialogKey::Tab);
  d8test::Check(o.target == "apply" && d.Focused() == "apply", "Tab skips the hidden button (help)");
  d.Press(DialogKey::Tab);
  d.Press(DialogKey::Tab);
  d8test::Check(d.Focused() == "cancel", "two more Tabs reach ok and cancel");
  o = d.Press(DialogKey::Tab);
  d8test::Check(o.action == A::MoveFocus && o.target == "name" && d.Focused() == "name", "Tab from the last control wraps to the first");
  o = d.Press(DialogKey::ShiftTab);
  d8test::Check(o.action == A::MoveFocus && o.target == "cancel" && d.Focused() == "cancel", "Shift+Tab from the first wraps to the last");
  o = d.Press(DialogKey::ShiftTab);
  d8test::Check(o.target == "ok", "Shift+Tab goes back one");
  d.Press(DialogKey::ShiftTab);
  o = d.Press(DialogKey::ShiftTab);
  d8test::Check(o.target == "snap" && d.Focused() == "snap", "back past apply to the check box, skipping the hidden button");
  DialogKeys fresh = make1();
  o = fresh.Press(DialogKey::ShiftTab);
  d8test::Check(o.target == "cancel", "Shift+Tab from nothing focuses the last control");

  // Enter.
  d.SetFocus("name");
  o = d.Press(DialogKey::Enter);
  d8test::Check(o.action == A::Accept && o.target == "ok", "Enter in a one-line field presses the default button");
  d.SetFocus("snap");
  o = d.Press(DialogKey::Enter);
  d8test::Check(o.action == A::Accept && o.target == "ok", "Enter on a check box presses the default button");
  d.SetFocus("apply");
  o = d.Press(DialogKey::Enter);
  d8test::Check(o.action == A::Press && o.target == "apply", "Enter on a button that is not the default presses that button");
  d.SetFocus("cancel");
  o = d.Press(DialogKey::Enter);
  d8test::Check(o.action == A::Press && o.target == "cancel", "Enter on cancel presses cancel");
  d.SetFocus("ok");
  o = d.Press(DialogKey::Enter);
  d8test::Check(o.action == A::Press && o.target == "ok", "Enter on the default button presses it");
  o = make1().Press(DialogKey::Enter);
  d8test::Check(o.action == A::Accept && o.target == "ok", "Enter with nothing focused presses the default button");
  // Escape cancels from anywhere.
  bool esc = true;
  for (const char* id : {"name", "snap", "apply", "ok", "cancel"}) {
    d.SetFocus(id);
    const auto e = d.Press(DialogKey::Escape);
    esc = esc && e.action == A::Cancel && d.Focused() == id;
  }
  d8test::Check(esc && make1().Press(DialogKey::Escape).action == A::Cancel, "Escape cancels whatever has the focus, and with nothing focused; the focus stays");
  // Space.
  d.SetFocus("apply");
  o = d.Press(DialogKey::Space);
  d8test::Check(o.action == A::Press && o.target == "apply", "Space presses the focused button");
  d.SetFocus("snap");
  o = d.Press(DialogKey::Space);
  d8test::Check(o.action == A::Toggle && o.target == "snap" && d.Find("snap")->checked, "Space flips the focused check box on");
  o = d.Press(DialogKey::Space);
  d8test::Check(o.action == A::Toggle && !d.Find("snap")->checked, "and off again");
  d.SetFocus("name");
  o = d.Press(DialogKey::Space);
  d8test::Check(o.action == A::None && o.target.empty(), "Space in a text field is left to the field");
  // SetFocus rules.
  d8test::Check(!d.SetFocus("intro") && !d.SetFocus("id") && !d.SetFocus("help") && !d.SetFocus("nothing") && d.Focused() == "name", "a label, a disabled control, a hidden control and an unknown one cannot take the focus");
  d8test::Check(d.SetFocus("cancel") && d.Focused() == "cancel", "an enabled visible control can");

  // The same rules in a second dialog of another shape: one multi-line field, a list, a disabled default button then a second default.
  // Order: list "files", multi-line "notes", disabled default "go", default "save", cancel "close". Focusable: files, notes, save, close.
  DialogKeys e;
  e.Add(C("files", ControlKind::List));
  e.Add(C("notes", ControlKind::TextMulti));
  e.Add(C("go", ControlKind::Button, false, true, true));
  e.Add(C("save", ControlKind::Button, true, true, true));
  e.Add(C("close", ControlKind::Button));
  e.SetFocus("files");
  o = e.Press(DialogKey::Enter);
  d8test::Check(o.action == A::Accept && o.target == "save", "Enter in a list presses the default button; a disabled default is passed over for the next enabled one");
  e.SetFocus("notes");
  o = e.Press(DialogKey::Enter);
  d8test::Check(o.action == A::InsertLineBreak && o.target == "notes", "Enter in a multi-line field inserts a line break instead");
  d8test::Check(e.Press(DialogKey::Escape).action == A::Cancel, "Escape in the multi-line field still cancels");
  o = e.Press(DialogKey::Tab);
  d8test::Check(o.target == "save", "Tab goes on to the first enabled button (go is disabled)");
  o = e.Press(DialogKey::Tab);
  o = e.Press(DialogKey::Tab);
  d8test::Check(o.target == "files", "and wraps from the last control (close) to the first (files)");
  // A dialog whose very first control takes the focus: button "first" (not the default), multi-line field "memo", default button "ok".
  // The first control counts like any other: Enter on it presses it, Space presses it, Tab goes to "memo", Shift+Tab wraps to "ok", and Tab from nothing lands on it.
  auto make3 = [] {
    DialogKeys d3;
    d3.Add(C("first", ControlKind::Button));
    d3.Add(C("memo", ControlKind::TextMulti));
    d3.Add(C("ok", ControlKind::Button, true, true, true));
    return d3;
  };
  DialogKeys f3 = make3();
  o = f3.Press(DialogKey::Tab);
  d8test::Check(o.action == A::MoveFocus && o.target == "first" && f3.Focused() == "first", "Tab from nothing focuses the very first control when it can take the focus");
  o = f3.Press(DialogKey::Enter);
  d8test::Check(o.action == A::Press && o.target == "first", "Enter on the first control (a button that is not the default) presses it");
  o = f3.Press(DialogKey::Space);
  d8test::Check(o.action == A::Press && o.target == "first", "Space on the first control presses it");
  o = f3.Press(DialogKey::ShiftTab);
  d8test::Check(o.action == A::MoveFocus && o.target == "ok", "Shift+Tab from the first control wraps to the last (ok)");
  o = f3.Press(DialogKey::Tab);
  d8test::Check(o.target == "first", "and Tab from the last wraps back to the first");
  o = f3.Press(DialogKey::Tab);
  d8test::Check(o.target == "memo", "Tab from the first control goes to the second (memo)");
  o = f3.Press(DialogKey::Enter);
  d8test::Check(o.action == A::InsertLineBreak && o.target == "memo", "Enter in the multi-line field inserts a line break");
  DialogKeys g3 = make3();
  g3.SetFocus("first");
  d8test::Check(g3.Press(DialogKey::Escape).action == A::Cancel && g3.Focused() == "first", "Escape on the first control cancels");
  DialogKeys m3 = make3();
  m3.SetFocus("memo");
  d8test::Check(m3.Press(DialogKey::Enter).action == A::InsertLineBreak, "a multi-line field in the middle behaves the same");
  // A dialog whose only default is hidden, and one with none: Enter has nothing to accept.
  DialogKeys nod;
  nod.Add(C("a", ControlKind::TextLine));
  nod.Add(C("b", ControlKind::Button, true, false, true));
  nod.Add(C("c", ControlKind::Button));
  nod.SetFocus("a");
  d8test::Check(nod.Press(DialogKey::Enter).action == A::None, "Enter with no enabled visible default button and a text field focused does nothing");
  d8test::Check(nod.Press(DialogKey::Escape).action == A::Cancel, "Escape still cancels");
  // Nothing can take the focus.
  DialogKeys none;
  none.Add(C("t", ControlKind::Label));
  none.Add(C("x", ControlKind::Button, false));
  d8test::Check(none.Press(DialogKey::Tab).action == A::None && none.Press(DialogKey::ShiftTab).action == A::None && none.Focused().empty(), "Tab in a dialog with nothing focusable does nothing");
  DialogKeys empty;
  d8test::Check(empty.Press(DialogKey::Tab).action == A::None && empty.Press(DialogKey::Enter).action == A::None && empty.Press(DialogKey::Escape).action == A::Cancel, "an empty dialog: Tab and Enter do nothing, Escape cancels");
  // A single focusable control: Tab and Shift+Tab stay on it.
  DialogKeys one;
  one.Add(C("only", ControlKind::TextLine));
  one.Press(DialogKey::Tab);
  d8test::Check(one.Focused() == "only" && one.Press(DialogKey::Tab).target == "only" && one.Press(DialogKey::ShiftTab).target == "only", "with one focusable control Tab and Shift+Tab stay on it");
  // The focused control gets disabled meanwhile: keys behave as if it did not have the focus.
  DialogKeys g = make1();
  g.SetFocus("apply");
  g.Find("apply")->enabled = false;
  o = g.Press(DialogKey::Enter);
  d8test::Check(o.action == A::Accept && o.target == "ok", "Enter after the focused button was disabled presses the default button");
  o = g.Press(DialogKey::Tab);
  d8test::Check(o.target == "ok", "and Tab moves on from where the control stood");
}

D8_EXTRA_TEST(Sq12UxPerfGateSlowdownLimit) {
  using B = BenchTiming;
  d8test::Check(MedianSeconds({}) == 0.0 && MedianSeconds({3.0}) == 3.0 && MedianSeconds({5, 1, 3}) == 3.0 && MedianSeconds({4, 1, 3, 2}) == 2.5 && MedianSeconds({1, 1, 1, 1, 100}) == 1.0 && MedianSeconds({5, 1, 4, 2, 3}) == 3.0 && MedianSeconds({9, 2, 7, 1, 8, 3, 6}) == 6.0, "medians: empty 0, one value, odd counts (3, 5, 7: the middle one after sorting), even count (mean of the middle two), outlier ignored");
  const std::vector<B> base = {{"mesh.boolean", {1.0, 1.0, 1.0}}, {"nurbs.eval", {2.0, 2.0, 2.0}}};
  // Exactly 5 percent slower passes; just over fails.
  auto run = [&](double a, double b) { return std::vector<B>{{"mesh.boolean", {a, a, a}}, {"nurbs.eval", {b, b, b}}}; };
  GateReport r = CheckRegression(base, run(1.05, 2.0));
  d8test::Check(r.pass && r.slower.empty(), "a benchmark exactly 5 percent slower (1.00 to 1.05) passes");
  r = CheckRegression(base, run(1.0501, 2.0));
  d8test::Check(!r.pass && r.slower.size() == 1 && r.slower[0].name == "mesh.boolean", "1.0501 against 1.00 is slower than 5 percent: the build fails");
  d8test::Check(r.slower.size() == 1 && std::fabs(r.slower[0].slowdown - 0.0501) < 1e-9 && r.slower[0].baseline == 1.0 && r.slower[0].now == 1.0501, "the report gives the slowdown 0.0501 with both timings");
  r = CheckRegression(base, run(1.0, 2.1));
  d8test::Check(r.pass, "2.00 to 2.10 is 5 percent: passes (the edge for a baseline that is not 1)");
  r = CheckRegression(base, run(1.0, 2.2));
  d8test::Check(!r.pass && r.slower.size() == 1 && r.slower[0].name == "nurbs.eval" && std::fabs(r.slower[0].slowdown - 0.10) < 1e-9, "2.20 against 2.00 is 10 percent: fails and names nurbs.eval");
  r = CheckRegression(base, run(1.5, 3.0));
  d8test::Check(!r.pass && r.slower.size() == 2 && r.slower[0].name == "mesh.boolean" && r.slower[1].name == "nurbs.eval", "two slow benchmarks are both listed, in baseline order");
  r = CheckRegression(base, run(0.5, 1.0));
  d8test::Check(r.pass && r.slower.empty(), "benchmarks that got faster pass");
  // Judged on the medians of the repetitions, not the mean or the last run.
  std::vector<B> noisy = {{"mesh.boolean", {1.0, 1.0, 9.0}}, {"nurbs.eval", {2.0, 2.0, 2.0}}};
  d8test::Check(CheckRegression(base, noisy).pass, "one slow outlier among three repetitions does not fail the build (median 1.0)");
  std::vector<B> shifted = {{"mesh.boolean", {1.2, 1.2, 1.0}}, {"nurbs.eval", {2.0, 2.0, 2.0}}};
  d8test::Check(!CheckRegression(base, shifted).pass, "two slow repetitions out of three move the median to 1.2 and fail");
  // The limit is a parameter.
  d8test::Check(CheckRegression(base, run(1.09, 2.0), 0.10).pass && !CheckRegression(base, run(1.11, 2.0), 0.10).pass && CheckRegression(base, run(1.0, 2.0), 0.0).pass && !CheckRegression(base, run(1.001, 2.0), 0.0).pass, "a limit of 10 percent or 0 is applied the same way");
  // A benchmark that the run does not report fails the gate.
  r = CheckRegression(base, {{"mesh.boolean", {1.0}}});
  d8test::Check(!r.pass && r.missing.size() == 1 && r.missing[0] == "nurbs.eval" && r.slower.empty(), "a run without nurbs.eval fails: a skipped benchmark cannot hide a slowdown");
  r = CheckRegression(base, {{"mesh.boolean", {1.0}}, {"nurbs.eval", {}}});
  d8test::Check(!r.pass && r.missing.size() == 1 && r.missing[0] == "nurbs.eval", "a benchmark with no timings counts as missing");
  // Every baseline benchmark is judged, also those after a missing one; a repeated name in a run counts with its first entry.
  r = CheckRegression({{"a", {1.0}}, {"b", {1.0}}, {"c", {1.0}}}, {{"b", {1.0}}, {"c", {2.0}}});
  d8test::Check(!r.pass && r.missing == std::vector<std::string>({"a"}) && r.slower.size() == 1 && r.slower[0].name == "c", "a missing benchmark does not stop the check: c, after the missing a, is still found slower");
  r = CheckRegression({{"a", {1.0}}}, {{"a", {1.0}}, {"a", {9.0}}});
  d8test::Check(r.pass && r.slower.empty(), "a benchmark that appears twice in a run counts with its first entry");
  // The limit is strict to within a rounding error only: 5.00000001 percent fails.
  r = CheckRegression({{"a", {1.0}}}, {{"a", {1.0500000001}}});
  d8test::Check(!r.pass && r.slower.size() == 1, "1.0500000001 against 1.0 (5.00000001 percent) fails");
  // A new benchmark is reported and does not fail.
  r = CheckRegression(base, {{"mesh.boolean", {1.0}}, {"nurbs.eval", {2.0}}, {"brep.fillet", {50.0}}});
  d8test::Check(r.pass && r.added.size() == 1 && r.added[0] == "brep.fillet", "a benchmark that is not in the baseline is listed as added and does not fail");
  // A baseline of zero cannot judge.
  r = CheckRegression({{"zero", {0.0}}, {"empty", {}}}, {{"zero", {1.0}}, {"empty", {1.0}}});
  d8test::Check(!r.pass && r.unusable.size() == 2 && r.unusable[0] == "zero" && r.unusable[1] == "empty", "a baseline with median 0 (or no timings) is unusable and fails the gate");
  d8test::Check(CheckRegression({}, {}).pass && CheckRegression({}, {{"x", {1.0}}}).pass, "an empty baseline passes");
  // Baseline text.
  const std::string text = BaselineToText({{"a.b", {0.1, 0.25}}, {"c", {3.0}}});
  d8test::Check(text == "a.b=0.1 0.25\nc=3\n", "baseline text: name=timings, shortest form that reads back");
  std::vector<B> out;
  d8test::Check(BaselineFromText(text, out) && out.size() == 2 && out[0].name == "a.b" && out[0].seconds.size() == 2 && out[0].seconds[0] == 0.1 && out[0].seconds[1] == 0.25 && out[1].name == "c" && out[1].seconds == std::vector<double>{3.0}, "the text reads back exactly");
  const std::vector<B> keep = {{"keep", {1.0}}};
  auto refused = [&keep](const std::string& s) { std::vector<B> o = keep; return !BaselineFromText(s, o) && o.size() == 1 && o[0].name == "keep"; };
  d8test::Check(BaselineFromText("a=1\n\nb=2\n", out) && out.size() == 2 && out[0].name == "a" && out[1].name == "b" && out[1].seconds == std::vector<double>({2.0}), "a blank line between benchmarks is skipped, the lines after it are read");
  d8test::Check(refused("noequals\n") && refused("=1.0\n") && refused("a=1\na=2\n") && refused("a=x\n") && refused("a=1 2z\n") && refused("a=nan\n") && refused("a=inf\n"), "a line without =, an empty name, a repeated name, a non-number, nan or inf is refused");
}

namespace {

struct Lcg {
  unsigned long long s;
  double Next() { s = s * 6364136223846793005ULL + 1442695040888963407ULL; return static_cast<double>((s >> 11) & ((1ULL << 53) - 1)) / static_cast<double>(1ULL << 53); }
};

struct Ref { int id; double x, y, z; };

std::optional<std::pair<int, double>> Brute(const std::vector<Ref>& pts, double cx, double cy, double cz, double r) {
  std::optional<std::pair<int, double>> best;
  if (r < 0) return best;
  for (const Ref& p : pts) {
    const double d = std::sqrt((p.x - cx) * (p.x - cx) + (p.y - cy) * (p.y - cy) + (p.z - cz) * (p.z - cz));
    if (d > r) continue;
    if (!best || d < best->second || (d == best->second && p.id < best->first)) best = {p.id, d};
  }
  return best;
}

}  // namespace

D8_EXTRA_TEST(Sq12UxSnapIndexMatchesAScanAndNeverScans) {
  Lcg rng{12345};
  const int N = 20000;
  std::vector<Ref> pts;
  PointSnapIndex idx(5.0);
  for (int i = 0; i < N; ++i) {
    const Ref p{i, rng.Next() * 1000.0 - 500.0, rng.Next() * 1000.0 - 500.0, rng.Next() * 10.0};   // negative coordinates included
    pts.push_back(p);
    idx.Insert(p.id, Point3d(p.x, p.y, p.z));
  }
  d8test::Check(idx.Size() == static_cast<size_t>(N), "20000 points inserted");
  // 300 queries of radius 5: the answer equals the scan; the work is bounded by the cells touched. The circle of radius 5 touches at most 3 x 3 cells of
  // edge 5 (25 + 2 x 5 = at most 3 cells wide each way); the density is 20000 / 10^6 = 0.02 per unit area, so 9 cells x 25 x 0.02 = 4.5 points on average.
  bool same = true;
  size_t worst = 0, total = 0;
  int hits = 0;
  for (int q = 0; q < 300; ++q) {
    const double cx = rng.Next() * 1000.0 - 500.0, cy = rng.Next() * 1000.0 - 500.0, cz = rng.Next() * 10.0;
    const auto want = Brute(pts, cx, cy, cz, 5.0);
    const auto got = idx.Query(Point3d(cx, cy, cz), 5.0);
    same = same && want.has_value() == got.has_value() && (!want || (got->id == want->first && got->distance == want->second));
    worst = std::max(worst, idx.LastExamined());
    total += idx.LastExamined();
    hits += want.has_value();
  }
  d8test::Check(same, "300 queries of radius 5 give the nearest point and distance of a scan of all 20000 points");
  d8test::Check(hits > 20 && hits < 280, "some queries hit and some miss (so the comparison covers both)");
  d8test::Check(worst <= 60 && total / 300 <= 20, "a query looks at no more than 60 points (20 on average), not the 20000 of the scene");
  d8test::Check(idx.Query(Point3d(1e6, 1e6, 0), 5.0) == std::nullopt && idx.LastExamined() == 0, "a cursor far from every point looks at no point at all");

  // A radius larger than the cell (20 against 5) still agrees with the scan.
  bool big = true;
  for (int q = 0; q < 40; ++q) {
    const double cx = rng.Next() * 1000.0 - 500.0, cy = rng.Next() * 1000.0 - 500.0, cz = rng.Next() * 10.0;
    const auto want = Brute(pts, cx, cy, cz, 20.0);
    const auto got = idx.Query(Point3d(cx, cy, cz), 20.0);
    big = big && want.has_value() == got.has_value() && (!want || (got->id == want->first && got->distance == want->second));
  }
  d8test::Check(big, "a radius of 20 over cells of 5 agrees with the scan");
  // An absurd radius never looks at more than the points that exist and returns the global nearest.
  const auto g = idx.Query(Point3d(0, 0, 0), 1e9);
  const auto gw = Brute(pts, 0, 0, 0, 1e9);
  d8test::Check(g && gw && g->id == gw->first && idx.LastExamined() <= static_cast<size_t>(N), "a radius of 1e9 finds the global nearest after looking at no more than all points");

  // Incremental updates: remove every third point, move every fifth of the rest, insert 200 new ones; the mirror array follows.
  std::vector<Ref> mirror;
  for (const Ref& p : pts) {
    if (p.id % 3 == 0) { d8test::Check(idx.Remove(p.id), "remove an existing point"); continue; }
    Ref m = p;
    if (p.id % 5 == 0) {
      m.x = rng.Next() * 1000.0 - 500.0;
      m.y = rng.Next() * 1000.0 - 500.0;
      if (!idx.Move(p.id, Point3d(m.x, m.y, m.z))) d8test::Check(false, "move an existing point");
    }
    mirror.push_back(m);
  }
  for (int i = 0; i < 200; ++i) {
    const Ref p{N + i, rng.Next() * 1000.0 - 500.0, rng.Next() * 1000.0 - 500.0, rng.Next() * 10.0};
    mirror.push_back(p);
    idx.Insert(p.id, Point3d(p.x, p.y, p.z));
  }
  d8test::Check(idx.Size() == mirror.size(), "the index holds exactly the mirror's points after the removals, moves and insertions");
  bool after = true;
  for (int q = 0; q < 300; ++q) {
    const double cx = rng.Next() * 1000.0 - 500.0, cy = rng.Next() * 1000.0 - 500.0, cz = rng.Next() * 10.0;
    const auto want = Brute(mirror, cx, cy, cz, 6.0);
    const auto got = idx.Query(Point3d(cx, cy, cz), 6.0);
    after = after && want.has_value() == got.has_value() && (!want || (got->id == want->first && got->distance == want->second));
  }
  d8test::Check(after, "after the updates 300 queries still agree with a scan of the mirror");
  d8test::Check(!idx.Remove(0) && !idx.Move(0, Point3d(0, 0, 0)) && !idx.Remove(-5), "a removed or unknown id cannot be removed or moved");
  d8test::Check(!idx.Insert(1, Point3d(0, 0, 0)) && idx.Size() == mirror.size(), "an id that exists cannot be inserted again");
}

D8_EXTRA_TEST(Sq12UxSnapIndexEdgesTiesAndMoves) {
  PointSnapIndex idx(10.0);
  idx.Insert(7, Point3d(3, 4, 0));
  d8test::Check(idx.Query(Point3d(0, 0, 0), 5.0) && idx.Query(Point3d(0, 0, 0), 5.0)->id == 7 && idx.Query(Point3d(0, 0, 0), 5.0)->distance == 5.0, "a point at distance exactly 5 (3-4-5) is hit by radius 5");
  d8test::Check(!idx.Query(Point3d(0, 0, 0), 4.999), "but not by 4.999");
  d8test::Check(!idx.Query(Point3d(0, 0, 0), -1.0), "a negative radius hits nothing");
  d8test::Check(!idx.Query(Point3d(3, 4, 0), -1.0) && idx.LastExamined() == 0, "and looks at no point at all, even with the cursor on a point");
  d8test::Check(idx.Query(Point3d(3, 4, 0), 0.0) && idx.Query(Point3d(3, 4, 0), 0.0)->distance == 0.0, "radius 0 on the point hits");
  d8test::Check(!idx.Query(Point3d(0, 0, 3), 5.0), "(3, 4, 0) from (0, 0, 3) is sqrt(34) = 5.83 away: out of radius 5");
  d8test::Check(idx.Query(Point3d(0, 0, 3), 5.84) && idx.Query(Point3d(0, 0, 3), 5.84)->id == 7, "and in radius 5.84");
  // Points on a cell edge and across it: cell edge at x = 10.
  idx.Insert(1, Point3d(10, 0, 0));
  idx.Insert(2, Point3d(9.999, 0, 0));
  auto h = idx.Query(Point3d(10.0, 0, 0), 0.0);
  d8test::Check(h && h->id == 1, "a point exactly on a cell edge is found at radius 0");
  h = idx.Query(Point3d(9.9996, 0, 0), 1.0);
  d8test::Check(h && h->id == 1 && std::fabs(h->distance - 0.0004) < 1e-9, "of two points on either side of a cell edge the nearer one (id 1, 0.0004 away) wins");
  h = idx.Query(Point3d(9.9984, 0, 0), 1.0);
  d8test::Check(h && h->id == 2 && std::fabs(h->distance - 0.0006) < 1e-9, "and from the other side the point left of the edge (id 2, 0.0006 away) wins");
  // Exact tie: ids 3 and 4 at equal distance, the lower id wins whichever was inserted first.
  PointSnapIndex t(1.0);
  t.Insert(4, Point3d(-1, 0, 0));
  t.Insert(3, Point3d(1, 0, 0));
  h = t.Query(Point3d(0, 0, 0), 2.0);
  d8test::Check(h && h->id == 3, "an exact tie goes to the lower id (3 before 4) even though 4 was inserted first");
  h = t.Query(Point3d(0.5, 0, 0), 2.0);
  d8test::Check(h && h->id == 3 && h->point.x == 1.0, "the nearer point wins when there is no tie");
  // Moves: the old place no longer snaps, the new one does.
  PointSnapIndex m(4.0);
  m.Insert(1, Point3d(1, 1, 0));
  d8test::Check(m.Move(1, Point3d(100, -100, 5)), "move succeeds");
  d8test::Check(!m.Query(Point3d(1, 1, 0), 3.0), "the old place no longer snaps");
  h = m.Query(Point3d(100, -99, 5), 1.5);
  d8test::Check(h && h->id == 1 && h->point.x == 100 && h->point.y == -100 && h->point.z == 5 && std::fabs(h->distance - 1.0) < 1e-12, "the new place snaps, and the hit carries the new point");
  d8test::Check(m.Remove(1) && m.Size() == 0 && !m.Query(Point3d(100, -99, 5), 5.0), "a removed point does not snap");
  // A cell size of 0 or less still works.
  PointSnapIndex z(0.0);
  z.Insert(1, Point3d(2, 2, 0));
  d8test::Check(z.Query(Point3d(2.1, 2, 0), 0.2) && z.Query(Point3d(2.1, 2, 0), 0.2)->id == 1, "a cell size of 0 is taken as 1");
}

// How much work a query does follows the cell geometry exactly: the points looked at are those in the cells the snap circle touches, and when the circle
// touches more cells than there are points the points themselves are looked at (never more than a scan).
D8_EXTRA_TEST(Sq12UxSnapIndexCellGeometryAndWork) {
  // Cells of 10: one point in each cell centre (5 + 10 i, 5 + 10 j), i and j from -3 to 3, plus point 999 exactly on a cell edge at (10, 5, 0).
  PointSnapIndex idx(10.0);
  int id = 0;
  for (int i = -3; i <= 3; ++i) for (int j = -3; j <= 3; ++j) d8test::Check(idx.Insert(id++, Point3d(5 + 10 * i, 5 + 10 * j, 0)), "a new point is inserted");
  d8test::Check(idx.Insert(999, Point3d(10, 5, 0)) && idx.Size() == 50, "a point on a cell edge is inserted too: 50 points");
  // Cursor (8.5, 5), radius 1: x from 7.5 to 9.5, y from 4 to 6: one cell (cell 0, 0) holding the point (5, 5): looked at 1.
  auto h = idx.Query(Point3d(8.5, 5, 0), 1.0);
  d8test::Check(!h && idx.LastExamined() == 1, "a circle inside one cell looks at the one point of that cell and finds nothing within 1 of it");
  // Cursor (9.5, 5), radius 1: x from 8.5 to 10.5 touches cells 0 and 1: the points (5, 5), (15, 5) and 999 at (10, 5): 3 looked at; 999 is 0.5 away.
  h = idx.Query(Point3d(9.5, 5, 0), 1.0);
  d8test::Check(h && h->id == 999 && Near(h->distance, 0.5) && idx.LastExamined() == 3, "a circle across a cell edge looks at the points of both cells (3) and finds 999 at 0.5");
  // Cursor (9, 5), radius 1: the circle's edge reaches x = 10 exactly: the edge point 999 is found at distance exactly 1 and the next cell is looked at.
  h = idx.Query(Point3d(9, 5, 0), 1.0);
  d8test::Check(h && h->id == 999 && h->distance == 1.0 && idx.LastExamined() == 3, "a circle whose edge touches the cell edge looks at the next cell too and finds the edge point at distance 1");
  // Cursor (8.9, 5), radius 1: x from 7.9 to 9.9: only cell 0: 1 looked at (999 is 1.1 away and not looked at).
  h = idx.Query(Point3d(8.9, 5, 0), 1.0);
  d8test::Check(!h && idx.LastExamined() == 1, "a circle that stops 0.1 short of the cell edge does not look at the next cell");
  // Cursor in the middle of the lattice with radius 12: x from -7 to 17 touches cells -1, 0, 1: 3 x 3 = 9 cells: 9 lattice points plus 999 (in cell 1, 0): 10.
  h = idx.Query(Point3d(5, 5, 0), 12.0);
  d8test::Check(h && Near(h->distance, 0.0) && idx.LastExamined() == 10, "radius 12 about a lattice point touches 3 x 3 cells and looks at their 10 points");
  // Cell geometry in a small index: cells of 2, points at x = 0.5 and 1.5 share cell 0, the point at 2.5 is in cell 1.
  PointSnapIndex two(2.0);
  two.Insert(1, Point3d(0.5, 0.5, 0));
  two.Insert(2, Point3d(1.5, 0.5, 0));
  two.Insert(3, Point3d(2.5, 0.5, 0));
  h = two.Query(Point3d(0.5, 0.5, 0), 0.2);
  d8test::Check(h && h->id == 1 && two.LastExamined() == 2, "with cells of 2 the points at 0.5 and 1.5 share a cell: a query there looks at both and not at 2.5");
  // A cell size of 0 or below is taken as 1: points at 0.5 and 1.5 are in different cells.
  for (double cell : {0.0, -3.0}) {
    PointSnapIndex one(cell);
    d8test::Check(one.Insert(1, Point3d(0.5, 0.5, 0)) && one.Insert(2, Point3d(1.5, 0.5, 0)), "points inserted into an index with a bad cell size");
    h = one.Query(Point3d(1.5, 0.5, 0), 0.2);
    d8test::Check(h && h->id == 2 && one.LastExamined() == 1, "a cell size of 0 or below is taken as 1: a query at 1.5 looks at one point only and finds it");
    h = one.Query(Point3d(-0.2, 0.4, 0), 0.9);
    d8test::Check(h && h->id == 1, "and finds points at negative cursor positions too");
  }
  // When the circle touches more cells than there are points, the points are looked at directly. Cells of 1; 7 points far apart; circle radius 1.2 about
  // (0.5, 0.5) touches x from -0.7 to 1.7 = cells -1, 0, 1 and the same in y: 9 cells > 7 points: all 7 are looked at.
  PointSnapIndex sparse(1.0);
  sparse.Insert(0, Point3d(0.5, 0.5, 0));
  for (int k = 1; k < 7; ++k) sparse.Insert(k, Point3d(100.0 * k, 100.0 * k, 0));
  h = sparse.Query(Point3d(0.5, 0.5, 0), 1.2);
  d8test::Check(h && h->id == 0 && sparse.LastExamined() == 7, "9 cells for 7 points: the points themselves are looked at (7)");
  // With 9 points the 9 cells are not more than the points: only the cell walk is used and just the one point in those cells is looked at.
  sparse.Insert(7, Point3d(700, 700, 0));
  sparse.Insert(8, Point3d(800, 800, 0));
  h = sparse.Query(Point3d(0.5, 0.5, 0), 1.2);
  d8test::Check(h && h->id == 0 && sparse.Size() == 9 && sparse.LastExamined() == 1, "9 cells for 9 points: the cell walk is kept and only 1 point is looked at");
  // A miss in an empty region looks at nothing.
  d8test::Check(!sparse.Query(Point3d(50, -50, 0), 0.5) && sparse.LastExamined() == 0, "a circle over empty cells looks at no point");
}
