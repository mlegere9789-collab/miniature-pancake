#pragma once

// Closed-form number, list, domain, triangle and rotation functions behind twenty-five Grasshopper census rows (operators with list broadcasting, trig
// functions with domain limits, majority, clamp, extremes, weighted mean, complex argument, triangle angles, domain division and search, set difference,
// disjointness, nearest member, ordinal text sort, stream selection, rotation of a direction onto another).
// Every function returns false and leaves its result untouched when the input cannot give a defined answer; none throws.
#include <string>
#include <vector>

namespace dino8::kernel::gh_censustwentyfour {

using Numbers = std::vector<double>;
using Items = std::vector<std::string>;

// Binary operators on two lists. The result has as many numbers as the longer list; the shorter list repeats its last number. An empty list on either side is refused.
// Plain IEEE double arithmetic: no value is turned into an error, so NaN and infinities follow the usual rules.
bool Subtract(const Numbers& a, const Numbers& b, Numbers& out);
bool Multiply(const Numbers& a, const Numbers& b, Numbers& out);
bool Divide(const Numbers& a, const Numbers& b, Numbers& out);
bool Power(const Numbers& a, const Numbers& b, Numbers& out);
// Sign change of every number (zero keeps its sign flipped too); the empty list gives the empty list.
bool Negative(const Numbers& a, Numbers& out);

// True when at least two of the three are true.
bool Majority3(bool a, bool b, bool c);

// sin(x)/x with the value 1 at 0. A NaN or infinite input is refused.
bool Sinc(double x, double& out);
// Angle in radians whose cosine is x; x outside -1..1 or NaN is refused.
bool ArcCosine(double x, double& out);
// Angle in radians (-pi/2..pi/2) whose tangent is x; NaN is refused, infinities give the limits.
bool ArcTangent(double x, double& out);
// 1/cos(x) in radians; a NaN or infinite input is refused.
bool Secant(double x, double& out);
// cos(x)/sin(x) in radians; a NaN or infinite input and any x whose sine is exactly zero (x = 0) are refused.
bool CoTangent(double x, double& out);
// x*x*x; NaN input or an overflowing result is refused.
bool Cube(double x, double& out);

// x limited to the closed range between lo and hi (given in either order); NaN in any argument is refused.
bool Clamp(double x, double lo, double hi, double& out);
// Smallest and largest number of a list; an empty list or a NaN in it is refused.
bool Extremes(const Numbers& v, double& lo, double& hi);
// sum(w*v)/sum(w); unequal lengths, an empty list, a weight sum of exactly zero, or a non-finite result are refused.
bool WeightedAverage(const Numbers& v, const Numbers& w, double& out);
// Angle of the point (re, im) from the positive real axis in (-pi, pi] and its distance from the origin; the origin and non-finite parts are refused.
bool ComplexArgument(double re, double im, double& arg, double& modulus);

// Angles (radians) opposite the sides a, b, c by the law of cosines. Sides must be finite and above 0 and each must be shorter than the sum of the other two.
bool TriangleAngles(double a, double b, double c, double& angle_a, double& angle_b, double& angle_c);

struct Domain2 {
  double u0 = 0;
  double u1 = 0;
  double v0 = 0;
  double v1 = 0;
};
// Cut [u0,u1] into nu equal steps and [v0,v1] into nv equal steps; cells come with u changing fastest. Counts below 1, non-finite ends, or more than a million cells are refused.
bool DivideDomain2(const Domain2& d, int nu, int nv, std::vector<Domain2>& out);

struct Interval {
  double a = 0;
  double b = 0;
};
// Index of the first interval that contains x, ends included, whichever end is larger; NaN, or no interval containing x, is refused.
bool FindDomain(const std::vector<Interval>& list, double x, int& index);

// Items of a that are not in b, each once, in the order of first appearance in a (text compares by content, case counts).
Items SetDifference(const Items& a, const Items& b);
// True when the two lists share no item.
bool Disjoint(const Items& a, const Items& b);
// Index (from 0) and value of the number closest to target; the first wins a tie. An empty list, or a NaN anywhere, is refused.
bool FindSimilar(const Numbers& list, double target, int& index, double& value);
// Ordinal ascending order of the texts, byte by byte (upper case letters before lower case).
Items SortText(const Items& in);
// The list numbered gate (from 0) among several; a gate that is negative or not below the count is refused.
bool StreamFilter(const std::vector<Items>& streams, int gate, Items& out);

struct V3 {
  double x = 0;
  double y = 0;
  double z = 0;
};
// Turn point p about the line through `centre` along the cross product of the two directions, by the angle that carries direction `from` onto direction `to`.
// Zero or non-finite arguments are refused. When the cross product of the unit directions is below 1e-12 the directions are parallel (the point stays as it is)
// or, if their dot product is negative, opposite (no axis: refused).
bool RotateDirection(const V3& p, const V3& centre, const V3& from, const V3& to, V3& out);

}  // namespace dino8::kernel::gh_censustwentyfour
