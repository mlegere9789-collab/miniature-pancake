// Tests of the MEP and structural closed forms of include/dino8/kernel/sq15_bim_calc.h for the Register rows D8-REVIT-SYS-0006 (duct insulation and lining),
// D8-REVIT-SYS-0023 (pipe insulation), D8-REVIT-SYS-0063 (drainage slope by pipe size), D8-REVIT-SYS-0087 (selectable slope list), D8-REVIT-SYS-0062 (fixture
// units to flow and size) and D8-REVIT-STRUCT-0039 (rebar bend diameters). Expected values are geometry (areas of rectangles, circles and flat ovals, cylindrical
// conduction R = ln(r2/r1)/(2 pi k)) and arithmetic worked out by hand; the irrational numbers were computed with a separate python line, outside the code under test.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/sq15_bim_calc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq15;

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
constexpr double kPi = 3.14159265358979323846;

DuctWrapInput Duct(DuctShape s, double w, double h, WrapKind k, double t, double len = 1.0, double lambda = 0.04, double rho = 30.0) {
  DuctWrapInput d;
  d.shape = s;
  d.width = w;
  d.height = h;
  d.kind = k;
  d.thickness = t;
  d.material = {"mineral wool", lambda, rho};
  d.length = len;
  return d;
}

// D8-REVIT-SYS-0006: "Add insulation or lining to a duct with thickness and material."
// Rectangular 600 x 400, insulation 50 mm, k = 0.04 W/mK, density 30, length 10: external 0.7 x 0.5 (size + 2 x thickness, the row's own sketch), clear size unchanged 0.6 x 0.4
// (0.24 m2), layer = 0.35 - 0.24 = 0.11 m2, volume 1.1, mass 33, flat resistance 0.05 / 0.04 = 1.25. Lining 100 mm on the same duct: external unchanged, clear 0.4 x 0.2 (0.08),
// layer 0.24 - 0.08 = 0.16; 200 mm (2t = the short side) is refused, 199 mm is fine. Round 0.3, insulation 25 mm, length 2: outer 0.35, layer pi/4 (0.35^2 - 0.3^2) = 0.025525440310417,
// volume 0.051050880620834, per-metre resistance ln(0.35/0.3)/(2 pi 0.04) = 0.613346066887107; lining 25 mm: clear diameter 0.25 (0.049087385212340 m2), layer 0.021598449493430,
// resistance ln(0.3/0.25)/(2 pi 0.04) = 0.725434424899190. Flat oval 600 x 300 (area 0.3 x 0.3 + pi 0.3^2/4 = 0.160685834705770): insulation 50 mm: outer 0.7 x 0.4 (0.245663706143592),
// layer 0.084977871437821; lining 50 mm: clear 0.5 x 0.2 (0.091415926535898), layer 0.069269908169872. Refused: thickness <= 0, size <= 0, conductivity <= 0, negative density or
// length. The round resistance is 0 for other shapes.
D8_EXTRA_TEST(Sq15DuctInsulationAndLiningFromThicknessAndMaterial) {
  const DuctWrapResult r = WrapDuct(Duct(DuctShape::Rectangular, 0.6, 0.4, WrapKind::Insulation, 0.05, 10.0));
  d8test::Check(r.ok && Near(r.outer_width, 0.7) && Near(r.outer_height, 0.5) && Near(r.free_width, 0.6) && Near(r.free_height, 0.4) && Near(r.free_area, 0.24), "duct wrap: insulation adds twice its thickness to the outside, the clear size stays");
  d8test::Check(Near(r.layer_area, 0.11) && Near(r.volume, 1.1) && Near(r.mass, 33.0) && Near(r.flat_resistance, 1.25) && r.round_resistance_per_m == 0.0, "duct wrap: layer 0.11 m2, volume 1.1 m3, mass 33 kg, resistance 1.25");
  const DuctWrapResult l = WrapDuct(Duct(DuctShape::Rectangular, 0.6, 0.4, WrapKind::Lining, 0.1, 10.0));
  d8test::Check(l.ok && Near(l.outer_width, 0.6) && Near(l.outer_height, 0.4) && Near(l.free_width, 0.4) && Near(l.free_height, 0.2) && Near(l.free_area, 0.08) && Near(l.layer_area, 0.16) && Near(l.volume, 1.6) && Near(l.mass, 48.0), "duct wrap: lining takes twice its thickness off the clear size, the outside stays");
  d8test::Check(!WrapDuct(Duct(DuctShape::Rectangular, 0.6, 0.4, WrapKind::Lining, 0.2)).ok && WrapDuct(Duct(DuctShape::Rectangular, 0.6, 0.4, WrapKind::Lining, 0.199)).ok && !WrapDuct(Duct(DuctShape::Round, 0.3, 0, WrapKind::Lining, 0.15)).ok && WrapDuct(Duct(DuctShape::Round, 0.3, 0, WrapKind::Lining, 0.149)).ok && WrapDuct(Duct(DuctShape::Rectangular, 0.6, 0.4, WrapKind::Insulation, 0.5)).ok, "duct wrap: a lining as thick as half the short side is refused, insulation has no such limit");
  const DuctWrapResult ri = WrapDuct(Duct(DuctShape::Round, 0.3, 99.0, WrapKind::Insulation, 0.025, 2.0));
  d8test::Check(ri.ok && Near(ri.outer_width, 0.35) && Near(ri.outer_height, 0.35) && Near(ri.free_area, kPi * 0.09 / 4.0, 1e-15) && Near(ri.layer_area, 0.025525440310417, 1e-15) && Near(ri.volume, 0.051050880620834, 1e-15) && Near(ri.round_resistance_per_m, 0.613346066887107, 1e-12) && Near(ri.flat_resistance, 0.625), "duct wrap: round insulation");
  const DuctWrapResult rl = WrapDuct(Duct(DuctShape::Round, 0.3, 0, WrapKind::Lining, 0.025, 2.0));
  d8test::Check(rl.ok && Near(rl.free_width, 0.25) && Near(rl.outer_width, 0.3) && Near(rl.free_area, 0.049087385212340, 1e-15) && Near(rl.layer_area, 0.021598449493430, 1e-15) && Near(rl.round_resistance_per_m, 0.725434424899190, 1e-12), "duct wrap: round lining");
  const DuctWrapResult oi = WrapDuct(Duct(DuctShape::Oval, 0.6, 0.3, WrapKind::Insulation, 0.05));
  const DuctWrapResult ol = WrapDuct(Duct(DuctShape::Oval, 0.6, 0.3, WrapKind::Lining, 0.05));
  d8test::Check(oi.ok && Near(oi.free_area, 0.160685834705770, 1e-15) && Near(oi.outer_width, 0.7) && Near(oi.outer_height, 0.4) && Near(oi.layer_area, 0.084977871437821, 1e-15) && ol.ok && Near(ol.free_width, 0.5) && Near(ol.free_height, 0.2) && Near(ol.free_area, 0.091415926535898, 1e-15) && Near(ol.layer_area, 0.069269908169872, 1e-15) && oi.round_resistance_per_m == 0.0, "duct wrap: flat oval insulation and lining");
  const DuctWrapResult ov = WrapDuct(Duct(DuctShape::Oval, 0.3, 0.6, WrapKind::Insulation, 0.05));
  d8test::Check(ov.ok && Near(ov.layer_area, 0.084977871437821, 1e-15), "duct wrap: a vertical oval has the same layer as the horizontal one");
  const DuctWrapResult z = WrapDuct(Duct(DuctShape::Rectangular, 0.6, 0.4, WrapKind::Insulation, 0.05, 0.0, 0.04, 0.0));
  d8test::Check(z.ok && z.volume == 0.0 && z.mass == 0.0 && Near(z.layer_area, 0.11), "duct wrap: zero length and zero density give zero volume and mass");
  d8test::Check(!WrapDuct(Duct(DuctShape::Rectangular, 0.6, 0.4, WrapKind::Insulation, 0.0)).ok && !WrapDuct(Duct(DuctShape::Rectangular, 0.6, 0.4, WrapKind::Insulation, -0.05)).ok && !WrapDuct(Duct(DuctShape::Rectangular, 0.0, 0.4, WrapKind::Insulation, 0.05)).ok && !WrapDuct(Duct(DuctShape::Rectangular, 0.6, 0.0, WrapKind::Insulation, 0.05)).ok && !WrapDuct(Duct(DuctShape::Round, 0.0, 0.0, WrapKind::Insulation, 0.05)).ok && !WrapDuct(Duct(DuctShape::Rectangular, 0.6, 0.4, WrapKind::Insulation, 0.05, 1.0, 0.0)).ok && !WrapDuct(Duct(DuctShape::Rectangular, 0.6, 0.4, WrapKind::Insulation, 0.05, 1.0, 0.04, -1.0)).ok && !WrapDuct(Duct(DuctShape::Rectangular, 0.6, 0.4, WrapKind::Insulation, 0.05, -1.0)).ok, "duct wrap: bad thickness, size, conductivity, density and length are refused");
  d8test::Check(Near(WrapDuct(Duct(DuctShape::Rectangular, 0.6, 0.4, WrapKind::Insulation, 0.05, 10.0, 0.08)).flat_resistance, 0.625) && Near(WrapDuct(Duct(DuctShape::Rectangular, 0.6, 0.4, WrapKind::Insulation, 0.05, 10.0, 0.04, 60.0)).mass, 66.0), "duct wrap: resistance follows the conductivity, mass follows the density");
}

// D8-REVIT-SYS-0023: "Add insulation to pipe with thickness and type."
// Pipe outside diameter 0.1, thickness 0.03, length 5, temperature difference 50 K. Types: "mineral wool" k 0.04 density 100; "pe foam" k 0.035 density 30. Outer diameter 0.16; volume
// pi t (d + t) L = pi x 0.03 x 0.13 x 5 = 0.061261056745001; mass 6.126105674500096 (mineral wool) and 1.837831702350029 (foam); outside surface pi 0.16 x 5 = 2.513274122871835;
// resistance per metre ln(1.6)/(2 pi k) = 1.870085021639732 (wool) and 2.137240024731123 (foam); loss per metre 50/R = 26.736752298116840 W/m (wool), 23.394658260852236 (foam);
// over 5 m 133.683761490584 and 116.973291304262. A negative difference gives the negative loss, zero gives zero; an unknown type, thickness or diameter <= 0 are refused.
D8_EXTRA_TEST(Sq15PipeInsulationFromThicknessAndType) {
  const std::vector<LayerMaterial> types = {{"mineral wool", 0.04, 100.0}, {"pe foam", 0.035, 30.0}};
  const PipeWrapResult w = WrapPipe(0.1, 0.03, "mineral wool", types, 5.0, 50.0);
  d8test::Check(w.ok && Near(w.outer_diameter, 0.16) && Near(w.volume, 0.061261056745001, 1e-15) && Near(w.mass, 6.126105674500096, 1e-13) && Near(w.surface_area, 2.513274122871835, 1e-13), "pipe wrap: outer diameter, volume, mass and surface of mineral wool");
  d8test::Check(Near(w.resistance_per_m, 1.870085021639732, 1e-12) && Near(w.heat_loss_per_m, 26.73675229811684, 1e-10) && Near(w.heat_loss, 133.683761490584, 1e-9), "pipe wrap: conduction resistance and heat loss of mineral wool");
  const PipeWrapResult f = WrapPipe(0.1, 0.03, "pe foam", types, 5.0, 50.0);
  d8test::Check(f.ok && Near(f.volume, w.volume, 1e-15) && Near(f.mass, 1.837831702350029, 1e-13) && Near(f.resistance_per_m, 2.137240024731123, 1e-12) && Near(f.heat_loss_per_m, 23.394658260852236, 1e-10) && Near(f.heat_loss, 116.973291304262, 1e-9), "pipe wrap: the type decides density and conductivity");
  const PipeWrapResult n = WrapPipe(0.1, 0.03, "mineral wool", types, 5.0, -50.0);
  const PipeWrapResult zero = WrapPipe(0.1, 0.03, "mineral wool", types, 5.0, 0.0);
  const PipeWrapResult z = WrapPipe(0.1, 0.03, "mineral wool", types, 0.0, 50.0);
  d8test::Check(n.ok && Near(n.heat_loss, -133.683761490584, 1e-9) && zero.ok && zero.heat_loss == 0.0 && z.ok && z.volume == 0.0 && z.heat_loss == 0.0 && Near(z.heat_loss_per_m, 26.73675229811684, 1e-10), "pipe wrap: a negative temperature difference flips the sign, zero length gives zero totals");
  d8test::Check(!WrapPipe(0.1, 0.03, "rock", types, 5.0, 50.0).ok && !WrapPipe(0.1, 0.0, "pe foam", types, 5.0, 50.0).ok && !WrapPipe(0.1, -0.01, "pe foam", types, 5.0, 50.0).ok && !WrapPipe(0.0, 0.03, "pe foam", types, 5.0, 50.0).ok && !WrapPipe(0.1, 0.03, "pe foam", types, -1.0, 50.0).ok && !WrapPipe(0.1, 0.03, "pe foam", {{"pe foam", 0.0, 30.0}}, 5.0, 50.0).ok, "pipe wrap: unknown type, thickness, diameter, length and conductivity are checked");
  d8test::Check(WrapPipe(0.1, 0.03, "rock", types, 5.0, 50.0).error == "unknown insulation type: rock" && WrapPipe(0.1, 0.0, "pe foam", types, 5.0, 50.0).error == "the pipe diameter and the thickness must be positive" && WrapPipe(0.1, 0.03, "pe foam", types, -1.0, 50.0).error == "the length must not be negative" && WrapPipe(0.1, 0.03, "pe foam", {{"pe foam", 0.0, 30.0}}, 5.0, 50.0).error == "the insulation type needs a positive conductivity" && WrapPipe(0.1, 0.03, "pe foam", {{"pe foam", 0.04, -1.0}}, 5.0, 50.0).error == "the insulation type needs a positive conductivity" && !WrapPipe(0.1, 0.03, "pe foam", types, 5.0, std::nan("")).ok && !WrapPipe(0.1, 0.03, "pe foam", types, 5.0, INFINITY).ok, "pipe wrap: refusals say why, a non-finite temperature difference is refused");
  d8test::Check(Near(WrapPipe(0.2, 0.03, "pe foam", types, 5.0, 50.0).outer_diameter, 0.26) && Near(WrapPipe(0.1, 0.05, "pe foam", types, 5.0, 50.0).outer_diameter, 0.2) && WrapPipe(0.1, 0.05, "pe foam", types, 5.0, 50.0).resistance_per_m > f.resistance_per_m, "pipe wrap: a thicker layer insulates more");
}

// D8-REVIT-SYS-0063: "Define default slope by pipe size for drainage runs and warn when violated."
// Default rules (a published model-code habit: 1/4 inch per foot = 2 % below 3 in, 1/8 = 1 % for 3 to 6 in, 1/16 = 0.5 % for 8 in and up): diameter 0.05 -> 2 %, 0.0635 (2.5 in) -> 2 %, 0.0762 (3 in)
// -> 1 %, 0.1016 (4 in) -> 1 %, 0.1524 (6 in) -> 1 %, 0.2032 (8 in) -> 0.5 %, 0.3 -> 0.5 %. A rule table of one's own is honoured in order (below 0.1 -> 3 %, else 1 %), no rule gives -1.
// Runs (plan length 10, falling from 1.0): 0.1016 diameter to 0.9 -> slope 0.01 equals the minimum: no warning; to 0.9001 -> 0.00999: warning; to 1.1 (rising) -> -0.01: warning; level -> warning.
// 0.05 diameter over 6 m falling 0.12 -> 0.02: ok; falling 0.1194 -> 0.0199: warning. A shortfall of 5e-10 is inside the 1e-9 tolerance, one of 2e-9 is a violation. A route of five runs (diameters 0.1016, 0.1016, 0.05, 0.05, 0.3; slopes 0.005, 0.01, 0.02, 0.01, 0.0005) flags exactly the violating ones, by index (0, 3 and 4: 0.005 < 0.01, 0.05/5 = 0.01 < 0.02, 0.01/20 = 0.0005 < 0.005); a run with plan length 0 or diameter 0 is not usable and not flagged.
D8_EXTRA_TEST(Sq15DrainSlopeByPipeSizeWarnsWhenViolated) {
  const std::vector<DrainSlopeRule> def = DefaultDrainSlopeRules();
  d8test::Check(Near(MinimumDrainSlope(def, 0.05), 0.02) && Near(MinimumDrainSlope(def, 0.0635), 0.02) && Near(MinimumDrainSlope(def, 0.0762), 0.01) && Near(MinimumDrainSlope(def, 0.1016), 0.01) && Near(MinimumDrainSlope(def, 0.1524), 0.01), "drain slope: 2 % below 3 in, 1 % for 3 to 6 in");
  d8test::Check(Near(MinimumDrainSlope(def, 0.2032), 0.005) && Near(MinimumDrainSlope(def, 0.3), 0.005) && Near(MinimumDrainSlope(def, 0.0761999), 0.02) && Near(MinimumDrainSlope(def, 0.2031999), 0.01), "drain slope: 0.5 % from 8 in, the boundaries belong to the larger size");
  const std::vector<DrainSlopeRule> own = {{0.1, 0.03}, {1e9, 0.01}};
  d8test::Check(Near(MinimumDrainSlope(own, 0.05), 0.03) && Near(MinimumDrainSlope(own, 0.1), 0.01) && Near(MinimumDrainSlope(own, 2.0), 0.01) && MinimumDrainSlope({}, 0.05) == -1.0 && MinimumDrainSlope({{0.1, 0.03}}, 0.5) == -1.0, "drain slope: own rules in order, none gives -1");
  const DrainCheck eq = CheckDrainRun(def, {0.1016, 10.0, 1.0, 0.9});
  const DrainCheck sh = CheckDrainRun(def, {0.1016, 10.0, 1.0, 0.9001});
  const DrainCheck rise = CheckDrainRun(def, {0.1016, 10.0, 1.0, 1.1});
  const DrainCheck level = CheckDrainRun(def, {0.1016, 10.0, 1.0, 1.0});
  d8test::Check(eq.ok && !eq.violates && Near(eq.slope, 0.01) && Near(eq.minimum, 0.01) && sh.ok && sh.violates && Near(sh.slope, 0.00999, 1e-12) && rise.violates && Near(rise.slope, -0.01) && level.violates && level.slope == 0.0, "drain slope: equal to the minimum passes, a hair under, rising and level runs warn");
  const DrainCheck small = CheckDrainRun(def, {0.05, 6.0, 0.5, 0.38});
  const DrainCheck smallShort = CheckDrainRun(def, {0.05, 6.0, 0.5, 0.5 - 0.1194});
  d8test::Check(small.ok && !small.violates && Near(small.minimum, 0.02) && smallShort.violates && Near(smallShort.slope, 0.0199, 1e-12), "drain slope: a 50 mm run needs 2 %");
  d8test::Check(!CheckDrainRun(def, {0.05, 10.0, 1.0, 1.0 - 10.0 * (0.02 - 5e-10)}).violates && CheckDrainRun(def, {0.05, 10.0, 1.0, 1.0 - 10.0 * (0.02 - 2e-9)}).violates, "drain slope: the check tolerates 1e-9 of slope");
  const std::vector<DrainRun> route = {{0.1016, 10, 1.0, 0.95}, {0.1016, 10, 0.95, 0.85}, {0.05, 5, 0.85, 0.75}, {0.05, 5, 0.75, 0.70}, {0.3, 20, 0.70, 0.69}};
  d8test::Check(DrainViolations(def, route) == std::vector<int>({0, 3, 4}), "drain slope: the violating runs of a route, first and last included, are flagged by index");
  d8test::Check(DrainViolations(def, {{0.1016, 10, 1.0, 0.9}, {0.1016, 10, 0.9, 0.8}}).empty() && DrainViolations(def, {{0.1016, 10, 1.0, 1.0}}) == std::vector<int>({0}), "drain slope: a route of compliant runs has no warning, a single bad run is flagged");
  d8test::Check(CheckDrainRun(def, {0.1016, 0.0, 1.0, 0.9}).ok == false && CheckDrainRun(def, {0.0, 10.0, 1.0, 0.9}).ok == false && CheckDrainRun({}, {0.1016, 10.0, 1.0, 0.9}).ok == false && DrainViolations(def, {{0.1016, 0.0, 1.0, 0.9}, {0.0, 10.0, 1.0, 0.0}}).empty() && DrainViolations(def, {}).empty(), "drain slope: unusable runs are not flagged");
}

// D8-REVIT-SYS-0087 (list maintenance and the steep warning; the use of the list while drawing is split off): "Maintain the project list of selectable pipe slope values (zero cannot be removed, steep values warn)."
// A new list holds only 0. Adding 0.01, 0.02 and 0.005 gives 0, 0.005, 0.01, 0.02 (ascending); adding a value already there (0.01, or 0.01 + 1e-13) is refused, as are a negative value, NaN and
// infinity and 0 itself. Removing 0 is refused in every spelling (0, -0.0, 1e-13); removing 0.01 gives 0, 0.005, 0.02; removing it again or an absent value 0.5 is refused. A slope is steep when its
// magnitude exceeds the limit strictly: with the default limit 1 (45 degrees) 1.0 is not steep, 1.0001, 1.5 and -1.5 are; with limit 0.25: 0.25 is not, 0.26 is.
D8_EXTRA_TEST(Sq15SlopeListKeepsZeroAndWarnsWhenSteep) {
  SlopeList l;
  d8test::Check(l.Values() == std::vector<double>({0.0}), "slope list: a new list holds zero");
  d8test::Check(l.Add(0.01) && l.Add(0.02) && l.Add(0.005) && l.Values() == std::vector<double>({0.0, 0.005, 0.01, 0.02}), "slope list: values are kept ascending");
  d8test::Check(!l.Add(0.01) && !l.Add(0.01 + 1e-13) && !l.Add(0.0) && !l.Add(-0.01) && !l.Add(std::nan("")) && !l.Add(INFINITY) && l.Values().size() == 4, "slope list: duplicates, negatives and non-finite values are refused");
  d8test::Check(!l.Remove(0.0) && !l.Remove(-0.0) && !l.Remove(1e-13) && l.Values().size() == 4 && l.Values()[0] == 0.0, "slope list: zero cannot be removed");
  d8test::Check(l.Remove(0.01) && l.Values() == std::vector<double>({0.0, 0.005, 0.02}) && !l.Remove(0.01) && !l.Remove(0.5) && l.Values().size() == 3, "slope list: a value can be removed once");
  d8test::Check(l.Add(0.01) && l.Values()[2] == 0.01, "slope list: a removed value can be added again");
  d8test::Check(l.Add(0.01 + 1e-10) && l.Values().size() == 5 && !l.Add(0.01 + 1e-10 + 5e-13) && l.Remove(0.02) && l.Values() == std::vector<double>({0.0, 0.005, 0.01, 0.01 + 1e-10}) && l.Remove(0.01 + 1e-10) && l.Remove(0.005) && l.Values() == std::vector<double>({0.0, 0.01}) && l.Remove(0.01 + 5e-13) && l.Values() == std::vector<double>({0.0}), "slope list: values closer than 1e-12 are the same value, the largest value can be removed, the list can shrink back to zero");
  d8test::Check(!SlopeList::IsSteep(1.0) && SlopeList::IsSteep(1.0001) && SlopeList::IsSteep(1.5) && SlopeList::IsSteep(-1.5) && !SlopeList::IsSteep(0.5) && !SlopeList::IsSteep(0.0), "slope list: steep above the default limit of 1");
  d8test::Check(!SlopeList::IsSteep(0.25, 0.25) && SlopeList::IsSteep(0.26, 0.25) && SlopeList::IsSteep(-0.26, 0.25) && !SlopeList::IsSteep(-0.25, 0.25), "slope list: a limit of one's own, strictly exceeded");
}

// D8-REVIT-SYS-0062: "Compute pipe flow from fixture units with a fixture unit table for sizing sanitary and water systems."
// Table of fixtures (units): wc 3, basin 1, shower 2. Demand table (units -> m3/s): (10, 0.0002), (20, 0.0003), (40, 0.0005) (an invented monotone table: only the mechanics are tested).
// 2 wc + 4 basins + 3 showers = 6 + 4 + 6 = 16 units -> between the first two points at t = 0.6 -> 0.0002 + 0.6 x 0.0001 = 0.00026. 10 units -> 0.0002; 20 -> 0.0003; 30 -> 0.0004; 40 -> 0.0005;
// 5 units -> half the first point: 0.0001 (a line from the origin); 0 units (no fixtures) -> flow 0; 41 units -> refused. Unknown fixture and a negative count are refused, as is a demand
// table that does not ascend or is empty. Sizing at 1.5 m/s: 0.00026 m3/s needs d >= sqrt(4 x 0.00026/(1.5 pi)) = 0.014855 m: of the inside diameters 0.012, 0.016, 0.020, 0.025 the
// smallest that fits is 0.016 (index 1); 0.00047 (v = 1.4961 at 0.02) -> index 2; 0.00048 (1.5279 at 0.02) -> index 3; 0.001 needs 0.0291 -> none (-1); flow 0 -> index 0.
D8_EXTRA_TEST(Sq15FixtureUnitsGiveFlowAndPipeSize) {
  const std::vector<FixtureUnitEntry> units = {{"wc", 3}, {"basin", 1}, {"shower", 2}};
  const std::vector<DemandPoint> dem = {{10, 0.0002}, {20, 0.0003}, {40, 0.0005}};
  const FixtureFlow f = FlowFromFixtureUnits({{"wc", 2}, {"basin", 4}, {"shower", 3}}, units, dem);
  d8test::Check(f.ok && Near(f.total_units, 16.0) && Near(f.flow, 0.00026, 1e-15), "fixture units: 16 units give 0.00026 m3/s");
  d8test::Check(Near(FlowFromFixtureUnits({{"basin", 10}}, units, dem).flow, 0.0002, 1e-15) && Near(FlowFromFixtureUnits({{"wc", 4}, {"basin", 8}}, units, dem).flow, 0.0003, 1e-15) && Near(FlowFromFixtureUnits({{"wc", 10}}, units, dem).flow, 0.0004, 1e-15) && Near(FlowFromFixtureUnits({{"wc", 10}, {"shower", 5}}, units, dem).flow, 0.0005, 1e-15), "fixture units: table points and mid points");
  const FixtureFlow low = FlowFromFixtureUnits({{"basin", 5}}, units, dem);
  const FixtureFlow zero = FlowFromFixtureUnits({}, units, dem);
  const FixtureFlow zc = FlowFromFixtureUnits({{"wc", 0}}, units, dem);
  d8test::Check(low.ok && Near(low.flow, 0.0001, 1e-15) && zero.ok && zero.flow == 0.0 && zero.total_units == 0.0 && zc.ok && zc.flow == 0.0, "fixture units: below the first point the flow runs from the origin, no fixtures need no flow");
  d8test::Check(!FlowFromFixtureUnits({{"basin", 41}}, units, dem).ok && FlowFromFixtureUnits({{"basin", 41}}, units, dem).total_units == 41.0 && !FlowFromFixtureUnits({{"sink", 1}}, units, dem).ok && !FlowFromFixtureUnits({{"basin", -1}}, units, dem).ok && !FlowFromFixtureUnits({{"basin", 1}}, units, {}).ok && !FlowFromFixtureUnits({{"basin", 1}}, units, {{20, 0.3}, {10, 0.2}}).ok && !FlowFromFixtureUnits({{"basin", 1}}, units, {{10, 0.2}, {10, 0.3}}).ok, "fixture units: beyond the table, unknown fixture, negative count, bad table are refused");
  d8test::Check(FlowFromFixtureUnits({{"wc", 2}}, {{"wc", 3}, {"wc", 5}}, dem).total_units == 6.0 && !FlowFromFixtureUnits({{"basin", 1}}, units, {{0, 0.1}, {10, 0.2}}).ok && !FlowFromFixtureUnits({{"basin", 1}}, units, {{10, -0.1}, {20, 0.2}}).ok && FlowFromFixtureUnits({{"basin", 41}}, units, dem).error == "the fixture units are beyond the demand table" && FlowFromFixtureUnits({{"sink", 1}}, units, dem).error == "unknown fixture: sink" && FlowFromFixtureUnits({{"basin", 1}}, units, {{20, 0.3}, {10, 0.2}}).error == "the demand table must ascend in units", "fixture units: the first table entry of a fixture counts, the first demand point is checked too, refusals say why");
  const std::vector<double> sizes = {0.012, 0.016, 0.020, 0.025};
  d8test::Check(SelectPipeSizeForFlow(0.00026, 1.5, sizes) == 1 && SelectPipeSizeForFlow(0.00047, 1.5, sizes) == 2 && SelectPipeSizeForFlow(0.00048, 1.5, sizes) == 3 && SelectPipeSizeForFlow(0.001, 1.5, sizes) == -1 && SelectPipeSizeForFlow(0.0, 1.5, sizes) == 0, "pipe size: the smallest diameter within the velocity limit");
  d8test::Check(SelectPipeSizeForFlow(0.00026, 1.0, sizes) == 2 && SelectPipeSizeForFlow(0.00026, 3.0, sizes) == 0 && SelectPipeSizeForFlow(0.00026, 0.0, sizes) == -1 && SelectPipeSizeForFlow(-1.0, 1.5, sizes) == -1 && SelectPipeSizeForFlow(0.00026, 1.5, {}) == -1, "pipe size: a lower velocity limit needs a larger pipe, bad input gives -1");
}

// D8-REVIT-STRUCT-0039: "Each rebar type stores bar diameter plus separate standard, end-anchorage and stirrup/tie bend diameters, which drive the bend geometry and length calculations
// of bars of that type."
// Bar d = 0.016; bend (mandrel) diameters: standard 0.064, end anchorage 0.096, stirrup 0.048. Centreline radius = bend/2 + d/2, outside radius = bend/2 + d, arc = angle x centreline radius, setback
// = outside radius x tan(angle/2) given up on each side of a bend by the outside-measured legs, net change = arc - 2 x setback. 90 degrees: standard 0.04 / 0.062831853 / 0.048 / -0.033168147;
// end anchorage 0.056 / 0.087964594 / 0.064 / -0.040035406; stirrup 0.032 / 0.050265482 / 0.040 / -0.029734518. 135 degrees stirrup: 0.075398224 / 0.096568542 / -0.117738861. 60 degrees standard:
// setback 0.0277128, net -0.0135377. Bars: legs 1.0 + 0.3 with one 90 degree standard bend = 1.3 - 0.033168147 = 1.266831853; a U of 0.3 + 1.0 + 0.3 with two standard bends = 1.6 - 2 x 0.033168147 = 1.533663706;
// legs 0.2, 1.0, 0.2 with a standard and an end-anchorage 90 degree bend = 1.4 - 0.033168147 - 0.040035406 = 1.326796447; the same U with stirrup bends differs (1.6 - 0.059469035 = 1.540530965).
// A leg shorter than the setbacks it must hold is refused (a leg of 0.039 before a stirrup bend of setback 0.040, 0.047 before a standard bend of setback 0.048, a middle leg of 0.095 between two standard bends needing 0.096; 0.05, 0.05 and 0.0961 are fine); angle 0, 180 or negative, a zero bar or bend diameter, a wrong bend count are refused.
D8_EXTRA_TEST(Sq15RebarBendGeometryFromThreeBendDiameters) {
  RebarBendTypes t;
  t.bar_diameter = 0.016;
  t.standard = 0.064;
  t.end_anchorage = 0.096;
  t.stirrup = 0.048;
  const BendGeometry s = RebarBend(t, BendKind::Standard, 90.0);
  const BendGeometry a = RebarBend(t, BendKind::EndAnchorage, 90.0);
  const BendGeometry p = RebarBend(t, BendKind::Stirrup, 90.0);
  d8test::Check(s.ok && Near(s.diameter, 0.064) && Near(s.centreline_radius, 0.04) && Near(s.arc_length, 0.06283185307179587, 1e-15) && Near(s.setback, 0.048, 1e-15) && Near(s.net_change, -0.03316814692820412, 1e-15), "rebar bend: standard 90 degree bend");
  d8test::Check(a.ok && Near(a.diameter, 0.096) && Near(a.centreline_radius, 0.056) && Near(a.arc_length, 0.0879645943005142, 1e-15) && Near(a.setback, 0.064, 1e-15) && Near(a.net_change, -0.04003540569948577, 1e-15), "rebar bend: end-anchorage 90 degree bend");
  d8test::Check(p.ok && Near(p.diameter, 0.048) && Near(p.centreline_radius, 0.032) && Near(p.arc_length, 0.05026548245743669, 1e-15) && Near(p.setback, 0.040, 1e-15) && Near(p.net_change, -0.029734517542563295, 1e-15), "rebar bend: stirrup 90 degree bend");
  const BendGeometry h = RebarBend(t, BendKind::Stirrup, 135.0);
  const BendGeometry m = RebarBend(t, BendKind::Standard, 60.0);
  d8test::Check(h.ok && Near(h.arc_length, 0.07539822368615504, 1e-15) && Near(h.setback, 0.0965685424949238, 1e-15) && Near(h.net_change, -0.11773886130369257, 1e-15) && m.ok && Near(m.setback, 0.027712812921102035, 1e-15) && Near(m.net_change, -0.013537723794340165, 1e-15), "rebar bend: 135 and 60 degree bends");
  d8test::Check(!RebarBend(t, BendKind::Standard, 0.0).ok && !RebarBend(t, BendKind::Standard, 180.0).ok && !RebarBend(t, BendKind::Standard, -90.0).ok && !RebarBend(t, BendKind::Standard, 200.0).ok && RebarBend(t, BendKind::Standard, 179.0).ok && RebarBend(t, BendKind::Standard, 1.0).ok, "rebar bend: angles outside 0..180 degrees are refused");
  RebarBendTypes nobar = t, nobend = t;
  nobar.bar_diameter = 0;
  nobend.stirrup = 0;
  d8test::Check(!RebarBend(nobar, BendKind::Standard, 90.0).ok && !RebarBend(nobend, BendKind::Stirrup, 90.0).ok && RebarBend(nobend, BendKind::Standard, 90.0).ok, "rebar bend: a zero bar or bend diameter is refused, the other kinds are not affected");
  const RebarLength l1 = RebarBarLength(t, {1.0, 0.3}, {{BendKind::Standard, 90.0}});
  const RebarLength u = RebarBarLength(t, {0.3, 1.0, 0.3}, {{BendKind::Standard, 90.0}, {BendKind::Standard, 90.0}});
  const RebarLength mix = RebarBarLength(t, {0.2, 1.0, 0.2}, {{BendKind::Standard, 90.0}, {BendKind::EndAnchorage, 90.0}});
  const RebarLength us = RebarBarLength(t, {0.3, 1.0, 0.3}, {{BendKind::Stirrup, 90.0}, {BendKind::Stirrup, 90.0}});
  d8test::Check(l1.ok && Near(l1.length, 1.266831853071796, 1e-13) && u.ok && Near(u.length, 1.533663706143592, 1e-13) && mix.ok && Near(mix.length, 1.3267964473723101, 1e-12) && us.ok && Near(us.length, 1.540530964914873, 1e-13), "rebar length: legs plus the net change of each bend, by bend kind");
  const RebarLength straight = RebarBarLength(t, {2.5}, {});
  d8test::Check(straight.ok && straight.length == 2.5 && !RebarBarLength(t, {1.0, 0.3}, {}).ok && !RebarBarLength(t, {1.0}, {{BendKind::Standard, 90.0}}).ok && !RebarBarLength(t, {}, {}).ok && !RebarBarLength(t, {1.0, 0.0}, {{BendKind::Standard, 90.0}}).ok, "rebar length: a straight bar, a wrong bend count, an empty bar, a zero leg");
  d8test::Check(!RebarBarLength(t, {0.0}, {}).ok && RebarBarLength(t, {0.048, 1.0}, {{BendKind::Standard, 90.0}}).ok && RebarBarLength(t, {0.04, 1.0}, {{BendKind::Stirrup, 90.0}}).ok && Near(RebarBarLength(t, {0.048, 1.0}, {{BendKind::Standard, 90.0}}).length, 1.048 - 0.03316814692820412, 1e-13), "rebar length: a zero-length bar is refused, a leg exactly as long as its setback is a valid leg of length 0");
  d8test::Check(!RebarBarLength(t, {0.039, 1.0}, {{BendKind::Stirrup, 90.0}}).ok && RebarBarLength(t, {0.05, 1.0}, {{BendKind::Stirrup, 90.0}}).ok && !RebarBarLength(t, {0.047, 1.0}, {{BendKind::Standard, 90.0}}).ok && RebarBarLength(t, {0.05, 1.0}, {{BendKind::Standard, 90.0}}).ok && !RebarBarLength(t, {0.1, 0.095, 0.1}, {{BendKind::Standard, 90.0}, {BendKind::Standard, 90.0}}).ok && RebarBarLength(t, {0.1, 0.0961, 0.1}, {{BendKind::Standard, 90.0}, {BendKind::Standard, 90.0}}).ok, "rebar length: a leg shorter than the setbacks of its two bends is refused");
}

}  // namespace
