#include "dino8/kernel/section_library.h"

#include <cctype>
#include <charconv>
#include <locale>
#include <sstream>
#include <cmath>
#include <cstdlib>
#include <set>

#include "dino8/kernel/csv_table.h"

namespace dino8::kernel {
namespace {

const char* const kHeader[15] = {"name", "area", "ybar", "depth", "width", "ix", "iy", "zx_top", "zx_bottom", "zx", "zy", "rx", "ry", "plastic_zx", "j"};

std::string Num(double v) {
  char buf[64];
  const auto r = std::to_chars(buf, buf + sizeof buf, v);
  std::string t(buf, r.ptr);
  return t == "-0" ? "0" : t;
}

double* Field(SectionProps& p, int i) {
  double* f[14] = {&p.area, &p.ybar, &p.depth, &p.width, &p.ix, &p.iy, &p.zx_top, &p.zx_bottom, &p.zx, &p.zy, &p.rx, &p.ry, &p.plastic_zx, &p.j};
  return f[i];
}

bool ReadNumber(const std::string& s, double& v) {
  const char* b = s.data();
  const char* e = b + s.size();
  if (b != e && *b == '+') {
    ++b;
    if (b != e && (*b == '-' || *b == '+')) return false;  // "+-1" is not a number (from_chars alone would read the "-1")
  }
  // floating-point std::from_chars is deleted in some standard libraries (libc++ before its 2023 release), so the text is read through a
  // classic-locale stream: the whole text must be consumed, and inf/nan/hex forms are refused (as std::from_chars with the default format did).
  if (b == e || std::isspace(static_cast<unsigned char>(*b))) return false;
  std::istringstream is(std::string(b, e));
  is.imbue(std::locale::classic());
  double x = 0;
  is >> x;
  if (is.fail() || !is.eof() || !std::isfinite(x)) return false;
  v = x;
  return true;
}

}  // namespace

bool SectionsToCsv(const std::vector<LibrarySection>& sections, std::string& out, std::string* error) {
  std::vector<std::vector<std::string>> rows;
  rows.push_back(std::vector<std::string>(kHeader, kHeader + 15));
  std::set<std::string> names;
  for (size_t i = 0; i < sections.size(); ++i) {
    const LibrarySection& s = sections[i];
    auto fail = [&](const std::string& m) {
      if (error) *error = "section " + std::to_string(i) + ": " + m;
      return false;
    };
    if (s.name.empty()) return fail("the name is empty");
    if (s.name.find_first_of("\r\n") != std::string::npos) return fail("the name has a line break");
    if (!names.insert(s.name).second) return fail("the name \"" + s.name + "\" occurs twice");
    if (!s.props.valid) return fail("the section is not valid");
    std::vector<std::string> row = {s.name};
    SectionProps p = s.props;
    for (int k = 0; k < 14; ++k) {
      const double v = *Field(p, k);
      if (!std::isfinite(v)) return fail(std::string("the value ") + kHeader[k + 1] + " is not finite");
      row.push_back(Num(v));
    }
    rows.push_back(std::move(row));
  }
  out = FormatCsv(rows);
  return true;
}

bool SectionsFromCsv(const std::string& text, std::vector<LibrarySection>& sections, std::string* error) {
  auto fail = [&](const std::string& m) {
    if (error) *error = m;
    return false;
  };
  const CsvTable t = ParseCsv(text);
  if (!t.bad.empty()) return fail("row " + std::to_string(t.bad[0].row) + ": " + t.bad[0].reason);
  if (t.rows.empty()) return fail("the table is empty");
  if (t.rows[0].size() != 15) return fail("the header must have the 15 columns name,area,...,j");
  for (int i = 0; i < 15; ++i)
    if (t.rows[0][static_cast<size_t>(i)] != kHeader[i]) return fail(std::string("header column ") + std::to_string(i + 1) + " must be " + kHeader[i]);
  std::vector<LibrarySection> result;
  std::set<std::string> names;
  for (size_t r = 1; r < t.rows.size(); ++r) {
    const std::string where = "row " + std::to_string(t.row_numbers[r]) + ": ";
    const auto& f = t.rows[r];
    LibrarySection s;
    s.name = f[0];
    if (s.name.empty()) return fail(where + "the name is empty");
    if (!names.insert(s.name).second) return fail(where + "the name \"" + s.name + "\" occurs twice");
    s.props.valid = true;
    for (int k = 0; k < 14; ++k) {
      double v;
      if (!ReadNumber(f[static_cast<size_t>(k) + 1], v)) return fail(where + "\"" + f[static_cast<size_t>(k) + 1] + "\" is not a finite number (" + kHeader[k + 1] + ")");
      *Field(s.props, k) = v;
    }
    if (s.props.area < 0 || s.props.depth < 0 || s.props.width < 0 || s.props.ix < 0 || s.props.iy < 0) return fail(where + "area, depth, width, ix and iy must not be negative");
    result.push_back(std::move(s));
  }
  sections = std::move(result);
  return true;
}

bool SectionLibrary::Load(const std::string& csv_text, std::string* error) {
  std::vector<LibrarySection> parsed;
  if (!SectionsFromCsv(csv_text, parsed, error)) return false;
  sections_ = std::move(parsed);
  index_.clear();
  for (size_t i = 0; i < sections_.size(); ++i) index_[sections_[i].name] = i;
  return true;
}

const SectionProps* SectionLibrary::Find(const std::string& name) const {
  const auto it = index_.find(name);
  return it == index_.end() ? nullptr : &sections_[it->second].props;
}

std::vector<std::string> SectionLibrary::Names() const {
  std::vector<std::string> n;
  for (const LibrarySection& s : sections_) n.push_back(s.name);
  return n;
}

}  // namespace dino8::kernel
