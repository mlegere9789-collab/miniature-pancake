// SQ18 r1: repair tests for the camera-geometry rows of outscape_view.h whose mutation gate left single-line survivors that the clauses of the rows DO reach:
// D8-ENSCAPE-CAMERA-0005 (frame edges stay at ndc +-1 plus the lens-shift offset), D8-ENSCAPE-CAMERA-0007 (the corrected image keeps its order and horizontal position),
// D8-ENSCAPE-CAMERA-0008 (vertical shift seen at the vertical frame edge, any depth), D8-ENSCAPE-CAMERA-0013 (roll acts on the shifted image about the frame centre),
// D8-ENSCAPE-CAMERA-0006 and D8-ENSCAPE-VIEWS-0005 (a parallel projection is defined at every depth, behind the camera too) and D8-ENSCAPE-PANO-0003 (direction -> pixel at
// the seam and the absolute direction of the first and last column). Every expected value is derived in the comment above its test (pinhole similar triangles, rotation by a
// right angle, spherical longitude/latitude); none is read from the code under test.
#include <cmath>
#include <initializer_list>

#include "dino8/kernel/outscape_view.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::outscape;

bool Near18v(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// D8-ENSCAPE-CAMERA-0005 (clause: the frame edges are where the angles say). 18 mm on 36 mm gives tan(h/2) = 1; at 16:9 the sensor height is 20.25 mm, tan(v/2) = 9/16. A lens shift of s frame widths
// (or heights) moves the whole image by 2 s in ndc without changing the angles (the angles are properties of the lens, the shift only slides the sensor). With shiftX = 0.1 and shiftY = -0.05: the
// point at the right edge angle (5, 0, 5) lands at x = 1 + 0.2 = 1.2, y = 0 - 0.1 = -0.1, and the point at the top edge angle (0, 9/16 * 5, 5) at x = 0.2, y = 1 - 0.1 = 0.9; the vertical angle is
// still 2 atan(9/16). Negative control: with the shift sign reversed the right edge would be at 0.8.
D8_EXTRA_TEST(Sq18R1FrameEdgesCarryTheLensShiftOffsetAndKeepTheAngles) {
  PinholeCamera cam;
  cam.focalMm = 18.0;
  cam.aspect = 16.0 / 9.0;
  PinholeCamera shifted = cam;
  shifted.shiftX = 0.1;
  shifted.shiftY = -0.05;
  const Ndc right = ProjectPinhole(shifted, 5.0, 0.0, 5.0), top = ProjectPinhole(shifted, 0.0, 9.0 / 16.0 * 5.0, 5.0);
  d8test::Check(Near18v(right.x, 1.2, 1e-12) && Near18v(right.y, -0.1, 1e-12), "frame edges: the right-edge direction of a shifted camera lands at (1.2, -0.1)");
  d8test::Check(Near18v(top.x, 0.2, 1e-12) && Near18v(top.y, 0.9, 1e-12), "frame edges: the top-edge direction of a shifted camera lands at (0.2, 0.9)");
  d8test::Check(Near18v(VerticalFov(shifted), VerticalFov(cam), 1e-15) && Near18v(VerticalFov(shifted), 2.0 * std::atan(9.0 / 16.0), 1e-12), "frame edges: a lens shift leaves the vertical angle at 2 atan(9/16)");
  d8test::Check(!Near18v(right.x, 0.8, 0.1), "frame edges negative control: a shift is not subtracted");
}

// D8-ENSCAPE-CAMERA-0007 (perspective correction by vertical shift). The corrected 18 mm, 16:9 camera for a 20 degree pitch has shiftY = -0.5 tan 20 / (9/16) = -0.3235291 (hand value of the SQ8 test). A level camera sees a
// point at elevation angle phi at ndc y = tan(phi) / (9/16) + 2 shiftY, so the point at elevation 40 degrees (tan 40 = 0.8390996, 10 m ahead: (3, 10 tan 40, 10)) lands at (0.8390996 - 0.3639702) / 0.5625 =
// 0.8446745: ABOVE the frame centre (a point above the pitch direction must stay above it), and with an extra horizontal shift of 0.1 frame widths its x is (3 / 10) / 1 + 0.2 = 0.5 (a vertical correction does not
// disturb the horizontal position). The same direction at 0.5 m (z < 1) projects to the same ndc and is in front. Negative control: the uncorrected camera puts the 40 degree point at tan 40 / 0.5625 = 1.4917.
D8_EXTRA_TEST(Sq18R1CorrectedViewKeepsElevationOrderAndHorizontalPosition) {
  PinholeCamera cam;
  cam.focalMm = 18.0;
  cam.aspect = 16.0 / 9.0;
  PinholeCamera corrected = cam;
  corrected.shiftY = VerticalShiftForPitch(cam, 20.0 * 3.14159265358979323846 / 180.0);
  corrected.shiftX = 0.1;
  const double t40 = 0.8390996311772799;
  const Ndc far = ProjectPinhole(corrected, 3.0, 10.0 * t40, 10.0), near = ProjectPinhole(corrected, 0.15, 0.5 * t40, 0.5);
  d8test::Check(far.inFront && Near18v(far.x, 0.5, 1e-12) && Near18v(far.y, 0.8446744833974713, 1e-9) && far.y > 0.0, "perspective correction: the 40 degree elevation point lands above the centre at (0.5, 0.84467)");
  d8test::Check(near.inFront && Near18v(near.x, 0.5, 1e-12) && Near18v(near.y, 0.8446744833974713, 1e-9), "perspective correction: the same direction at 0.5 m is projected to the same place");
  d8test::Check(Near18v(ProjectPinhole(cam, 0.0, 10.0 * t40, 10.0).y, 1.4917, 1e-3), "perspective correction negative control: without the shift the point is at 1.4917");
}

// D8-ENSCAPE-CAMERA-0008 (lens shift at any depth, vertical angle). 18 mm on 36 mm, 16:9: tan(h/2) = 1, tan(v/2) = 9/16 (sensor height 20.25 mm). With shiftY = 0.1 the point at the TOP edge angle, (0, 9/16 z, z), lands
// at ndc y = 1 + 2 * 0.1 = 1.2 at every depth z (also z = 0.5 < 1 m), i.e. 0.1 frame heights = 90 px above the top of a 900 px frame (pixel y = (1 - 1.2) / 2 * 900 = -90). With shiftX = -0.25 the point at the left
// edge angle (-z, 0, z) lands at x = -1 - 0.5 = -1.5, pixel x = (-1.5 + 1) / 2 * 1600 = -400. On a 2:1 frame (tan(v/2) = 0.5) the top edge direction (0, 0.5 z, z) with shiftY 0.1 lands at y = 1.2 as well.
// Negative control: a vertical shift read as a fraction of the frame width would put the top edge at 1 + 0.2 * 16/9 = 1.356.
D8_EXTRA_TEST(Sq18R1ShiftAtTheFrameEdgeAnglesHoldsAtEveryDepth) {
  PinholeCamera cam;
  cam.focalMm = 18.0;
  cam.aspect = 16.0 / 9.0;
  cam.shiftY = 0.1;
  cam.shiftX = -0.25;
  bool topOk = true, leftOk = true, front = true;
  for (double z : {0.5, 3.0, 40.0}) {
    const Ndc top = ProjectPinhole(cam, 0.0, 9.0 / 16.0 * z, z), left = ProjectPinhole(cam, -z, 0.0, z);
    double px, py;
    NdcToPixel(top, 1600, 900, &px, &py);
    if (!Near18v(top.y, 1.2, 1e-12) || !Near18v(py, -90.0, 1e-9)) topOk = false;
    NdcToPixel(left, 1600, 900, &px, &py);
    if (!Near18v(left.x, -1.5, 1e-12) || !Near18v(px, -400.0, 1e-9)) leftOk = false;
    if (!top.inFront || !left.inFront) front = false;
  }
  d8test::Check(topOk, "lens shift: the top-edge direction lands 90 px above the frame at every depth (ndc y 1.2)");
  d8test::Check(leftOk && front, "lens shift: the left-edge direction lands 400 px left of the frame at every depth, and the points are in front");
  PinholeCamera wide = cam;
  wide.aspect = 2.0;
  wide.shiftX = 0.0;
  d8test::Check(Near18v(ProjectPinhole(wide, 0.0, 0.5 * 7.0, 7.0).y, 1.2, 1e-12), "lens shift: on a 2:1 frame the top-edge direction (tan(v/2) = 0.5) also lands at 1.2");
  d8test::Check(!Near18v(1.0 + 0.2 * 16.0 / 9.0, 1.2, 0.1), "lens shift negative control: a width-based vertical shift would give 1.356");
}

// D8-ENSCAPE-CAMERA-0013 (roll about the frame centre acts on the shifted image). A lens shift of s frame widths moves the image centre s * W pixels sideways; a roll by 90 degrees counter-clockwise about the frame
// centre then moves a point that is d pixels right of the centre to d pixels ABOVE it, and a point d pixels above to d pixels left. On a 1600 x 900 frame (18 mm, 16:9) shiftX = 0.1 puts the axis point 160 px right of
// the centre, so rolled by 90 degrees it is 160 px above: ndc (0, 160 / 450) = (0, 0.35556); shiftY = 0.1 puts it 90 px above, rolled 90 degrees it is 90 px left: ndc (-90 / 800, 0) = (-0.1125, 0). A point in
// front of the camera is flagged in front also when it is nearer than one unit (0.5 m) and rolled. Negative control: rolling clockwise puts the 160 px point 160 px below.
D8_EXTRA_TEST(Sq18R1RollTurnsTheShiftedImageAboutTheFrameCentre) {
  PinholeCamera cam;
  cam.focalMm = 18.0;
  cam.aspect = 16.0 / 9.0;
  cam.rollRad = 3.14159265358979323846 / 2.0;
  PinholeCamera sx = cam;
  sx.shiftX = 0.1;
  const Ndc a = ProjectPinhole(sx, 0.0, 0.0, 7.0);
  d8test::Check(a.inFront && Near18v(a.x, 0.0, 1e-12) && Near18v(a.y, 160.0 / 450.0, 1e-12), "roll: a point 160 px right of the centre goes 160 px above it after 90 degrees");
  PinholeCamera sy = cam;
  sy.shiftY = 0.1;
  const Ndc b = ProjectPinhole(sy, 0.0, 0.0, 7.0);
  d8test::Check(Near18v(b.x, -0.1125, 1e-12) && Near18v(b.y, 0.0, 1e-12), "roll: a point 90 px above the centre goes 90 px left of it after 90 degrees");
  const Ndc near = ProjectPinhole(cam, 0.1, 0.1, 0.5);
  d8test::Check(near.inFront, "roll: a point 0.5 m in front is in front of a rolled camera");
  PinholeCamera cw = sx;
  cw.rollRad = -cam.rollRad;
  d8test::Check(Near18v(ProjectPinhole(cw, 0.0, 0.0, 7.0).y, -160.0 / 450.0, 1e-12), "roll negative control: clockwise puts the 160 px point 160 px below");
}

// D8-ENSCAPE-CAMERA-0006 and D8-ENSCAPE-VIEWS-0005 (a parallel projection ignores the depth completely, so every point is projected whatever its depth: in front of the camera plane, in it, or behind it). Hand
// values for width 10 units, aspect 2: ndc = (x / 5, y / 2.5): the point (2, 1) is (0.4, 0.4) at depth 100, 0, -20 and -1e6, flagged in front each time (a plan camera looking down sees everything
// below it and above it on the same pixel).
D8_EXTRA_TEST(Sq18R1OrthographicProjectionIsDefinedAtEveryDepth) {
  OrthoCamera o;
  o.widthUnits = 10.0;
  o.aspect = 2.0;
  bool all = true;
  for (double z : {100.0, 1.0, 0.0, -20.0, -1e6}) {
    const Ndc n = ProjectOrtho(o, 2.0, 1.0, z);
    if (!n.inFront || !Near18v(n.x, 0.4, 1e-12) || !Near18v(n.y, 0.4, 1e-12)) all = false;
  }
  d8test::Check(all, "ortho: the point (2, 1) projects to (0.4, 0.4) and is in front at every depth, behind the camera included");
}

// D8-ENSCAPE-PANO-0003 (the seam). Hand values for an 8 x 3 panorama (row 1 is the horizon: (1 + 0.5) / 3 = 0.5): the last column is at longitude (7.5 / 8 - 0.5) * 360 = +157.5 degrees, direction
// (sin 157.5, 0, cos 157.5) = (0.3826834, 0, -0.9238795); the first column at -157.5 degrees: (-0.3826834, 0, -0.9238795): both on the back side, mirror images across the plane x = 0 (the last column right of the
// back point, the first left of it). Direction -> pixel: (1, 0, 0) is longitude +90 -> x = 6; (0, 1, 0) is the top (y = 0) and (0, -1, 0) the bottom (y = 3); (0, 0, 1) the centre (4, 1.5); (1, 1, 0) is longitude 90 and
// latitude 45: (6, 0.75); (2, 2, 2) (not normalised) is longitude 45, latitude asin(1 / sqrt 3) = 35.2643897 degrees: (5, (0.5 - 35.2643897 / 180) * 3) = (5, 0.9122602). The directions just either side of the back point,
// (+-0.001, 0, -1), land at x = 8 - 0.001 * 8 / (2 pi) = 7.9987268 and 0.0012732: opposite edges of the image. Negative control: mirrored longitude would put (1, 0, 0) at x = 2.
D8_EXTRA_TEST(Sq18R1SeamDirectionsAndTheirPixelsAreAbsolute) {
  const Dir3 last = EquirectPixelDirection(7, 1, 8, 3), first = EquirectPixelDirection(0, 1, 8, 3);
  d8test::Check(Near18v(last.x, 0.3826834323650898, 1e-12) && Near18v(last.y, 0.0, 1e-12) && Near18v(last.z, -0.9238795325112867, 1e-12), "seam: the last column looks 157.5 degrees to the right of the view direction");
  d8test::Check(Near18v(first.x, -0.3826834323650898, 1e-12) && Near18v(first.y, 0.0, 1e-12) && Near18v(first.z, -0.9238795325112867, 1e-12), "seam: the first column looks 157.5 degrees to the left");
  double px, py;
  EquirectDirectionToPixel({1.0, 0.0, 0.0}, 8, 3, &px, &py);
  d8test::Check(Near18v(px, 6.0, 1e-9) && Near18v(py, 1.5, 1e-9), "seam: +x is longitude +90 degrees (x = 6 of 8)");
  EquirectDirectionToPixel({0.0, 1.0, 0.0}, 8, 3, &px, &py);
  const double topY = py;
  EquirectDirectionToPixel({0.0, -1.0, 0.0}, 8, 3, &px, &py);
  d8test::Check(Near18v(topY, 0.0, 1e-9) && Near18v(py, 3.0, 1e-9), "seam: straight up is the top edge and straight down the bottom edge");
  EquirectDirectionToPixel({0.0, 0.0, 1.0}, 8, 3, &px, &py);
  d8test::Check(Near18v(px, 4.0, 1e-9) && Near18v(py, 1.5, 1e-9), "seam: the view direction is the image centre");
  EquirectDirectionToPixel({1.0, 1.0, 0.0}, 8, 3, &px, &py);
  d8test::Check(Near18v(px, 6.0, 1e-9) && Near18v(py, 0.75, 1e-9), "seam: (1, 1, 0) is longitude 90, latitude 45 degrees");
  EquirectDirectionToPixel({2.0, 2.0, 2.0}, 8, 3, &px, &py);
  d8test::Check(Near18v(px, 5.0, 1e-9) && Near18v(py, 0.9122601719540889, 1e-9), "seam: a direction need not be normalised (longitude 45, latitude 35.264 degrees)");
  double rx, ry, lx, ly;
  EquirectDirectionToPixel({0.001, 0.0, -1.0}, 8, 3, &rx, &ry);
  EquirectDirectionToPixel({-0.001, 0.0, -1.0}, 8, 3, &lx, &ly);
  d8test::Check(Near18v(rx, 7.9987268, 1e-6) && Near18v(lx, 0.0012732, 1e-6) && rx > 7.99 && lx < 0.01, "seam: directions just either side of the back point land on opposite edges (x = 7.99873 and 0.00127)");
  EquirectDirectionToPixel({1.0, 0.0, 0.0}, 8, 3, &px, &py);
  d8test::Check(!Near18v(px, 2.0, 0.5), "seam negative control: +x is on the right half of the image");
}

}  // namespace
