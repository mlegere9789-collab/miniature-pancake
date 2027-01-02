// SQ21 bim: structural rules written from plain arithmetic and the cited Register statements (header only, standard library plus the
// kernel's own bimdoc schedule engine and material priority list).
//   - splice positions of staggered bars (stagger length = lap length x stagger multiplier, per-splice position setting)
//   - end extension of a beam (the end point moves along the axis, the start stays)
//   - a structural framing schedule built on the ordinary category schedule engine
//   - splitting one long rebar set into spliced sets by a maximum and a minimum bar length with a run-out end
//   - element groups of the layer intersection numbers and the clean-up partners inside a group
#pragma once

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/bim10_misc.h"
#include "dino8/kernel/bim8_misc.h"
#include "dino8/kernel/bimdoc_calc.h"
#include "dino8/kernel/struct_calc.h"

namespace dino8 {
namespace kernel {
namespace sq21 {

// ---------------------------------------------------------------------------------------------------------------------------
// Staggered splices. The stagger length is lap length x stagger multiplier of the splice type. The lap of bar k starts at the splice
// position of that bar, measured from the start of the bar: the splice position setting of the set plus the stagger offset of the
// bar (Alternating: every second bar is offset by one stagger length, so adjacent bars always differ by the stagger length;
// Progressive: bar k is offset by k stagger lengths). A per-splice position replaces the computed position of that one bar. Every lap
// has to lie on its bar: 0 <= position and position + lap <= bar length (both ends included). Anything invalid gives ok = false.
enum class StaggerPattern { Alternating, Progressive };
struct SpliceSetInput {
  int bars = 0;
  double bar_length = 0;
  double lap_length = 0;
  double stagger_multiplier = 0;
  double base_position = 0;
  StaggerPattern pattern = StaggerPattern::Alternating;
  std::map<int, double> position_override;  // bar index (0-based) -> position of that splice on its bar
};
struct SplicePlacement {
  bool ok = false;
  double stagger = 0;
  std::vector<double> position;  // lap start on every bar
};
inline SplicePlacement PlaceSplices(const SpliceSetInput& in) {
  SplicePlacement out;
  if (in.bars < 1 || !(in.bar_length > 0) || !(in.lap_length > 0) || !(in.stagger_multiplier >= 0)) return out;
  for (const auto& kv : in.position_override)
    if (kv.first < 0 || kv.first >= in.bars) return out;
  out.stagger = in.lap_length * in.stagger_multiplier;
  for (int k = 0; k < in.bars; ++k) {
    double p = in.base_position + (in.pattern == StaggerPattern::Alternating ? (k % 2) : k) * out.stagger;
    auto o = in.position_override.find(k);
    if (o != in.position_override.end()) p = o->second;
    if (!(p >= 0) || p + in.lap_length > in.bar_length) return SplicePlacement();
    out.position.push_back(p);
  }
  out.ok = true;
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------
// End extension of a beam: the end point moves along the beam axis away from the start by the extension (a negative extension
// shortens the beam); the start stays. A beam of no length has no axis and a result of no length or less is refused.
struct Pt3 {
  double x = 0, y = 0, z = 0;
};
struct BeamEnds {
  bool ok = false;
  Pt3 start, end;
  double length = 0;
};
inline BeamEnds ExtendBeamEnd(const Pt3& start, const Pt3& end, double end_extension) {
  BeamEnds r;
  const double dx = end.x - start.x, dy = end.y - start.y, dz = end.z - start.z;
  const double len = std::sqrt(dx * dx + dy * dy + dz * dz);
  if (!(len > 0)) return r;
  const double nl = len + end_extension;
  if (!(nl > 0)) return r;
  r.start = start;
  r.end = {start.x + dx / len * nl, start.y + dy / len * nl, start.z + dz / len * nl};
  r.length = nl;
  r.ok = true;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Structural framing schedule: the beams become records of the category "Structural Framing" with the fields Mark, Section Type, Cut
// Length, Volume, Start Level Offset and End Level Offset, and the ordinary schedule engine (filters, sorting, totals) does the rest.
struct BeamSpec {
  std::string mark, section_type;
  FramingMember member;  // length, extensions, cutbacks, section area
  double start_level_offset = 0, end_level_offset = 0;
};
inline bimdoc::Record BeamRecord(const BeamSpec& b) {
  const FramingQuantities q = ComputeFraming(b.member);
  bimdoc::Record r;
  r["Category"] = bimdoc::Value::Of("Structural Framing");
  r["Mark"] = bimdoc::Value::Of(b.mark);
  r["Section Type"] = bimdoc::Value::Of(b.section_type);
  r["Cut Length"] = bimdoc::Value::Of(q.cut_length);
  r["Volume"] = bimdoc::Value::Of(q.volume);
  r["Start Level Offset"] = bimdoc::Value::Of(b.start_level_offset);
  r["End Level Offset"] = bimdoc::Value::Of(b.end_level_offset);
  return r;
}
inline std::vector<bimdoc::Record> BeamRecords(const std::vector<BeamSpec>& beams) {
  std::vector<bimdoc::Record> out;
  for (const BeamSpec& b : beams) out.push_back(BeamRecord(b));
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Splitting a rebar set. A run of `run_length` is covered by bars of at most `max_length` and at least `min_length` that overlap their
// neighbour by `lap_length`. The number of bars is the smallest that covers the run; the bars are made as long as allowed, and the
// shortfall is taken from the run-out end: the bar at the run-out end is shortened first (down to the minimum), then its neighbour, and so on.
// A run that one bar covers stays one bar. Bars are listed from the start of the run; splice_start[i] is where the lap between bar i
// and bar i + 1 begins.
enum class RunOutEnd { Start, End };
struct SplitInput {
  double run_length = 0, max_length = 0, min_length = 0, lap_length = 0;
  RunOutEnd run_out = RunOutEnd::End;
};
struct SplitResult {
  bool ok = false;
  std::vector<double> bar_length;
  std::vector<double> splice_start;
};
inline SplitResult SplitRebarSet(const SplitInput& in) {
  SplitResult r;
  const double L = in.run_length, mx = in.max_length, mn = in.min_length, lap = in.lap_length;
  if (!(L > 0) || !(mn > 0) || !(mx >= mn) || !(lap >= 0) || !(lap < mn)) return r;
  if (L <= mx) {
    r.bar_length.push_back(L);
    r.ok = true;
    return r;
  }
  int n = 2;  // the run needs more than one bar; take the smallest count whose longest bars cover it
  while (n * mx - (n - 1) * lap < L) ++n;
  double excess = n * mx - (n - 1) * lap - L;
  if (excess > n * (mx - mn)) return r;  // even all bars at the minimum are too long for the run
  r.bar_length.assign(static_cast<size_t>(n), mx);
  for (int step = 0; step < n && excess > 0; ++step) {
    const int idx = in.run_out == RunOutEnd::End ? n - 1 - step : step;
    const double take = std::min(excess, mx - mn);
    r.bar_length[static_cast<size_t>(idx)] -= take;
    excess -= take;
  }
  double start = 0;
  for (int i = 0; i + 1 < n; ++i) {
    start += r.bar_length[static_cast<size_t>(i)] - lap;
    r.splice_start.push_back(start);
  }
  r.ok = true;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Layer intersection numbers. Elements are put in groups by the intersection number of their layer; the number 0 puts an element in no
// group (it never cleans up with anything). Two elements clean up against each other only when they share a group, and the Building
// Material priority then decides which one prevails (equal priorities: neither prevails).
struct CrossElement {
  std::string id;
  int layer_number = 0;
  std::string material;
};
struct CleanUpPair {
  int a = 0, b = 0;           // element indexes, a < b
  std::string prevailing_id;  // "" when the priorities are equal or unknown
};
inline std::map<int, std::vector<std::string>> IntersectionGroups(const std::vector<CrossElement>& els) {
  std::map<int, std::vector<std::string>> g;
  for (const CrossElement& e : els)
    if (e.layer_number != 0) g[e.layer_number].push_back(e.id);
  return g;
}
inline std::vector<CleanUpPair> CleanUpPairs(const std::vector<CrossElement>& els, const bim8::MaterialPriorities& prio) {
  std::vector<CleanUpPair> out;
  for (size_t i = 0; i < els.size(); ++i)
    for (size_t j = i + 1; j < els.size(); ++j) {
      if (!bim10::ElementsConnect(els[i].layer_number, els[j].layer_number)) continue;
      CleanUpPair p;
      p.a = static_cast<int>(i);
      p.b = static_cast<int>(j);
      const std::string w = prio.Prevailing(els[i].material, els[j].material);
      if (!w.empty()) p.prevailing_id = w == els[i].material ? els[i].id : els[j].id;
      out.push_back(p);
    }
  return out;
}

}  // namespace sq21
}  // namespace kernel
}  // namespace dino8
