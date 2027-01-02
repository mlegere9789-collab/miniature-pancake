#include "dino8/kernel/sq26_bim_illfile.h"

#include <cmath>
#include <fstream>
#include <locale>
#include <sstream>

namespace dino8::kernel {
namespace {
// Splits the file into lines of numbers; false with the line number in `error`.
bool ReadRows(const std::string& path, std::vector<std::vector<double>>& rows, std::string& error) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    error = "cannot open " + path;
    return false;
  }
  std::string line;
  size_t no = 0;
  while (std::getline(in, line)) {
    ++no;
    std::istringstream ls(line);
    ls.imbue(std::locale::classic());
    std::vector<double> row;
    std::string tok;
    while (ls >> tok) {
      std::istringstream ts(tok);
      ts.imbue(std::locale::classic());
      double v = 0;
      ts >> v;
      if (ts.fail() || !ts.eof() || !std::isfinite(v)) {
        error = "line " + std::to_string(no) + ": '" + tok + "' is not a finite number";
        return false;
      }
      row.push_back(v);
    }
    if (!row.empty()) {
      rows.push_back(row);
      if (row.size() != rows[0].size()) {
        error = "line " + std::to_string(no) + " has " + std::to_string(row.size()) + " values, the first line has " + std::to_string(rows[0].size());
        return false;
      }
    }
  }
  return true;
}
}  // namespace

IlluminanceFile ReadIlluminanceFile(const std::string& path, IllLayout layout, int expected_sensors, int expected_steps) {
  IlluminanceFile f;
  std::vector<std::vector<double>> rows;
  if (!ReadRows(path, rows, f.error)) return f;
  if (rows.empty()) {
    f.error = "the file holds no values";
    return f;
  }
  if (layout == IllLayout::SensorPerRow) {
    f.lux = rows;
  } else {
    f.lux.assign(rows[0].size(), std::vector<double>(rows.size()));
    for (size_t t = 0; t < rows.size(); ++t) {
      for (size_t s = 0; s < rows[t].size(); ++s) f.lux[s][t] = rows[t][s];
    }
  }
  f.sensors = static_cast<int>(f.lux.size());
  f.steps = static_cast<int>(f.lux[0].size());
  if (expected_sensors >= 0 && f.sensors != expected_sensors) {
    f.error = "the file has " + std::to_string(f.sensors) + " sensors, " + std::to_string(expected_sensors) + " expected";
    f.lux.clear();
    return f;
  }
  if (expected_steps >= 0 && f.steps != expected_steps) {
    f.error = "the file has " + std::to_string(f.steps) + " time steps, " + std::to_string(expected_steps) + " expected";
    f.lux.clear();
    return f;
  }
  f.ok = true;
  return f;
}

SensorFile ReadSensorPoints(const std::string& path) {
  SensorFile f;
  std::vector<std::vector<double>> rows;
  if (!ReadRows(path, rows, f.error)) return f;
  if (rows.empty()) {
    f.error = "the file holds no sensors";
    return f;
  }
  if (rows[0].size() != 6) {
    f.error = "a sensor line needs 6 numbers (x y z nx ny nz), the file has " + std::to_string(rows[0].size()) + " per line";
    return f;
  }
  for (const auto& r : rows) {
    SensorPoint p;
    p.x = r[0];
    p.y = r[1];
    p.z = r[2];
    p.nx = r[3];
    p.ny = r[4];
    p.nz = r[5];
    f.points.push_back(p);
  }
  f.ok = true;
  return f;
}

AnnualResult ReadAnnualResult(const std::string& ill_path, const std::string& points_path, IllLayout layout, int expected_steps) {
  AnnualResult r;
  const SensorFile pts = ReadSensorPoints(points_path);
  if (!pts.ok) {
    r.error = "points file: " + pts.error;
    return r;
  }
  const IlluminanceFile ill = ReadIlluminanceFile(ill_path, layout, static_cast<int>(pts.points.size()), expected_steps);
  if (!ill.ok) {
    r.error = "illuminance file: " + ill.error;
    return r;
  }
  r.points = pts.points;
  r.lux = ill.lux;
  r.steps = ill.steps;
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel
