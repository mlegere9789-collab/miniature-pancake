#pragma once

// A stack of accumulated affine transformations driven by one-line text commands (namespace dino8::kernel::xformstack). Each push multiplies
// the current transformation on the right by a new one (the new step acts on a point first, the older steps after it), so a point is carried
// through the newest step first. Angles are in degrees and counter-clockwise when looking against the axis (right-hand rule). A refused
// command changes nothing.

#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <string>
#include <vector>

namespace dino8::kernel::xformstack {

struct Reply {
  bool ok = false;
  std::string message;   // refusal text "<command>: <reason>", or for ntr the count as decimal text
};

// p' = r * p + t
struct Affine {
  double r[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  double t[3] = {0, 0, 0};
};

inline Affine Compose(const Affine& a, const Affine& b) {   // a applied after b
  Affine o;
  for (int i : {0, 1, 2}) {
    for (int j : {0, 1, 2}) {
      double s = 0;
      for (int k : {0, 1, 2}) s += a.r[i][k] * b.r[k][j];
      o.r[i][j] = s;
    }
    double s = a.t[i];
    for (int k : {0, 1, 2}) s += a.r[i][k] * b.t[k];
    o.t[i] = s;
  }
  return o;
}

// Words are never empty (Run splits on blanks).
inline bool ParseNumber(const std::string& t, double& out) {
  for (char c : t)
    if (!((c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+' || c == 'e' || c == 'E')) return false;
  char* end = nullptr;
  const double v = std::strtod(t.c_str(), &end);
  if (end != t.c_str() + t.size() || !std::isfinite(v)) return false;
  out = v;
  return true;
}

class TransformStack {
 public:
  static constexpr size_t kMaxDepth = 64;

  Reply Run(const std::string& line) {
    std::vector<std::string> w;
    std::string cur;
    for (char c : line) {
      if (c == ' ') {
        if (!cur.empty()) w.push_back(cur);
        cur.clear();
      } else {
        cur += c;
      }
    }
    if (!cur.empty()) w.push_back(cur);
    if (w.empty()) return {false, "empty command"};
    const std::string& c = w[0];
    std::vector<double> a;
    for (size_t i = 1; i < w.size(); ++i) {
      double v{};
      if (!ParseNumber(w[i], v)) return {false, c + ": bad number " + w[i]};
      a.push_back(v);
    }
    if (c == "ntr") return a.empty() ? Reply{true, std::to_string(stack_.size())} : Reply{false, "ntr: takes no arguments"};
    if (c == "del") {
      if (a.size() != 1 || a[0] != std::floor(a[0])) return {false, "del: needs one whole number"};
      if (a[0] < 1 || a[0] > static_cast<double>(stack_.size())) return {false, "del: more than the active steps"};
      stack_.resize(stack_.size() - static_cast<size_t>(a[0]));
      return {true, "del: done"};
    }
    Affine m;
    if (c == "addx" || c == "addy" || c == "addz") {
      if (a.size() != 1) return {false, c + ": needs 1 number"};
      m.t[c[3] - 'x'] = a[0];
    } else if (c == "add2") {
      if (a.size() != 2) return {false, c + ": needs 2 numbers"};
      m.t[0] = a[0];
      m.t[1] = a[1];
    } else if (c == "mulx" || c == "muly" || c == "mulz") {
      if (a.size() != 1) return {false, c + ": needs 1 number"};
      if (a[0] == 0) return {false, c + ": factor is zero"};
      m.r[c[3] - 'x'][c[3] - 'x'] = a[0];
    } else if (c == "mul2") {
      if (a.size() != 2) return {false, c + ": needs 2 numbers"};
      if (a[0] == 0 || a[1] == 0) return {false, c + ": factor is zero"};
      m.r[0][0] = a[0];
      m.r[1][1] = a[1];
    } else if (c == "rotx" || c == "roty" || c == "rotz" || c == "rot2") {
      if (a.size() != 1) return {false, c + ": needs 1 number"};
      const double rad = a[0] * 3.14159265358979323846 / 180.0;
      const double cs = std::cos(rad), sn = std::sin(rad);
      if (c == "rotx") {
        m.r[1][1] = cs; m.r[1][2] = -sn; m.r[2][1] = sn; m.r[2][2] = cs;
      } else if (c == "roty") {
        m.r[0][0] = cs; m.r[0][2] = sn; m.r[2][0] = -sn; m.r[2][2] = cs;
      } else {
        m.r[0][0] = cs; m.r[0][1] = -sn; m.r[1][0] = sn; m.r[1][1] = cs;
      }
    } else if (c == "xform") {
      if (a.size() != 12) return {false, c + ": needs 12 numbers"};
      for (int i : {0, 1, 2}) {
        for (int j : {0, 1, 2}) m.r[i][j] = a[static_cast<size_t>(i) * 4 + static_cast<size_t>(j)];
        m.t[i] = a[static_cast<size_t>(i) * 4 + 3];
      }
    } else {
      return {false, "unknown command " + c};
    }
    if (stack_.size() >= kMaxDepth) return {false, c + ": too many active steps"};
    stack_.push_back(stack_.empty() ? m : Compose(stack_.back(), m));
    return {true, c + ": done"};
  }

  size_t Count() const { return stack_.size(); }
  // The point after all active steps (the point itself when none is active).
  void Apply(const double in[3], double out[3]) const {
    if (stack_.empty()) {
      for (int i : {0, 1, 2}) out[i] = in[i];
      return;
    }
    const Affine& a = stack_.back();
    for (int i : {0, 1, 2}) out[i] = a.r[i][0] * in[0] + a.r[i][1] * in[1] + a.r[i][2] * in[2] + a.t[i];
  }

 private:
  std::vector<Affine> stack_;
};

}  // namespace dino8::kernel::xformstack
