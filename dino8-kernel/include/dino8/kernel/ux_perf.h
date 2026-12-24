#pragma once

// The performance regression gate (namespace dino8::kernel::ux): compares the timings of a benchmark run with the stored baseline of the same
// suite and fails the build when any benchmark got slower by more than the allowed fraction.

#include <string>
#include <vector>

namespace dino8::kernel::ux {

struct BenchTiming {
  std::string name;
  std::vector<double> seconds;   // one entry per repetition
};

// The median of the repetitions (the mean of the two middle ones for an even count); 0 for no repetitions.
double MedianSeconds(std::vector<double> v);

struct GateReport {
  struct Slow { std::string name; double baseline, now, slowdown; };   // slowdown = now / baseline - 1
  bool pass = true;
  std::vector<Slow> slower;               // benchmarks slowed by more than the limit, in baseline order
  std::vector<std::string> missing;       // baseline benchmarks absent (or without any timing) in this run: a run that skips a benchmark fails
  std::vector<std::string> unusable;      // baseline benchmarks whose baseline median is not above zero: the baseline cannot judge them, the gate fails
  std::vector<std::string> added;         // benchmarks in this run but not in the baseline: reported, never a failure
};

// Slowdown is judged on the medians. A benchmark fails when its slowdown is strictly above `max_slowdown` (0.05 = 5 percent); exactly at the limit passes (a rounding error of 1e-12 in the
// ratio does not count).
// Faster runs always pass. The gate passes only when nothing is slower, missing or unusable.
GateReport CheckRegression(const std::vector<BenchTiming>& baseline, const std::vector<BenchTiming>& run, double max_slowdown = 0.05);

// A baseline as text: one "<name>=<seconds> <seconds> ..." line per benchmark (seconds in the shortest decimal form that reads back exactly).
std::string BaselineToText(const std::vector<BenchTiming>& b);
// False (out untouched) for a line without "=", an empty name, a repeated name or a value that is not a number.
bool BaselineFromText(const std::string& text, std::vector<BenchTiming>& out);

}  // namespace dino8::kernel::ux
