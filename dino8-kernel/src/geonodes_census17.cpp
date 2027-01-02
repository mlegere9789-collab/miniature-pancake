#include "dino8/kernel/geonodes_census17.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace dino8::kernel::geonodes_census17 {
namespace {

constexpr long long kMostCopies = 1000000LL;  // a safety limit of this implementation on the output of DuplicateElements, not a fact of the node
constexpr double kDefaultTilt = 0.0;
constexpr double kDefaultNurbsWeight = 1.0;
constexpr int kDefaultNurbsOrder = 4;
constexpr int kDefaultSplineResolution = 12;

void CheckSize(std::size_t got, std::size_t want, const char* what) {
  if (got != want) throw std::invalid_argument(what);
}

// Reads an attribute that may be absent: the stored values when present (one per element), else `count` copies of the fallback.
template <typename T>
std::vector<T> ReadOrFallback(bool present, const std::vector<T>& stored, std::size_t count, T fallback) {
  if (!present) return std::vector<T>(count, fallback);
  CheckSize(stored.size(), count, "one stored value per element");
  return stored;
}

// Writes `value` into the selected elements of an attribute that may be absent (absent: every element starts at the fallback).
template <typename T>
std::vector<T> WriteSelected(bool present, const std::vector<T>& stored, const std::vector<char>& selection, const std::vector<T>& value, T fallback) {
  const std::size_t n = selection.size();
  std::vector<T> out = ReadOrFallback(present, stored, n, fallback);
  CheckSize(value.size(), n, "one value per element");
  for (std::size_t i = 0; i < n; ++i)
    if (selection[i] != 0) out[i] = value[i];
  return out;
}

// '*' stands for any run of characters (possibly none); every other character stands for itself.
bool WildcardMatches(const std::string& pattern, const std::string& text) {
  std::size_t p = 0, t = 0, star = std::string::npos, resume = 0;
  while (t < text.size()) {
    if (p < pattern.size() && pattern[p] == '*') {
      star = p++;
      resume = t;
    } else if (p < pattern.size() && pattern[p] == text[t]) {
      ++p;
      ++t;
    } else if (star != std::string::npos) {
      p = star + 1;
      t = ++resume;
    } else {
      return false;
    }
  }
  while (p < pattern.size() && pattern[p] == '*') ++p;
  return p == pattern.size();
}

std::size_t IndexOfName(const std::vector<std::string>& names, const std::string& name) {
  for (std::size_t i = 0; i < names.size(); ++i)
    if (names[i] == name) return i;
  return names.size();
}

void CheckTable(const NamedAttributeTable& table, std::size_t count) {
  CheckSize(table.columns.size(), table.names.size(), "one column per name");
  for (const auto& col : table.columns) CheckSize(col.size(), count, "every column needs one value per element");
}

}  // namespace

// Seconds are the frame divided by the frames per second, where the rate is fps / fps_base; the frame comes back unchanged. A rate or base that
// is not a positive finite number, or a frame that is not finite, is refused.
SceneClock SceneTimeAt(double frame, double fps, double fps_base) {
  if (!std::isfinite(frame) || !std::isfinite(fps) || !std::isfinite(fps_base) || fps <= 0.0 || fps_base <= 0.0) throw std::invalid_argument("scene time needs a finite frame and a positive rate");
  SceneClock c;
  c.frame = frame;
  c.seconds = frame * fps_base / fps;
  return c;
}

// One vertex per entry of next_vertex. For every start vertex in ascending order a path begins at it and moves from each vertex v to
// next_vertex[v]; it stops at v when next_vertex[v] is v, lies outside the vertex range, or is a vertex the path already holds. A path with a
// single vertex makes no curve. A start list of another length than next_vertex is refused.
std::vector<std::vector<int>> EdgePathsToCurves(const std::vector<int>& next_vertex, const std::vector<char>& start) {
  const int n = static_cast<int>(next_vertex.size());
  CheckSize(start.size(), next_vertex.size(), "one start flag per vertex");
  std::vector<std::vector<int>> out;
  for (int s = 0; s < n; ++s) {
    if (start[s] == 0) continue;
    std::vector<int> path{s};
    std::vector<bool> held(next_vertex.size(), false);
    held[s] = true;
    int v = s;
    while (true) {
      const int w = next_vertex[v];
      if (w == v || w < 0 || w >= n || held[w]) break;
      path.push_back(w);
      held[w] = true;
      v = w;
    }
    if (path.size() >= 2) out.push_back(path);
  }
  return out;
}

// Each selected element is copied `amount` times (a negative amount counts as 0), the copies of one element together and the elements in
// their order; an unselected element leaves no copy. copy counts 0, 1, ... within one source. More than 1000000 output elements (a limit of this implementation), or a
// selection and amount list of different lengths, are refused.
Duplicated DuplicateElements(const std::vector<char>& selection, const std::vector<int>& amount) {
  CheckSize(amount.size(), selection.size(), "one amount per element");
  long long total = 0;
  for (std::size_t i = 0; i < selection.size(); ++i)
    if (selection[i] != 0) total += std::max(amount[i], 0);
  if (total > kMostCopies) throw std::invalid_argument("too many copies");
  Duplicated out;
  for (std::size_t i = 0; i < selection.size(); ++i) {
    if (selection[i] == 0) continue;
    for (int k = 0; k < amount[i]; ++k) {
      out.source.push_back(static_cast<int>(i));
      out.copy.push_back(k);
    }
  }
  return out;
}

// The names that the pattern does not match, in their order. See WildcardMatches for the pattern; an empty pattern matches no name.
std::vector<std::string> RemoveNamedAttributes(const std::vector<std::string>& names, const std::string& pattern) {
  std::vector<std::string> out;
  for (const std::string& n : names)
    if (pattern.empty() || !WildcardMatches(pattern, n)) out.push_back(n);
  return out;
}

// The attribute called `from` takes the name `to`, keeping its place in the list. Nothing changes when `from` is absent, when `to` is already
// taken by another attribute, when the two names are equal, or when either name is empty.
std::vector<std::string> RenameAttribute(const std::vector<std::string>& names, const std::string& from, const std::string& to) {
  std::vector<std::string> out = names;
  if (from.empty() || to.empty() || from == to) return out;
  const std::size_t at = IndexOfName(names, from);
  if (at == names.size() || IndexOfName(names, to) != names.size()) return out;
  out[at] = to;
  return out;
}

// The stored column of that name when there is one (exists true), else `count` copies of the fallback (exists false). Every column of the table
// must have `count` values.
NamedAttribute NamedAttributeField(const NamedAttributeTable& table, const std::string& name, std::size_t count, double fallback) {
  CheckTable(table, count);
  NamedAttribute out;
  const std::size_t at = IndexOfName(table.names, name);
  out.exists = at != table.names.size();
  out.values = out.exists ? table.columns[at] : std::vector<double>(count, fallback);
  return out;
}

// The column of that name after the store: its stored values (0 for every element when the name is new) with the selected elements replaced
// by value. An empty name is refused.
std::vector<double> StoreNamedAttribute(const NamedAttributeTable& table, const std::string& name, const std::vector<char>& selection, const std::vector<double>& value) {
  if (name.empty()) throw std::invalid_argument("an attribute needs a name");
  CheckTable(table, selection.size());
  const std::size_t at = IndexOfName(table.names, name);
  const bool exists = at != table.names.size();
  return WriteSelected<double>(exists, exists ? table.columns[at] : std::vector<double>(), selection, value, 0.0);
}

// Curve fields: the stored values when the attribute is present, else the default of that attribute for every element
// (tilt 0, NURBS weight 1, NURBS order 4, spline resolution 12).
std::vector<double> CurveTiltField(bool present, const std::vector<double>& stored, std::size_t count) {
  return ReadOrFallback<double>(present, stored, count, kDefaultTilt);
}
std::vector<double> NurbsWeightField(bool present, const std::vector<double>& stored, std::size_t count) {
  return ReadOrFallback<double>(present, stored, count, kDefaultNurbsWeight);
}
std::vector<int> NurbsOrderField(bool present, const std::vector<int>& stored, std::size_t count) {
  return ReadOrFallback<int>(present, stored, count, kDefaultNurbsOrder);
}
std::vector<int> SplineResolutionField(bool present, const std::vector<int>& stored, std::size_t count) {
  return ReadOrFallback<int>(present, stored, count, kDefaultSplineResolution);
}

// The selected elements take their value; the others keep the stored value, or the attribute's default when it is absent (tilt 0, weight 1).
std::vector<double> SetCurveTilt(bool present, const std::vector<double>& stored, const std::vector<char>& selection, const std::vector<double>& value) {
  return WriteSelected<double>(present, stored, selection, value, kDefaultTilt);
}
std::vector<double> SetNurbsWeight(bool present, const std::vector<double>& stored, const std::vector<char>& selection, const std::vector<double>& value) {
  return WriteSelected<double>(present, stored, selection, value, kDefaultNurbsWeight);
}

// Smooth shading is the opposite of a sharp flag. Flags that are absent mean every element is smooth (1).
std::vector<char> SmoothField(bool present, const std::vector<char>& sharp, std::size_t count) {
  std::vector<char> out = ReadOrFallback<char>(present, sharp, count, 0);
  for (char& f : out) f = f == 0 ? 1 : 0;
  return out;
}

// The sharp flags after the node: a selected element is sharp exactly when its smooth value is 0; the others keep their flag (0 when absent).
std::vector<char> SetShadeSmooth(bool present, const std::vector<char>& sharp, const std::vector<char>& selection, const std::vector<char>& smooth) {
  std::vector<char> out = ReadOrFallback<char>(present, sharp, selection.size(), 0);
  for (char& f : out) f = f != 0 ? 1 : 0;
  CheckSize(smooth.size(), selection.size(), "one smooth value per element");
  for (std::size_t i = 0; i < selection.size(); ++i)
    if (selection[i] != 0) out[i] = smooth[i] == 0 ? 1 : 0;
  return out;
}

// Delimiter-separated text in the usual quoted form. A record ends at a line break (LF or CR LF) outside quotes; a field starting with '"' runs to
// the next '"' that is not doubled and may hold the delimiter and line breaks, a doubled '"' being one '"'; a '"' elsewhere in a field, a character
// after a closing '"' other than the delimiter or a line break, or a quote left open at the end is refused. Lines with no characters are skipped.
// The first record is the header; every other record needs as many fields as the header or is refused. Empty text gives an empty table.
CsvTable ImportCsv(const std::string& text, char delimiter) {
  if (delimiter == '"' || delimiter == '\n' || delimiter == '\r') throw std::invalid_argument("the delimiter cannot be a quote or a line break");
  std::vector<std::vector<std::string>> records;
  std::vector<std::string> record;
  std::string field;
  bool quoted = false, closed = false, in_field = false;
  std::size_t i = 0;
  auto end_field = [&]() {
    record.push_back(field);
    field.clear();
    quoted = closed = in_field = false;
  };
  auto end_record = [&]() {
    if (in_field || !record.empty()) {
      end_field();
      records.push_back(record);
    }
    record.clear();
  };
  while (i < text.size()) {
    const char c = text[i];
    if (quoted) {
      if (c == '"') {
        if (i + 1 < text.size() && text[i + 1] == '"') {
          field += '"';
          i += 2;
          continue;
        }
        quoted = false;
        closed = true;
      } else {
        field += c;
      }
      ++i;
      continue;
    }
    if (c == delimiter) {
      end_field();
    } else if (c == '\n' || (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n')) {
      if (c == '\r') ++i;
      end_record();
    } else if (closed) {
      throw std::invalid_argument("text after a closing quote");
    } else if (c == '"') {
      if (!field.empty()) throw std::invalid_argument("a quote inside an unquoted field");
      quoted = true;
      in_field = true;
    } else {
      field += c;
      in_field = true;
    }
    ++i;
  }
  if (quoted) throw std::invalid_argument("a quote left open");
  end_record();
  CsvTable t;
  if (records.empty()) return t;
  t.header = records[0];
  for (std::size_t r = 1; r < records.size(); ++r) {
    CheckSize(records[r].size(), t.header.size(), "every record needs as many fields as the header");
    t.rows.push_back(records[r]);
  }
  return t;
}

}  // namespace dino8::kernel::geonodes_census17
