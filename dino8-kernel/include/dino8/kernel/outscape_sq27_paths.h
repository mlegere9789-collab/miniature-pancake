#pragma once

// Outscape wave 27, light paths: the limits on the kinds of bounce a path may make and Russian roulette after a number of free bounces. Header-only and free of the document model, like
// outscape_calc.h. The model is the furnace used to check path tracers: a path leaves the camera, meets a list of surfaces one after the other and reaches an emitter behind them.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace dino8::kernel::outscape {

// ---- Bounce limits ------------------------------------------------------------------------------------------------------------------------------
// Every surface a path passes counts one bounce of its kind in the total and in its own kind: Diffuse, Glossy, Transmission (refraction through glass) or Transparent (an alpha cut-out that lets the ray straight on).
// A path that would need more bounces than a limit allows ends there and brings no light (a limit of 0 forbids that kind altogether, a limit below 0 counts as 0). A surface passes the fraction `factor`
// (0 .. 1) of the light: the albedo for Diffuse and Glossy, the transmittance for Transmission, 1 - alpha for Transparent; a factor outside 0 .. 1 or not a number counts as 0. The light that reaches the camera
// is the product of the factors times the emitter radiance.
enum class BounceKind { Diffuse, Glossy, Transmission, Transparent };
struct BounceLayer { BounceKind kind = BounceKind::Diffuse; double factor = 1.0; };
struct BounceLimits { int total = 12, diffuse = 4, glossy = 4, transmission = 12, transparent = 8; };
inline double PathRadianceThroughLayers(const std::vector<BounceLayer>& layers, const BounceLimits& limits, double emitterRadiance) {
  int total = 0, counts[4] = {0, 0, 0, 0};
  const int cap[4] = {limits.diffuse, limits.glossy, limits.transmission, limits.transparent};
  double radiance = emitterRadiance;
  for (const BounceLayer& l : layers) {
    const int kind = static_cast<int>(l.kind);
    ++total;
    ++counts[kind];
    if (total > std::max(limits.total, 0) || counts[kind] > std::max(cap[kind], 0)) return 0.0;
    const double f = (l.factor >= 0.0 && l.factor <= 1.0) ? l.factor : 0.0;
    radiance *= f;
  }
  return radiance;
}

// ---- Russian roulette ---------------------------------------------------------------------------------------------------------------------------
// The furnace: every bounce multiplies the throughput by the albedo a (0 .. 1) and adds the emitted radiance e of the surface to the light (the camera ray itself, bounce 0, sees e too), up to maxBounces
// bounces. Without roulette the radiance is e (1 + a + a^2 + ... + a^maxBounces). With roulette, the first `minBounces` bounces of a path are never tested and every later bounce is followed by a survival test: the path
// survives with the probability q = min(1, throughput) and its throughput is divided by q (a path that does not survive ends). The functions below give the exact expectation of the radiance and of the
// number of path vertices (bounce 0 .. the last bounce reached) by following both outcomes of every test; no random numbers are used. Values that are not valid (albedo outside 0 .. 1, a negative
// bounce count) count as 0; minBounces below 0 counts as 0.
namespace roulette_detail {
inline void Walk(double albedo, double emission, int minBounces, int maxBounces, int bounce, double throughput, double probability, double* radiance, double* vertices) {
  *radiance += probability * throughput * emission;
  *vertices += probability;
  if (bounce >= maxBounces) return;
  const double next = throughput * albedo;
  if (!(next > 0.0)) return;
  if (bounce + 1 <= minBounces) {
    Walk(albedo, emission, minBounces, maxBounces, bounce + 1, next, probability, radiance, vertices);
    return;
  }
  const double q = std::min(1.0, next);
  Walk(albedo, emission, minBounces, maxBounces, bounce + 1, next / q, probability * q, radiance, vertices);
}
}  // namespace roulette_detail
struct RouletteExpectation { double radiance = 0.0, vertices = 0.0; };
inline RouletteExpectation RouletteExpected(double albedo, double emission, int minBounces, int maxBounces) {
  RouletteExpectation r;
  const double a = (albedo >= 0.0 && albedo <= 1.0) ? albedo : 0.0;
  roulette_detail::Walk(a, emission, std::max(minBounces, 0), std::max(maxBounces, 0), 0, 1.0, 1.0, &r.radiance, &r.vertices);
  return r;
}

}  // namespace dino8::kernel::outscape
