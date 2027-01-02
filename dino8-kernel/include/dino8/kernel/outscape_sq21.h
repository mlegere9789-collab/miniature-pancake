#pragma once

// Outscape part four (wave 21): decals, the depth pass, model-unit conversion, the tone-curve choice of the grading stack, area and line lights with
// soft shadows, and the light shafts of a lit slit in fog. Header-only and free of the document model, like outscape_calc.h. Colours are
// scene-linear Rec.709 RGB; lengths are in metres unless a function says otherwise.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

#include "dino8/kernel/outscape_anim.h"
#include "dino8/kernel/outscape_calc.h"
#include "dino8/kernel/outscape_grade.h"
#include "dino8/kernel/outscape_light.h"
#include "dino8/kernel/outscape_post.h"
#include "dino8/kernel/outscape_shade.h"
#include "dino8/kernel/outscape_tone.h"

namespace dino8::kernel::outscape {

// ---- Decals -----------------------------------------------------------------------------------------------------------
// A decal is an image projected along its own direction `dir` through a box. The frame (right, up, dir) is orthonormal; the box is `width` along
// right, `height` along up and `depth` along dir, centred on `centre`.
struct DecalFrame {
  Pt3 centre, right{1, 0, 0}, up{0, 0, 1}, dir{0, 1, 0};
  double width = 1.0, height = 1.0, depth = 1.0;
};
struct DecalUv {
  bool inside = false;
  double u = 0.0, v = 0.0;  // image coordinates, u to the right and v downwards from the top left corner, both 0..1 inside the image
};
// The image coordinates of a world point when the decal is projected along `dir`: u = (p - c).right / width + 1/2, v = 1/2 - (p - c).up / height. The
// point is inside when it lies in the closed box (|.right| <= width/2, |.up| <= height/2, |.dir| <= depth/2); a box with a size that is not finite and
// positive, or a point that is not finite, is never inside. Outside, u and v stay 0.
inline DecalUv DecalProject(const DecalFrame& f, const Pt3& p) {
  DecalUv r;
  const bool sizeOk = std::isfinite(f.width) && std::isfinite(f.height) && std::isfinite(f.depth) && f.width > 0.0 && f.height > 0.0 && f.depth > 0.0;
  if (!sizeOk || !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return r;
  const Pt3 d = p - f.centre;
  const double a = Dot(d, f.right), b = Dot(d, f.up), c = Dot(d, f.dir);
  if (std::fabs(a) > f.width / 2.0 || std::fabs(b) > f.height / 2.0 || std::fabs(c) > f.depth / 2.0) return r;
  r.inside = true;
  r.u = a / f.width + 0.5;
  r.v = 0.5 - b / f.height;
  return r;
}

struct DecalSize {
  double width = 0.0, height = 0.0;
};
// The size of a decal in model units from the pixel size of its image and the sizes the user gave (NaN or not above 0 counts as not given): both given are
// used as they are; one given sets the other so that the image keeps its proportions (height = width * imageHeight / imageWidth, and the reverse);
// neither given makes the decal 1 unit wide. An image with a side below 1 pixel gives 0 x 0.
inline DecalSize DecalSizeFromImage(int imageWidthPx, int imageHeightPx, double width, double height) {
  if (imageWidthPx < 1 || imageHeightPx < 1) return {};
  const double aspect = static_cast<double>(imageWidthPx) / static_cast<double>(imageHeightPx);
  const bool hasW = std::isfinite(width) && width > 0.0, hasH = std::isfinite(height) && height > 0.0;
  if (hasW && hasH) return {width, height};
  if (hasW) return {width, width / aspect};
  if (hasH) return {height * aspect, height};
  return {1.0, 1.0 / aspect};
}

inline double Clamp01OrZero(double v) { return std::isnan(v) ? 0.0 : std::min(std::max(v, 0.0), 1.0); }

// One decal laid over a surface colour: the weight of the decal is its image alpha at that point times its opacity (each limited to 0..1, unknown counts as 0),
// result = surface + (decal - surface) * weight. Opacity 0 or alpha 0 gives the surface exactly, weight 1 the decal exactly, 1/2 the mean of both.
inline Rgb3 DecalComposite(const Rgb3& surface, const Rgb3& decal, double imageAlpha, double opacity) {
  const double k = Clamp01OrZero(imageAlpha) * Clamp01OrZero(opacity);
  return {surface.r + (decal.r - surface.r) * k, surface.g + (decal.g - surface.g) * k, surface.b + (decal.b - surface.b) * k};
}

struct DecalLayer {
  int order = 0;  // the draw order key: larger draws later (above)
  int id = 0;     // breaks a tie of equal keys, so the result never depends on the position in the list
  Rgb3 colour;
  double alpha = 1.0, opacity = 1.0;
};
// Several decals over one surface colour. The layers are drawn in ascending (order, id) whatever their position in `layers`, each with DecalComposite over the
// result of the earlier ones, so the later decal is above the earlier one and the same layers always give the same pixel (nothing depends on depth ties or on frame).
inline Rgb3 ApplyDecals(const Rgb3& surface, std::vector<DecalLayer> layers) {
  std::stable_sort(layers.begin(), layers.end(), [](const DecalLayer& a, const DecalLayer& b) { return a.order != b.order ? a.order < b.order : a.id < b.id; });
  Rgb3 out = surface;
  for (const DecalLayer& l : layers) out = DecalComposite(out, l.colour, l.alpha, l.opacity);
  return out;
}

// ---- Depth pass -------------------------------------------------------------------------------------------------------
// The camera-space distance of a world point: how far it lies in front of the camera along the viewing direction (the camera-space z), (p - position).forward.
inline double CameraSpaceDepth(const CameraPose& cam, const Pt3& p) { return Dot(p - cam.position, cam.forward); }

// The depth image of one plane seen by a pinhole camera of horizontal field of view `hfov` (radians): the value of pixel (x, y) (row-major, row 0 at the top) is the
// camera-space distance of the point where the ray through the pixel centre meets the plane through `planePoint` with normal `planeNormal`; +infinity where the
// ray misses the plane (parallel, or the plane lies behind the camera), i.e. where the background shows. Empty for a size below 1 or an unusable field of view.
inline std::vector<double> DepthPassOfPlane(const CameraPose& cam, double hfov, int width, int height, const Pt3& planePoint, const Pt3& planeNormal) {
  std::vector<double> out;
  if (width < 1 || height < 1 || !(hfov > 0.0) || !(hfov < 3.14159265358979)) return out;
  const double tx = std::tan(hfov / 2.0), ty = tx * static_cast<double>(height) / static_cast<double>(width);
  out.assign(static_cast<size_t>(width) * height, std::numeric_limits<double>::infinity());
  for (int y = 0; y < height; ++y)
    for (int x = 0; x < width; ++x) {
      const double nx = 2.0 * (x + 0.5) / width - 1.0, ny = 1.0 - 2.0 * (y + 0.5) / height;
      const Pt3 dir = cam.forward + cam.right * (nx * tx) + cam.up * (ny * ty);
      const double den = Dot(dir, planeNormal);
      if (std::fabs(den) < 1e-15) continue;
      const double t = Dot(planePoint - cam.position, planeNormal) / den;
      if (!(t > 0.0)) continue;
      out[static_cast<size_t>(y) * width + x] = CameraSpaceDepth(cam, cam.position + dir * t);
    }
  return out;
}

// ---- Model units ------------------------------------------------------------------------------------------------------
enum class ModelUnit { Millimetre, Centimetre, Metre, Kilometre, Inch, Foot, Yard, Mile };
// Metres in one model unit; the inch, foot, yard and mile are the exact international values (1 in = 0.0254 m).
inline double MetresPerUnit(ModelUnit u) {
  switch (u) {
    case ModelUnit::Millimetre: return 0.001;
    case ModelUnit::Centimetre: return 0.01;
    case ModelUnit::Metre: return 1.0;
    case ModelUnit::Kilometre: return 1000.0;
    case ModelUnit::Inch: return 0.0254;
    case ModelUnit::Foot: return 0.3048;
    case ModelUnit::Yard: return 0.9144;
    case ModelUnit::Mile: return 1609.344;
  }
  return 1.0;
}
inline double LengthToMetres(double v, ModelUnit u) { return v * MetresPerUnit(u); }
inline double LengthFromMetres(double metres, ModelUnit u) { return metres / MetresPerUnit(u); }
inline Pt3 PointToMetres(const Pt3& p, ModelUnit u) { return p * MetresPerUnit(u); }

// The lengths the renderer reads for lights, the sun, the camera and assets, as the host stores them in model units, and the same in metres. Angles, colours,
// lumens, candela and the sun direction are not lengths and pass unchanged.
struct LightPlacement {
  Pt3 position;
  double radius = 0.0, lumens = 0.0;
};
struct SunPlacement {
  Pt3 modelOrigin;  // where the model's origin lies (shadows are cast from geometry relative to it)
  Pt3 direction;    // unit vector toward the sun: dimensionless
};
struct CameraPlacement {
  Pt3 position, target;
  double focusDistance = 0.0, clipNear = 0.0, clipFar = 0.0, fovDeg = 0.0;
};
struct AssetPlacement {
  Pt3 position;
  double height = 0.0;
};
inline LightPlacement ToMetres(const LightPlacement& l, ModelUnit u) { return {PointToMetres(l.position, u), LengthToMetres(l.radius, u), l.lumens}; }
inline SunPlacement ToMetres(const SunPlacement& s, ModelUnit u) { return {PointToMetres(s.modelOrigin, u), s.direction}; }
inline CameraPlacement ToMetres(const CameraPlacement& c, ModelUnit u) {
  return {PointToMetres(c.position, u), PointToMetres(c.target, u), LengthToMetres(c.focusDistance, u), LengthToMetres(c.clipNear, u), LengthToMetres(c.clipFar, u), c.fovDeg};
}
inline AssetPlacement ToMetres(const AssetPlacement& a, ModelUnit u) { return {PointToMetres(a.position, u), LengthToMetres(a.height, u)}; }

// ---- Tone curve choice ------------------------------------------------------------------------------------------------
enum class ToneChoice { Reinhard, Filmic, Aces };
// The settings of the grading stack in the order the stages run: exposure scale, white balance (kelvin and tint), saturation, then the tone curve.
struct GradeSettings {
  double exposureScale = 1.0;
  double kelvin = kWhiteBalanceReferenceKelvin, tint = 0.0;
  double saturation = 1.0;
  ToneChoice curve = ToneChoice::Reinhard;
};
struct GradeStages {
  Rgb3 exposed, balanced, saturated, toneMapped;  // scene-linear after each stage; `toneMapped` is 0..1 and still linear (the transfer curve is not applied here)
};
inline double ApplyToneChoice(ToneChoice c, double x) {
  switch (c) {
    case ToneChoice::Reinhard: return ToneReinhard(x);
    case ToneChoice::Filmic: return FilmicToneMap(x, FilmicCurve{});
    case ToneChoice::Aces: return ToneAcesFit(x);
  }
  return ToneReinhard(x);
}
inline GradeStages RunGrade(const GradeSettings& s, const Rgb3& scene) {
  GradeStages g;
  g.exposed = {scene.r * s.exposureScale, scene.g * s.exposureScale, scene.b * s.exposureScale};
  g.balanced = ApplyWhiteBalance(g.exposed, s.kelvin, s.tint);
  g.saturated = AdjustSaturation(g.balanced, s.saturation);
  g.toneMapped = {ApplyToneChoice(s.curve, g.saturated.r), ApplyToneChoice(s.curve, g.saturated.g), ApplyToneChoice(s.curve, g.saturated.b)};
  return g;
}
// Choosing another tone curve changes the curve and nothing else of the settings.
inline GradeSettings WithToneCurve(GradeSettings s, ToneChoice c) {
  s.curve = c;
  return s;
}

// ---- Area and line lights ---------------------------------------------------------------------------------------------
// A rectangular area light: a flat Lambertian panel of `width` along `right` and `height` along the third axis (normal x right), centred on `centre`, that emits from
// its front face (the side `normal` points to) only. Its intensity is the luminous flux `lumens` of the front face; the radiance (luminance) of the face follows
// from it as L = lumens / (pi A) (a Lambertian emitter). The colour tints the light.
struct RectLight {
  Pt3 centre, normal{0, 0, -1}, right{1, 0, 0};
  double width = 1.0, height = 1.0;
  double lumens = 1000.0;
  Rgb3 colour{1.0, 1.0, 1.0};
};
inline double RectLightLuminance(const RectLight& l) {
  const double a = l.width * l.height;
  return a > 0.0 ? l.lumens / (kPi * a) : 0.0;
}
// Illuminance (lux) that the light gives a small surface at `p` whose unit normal is `n`: the integral of L cos(theta_surface) cos(theta_panel) / r^2 over the
// panel, taken on an n x n midpoint grid. A point behind the panel (on its back side) gets 0, as does a panel facing away; the surface is lit on its front only.
inline double RectLightIlluminance(const RectLight& l, const Pt3& p, const Pt3& n, int grid = 64) {
  if (!(l.width > 0.0) || !(l.height > 0.0) || grid < 1) return 0.0;
  const Pt3 third = Cross(l.normal, l.right);
  const double lum = RectLightLuminance(l), da = l.width * l.height / (static_cast<double>(grid) * grid);
  double e = 0.0;
  for (int j = 0; j < grid; ++j)
    for (int i = 0; i < grid; ++i) {
      const double a = ((i + 0.5) / grid - 0.5) * l.width, b = ((j + 0.5) / grid - 0.5) * l.height;
      const Pt3 q = l.centre + l.right * a + third * b;
      const Pt3 d = p - q;
      const double r2 = Dot(d, d);
      if (r2 <= 0.0) continue;
      const double r = std::sqrt(r2);
      const double cosPanel = Dot(l.normal, d) / r, cosSurf = -Dot(n, d) / r;
      if (cosPanel <= 0.0 || cosSurf <= 0.0) continue;
      e += lum * cosPanel * cosSurf / r2 * da;
    }
  return e;
}
inline Rgb3 RectLightIrradianceColour(const RectLight& l, const Pt3& p, const Pt3& n, int grid = 64) {
  const double e = RectLightIlluminance(l, p, n, grid);
  return {e * l.colour.r, e * l.colour.g, e * l.colour.b};
}

// A line (tube) light: a thin straight tube from `a` to `b` that radiates all round its axis like a Lambertian cylinder. Its intensity per unit length in a
// direction at angle psi to the axis is I'(psi) = lambda sin(psi) with lambda = lumens / (pi^2 length), which integrates to the flux `lumens` over the sphere
// (the integral of sin(psi) over the sphere is pi^2).
struct LineLight {
  Pt3 a, b;
  double lumens = 1000.0;
  Rgb3 colour{1.0, 1.0, 1.0};
};
inline double LineLightLength(const LineLight& l) { return Norm(l.b - l.a); }
// Illuminance (lux) at p on a surface of unit normal n: the sum over the tube of I'(psi) cos(theta) / r^2 dl on `steps` midpoint pieces.
inline double LineLightIlluminance(const LineLight& l, const Pt3& p, const Pt3& n, int steps = 2000) {
  const double len = LineLightLength(l);
  if (!(len > 0.0) || steps < 1) return 0.0;
  const Pt3 axis = (l.b - l.a) * (1.0 / len);
  const double lambda = l.lumens / (kPi * kPi * len), dl = len / steps;
  double e = 0.0;
  for (int i = 0; i < steps; ++i) {
    const Pt3 q = l.a + axis * ((i + 0.5) * dl);
    const Pt3 d = p - q;
    const double r2 = Dot(d, d);
    if (r2 <= 0.0) continue;
    const double r = std::sqrt(r2);
    const double sinPsi = std::sqrt(std::max(0.0, 1.0 - std::pow(Dot(d, axis) / r, 2.0)));
    const double cosSurf = -Dot(n, d) / r;
    if (cosSurf <= 0.0) continue;
    e += lambda * sinPsi * cosSurf / r2 * dl;
  }
  return e;
}

// A straight-edged opaque screen: it fills the part of the horizontal plane z = height that lies on the closed side of an edge; the open side is the one the unit
// vector (sideX, sideY) points to, so a point (x, y, height) is blocked when (x - edgeX, y - edgeY) . side < 0.
struct EdgeScreen {
  double height = 1.0;
  double edgeX = 0.0, edgeY = 0.0;  // a point of the edge
  double sideX = 1.0, sideY = 0.0;  // unit vector perpendicular to the edge that points to the OPEN side
};
// The fraction (0..1) of a line light that the receiver sees past the screen, exactly: the offset is linear in the position along the tube, so the visible part is one
// interval. A light that does not lie wholly above the screen, or a receiver not below it, is not handled here (returns 0).
inline double LineLightVisibleFraction(const LineLight& l, const Pt3& receiver, const EdgeScreen& s) {
  if (!(receiver.z < s.height) || !(l.a.z > s.height) || !(l.b.z > s.height)) return 0.0;
  // The crossing offset is a ratio along the tube, but multiplied by the positive denominator (q.z - receiver.z) it is affine in the tube parameter u, so a
  // point of the tube is open (offset >= 0) exactly when g(u) >= 0 for the affine g below, and the open part is one interval.
  auto g = [&](double u) {
    const Pt3 q = l.a + (l.b - l.a) * u;
    const double dz = q.z - receiver.z;
    const double k = s.height - receiver.z;
    return ((receiver.x - s.edgeX) * dz + (q.x - receiver.x) * k) * s.sideX + ((receiver.y - s.edgeY) * dz + (q.y - receiver.y) * k) * s.sideY;
  };
  const double g0 = g(0.0), g1 = g(1.0);
  if (g0 >= 0.0 && g1 >= 0.0) return 1.0;
  if (g0 < 0.0 && g1 < 0.0) return 0.0;
  const double u = g0 / (g0 - g1);  // g is linear in u
  return g0 >= 0.0 ? u : 1.0 - u;
}

// The fraction (0..1) of the rectangle light's face seen from the receiver past the screen, exactly: the open region is a half-plane in the panel's (a, b)
// coordinates once multiplied by the positive denominator, so the visible area is the panel clipped by one line.
inline double RectLightVisibleFraction(const RectLight& l, const Pt3& receiver, const EdgeScreen& s) {
  if (!(l.width > 0.0) || !(l.height > 0.0) || !(receiver.z < s.height)) return 0.0;
  const Pt3 third = Cross(l.normal, l.right);
  const Pt3 corner[4] = {l.centre - l.right * (l.width / 2.0) - third * (l.height / 2.0), l.centre + l.right * (l.width / 2.0) - third * (l.height / 2.0),
                         l.centre + l.right * (l.width / 2.0) + third * (l.height / 2.0), l.centre - l.right * (l.width / 2.0) + third * (l.height / 2.0)};
  for (const Pt3& c : corner)
    if (!(c.z > s.height)) return 0.0;
  auto g = [&](const Pt3& q) {
    const double dz = q.z - receiver.z, k = s.height - receiver.z;
    return ((receiver.x - s.edgeX) * dz + (q.x - receiver.x) * k) * s.sideX + ((receiver.y - s.edgeY) * dz + (q.y - receiver.y) * k) * s.sideY;
  };
  // Sutherland-Hodgman clip of the panel polygon to g >= 0 (g is affine in q), then the area of the clipped polygon (shoelace in the panel's own coordinates).
  struct V { double a, b, g; };
  std::vector<V> poly;
  const double au[4] = {-l.width / 2, l.width / 2, l.width / 2, -l.width / 2}, bu[4] = {-l.height / 2, -l.height / 2, l.height / 2, l.height / 2};
  for (int i = 0; i < 4; ++i) poly.push_back({au[i], bu[i], g(corner[i])});
  std::vector<V> kept;
  for (size_t i = 0; i < poly.size(); ++i) {
    const V& p0 = poly[i];
    const V& p1 = poly[(i + 1) % poly.size()];
    const bool in0 = p0.g >= 0.0, in1 = p1.g >= 0.0;
    if (in0) kept.push_back(p0);
    if (in0 != in1) {
      const double t = p0.g / (p0.g - p1.g);
      kept.push_back({p0.a + (p1.a - p0.a) * t, p0.b + (p1.b - p0.b) * t, 0.0});
    }
  }
  if (kept.size() < 3) return 0.0;
  double area2 = 0.0;
  for (size_t i = 0; i < kept.size(); ++i) {
    const V& p0 = kept[i];
    const V& p1 = kept[(i + 1) % kept.size()];
    area2 += p0.a * p1.b - p1.a * p0.b;
  }
  return std::min(1.0, std::fabs(area2) / 2.0 / (l.width * l.height));
}

// ---- Light shafts -----------------------------------------------------------------------------------------------------
// Homogeneous fog: scattering and extinction coefficients (1/m; extinction >= scattering) and the Henyey-Greenstein asymmetry g (-1..1; 0 is isotropic).
struct FogMedium {
  double sigmaS = 0.0, sigmaT = 0.0, g = 0.0;
};
// The Henyey-Greenstein phase function of the scattering angle (the angle between the direction the light travels and the direction it is scattered to) given as its
// cosine: (1 - g^2) / (4 pi (1 + g^2 - 2 g cosTheta)^(3/2)).
inline double HenyeyGreenstein(double g, double cosTheta) {
  const double d = 1.0 + g * g - 2.0 * g * cosTheta;
  return (1.0 - g * g) / (4.0 * kPi * std::pow(d, 1.5));
}
// A thin wall in the plane through `point` with unit normal `wallNormal`, with one slit: the strip of the wall plane where |(x - slitCentre) . slitAxis| <= halfWidth
// (the slit is as long as the wall). Light from a parallel source (the sun) in direction `toSun` (unit, pointing toward the sun) reaches a point behind the wall
// (on the side opposite to toSun) only when the straight line from the point toward the sun passes through the slit.
struct SlitWall {
  Pt3 point, wallNormal, slitCentre, slitAxis;
  double halfWidth = 0.1;
};
// Is the point lit by the sun through the slit? Points on the sun side of the wall are lit (nothing blocks them); behind it only the slit lets light through.
inline bool LitThroughSlit(const SlitWall& w, const Pt3& toSun, const Pt3& p) {
  const double sp = Dot(p - w.point, w.wallNormal), sd = Dot(toSun, w.wallNormal);
  if (sd == 0.0) return true;  // sunlight parallel to the wall plane never meets it: nothing blocks it
  // the line from p toward the sun meets the wall plane at p + toSun * t with sp + t sd = 0
  const double t = -sp / sd;
  if (t < 0.0) return true;  // the wall is not between the point and the sun
  const Pt3 hit = p + toSun * t;
  return std::fabs(Dot(hit - w.slitCentre, w.slitAxis)) <= w.halfWidth;
}
// The in-scattered radiance along a camera ray through the fog, single scattering, with the sun's own loss in the fog ignored: the integral over the ray of
// sigmaS * phase * E * exp(-sigmaT t) dt over the parts of the ray that are lit, where E is the sun's illuminance on a plane facing the sun. The lit part of a ray
// is found exactly: the visibility changes only where the ray crosses the wall plane or an edge of the slit, which are all planes, so the lit set is a union of
// intervals whose ends are the roots of those plane crossings; each is integrated in closed form. `rayDir` is a unit vector, `length` the ray length.
inline double ShaftRadiance(const FogMedium& fog, const SlitWall& wall, const Pt3& toSun, double sunIlluminance, const Pt3& rayOrigin, const Pt3& rayDir, double length) {
  if (!(length > 0.0) || !(fog.sigmaS > 0.0) || !(fog.sigmaT > 0.0) || !(sunIlluminance > 0.0)) return 0.0;
  // candidate break points along the ray: crossings of the wall plane and of the two planes through the slit edges along the sun direction
  std::vector<double> ts = {0.0, length};
  auto addPlaneCrossing = [&](const Pt3& planePoint, const Pt3& planeNormal) {
    const double den = Dot(rayDir, planeNormal);
    if (std::fabs(den) < 1e-14) return;
    const double t = Dot(planePoint - rayOrigin, planeNormal) / den;
    if (t > 0.0 && t < length) ts.push_back(t);
  };
  addPlaneCrossing(wall.point, wall.wallNormal);
  // the beam behind the wall is bounded by the two planes through the slit edges that contain the sun direction and the slit's length (along the wall, across slitAxis)
  const Pt3 slitLength = Cross(wall.wallNormal, wall.slitAxis);
  const Pt3 slabNormal = Cross(toSun, slitLength);
  for (double sgn : {-1.0, 1.0}) addPlaneCrossing(wall.slitCentre + wall.slitAxis * (sgn * wall.halfWidth), slabNormal);
  std::sort(ts.begin(), ts.end());
  // the light travels along -toSun and reaches the camera along -rayDir: the cosine of the scattering angle between them is toSun . rayDir
  const double cosScatter = Dot(toSun, rayDir);
  const double phase = HenyeyGreenstein(fog.g, cosScatter);
  double sum = 0.0;
  for (size_t i = 0; i + 1 < ts.size(); ++i) {
    const double t0 = ts[i], t1 = ts[i + 1];
    if (!(t1 > t0)) continue;
    const Pt3 mid = rayOrigin + rayDir * ((t0 + t1) / 2.0);
    if (!LitThroughSlit(wall, toSun, mid)) continue;
    sum += (std::exp(-fog.sigmaT * t0) - std::exp(-fog.sigmaT * t1)) / fog.sigmaT;
  }
  return fog.sigmaS * phase * sunIlluminance * sum;
}

// ---- Depth of field switch and focus at infinity ------------------------------------------------------------------------
// Depth of field of a thin lens (lengths in one unit, e.g. millimetres): `enabled` switches it; `focusInfinity` focuses at infinity whatever `focusDistance` says.
struct DofSettings {
  bool enabled = false;
  double focal = 50.0, fNumber = 8.0, focusDistance = 5000.0;
  bool focusInfinity = false;
};
// Diameter of the blur circle on the sensor for an object at `objectDistance`: 0 for every distance when depth of field is off (everything sharp); on, the thin-lens
// blur c = f^2 |s - s_f| / (N s (s_f - f)), and for a lens focused at infinity its limit c = f^2 / (N s). An object at or inside the focal length gives NaN.
inline double DofBlurDiameter(const DofSettings& d, double objectDistance) {
  if (!d.enabled) return 0.0;
  if (!(objectDistance > d.focal)) return std::numeric_limits<double>::quiet_NaN();
  if (d.focusInfinity) return d.focal * d.focal / (d.fNumber * objectDistance);
  return ThinLensBlurDiameter(d.focal, d.fNumber, d.focusDistance, objectDistance);
}
// The near limit of acceptable sharpness for an acceptable blur circle `coc`: focused at infinity everything from f^2 / (N coc) (= the hyperfocal distance less the focal
// length) outwards is sharp; otherwise the usual limit for the focus distance.
inline double DofNearLimit(const DofSettings& d, double coc) {
  if (d.focusInfinity) return d.focal * d.focal / (d.fNumber * coc);
  return DepthOfFieldNear(d.focal, d.fNumber, coc, d.focusDistance);
}
// The far limit: unbounded when focused at infinity.
inline double DofFarLimit(const DofSettings& d, double coc) {
  if (d.focusInfinity) return std::numeric_limits<double>::infinity();
  return DepthOfFieldFar(d.focal, d.fNumber, coc, d.focusDistance);
}

// ---- Panorama field of view ---------------------------------------------------------------------------------------------
enum class ProjectionMode { Perspective, Panorama };
struct FieldOfView {
  double horizontalDeg = 0.0, verticalDeg = 0.0;
};
// The field of view the camera really uses. A panorama covers the full sphere, 360 x 180 degrees, and ignores the field-of-view control entirely (any value, even an
// unusable one). A perspective camera takes the control as its horizontal angle (it must lie strictly between 0 and 180 degrees, else NaN x NaN) and gets the vertical
// angle from the aspect ratio (width / height): 2 atan(tan(h/2) / aspect).
inline FieldOfView EffectiveFieldOfView(ProjectionMode mode, double horizontalControlDeg, double aspect) {
  if (mode == ProjectionMode::Panorama) return {360.0, 180.0};
  const double nan = std::numeric_limits<double>::quiet_NaN();
  if (!(horizontalControlDeg > 0.0) || !(horizontalControlDeg < 180.0) || !(aspect > 0.0) || !std::isfinite(aspect)) return {nan, nan};
  const double h = horizontalControlDeg * kDegToRad;
  return {horizontalControlDeg, 2.0 * std::atan(std::tan(h / 2.0) / aspect) * kRadToDeg};
}

// ---- Environment image (an equirectangular high dynamic range image used as the sky) -----------------------------------------
// The image is row-major, row 0 at the top (the zenith), the columns running over the full circle: the centre of pixel (px, py) looks along longitude
// ((px + 1/2) / width - 1/2) 2 pi, measured from +x toward +y (counter-clockwise seen from above), and latitude (1/2 - (py + 1/2) / height) pi. z is up.
struct EnvironmentImage {
  int width = 0, height = 0;
  std::vector<Rgb3> pixels;
};
struct EnvironmentSettings {
  double yawDeg = 0.0;      // rotation of the image about the vertical axis, counter-clockwise seen from above
  double brightness = 1.0;  // scale of the radiance (negative or unknown counts as 0)
};
inline Pt3 EnvironmentPixelDirection(int px, int py, int width, int height) {
  const double lon = ((px + 0.5) / width - 0.5) * 2.0 * kPi, lat = (0.5 - (py + 0.5) / height) * kPi;
  return {std::cos(lon) * std::cos(lat), std::sin(lon) * std::cos(lat), std::sin(lat)};
}
inline double EnvironmentBrightness(const EnvironmentSettings& s) { return std::isfinite(s.brightness) && s.brightness > 0.0 ? s.brightness : 0.0; }
inline Pt3 RotateAboutVertical(const Pt3& v, double angleDeg) {
  const double a = angleDeg * kDegToRad, c = std::cos(a), sn = std::sin(a);
  return {c * v.x - sn * v.y, sn * v.x + c * v.y, v.z};
}
// The radiance the sky shows in a world direction (nearest pixel of the image rotated by the yaw, scaled by the brightness); black for an empty image or a zero direction.
inline Rgb3 EnvironmentRadiance(const EnvironmentImage& img, const EnvironmentSettings& s, const Pt3& worldDir) {
  const double len = Norm(worldDir);
  if (img.width < 1 || img.height < 1 || img.pixels.size() != static_cast<size_t>(img.width) * img.height || !(len > 0.0)) return {};
  const Pt3 d = RotateAboutVertical(worldDir * (1.0 / len), -s.yawDeg);
  const double lon = std::atan2(d.y, d.x), lat = std::asin(std::min(1.0, std::max(-1.0, d.z)));
  const int px = std::min(img.width - 1, std::max(0, static_cast<int>(std::floor((lon / (2.0 * kPi) + 0.5) * img.width))));
  const int py = std::min(img.height - 1, std::max(0, static_cast<int>(std::floor((0.5 - lat / kPi) * img.height))));
  const Rgb3 p = img.pixels[static_cast<size_t>(py) * img.width + px];
  const double b = EnvironmentBrightness(s);
  return {p.r * b, p.g * b, p.b * b};
}
// The radiance leaving a diffuse patch of `albedo` with unit normal `n` under the whole image: albedo / pi times the sum over the pixels of L cos(theta) dOmega (cos limited to
// the front), dOmega = (2 pi / width) (pi / height) cos(latitude). A uniform image of radiance 1 gives back albedo.
inline Rgb3 EnvironmentDiffuseRadiance(const EnvironmentImage& img, const EnvironmentSettings& s, const Pt3& n, double albedo) {
  Rgb3 sum{};
  if (img.width < 1 || img.height < 1 || img.pixels.size() != static_cast<size_t>(img.width) * img.height) return sum;
  const double b = EnvironmentBrightness(s);
  for (int py = 0; py < img.height; ++py) {
    const double lat = (0.5 - (py + 0.5) / img.height) * kPi;
    const double dOmega = (2.0 * kPi / img.width) * (kPi / img.height) * std::cos(lat);
    for (int px = 0; px < img.width; ++px) {
      const Pt3 w = RotateAboutVertical(EnvironmentPixelDirection(px, py, img.width, img.height), s.yawDeg);
      const double c = Dot(w, n);
      if (c <= 0.0) continue;
      const Rgb3 p = img.pixels[static_cast<size_t>(py) * img.width + px];
      sum.r += p.r * c * dOmega;
      sum.g += p.g * c * dOmega;
      sum.b += p.b * c * dOmega;
    }
  }
  const double k = albedo * b / kPi;
  return {sum.r * k, sum.g * k, sum.b * k};
}

// ---- Shadow of a pole in the sun ----------------------------------------------------------------------------------------
// The sun direction toward the sun from its azimuth (degrees clockwise from north = +y) and elevation: (sin A cos E, cos A cos E, sin E).
inline Pt3 SunToward(double azimuthDeg, double elevationDeg) {
  const double a = azimuthDeg * kDegToRad, e = elevationDeg * kDegToRad;
  return {std::sin(a) * std::cos(e), std::cos(a) * std::cos(e), std::sin(e)};
}
// The ground shadow of the top of a vertical pole of `height` standing at `base` on the plane z = base.z, cast by the centre of the sun disc and by its two limbs
// (the disc has the angular diameter `sunDiameterDeg`, 0.533 degrees on average): the shadow tip is the point where the ray from the pole top away from the sun meets the
// ground. `valid` is false when the sun (or its upper limb) is not above the horizon; `penumbra` is the distance between the tips of the two limbs along the ground.
struct PoleShadow {
  bool valid = false;
  Pt3 tip, nearTip, farTip;
  double length = 0.0, penumbra = 0.0;
};
inline PoleShadow SunShadowOfPole(const Pt3& base, double height, double azimuthDeg, double elevationDeg, double sunDiameterDeg) {
  PoleShadow r;
  if (!(height >= 0.0) || !(elevationDeg - sunDiameterDeg / 2.0 > 0.0) || !(elevationDeg <= 90.0)) return r;
  const Pt3 top = base + Pt3{0, 0, height};
  auto tipFor = [&](double elevation) {
    const Pt3 toSun = SunToward(azimuthDeg, elevation);
    return top - toSun * (height / toSun.z);
  };
  r.tip = tipFor(elevationDeg);
  r.nearTip = tipFor(elevationDeg + sunDiameterDeg / 2.0);
  r.farTip = tipFor(elevationDeg - sunDiameterDeg / 2.0);
  r.length = Norm(r.tip - base);
  r.penumbra = Norm(r.farTip - r.nearTip);
  r.valid = true;
  return r;
}

// ---- Photometric files: opening size in metres and rotation of the pattern ---------------------------------------------------
struct OpeningMetres {
  double width = 0.0, length = 0.0, height = 0.0;
};
// The luminous opening of a photometric file in metres. The file states its length unit (type 1 feet, type 2 metres) and gives the opening in that unit; a foot is
// 0.3048 m exactly. A profile that did not parse, or a unit type other than 1 or 2, gives NaN. The candela values are not lengths and are not touched.
inline OpeningMetres IesOpeningMetres(const IesProfile& p) {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  if (!p.ok || (p.unitsType != 1 && p.unitsType != 2)) return {nan, nan, nan};
  const double f = p.unitsType == 1 ? 0.3048 : 1.0;
  return {p.width * f, p.length * f, p.height * f};
}
// The candela of the luminaire turned by `rotationDeg` about its own vertical axis (counter-clockwise seen from below, the direction in which the horizontal angle of a type C
// table grows): the pattern that was at horizontal angle h is at h + rotation, so the candela now seen at h is the table value at h - rotation.
inline double IesCandelaRotated(const IesProfile& p, double vDeg, double hDeg, double rotationDeg) { return p.CandelaAt(vDeg, hDeg - rotationDeg); }

// ---- Aerial perspective (distance haze, also in clear air) ---------------------------------------------------------------------
// The radiance of a surface seen through `distance` metres of air of extinction `sigma` (1/m): the surface radiance weakened by the transmittance exp(-sigma d) plus the
// colour of the air (the sky colour) in the part that is lost, surface t + air (1 - t). Distance 0 shows the surface, a great distance the air colour. Negative distance
// counts as 0.
inline Rgb3 FoggedRadiance(const Rgb3& surface, const Rgb3& air, double sigma, double distance) {
  const double t = std::exp(-sigma * std::max(distance, 0.0));
  return {surface.r * t + air.r * (1.0 - t), surface.g * t + air.g * (1.0 - t), surface.b * t + air.b * (1.0 - t)};
}
// Clear air has an extinction too, from its meteorological visibility V (the distance at which a black target keeps 2 percent contrast, Koschmieder): sigma = ln(50) / V.
inline double ClearAirExtinction(double visibilityMetres) { return std::log(50.0) / visibilityMetres; }
// The brightness of the halo of fog around the sun direction: looking at an angle theta from the sun through a lit path of `pathLength` metres the radiance is
// sigma_s HG(g, cos theta) E (1 - exp(-sigma_t L)) / sigma_t (single scattering, the sun's own loss in the fog ignored); 0 for a fog that does not scatter.
inline double FogHaloRadiance(const FogMedium& fog, double sunIlluminance, double pathLength, double angleFromSunDeg) {
  if (!(fog.sigmaS > 0.0) || !(fog.sigmaT > 0.0) || !(sunIlluminance > 0.0) || !(pathLength > 0.0)) return 0.0;
  return fog.sigmaS * HenyeyGreenstein(fog.g, std::cos(angleFromSunDeg * kDegToRad)) * sunIlluminance * (1.0 - std::exp(-fog.sigmaT * pathLength)) / fog.sigmaT;
}

}  // namespace dino8::kernel::outscape
