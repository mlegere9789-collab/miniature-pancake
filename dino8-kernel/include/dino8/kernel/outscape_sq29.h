#pragma once

// Outscape part seven (wave 29, lane enscape): software reference passes over small pixel buffers and byte buffers for the renderer-side remainder of Enscape rows that
// the earlier waves pinned one pixel at a time: the decal pass over a position and normal buffer, the model-unit name and the lengths of materials and sound, the
// luminous opening of a photometric file as an area light, a photometric lamp turned by a pose, the haze applied per pixel from a depth buffer, a ray-marched light shaft,
// metering of a rendered frame, a texture read through a rotate and flip, a height texture turned into shading normals, two-sided shading with shadow rays, the depth
// buffer value and the clip planes of a whole scene, the EXR and TGA colour tags, and the complete output path of one frame. Header-only and free of the document model,
// like outscape_calc.h. Colours are scene-linear Rec.709 RGB; lengths are in metres unless a function says otherwise. Nothing here claims what a graphics card produces.

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_calc.h"
#include "dino8/kernel/outscape_grade.h"
#include "dino8/kernel/outscape_post.h"
#include "dino8/kernel/outscape_shade.h"
#include "dino8/kernel/outscape_sq21.h"
#include "dino8/kernel/outscape_sq24.h"
#include "dino8/kernel/outscape_sq26_cam.h"
#include "dino8/kernel/outscape_sq26_out.h"

namespace dino8::kernel::outscape {

// ---- Decal pass over a position and normal buffer ---------------------------------------------------------------------------
// One pixel of the geometry buffer the decal pass reads: the world position of the surface point seen there, its unit normal, and whether a surface is seen at all (false
// for the sky and other background pixels).
struct DecalPixel {
  Pt3 position, normal;
  bool covered = true;
};
// A decal image: `width` x `height` texels, row-major, row 0 at the top (v = 0), colour and straight (not premultiplied) alpha per texel.
struct DecalImage {
  int width = 0, height = 0;
  std::vector<Rgb3> colour;
  std::vector<double> alpha;
};
enum class DecalFilter { Nearest, Bilinear };
// opacity: the decal opacity control (see DecalComposite); filter: how the image is read; fadeCos: 0 (or not above 0) switches the fade by the angle between the surface and
// the projection off; a value in (0, 1] makes the decal fully strong where the surface faces the projector within that cosine and fade out linearly to nothing at a
// surface seen edge-on (values above 1 count as 1).
struct DecalPassSettings {
  double opacity = 1.0;
  DecalFilter filter = DecalFilter::Nearest;
  double fadeCos = 0.0;
};
struct DecalSample {
  Rgb3 colour;
  double alpha = 0.0;
};
// The decal image read at (u, v) (0..1, v downwards from the top edge). Nearest takes the texel containing the point (the far edges belong to the last texel); Bilinear mixes
// the four texels around the point, with texel centres at (i + 1/2) / width, and repeats the edge texels beyond the outermost centres, for colour and alpha alike. An image
// whose buffers do not match its size gives colour black and alpha 0.
inline DecalSample SampleDecalImage(const DecalImage& img, double u, double v, DecalFilter filter) {
  DecalSample s;
  if (img.width < 1 || img.height < 1) return s;
  const std::size_t n = static_cast<std::size_t>(img.width) * static_cast<std::size_t>(img.height);
  if (img.colour.size() != n || img.alpha.size() != n) return s;
  auto cx = [&](long long x) { return static_cast<int>(std::min<long long>(std::max<long long>(x, 0), img.width - 1)); };
  auto cy = [&](long long y) { return static_cast<int>(std::min<long long>(std::max<long long>(y, 0), img.height - 1)); };
  auto at = [&](long long x, long long y) { return static_cast<std::size_t>(cy(y)) * static_cast<std::size_t>(img.width) + static_cast<std::size_t>(cx(x)); };
  if (filter == DecalFilter::Nearest) {
    const std::size_t i = at(static_cast<long long>(std::floor(u * img.width)), static_cast<long long>(std::floor(v * img.height)));
    s.colour = img.colour[i];
    s.alpha = img.alpha[i];
    return s;
  }
  const double fx = u * img.width - 0.5, fy = v * img.height - 0.5;
  const double ix = std::floor(fx), iy = std::floor(fy);
  const double ax = fx - ix, ay = fy - iy;
  const long long x0 = static_cast<long long>(ix), y0 = static_cast<long long>(iy);
  const std::size_t i00 = at(x0, y0), i10 = at(x0 + 1, y0), i01 = at(x0, y0 + 1), i11 = at(x0 + 1, y0 + 1);
  const double w00 = (1 - ax) * (1 - ay), w10 = ax * (1 - ay), w01 = (1 - ax) * ay, w11 = ax * ay;
  s.colour.r = img.colour[i00].r * w00 + img.colour[i10].r * w10 + img.colour[i01].r * w01 + img.colour[i11].r * w11;
  s.colour.g = img.colour[i00].g * w00 + img.colour[i10].g * w10 + img.colour[i01].g * w01 + img.colour[i11].g * w11;
  s.colour.b = img.colour[i00].b * w00 + img.colour[i10].b * w10 + img.colour[i01].b * w01 + img.colour[i11].b * w11;
  s.alpha = img.alpha[i00] * w00 + img.alpha[i10] * w10 + img.alpha[i01] * w01 + img.alpha[i11] * w11;
  return s;
}
// The weight a surface orientation gives the decal: with the fade off 1; otherwise the cosine between the surface normal and the direction back toward the projector,
// divided by fadeCos (limited to 1) and limited to 0..1, so a surface turned away from the projector or a normal that is not a number gets 0.
inline double DecalGrazingFade(const Pt3& normal, const Pt3& projectionDir, double fadeCos) {
  if (!(fadeCos > 0.0)) return 1.0;
  const double c = -Dot(normal, projectionDir);
  return Clamp01OrZero(c / std::min(fadeCos, 1.0));
}
// The decal drawn over a rendered image: for every covered pixel whose surface point lies inside the decal box the decal image is read at the projected coordinates, its
// alpha is multiplied by the grazing fade, and the result is laid over the surface colour with DecalComposite and the opacity control. Every other pixel (background, outside
// the box) keeps its colour bit for bit; buffers of different lengths give the input unchanged.
inline std::vector<Rgb3> DecalPass(const std::vector<Rgb3>& surface, const std::vector<DecalPixel>& buffer, const DecalFrame& frame, const DecalImage& img,
                                   const DecalPassSettings& s) {
  std::vector<Rgb3> out = surface;
  if (buffer.size() != surface.size()) return out;
  for (std::size_t i = 0; i < surface.size(); ++i) {
    if (!buffer[i].covered) continue;
    const DecalUv uv = DecalProject(frame, buffer[i].position);
    if (!uv.inside) continue;
    const DecalSample t = SampleDecalImage(img, uv.u, uv.v, s.filter);
    const double fade = DecalGrazingFade(buffer[i].normal, frame.dir, s.fadeCos);
    out[i] = DecalComposite(surface[i], t.colour, t.alpha * fade, s.opacity);
  }
  return out;
}
// The size of a decal in metres from the size the user typed in a host length unit (a size not above 0 counts as not given, see DecalSizeFromImage): the proportions of the
// image are kept in the typed unit, and a decal given no size is 1 unit of the typed unit wide.
inline DecalSize DecalSizeFromTypedLengths(int imageWidthPx, int imageHeightPx, double typedWidth, double typedHeight, ModelUnit unit) {
  const DecalSize s = DecalSizeFromImage(imageWidthPx, imageHeightPx, typedWidth, typedHeight);
  return {LengthToMetres(s.width, unit), LengthToMetres(s.height, unit)};
}

// ---- Host unit names and the lengths of materials and sound ----------------------------------------------------------------
namespace detail29 {
inline std::string LowerTrimmed(const std::string& text) {
  const std::size_t first = text.find_first_not_of(" \t"), last = text.find_last_not_of(" \t");
  std::string r = first == std::string::npos ? std::string() : text.substr(first, last - first + 1);
  for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return r;
}
}  // namespace detail29
// The model unit a host names in text: the abbreviation or the singular or plural name in either spelling (mm, millimetre, millimeters; cm; m; km; in, inch, inches; ft, foot,
// feet; yd, yard, yards; mi, mile, miles), upper or lower case, spaces and tabs around it ignored. Any other text is refused (false, *out untouched).
inline bool ParseModelUnitName(const std::string& text, ModelUnit* out) {
  struct Entry {
    const char* name;
    ModelUnit unit;
  };
  static const Entry table[] = {
      {"mm", ModelUnit::Millimetre},     {"millimetre", ModelUnit::Millimetre}, {"millimetres", ModelUnit::Millimetre}, {"millimeter", ModelUnit::Millimetre},
      {"millimeters", ModelUnit::Millimetre}, {"cm", ModelUnit::Centimetre},    {"centimetre", ModelUnit::Centimetre},  {"centimetres", ModelUnit::Centimetre},
      {"centimeter", ModelUnit::Centimetre}, {"centimeters", ModelUnit::Centimetre}, {"m", ModelUnit::Metre},          {"metre", ModelUnit::Metre},
      {"metres", ModelUnit::Metre},      {"meter", ModelUnit::Metre},           {"meters", ModelUnit::Metre},          {"km", ModelUnit::Kilometre},
      {"kilometre", ModelUnit::Kilometre}, {"kilometres", ModelUnit::Kilometre}, {"kilometer", ModelUnit::Kilometre}, {"kilometers", ModelUnit::Kilometre},
      {"in", ModelUnit::Inch},           {"inch", ModelUnit::Inch},             {"inches", ModelUnit::Inch},           {"ft", ModelUnit::Foot},
      {"foot", ModelUnit::Foot},         {"feet", ModelUnit::Foot},             {"yd", ModelUnit::Yard},               {"yard", ModelUnit::Yard},
      {"yards", ModelUnit::Yard},        {"mi", ModelUnit::Mile},               {"mile", ModelUnit::Mile},             {"miles", ModelUnit::Mile}};
  const std::string t = detail29::LowerTrimmed(text);
  for (const Entry& e : table)
    if (t == e.name) {
      *out = e.unit;
      return true;
    }
  return false;
}
// The lengths of a host material: the real-world size of one texture tile, the texture offset, the bevel radius and the relief height are lengths in model units; the
// rotation angle is not and passes unchanged.
struct HostMaterialLengths {
  double tileWidth = 0.0, tileHeight = 0.0, offsetU = 0.0, offsetV = 0.0, bevelRadius = 0.0, reliefHeight = 0.0, rotationDeg = 0.0;
};
// A sound source: its position and the distances where its level starts to fall and where it is gone are lengths; the level in decibels is not and passes unchanged.
struct HostSoundSource {
  Pt3 position;
  double nearDistance = 0.0, farDistance = 0.0, levelDb = 0.0;
};
inline HostMaterialLengths HostToMetres(const HostMaterialLengths& m, ModelUnit u) {
  return {LengthToMetres(m.tileWidth, u),   LengthToMetres(m.tileHeight, u),  LengthToMetres(m.offsetU, u), LengthToMetres(m.offsetV, u),
          LengthToMetres(m.bevelRadius, u), LengthToMetres(m.reliefHeight, u), m.rotationDeg};
}
inline HostSoundSource HostToMetres(const HostSoundSource& s, ModelUnit u) {
  return {PointToMetres(s.position, u), LengthToMetres(s.nearDistance, u), LengthToMetres(s.farDistance, u), s.levelDb};
}

// ---- Photometric opening as an area light, and a lamp turned by a pose ----------------------------------------------------
// The area of the luminous opening of a photometric file in square metres: width x length after the unit conversion of IesOpeningMetres (a foot is 0.3048 m, so a square foot is
// 0.09290304 m2). A side that is not above 0 counts as 0, so a point source (or a negative side) has area 0; a profile that did not parse or has another unit type gives NaN.
inline double IesOpeningArea(const IesProfile& p) {
  const OpeningMetres o = IesOpeningMetres(p);
  return std::max(o.width, 0.0) * std::max(o.length, 0.0);
}
// The luminance of the opening seen from the direction (vDeg from the downward axis, hDeg) when it is a flat panel facing down that gives the file's candela: L = I / (A cos v),
// the intensity over the area projected toward the viewer. From v = 90 degrees up (edge-on or from behind) it is 0; an opening without area, an unparsed profile or a direction
// that is not finite gives NaN.
inline double IesOpeningLuminance(const IesProfile& p, double vDeg, double hDeg) {
  const double area = IesOpeningArea(p);
  if (!(area > 0.0) || !std::isfinite(vDeg) || !std::isfinite(hDeg)) return std::numeric_limits<double>::quiet_NaN();
  return vDeg >= 90.0 ? 0.0 : p.CandelaAt(vDeg, hDeg) / (area * std::cos(vDeg * kDegToRad));
}
// The orientation of a lamp in the world: the world directions of its three local axes (an orthonormal right-handed triple). The photometric nadir of the lamp (vertical
// angle 0) is along -axisZ and its horizontal angle 0 along axisX, growing toward axisY.
struct LampPose {
  Pt3 axisX{1, 0, 0}, axisY{0, 1, 0}, axisZ{0, 0, 1};
};
// The pose of a lamp turned by the rotation Rz(yaw) Ry(pitch) Rx(roll) (degrees; not finite counts as 0, quarter turns are exact): the columns of the matrix are the world
// directions of the local axes.
inline LampPose LampPoseFromYawPitchRoll(double yawDeg, double pitchDeg, double rollDeg) {
  double cz, sz, cy, sy, cx, sx;
  detail24::CosSinDeg(yawDeg, &cz, &sz);
  detail24::CosSinDeg(pitchDeg, &cy, &sy);
  detail24::CosSinDeg(rollDeg, &cx, &sx);
  LampPose p;
  p.axisX = {cy * cz, cy * sz, -sy};
  p.axisY = {sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy};
  p.axisZ = {cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy};
  return p;
}
// The candela a lamp of this pose sends toward a world direction: the direction is taken into the lamp's own frame, its vertical angle is the angle from the lamp's nadir
// (atan2 of the horizontal part over -z) and its horizontal angle is atan2(local y, local x), and the table is read there. A zero or non-finite direction gives 0.
inline double IesCandelaTowardWorld(const IesProfile& p, const LampPose& pose, const Pt3& worldDir) {
  const Pt3 d = Unit(worldDir);
  const double lx = Dot(d, pose.axisX), ly = Dot(d, pose.axisY), lz = Dot(d, pose.axisZ);
  const double vDeg = std::atan2(std::sqrt(lx * lx + ly * ly), -lz) * kRadToDeg;
  return Norm(d) > 0.0 ? p.CandelaAt(vDeg, std::atan2(ly, lx) * kRadToDeg) : 0.0;
}

// ---- Distance haze per pixel -----------------------------------------------------------------------------------------------
// The clear-air haze controls: on or off, the meteorological visibility in metres (0 or less = no haze), a density multiplier of the extinction (1 = as the visibility says;
// not above 0 = no haze) and the colour of the air the distant surfaces move toward.
struct HazeSettings {
  bool enabled = true;
  double visibilityMetres = 0.0, density = 1.0;
  Rgb3 air;
};
// The haze applied to a rendered image from its depth buffer (camera-space distance per pixel, row-major like the image): a pixel with a finite depth d becomes
// surface t + air (1 - t) with t = exp(-sigma d) and sigma = ln(50) / visibility x density (FoggedRadiance); a pixel without a finite depth (background, +infinity or not a
// number) keeps its colour. Haze that is switched off, a visibility or density that is not a positive finite number, or a depth buffer of another length leaves the image
// as it is.
inline std::vector<Rgb3> ApplyDepthHaze(const std::vector<Rgb3>& image, const std::vector<double>& depth, const HazeSettings& s) {
  std::vector<Rgb3> out = image;
  if (!s.enabled || depth.size() != image.size()) return out;
  if (!(s.visibilityMetres > 0.0) || !std::isfinite(s.visibilityMetres) || !(s.density > 0.0) || !std::isfinite(s.density)) return out;
  const double sigma = ClearAirExtinction(s.visibilityMetres) * s.density;
  for (std::size_t i = 0; i < image.size(); ++i) {
    if (!std::isfinite(depth[i])) continue;
    out[i] = FoggedRadiance(image[i], s.air, sigma, depth[i]);
  }
  return out;
}

// ---- Ray-marched light shaft ------------------------------------------------------------------------------------------------
// The in-scattered radiance along a camera ray of the fog lit through a slit, found the way a renderer does it: the ray is cut into `steps` equal pieces, each piece is tested at
// its midpoint for sun light through the slit (LitThroughSlit), and the lit pieces add exp(-sigma_t t) dt (the loss along the camera ray); the sum is multiplied by
// sigma_s x phase x E. `density` multiplies both coefficients (1 = as given). As the steps grow it approaches ShaftRadiance. Fewer than 1 step, a ray length, scattering,
// extinction, illuminance or density that is not above 0 (or not finite for the density) gives 0.
inline double MarchShaftRadiance(const FogMedium& fog, const SlitWall& wall, const Pt3& toSun, double sunIlluminance, const Pt3& rayOrigin, const Pt3& rayDir, double length,
                                 int steps, double density) {
  if (steps < 1 || !(length > 0.0) || !(fog.sigmaS > 0.0) || !(fog.sigmaT > 0.0) || !(sunIlluminance > 0.0) || !(density > 0.0) || !std::isfinite(density)) return 0.0;
  const double sigmaT = fog.sigmaT * density, sigmaS = fog.sigmaS * density, dt = length / steps;
  double sum = 0.0;
  for (int k = 0; k < steps; ++k) {
    const double t = (k + 0.5) * dt;
    if (LitThroughSlit(wall, toSun, rayOrigin + rayDir * t)) sum += std::exp(-sigmaT * t) * dt;
  }
  return sigmaS * HenyeyGreenstein(fog.g, Dot(toSun, rayDir)) * sunIlluminance * sum;
}

// ---- Metering a rendered frame -------------------------------------------------------------------------------------------------
// The Rec.709 luminance of a scene-linear colour: 0.2126 R + 0.7152 G + 0.0722 B.
inline double Rec709Luminance(const Rgb3& c) { return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b; }
struct MeteredFrame {
  double logAverage = 0.0, scale = 1.0;
  std::vector<Rgb3> exposed;
};
// A frame metered and scaled: the log-average of the pixel luminances (LogAverageLuminance, offset 1e-4), the key over it as the scale (AutoExposureScale; 1 when the log average is
// not positive), and every pixel multiplied by that scale. A frame without pixels keeps scale 1 and log average 0.
inline MeteredFrame AutoExposeFrame(const std::vector<Rgb3>& frame, double key = 0.18) {
  MeteredFrame m;
  m.exposed = frame;
  std::vector<double> lum;
  lum.reserve(frame.size());
  for (const Rgb3& p : frame) lum.push_back(Rec709Luminance(p));
  m.logAverage = LogAverageLuminance(lum);
  m.scale = AutoExposureScale(m.logAverage, key);
  for (Rgb3& p : m.exposed) p = {p.r * m.scale, p.g * m.scale, p.b * m.scale};
  return m;
}
// A frame of a floor seen from straight above, lit by one isotropic lamp of `lumens` hanging `lampHeight` metres over the middle of the frame: the pixel (x, y) shows the
// floor point ((x + 1/2 - w/2) pitch, (y + 1/2 - h/2) pitch), whose illuminance is E = I H / d^3 with I = lumens / (4 pi) and d the distance to the lamp, and whose
// luminance is albedo E / pi (grey). Empty for a size below 1 or a pitch, height or lumens that is not a positive finite number.
inline std::vector<Rgb3> LampLitFloorFrame(int w, int h, double pixelPitch, double lumens, double lampHeight, double albedo) {
  std::vector<Rgb3> out;
  auto ok = [](double v) { return v > 0.0 && std::isfinite(v); };
  const bool usable = ok(pixelPitch) && ok(lumens) && ok(lampHeight);
  const double intensity = lumens / (4.0 * kPi);
  for (int y = 0; usable && y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const double px = (x + 0.5 - w / 2.0) * pixelPitch, py = (y + 0.5 - h / 2.0) * pixelPitch;
      const double d = std::sqrt(px * px + py * py + lampHeight * lampHeight);
      const double lum = albedo * (intensity * lampHeight / (d * d * d)) / kPi;
      out.push_back({lum, lum, lum});
    }
  return out;
}

// ---- A texture read through a rotate and flip -----------------------------------------------------------------------------------
enum class TextureFilter { Nearest, Bilinear };
// A quad drawn with a texture (one channel, row-major, row 0 at the top) as a renderer samples it: the output pixel (x, y) of an outW x outH image shows the surface point
// ((x + 1/2) / outW, 1 - (y + 1/2) / outH) (u to the right, v up), the image point there is InverseTransformTexCoord of the flip and rotation, and the texture is read at
// (u, 1 - v) in image coordinates (v down) with the wrap mode: Nearest takes the texel containing the point, Bilinear mixes the four around it. Empty for a texture of the
// wrong size or an output below 1 x 1.
inline std::vector<double> RenderTextureOnQuad(const std::vector<double>& texels, int tw, int th, int outW, int outH, const TexTransform& t, TextureWrap wrap, TextureFilter filter) {
  std::vector<double> out;
  const bool usable = tw >= 1 && th >= 1 && texels.size() == static_cast<std::size_t>(tw) * static_cast<std::size_t>(th);
  auto index = [&](long long i, int n) -> int {
    if (wrap == TextureWrap::Clamp) return static_cast<int>(std::min<long long>(std::max<long long>(i, 0), n - 1));
    if (wrap == TextureWrap::Repeat) return static_cast<int>(((i % n) + n) % n);
    const long long period = 2LL * n;
    const long long m = ((i % period) + period) % period;
    return static_cast<int>(m < n ? m : period - 1 - m);
  };
  for (int y = 0; usable && y < outH; ++y)
    for (int x = 0; x < outW; ++x) {
      const TexCoord q = InverseTransformTexCoord({(x + 0.5) / outW, 1.0 - (y + 0.5) / outH}, t);
      const double ui = q.u, vi = 1.0 - q.v;
      if (filter == TextureFilter::Bilinear) {
        out.push_back(SampleTextureBilinear(texels, tw, th, ui, vi, wrap));
      } else {
        const int ix = index(static_cast<long long>(std::floor(ui * tw)), tw), iy = index(static_cast<long long>(std::floor(vi * th)), th);
        out.push_back(texels[static_cast<std::size_t>(iy) * static_cast<std::size_t>(tw) + static_cast<std::size_t>(ix)]);
      }
    }
  return out;
}

// ---- A height texture as shading normals --------------------------------------------------------------------------------------
// The tangent-space normals of an 8-bit height texture: a code c (limited to 0..255) is the height c / 255 of the full height, `heightScale` is the height of code 255 in the
// unit of `pitch` (the length of one texel), and each normal is BumpNormalFromHeightMap of the heights (central differences, one sided at an edge). A texture of the wrong size,
// a pitch that is not positive and finite or a scale that is not finite gives flat normals; a size below 1 gives none.
inline std::vector<BumpVec> HeightTextureNormals(const std::vector<int>& codes, int w, int h, double pitch, double heightScale) {
  std::vector<BumpVec> out;
  std::vector<double> height;
  if (codes.size() == static_cast<std::size_t>(w) * static_cast<std::size_t>(h))
    for (int c : codes) height.push_back(static_cast<double>(std::min(std::max(c, 0), 255)) / 255.0);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) out.push_back(BumpNormalFromHeightMap(height, w, h, x, y, pitch, pitch, heightScale));
  return out;
}
// The diffuse factor max(0, n . l) at each texel for the light direction `toLight` in tangent space (normalised here; a zero or non-finite direction gives 0 everywhere).
inline std::vector<double> HeightTextureDiffuse(const std::vector<int>& codes, int w, int h, double pitch, double heightScale, const Pt3& toLight) {
  std::vector<double> out;
  const Pt3 l = Unit(toLight);
  for (const BumpVec& n : HeightTextureNormals(codes, w, h, pitch, heightScale)) out.push_back(std::max(0.0, n.x * l.x + n.y * l.y + n.z * l.z));
  return out;
}

// ---- Two-sided triangles with a shadow ray ------------------------------------------------------------------------------------
struct SceneTriangle {
  Pt3 a, b, c;
};
// The distance parameter t > 1e-9 where the ray o + t d meets the closed triangle (the test u > 1 is left to u + v > 1 below, since v is not negative then), from either side (no back-face culling: the sign of the determinant does not matter), by the
// Moller-Trumbore construction; +infinity when it does not (also for a degenerate triangle or a ray parallel to it, where the division gives no number above 1e-9).
inline double RayTriangleDistance(const Pt3& o, const Pt3& d, const SceneTriangle& tri) {
  const double miss = std::numeric_limits<double>::infinity();
  const Pt3 e1 = tri.b - tri.a, e2 = tri.c - tri.a;
  const Pt3 pv = Cross(d, e2);
  const double inv = 1.0 / Dot(e1, pv);
  const Pt3 tv = o - tri.a;
  const double u = Dot(tv, pv) * inv;
  if (u < 0.0) return miss;
  const Pt3 qv = Cross(tv, e1);
  const double v = Dot(d, qv) * inv;
  if (v < 0.0 || u + v > 1.0) return miss;
  const double t = Dot(e2, qv) * inv;
  return t > 1e-9 ? t : miss;
}
struct TwoSidedFrame {
  std::vector<double> depth;     // camera-space distance of the nearest surface, +infinity where nothing is hit
  std::vector<double> radiance;  // albedo / pi x illuminance x diffuse factor, 0 where nothing is hit
};
// A pinhole image (pixel centres as in DepthPassOfPlane) of triangles lit by the sun, every surface shaded from both sides: the nearest hit of the pixel ray (a triangle seen from
// behind is hit as well), the shading normal is TwoSidedNormal of its geometric normal toward the viewer, the diffuse factor is max(0, n . toSun), and with `shadows` a ray
// from the hit point toward the sun that meets any triangle takes the light away; pixels that hit nothing have depth +infinity and radiance 0. A size below 1 or a field of view
// that is not above 0 and below pi gives empty buffers.
inline TwoSidedFrame RenderTwoSidedFrame(const std::vector<SceneTriangle>& tris, const CameraPose& cam, double hfov, int w, int h, const Pt3& toSun, double sunIlluminance,
                                         double albedo, bool shadows) {
  TwoSidedFrame f;
  const bool usable = hfov > 0.0 && hfov < 3.14159265358979;
  const double tx = std::tan(hfov / 2.0), ty = tx * static_cast<double>(h) / static_cast<double>(w);
  const Pt3 sun = Unit(toSun);
  for (int y = 0; usable && y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const double nx = 2.0 * (x + 0.5) / w - 1.0, ny = 1.0 - 2.0 * (y + 0.5) / h;
      const Pt3 dir = cam.forward + cam.right * (nx * tx) + cam.up * (ny * ty);
      double best = std::numeric_limits<double>::infinity();
      const SceneTriangle* hit = nullptr;
      for (const SceneTriangle& tri : tris) {
        const double t = RayTriangleDistance(cam.position, dir, tri);
        if (t < best) {
          best = t;
          hit = &tri;
        }
      }
      if (hit == nullptr) {
        f.depth.push_back(best);
        f.radiance.push_back(0.0);
        continue;
      }
      const Pt3 point = cam.position + dir * best;
      const Pt3 shading = TwoSidedNormal(Unit(Cross(hit->b - hit->a, hit->c - hit->a)), Pt3{} - dir);
      const bool blocked = shadows && std::any_of(tris.begin(), tris.end(), [&](const SceneTriangle& tri) { return std::isfinite(RayTriangleDistance(point, sun, tri)); });
      f.depth.push_back(CameraSpaceDepth(cam, point));
      f.radiance.push_back(blocked ? 0.0 : albedo / kPi * sunIlluminance * std::max(0.0, Dot(shading, sun)));
    }
  return f;
}

// ---- Clip planes of a whole scene and the depth buffer value --------------------------------------------------------------------
struct SceneBox {
  std::array<double, 3> lo{{0.0, 0.0, 0.0}}, hi{{0.0, 0.0, 0.0}};
};
// The near and far clip distances for the whole scene: the bounding box of all boxes that are usable (finite, no corner below its opposite corner) goes to ClipPlanesForBox
// (so a box added, moved or deleted in the model moves the planes with it). A scene with no usable box leaves the corners at +infinity and -infinity, so ClipPlanesForBox refuses it (ok = false). `minNear` as in ClipPlanesForBox.
inline ClipPlanes ClipPlanesForScene(const std::vector<SceneBox>& boxes, const double* p, const double* dir, double minNear = 0.01) {
  const double inf = std::numeric_limits<double>::infinity();
  std::array<double, 3> lo{{inf, inf, inf}}, hi{{-inf, -inf, -inf}};
  for (const SceneBox& b : boxes) {
    bool usable = true;
    for (std::size_t i = 0; i < 3; ++i)
      if (!std::isfinite(b.lo.at(i)) || !std::isfinite(b.hi.at(i)) || b.lo.at(i) > b.hi.at(i)) usable = false;
    if (!usable) continue;
    for (std::size_t i = 0; i < 3; ++i) {
      lo.at(i) = std::min(lo.at(i), b.lo.at(i));
      hi.at(i) = std::max(hi.at(i), b.hi.at(i));
    }
  }
  return ClipPlanesForBox(p, dir, lo.data(), hi.data(), minNear);
}
// The depth buffer value of a point at distance z along the viewing direction for the planes near and far: f (z - n) / (z (f - n)), which is 0 at the near plane and 1 at the far
// plane and grows with z in between. NaN unless 0 < n < f < infinity and z > 0 (an infinite z gives NaN too; z outside the planes leaves 0..1, nothing is clamped here).
inline double DepthBufferValue(double z, double nearDist, double farDist) {
  if (!(nearDist > 0.0) || !(farDist > nearDist) || !(z > 0.0)) return std::numeric_limits<double>::quiet_NaN();
  return farDist * (z - nearDist) / (z * (farDist - nearDist));
}
// The distance a depth buffer value stands for: n f / (f - d (f - n)), the inverse of DepthBufferValue; +infinity where the denominator is not above 0; NaN for planes that are
// not 0 < near < far < infinity or a value that is not finite.
inline double DepthBufferDistance(double d, double nearDist, double farDist) {
  if (!(nearDist > 0.0) || !(farDist > nearDist) || !std::isfinite(farDist) || !std::isfinite(d)) return std::numeric_limits<double>::quiet_NaN();
  const double den = farDist - d * (farDist - nearDist);
  return den > 0.0 ? nearDist * farDist / den : std::numeric_limits<double>::infinity();
}

// ---- Colour tags of EXR and TGA files ------------------------------------------------------------------------------------------
// The bytes of 32-bit and 16-bit fields are copied as they lie in memory: every target Dino 8 builds for (x64 and ARM on Windows, macOS and Linux) is little-endian, as the EXR and
// TGA files are.
namespace detail29 {
inline std::uint32_t ReadLe32(const std::vector<std::uint8_t>& v, std::size_t at) {
  if (v.size() < at + 4) throw std::out_of_range("four bytes past the end");
  std::uint32_t x;
  std::memcpy(&x, v.data() + at, 4);
  return x;
}
inline void PutLe32(std::vector<std::uint8_t>& v, std::size_t at, std::uint32_t x) { std::memcpy(v.data() + at, &x, 4); }
inline void PutLe16(std::vector<std::uint8_t>& v, std::size_t at, std::uint16_t x) { std::memcpy(v.data() + at, &x, 2); }
}  // namespace detail29
// The sRGB colour tag of an OpenEXR file: the header attribute named "chromaticities" of type "chromaticities" (32 bytes: the red, green, blue and white point of sRGB and
// Rec.709 as eight 32-bit floats: 0.64, 0.33, 0.30, 0.60, 0.15, 0.06, 0.3127, 0.3290). An attribute of that name is replaced in place (only when it is of that type and 32 bytes
// long); otherwise the attribute is added after the last one, just before the header's terminating zero byte. The rest of the file stays byte for byte. Refused (false, file
// unchanged): a buffer that does not start with the EXR magic number and version 2, a multi-part file, a header that is cut off or has an attribute running past the end, and a
// chromaticities attribute of the wrong type or size.
inline bool ExrTagSrgbChromaticities(std::vector<std::uint8_t>& exr) {
  static const std::uint8_t head[5] = {0x76, 0x2F, 0x31, 0x01, 0x02};
  static const float values[8] = {0.64f, 0.33f, 0.30f, 0.60f, 0.15f, 0.06f, 0.3127f, 0.3290f};
  std::vector<std::uint8_t> bytes(sizeof values);
  std::memcpy(bytes.data(), values, sizeof values);
  try {
    for (std::size_t i = 0; i < sizeof head; ++i)
      if (exr.at(i) != head[i]) return false;
    if ((exr.at(5) & 0x10) != 0) return false;
    std::size_t pos = 8;
    std::optional<std::size_t> valueAt;
    while (exr.at(pos) != 0) {
      const auto nameEnd = std::find(exr.begin() + static_cast<std::ptrdiff_t>(pos), exr.end(), 0);
      if (nameEnd == exr.end()) return false;
      const auto typeEnd = std::find(nameEnd + 1, exr.end(), 0);
      if (typeEnd == exr.end()) return false;
      const std::size_t sizeAt = static_cast<std::size_t>(typeEnd - exr.begin()) + 1;
      const std::uint32_t size = detail29::ReadLe32(exr, sizeAt);
      const std::size_t value = sizeAt + 4;
      if (std::string(exr.begin() + static_cast<std::ptrdiff_t>(pos), nameEnd) == "chromaticities") {
        if (std::string(nameEnd + 1, typeEnd) != "chromaticities" || size != bytes.size()) return false;
        valueAt = value;
      }
      pos = value + size;
    }
    if (valueAt) {
      std::copy(bytes.begin(), bytes.end(), exr.begin() + static_cast<std::ptrdiff_t>(*valueAt));
      return true;
    }
    static const char name[] = "chromaticities";  // the name and the type, each with its terminating zero
    std::vector<std::uint8_t> attr(name, name + sizeof name);
    attr.insert(attr.end(), name, name + sizeof name);
    attr.resize(attr.size() + 4);
    detail29::PutLe32(attr, attr.size() - 4, static_cast<std::uint32_t>(bytes.size()));
    attr.insert(attr.end(), bytes.begin(), bytes.end());
    exr.insert(exr.begin() + static_cast<std::ptrdiff_t>(pos), attr.begin(), attr.end());
    return true;
  } catch (const std::out_of_range&) {
    return false;
  }
}
// The gamma tag of a TGA file (version 2 extension area): the gamma value field is two 16-bit numbers, numerator and denominator (22 and 10 for 2.2, the nearest plain gamma
// to the sRGB curve). A file whose footer (the last 26 bytes: extension offset, developer directory offset and "TRUEVISION-XFILE.\0") points at an extension area of 495 bytes gets that
// field (offset 478 of the area) set in place; a footer without extension area gets a zeroed 495-byte area (size field 495) inserted in front of the footer and the footer's offset
// set to it; a file without footer gets the area and a new footer appended. Refused (false, file unchanged): a buffer shorter than the 18-byte header or with an image type other
// than 1, 2, 3, 9, 10 or 11, an extension area that is not 495 bytes or does not fit before the footer, and a denominator of 0 or a number above 65535 (or a negative one).
inline bool TgaTagGamma(std::vector<std::uint8_t>& tga, int numerator = 22, int denominator = 10) {
  static const std::string signature("TRUEVISION-XFILE.\0", 18);
  const std::size_t headerSize = 18, footerSize = 26, areaSize = 495, gammaAt = 478;
  if (tga.size() < headerSize || !(tga[2] == 1 || tga[2] == 2 || tga[2] == 3 || tga[2] == 9 || tga[2] == 10 || tga[2] == 11)) return false;
  if (numerator < 0 || numerator > 65535 || denominator < 1 || denominator > 65535) return false;
  const bool footer = tga.size() >= headerSize + footerSize && std::equal(signature.begin(), signature.end(), tga.end() - static_cast<std::ptrdiff_t>(signature.size()));
  std::vector<std::uint8_t> area(areaSize, 0);
  detail29::PutLe16(area, 0, static_cast<std::uint16_t>(areaSize));
  detail29::PutLe16(area, gammaAt, static_cast<std::uint16_t>(numerator));
  detail29::PutLe16(area, gammaAt + 2, static_cast<std::uint16_t>(denominator));
  if (!footer) {
    const std::size_t base = tga.size();
    tga.insert(tga.end(), area.begin(), area.end());
    tga.resize(tga.size() + footerSize, 0);
    detail29::PutLe32(tga, base + areaSize, static_cast<std::uint32_t>(base));
    std::copy(signature.begin(), signature.end(), tga.end() - static_cast<std::ptrdiff_t>(signature.size()));
    return true;
  }
  const std::size_t foot = tga.size() - footerSize;
  const std::size_t ext = detail29::ReadLe32(tga, foot);
  if (ext == 0) {
    tga.insert(tga.begin() + static_cast<std::ptrdiff_t>(foot), area.begin(), area.end());
    detail29::PutLe32(tga, foot + areaSize, static_cast<std::uint32_t>(foot));
    return true;
  }
  std::uint16_t size;
  if (ext + areaSize > foot) return false;
  std::memcpy(&size, tga.data() + ext, 2);
  if (size != areaSize) return false;
  std::copy(area.begin() + static_cast<std::ptrdiff_t>(gammaAt), area.begin() + static_cast<std::ptrdiff_t>(gammaAt + 4), tga.begin() + static_cast<std::ptrdiff_t>(ext + gammaAt));
  return true;
}

// ---- The complete output path of one frame ---------------------------------------------------------------------------------------
struct OutputPathSettings {
  GradeSettings grade;
  LensEffects lens;
};
struct OutputPathFrame {
  std::vector<Rgb3> linear;  // display-linear 0..1 after lens stage and grading (what the live window encodes)
  std::vector<int> codes;    // 8-bit sRGB codes, 3 per pixel (R, G, B), only for the image file
};
// One frame through the whole output path in the order the stages run: the lens-effect stage (ApplyLensStage, every effect that is off is skipped), then per pixel the grading
// stack (exposure scale, white balance, saturation, tone curve) and, for an image file, the sRGB encoding to 8-bit codes (LinearToSrgb8). The live window and the file take the same
// linear values; only the file adds codes. A buffer that does not match its size, or a size below 1, gives an empty frame.
inline OutputPathFrame RenderOutputPath(const std::vector<Rgb3>& scene, int w, int h, const OutputPathSettings& s, bool imageFile) {
  OutputPathFrame r;
  const bool usable = w >= 1 && h >= 1 && scene.size() == static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
  const std::vector<Rgb3> lensed = usable ? ApplyLensStage(scene, w, h, s.lens, LensStageOps{}) : std::vector<Rgb3>();
  for (const Rgb3& p : lensed) r.linear.push_back(RunGrade(s.grade, p).toneMapped);
  for (std::size_t i = 0; imageFile && i < r.linear.size(); ++i) {
    r.codes.push_back(LinearToSrgb8(r.linear[i].r));
    r.codes.push_back(LinearToSrgb8(r.linear[i].g));
    r.codes.push_back(LinearToSrgb8(r.linear[i].b));
  }
  return r;
}

}  // namespace dino8::kernel::outscape
