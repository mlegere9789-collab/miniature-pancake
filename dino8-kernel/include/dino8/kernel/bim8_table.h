// Table cells with formulas and data formats (header only, namespace dino8::kernel::bim8). Written from spreadsheet arithmetic; nothing here
// is taken from a vendor binary or help text.
//
// A cell holds nothing, a number, text or a formula (content that starts with "="). Formulas: numbers, cell references (column letters A..Z and a row
// number, e.g. B7), + - * / with the usual precedence, unary minus, parentheses and the functions SUM, AVERAGE and COUNT (any letter case) over ranges
// ("A1:C3", corners in any order), single cells and expressions, separated by commas. A formula result is recomputed from the cells when it is read.
// Empty cells are 0 in arithmetic; a text cell in arithmetic is an error. SUM adds the numbers of its arguments and skips text and empty cells; COUNT
// counts the cells that hold a number; AVERAGE is their SUM / COUNT. Errors: "#DIV/0" (divide by zero, AVERAGE of no number), "#REF" (outside the
// table), "#NAME" (unknown function), "#SYNTAX", "#VALUE" (text in arithmetic), "#CYCLE" (a cell that depends on itself); an error in an operand is the result.
// Data types: general (shortest text of up to 10 digits), decimal number with a decimal count, angle (degrees with a decimal count and the degree sign),
// date (the number is a day count, 25569 being 1970-01-01, written with a pattern of yyyy, yy, MMM, MM, dd) and text.
#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace dino8 {
namespace kernel {
namespace bim8 {

struct CellValue {
  enum Kind { Empty, Number, Text, Error } kind = Empty;
  double num = 0.0;
  std::string text;  // text, or the error code
};

enum class CellType { General, Decimal, Angle, Date, Text };
struct CellFormat {
  CellType type = CellType::General;
  int decimals = 2;                         // decimal and angle: 0..8
  std::string date_pattern = "yyyy-MM-dd";
};

class Table {
 public:
  Table(int rows, int cols) : rows_(rows), cols_(cols) {}

  // Sets the content of a cell ("B7"); false for a reference outside the table. A number is typed as a number; "=..." as a formula; anything else as text.
  bool Set(const std::string& ref, const std::string& content) {
    int r, c;
    if (!ParseRef(ref, r, c)) return false;
    if (content.empty()) cells_.erase(Key(r, c));
    else cells_[Key(r, c)] = content;
    return true;
  }
  bool SetFormat(const std::string& ref, const CellFormat& f) {
    int r, c;
    if (!ParseRef(ref, r, c)) return false;
    if (f.decimals < 0 || f.decimals > 8 || f.date_pattern.empty()) return false;
    fmt_[Key(r, c)] = f;
    return true;
  }
  CellValue Value(const std::string& ref) const {
    int r, c;
    if (!ParseRef(ref, r, c)) return Err("#REF");
    std::set<long long> stack;
    return Eval(r, c, stack);
  }
  // The text shown for a cell with its data format.
  std::string Display(const std::string& ref) const {
    int r, c;
    if (!ParseRef(ref, r, c)) return "#REF";
    const CellValue v = Value(ref);
    if (v.kind == CellValue::Empty) return std::string();
    if (v.kind == CellValue::Error || v.kind == CellValue::Text) return v.text;
    auto it = fmt_.find(Key(r, c));
    const CellFormat f = it == fmt_.end() ? CellFormat() : it->second;
    char b[96];
    switch (f.type) {
      case CellType::Decimal: std::snprintf(b, sizeof b, "%.*f", f.decimals, v.num); return Clean(b);
      case CellType::Angle: std::snprintf(b, sizeof b, "%.*f", f.decimals, v.num); return Clean(b) + "\xC2\xB0";
      case CellType::Date: return DateText(v.num, f.date_pattern);
      case CellType::Text: case CellType::General: default: std::snprintf(b, sizeof b, "%.10g", v.num); return b;
    }
  }

 private:
  int rows_, cols_;
  std::map<long long, std::string> cells_;
  std::map<long long, CellFormat> fmt_;

  static long long Key(int r, int c) { return static_cast<long long>(r) * 1000 + c; }
  static CellValue Err(const char* code) { CellValue v; v.kind = CellValue::Error; v.text = code; return v; }
  static CellValue Num(double d) { CellValue v; v.kind = CellValue::Number; v.num = d; return v; }
  static std::string Clean(std::string s) {
    if (s.find_first_not_of("-0.") == std::string::npos && !s.empty() && s[0] == '-') s.erase(0, 1);
    return s;
  }

  bool ParseRef(const std::string& s, int& r, int& c) const {
    if (s.size() < 2) return false;
    const char col = s[0];
    if (col < 'A' || col > 'Z') return false;
    int row = 0;
    for (size_t i = 1; i < s.size(); ++i) {
      if (s[i] < '0' || s[i] > '9') return false;
      row = row * 10 + (s[i] - '0');
      if (row > 100000) return false;
    }
    if (row < 1 || row > rows_ || (col - 'A') >= cols_) return false;
    r = row - 1;
    c = col - 'A';
    return true;
  }

  static std::string DateText(double serial, const std::string& pattern) {
    // Days since 1970-01-01 to a civil date.
    long long z = static_cast<long long>(std::floor(serial)) - 25569 + 719468;
    const long long era = (z >= 0 ? z : z - 146096) / 146097;
    const long long doe = z - era * 146097;
    const long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const long long mp = (5 * doy + 2) / 153;
    const int d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    const int m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    const long long y = yoe + era * 400 + (m <= 2);
    static const char* names[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    std::string out;
    char b[32];
    for (size_t i = 0; i < pattern.size();) {
      if (pattern.compare(i, 4, "yyyy") == 0) { std::snprintf(b, sizeof b, "%04lld", y); out += b; i += 4; }
      else if (pattern.compare(i, 2, "yy") == 0) { std::snprintf(b, sizeof b, "%02lld", ((y % 100) + 100) % 100); out += b; i += 2; }
      else if (pattern.compare(i, 3, "MMM") == 0) { out += names[m - 1]; i += 3; }
      else if (pattern.compare(i, 2, "MM") == 0) { std::snprintf(b, sizeof b, "%02d", m); out += b; i += 2; }
      else if (pattern.compare(i, 2, "dd") == 0) { std::snprintf(b, sizeof b, "%02d", d); out += b; i += 2; }
      else { out += pattern[i]; ++i; }
    }
    return out;
  }

  CellValue Eval(int r, int c, std::set<long long>& stack) const {
    auto it = cells_.find(Key(r, c));
    if (it == cells_.end()) return CellValue();
    const std::string& s = it->second;
    if (s[0] != '=') {
      char* end = nullptr;
      const double d = std::strtod(s.c_str(), &end);
      if (end != s.c_str() && *end == '\0' && s.find_first_not_of("0123456789+-.eE") == std::string::npos && std::isfinite(d)) return Num(d);
      CellValue v; v.kind = CellValue::Text; v.text = s; return v;
    }
    if (!stack.insert(Key(r, c)).second) return Err("#CYCLE");
    Parser p{this, s, 1, &stack};
    CellValue v = p.Expression();
    p.SkipBlanks();
    if (v.kind != CellValue::Error && p.pos != s.size()) v = Err("#SYNTAX");
    stack.erase(Key(r, c));
    return v;
  }

  struct Parser {
    const Table* t;
    const std::string& s;
    size_t pos;
    std::set<long long>* stack;

    void SkipBlanks() { while (pos < s.size() && s[pos] == ' ') ++pos; }
    CellValue Expression() {
      CellValue l = Term();
      for (;;) {
        SkipBlanks();
        if (pos >= s.size() || (s[pos] != '+' && s[pos] != '-')) return l;
        const char op = s[pos++];
        CellValue r = Term();
        l = Arith(l, r, op);
      }
    }
    CellValue Term() {
      CellValue l = Factor();
      for (;;) {
        SkipBlanks();
        if (pos >= s.size() || (s[pos] != '*' && s[pos] != '/')) return l;
        const char op = s[pos++];
        CellValue r = Factor();
        l = Arith(l, r, op);
      }
    }
    static double AsNum(const CellValue& v) { return v.kind == CellValue::Number ? v.num : 0.0; }
    static CellValue Arith(const CellValue& a, const CellValue& b, char op) {
      if (a.kind == CellValue::Error) return a;
      if (b.kind == CellValue::Error) return b;
      if (a.kind == CellValue::Text || b.kind == CellValue::Text) return Err("#VALUE");
      const double x = AsNum(a), y = AsNum(b);
      switch (op) {
        case '+': return Num(x + y);
        case '-': return Num(x - y);
        case '*': return Num(x * y);
        default: return y == 0.0 ? Err("#DIV/0") : Num(x / y);
      }
    }
    CellValue Factor() {
      SkipBlanks();
      if (pos >= s.size()) return Err("#SYNTAX");
      if (s[pos] == '-') {
        ++pos;
        CellValue v = Factor();
        if (v.kind == CellValue::Error) return v;
        if (v.kind == CellValue::Text) return Err("#VALUE");
        return Num(-AsNum(v));
      }
      if (s[pos] == '(') {
        ++pos;
        CellValue v = Expression();
        SkipBlanks();
        if (v.kind == CellValue::Error) return v;
        if (pos >= s.size() || s[pos] != ')') return Err("#SYNTAX");
        ++pos;
        return v;
      }
      if ((s[pos] >= '0' && s[pos] <= '9') || s[pos] == '.') {
        char* end = nullptr;
        const double d = std::strtod(s.c_str() + pos, &end);
        const size_t used = static_cast<size_t>(end - (s.c_str() + pos));
        if (used == 0) return Err("#SYNTAX");
        pos += used;
        return Num(d);
      }
      if (std::isalpha(static_cast<unsigned char>(s[pos]))) {
        size_t q = pos;
        while (q < s.size() && std::isalpha(static_cast<unsigned char>(s[q]))) ++q;
        const std::string word = s.substr(pos, q - pos);
        if (q < s.size() && s[q] == '(') {
          pos = q + 1;
          return Function(word);
        }
        // a cell reference: one capital letter and digits
        size_t e = q;
        while (e < s.size() && std::isdigit(static_cast<unsigned char>(s[e]))) ++e;
        const std::string ref = s.substr(pos, e - pos);
        int r, c;
        if (word.size() != 1 || e == q) return Err("#SYNTAX");
        pos = e;
        if (!t->ParseRef(ref, r, c)) return Err("#REF");
        return t->Eval(r, c, *stack);
      }
      return Err("#SYNTAX");
    }
    // Reads "A1" at pos, optionally ":B3"; returns false when there is no reference at pos.
    bool RefAt(size_t at, int& r, int& c, size_t& end) {
      if (at >= s.size() || s[at] < 'A' || s[at] > 'Z') return false;
      size_t e = at + 1;
      while (e < s.size() && std::isdigit(static_cast<unsigned char>(s[e]))) ++e;
      if (e == at + 1) return false;
      if (e < s.size() && std::isalpha(static_cast<unsigned char>(s[e]))) return false;
      end = e;
      return t->ParseRef(s.substr(at, e - at), r, c) ? true : (r = c = -1, true);
    }
    CellValue Function(const std::string& name) {
      std::string up;
      for (char ch : name) up += static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
      const bool is_sum = up == "SUM", is_avg = up == "AVERAGE", is_count = up == "COUNT";
      if (!is_sum && !is_avg && !is_count) {
        // still consume the argument list so a bad name is reported as a name error
        return Err("#NAME");
      }
      double sum = 0.0;
      long long count = 0;
      SkipBlanks();
      bool first = true;
      for (;;) {
        SkipBlanks();
        if (pos < s.size() && s[pos] == ')' && first) { ++pos; break; }
        first = false;
        int r1 = 0, c1 = 0, r2 = 0, c2 = 0;
        size_t e1 = 0, e2 = 0;
        if (RefAt(pos, r1, c1, e1) && e1 < s.size() && s[e1] == ':' && RefAt(e1 + 1, r2, c2, e2)) {
          if (r1 < 0 || r2 < 0) return Err("#REF");
          for (int r = std::min(r1, r2); r <= std::max(r1, r2); ++r)
            for (int c = std::min(c1, c2); c <= std::max(c1, c2); ++c) {
              const CellValue v = t->Eval(r, c, *stack);
              if (v.kind == CellValue::Error) return v;
              if (v.kind == CellValue::Number) { sum += v.num; ++count; }
            }
          pos = e2;
        } else {
          const CellValue v = Expression();
          if (v.kind == CellValue::Error) return v;
          if (v.kind == CellValue::Text) return Err("#VALUE");
          if (v.kind == CellValue::Number) { sum += v.num; ++count; }
        }
        SkipBlanks();
        if (pos < s.size() && s[pos] == ',') { ++pos; continue; }
        if (pos < s.size() && s[pos] == ')') { ++pos; break; }
        return Err("#SYNTAX");
      }
      if (is_count) return Num(static_cast<double>(count));
      if (is_sum) return Num(sum);
      return count == 0 ? Err("#DIV/0") : Num(sum / static_cast<double>(count));
    }
  };
};

}  // namespace bim8
}  // namespace kernel
}  // namespace dino8
