// Building-services, site and structure calculations of the SQ13 bim squad (namespace dino8::kernel::sq13bim).  Written from textbook
// formulas and published conventions: Darcy-Weisbach and Hagen-Poiseuille pipe friction, the Swamee-Jain friction factor, continuity
// (Q = v A), the ASHRAE 62.1 breathing-zone outdoor air rate, KML 2.2 coordinates, shoelace areas, half-plane clipping.  SI units unless a
// name says otherwise.  Implemented in src/sq13_bim.cpp.
#pragma once

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace dino8 {
namespace kernel {
namespace sq13bim {

// ------------------------------------------------------------------------------------------------------------------------------
// Pipe and duct pressure drop along a network (Pa).
struct Fluid {
  double rho = 998.0;   // kg/m3
  double mu = 1.0e-3;   // Pa s
};
struct Run {
  double length = 0;     // m
  double diameter = 0;   // m (circular)
  double roughness = 0;  // absolute roughness, m
  double flow = 0;       // m3/s
  double kMinor = 0;     // sum of local loss coefficients of the run (fittings), referred to the dynamic pressure rho v^2 / 2
};
// Friction factor (Darcy) for a Reynolds number and relative roughness: 64/Re up to Re = 2300, the Swamee-Jain explicit formula from
// Re = 4000, a straight-line blend between the two values in between.
double FrictionFactor(double reynolds, double relativeRoughness);
double Velocity(const Run& r);                              // 4 Q / (pi D^2); 0 for a non-positive diameter
double RunPressureDrop(const Fluid& f, const Run& r);       // (f L / D + K) rho v^2 / 2, flow taken as its absolute value
struct NetEdge {
  int from = 0, to = 0;  // node indices; the source node is `start`
  Run run;
};
struct CriticalPathResult {
  bool ok = false;           // false when the network has a loop, an edge unreachable from the start, or an invalid node index
  std::string error;
  double totalDrop = 0;      // Pa, the largest start-to-leaf sum
  int leaf = -1;             // node index of that leaf
  std::vector<int> edges;    // edge indices from the start to the leaf in order
  std::vector<double> nodePressureDrop;  // cumulative drop from the start for every node (0 for unreachable)
};
CriticalPathResult CriticalPath(const Fluid& f, const std::vector<NetEdge>& edges, int nodeCount, int start);

// Flows accumulated toward the start of a branched system: every node may carry a terminal demand; each edge carries the sum of the
// demands of the nodes behind it; the velocity follows from the edge diameter.
struct AccumulatedFlows {
  bool ok = false;
  std::string error;
  std::vector<double> edgeFlow;      // m3/s per edge (as given order), sum of the demands downstream of the edge
  std::vector<double> edgeVelocity;  // m/s; 0 when the diameter is not positive
  std::vector<int> loopEdges;        // edges that close a loop (when ok is false)
  double total = 0;                  // flow leaving the start node
};
AccumulatedFlows AccumulateFlows(const std::vector<NetEdge>& edges, const std::vector<double>& nodeDemand, int start);

// ------------------------------------------------------------------------------------------------------------------------------
// Resizing to limits.
struct SizeLimits {
  double vMin = 0, vMax = 0;  // m/s
  double dMin = 0, dMax = 0;  // m
};
struct Resized {
  bool feasible = false;
  bool changed = false;
  double diameter = 0;
  double velocity = 0;
};
// The smallest diameter of the available series that lies within [dMin, dMax] and keeps the velocity within [vMin, vMax] at the given
// flow.  Infeasible (diameter unchanged, changed false) when none exists.  `changed` is true when the chosen diameter differs from the
// current one.
Resized ResizeRound(double flow, double current, const std::vector<double>& series, const SizeLimits& lim);
struct RectResized {
  bool feasible = false;
  bool changed = false;
  double width = 0, height = 0, velocity = 0;
};
// Rectangular duct: the height is clamped into [hMin, hMax]; the width is the smallest series value in [wMin, wMax] with v <= vMax and
// v >= vMin.
RectResized ResizeRect(double flow, double width, double height, const std::vector<double>& widthSeries, double wMin, double wMax, double hMin, double hMax,
                       double vMin, double vMax);
struct RouteResize {
  std::vector<Resized> elements;
  bool anyChanged = false;
  int infeasible = 0;
};
RouteResize ResizeRoute(const std::vector<double>& flows, const std::vector<double>& diameters, const std::vector<double>& series, const SizeLimits& lim);

// ------------------------------------------------------------------------------------------------------------------------------
// Zone ventilation check (breathing-zone outdoor air rate Vbz = Rp Pz + Ra Az, zone outdoor airflow Voz = Vbz / Ez), L/s.
struct ZoneVentilation {
  double area = 0;            // m2
  double people = 0;
  double ratePerPerson = 0;   // L/s per person
  double ratePerArea = 0;     // L/s per m2
  double effectiveness = 1;   // zone air distribution effectiveness Ez
  double extractRequired = 0; // L/s required exhaust
  std::vector<double> supply, extract;  // L/s of the terminals in the zone
};
double RequiredOutdoorAir(const ZoneVentilation& z);  // L/s
struct ZoneCheck {
  bool supplyOk = false, extractOk = false;
  double supplied = 0, required = 0, extracted = 0;
};
ZoneCheck CheckZone(const ZoneVentilation& z);
std::vector<int> FailingZones(const std::vector<ZoneVentilation>& zones);  // indices where supply or extract is short

// ------------------------------------------------------------------------------------------------------------------------------
// Project location.
struct ProjectLocation {
  double latDeg = 0, lonDeg = 0, tzHours = 0, altitudeM = 0;
  double projectNorthDeg = 0;  // compass bearing (clockwise from true north) of the project +y axis, normalised to [0, 360)
};
bool ValidLocation(const ProjectLocation& l);
ProjectLocation Normalised(ProjectLocation l);
std::string LocationToXml(const ProjectLocation& l);
bool LocationFromXml(const std::string& xml, ProjectLocation& out);
std::string LocationToKml(const ProjectLocation& l, const std::string& name);
bool LocationFromKml(const std::string& kml, ProjectLocation& out);
// Sun azimuth and elevation (degrees) at local clock time on a date, azimuth in the project frame (true azimuth minus the project north
// bearing, normalised to [0, 360)).
struct LocalSun {
  double azimuthDeg = 0, elevationDeg = 0, trueAzimuthDeg = 0;
};
LocalSun SunAtProjectLocation(const ProjectLocation& l, int y, int m, int d, double localHours);

// ------------------------------------------------------------------------------------------------------------------------------
// Site rules.
struct Pt {
  double x = 0, y = 0;
};
inline bool operator<(const Pt& a, const Pt& b) { return a.x < b.x || (a.x == b.x && a.y < b.y); }
inline bool operator==(const Pt& a, const Pt& b) { return a.x == b.x && a.y == b.y; }
double PolygonAreaAbs(const std::vector<Pt>& p);
// Convex polygon (either winding) moved inward by `distance` on every edge (mitre).  Empty when it collapses.
std::vector<Pt> InsetConvex(const std::vector<Pt>& poly, double distance);
struct SiteRules {
  double groundElevation = 0;      // m above datum at the parcel
  double maxTopElevation = 0;      // absolute elevation limit of the highest point of the building, m (datum)
  double setback = 0;              // m, every parcel edge
  double maxCoverage = 1;          // footprint area / parcel area
  double maxFloorAreaRatio = 100;  // gross floor area / parcel area
};
struct Envelope {
  double allowedHeight = 0;  // m above ground, never negative
  double footprintArea = 0;  // m2 of the setback polygon
  double volume = 0;         // m3
};
Envelope BuildingEnvelope(const std::vector<Pt>& parcel, const SiteRules& r);
struct Proposal {
  std::vector<Pt> footprint;
  int floors = 1;
  double floorHeight = 3.0;
  double baseElevation = 0;  // absolute elevation of the ground floor level
};
struct SiteViolations {
  bool height = false, setback = false, coverage = false, floorArea = false;
  double topElevation = 0, coverageValue = 0, farValue = 0;
  bool Any() const { return height || setback || coverage || floorArea; }
};
SiteViolations CheckProposal(const std::vector<Pt>& parcel, const SiteRules& r, const Proposal& p);

// Area report of a floor.
struct FloorPlan {
  std::vector<Pt> outline;
  std::vector<std::vector<Pt>> cores, corridors, units;
};
struct SizeBin {
  double lo = 0, hi = 0;  // lo <= area < hi; the last bin includes hi
  int count = 0;
  double share = 0;       // percent of the unit count
};
struct FloorAreas {
  double gross = 0, core = 0, corridor = 0, net = 0, efficiency = 0;  // efficiency: net / gross in percent
  int unitCount = 0;
  std::vector<SizeBin> distribution;
};
FloorAreas ReportFloor(const FloorPlan& f, const std::vector<double>& binEdges);

// ------------------------------------------------------------------------------------------------------------------------------
// Ground shadow of a prism (convex footprint extruded by `height`) for a sun at azimuth (clockwise from north) and elevation: the convex hull of
// the footprint and the footprint moved by height / tan(elevation) away from the sun (x east, y north).  Empty when the sun is not above the horizon.
std::vector<Pt> PrismShadow(const std::vector<Pt>& footprint, double height, double azimuthDeg, double elevationDeg);
struct ShadowFrame {
  bool sunUp = false;
  std::vector<Pt> outline;  // counter-clockwise hull, empty when the sun is down
  double area = 0;
  double length = 0;        // height / tan(elevation)
};
// One shadow per (azimuth, elevation) pair, in the given order.
std::vector<ShadowFrame> ShadowSeries(const std::vector<Pt>& footprint, double height, const std::vector<std::pair<double, double>>& azEl);

// ------------------------------------------------------------------------------------------------------------------------------
// Weather files in the EnergyPlus weather format (EPW, typical-year files such as IWEC and TMY are distributed in it).
struct EpwRecord {
  int year = 0, month = 0, day = 0, hour = 0;  // hour 1..24: the record covers the hour that ends at this hour
  double dryBulb = 0;       // C, 99.9 means missing
  double relHumidity = 0;   // %, 999 means missing
  double ghi = 0, dni = 0, dhi = 0;  // Wh/m2 in the hour, 9999 means missing
  double windDir = 0, windSpeed = 0;  // degrees, m/s; 999 means missing
};
struct WeatherFile {
  bool ok = false;
  std::string error;
  std::string city, country;
  double latDeg = 0, lonDeg = 0, tzHours = 0, elevationM = 0;
  std::vector<EpwRecord> records;
};
// Header line LOCATION (city, region, country, source, station, latitude, longitude, time zone, elevation), seven more header lines (the last is DATA PERIODS)
// and hourly records (35 comma separated fields, the used ones are 1-6 time, 7 dry bulb, 9 relative humidity, 14 global, 15 direct normal, 16 diffuse
// horizontal radiation, 21 wind direction, 22 wind speed).  A typical year has 8760 records (8784 when it holds 29 February).
WeatherFile ParseEpw(const std::string& text);
struct MonthStat {
  int month = 0;      // 1..12
  int count = 0;      // records with a value
  double mean = 0, min = 0, max = 0;
};
std::vector<MonthStat> MonthlyDryBulb(const WeatherFile& w);        // 12 entries
std::vector<double> MonthlyGlobalHorizontal(const WeatherFile& w);  // kWh/m2 per month (12), missing records skipped
double AnnualMeanDryBulb(const WeatherFile& w);                     // mean of the records with a value, 0 when none
// Day-by-hour table of dry bulb values for a heat map: row = day of the year (0 = 1 January), column = hour - 1; missing values are NaN.
std::vector<std::vector<double>> DryBulbDayHourMatrix(const WeatherFile& w);
// Isotropic-sky irradiance (W/m2 or Wh/m2) on a tilted plane: direct normal x cos(incidence) (0 when the sun is down or behind the plane) + diffuse horizontal x
// (1 + cos tilt)/2 + global horizontal x albedo x (1 - cos tilt)/2.  Azimuths clockwise from north, tilt 0 = horizontal, 90 = vertical.
double TiltedIrradiance(double ghi, double dni, double dhi, double sunAzDeg, double sunElDeg, double surfaceAzDeg, double tiltDeg, double albedo);
// Annual irradiation (kWh/m2) of a tilted plane at the weather file's place: every record is evaluated with the sun at the middle of its hour (local standard time).
double AnnualTiltedIrradiation(const WeatherFile& w, double surfaceAzDeg, double tiltDeg, double albedo);

// ------------------------------------------------------------------------------------------------------------------------------
// Construction cost of a proposal and its comparison with a budget.
struct CostLine {
  std::string category;
  double area = 0;  // m2
  double rate = 0;  // currency per m2
};
struct CostEstimate {
  bool ok = false;
  std::string error;
  double total = 0;
  std::vector<double> lineCost;
  double remaining = 0;         // budget - total (negative when over)
  double utilisationPercent = 0;
  bool withinBudget = false;    // total <= budget (equal passes)
};
CostEstimate EstimateCost(const std::vector<CostLine>& lines, double budget);
// Indices of the totals from the cheapest to the dearest; equal totals keep their original order.
std::vector<int> RankByCost(const std::vector<double>& totals);

// Energy carriers: carbon, primary energy and cost of consumptions.
struct MixShare {
  double share = 0;           // fraction of the electricity produced; the shares add up to 1
  double co2PerKWh = 0;       // kg CO2e per kWh
  double primaryFactor = 0;   // kWh primary energy per kWh delivered
};
struct CarrierFactors {
  double co2PerKWh = 0, primaryFactor = 0, pricePerKWh = 0;
};
// Share-weighted factors of a production mix; ok is false when the shares do not add up to 1 (within 1e-9) or one is negative.
struct MixResult {
  bool ok = false;
  double co2PerKWh = 0, primaryFactor = 0;
};
MixResult ElectricityMix(const std::vector<MixShare>& mix);
struct EnergyUse {
  CarrierFactors factors;
  double kWh = 0;
};
struct EnergyTotals {
  bool ok = false;
  double carbonKg = 0, primaryKWh = 0, cost = 0;
};
EnergyTotals EvaluateEnergy(const std::vector<EnergyUse>& uses);  // negative consumption or factors refuse the whole evaluation

// ------------------------------------------------------------------------------------------------------------------------------
// Flow rate units.
enum class FlowUnit { LitresPerSecond, CubicMetresPerHour, CubicMetresPerSecond, LitresPerMinute, CubicFeetPerMinute, UsGallonsPerMinute };
double ToCubicMetresPerSecond(double v, FlowUnit u);
double FromCubicMetresPerSecond(double si, FlowUnit u);
const char* FlowUnitSymbol(FlowUnit u);
bool ParseFlow(const std::string& text, double& si);  // "12.5 L/s", "45 m3/h", "300cfm"; false when not a number plus a known unit
std::string FormatFlow(double si, FlowUnit u, int decimals);

// ------------------------------------------------------------------------------------------------------------------------------
// Fittings and connections.
double ElbowCentreRadius(double diameter, double bendFactor);               // R = bendFactor x D
double ElbowArcLength(double diameter, double bendFactor, double turnDeg);  // R x angle; -1 for a turn outside (0, 180) degrees like the tangent
double ElbowTangentLength(double diameter, double bendFactor, double turnDeg);  // R tan(angle / 2)
double TransitionLength(double d1, double d2, double includedAngleDeg);        // |d2 - d1| / (2 tan(alpha / 2))
struct PortConn {
  int a = 0, b = 0;           // element indices
  double dA = 0, dB = 0;      // diameters at the two connected ports
};
struct Mismatch {
  int conn = 0;
  double length = 0;          // transition length that repairs it
};
std::vector<Mismatch> FindMismatches(const std::vector<PortConn>& conns, double tolerance, double transitionAngleDeg);

// Analytical model checks (members are straight segments between two end nodes).
struct Member {
  Pt a, b;
};
struct ModelIssues {
  std::vector<int> unconnected;                 // members joined to no other (no end of it touches another member and no end of another touches it, within the tolerance)
  std::vector<std::pair<int, int>> closeNodes;  // end nodes of different members closer than the tolerance but not coincident
  std::vector<int> shortMembers;                // length below the minimum
  std::vector<std::pair<int, int>> overlaps;    // collinear members sharing a stretch longer than the tolerance
};
ModelIssues CheckAnalyticalModel(const std::vector<Member>& m, double tolerance, double minLength);
// A physical element produces an analytical member only with a load-bearing function, the structural member option and a core.
bool GeneratesAnalyticalMember(bool loadBearing, bool structuralMemberOption, bool hasCore);

// Photovoltaic yield (kWh per year) of surfaces: sum of area x efficiency x irradiation x (1 - loss).
struct PvSurface {
  double area = 0;         // m2
  double irradiation = 0;  // kWh/m2 per year on the surface
};
double PvYield(const std::vector<PvSurface>& s, double efficiency, double systemLoss);

}  // namespace sq13bim
}  // namespace kernel
}  // namespace dino8
