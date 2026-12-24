#include "dino8/kernel/point_text.h"
#include "dino8/kernel/shortest_text.h"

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

namespace {

// Shortest text that reads back as the same double, without an exponent for the usual magnitudes; `decimals` >= 0 gives that many digits after the point.
std::string FormatNumber(double v, int decimals) {
  char buf[400];
  if (decimals >= 0) {
    std::snprintf(buf, sizeof buf, "%.*f", decimals, v);  // floating-point std::to_chars needs macOS 13.3
    std::string t(buf);
    if (t == "-0" || (t.size() > 2 && t[0] == '-' && t.find_first_not_of("-0.") == std::string::npos)) t.erase(0, 1);
    return t;
  }
  const double a = std::fabs(v);
  const bool plain = a >= 1e-5 && a < 1e15;
  std::string t;
  if (plain) {
    // fewest decimals that read back as the same double, always in fixed notation
    for (int d = 0; d <= 40; ++d) {
      std::snprintf(buf, sizeof buf, "%.*f", d, v);
      if (std::strtod(buf, nullptr) == v || d == 40) break;
    }
    t = buf;
  } else {
    t = ShortestDoubleText(v);
  }
  if (t == "-0") t = "0";
  return t;
}

}  // namespace

Result WritePointTable(const PointTable& table, const PointTableWriteOptions& o, std::string& out, std::string* error) {
  auto fail = [&](const std::string& m) {
    if (error) *error = m;
    return Result::Failed;
  };
  if (o.delimiter != ' ' && o.delimiter != ',' && o.delimiter != ';' && o.delimiter != '\t') return fail("the delimiter must be a space, comma, semicolon or tab");
  if (o.decimals < -1 || o.decimals > 15) return fail("decimals must be -1 or 0 to 15");
  if (!(o.color_scale > 0) || !std::isfinite(o.color_scale)) return fail("color_scale must be positive");
  const int n = table.cloud.PointCount();
  if (n == 0) return fail("the table holds no points");
  bool seen[7] = {};
  const std::string letters = "XYZIRGB";
  for (char c : o.columns) {
    const size_t k = letters.find(c);
    if (k == std::string::npos) return fail(std::string("unknown column letter '") + c + "'");
    if (seen[k]) return fail(std::string("column ") + c + " is used twice");
    seen[k] = true;
  }
  if (!seen[0] || !seen[1] || !seen[2]) return fail("the columns must include X, Y and Z");
  if (seen[4] != seen[5] || seen[5] != seen[6]) return fail("the colour columns R, G and B must be all present or all absent");
  if (seen[3] && static_cast<int>(table.intensity.size()) != n) return fail("column I needs one intensity per point");
  if (seen[4] && !table.cloud.HasColors()) return fail("columns R, G and B need a cloud with colours");
  std::string text;
  if (o.header) {
    for (size_t i = 0; i < o.columns.size(); ++i) {
      if (i) text += o.delimiter;
      text += o.columns[i];
    }
    text += '\n';
  }
  for (int p = 0; p < n; ++p) {
    const Point3d pt = table.cloud.PointAt(p);
    for (size_t i = 0; i < o.columns.size(); ++i) {
      double v = 0;
      switch (o.columns[i]) {
        case 'X': v = pt.x; break;
        case 'Y': v = pt.y; break;
        case 'Z': v = pt.z; break;
        case 'I': v = table.intensity[static_cast<size_t>(p)]; break;
        case 'R': v = table.cloud.ColorAt(p).Red() * o.color_scale / 255.0; break;
        case 'G': v = table.cloud.ColorAt(p).Green() * o.color_scale / 255.0; break;
        default: v = table.cloud.ColorAt(p).Blue() * o.color_scale / 255.0; break;
      }
      if (!std::isfinite(v)) return fail("point " + std::to_string(p) + " has a number that is not finite");
      if (i) text += o.delimiter;
      text += FormatNumber(v, o.decimals);
    }
    text += '\n';
  }
  out = std::move(text);
  return Result::Ok;
}

Result WriteLeicaPts(const PointTable& table, bool with_intensity, bool with_color, std::string& out, std::string* error) {
  PointTableWriteOptions o;
  o.columns = std::string("XYZ") + (with_intensity ? "I" : "") + (with_color ? "RGB" : "");
  std::string body;
  const Result r = WritePointTable(table, o, body, error);
  if (r != Result::Ok) return r;
  out = std::to_string(table.cloud.PointCount()) + "\n" + body;
  return Result::Ok;
}

}  // namespace dino8::kernel
