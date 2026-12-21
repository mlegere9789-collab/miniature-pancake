#pragma once

// Slider value modes and slider animation as pure logic (namespace dino8::kernel::ux):
//  * SliderKind: which values a number slider returns (any number, whole numbers, only even whole numbers, only odd whole numbers);
//  * SnapSliderValue / StepSliderValue: the value a slider returns for a typed or dragged number, and the value `times` steps further;
//  * SliderAnimation: a slider run across its range over time, once, in a loop or back and forth.

#include <optional>
#include <string>

namespace dino8::kernel::ux {

enum class SliderKind { Float, Integer, Even, Odd };

const char* SliderKindName(SliderKind k);                        // "float", "integer", "even", "odd"
bool ParseSliderKind(const std::string& text, SliderKind& out);  // those names in any letter case, blanks around ignored; else false (out untouched)

// The value a slider of this kind returns for the number `v`, inside the range [min, max]:
//  * Float: v itself, held to the range ends;
//  * Integer / Even / Odd: the nearest whole / even / odd number to v. A v halfway between two such numbers goes to the one farther from zero (2.5 -> 3,
//    -2.5 -> -3; 4 -> 5 and -4 -> -5 for odd; 0 -> 1 for odd, being exactly halfway between -1 and 1: the larger one wins at exactly zero).
//    A result beyond the range moves to the nearest allowed number inside it (the largest allowed number <= max, or the smallest >= min).
// Refused (nullopt): v not a finite number, a range that is not finite or has min > max, |v| above 1e15, or a range that contains no allowed number
// (odd numbers in 4..4).
std::optional<double> SnapSliderValue(double v, SliderKind kind, double min, double max);

// The value `times` steps from `current` (negative: down): a step is 1 for Integer, 2 for Even and Odd; Float steps by `float_step` (above 0). The value
// is first snapped as above, then moved, then held to the allowed numbers inside the range (stops at the ends). Refused (nullopt) as SnapSliderValue,
// or for a Float step that is not above 0.
std::optional<double> StepSliderValue(double current, SliderKind kind, int times, double float_step, double min, double max);

enum class AnimationMode { Once, Loop, PingPong };

// A slider animated from `min` to `max` in `duration_s` seconds. The position along the range at time t (seconds, t >= 0 else 0) is
//  Once: t / duration held to 0..1 (it stays at the end);   Loop: the fraction of t / duration (0 again after each full run);
//  PingPong: forward over the first duration, back over the next, and so on (a triangle wave of period 2 x duration).
// The value is min + position x (max - min), then returned as the slider of `kind` would return it.
class SliderAnimation {
 public:
  // Refused (nullopt) for a duration that is not above 0, a range that is not finite with min <= max, or a range that holds no number the kind of
  // slider may return (odd numbers in 4..4).
  static std::optional<SliderAnimation> Make(double min, double max, double duration_s, AnimationMode mode, SliderKind kind);
  double Position(double t_seconds) const;
  double ValueAt(double t_seconds) const;
  // The number of frames at `fps` (above 0): round(duration x fps) + 1 for Once, round(duration x fps) for Loop and PingPong (the first frame of the
  // next cycle is not repeated). 0 for an fps that is not above 0.
  int FrameCount(double fps) const;

 private:
  double min_ = 0, max_ = 1, duration_ = 1;
  AnimationMode mode_ = AnimationMode::Once;
  SliderKind kind_ = SliderKind::Float;
};

}  // namespace dino8::kernel::ux
