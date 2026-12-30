// Closed-form structural, building-services and analysis calculators for the census33 family of the Register
// (rows D8-REVIT-STRUCT-*, D8-REVIT-SYS-*, D8-REVIT-ANALYZE-*). Every function takes plain numbers, returns a Calc
// (ok flag, a message that is non-empty exactly when the input is refused, and the result numbers) and never throws.
// Formulas are the public ones named at each function; the tables are this program's own declared tables, not the
// values of any other application. Units: metres, millimetres where a name says so, degrees for angles, watts, volt-amperes.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace dino8::kernel::revit_splitb {

struct Calc {
  bool ok = true;
  std::string message;
  std::vector<double> v;
};

inline Calc Refuse(const char* why) {
  Calc c;
  c.ok = false;
  c.message = why;
  return c;
}

inline Calc Done(std::vector<double> v) {
  Calc c;
  c.v = std::move(v);
  return c;
}

inline double Pi() { return 3.14159265358979323846; }
inline bool IsWhole(double x) { return std::floor(x) == x; }

// ---- structural members -------------------------------------------------------------------------------------------

// length = distance between the end points, section area = b*h of a rectangular section
inline Calc BeamGeometry(double x0, double y0, double z0, double x1, double y1, double z1, double b, double h) {
  if (!(b > 0.0) || !(h > 0.0)) return Refuse("section width and height must be positive");
  const double len = std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0) + (z1 - z0) * (z1 - z0));
  if (!(len > 0.0)) return Refuse("the end points coincide");
  return Done({len, b * h});
}

// number of items on a run at a fixed spacing, one at each end of a whole number of spacings: floor(span/spacing)+1
inline Calc CountBySpacing(double span, double spacing) {
  if (!(span >= 0.0)) return Refuse("span must not be negative");
  if (!(spacing > 0.0)) return Refuse("spacing must be positive");
  return Done({std::floor(span / spacing + 1e-9) + 1.0});
}

// bars of one set along a member: count = floor(length/spacing)+1, straight bar length = length - 2*cover
inline Calc RebarRun(double length, double spacing, double cover) {
  if (!(spacing > 0.0)) return Refuse("spacing must be positive");
  if (!(cover >= 0.0)) return Refuse("cover must not be negative");
  if (!(length > 2.0 * cover)) return Refuse("the member is not longer than twice the cover");
  return Done({std::floor(length / spacing + 1e-9) + 1.0, length - 2.0 * cover});
}

// bars across the width of a layer, kept inside the cover on both sides
inline Calc BarsPerLayer(double width, double spacing, double cover) {
  if (!(spacing > 0.0)) return Refuse("spacing must be positive");
  if (!(cover >= 0.0)) return Refuse("cover must not be negative");
  const double usable = width - 2.0 * cover;
  if (!(usable >= 0.0)) return Refuse("the cover leaves no usable width");
  return Done({std::floor(usable / spacing + 1e-9) + 1.0});
}

// developed length of a bar drawn as straight legs: sum of the legs less one allowance per bend
inline Calc DevelopedLength(double allowance, const std::vector<double>& legs) {
  if (legs.empty()) return Refuse("a bar needs at least one leg");
  if (!(allowance >= 0.0)) return Refuse("the bend allowance must not be negative");
  double sum = 0.0;
  for (double l : legs) {
    if (!(l > 0.0)) return Refuse("every leg must be positive");
    sum += l;
  }
  const double dev = sum - allowance * static_cast<double>(legs.size() - 1);
  if (!(dev > 0.0)) return Refuse("the allowances consume the whole bar");
  return Done({dev});
}

// closed rectangular stirrup inside the cover: four sides of the inner rectangle and two hook legs
inline Calc StirrupLegs(double width, double height, double cover, double hook) {
  const double a = width - 2.0 * cover;
  const double b = height - 2.0 * cover;
  if (!(cover >= 0.0) || !(a > 0.0) || !(b > 0.0)) return Refuse("the cover leaves no room for the stirrup");
  if (!(hook >= 0.0)) return Refuse("the hook leg must not be negative");
  return Done({a, b, a, b, hook, hook});
}

// groups of identical bars (count, length in m): total bar count, total length, mass of steel of density 7850 kg/m3
inline Calc BarGroupTotals(double diameter_mm, const std::vector<double>& count_length_pairs) {
  if (!(diameter_mm > 0.0)) return Refuse("diameter must be positive");
  if (count_length_pairs.empty() || count_length_pairs.size() % 2 != 0) return Refuse("give count and length for each group");
  double bars = 0.0;
  double length = 0.0;
  for (std::size_t i = 0; i < count_length_pairs.size(); i += 2) {
    const double n = count_length_pairs[i];
    const double l = count_length_pairs[i + 1];
    if (!(n >= 0.0) || !IsWhole(n)) return Refuse("a group count must be a whole number");
    if (!(l > 0.0)) return Refuse("a group length must be positive");
    bars += n;
    length += n * l;
  }
  const double d = diameter_mm / 1000.0;
  return Done({bars, length, length * Pi() * d * d / 4.0 * 7850.0});
}

// a set of `count` bars at `spacing` split before bar number `at` (counted from 1 at the first bar)
inline Calc SplitBarSet(double count, double at, double spacing) {
  if (!(count >= 2.0) || !IsWhole(count) || !IsWhole(at)) return Refuse("a set of two or more whole bars is needed");
  if (!(at >= 1.0) || !(at < count)) return Refuse("the split must leave at least one bar on each side");
  if (!(spacing > 0.0)) return Refuse("spacing must be positive");
  return Done({at, count - at, (at - 1.0) * spacing, (count - at - 1.0) * spacing, at * spacing});
}

// a bar longer than the stock length is made of pieces joined with laps: n pieces give n*stock-(n-1)*lap of bar
inline Calc StockSplit(double length, double stock, double lap) {
  if (!(length > 0.0)) return Refuse("length must be positive");
  if (!(lap >= 0.0) || !(stock > lap)) return Refuse("the stock length must exceed the lap");
  double n = 1.0;
  while (n * stock - (n - 1.0) * lap < length - 1e-9) n += 1.0;
  const double last = length + (n - 1.0) * lap - (n - 1.0) * stock;
  return Done({n, last, length + (n - 1.0) * lap});
}

inline Calc PrismVolume(double l, double w, double t) {
  if (!(l > 0.0) || !(w > 0.0) || !(t > 0.0)) return Refuse("all three sizes must be positive");
  return Done({l * w * t});
}

// plan polygon (x,y pairs, either winding) extruded by a thickness: area by the shoelace formula, volume = area*thickness
inline Calc PlanVolume(double thickness, const std::vector<double>& xy) {
  if (!(thickness > 0.0)) return Refuse("thickness must be positive");
  if (xy.size() < 6 || xy.size() % 2 != 0) return Refuse("a plan needs at least three corner points");
  double twice = 0.0;
  const std::size_t n = xy.size() / 2;
  for (std::size_t i = 0; i < n; ++i) {
    const std::size_t j = (i + 1) % n;
    twice += xy[2 * i] * xy[2 * j + 1] - xy[2 * j] * xy[2 * i + 1];
  }
  const double area = std::fabs(twice) / 2.0;
  if (!(area > 0.0)) return Refuse("the plan has no area");
  return Done({area, area * thickness});
}

// slant of a face that moves sideways by `offset` over `height`: atan(offset/height) in degrees
inline Calc SlantAngle(double offset, double height) {
  if (!(height > 0.0)) return Refuse("height must be positive");
  return Done({std::atan(offset / height) * 180.0 / Pi()});
}

// rectangular bolt pattern: count = rows*cols, plate size = pitch span plus an edge distance on each side
inline Calc BoltGrid(double rows, double cols, double pitch_x, double pitch_y, double edge) {
  if (!(rows >= 1.0) || !(cols >= 1.0) || !IsWhole(rows) || !IsWhole(cols)) return Refuse("rows and columns must be whole numbers of at least 1");
  if (!(pitch_x > 0.0) || !(pitch_y > 0.0)) return Refuse("pitches must be positive");
  if (!(edge >= 0.0)) return Refuse("edge distance must not be negative");
  return Done({rows * cols, (cols - 1.0) * pitch_x + 2.0 * edge, (rows - 1.0) * pitch_y + 2.0 * edge});
}

// extent in elevation of a w x h section turned by an angle: |w cos|+|h sin| across and |w sin|+|h cos| high
inline Calc RotatedExtent(double w, double h, double degrees) {
  if (!(w > 0.0) || !(h > 0.0)) return Refuse("section sizes must be positive");
  const double a = degrees * Pi() / 180.0;
  return Done({std::fabs(w * std::cos(a)) + std::fabs(h * std::sin(a)), std::fabs(w * std::sin(a)) + std::fabs(h * std::cos(a))});
}

// vertical justification of a member of depth h against a reference elevation (0 top, 1 middle, 2 bottom):
// returns centre, top face and bottom face elevations
inline Calc JustifiedElevations(double reference, double depth, double mode) {
  if (!(depth > 0.0)) return Refuse("depth must be positive");
  double centre = 0.0;
  if (mode == 0.0) centre = reference - depth / 2.0;
  else if (mode == 1.0) centre = reference;
  else if (mode == 2.0) centre = reference + depth / 2.0;
  else return Refuse("justification must be 0 (top), 1 (middle) or 2 (bottom)");
  return Done({centre, centre + depth / 2.0, centre - depth / 2.0});
}

// support kinds 0 fixed, 1 pinned, 2 roller (vertical only), 3 free; result = constrained flags for
// translation x, y, z then rotation x, y, z
inline Calc SupportConstraints(double kind) {
  if (kind == 0.0) return Done({1, 1, 1, 1, 1, 1});
  if (kind == 1.0) return Done({1, 1, 1, 0, 0, 0});
  if (kind == 2.0) return Done({0, 0, 1, 0, 0, 0});
  if (kind == 3.0) return Done({0, 0, 0, 0, 0, 0});
  return Refuse("support kind must be 0 (fixed), 1 (pinned), 2 (roller) or 3 (free)");
}

// own declared cover table in millimetres by exposure class 0 dry interior, 1 humid, 2 exterior, 3 buried or marine
inline Calc CoverForExposure(double exposure) {
  if (exposure == 0.0) return Done({20.0});
  if (exposure == 1.0) return Done({30.0});
  if (exposure == 2.0) return Done({40.0});
  if (exposure == 3.0) return Done({50.0});
  return Refuse("exposure class must be 0, 1, 2 or 3");
}

// ---- building services ---------------------------------------------------------------------------------------------

// duct of kind 0 rectangular (a x b) or 1 round (diameter a): length, free area, hydraulic diameter
inline Calc DuctGeometry(double kind, double x0, double y0, double z0, double x1, double y1, double z1, double a, double b) {
  const double len = std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0) + (z1 - z0) * (z1 - z0));
  if (!(len > 0.0)) return Refuse("the end points coincide");
  if (kind == 0.0) {
    if (!(a > 0.0) || !(b > 0.0)) return Refuse("width and height must be positive");
    return Done({len, a * b, 2.0 * a * b / (a + b)});
  }
  if (kind == 1.0) {
    if (!(a > 0.0)) return Refuse("diameter must be positive");
    return Done({len, Pi() * a * a / 4.0, a});
  }
  return Refuse("duct kind must be 0 (rectangular) or 1 (round)");
}

// Darcy-Weisbach pressure loss of a straight full pipe: dp = f (L/D) rho V^2 / 2. Laminar (Re < 2300): f = 64/Re;
// turbulent (Re >= 4000): explicit Swamee-Jain friction factor; the transition band is refused.
inline Calc DarcyLoss(double length, double diameter, double velocity, double density, double viscosity, double roughness) {
  if (!(length > 0.0) || !(diameter > 0.0) || !(velocity > 0.0) || !(density > 0.0) || !(viscosity > 0.0)) return Refuse("length, diameter, velocity, density and viscosity must be positive");
  if (!(roughness >= 0.0)) return Refuse("roughness must not be negative");
  const double re = density * velocity * diameter / viscosity;
  double f = 0.0;
  if (re < 2300.0) {
    f = 64.0 / re;
  } else if (re >= 4000.0) {
    const double t = std::log10(roughness / (3.7 * diameter) + 5.74 / std::pow(re, 0.9));
    f = 0.25 / (t * t);
  } else {
    return Refuse("the Reynolds number is in the transition band");
  }
  return Done({re, f, f * (length / diameter) * density * velocity * velocity / 2.0});
}

// water density in kg/m3 from a declared table at 0, 10, 20, 30, 40 degrees C, linear in between
inline Calc WaterDensity(double celsius) {
  static const double t[5] = {0.0, 10.0, 20.0, 30.0, 40.0};
  static const double rho[5] = {999.84, 999.70, 998.21, 995.65, 992.22};
  if (!(celsius >= 0.0) || !(celsius <= 40.0)) return Refuse("temperature outside the table (0 to 40 C)");
  for (int i = 0; i < 4; ++i) {
    if (celsius <= t[i + 1]) return Done({rho[i] + (rho[i + 1] - rho[i]) * (celsius - t[i]) / 10.0});
  }
  return Done({rho[4]});
}

// fall in millimetres of a pipe run of `length` metres at `percent` slope
inline Calc PipeFall(double length, double percent) {
  if (!(length >= 0.0)) return Refuse("length must not be negative");
  if (!(percent >= 0.0)) return Refuse("slope must not be negative");
  return Done({length * 1000.0 * percent / 100.0});
}

// a run of length L broken at distance `at` from its start gives two runs
inline Calc BreakRun(double length, double at) {
  if (!(length > 0.0)) return Refuse("length must be positive");
  if (!(at > 0.0) || !(at < length)) return Refuse("the break must lie strictly inside the run");
  return Done({at, length - at});
}

// plan direction turned counter-clockwise by an angle
inline Calc RotateDirection(double x, double y, double degrees) {
  const double a = degrees * Pi() / 180.0;
  return Done({x * std::cos(a) - y * std::sin(a), x * std::sin(a) + y * std::cos(a)});
}

// total flow shared in proportion to weights
inline Calc ShareFlow(double total, const std::vector<double>& weights) {
  if (!(total >= 0.0)) return Refuse("total flow must not be negative");
  if (weights.empty()) return Refuse("give at least one branch weight");
  double sum = 0.0;
  for (double w : weights) {
    if (!(w >= 0.0)) return Refuse("weights must not be negative");
    sum += w;
  }
  if (!(sum > 0.0)) return Refuse("the weights are all zero");
  std::vector<double> out;
  for (double w : weights) out.push_back(total * w / sum);
  return Done(out);
}

// sum of non-negative loads
inline Calc SumLoads(const std::vector<double>& loads) {
  if (loads.empty()) return Refuse("give at least one load");
  double s = 0.0;
  for (double l : loads) {
    if (!(l >= 0.0)) return Refuse("a load must not be negative");
    s += l;
  }
  return Done({s});
}

// panel with circuits: encoding n1, load..., n2, load... ; result = each circuit total then the panel total
inline Calc PanelTotals(const std::vector<double>& encoded) {
  if (encoded.empty()) return Refuse("give at least one circuit");
  std::vector<double> out;
  double panel = 0.0;
  std::size_t i = 0;
  while (i < encoded.size()) {
    const double n = encoded[i++];
    if (!(n >= 1.0) || !IsWhole(n) || i + static_cast<std::size_t>(n) > encoded.size()) return Refuse("each circuit needs a count and that many loads");
    double s = 0.0;
    for (int k = 0; k < static_cast<int>(n); ++k) {
      const double l = encoded[i++];
      if (!(l >= 0.0)) return Refuse("a load must not be negative");
      s += l;
    }
    out.push_back(s);
    panel += s;
  }
  out.push_back(panel);
  return Done(out);
}

// demand: connected load up to `threshold` at 100 percent, the rest at `factor`
inline Calc DemandLoad(double connected, double threshold, double factor) {
  if (!(connected >= 0.0) || !(threshold >= 0.0)) return Refuse("load and threshold must not be negative");
  if (!(factor >= 0.0) || !(factor <= 1.0)) return Refuse("the factor must be between 0 and 1");
  const double first = std::min(connected, threshold);
  return Done({first + (connected - first) * factor});
}

// declared classification table: 0 lighting (all at 1.0), 1 receptacles (first 10000 VA at 1.0, rest at 0.5), 2 process equipment (all at 0.8)
inline Calc ClassDemand(double classification, double connected) {
  if (classification == 0.0) return DemandLoad(connected, 0.0, 1.0);
  if (classification == 1.0) return DemandLoad(connected, 10000.0, 0.5);
  if (classification == 2.0) return DemandLoad(connected, 0.0, 0.8);
  return Refuse("classification must be 0, 1 or 2");
}

// current of a load on a one or three phase circuit (volts line to line for three) and whether it exceeds the rating: {current, flag}
inline Calc RatingCheck(double va, double volts, double phases, double rating_amps) {
  if (!(va >= 0.0) || !(volts > 0.0) || !(rating_amps > 0.0)) return Refuse("load must not be negative, voltage and rating must be positive");
  double amps = 0.0;
  if (phases == 1.0) amps = va / volts;
  else if (phases == 3.0) amps = va / (std::sqrt(3.0) * volts);
  else return Refuse("phases must be 1 or 3");
  return Done({amps, amps > rating_amps ? 1.0 : 0.0});
}

// smallest conductor area (mm2) of this program's declared ampacity table that carries the current
inline Calc WireByAmpacity(double amps) {
  static const double area[7] = {1.5, 2.5, 4.0, 6.0, 10.0, 16.0, 25.0};
  static const double cap[7] = {16.0, 22.0, 30.0, 38.0, 52.0, 70.0, 92.0};
  if (!(amps > 0.0)) return Refuse("current must be positive");
  for (int i = 0; i < 7; ++i) {
    if (amps <= cap[i]) return Done({area[i], cap[i]});
  }
  return Refuse("the current exceeds the table");
}

// conduit fill: allowed share of the conduit area is 53 percent for one wire, 31 for two, 40 for more; result {allowed, exceeds}
inline Calc ConduitFill(double wires, double wire_area_total, double conduit_area) {
  if (!(wires >= 1.0) || !IsWhole(wires)) return Refuse("a conduit carries at least one wire");
  if (!(wire_area_total > 0.0) || !(conduit_area > 0.0)) return Refuse("areas must be positive");
  const double pct = wires == 1.0 ? 53.0 : (wires == 2.0 ? 31.0 : 40.0);
  const double allowed = conduit_area * pct / 100.0;
  return Done({allowed, wire_area_total > allowed ? 1.0 : 0.0});
}

// total area of axis-aligned rectangular spaces given by two corners each (x0,y0,x1,y1)
inline Calc ZoneArea(const std::vector<double>& corners) {
  if (corners.empty() || corners.size() % 4 != 0) return Refuse("each space needs two corner points");
  double sum = 0.0;
  for (std::size_t i = 0; i < corners.size(); i += 4) {
    const double a = std::fabs(corners[i + 2] - corners[i]) * std::fabs(corners[i + 3] - corners[i + 1]);
    if (!(a > 0.0)) return Refuse("a space has no area");
    sum += a;
  }
  return Done({sum});
}

// rectangle (two corners) cut by a separator at coordinate c on axis 0 (x) or 1 (y): {area before, area after, total}
inline Calc SplitSpace(double x0, double y0, double x1, double y1, double axis, double c) {
  const double lo_x = std::min(x0, x1);
  const double hi_x = std::max(x0, x1);
  const double lo_y = std::min(y0, y1);
  const double hi_y = std::max(y0, y1);
  if (!(hi_x > lo_x) || !(hi_y > lo_y)) return Refuse("the space has no area");
  double a = 0.0;
  if (axis == 0.0) {
    if (!(c > lo_x) || !(c < hi_x)) return Refuse("the separator must cross the space");
    a = (c - lo_x) * (hi_y - lo_y);
  } else if (axis == 1.0) {
    if (!(c > lo_y) || !(c < hi_y)) return Refuse("the separator must cross the space");
    a = (c - lo_y) * (hi_x - lo_x);
  } else {
    return Refuse("axis must be 0 or 1");
  }
  const double total = (hi_x - lo_x) * (hi_y - lo_y);
  return Done({a, total - a, total});
}

// a run parallel to (x0,y0)-(x1,y1) at `spacing` on its left: {x0', y0', x1', y1', distance between the two lines}
inline Calc ParallelRun(double x0, double y0, double x1, double y1, double spacing) {
  const double dx = x1 - x0;
  const double dy = y1 - y0;
  const double len = std::sqrt(dx * dx + dy * dy);
  if (!(len > 0.0)) return Refuse("the run has no length");
  if (!(spacing > 0.0)) return Refuse("spacing must be positive");
  const double nx = -dy / len * spacing;
  const double ny = dx / len * spacing;
  const double ax = x0 + nx;
  const double ay = y0 + ny;
  const double dist = std::fabs(dx * (ay - y0) - dy * (ax - x0)) / len;
  return Done({ax, ay, x1 + nx, y1 + ny, dist});
}

// shortest route length on a grid maze (4-neighbour moves): cell size, rows, cols, start row/col, target row/col, then
// rows*cols cells (0 open, 1 wall). Returns {steps, length}.
inline Calc ShortestRoute(const std::vector<double>& a) {
  if (a.size() < 7) return Refuse("incomplete maze description");
  const double cell = a[0];
  const double rd = a[1];
  const double cd = a[2];
  if (!(cell > 0.0) || !(rd >= 1.0) || !(cd >= 1.0) || !IsWhole(rd) || !IsWhole(cd)) return Refuse("cell size and grid size must be positive whole numbers");
  const int rows = static_cast<int>(rd);
  const int cols = static_cast<int>(cd);
  if (a.size() != 7 + static_cast<std::size_t>(rows) * static_cast<std::size_t>(cols)) return Refuse("the cell list does not match the grid size");
  const double vals[4] = {a[3], a[4], a[5], a[6]};
  for (double v : vals) {
    if (!IsWhole(v) || v < 0.0) return Refuse("start and target must be cells of the grid");
  }
  const int sr = static_cast<int>(a[3]);
  const int sc = static_cast<int>(a[4]);
  const int tr = static_cast<int>(a[5]);
  const int tc = static_cast<int>(a[6]);
  if (sr >= rows || tr >= rows || sc >= cols || tc >= cols) return Refuse("start and target must be cells of the grid");
  auto wall = [&](int r, int c) { return a[7 + static_cast<std::size_t>(r) * static_cast<std::size_t>(cols) + static_cast<std::size_t>(c)] != 0.0; };
  if (wall(sr, sc) || wall(tr, tc)) return Refuse("start and target must be open cells");
  std::vector<int> dist(static_cast<std::size_t>(rows) * static_cast<std::size_t>(cols), -1);
  std::vector<int> queue;
  dist[static_cast<std::size_t>(sr) * static_cast<std::size_t>(cols) + static_cast<std::size_t>(sc)] = 0;
  queue.push_back(sr * cols + sc);
  for (std::size_t head = 0; head < queue.size(); ++head) {
    const int r = queue[head] / cols;
    const int c = queue[head] % cols;
    const int dr[4] = {1, -1, 0, 0};
    const int dc[4] = {0, 0, 1, -1};
    for (int k = 0; k < 4; ++k) {
      const int nr = r + dr[k];
      const int nc = c + dc[k];
      if (nr < 0 || nc < 0 || nr >= rows || nc >= cols || wall(nr, nc)) continue;
      int& d = dist[static_cast<std::size_t>(nr) * static_cast<std::size_t>(cols) + static_cast<std::size_t>(nc)];
      if (d >= 0) continue;
      d = dist[static_cast<std::size_t>(r) * static_cast<std::size_t>(cols) + static_cast<std::size_t>(c)] + 1;
      queue.push_back(nr * cols + nc);
    }
  }
  const int steps = dist[static_cast<std::size_t>(tr) * static_cast<std::size_t>(cols) + static_cast<std::size_t>(tc)];
  if (steps < 0) return Refuse("the target cannot be reached");
  return Done({static_cast<double>(steps), steps * cell});
}

// fixture units: counts of basins, showers, water closets, kitchen sinks times this program's weights 1, 2, 4, 2
inline Calc FixtureUnits(const std::vector<double>& counts) {
  static const double weight[4] = {1.0, 2.0, 4.0, 2.0};
  if (counts.size() != 4) return Refuse("give four counts: basins, showers, water closets, kitchen sinks");
  double s = 0.0;
  for (int i = 0; i < 4; ++i) {
    if (!(counts[static_cast<std::size_t>(i)] >= 0.0) || !IsWhole(counts[static_cast<std::size_t>(i)])) return Refuse("counts must be whole numbers");
    s += counts[static_cast<std::size_t>(i)] * weight[i];
  }
  return Done({s});
}

// heads needed to cover an area when one head covers `coverage`
inline Calc HeadCount(double area, double coverage) {
  if (!(area > 0.0) || !(coverage > 0.0)) return Refuse("area and coverage must be positive");
  return Done({std::ceil(area / coverage - 1e-9)});
}

// a pipe from (x0,y0,z0) to (x1,y1,z1): {vertical length, horizontal length, total length}
inline Calc RiserLengths(double x0, double y0, double z0, double x1, double y1, double z1) {
  const double v = std::fabs(z1 - z0);
  const double h = std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));
  if (!(v > 0.0) && !(h > 0.0)) return Refuse("the end points coincide");
  return Done({v, h, std::sqrt(v * v + h * h)});
}

// ---- analysis ------------------------------------------------------------------------------------------------------

// embodied carbon of one element: volume * density * factor
inline Calc ElementCarbon(double volume, double density, double factor) {
  if (!(volume >= 0.0) || !(density > 0.0) || !(factor >= 0.0)) return Refuse("volume and factor must not be negative, density must be positive");
  return Done({volume * density * factor});
}

// (level, value) pairs summed per level 0..max; levels with no element total 0
inline Calc LevelTotals(const std::vector<double>& pairs) {
  if (pairs.empty() || pairs.size() % 2 != 0) return Refuse("give a level and a value for each element");
  double top = 0.0;
  for (std::size_t i = 0; i < pairs.size(); i += 2) {
    if (!(pairs[i] >= 0.0) || !IsWhole(pairs[i]) || pairs[i] > 1000.0) return Refuse("a level must be a whole number from 0 to 1000");
    if (!(pairs[i + 1] >= 0.0)) return Refuse("a value must not be negative");
    top = std::max(top, pairs[i]);
  }
  std::vector<double> t(static_cast<std::size_t>(top) + 1, 0.0);
  for (std::size_t i = 0; i < pairs.size(); i += 2) t[static_cast<std::size_t>(pairs[i])] += pairs[i + 1];
  return Done(t);
}

inline Calc Distance3(double x0, double y0, double z0, double x1, double y1, double z1) {
  return Done({std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0) + (z1 - z0) * (z1 - z0))});
}

// illuminance from a point source of intensity I (cd) at distance d on a surface turned by `degrees` from facing it:
// E = I cos(theta) / d^2, zero when the surface faces away
inline Calc PointSourceIlluminance(double intensity, double distance, double degrees) {
  if (!(intensity >= 0.0) || !(distance > 0.0)) return Refuse("intensity must not be negative, distance must be positive");
  if (!(degrees >= 0.0) || !(degrees <= 180.0)) return Refuse("the angle must be between 0 and 180 degrees");
  const double c = std::cos(degrees * Pi() / 180.0);
  return Done({c > 0.0 ? intensity * c / (distance * distance) : 0.0});
}

// planar face of 3D corner points (x,y,z each): {area, unit normal x, y, z} by the Newell method
inline Calc FaceAreaNormal(const std::vector<double>& pts) {
  if (pts.size() < 9 || pts.size() % 3 != 0) return Refuse("a face needs at least three corner points");
  const std::size_t n = pts.size() / 3;
  double nx = 0.0;
  double ny = 0.0;
  double nz = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    const std::size_t j = (i + 1) % n;
    const double* p = &pts[3 * i];
    const double* q = &pts[3 * j];
    nx += (p[1] - q[1]) * (p[2] + q[2]);
    ny += (p[2] - q[2]) * (p[0] + q[0]);
    nz += (p[0] - q[0]) * (p[1] + q[1]);
  }
  const double m = std::sqrt(nx * nx + ny * ny + nz * nz);
  if (!(m > 0.0)) return Refuse("the corner points have no area");
  return Done({m / 2.0, nx / m, ny / m, nz / m});
}

// closed box l x w x h: floor, roof, then the four walls (two of l x h, two of w x h) and their total
inline Calc BoxSurfaceAreas(double l, double w, double h) {
  if (!(l > 0.0) || !(w > 0.0) || !(h > 0.0)) return Refuse("all three sizes must be positive");
  return Done({l * w, l * w, l * h, l * h, w * h, w * h, 2.0 * (l * w + l * h + w * h)});
}

// window opening w x h with a frame of width f all round: {opening area, glazing area}
inline Calc OpeningAreas(double w, double h, double frame) {
  if (!(w > 0.0) || !(h > 0.0)) return Refuse("window sizes must be positive");
  if (!(frame >= 0.0) || !(2.0 * frame < w) || !(2.0 * frame < h)) return Refuse("the frame must leave glazing");
  return Done({w * h, (w - 2.0 * frame) * (h - 2.0 * frame)});
}

// steady-state heat loss of a zone: sum(U*A)*dT through surfaces (pairs U, A) plus 0.335*V*ach*dT of ventilation (W)
inline Calc SteadyLoad(double delta_t, double volume, double air_changes, const std::vector<double>& u_area_pairs) {
  if (!(delta_t >= 0.0) || !(volume > 0.0) || !(air_changes >= 0.0)) return Refuse("temperature difference and air changes must not be negative, volume must be positive");
  if (u_area_pairs.empty() || u_area_pairs.size() % 2 != 0) return Refuse("give a U-value and an area for each surface");
  double ua = 0.0;
  for (std::size_t i = 0; i < u_area_pairs.size(); i += 2) {
    if (!(u_area_pairs[i] >= 0.0) || !(u_area_pairs[i + 1] > 0.0)) return Refuse("U-values must not be negative and areas must be positive");
    ua += u_area_pairs[i] * u_area_pairs[i + 1];
  }
  const double fabric = ua * delta_t;
  const double vent = 0.335 * volume * air_changes * delta_t;
  return Done({fabric, vent, fabric + vent});
}

// smallest and largest of the result values shown in a legend
inline Calc LegendRange(const std::vector<double>& values) {
  if (values.empty()) return Refuse("there are no results to show");
  double lo = values[0];
  double hi = values[0];
  for (double v : values) {
    lo = std::min(lo, v);
    hi = std::max(hi, v);
  }
  return Done({lo, hi});
}

// boxes (x0,y0,z0,x1,y1,z1 each, corners in any order): pairs (i, j), i<j, whose volumes overlap; touching faces do not count
inline Calc OverlappingPairs(const std::vector<double>& boxes) {
  if (boxes.empty() || boxes.size() % 6 != 0) return Refuse("each box needs six numbers");
  const std::size_t n = boxes.size() / 6;
  std::vector<double> out;
  for (std::size_t i = 0; i < n; ++i) {
    for (std::size_t j = i + 1; j < n; ++j) {
      bool overlap = true;
      for (int k = 0; k < 3; ++k) {
        const double a0 = std::min(boxes[6 * i + static_cast<std::size_t>(k)], boxes[6 * i + 3 + static_cast<std::size_t>(k)]);
        const double a1 = std::max(boxes[6 * i + static_cast<std::size_t>(k)], boxes[6 * i + 3 + static_cast<std::size_t>(k)]);
        const double b0 = std::min(boxes[6 * j + static_cast<std::size_t>(k)], boxes[6 * j + 3 + static_cast<std::size_t>(k)]);
        const double b1 = std::max(boxes[6 * j + static_cast<std::size_t>(k)], boxes[6 * j + 3 + static_cast<std::size_t>(k)]);
        if (!(std::min(a1, b1) > std::max(a0, b0))) overlap = false;
      }
      if (overlap) {
        out.push_back(static_cast<double>(i));
        out.push_back(static_cast<double>(j));
      }
    }
  }
  return Done(out);
}

}  // namespace dino8::kernel::revit_splitb
