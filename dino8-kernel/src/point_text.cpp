#include "dino8/kernel/point_text.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <locale>
#include <sstream>

namespace dino8::kernel {
namespace {

std::vector<std::string> CutLines(const std::string& text) {
  std::vector<std::string> lines;
  std::string cur;
  for (char c : text) {
    if (c == '\n') {
      if (!cur.empty() && cur.back() == '\r') cur.pop_back();
      lines.push_back(cur);
      cur.clear();
    } else {
      cur += c;
    }
  }
  if (!cur.empty()) {
    if (cur.back() == '\r') cur.pop_back();
    lines.push_back(cur);
  }
  return lines;
}

bool IsBlank(char c) { return c == ' ' || c == '\t'; }

std::string Trim(const std::string& s) {
  const size_t a = s.find_first_not_of(" \t");
  if (a == std::string::npos) return "";
  const size_t b = s.find_last_not_of(" \t");
  return s.substr(a, b - a + 1);
}

bool ParseNumber(const std::string& field, double& v) {
  const char* b = field.data();
  const char* e = field.data() + field.size();
  if (*b == '+') ++b;
  if (b == e) return false;
  // from_chars (general format) accepts "inf" and "nan" spellings; a decimal number starts with a digit, a point or a minus sign followed by one of them.
  const char* d = (*b == '-') ? b + 1 : b;
  if (d == e || !((*d >= '0' && *d <= '9') || *d == '.')) return false;
  // Floating-point std::from_chars is deleted in some standard libraries (libc++ before its 2023 release): the text is read through a
  // classic-locale stream; the whole field must be consumed (hex and inf/nan forms are already excluded above).
  std::istringstream is(std::string(b, e));
  is.imbue(std::locale::classic());
  double x = std::numeric_limits<double>::quiet_NaN();
  is >> x;
  if (is.fail() || !is.eof()) return false;
  if (!std::isfinite(x)) return false;
  v = x;
  return true;
}

bool IsStartComment(const std::string& line) {
  const std::string t = Trim(line);
  return t.empty() || t[0] == '#' || (t.size() >= 2 && t[0] == '/' && t[1] == '/');
}

// Cuts a line into fields (see PointTableOptions); false when a single-character delimiter leaves an empty field.
bool SplitFields(const std::string& line, char delimiter, std::vector<std::string>& out) {  // `out` is empty on entry
  if (delimiter == 0) {
    std::string cur;
    for (char c : line) {
      if (IsBlank(c)) {
        if (!cur.empty()) out.push_back(cur);
        cur.clear();
      } else {
        cur += c;
      }
    }
    if (!cur.empty()) out.push_back(cur);
    return true;
  }
  std::string cur;
  for (char c : line) {
    if (c == delimiter) {
      out.push_back(Trim(cur));
      cur.clear();
    } else {
      cur += c;
    }
  }
  out.push_back(Trim(cur));
  for (const std::string& f : out)
    if (f.empty()) return false;
  return true;
}

}  // namespace

Result ParsePointTable(const std::string& text, const PointTableOptions& o, PointTable& out, std::string* error) {
  auto fail = [&](const std::string& m) {
    if (error) *error = m;
    return Result::Failed;
  };
  const int cols[7] = {o.x, o.y, o.z, o.r, o.g, o.b, o.intensity};
  const bool any_color = o.r >= 0 || o.g >= 0 || o.b >= 0;
  if (o.x < 0 || o.y < 0 || o.z < 0) return fail("a position column is negative");
  if (any_color && (o.r < 0 || o.g < 0 || o.b < 0)) return fail("the colour columns must be all set or all unset");
  if (o.skip_lines < 0) return fail("skip_lines is negative");
  if (!(o.color_scale > 0) || !std::isfinite(o.color_scale)) return fail("color_scale must be positive");
  for (int i = 0; i < 6; ++i)
    for (int j = i + 1; j < 7; ++j)
      if (cols[i] >= 0 && cols[j] == cols[i]) return fail("a column is used twice");
  const int highest = *std::max_element(cols, cols + 7);
  PointTable t;
  const std::vector<std::string> lines = CutLines(text);
  std::vector<ON_Color> colors;
  for (size_t li = static_cast<size_t>(o.skip_lines); li < lines.size(); ++li) {
    const std::string& line = lines[li];
    if (o.skip_comments && IsStartComment(line)) continue;
    const std::string where = "line " + std::to_string(li + 1) + ": ";
    std::vector<std::string> f;
    if (!SplitFields(line, o.delimiter, f)) return fail(where + "an empty field");
    if (static_cast<int>(f.size()) <= highest) return fail(where + "too few fields");
    double v[7] = {};
    for (int i = 0; i < 7; ++i) {
      if (cols[i] < 0) continue;
      if (!ParseNumber(f[static_cast<size_t>(cols[i])], v[i])) return fail(where + "field " + std::to_string(cols[i] + 1) + " is not a finite number");
    }
    t.cloud.AppendPoint(Point3d(v[0], v[1], v[2]));
    if (any_color) {
      int c[3];
      for (int k = 0; k < 3; ++k) {
        const double q = v[3 + k];
        if (q < 0 || q > o.color_scale) return fail(where + "a colour value is outside 0 to the colour scale");
        c[k] = static_cast<int>(std::floor(q * 255.0 / o.color_scale + 0.5));
      }
      colors.push_back(ON_Color(c[0], c[1], c[2]));
    }
    if (o.intensity >= 0) t.intensity.push_back(v[6]);
  }
  if (t.cloud.PointCount() == 0) return fail("the text holds no points");
  if (any_color) t.cloud.SetColors(colors);
  out = std::move(t);
  return Result::Ok;
}

Result ParseLeicaPts(const std::string& text, PointTable& out, std::string* error) {
  auto fail = [&](const std::string& m) {
    if (error) *error = m;
    return Result::Failed;
  };
  const std::vector<std::string> lines = CutLines(text);
  PointTable t;
  std::vector<ON_Color> colors;
  size_t li = 0;
  int layout = 0;  // fields per point line, fixed by the first point
  auto next_nonblank = [&]() {
    while (li < lines.size() && Trim(lines[li]).empty()) ++li;
    return li < lines.size();
  };
  while (next_nonblank()) {
    const std::string where = "line " + std::to_string(li + 1) + ": ";
    std::vector<std::string> head;
    SplitFields(lines[li], 0, head);
    double cnt = std::numeric_limits<double>::quiet_NaN();
    if (head.size() != 1 || !ParseNumber(head[0], cnt) || cnt != std::floor(cnt) || cnt < 1 || cnt > 2147483647.0) return fail(where + "expected a positive integer point count");
    ++li;
    ++t.scans;
    const long long n = static_cast<long long>(cnt);
    for (long long k = 0; k < n; ++k) {
      if (!next_nonblank()) return fail("the file ends before the declared " + std::to_string(n) + " points of scan " + std::to_string(t.scans));
      const std::string at = "line " + std::to_string(li + 1) + ": ";
      std::vector<std::string> f;
      SplitFields(lines[li], 0, f);
      if (layout == 0) {
        if (f.size() != 3 && f.size() != 4 && f.size() != 6 && f.size() != 7) return fail(at + "a point line has 3, 4, 6 or 7 fields");
        layout = static_cast<int>(f.size());
      }
      if (static_cast<int>(f.size()) != layout) return fail(at + "a point line does not have the field count of the first point");
      double v[7] = {};
      for (size_t i = 0; i < f.size(); ++i)
        if (!ParseNumber(f[i], v[i])) return fail(at + "field " + std::to_string(i + 1) + " is not a finite number");
      t.cloud.AppendPoint(Point3d(v[0], v[1], v[2]));
      size_t next = 3;
      if (layout == 4 || layout == 7) t.intensity.push_back(v[next++]);
      if (layout == 6 || layout == 7) {
        int c[3];
        for (int q = 0; q < 3; ++q) {
          const double w = v[next + static_cast<size_t>(q)];
          if (w < 0 || w > 255 || w != std::floor(w)) return fail(at + "a colour value is not an integer from 0 to 255");
          c[q] = static_cast<int>(w);
        }
        colors.push_back(ON_Color(c[0], c[1], c[2]));
      }
      ++li;
    }
  }
  if (t.scans == 0) return fail("the text holds no scan");
  if (!colors.empty()) t.cloud.SetColors(colors);
  out = std::move(t);
  return Result::Ok;
}

}  // namespace dino8::kernel
