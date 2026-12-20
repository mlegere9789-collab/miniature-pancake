#pragma once

// Outscape frame-level maths: progressive refinement of a still camera, the automatic / manual exposure switch, flat
// material-id colours with selection masks, and the energy balance of a two-pane glazing unit at oblique incidence.
// Header-only and free of the document model, like outscape_calc.h, so the rasteriser, the path tracer and the tests share
// one definition. Colours and luminances are scene-linear; angles are radians.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "dino8/kernel/outscape_calc.h"
#include "dino8/kernel/outscape_grade.h"
#include "dino8/kernel/outscape_shade.h"

namespace dino8::kernel::outscape {

// ---- Progressive refinement ----------------------------------------------------------------------------------------------
// The image shown while the camera is still is the running mean of the frames rendered since it stopped, one new frame
// (a fresh, independent noisy estimate of the same image) per update, until `limit` frames have been averaged; then it is frozen.
// When the camera moves the accumulation restarts from the new frame alone. The running mean is updated incrementally,
// mean_n = mean_{n-1} + (x_n - mean_{n-1}) / n, so the change an update makes is exactly (x_n - mean_{n-1}) / n.
struct ProgressiveImage {
  int limit = 64;           // frames after which refinement stops (a limit below 1 is treated as 1)
  int samples = 0;          // frames averaged so far
  std::vector<double> mean; // the displayed image, one value per pixel channel
};

// Feeds one new rendered frame. `cameraMoved` true restarts the average from this frame. Returns true when the displayed image
// was updated, false when the frame was ignored (the limit was already reached, or the frame size differs from the image after
// a still camera: a size change counts as a restart, so it is never ignored).
inline bool RefineProgressively(ProgressiveImage* img, bool cameraMoved, const std::vector<double>& frame) {
  const int limit = std::max(1, img->limit);
  if (cameraMoved || img->mean.size() != frame.size()) {
    img->mean = frame;
    img->samples = 1;
    return true;
  }
  if (img->samples >= limit) return false;
  ++img->samples;
  const double inv = 1.0 / img->samples;
  for (size_t i = 0; i < frame.size(); ++i) img->mean[i] += (frame[i] - img->mean[i]) * inv;
  return true;
}

// ---- Automatic or manual exposure --------------------------------------------------------------------------------------------
enum class ExposureMode { Automatic, Manual };

// The exposure scale (display-linear per scene-linear cd/m2) for the next frame. Manual: the scale of the fixed `manualEv100`,
// whatever the scene, the previous scale or the time step. Automatic: the scale of the EV100 that the reflected-light meter
// picks for the metered average luminance (limited to [evMin, evMax]), approached from `currentScale` with the time constant
// `tauSeconds` over `dtSeconds` (tau <= 0 jumps to the target).
inline double NextExposureScale(ExposureMode mode, double manualEv100, double meteredAverageLuminance, double currentScale,
                                double dtSeconds, double tauSeconds, double evMin, double evMax) {
  if (mode == ExposureMode::Manual) return ExposureScale(manualEv100);
  const double target = ExposureScale(AutoExposureEv(meteredAverageLuminance, evMin, evMax));
  return AdaptExposureScale(currentScale, target, dtSeconds, tauSeconds);
}

// ---- Flat material-id colours ---------------------------------------------------------------------------------------------------
// Every material id 0 .. 2^24 - 2 gets its own opaque 24-bit colour: code = ((id + 1) * 0x9E3779) mod 2^24, which is a one-to-one
// map of 1 .. 2^24 - 1 onto itself (the multiplier is odd), so no two materials share a colour, black (code 0) is never used and the
// id is recovered exactly from the colour; the odd multiplier near 2^24 / golden ratio spreads consecutive ids far apart in colour.
// Red is the high byte, blue the low byte.
constexpr uint32_t kMaterialIdMultiplier = 0x9E3779u;
constexpr uint32_t kMaterialIdInverse = 0xB382C9u;  // multiplicative inverse of the multiplier modulo 2^24
constexpr uint32_t kMaterialIdLimit = 0xFFFFFFu;    // ids must be below 2^24 - 1
struct IdColour { uint8_t r = 0, g = 0, b = 0; };

inline bool MaterialIdColour(uint32_t id, IdColour* out) {
  if (id >= kMaterialIdLimit) return false;
  const uint32_t code = ((id + 1u) * kMaterialIdMultiplier) & 0xFFFFFFu;
  out->r = static_cast<uint8_t>(code >> 16);
  out->g = static_cast<uint8_t>((code >> 8) & 0xFFu);
  out->b = static_cast<uint8_t>(code & 0xFFu);
  return true;
}
// The material id of a colour; false for black (no material).
inline bool MaterialIdFromColour(const IdColour& c, uint32_t* id) {
  const uint32_t code = (static_cast<uint32_t>(c.r) << 16) | (static_cast<uint32_t>(c.g) << 8) | c.b;
  if (code == 0) return false;
  *id = ((code * kMaterialIdInverse) & 0xFFFFFFu) - 1u;
  return true;
}
// Selection mask of one material in a flat-colour image (top-down rows, 3 bytes per pixel): 255 where the pixel has the material's
// colour, 0 elsewhere. Empty for an image whose size is not width * height * 3 or an id that has no colour.
inline std::vector<uint8_t> MaterialIdMask(const std::vector<uint8_t>& rgb, int width, int height, uint32_t id) {
  IdColour want;
  if (width <= 0 || height <= 0 || rgb.size() != static_cast<size_t>(width) * static_cast<size_t>(height) * 3 || !MaterialIdColour(id, &want)) return {};
  std::vector<uint8_t> mask(static_cast<size_t>(width) * static_cast<size_t>(height), 0);
  for (size_t p = 0; p < mask.size(); ++p)
    if (rgb[3 * p] == want.r && rgb[3 * p + 1] == want.g && rgb[3 * p + 2] == want.b) mask[p] = 255;
  return mask;
}

// ---- Two-pane glazing unit at oblique incidence ---------------------------------------------------------------------------------
// Two parallel panes of glass of refractive index n with an air gap, light arriving from air at the incidence cosine cosI. Each pane
// absorbs: tau1 and tau2 are the transmittances of the panes' bodies for a normal path through the full thickness; at an oblique
// angle the path inside the glass is longer by 1 / cos(theta_t), so the body transmittance is tau^(1 / cos theta_t) (Beer-Lambert).
// The four air-glass interfaces reflect by the Fresnel equations; the s and p polarisations travel through the unit independently
// (each with its own interface reflectance, the same for every interface of the unit by reciprocity), and the unpolarised result is
// their mean. Within one polarisation the panes combine with every inter-reflection (incoherent, intensities add):
//   a pane has reflectance Rp, transmittance Tp and absorptance Ap (the slab formulas), the light in the gap travelling forward is
//   x = T1 / (1 - R1 R2), backward y = R2 x, and then  R = R1 + T1 y,  T = T2 x,  A1 = a1 (1 + y),  A2 = a2 x
// where a is the absorptance a pane has for light arriving at either face (equal by symmetry). Absorbed light is summed over every
// pass, not taken as the remainder, so reflected + transmitted + absorbed1 + absorbed2 = 1 is a check and not a definition.
struct GlassUnitBalance { double reflected = 0.0, transmitted = 0.0, absorbed1 = 0.0, absorbed2 = 0.0; };

inline GlassUnitBalance GlassUnitAtIncidence(double ior, double tau1, double tau2, double cosI) {
  GlassUnitBalance out;
  if (!(ior >= 1.0) || !(cosI > 0.0) || cosI > 1.0 || tau1 < 0.0 || tau1 > 1.0 || tau2 < 0.0 || tau2 > 1.0) {
    out.reflected = out.transmitted = out.absorbed1 = out.absorbed2 = -1.0;
    return out;
  }
  const double sinI2 = 1.0 - cosI * cosI;
  const double cosT = std::sqrt(1.0 - sinI2 / (ior * ior));
  const double rs = (cosI - ior * cosT) / (cosI + ior * cosT);
  const double rp = (ior * cosI - cosT) / (ior * cosI + cosT);
  const double rPol[2] = {rs * rs, rp * rp};
  for (int k = 0; k < 2; ++k) {
    const double r = rPol[k];
    const double t1 = std::pow(tau1, 1.0 / cosT), t2 = std::pow(tau2, 1.0 / cosT);
    // one pane as a slab with two interfaces of reflectance r and body transmittance t (all passes summed)
    auto pane = [&](double t, double* R, double* T, double* A) {
      const double den = 1.0 - r * r * t * t;
      *T = (1.0 - r) * (1.0 - r) * t / den;
      *R = r + r * (1.0 - r) * (1.0 - r) * t * t / den;
      *A = (1.0 - r) * (1.0 - t) / (1.0 - r * t);
    };
    double R1, T1, A1, R2, T2, A2;
    pane(t1, &R1, &T1, &A1);
    pane(t2, &R2, &T2, &A2);
    const double x = T1 / (1.0 - R1 * R2);
    const double y = R2 * x;
    out.reflected += 0.5 * (R1 + T1 * y);
    out.transmitted += 0.5 * (T2 * x);
    out.absorbed1 += 0.5 * (A1 * (1.0 + y));
    out.absorbed2 += 0.5 * (A2 * x);
  }
  return out;
}

}  // namespace dino8::kernel::outscape
