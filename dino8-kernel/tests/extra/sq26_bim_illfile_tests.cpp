// SQ26 bim: D8-GH-SPLITB-1604, "reading annual illuminance result files from disk and mapping their columns to sensors" (include/dino8/kernel/sq26_bim_illfile.h,
// src/sq26_bim_illfile.cpp). Oracle: the plain text matrix format of the Radiance tools (whitespace separated numbers, one line per row), files written by this test
// with hand-chosen numbers. File A, sensors in rows (3 sensors, 4 steps): 100 200 300 400 / 0 0 5 10 / 1.5 2.5e3 -3 7. Read with sensors in columns the same bytes are
// 4 sensors of 3 steps: sensor 0 = 100 0 1.5, sensor 1 = 200 0 2500, sensor 2 = 300 5 -3, sensor 3 = 400 10 7.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "dino8/kernel/sq26_bim_illfile.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
std::string Write(const std::string& name, const std::string& text) {
  const std::filesystem::path p = std::filesystem::temp_directory_path() / ("d8_sq26_ill_" + name);
  std::ofstream(p, std::ios::binary) << text;
  return p.string();
}
void Remove(const std::string& p) {
  std::error_code ec;
  std::filesystem::remove(p, ec);
}
}  // namespace

D8_EXTRA_TEST(Sq26IlluminanceFilesAndSensorMapping) {
  const std::string a = Write("a.ill", "100 200 300 400\n0\t0 5   10\n1.5 2.5e3 -3 7\n");
  const IlluminanceFile r = ReadIlluminanceFile(a, IllLayout::SensorPerRow);
  d8test::Check(r.ok && r.sensors == 3 && r.steps == 4 && r.lux.size() == 3 && r.lux[0].size() == 4, "ill: 3 lines of 4 values are 3 sensors of 4 steps when each line is a sensor");
  d8test::Check(r.ok && Near(r.lux[0][0], 100) && Near(r.lux[0][3], 400) && Near(r.lux[1][2], 5) && Near(r.lux[1][3], 10) && Near(r.lux[2][0], 1.5) && Near(r.lux[2][1], 2500) && Near(r.lux[2][2], -3) && Near(r.lux[2][3], 7), "ill: spaces and tabs separate values, 2.5e3 is 2500, row i is sensor i");
  const IlluminanceFile c = ReadIlluminanceFile(a, IllLayout::SensorPerColumn);
  d8test::Check(c.ok && c.sensors == 4 && c.steps == 3 && c.lux.size() == 4 && c.lux[0].size() == 3, "ill: read with a sensor per column the same file is 4 sensors of 3 steps");
  d8test::Check(c.ok && Near(c.lux[0][0], 100) && Near(c.lux[0][1], 0) && Near(c.lux[0][2], 1.5) && Near(c.lux[1][0], 200) && Near(c.lux[1][2], 2500) && Near(c.lux[2][0], 300) && Near(c.lux[2][1], 5) && Near(c.lux[2][2], -3) && Near(c.lux[3][0], 400) && Near(c.lux[3][1], 10) && Near(c.lux[3][2], 7), "ill: column j is sensor j and line t is time step t");
  const std::string blank = Write("b.ill", "\n  \n1 2\n\n3 4\n   \n");
  const IlluminanceFile b = ReadIlluminanceFile(blank, IllLayout::SensorPerRow);
  d8test::Check(b.ok && b.sensors == 2 && b.steps == 2 && Near(b.lux[1][0], 3), "ill: blank and blank-looking lines are skipped");
  const std::string crlf = Write("c.ill", "5 6\r\n7 8\r\n");
  const IlluminanceFile cr = ReadIlluminanceFile(crlf, IllLayout::SensorPerRow);
  d8test::Check(cr.ok && cr.sensors == 2 && Near(cr.lux[1][1], 8), "ill: CRLF line ends are read");
  d8test::Check(ReadIlluminanceFile(a, IllLayout::SensorPerRow, 3, 4).ok && ReadIlluminanceFile(a, IllLayout::SensorPerRow, 3).ok && ReadIlluminanceFile(a, IllLayout::SensorPerRow, -1, 4).ok, "ill: the expected counts are accepted when they match");
  const IlluminanceFile e1 = ReadIlluminanceFile(a, IllLayout::SensorPerRow, 4);
  const IlluminanceFile e2 = ReadIlluminanceFile(a, IllLayout::SensorPerRow, -1, 3);
  d8test::Check(!e1.ok && e1.lux.empty() && !e1.error.empty() && !e2.ok && e2.lux.empty() && e1.error != e2.error && e1.error.find("sensors") != std::string::npos && e2.error.find("time steps") != std::string::npos, "ill refused: a sensor count of 4 or a step count of 3 expected of a 3 x 4 file, each message says which");
  d8test::Check(!ReadIlluminanceFile(a, IllLayout::SensorPerColumn, 3).ok && ReadIlluminanceFile(a, IllLayout::SensorPerColumn, 4, 3).ok, "ill: the expected counts follow the layout (3 sensors expected of the columns layout is wrong, 4 sensors of 3 steps is right)");
  const std::string ragged = Write("r.ill", "1 2 3\n4 5\n");
  const IlluminanceFile rg = ReadIlluminanceFile(ragged, IllLayout::SensorPerRow);
  d8test::Check(!rg.ok && rg.error.find("line 2") != std::string::npos && rg.lux.empty(), "ill refused: a line with fewer values than the first (line 2)");
  const std::string longer = Write("l.ill", "1 2\n3 4 5\n");
  d8test::Check(!ReadIlluminanceFile(longer, IllLayout::SensorPerRow).ok, "ill refused: a line with more values than the first");
  const std::string junk = Write("j.ill", "1 2\n3 x\n");
  const std::string trail = Write("t.ill", "1 2\n3 4abc\n");
  const std::string nan = Write("n.ill", "1 2\n3 nan\n");
  const std::string inf = Write("i.ill", "1 inf\n");
  const IlluminanceFile j = ReadIlluminanceFile(junk, IllLayout::SensorPerRow);
  d8test::Check(!j.ok && j.error.find("line 2") != std::string::npos && j.error.find("'x'") != std::string::npos && !ReadIlluminanceFile(trail, IllLayout::SensorPerRow).ok && !ReadIlluminanceFile(nan, IllLayout::SensorPerRow).ok && !ReadIlluminanceFile(inf, IllLayout::SensorPerRow).ok, "ill refused: a word, trailing text, nan and inf are not numbers (the message names line 2 and the token)");
  d8test::Check(e1.error == "the file has 3 sensors, 4 expected" && e2.error == "the file has 4 time steps, 3 expected" && rg.error == "line 2 has 2 values, the first line has 3" && j.error == "line 2: 'x' is not a finite number", "ill refused: the exact messages of the count, ragged and number errors");
  const std::string empty = Write("e.ill", "\n\n");
  const IlluminanceFile em = ReadIlluminanceFile(empty, IllLayout::SensorPerRow);
  const IlluminanceFile missing = ReadIlluminanceFile(std::filesystem::temp_directory_path().string() + "/d8_sq26_no_such_file.ill", IllLayout::SensorPerRow);
  d8test::Check(em.error == "the file holds no values" && missing.error.rfind("cannot open ", 0) == 0, "ill refused: the messages of an empty and a missing file");
  d8test::Check(!em.ok && !em.error.empty() && !missing.ok && !missing.error.empty() && em.error != missing.error && e1.error != em.error, "ill refused: a file with no values and a file that does not exist, with different messages");

  // sensor points and the mapping of the matrix to them
  const std::string pts = Write("a.pts", "0 0 0.8 0 0 1\n1.5 0 0.8 0 0 1\n3 0 0.8 0 0 1\n");
  const SensorFile p = ReadSensorPoints(pts);
  d8test::Check(p.ok && p.points.size() == 3 && Near(p.points[1].x, 1.5) && Near(p.points[2].x, 3.0) && Near(p.points[0].z, 0.8) && Near(p.points[0].nz, 1.0) && Near(p.points[2].ny, 0.0), "points: 3 lines of 6 numbers are 3 sensors with position and normal");
  const std::string pts2 = Write("b.pts", "1 2 3 -1 0 0\n");
  const SensorFile q = ReadSensorPoints(pts2);
  d8test::Check(q.ok && q.points.size() == 1 && Near(q.points[0].x, 1) && Near(q.points[0].y, 2) && Near(q.points[0].z, 3) && Near(q.points[0].nx, -1) && Near(q.points[0].ny, 0) && Near(q.points[0].nz, 0), "points: the six numbers are x y z nx ny nz in that order");
  const std::string pts5 = Write("c.pts", "1 2 3 0 0\n");
  const std::string pts7 = Write("d.pts", "1 2 3 0 0 1 9\n");
  const std::string ptsx = Write("e.pts", "1 2 3 0 0 1\n1 2 3 0 y 1\n");
  const std::string ptse = Write("f.pts", "\n");
  d8test::Check(!ReadSensorPoints(pts5).ok && !ReadSensorPoints(pts7).ok && !ReadSensorPoints(ptsx).ok && !ReadSensorPoints(ptse).ok && !ReadSensorPoints(pts + ".missing").ok, "points refused: 5 or 7 numbers on a line, a non-number, no sensors, a missing file");
  d8test::Check(ReadSensorPoints(pts5).error == "a sensor line needs 6 numbers (x y z nx ny nz), the file has 5 per line" && ReadSensorPoints(ptse).error == "the file holds no sensors", "points refused: the exact messages");
  const AnnualResult m = ReadAnnualResult(a, pts, IllLayout::SensorPerRow);
  d8test::Check(m.ok && m.points.size() == 3 && m.lux.size() == 3 && m.steps == 4 && Near(m.points[2].x, 3.0) && Near(m.lux[2][1], 2500) && Near(m.lux[1][3], 10), "annual: the 3 sensor points of the points file take the 3 rows of the matrix in order (sensor 2 at x = 3 has 1.5, 2500, -3, 7)");
  const std::string pts4 = Write("g.pts", "0 0 0 0 0 1\n1 0 0 0 0 1\n2 0 0 0 0 1\n3 0 0 0 0 1\n");
  const AnnualResult mc = ReadAnnualResult(a, pts4, IllLayout::SensorPerColumn);
  d8test::Check(mc.ok && mc.points.size() == 4 && mc.steps == 3 && Near(mc.points[3].x, 3.0) && Near(mc.lux[3][1], 10) && Near(mc.lux[0][2], 1.5), "annual: with a sensor per column the 4 points take the 4 columns (sensor 3 has 400, 10, 7)");
  const AnnualResult bad_layout = ReadAnnualResult(a, pts, IllLayout::SensorPerColumn);
  const AnnualResult bad_count = ReadAnnualResult(a, pts4, IllLayout::SensorPerRow);
  d8test::Check(!bad_layout.ok && !bad_count.ok && bad_layout.points.empty() && bad_layout.lux.empty() && bad_layout.error.find("illuminance file") != std::string::npos, "annual refused: 3 points against 4 columns, 4 points against 3 rows (nothing is returned, the message names the illuminance file)");
  const AnnualResult bad_pts = ReadAnnualResult(a, pts5, IllLayout::SensorPerRow);
  d8test::Check(!bad_pts.ok && bad_pts.error == "points file: a sensor line needs 6 numbers (x y z nx ny nz), the file has 5 per line" && bad_layout.error == "illuminance file: the file has 4 sensors, 3 expected", "annual refused: a bad points file and a count mismatch are named as such");
  d8test::Check(ReadAnnualResult(a, pts, IllLayout::SensorPerRow, 4).ok && !ReadAnnualResult(a, pts, IllLayout::SensorPerRow, 8760).ok, "annual: the expected number of steps (4) is accepted, 8760 is refused");
  for (const std::string* f : {&a, &blank, &crlf, &ragged, &longer, &junk, &trail, &nan, &inf, &empty, &pts, &pts2, &pts5, &pts7, &ptsx, &ptse, &pts4}) Remove(*f);
}
