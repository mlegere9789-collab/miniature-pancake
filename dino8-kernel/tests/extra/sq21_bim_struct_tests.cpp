// SQ21 bim, structural rows. Every expected value is worked out by hand from the arithmetic in the comment above the test (or by an
// exhaustive reference written in the test that does not call the code under test).
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/sq21_bim_struct.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace dino8::kernel::sq21;

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool NearVec(const std::vector<double>& a, const std::vector<double>& b, double tol = 1e-12) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (!Near(a[i], b[i], tol)) return false;
  return true;
}

}  // namespace

// D8-REVIT-STRUCT-0077: staggered splices offset adjacent spliced bars by a stagger length equal to lap length x stagger multiplier of
// the splice type, with a per-splice position setting.
// Lap 0.016 x 40 = 0.640 m, multiplier 0.5: stagger 0.320 m. Splice position setting 1.0 m on bars of 6.0 m.
//   Alternating (the default): 1.00, 1.32, 1.00, 1.32 for four bars. Progressive: 1.00, 1.32, 1.64, 1.96.
//   Per-splice position 3.5 on bar 2: 1.00, 1.32, 3.50, 1.32. Multiplier 0: every bar at 1.00. Lap 1.0 x 1.3: stagger 1.3.
// A lap has to lie on its bar, both ends included: bar 2.0 m, lap 0.5 m: position 1.5 fits exactly (1.5 + 0.5 = 2.0), 1.5001 does
// not, -0.001 does not, 0 does. Stagger moves the second bar to 1.5 + 0.25 = 1.75 -> 2.25 > 2.0: refused.
D8_EXTRA_TEST(Sq21RebarStaggerPositionsAndPerSpliceSetting) {
  SpliceSetInput in;
  in.bars = 4; in.bar_length = 6.0; in.lap_length = 0.640; in.stagger_multiplier = 0.5; in.base_position = 1.0;
  SplicePlacement p = PlaceSplices(in);
  d8test::Check(p.ok && Near(p.stagger, 0.32), "lap 0.640 x multiplier 0.5 = stagger 0.32");
  d8test::Check(NearVec(p.position, {1.0, 1.32, 1.0, 1.32}), "default pattern alternates: 1.00 1.32 1.00 1.32");
  in.pattern = StaggerPattern::Progressive;
  p = PlaceSplices(in);
  d8test::Check(p.ok && NearVec(p.position, {1.0, 1.32, 1.64, 1.96}), "progressive pattern: 1.00 1.32 1.64 1.96");
  bool adjacent = true;
  for (size_t k = 0; k + 1 < p.position.size(); ++k) adjacent = adjacent && Near(p.position[k + 1] - p.position[k], 0.32);
  d8test::Check(adjacent, "progressive: adjacent bars differ by exactly the stagger length");
  in.pattern = StaggerPattern::Alternating;
  p = PlaceSplices(in);
  adjacent = true;
  for (size_t k = 0; k + 1 < p.position.size(); ++k) adjacent = adjacent && Near(std::fabs(p.position[k + 1] - p.position[k]), 0.32);
  d8test::Check(adjacent, "alternating: adjacent bars differ by exactly the stagger length");
  in.position_override[2] = 3.5;
  p = PlaceSplices(in);
  d8test::Check(p.ok && NearVec(p.position, {1.0, 1.32, 3.5, 1.32}), "a per-splice position of 3.5 on bar 2 replaces only that bar");
  in.position_override[0] = 0.0;
  p = PlaceSplices(in);
  d8test::Check(p.ok && NearVec(p.position, {0.0, 1.32, 3.5, 1.32}), "a second override on bar 0 (position 0 allowed)");
  in.position_override.clear();
  in.stagger_multiplier = 0.0;
  p = PlaceSplices(in);
  d8test::Check(p.ok && Near(p.stagger, 0.0) && NearVec(p.position, {1.0, 1.0, 1.0, 1.0}), "multiplier 0: the splices are aligned at the setting");
  in.stagger_multiplier = 1.3; in.lap_length = 1.0;
  p = PlaceSplices(in);
  d8test::Check(p.ok && Near(p.stagger, 1.3) && NearVec(p.position, {1.0, 2.3, 1.0, 2.3}), "lap 1.0 x 1.3: stagger 1.3, positions 1.0 2.3 1.0 2.3");
  in.lap_length = 0.016 * 40.0; in.stagger_multiplier = 0.5;
  d8test::Check(Near(PlaceSplices(in).stagger, 0.32), "lap from a 16 mm bar and multiplier 40 feeds the stagger");

  SpliceSetInput e;
  e.bars = 2; e.bar_length = 2.0; e.lap_length = 0.5; e.stagger_multiplier = 0.0; e.base_position = 1.5;
  d8test::Check(PlaceSplices(e).ok, "the lap ends exactly at the end of the bar: allowed");
  e.base_position = 1.5001;
  d8test::Check(!PlaceSplices(e).ok, "the lap leaves the bar by 0.0001: refused");
  e.base_position = -0.001;
  d8test::Check(!PlaceSplices(e).ok, "a position before the bar start: refused");
  e.base_position = 0.0;
  d8test::Check(PlaceSplices(e).ok, "position 0: allowed");
  e.base_position = 1.5; e.stagger_multiplier = 0.5;
  d8test::Check(!PlaceSplices(e).ok, "stagger pushes the second lap to 1.75 + 0.5 > 2.0: refused");
  e.base_position = 1.0;
  d8test::Check(PlaceSplices(e).ok, "base 1.0: second lap 1.25 + 0.5 = 1.75 fits");

  SpliceSetInput bad;
  bad.bars = 3; bad.bar_length = 6.0; bad.lap_length = 0.64; bad.stagger_multiplier = 0.5; bad.base_position = 1.0;
  d8test::Check(PlaceSplices(bad).ok, "reference input is valid");
  SpliceSetInput b0 = bad; b0.bars = 0;
  SpliceSetInput b1 = bad; b1.bar_length = 0.0;
  SpliceSetInput b2 = bad; b2.lap_length = 0.0;
  SpliceSetInput b3 = bad; b3.stagger_multiplier = -0.1;
  SpliceSetInput b4 = bad; b4.position_override[3] = 1.0;
  SpliceSetInput b5 = bad; b5.position_override[-1] = 1.0;
  SpliceSetInput b6 = bad; b6.position_override[1] = 5.5;
  SpliceSetInput b7 = bad; b7.position_override[1] = -0.5;
  d8test::Check(!PlaceSplices(b0).ok && !PlaceSplices(b1).ok && !PlaceSplices(b2).ok && !PlaceSplices(b3).ok, "no bars, no bar length, no lap, a negative multiplier: each refused");
  d8test::Check(!PlaceSplices(b4).ok && !PlaceSplices(b5).ok, "an override for bar 3 of 3 bars or for bar -1: refused");
  d8test::Check(!PlaceSplices(b6).ok && !PlaceSplices(b7).ok, "an override whose lap leaves the bar (5.5 + 0.64 > 6, or negative): refused");
  SpliceSetInput one = bad; one.bars = 1;
  d8test::Check(NearVec(PlaceSplices(one).position, {1.0}), "a single bar sits at the setting");
}

// D8-REVIT-CENSUS-0161: the end extension extends a beam beyond its end support.
// Beam (0,0,0)-(3,4,0), length 5 (3-4-5), unit direction (0.6, 0.8, 0). End extension 2.5: new length 7.5, end = 7.5 x (0.6, 0.8) =
// (4.5, 6, 0). Vertical beam (1,1,1)-(1,1,6): extension 2 -> end (1,1,8). A negative extension of -1.5 on the 3-4-5 beam: length 3.5,
// end (2.1, 2.8, 0). The beam drawn the other way, (3,4,0)-(0,0,0), extended by 5 ends at (-3,-4,0). Zero changes nothing. An
// extension of -5 or less leaves no beam (refused), and so does a beam of no length.
D8_EXTRA_TEST(Sq21BeamEndExtensionMovesOnlyTheEndAlongTheAxis) {
  const Pt3 o{0, 0, 0}, e{3, 4, 0};
  BeamEnds r = ExtendBeamEnd(o, e, 2.5);
  d8test::Check(r.ok && Near(r.end.x, 4.5) && Near(r.end.y, 6.0) && Near(r.end.z, 0.0) && Near(r.length, 7.5), "3-4-5 beam, end extension 2.5: end (4.5, 6, 0), length 7.5");
  d8test::Check(r.start.x == 0.0 && r.start.y == 0.0 && r.start.z == 0.0, "the start does not move");
  BeamEnds v = ExtendBeamEnd({1, 1, 1}, {1, 1, 6}, 2.0);
  d8test::Check(v.ok && Near(v.end.x, 1.0) && Near(v.end.y, 1.0) && Near(v.end.z, 8.0) && Near(v.length, 7.0), "vertical beam extended by 2 ends at z = 8");
  d8test::Check(v.start.x == 1.0 && v.start.y == 1.0 && v.start.z == 1.0, "the start of the vertical beam stays at (1,1,1)");
  BeamEnds sh = ExtendBeamEnd(o, {0.3, 0.4, 0}, 0.25), un = ExtendBeamEnd(o, {0.6, 0.8, 0}, 1.0);
  d8test::Check(sh.ok && Near(sh.length, 0.75) && Near(sh.end.x, 0.45) && Near(sh.end.y, 0.6), "a beam of 0.5 m extended by 0.25: end (0.45, 0.6), length 0.75");
  d8test::Check(un.ok && Near(un.length, 2.0) && Near(un.end.x, 1.2) && Near(un.end.y, 1.6), "a beam of exactly 1 m extended by 1: end (1.2, 1.6)");
  BeamEnds s = ExtendBeamEnd(o, e, -1.5);
  d8test::Check(s.ok && Near(s.end.x, 2.1) && Near(s.end.y, 2.8) && Near(s.length, 3.5), "a negative extension of -1.5 shortens the beam: end (2.1, 2.8)");
  BeamEnds rev = ExtendBeamEnd(e, o, 5.0);
  d8test::Check(rev.start.x == 3.0 && rev.start.y == 4.0 && rev.start.z == 0.0, "the start of the reversed beam stays at (3,4,0)");
  d8test::Check(rev.ok && Near(rev.end.x, -3.0) && Near(rev.end.y, -4.0) && Near(rev.length, 10.0), "the beam drawn from (3,4,0) to the origin extends beyond the origin");
  BeamEnds z = ExtendBeamEnd(o, e, 0.0);
  d8test::Check(z.ok && Near(z.end.x, 3.0) && Near(z.end.y, 4.0) && Near(z.length, 5.0), "extension 0 changes nothing");
  d8test::Check(ExtendBeamEnd(o, e, -4.999).ok && Near(ExtendBeamEnd(o, e, -4.999).length, 0.001), "-4.999 leaves a beam of 0.001");
  d8test::Check(!ExtendBeamEnd(o, e, -5.0).ok && !ExtendBeamEnd(o, e, -6.0).ok, "an extension of -5 or less leaves no beam");
  d8test::Check(!ExtendBeamEnd(o, o, 1.0).ok, "a beam of no length has no axis");
  // the schedule length of the same beam grows by the extension too
  FramingMember m;
  m.length = 5.0; m.end_extension = 2.5; m.section_area = 0.1;
  d8test::Check(Near(ComputeFraming(m).cut_length, r.length) && Near(ComputeFraming(m).volume, 0.75), "the cut length of the beam with the same end extension is 7.5, volume 0.75");
}

// D8-REVIT-STRUCT-0080: a structural framing schedule is an ordinary category schedule whose fields come from beam properties such as
// cut length, volume, section type and start/end level offsets.
// B-1: length 6.0, start extension 0.05, start cutback 0.15, end cutback 0.25 -> cut 6.0 + 0.05 - 0.15 - 0.25 = 5.65, area 0.3 x 0.5 = 0.15,
//   volume 0.8475, offsets 0.10 and -0.05. B-2: length 4.0, area 0.02: cut 4.0, volume 0.08, offsets 0. B-3: length 5.0, extensions 0.1
//   and 0.2, area 0.15: cut 5.3, volume 0.795, offsets 0.25 / 0.25.
// Totals: cut length 5.65 + 4.0 + 5.3 = 14.95, volume 0.8475 + 0.08 + 0.795 = 1.7225. Section "W 300x500": B-1 and B-3: cut 10.95, volume 1.6425.
D8_EXTRA_TEST(Sq21FramingScheduleIsACategoryScheduleOfBeamProperties) {
  using namespace dino8::kernel::bimdoc;
  std::vector<BeamSpec> beams(3);
  beams[0].mark = "B-1"; beams[0].section_type = "W 300x500";
  beams[0].member.length = 6.0; beams[0].member.start_extension = 0.05; beams[0].member.start_cutback = 0.15; beams[0].member.end_cutback = 0.25; beams[0].member.section_area = 0.15;
  beams[0].start_level_offset = 0.10; beams[0].end_level_offset = -0.05;
  beams[1].mark = "B-2"; beams[1].section_type = "HSS 200x100";
  beams[1].member.length = 4.0; beams[1].member.section_area = 0.02;
  beams[2].mark = "B-3"; beams[2].section_type = "W 300x500";
  beams[2].member.length = 5.0; beams[2].member.start_extension = 0.1; beams[2].member.end_extension = 0.2; beams[2].member.section_area = 0.15;
  beams[2].start_level_offset = 0.25; beams[2].end_level_offset = 0.25;
  const std::vector<Record> recs = BeamRecords(beams);

  ScheduleDef def;
  auto field = [](const char* name, int decimals, Aggregate agg) { Field f; f.name = name; f.decimals = decimals; f.aggregate = agg; return f; };
  def.fields = {field("Mark", -1, Aggregate::None), field("Section Type", -1, Aggregate::None), field("Cut Length", 3, Aggregate::Total), field("Volume", 4, Aggregate::Total),
                field("Start Level Offset", 2, Aggregate::None), field("End Level Offset", 2, Aggregate::None)};
  def.grandTotal = true;
  Condition cat; cat.field = "Category"; cat.op = Op::Eq; cat.value = Value::Of("Structural Framing");
  def.filters = {cat};
  ScheduleResult res = BuildSchedule(def, recs);
  d8test::Check(res.ok && res.rows.size() == 4, "three beams and a grand total row");
  auto row = [&](size_t i) { return res.rows.size() > i ? res.rows[i].cells : std::vector<std::string>(); };
  d8test::Check(row(0) == std::vector<std::string>({"B-1", "W 300x500", "5.650", "0.8475", "0.10", "-0.05"}), "B-1: cut length 5.650, volume 0.8475, offsets 0.10 / -0.05");
  d8test::Check(row(1) == std::vector<std::string>({"B-2", "HSS 200x100", "4.000", "0.0800", "0.00", "0.00"}), "B-2: no joins, cut length 4.000 = modelled length, volume 0.0800");
  d8test::Check(row(2) == std::vector<std::string>({"B-3", "W 300x500", "5.300", "0.7950", "0.25", "0.25"}), "B-3: extensions give 5.300, volume 0.7950");
  d8test::Check(res.rows[3].kind == Row::GrandTotal && row(3) == std::vector<std::string>({"", "", "14.950", "1.7225", "", ""}), "grand total: cut length 14.950, volume 1.7225");

  ScheduleDef w = def;
  Condition sec; sec.field = "Section Type"; sec.op = Op::Eq; sec.value = Value::Of("W 300x500");
  w.filters.push_back(sec);
  ScheduleResult wr = BuildSchedule(w, recs);
  d8test::Check(wr.rows.size() == 3 && wr.rows[0].cells[0] == "B-1" && wr.rows[1].cells[0] == "B-3" && wr.rows[2].cells[2] == "10.950" && wr.rows[2].cells[3] == "1.6425", "filter on the section type: B-1 and B-3, totals 10.950 and 1.6425");

  ScheduleDef sorted = def;
  SortKey k; k.field = "Cut Length"; k.descending = true;
  sorted.sort = {k};
  ScheduleResult sr = BuildSchedule(sorted, recs);
  d8test::Check(sr.rows.size() == 4 && sr.rows[0].cells[0] == "B-1" && sr.rows[1].cells[0] == "B-3" && sr.rows[2].cells[0] == "B-2", "sorted by cut length, longest first: B-1 5.65, B-3 5.3, B-2 4.0");
  sorted.sort[0].descending = false;
  sr = BuildSchedule(sorted, recs);
  d8test::Check(sr.rows[0].cells[0] == "B-2" && sr.rows[2].cells[0] == "B-1", "sorted shortest first: B-2, B-3, B-1");

  ScheduleDef other = def;
  other.filters[0].value = Value::Of("Walls");
  d8test::Check(BuildSchedule(other, recs).rows.size() == 1, "another category filter selects no beam (only the grand total row remains)");
  d8test::Check(Get(recs[0], "Category").s == "Structural Framing" && Get(recs[1], "Start Level Offset").n == 0.0, "the records carry the category and zero offsets by default");
}

// D8-REVIT-STRUCT-0078: a rebar set is split automatically into spliced sets by a maximum and a minimum length and a run-out position at the
// start or the end.
// Run 30, max 12, min 4, lap 1: two bars cover 12 + 12 - 1 = 23 < 30, three cover 34 >= 30, so three bars, 4 too long: run-out at the end
//   [12, 12, 8] (8 + 24 - 2 = 30), laps start at 12 - 1 = 11 and 11 + 12 - 1 = 22; run-out at the start [8, 12, 12], laps at 7 and 18.
// Run 21, max 10, min 6, lap 1: three bars cover 28, 7 too long: the end bar takes 4 (-> 6, its minimum), the neighbour takes 3 -> [10, 7, 6], laps at 9, 15.
// Run 23, max 12, lap 1: exactly two bars [12, 12], lap at 11. Run 25, max 10, min 5, lap 0: [10, 10, 5], splices at 10 and 20.
// Run 10.5, max 10, min 4, lap 1: two bars, 8.5 too long, the end bar takes 6 (-> 4), the first 2.5: [7.5, 4], lap at 6.5.
// A run of at most max stays one bar (also when it is shorter than min). Run 11, max 10, min 9, lap 1: two bars of at least 9 cover
// 17 > 11: refused.
// Reference for the grid: the bar count is the smallest n for which n x min - (n - 1) lap <= run <= n x max - (n - 1) lap.
D8_EXTRA_TEST(Sq21RebarSetSplitsByMaxMinLengthWithRunOut) {
  SplitInput in;
  in.run_length = 30; in.max_length = 12; in.min_length = 4; in.lap_length = 1; in.run_out = RunOutEnd::End;
  SplitResult r = SplitRebarSet(in);
  d8test::Check(r.ok && NearVec(r.bar_length, {12, 12, 8}) && NearVec(r.splice_start, {11, 22}), "30 m, run-out at the end: [12, 12, 8], laps at 11 and 22");
  in.run_out = RunOutEnd::Start;
  r = SplitRebarSet(in);
  d8test::Check(r.ok && NearVec(r.bar_length, {8, 12, 12}) && NearVec(r.splice_start, {7, 18}), "30 m, run-out at the start: [8, 12, 12], laps at 7 and 18");
  SplitInput c3;
  c3.run_length = 21; c3.max_length = 10; c3.min_length = 6; c3.lap_length = 1; c3.run_out = RunOutEnd::End;
  r = SplitRebarSet(c3);
  d8test::Check(r.ok && NearVec(r.bar_length, {10, 7, 6}) && NearVec(r.splice_start, {9, 15}), "21 m with minimum 6: the end bar stops at 6, the neighbour shortens to 7");
  c3.run_out = RunOutEnd::Start;
  r = SplitRebarSet(c3);
  d8test::Check(r.ok && NearVec(r.bar_length, {6, 7, 10}) && NearVec(r.splice_start, {5, 11}), "the same run with the run-out at the start: [6, 7, 10], laps at 5 and 11");
  SplitInput c4;
  c4.run_length = 23; c4.max_length = 12; c4.min_length = 4; c4.lap_length = 1;
  r = SplitRebarSet(c4);
  d8test::Check(r.ok && NearVec(r.bar_length, {12, 12}) && NearVec(r.splice_start, {11}), "23 m: exactly two full bars, lap at 11");
  SplitInput c5;
  c5.run_length = 25; c5.max_length = 10; c5.min_length = 5; c5.lap_length = 0;
  r = SplitRebarSet(c5);
  d8test::Check(r.ok && NearVec(r.bar_length, {10, 10, 5}) && NearVec(r.splice_start, {10, 20}), "lap 0: [10, 10, 5], splices at 10 and 20");
  SplitInput c6;
  c6.run_length = 10.5; c6.max_length = 10; c6.min_length = 4; c6.lap_length = 1;
  r = SplitRebarSet(c6);
  d8test::Check(r.ok && NearVec(r.bar_length, {7.5, 4}) && NearVec(r.splice_start, {6.5}), "10.5 m: [7.5, 4], lap at 6.5");
  SplitInput one;
  one.run_length = 10; one.max_length = 10; one.min_length = 4; one.lap_length = 1;
  r = SplitRebarSet(one);
  d8test::Check(r.ok && NearVec(r.bar_length, {10}) && r.splice_start.empty(), "a run equal to the maximum stays one bar");
  one.run_length = 3;
  r = SplitRebarSet(one);
  d8test::Check(r.ok && NearVec(r.bar_length, {3}) && r.splice_start.empty(), "a run shorter than the minimum stays one bar");
  SplitInput inf;
  inf.run_length = 11; inf.max_length = 10; inf.min_length = 9; inf.lap_length = 1;
  d8test::Check(!SplitRebarSet(inf).ok, "11 m with minimum 9: two bars cover at least 17 > 11, refused");
  inf.run_length = 17;
  r = SplitRebarSet(inf);
  d8test::Check(r.ok && NearVec(r.bar_length, {9, 9}), "17 m with minimum 9 is the smallest feasible run: [9, 9]");
  SplitInput base;
  base.run_length = 30; base.max_length = 12; base.min_length = 4; base.lap_length = 1;
  SplitInput x0 = base; x0.run_length = 0;
  SplitInput x1 = base; x1.min_length = 0;
  SplitInput x2 = base; x2.max_length = 3;
  SplitInput x3 = base; x3.lap_length = -0.5;
  SplitInput x4 = base; x4.lap_length = 4;
  SplitInput x5 = base; x5.lap_length = 3.999;
  d8test::Check(!SplitRebarSet(x0).ok && !SplitRebarSet(x1).ok && !SplitRebarSet(x2).ok && !SplitRebarSet(x3).ok, "no run, no minimum, maximum below minimum, negative lap: refused");
  d8test::Check(!SplitRebarSet(x4).ok && SplitRebarSet(x5).ok, "a lap equal to the minimum bar length is refused, just below it is allowed");

  // reference over a grid
  int checked = 0, bad = 0;
  for (double mx : {6.0, 9.0, 12.0})
    for (double mn : {3.0, 5.0, 6.0})
      for (double lap : {0.0, 0.5, 1.0, 2.0}) {
        if (mn > mx || lap >= mn) continue;
        for (int q = 1; q <= 320; ++q) {
          const double L = 0.25 * q;
          int nref = 0;
          if (L > mx)
            for (int n = 2; n <= 400 && nref == 0; ++n)
              if (n * mn - (n - 1) * lap <= L && L <= n * mx - (n - 1) * lap) nref = n;
          for (RunOutEnd end : {RunOutEnd::Start, RunOutEnd::End}) {
            SplitInput g;
            g.run_length = L; g.max_length = mx; g.min_length = mn; g.lap_length = lap; g.run_out = end;
            const SplitResult s = SplitRebarSet(g);
            ++checked;
            if (L <= mx) {
              if (!(s.ok && s.bar_length.size() == 1 && s.bar_length[0] == L && s.splice_start.empty())) ++bad;
              continue;
            }
            if (nref == 0) {
              if (s.ok) ++bad;
              continue;
            }
            if (!s.ok || static_cast<int>(s.bar_length.size()) != nref || s.splice_start.size() + 1 != s.bar_length.size()) { ++bad; continue; }
            double sum = 0;
            bool inb = true;
            for (double b : s.bar_length) { sum += b; inb = inb && b >= mn - 1e-9 && b <= mx + 1e-9; }
            bool good = inb && Near(sum - (nref - 1) * lap, L, 1e-9);
            // shape: bars at the maximum, then one in between, then bars at the minimum, counted away from the run-out end
            std::vector<double> away = s.bar_length;
            if (end == RunOutEnd::Start) away.assign(s.bar_length.rbegin(), s.bar_length.rend());
            size_t i = 0;
            while (i < away.size() && Near(away[i], mx, 1e-9)) ++i;
            if (i < away.size()) ++i;  // the one in between
            while (i < away.size() && Near(away[i], mn, 1e-9)) ++i;
            good = good && i == away.size();
            double pos = 0;
            for (size_t k = 0; k + 1 < s.bar_length.size(); ++k) {
              pos += s.bar_length[k];
              good = good && Near(s.splice_start[k], pos - lap - (k == 0 ? 0 : k * 0.0), 1e-9);
              pos -= lap;
            }
            if (!good) ++bad;
          }
        }
      }
  d8test::Check(checked > 20000 && bad == 0, "grid of 3 x 3 x 4 settings x 320 run lengths x 2 run-out ends agrees with the interval reference");
  SplitInput m = base; m.run_length = 41.75;
  SplitResult a = SplitRebarSet(m);
  m.run_out = RunOutEnd::Start;
  SplitResult b = SplitRebarSet(m);
  std::vector<double> rev(a.bar_length.rbegin(), a.bar_length.rend());
  d8test::Check(a.ok && b.ok && NearVec(b.bar_length, rev), "the run-out at the start is the mirror image of the run-out at the end");
}

// D8-ARCHICAD-STRUCT-0008: layer intersection numbers split elements into groups so that only elements whose layers share a number clean up
// against each other, in addition to Building Material priority.
// Priorities: Steel 900, Concrete 800, Brick 600, Gypsum 600. Elements W1 (layer 1, Concrete), W2 (1, Brick), W3 (2, Steel), W4 (2,
// Concrete), W5 (0, Steel), W6 (0, Concrete), W7 (1, Gypsum). Groups: 1 -> W1 W2 W7; 2 -> W3 W4; layer number 0 is in no group.
// Pairs (index order): (W1,W2) Concrete beats Brick -> W1; (W1,W7) -> W1; (W2,W7) equal priority -> nobody; (W3,W4) Steel beats Concrete -> W3.
// W5/W6 (both number 0) do not clean up although their priorities differ; W1/W3 (different numbers) neither although Steel > Concrete.
// After raising Brick to 900 the pair (W1,W2) is won by W2 and (W2,W7) by W2, the pairs themselves stay the same.
D8_EXTRA_TEST(Sq21LayerIntersectionNumbersGroupTheCleanUp) {
  bim8::MaterialPriorities prio;
  prio.Add("Steel", 900); prio.Add("Concrete", 800); prio.Add("Brick", 600); prio.Add("Gypsum", 600);
  const std::vector<CrossElement> els = {{"W1", 1, "Concrete"}, {"W2", 1, "Brick"}, {"W3", 2, "Steel"}, {"W4", 2, "Concrete"}, {"W5", 0, "Steel"}, {"W6", 0, "Concrete"}, {"W7", 1, "Gypsum"}};
  const auto groups = IntersectionGroups(els);
  d8test::Check(groups.size() == 2 && groups.count(0) == 0 && groups.at(1) == std::vector<std::string>({"W1", "W2", "W7"}) && groups.at(2) == std::vector<std::string>({"W3", "W4"}), "groups: 1 -> W1 W2 W7, 2 -> W3 W4, number 0 in no group");
  std::vector<CleanUpPair> p = CleanUpPairs(els, prio);
  d8test::Check(p.size() == 4, "four pairs clean up: the three of group 1 are three pairs and one of group 2");
  const std::vector<std::vector<int>> idx = {{0, 1}, {0, 6}, {1, 6}, {2, 3}};
  const std::vector<std::string> win = {"W1", "W1", "", "W3"};
  bool same = p.size() == 4;
  for (size_t k = 0; same && k < 4; ++k) same = p[k].a == idx[k][0] && p[k].b == idx[k][1] && p[k].prevailing_id == win[k];
  d8test::Check(same, "pairs (W1,W2) -> W1, (W1,W7) -> W1, (W2,W7) -> nobody, (W3,W4) -> W3");
  prio.SetPriority("Brick", 900);
  p = CleanUpPairs(els, prio);
  d8test::Check(p.size() == 4 && p[0].prevailing_id == "W2" && p[1].prevailing_id == "W1" && p[2].prevailing_id == "W2" && p[3].prevailing_id == "W3", "Brick raised to 900: the same four pairs, (W1,W2) and (W2,W7) won by W2");
  std::vector<CrossElement> moved = els;
  moved[1].layer_number = 2;
  p = CleanUpPairs(moved, prio);
  bool has01 = false, has12 = false;
  for (const CleanUpPair& q : p) { has01 = has01 || (q.a == 0 && q.b == 1); has12 = has12 || (q.a == 1 && q.b == 2); }
  d8test::Check(!has01 && has12, "W2 moved to layer number 2: it no longer cleans up with W1 but now with W3");
  CrossElement same_mat1{"A", 3, "Brick"}, same_mat2{"B", 3, "Brick"}, unknown{"C", 3, "Glass"};
  p = CleanUpPairs({same_mat1, same_mat2, unknown}, prio);
  d8test::Check(p.size() == 3 && p[0].prevailing_id.empty() && p[1].prevailing_id.empty() && p[2].prevailing_id.empty(), "same material, or a material without priority: they clean up, nobody prevails");
  d8test::Check(CleanUpPairs({}, prio).empty() && CleanUpPairs({same_mat1}, prio).empty(), "no elements or one element: no pair");

  // brute-force reference over generated element lists
  std::map<std::string, int> value = {{"Steel", 900}, {"Concrete", 800}, {"Brick", 900}, {"Gypsum", 600}};
  uint32_t seed = 12345;
  auto next = [&]() { seed = seed * 1664525u + 1013904223u; return seed >> 16; };
  const char* mats[5] = {"Steel", "Concrete", "Brick", "Gypsum", "Glass"};
  int bad = 0, total_pairs = 0;
  for (int trial = 0; trial < 300; ++trial) {
    std::vector<CrossElement> v;
    const int n = 2 + static_cast<int>(next() % 7);
    for (int i = 0; i < n; ++i) v.push_back({"E" + std::to_string(i), static_cast<int>(next() % 4), mats[next() % 5]});
    std::vector<CleanUpPair> got = CleanUpPairs(v, prio);
    size_t at = 0;
    for (int i = 0; i < n; ++i)
      for (int j = i + 1; j < n; ++j) {
        const CrossElement& A = v[static_cast<size_t>(i)];
        const CrossElement& B = v[static_cast<size_t>(j)];
        if (A.layer_number != B.layer_number || A.layer_number == 0) continue;
        ++total_pairs;
        std::string w;
        if (value.count(A.material) && value.count(B.material) && value[A.material] != value[B.material]) w = value[A.material] > value[B.material] ? A.id : B.id;
        if (at >= got.size() || got[at].a != i || got[at].b != j || got[at].prevailing_id != w) ++bad;
        ++at;
      }
    if (at != got.size()) ++bad;
  }
  d8test::Check(bad == 0 && total_pairs > 200, "300 generated element lists agree with the brute-force pair and winner rule");
}
