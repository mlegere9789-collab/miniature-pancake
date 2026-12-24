// SQ25 r2 test repair, dimension geometry rows (the application's commands/DimGeometry.h, compiled into the kernel test binary). Every expected value is derived in the comment above its
// check from plain geometry (3-4-5 triangles, perpendicular offsets, arrowhead width 0.6 x size) and from the documented tag format "%.10g,%.10g,%.10g"; none is an output of the code under test.
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "test_registry.h"

#ifdef DINO8_TEST_HAS_APP_DRAFTING
#include "commands/DimGeometry.h"

namespace {

using dino8::kernel::NurbsCurve;
using namespace dino8::app;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool NearPt(const Point3d& p, double x, double y, double z = 0, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }
bool NearV(const ON_3dVector& v, double x, double y, double z) { return Near(v.x, x) && Near(v.y, y) && Near(v.z, z); }

// An arrowhead is the closed triangle (corner, tip, corner, corner): its two base corners are `size` behind the tip (measured along the arrow) and 0.3 x size to each side, so the corners are 0.6 x
// size apart and the middle of the base is `size` from the tip, for any direction of the arrow.
bool ArrowHasSize(const NurbsCurve& c, double size) {
  if (c.ControlPointCount() != 4) return false;
  const Point3d a = c.ControlPointAt(0), tip = c.ControlPointAt(1), b = c.ControlPointAt(2), a2 = c.ControlPointAt(3);
  const Point3d mid((a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2);
  return Near(a.DistanceTo(b), 0.6 * size) && Near(mid.DistanceTo(tip), size) && Near(a.DistanceTo(a2), 0.0);
}

}  // namespace

// Shared by D8-RHINO-ANNOT-0003, -0009 and -0011. By hand:
// (1) the label text of a measurement. Auto precision (negative) writes 4.6 as "4.6"; precision 0 writes the fixed number with no decimals: "5"; precision 2: "4.60"; a suffix follows after one
//     space ("4.60 mm", "4.6 mm"); a value that rounds to zero is written without a sign ("-0.001" at precision 2 is "0.00").
// (2) the replay tags of a horizontal linear dimension of (1,2) and (7,6) with the line at y = 10 on the world plane: aligned "0", horizontal "1", offset "10" (the number 10), the plane
//     origin "0,0,0", its X axis "1,0,0", its Y axis "0,1,0", the points "1,2,0" and "7,6,0". Stale entries in the tag map and stale curves handed in are discarded.
D8_EXTRA_TEST(Sq25R2DimMeasurementTextAndLinearTags) {
  d8test::Check(FormatMeasurement(4.6, -1, "") == "4.6" && FormatMeasurement(4.6, 0, "") == "5" && FormatMeasurement(4.6, 2, "") == "4.60", "dimension text: auto precision 4.6, precision 0 gives 5, precision 2 gives 4.60");
  d8test::Check(FormatMeasurement(4.6, 2, "mm") == "4.60 mm" && FormatMeasurement(4.6, -1, "mm") == "4.6 mm" && FormatMeasurement(-0.001, 2, "") == "0.00", "dimension text: a suffix follows after one space and a zero is never signed");
  LinearDimLayout h;
  h.aligned = false;
  h.horizontal = true;
  h.offset = 10;
  h.plane = ON_Plane(ON_origin, ON_xaxis, ON_yaxis);
  std::vector<NurbsCurve> curves(2);
  DimGlyphSpec text;
  std::map<std::string, std::string> tags = {{"Stale", "x"}};
  double len = 0;
  const bool ok = BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), h, 0.5, curves, text, tags, &len);
  const std::map<std::string, std::string> expect = {{"DimAligned", "0"}, {"DimHorizontal", "1"}, {"DimOffset", "10"}, {"DimPlaneOrigin", "0,0,0"}, {"DimPlaneX", "1,0,0"}, {"DimPlaneY", "0,1,0"}, {"DimP0", "1,2,0"}, {"DimP1", "7,6,0"}};
  d8test::Check(ok && curves.size() == 5, "linear dimension: stale curves are discarded (five curves)");
  d8test::Check(tags == expect, "linear dimension: the replay tags hold the layout and both points, stale entries are gone");
  d8test::Check(text.center, "linear dimension: the label is centred on its point");
  LinearDimLayout v = h;
  v.horizontal = false;
  v.offset = 12;
  std::map<std::string, std::string> vt;
  BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), v, 0.5, curves, text, vt, &len);
  d8test::Check(vt["DimHorizontal"] == "0" && vt["DimOffset"] == "12" && vt["DimAligned"] == "0" && vt.size() == 8, "linear dimension: a vertical dimension has horizontal 0 and offset 12 in its tags");
}

// D8-RHINO-ANNOT-0003 (more). By hand:
// (1) label side of an aligned dimension: points (0,0) and (3,4) (length 5, label "5"), text height 1, offset 2 to the left of the direction (the unit left normal of (3,4) is (-4,3)/5): the dimension
//     line runs (-1.6,1.2)-(1.4,5.2), its middle is (-0.1,3.2) and the label is raised 0.6 x 1 on the side of +y of the normal: (-0.1,3.2) + 0.6 (-0.8,0.6) = (-0.58,3.56). Giving the points the
//     other way round ((3,4) then (0,0)) the left normal is (4,-3)/5, the line is (3,4)+2(0.8,-0.6) = (4.6,2.8) to (1.6,-1.2) and the label is still on the +y side of the line: middle (3.1,0.8) +
//     0.6 (-0.8,0.6) = (2.62,1.16).
// (2) the arrowhead of an aligned dimension of 3D points (0,0,0) and (3,0,4), text height 0.5, on the world plane: the length is 5, the arrow has its base 0.5 behind the tip along the line and
//     0.15 to each side, whatever the direction (the corners are 0.3 apart, their middle 0.5 from the tip).
// (3) extension lines with a style gap and overshoot: points (1,2), (7,6), horizontal line at y = 10, gap 0.2 and overshoot 0.3: the first extension line runs from (1,2.2) to (1,10.3), the
//     second from (7,6.2) to (7,10.3). A gap of 100 is limited to 95 % of the length: (1,2) to (1,10) is 8 long, so the line starts at (1,9.6). A gap of 0 with an overshoot of 0.3 still
//     extends the line past the dimension line: (1,2) to (1,10.3).
// (4) the label plane of a dimension drawn on the plane through (0,5,0) with X axis (1,0,0) and Y axis (0,0,1) (so its normal is (0,-1,0)): the label has that plane with its origin moved to
//     the label point, and is centred. Points (1,5,2), (7,5,6) with the line at height 10: label point (4,5,10) + 0.3 (0,0,1) = (4,5,10.3).
D8_EXTRA_TEST(Sq25R2LinearDimensionAlignedLabelSideStyleGapsAndLabelPlane) {
  LinearDimLayout al;
  al.aligned = true;
  al.offset = 2;
  al.plane = ON_Plane(ON_origin, ON_xaxis, ON_yaxis);
  std::vector<NurbsCurve> curves;
  DimGlyphSpec text;
  std::map<std::string, std::string> tags;
  double len = 0;
  bool ok = BuildLinearDimensionGeometry(Point3d(0, 0, 0), Point3d(3, 4, 0), al, 1.0, curves, text, tags, &len);
  d8test::Check(ok && Near(len, 5) && text.text == "5" && NearPt(text.plane.origin, -0.58, 3.56) && NearPt(curves[0].ControlPointAt(0), -1.6, 1.2) && NearPt(curves[0].ControlPointAt(1), 1.4, 5.2), "aligned dimension: line offset 2 to the left, label on the +y side at (-0.58,3.56)");
  ok = BuildLinearDimensionGeometry(Point3d(3, 4, 0), Point3d(0, 0, 0), al, 1.0, curves, text, tags, &len);
  d8test::Check(ok && NearPt(curves[0].ControlPointAt(0), 4.6, 2.8) && NearPt(curves[0].ControlPointAt(1), 1.6, -1.2) && NearPt(text.plane.origin, 2.62, 1.16), "aligned dimension, points reversed: line on the other side, label still on the +y side at (2.62,1.16)");
  al.offset = 0;
  ok = BuildLinearDimensionGeometry(Point3d(0, 0, 0), Point3d(3, 0, 4), al, 0.5, curves, text, tags, &len);
  d8test::Check(ok && Near(len, 5) && curves.size() == 5 && ArrowHasSize(curves[3], 0.5) && ArrowHasSize(curves[4], 0.5), "aligned dimension of 3D points: both arrowheads are 0.5 long and 0.3 wide");
  LinearDimLayout h = al;
  h.aligned = false;
  h.horizontal = true;
  h.offset = 10;
  DimStyleParams st;
  st.ext_offset = 0.2;
  st.ext_extension = 0.3;
  ok = BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), h, 0.5, curves, text, tags, &len, st);
  d8test::Check(ok && curves.size() == 5 && NearPt(curves[1].ControlPointAt(0), 1, 2.2) && NearPt(curves[1].ControlPointAt(1), 1, 10.3) && NearPt(curves[2].ControlPointAt(0), 7, 6.2) && NearPt(curves[2].ControlPointAt(1), 7, 10.3),
                "extension lines: a gap of 0.2 at the measured point and an overshoot of 0.3 past the dimension line");
  st.ext_offset = 100;
  BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), h, 0.5, curves, text, tags, &len, st);
  d8test::Check(NearPt(curves[1].ControlPointAt(0), 1, 9.6), "extension lines: the gap is limited to 95 % of the length");
  st.ext_offset = 0;
  BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), h, 0.5, curves, text, tags, &len, st);
  d8test::Check(NearPt(curves[1].ControlPointAt(0), 1, 2) && NearPt(curves[1].ControlPointAt(1), 1, 10.3), "extension lines: an overshoot alone extends the line past the dimension line");
  LinearDimLayout w;
  w.aligned = false;
  w.horizontal = true;
  w.offset = 10;
  w.plane = ON_Plane(ON_3dPoint(0, 5, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, 0, 1));
  ok = BuildLinearDimensionGeometry(Point3d(1, 5, 2), Point3d(7, 5, 6), w, 0.5, curves, text, tags, &len);
  d8test::Check(ok && NearPt(text.plane.origin, 4, 5, 10.3) && NearV(text.plane.xaxis, 1, 0, 0) && NearV(text.plane.yaxis, 0, 0, 1) && NearV(text.plane.zaxis, 0, -1, 0) && text.center, "linear dimension on a wall plane: the label has that plane, moved to (4,5,10.3), centred");
}

// D8-RHINO-ANNOT-0009 and -0011 (circle at (2,3) of radius 5, text height 0.5, line along +x with 3 extra). By hand:
// Radius: the line runs from the centre (2,3) to (2+5+3,3) = (10,3); the value is 5 (label "R 5"); one arrowhead with its tip on the circle at (7,3). The label point is the line's end moved on by
// the text height: (10.5,3). Tags: DimIsDiameter 0, plane origin "0,0,0", X "1,0,0", Y "0,1,0", DimDir "1,0,0", DimExtra "3", DimCenter "2,3,0", DimRadiusVal "5".
// Diameter: the line runs from the far side of the circle (-3,3) to (10,3); two arrowheads, tips at (-3,3) and (7,3); the value is 10 (label "D 10", "D 10.00 mm" with precision 2 and the suffix
// mm); DimIsDiameter 1. A direction with a part along the plane normal ((0.6,0,0.8)) still gives arrowheads 0.5 long and 0.3 wide (the width direction is the unit normal to the arrow and the
// plane normal). A plane through (1,1,1) with X axis (0,1,0) and Y axis (0,0,1) (normal (1,0,0)) is the plane of the label, whose point is the line end + text height along the direction.
D8_EXTRA_TEST(Sq25R2RadiusAndDiameterDimensionTagsLabelsAndArrowheads) {
  RadiusDimLayout r;
  r.diameter = false;
  r.plane = ON_Plane(ON_origin, ON_xaxis, ON_yaxis);
  r.dir = Vector3d(1, 0, 0);
  r.extra = 3;
  std::vector<NurbsCurve> curves(3);
  DimGlyphSpec text;
  std::map<std::string, std::string> tags = {{"Stale", "x"}};
  double val = 0;
  bool ok = BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5.0, r, 0.5, curves, text, tags, &val);
  const std::map<std::string, std::string> expect = {{"DimIsDiameter", "0"}, {"DimPlaneOrigin", "0,0,0"}, {"DimPlaneX", "1,0,0"}, {"DimPlaneY", "0,1,0"}, {"DimDir", "1,0,0"}, {"DimExtra", "3"}, {"DimCenter", "2,3,0"}, {"DimRadiusVal", "5"}};
  d8test::Check(ok && curves.size() == 2 && Near(val, 5) && text.text == "R 5" && NearPt(curves[0].ControlPointAt(0), 2, 3) && NearPt(curves[0].ControlPointAt(1), 10, 3) && NearPt(curves[1].ControlPointAt(1), 7, 3), "radius dimension: stale curves are discarded, line (2,3)-(10,3), arrow tip on the circle at (7,3), value 5");
  d8test::Check(tags == expect, "radius dimension: the replay tags hold the layout, centre and radius, stale entries are gone");
  d8test::Check(text.center && NearPt(text.plane.origin, 10.5, 3), "radius dimension: the label is centred at (10.5,3)");
  r.diameter = true;
  ok = BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5.0, r, 0.5, curves, text, tags, &val);
  d8test::Check(ok && curves.size() == 3 && Near(val, 10) && text.text == "D 10" && NearPt(curves[0].ControlPointAt(0), -3, 3) && NearPt(curves[0].ControlPointAt(1), 10, 3), "diameter dimension: line (-3,3)-(10,3), value 10, label \"D 10\"");
  d8test::Check(NearPt(curves[1].ControlPointAt(1), -3, 3) && NearPt(curves[2].ControlPointAt(1), 7, 3) && ArrowHasSize(curves[1], 0.5) && ArrowHasSize(curves[2], 0.5), "diameter dimension: arrow tips at (-3,3) and (7,3), each 0.5 long and 0.3 wide");
  d8test::Check(tags["DimIsDiameter"] == "1" && tags.size() == 8 && tags["DimRadiusVal"] == "5" && tags["DimCenter"] == "2,3,0", "diameter dimension: the tags say diameter and keep the radius");
  DimStyleParams st;
  st.precision = 2;
  st.suffix = "mm";
  BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5.0, r, 0.5, curves, text, tags, &val, st);
  d8test::Check(text.text == "D 10.00 mm", "diameter dimension: the style's precision and suffix are applied");
  r.dir = Vector3d(0.6, 0, 0.8);
  ok = BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5.0, r, 0.5, curves, text, tags, &val);
  d8test::Check(ok && ArrowHasSize(curves[1], 0.5) && ArrowHasSize(curves[2], 0.5) && NearPt(curves[2].ControlPointAt(1), 5, 3, 4) && NearPt(curves[1].ControlPointAt(1), -1, 3, -4), "dimension arrowheads keep their size for a direction with a part along the plane normal");
  RadiusDimLayout t;
  t.diameter = false;
  t.plane = ON_Plane(ON_3dPoint(1, 1, 1), ON_3dVector(0, 1, 0), ON_3dVector(0, 0, 1));
  t.dir = Vector3d(0, 1, 0);
  t.extra = 3;
  ok = BuildRadiusDimensionGeometry(Point3d(1, 2, 3), 5.0, t, 0.5, curves, text, tags, &val);
  d8test::Check(ok && NearV(text.plane.xaxis, 0, 1, 0) && NearV(text.plane.yaxis, 0, 0, 1) && NearV(text.plane.zaxis, 1, 0, 0) && NearPt(text.plane.origin, 1, 10.5, 3) && tags["DimPlaneOrigin"] == "1,1,1" && tags["DimPlaneX"] == "0,1,0" && tags["DimPlaneY"] == "0,0,1",
                "radius dimension on a plane through (1,1,1): the label has that plane, its point is (1,10.5,3)");
}
#endif  // DINO8_TEST_HAS_APP_DRAFTING
