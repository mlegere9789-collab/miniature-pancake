#pragma once

// SQ23 drafting: donuts, traces and the printed size of annotations (header only, namespace dino8::kernel::cad2d::sq23). Written from plane geometry.
//  * MakeDonuts: a donut is a closed polyline of two half circles (bulge 1) through the points left and right of the centre at the middle radius
//    (inside + outside) / 4, drawn with the constant width (outside - inside) / 2, so it covers exactly the ring between the two diameters; an inside diameter of 0
//    gives the width outside / 2 and covers the whole disc (solid). One donut per centre, in the order of the centres.
//  * TraceFromSegment: a trace is the band of the width TRACEWID (or a given width) about a segment, four corners.
//  * Annotation sizes: text that has to print `paper` millimetres high is drawn `paper * scale` high in a view at scale 1:scale; the paper size is the model size over
//    the scale, so the same paper size gives the same printed size at every view scale.

#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq14_plot.h"
#include "dino8/kernel/cad2d_sysvars.h"
#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d::sq23 {

struct WideVertex {
  P2 p;
  double bulge = 0;       // tan(sweep / 4) of the arc to the next vertex, positive counter-clockwise
  double w0 = 0, w1 = 0;  // width at the start and at the end of the segment to the next vertex
};
struct WidePline {
  std::vector<WideVertex> v;
  bool closed = false;
  bool solid = false;  // covers its whole inside (a donut with inside diameter 0)
};
struct DonutResult {
  bool ok = false;
  std::string error;
  std::vector<WidePline> rings;
};
inline DonutResult MakeDonuts(double inside, double outside, const std::vector<P2>& centres) {
  DonutResult r;
  if (!std::isfinite(inside) || !std::isfinite(outside) || !(outside > 0)) { r.error = "the outside diameter has to be a positive number"; return r; }
  if (!(inside >= 0)) { r.error = "the inside diameter cannot be negative"; return r; }
  if (!(inside < outside)) { r.error = "the inside diameter has to be less than the outside diameter"; return r; }
  if (centres.empty()) { r.error = "no centre"; return r; }
  const double rc = (inside + outside) / 4.0, w = (outside - inside) / 2.0;
  for (const P2& c : centres) {
    WidePline p;
    p.closed = true;
    p.solid = inside == 0;
    p.v.push_back({{c.x - rc, c.y}, 1.0, w, w});
    p.v.push_back({{c.x + rc, c.y}, 1.0, w, w});
    r.rings.push_back(p);
  }
  r.ok = true;
  return r;
}

// The trace of one segment: the band of width `width` (TRACEWID when width < 0) about a to b, corners in order a-left, b-left, b-right, a-right (left of the direction
// a to b first). A segment of no length is no trace.
struct Trace {
  bool ok = false;
  P2 c[4];
  double width = 0;
};
inline Trace TraceFromSegment(const sv::Store& s, P2 a, P2 b, double width = -1) {
  Trace t;
  const double w = width < 0 ? s.Num("TRACEWID") : width;
  const double len = Dist(a, b);
  if (!(len > 0) || !(w > 0)) return t;
  const P2 n{-(b.y - a.y) / len * (w / 2), (b.x - a.x) / len * (w / 2)};
  t.c[0] = {a.x + n.x, a.y + n.y};
  t.c[1] = {b.x + n.x, b.y + n.y};
  t.c[2] = {b.x - n.x, b.y - n.y};
  t.c[3] = {a.x - n.x, a.y - n.y};
  t.width = w;
  t.ok = true;
  return t;
}

// The size an annotation has in the model so that it prints `paper_mm` high at the view scale text "1:50" (paper : model, the drawing units per paper unit are the
// second number over the first), in the same unit as the paper size; false for a bad scale or a paper size that is not positive.
inline bool AnnotationModelSize(double paper_mm, const std::string& view_scale, double& model) {
  double f = 0;
  if (!(paper_mm > 0) || !sq14::ParsePlotScale(view_scale, f) || !(f > 0)) return false;
  model = paper_mm * f;
  return true;
}
// The size an annotation of `model` units prints at in the view of scale text `view_scale`.
inline bool AnnotationPaperSize(double model, const std::string& view_scale, double& paper_mm) {
  double f = 0;
  if (!(model > 0) || !sq14::ParsePlotScale(view_scale, f) || !(f > 0)) return false;
  paper_mm = model / f;
  return true;
}

}  // namespace dino8::kernel::cad2d::sq23
