// Site and project calculations that need no geometry kernel: noise levels against day and night limits, area share per daylight class with
// a CSV table, cut and fill between an existing and a proposed ground, slope limits on a graded ground, and the survey point of a project
// (map coordinates and the IFC map conversion). Header-only, standard library only; lengths in metres, levels in dB.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace dino8 {
namespace kernel {
namespace bim10 {

// ------------------------------------------------------------------------------------------------------------------------------
// Noise against limits. A facade is over its limit when a level is strictly greater than the limit of that period (a level equal to the
// limit is within). The colour class of a level is 0 when within and otherwise ceil(excess / 5 dB) capped at 4 (1: up to 5 dB over, ...,
// 4: more than 15 dB over); the class of a facade is the larger of its day and night classes.
struct NoiseLimit {
  double dayDb = 55.0, nightDb = 45.0;
};
struct FacadeNoise {
  std::string id;
  double areaM2 = 0, dayDb = 0, nightDb = 0;
};
enum class NoiseStatus { Within, OverDay, OverNight, OverBoth };
struct NoiseFacadeResult {
  std::string id;
  NoiseStatus status = NoiseStatus::Within;
  double excessDay = 0, excessNight = 0;  // dB above the limit, 0 when within
  int colourClass = 0;
};
struct NoiseReport {
  std::vector<NoiseFacadeResult> facades;  // input order, valid facades only
  std::vector<std::string> invalid;        // ids with a level that is not a number or an area below 0
  std::vector<std::string> above;          // ids over a limit, largest excess first, equal excess by id
  double areaShareAbove = 0;               // area of the facades over a limit / area of all valid facades, 0 when no area
};

inline int NoiseColourClass(double levelDb, double limitDb) {
  const double e = levelDb - limitDb;
  if (!(e > 0)) return 0;
  return std::min(4, static_cast<int>(std::ceil(e / 5.0)));
}

inline NoiseReport CheckNoise(const std::vector<FacadeNoise>& facades, const NoiseLimit& lim) {
  NoiseReport rep;
  double total = 0, over = 0;
  struct Over { std::string id; double excess; };
  std::vector<Over> list;
  for (const FacadeNoise& f : facades) {
    if (std::isnan(f.dayDb) || std::isnan(f.nightDb) || std::isnan(f.areaM2) || f.areaM2 < 0) {
      rep.invalid.push_back(f.id);
      continue;
    }
    NoiseFacadeResult r;
    r.id = f.id;
    r.excessDay = std::max(0.0, f.dayDb - lim.dayDb);
    r.excessNight = std::max(0.0, f.nightDb - lim.nightDb);
    const bool d = f.dayDb > lim.dayDb, n = f.nightDb > lim.nightDb;
    r.status = d && n ? NoiseStatus::OverBoth : d ? NoiseStatus::OverDay : n ? NoiseStatus::OverNight : NoiseStatus::Within;
    r.colourClass = std::max(NoiseColourClass(f.dayDb, lim.dayDb), NoiseColourClass(f.nightDb, lim.nightDb));
    rep.facades.push_back(r);
    total += f.areaM2;
    if (d || n) {
      over += f.areaM2;
      list.push_back({f.id, std::max(r.excessDay, r.excessNight)});
    }
  }
  std::stable_sort(list.begin(), list.end(), [](const Over& a, const Over& b) { return a.excess != b.excess ? a.excess > b.excess : a.id < b.id; });
  for (const Over& o : list) rep.above.push_back(o.id);
  rep.areaShareAbove = total > 0 ? over / total : 0.0;
  return rep;
}

// ------------------------------------------------------------------------------------------------------------------------------
// Area share per daylight class. Classes are given in ascending order of their lower bound; a cell belongs to the last class whose lower
// bound is <= its value, a value below the first bound belongs to the first class (clamped). Cells with a value that is not a number or
// an area below 0 are ignored. Share = class area / total area in percent (0 when there is no area).
struct DaylightClassDef {
  std::string name;
  double lower = 0;
};
struct DaylightCell {
  double value = 0, area = 0;
};
struct DaylightClassRow {
  std::string name;
  int count = 0;
  double area = 0, sharePercent = 0;
};

inline std::vector<DaylightClassRow> DaylightClassShares(const std::vector<DaylightCell>& cells, const std::vector<DaylightClassDef>& defs) {
  std::vector<DaylightClassRow> rows;
  for (const DaylightClassDef& d : defs) {
    DaylightClassRow r;
    r.name = d.name;
    rows.push_back(r);
  }
  if (rows.empty()) return rows;
  double total = 0;
  for (const DaylightCell& c : cells) {
    if (std::isnan(c.value) || std::isnan(c.area) || c.area < 0) continue;
    // the number of classes whose lower bound is <= the value, minus one, but at least the first class
    const size_t above = static_cast<size_t>(std::upper_bound(defs.begin(), defs.end(), c.value, [](double v, const DaylightClassDef& d) { return v < d.lower; }) - defs.begin());
    const size_t k = above > 0 ? above - 1 : 0;
    rows[k].count += 1;
    rows[k].area += c.area;
    total += c.area;
  }
  for (DaylightClassRow& r : rows) r.sharePercent = total > 0 ? 100.0 * r.area / total : 0.0;
  return rows;
}

inline std::string CsvField(const std::string& f) {  // RFC 4180: quote when the field has a comma, a quote or a line break; double the quotes
  if (f.find_first_of(",\"\r\n") == std::string::npos) return f;
  std::string q = "\"";
  for (char c : f) {
    if (c == '"') q += '"';
    q += c;
  }
  return q + "\"";
}
inline std::string CsvNumber(double v) {
  char b[40];
  std::snprintf(b, sizeof b, "%.10g", v);
  return b;
}

// The table of the rows as CSV (RFC 4180, CRLF line ends): header class,count,area_m2,share_percent then one line per class.
inline std::string DaylightTableCsv(const std::vector<DaylightClassRow>& rows) {
  std::string s = "class,count,area_m2,share_percent\r\n";
  for (const DaylightClassRow& r : rows) s += CsvField(r.name) + "," + std::to_string(r.count) + "," + CsvNumber(r.area) + "," + CsvNumber(r.sharePercent) + "\r\n";
  return s;
}

// ------------------------------------------------------------------------------------------------------------------------------
// Cut and fill between an existing and a proposed ground, both given as the height at the centre of each square cell of a grid
// (nx x ny cells of side `cell`, row-major, x fastest). Where the proposed ground is lower the cell is cut (volume (existing - proposed) x cell^2),
// where it is higher it is filled. net = fill - cut (positive: material has to be brought in).
struct GroundGrid {
  int nx = 0, ny = 0;
  double cell = 1.0;
  std::vector<double> z;
};
struct CutFill {
  bool ok = false;
  double cut = 0, fill = 0, net = 0;
};
inline CutFill CutAndFill(const GroundGrid& existing, const GroundGrid& proposed) {
  CutFill r;
  if (existing.nx != proposed.nx || existing.ny != proposed.ny || existing.nx < 1 || existing.ny < 1 || !(existing.cell > 0) || existing.cell != proposed.cell) return r;
  const size_t n = static_cast<size_t>(existing.nx) * static_cast<size_t>(existing.ny);
  if (existing.z.size() != n || proposed.z.size() != n) return r;
  const double a = existing.cell * existing.cell;
  auto pz = proposed.z.begin();
  for (auto ez = existing.z.begin(); ez != existing.z.end(); ++ez, ++pz) {
    const double d = *pz - *ez;
    if (d < 0) r.cut += -d * a;
    else r.fill += d * a;
  }
  r.net = r.fill - r.cut;
  r.ok = true;
  return r;
}

// Slope limit of a graded ground: the slope between two neighbouring cells (sharing an edge) is |height difference| / cell; a pair is in
// violation when its slope is strictly greater than the limit. Pairs are listed row by row, the east neighbour before the north neighbour.
struct SlopeViolation {
  int i0 = 0, j0 = 0, i1 = 0, j1 = 0;
  double slope = 0;
};
inline std::vector<SlopeViolation> SlopeViolations(const GroundGrid& g, double maxSlope) {
  std::vector<SlopeViolation> out;
  if (g.nx < 1 || g.ny < 1 || !(g.cell > 0) || g.z.size() != static_cast<size_t>(g.nx) * static_cast<size_t>(g.ny)) return out;
  auto at = [&](int i, int j) { return g.z[static_cast<size_t>(j) * static_cast<size_t>(g.nx) + static_cast<size_t>(i)]; };
  for (int j = 0; j < g.ny; ++j)
    for (int i = 0; i < g.nx; ++i) {
      if (i + 1 < g.nx) {
        const double s = std::fabs(at(i + 1, j) - at(i, j)) / g.cell;
        if (s > maxSlope) out.push_back({i, j, i + 1, j, s});
      }
      if (j + 1 < g.ny) {
        const double s = std::fabs(at(i, j + 1) - at(i, j)) / g.cell;
        if (s > maxSlope) out.push_back({i, j, i, j + 1, s});
      }
    }
  return out;
}

// ------------------------------------------------------------------------------------------------------------------------------
// Survey point. The project axes are the map axes turned counter-clockwise by northAngleDeg (the project x axis points along
// (cos a, sin a) in map coordinates). The survey point sits at the project coordinates (px, py, pz) and has the map coordinates
// (easting, northing, elevation); a project point p has the map position
//   E = easting + cos a (x - px) - sin a (y - py),  N = northing + sin a (x - px) + cos a (y - py),  H = elevation + (z - pz).
struct SurveyPoint {
  double px = 0, py = 0, pz = 0;
  double easting = 0, northing = 0, elevation = 0;
  double northAngleDeg = 0;
};
struct P3 {
  double x = 0, y = 0, z = 0;
};
inline P3 ProjectToMap(const SurveyPoint& s, P3 p) {
  const double a = s.northAngleDeg * 3.14159265358979323846 / 180.0, c = std::cos(a), si = std::sin(a);
  return {s.easting + c * (p.x - s.px) - si * (p.y - s.py), s.northing + si * (p.x - s.px) + c * (p.y - s.py), s.elevation + (p.z - s.pz)};
}
inline P3 MapToProject(const SurveyPoint& s, P3 m) {
  const double a = s.northAngleDeg * 3.14159265358979323846 / 180.0, c = std::cos(a), si = std::sin(a);
  const double dx = m.x - s.easting, dy = m.y - s.northing;
  return {s.px + c * dx + si * dy, s.py - si * dx + c * dy, s.pz + (m.z - s.elevation)};
}
// Coordinates of a project point as a coordinate dimension shows them: relative to the survey point, in map directions.
inline P3 RelativeToSurveyPoint(const SurveyPoint& s, P3 p) {
  const P3 m = ProjectToMap(s, p);
  return {m.x - s.easting, m.y - s.northing, m.z - s.elevation};
}
// IFC4 IfcMapConversion of the project: eastings, northings and orthogonal height of the project origin, and the x axis of the project in
// map coordinates (abscissa, ordinate) = (cos a, sin a), scale 1.
struct IfcMapConversion {
  double eastings = 0, northings = 0, orthogonalHeight = 0;
  double xAxisAbscissa = 1, xAxisOrdinate = 0, scale = 1;
};
inline IfcMapConversion ToIfcMapConversion(const SurveyPoint& s) {
  const P3 o = ProjectToMap(s, {0, 0, 0});
  const double a = s.northAngleDeg * 3.14159265358979323846 / 180.0;
  IfcMapConversion m;
  m.eastings = o.x;
  m.northings = o.y;
  m.orthogonalHeight = o.z;
  m.xAxisAbscissa = std::cos(a);
  m.xAxisOrdinate = std::sin(a);
  return m;
}

}  // namespace bim10
}  // namespace kernel
}  // namespace dino8
