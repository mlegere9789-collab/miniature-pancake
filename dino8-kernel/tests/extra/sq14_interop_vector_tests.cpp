// SQ14 interop squad: vector page export as SVG, EPS and PDF (vector_export.h).
//
// Rows (all narrowed to the writers; census wording replaced by the clauses below)
//   SVG: D8-RHINO-CENSUS-0356, D8-BLENDER-CENSUS-2302, D8-RHINO-PAIN-0050 (layers)     -> Sq14InteropVectorSvgDecoded, Sq14InteropVectorRefusals
//   EPS: D8-RHINO-CENSUS-0335, D8-SKETCHUP-CENSUS-0477                                   -> Sq14InteropVectorEpsDecoded, Sq14InteropVectorRefusals
//   PDF: D8-SKETCHUP-CENSUS-0476                                                         -> Sq14InteropVectorPdfDecoded, Sq14InteropVectorRefusals
//
// ORACLE. SVG 1.1 (W3C): an XML document whose root <svg> has width, height and viewBox; the user space has y pointing down; <polyline points="x,y x,y"/>,
// <polygon> and <circle cx cy r> with the presentation attributes stroke, stroke-width, fill; Inkscape layers are <g inkscape:groupmode="layer"
// inkscape:label>. EPS: PostScript Language Reference (path construction newpath moveto lineto closepath arc, painting stroke fill, colour setrgbcolor with
// components 0..1, setlinewidth, gsave grestore, showpage; user space in points, origin lower left, 1 pt = 1/72 in) and the DSC comments %!PS-Adobe-3.0 EPSF-3.0,
// %%BoundingBox (integers enclosing the page), %%HiResBoundingBox, %%EOF. PDF 1.4 (ISO 32000-1): header, numbered objects "n 0 obj ... endobj", a stream
// whose /Length counts its bytes, the classic cross reference table (20-byte entries "oooooooooo ggggg n" with the byte offset of each object, entry 0 free
// "0000000000 65535 f"), trailer with /Size and /Root, startxref pointing at "xref", %%EOF; content operators m l h c re RG rg w S f B with the user space in
// points, y up; a circle approximated by four Bezier arcs with control distance k = 4/3 (sqrt 2 - 1) r. The file readers in this test are written from those
// descriptions and never call the kernel's writers to produce an expectation; positions are expected from the scene by the formulas mm -> pt = x 72 / 25.4
// and, for SVG, y' = height - y. Numbers are written with at most 4 decimals (tolerance 5e-5 in the file's own unit).
//
// Clauses:
//  s1 SVG: the XML declaration and root with xmlns, xmlns:inkscape, version, width and height in mm and the viewBox of the page; one layer group per layer
//     in order with id layer<k>, groupmode layer and the escaped name as label; a hidden layer carries display:none, a visible one nothing; polylines,
//     polygons and circles with y flipped, stroke colour as #rrggbb in lower case, stroke width, fill colour or none (never for a polyline); a shape with
//     stroke width 0 has stroke none; numbers have at most 4 decimals, no exponent, no "-0";
//  e1 EPS: first line, BoundingBox with integers that enclose the page (ceil), HiResBoundingBox, shapes of visible layers only in order, positions in points
//     without flip, colours in 0..1, line width in points, fill before stroke (gsave fill grestore), circles with arc, showpage and %%EOF last;
//  p1 PDF: the header, four objects with exact xref offsets, entry 0 free, trailer with /Size 5 and /Root 1 0 R, startxref pointing at "xref", a page with
//     the MediaBox of the page in points, a content stream whose /Length is exact, paths with m l h, circles as four c segments on the circle, rg / RG / w
//     before painting, S for stroke only, f for fill only, B for both, hidden layers and invisible shapes left out;
//  r1 refused: a page size that is not in 0..20000 mm, no layer name, a repeated layer name, a control character in a layer name, a stroke or fill colour out
//     of range, a negative or non finite stroke width, a polyline with fewer than 2 points, a polygon with fewer than 3, a non finite point, a circle with
//     radius 0 or less or a non finite centre; nothing is produced; an unwritable path fails.
// ============================================================================================================================================
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <limits>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/vector_export.h"
#include "sq14_interop_bcf_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;

constexpr double kTol = 5e-5;

VShape Poly(std::vector<VPoint> pts, int stroke, double width, VKind kind = VKind::Polyline, int fill = -1) {
  VShape s;
  s.kind = kind;
  s.points = std::move(pts);
  s.stroke = stroke;
  s.stroke_width = width;
  s.fill = fill;
  return s;
}

VShape Circ(double x, double y, double r, int stroke, double width, int fill = -1) {
  VShape s;
  s.kind = VKind::Circle;
  s.center = {x, y};
  s.radius = r;
  s.stroke = stroke;
  s.stroke_width = width;
  s.fill = fill;
  return s;
}

VScene Sample() {
  VScene sc;
  sc.width = 210;
  sc.height = 297;
  VLayer walls;
  walls.name = "Walls";
  walls.shapes.push_back(Poly({{10, 20}, {30.5, 40.25}, {50, 297}}, 0xFF0000, 0.5));
  walls.shapes.push_back(Poly({{100, 100}, {150, 100}, {150, 150}, {100, 150}}, 0x00FF00, 0.35, VKind::Polygon, 0xCCCCCC));
  walls.shapes.push_back(Poly({{20, 200}, {60, 200}, {40, 240}}, 0x123456, 0, VKind::Polygon, 0x80FF00));
  walls.shapes.push_back(Poly({{-0.00001, 5}, {1.234567, 2.0000049}}, 0x0000FF, 1.00006));
  walls.shapes.push_back(Poly({{70, 70}, {80, 75}}, 0x00AA00, 0.2, VKind::Polyline, 0xABCDEF));  // a fill on a polyline is ignored
  walls.shapes.push_back(Poly({{150, 200}, {180, 200}, {165, 230}}, 0x000000, 0.3, VKind::Polygon, 0x000000));  // black on black: colour 0 is a colour, not "none"
  VLayer doors;
  doors.name = "Doors & <Windows> \"2\"";
  doors.shapes.push_back(Circ(50, 100, 12.5, 0x0000FF, 0.25));
  doors.shapes.push_back(Circ(120.75, 33.125, 4, 0x010203, 0.1, 0xFEDCBA));
  doors.shapes.push_back(Circ(20, 20, 2, 0x000000, 0, 0x777777));
  doors.shapes.push_back(Circ(30, 30, 3, 0x000000, 0, 0x000000));  // a black filled circle without stroke
  VLayer hidden;
  hidden.name = "Hidden";
  hidden.visible = false;
  hidden.shapes.push_back(Poly({{1, 1}, {2, 2}}, 0x00FFFF, 1));
  VLayer empty;
  empty.name = "Empty";
  VLayer invisibleShape;
  invisibleShape.name = "Nothing visible";
  invisibleShape.shapes.push_back(Poly({{5, 5}, {6, 6}}, 0x112233, 0));  // no stroke, polylines have no fill: paints nothing
  sc.layers = {walls, doors, hidden, empty, invisibleShape};
  return sc;
}

struct Path {
  std::vector<VPoint> pts;
  bool closed = false;
  bool circle = false;
  VPoint center;
  double radius = 0;
};
struct Paint {
  char kind = 'S';  // 'S' stroke, 'F' fill
  Path path;
  int rgb = 0;
  double width = 0;
};

bool Near(double a, double b, double tol = kTol) { return std::fabs(a - b) <= tol; }

// Expected paint events for the visible layers, positions scaled by `scale` (1 for mm, 72 / 25.4 for points) and flipped when `flip`.
std::vector<Paint> Expected(const VScene& sc, double scale, bool flip, bool strokeWidthScaled) {
  std::vector<Paint> out;
  for (const VLayer& l : sc.layers) {
    if (!l.visible) continue;
    for (const VShape& s : l.shapes) {
      Path p;
      if (s.kind == VKind::Circle) {
        p.circle = true;
        p.center = {s.center.x * scale, (flip ? sc.height - s.center.y : s.center.y) * scale};
        p.radius = s.radius * scale;
      } else {
        for (const VPoint& q : s.points) p.pts.push_back({q.x * scale, (flip ? sc.height - q.y : q.y) * scale});
        p.closed = s.kind == VKind::Polygon;
      }
      const bool filled = s.fill >= 0 && s.kind != VKind::Polyline;
      if (filled) out.push_back({'F', p, s.fill, 0});
      if (s.stroke_width > 0) out.push_back({'S', p, s.stroke, s.stroke_width * (strokeWidthScaled ? 72.0 / 25.4 : 1.0)});
    }
  }
  return out;
}

bool SamePath(const Path& a, const Path& b, double tol) {
  if (a.circle != b.circle) return false;
  if (a.circle) return Near(a.center.x, b.center.x, tol) && Near(a.center.y, b.center.y, tol) && Near(a.radius, b.radius, tol);
  if (a.closed != b.closed || a.pts.size() != b.pts.size()) return false;
  for (size_t i = 0; i < a.pts.size(); ++i) {
    if (!Near(a.pts[i].x, b.pts[i].x, tol) || !Near(a.pts[i].y, b.pts[i].y, tol)) return false;
  }
  return true;
}

std::string Why(const std::vector<Paint>& got, const std::vector<Paint>& want, double tol) {
  if (got.size() != want.size()) return "count " + std::to_string(got.size()) + " vs " + std::to_string(want.size());
  for (size_t i = 0; i < got.size(); ++i) {
    if (got[i].kind != want[i].kind) return "kind of #" + std::to_string(i);
    if (got[i].rgb != want[i].rgb) return "colour of #" + std::to_string(i);
    if (got[i].kind == 'S' && !Near(got[i].width, want[i].width, tol)) return "width of #" + std::to_string(i);
    if (!SamePath(got[i].path, want[i].path, tol)) return "path of #" + std::to_string(i);
  }
  return "";
}

// Fixed 4 decimals text without exponent, trailing zeros, "-0" or an empty fraction.
bool PlainNumber(const std::string& t) {
  if (t.empty() || t == "-0") return false;
  size_t i = t[0] == '-' ? 1 : 0;
  size_t dot = std::string::npos;
  if (i >= t.size()) return false;
  for (size_t k = i; k < t.size(); ++k) {
    if (t[k] == '.') {
      if (dot != std::string::npos) return false;
      dot = k;
    } else if (t[k] < '0' || t[k] > '9') {
      return false;
    }
  }
  if (dot != std::string::npos) {
    if (dot + 1 >= t.size() || t.size() - dot - 1 > 4 || t.back() == '0' || dot == i) return false;
  }
  return true;
}

std::vector<std::string> Words(const std::string& s) {
  std::vector<std::string> w;
  std::string cur;
  for (char c : s) {
    if (c == ' ' || c == '\n' || c == '\r' || c == '\t') {
      if (!cur.empty()) w.push_back(cur);
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  if (!cur.empty()) w.push_back(cur);
  return w;
}

int Rgb(double r, double g, double b) {
  const auto c = [](double v) { return static_cast<int>(std::lround(v * 255.0)); };
  return (c(r) << 16) | (c(g) << 8) | c(b);
}

// ---- SVG ----------------------------------------------------------------------------------------------------------------------------------
bool ParsePoints(const std::string& text, std::vector<VPoint>& out) {
  out.clear();
  for (const std::string& w : Words(text)) {
    const size_t comma = w.find(',');
    if (comma == std::string::npos) return false;
    out.push_back({std::strtod(w.substr(0, comma).c_str(), nullptr), std::strtod(w.substr(comma + 1).c_str(), nullptr)});
  }
  return true;
}

int HexColor(const std::string& a) {
  if (a.size() != 7 || a[0] != '#') return -2;
  for (size_t i = 1; i < 7; ++i) {
    if (!((a[i] >= '0' && a[i] <= '9') || (a[i] >= 'a' && a[i] <= 'f'))) return -2;
  }
  return static_cast<int>(std::strtol(a.c_str() + 1, nullptr, 16));
}

D8_EXTRA_TEST(Sq14InteropVectorSvgDecoded) {
  const VScene sc = Sample();
  std::string svg, err;
  d8test::Check(SceneToSvg(sc, svg, &err), "SVG: the sample scene is written");
  sq14b::X root;
  const bool parsed = sq14b::ParseDoc(svg, root);
  d8test::Check(parsed && root.name == "svg" && svg.compare(0, 38, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>") == 0, "SVG: an XML document with an XML declaration and an svg root");
  if (!parsed) return;
  d8test::Check(root.At("xmlns") == "http://www.w3.org/2000/svg" && root.At("xmlns:inkscape") == "http://www.inkscape.org/namespaces/inkscape" && root.At("version") == "1.1" && root.At("width") == "210mm" && root.At("height") == "297mm" &&
                    root.At("viewBox") == "0 0 210 297",
                "SVG: the root carries the SVG and Inkscape namespaces, version 1.1, the page size in mm and the viewBox of the same numbers");
  const auto groups = root.All("g");
  d8test::Check(root.kids.size() == 5 && groups.size() == 5, "SVG: one group per layer, in order, and nothing else under the root");
  if (groups.size() != 5) return;
  const char* labels[5] = {"Walls", "Doors & <Windows> \"2\"", "Hidden", "Empty", "Nothing visible"};
  bool layerOk = true;
  for (size_t k = 0; k < 5; ++k) layerOk = layerOk && groups[k]->At("id") == "layer" + std::to_string(k + 1) && groups[k]->At("inkscape:groupmode") == "layer" && groups[k]->At("inkscape:label") == labels[k];
  d8test::Check(layerOk, "SVG: each group has id layer<k>, inkscape:groupmode layer and the layer name as inkscape:label (markup characters and quotes escaped and read back)");
  d8test::Check(groups[2]->At("style") == "display:none" && !groups[0]->Has("style") && !groups[1]->Has("style") && !groups[3]->Has("style") && !groups[4]->Has("style"), "SVG: only the hidden layer carries display:none");
  d8test::Check(groups[0]->kids.size() == 6 && groups[1]->kids.size() == 4 && groups[2]->kids.size() == 1 && groups[3]->kids.empty() && groups[4]->kids.size() == 1, "SVG: every shape is written, also those of a hidden layer; an empty layer is an empty group");
  // Shapes.
  const sq14b::X& w0 = groups[0]->kids[0];
  std::vector<VPoint> pts;
  d8test::Check(w0.name == "polyline" && ParsePoints(w0.At("points"), pts) && pts.size() == 3 && Near(pts[0].x, 10) && Near(pts[0].y, 277) && Near(pts[1].x, 30.5) && Near(pts[1].y, 256.75) && Near(pts[2].x, 50) && Near(pts[2].y, 0) &&
                    w0.At("stroke") == "#ff0000" && w0.At("stroke-width") == "0.5" && w0.At("fill") == "none",
                "SVG: a polyline is flipped (y' = 297 - y), red as #ff0000, width 0.5, fill none");
  const sq14b::X& w1 = groups[0]->kids[1];
  d8test::Check(w1.name == "polygon" && ParsePoints(w1.At("points"), pts) && pts.size() == 4 && Near(pts[0].x, 100) && Near(pts[0].y, 197) && Near(pts[2].x, 150) && Near(pts[2].y, 147) && w1.At("stroke") == "#00ff00" &&
                    w1.At("stroke-width") == "0.35" && w1.At("fill") == "#cccccc",
                "SVG: a polygon with stroke #00ff00, width 0.35 and fill #cccccc, lower case hex");
  const sq14b::X& w2 = groups[0]->kids[2];
  d8test::Check(w2.name == "polygon" && w2.At("stroke") == "none" && !w2.Has("stroke-width") && w2.At("fill") == "#80ff00", "SVG: stroke width 0 is stroke none without a width; the fill stays");
  const sq14b::X& w3 = groups[0]->kids[3];
  d8test::Check(w3.name == "polyline" && w3.At("points") == "0,292 1.2346,295" && w3.At("stroke-width") == "1.0001" && w3.At("stroke") == "#0000ff",
                "SVG: numbers are rounded to 4 decimals without trailing zeros, exponent or \"-0\" (-0.00001 is 0, 297 - 5 = 292, 297 - 2.0000049 = 295, width 1.00006 is 1.0001)");
  const sq14b::X& w4 = groups[0]->kids[4];
  d8test::Check(w4.name == "polyline" && w4.At("fill") == "none" && w4.At("stroke") == "#00aa00" && w4.At("stroke-width") == "0.2", "SVG: a fill given to a polyline is not written (fill none)");
  const sq14b::X& c0 = groups[1]->kids[0];
  d8test::Check(c0.name == "circle" && Near(std::strtod(c0.At("cx").c_str(), nullptr), 50) && Near(std::strtod(c0.At("cy").c_str(), nullptr), 197) && Near(std::strtod(c0.At("r").c_str(), nullptr), 12.5) && c0.At("stroke") == "#0000ff" &&
                    c0.At("stroke-width") == "0.25" && c0.At("fill") == "none",
                "SVG: a circle has cx, cy (flipped) and r, stroke and no fill");
  const sq14b::X& c1 = groups[1]->kids[1];
  d8test::Check(c1.name == "circle" && c1.At("cx") == "120.75" && c1.At("cy") == "263.875" && c1.At("r") == "4" && c1.At("stroke") == "#010203" && c1.At("stroke-width") == "0.1" && c1.At("fill") == "#fedcba",
                "SVG: another circle with fill #fedcba and a fractional centre (120.75, 297 - 33.125 = 263.875)");
  const sq14b::X& c2 = groups[1]->kids[2];
  d8test::Check(c2.name == "circle" && c2.At("stroke") == "none" && c2.At("fill") == "#777777", "SVG: a filled circle without stroke");
  const sq14b::X& w5 = groups[0]->kids[5];
  d8test::Check(w5.name == "polygon" && w5.At("fill") == "#000000" && w5.At("stroke") == "#000000" && w5.At("stroke-width") == "0.3", "SVG: a polygon filled with black 0x000000 is fill #000000, not none");
  const sq14b::X& c3 = groups[1]->kids[3];
  d8test::Check(c3.name == "circle" && c3.At("fill") == "#000000" && c3.At("stroke") == "none" && c3.At("cx") == "30" && c3.At("cy") == "267" && c3.At("r") == "3", "SVG: a black filled circle without stroke");
  const sq14b::X& n0 = groups[4]->kids[0];
  d8test::Check(n0.name == "polyline" && n0.At("stroke") == "none" && n0.At("fill") == "none", "SVG: a polyline without stroke is written with stroke none and fill none");
  // All numbers in the file are plain (no exponent, at most 4 decimals).
  bool plain = true;
  std::vector<std::string> numberTexts;
  std::function<void(const sq14b::X&)> walk = [&](const sq14b::X& n) {
    for (const char* a : {"cx", "cy", "r", "stroke-width"}) {
      if (n.Has(a)) numberTexts.push_back(n.At(a));
    }
    if (n.Has("points")) {
      for (const std::string& pt : Words(n.At("points"))) {
        numberTexts.push_back(pt.substr(0, pt.find(',')));
        numberTexts.push_back(pt.substr(pt.find(',') + 1));
      }
    }
    for (const sq14b::X& k : n.kids) walk(k);
  };
  walk(root);
  for (const std::string& t : numberTexts) plain = plain && PlainNumber(t);
  d8test::Check(plain && numberTexts.size() > 20, "SVG: every number is plain decimal text of at most 4 decimals");
  // A page with fractional size and the empty scene.
  VScene frac;
  frac.width = 148.5;
  frac.height = 210.25;
  std::string s2;
  sq14b::X r2;
  d8test::Check(SceneToSvg(frac, s2) && sq14b::ParseDoc(s2, r2) && r2.At("width") == "148.5mm" && r2.At("height") == "210.25mm" && r2.At("viewBox") == "0 0 148.5 210.25" && r2.kids.empty(), "SVG: a page of 148.5 x 210.25 mm without layers is an svg root with that size and viewBox");
  // Polyline with the flip of a non-trivial height: y' = height - y with height 210.25.
  VScene flip = frac;
  VLayer l;
  l.name = "L";
  l.shapes.push_back(Poly({{1, 10.25}, {2, 210.25}}, 0, 0.1));
  flip.layers.push_back(l);
  std::string s3;
  sq14b::X r3;
  const bool ok3 = SceneToSvg(flip, s3) && sq14b::ParseDoc(s3, r3) && r3.Find("g") && r3.Find("g")->Find("polyline");
  d8test::Check(ok3 && r3.Find("g")->Find("polyline")->At("points") == "1,200 2,0" && r3.Find("g")->Find("polyline")->At("stroke") == "#000000", "SVG: the flip uses the page height (210.25 - 10.25 = 200, 210.25 - 210.25 = 0); black is #000000");
}

// ---- EPS ----------------------------------------------------------------------------------------------------------------------------------
// A small PostScript path machine for the operators the writer uses; `ok` is false for an operator it does not know or a stack fault.
std::vector<Paint> RunPostScript(const std::string& text, bool& ok, std::vector<std::string>* comments = nullptr) {
  ok = true;
  std::vector<Paint> out;
  std::vector<std::string> stack;
  Path path;
  int rgb = 0;
  double width = 1;
  Path saved;
  bool haveSaved = false;
  std::string line;
  size_t i = 0;
  std::string body;
  while (i < text.size()) {
    size_t e = text.find('\n', i);
    if (e == std::string::npos) e = text.size();
    const std::string ln = text.substr(i, e - i);
    i = e + 1;
    if (!ln.empty() && ln[0] == '%') {
      if (comments) comments->push_back(ln);
      continue;
    }
    body += ln + "\n";
  }
  auto num = [&](size_t from_top) { return std::strtod(stack[stack.size() - 1 - from_top].c_str(), nullptr); };
  for (const std::string& w : Words(body)) {
    const bool numeric = w[0] == '-' || w[0] == '.' || (w[0] >= '0' && w[0] <= '9');
    if (numeric) {
      stack.push_back(w);
      continue;
    }
    if (w == "newpath") {
      path = Path();
    } else if (w == "moveto" || w == "lineto") {
      if (stack.size() < 2) { ok = false; return out; }
      if ((w == "moveto") != path.pts.empty()) { ok = false; return out; }  // a path starts with exactly one moveto, every other point is a lineto
      path.pts.push_back({num(1), num(0)});
      stack.resize(stack.size() - 2);
    } else if (w == "closepath") {
      path.closed = true;
    } else if (w == "arc") {
      if (stack.size() < 5 || num(1) != 0 || num(0) != 360) { ok = false; return out; }
      path.circle = true;
      path.center = {num(4), num(3)};
      path.radius = num(2);
      stack.resize(stack.size() - 5);
    } else if (w == "setrgbcolor") {
      if (stack.size() < 3) { ok = false; return out; }
      rgb = Rgb(num(2), num(1), num(0));
      stack.resize(stack.size() - 3);
    } else if (w == "setlinewidth") {
      if (stack.empty()) { ok = false; return out; }
      width = num(0);
      stack.pop_back();
    } else if (w == "gsave") {
      saved = path;
      haveSaved = true;
    } else if (w == "grestore") {
      if (!haveSaved) { ok = false; return out; }
      path = saved;
    } else if (w == "fill") {
      out.push_back({'F', path, rgb, 0});
      path = Path();
    } else if (w == "stroke") {
      out.push_back({'S', path, rgb, width});
      path = Path();
    } else if (w == "showpage") {
      continue;
    } else {
      ok = false;
      return out;
    }
  }
  if (!stack.empty()) ok = false;
  return out;
}

D8_EXTRA_TEST(Sq14InteropVectorEpsDecoded) {
  const VScene sc = Sample();
  std::string eps, err;
  d8test::Check(SceneToEps(sc, eps, &err), "EPS: the sample scene is written");
  const std::vector<std::string> lines = [&] {
    std::vector<std::string> v;
    std::string cur;
    for (char c : eps) {
      if (c == '\n') { v.push_back(cur); cur.clear(); } else cur.push_back(c);
    }
    return v;
  }();
  d8test::Check(lines.size() > 10 && lines[0] == "%!PS-Adobe-3.0 EPSF-3.0", "EPS: the first line is %!PS-Adobe-3.0 EPSF-3.0");
  // 210 mm = 595.2755905... pt (ceil 596), 297 mm = 841.8897637... pt (ceil 842).
  d8test::Check(lines.size() > 10 && lines[1] == "%%BoundingBox: 0 0 596 842" && lines[2] == "%%HiResBoundingBox: 0 0 595.2756 841.8898", "EPS: the bounding box encloses the page in whole points (596 x 842), the hi-res box has 4 decimals");
  d8test::Check(lines.size() > 4 && lines.back() == "%%EOF" && lines[lines.size() - 2] == "showpage" && eps.find("%%EndComments") != std::string::npos && eps.find("%%EndComments") < eps.find("newpath"), "EPS: the comments end before the first path; showpage and %%EOF close the file");
  bool ok = false;
  std::vector<std::string> comments;
  const std::vector<Paint> got = RunPostScript(eps, ok, &comments);
  d8test::Check(ok, "EPS: the whole program runs on the path machine (only known operators, an empty stack at the end)");
  const std::vector<Paint> want = Expected(sc, 72.0 / 25.4, false, true);
  const std::string why = Why(got, want, kTol);
  d8test::Check(ok && why.empty(), why.empty() ? "EPS: every paint is the scene's shape in points (1 mm = 72/25.4 pt), colour from setrgbcolor, width in points, fill before stroke, circles by arc, no y flip" : ("EPS: " + why).c_str());
  d8test::Check(ok && got.size() == 13, "EPS: 13 paints from the visible layers (shapes that paint nothing leave nothing, a filled and stroked shape gives two)");
  bool hiddenLeft = false;
  for (const std::string& c : comments) hiddenLeft = hiddenLeft || c.find("Hidden") != std::string::npos;
  d8test::Check(!hiddenLeft && std::find(comments.begin(), comments.end(), "% layer Walls") != comments.end() && std::find(comments.begin(), comments.end(), "% layer Empty") != comments.end(), "EPS: visible layers are named in comments, the hidden one is left out with its shapes");
  // Order of fill and stroke for a filled and stroked polygon: gsave fill grestore, then stroke.
  d8test::Check(eps.find("gsave fill grestore") != std::string::npos, "EPS: a filled and stroked shape is filled inside gsave / grestore and then stroked");
  // The page of 100.5 x 50.25 mm: 284.8819... x 142.4409... pt -> 285 x 143.
  VScene small;
  small.width = 100.5;
  small.height = 50.25;
  std::string e2;
  d8test::Check(SceneToEps(small, e2) && e2.find("%%BoundingBox: 0 0 285 143\n") != std::string::npos && e2.find("%%HiResBoundingBox: 0 0 284.8819 142.4409\n") != std::string::npos, "EPS: a 100.5 x 50.25 mm page has the box 285 x 143 and hi-res 284.8819 x 142.4409");
  // A page of exactly 72 pt wide would be 25.4 mm: no rounding up beyond the exact value.
  VScene exact;
  exact.width = 25.4;
  exact.height = 50.8;
  std::string e3;
  d8test::Check(SceneToEps(exact, e3) && e3.find("%%BoundingBox: 0 0 72 144\n") != std::string::npos, "EPS: a page of exactly 72 x 144 pt has the box 72 x 144, not one more");
}

// ---- PDF ----------------------------------------------------------------------------------------------------------------------------------
D8_EXTRA_TEST(Sq14InteropVectorPdfDecoded) {
  const VScene sc = Sample();
  std::string pdf, err;
  d8test::Check(SceneToPdf(sc, pdf, &err), "PDF: the sample scene is written");
  d8test::Check(pdf.compare(0, 9, "%PDF-1.4\n") == 0 && pdf.size() > 100 && pdf.compare(pdf.size() - 6, 6, "%%EOF\n") == 0, "PDF: the file starts with %PDF-1.4 and ends with %%EOF");
  // startxref and the cross reference table.
  const size_t sx = pdf.rfind("startxref\n");
  d8test::Check(sx != std::string::npos, "PDF: startxref is present");
  if (sx == std::string::npos) return;
  const size_t xrefAt = static_cast<size_t>(std::strtoull(pdf.c_str() + sx + 10, nullptr, 10));
  d8test::Check(xrefAt < pdf.size() && pdf.compare(xrefAt, 9, "xref\n0 5\n") == 0, "PDF: startxref points at \"xref\" followed by the subsection \"0 5\"");
  if (!(xrefAt < pdf.size() && pdf.compare(xrefAt, 9, "xref\n0 5\n") == 0)) return;
  const size_t entries = xrefAt + 9;
  d8test::Check(pdf.compare(entries, 20, "0000000000 65535 f \n") == 0, "PDF: entry 0 of the table is the free entry 0000000000 65535 f");
  bool offsetsOk = true;
  for (int n = 1; n <= 4; ++n) {
    const std::string entry = pdf.substr(entries + 20 * static_cast<size_t>(n), 20);
    const size_t off = static_cast<size_t>(std::strtoull(entry.c_str(), nullptr, 10));
    const std::string prefix = std::to_string(n) + " 0 obj\n<<";
    offsetsOk = offsetsOk && entry.size() == 20 && entry.compare(10, 10, " 00000 n \n") == 0 && pdf.compare(off, prefix.size(), prefix) == 0;
  }
  d8test::Check(offsetsOk, "PDF: entries 1 to 4 are 20 bytes each, generation 00000, in use, and each offset points at \"n 0 obj\"");
  const size_t trailer = pdf.find("trailer\n");
  d8test::Check(trailer == entries + 100 && pdf.compare(trailer, 52, "trailer\n<< /Size 5 /Root 1 0 R >>\nstartxref\n") != 0 && pdf.find("<< /Size 5 /Root 1 0 R >>", trailer) != std::string::npos, "PDF: the trailer follows the table and holds /Size 5 and /Root 1 0 R");
  d8test::Check(pdf.find("1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>") != std::string::npos && pdf.find("2 0 obj\n<< /Type /Pages /Kids [3 0 R] /Count 1 >>") != std::string::npos &&
                    pdf.find("3 0 obj\n<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595.2756 841.8898] /Contents 4 0 R /Resources << >> >>") != std::string::npos,
                "PDF: catalog, page tree with one page, and the page with the A4 media box in points (595.2756 x 841.8898) and its content stream");
  // The stream.
  const size_t st = pdf.find("stream\n");
  const size_t en = pdf.find("endstream");
  const size_t lenAt = pdf.find("/Length ");
  d8test::Check(st != std::string::npos && en != std::string::npos && lenAt != std::string::npos && static_cast<size_t>(std::strtoull(pdf.c_str() + lenAt + 8, nullptr, 10)) == en - (st + 7), "PDF: /Length equals the number of bytes between \"stream\\n\" and \"endstream\"");
  const std::string content = pdf.substr(st + 7, en - st - 7);
  // Interpret the content stream.
  std::vector<Paint> got;
  bool ok = true;
  {
    std::vector<double> stack;
    Path path;
    int fillRgb = 0, strokeRgb = 0;
    double width = 1;
    std::vector<VPoint> curve;  // end points of c segments for circle detection
    std::vector<VPoint> ctrl;
    bool inCurve = false;
    for (const std::string& w : Words(content)) {
      const bool numeric = w[0] == '-' || w[0] == '.' || (w[0] >= '0' && w[0] <= '9');
      if (numeric) {
        stack.push_back(std::strtod(w.c_str(), nullptr));
        continue;
      }
      auto top = [&](size_t k) { return stack[stack.size() - 1 - k]; };
      if (w == "m") {
        if (stack.size() < 2) { ok = false; break; }
        path = Path();
        curve.clear();
        ctrl.clear();
        inCurve = false;
        path.pts.push_back({top(1), top(0)});
        stack.clear();
      } else if (w == "l") {
        if (stack.size() < 2 || path.pts.empty()) { ok = false; break; }
        path.pts.push_back({top(1), top(0)});
        stack.clear();
      } else if (w == "c") {
        if (stack.size() < 6) { ok = false; break; }
        ctrl.push_back({top(5), top(4)});
        ctrl.push_back({top(3), top(2)});
        curve.push_back({top(1), top(0)});
        inCurve = true;
        stack.clear();
      } else if (w == "h") {
        path.closed = true;
      } else if (w == "rg" || w == "RG") {
        if (stack.size() < 3) { ok = false; break; }
        (w == "rg" ? fillRgb : strokeRgb) = Rgb(top(2), top(1), top(0));
        stack.clear();
      } else if (w == "w") {
        if (stack.empty()) { ok = false; break; }
        width = top(0);
        stack.clear();
      } else if (w == "S" || w == "f" || w == "B") {
        if (inCurve) {
          // Four Bezier segments starting at (cx + r, cy): recover the circle and check the controls.
          if (curve.size() != 4 || ctrl.size() != 8) { ok = false; break; }
          const VPoint p0 = path.pts[0];
          const double cx = curve[0].x;
          const double cy = (curve[0].y + curve[2].y) / 2.0;
          const double r = p0.x - cx;
          const double k = 4.0 / 3.0 * (std::sqrt(2.0) - 1.0) * r;
          const VPoint want[8] = {{cx + r, cy + k}, {cx + k, cy + r}, {cx - k, cy + r}, {cx - r, cy + k}, {cx - r, cy - k}, {cx - k, cy - r}, {cx + k, cy - r}, {cx + r, cy - k}};
          for (int i = 0; i < 8; ++i) ok = ok && Near(ctrl[static_cast<size_t>(i)].x, want[i].x, 3e-4) && Near(ctrl[static_cast<size_t>(i)].y, want[i].y, 3e-4);
          ok = ok && Near(curve[0].x, cx, 3e-4) && Near(curve[0].y, cy + r, 3e-4) && Near(curve[1].x, cx - r, 3e-4) && Near(curve[1].y, cy, 3e-4) && Near(curve[2].x, cx, 3e-4) && Near(curve[2].y, cy - r, 3e-4) &&
                Near(curve[3].x, cx + r, 3e-4) && Near(curve[3].y, cy, 3e-4) && Near(p0.y, cy, 3e-4) && path.closed;
          path = Path();
          path.circle = true;
          path.center = {cx, cy};
          path.radius = r;
        }
        if (w == "f" || w == "B") got.push_back({'F', path, fillRgb, 0});
        if (w == "S" || w == "B") got.push_back({'S', path, strokeRgb, width});
        inCurve = false;
        curve.clear();
        ctrl.clear();
        stack.clear();
      } else {
        ok = false;
        break;
      }
    }
  }
  d8test::Check(ok, "PDF: the content stream uses only m, l, c, h, rg, RG, w, S, f and B; every circle is four Bezier segments on a circle with control distance 4/3 (sqrt 2 - 1) r");
  const std::vector<Paint> want = Expected(sc, 72.0 / 25.4, false, true);
  const std::string why = Why(got, want, kTol * 4);
  d8test::Check(ok && why.empty(), why.empty() ? "PDF: every paint is the scene's shape in points with its colour and width, fill before stroke, no y flip, hidden layers and invisible shapes left out" : ("PDF: " + why).c_str());
  // Painting operators: stroke only S, fill only f, both B.
  d8test::Check(content.find("\nS\n") != std::string::npos && content.find("\nf\n") != std::string::npos && content.find("\nB\n") != std::string::npos, "PDF: stroke-only shapes end in S, fill-only in f and filled and stroked ones in B");
  int spaces = 0;
  for (char ch : content) spaces += (ch == 'e' || ch == 'E') ? 1 : 0;
  d8test::Check(spaces == 0, "PDF: no number in the content stream has an exponent");
  // The empty scene: an empty content stream, still a valid structure.
  VScene empty;
  empty.width = 100;
  empty.height = 50;
  std::string e;
  d8test::Check(SceneToPdf(empty, e) && e.find("/MediaBox [0 0 283.4646 141.7323]") != std::string::npos && e.find("<< /Length 0 >>\nstream\nendstream") != std::string::npos, "PDF: a 100 x 50 mm page without shapes has the box 283.4646 x 141.7323 and an empty stream with /Length 0");
}

D8_EXTRA_TEST(Sq14InteropVectorRefusals) {
  struct Case {
    const char* what;
    VScene scene;
    bool valid;
  };
  std::vector<Case> cases;
  auto add = [&](const char* what, bool valid, const std::function<void(VScene&)>& f) {
    VScene s = Sample();
    f(s);
    cases.push_back({what, s, valid});
  };
  static const double inf = std::numeric_limits<double>::infinity();
  add("the sample", true, [](VScene&) {});
  add("width 0", false, [](VScene& s) { s.width = 0; });
  add("width negative", false, [](VScene& s) { s.width = -1; });
  add("width nan", false, [](VScene& s) { s.width = std::nan(""); });
  add("height inf", false, [](VScene& s) { s.height = inf; });
  add("width 20000", true, [](VScene& s) { s.width = 20000; });
  add("width 20001", false, [](VScene& s) { s.width = 20001; });
  add("height tiny", true, [](VScene& s) { s.height = 1e-3; });
  add("layer without name", false, [](VScene& s) { s.layers[0].name.clear(); });
  add("layer name repeated", false, [](VScene& s) { s.layers[1].name = "Walls"; });
  add("layer name with newline", false, [](VScene& s) { s.layers[0].name = "a\nb"; });
  add("layer name with a tab", false, [](VScene& s) { s.layers[0].name = "a\tb"; });
  add("layer name with DEL", false, [](VScene& s) { s.layers[0].name = "a\x7f"; });
  add("layer name with spaces and unicode", true, [](VScene& s) { s.layers[0].name = " Wände \xE2\x82\xAC "; });
  add("stroke colour negative", false, [](VScene& s) { s.layers[0].shapes[0].stroke = -1; });
  add("stroke colour too large", false, [](VScene& s) { s.layers[0].shapes[0].stroke = 0x1000000; });
  add("stroke colour white", true, [](VScene& s) { s.layers[0].shapes[0].stroke = 0xFFFFFF; });
  add("fill colour -2", false, [](VScene& s) { s.layers[0].shapes[1].fill = -2; });
  add("fill colour too large", false, [](VScene& s) { s.layers[0].shapes[1].fill = 0x1000000; });
  add("fill black", true, [](VScene& s) { s.layers[0].shapes[1].fill = 0; });
  add("stroke width negative", false, [](VScene& s) { s.layers[0].shapes[0].stroke_width = -0.1; });
  add("stroke width nan", false, [](VScene& s) { s.layers[0].shapes[0].stroke_width = std::nan(""); });
  add("stroke width inf", false, [](VScene& s) { s.layers[0].shapes[0].stroke_width = inf; });
  add("polyline with one point", false, [](VScene& s) { s.layers[0].shapes[0].points.resize(1); });
  add("polyline with two points", true, [](VScene& s) { s.layers[0].shapes[0].points.resize(2); });
  add("polygon with two points", false, [](VScene& s) { s.layers[0].shapes[1].points.resize(2); });
  add("polygon with three points", true, [](VScene& s) { s.layers[0].shapes[1].points.resize(3); });
  add("point nan", false, [](VScene& s) { s.layers[0].shapes[0].points[1].x = std::nan(""); });
  add("point inf", false, [](VScene& s) { s.layers[0].shapes[0].points[2].y = inf; });
  add("circle radius 0", false, [](VScene& s) { s.layers[1].shapes[0].radius = 0; });
  add("circle radius negative", false, [](VScene& s) { s.layers[1].shapes[0].radius = -3; });
  add("circle radius nan", false, [](VScene& s) { s.layers[1].shapes[0].radius = std::nan(""); });
  add("circle centre inf", false, [](VScene& s) { s.layers[1].shapes[0].center.x = inf; });
  add("circle centre nan", false, [](VScene& s) { s.layers[1].shapes[0].center.y = std::nan(""); });
  add("circle radius tiny", true, [](VScene& s) { s.layers[1].shapes[0].radius = 1e-9; });
  add("circle ignores the point list", true, [](VScene& s) { s.layers[1].shapes[0].points = {{std::nan(""), 0}}; });
  add("invalid polyline after circles of the same layer", false, [](VScene& s) { VShape bad; bad.kind = VKind::Polyline; bad.points = {{1, 1}}; s.layers[1].shapes.push_back(bad); });
  add("invalid circle after a circle", false, [](VScene& s) { s.layers[1].shapes.push_back(Circ(1, 1, 0, 0, 1)); });
  add("invalid stroke colour after a circle", false, [](VScene& s) { s.layers[1].shapes.push_back(Circ(1, 1, 1, 0x1000000, 1)); });
  add("a hidden layer is checked too", false, [](VScene& s) { s.layers[2].shapes[0].points.resize(1); });
  int wrong = 0;
  std::string wrongWhat;
  for (const Case& c : cases) {
    std::string e0, e1, e2, e3, o1 = "k1", o2 = "k2", o3 = "k3";
    const bool v = ValidateScene(c.scene, &e0);
    const bool a = SceneToSvg(c.scene, o1, &e1);
    const bool b = SceneToEps(c.scene, o2, &e2);
    const bool p = SceneToPdf(c.scene, o3, &e3);
    if (v != c.valid || a != c.valid || b != c.valid || p != c.valid) {
      ++wrong;
      wrongWhat += std::string(c.what) + "; ";
    }
    if (!c.valid && (e0.empty() || e1.empty() || e2.empty() || e3.empty() || o1 != "k1" || o2 != "k2" || o3 != "k3")) {
      ++wrong;
      wrongWhat += std::string(c.what) + " (message or output); ";
    }
  }
  d8test::Check(wrong == 0, wrongWhat.empty() ? "vector export: every invalid scene is refused by all three writers with a message and no output, the neighbouring valid ones are written" : wrongWhat.c_str());
  std::string err;
  const std::string okPath = sq14b::TempPath("ok.svg");
  d8test::Check(!SaveScene("/nonexistent_dir_sq14/x.svg", "x", &err) && !err.empty() && SaveScene(okPath, std::string("<svg>\n\0z", 9)) && sq14b::ReadBytes(okPath) == std::string("<svg>\n\0z", 9), "vector export: an unwritable path fails with a message; a document is written byte for byte (also NUL and line breaks)");
}

}  // namespace
