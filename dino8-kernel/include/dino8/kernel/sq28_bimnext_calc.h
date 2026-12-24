// Small gap-fillers next to include/dino8/kernel/bim3_calc.h (header only, namespace dino8::kernel::bimnext): ASD load combinations, circuit
// wire sizing from a rating with the default drop limit, pipe sizing with a Darcy-Weisbach friction criterion, and the components of a
// vertical or normal line load on an inclined member in the member's own axes. Written from public statics, electrical and hydraulics
// formulae; nothing here reads a model, a file or a clock.
#pragma once

#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/bim3_calc.h"

namespace dino8::kernel::bimnext {

// ---------------------------------------------------------------------------------------------------------------------------
// ASCE 7-16 section 2.4.1 basic combinations for allowable stress design. Case names D, L, Lr, S, R, W, E. The or-groups are expanded, so
// "D + (Lr or S or R)" gives three combinations. A combination is generated only when every case it names is available (there are no
// optional terms), in the order of the standard: 1 D; 2 D+L; 3 D+roof; 4 D+0.75L+0.75 roof; 5 D+0.6W, D+0.7E; 6a D+0.75L+0.45W+0.75 roof
// (0.45 = 0.75 x 0.6); 6b D+0.75L+0.525E+0.75S (0.525 = 0.75 x 0.7); 7 0.6D+0.6W; 8 0.6D+0.7E. Names print each factor with %g, so the
// factor 1 reads "1D".
inline std::vector<bim3::LoadCombo> Asce7Asd(const std::set<std::string>& avail) {
  auto one = [](const char* c, double f) { return bim3::ComboSlot{true, {bim3::LoadTerm{c, f}}}; };
  auto roof = [](double f) { return bim3::ComboSlot{true, {bim3::LoadTerm{"Lr", f}, bim3::LoadTerm{"S", f}, bim3::LoadTerm{"R", f}}}; };
  std::vector<bim3::LoadCombo> out;
  bim3::ExpandSlots({one("D", 1.0)}, avail, out);
  bim3::ExpandSlots({one("D", 1.0), one("L", 1.0)}, avail, out);
  bim3::ExpandSlots({one("D", 1.0), roof(1.0)}, avail, out);
  bim3::ExpandSlots({one("D", 1.0), one("L", 0.75), roof(0.75)}, avail, out);
  bim3::ExpandSlots({one("D", 1.0), bim3::ComboSlot{true, {bim3::LoadTerm{"W", 0.6}, bim3::LoadTerm{"E", 0.7}}}}, avail, out);
  bim3::ExpandSlots({one("D", 1.0), one("L", 0.75), one("W", 0.45), roof(0.75)}, avail, out);
  bim3::ExpandSlots({one("D", 1.0), one("L", 0.75), one("E", 0.525), one("S", 0.75)}, avail, out);
  bim3::ExpandSlots({one("D", 0.6), one("W", 0.6)}, avail, out);
  bim3::ExpandSlots({one("D", 0.6), one("E", 0.7)}, avail, out);
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Circuit wire size from the circuit rating. The load current is I = S / V on one phase and I = S / (sqrt(3) V) on three phases (S the
// apparent power in volt-amperes, V the supply voltage: line to neutral on one phase, line to line on three); the size is then the first
// of the ascending conductor areas whose voltage drop stays within `limit_percent` of V, with a rounding slack of 1e-12 percent (bim3::SizeWireByDrop).
// The limit defaults to 3 %.
// A rating or voltage that is not positive, a negative run length, or a phase count other than 1 or 3 gives ok = false.
inline constexpr double kDefaultCircuitDropPercent = 3.0;
inline double CircuitCurrent(double rating_va, double volts, int phases) {
  return phases == 3 ? rating_va / (std::sqrt(3.0) * volts) : rating_va / volts;
}
inline bim3::WireChoice SizeCircuitWire(double rating_va, double volts, int phases, double length, const std::vector<double>& areas_ascending, double resistivity,
                                        double limit_percent = kDefaultCircuitDropPercent) {
  if (!(rating_va > 0) || !(volts > 0) || !(length >= 0) || (phases != 1 && phases != 3)) return bim3::WireChoice{};
  return bim3::SizeWireByDrop(CircuitCurrent(rating_va, volts, phases), length, volts, phases, limit_percent, areas_ascending, resistivity);
}

// ---------------------------------------------------------------------------------------------------------------------------
// Pipe size by Darcy-Weisbach friction and velocity. The pressure gradient is f / D x rho V^2 / 2 in Pa per metre with f from
// bim3::DarcyFriction (laminar 64/Re below Re 2300, Colebrook-White above) at relative roughness epsilon / D. The smallest listed inside
// diameter that satisfies the active criteria is chosen (AND: all active criteria; OR: any one, used only when both criteria are active; with no
// active criterion the smallest positive diameter; of equal diameters the earlier one). A velocity may exceed its limit by 1e-12 m/s and a gradient
// its limit by 1e-9 Pa/m (rounding slack). Sanitary (drainage) piping is excluded: the answer is -1, as it is for a flow that is not positive and when no
// listed diameter qualifies. Returns the index into `inside_diameters`.
struct DarcyPipeCriteria {
  bool use_velocity = false, use_friction = false;
  double max_velocity = 0;       // m/s
  double max_pa_per_m = 0;       // Pa per metre
  bim3::CriteriaLogic logic = bim3::CriteriaLogic::And;
};
inline int SelectPipeSizeDarcy(double q, const bim3::Fluid& fluid, double roughness, const std::vector<double>& inside_diameters, const DarcyPipeCriteria& cr,
                               bool sanitary = false) {
  if (sanitary || !(q > 0)) return -1;
  int best = -1;
  for (size_t i = 0; i < inside_diameters.size(); ++i) {
    const double d = inside_diameters[i];
    if (!(d > 0)) continue;
    const bool v_ok = !cr.use_velocity || bim3::VelocityRound(q, d) <= cr.max_velocity + 1e-12;
    const bool f_ok = !cr.use_friction || bim3::FrictionGradient(q, d, fluid, roughness) <= cr.max_pa_per_m + 1e-9;
    bool ok;
    if (cr.use_velocity && cr.use_friction) ok = cr.logic == bim3::CriteriaLogic::And ? (v_ok && f_ok) : (v_ok || f_ok);
    else ok = v_ok && f_ok;
    if (ok && (best < 0 || d < inside_diameters[best])) best = (int)i;
  }
  return best;
}

// ---------------------------------------------------------------------------------------------------------------------------
// A uniform line load on a straight member of length L that rises at `angle_deg` from the horizontal (0 = horizontal, 90 = vertical), in the
// vertical plane of the member. `intensity` is force per metre. The load acts either in the global vertical direction downward (gravity)
// or along the member's own normal axis (the left normal of the member direction). The intensity is given per metre of member length or
// per metre of horizontal projection (L cos(angle)); the total force is intensity x the chosen length. The result is the signed force
// along the member axis (from its low end to its high end) and along the left normal n = (-sin a, cos a); the member direction is
// u = (cos a, sin a). A negative length, an angle outside [0, 90] or a negative intensity gives a zero result with ok = false.
enum class MemberLoadDirection { GlobalGravity, MemberNormal };
enum class MemberLoadBasis { PerMemberLength, PerProjectedLength };
struct MemberLoadForce {
  bool ok = false;
  double total = 0;   // magnitude of the resultant
  double axial = 0;   // along u
  double normal = 0;  // along n
};
inline MemberLoadForce MemberLineLoad(double intensity, double length, double angle_deg, MemberLoadDirection direction, MemberLoadBasis basis) {
  MemberLoadForce r;
  if (!(intensity >= 0) || !(length >= 0) || !(angle_deg >= 0) || !(angle_deg <= 90.0)) return r;
  const double a = angle_deg * bim3::kPi / 180.0;
  const double len = basis == MemberLoadBasis::PerProjectedLength ? length * std::cos(a) : length;
  r.total = intensity * len;
  if (direction == MemberLoadDirection::GlobalGravity) {
    r.axial = -r.total * std::sin(a);
    r.normal = -r.total * std::cos(a);
  } else {
    r.normal = r.total;
  }
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel::bimnext
