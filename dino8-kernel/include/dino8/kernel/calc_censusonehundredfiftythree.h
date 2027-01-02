#pragma once

// Small closed-form calculation functions behind the census153 family of Register rows (vector axes and subtraction, world planes, bounding box
// corners, colour channels and lightness, colour range sampling, closed-mesh volume and centroid, point to segment distance, polyline closure and
// equal division, point equality within a tolerance, rounding to a whole number and three text functions). Every definition here is this model's own.
// Every numeric function takes its arguments as one flat list of numbers and returns an empty string when it worked, otherwise a message that names
// the offending argument; on a refusal the result the caller passed is left exactly as it was and nothing throws.
#include <string>
#include <vector>

namespace dino8::kernel::calc_censusonehundredfiftythree {

using Vec = std::vector<double>;

// The three world axes as unit vectors (no input).
std::string XAxis(const Vec& in, Vec& out);
std::string YAxis(const Vec& in, Vec& out);
std::string ZAxis(const Vec& in, Vec& out);
// a - b for two vectors of three numbers (six numbers in).
std::string VectorSubtract(const Vec& in, Vec& out);
// World planes through an origin (no input or three numbers, default the origin): the result is origin, x axis, y axis, normal (12 numbers),
// the normal being the cross product of the x axis and the y axis.
std::string PlaneXY(const Vec& in, Vec& out);
std::string PlaneXZ(const Vec& in, Vec& out);
std::string PlaneYZ(const Vec& in, Vec& out);
// Lowest and highest corner of the axis-aligned box of a list of points (3 numbers per point, at least one point).
std::string BoundingBoxMin(const Vec& in, Vec& out);
std::string BoundingBoxMax(const Vec& in, Vec& out);
// Colours are one whole number 0 to 4294967295 (alpha, red, green, blue bytes from the top). Channel bytes, lightness and saturation (HSL).
std::string ColorAlpha(const Vec& in, Vec& out);
std::string ColorRed(const Vec& in, Vec& out);
std::string ColorGreen(const Vec& in, Vec& out);
std::string ColorBlue(const Vec& in, Vec& out);
std::string ColorBrightness(const Vec& in, Vec& out);
std::string ColorSaturation(const Vec& in, Vec& out);
std::string ColorComponents(const Vec& in, Vec& out);  // alpha, red, green, blue
// in = t, stop count n (2 to 32), then n pairs (parameter, colour); parameters strictly increasing inside 0 to 1; result one colour.
std::string ColorAtParameter(const Vec& in, Vec& out);
// in = vertex count nv, triangle count nt, 3*nv coordinates, 3*nt vertex indices; the triangles must form a closed, consistently oriented surface.
std::string SolidVolume(const Vec& in, Vec& out);
std::string SolidCentroid(const Vec& in, Vec& out);
// in = point, segment start, segment end (9 numbers); result is the distance.
std::string DistancePointSegment(const Vec& in, Vec& out);
// in = 3 numbers per polyline point (at least 2 points); result 1 or 0.
std::string PolylineIsClosed(const Vec& in, Vec& out);
// in = part count k (1 to 1000), then the polyline points; result k+1 points at equal distances along the polyline.
std::string PolylineDivideEqually(const Vec& in, Vec& out);
// in = point, point, tolerance (7 numbers); result 1 when the distance is at most the tolerance, else 0.
std::string PointsAlmostEqual(const Vec& in, Vec& out);
// in = one number; rounded to the nearest whole number, halves away from zero.
std::string RoundInt(const Vec& in, Vec& out);
// Text functions: lengths in bytes, positions from 1.
std::string StrLen(const std::string& s, double& out);
std::string StrStr(const std::string& haystack, const std::string& needle, double& out);
std::string StrSub(const std::string& s, double first, double count, std::string& out);

}  // namespace dino8::kernel::calc_censusonehundredfiftythree
