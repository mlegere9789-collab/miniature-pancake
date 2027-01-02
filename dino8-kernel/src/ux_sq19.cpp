#include "dino8/kernel/ux_sq19.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace dino8::kernel::ux {

namespace {

const double kPi = 3.14159265358979323846;

std::string TrimBlanks(const std::string& s) {
  const char* blanks = " \t\n\v\f\r";
  const size_t b = s.find_first_not_of(blanks);
  if (b == std::string::npos) return "";
  return s.substr(b, s.find_last_not_of(blanks) - b + 1);
}

// The text must be exactly one line "key=value" (a final line break is allowed, blank lines are not); true with the trimmed value then.
bool SingleLine(const std::string& text, const std::string& key, std::string& value) {
  std::string t = text;
  if (!t.empty() && t.back() == '\n') t.pop_back();
  if (t.find('\n') != std::string::npos) return false;
  const size_t eq = t.find('=');
  if (eq == std::string::npos || TrimBlanks(t.substr(0, eq)) != key) return false;
  value = TrimBlanks(t.substr(eq + 1));
  return true;
}

bool OneZero(const std::string& text, const std::string& key, bool& out) {
  std::string v;
  if (!SingleLine(text, key, v) || (v != "0" && v != "1")) return false;
  out = v == "1";
  return true;
}

std::string Shortest(double v) {
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.17g", v);
  return buf;
}

bool Finite3(const Point3d& p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }

Vector3d Unit(Vector3d v) {
  const double n = v.Length();
  return Vector3d(v.x / n, v.y / n, v.z / n);
}

Vector3d Cross(const Vector3d& a, const Vector3d& b) {
  return Vector3d(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

// Rotation of v about the unit axis k by `rad` radians, right-handed, for a v at right angles to k (every use here: the eye offset and the camera's own axes are
// at right angles to the axis they turn about): v cos + (k x v) sin.
Vector3d Rotate(const Vector3d& v, const Vector3d& k, double rad) {
  const double c = std::cos(rad), s = std::sin(rad);
  const Vector3d kv = Cross(k, v);
  return Vector3d(v.x * c + kv.x * s, v.y * c + kv.y * s, v.z * c + kv.z * s);
}

bool ValidCamera(const ViewCamera& v) {
  if (!Finite3(v.eye) || !Finite3(v.target) || !Finite3(v.up)) return false;
  const Vector3d f(v.target.x - v.eye.x, v.target.y - v.eye.y, v.target.z - v.eye.z);
  const double fl = f.Length(), ul = v.up.Length();
  if (!(fl > 0.0) || !(ul > 0.0)) return false;
  if (!(Cross(f, v.up).Length() > 1e-9 * fl * ul)) return false;
  if (v.orthographic) return std::isfinite(v.ortho_half_height) && v.ortho_half_height > 0.0;
  return std::isfinite(v.fov_degrees) && v.fov_degrees > 0.0 && v.fov_degrees < 180.0;
}

// Half the height of what the camera sees on the plane through its target.
double HalfVisibleHeight(const ViewCamera& v) {
  if (v.orthographic) return v.ortho_half_height;
  const double d = Point3d(v.eye).DistanceTo(v.target);
  return d * std::tan(v.fov_degrees * kPi / 360.0);
}

ViewCamera Moved(const ViewCamera& v, const Vector3d& m) {
  ViewCamera r = v;
  r.eye = Point3d(v.eye.x + m.x, v.eye.y + m.y, v.eye.z + m.z);
  r.target = Point3d(v.target.x + m.x, v.target.y + m.y, v.target.z + m.z);
  return r;
}

void Axes(const ViewCamera& v, Vector3d& right, Vector3d& up) {
  const Vector3d f = Unit(Vector3d(v.target.x - v.eye.x, v.target.y - v.eye.y, v.target.z - v.eye.z));
  right = Unit(Cross(f, v.up));
  up = Cross(right, f);
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------------------
std::string SnapMagnet::ToText() const { return std::string("snap_magnet=") + (on_ ? "1" : "0") + "\n"; }

bool SnapMagnet::FromText(const std::string& text, SnapMagnet& out) {
  bool on = false;
  if (!OneZero(text, "snap_magnet", on)) return false;
  out.on_ = on;
  return true;
}

MagnetResult ApplyMagnet(const SnapMagnet& magnet, const SnapSettings& settings, const std::string& tool, const SnapScene& scene, Point3d pointer, double radius,
                         const std::optional<Point3d>& base) {
  MagnetResult r;
  r.hit = ResolveSnap(settings, tool, scene, pointer, radius, base);
  r.picked = r.hit ? r.hit->point : pointer;
  r.pulled = magnet.On() && r.hit.has_value();
  r.cursor = r.pulled ? r.hit->point : pointer;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------------
const char* KeyboardEntryName(KeyboardEntryMode m) {
  switch (m) {
    case KeyboardEntryMode::Snaps: return "snaps";
    case KeyboardEntryMode::Keyboard: return "keyboard";
    case KeyboardEntryMode::KeyboardExceptScripts: return "keyboard-except-scripts";
  }
  return "";
}

bool ParseKeyboardEntry(const std::string& text, KeyboardEntryMode& out) {
  std::string t = TrimBlanks(text);
  for (char& c : t) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  for (KeyboardEntryMode m : {KeyboardEntryMode::Snaps, KeyboardEntryMode::Keyboard, KeyboardEntryMode::KeyboardExceptScripts}) {
    if (t == KeyboardEntryName(m)) {
      out = m;
      return true;
    }
  }
  return false;
}

std::string KeyboardEntryToText(KeyboardEntryMode m) { return std::string("keyboard_entry=") + KeyboardEntryName(m) + "\n"; }

bool KeyboardEntryFromText(const std::string& text, KeyboardEntryMode& out) {
  std::string v;
  KeyboardEntryMode m{};
  if (!SingleLine(text, "keyboard_entry", v) || !ParseKeyboardEntry(v, m)) return false;
  out = m;
  return true;
}

Point3d ChooseInputPoint(KeyboardEntryMode mode, const std::optional<TypedPoint>& typed, const std::optional<Point3d>& snap, const Point3d& pointer) {
  if (!typed) return snap ? *snap : pointer;
  if (!snap) return typed->point;
  switch (mode) {
    case KeyboardEntryMode::Snaps: return *snap;
    case KeyboardEntryMode::Keyboard: return typed->point;
    case KeyboardEntryMode::KeyboardExceptScripts: return typed->from_script ? *snap : typed->point;
  }
  return typed->point;
}

// ---------------------------------------------------------------------------------------------------------------------------------
bool ViewUndoLog::Record(ChangeKind kind, const std::string& label) {
  redo_.clear();
  const bool view = kind == ChangeKind::Zoom || kind == ChangeKind::Pan;
  const bool top_is_view = !undo_.empty() && undo_.back().kind != ChangeKind::Edit;
  if (combine_ && fresh_ && view && top_is_view) {
    undo_.back().label = label;
    undo_.back().count += 1;
    return true;
  }
  Step s;
  s.kind = kind;
  s.label = label;
  undo_.push_back(s);
  fresh_ = true;
  return false;
}

int ViewUndoLog::Undo() {
  if (undo_.empty()) return 0;
  fresh_ = false;
  redo_.push_back(undo_.back());
  undo_.pop_back();
  return redo_.back().count;
}

int ViewUndoLog::Redo() {
  if (redo_.empty()) return 0;   // fresh_ is already false whenever there is something to redo: only an undo fills it and a record empties it
  undo_.push_back(redo_.back());
  redo_.pop_back();
  return undo_.back().count;
}

std::string ViewUndoLog::ToText() const { return std::string("combine_zoom_pan=") + (combine_ ? "1" : "0") + "\n"; }

bool ViewUndoLog::FromText(const std::string& text, bool& combine_out) { return OneZero(text, "combine_zoom_pan", combine_out); }

// ---------------------------------------------------------------------------------------------------------------------------------
std::optional<ParallelGuideResult> ParallelGuide(double ax, double ay, double bx, double by, double cx, double cy) {
  for (double v : {ax, ay, bx, by, cx, cy}) if (!std::isfinite(v)) return std::nullopt;
  const double dx = bx - ax, dy = by - ay;
  const double len = std::hypot(dx, dy);
  if (!(len > 0.0)) return std::nullopt;
  ParallelGuideResult r;
  r.dir_x = dx / len;
  r.dir_y = dy / len;
  const double wx = cx - ax, wy = cy - ay;
  r.offset = (dx * wy - dy * wx) / len;
  r.distance = std::fabs(r.offset);
  r.t = (wx * dx + wy * dy) / (len * len);
  r.on_line = r.distance <= 1e-12;
  r.alongside_edge = r.t >= 0.0 && r.t <= 1.0;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------------
namespace {

enum class Cls { Digit, Dot, Comma, Group, Other };

struct Ch {
  Cls cls = Cls::Other;
  std::string text;   // the character as it was written (one UTF-8 character)
};

// Splits UTF-8 text into characters; a broken sequence is taken byte by byte as Other.
std::vector<Ch> Chars(const std::string& s) {
  std::vector<Ch> v;
  size_t i = 0;
  while (i < s.size()) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    Ch ch;
    if (c >= '0' && c <= '9') { ch.cls = Cls::Digit; ch.text = s.substr(i, 1); i += 1; }
    else if (c == '.') { ch.cls = Cls::Dot; ch.text = "."; i += 1; }
    else if (c == ',') { ch.cls = Cls::Comma; ch.text = ","; i += 1; }
    else if (c == ' ' || c == '\'') { ch.cls = Cls::Group; ch.text = s.substr(i, 1); i += 1; }
    else if (s.compare(i, 2, "\xC2\xA0") == 0) { ch.cls = Cls::Group; ch.text = "\xC2\xA0"; i += 2; }
    else if (s.compare(i, 3, "\xE2\x80\xAF") == 0) { ch.cls = Cls::Group; ch.text = "\xE2\x80\xAF"; i += 3; }
    else if (s.compare(i, 3, "\xE2\x80\x99") == 0) { ch.cls = Cls::Group; ch.text = "\xE2\x80\x99"; i += 3; }
    else {
      size_t n = 1;
      if (c >= 0xC0 && c < 0xE0) n = 2; else if (c >= 0xE0 && c < 0xF0) n = 3; else if (c >= 0xF0 && c < 0xF8) n = 4;
      if (i + n > s.size()) n = 1;
      ch.text = s.substr(i, n);
      i += n;
    }
    v.push_back(ch);
  }
  return v;
}

NumberParse Refuse(const std::string& text, const std::string& why) {
  NumberParse r;
  r.message = "'" + text + "' is not a number: " + why;
  return r;
}

// The sizes of the groups of an integer part split at its grouping marks must be regular (see ParseLocalizedNumber).
bool RegularGroups(const std::vector<size_t>& g) {
  if (g.size() < 2) return true;
  const size_t last = g.size() - 1;
  bool western = g[0] >= 1 && g[0] <= 3;
  for (size_t i = 1; i <= last; ++i) western = western && g[i] == 3;
  bool indian = g[0] >= 1 && g[0] <= 2 && g[last] == 3;
  for (size_t i = 1; i < last; ++i) indian = indian && g[i] == 2;
  return western || indian;
}

}  // namespace

NumberParse ParseLocalizedNumber(const std::string& raw) {
  const std::string text = TrimBlanks(raw);
  if (text.empty()) {
    NumberParse r;
    r.message = "Nothing to read: the text is empty.";
    return r;
  }
  std::vector<Ch> c = Chars(text);
  size_t pos = 0;
  bool negative = false;
  if (c[0].text == "+" || c[0].text == "-") {
    negative = c[0].text == "-";
    pos = 1;
  }
  // The exponent: the first 'e' or 'E' and what follows it.
  size_t end = c.size();
  std::string exp;
  for (size_t i = pos; i < c.size(); ++i) {
    if (c[i].text == "e" || c[i].text == "E") {
      size_t j = i + 1;
      std::string sign;
      if (j < c.size() && (c[j].text == "+" || c[j].text == "-")) { sign = c[j].text; ++j; }
      std::string digits;
      for (; j < c.size(); ++j) {
        if (c[j].cls != Cls::Digit) return Refuse(text, "the character '" + c[j].text + "' does not belong.");
        digits += c[j].text;
      }
      if (digits.empty()) return Refuse(text, "the exponent has no digits.");
      exp = sign + digits;
      end = i;
      break;
    }
  }
  // The mantissa: digits, decimal marks and grouping marks only.
  size_t ndots = 0, ncommas = 0, last_dot = 0, last_comma = 0, ndigits = 0;
  for (size_t i = pos; i < end; ++i) {
    switch (c[i].cls) {
      case Cls::Digit: ++ndigits; break;
      case Cls::Dot: ++ndots; last_dot = i; break;
      case Cls::Comma: ++ncommas; last_comma = i; break;
      case Cls::Group: break;
      case Cls::Other: return Refuse(text, "the character '" + c[i].text + "' does not belong.");
    }
  }
  if (ndigits == 0) return Refuse(text, "it has no digits.");
  // The decimal mark, if any.
  size_t dm = c.size();
  Cls grouping_class = Cls::Group;   // the class of the mark that groups beside the blanks and apostrophes, when one does
  if (ndots > 0 && ncommas > 0) {
    const bool dot_last = last_dot > last_comma;
    dm = dot_last ? last_dot : last_comma;
    const size_t n_dm = dot_last ? ndots : ncommas;
    if (n_dm > 1) return Refuse(text, "it has more than one decimal mark.");
    grouping_class = dot_last ? Cls::Comma : Cls::Dot;
  } else if (ndots + ncommas == 1) {
    dm = ndots == 1 ? last_dot : last_comma;
  } else if (ndots + ncommas > 1) {
    grouping_class = ndots > 0 ? Cls::Dot : Cls::Comma;
  }
  // Integer part (before the decimal mark) and fraction.
  std::string int_digits, frac_digits;
  std::vector<size_t> groups;
  std::string mark;   // the one grouping mark in use
  size_t run = 0;
  bool prev_group = false, start = true;
  const size_t int_end = dm < end ? dm : end;
  for (size_t i = pos; i < int_end; ++i) {
    const bool is_group = c[i].cls == Cls::Group || c[i].cls == grouping_class;
    if (is_group) {
      if (start || prev_group) return Refuse(text, "the grouping marks are misplaced.");
      if (!mark.empty() && mark != c[i].text) return Refuse(text, "the grouping marks are misplaced.");
      mark = c[i].text;
      groups.push_back(run);
      run = 0;
      prev_group = true;
    } else {
      int_digits += c[i].text;
      ++run;
      prev_group = false;
    }
    start = false;
  }
  if (!mark.empty()) {
    if (prev_group) return Refuse(text, "the grouping marks are misplaced.");   // a mark right before the decimal mark or at the end
    groups.push_back(run);
    if (!RegularGroups(groups)) return Refuse(text, "the grouping marks are misplaced.");
  }
  if (dm < end) {
    for (size_t i = dm + 1; i < end; ++i) {
      if (c[i].cls == Cls::Digit) frac_digits += c[i].text;
      else return Refuse(text, "the grouping marks are misplaced.");   // a grouping mark in the fraction
    }
  }
  std::string ascii = (negative ? "-" : "") + (int_digits.empty() ? std::string("0") : int_digits);
  if (!frac_digits.empty()) ascii += "." + frac_digits;
  if (!exp.empty()) ascii += "e" + exp;
  const double v = std::strtod(ascii.c_str(), nullptr);
  if (!std::isfinite(v)) return Refuse(text, "it is too large.");
  NumberParse r;
  r.ok = true;
  r.value = v;
  return r;
}

NumberListParse ParseNumberList(const std::string& text) {
  std::vector<std::string> items;
  if (text.find_first_of(";\t\n") != std::string::npos) {
    std::string cur;
    for (char ch : text) {
      if (ch == ';' || ch == '\t' || ch == '\n') { items.push_back(cur); cur.clear(); }
      else cur += ch;
    }
    items.push_back(cur);
  } else if (text.find(", ") != std::string::npos) {
    size_t from = 0;
    while (true) {
      const size_t at = text.find(", ", from);
      if (at == std::string::npos) { items.push_back(text.substr(from)); break; }
      items.push_back(text.substr(from, at - from));
      from = at + 2;
    }
  } else {
    items.push_back(text);
  }
  NumberListParse r;
  for (const std::string& it : items) {
    if (items.size() > 1 && TrimBlanks(it).empty()) {
      r.values.clear();
      r.message = "The list has an empty item.";
      return r;
    }
    const NumberParse p = ParseLocalizedNumber(it);
    if (!p.ok) {
      r.values.clear();
      r.message = p.message;
      return r;
    }
    r.values.push_back(p.value);
  }
  r.ok = true;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------------
std::string NumpadEmulation::Translate(const std::string& key) const {
  if (!on_ || key.size() != 1 || key[0] < '0' || key[0] > '9') return key;
  return std::string("Numpad") + key;
}

std::string NumpadEmulation::ToText() const { return std::string("emulate_numpad=") + (on_ ? "1" : "0") + "\n"; }

bool NumpadEmulation::FromText(const std::string& text, NumpadEmulation& out) {
  bool on = false;
  if (!OneZero(text, "emulate_numpad", on)) return false;
  out.on_ = on;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------
std::optional<ViewCamera> PanView(const ViewCamera& v, double dx_px, double dy_px, double viewport_h_px) {
  if (!ValidCamera(v) || !std::isfinite(dx_px) || !std::isfinite(dy_px) || !std::isfinite(viewport_h_px) || !(viewport_h_px > 0.0)) return std::nullopt;
  Vector3d right, up;
  Axes(v, right, up);
  const double s = 2.0 * HalfVisibleHeight(v) / viewport_h_px;
  return Moved(v, Vector3d(-dx_px * s * right.x - dy_px * s * up.x, -dx_px * s * right.y - dy_px * s * up.y, -dx_px * s * right.z - dy_px * s * up.z));
}

std::optional<ViewCamera> PanViewDirection(const ViewCamera& v, PanDirection dir, double fraction) {
  if (!ValidCamera(v) || !std::isfinite(fraction) || fraction < 0.0) return std::nullopt;
  Vector3d right, up;
  Axes(v, right, up);
  Vector3d a = right;
  double sign = 1.0;
  switch (dir) {
    case PanDirection::Left: sign = -1.0; break;
    case PanDirection::Right: break;
    case PanDirection::Up: a = up; break;
    case PanDirection::Down: a = up; sign = -1.0; break;
  }
  const double m = sign * fraction * 2.0 * HalfVisibleHeight(v);
  return Moved(v, Vector3d(a.x * m, a.y * m, a.z * m));
}

std::optional<ViewCamera> OrbitView(const ViewCamera& v, double yaw_deg, double pitch_deg) {
  if (!ValidCamera(v) || !std::isfinite(yaw_deg) || !std::isfinite(pitch_deg)) return std::nullopt;
  Vector3d right, up;
  Axes(v, right, up);   // the camera's own right and up axes (up is a unit vector at right angles to the view)
  Vector3d e(v.eye.x - v.target.x, v.eye.y - v.target.y, v.eye.z - v.target.z);
  e = Rotate(e, up, yaw_deg * kPi / 180.0);
  right = Rotate(right, up, yaw_deg * kPi / 180.0);
  e = Rotate(e, right, -pitch_deg * kPi / 180.0);
  ViewCamera r = v;
  r.eye = Point3d(v.target.x + e.x, v.target.y + e.y, v.target.z + e.z);
  r.up = Rotate(up, right, -pitch_deg * kPi / 180.0);
  return r;
}

std::optional<ViewCamera> CenterViewOn(const ViewCamera& v, Point3d p) {
  if (!ValidCamera(v) || !Finite3(p)) return std::nullopt;
  return Moved(v, Vector3d(p.x - v.target.x, p.y - v.target.y, p.z - v.target.z));
}

// ---------------------------------------------------------------------------------------------------------------------------------
bool ViewRange::Valid() const {
  for (double d : {top, cut, bottom, depth}) if (!std::isfinite(d)) return false;
  return top >= cut && cut >= bottom && bottom >= depth;
}

std::optional<RangeClass> ViewRange::Classify(double z_low, double z_high) const {
  if (!Valid() || !std::isfinite(z_low) || !std::isfinite(z_high)) return std::nullopt;
  if (z_low > z_high) std::swap(z_low, z_high);
  if (z_high < depth || z_low > top) return RangeClass::Hidden;
  if (z_low <= cut && cut <= z_high) return RangeClass::Cut;
  if (z_low > cut) return RangeClass::Above;
  if (z_high >= bottom) return RangeClass::Below;
  return RangeClass::Beyond;
}

std::string ViewRange::ToText() const {
  return "view_range=" + Shortest(top) + "," + Shortest(cut) + "," + Shortest(bottom) + "," + Shortest(depth) + "\n";
}

std::optional<ViewRange> ViewRange::FromText(const std::string& text) {
  std::string v;
  if (!SingleLine(text, "view_range", v)) return std::nullopt;
  std::vector<double> n;
  std::istringstream in(v);
  std::string tok;
  while (std::getline(in, tok, ',')) {
    tok = TrimBlanks(tok);
    if (tok.empty()) return std::nullopt;
    char* endp = nullptr;
    const double d = std::strtod(tok.c_str(), &endp);
    if (*endp != '\0' || !std::isfinite(d)) return std::nullopt;
    n.push_back(d);
  }
  if (n.size() != 4 || (!v.empty() && v.back() == ',')) return std::nullopt;
  ViewRange r;
  r.top = n[0];
  r.cut = n[1];
  r.bottom = n[2];
  r.depth = n[3];
  if (!r.Valid()) return std::nullopt;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------------
bool AutosaveInterval::SetMinutes(int minutes) {
  if (minutes < 0 || minutes > kMaxMinutes) return false;
  minutes_ = minutes;
  return true;
}

bool AutosaveInterval::Due(double minutes_since_save, bool has_unsaved_changes) const {
  if (minutes_ == 0 || !has_unsaved_changes || std::isnan(minutes_since_save)) return false;
  return minutes_since_save >= static_cast<double>(minutes_);
}

std::optional<double> AutosaveInterval::MinutesLeft(double minutes_since_save, bool has_unsaved_changes) const {
  if (minutes_ == 0 || !has_unsaved_changes || std::isnan(minutes_since_save)) return std::nullopt;
  const double since = std::max(0.0, minutes_since_save);
  return std::max(0.0, static_cast<double>(minutes_) - since);
}

std::string AutosaveInterval::ToText() const { return "autosave_minutes=" + std::to_string(minutes_) + "\n"; }

bool AutosaveInterval::FromText(const std::string& text, AutosaveInterval& out) {
  std::string v;
  if (!SingleLine(text, "autosave_minutes", v) || v.empty() || v.size() > 4 || v.find_first_not_of("0123456789") != std::string::npos) return false;
  const int n = std::atoi(v.c_str());
  if (n > kMaxMinutes) return false;
  out.minutes_ = n;
  return true;
}

}  // namespace dino8::kernel::ux
