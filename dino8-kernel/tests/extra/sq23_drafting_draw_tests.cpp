// SQ23 drafting: donuts, the TRACEWID width, annotation sizes at a view scale, the DIMRND rounding increment and the DIMTZIN zero suppression of tolerance text
// (cad2d_sq23_draw.h, cad2d_sq16_dim.h, cad2d_sq19_dim.h, cad2d_sysvars.h).
// Rows: D8-AUTOCAD-DRAW-0057, D8-AUTOCAD-CENSUS-0570, D8-REVIT-ANNOT-0051, D8-AUTOCAD-CENSUS-1017, D8-AUTOCAD-CENSUS-0323.
// Oracle: plane geometry (a bulge b is tan(sweep/4): the arc radius over a chord c is c (1 + b^2) / (4 b); the area a wide arc covers is its length times its width, a ring
// has area pi (OD^2 - ID^2) / 4), arithmetic on the values written in the comments, and the plain text of numbers (zero suppression: bit 4 leaves out the zero before the
// separator, bit 8 the zeros after the last non-zero place). Every expected value is worked out by hand in the comment above its check.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq19_dim.h"
#include "dino8/kernel/cad2d_sq23_draw.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::cad2d;
using namespace dino8::kernel::cad2d::sq23;
using dino8::kernel::cad2d::sq19::DimToleranceText;
using dino8::kernel::cad2d::sq19::ToleranceText;
namespace sv = dino8::kernel::cad2d::sv;

constexpr double kPiT = 3.14159265358979323846;
bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
bool At(P2 p, double x, double y, double t = 1e-9) { return Near(p.x, x, t) && Near(p.y, y, t); }

// Area covered by a closed wide polyline of arcs, taken from the vertices alone: for each segment the radius from the chord and bulge, the length r * 4 atan(b), times the
// mean width. Also the smallest and largest distance from the arcs' centre line at the centre line's radius +- half width.
struct Cover {
  double area = 0, inner = 1e300, outer = 0;
};
Cover CoverOf(const WidePline& p) {
  Cover c;
  const size_t n = p.v.size();
  for (size_t i = 0; i < n; ++i) {
    const WideVertex& a = p.v[i];
    const WideVertex& b = p.v[(i + 1) % n];
    const double chord = std::hypot(b.p.x - a.p.x, b.p.y - a.p.y);
    const double r = chord * (1 + a.bulge * a.bulge) / (4 * std::fabs(a.bulge));
    const double len = r * 4 * std::atan(std::fabs(a.bulge));
    const double w = 0.5 * (a.w0 + a.w1);
    c.area += len * w;
    c.inner = std::min(c.inner, r - 0.5 * std::min(a.w0, a.w1));
    c.outer = std::max(c.outer, r + 0.5 * std::max(a.w0, a.w1));
  }
  return c;
}

// DRAW-0057: a donut is a closed wide polyline by inside and outside diameter and centre, for several centres, solid when the inside diameter is 0.
D8_EXTRA_TEST(Sq23DonutClosedWidePolylines) {
  // Inside 2, outside 4 at the origin: middle radius (2 + 4) / 4 = 1.5, width (4 - 2) / 2 = 1; vertices (-1.5,0) and (1.5,0), both bulges 1 (half circles), both widths 1.
  DonutResult d = MakeDonuts(2, 4, {{0, 0}});
  d8test::Check(d.ok && d.rings.size() == 1 && d.rings[0].closed && d.rings[0].v.size() == 2, "one closed polyline of two vertices");
  const WidePline& p = d.rings[0];
  d8test::Check(At(p.v[0].p, -1.5, 0) && At(p.v[1].p, 1.5, 0), "the vertices are the points left and right of the centre at the middle radius 1.5");
  d8test::Check(Near(p.v[0].bulge, 1) && Near(p.v[1].bulge, 1), "both arcs are counter-clockwise half circles (bulge 1)");
  d8test::Check(Near(p.v[0].w0, 1) && Near(p.v[0].w1, 1) && Near(p.v[1].w0, 1) && Near(p.v[1].w1, 1), "the width is (4 - 2) / 2 = 1 all round");
  d8test::Check(!p.solid, "an inside diameter above 0 is not a solid disc");
  // The covered ring: area 2 * pi * 1.5 * 1 = 3 pi = pi (16 - 4) / 4; from radius 1 to radius 2.
  Cover c = CoverOf(p);
  d8test::Check(Near(c.area, 3 * kPiT, 1e-9) && Near(c.inner, 1, 1e-12) && Near(c.outer, 2, 1e-12), "the polyline covers the ring from radius 1 to radius 2: area 3 pi");
  // Inside 0, outside 4: middle radius 1, width 2: the stroke covers radius 0 to 2, the whole disc of area 4 pi, flagged solid.
  d = MakeDonuts(0, 4, {{0, 0}});
  c = CoverOf(d.rings[0]);
  d8test::Check(d.ok && d.rings[0].solid && At(d.rings[0].v[0].p, -1, 0) && Near(d.rings[0].v[0].w0, 2) && Near(c.area, 4 * kPiT, 1e-9) && Near(c.inner, 0, 1e-12) && Near(c.outer, 2, 1e-12),
                "inside diameter 0: width 2 on radius 1, the disc of radius 2, solid");
  // Several centres: one donut per centre in order, each about its own centre.
  d = MakeDonuts(1, 3, {{0, 0}, {10, 5}, {-4, -2}});
  d8test::Check(d.ok && d.rings.size() == 3 && At(d.rings[1].v[0].p, 9, 5) && At(d.rings[1].v[1].p, 11, 5) && At(d.rings[2].v[0].p, -5, -2) && At(d.rings[2].v[1].p, -3, -2) && At(d.rings[0].v[1].p, 1, 0),
                "three centres: three donuts with middle radius 1 about (0,0), (10,5) and (-4,-2)");
  // Any pair of diameters covers exactly the ring between them.
  struct Case { double id, od; };
  const Case cases[] = {{0.5, 3}, {1, 10}, {0, 7}, {2.5, 2.6}, {9, 9.5}};
  bool ring = true;
  for (const Case& k : cases) {
    const DonutResult e = MakeDonuts(k.id, k.od, {{3, -1}});
    const Cover cv = CoverOf(e.rings[0]);
    ring = ring && e.ok && Near(cv.area, kPiT * (k.od * k.od - k.id * k.id) / 4, 1e-9) && Near(cv.inner, k.id / 2, 1e-12) && Near(cv.outer, k.od / 2, 1e-12) && e.rings[0].solid == (k.id == 0);
  }
  d8test::Check(ring, "five diameter pairs: the area is pi (OD^2 - ID^2) / 4, from radius ID/2 to radius OD/2");
  // Small donuts: inside 0.1 and outside 0.5 about (2,3): middle radius 0.15, width 0.2: vertices (1.85,3) and (2.15,3); outside 1 with inside 0 is a solid disc of width 0.5.
  d = MakeDonuts(0.1, 0.5, {{2, 3}});
  d8test::Check(d.ok && At(d.rings[0].v[0].p, 1.85, 3) && At(d.rings[0].v[1].p, 2.15, 3) && Near(d.rings[0].v[0].w0, 0.2), "a small donut: inside 0.1, outside 0.5");
  d = MakeDonuts(0, 1, {{0, 0}});
  d8test::Check(d.ok && d.rings[0].solid && At(d.rings[0].v[0].p, -0.25, 0) && Near(d.rings[0].v[0].w0, 0.5), "outside diameter 1: solid disc, width 0.5 on radius 0.25");
  // Refusals: outside not positive, inside negative, inside not less than outside, no centre, not a number.
  d8test::Check(!MakeDonuts(0, 0, {{0, 0}}).ok && !MakeDonuts(0, -2, {{0, 0}}).ok, "an outside diameter of 0 or less is refused");
  d8test::Check(!MakeDonuts(-1, 4, {{0, 0}}).ok, "a negative inside diameter is refused");
  d8test::Check(!MakeDonuts(4, 4, {{0, 0}}).ok && !MakeDonuts(5, 4, {{0, 0}}).ok && MakeDonuts(3.999, 4, {{0, 0}}).ok, "an inside diameter equal to or above the outside diameter is refused, just below is fine");
  d8test::Check(!MakeDonuts(1, 4, {}).ok, "no centre is refused");
  d8test::Check(!MakeDonuts(std::nan(""), 4, {{0, 0}}).ok && !MakeDonuts(1, INFINITY, {{0, 0}}).ok, "a value that is not a finite number is refused");
}

// CENSUS-0570: TRACEWID, the default width of a trace.
D8_EXTRA_TEST(Sq23TracewidIsTheDefaultTraceWidth) {
  sv::Store s(false), m(true);
  // The variable exists, starts at 0.05 in an imperial and 1 in a metric drawing and is stored with the drawing.
  d8test::Check(Near(s.Num("TRACEWID"), 0.05) && Near(m.Num("TRACEWID"), 1.0), "TRACEWID starts at 0.05 imperial and 1 metric");
  const sv::Def* def = sv::Find("tracewid");
  d8test::Check(def != nullptr && def->drawing && !def->readonly, "TRACEWID is found in any case, is stored in the drawing and can be set");
  // A trace along (0,0)-(10,0): half width 0.025 either side; corners left of the direction first: (0,0.025) (10,0.025) (10,-0.025) (0,-0.025).
  Trace t = TraceFromSegment(s, {0, 0}, {10, 0});
  d8test::Check(t.ok && Near(t.width, 0.05) && At(t.c[0], 0, 0.025) && At(t.c[1], 10, 0.025) && At(t.c[2], 10, -0.025) && At(t.c[3], 0, -0.025), "a new trace is 0.05 wide: corners at y = +-0.025");
  // Setting TRACEWID to 0.5 changes the next trace: y = +-0.25.
  d8test::Check(s.SetNumber("TRACEWID", 0.5) == sv::Res::Ok && Near(s.Num("TRACEWID"), 0.5), "TRACEWID 0.5 is accepted");
  t = TraceFromSegment(s, {0, 0}, {10, 0});
  d8test::Check(t.ok && Near(t.width, 0.5) && At(t.c[0], 0, 0.25) && At(t.c[2], 10, -0.25), "the next trace is 0.5 wide");
  // A width given with the trace overrides the variable and leaves it alone: 2 wide -> y = +-1.
  t = TraceFromSegment(s, {0, 0}, {10, 0}, 2);
  d8test::Check(t.ok && Near(t.width, 2) && At(t.c[0], 0, 1) && At(t.c[3], 0, -1) && Near(s.Num("TRACEWID"), 0.5), "a given width of 2 is used and TRACEWID stays 0.5");
  // A slanted trace (0,0)-(3,4), width 1: the unit normal to the left is (-0.8,0.6), half width 0.5: offset (-0.4,0.3): corners (-0.4,0.3) (2.6,4.3) (3.4,3.7) (0.4,-0.3).
  t = TraceFromSegment(s, {0, 0}, {3, 4}, 1);
  d8test::Check(t.ok && At(t.c[0], -0.4, 0.3) && At(t.c[1], 2.6, 4.3) && At(t.c[2], 3.4, 3.7) && At(t.c[3], 0.4, -0.3), "a slanted trace is offset along the normal by half the width");
  // A trace shorter than 1: (0,0)-(0.5,0) at the start width 0.05: corners (0,0.025) (0.5,0.025) (0.5,-0.025) (0,-0.025).
  t = TraceFromSegment(s, {0, 0}, {0.5, 0}, 0.05);
  d8test::Check(t.ok && At(t.c[0], 0, 0.025) && At(t.c[1], 0.5, 0.025) && At(t.c[2], 0.5, -0.025) && At(t.c[3], 0, -0.025), "a short trace of 0.5 is a trace");
  // The metric start width gives 1: y = +-0.5.
  t = TraceFromSegment(m, {0, 0}, {10, 0});
  d8test::Check(t.ok && At(t.c[0], 0, 0.5) && At(t.c[3], 0, -0.5), "the metric default trace is 1 wide");
  // Refusals: no length, a width of 0 given, and the variable refuses 0, a negative number and a word.
  d8test::Check(!TraceFromSegment(s, {1, 1}, {1, 1}).ok && !TraceFromSegment(s, {0, 0}, {1, 0}, 0.0).ok, "a trace of no length or no width is no trace");
  d8test::Check(s.SetNumber("TRACEWID", 0) == sv::Res::OutOfRange && s.SetNumber("TRACEWID", -1) == sv::Res::OutOfRange && s.SetText("TRACEWID", "wide") == sv::Res::BadType && Near(s.Num("TRACEWID"), 0.5),
                "0, -1 and a word are refused and leave 0.5");
  d8test::Check(s.SetText("TRACEWID", "0.125") == sv::Res::Ok && Near(s.Num("TRACEWID"), 0.125), "text 0.125 is read");
}

// ANNOT-0051: annotation sizes follow the view scale.
D8_EXTRA_TEST(Sq23AnnotationSizeFollowsTheViewScale) {
  double model = 0, paper = 0;
  // 2.5 mm of printed text: in a 1:50 view the text is 2.5 * 50 = 125 high, in a 1:100 view 250.
  d8test::Check(AnnotationModelSize(2.5, "1:50", model) && Near(model, 125), "2.5 mm at 1:50 is 125 in the model");
  d8test::Check(AnnotationModelSize(2.5, "1:100", model) && Near(model, 250), "2.5 mm at 1:100 is 250 in the model");
  // The two model sizes print at the same paper size, 2.5 mm; the same model size does not (125 at 1:100 prints 1.25 mm).
  d8test::Check(AnnotationPaperSize(125, "1:50", paper) && Near(paper, 2.5) && AnnotationPaperSize(250, "1:100", paper) && Near(paper, 2.5), "125 at 1:50 and 250 at 1:100 both print 2.5 mm");
  d8test::Check(AnnotationPaperSize(125, "1:100", paper) && Near(paper, 1.25) && AnnotationPaperSize(125, "1:20", paper) && Near(paper, 6.25), "the same model size of 125 prints 1.25 mm at 1:100 and 6.25 mm at 1:20");
  // 1:1 leaves the size; an enlarged view 2:1 halves it (2.5 mm printed is 1.25 in the model).
  d8test::Check(AnnotationModelSize(3.5, "1:1", model) && Near(model, 3.5) && AnnotationModelSize(2.5, "2:1", model) && Near(model, 1.25), "1:1 keeps the size, 2:1 halves it");
  // Scale text in lower case and with blanks; a scale with a fraction: 1:12.5 gives 2.5 * 12.5 = 31.25.
  d8test::Check(AnnotationModelSize(2.5, " 1:12.5 ", model) && Near(model, 31.25), "blanks round the scale and a decimal scale are read");
  // Every scale of a list gives back the paper size it was made for.
  const char* scales[] = {"1:5", "1:20", "1:50", "1:100", "1:200", "1:500", "5:1", "1:1"};
  bool back = true;
  for (const char* sc : scales) back = back && AnnotationModelSize(3.5, sc, model) && AnnotationPaperSize(model, sc, paper) && Near(paper, 3.5, 1e-12);
  d8test::Check(back, "the model size made for 3.5 mm prints 3.5 mm at every scale of the list");
  // Refused: a bad scale, zero or negative parts, FIT (no factor), a size that is not positive.
  d8test::Check(!AnnotationModelSize(2.5, "1:0", model) && !AnnotationModelSize(2.5, "0:1", model) && !AnnotationModelSize(2.5, "abc", model) && !AnnotationModelSize(2.5, "", model) && !AnnotationModelSize(2.5, "FIT", model),
                "scales 1:0, 0:1, abc, an empty text and FIT give no size");
  d8test::Check(!AnnotationModelSize(0, "1:50", model) && !AnnotationModelSize(-2, "1:50", model) && !AnnotationPaperSize(0, "1:50", paper) && !AnnotationPaperSize(-1, "1:50", paper), "a size of 0 or less is refused");
}

// CENSUS-1017: DIMRND, the rounding increment of dimension values.
D8_EXTRA_TEST(Sq23DimrndRoundsDimensionValues) {
  sv::Store s(false);
  d8test::Check(Near(s.Num("DIMRND"), 0) && sv::Find("dimrnd") != nullptr && sv::Find("DIMRND")->drawing, "DIMRND starts at 0 and is stored with the drawing");
  // 0: no rounding.
  d8test::Check(sq16::PrimaryMeasurementText(s, 3.13, 1, 2) == "3.13", "DIMRND 0 leaves 3.13 alone");
  // 0.25 with two places: 3.10 is 12.4 steps -> 12 -> 3.00; 3.13 is 12.52 -> 13 -> 3.25; 3.37 is 13.48 -> 13 -> 3.25; 3.38 is 13.52 -> 14 -> 3.50.
  d8test::Check(s.SetNumber("DIMRND", 0.25) == sv::Res::Ok, "DIMRND 0.25 is accepted");
  d8test::Check(sq16::PrimaryMeasurementText(s, 3.10, 1, 2) == "3.00" && sq16::PrimaryMeasurementText(s, 3.13, 1, 2) == "3.25" && sq16::PrimaryMeasurementText(s, 3.37, 1, 2) == "3.25" &&
                    sq16::PrimaryMeasurementText(s, 3.38, 1, 2) == "3.50",
                "0.25: 3.10 -> 3.00, 3.13 -> 3.25, 3.37 -> 3.25, 3.38 -> 3.50");
  // Negative values round the same way by size: -3.13 -> -3.25.
  d8test::Check(sq16::PrimaryMeasurementText(s, -3.13, 1, 2) == "-3.25" && sq16::PrimaryMeasurementText(s, -3.10, 1, 2) == "-3.00", "-3.13 -> -3.25 and -3.10 -> -3.00");
  // A value on a multiple stays: 0.75 -> 0.75; the number of places stays DIMDEC: 3.10 with 0 places after rounding to 3.00 is "3".
  d8test::Check(sq16::PrimaryMeasurementText(s, 0.75, 1, 2) == "0.75" && sq16::PrimaryMeasurementText(s, 3.10, 1, 0) == "3", "a multiple stays, and the places stay those of DIMDEC");
  // Whole numbers: increment 1: 7.49 -> 7.00, 7.51 -> 8.00.
  s.SetNumber("DIMRND", 1);
  d8test::Check(sq16::PrimaryMeasurementText(s, 7.49, 1, 2) == "7.00" && sq16::PrimaryMeasurementText(s, 7.51, 1, 2) == "8.00", "increment 1: 7.49 -> 7.00, 7.51 -> 8.00");
  // The scale factor comes first: DIMRND 0.5, measured 1.3 with DIMLFAC 2 is 2.6 -> 2.5 (rounding 1.3 first would give 1.5 -> 3.0).
  s.SetNumber("DIMRND", 0.5);
  d8test::Check(sq16::PrimaryMeasurementText(s, 1.3, 2, 1) == "2.5", "the measurement times DIMLFAC is rounded: 1.3 * 2 = 2.6 -> 2.5");
  // Feet and inches: architectural units with DIMRND 1 (inch): 61.3 inches -> 61 -> 5'-1".
  s.SetNumber("DIMRND", 1);
  s.SetNumber("DIMZIN", 0);
  d8test::Check(sq19::DimLengthText(s, 61.3, 1, 4, 2) == "5'-1\"" && sq19::DimLengthText(s, 61.6, 1, 4, 2) == "5'-2\"", "architectural, quarter inches: 61.3 in -> 5'-1\" and 61.6 in -> 5'-2\"");
  s.SetNumber("DIMRND", 0);
  d8test::Check(sq19::DimLengthText(s, 61.3, 1, 4, 2) != "5'-1\"", "without DIMRND 61.3 in keeps its quarter inch");
  s.SetNumber("DIMRND", 1);
  // Angular values are not rounded: 33.37 degrees with two places stays 33.37.
  d8test::Check(sq16::AngularMeasurementText(s, 33.37, 2) == "33.37\xC2\xB0", "an angular value is not rounded by DIMRND");
  // Refusals: a negative increment and a word.
  d8test::Check(s.SetNumber("DIMRND", -0.5) == sv::Res::OutOfRange && s.SetText("DIMRND", "abc") == sv::Res::BadType && Near(s.Num("DIMRND"), 1), "-0.5 and a word are refused and leave 1");
  // Back to 0: no rounding again.
  s.SetNumber("DIMRND", 0);
  d8test::Check(sq16::PrimaryMeasurementText(s, 3.13, 1, 2) == "3.13", "DIMRND 0 again: 3.13");
}

// CENSUS-0323: DIMTZIN, zero suppression of tolerance values.
D8_EXTRA_TEST(Sq23DimtzinSuppressesToleranceZeros) {
  sv::Store s(false), m(true);
  d8test::Check(Near(s.Num("DIMTZIN"), 0) && Near(m.Num("DIMTZIN"), 8) && sv::Find("dimtzin")->drawing, "DIMTZIN starts at 0 imperial and 8 metric and is stored with the drawing");
  // Upper 0.02, lower 0.01, four places: 0 keeps everything; 8 drops trailing zeros; 4 drops the zero before the point; 12 both.
  ToleranceText t = DimToleranceText(s, 0.02, 0.01);
  d8test::Check(t.upper == "+0.0200" && t.lower == "-0.0100", "0: +0.0200 over -0.0100");
  s.SetNumber("DIMTZIN", 8);
  t = DimToleranceText(s, 0.02, 0.01);
  d8test::Check(t.upper == "+0.02" && t.lower == "-0.01" && t.mtext == "\\S+0.02^-0.01;", "8: trailing zeros go: +0.02 over -0.01");
  s.SetNumber("DIMTZIN", 4);
  t = DimToleranceText(s, 0.02, 0.01);
  d8test::Check(t.upper == "+.0200" && t.lower == "-.0100", "4: the zero before the point goes: +.0200 over -.0100");
  s.SetNumber("DIMTZIN", 12);
  t = DimToleranceText(s, 0.02, 0.01);
  d8test::Check(t.upper == "+.02" && t.lower == "-.01", "12: both: +.02 over -.01");
  // The bits for feet and inches (1 and 2) change nothing in a decimal tolerance: 3 and 15 behave as 0 and 12.
  s.SetNumber("DIMTZIN", 3);
  t = DimToleranceText(s, 0.02, 0.01);
  d8test::Check(t.upper == "+0.0200" && t.lower == "-0.0100", "3 (feet and inch bits only): nothing is suppressed");
  s.SetNumber("DIMTZIN", 15);
  t = DimToleranceText(s, 0.02, 0.01);
  d8test::Check(t.upper == "+.02" && t.lower == "-.01", "15 acts as 12 in a decimal tolerance");
  // A symmetrical tolerance: 0.5 on three places is +-0.500 / +-0.5 / +-.500 / +-.5; a whole value 2 with 8 loses the point: +-2.
  s.SetNumber("DIMTDEC", 3);
  s.SetNumber("DIMTZIN", 0);
  d8test::Check(DimToleranceText(s, 0.5, 0.5).mtext == "\xC2\xB1" "0.500", "symmetrical, 0: +-0.500");
  s.SetNumber("DIMTZIN", 8);
  d8test::Check(DimToleranceText(s, 0.5, 0.5).mtext == "\xC2\xB1" "0.5" && DimToleranceText(s, 2, 2).mtext == "\xC2\xB1" "2", "symmetrical, 8: +-0.5 and +-2");
  s.SetNumber("DIMTZIN", 4);
  d8test::Check(DimToleranceText(s, 0.5, 0.5).mtext == "\xC2\xB1" ".500", "symmetrical, 4: +-.500");
  s.SetNumber("DIMTZIN", 12);
  d8test::Check(DimToleranceText(s, 0.5, 0.5).mtext == "\xC2\xB1" ".5", "symmetrical, 12: +-.5");
  // The metric start: DIMTDEC 2 and DIMTZIN 8: upper 0.5 lower 0.2 are "+0.5" and "-0.2"; an imperial drawing set to two places and 0 shows "+0.50" and "-0.20".
  t = DimToleranceText(m, 0.5, 0.2);
  d8test::Check(t.upper == "+0.5" && t.lower == "-0.2", "metric start: +0.5 over -0.2");
  sv::Store e(false);
  e.SetNumber("DIMTDEC", 2);
  t = DimToleranceText(e, 0.5, 0.2);
  d8test::Check(t.upper == "+0.50" && t.lower == "-0.20", "imperial start with two places: +0.50 over -0.20");
  // DIMTZIN is for the tolerance and DIMZIN for the dimension number: neither touches the other.
  sv::Store x(false);
  x.SetNumber("DIMTDEC", 4);
  x.SetNumber("DIMTZIN", 8);
  d8test::Check(sq16::PrimaryMeasurementText(x, 0.5, 1, 4) == "0.5000", "DIMTZIN 8 leaves the dimension number 0.5000 alone");
  x.SetNumber("DIMTZIN", 0);
  x.SetNumber("DIMZIN", 8);
  t = DimToleranceText(x, 0.02, 0.01);
  d8test::Check(sq16::PrimaryMeasurementText(x, 0.5, 1, 4) == "0.5" && t.upper == "+0.0200" && t.lower == "-0.0100", "DIMZIN 8 shortens the dimension number, not the tolerance");
  // Range: 0 to 15; 16, -1 and 2.5 are refused.
  d8test::Check(s.SetNumber("DIMTZIN", 16) == sv::Res::OutOfRange && s.SetNumber("DIMTZIN", -1) == sv::Res::OutOfRange && s.SetNumber("DIMTZIN", 2.5) != sv::Res::Ok && Near(s.Num("DIMTZIN"), 12), "16, -1 and 2.5 are refused and leave 12");
}

}  // namespace
