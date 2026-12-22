#include "dino8/kernel/ux_slider.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace dino8::kernel::ux {

namespace {

struct Lattice { double offset, step; };

Lattice LatticeOf(SliderKind k) {
  switch (k) {
    case SliderKind::Even: return {0.0, 2.0};
    case SliderKind::Odd: return {1.0, 2.0};
    default: return {0.0, 1.0};
  }
}

std::string Lower(std::string s) {
  const auto blank = [](char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; };
  const auto first = std::find_if_not(s.begin(), s.end(), blank);
  const auto last = std::find_if_not(s.rbegin(), std::make_reverse_iterator(first), blank).base();
  s = std::string(first, last);
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

bool RangeOk(double min, double max) { return std::isfinite(min) && std::isfinite(max) && min <= max; }

}  // namespace

const char* SliderKindName(SliderKind k) {
  switch (k) {
    case SliderKind::Float: return "float";
    case SliderKind::Integer: return "integer";
    case SliderKind::Even: return "even";
    case SliderKind::Odd: return "odd";
  }
  return "";
}

bool ParseSliderKind(const std::string& text, SliderKind& out) {
  const std::string t = Lower(text);
  for (SliderKind k : {SliderKind::Float, SliderKind::Integer, SliderKind::Even, SliderKind::Odd}) {
    if (t == SliderKindName(k)) { out = k; return true; }
  }
  return false;
}

std::optional<double> SnapSliderValue(double v, SliderKind kind, double min, double max) {
  if (!std::isfinite(v) || std::fabs(v) > 1e15 || !RangeOk(min, max)) return {};
  if (kind == SliderKind::Float) return std::clamp(v, min, max);
  const Lattice L = LatticeOf(kind);
  const double lo = L.offset + L.step * std::floor((v - L.offset) / L.step);
  const double hi = lo + L.step;
  double r;
  if (v - lo < hi - v) r = lo;
  else if (hi - v < v - lo) r = hi;
  else r = v >= 0.0 ? hi : lo;
  const double top = L.offset + L.step * std::floor((max - L.offset) / L.step);
  const double bottom = L.offset + L.step * std::ceil((min - L.offset) / L.step);
  if (top < bottom) return {};
  return std::min(std::max(r, bottom), top);
}

std::optional<double> StepSliderValue(double current, SliderKind kind, int times, double float_step, double min, double max) {
  const auto base = SnapSliderValue(current, kind, min, max);
  if (!base) return {};
  if (kind == SliderKind::Float) {
    if (!(float_step > 0.0)) return {};
    return SnapSliderValue(*base + times * float_step, kind, min, max);
  }
  return SnapSliderValue(*base + times * LatticeOf(kind).step, kind, min, max);
}

std::optional<SliderAnimation> SliderAnimation::Make(double min, double max, double duration_s, AnimationMode mode, SliderKind kind) {
  if (!RangeOk(min, max) || !(duration_s > 0.0) || !std::isfinite(duration_s)) return {};
  if (!SnapSliderValue(min, kind, min, max)) return {};   // the range holds no number this kind of slider may return
  SliderAnimation a;
  a.min_ = min;
  a.max_ = max;
  a.duration_ = duration_s;
  a.mode_ = mode;
  a.kind_ = kind;
  return a;
}

double SliderAnimation::Position(double t) const {
  if (!(t > 0.0)) return 0.0;
  const double u = t / duration_;
  switch (mode_) {
    case AnimationMode::Once: return std::min(u, 1.0);
    case AnimationMode::Loop: return u - std::floor(u);
    case AnimationMode::PingPong: {
      const double f = u - 2.0 * std::floor(u / 2.0);   // 0 .. 2
      return f <= 1.0 ? f : 2.0 - f;
    }
  }
  return 0.0;
}

double SliderAnimation::ValueAt(double t) const {
  const double raw = min_ + Position(t) * (max_ - min_);
  return *SnapSliderValue(raw, kind_, min_, max_);
}

int SliderAnimation::FrameCount(double fps) const {
  if (!(fps > 0.0)) return 0;
  const int n = static_cast<int>(std::lround(duration_ * fps));
  return mode_ == AnimationMode::Once ? n + 1 : n;
}

}  // namespace dino8::kernel::ux
