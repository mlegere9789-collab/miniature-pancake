#pragma once

// Outscape part seven (wave 29, lane enscape): software reference passes over small pixel buffers and byte buffers for the renderer-side remainder of Enscape rows that
// the earlier waves pinned one pixel at a time: the decal pass over a position and normal buffer, the model-unit name and the lengths of materials and sound, the
// luminous opening of a photometric file as an area light, a photometric lamp turned by a pose, the haze applied per pixel from a depth buffer, a ray-marched light shaft,
// metering of a rendered frame, a texture read through a rotate and flip, a height texture turned into shading normals, two-sided shading with shadow rays, the depth
// buffer value and the clip planes of a whole scene, the EXR and TGA colour tags, and the complete output path of one frame. Header-only and free of the document model,
// like outscape_calc.h. Colours are scene-linear Rec.709 RGB; lengths are in metres unless a function says otherwise. Nothing here claims what a graphics card produces.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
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
// whose buffers do not match its size, or a point that is not finite, gives colour black and alpha 0.
inline DecalSample SampleDecalImage(const DecalImage& img, double u, double v, DecalFilter filter) {
  DecalSample s;
  const std::size_t n = static_cast<std::size_t>(std::max(img.width, 0)) * static_cast<std::size_t>(std::max(img.height, 0));
  if (img.width < 1 || img.height < 1 || img.colour.size() != n || img.alpha.size() != n || !std::isfinite(u) || !std::isfinite(v)) return s;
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
  std::size_t a = 0, b = text.size();
  while (a < b && (text[a] == ' ' || text[a] == '\t')) ++a;
  while (b > a && (text[b - 1] == ' ' || text[b - 1] == '\t')) --b;
  std::string r = text.substr(a, b - a);
  for (char& c : r)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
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
// 0.09290304 m2). A rectangle needs both sides above 0; an opening with a side that is 0 (a point source) has area 0; a profile that did not parse or has another unit type gives
// NaN.
inline double IesOpeningArea(const IesProfile& p) {
  const OpeningMetres o = IesOpeningMetres(p);
  if (!std::isfinite(o.width) || !std::isfinite(o.length)) return std::numeric_limits<double>::quiet_NaN();
  if (!(o.width > 0.0) || !(o.length > 0.0)) return 0.0;
  return o.width * o.length;
}
// The luminance of the opening seen from the direction (vDeg from the downward axis, hDeg) when it is a flat panel facing down that gives the file's candela: L = I / (A cos v),
// the intensity over the area projected toward the viewer. From v = 90 degrees or more (cosine below 1e-9: edge-on or from behind) it is 0; an opening without area, an
// unparsed profile or a direction that is not finite gives NaN.
inline double IesOpeningLuminance(const IesProfile& p, double vDeg, double hDeg) {
  const double area = IesOpeningArea(p);
  if (!(area > 0.0) || !std::isfinite(vDeg) || !std::isfinite(hDeg)) return std::numeric_limits<double>::quiet_NaN();
  const double c = std::cos(vDeg * kDegToRad);
  if (!(c > 1e-9)) return 0.0;
  return p.CandelaAt(vDeg, hDeg) / (area * c);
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
// and its horizontal angle is atan2(local y, local x) (0 on the axis itself), and the table is read there. A zero or non-finite direction gives 0.
inline double IesCandelaTowardWorld(const IesProfile& p, const LampPose& pose, const Pt3& worldDir) {
  if (!std::isfinite(worldDir.x) || !std::isfinite(worldDir.y) || !std::isfinite(worldDir.z)) return 0.0;
  const Pt3 d = Unit(worldDir);
  if (Norm(d) == 0.0) return 0.0;
  const double lx = Dot(d, pose.axisX), ly = Dot(d, pose.axisY), lz = Dot(d, pose.axisZ);
  const double vDeg = std::acos(std::min(1.0, std::max(-1.0, -lz))) * kRadToDeg;
  const double hDeg = (lx == 0.0 && ly == 0.0) ? 0.0 : std::atan2(ly, lx) * kRadToDeg;
  return p.CandelaAt(vDeg, hDeg);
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
                                 int steps, double density = 1.0) {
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
  if (frame.empty()) return m;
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
  if (w < 1 || h < 1 || !ok(pixelPitch) || !ok(lumens) || !ok(lampHeight)) return out;
  const double intensity = lumens / (4.0 * kPi);
  out.reserve(static_cast<std::size_t>(w) * static_cast<std::size_t>(h));
  for (int y = 0; y < h; ++y)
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
  if (tw < 1 || th < 1 || outW < 1 || outH < 1 || texels.size() != static_cast<std::size_t>(tw) * static_cast<std::size_t>(th)) return out;
  auto index = [&](long long i, int n) -> int {
    if (wrap == TextureWrap::Clamp) return static_cast<int>(std::min<long long>(std::max<long long>(i, 0), n - 1));
    if (wrap == TextureWrap::Repeat) return static_cast<int>(((i % n) + n) % n);
    const long long period = 2LL * n;
    const long long m = ((i % period) + period) % period;
    return static_cast<int>(m < n ? m : period - 1 - m);
  };
  out.reserve(static_cast<std::size_t>(outW) * static_cast<std::size_t>(outH));
  for (int y = 0; y < outH; ++y)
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
  if (w < 1 || h < 1) return out;
  const std::size_t n = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
  std::vector<double> height;
  if (codes.size() == n)
    for (int c : codes) height.push_back(static_cast<double>(std::min(std::max(c, 0), 255)) / 255.0);
  out.reserve(n);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) out.push_back(BumpNormalFromHeightMap(height, w, h, x, y, pitch, pitch, heightScale));
  return out;
}
// The diffuse factor max(0, n . l) at each texel for the light direction `toLight` in tangent space (normalised here; a zero or non-finite direction gives 0 everywhere).
inline std::vector<double> HeightTextureDiffuse(const std::vector<int>& codes, int w, int h, double pitch, double heightScale, const Pt3& toLight) {
  const std::vector<BumpVec> normals = HeightTextureNormals(codes, w, h, pitch, heightScale);
  std::vector<double> out;
  out.reserve(normals.size());
  const bool finite = std::isfinite(toLight.x) && std::isfinite(toLight.y) && std::isfinite(toLight.z);
  const Pt3 l = finite ? Unit(toLight) : Pt3{};
  for (const BumpVec& n : normals) out.push_back(std::max(0.0, n.x * l.x + n.y * l.y + n.z * l.z));
  return out;
}

// ---- Two-sided triangles with a shadow ray ------------------------------------------------------------------------------------
struct SceneTriangle {
  Pt3 a, b, c;
};
// The distance parameter t > 1e-9 where the ray o + t d meets the triangle, from either side (no back-face culling: the sign of the determinant does not matter), by the
// Moller-Trumbore construction. A degenerate triangle or a ray parallel to it does not meet it.
inline bool RayMeetsTriangle(const Pt3& o, const Pt3& d, const SceneTriangle& tri, double* tOut) {
  const Pt3 e1 = tri.b - tri.a, e2 = tri.c - tri.a;
  const Pt3 pv = Cross(d, e2);
  const double det = Dot(e1, pv);
  if (std::fabs(det) < 1e-14) return false;
  const double inv = 1.0 / det;
  const Pt3 tv = o - tri.a;
  const double u = Dot(tv, pv) * inv;
  if (u < 0.0 || u > 1.0) return false;
  const Pt3 qv = Cross(tv, e1);
  const double v = Dot(d, qv) * inv;
  if (v < 0.0 || u + v > 1.0) return false;
  const double t = Dot(e2, qv) * inv;
  if (!(t > 1e-9)) return false;
  *tOut = t;
  return true;
}
struct TwoSidedFrame {
  std::vector<double> depth;     // camera-space distance of the nearest surface, +infinity where nothing is hit
  std::vector<double> radiance;  // albedo / pi x illuminance x diffuse factor, 0 where nothing is hit
};
// A pinhole image (pixel centres as in DepthPassOfPlane) of triangles lit by the sun, every surface shaded from both sides: the nearest hit of the pixel ray (a triangle seen from
// behind is hit as well), the shading normal is TwoSidedNormal of its geometric normal toward the viewer, the diffuse factor is max(0, n . toSun), and with `shadows` a ray
// from the point (moved 1e-6 along the shading normal) toward the sun that meets any triangle takes the light away. A size below 1 or an unusable field of view gives empty buffers.
inline TwoSidedFrame RenderTwoSidedFrame(const std::vector<SceneTriangle>& tris, const CameraPose& cam, double hfov, int w, int h, const Pt3& toSun, double sunIlluminance,
                                         double albedo, bool shadows) {
  TwoSidedFrame f;
  if (w < 1 || h < 1 || !(hfov > 0.0) || !(hfov < 3.14159265358979)) return f;
  const double tx = std::tan(hfov / 2.0), ty = tx * static_cast<double>(h) / static_cast<double>(w);
  const Pt3 sun = Unit(toSun);
  f.depth.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), std::numeric_limits<double>::infinity());
  f.radiance.assign(f.depth.size(), 0.0);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const double nx = 2.0 * (x + 0.5) / w - 1.0, ny = 1.0 - 2.0 * (y + 0.5) / h;
      const Pt3 dir = cam.forward + cam.right * (nx * tx) + cam.up * (ny * ty);
      double best = std::numeric_limits<double>::infinity();
      const SceneTriangle* hit = nullptr;
      for (const SceneTriangle& tri : tris) {
        double t = 0.0;
        if (RayMeetsTriangle(cam.position, dir, tri, &t) && t < best) {
          best = t;
          hit = &tri;
        }
      }
      if (hit == nullptr) continue;
      const std::size_t i = static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x);
      f.depth[i] = best * Dot(dir, cam.forward);
      const Pt3 normal = Unit(Cross(hit->b - hit->a, hit->c - hit->a));
      const Pt3 shading = TwoSidedNormal(normal, Unit(dir) * -1.0);
      double factor = std::max(0.0, Dot(shading, sun));
      if (shadows && factor > 0.0) {
        const Pt3 origin = cam.position + dir * best + shading * 1e-6;
        for (const SceneTriangle& tri : tris) {
          double t = 0.0;
          if (RayMeetsTriangle(origin, sun, tri, &t)) {
            factor = 0.0;
            break;
          }
        }
      }
      f.radiance[i] = albedo / kPi * sunIlluminance * factor;
    }
  return f;
}

// ---- Clip planes of a whole scene and the depth buffer value --------------------------------------------------------------------
struct SceneBox {
  double lo[3] = {0.0, 0.0, 0.0}, hi[3] = {0.0, 0.0, 0.0};
};
// The near and far clip distances for the whole scene: the bounding box of all boxes that are usable (finite, no corner below its opposite corner) goes to ClipPlanesForBox
// (so a box added, moved or deleted in the model moves the planes with it). A scene with no usable box is refused (ok = false).
inline ClipPlanes ClipPlanesForScene(const std::vector<SceneBox>& boxes, const double* p, const double* dir, double minNear = 0.01) {
  double lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
  bool any = false;
  for (const SceneBox& b : boxes) {
    bool usable = true;
    for (int i = 0; i < 3; ++i)
      if (!std::isfinite(b.lo[i]) || !std::isfinite(b.hi[i]) || b.lo[i] > b.hi[i]) usable = false;
    if (!usable) continue;
    for (int i = 0; i < 3; ++i) {
      lo[i] = any ? std::min(lo[i], b.lo[i]) : b.lo[i];
      hi[i] = any ? std::max(hi[i], b.hi[i]) : b.hi[i];
    }
    any = true;
  }
  if (!any) return {};
  return ClipPlanesForBox(p, dir, lo, hi, minNear);
}
// The depth buffer value of a point at distance z along the viewing direction for the planes near and far: f (z - n) / (z (f - n)), which is 0 at the near plane and 1 at the far
// plane and grows with z in between. NaN unless 0 < near < far and z > 0 (z outside the planes leaves 0..1; nothing is clamped here).
inline double DepthBufferValue(double z, double nearDist, double farDist) {
  if (!(nearDist > 0.0) || !(farDist > nearDist) || !(z > 0.0) || !std::isfinite(farDist) || !std::isfinite(z)) return std::numeric_limits<double>::quiet_NaN();
  return farDist * (z - nearDist) / (z * (farDist - nearDist));
}
// The distance a depth buffer value stands for: n f / (f - d (f - n)), the inverse of DepthBufferValue; +infinity where the denominator is not above 0; NaN for planes that are
// not 0 < near < far or a value that is not a number.
inline double DepthBufferDistance(double d, double nearDist, double farDist) {
  if (!(nearDist > 0.0) || !(farDist > nearDist) || !std::isfinite(farDist) || !std::isfinite(d)) return std::numeric_limits<double>::quiet_NaN();
  const double den = farDist - d * (farDist - nearDist);
  return den > 0.0 ? nearDist * farDist / den : std::numeric_limits<double>::infinity();
}

// ---- Colour tags of EXR and TGA files ------------------------------------------------------------------------------------------
namespace detail29 {
inline std::uint32_t ReadLe32(const std::vector<std::uint8_t>& v, std::size_t at) {
  return static_cast<std::uint32_t>(v[at]) | (static_cast<std::uint32_t>(v[at + 1]) << 8) | (static_cast<std::uint32_t>(v[at + 2]) << 16) | (static_cast<std::uint32_t>(v[at + 3]) << 24);
}
inline void PutLe32(std::vector<std::uint8_t>& v, std::size_t at, std::uint32_t x) {
  for (int i = 0; i < 4; ++i) v[at + static_cast<std::size_t>(i)] = static_cast<std::uint8_t>((x >> (8 * i)) & 0xFFu);
}
inline void PutLe16(std::vector<std::uint8_t>& v, std::size_t at, std::uint32_t x) {
  v[at] = static_cast<std::uint8_t>(x & 0xFFu);
  v[at + 1] = static_cast<std::uint8_t>((x >> 8) & 0xFFu);
}
// the 32 bytes of the chromaticities value: red, green, blue and white point as eight little-endian 32-bit floats (the sRGB and Rec.709 primaries and the D65 white point).
inline std::vector<std::uint8_t> SrgbChromaticitiesBytes() {
  static const float values[8] = {0.64f, 0.33f, 0.30f, 0.60f, 0.15f, 0.06f, 0.3127f, 0.3290f};
  std::vector<std::uint8_t> b(32, 0);
  for (std::size_t i = 0; i < 8; ++i) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &values[i], 4);
    PutLe32(b, i * 4, bits);
  }
  return b;
}
}  // namespace detail29
// The sRGB colour tag of an OpenEXR file: the header attribute named "chromaticities" of type "chromaticities" (32 bytes, sRGB primaries, D65 white). An attribute of that name
// is replaced in place (only when it is of that type and 32 bytes long); otherwise the attribute is added after the last one, just before the header's terminating zero byte. The
// rest of the file stays byte for byte. Refused (false, file unchanged): a buffer that does not start with the EXR magic number and version 2, a multi-part file, a header that is
// cut off or has an attribute running past the end, and a chromaticities attribute of the wrong type or size.
inline bool ExrTagSrgbChromaticities(std::vector<std::uint8_t>& exr) {
  static const std::uint8_t magic[4] = {0x76, 0x2F, 0x31, 0x01};
  if (exr.size() < 9 || std::memcmp(exr.data(), magic, 4) != 0 || exr[4] != 2 || (exr[5] & 0x10) != 0) return false;
  std::size_t pos = 8;
  std::size_t valueAt = 0;
  bool found = false;
  while (true) {
    if (pos >= exr.size()) return false;
    if (exr[pos] == 0) break;
    std::size_t nameEnd = pos;
    while (nameEnd < exr.size() && exr[nameEnd] != 0) ++nameEnd;
    if (nameEnd >= exr.size()) return false;
    std::size_t typeEnd = nameEnd + 1;
    while (typeEnd < exr.size() && exr[typeEnd] != 0) ++typeEnd;
    if (typeEnd + 4 >= exr.size()) return false;
    const std::uint32_t size = detail29::ReadLe32(exr, typeEnd + 1);
    const std::size_t value = typeEnd + 5;
    if (size > exr.size() - value) return false;
    const std::string name(reinterpret_cast<const char*>(exr.data()) + pos, nameEnd - pos);
    const std::string type(reinterpret_cast<const char*>(exr.data()) + nameEnd + 1, typeEnd - nameEnd - 1);
    if (name == "chromaticities") {
      if (type != "chromaticities" || size != 32) return false;
      found = true;
      valueAt = value;
    }
    pos = value + size;
  }
  const std::vector<std::uint8_t> bytes = detail29::SrgbChromaticitiesBytes();
  if (found) {
    std::copy(bytes.begin(), bytes.end(), exr.begin() + static_cast<std::ptrdiff_t>(valueAt));
    return true;
  }
  std::vector<std::uint8_t> attr;
  const char* head = "chromaticities";
  attr.insert(attr.end(), head, head + 14);
  attr.push_back(0);
  attr.insert(attr.end(), head, head + 14);
  attr.push_back(0);
  attr.resize(attr.size() + 4);
  detail29::PutLe32(attr, attr.size() - 4, 32);
  attr.insert(attr.end(), bytes.begin(), bytes.end());
  exr.insert(exr.begin() + static_cast<std::ptrdiff_t>(pos), attr.begin(), attr.end());
  return true;
}
// The gamma tag of a TGA file (version 2 extension area): the gamma value field is two 16-bit numbers, numerator and denominator (22 and 10 for 2.2, the nearest plain gamma
// to the sRGB curve). A file whose footer (the last 26 bytes, ending with "TRUEVISION-XFILE.\0") points at an extension area of 495 bytes gets that field set in place; a footer
// without extension area gets a zeroed 495-byte area (size field 495) inserted in front of the footer and the footer's offset set to it; a file without footer gets the area and a new
// footer appended. Refused (false, file unchanged): a buffer shorter than the 18-byte header or with an image type other than 1, 2, 3, 9, 10 or 11, an extension area that is not
// 495 bytes or does not fit before the footer, and a denominator of 0 or a number above 65535 (or a negative one).
inline bool TgaTagGamma(std::vector<std::uint8_t>& tga, int numerator = 22, int denominator = 10) {
  static const char signature[] = "TRUEVISION-XFILE.";  // 17 characters, the terminating zero is the 18th byte
  const int type = tga.size() >= 18 ? tga[2] : -1;
  if (!(type == 1 || type == 2 || type == 3 || type == 9 || type == 10 || type == 11)) return false;
  if (numerator < 0 || numerator > 65535 || denominator < 1 || denominator > 65535) return false;
  const bool footer = tga.size() >= 18 + 26 && std::memcmp(tga.data() + tga.size() - 18, signature, 18) == 0;
  if (footer) {
    const std::size_t foot = tga.size() - 26;
    const std::uint32_t ext = detail29::ReadLe32(tga, foot);
    if (ext != 0) {
      if (ext > foot || foot - ext < 495 || (tga[ext] | (tga[ext + 1] << 8)) != 495) return false;
      detail29::PutLe16(tga, ext + 478, static_cast<std::uint32_t>(numerator));
      detail29::PutLe16(tga, ext + 480, static_cast<std::uint32_t>(denominator));
      return true;
    }
    std::vector<std::uint8_t> area(495, 0);
    detail29::PutLe16(area, 0, 495);
    detail29::PutLe16(area, 478, static_cast<std::uint32_t>(numerator));
    detail29::PutLe16(area, 480, static_cast<std::uint32_t>(denominator));
    tga.insert(tga.begin() + static_cast<std::ptrdiff_t>(foot), area.begin(), area.end());
    detail29::PutLe32(tga, foot + 495, static_cast<std::uint32_t>(foot));
    return true;
  }
  const std::size_t base = tga.size();
  tga.resize(base + 495 + 26, 0);
  detail29::PutLe16(tga, base, 495);
  detail29::PutLe16(tga, base + 478, static_cast<std::uint32_t>(numerator));
  detail29::PutLe16(tga, base + 480, static_cast<std::uint32_t>(denominator));
  detail29::PutLe32(tga, base + 495, static_cast<std::uint32_t>(base));
  std::memcpy(tga.data() + base + 495 + 8, signature, 18);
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
  if (w < 1 || h < 1 || scene.size() != static_cast<std::size_t>(w) * static_cast<std::size_t>(h)) return r;
  const std::vector<Rgb3> lensed = ApplyLensStage(scene, w, h, s.lens, LensStageOps{});
  r.linear.reserve(lensed.size());
  for (const Rgb3& p : lensed) r.linear.push_back(RunGrade(s.grade, p).toneMapped);
  if (imageFile)
    for (const Rgb3& p : r.linear) {
      r.codes.push_back(LinearToSrgb8(p.r));
      r.codes.push_back(LinearToSrgb8(p.g));
      r.codes.push_back(LinearToSrgb8(p.b));
    }
  return r;
}

}  // namespace dino8::kernel::outscape
