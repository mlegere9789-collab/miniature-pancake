// SQ22 r4 repair tests for the dimension geometry builders of dino8-app/src/commands/DimGeometry.h (rows D8-RHINO-ANNOT-0003 linear dimension, D8-RHINO-ANNOT-0009 diameter
// dimension, D8-RHINO-ANNOT-0011 radius dimension). Every expected number is plane geometry worked out by hand in the comment above the test (3-4-5 triangles, plain offsets).
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "test_registry.h"

#ifdef DINO8_TEST_HAS_APP_DRAFTING
#include "commands/DimGeometry.h"

namespace {

using dino8::kernel::NurbsCurve;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool NearPt(const Point3d& p, double x, double y, double z = 0, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }

}  // namespace

// D8-RHINO-ANNOT-0003. Hand values (world plane, text height 0.5, points (1,2) and (7,6)):
//  * Tags of the horizontal dimension with its line at y = 10: DimAligned 0, DimHorizontal 1, DimOffset 10, DimPlaneOrigin 0,0,0, DimPlaneX 1,0,0, DimPlaneY 0,1,0, DimP0 1,2,0, DimP1 7,6,0 (eight tags; a tag that was in the
//    map before the call is gone); vertical with its line at x = 12: DimHorizontal 0, DimOffset 12.
//  * Vertical dimension (line x = 12 from (12,2) to (12,6)): the label side is the left of the travel direction (0,4): z x (0,4,0) = (-4,0,0), so the label is at (12 - 0.3, 4) = (11.7, 4).
//  * Aligned dimension of (0,0) to (3,4) at offset 2: the unit side n = z x (3,4,0) / 5 = (-0.8, 0.6, 0); the line runs from (-1.6, 1.2) to (1.4, 5.2) (length 5, label "5"), the label is at the middle (-0.1, 3.2)
//    raised 0.3 along (-0.8, 0.6): (-0.34, 3.38); the extension lines run (0,0)-(-1.6,1.2) and (3,4)-(1.4,5.2); DimAligned 1.
//  * Style precision: the points (1,2) and (7.3,6) are 6.3 apart: no precision shows "6.3", precision 0 "6", precision 2 "6.30", with the suffix mm "6.30 mm".
//  * Extension line style: the extension from (1,2) up to the line at y = 10 is 8 long; offset 0.5 starts it at (1,2.5), extension 0.25 ends it at (1,10.25); only the offset: ends at (1,10); only the extension: starts at (1,2);
//    a negative offset and extension behave as none; an offset of 20 is limited to 0.95 x 8 = 7.6: the line starts at (1,9.6).
//  * Text centred on the line: with the label "6" (1 character) the gap half-width is 0.62 x 0.5 x 1 / 2 = 0.155, so the line is cut into (1,10)-(3.845,10) and (4.155,10)-(7,10), six curves in all, and the label sits on the
//    line at its middle (4,10). A label of 27 characters ("6", a blank and 25 letters) would need 0.31 x 27 / 2 = 4.19 but the gap is limited to 0.45 x 6 = 2.7: the pieces are (1,10)-(1.3,10) and (6.7,10)-(7,10).
//  * A dimension out of the plane: from (0,0,0) to (3,0,4) aligned with offset 0 the arrowhead at (0,0,0) has its barbs at tip - dir x 0.5 + side x 0.15 with dir = (-0.6,0,-0.8) and the unit side (0,-1,0):
//    (0.3, -0.15, 0.4) and (0.3, 0.15, 0.4).
D8_EXTRA_TEST(Sq22R4CadLinearDimensionTagsLabelSideStylesAndAligned) {
  using namespace dino8::app;
  LinearDimLayout h;
  h.aligned = false;
  h.horizontal = true;
  h.offset = 10;
  h.plane = ON_Plane(ON_origin, ON_xaxis, ON_yaxis);
  std::vector<NurbsCurve> curves;
  DimGlyphSpec text;
  std::map<std::string, std::string> tags;
  tags["Stale"] = "x";
  double len = 0;
  d8test::Check(BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), h, 0.5, curves, text, tags, &len), "horizontal dimension is built");
  d8test::Check(tags.size() == 8 && tags["DimAligned"] == "0" && tags["DimHorizontal"] == "1" && tags["DimOffset"] == "10" && tags["DimPlaneOrigin"] == "0,0,0" && tags["DimPlaneX"] == "1,0,0" && tags["DimPlaneY"] == "0,1,0" &&
                    tags["DimP0"] == "1,2,0" && tags["DimP1"] == "7,6,0" && !tags.count("Stale"),
                "horizontal dimension tags");
  LinearDimLayout v = h;
  v.horizontal = false;
  v.offset = 12;
  curves.clear();
  BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), v, 0.5, curves, text, tags, &len);
  d8test::Check(tags.size() == 8 && tags["DimHorizontal"] == "0" && tags["DimOffset"] == "12" && tags["DimAligned"] == "0" && NearPt(text.plane.origin, 11.7, 4) && text.center && Near(text.height, 0.5) && text.text == "4",
                "vertical dimension: tags and the label on the left of the picking direction at (11.7,4)");
  // aligned
  LinearDimLayout al = h;
  al.aligned = true;
  al.offset = 2;
  curves.clear();
  const bool oka = BuildLinearDimensionGeometry(Point3d(0, 0, 0), Point3d(3, 4, 0), al, 0.5, curves, text, tags, &len);
  d8test::Check(oka && curves.size() == 5 && Near(len, 5) && text.text == "5" && tags["DimAligned"] == "1" && NearPt(curves[0].ControlPointAt(0), -1.6, 1.2) && NearPt(curves[0].ControlPointAt(1), 1.4, 5.2) &&
                    NearPt(curves[1].ControlPointAt(0), 0, 0) && NearPt(curves[1].ControlPointAt(1), -1.6, 1.2) && NearPt(curves[2].ControlPointAt(0), 3, 4) && NearPt(curves[2].ControlPointAt(1), 1.4, 5.2) &&
                    NearPt(text.plane.origin, -0.34, 3.38),
                "aligned dimension: the line is offset 2 to the left of the travel direction, the label is raised along that side");
  // precision and suffix
  DimStyleParams st;
  curves.clear();
  BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7.3, 6, 0), h, 0.5, curves, text, tags, &len);
  const std::string plain = text.text;
  st.precision = 0;
  BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7.3, 6, 0), h, 0.5, curves, text, tags, &len, st);
  const std::string p0 = text.text;
  st.precision = 2;
  BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7.3, 6, 0), h, 0.5, curves, text, tags, &len, st);
  const std::string p2 = text.text;
  st.suffix = "mm";
  BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7.3, 6, 0), h, 0.5, curves, text, tags, &len, st);
  d8test::Check(plain == "6.3" && p0 == "6" && p2 == "6.30" && text.text == "6.30 mm", "label: automatic 6.3, precision 0 gives 6, precision 2 gives 6.30, with a suffix 6.30 mm");
  // extension lines with a style
  DimStyleParams es;
  es.ext_offset = 0.5;
  es.ext_extension = 0.25;
  curves.clear();
  BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), h, 0.5, curves, text, tags, &len, es);
  d8test::Check(curves.size() == 5 && NearPt(curves[1].ControlPointAt(0), 1, 2.5) && NearPt(curves[1].ControlPointAt(1), 1, 10.25) && NearPt(curves[2].ControlPointAt(0), 7, 6.5) && NearPt(curves[2].ControlPointAt(1), 7, 10.25),
                "extension lines: offset 0.5 from the point, 0.25 beyond the line");
  es.ext_extension = 0;
  curves.clear();
  BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), h, 0.5, curves, text, tags, &len, es);
  d8test::Check(NearPt(curves[1].ControlPointAt(0), 1, 2.5) && NearPt(curves[1].ControlPointAt(1), 1, 10), "extension lines: an offset alone ends on the dimension line");
  es.ext_offset = 0;
  es.ext_extension = 0.25;
  curves.clear();
  BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), h, 0.5, curves, text, tags, &len, es);
  d8test::Check(NearPt(curves[1].ControlPointAt(0), 1, 2) && NearPt(curves[1].ControlPointAt(1), 1, 10.25), "extension lines: an extension alone starts at the point");
  es.ext_offset = -1;
  es.ext_extension = -1;
  curves.clear();
  BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), h, 0.5, curves, text, tags, &len, es);
  d8test::Check(NearPt(curves[1].ControlPointAt(0), 1, 2) && NearPt(curves[1].ControlPointAt(1), 1, 10) && NearPt(curves[2].ControlPointAt(0), 7, 6) && NearPt(curves[2].ControlPointAt(1), 7, 10), "extension lines: negative offset and extension are none");
  es.ext_offset = 20;
  es.ext_extension = 0;
  curves.clear();
  BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), h, 0.5, curves, text, tags, &len, es);
  d8test::Check(NearPt(curves[1].ControlPointAt(0), 1, 9.6) && NearPt(curves[1].ControlPointAt(1), 1, 10), "extension lines: an offset of 20 is limited to 0.95 of the line (starts at (1,9.6))");
  // text centred on the line
  DimStyleParams cs;
  cs.text_centered_on_line = true;
  curves.clear();
  BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), h, 0.5, curves, text, tags, &len, cs);
  d8test::Check(curves.size() == 6 && NearPt(curves[0].ControlPointAt(0), 1, 10) && NearPt(curves[0].ControlPointAt(1), 3.845, 10) && NearPt(curves[1].ControlPointAt(0), 4.155, 10) && NearPt(curves[1].ControlPointAt(1), 7, 10) &&
                    NearPt(text.plane.origin, 4, 10),
                "text centred on the line: a gap of 0.31 each side of the middle and the label on the line");
  cs.suffix = "xxxxxxxxxxxxxxxxxxxxxxxxx";  // 25 characters + the space + "6" = 27 characters: the gap hits its limit
  curves.clear();
  BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), h, 0.5, curves, text, tags, &len, cs);
  d8test::Check(curves.size() == 6 && NearPt(curves[0].ControlPointAt(1), 1.3, 10) && NearPt(curves[1].ControlPointAt(0), 6.7, 10), "text centred on the line: a long label is limited to 0.45 of the line each side");
  // out of the plane: arrowhead barbs have the full width
  LinearDimLayout ap = h;
  ap.aligned = true;
  ap.offset = 0;
  curves.clear();
  BuildLinearDimensionGeometry(Point3d(0, 0, 0), Point3d(3, 0, 4), ap, 0.5, curves, text, tags, &len);
  d8test::Check(curves.size() == 5 && Near(len, 5) && NearPt(curves[3].ControlPointAt(0), 0.3, -0.15, 0.4) && NearPt(curves[3].ControlPointAt(1), 0, 0, 0) && NearPt(curves[3].ControlPointAt(2), 0.3, 0.15, 0.4),
                "an arrowhead of a dimension that leaves the plane keeps its full width: barbs (0.3,-0.15,0.4) and (0.3,0.15,0.4)");
}

// D8-RHINO-ANNOT-0009 and D8-RHINO-ANNOT-0011. Hand values (circle of centre (2,3), radius 5, text height 0.5, the line along +x with 3 extra, world plane):
//  * Tags: DimIsDiameter 1 (diameter) or 0 (radius), DimPlaneOrigin 0,0,0, DimPlaneX 1,0,0, DimPlaneY 0,1,0, DimDir 1,0,0, DimExtra 3, DimCenter 2,3,0, DimRadiusVal 5 (eight tags); a direction (3,4,0) is stored
//    normalised as 0.6,0.8,0; a tag that was in the map is gone.
//  * Precision: a radius of 5.3 prints "R 5.3" with no precision, "R 5" with precision 0 and "R 5.30" with precision 2; the diameter 10.6 prints "D 10.6", "D 11" (precision 0) and "D 10.60".
//  * The label plane is the dimension plane moved to the label point: (10.5, 3, 0) for the radius dimension above, and the label is centred.
D8_EXTRA_TEST(Sq22R4CadRadiusAndDiameterTagsPrecisionAndLabel) {
  using namespace dino8::app;
  RadiusDimLayout r;
  r.diameter = false;
  r.plane = ON_Plane(ON_origin, ON_xaxis, ON_yaxis);
  r.dir = Vector3d(1, 0, 0);
  r.extra = 3;
  std::vector<NurbsCurve> curves;
  DimGlyphSpec text;
  std::map<std::string, std::string> tags;
  tags["Stale"] = "x";
  double val = 0;
  d8test::Check(BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5, r, 0.5, curves, text, tags, &val), "radius dimension is built");
  d8test::Check(tags.size() == 8 && tags["DimIsDiameter"] == "0" && tags["DimPlaneOrigin"] == "0,0,0" && tags["DimPlaneX"] == "1,0,0" && tags["DimPlaneY"] == "0,1,0" && tags["DimDir"] == "1,0,0" && tags["DimExtra"] == "3" &&
                    tags["DimCenter"] == "2,3,0" && tags["DimRadiusVal"] == "5" && !tags.count("Stale") && text.center && Near(text.height, 0.5) && NearPt(text.plane.origin, 10.5, 3),
                "radius dimension: tags, centred label of height 0.5 at (10.5,3)");
  RadiusDimLayout d = r;
  d.diameter = true;
  d.dir = Vector3d(3, 4, 0);
  curves.clear();
  BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5, d, 0.5, curves, text, tags, &val);
  d8test::Check(tags["DimIsDiameter"] == "1" && tags["DimDir"] == "0.6,0.8,0" && tags["DimExtra"] == "3" && tags["DimRadiusVal"] == "5" && Near(val, 10), "diameter dimension: DimIsDiameter 1 and the direction stored normalised");
  DimStyleParams st;
  st.precision = -1;
  curves.clear();
  BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5.3, r, 0.5, curves, text, tags, &val, st);
  const std::string r_auto = text.text;
  st.precision = 0;
  BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5.3, r, 0.5, curves, text, tags, &val, st);
  const std::string r0 = text.text;
  st.precision = 2;
  BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5.3, r, 0.5, curves, text, tags, &val, st);
  const std::string r2 = text.text;
  d8test::Check(r_auto == "R 5.3" && r0 == "R 5" && r2 == "R 5.30" && tags["DimRadiusVal"] == "5.3", "radius label: automatic R 5.3, precision 0 R 5, precision 2 R 5.30");
  RadiusDimLayout dd = r;
  dd.diameter = true;
  st.precision = -1;
  BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5.3, dd, 0.5, curves, text, tags, &val, st);
  const std::string d_auto = text.text;
  st.precision = 0;
  BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5.3, dd, 0.5, curves, text, tags, &val, st);
  const std::string d0 = text.text;
  st.precision = 2;
  BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5.3, dd, 0.5, curves, text, tags, &val, st);
  d8test::Check(d_auto == "D 10.6" && d0 == "D 11" && text.text == "D 10.60" && Near(val, 10.6), "diameter label: automatic D 10.6, precision 0 D 11, precision 2 D 10.60");
}

#endif  // DINO8_TEST_HAS_APP_DRAFTING
