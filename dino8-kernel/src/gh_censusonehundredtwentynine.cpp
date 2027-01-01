#include "dino8/kernel/gh_censusonehundredtwentynine.h"

#include <cmath>
#include <cstddef>

namespace dino8::kernel::gh_censusonehundredtwentynine {

namespace {
const int kMonthDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
bool Good(double v) { return std::isfinite(v); }
bool Positive(double v) { return Good(v) && v > 0; }
int DayOfYear(int month, int day) {
  int sum = 0;
  for (int i = 0; i < month - 1; ++i) sum += kMonthDays[i];
  return sum + day;
}
}  // namespace

const std::vector<int>& TimestepChoices() {
  static const std::vector<int> v = {1, 2, 3, 4, 5, 6, 10, 12, 15, 20, 30, 60};
  return v;
}

std::string AnalysisPeriodSteps(const PeriodSpec& p, long& steps) {
  if (p.startMonth < 1 || p.startMonth > 12) return "start month must be 1 to 12";
  if (p.endMonth < 1 || p.endMonth > 12) return "end month must be 1 to 12";
  if (p.startDay < 1 || p.startDay > kMonthDays[p.startMonth - 1]) return "start day must be 1 to the length of the start month";
  if (p.endDay < 0 || p.endDay > kMonthDays[p.endMonth - 1]) return "end day must be 1 to the length of the end month";
  if (p.startHour < 0 || p.startHour > 23) return "start hour must be 0 to 23";
  if (p.endHour < 0 || p.endHour > 23) return "end hour must be 0 to 23";
  bool known = false;
  for (int t : TimestepChoices())
    if (t == p.timestep) known = true;
  if (!known) return "timestep must be one of 1, 2, 3, 4, 5, 6, 10, 12, 15, 20, 30, 60";
  const int a = DayOfYear(p.startMonth, p.startDay);
  const int b = DayOfYear(p.endMonth, p.endDay == 0 ? kMonthDays[p.endMonth - 1] : p.endDay);
  const long days = b >= a ? b - a + 1 : 365 - a + 1 + b;
  const long hours = p.endHour >= p.startHour ? p.endHour - p.startHour + 1 : 24 - p.startHour + p.endHour + 1;
  steps = days * hours * p.timestep;
  return "";
}

std::string JulianToGregorian(int year, int month, int day, Date& out) {
  if (year < 1 || year > 9999) return "year must be 1 to 9999";
  if (month < 1 || month > 12) return "month must be 1 to 12";
  int len = kMonthDays[month - 1];
  if (month == 2 && year % 4 == 0) len = 29;
  if (day < 1 || day > len) return "day must be 1 to the length of the month";
  const long a = (14 - month) / 12;
  const long y = year + 4800 - a;
  const long m = month + 12 * a - 3;
  const long jdn = day + (153 * m + 2) / 5 + 365 * y + y / 4 - 32083;
  const long f = jdn + 1401 + (((4 * jdn + 274277) / 146097) * 3) / 4 - 38;
  const long e = 4 * f + 3;
  const long g = (e % 1461) / 4;
  const long h = 5 * g + 2;
  out.day = static_cast<int>((h % 153) / 5 + 1);
  out.month = static_cast<int>(((h / 153 + 2) % 12) + 1);
  out.year = static_cast<int>(e / 1461 - 4716 + (12 + 2 - out.month) / 12);
  return "";
}

std::string ElasticConstants(double young, double poisson, Elastic& out) {
  if (!Positive(young)) return "Young's modulus must be a number above 0";
  if (!Good(poisson) || poisson < 0 || poisson >= 0.5) return "Poisson's ratio must be at least 0 and below 0.5";
  out.shear = young / (2 * (1 + poisson));
  out.bulk = young / (3 * (1 - 2 * poisson));
  out.lame = young * poisson / ((1 + poisson) * (1 - 2 * poisson));
  return "";
}

std::string OpaqueLayer(double thickness, double conductivity, double density, double specificHeat, Layer& out) {
  if (!Positive(thickness)) return "thickness must be a number above 0";
  if (!Positive(conductivity)) return "conductivity must be a number above 0";
  if (!Positive(density)) return "density must be a number above 0";
  if (!Positive(specificHeat)) return "specific heat must be a number above 0";
  out.resistance = thickness / conductivity;
  out.massPerArea = density * thickness;
  out.heatCapacityPerArea = density * specificHeat * thickness;
  return "";
}

const std::vector<std::string>& RoughnessWords() {
  static const std::vector<std::string> v = {"rough", "medium", "smooth"};
  return v;
}

std::string RoughnessIndex(const std::string& word, int& index) {
  const std::vector<std::string>& w = RoughnessWords();
  for (std::size_t i = 0; i < w.size(); ++i)
    if (w[i] == word) {
      index = static_cast<int>(i);
      return "";
    }
  return "roughness must be one of rough, medium, smooth";
}

std::string OpaqueAssembly(const Vec& layerResistances, const double* insideFilmIn, const double* outsideFilmIn, Assembly& out) {
  const double insideFilm = insideFilmIn ? *insideFilmIn : 0.13;
  const double outsideFilm = outsideFilmIn ? *outsideFilmIn : 0.04;
  if (layerResistances.empty()) return "at least one layer is needed";
  if (!Good(insideFilm) || insideFilm < 0) return "inside film resistance must be 0 or more";
  if (!Good(outsideFilm) || outsideFilm < 0) return "outside film resistance must be 0 or more";
  double total = insideFilm + outsideFilm;
  for (double r : layerResistances) {
    if (!Positive(r)) return "every layer resistance must be a number above 0";
    total += r;
  }
  out.totalResistance = total;
  out.transmittance = 1.0 / total;
  return "";
}

std::string TemperatureLoad(double young, double area, double alpha, double deltaT, Thermal& out) {
  if (!Positive(young)) return "Young's modulus must be a number above 0";
  if (!Positive(area)) return "area must be a number above 0";
  if (!Good(alpha)) return "expansion coefficient must be a finite number";
  if (!Good(deltaT)) return "temperature change must be a finite number";
  out.strain = alpha * deltaT;
  out.force = -young * area * alpha * deltaT;
  return "";
}

std::string PointGrid(int nx, int ny, double sx, double sy, double offset, Vec& out) {
  if (nx < 1 || nx > 100) return "cell count in x must be 1 to 100";
  if (ny < 1 || ny > 100) return "cell count in y must be 1 to 100";
  if (!Positive(sx)) return "cell size in x must be a number above 0";
  if (!Positive(sy)) return "cell size in y must be a number above 0";
  if (!Good(offset)) return "offset must be a finite number";
  Vec pts;
  for (int j = 0; j < ny; ++j)
    for (int i = 0; i < nx; ++i) {
      pts.push_back((i + 0.5) * sx);
      pts.push_back((j + 0.5) * sy);
      pts.push_back(offset);
    }
  out = pts;
  return "";
}

std::string LegendBreaks(double low, double high, int segments, Vec& out) {
  if (!Good(low) || !Good(high)) return "low and high must be finite numbers";
  if (!(low < high)) return "low must be below high";
  if (segments < 0 || segments > 256) return "segments must be 1 to 256";
  if (segments == 0) segments = kDefaultLegendSegments;
  Vec b;
  for (int i = 0; i <= segments; ++i) b.push_back(low + (high - low) * i / segments);
  out = b;
  return "";
}

std::string AverageBlocks(const Vec& values, int block, Vec& out) {
  if (values.empty()) return "at least one value is needed";
  if (block < 0) return "block must be 0 or more";
  const std::size_t n = values.size();
  const std::size_t bl = block == 0 ? n : static_cast<std::size_t>(block);
  if (n % bl != 0) return "the number of values must be a multiple of the block";
  Vec means;
  for (std::size_t s = 0; s < n; s += bl) {
    double sum = 0;
    for (std::size_t k = 0; k < bl; ++k) sum += values[s + k];
    means.push_back(sum / static_cast<double>(bl));
  }
  out = means;
  return "";
}

namespace {
std::string CheckPolygon(const Vec& v, std::size_t corners) {
  if (v.size() != corners * 3) return corners == 3 ? "a triangle needs 9 numbers" : "a quad needs 12 numbers";
  for (double x : v)
    if (!Good(x)) return "corner coordinates must be finite numbers";
  for (std::size_t i = 0; i < corners; ++i) {
    const std::size_t j = (i + 1) % corners;
    if (v[3 * i] == v[3 * j] && v[3 * i + 1] == v[3 * j + 1] && v[3 * i + 2] == v[3 * j + 2]) return "neighbouring corners must differ";
  }
  return "";
}
void Put(Vec& f, const double* p) { f.insert(f.end(), p, p + 3); }
}  // namespace

std::string SplitTriangle(const Vec& tri, Faces& out) {
  const std::string e = CheckPolygon(tri, 3);
  if (!e.empty()) return e;
  double g[3];
  for (int k = 0; k < 3; ++k) g[k] = (tri[k] + tri[3 + k] + tri[6 + k]) / 3;
  Faces faces;
  for (int i = 0; i < 3; ++i) {
    Vec f;
    Put(f, &tri[3 * i]);
    Put(f, &tri[3 * ((i + 1) % 3)]);
    Put(f, g);
    faces.push_back(f);
  }
  out = faces;
  return "";
}

std::string SplitQuad(const Vec& quad, Faces& out) {
  const std::string e = CheckPolygon(quad, 4);
  if (!e.empty()) return e;
  double c[3];
  double m[4][3];
  for (int k = 0; k < 3; ++k) {
    c[k] = (quad[k] + quad[3 + k] + quad[6 + k] + quad[9 + k]) / 4;
    for (int i = 0; i < 4; ++i) m[i][k] = (quad[3 * i + k] + quad[3 * ((i + 1) % 4) + k]) / 2;
  }
  Faces faces;
  for (int i = 0; i < 4; ++i) {
    Vec f;
    Put(f, &quad[3 * i]);
    Put(f, m[i]);
    Put(f, c);
    Put(f, m[(i + 3) % 4]);
    faces.push_back(f);
  }
  out = faces;
  return "";
}

std::string MidEdgeTriangle(const Vec& tri, Faces& out) {
  const std::string e = CheckPolygon(tri, 3);
  if (!e.empty()) return e;
  double m[3][3];
  for (int k = 0; k < 3; ++k)
    for (int i = 0; i < 3; ++i) m[i][k] = (tri[3 * i + k] + tri[3 * ((i + 1) % 3) + k]) / 2;
  Faces faces;
  for (int i = 0; i < 3; ++i) {
    Vec f;
    Put(f, &tri[3 * i]);
    Put(f, m[i]);
    Put(f, m[(i + 2) % 3]);
    faces.push_back(f);
  }
  Vec mid;
  for (int i = 0; i < 3; ++i) Put(mid, m[i]);
  faces.push_back(mid);
  out = faces;
  return "";
}

namespace {
std::string CheckRect(double w, double h, int nu, int nv) {
  if (!Positive(w)) return "width must be a number above 0";
  if (!Positive(h)) return "height must be a number above 0";
  if (nu < 1 || nu > 100) return "cell count in u must be 1 to 100";
  if (nv < 1 || nv > 100) return "cell count in v must be 1 to 100";
  return "";
}
void Corner(Vec& f, double x, double y) {
  f.push_back(x);
  f.push_back(y);
  f.push_back(0);
}
}  // namespace

std::string QuadPanels(double w, double h, int nu, int nv, Faces& out) {
  const std::string e = CheckRect(w, h, nu, nv);
  if (!e.empty()) return e;
  const double dx = w / nu, dy = h / nv;
  Faces faces;
  for (int j = 0; j < nv; ++j)
    for (int i = 0; i < nu; ++i) {
      Vec f;
      Corner(f, i * dx, j * dy);
      Corner(f, (i + 1) * dx, j * dy);
      Corner(f, (i + 1) * dx, (j + 1) * dy);
      Corner(f, i * dx, (j + 1) * dy);
      faces.push_back(f);
    }
  out = faces;
  return "";
}

std::string TrianglePanels(double w, double h, int nu, int nv, Faces& out) {
  const std::string e = CheckRect(w, h, nu, nv);
  if (!e.empty()) return e;
  const double dx = w / nu, dy = h / nv;
  Faces faces;
  for (int j = 0; j < nv; ++j)
    for (int i = 0; i < nu; ++i) {
      Vec lower, upper;
      Corner(lower, i * dx, j * dy);
      Corner(lower, (i + 1) * dx, j * dy);
      Corner(lower, (i + 1) * dx, (j + 1) * dy);
      Corner(upper, i * dx, j * dy);
      Corner(upper, (i + 1) * dx, (j + 1) * dy);
      Corner(upper, i * dx, (j + 1) * dy);
      faces.push_back(lower);
      faces.push_back(upper);
    }
  out = faces;
  return "";
}

std::string DiamondPanels(double w, double h, int nu, int nv, Faces& out) {
  const std::string e = CheckRect(w, h, nu, nv);
  if (!e.empty()) return e;
  const double dx = w / nu, dy = h / nv;
  Faces faces;
  for (int j = 0; j < nv; ++j)
    for (int i = 0; i < nu; ++i) {
      Vec f;
      Corner(f, (i + 0.5) * dx, j * dy);
      Corner(f, (i + 1) * dx, (j + 0.5) * dy);
      Corner(f, (i + 0.5) * dx, (j + 1) * dy);
      Corner(f, i * dx, (j + 0.5) * dy);
      faces.push_back(f);
    }
  out = faces;
  return "";
}

std::string StaggeredPanels(double w, double h, int nu, int nv, Faces& out) {
  const std::string e = CheckRect(w, h, nu, nv);
  if (!e.empty()) return e;
  const double dx = w / nu, dy = h / nv;
  Faces faces;
  for (int j = 0; j < nv; ++j) {
    const double y0 = j * dy, y1 = (j + 1) * dy;
    if (j % 2 == 0) {
      for (int i = 0; i < nu; ++i) {
        Vec f;
        Corner(f, i * dx, y0);
        Corner(f, (i + 1) * dx, y0);
        Corner(f, (i + 1) * dx, y1);
        Corner(f, i * dx, y1);
        faces.push_back(f);
      }
    } else {
      double edges[2 * 101];
      int count = 0;
      edges[count++] = 0;
      for (int i = 0; i < nu; ++i) edges[count++] = (i + 0.5) * dx;
      edges[count++] = w;
      for (int i = 0; i + 1 < count; ++i) {
        Vec f;
        Corner(f, edges[i], y0);
        Corner(f, edges[i + 1], y0);
        Corner(f, edges[i + 1], y1);
        Corner(f, edges[i], y1);
        faces.push_back(f);
      }
    }
  }
  out = faces;
  return "";
}

namespace {
std::string CheckPoint(const Vec& p, const char* what) {
  if (p.size() != 3) return std::string(what) + " needs 3 numbers";
  for (double x : p)
    if (!Good(x)) return std::string(what) + " must be finite numbers";
  return "";
}
double Dist(const Vec& a, const Vec& b) {
  const double x = b[0] - a[0], y = b[1] - a[1], z = b[2] - a[2];
  return std::sqrt(x * x + y * y + z * z);
}
}  // namespace

std::string LengthGoal(const Vec& p0, const Vec& p1, double target, double strength, Vec& out) {
  std::string e = CheckPoint(p0, "the first point");
  if (e.empty()) e = CheckPoint(p1, "the second point");
  if (!e.empty()) return e;
  if (!Good(target) || target < 0) return "target length must be 0 or more";
  if (!Positive(strength)) return "strength must be a number above 0";
  const double len = Dist(p0, p1);
  if (!(len > 0)) return "the two points coincide";
  Vec r;
  for (int k = 0; k < 3; ++k) r.push_back(0.5 * (len - target) * (p1[k] - p0[k]) / len);
  for (int k = 0; k < 3; ++k) r.push_back(-r[k]);
  r.push_back(strength);
  out = r;
  return "";
}

std::string SpringFromLine(const Vec& a0, const Vec& a1, const Vec& q0, const Vec& q1, double stiffness, Vec& out) {
  std::string e = CheckPoint(a0, "the first line end");
  if (e.empty()) e = CheckPoint(a1, "the second line end");
  if (e.empty()) e = CheckPoint(q0, "the first current point");
  if (e.empty()) e = CheckPoint(q1, "the second current point");
  if (!e.empty()) return e;
  if (!Positive(stiffness)) return "stiffness must be a number above 0";
  const double rest = Dist(a0, a1);
  if (!(rest > 0)) return "the line has no length";
  const double len = Dist(q0, q1);
  if (!(len > 0)) return "the two current points coincide";
  const double ext = len - rest;
  Vec r;
  for (int k = 0; k < 3; ++k) r.push_back(stiffness * ext * (q1[k] - q0[k]) / len);
  for (int k = 0; k < 3; ++k) r.push_back(-r[k]);
  r.push_back(0.5 * stiffness * ext * ext);
  out = r;
  return "";
}

std::string UnaryForce(const Vec& direction, double magnitude, Vec& out) {
  const std::string e = CheckPoint(direction, "the direction");
  if (!e.empty()) return e;
  if (!Good(magnitude)) return "magnitude must be a finite number";
  const double len = std::sqrt(direction[0] * direction[0] + direction[1] * direction[1] + direction[2] * direction[2]);
  if (!(len > 0)) return "the direction must not be zero";
  Vec r;
  for (int k = 0; k < 3; ++k) r.push_back(magnitude * direction[k] / len);
  out = r;
  return "";
}

}  // namespace dino8::kernel::gh_censusonehundredtwentynine
