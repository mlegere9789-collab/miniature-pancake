#pragma once

// Outscape part twelve (wave 26): layer blend modes with alpha compositing, the UV editor pivot and vertex selection, and the front-face test of texture painting. Header-only and free of the
// document model, like outscape_calc.h.

#include <algorithm>
#include <cmath>
#include <vector>

namespace dino8::kernel::outscape {

// ---- Layer blend modes ----------------------------------------------------------------------------------------------------------------
// The blend functions and the alpha compositing of the W3C "Compositing and Blending Level 1" specification, for straight (not premultiplied) colours with channels and alpha in 0..1. B(cb, cs)
// takes the backdrop channel cb and the source channel cs:
//   Regular cs; Multiply cb cs; Screen cb + cs - cb cs; Overlay HardLight with the two swapped; Darken min; Lighten max; Difference |cb - cs|; Exclusion cb + cs - 2 cb cs;
//   HardLight Multiply(cb, 2 cs) for cs <= 1/2, else Screen(cb, 2 cs - 1); SoftLight cb - (1 - 2 cs) cb (1 - cb) for cs <= 1/2, else cb + (2 cs - 1)(D(cb) - cb) with D(x) = ((16 x - 12) x + 4) x
//   for x <= 1/4 and sqrt(x) above; ColorDodge 0 for cb = 0, 1 for cs = 1, else min(1, cb / (1 - cs)); ColorBurn 1 for cb = 1, 0 for cs = 0, else 1 - min(1, (1 - cb) / cs).
enum class LayerBlend { Regular, Multiply, Screen, Overlay, Darken, Lighten, Difference, Exclusion, HardLight, SoftLight, ColorDodge, ColorBurn };
inline double BlendChannel(LayerBlend mode, double cb, double cs) {
  auto hardLight = [](double b, double s) { return s <= 0.5 ? b * (2.0 * s) : b + (2.0 * s - 1.0) - b * (2.0 * s - 1.0); };
  switch (mode) {
    case LayerBlend::Regular: return cs;
    case LayerBlend::Multiply: return cb * cs;
    case LayerBlend::Screen: return cb + cs - cb * cs;
    case LayerBlend::Overlay: return hardLight(cs, cb);
    case LayerBlend::Darken: return std::min(cb, cs);
    case LayerBlend::Lighten: return std::max(cb, cs);
    case LayerBlend::Difference: return std::fabs(cb - cs);
    case LayerBlend::Exclusion: return cb + cs - 2.0 * cb * cs;
    case LayerBlend::HardLight: return hardLight(cb, cs);
    case LayerBlend::SoftLight: {
      if (cs <= 0.5) return cb - (1.0 - 2.0 * cs) * cb * (1.0 - cb);
      const double d = cb <= 0.25 ? ((16.0 * cb - 12.0) * cb + 4.0) * cb : std::sqrt(cb);
      return cb + (2.0 * cs - 1.0) * (d - cb);
    }
    case LayerBlend::ColorDodge: return cb == 0.0 ? 0.0 : (cs == 1.0 ? 1.0 : std::min(1.0, cb / (1.0 - cs)));
    case LayerBlend::ColorBurn: return cb == 1.0 ? 1.0 : (cs == 0.0 ? 0.0 : 1.0 - std::min(1.0, (1.0 - cb) / cs));
  }
  return cs;
}
struct Rgba { double r = 0.0, g = 0.0, b = 0.0, a = 1.0; };
// A layer composited over a backdrop: the source alpha is as * opacity (the opacity limited to 0..1), the result alpha ar = as + ab (1 - as), and each result colour channel is
// (1 - as / ar) cb + (as / ar) ((1 - ab) cs + ab B(cb, cs)); a result alpha of 0 gives (0, 0, 0, 0). All inputs are limited to 0..1 first (a value that is not a number counts as 0).
inline Rgba CompositeLayer(LayerBlend mode, const Rgba& backdrop, const Rgba& source, double opacity) {
  auto lim = [](double v) { return std::isnan(v) ? 0.0 : std::min(std::max(v, 0.0), 1.0); };
  const double ab = lim(backdrop.a), as = lim(source.a) * lim(opacity);
  const double ar = as + ab * (1.0 - as);
  if (ar <= 0.0) return {0.0, 0.0, 0.0, 0.0};
  const double k = as / ar;
  auto channel = [&](double cbRaw, double csRaw) {
    const double cb = lim(cbRaw), cs = lim(csRaw);
    return (1.0 - k) * cb + k * ((1.0 - ab) * cs + ab * BlendChannel(mode, cb, cs));
  };
  return {channel(backdrop.r, source.r), channel(backdrop.g, source.g), channel(backdrop.b, source.b), ar};
}

// ---- UV pivot ------------------------------------------------------------------------------------------------------------------------
// Rotating and scaling UV points about a pivot. The pivot is the centre of the bounding box of the selected points (the mean of their lowest and highest u and v), their median point (the mean of
// their u and v), or the 2D cursor. Every selected point p becomes pivot + R (S (p - pivot)): scaled first by (scaleU, scaleV) about the pivot, then turned counter-clockwise by `rotation` (radians)
// about it; points that are not selected stay where they are. With nothing selected (or a selection list of another length) nothing moves.
enum class UvPivot { BoundingBoxCentre, Median, Cursor };
struct UvPoint { double u = 0.0, v = 0.0; };
inline UvPoint UvPivotPoint(const std::vector<UvPoint>& pts, const std::vector<bool>& selected, UvPivot pivot, const UvPoint& cursor) {
  if (pivot == UvPivot::Cursor) return cursor;
  double umin = 1e300, umax = -1e300, vmin = 1e300, vmax = -1e300, su = 0.0, sv = 0.0;
  int n = 0;
  for (size_t i = 0; i < pts.size(); ++i) {
    if (!selected[i]) continue;
    umin = std::min(umin, pts[i].u); umax = std::max(umax, pts[i].u);
    vmin = std::min(vmin, pts[i].v); vmax = std::max(vmax, pts[i].v);
    su += pts[i].u; sv += pts[i].v;
    ++n;
  }
  if (n == 0) return cursor;
  if (pivot == UvPivot::Median) return {su / n, sv / n};
  return {(umin + umax) / 2.0, (vmin + vmax) / 2.0};
}
inline std::vector<UvPoint> TransformUvs(const std::vector<UvPoint>& pts, const std::vector<bool>& selected, UvPivot pivot, const UvPoint& cursor, double rotation, double scaleU, double scaleV) {
  std::vector<UvPoint> out = pts;
  if (selected.size() != pts.size() || std::none_of(selected.begin(), selected.end(), [](bool b) { return b; })) return out;
  const UvPoint c = UvPivotPoint(pts, selected, pivot, cursor);
  const double cs = std::cos(rotation), sn = std::sin(rotation);
  for (size_t i = 0; i < pts.size(); ++i) {
    if (!selected[i]) continue;
    const double x = (pts[i].u - c.u) * scaleU, y = (pts[i].v - c.v) * scaleV;
    out[i] = {c.u + cs * x - sn * y, c.v + sn * x + cs * y};
  }
  return out;
}

// ---- UV vertex selection -------------------------------------------------------------------------------------------------------------
// Picking one UV vertex: the vertex nearest to (u, v) whose distance is at most `radius` (the first of equally near vertices), or -1 when none is that near or the radius is negative.
inline int PickUvVertex(const std::vector<UvPoint>& pts, double u, double v, double radius) {
  if (!(radius >= 0.0)) return -1;
  int best = -1;
  double bestD = 1e300;
  for (size_t i = 0; i < pts.size(); ++i) {
    const double d = std::hypot(pts[i].u - u, pts[i].v - v);
    if (d <= radius && d < bestD) {
      bestD = d;
      best = static_cast<int>(i);
    }
  }
  return best;
}
// Box select: the indices (in increasing order) of the vertices inside the rectangle with the opposite corners (u0, v0) and (u1, v1), given in either order, edges included.
inline std::vector<int> BoxSelectUvVertices(const std::vector<UvPoint>& pts, double u0, double v0, double u1, double v1) {
  const double lu = std::min(u0, u1), hu = std::max(u0, u1), lv = std::min(v0, v1), hv = std::max(v0, v1);
  std::vector<int> hit;
  for (size_t i = 0; i < pts.size(); ++i)
    if (pts[i].u >= lu && pts[i].u <= hu && pts[i].v >= lv && pts[i].v <= hv) hit.push_back(static_cast<int>(i));
  return hit;
}

// ---- Texture painting: front faces ---------------------------------------------------------------------------------------------------
// Whether a face is painted from the viewpoint (ex, ey, ez): with `cullBackFaces` set only a face that turns its front towards the viewer is painted, that is one whose normal n and the vector from its
// point p to the viewer satisfy n . (eye - p) > 0 (a face seen exactly edge-on is not painted); with it clear every face is painted.
struct PaintFace { double px = 0.0, py = 0.0, pz = 0.0, nx = 0.0, ny = 0.0, nz = 1.0; };
inline bool PaintableFromViewpoint(const PaintFace& f, double ex, double ey, double ez, bool cullBackFaces) {
  if (!cullBackFaces) return true;
  return f.nx * (ex - f.px) + f.ny * (ey - f.py) + f.nz * (ez - f.pz) > 0.0;
}

}  // namespace dino8::kernel::outscape
