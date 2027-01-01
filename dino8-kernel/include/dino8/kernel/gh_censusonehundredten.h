#pragma once

// Small closed-form list, tree, number, calendar and colour functions behind sixteen Grasshopper census rows (comparison with tolerance, date and time to seconds, number
// smoothing, complex numbers, cross reference, pattern combine, stepped series, character series, key lookup, text trim, tree clean, tree match, neighbour items,
// colour from fractions, colour split and colour blend). The definitions are Dino 8's own, written in the Register rows; none claims equality with another program.
// Every function returns false (or a refusal code) and leaves its result untouched when the input cannot give a defined answer; none throws.
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace dino8::kernel::gh_censusonehundredten {

using Items = std::vector<std::string>;
using Item = std::optional<std::string>;
struct Branch {
  std::vector<int> path;
  std::vector<Item> items;
};
using Tree = std::vector<Branch>;
using Rgba = std::array<int, 4>;

// smaller: b - a > tol; smaller_or_equal: b - a >= -tol. All numbers finite and tol >= 0.
bool SmallerThan(double a, double b, double tol, bool& smaller, bool& smaller_or_equal);

// Proleptic Gregorian date and time of day (no time zone) to whole seconds since 1970-01-01T00:00:00 and to the text YYYY-MM-DDThh:mm:ss.
bool CombineDateTime(int year, int month, int day, int hour, int minute, int second, long long& epoch_seconds, std::string& text);

// Ends stay; every other number moves toward the mean of its two neighbours by `strength` (0 to 1); the pass is repeated `iterations` times.
bool SmoothNumbers(const std::vector<double>& v, double strength, int iterations, std::vector<double>& out);

// Rectangular form to modulus and argument (atan2, in (-pi, pi]) and back.
bool ComplexToPolar(double re, double im, double& modulus, double& argument);
bool ComplexFromPolar(double modulus, double argument, double& re, double& im);

// Every pair (a, b), a varying slowest: out_a[i * |b| + j] = a[i], out_b[i * |b| + j] = b[j].
void CrossReference(const Items& a, const Items& b, Items& out_a, Items& out_b);

// Length is the longer of the two lists; place i takes a[i mod |a|] when mask[i mod |mask|] is true, else b[i mod |b|].
bool CombineData(const Items& a, const Items& b, const std::vector<bool>& mask, Items& out);

// start, then each next number is the last plus the next step, the steps repeating in order; `count` numbers.
bool SteppedSeries(double start, const std::vector<double>& steps, int count, std::vector<double>& out);

// Characters with codes 0x20 to 0x7e from first toward last (either direction) in steps of `step` codes, never passing last.
bool CharSequence(const std::string& first, const std::string& last, int step, Items& out);

// 0 found (value set), 1 no such key, 2 refused (lists of different length).
int KeyValueSearch(const Items& keys, const Items& values, const std::string& key, std::string& value);

// mode 0 both ends, 1 start only, 2 end only; removes the characters space, tab, line feed, vertical tab, form feed and carriage return.
bool TextTrim(const std::string& text, int mode, std::string& out);

// Optionally remove null items, then optionally remove empty branches; order and paths of what stays are kept.
Tree CleanTree(const Tree& in, bool remove_nulls, bool remove_empty);

// One source branch is copied under every guide path; as many source branches as guide paths take the guide paths in order; any other count is refused.
bool MatchTree(const Tree& source, const Tree& guide, Tree& out);

// out[i] = list[i + offset], wrapping around the list when `wrap`, else null outside the list.
std::vector<Item> RelativeItems(const Items& list, long long offset, bool wrap);

// Channels 0 to 1 to whole bytes 0 to 255 (nearest, halves up). Order red, green, blue, alpha.
bool ColourFromFractions(double r, double g, double b, double a, Rgba& out);

// Bytes (red, green, blue, alpha) to alpha as a fraction of 255, hue in degrees [0, 360), saturation and value 0 to 1.
bool SplitAhsv(const Rgba& argb, double& alpha, double& hue, double& saturation, double& value);

// Channel-wise c1 + (c2 - c1) t, t from 0 to 1, rounded to the nearest byte (halves up).
bool BlendColours(const Rgba& c1, const Rgba& c2, double t, Rgba& out);

}  // namespace dino8::kernel::gh_censusonehundredten
