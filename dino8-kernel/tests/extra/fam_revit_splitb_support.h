// Shared check of the census33 family: CheckClause runs every table case of one clause of one Register row through the
// calculator the case names and compares with the expected numbers computed by the Python oracle (data/fam_revit_splitb_data.h).
// Nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

#include "data/fam_revit_splitb_data.h"
#include "dino8/kernel/revit_splitb.h"
#include "fam_harness.h"
#include "fam_revit_splitb_types.h"
#include "test_registry.h"

namespace fam_revit_splitb {

namespace k = dino8::kernel::revit_splitb;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

inline std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}

inline bool Close(double got, double want, double tol) {
  if (tol < 0) return std::fabs(got - want) <= -tol * std::fabs(want) + 1e-14;
  return std::fabs(got - want) <= tol;
}

inline std::vector<double> Tail(const std::vector<double>& a, std::size_t from) { return std::vector<double>(a.begin() + static_cast<std::ptrdiff_t>(from), a.end()); }

// Calls the named calculator with the case numbers. The generator writes the right number of arguments for each name.
inline k::Calc Invoke(const std::string& fn, const std::vector<double>& a) {
  if (fn == "BeamGeometry") return k::BeamGeometry(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
  if (fn == "CountBySpacing") return k::CountBySpacing(a[0], a[1]);
  if (fn == "RebarRun") return k::RebarRun(a[0], a[1], a[2]);
  if (fn == "BarsPerLayer") return k::BarsPerLayer(a[0], a[1], a[2]);
  if (fn == "DevelopedLength") return k::DevelopedLength(a[0], Tail(a, 1));
  if (fn == "StirrupLegs") return k::StirrupLegs(a[0], a[1], a[2], a[3]);
  if (fn == "BarGroupTotals") return k::BarGroupTotals(a[0], Tail(a, 1));
  if (fn == "SplitBarSet") return k::SplitBarSet(a[0], a[1], a[2]);
  if (fn == "StockSplit") return k::StockSplit(a[0], a[1], a[2]);
  if (fn == "PrismVolume") return k::PrismVolume(a[0], a[1], a[2]);
  if (fn == "PlanVolume") return k::PlanVolume(a[0], Tail(a, 1));
  if (fn == "SlantAngle") return k::SlantAngle(a[0], a[1]);
  if (fn == "BoltGrid") return k::BoltGrid(a[0], a[1], a[2], a[3], a[4]);
  if (fn == "RotatedExtent") return k::RotatedExtent(a[0], a[1], a[2]);
  if (fn == "JustifiedElevations") return k::JustifiedElevations(a[0], a[1], a[2]);
  if (fn == "SupportConstraints") return k::SupportConstraints(a[0]);
  if (fn == "CoverForExposure") return k::CoverForExposure(a[0]);
  if (fn == "DuctGeometry") return k::DuctGeometry(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8]);
  if (fn == "DarcyLoss") return k::DarcyLoss(a[0], a[1], a[2], a[3], a[4], a[5]);
  if (fn == "WaterDensity") return k::WaterDensity(a[0]);
  if (fn == "PipeFall") return k::PipeFall(a[0], a[1]);
  if (fn == "BreakRun") return k::BreakRun(a[0], a[1]);
  if (fn == "RotateDirection") return k::RotateDirection(a[0], a[1], a[2]);
  if (fn == "ShareFlow") return k::ShareFlow(a[0], Tail(a, 1));
  if (fn == "SumLoads") return k::SumLoads(a);
  if (fn == "PanelTotals") return k::PanelTotals(a);
  if (fn == "DemandLoad") return k::DemandLoad(a[0], a[1], a[2]);
  if (fn == "ClassDemand") return k::ClassDemand(a[0], a[1]);
  if (fn == "RatingCheck") return k::RatingCheck(a[0], a[1], a[2], a[3]);
  if (fn == "WireByAmpacity") return k::WireByAmpacity(a[0]);
  if (fn == "ConduitFill") return k::ConduitFill(a[0], a[1], a[2]);
  if (fn == "ZoneArea") return k::ZoneArea(a);
  if (fn == "SplitSpace") return k::SplitSpace(a[0], a[1], a[2], a[3], a[4], a[5]);
  if (fn == "ParallelRun") return k::ParallelRun(a[0], a[1], a[2], a[3], a[4]);
  if (fn == "ShortestRoute") return k::ShortestRoute(a);
  if (fn == "FixtureUnits") return k::FixtureUnits(a);
  if (fn == "HeadCount") return k::HeadCount(a[0], a[1]);
  if (fn == "RiserLengths") return k::RiserLengths(a[0], a[1], a[2], a[3], a[4], a[5]);
  if (fn == "ElementCarbon") return k::ElementCarbon(a[0], a[1], a[2]);
  if (fn == "LevelTotals") return k::LevelTotals(a);
  if (fn == "Distance3") return k::Distance3(a[0], a[1], a[2], a[3], a[4], a[5]);
  if (fn == "PointSourceIlluminance") return k::PointSourceIlluminance(a[0], a[1], a[2]);
  if (fn == "FaceAreaNormal") return k::FaceAreaNormal(a);
  if (fn == "BoxSurfaceAreas") return k::BoxSurfaceAreas(a[0], a[1], a[2]);
  if (fn == "OpeningAreas") return k::OpeningAreas(a[0], a[1], a[2]);
  if (fn == "SteadyLoad") return k::SteadyLoad(a[0], a[1], a[2], Tail(a, 3));
  if (fn == "LegendRange") return k::LegendRange(a);
  if (fn == "OverlappingPairs") return k::OverlappingPairs(a);
  return k::Refuse("unknown calculator in the table");
}

// Runs the cases of one clause of one row; the clause must have at least one case.
inline void CheckClause(const char* row, const char* clause) {
  int n = 0;
  for (const CalcCase& c : k_cases) {
    if (std::string(c.row) != row || std::string(c.clause) != clause) continue;
    ++n;
    const k::Calc r = Invoke(c.fn, c.in);
    if (c.refuse) {
      Ck(!r.ok, row, c.label, "the input is refused");
      Ck(!r.message.empty(), row, c.label, "a refusal carries a message");
      Ck(r.v.empty(), row, c.label, "a refusal returns no numbers");
      continue;
    }
    Ck(r.ok, row, c.label, "the input is accepted");
    Ck(r.message.empty(), row, c.label, "an accepted input has no message");
    Ck(r.v.size() == c.want.size(), row, c.label, "result size: got " + std::to_string(r.v.size()) + ", want " + std::to_string(c.want.size()));
    for (std::size_t i = 0; i < r.v.size() && i < c.want.size(); ++i)
      Ck(Close(r.v[i], c.want[i], c.tol), row, c.label, "number " + std::to_string(i) + ": got " + Num(r.v[i]) + ", want " + Num(c.want[i]));
  }
  Ck(n > 0, row, clause, "the clause has cases");
}

}  // namespace fam_revit_splitb
