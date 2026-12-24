#include "dino8/kernel/gcode_toolpath.h"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <map>
#include <sstream>

namespace dino8::kernel {
namespace {

const double kPi = 3.14159265358979323846;

struct Word {
  char letter;
  double value;
};

// Strips comments and blanks; returns false for a letter without a number or a malformed number.
bool Tokenize(const std::string& raw, std::vector<Word>& words, std::string& error) {
  std::string s;
  int depth = 0;
  for (char c : raw) {
    if (depth == 0 && c == ';') break;
    if (c == '(') { ++depth; continue; }
    if (c == ')') { if (depth > 0) --depth; continue; }
    if (depth > 0) continue;
    if (c == ' ' || c == '\t' || c == '\r') continue;
    s += c;
  }
  if (depth > 0) { error = "a comment in parentheses is not closed"; return false; }
  if (s == "%") return true;
  size_t i = 0;
  if (i < s.size() && s[i] == '/') ++i;
  while (i < s.size()) {
    const char c = s[i];
    if (!std::isalpha(static_cast<unsigned char>(c))) { error = std::string("unexpected character '") + c + "'"; return false; }
    ++i;
    const size_t b = i;
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
    bool digit = false;
    while (i < s.size() && (std::isdigit(static_cast<unsigned char>(s[i])) || s[i] == '.')) {
      if (s[i] != '.') digit = true;
      ++i;
    }
    if (!digit) { error = std::string("the word ") + static_cast<char>(std::toupper(static_cast<unsigned char>(c))) + " has no number"; return false; }
    const std::string num = s.substr(b, i - b);
    char* end = nullptr;
    const double v = std::strtod(num.c_str(), &end);
    if (end != num.c_str() + num.size()) { error = "the number \"" + num + "\" is not valid"; return false; }
    words.push_back({static_cast<char>(std::toupper(static_cast<unsigned char>(c))), v});
  }
  return true;
}

std::array<double, 9> Orientation(double a_deg, double b_deg, double c_deg) {
  const double a = a_deg * kPi / 180, b = b_deg * kPi / 180, c = c_deg * kPi / 180;
  const double ca = std::cos(a), sa = std::sin(a), cb = std::cos(b), sb = std::sin(b), cc = std::cos(c), sc = std::sin(c);
  const double rx[9] = {1, 0, 0, 0, ca, -sa, 0, sa, ca};
  const double ry[9] = {cb, 0, sb, 0, 1, 0, -sb, 0, cb};
  const double rz[9] = {cc, -sc, 0, sc, cc, 0, 0, 0, 1};
  const double base[9] = {1, 0, 0, 0, -1, 0, 0, 0, -1};
  auto mul = [](const double* p, const double* q, double* r) {
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) r[i * 3 + j] = p[i * 3] * q[j] + p[i * 3 + 1] * q[3 + j] + p[i * 3 + 2] * q[6 + j];
  };
  double t1[9], t2[9], t3[9];
  mul(rx, base, t1);
  mul(ry, t1, t2);
  mul(rz, t2, t3);
  std::array<double, 9> out;
  for (int i = 0; i < 9; ++i) out[static_cast<size_t>(i)] = t3[i];
  return out;
}

}  // namespace

bool GcodeToMotions(const std::string& program, const GcodeOptions& options, std::vector<RobotMotion>& motions, std::string* error) {
  std::vector<RobotMotion> out;
  auto fail = [&](int line, const std::string& m) {
    if (error) *error = "line " + std::to_string(line) + ": " + m;
    return false;
  };
  double unit = 1.0;     // mm per input length unit
  int plane = 17;
  bool absolute = true;
  int mode = -1;         // 0..3
  double feed = 0;       // mm per minute
  double rot[3] = {0, 0, 0};
  std::array<double, 3> pos = {0, 0, 0};
  std::istringstream in(program);
  std::string raw;
  int line_no = 0;
  while (std::getline(in, raw)) {
    ++line_no;
    std::vector<Word> words;
    std::string err;
    if (!Tokenize(raw, words, err)) return fail(line_no, err);
    if (words.empty()) continue;
    bool has_axis = false, has_offset = false, has_r = false, has_motion = false;
    double axis[3] = {0, 0, 0};
    bool axis_given[3] = {false, false, false};
    double offs[3] = {0, 0, 0};
    double rr = 0;
    int new_mode = -1;
    // First pass: modal words that apply before the motion of the same block.
    for (const Word& w : words) {
      if (w.letter == 'G') {
        const int g = static_cast<int>(std::lround(w.value));
        if (std::fabs(w.value - g) > 1e-9) return fail(line_no, "G" + std::to_string(w.value) + " is not supported");
        switch (g) {
          case 0: case 1: case 2: case 3: new_mode = g; has_motion = true; break;
          case 17: case 18: case 19: plane = g; break;
          case 20: unit = 25.4; break;
          case 21: unit = 1.0; break;
          case 90: absolute = true; break;
          case 91: absolute = false; break;
          default: return fail(line_no, "G" + std::to_string(g) + " is not supported");
        }
      }
    }
    for (const Word& w : words) {
      switch (w.letter) {
        case 'G': case 'N': case 'M': case 'S': case 'T': break;
        case 'X': case 'Y': case 'Z': {
          const int k = w.letter - 'X';
          axis[k] = w.value * unit;
          axis_given[k] = true;
          has_axis = true;
          break;
        }
        case 'I': offs[0] = w.value * unit; has_offset = true; break;
        case 'J': offs[1] = w.value * unit; has_offset = true; break;
        case 'K': offs[2] = w.value * unit; has_offset = true; break;
        case 'R': rr = w.value * unit; has_r = true; break;
        case 'F':
          if (!(w.value > 0)) return fail(line_no, "the feed rate must be positive");
          feed = w.value * unit;
          break;
        case 'A': rot[0] = w.value; break;
        case 'B': rot[1] = w.value; break;
        case 'C': rot[2] = w.value; break;
        default: return fail(line_no, std::string("the word ") + w.letter + " is not supported");
      }
    }
    if (new_mode >= 0) mode = new_mode;
    if (!has_axis && !(has_motion && mode >= 2 && (has_offset || has_r))) continue;
    if (mode < 0) return fail(line_no, "axis words without a motion mode (G0, G1, G2 or G3)");
    std::array<double, 3> target = pos;
    for (int k = 0; k < 3; ++k)
      if (axis_given[k]) target[static_cast<size_t>(k)] = absolute ? axis[k] : pos[static_cast<size_t>(k)] + axis[k];
    RobotMotion m;
    m.line = line_no;
    m.end = target;
    m.orientation = Orientation(rot[0], rot[1], rot[2]);
    double speed;
    if (mode == 0) {
      m.rapid = true;
      speed = options.rapid_speed_mm_s;
    } else {
      if (!(feed > 0)) return fail(line_no, "no feed rate has been given for a cutting move");
      speed = feed / 60.0;
    }
    if (options.max_speed_mm_s > 0 && speed > options.max_speed_mm_s) {
      speed = options.max_speed_mm_s;
      m.clamped = true;
    }
    m.speed_mm_s = speed;
    if (mode >= 2) {
      static const int pa[3] = {0, 2, 1}, pb[3] = {1, 0, 2}, pn[3] = {2, 1, 0};  // indexed by plane - 17
      const int ia = pa[plane - 17], ib = pb[plane - 17], in_ = pn[plane - 17];
      const double sa = pos[static_cast<size_t>(ia)], sb = pos[static_cast<size_t>(ib)];
      const double ea = target[static_cast<size_t>(ia)], eb = target[static_cast<size_t>(ib)];
      if (has_offset && has_r) return fail(line_no, "an arc may be given by centre offsets or by R, not both");
      if (!has_offset && !has_r) return fail(line_no, "an arc needs centre offsets or R");
      const bool ccw = (mode == 3);
      double ca, cb;
      if (has_offset) {
        // Offsets of the plane: axis index ia uses the letter of that axis (I, J, K = X, Y, Z).
        ca = sa + offs[ia];
        cb = sb + offs[ib];
        const int other = (plane == 17) ? 2 : (plane == 18 ? 1 : 0);
        if (offs[other] != 0) return fail(line_no, "a centre offset along the normal of the arc plane is not allowed");
      } else {
        const double dx = ea - sa, dy = eb - sb;
        const double d = std::sqrt(dx * dx + dy * dy);
        if (d < 1e-9) return fail(line_no, "an arc given by R needs an end point that differs from the start");
        const double half = d / 2;
        double h2 = rr * rr - half * half;
        if (h2 < 0) {
          if (half - std::fabs(rr) > options.radius_tolerance_mm) return fail(line_no, "the chord is longer than the diameter 2R");
          h2 = 0;
        }
        const double h = std::sqrt(h2);
        const double nx = -dy / d, ny = dx / d;  // left normal of the chord
        const double sgn = (ccw ? 1.0 : -1.0) * (rr > 0 ? 1.0 : -1.0);
        ca = (sa + ea) / 2 + sgn * h * nx;
        cb = (sb + eb) / 2 + sgn * h * ny;
      }
      const double r = std::hypot(sa - ca, sb - cb);
      const double re = std::hypot(ea - ca, eb - cb);
      if (!(r > 0)) return fail(line_no, "the arc has radius 0");
      if (std::fabs(re - r) > options.radius_tolerance_mm) return fail(line_no, "the end point is " + std::to_string(std::fabs(re - r)) + " mm off the circle through the start point");
      const double ts = std::atan2(sb - cb, sa - ca), te = std::atan2(eb - cb, ea - ca);
      double sweep;
      if (std::hypot(ea - sa, eb - sb) < 1e-9) {
        sweep = ccw ? 2 * kPi : -2 * kPi;
      } else {
        sweep = te - ts;
        if (ccw) {
          while (sweep <= 0) sweep += 2 * kPi;
          while (sweep > 2 * kPi) sweep -= 2 * kPi;
        } else {
          while (sweep >= 0) sweep -= 2 * kPi;
          while (sweep < -2 * kPi) sweep += 2 * kPi;
        }
      }
      m.kind = RobotMotion::Kind::Arc;
      m.radius = r;
      m.sweep = sweep;
      m.center[static_cast<size_t>(ia)] = ca;
      m.center[static_cast<size_t>(ib)] = cb;
      m.center[static_cast<size_t>(in_)] = pos[static_cast<size_t>(in_)];
      const double tm = ts + sweep / 2;
      m.via[static_cast<size_t>(ia)] = ca + r * std::cos(tm);
      m.via[static_cast<size_t>(ib)] = cb + r * std::sin(tm);
      m.via[static_cast<size_t>(in_)] = (pos[static_cast<size_t>(in_)] + target[static_cast<size_t>(in_)]) / 2;
    }
    out.push_back(m);
    pos = target;
  }
  motions = std::move(out);
  return true;
}

}  // namespace dino8::kernel
