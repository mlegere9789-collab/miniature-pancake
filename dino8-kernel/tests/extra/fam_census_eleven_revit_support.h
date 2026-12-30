// Shared checks of the census-eleven revit family (lane census11): one function per kind of table, each looping over the cases of one Register row's
// clause. Expected values are in data/fam_census_eleven_revit_data.h (Python oracle in tools/xo/family_harness/gen_census11.py); nothing here computes an
// expectation from the code under test. A case with an empty `want` expects the function to refuse (report not ok).
#pragma once

#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/bim3_calc.h"
#include "dino8/kernel/sq15_bim_calc.h"
#include "dino8/kernel/sq28_revit_runs.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_census_eleven_revit {

namespace rr = dino8::kernel::revit_runs;
namespace s15 = dino8::kernel::sq15;
namespace b3 = dino8::kernel::bim3;

struct Case {
  const char* label;
  std::vector<double> in;
  std::vector<double> want;  // empty: the call must be refused
  double tol;
};

struct FixCase {
  const char* label;
  std::vector<std::pair<std::string, int>> fixtures;
  std::vector<s15::FixtureUnitEntry> units;
  std::vector<s15::DemandPoint> demand;
  bool ok;
  double total_units;
  double flow;
  double tol;
};

inline std::string Key(const char* clause, const std::string& what) { return std::string(clause) + " " + what; }

// Compares a computed vector with a case's expectation, or checks the refusal.
inline void CompareVector(const char* row, const char* clause, const Case& c, bool ok, const std::vector<double>& got) {
  if (c.want.empty()) {
    d8test::Check(!ok, famh::Where(row, c.label, Key(clause, "is refused").c_str()).c_str());
    return;
  }
  d8test::Check(ok, famh::Where(row, c.label, Key(clause, "is accepted").c_str()).c_str());
  d8test::Check(got.size() == c.want.size(), famh::Where(row, c.label, Key(clause, "has the expected number of values").c_str()).c_str());
  if (got.size() != c.want.size()) return;
  for (std::size_t i = 0; i < got.size(); ++i) famh::CheckNumber(row, c.label, Key(clause, "value " + std::to_string(i)), got[i], c.want[i], c.tol);
}

// in = {current, length, volts, phases, limit percent, resistivity, area 0, area 1, ...}; want = {index, drop volts, drop percent}
inline void CheckWire(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const std::vector<double> areas(c.in.begin() + 6, c.in.end());
    const b3::WireChoice w = b3::SizeWireByDrop(c.in[0], c.in[1], c.in[2], static_cast<int>(c.in[3]), c.in[4], areas, c.in[5]);
    CompareVector(row, clause, c, w.ok, {static_cast<double>(w.index), w.drop_volts, w.drop_percent});
  }
}

inline void CheckFixtureFlow(const char* row, const char* clause, const std::vector<FixCase>& cases) {
  for (const FixCase& c : cases) {
    const s15::FixtureFlow f = s15::FlowFromFixtureUnits(c.fixtures, c.units, c.demand);
    d8test::Check(f.ok == c.ok, famh::Where(row, c.label, Key(clause, "accepted or refused as expected").c_str()).c_str());
    d8test::Check(f.error.empty() == c.ok, famh::Where(row, c.label, Key(clause, "a refusal carries a message and an acceptance none").c_str()).c_str());
    if (!c.ok) {
      d8test::Check(f.flow == 0.0, famh::Where(row, c.label, Key(clause, "a refusal reports no flow").c_str()).c_str());
      continue;
    }
    famh::CheckNumber(row, c.label, Key(clause, "total units"), f.total_units, c.total_units, 1e-12);
    famh::CheckNumber(row, c.label, Key(clause, "flow"), f.flow, c.flow, c.tol);
  }
}

// in = {flow, limit, diameter 0, diameter 1, ...}; want = {index}
inline void CheckPipePick(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const std::vector<double> d(c.in.begin() + 2, c.in.end());
    const int got = s15::SelectPipeSizeForFlow(c.in[0], c.in[1], d);
    famh::CheckNumber(row, c.label, Key(clause, "chosen index"), static_cast<double>(got), c.want[0], 0.0);
  }
}

inline std::vector<s15::DrainSlopeRule> Rules(const std::vector<double>& v, std::size_t from, std::size_t count) {
  std::vector<s15::DrainSlopeRule> r;
  for (std::size_t i = 0; i < count; ++i) r.push_back(s15::DrainSlopeRule{v[from + 2 * i], v[from + 2 * i + 1]});
  return r;
}

// in = {diameter, plan length, z upstream, z downstream, limit 0, min 0, limit 1, min 1, ...}; want = {ok, slope, minimum, violates} (all four are compared,
// a run that is not judged reads slope 0 and, when no rule applies, minimum -1)
inline void CheckDrain(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const std::vector<s15::DrainSlopeRule> rules = Rules(c.in, 4, (c.in.size() - 4) / 2);
    const s15::DrainCheck k = s15::CheckDrainRun(rules, s15::DrainRun{c.in[0], c.in[1], c.in[2], c.in[3]});
    d8test::Check(k.ok == (c.want[0] != 0.0), famh::Where(row, c.label, Key(clause, "judged or not as expected").c_str()).c_str());
    d8test::Check(k.violates == (c.want[3] != 0.0), famh::Where(row, c.label, Key(clause, "violation flag").c_str()).c_str());
    famh::CheckNumber(row, c.label, Key(clause, "slope"), k.slope, c.want[1], c.tol);
    famh::CheckNumber(row, c.label, Key(clause, "minimum"), k.minimum, c.want[2], c.tol);
  }
}

// in = {diameter, limit 0, min 0, limit 1, min 1, ...}; want = {minimum}
inline void CheckMinSlope(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const std::vector<s15::DrainSlopeRule> rules = Rules(c.in, 1, (c.in.size() - 1) / 2);
    famh::CheckNumber(row, c.label, Key(clause, "minimum slope"), s15::MinimumDrainSlope(rules, c.in[0]), c.want[0], c.tol);
  }
}

// in = {rule count, limit, min, ... (count pairs), then runs (diameter, plan length, z up, z down)}; want = {count, positions...}
inline void CheckDrainViolations(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const std::size_t n = static_cast<std::size_t>(c.in[0]);
    const std::vector<s15::DrainSlopeRule> rules = Rules(c.in, 1, n);
    std::vector<s15::DrainRun> runs;
    for (std::size_t i = 1 + 2 * n; i + 3 < c.in.size(); i += 4) runs.push_back(s15::DrainRun{c.in[i], c.in[i + 1], c.in[i + 2], c.in[i + 3]});
    const std::vector<int> got = s15::DrainViolations(rules, runs);
    d8test::Check(static_cast<double>(got.size()) == c.want[0], famh::Where(row, c.label, Key(clause, "number of violating runs").c_str()).c_str());
    for (std::size_t i = 0; i < got.size() && i + 1 < c.want.size(); ++i)
      famh::CheckNumber(row, c.label, Key(clause, "position " + std::to_string(i)), static_cast<double>(got[i]), c.want[i + 1], 0.0);
  }
}

// in = triples (op, a, b): op 0 Add(a), 1 Remove(a), 2 IsSteep(a) with the default limit (b = 0) or the limit b; want = one 0/1 per op, then the final list
inline void CheckSlopeList(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    s15::SlopeList list;
    const std::size_t ops = c.in.size() / 3;
    for (std::size_t i = 0; i < ops; ++i) {
      const int op = static_cast<int>(c.in[3 * i]);
      const double a = c.in[3 * i + 1], b = c.in[3 * i + 2];
      bool r = false;
      if (op == 0) r = list.Add(a);
      else if (op == 1) r = list.Remove(a);
      else r = b == 0.0 ? s15::SlopeList::IsSteep(a) : s15::SlopeList::IsSteep(a, b);
      d8test::Check(r == (c.want[i] != 0.0), famh::Where(row, c.label, Key(clause, "result of step " + std::to_string(i)).c_str()).c_str());
    }
    const std::vector<double>& v = list.Values();
    d8test::Check(v.size() == c.want.size() - ops, famh::Where(row, c.label, Key(clause, "size of the final list").c_str()).c_str());
    for (std::size_t i = 0; i < v.size() && ops + i < c.want.size(); ++i)
      famh::CheckNumber(row, c.label, Key(clause, "list value " + std::to_string(i)), v[i], c.want[ops + i], c.tol);
  }
}

// in = {start elevation, plan length, slope, direction (0 up, 1 down)}; want = {end elevation, signed slope}
inline void CheckSlopeRun(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const rr::SlopedRun r = rr::SlopeRun(c.in[0], c.in[1], c.in[2], c.in[3] == 0.0 ? rr::SlopeDirection::Up : rr::SlopeDirection::Down);
    CompareVector(row, clause, c, r.ok, {r.end_elevation, r.signed_slope});
    if (c.want.empty()) d8test::Check(r.end_elevation == 0.0 && r.signed_slope == 0.0, famh::Where(row, c.label, Key(clause, "a refusal reports zeros").c_str()).c_str());
  }
}

// in = {reference (0 bottom, 1 middle, 2 top), elevation, height}; want = {bottom, middle, top}; `field` picks the output the row claims
inline void CheckElevField(const char* row, const char* clause, const std::vector<Case>& cases, int field) {
  for (const Case& c : cases) {
    const rr::ElevationRef ref = c.in[0] == 0.0 ? rr::ElevationRef::Bottom : c.in[0] == 1.0 ? rr::ElevationRef::Middle : rr::ElevationRef::Top;
    const rr::DuctElevations e = rr::ElevationsFromReference(ref, c.in[1], c.in[2]);
    const double got = field == 0 ? e.bottom : field == 1 ? e.middle : e.top;
    if (c.want.empty()) {
      CompareVector(row, clause, c, e.ok, {});
      d8test::Check(got == 0.0, famh::Where(row, c.label, Key(clause, "a refusal reports zero").c_str()).c_str());
      continue;
    }
    d8test::Check(e.ok, famh::Where(row, c.label, Key(clause, "is accepted").c_str()).c_str());
    famh::CheckNumber(row, c.label, Key(clause, "elevation"), got, c.want[static_cast<std::size_t>(field)], c.tol);
  }
}
inline void CheckElevBottom(const char* row, const char* clause, const std::vector<Case>& cases) { CheckElevField(row, clause, cases, 0); }
inline void CheckElevMiddle(const char* row, const char* clause, const std::vector<Case>& cases) { CheckElevField(row, clause, cases, 1); }
inline void CheckElevTop(const char* row, const char* clause, const std::vector<Case>& cases) { CheckElevField(row, clause, cases, 2); }

// in = {option, depth (or width), origin, extra}; want = {shift}
inline void CheckZShift(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const rr::JustifiedShift s = rr::ZShift(static_cast<rr::ZJustification>(static_cast<int>(c.in[0])), c.in[1], c.in[2], c.in[3]);
    CompareVector(row, clause, c, s.ok, {s.shift});
  }
}
inline void CheckYShift(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const rr::JustifiedShift s = rr::YShift(static_cast<rr::YJustification>(static_cast<int>(c.in[0])), c.in[1], c.in[2], c.in[3]);
    CompareVector(row, clause, c, s.ok, {s.shift});
  }
}

// in = {y option, z option, width, depth, y origin, z origin, y extra, z extra}; want = {dy, dz}
inline void CheckPlace(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    const rr::SectionPlacement p = rr::PlaceSection(static_cast<rr::YJustification>(static_cast<int>(c.in[0])), static_cast<rr::ZJustification>(static_cast<int>(c.in[1])), c.in[2], c.in[3],
                                                    c.in[4], c.in[5], c.in[6], c.in[7]);
    CompareVector(row, clause, c, p.ok, {p.dy, p.dz});
  }
}

}  // namespace fam_census_eleven_revit
