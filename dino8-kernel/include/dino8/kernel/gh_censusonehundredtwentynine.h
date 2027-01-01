#pragma once

// Small closed-form functions behind nineteen Grasshopper census rows of the census129 family: analysis-period step counts, Julian to Gregorian
// dates, elastic constants, opaque layer thermal values, restrained-bar thermal force, point grids, legend breaks, block averages, polygon
// subdivision, rectangle panelling and three spring or force goals.
// Every function returns an empty string when it worked and otherwise a message that names the offending argument; on a refusal nothing that the
// caller passed for the result is changed and nothing throws.
#include <string>
#include <vector>

namespace dino8::kernel::gh_censusonehundredtwentynine {

using Vec = std::vector<double>;
using Faces = std::vector<Vec>;  // each face is a flat list x0 y0 z0 x1 y1 z1 ...

// A period inside a 365-day year (no leap day) that may wrap over the end of the year (end day before start day) and a daily window that may wrap
// over midnight (end hour before start hour). timestep is the number of steps per hour.
struct PeriodSpec {
  int startMonth = 1;
  int startDay = 1;
  int startHour = 0;
  int endMonth = 12;
  int endDay = 0;  // 0 = the last day of the end month
  int endHour = 23;
  int timestep = 1;
};
const std::vector<int>& TimestepChoices();
std::string AnalysisPeriodSteps(const PeriodSpec& p, long& steps);

struct Date {
  int year = 0;
  int month = 0;
  int day = 0;
};
// Julian calendar date (years 1 to 9999) to the proleptic Gregorian date of the same day.
std::string JulianToGregorian(int year, int month, int day, Date& out);

struct Elastic {
  double shear = 0;
  double bulk = 0;
  double lame = 0;
};
// Isotropic elastic constants from Young's modulus (> 0) and Poisson's ratio (0 up to, not including, 0.5).
std::string ElasticConstants(double young, double poisson, Elastic& out);

struct Layer {
  double resistance = 0;         // m2 K / W
  double massPerArea = 0;        // kg / m2
  double heatCapacityPerArea = 0;  // J / (m2 K)
};
std::string OpaqueLayer(double thickness, double conductivity, double density, double specificHeat, Layer& out);
const std::vector<std::string>& RoughnessWords();
std::string RoughnessIndex(const std::string& word, int& index);

struct Assembly {
  double totalResistance = 0;
  double transmittance = 0;
};
// A null film pointer means the default film resistance (0.13 inside, 0.04 outside).
std::string OpaqueAssembly(const Vec& layerResistances, const double* insideFilm, const double* outsideFilm, Assembly& out);

struct Thermal {
  double strain = 0;
  double force = 0;
};
// Bar held at both ends: free strain alpha*dT, axial force (tension positive) -E*A*alpha*dT.
std::string TemperatureLoad(double young, double area, double alpha, double deltaT, Thermal& out);

// nx by ny cells of size sx by sy; out holds the cell centres row by row (row = one value of y), each x y z with z = offset.
std::string PointGrid(int nx, int ny, double sx, double sy, double offset, Vec& out);

constexpr int kDefaultLegendSegments = 10;
// segments + 1 equally spaced break values from low to high; segments 0 means the default of 10.
std::string LegendBreaks(double low, double high, int segments, Vec& out);

// Mean of each run of `block` consecutive values; block 0 means one run over all values; the count must be a multiple of the block.
std::string AverageBlocks(const Vec& values, int block, Vec& out);

// Polygons are flat x y z lists of 3 (triangle) or 4 (quad) corners in order; neighbouring corners (and last with first) must differ.
std::string SplitTriangle(const Vec& tri, Faces& out);    // three triangles (Vi, Vi+1, centroid)
std::string SplitQuad(const Vec& quad, Faces& out);       // four quads (Vi, midpoint i, centre, midpoint i-1)
std::string MidEdgeTriangle(const Vec& tri, Faces& out);  // three corner triangles then the middle triangle

// A w by h rectangle with corner at the origin in the x y plane, nu by nv cells.
std::string QuadPanels(double w, double h, int nu, int nv, Faces& out);
std::string TrianglePanels(double w, double h, int nu, int nv, Faces& out);
std::string DiamondPanels(double w, double h, int nu, int nv, Faces& out);
std::string StaggeredPanels(double w, double h, int nu, int nv, Faces& out);

// Points p0, p1 flat x y z. Moves halve the error of the distance against the target; weight is the strength.
std::string LengthGoal(const Vec& p0, const Vec& p1, double target, double strength, Vec& out);  // out: move0(3) move1(3) weight
// Spring whose rest length is the distance between the line ends a0, a1; current ends q0, q1. out: force on q0(3), force on q1(3), energy.
std::string SpringFromLine(const Vec& a0, const Vec& a1, const Vec& q0, const Vec& q1, double stiffness, Vec& out);
// magnitude times the unit direction.
std::string UnaryForce(const Vec& direction, double magnitude, Vec& out);

}  // namespace dino8::kernel::gh_censusonehundredtwentynine
