#include "dino8/kernel/gh_censusonehundredten.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>

namespace dino8::kernel::gh_censusonehundredten {

namespace {


bool Finite(double x) { return std::isfinite(x); }

bool LeapYear(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

int DaysInMonth(int y, int m) {
  if (m == 2) return LeapYear(y) ? 29 : 28;
  return m == 4 || m == 6 || m == 9 || m == 11 ? 30 : 31;
}

// days from 1970-01-01 to the given civil date of year 1 or later (months counted from March so the leap day ends the year)
long long DaysFromCivil(long long y, int m, int d) {
  const long long yr = m <= 2 ? y - 1 : y;
  const long long era = yr / 400;
  const long long yoe = yr - era * 400;
  const long long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

int Byte(double x) { return static_cast<int>(std::floor(x + 0.5)); }

int Mix(int a, int b, double t) { return Byte(a + (b - a) * t); }

bool ValidRgba(const Rgba& c) {
  for (int v : c)
    if (v < 0 || v > 255) return false;
  return true;
}

const char* const kTrimSet = " \t\n\v\f\r";
}  // namespace

bool SmallerThan(double a, double b, double tol, bool& smaller, bool& smaller_or_equal) {
  if (!Finite(a) || !Finite(b) || !Finite(tol) || tol < 0) return false;
  smaller = b - a > tol;
  smaller_or_equal = b - a >= -tol;
  return true;
}

bool CombineDateTime(int year, int month, int day, int hour, int minute, int second, long long& epoch_seconds, std::string& text) {
  if (year < 1 || year > 9999 || month < 1 || month > 12) return false;
  if (day < 1 || day > DaysInMonth(year, month)) return false;
  if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) return false;
  epoch_seconds = DaysFromCivil(year, month, day) * 86400 + hour * 3600 + minute * 60 + second;
  char buf[48];
  std::snprintf(buf, sizeof buf, "%04d-%02d-%02dT%02d:%02d:%02d", year, month, day, hour, minute, second);
  text = buf;
  return true;
}

bool SmoothNumbers(const std::vector<double>& v, double strength, int iterations, std::vector<double>& out) {
  if (!Finite(strength) || strength < 0 || strength > 1 || iterations < 0) return false;
  for (double x : v)
    if (!Finite(x)) return false;
  std::vector<double> cur = v;
  for (int it = 0; it < iterations; ++it) {
    std::vector<double> next = cur;
    for (size_t i = 1; i + 1 < cur.size(); ++i) next[i] = (1 - strength) * cur[i] + strength * 0.5 * (cur[i - 1] + cur[i + 1]);
    cur = next;
  }
  out = cur;
  return true;
}

bool ComplexToPolar(double re, double im, double& modulus, double& argument) {
  if (!Finite(re) || !Finite(im)) return false;
  modulus = std::hypot(re, im);
  argument = std::atan2(im + 0.0, re);
  return true;
}

bool ComplexFromPolar(double modulus, double argument, double& re, double& im) {
  if (!Finite(modulus) || !Finite(argument) || modulus < 0) return false;
  re = modulus * std::cos(argument);
  im = modulus * std::sin(argument);
  return true;
}

void CrossReference(const Items& a, const Items& b, Items& out_a, Items& out_b) {
  out_a.clear();
  out_b.clear();
  for (const std::string& x : a)
    for (const std::string& y : b) {
      out_a.push_back(x);
      out_b.push_back(y);
    }
}

bool CombineData(const Items& a, const Items& b, const std::vector<bool>& mask, Items& out) {
  if (a.empty() || b.empty() || mask.empty()) return false;
  const size_t n = std::max(a.size(), b.size());
  Items res;
  for (size_t i = 0; i < n; ++i) res.push_back(mask[i % mask.size()] ? a[i % a.size()] : b[i % b.size()]);
  out = res;
  return true;
}

bool SteppedSeries(double start, const std::vector<double>& steps, int count, std::vector<double>& out) {
  if (count < 0 || steps.empty() || !Finite(start)) return false;
  for (double s : steps)
    if (!Finite(s)) return false;
  std::vector<double> res;
  double x = start;
  for (int i = 0; i < count; ++i) {
    res.push_back(x);
    x += steps[static_cast<size_t>(i) % steps.size()];
  }
  out = res;
  return true;
}

bool CharSequence(const std::string& first, const std::string& last, int step, Items& out) {
  if (first.size() != 1 || last.size() != 1 || step < 1) return false;
  const int lo = static_cast<unsigned char>(first[0]);
  const int hi = static_cast<unsigned char>(last[0]);
  if (lo < 0x20 || lo > 0x7e || hi < 0x20 || hi > 0x7e) return false;
  Items res;
  if (lo <= hi) {
    for (int c = lo; c <= hi; c += step) res.push_back(std::string(1, static_cast<char>(c)));
  } else {
    for (int c = lo; c >= hi; c -= step) res.push_back(std::string(1, static_cast<char>(c)));
  }
  out = res;
  return true;
}

int KeyValueSearch(const Items& keys, const Items& values, const std::string& key, std::string& value) {
  if (keys.size() != values.size()) return 2;
  for (size_t i = 0; i < keys.size(); ++i)
    if (keys[i] == key) {
      value = values[i];
      return 0;
    }
  return 1;
}

bool TextTrim(const std::string& text, int mode, std::string& out) {
  if (mode < 0 || mode > 2) return false;
  size_t b = 0;
  if (mode != 2) b = text.find_first_not_of(kTrimSet);
  if (b == std::string::npos) {
    out.clear();
    return true;
  }
  size_t e = text.size();
  if (mode != 1) {
    const size_t last = text.find_last_not_of(kTrimSet);
    e = last == std::string::npos ? 0 : last + 1;
  }
  out = text.substr(b, e - b);
  return true;
}

Tree CleanTree(const Tree& in, bool remove_nulls, bool remove_empty) {
  Tree out;
  for (const Branch& br : in) {
    Branch nb;
    nb.path = br.path;
    for (const Item& it : br.items)
      if (it.has_value() || !remove_nulls) nb.items.push_back(it);
    if (nb.items.empty() && remove_empty) continue;
    out.push_back(nb);
  }
  return out;
}

bool MatchTree(const Tree& source, const Tree& guide, Tree& out) {
  Tree res;
  if (source.size() == 1) {
    for (const Branch& g : guide) res.push_back(Branch{g.path, source[0].items});
  } else if (source.size() == guide.size()) {
    for (size_t i = 0; i < guide.size(); ++i) res.push_back(Branch{guide[i].path, source[i].items});
  } else {
    return false;
  }
  out = res;
  return true;
}

std::vector<Item> RelativeItems(const Items& list, long long offset, bool wrap) {
  std::vector<Item> out;
  const long long n = static_cast<long long>(list.size());
  if (n == 0) return out;
  const long long shift = ((offset % n) + n) % n;
  for (long long i = 0; i < n; ++i) {
    if (wrap) {
      out.push_back(list[static_cast<size_t>((i + shift) % n)]);
    } else if (offset < -i || offset >= n - i) {
      out.push_back(std::nullopt);
    } else {
      out.push_back(list[static_cast<size_t>(i + offset)]);
    }
  }
  return out;
}

bool ColourFromFractions(double r, double g, double b, double a, Rgba& out) {
  const double ch[4] = {r, g, b, a};
  for (double x : ch)
    if (!Finite(x) || x < 0 || x > 1) return false;
  out = {Byte(r * 255), Byte(g * 255), Byte(b * 255), Byte(a * 255)};
  return true;
}

bool SplitAhsv(const Rgba& argb, double& alpha, double& hue, double& saturation, double& value) {
  if (!ValidRgba(argb)) return false;
  const double r = argb[0] / 255.0;
  const double g = argb[1] / 255.0;
  const double b = argb[2] / 255.0;
  const double hi = std::max(r, std::max(g, b));
  const double lo = std::min(r, std::min(g, b));
  const double d = hi - lo;
  double h = 0;
  if (d > 0) {
    if (hi == r) {
      h = 60 * ((g - b) / d);
      if (h < 0) h += 360;
    } else if (hi == g) {
      h = 60 * ((b - r) / d + 2);
    } else {
      h = 60 * ((r - g) / d + 4);
    }
  }
  alpha = argb[3] / 255.0;
  hue = h;
  saturation = hi == 0 ? 0 : d / hi;
  value = hi;
  return true;
}

bool BlendColours(const Rgba& c1, const Rgba& c2, double t, Rgba& out) {
  if (!ValidRgba(c1) || !ValidRgba(c2) || !Finite(t) || t < 0 || t > 1) return false;
  out = {Mix(c1[0], c2[0], t), Mix(c1[1], c2[1], t), Mix(c1[2], c2[2], t), Mix(c1[3], c2[3], t)};
  return true;
}

}  // namespace dino8::kernel::gh_censusonehundredten
