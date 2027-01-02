#pragma once

#include <string>
#include <vector>

namespace dino8::kernel {

// SQ26 bim: annual illuminance result files read from disk. The format is the plain text matrix of the Radiance simulation tools: one line per row, the values of
// a line separated by spaces or tabs, one value per time step for a sensor (or one value per sensor for a time step), and the sensor points file with one line
// "x y z nx ny nz" (position and unit normal) per sensor. Blank lines are skipped.
enum class IllLayout {
  SensorPerRow,      // line i holds the whole year of sensor i
  SensorPerColumn,   // line t holds the values of all sensors at time step t
};
struct IlluminanceFile {
  bool ok = false;
  std::string error;                          // names the line of the problem
  int sensors = 0, steps = 0;
  std::vector<std::vector<double>> lux;       // [sensor][time step] whatever the layout of the file
};
// Reads the matrix. Refused: a file that cannot be opened, no values, a line with a different number of values from the first, a value that is not a finite
// number, a sensor count different from `expected_sensors` or a step count different from `expected_steps` (when these are not negative).
IlluminanceFile ReadIlluminanceFile(const std::string& path, IllLayout layout, int expected_sensors = -1, int expected_steps = -1);

struct SensorPoint {
  double x = 0, y = 0, z = 0, nx = 0, ny = 0, nz = 1;
};
struct SensorFile {
  bool ok = false;
  std::string error;
  std::vector<SensorPoint> points;
};
// Reads the sensor points: every non-blank line has exactly 6 finite numbers.
SensorFile ReadSensorPoints(const std::string& path);

// An annual result and its sensors: sensor i of the points file is row i (or column i) of the matrix; the counts must agree.
struct AnnualResult {
  bool ok = false;
  std::string error;
  std::vector<SensorPoint> points;
  std::vector<std::vector<double>> lux;   // [sensor][time step], lux[i] belongs to points[i]
  int steps = 0;
};
AnnualResult ReadAnnualResult(const std::string& ill_path, const std::string& points_path, IllLayout layout, int expected_steps = -1);

}  // namespace dino8::kernel
