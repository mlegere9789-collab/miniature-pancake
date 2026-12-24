#include "dino8/kernel/animops_sq29.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::animops29 {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kBisectSteps = 64;

void Refuse(const char* what) { throw std::invalid_argument(std::string("animation operation: ") + what); }

void Require(const Curve& c) {
  if (c.extrapolation < 0 || c.extrapolation > 1) Refuse("extrapolation out of range");
  for (std::size_t i = 0; i < c.keys.size(); ++i) {
    const Key& k = c.keys[i];
    const double v[6] = {k.x, k.y, k.lx, k.ly, k.rx, k.ry};
    for (double d : v) {
      if (!std::isfinite(d)) Refuse("key with a non-finite number");
    }
    if (k.interp < 0 || k.interp > 9 || k.easing < 0 || k.easing > 2) Refuse("interpolation or easing out of range");
    if (k.left_type < 0 || k.left_type > 4 || k.right_type < 0 || k.right_type > 4) Refuse("handle type out of range");
    if (i > 0 && !(c.keys[i - 1].x < k.x)) Refuse("key frames are not strictly increasing");
  }
}

void RequireFinite(double v) {
  if (!std::isfinite(v)) Refuse("argument is not a finite number");
}

// Moves a key and its handles by (dx, dy): the handle offsets from the key stay as they were.
void Shift(Key& k, double dx, double dy) {
  k.x += dx;
  k.y += dy;
  k.lx += dx;
  k.ly += dy;
  k.rx += dx;
  k.ry += dy;
}

std::pair<double, double> HandleOffset(const Curve& c, std::size_t i, bool right) {
  const Key& k = c.keys[i];
  const int type = right ? k.right_type : k.left_type;
  const bool has_p = i > 0;
  const bool has_n = i + 1 < c.keys.size();
  if (type == 2) {
    if (right) {
      if (has_n) return {(c.keys[i + 1].x - k.x) / 3.0, (c.keys[i + 1].y - k.y) / 3.0};
      if (has_p) return {(k.x - c.keys[i - 1].x) / 3.0, (k.y - c.keys[i - 1].y) / 3.0};
    } else {
      if (has_p) return {(c.keys[i - 1].x - k.x) / 3.0, (c.keys[i - 1].y - k.y) / 3.0};
      if (has_n) return {-(c.keys[i + 1].x - k.x) / 3.0, -(c.keys[i + 1].y - k.y) / 3.0};
    }
    return {0.0, 0.0};
  }
  double slope = 0.0;
  if (has_p && has_n) {
    const Key& p = c.keys[i - 1];
    const Key& n = c.keys[i + 1];
    slope = (n.y - p.y) / (n.x - p.x);
    if (type == 4 && ((k.y >= p.y && k.y >= n.y) || (k.y <= p.y && k.y <= n.y))) slope = 0.0;
  }
  double reach = 0.0;
  if (right) {
    if (has_n) reach = (c.keys[i + 1].x - k.x) / 3.0;
    else if (has_p) reach = (k.x - c.keys[i - 1].x) / 3.0;
    return {reach, slope * reach};
  }
  if (has_p) reach = (k.x - c.keys[i - 1].x) / 3.0;
  else if (has_n) reach = (c.keys[i + 1].x - k.x) / 3.0;
  return {-reach, -slope * reach};
}

double BezierPoint(double p0, double p1, double p2, double p3, double t) {
  const double u = 1.0 - t;
  return u * u * u * p0 + 3.0 * u * u * t * p1 + 3.0 * u * t * t * p2 + t * t * t * p3;
}

double BezierSegment(const Key& a, const Key& b, double frame) {
  const double len = b.x - a.x;
  const double raw_left = a.rx - a.x;
  const double raw_right = b.x - b.lx;
  double d0 = std::min(std::max(raw_left, 0.0), len);
  double d3 = std::min(std::max(raw_right, 0.0), len);
  if (d0 + d3 > len) {
    const double f = len / (d0 + d3);
    d0 *= f;
    d3 *= f;
  }
  const double y1 = raw_left > 0.0 ? a.y + (a.ry - a.y) * (d0 / raw_left) : a.y;
  const double y2 = raw_right > 0.0 ? b.y + (b.ly - b.y) * (d3 / raw_right) : b.y;
  const double x1 = a.x + d0;
  const double x2 = b.x - d3;
  double lo = 0.0;
  double hi = 1.0;
  for (int i = 0; i < kBisectSteps; ++i) {
    const double mid = 0.5 * (lo + hi);
    if (BezierPoint(a.x, x1, x2, b.x, mid) < frame) lo = mid;
    else hi = mid;
  }
  return BezierPoint(a.y, y1, y2, b.y, 0.5 * (lo + hi));
}

double Extrapolate(const Curve& c, double frame, bool after) {
  const std::size_t n = c.keys.size();
  const Key& end = after ? c.keys[n - 1] : c.keys[0];
  if (c.extrapolation == 0 || n == 1) return end.y;
  double slope = 0.0;
  if (end.interp == 2) {
    const double dx = after ? end.rx - end.x : end.lx - end.x;
    const double dy = after ? end.ry - end.y : end.ly - end.y;
    if (dx != 0.0) slope = dy / dx;
  } else {
    const Key& other = after ? c.keys[n - 2] : c.keys[1];
    slope = (other.y - end.y) / (other.x - end.x);
  }
  return end.y + slope * (frame - end.x);
}

Curve Replace(const Curve& c, std::vector<Key> keys) {
  Curve out = c;
  out.keys = std::move(keys);
  RecalcHandles(out);
  return out;
}

double Lerp(const Key& a, const Key& b, double x) { return a.y + (b.y - a.y) * ((x - a.x) / (b.x - a.x)); }

}  // namespace

double Ease(int interp, int easing, double t) {
  if (interp < 3 || interp > 9 || easing < 0 || easing > 2) Refuse("easing mode out of range");
  if (!std::isfinite(t) || t < 0.0 || t > 1.0) Refuse("easing parameter outside 0 to 1");
  if (interp == 3) {
    if (easing == 0) return 1.0 - std::cos(t * kPi / 2.0);
    if (easing == 1) return std::sin(t * kPi / 2.0);
    return -(std::cos(kPi * t) - 1.0) / 2.0;
  }
  if (interp == 8) {
    if (easing == 0) return t == 0.0 ? 0.0 : std::pow(2.0, 10.0 * t - 10.0);
    if (easing == 1) return t == 1.0 ? 1.0 : 1.0 - std::pow(2.0, -10.0 * t);
    if (t == 0.0) return 0.0;
    if (t == 1.0) return 1.0;
    return t < 0.5 ? std::pow(2.0, 20.0 * t - 10.0) / 2.0 : (2.0 - std::pow(2.0, -20.0 * t + 10.0)) / 2.0;
  }
  if (interp == 9) {
    if (easing == 0) return 1.0 - std::sqrt(1.0 - t * t);
    if (easing == 1) return std::sqrt(1.0 - (t - 1.0) * (t - 1.0));
    return t < 0.5 ? (1.0 - std::sqrt(1.0 - 4.0 * t * t)) / 2.0 : (std::sqrt(1.0 - (-2.0 * t + 2.0) * (-2.0 * t + 2.0)) + 1.0) / 2.0;
  }
  const double degree = static_cast<double>(interp - 2);  // quad 2, cubic 3, quart 4, quint 5
  if (easing == 0) return std::pow(t, degree);
  if (easing == 1) return 1.0 - std::pow(1.0 - t, degree);
  return t < 0.5 ? std::pow(2.0, degree - 1.0) * std::pow(t, degree) : 1.0 - std::pow(-2.0 * t + 2.0, degree) / 2.0;
}

void RecalcHandles(Curve& c) {
  Require(c);
  std::vector<Key> keys = c.keys;
  for (std::size_t i = 0; i < keys.size(); ++i) {
    Key& k = keys[i];
    const double left_len = std::hypot(k.lx - k.x, k.ly - k.y);
    const double right_len = std::hypot(k.rx - k.x, k.ry - k.y);
    if (k.left_type >= 2) {
      const std::pair<double, double> o = HandleOffset(c, i, false);
      k.lx = k.x + o.first;
      k.ly = k.y + o.second;
    }
    if (k.right_type >= 2) {
      const std::pair<double, double> o = HandleOffset(c, i, true);
      k.rx = k.x + o.first;
      k.ry = k.y + o.second;
    }
    if (k.left_type == 1) {
      const double len = std::hypot(k.rx - k.x, k.ry - k.y);
      if (len > 0.0) {
        k.lx = k.x - (k.rx - k.x) / len * left_len;
        k.ly = k.y - (k.ry - k.y) / len * left_len;
      }
    } else if (k.right_type == 1) {
      const double len = std::hypot(k.lx - k.x, k.ly - k.y);
      if (len > 0.0) {
        k.rx = k.x - (k.lx - k.x) / len * right_len;
        k.ry = k.y - (k.ly - k.y) / len * right_len;
      }
    }
  }
  c.keys = keys;
}

double EvaluateCurve(const Curve& c, double frame) {
  Require(c);
  RequireFinite(frame);
  const std::size_t n = c.keys.size();
  if (n == 0) Refuse("a curve without keys cannot be evaluated");
  if (frame < c.keys[0].x) return Extrapolate(c, frame, false);
  if (frame == c.keys[n - 1].x) return c.keys[n - 1].y;
  if (frame > c.keys[n - 1].x) return Extrapolate(c, frame, true);
  std::size_t i = 0;
  while (c.keys[i + 1].x <= frame) ++i;
  const Key& a = c.keys[i];
  const Key& b = c.keys[i + 1];
  if (a.interp == 0) return a.y;
  if (a.interp == 1) return Lerp(a, b, frame);
  if (a.interp == 2) return BezierSegment(a, b, frame);
  return a.y + (b.y - a.y) * Ease(a.interp, a.easing, (frame - a.x) / (b.x - a.x));
}

Curve SetInterpolation(const Curve& c, int interp) {
  Require(c);
  if (interp < 0 || interp > 9) Refuse("interpolation mode out of range");
  Curve out = c;
  for (Key& k : out.keys) {
    if (k.selected) k.interp = interp;
  }
  return out;
}

Curve SetEasing(const Curve& c, int easing) {
  Require(c);
  if (easing < 0 || easing > 2) Refuse("easing out of range");
  Curve out = c;
  for (Key& k : out.keys) {
    if (k.selected) k.easing = easing;
  }
  return out;
}

std::vector<Curve> SetExtrapolation(const std::vector<Curve>& curves, int extrapolation) {
  if (extrapolation < 0 || extrapolation > 1) Refuse("extrapolation out of range");
  std::vector<Curve> out = curves;
  for (Curve& c : out) {
    Require(c);
    if (c.selected) c.extrapolation = extrapolation;
  }
  return out;
}

Curve SetHandleType(const Curve& c, int type, int side) {
  Require(c);
  if (type < 0 || type > 4 || side < 0 || side > 2) Refuse("handle type or side out of range");
  Curve out = c;
  for (Key& k : out.keys) {
    if (!k.selected) continue;
    if (side != 1) k.left_type = type;
    if (side != 0) k.right_type = type;
  }
  RecalcHandles(out);
  return out;
}

Curve CleanKeys(const Curve& c, double threshold) {
  Require(c);
  if (!std::isfinite(threshold) || threshold < 0.0) Refuse("clean threshold must be finite and not negative");
  std::vector<Key> kept;
  for (std::size_t i = 0; i < c.keys.size(); ++i) {
    const Key& k = c.keys[i];
    const bool interior = i > 0 && i + 1 < c.keys.size();
    if (interior && k.selected && std::fabs(k.y - Lerp(kept.back(), c.keys[i + 1], k.x)) <= threshold) continue;
    kept.push_back(k);
  }
  return Replace(c, kept);
}

Curve DecimateKeys(const Curve& c, double margin) {
  Require(c);
  if (!std::isfinite(margin) || margin < 0.0) Refuse("decimate margin must be finite and not negative");
  std::vector<Key> keys = c.keys;
  for (;;) {
    std::size_t best = 0;
    double best_dev = 0.0;
    for (std::size_t i = 1; i + 1 < keys.size(); ++i) {
      if (!keys[i].selected) continue;
      const double dev = std::fabs(keys[i].y - Lerp(keys[i - 1], keys[i + 1], keys[i].x));
      if (best == 0 || dev < best_dev) {
        best = i;
        best_dev = dev;
      }
    }
    if (best == 0 || best_dev > margin) break;
    keys.erase(keys.begin() + static_cast<std::ptrdiff_t>(best));
  }
  return Replace(c, keys);
}

Curve GaussianSmooth(const Curve& c, double sigma, int radius) {
  Require(c);
  if (!std::isfinite(sigma) || sigma <= 0.0 || radius < 1) Refuse("smoothing needs a positive sigma and radius");
  std::vector<Key> keys = c.keys;
  const long n = static_cast<long>(keys.size());
  for (long i = 0; i < n; ++i) {
    if (!keys[static_cast<std::size_t>(i)].selected) continue;
    double sum = 0.0;
    double weights = 0.0;
    for (long j = std::max(0L, i - radius); j <= std::min(n - 1, i + radius); ++j) {
      const double d = static_cast<double>(j - i);
      const double w = std::exp(-d * d / (2.0 * sigma * sigma));
      sum += w * c.keys[static_cast<std::size_t>(j)].y;
      weights += w;
    }
    Key& k = keys[static_cast<std::size_t>(i)];
    Shift(k, 0.0, sum / weights - k.y);
  }
  return Replace(c, keys);
}

std::vector<double> KeysToSamples(const Curve& c, int first_frame, int last_frame) {
  if (last_frame < first_frame || last_frame - first_frame > 100000) Refuse("sample range is empty or too long");
  std::vector<double> out;
  for (int f = first_frame; f <= last_frame; ++f) out.push_back(EvaluateCurve(c, static_cast<double>(f)));
  return out;
}

Curve SamplesToKeys(int first_frame, const std::vector<double>& values) {
  if (values.empty()) Refuse("no samples");
  Curve out;
  for (std::size_t i = 0; i < values.size(); ++i) {
    RequireFinite(values[i]);
    Key k;
    k.x = static_cast<double>(first_frame) + static_cast<double>(i);
    k.y = values[i];
    k.lx = k.x;
    k.ly = k.y;
    k.rx = k.x;
    k.ry = k.y;
    k.selected = true;
    out.keys.push_back(k);
  }
  RecalcHandles(out);
  return out;
}

Curve EqualizeHandles(const Curve& c, int side, double length) {
  Require(c);
  if (side < 0 || side > 2) Refuse("handle side out of range");
  if (!std::isfinite(length) || length < 0.0) Refuse("handle length must be finite and not negative");
  Curve out = c;
  for (Key& k : out.keys) {
    if (!k.selected) continue;
    if (side != 1 && k.lx != k.x) {
      const double f = length / std::fabs(k.lx - k.x);
      k.ly = k.y + (k.ly - k.y) * f;
      k.lx = k.x - length;
    }
    if (side != 0 && k.rx != k.x) {
      const double f = length / std::fabs(k.rx - k.x);
      k.ry = k.y + (k.ry - k.y) * f;
      k.rx = k.x + length;
    }
  }
  return out;
}

Curve MirrorKeys(const Curve& c, int axis, double center) {
  Require(c);
  RequireFinite(center);
  if (axis < 0 || axis > 1) Refuse("mirror axis out of range");
  std::vector<Key> keys = c.keys;
  for (Key& k : keys) {
    if (!k.selected) continue;
    if (axis == 0) {
      const Key o = k;
      k.x = 2.0 * center - o.x;
      k.lx = 2.0 * center - o.rx;
      k.ly = o.ry;
      k.rx = 2.0 * center - o.lx;
      k.ry = o.ly;
      k.left_type = o.right_type;
      k.right_type = o.left_type;
    } else {
      k.y = 2.0 * center - k.y;
      k.ly = 2.0 * center - k.ly;
      k.ry = 2.0 * center - k.ry;
    }
  }
  std::stable_sort(keys.begin(), keys.end(), [](const Key& a, const Key& b) { return a.x < b.x; });
  return Replace(c, keys);
}

Curve TimeOffsetKeys(const Curve& c, double current_frame) {
  Require(c);
  RequireFinite(current_frame);
  std::vector<Key> keys = c.keys;
  bool any = false;
  double first = 0.0;
  for (const Key& k : keys) {
    if (k.selected && (!any || k.x < first)) first = k.x;
    any = any || k.selected;
  }
  if (!any) return c;
  for (Key& k : keys) {
    if (k.selected) Shift(k, current_frame - first, 0.0);
  }
  std::stable_sort(keys.begin(), keys.end(), [](const Key& a, const Key& b) { return a.x < b.x; });
  return Replace(c, keys);
}

Curve PushPullKeys(const Curve& c, double factor) {
  Require(c);
  RequireFinite(factor);
  std::vector<Key> keys = c.keys;
  for (std::size_t i = 1; i + 1 < keys.size(); ++i) {
    if (!keys[i].selected) continue;
    Shift(keys[i], 0.0, factor * (keys[i].y - Lerp(c.keys[i - 1], c.keys[i + 1], keys[i].x)));
  }
  return Replace(c, keys);
}

Curve ScaleKeysAboutAverage(const Curve& c, double factor) {
  Require(c);
  RequireFinite(factor);
  std::vector<Key> keys = c.keys;
  double sum = 0.0;
  int count = 0;
  for (const Key& k : keys) {
    if (k.selected) {
      sum += k.y;
      ++count;
    }
  }
  if (count == 0) return c;
  const double average = sum / count;
  for (Key& k : keys) {
    if (k.selected) Shift(k, 0.0, factor * (k.y - average) + average - k.y);
  }
  return Replace(c, keys);
}

Curve ScaleKeysFromNeighbor(const Curve& c, double factor, int side) {
  Require(c);
  RequireFinite(factor);
  if (side < 0 || side > 1) Refuse("neighbour side out of range");
  std::vector<Key> keys = c.keys;
  const long n = static_cast<long>(keys.size());
  const long step = side == 0 ? -1 : 1;
  for (long i = 0; i < n; ++i) {
    if (!c.keys[static_cast<std::size_t>(i)].selected) continue;
    long r = i;
    while (r >= 0 && r < n && c.keys[static_cast<std::size_t>(r)].selected) r += step;
    if (r < 0 || r >= n) continue;
    const double ref = c.keys[static_cast<std::size_t>(r)].y;
    Key& k = keys[static_cast<std::size_t>(i)];
    Shift(k, 0.0, ref + factor * (k.y - ref) - k.y);
  }
  return Replace(c, keys);
}

Curve BreakdownKeys(const Curve& c, double factor) {
  Require(c);
  if (!std::isfinite(factor) || factor < 0.0 || factor > 1.0) Refuse("breakdown factor outside 0 to 1");
  std::vector<Key> keys = c.keys;
  for (std::size_t i = 1; i + 1 < keys.size(); ++i) {
    if (!keys[i].selected) continue;
    Shift(keys[i], 0.0, c.keys[i - 1].y + factor * (c.keys[i + 1].y - c.keys[i - 1].y) - keys[i].y);
  }
  return Replace(c, keys);
}

Curve BlendKeysToDefault(const Curve& c, double factor, double default_value) {
  Require(c);
  RequireFinite(default_value);
  if (!std::isfinite(factor) || factor < 0.0 || factor > 1.0) Refuse("blend factor outside 0 to 1");
  std::vector<Key> keys = c.keys;
  for (Key& k : keys) {
    if (k.selected) Shift(k, 0.0, factor * (default_value - k.y));
  }
  return Replace(c, keys);
}

std::vector<Curve> DeleteSelectedKeys(const std::vector<Curve>& curves) {
  std::vector<Curve> out;
  for (const Curve& c : curves) {
    Require(c);
    std::vector<Key> keys;
    for (const Key& k : c.keys) {
      if (!k.selected) keys.push_back(k);
    }
    if (keys.empty() && !c.keys.empty()) continue;
    out.push_back(Replace(c, keys));
  }
  return out;
}

std::vector<Curve> InsertKeysAtFrame(const std::vector<Curve>& curves, double frame) {
  RequireFinite(frame);
  std::vector<Curve> out = curves;
  for (Curve& c : out) {
    if (!c.selected) continue;
    const double value = EvaluateCurve(c, frame);
    std::size_t at = 0;
    while (at < c.keys.size() && c.keys[at].x < frame) ++at;
    if (at < c.keys.size() && c.keys[at].x == frame) continue;
    const Key& model = c.keys[at == 0 ? 0 : at - 1];
    Key k;
    k.x = frame;
    k.y = value;
    k.lx = frame;
    k.ly = value;
    k.rx = frame;
    k.ry = value;
    k.interp = model.interp;
    k.easing = model.easing;
    k.selected = true;
    c.keys.insert(c.keys.begin() + static_cast<std::ptrdiff_t>(at), k);
    RecalcHandles(c);
  }
  return out;
}

std::vector<Key> CopySelectedKeys(const Curve& c) {
  Require(c);
  std::vector<Key> out;
  for (const Key& k : c.keys) {
    if (k.selected) out.push_back(k);
  }
  return out;
}

Curve PasteKeys(const Curve& c, const std::vector<Key>& buffer, double frame, int offset_mode, int merge_mode) {
  Require(c);
  RequireFinite(frame);
  if (buffer.empty()) Refuse("nothing to paste");
  if (offset_mode < 0 || offset_mode > 2 || merge_mode < 0 || merge_mode > 1) Refuse("paste mode out of range");
  Curve buf;
  buf.keys = buffer;
  Require(buf);
  const double delta = offset_mode == 0 ? frame - buffer.front().x : (offset_mode == 1 ? frame - buffer.back().x : 0.0);
  std::vector<Key> pasted = buffer;
  for (Key& k : pasted) {
    Shift(k, delta, 0.0);
    k.selected = true;
  }
  std::vector<Key> keys;
  for (const Key& k : c.keys) {
    bool drop = false;
    for (const Key& p : pasted) drop = drop || p.x == k.x;
    if (merge_mode == 1 && k.x >= pasted.front().x && k.x <= pasted.back().x) drop = true;
    if (!drop) {
      keys.push_back(k);
      keys.back().selected = false;
    }
  }
  keys.insert(keys.end(), pasted.begin(), pasted.end());
  std::stable_sort(keys.begin(), keys.end(), [](const Key& a, const Key& b) { return a.x < b.x; });
  return Replace(c, keys);
}

Curve EulerDiscontinuityFilter(const Curve& c) {
  Require(c);
  std::vector<Key> keys = c.keys;
  for (std::size_t i = 1; i < keys.size(); ++i) {
    const double turns = std::floor((keys[i].y - keys[i - 1].y) / (2.0 * kPi) + 0.5);
    Shift(keys[i], 0.0, -turns * 2.0 * kPi);
  }
  return Replace(c, keys);
}

// ---------------------------------------------------------------- pose bones

namespace {

std::array<double, 9> RotationOf(const PoseBone& b) {
  if (b.rotation_mode == 1) {
    const double ca = std::cos(b.euler[0]), sa = std::sin(b.euler[0]);
    const double cb = std::cos(b.euler[1]), sb = std::sin(b.euler[1]);
    const double cc = std::cos(b.euler[2]), sc = std::sin(b.euler[2]);
    return {{cc * cb, cc * sb * sa - sc * ca, cc * sb * ca + sc * sa,
             sc * cb, sc * sb * sa + cc * ca, sc * sb * ca - cc * sa,
             -sb, cb * sa, cb * ca}};
  }
  if (b.rotation_mode == 2) {
    const double len = std::sqrt(b.axis_angle[1] * b.axis_angle[1] + b.axis_angle[2] * b.axis_angle[2] + b.axis_angle[3] * b.axis_angle[3]);
    if (len == 0.0) return {{1, 0, 0, 0, 1, 0, 0, 0, 1}};
    const double x = b.axis_angle[1] / len, y = b.axis_angle[2] / len, z = b.axis_angle[3] / len;
    const double c = std::cos(b.axis_angle[0]), s = std::sin(b.axis_angle[0]), t = 1.0 - c;
    return {{c + t * x * x, t * x * y - s * z, t * x * z + s * y,
             t * x * y + s * z, c + t * y * y, t * y * z - s * x,
             t * x * z - s * y, t * y * z + s * x, c + t * z * z}};
  }
  const double len = std::sqrt(b.quat[0] * b.quat[0] + b.quat[1] * b.quat[1] + b.quat[2] * b.quat[2] + b.quat[3] * b.quat[3]);
  if (len == 0.0) return {{1, 0, 0, 0, 1, 0, 0, 0, 1}};
  const double w = b.quat[0] / len, x = b.quat[1] / len, y = b.quat[2] / len, z = b.quat[3] / len;
  return {{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w),
           2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w),
           2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)}};
}

void RequireBones(const std::vector<PoseBone>& bones) {
  for (std::size_t i = 0; i < bones.size(); ++i) {
    const PoseBone& b = bones[i];
    if (b.parent < -1 || b.parent >= static_cast<int>(i)) Refuse("a bone's parent must come before it");
    if (b.rotation_mode < 0 || b.rotation_mode > 2) Refuse("rotation mode out of range");
    for (double d : b.rest) {
      if (!std::isfinite(d)) Refuse("bone with a non-finite number");
    }
    for (double d : b.loc) {
      if (!std::isfinite(d)) Refuse("bone with a non-finite number");
    }
    for (double d : b.quat) {
      if (!std::isfinite(d)) Refuse("bone with a non-finite number");
    }
    for (double d : b.euler) {
      if (!std::isfinite(d)) Refuse("bone with a non-finite number");
    }
    for (double d : b.axis_angle) {
      if (!std::isfinite(d)) Refuse("bone with a non-finite number");
    }
    for (double d : b.scale) {
      if (!std::isfinite(d)) Refuse("bone with a non-finite number");
    }
  }
}

}  // namespace

std::array<double, 16> PoseMatrix(const PoseBone& b) {
  const std::array<double, 9> r = RotationOf(b);
  return {{r[0] * b.scale[0], r[1] * b.scale[1], r[2] * b.scale[2], b.loc[0],
           r[3] * b.scale[0], r[4] * b.scale[1], r[5] * b.scale[2], b.loc[1],
           r[6] * b.scale[0], r[7] * b.scale[1], r[8] * b.scale[2], b.loc[2],
           0.0, 0.0, 0.0, 1.0}};
}

std::vector<PoseBone> ClearPoseLocation(const std::vector<PoseBone>& bones) {
  RequireBones(bones);
  std::vector<PoseBone> out = bones;
  for (PoseBone& b : out) {
    if (!b.selected) continue;
    for (std::size_t i = 0; i < 3; ++i) {
      if (!b.lock_loc[i]) b.loc[i] = 0.0;
    }
  }
  return out;
}

std::vector<PoseBone> ClearPoseRotation(const std::vector<PoseBone>& bones) {
  RequireBones(bones);
  std::vector<PoseBone> out = bones;
  for (PoseBone& b : out) {
    if (!b.selected) continue;
    if (b.rotation_mode == 0) {
      for (std::size_t i = 0; i < 4; ++i) {
        if (!b.lock_rot[i]) b.quat[i] = i == 0 ? 1.0 : 0.0;
      }
    } else if (b.rotation_mode == 1) {
      for (std::size_t i = 0; i < 3; ++i) {
        if (!b.lock_rot[i + 1]) b.euler[i] = 0.0;
      }
    } else {
      for (std::size_t i = 0; i < 4; ++i) {
        if (!b.lock_rot[i]) b.axis_angle[i] = i == 2 ? 1.0 : 0.0;
      }
    }
  }
  return out;
}

std::vector<PoseBone> ClearPoseScale(const std::vector<PoseBone>& bones) {
  RequireBones(bones);
  std::vector<PoseBone> out = bones;
  for (PoseBone& b : out) {
    if (!b.selected) continue;
    for (std::size_t i = 0; i < 3; ++i) {
      if (!b.lock_scale[i]) b.scale[i] = 1.0;
    }
  }
  return out;
}

std::vector<PoseBone> FlipQuaternions(const std::vector<PoseBone>& bones) {
  RequireBones(bones);
  std::vector<PoseBone> out = bones;
  for (PoseBone& b : out) {
    if (!b.selected || b.rotation_mode != 0) continue;
    for (double& q : b.quat) q = -q;
  }
  return out;
}

std::vector<PoseBone> ApplyPoseAsRest(const std::vector<PoseBone>& bones) {
  RequireBones(bones);
  std::vector<PoseBone> out = bones;
  for (PoseBone& b : out) {
    const std::array<double, 16> p = PoseMatrix(b);
    std::array<double, 16> m{};
    for (int r = 0; r < 4; ++r) {
      for (int col = 0; col < 4; ++col) {
        double s = 0.0;
        for (int k = 0; k < 4; ++k) s += b.rest[static_cast<std::size_t>(r * 4 + k)] * p[static_cast<std::size_t>(k * 4 + col)];
        m[static_cast<std::size_t>(r * 4 + col)] = s;
      }
    }
    b.rest = m;
    b.loc = {{0, 0, 0}};
    b.quat = {{1, 0, 0, 0}};
    b.euler = {{0, 0, 0}};
    b.axis_angle = {{0, 0, 1, 0}};
    b.scale = {{1, 1, 1}};
  }
  return out;
}

namespace {

// One side word of a bone name: the flipped word, or an empty string when the word is not a side word.
std::string FlipWord(const std::string& w) {
  static const char* const pairs[][2] = {{"L", "R"}, {"l", "r"}, {"Left", "Right"}, {"left", "right"}, {"LEFT", "RIGHT"}};
  for (const auto& p : pairs) {
    if (w == p[0]) return p[1];
    if (w == p[1]) return p[0];
  }
  return std::string();
}

bool IsSeparator(char ch) { return ch == '.' || ch == '_' || ch == '-'; }

}  // namespace

std::string FlipName(const std::string& name) {
  // a trailing number group ".001" is kept out of the way
  std::size_t end = name.size();
  std::size_t digits = end;
  while (digits > 0 && name[digits - 1] >= '0' && name[digits - 1] <= '9') --digits;
  if (digits < end && digits > 0 && name[digits - 1] == '.') end = digits - 1;
  // the word after the last separator
  std::size_t sep = end;
  while (sep > 0 && !IsSeparator(name[sep - 1])) --sep;
  if (sep > 0) {
    const std::string flipped = FlipWord(name.substr(sep, end - sep));
    if (!flipped.empty()) return name.substr(0, sep) + flipped + name.substr(end);
  }
  // the word before the first separator
  std::size_t first = 0;
  while (first < end && !IsSeparator(name[first])) ++first;
  if (first < end) {
    const std::string flipped = FlipWord(name.substr(0, first));
    if (!flipped.empty()) return flipped + name.substr(first);
  }
  return name;
}

// ---------------------------------------------------------------- channels

std::vector<Channel> MoveChannels(const std::vector<Channel>& channels, int direction) {
  if (direction < 0 || direction > 3) Refuse("move direction out of range");
  std::vector<Channel> out = channels;
  if (direction == 2 || direction == 3) {
    std::stable_partition(out.begin(), out.end(), [direction](const Channel& c) { return c.selected == (direction == 2); });
    return out;
  }
  const std::size_t n = out.size();
  if (direction == 0) {
    for (std::size_t i = 1; i < n; ++i) {
      if (out[i].selected && !out[i - 1].selected) std::swap(out[i], out[i - 1]);
    }
  } else {
    for (std::size_t i = n; i-- > 1;) {
      if (out[i - 1].selected && !out[i].selected) std::swap(out[i], out[i - 1]);
    }
  }
  return out;
}

std::vector<Channel> DeleteChannels(const std::vector<Channel>& channels) {
  std::vector<Channel> out;
  for (const Channel& c : channels) {
    if (c.selected) continue;
    bool group_gone = false;
    if (c.kind == 0 && c.group >= 0) {
      for (const Channel& g : channels) group_gone = group_gone || (g.kind == 1 && g.id == c.group && g.selected);
    }
    if (!group_gone) out.push_back(c);
  }
  return out;
}

}  // namespace dino8::kernel::animops29
