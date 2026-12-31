#pragma once

// The graph mapper function types of the node canvas (census rows) as closed forms with definitions written for Dino 8: bezier, conic, gaussian, linear, parabola, perlin, power, sinc, sine,
// sine summation and square root. A mapper reads x and gives y; the type is chosen by name and takes a fixed list of numbers. Header-only and free of the document model.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq26_noise.h"

namespace dino8::kernel::censusthirtynine {

enum class MapperKind { Bezier, Conic, Gaussian, Linear, Parabola, Perlin, Power, Sinc, Sine, SineSummation, SquareRoot };

constexpr MapperKind kAllMapperKinds[] = {MapperKind::Bezier, MapperKind::Conic, MapperKind::Gaussian, MapperKind::Linear, MapperKind::Parabola, MapperKind::Perlin,
                                          MapperKind::Power, MapperKind::Sinc, MapperKind::Sine, MapperKind::SineSummation, MapperKind::SquareRoot};

inline const char* MapperName(MapperKind k) {
  switch (k) {
    case MapperKind::Bezier: return "Bezier";
    case MapperKind::Conic: return "Conic";
    case MapperKind::Gaussian: return "Gaussian";
    case MapperKind::Linear: return "Linear";
    case MapperKind::Parabola: return "Parabola";
    case MapperKind::Perlin: return "Perlin";
    case MapperKind::Power: return "Power";
    case MapperKind::Sinc: return "Sinc";
    case MapperKind::Sine: return "Sine";
    case MapperKind::SineSummation: return "Sine Summation";
    case MapperKind::SquareRoot: return "Square Root";
  }
  return "";
}

// Reads a type name exactly as MapperName spells it (case and spaces count); anything else is refused with a message that names the text.
inline bool ParseMapperKind(const std::string& text, MapperKind* kind, std::string* error) {
  for (MapperKind k : kAllMapperKinds) {
    if (text == MapperName(k)) {
      if (kind) *kind = k;
      return true;
    }
  }
  if (error) *error = "unknown graph mapper type '" + text + "'";
  return false;
}

// The number of numbers a type takes: bezier 4 (x1, y1, x2, y2), conic 3 (cx, cy, weight), gaussian 3 (height, centre, sigma), linear 2 (slope, offset), parabola 3 (a, centre, d),
// perlin 2 (frequency, shift), power 1 (exponent), sinc 3 (amplitude, frequency, centre), sine 4 (amplitude, frequency, phase, offset), sine summation a multiple of 3 and at least 3
// (amplitude, frequency, phase per wave), square root 0. Returns -1 for a type that takes a variable count.
inline int MapperParameterCount(MapperKind k) {
  switch (k) {
    case MapperKind::Bezier: return 4;
    case MapperKind::Conic: return 3;
    case MapperKind::Gaussian: return 3;
    case MapperKind::Linear: return 2;
    case MapperKind::Parabola: return 3;
    case MapperKind::Perlin: return 2;
    case MapperKind::Power: return 1;
    case MapperKind::Sinc: return 3;
    case MapperKind::Sine: return 4;
    case MapperKind::SineSummation: return -1;
    case MapperKind::SquareRoot: return 0;
  }
  return 0;
}

namespace detail {
// x(t) of a curve that runs from x = 0 at t = 0 to x = 1 at t = 1 and does not decrease; the t with x(t) = x found by 60 halvings (an x at or below 0 gives t = 0, one at or above 1 gives t = 1,
// which is the limiting of x to 0 .. 1).
template <class XOfT>
inline double SolveParameter(XOfT x_of_t, double x) {
  double lo = 0.0, hi = 1.0;
  for (int i = 0; i < 60; ++i) {
    const double mid = 0.5 * (lo + hi);
    if (x_of_t(mid) < x) lo = mid;
    else hi = mid;
  }
  return 0.5 * (lo + hi);
}
}  // namespace detail

// y = f(x). Definitions: linear slope x + offset; parabola a (x - centre)^2 + d; power max(x, 0)^exponent; square root sqrt(max(x, 0)); sine offset + amplitude sin(2 pi frequency x +
// phase); sine summation the sum of amplitude sin(2 pi frequency x + phase) over the waves; sinc amplitude sin(u) / u with u = pi frequency (x - centre) (amplitude at u = 0); gaussian
// height exp(-(x - centre)^2 / (2 sigma^2)); perlin 1/2 + 1/2 N(frequency x + shift, 1/2, 1/2) with N the improved noise; bezier the cubic curve from (0, 0) through the control points
// (x1, y1), (x2, y2) to (1, 1) read at the given x (limited to 0 .. 1), conic the rational quadratic curve from (0, 0) with the control point (cx, cy) and weight w to (1, 1), read at x
// (limited to 0 .. 1). Refused (false, *error set, *y untouched): a wrong number count, a sigma or weight that is not above 0, a bezier with x1 or x2 outside 0 .. 1, a conic with cx outside
// 0 .. 1, an input x or number that is not finite.
inline bool EvalMapper(MapperKind kind, const std::vector<double>& p, double x, double* y, std::string* error) {
  auto refuse = [error](const std::string& why) {
    if (error) *error = why;
    return false;
  };
  const int want = MapperParameterCount(kind);
  if (want >= 0 && p.size() != static_cast<std::size_t>(want)) return refuse(std::string(MapperName(kind)) + " takes " + std::to_string(want) + " numbers");
  if (want < 0 && (p.empty() || p.size() % 3 != 0)) return refuse("Sine Summation takes amplitude, frequency and phase for each wave");
  if (!std::isfinite(x)) return refuse("x must be finite");
  for (double v : p)
    if (!std::isfinite(v)) return refuse("the numbers must be finite");
  double r = 0.0;
  switch (kind) {
    case MapperKind::Linear: r = p[0] * x + p[1]; break;
    case MapperKind::Parabola: r = p[0] * (x - p[1]) * (x - p[1]) + p[2]; break;
    case MapperKind::Power: r = std::pow(std::max(x, 0.0), p[0]); break;
    case MapperKind::SquareRoot: r = std::sqrt(std::max(x, 0.0)); break;
    case MapperKind::Sine: r = p[3] + p[0] * std::sin(6.283185307179586 * p[1] * x + p[2]); break;
    case MapperKind::SineSummation:
      for (std::size_t i = 0; i + 2 < p.size(); i += 3) r += p[i] * std::sin(6.283185307179586 * p[i + 1] * x + p[i + 2]);
      break;
    case MapperKind::Sinc: {
      const double u = 3.141592653589793 * p[1] * (x - p[2]);
      r = u == 0.0 ? p[0] : p[0] * std::sin(u) / u;
      break;
    }
    case MapperKind::Gaussian:
      if (!(p[2] > 0.0)) return refuse("Gaussian sigma must be above 0");
      r = p[0] * std::exp(-(x - p[1]) * (x - p[1]) / (2.0 * p[2] * p[2]));
      break;
    case MapperKind::Perlin: r = 0.5 + 0.5 * outscape::ImprovedNoise(p[0] * x + p[1], 0.5, 0.5); break;
    case MapperKind::Bezier: {
      if (p[0] < 0.0 || p[0] > 1.0 || p[2] < 0.0 || p[2] > 1.0) return refuse("Bezier control x values must lie in 0 to 1");
      auto bez = [](double t, double c1, double c2) { const double s = 1.0 - t; return 3.0 * s * s * t * c1 + 3.0 * s * t * t * c2 + t * t * t; };
      const double t = detail::SolveParameter([&](double tt) { return bez(tt, p[0], p[2]); }, x);
      r = bez(t, p[1], p[3]);
      break;
    }
    case MapperKind::Conic: {
      if (p[0] < 0.0 || p[0] > 1.0) return refuse("Conic control x must lie in 0 to 1");
      if (!(p[2] > 0.0)) return refuse("Conic weight must be above 0");
      auto rat = [&](double t, double c) {
        const double s = 1.0 - t, d = s * s + 2.0 * s * t * p[2] + t * t;
        return (2.0 * s * t * p[2] * c + t * t) / d;
      };
      const double t = detail::SolveParameter([&](double tt) { return rat(tt, p[0]); }, x);
      r = rat(t, p[1]);
      break;
    }
  }
  if (y) *y = r;
  return true;
}

}  // namespace dino8::kernel::censusthirtynine
