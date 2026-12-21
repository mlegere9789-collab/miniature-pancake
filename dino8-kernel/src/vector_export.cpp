#include "dino8/kernel/vector_export.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <set>

namespace dino8::kernel {

namespace {

bool Fail(std::string* error, const std::string& message) {
  if (error) *error = message;
  return false;
}

// Fixed notation with at most 4 decimals, no trailing zeros, no exponent, no "-0".
std::string Num(double v) {
  char buf[64];
  std::snprintf(buf, sizeof(buf), "%.4f", v);
  std::string s = buf;
  while (!s.empty() && s.back() == '0') s.pop_back();
  if (!s.empty() && s.back() == '.') s.pop_back();
  if (s == "-0" || s.empty()) return "0";
  return s;
}

std::string Escape(const std::string& s) {
  std::string out;
  for (char c : s) {
    switch (c) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      case '\'': out += "&apos;"; break;
      default: out.push_back(c);
    }
  }
  return out;
}

std::string Hex6(int rgb) {
  char buf[16];
  std::snprintf(buf, sizeof(buf), "#%06x", rgb);
  return buf;
}

std::string Unit(int channel) { return Num(channel / 255.0); }

std::string RgbOps(int rgb, const char* op) { return Unit((rgb >> 16) & 255) + " " + Unit((rgb >> 8) & 255) + " " + Unit(rgb & 255) + " " + op; }

constexpr double kPt = 72.0 / 25.4;  // points per millimetre

}  // namespace

bool ValidateScene(const VScene& s, std::string* error) {
  if (!std::isfinite(s.width) || !std::isfinite(s.height) || !(s.width > 0) || !(s.height > 0) || s.width > 20000 || s.height > 20000) return Fail(error, "page size must be 0..20000 mm");
  std::set<std::string> names;
  for (const VLayer& l : s.layers) {
    if (l.name.empty()) return Fail(error, "a layer without a name");
    for (char c : l.name) {
      if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) return Fail(error, "layer name with a control character");
    }
    if (!names.insert(l.name).second) return Fail(error, "layer " + l.name + " occurs twice");
    for (const VShape& sh : l.shapes) {
      const std::string who = "layer " + l.name + ": ";
      if (sh.stroke < 0 || sh.stroke > 0xFFFFFF) return Fail(error, who + "stroke colour out of range");
      if (sh.fill < -1 || sh.fill > 0xFFFFFF) return Fail(error, who + "fill colour out of range");
      if (!std::isfinite(sh.stroke_width) || sh.stroke_width < 0) return Fail(error, who + "stroke width must be 0 or more");
      if (sh.kind == VKind::Circle) {
        if (!std::isfinite(sh.center.x) || !std::isfinite(sh.center.y) || !std::isfinite(sh.radius) || !(sh.radius > 0)) return Fail(error, who + "circle needs a finite centre and a radius above 0");
        continue;
      }
      const size_t need = sh.kind == VKind::Polyline ? 2 : 3;
      if (sh.points.size() < need) return Fail(error, who + (sh.kind == VKind::Polyline ? "a polyline needs 2 points" : "a polygon needs 3 points"));
      for (const VPoint& p : sh.points) {
        if (!std::isfinite(p.x) || !std::isfinite(p.y)) return Fail(error, who + "a point is not finite");
      }
    }
  }
  return true;
}

bool SceneToSvg(const VScene& s, std::string& out, std::string* error) {
  if (!ValidateScene(s, error)) return false;
  const std::string w = Num(s.width), h = Num(s.height);
  std::string x = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
  x += "<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:inkscape=\"http://www.inkscape.org/namespaces/inkscape\" version=\"1.1\" width=\"" + w + "mm\" height=\"" + h + "mm\" viewBox=\"0 0 " + w + " " + h + "\">\n";
  for (size_t k = 0; k < s.layers.size(); ++k) {
    const VLayer& l = s.layers[k];
    x += "  <g id=\"layer" + std::to_string(k + 1) + "\" inkscape:groupmode=\"layer\" inkscape:label=\"" + Escape(l.name) + "\"" + (l.visible ? "" : " style=\"display:none\"") + ">\n";
    for (const VShape& sh : l.shapes) {
      std::string attrs = " stroke=\"" + (sh.stroke_width > 0 ? Hex6(sh.stroke) : std::string("none")) + "\"";
      if (sh.stroke_width > 0) attrs += " stroke-width=\"" + Num(sh.stroke_width) + "\"";
      const bool filled = sh.fill >= 0 && sh.kind != VKind::Polyline;
      attrs += " fill=\"" + (filled ? Hex6(sh.fill) : std::string("none")) + "\"";
      if (sh.kind == VKind::Circle) {
        x += "    <circle cx=\"" + Num(sh.center.x) + "\" cy=\"" + Num(s.height - sh.center.y) + "\" r=\"" + Num(sh.radius) + "\"" + attrs + "/>\n";
        continue;
      }
      std::string pts;
      for (const VPoint& p : sh.points) pts += (pts.empty() ? "" : " ") + Num(p.x) + "," + Num(s.height - p.y);
      x += std::string("    <") + (sh.kind == VKind::Polygon ? "polygon" : "polyline") + " points=\"" + pts + "\"" + attrs + "/>\n";
    }
    x += "  </g>\n";
  }
  x += "</svg>\n";
  out = std::move(x);
  return true;
}

bool SceneToEps(const VScene& s, std::string& out, std::string* error) {
  if (!ValidateScene(s, error)) return false;
  const double wpt = s.width * kPt, hpt = s.height * kPt;
  std::string x = "%!PS-Adobe-3.0 EPSF-3.0\n";
  x += "%%BoundingBox: 0 0 " + std::to_string(static_cast<long long>(std::ceil(wpt))) + " " + std::to_string(static_cast<long long>(std::ceil(hpt))) + "\n";
  x += "%%HiResBoundingBox: 0 0 " + Num(wpt) + " " + Num(hpt) + "\n";
  x += "%%Creator: Dino 8\n%%EndComments\n";
  for (const VLayer& l : s.layers) {
    if (!l.visible) continue;
    x += "% layer " + l.name + "\n";
    for (const VShape& sh : l.shapes) {
      const bool filled = sh.fill >= 0 && sh.kind != VKind::Polyline;
      const bool stroked = sh.stroke_width > 0;
      x += "newpath\n";
      if (sh.kind == VKind::Circle) {
        x += Num(sh.center.x * kPt) + " " + Num(sh.center.y * kPt) + " " + Num(sh.radius * kPt) + " 0 360 arc\n";
      } else {
        for (size_t i = 0; i < sh.points.size(); ++i) x += Num(sh.points[i].x * kPt) + " " + Num(sh.points[i].y * kPt) + (i == 0 ? " moveto\n" : " lineto\n");
        if (sh.kind == VKind::Polygon) x += "closepath\n";
      }
      if (filled) {
        x += RgbOps(sh.fill, "setrgbcolor") + "\n";
        x += stroked ? "gsave fill grestore\n" : "fill\n";
      }
      if (stroked) {
        x += RgbOps(sh.stroke, "setrgbcolor") + "\n" + Num(sh.stroke_width * kPt) + " setlinewidth\nstroke\n";
      } else if (!filled) {
        x += "newpath\n";
      }
    }
  }
  x += "showpage\n%%EOF\n";
  out = std::move(x);
  return true;
}

bool SceneToPdf(const VScene& s, std::string& out, std::string* error) {
  if (!ValidateScene(s, error)) return false;
  const double wpt = s.width * kPt, hpt = s.height * kPt;
  std::string c;
  for (const VLayer& l : s.layers) {
    if (!l.visible) continue;
    for (const VShape& sh : l.shapes) {
      const bool filled = sh.fill >= 0 && sh.kind != VKind::Polyline;
      const bool stroked = sh.stroke_width > 0;
      if (!filled && !stroked) continue;
      if (filled) c += RgbOps(sh.fill, "rg") + "\n";
      if (stroked) c += RgbOps(sh.stroke, "RG") + "\n" + Num(sh.stroke_width * kPt) + " w\n";
      if (sh.kind == VKind::Circle) {
        const double cx = sh.center.x * kPt, cy = sh.center.y * kPt, r = sh.radius * kPt, k = 0.5522847498 * r;
        c += Num(cx + r) + " " + Num(cy) + " m\n";
        c += Num(cx + r) + " " + Num(cy + k) + " " + Num(cx + k) + " " + Num(cy + r) + " " + Num(cx) + " " + Num(cy + r) + " c\n";
        c += Num(cx - k) + " " + Num(cy + r) + " " + Num(cx - r) + " " + Num(cy + k) + " " + Num(cx - r) + " " + Num(cy) + " c\n";
        c += Num(cx - r) + " " + Num(cy - k) + " " + Num(cx - k) + " " + Num(cy - r) + " " + Num(cx) + " " + Num(cy - r) + " c\n";
        c += Num(cx + k) + " " + Num(cy - r) + " " + Num(cx + r) + " " + Num(cy - k) + " " + Num(cx + r) + " " + Num(cy) + " c\nh\n";
      } else {
        for (size_t i = 0; i < sh.points.size(); ++i) c += Num(sh.points[i].x * kPt) + " " + Num(sh.points[i].y * kPt) + (i == 0 ? " m\n" : " l\n");
        if (sh.kind == VKind::Polygon) c += "h\n";
      }
      c += filled ? (stroked ? "B\n" : "f\n") : "S\n";
    }
  }
  std::vector<std::string> objects;
  objects.push_back("<< /Type /Catalog /Pages 2 0 R >>");
  objects.push_back("<< /Type /Pages /Kids [3 0 R] /Count 1 >>");
  objects.push_back("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 " + Num(wpt) + " " + Num(hpt) + "] /Contents 4 0 R /Resources << >> >>");
  objects.push_back("<< /Length " + std::to_string(c.size()) + " >>\nstream\n" + c + "endstream");
  std::string x = "%PDF-1.4\n";
  std::vector<size_t> offsets;
  for (size_t i = 0; i < objects.size(); ++i) {
    offsets.push_back(x.size());
    x += std::to_string(i + 1) + " 0 obj\n" + objects[i] + "\nendobj\n";
  }
  const size_t xref = x.size();
  x += "xref\n0 " + std::to_string(objects.size() + 1) + "\n0000000000 65535 f \n";
  for (size_t o : offsets) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%010zu 00000 n \n", o);
    x += buf;
  }
  x += "trailer\n<< /Size " + std::to_string(objects.size() + 1) + " /Root 1 0 R >>\nstartxref\n" + std::to_string(xref) + "\n%%EOF\n";
  out = std::move(x);
  return true;
}

bool SaveScene(const std::string& path, const std::string& document, std::string* error) {
  std::ofstream f(path, std::ios::binary);
  if (!f) return Fail(error, "cannot write " + path);
  f.write(document.data(), static_cast<std::streamsize>(document.size()));
  return f ? true : Fail(error, "write failed");
}

}  // namespace dino8::kernel
