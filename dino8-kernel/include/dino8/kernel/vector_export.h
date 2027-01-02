#pragma once

#include <string>
#include <vector>

namespace dino8::kernel {

// Vector page export: one scene of layers of 2D shapes written as SVG 1.1, as Encapsulated PostScript and as a PDF 1.4 page.
//
// The scene is in millimetres on a page of `width` x `height` with the origin at the lower left and y pointing up (the CAD convention). Shapes are open
// polylines, closed polygons and circles; each has a stroke (colour 0xRRGGBB, width in mm, 0 = no stroke) and a fill (colour or -1 = none). A hidden layer is
// kept in SVG (display:none, so an editor can show it) and left out of EPS and PDF.
//
//  SVG   <svg xmlns=... xmlns:inkscape=... width="<w>mm" height="<h>mm" viewBox="0 0 <w> <h>">; one <g id="layer<k>" inkscape:groupmode="layer" inkscape:label="<name>">
//        per layer (k counts from 1, the label is the layer name, escaped); y is flipped (y' = h - y); shapes are <polyline>, <polygon> and <circle>
//        with stroke, stroke-width and fill attributes (fill="none" for no fill); numbers have at most 4 decimals.
//  EPS   "%!PS-Adobe-3.0 EPSF-3.0", %%BoundingBox: 0 0 ceil(w pt) ceil(h pt) and %%HiResBoundingBox, user space in points (1 mm = 72/25.4 pt) with the origin at
//        the lower left, so y is not flipped; per shape "newpath ... moveto ... lineto [closepath]" or "x y r 0 360 arc", "r g b setrgbcolor" with components
//        in 0..1, "setlinewidth", fill then stroke; "showpage" and "%%EOF" end the file; numbers have at most 4 decimals.
//  PDF   %PDF-1.4, objects 1 Catalog, 2 Pages, 3 Page (MediaBox [0 0 w pt h pt]), 4 the content stream (uncompressed, /Length exact), a classic cross
//        reference table with exact byte offsets, trailer, startxref, %%EOF; operators m, l, h, c (circles as four Bezier arcs, k = 0.5522847498), RG and rg
//        for colours, w for the line width, S, f and B for painting; numbers have at most 4 decimals and no exponent.
//
// Not covered here (open row D8-RHINO-SPLIT-7801): text, curves other than lines and circles (callers flatten them), dash patterns, line caps and joins,
// transparency, clipping, images, PDF optional-content layers, compressed PDF streams, EMF and DXF page output.
struct VPoint {
  double x = 0, y = 0;
};

enum class VKind { Polyline, Polygon, Circle };

struct VShape {
  VKind kind = VKind::Polyline;
  std::vector<VPoint> points;   // Polyline (2 or more), Polygon (3 or more)
  VPoint center;                // Circle
  double radius = 0;            // Circle, > 0
  int stroke = 0x000000;        // 0xRRGGBB
  double stroke_width = 0.25;   // mm, >= 0; 0 = no stroke
  int fill = -1;                // 0xRRGGBB, or -1 for no fill (ignored for polylines)
};

struct VLayer {
  std::string name;
  bool visible = true;
  std::vector<VShape> shapes;
};

struct VScene {
  double width = 210, height = 297;  // mm, > 0
  std::vector<VLayer> layers;
};

bool ValidateScene(const VScene& scene, std::string* error = nullptr);
// The documents as text (nothing is written when the scene is not valid).
bool SceneToSvg(const VScene& scene, std::string& out, std::string* error = nullptr);
bool SceneToEps(const VScene& scene, std::string& out, std::string* error = nullptr);
bool SceneToPdf(const VScene& scene, std::string& out, std::string* error = nullptr);
bool SaveScene(const std::string& path, const std::string& document, std::string* error = nullptr);

}  // namespace dino8::kernel
