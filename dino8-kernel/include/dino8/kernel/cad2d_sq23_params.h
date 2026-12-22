#pragma once

// SQ23 drafting: named parameters whose values are formulas (header only, namespace dino8::kernel::cad2d::sq23). Dimensional constraint parameters and user variables
// share one table, the table a Parameters Manager lists. Written from ordinary arithmetic.
//  * A formula is a number (decimal point, exponent), PI, the name of another parameter, the operators + - * / ^, parentheses, unary plus and minus, and the functions
//    sqrt abs floor ceil round (one argument) and min max pow (two arguments). Names and function names are not case sensitive.
//  * Precedence from the loosest: + and - (left to right), * and / (left to right), unary minus and plus, ^ (right to left, and tighter than the unary minus, so -2^2 is -4 and
//    2^3^2 is 512). Division by 0, the square root of a negative number, a power with no real value and a result that is not finite are errors.
//  * A name starts with a letter or an underscore, continues with letters, digits and underscores, is not PI and is not the name of a function.
//  * Setting a parameter evaluates its formula, then re-evaluates every parameter that depends on it; a refusal (syntax, unknown name, loop, an error in the formula or in a
//    dependent one) changes nothing. A parameter that another one uses cannot be removed.

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace dino8::kernel::cad2d::sq23 {

enum class ParamKind { Dimensional, User };

namespace params_detail {
inline std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}
inline bool IsFunction(const std::string& lower) {
  return lower == "sqrt" || lower == "abs" || lower == "floor" || lower == "ceil" || lower == "round" || lower == "min" || lower == "max" || lower == "pow";
}
inline bool ValidName(const std::string& n) {
  if (n.empty()) return false;
  if (!(std::isalpha(static_cast<unsigned char>(n[0])) || n[0] == '_')) return false;
  for (char c : n)
    if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_')) return false;
  const std::string l = Lower(n);
  return l != "pi" && !IsFunction(l);
}

struct Eval {
  const std::string& s;
  const std::map<std::string, double>& values;  // by lower-case name
  std::set<std::string>* used;
  bool dry = false;  // only reads the names and the syntax: arithmetic errors are not reported and the results do not matter
  size_t i = 0;
  std::string err;

  void Ws() { while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i; }
  bool Fail(const std::string& m) { if (err.empty()) err = m; return false; }
  bool Eat(char c) { Ws(); if (i < s.size() && s[i] == c) { ++i; return true; } return false; }

  bool Sum(double& v) {
    if (!Product(v)) return false;
    while (true) {
      if (Eat('+')) { double r; if (!Product(r)) return false; v += r; }
      else if (Eat('-')) { double r; if (!Product(r)) return false; v -= r; }
      else return true;
    }
  }
  bool Product(double& v) {
    if (!Unary(v)) return false;
    while (true) {
      if (Eat('*')) { double r; if (!Unary(r)) return false; v *= r; }
      else if (Eat('/')) {
        double r;
        if (!Unary(r)) return false;
        if (r == 0) { if (!dry) return Fail("division by zero"); v = 0; }
        else v /= r;
      } else return true;
    }
  }
  bool Unary(double& v) {
    if (Eat('-')) { if (!Unary(v)) return false; v = -v; return true; }
    if (Eat('+')) return Unary(v);
    return Power(v);
  }
  bool Power(double& v) {
    if (!Atom(v)) return false;
    if (Eat('^')) {
      double e;
      if (!PowerOperand(e)) return false;
      if (v == 0 && e < 0) { if (!dry) return Fail("zero to a negative power"); v = 0; return true; }
      const double r = std::pow(v, e);
      if (!std::isfinite(r)) { if (!dry) return Fail("the power has no real value"); v = 0; return true; }
      v = r;
    }
    return true;
  }
  // The exponent: a (signed) power, so 2^-1 and 2^3^2 work and the power is right associative.
  bool PowerOperand(double& v) {
    if (Eat('-')) { if (!PowerOperand(v)) return false; v = -v; return true; }
    if (Eat('+')) return PowerOperand(v);
    return Power(v);
  }
  bool Atom(double& v) {
    Ws();
    if (i >= s.size()) return Fail("the formula ends too early");
    const char c = s[i];
    if (c == '(') {
      ++i;
      if (!Sum(v)) return false;
      if (!Eat(')')) return Fail("a closing bracket is missing");
      return true;
    }
    if (std::isdigit(static_cast<unsigned char>(c)) || c == '.') {
      char* end = nullptr;
      v = std::strtod(s.c_str() + i, &end);
      if (end == s.c_str() + i) return Fail("a number is expected");
      i = static_cast<size_t>(end - s.c_str());
      return true;
    }
    if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
      size_t j = i;
      while (j < s.size() && (std::isalnum(static_cast<unsigned char>(s[j])) || s[j] == '_')) ++j;
      const std::string name = Lower(s.substr(i, j - i));
      i = j;
      Ws();
      if (i < s.size() && s[i] == '(') {
        if (!IsFunction(name)) return Fail("'" + name + "' is not a function");
        ++i;
        double a = 0, b = 0;
        if (!Sum(a)) return false;
        const bool two = name == "min" || name == "max" || name == "pow";
        if (two) {
          if (!Eat(',')) return Fail(name + " needs two values");
          if (!Sum(b)) return false;
        }
        if (!Eat(')')) return Fail("a closing bracket is missing");
        if (name == "sqrt") { if (a < 0) { if (!dry) return Fail("the square root of a negative number"); a = 0; } v = std::sqrt(a); }
        else if (name == "abs") v = std::fabs(a);
        else if (name == "floor") v = std::floor(a);
        else if (name == "ceil") v = std::ceil(a);
        else if (name == "round") v = std::round(a);
        else if (name == "min") v = a < b ? a : b;
        else if (name == "max") v = a > b ? a : b;
        else {
          if (a == 0 && b < 0) { if (!dry) return Fail("zero to a negative power"); v = 0; return true; }
          v = std::pow(a, b);
          if (!std::isfinite(v)) { if (!dry) return Fail("the power has no real value"); v = 0; }
        }
        return true;
      }
      if (name == "pi") { v = 3.14159265358979323846; return true; }
      if (IsFunction(name)) return Fail("'" + name + "' needs brackets");
      const auto it = values.find(name);
      if (it == values.end()) return Fail("unknown name '" + name + "'");
      if (used) used->insert(name);
      v = it->second;
      return true;
    }
    return Fail(std::string("unexpected '") + c + "'");
  }
};
}  // namespace params_detail

struct EvalResult {
  bool ok = false;
  double value = 0;
  std::string error;
};
// The value of a formula with the given parameter values (names in lower case).
inline EvalResult EvaluateFormula(const std::string& formula, const std::map<std::string, double>& values, std::set<std::string>* used = nullptr, bool dry = false) {
  EvalResult r;
  params_detail::Eval e{formula, values, used, dry, 0, {}};
  double v = 0;
  if (!e.Sum(v)) { r.error = e.err; return r; }
  e.Ws();
  if (e.i != formula.size()) { r.error = "unexpected text after the formula"; return r; }
  if (!dry && !std::isfinite(v)) { r.error = "the result is not a finite number"; return r; }
  r.ok = true;
  r.value = v;
  return r;
}

struct ParamRow {
  std::string name;     // as first written
  std::string formula;  // as written
  double value = 0;
  ParamKind kind = ParamKind::User;
};

class ParamTable {
 public:
  // Sets (or changes) the parameter `name` to the formula; false (with the reason in `error`) leaves the table as it was. A parameter keeps its kind when it is changed.
  bool Set(const std::string& name, const std::string& formula, ParamKind kind = ParamKind::User, std::string* error = nullptr) {
    auto fail = [&](const std::string& m) { if (error) *error = m; return false; };
    if (!params_detail::ValidName(name)) return fail("'" + name + "' is not a valid name");
    const std::string key = params_detail::Lower(name);
    // Try on a copy: the new formula, then every dependent in an order that works, so a loop or an error anywhere refuses the whole change.
    std::vector<Entry> next = entries_;
    size_t idx = next.size();
    for (size_t k = 0; k < next.size(); ++k)
      if (next[k].key == key) idx = k;
    if (idx == next.size()) {
      Entry e;
      e.key = key;
      e.row.name = name;
      e.row.kind = kind;
      next.push_back(e);
    }
    next[idx].row.formula = formula;
    std::string why;
    if (!Resolve(next, why)) return fail(why);
    entries_ = next;
    return true;
  }
  bool Has(const std::string& name) const { return Find(entries_, params_detail::Lower(name)) != nullptr; }
  bool Value(const std::string& name, double& out) const {
    const Entry* e = Find(entries_, params_detail::Lower(name));
    if (!e) return false;
    out = e->row.value;
    return true;
  }
  // False when the parameter does not exist or another parameter uses it.
  bool Remove(const std::string& name) {
    const std::string key = params_detail::Lower(name);
    const Entry* e = Find(entries_, key);
    if (!e) return false;
    for (const Entry& o : entries_)
      if (o.key != key && o.uses.count(key)) return false;
    std::vector<Entry> next;
    for (const Entry& o : entries_)
      if (o.key != key) next.push_back(o);
    entries_ = next;
    return true;
  }
  // What a Parameters Manager lists: every parameter in the order it was created, with its formula and current value.
  std::vector<ParamRow> Rows() const {
    std::vector<ParamRow> out;
    for (const Entry& e : entries_) out.push_back(e.row);
    return out;
  }
  size_t Size() const { return entries_.size(); }

 private:
  struct Entry {
    std::string key;
    ParamRow row;
    std::set<std::string> uses;
  };
  static const Entry* Find(const std::vector<Entry>& v, const std::string& key) {
    for (const Entry& e : v)
      if (e.key == key) return &e;
    return nullptr;
  }
  // Evaluates all formulas, each after the ones it uses; false with a reason on a syntax error, unknown name, loop or arithmetic error.
  static bool Resolve(std::vector<Entry>& es, std::string& why) {
    // First the names each formula uses (by a dry run that only reads the syntax and the names), to know the order.
    std::map<std::string, double> probe;
    for (const Entry& e : es) probe[e.key] = 1.0;
    for (Entry& e : es) {
      e.uses.clear();
      std::set<std::string> used;
      const EvalResult r = EvaluateFormula(e.row.formula, probe, &used, true);
      if (!r.ok) { why = "formula of " + e.row.name + ": " + r.error; return false; }
      e.uses = used;
    }
    std::set<std::string> done;
    std::map<std::string, double> values;
    size_t left = es.size();
    while (left > 0) {
      bool progress = false;
      for (Entry& e : es) {
        if (done.count(e.key)) continue;
        bool ready = true;
        for (const std::string& u : e.uses)
          if (!done.count(u)) ready = false;
        if (!ready) continue;
        const EvalResult r = EvaluateFormula(e.row.formula, values);
        if (!r.ok) { why = "formula of " + e.row.name + ": " + r.error; return false; }
        e.row.value = r.value;
        values[e.key] = r.value;
        done.insert(e.key);
        --left;
        progress = true;
      }
      if (!progress) { why = "the formulas refer to each other in a loop"; return false; }
    }
    return true;
  }
  std::vector<Entry> entries_;
};

}  // namespace dino8::kernel::cad2d::sq23
