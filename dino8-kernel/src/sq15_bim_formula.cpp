#include "dino8/kernel/sq15_bim_formula.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <sstream>
#include <memory>
#include <set>

namespace dino8::kernel::sq15 {

namespace {
constexpr double kPi = 3.14159265358979323846;

struct EvalError {
  std::string msg;
};
[[noreturn]] void Fail(const std::string& m) { throw EvalError{m}; }

std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Lexer
enum class Tok { Num, Str, Ident, Op, End };
struct Token {
  Tok type = Tok::End;
  std::string text;
  double num = 0;
  Dim dim = Dim::Number;
};

bool UnitScale(const std::string& u, double& scale, Dim& dim) {
  if (u == "mm") { scale = 0.001; dim = Dim::Length; return true; }
  if (u == "cm") { scale = 0.01; dim = Dim::Length; return true; }
  if (u == "m") { scale = 1.0; dim = Dim::Length; return true; }
  if (u == "km") { scale = 1000.0; dim = Dim::Length; return true; }
  if (u == "m2") { scale = 1.0; dim = Dim::Area; return true; }
  if (u == "m3") { scale = 1.0; dim = Dim::Volume; return true; }
  if (u == "deg") { scale = kPi / 180.0; dim = Dim::Angle; return true; }
  if (u == "rad") { scale = 1.0; dim = Dim::Angle; return true; }
  return false;
}

std::vector<Token> Lex(const std::string& s) {
  std::vector<Token> out;
  size_t i = 0;
  const size_t n = s.size();
  while (i < n) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    if (std::isspace(c)) { ++i; continue; }
    if (std::isdigit(c) || (c == '.' && i + 1 < n && std::isdigit(static_cast<unsigned char>(s[i + 1])))) {
      size_t j = i;
      while (j < n && std::isdigit(static_cast<unsigned char>(s[j]))) ++j;
      if (j < n && s[j] == '.') {
        ++j;
        while (j < n && std::isdigit(static_cast<unsigned char>(s[j]))) ++j;
      }
      if (j < n && (s[j] == 'e' || s[j] == 'E')) {
        size_t k = j + 1;
        if (k < n && (s[k] == '+' || s[k] == '-')) ++k;
        if (k < n && std::isdigit(static_cast<unsigned char>(s[k]))) {
          while (k < n && std::isdigit(static_cast<unsigned char>(s[k]))) ++k;
          j = k;
        }
      }
      Token t;
      t.type = Tok::Num;
      t.num = std::strtod(s.substr(i, j - i).c_str(), nullptr);
      size_t u = j;
      while (u < n && std::isalnum(static_cast<unsigned char>(s[u]))) ++u;
      if (u > j) {
        double scale = 1;
        if (!UnitScale(s.substr(j, u - j), scale, t.dim)) Fail("unknown unit: " + s.substr(j, u - j));
        t.num *= scale;
      }
      out.push_back(t);
      i = u;
      continue;
    }
    if (std::isalpha(c) || c == '_') {
      size_t j = i;
      while (j < n && (std::isalnum(static_cast<unsigned char>(s[j])) || s[j] == '_')) ++j;
      Token t;
      t.type = Tok::Ident;
      t.text = s.substr(i, j - i);
      out.push_back(t);
      i = j;
      continue;
    }
    if (c == '"') {
      std::string text;
      size_t j = i + 1;
      bool closed = false;
      while (j < n) {
        if (s[j] == '"') {
          if (j + 1 < n && s[j + 1] == '"') { text += '"'; j += 2; continue; }
          closed = true;
          ++j;
          break;
        }
        text += s[j++];
      }
      if (!closed) Fail("unterminated text");
      Token t;
      t.type = Tok::Str;
      t.text = text;
      out.push_back(t);
      i = j;
      continue;
    }
    Token t;
    t.type = Tok::Op;
    if ((c == '<' || c == '>') && i + 1 < n && s[i + 1] == '=') { t.text = s.substr(i, 2); i += 2; }
    else if (c == '<' && i + 1 < n && s[i + 1] == '>') { t.text = "<>"; i += 2; }
    else if (std::string("+-*/^(),<>=").find(static_cast<char>(c)) != std::string::npos) { t.text = std::string(1, static_cast<char>(c)); ++i; }
    else Fail(std::string("unexpected character: ") + static_cast<char>(c));
    out.push_back(t);
  }
  out.push_back(Token{});
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Parser
struct Node;
using NodeP = std::unique_ptr<Node>;
struct Node {
  enum class Kind { Const, Var, Unary, Binary, Call } kind = Kind::Const;
  std::string name;  // operator, variable or function name
  Value value;
  std::vector<NodeP> kids;
};

class Parser {
 public:
  explicit Parser(std::vector<Token> t) : t_(std::move(t)) {}
  NodeP ParseAll() {
    NodeP e = Cmp();
    if (t_[p_].type != Tok::End) Fail("unexpected token: " + Describe(t_[p_]));
    return e;
  }

 private:
  std::vector<Token> t_;
  size_t p_ = 0;
  static std::string Describe(const Token& t) { return t.type == Tok::Num ? "number" : t.text; }
  bool IsOp(const char* o) const { return t_[p_].type == Tok::Op && t_[p_].text == o; }
  NodeP Bin(const std::string& op, NodeP a, NodeP b) {
    auto n = std::make_unique<Node>();
    n->kind = Node::Kind::Binary;
    n->name = op;
    n->kids.push_back(std::move(a));
    n->kids.push_back(std::move(b));
    return n;
  }
  NodeP Cmp() {
    NodeP a = Add();
    while (t_[p_].type == Tok::Op && (t_[p_].text == "<" || t_[p_].text == "<=" || t_[p_].text == ">" || t_[p_].text == ">=" || t_[p_].text == "=" || t_[p_].text == "<>")) {
      const std::string op = t_[p_++].text;
      a = Bin(op, std::move(a), Add());
    }
    return a;
  }
  NodeP Add() {
    NodeP a = Mul();
    while (IsOp("+") || IsOp("-")) {
      const std::string op = t_[p_++].text;
      a = Bin(op, std::move(a), Mul());
    }
    return a;
  }
  NodeP Mul() {
    NodeP a = Unary();
    while (IsOp("*") || IsOp("/")) {
      const std::string op = t_[p_++].text;
      a = Bin(op, std::move(a), Unary());
    }
    return a;
  }
  NodeP Unary() {
    if (IsOp("-") || IsOp("+")) {
      const std::string op = t_[p_++].text;
      auto n = std::make_unique<Node>();
      n->kind = Node::Kind::Unary;
      n->name = op;
      n->kids.push_back(Unary());
      return n;
    }
    return Pow();
  }
  NodeP Pow() {
    NodeP a = Primary();
    if (IsOp("^")) {
      ++p_;
      return Bin("^", std::move(a), Unary());
    }
    return a;
  }
  NodeP Primary() {
    const Token t = t_[p_];
    if (t.type == Tok::Num) {
      ++p_;
      auto n = std::make_unique<Node>();
      n->value = Value::Num(t.num, t.dim);
      return n;
    }
    if (t.type == Tok::Str) {
      ++p_;
      auto n = std::make_unique<Node>();
      n->value = Value::Txt(t.text);
      return n;
    }
    if (t.type == Tok::Ident) {
      ++p_;
      auto n = std::make_unique<Node>();
      n->name = t.text;
      if (IsOp("(")) {
        ++p_;
        n->kind = Node::Kind::Call;
        if (!IsOp(")")) {
          n->kids.push_back(Cmp());
          while (IsOp(",")) { ++p_; n->kids.push_back(Cmp()); }
        }
        if (!IsOp(")")) Fail("missing closing parenthesis in call to " + t.text);
        ++p_;
      } else {
        n->kind = Node::Kind::Var;
      }
      return n;
    }
    if (IsOp("(")) {
      ++p_;
      NodeP e = Cmp();
      if (!IsOp(")")) Fail("missing closing parenthesis");
      ++p_;
      return e;
    }
    Fail(t.type == Tok::End ? "unexpected end of formula" : "unexpected token: " + Describe(t));
  }
};

NodeP ParseText(const std::string& s) { return Parser(Lex(s)).ParseAll(); }

// ---------------------------------------------------------------------------------------------------------------------------
// Evaluator
struct Ctx {
  const std::map<std::string, Value>* vars;
  const Tables* tables;
};

Value MakeNum(double v, Dim d) {
  if (!std::isfinite(v)) Fail("result is not a finite number");
  return Value::Num(v, d);
}

const Value& NeedNum(const Value& v) {
  if (v.kind == Value::Kind::Undefined) Fail("undefined value");
  if (v.kind != Value::Kind::Number) Fail("a number is required");
  return v;
}
bool NeedBool(const Value& v) {
  if (v.kind == Value::Kind::Undefined) Fail("undefined value");
  if (v.kind != Value::Kind::Bool) Fail("a boolean is required");
  return v.flag;
}

// Snaps a quotient that is within rounding noise of an integer onto it, so that 0.6 / 0.2 is 3 and not 2.9999999999999996.
double Snap(double q) {
  const double r = std::round(q);
  return std::fabs(q - r) <= 1e-9 * std::max(1.0, std::fabs(q)) ? r : q;
}

Value Mul(const Value& a, const Value& b) {
  NeedNum(a);
  NeedNum(b);
  Dim d;
  if (a.dim == Dim::Number) d = b.dim;
  else if (b.dim == Dim::Number) d = a.dim;
  else if (a.dim == Dim::Length && b.dim == Dim::Length) d = Dim::Area;
  else if ((a.dim == Dim::Length && b.dim == Dim::Area) || (a.dim == Dim::Area && b.dim == Dim::Length)) d = Dim::Volume;
  else Fail("these dimensions cannot be multiplied");
  return MakeNum(a.num * b.num, d);
}
Value Div(const Value& a, const Value& b) {
  NeedNum(a);
  NeedNum(b);
  if (b.num == 0) Fail("division by zero");
  Dim d;
  if (b.dim == Dim::Number) d = a.dim;
  else if (a.dim == b.dim) d = Dim::Number;
  else if (a.dim == Dim::Area && b.dim == Dim::Length) d = Dim::Length;
  else if (a.dim == Dim::Volume && b.dim == Dim::Length) d = Dim::Area;
  else if (a.dim == Dim::Volume && b.dim == Dim::Area) d = Dim::Length;
  else Fail("these dimensions cannot be divided");
  return MakeNum(a.num / b.num, d);
}
Value Power(const Value& a, const Value& b) {
  NeedNum(a);
  NeedNum(b);
  if (b.dim != Dim::Number) Fail("the exponent must be a plain number");
  Dim d = Dim::Number;
  if (a.dim != Dim::Number) {
    if (b.num == 1.0) d = a.dim;
    else if (a.dim == Dim::Length && b.num == 2.0) d = Dim::Area;
    else if (a.dim == Dim::Length && b.num == 3.0) d = Dim::Volume;
    else Fail("this power of a dimensioned value has no dimension");
  }
  const double r = std::pow(a.num, b.num);
  if (!std::isfinite(r)) Fail("power is not a finite number");
  return Value::Num(r, d);
}

Value Compare(const std::string& op, const Value& a, const Value& b) {
  if (a.kind == Value::Kind::Undefined || b.kind == Value::Kind::Undefined) Fail("undefined value");
  if (a.kind != b.kind) Fail("cannot compare values of different types");
  if (a.kind == Value::Kind::Number) {
    if (a.dim != b.dim) Fail("cannot compare different dimensions");
    if (op == "<") return Value::Bool(a.num < b.num);
    if (op == "<=") return Value::Bool(a.num <= b.num);
    if (op == ">") return Value::Bool(a.num > b.num);
    if (op == ">=") return Value::Bool(a.num >= b.num);
    if (op == "=") return Value::Bool(a.num == b.num);
    return Value::Bool(a.num != b.num);
  }
  if (op != "=" && op != "<>") Fail("only = and <> compare texts and booleans");
  const bool same = a.kind == Value::Kind::Text ? a.text == b.text : a.flag == b.flag;
  return Value::Bool(op == "=" ? same : !same);
}

Value Eval(const Node& n, const Ctx& c);

// Round to `digits` decimals with a direction: 0 nearest (half away from zero), 1 away from zero, 2 towards zero.
double RoundDigits(double x, int digits, int mode) {
  const double s = std::pow(10.0, digits);
  const double y = Snap(x * s);
  double r;
  if (mode == 0) r = std::round(y);
  else if (mode == 1) r = y < 0 ? std::floor(y) : std::ceil(y);
  else r = std::trunc(y);
  return r / s;
}
double RoundMultiple(double x, double m, int mode) {
  const double q = Snap(std::fabs(x) / m);
  double r;
  if (mode == 0) r = std::floor(q + 0.5);
  else if (mode == 1) r = std::ceil(q);
  else r = std::floor(q);
  return (x < 0 ? -r : r) * m;
}

Value CallFunction(const Node& n, const Ctx& c) {
  const std::string f = Lower(n.name);
  const size_t argc = n.kids.size();
  auto need = [&](size_t lo, size_t hi) {
    if (argc < lo || argc > hi) Fail("wrong number of arguments for " + f);
  };
  // Lazy functions first.
  if (f == "if") {
    need(3, 3);
    return NeedBool(Eval(*n.kids[0], c)) ? Eval(*n.kids[1], c) : Eval(*n.kids[2], c);
  }
  if (f == "ifs") {
    if (argc < 2 || argc % 2 != 0) Fail("ifs needs condition and value pairs");
    for (size_t i = 0; i < argc; i += 2)
      if (NeedBool(Eval(*n.kids[i], c))) return Eval(*n.kids[i + 1], c);
    return Value::Undef();
  }
  std::vector<Value> a;
  for (const NodeP& k : n.kids) a.push_back(Eval(*k, c));

  if (f == "sin" || f == "cos" || f == "tan") {
    need(1, 1);
    NeedNum(a[0]);
    if (a[0].dim != Dim::Number && a[0].dim != Dim::Angle) Fail("an angle is required");
    return MakeNum(f == "sin" ? std::sin(a[0].num) : f == "cos" ? std::cos(a[0].num) : std::tan(a[0].num), Dim::Number);
  }
  if (f == "asin" || f == "acos" || f == "atan") {
    need(1, 1);
    NeedNum(a[0]);
    if (a[0].dim != Dim::Number) Fail("a plain number is required");
    if (f != "atan" && (a[0].num < -1.0 || a[0].num > 1.0)) Fail("argument outside -1 to 1");
    return MakeNum(f == "asin" ? std::asin(a[0].num) : f == "acos" ? std::acos(a[0].num) : std::atan(a[0].num), Dim::Angle);
  }
  if (f == "sqrt") {
    need(1, 1);
    NeedNum(a[0]);
    if (a[0].num < 0) Fail("square root of a negative number");
    if (a[0].dim == Dim::Number) return MakeNum(std::sqrt(a[0].num), Dim::Number);
    if (a[0].dim == Dim::Area) return MakeNum(std::sqrt(a[0].num), Dim::Length);
    Fail("square root needs a number or an area");
  }
  if (f == "abs") {
    need(1, 1);
    NeedNum(a[0]);
    return Value::Num(std::fabs(a[0].num), a[0].dim);
  }
  if (f == "exp" || f == "ln" || f == "log") {
    need(1, 1);
    NeedNum(a[0]);
    if (a[0].dim != Dim::Number) Fail("a plain number is required");
    if (f != "exp" && !(a[0].num > 0)) Fail("logarithm of a non-positive number");
    return MakeNum(f == "exp" ? std::exp(a[0].num) : f == "ln" ? std::log(a[0].num) : std::log10(a[0].num), Dim::Number);
  }
  if (f == "pow" || f == "power") {
    need(2, 2);
    return Power(a[0], a[1]);
  }
  if (f == "round" || f == "roundup" || f == "rounddown") {
    need(1, 2);
    NeedNum(a[0]);
    int digits = 0;
    if (argc == 2) {
      NeedNum(a[1]);
      if (a[1].dim != Dim::Number || a[1].num != std::floor(a[1].num) || std::fabs(a[1].num) > 15) Fail("decimals must be an integer from -15 to 15");
      digits = static_cast<int>(a[1].num);
    }
    return MakeNum(RoundDigits(a[0].num, digits, f == "round" ? 0 : f == "roundup" ? 1 : 2), a[0].dim);
  }
  if (f == "mround" || f == "mroundup" || f == "mrounddown") {
    need(2, 2);
    NeedNum(a[0]);
    NeedNum(a[1]);
    if (a[0].dim != a[1].dim) Fail("value and multiple need the same dimension");
    if (!(a[1].num > 0)) Fail("the multiple must be positive");
    return MakeNum(RoundMultiple(a[0].num, a[1].num, f == "mround" ? 0 : f == "mroundup" ? 1 : 2), a[0].dim);
  }
  if (f == "mod") {
    need(2, 2);
    NeedNum(a[0]);
    NeedNum(a[1]);
    if (a[0].dim != a[1].dim) Fail("value and divisor need the same dimension");
    if (a[1].num == 0) Fail("modulo by zero");
    const double raw = a[0].num / a[1].num;
    const double q = Snap(raw);
    if (q != raw) return MakeNum(0.0, a[0].dim);  // an exact multiple up to rounding noise leaves no remainder (0.6 mod 0.2 is 0, not -1e-16)
    return MakeNum(a[0].num - a[1].num * std::floor(q), a[0].dim);
  }
  if (f == "sum" || f == "avg" || f == "min" || f == "max") {
    need(1, 1000000);
    NeedNum(a[0]);
    double acc = a[0].num;
    for (size_t i = 1; i < argc; ++i) {
      NeedNum(a[i]);
      if (a[i].dim != a[0].dim) Fail("arguments of " + f + " need the same dimension");
      if (f == "min") acc = std::min(acc, a[i].num);
      else if (f == "max") acc = std::max(acc, a[i].num);
      else acc += a[i].num;
    }
    if (f == "avg") acc /= static_cast<double>(argc);
    return MakeNum(acc, a[0].dim);
  }
  if (f == "and" || f == "or") {
    need(1, 1000000);
    bool r = f == "and";
    for (const Value& v : a) {
      const bool b = NeedBool(v);
      r = f == "and" ? (r && b) : (r || b);
    }
    return Value::Bool(r);
  }
  if (f == "not") {
    need(1, 1);
    return Value::Bool(!NeedBool(a[0]));
  }
  if (f == "xor") {
    need(2, 1000000);
    int count = 0;
    for (const Value& v : a) count += NeedBool(v) ? 1 : 0;
    return Value::Bool(count % 2 == 1);
  }
  if (f == "isundefined") {
    need(1, 1);
    return Value::Bool(a[0].kind == Value::Kind::Undefined);
  }
  if (f == "contains") {
    need(2, 2);
    if (a[0].kind != Value::Kind::Text || a[1].kind != Value::Kind::Text) Fail("contains needs two texts");
    return Value::Bool(a[0].text.find(a[1].text) != std::string::npos);
  }
  if (f == "size_lookup") {
    need(4, 1000000);
    if (a[0].kind != Value::Kind::Text || a[1].kind != Value::Kind::Text) Fail("table and column names must be texts");
    if (!c.tables) Fail("unknown table: " + a[0].text);
    const auto it = c.tables->find(a[0].text);
    if (it == c.tables->end()) Fail("unknown table: " + a[0].text);
    std::vector<Value> keys(a.begin() + 3, a.end());
    const LookupTable::Hit h = it->second.Lookup(keys, a[1].text);
    if (!h.ok) Fail(h.error);
    return h.found ? h.value : a[2];
  }
  Fail("unknown function: " + n.name);
}

Value Eval(const Node& n, const Ctx& c) {
  switch (n.kind) {
    case Node::Kind::Const: return n.value;
    case Node::Kind::Var: {
      const std::string l = Lower(n.name);
      if (l == "pi") return Value::Num(kPi);
      if (l == "true") return Value::Bool(true);
      if (l == "false") return Value::Bool(false);
      const auto it = c.vars->find(n.name);
      if (it == c.vars->end()) Fail("unknown name: " + n.name);
      return it->second;
    }
    case Node::Kind::Unary: {
      const Value v = NeedNum(Eval(*n.kids[0], c));
      return n.name == "-" ? Value::Num(-v.num, v.dim) : v;
    }
    case Node::Kind::Binary: {
      const Value a = Eval(*n.kids[0], c);
      const Value b = Eval(*n.kids[1], c);
      if (n.name == "+" || n.name == "-") {
        NeedNum(a);
        NeedNum(b);
        if (a.dim != b.dim) Fail("cannot add or subtract different dimensions");
        return MakeNum(n.name == "+" ? a.num + b.num : a.num - b.num, a.dim);
      }
      if (n.name == "*") return Mul(a, b);
      if (n.name == "/") return Div(a, b);
      if (n.name == "^") return Power(a, b);
      return Compare(n.name, a, b);
    }
    case Node::Kind::Call: return CallFunction(n, c);
  }
  Fail("internal error");
}

void CollectNames(const Node& n, std::set<std::string>& out) {
  if (n.kind == Node::Kind::Var) {
    const std::string l = Lower(n.name);
    if (l != "pi" && l != "true" && l != "false") out.insert(n.name);
  }
  for (const NodeP& k : n.kids) CollectNames(*k, out);
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------------
Value Value::Num(double v, Dim d) {
  Value x;
  x.kind = Kind::Number;
  x.num = v;
  x.dim = d;
  return x;
}
Value Value::Txt(const std::string& s) {
  Value x;
  x.kind = Kind::Text;
  x.text = s;
  return x;
}
Value Value::Bool(bool b) {
  Value x;
  x.kind = Kind::Bool;
  x.flag = b;
  return x;
}
Value Value::Undef() { return Value{}; }

bool LookupTable::ParseCsv(const std::string& text, LookupTable& out, std::string& error) {
  out = LookupTable{};
  std::vector<std::vector<std::string>> lines;
  std::vector<std::string> row;
  std::string field;
  bool quoted = false, any = false;
  size_t i = 0;
  const size_t n = text.size();
  while (i < n) {
    const char ch = text[i];
    if (quoted) {
      if (ch == '"') {
        if (i + 1 < n && text[i + 1] == '"') { field += '"'; i += 2; continue; }
        quoted = false;
        ++i;
        continue;
      }
      field += ch;
      ++i;
      continue;
    }
    if (ch == '"' && field.empty()) { quoted = true; any = true; ++i; continue; }
    if (ch == ',') { row.push_back(field); field.clear(); any = true; ++i; continue; }
    if (ch == '\r' || ch == '\n') {
      if (ch == '\r' && i + 1 < n && text[i + 1] == '\n') ++i;
      ++i;
      if (any || !field.empty() || !row.empty()) { row.push_back(field); lines.push_back(row); }
      row.clear();
      field.clear();
      any = false;
      continue;
    }
    field += ch;
    any = true;
    ++i;
  }
  if (quoted) { error = "unterminated quoted field"; return false; }
  if (any || !field.empty() || !row.empty()) { row.push_back(field); lines.push_back(row); }
  if (lines.empty()) { error = "no header line"; return false; }
  out.columns = lines[0];
  for (size_t r = 1; r < lines.size(); ++r) {
    if (lines[r].size() != out.columns.size()) { error = "row " + std::to_string(r) + " has " + std::to_string(lines[r].size()) + " fields, expected " + std::to_string(out.columns.size()); return false; }
    out.rows.push_back(lines[r]);
  }
  return true;
}

bool LookupTable::LoadFile(const std::string& path, LookupTable& out, std::string& error) {
  std::ifstream in(path, std::ios::binary);
  if (!in) { error = "cannot read file: " + path; return false; }
  std::stringstream ss;
  ss << in.rdbuf();
  return ParseCsv(ss.str(), out, error);
}

namespace {
bool ParseNumberCell(const std::string& s, double& v) {
  if (s.empty()) return false;
  char* end = nullptr;
  v = std::strtod(s.c_str(), &end);
  return end && *end == '\0';
}
}  // namespace

LookupTable::Hit LookupTable::Lookup(const std::vector<Value>& keys, const std::string& result_column) const {
  Hit h;
  size_t rc = columns.size();
  for (size_t i = 0; i < columns.size(); ++i)
    if (columns[i] == result_column) { rc = i; break; }
  if (rc == columns.size()) { h.error = "unknown column: " + result_column; return h; }
  if (keys.empty() || keys.size() > columns.size()) { h.error = "wrong number of key values"; return h; }
  h.ok = true;
  for (const auto& r : rows) {
    bool match = true;
    for (size_t k = 0; k < keys.size() && match; ++k) {
      if (keys[k].kind == Value::Kind::Number) {
        double cell = 0;
        match = ParseNumberCell(r[k], cell) && std::fabs(cell - keys[k].num) <= 1e-9 * std::max(1.0, std::fabs(keys[k].num));
      } else if (keys[k].kind == Value::Kind::Text) {
        match = r[k] == keys[k].text;
      } else {
        match = false;
      }
    }
    if (!match) continue;
    h.found = true;
    double v = 0;
    h.value = ParseNumberCell(r[rc], v) ? Value::Num(v) : Value::Txt(r[rc]);
    return h;
  }
  return h;
}

EvalResult Evaluate(const std::string& expr, const std::map<std::string, Value>& vars, const Tables* tables) {
  EvalResult r;
  try {
    const NodeP root = ParseText(expr);
    r.value = Eval(*root, Ctx{&vars, tables});
    r.ok = true;
  } catch (const EvalError& e) {
    r.error = e.msg;
  }
  return r;
}

std::vector<std::string> FormulaIdentifiers(const std::string& expr) {
  std::set<std::string> names;
  try {
    CollectNames(*ParseText(expr), names);
  } catch (const EvalError&) {
    names.clear();
  }
  return std::vector<std::string>(names.begin(), names.end());
}

ParamResult ResolveParameters(const std::vector<ParamDef>& defs, const Tables* tables) {
  ParamResult out;
  const int n = static_cast<int>(defs.size());
  std::map<std::string, int> index;
  for (int i = 0; i < n; ++i) index[defs[i].name] = i;
  std::vector<std::vector<int>> deps(n);
  for (int i = 0; i < n; ++i) {
    if (!defs[i].is_formula) continue;
    for (const std::string& nm : FormulaIdentifiers(defs[i].formula)) {
      const auto it = index.find(nm);
      if (it != index.end()) deps[i].push_back(it->second);
    }
  }
  // Tarjan strongly connected components.
  std::vector<int> idx(n, -1), low(n, 0), comp(n, -1);
  std::vector<bool> on(n, false);
  std::vector<int> stack;
  std::vector<std::vector<int>> comps;
  int counter = 0;
  std::function<void(int)> strong = [&](int v) {
    idx[v] = low[v] = counter++;
    stack.push_back(v);
    on[v] = true;
    for (int w : deps[v]) {
      if (idx[w] < 0) { strong(w); low[v] = std::min(low[v], low[w]); }
      else if (on[w]) low[v] = std::min(low[v], idx[w]);
    }
    if (low[v] == idx[v]) {
      std::vector<int> c;
      int w;
      do {
        w = stack.back();
        stack.pop_back();
        on[w] = false;
        comp[w] = static_cast<int>(comps.size());
        c.push_back(w);
      } while (w != v);
      comps.push_back(c);
    }
  };
  for (int i = 0; i < n; ++i)
    if (idx[i] < 0) strong(i);
  std::vector<bool> cyclic(n, false);
  for (const auto& c : comps) {
    bool self = false;
    if (c.size() == 1)
      for (int w : deps[c[0]]) self = self || w == c[0];
    if (c.size() > 1 || self) {
      std::vector<std::string> names;
      for (int v : c) { cyclic[v] = true; names.push_back(defs[v].name); }
      std::sort(names.begin(), names.end());
      out.cycles.push_back(names);
    }
  }
  std::sort(out.cycles.begin(), out.cycles.end());
  std::vector<int> state(n, 0);  // 0 new, 2 done
  std::vector<bool> tainted(n, false);
  std::vector<EvalResult> res(n);
  std::function<void(int)> resolve = [&](int v) {
    if (state[v] == 2) return;
    state[v] = 2;
    if (cyclic[v]) { res[v].error = "circular reference"; return; }
    for (int w : deps[v]) resolve(w);
    if (!defs[v].is_formula) { res[v].ok = true; res[v].value = defs[v].value; return; }
    for (int w : deps[v]) {
      if (cyclic[w] || tainted[w]) { tainted[v] = true; res[v].error = "depends on a circular reference"; return; }
    }
    std::map<std::string, Value> vars;
    for (int w : deps[v]) {
      if (!res[w].ok) { res[v].error = "dependency failed: " + defs[w].name; return; }
      vars[defs[w].name] = res[w].value;
    }
    res[v] = Evaluate(defs[v].formula, vars, tables);
  };
  for (int i = 0; i < n; ++i) resolve(i);
  for (int i = 0; i < n; ++i) out.results[defs[i].name] = res[i];
  return out;
}

}  // namespace dino8::kernel::sq15
