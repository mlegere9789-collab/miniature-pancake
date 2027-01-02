#include "dino8/kernel/ux_sq16.h"

#include "dino8/kernel/ux_keys.h"

#include <algorithm>
#include <cctype>
#include <charconv>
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

bool IsAsciiLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

char UpperAscii(char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; }

// The value of the one line "key=value" of the text; false when the key is missing or appears on more than one line.
bool OneValue(const std::string& text, const std::string& key, std::string& value) {
  std::istringstream in(text);
  std::string line;
  int found = 0;
  while (std::getline(in, line)) {
    const size_t eq = line.find('=');
    if (eq == std::string::npos) continue;
    if (TrimBlanks(line.substr(0, eq)) != key) continue;
    ++found;
    value = TrimBlanks(line.substr(eq + 1));
  }
  return found == 1;
}

// Digits only (no sign, no blanks), and a value that fits an int; the empty text has no digits and is refused by from_chars.
bool WholeNumber(const std::string& s, int& out) {
  if (s.find_first_not_of("0123456789") != std::string::npos) return false;
  int n{};
  const auto r = std::from_chars(s.data(), s.data() + s.size(), n);
  if (r.ec != std::errc()) return false;
  out = n;
  return true;
}

// A decimal number: digits, sign, point and exponent only (no hexadecimal, no "nan", no "inf"), finite.
bool ReadNumber(const std::string& raw, double& out) {
  const std::string s = TrimBlanks(raw);
  if (s.empty()) return false;
  for (char c : s) {
    if (!((c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.' || c == 'e' || c == 'E')) return false;
  }
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end != s.c_str() + s.size() || !std::isfinite(v)) return false;
  out = v;
  return true;
}

// The directions as unit vectors. A zero, infinite or not-a-number direction gives a not-a-number dot product, which fails the last comparison.
bool UnitVectors(const Vector3d& x_dir, const Vector3d& y_dir, Vector3d& xu, Vector3d& yu) {
  xu = x_dir / x_dir.Length();
  yu = y_dir / y_dir.Length();
  return std::fabs(xu * yu) <= 1e-9;
}

bool AllFinite(std::initializer_list<double> values) {
  for (double x : values) if (!std::isfinite(x)) return false;
  return true;
}
bool FinitePoint(const Point3d& p) { return AllFinite({p.x, p.y, p.z}); }

// The offset of "distance<angle" in the plane; nullopt for any other text.
std::optional<Vector3d> PolarOffset(const std::string& text, const Vector3d& xu, const Vector3d& yu) {
  const size_t lt = text.find('<');
  if (lt == std::string::npos) return {};   // a second '<' ends up in the angle text, which ReadNumber refuses
  double dist{}, angle{};
  if (!ReadNumber(text.substr(0, lt), dist) || !ReadNumber(text.substr(lt + 1), angle)) return {};
  const double a = angle * kPi / 180.0;
  return xu * (dist * std::cos(a)) + yu * (dist * std::sin(a));
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------------------
ReopenResult ReopenRecent(RecentFileList& list, int index, const std::function<bool(const std::string&)>& exists) {
  ReopenResult r;
  const std::vector<std::string>& e = list.Entries();
  if (index < 0 || index >= static_cast<int>(e.size())) return r;
  r.path = e[static_cast<size_t>(index)];
  if (exists(r.path)) {
    r.status = ReopenResult::Status::Opened;
    list.Add(r.path);
  } else {
    r.status = ReopenResult::Status::Missing;
    list.Remove(r.path);
  }
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------------
ResetReport ResetShortcuts(ShortcutMap& map) {
  auto lines = [](const std::string& text) {
    std::set<std::string> s;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) if (!line.empty()) s.insert(line);
    return s;
  };
  const std::set<std::string> old_lines = lines(map.ToText());
  const std::set<std::string> default_lines = lines(DefaultShortcuts().ToText());
  ResetReport r;
  for (const std::string& l : old_lines) {
    if (default_lines.count(l)) ++r.kept;
    else ++r.removed;
  }
  for (const std::string& l : default_lines) if (!old_lines.count(l)) ++r.restored;
  map = DefaultShortcuts();
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------------
SequenceShortcuts::BindResult SequenceShortcuts::Bind(const std::string& keys, const std::string& command, bool replace) {
  if (keys.size() != 2 || command.empty()) return BindResult::Invalid;
  std::string k;
  for (char c : keys) {
    if (!IsAsciiLetter(c)) return BindResult::Invalid;
    k.push_back(UpperAscii(c));
  }
  auto it = bindings_.find(k);
  if (it == bindings_.end()) {
    bindings_[k] = command;
    return BindResult::Bound;
  }
  if (it->second == command) return BindResult::Unchanged;
  if (!replace) return BindResult::Conflict;
  it->second = command;
  return BindResult::Replaced;
}

bool SequenceShortcuts::Unbind(const std::string& keys) {
  if (keys.size() != 2) return false;
  std::string k;
  for (char c : keys) k.push_back(UpperAscii(c));
  return bindings_.erase(k) > 0;
}

std::string SequenceShortcuts::CommandFor(const std::string& keys) const {
  if (keys.size() != 2) return "";
  std::string k;
  for (char c : keys) k.push_back(UpperAscii(c));
  auto it = bindings_.find(k);
  return it == bindings_.end() ? "" : it->second;
}

bool SequenceShortcuts::SetTimeoutMs(int ms) {
  if (ms < kMinTimeoutMs || ms > kMaxTimeoutMs) return false;
  timeout_ms_ = ms;
  return true;
}

SequenceShortcuts::KeyResult SequenceShortcuts::Press(char key, long long time_ms) {
  KeyResult r;
  if (!IsAsciiLetter(key)) {
    pending_ = false;
    return r;
  }
  const char k = UpperAscii(key);
  if (pending_ && time_ms - first_time_ > timeout_ms_) pending_ = false;
  if (pending_) {
    pending_ = false;
    auto it = bindings_.find(std::string{first_, k});
    if (it != bindings_.end()) {
      r.status = KeyStatus::Run;
      r.command = it->second;
    }
    return r;
  }
  for (const auto& b : bindings_) {
    if (b.first[0] == k) {
      pending_ = true;
      first_ = k;
      first_time_ = time_ms;
      r.status = KeyStatus::Pending;
      return r;
    }
  }
  return r;
}

std::string SequenceShortcuts::ToText() const {
  std::string out;
  for (const auto& b : bindings_) out += b.first + "=" + b.second + "\n";
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------------
bool PromptHistory::SetCapacity(int n) {
  if (n < 0 || n > kMaxLines) return false;
  capacity_ = n;
  Trim();
  return true;
}

void PromptHistory::Trim() {
  const size_t keep = std::min(lines_.size(), static_cast<size_t>(capacity_));
  lines_.erase(lines_.begin(), lines_.end() - static_cast<std::ptrdiff_t>(keep));
}

void PromptHistory::Add(const std::string& text) {
  std::string piece;
  for (size_t i = 0; i <= text.size(); ++i) {
    if (i == text.size() || text[i] == '\n' || text[i] == '\r') {
      if (!piece.empty()) lines_.push_back(piece);
      piece.clear();
    } else {
      piece.push_back(text[i]);
    }
  }
  Trim();
}

std::vector<std::string> PromptHistory::Last(int n) const {
  const size_t take = std::min(lines_.size(), static_cast<size_t>(std::max(n, 0)));
  return std::vector<std::string>(lines_.end() - static_cast<std::ptrdiff_t>(take), lines_.end());
}

std::string PromptHistory::ToText() const { return "prompt_history_lines=" + std::to_string(capacity_) + "\n"; }

bool PromptHistory::FromText(const std::string& text, PromptHistory& out) {
  std::string v;
  int n{};
  if (!OneValue(text, "prompt_history_lines", v) || !WholeNumber(v, n) || n > kMaxLines) return false;
  out.capacity_ = n;
  out.Trim();
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------
bool CrosshairSize::SetPercent(int p) {
  if (p < kMinPercent || p > kMaxPercent) return false;
  percent_ = p;
  return true;
}

std::optional<CrosshairArms> CrosshairSize::Arms(double cx, double cy, double w, double h) const {
  if (!(w > 0.0) || !(h > 0.0) || !std::isfinite(w) || !std::isfinite(h) || !std::isfinite(cx) || !std::isfinite(cy)) return {};
  CrosshairArms a;
  a.hy = cy;
  a.vx = cx;
  if (percent_ == kMaxPercent) {
    a.hx1 = w;   // hx0 and vy0 are 0 already: the lines run from the left edge and from the top edge
    a.vy1 = h;
  } else {
    const double hw = 0.5 * percent_ / 100.0 * w, hh = 0.5 * percent_ / 100.0 * h;
    a.hx0 = cx - hw;
    a.hx1 = cx + hw;
    a.vy0 = cy - hh;
    a.vy1 = cy + hh;
  }
  return a;
}

std::string CrosshairSize::ToText() const { return "crosshair_percent=" + std::to_string(percent_) + "\n"; }

bool CrosshairSize::FromText(const std::string& text, CrosshairSize& out) {
  std::string v;
  int n{};
  if (!OneValue(text, "crosshair_percent", v) || !WholeNumber(v, n) || n < kMinPercent || n > kMaxPercent) return false;
  out.percent_ = n;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------
std::string SelectionSets::Trim(const std::string& s) { return TrimBlanks(s); }

bool SelectionSets::Store(const std::string& name, const std::set<int>& ids) {
  const std::string n = Trim(name);
  if (n.empty()) return false;
  sets_[n] = ids;
  return true;
}

bool SelectionSets::StoreCurrent(const std::string& name, const SelectionModel& model) { return Store(name, model.Selected()); }

bool SelectionSets::Has(const std::string& name) const { return sets_.count(Trim(name)) > 0; }

bool SelectionSets::Remove(const std::string& name) { return sets_.erase(Trim(name)) > 0; }

std::vector<std::string> SelectionSets::Names() const {
  std::vector<std::string> v;
  for (const auto& s : sets_) v.push_back(s.first);
  return v;
}

std::vector<int> SelectionSets::Members(const std::string& name) const {
  auto it = sets_.find(Trim(name));
  if (it == sets_.end()) return {};
  return std::vector<int>(it->second.begin(), it->second.end());
}

std::optional<int> SelectionSets::Recall(SelectionModel& model, const std::string& name) const {
  auto it = sets_.find(Trim(name));
  if (it == sets_.end()) return {};
  model.Clear();
  return model.Pick(std::vector<int>(it->second.begin(), it->second.end()));
}

// ---------------------------------------------------------------------------------------------------------------------------------
std::optional<Point3d> PolarPoint(const std::string& text, const Point3d& from, const Vector3d& x_dir, const Vector3d& y_dir) {
  Vector3d xu, yu;
  if (!FinitePoint(from) || !UnitVectors(x_dir, y_dir, xu, yu)) return {};
  const std::optional<Vector3d> off = PolarOffset(text, xu, yu);
  if (!off) return {};
  return from + *off;
}

std::optional<Point3d> SnapFromReference(const Point3d& reference, const std::string& offset, const Vector3d& x_dir, const Vector3d& y_dir) {
  Vector3d xu, yu;
  if (!FinitePoint(reference) || !UnitVectors(x_dir, y_dir, xu, yu)) return {};
  if (offset.find('<') != std::string::npos) {
    const std::optional<Vector3d> off = PolarOffset(offset, xu, yu);
    if (!off) return {};
    return reference + *off;
  }
  std::vector<double> parts;
  size_t start = 0;
  while (true) {
    const size_t comma = offset.find(',', start);
    double v{};
    if (!ReadNumber(offset.substr(start, comma == std::string::npos ? std::string::npos : comma - start), v)) return {};
    parts.push_back(v);
    if (comma == std::string::npos) break;
    start = comma + 1;
  }
  if (parts.size() < 2 || parts.size() > 3) return {};
  const Vector3d zu = ON_CrossProduct(xu, yu);
  Vector3d off = xu * parts[0] + yu * parts[1];
  if (parts.size() == 3) off += zu * parts[2];
  return reference + off;
}

std::optional<Point3d> OrthoConstrain(const Point3d& base, const Point3d& cursor, const Vector3d& right, const Vector3d& up) {
  Vector3d ru, uu;
  if (!FinitePoint(base) || !FinitePoint(cursor) || !UnitVectors(right, up, ru, uu)) return {};
  const Vector3d d = cursor - base;
  const double a = d * ru, b = d * uu;
  if (std::fabs(a) >= std::fabs(b)) return base + ru * a;
  return base + uu * b;
}

// ---------------------------------------------------------------------------------------------------------------------------------
namespace {

// The unit direction from the target to the eye and the distance between them, when the camera is usable.
struct EyeGeometry {
  Vector3d back;
  double dist;
};

std::optional<EyeGeometry> ValidCamera(const ViewCamera& v) {
  if (!AllFinite({v.eye.x, v.eye.y, v.eye.z, v.target.x, v.target.y, v.target.z, v.up.x, v.up.y, v.up.z, v.fov_degrees, v.ortho_half_height})) return {};
  if (!(v.fov_degrees > 0.0 && v.fov_degrees < 180.0)) return {};
  if (v.orthographic && !(v.ortho_half_height > 0.0)) return {};
  const Vector3d to_eye = v.eye - v.target;
  const double dist = to_eye.Length();
  if (!(dist > 0.0)) return {};
  const Vector3d back = to_eye / dist;
  const Vector3d u = v.up - back * (v.up * back);   // the part of the up direction at right angles to the view
  if (!(u.Length() > 1e-9 * v.up.Length())) return {};
  return EyeGeometry{back, dist};
}

}  // namespace

std::optional<ViewCamera> RollView(const ViewCamera& v, double degrees) {
  const auto g = ValidCamera(v);
  if (!g || !std::isfinite(degrees)) return {};
  const Vector3d back = g->back;
  const Vector3d level = v.up - back * (v.up * back);
  const Vector3d up = level / level.Length();
  const double a = degrees * kPi / 180.0;
  ViewCamera r = v;
  const Vector3d rolled = up * std::cos(a) + ON_CrossProduct(back, up) * std::sin(a);
  r.up = rolled;   // a unit vector: the level up direction and the direction at right angles to it and to the view are both unit and at right angles
  return r;
}

std::optional<ViewCamera> DollyView(const ViewCamera& v, double distance) {
  const auto g = ValidCamera(v);
  if (!g || !std::isfinite(distance)) return {};
  const Vector3d back = g->back;
  const double dist = g->dist;
  const double nd = dist - distance;
  if (!(nd > 0.0)) return {};
  ViewCamera r = v;
  r.eye = v.target + back * nd;
  if (v.orthographic) r.ortho_half_height = v.ortho_half_height * nd / dist;
  return r;
}

std::optional<ViewCamera> ToggleProjection(const ViewCamera& v) {
  const auto g = ValidCamera(v);
  if (!g) return {};
  const Vector3d back = g->back;
  const double dist = g->dist;
  const double half_tan = std::tan(0.5 * v.fov_degrees * kPi / 180.0);
  ViewCamera r = v;
  if (v.orthographic) {
    r.orthographic = false;
    r.eye = v.target + back * (v.ortho_half_height / half_tan);
  } else {
    r.orthographic = true;
    r.ortho_half_height = dist * half_tan;
  }
  return r;
}

std::optional<ViewCamera> FrameAllBoxes(const ViewCamera& v, const std::vector<Box3>& boxes) {
  const auto g = ValidCamera(v);
  if (!g || boxes.empty()) return {};
  const Vector3d back = g->back;
  const double dist = g->dist;
  Box3 u = boxes[0];
  for (const Box3& b : boxes) {
    if (!(b.min_x <= b.max_x && b.min_y <= b.max_y && b.min_z <= b.max_z)) return {};
    for (double x : {b.min_x, b.max_x, b.min_y, b.max_y, b.min_z, b.max_z}) if (!std::isfinite(x)) return {};
    u.min_x = std::min(u.min_x, b.min_x);
    u.min_y = std::min(u.min_y, b.min_y);
    u.min_z = std::min(u.min_z, b.min_z);
    u.max_x = std::max(u.max_x, b.max_x);
    u.max_y = std::max(u.max_y, b.max_y);
    u.max_z = std::max(u.max_z, b.max_z);
  }
  const double dx = u.max_x - u.min_x, dy = u.max_y - u.min_y, dz = u.max_z - u.min_z;
  const double radius = 0.5 * std::sqrt(dx * dx + dy * dy + dz * dz);
  if (!(radius > 0.0)) return {};
  ViewCamera r = v;
  r.target = Point3d(0.5 * (u.min_x + u.max_x), 0.5 * (u.min_y + u.max_y), 0.5 * (u.min_z + u.max_z));
  if (v.orthographic) {
    r.eye = r.target + back * dist;
    r.ortho_half_height = radius;
  } else {
    r.eye = r.target + back * (radius / std::sin(0.5 * v.fov_degrees * kPi / 180.0));
  }
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------------
std::optional<ScreenCalibration> ScreenCalibration::FromMeasurement(double drawn_px, double measured_mm) {
  if (!(drawn_px > 0.0) || !(measured_mm > 0.0) || !std::isfinite(drawn_px) || !std::isfinite(measured_mm)) return {};
  ScreenCalibration c;
  c.ppi_ = drawn_px / (measured_mm / 25.4);
  return c;
}

std::optional<ScreenCalibration> ScreenCalibration::FromDiagonal(int width_px, int height_px, double diagonal_inches) {
  if (width_px <= 0 || height_px <= 0 || !(diagonal_inches > 0.0) || !std::isfinite(diagonal_inches)) return {};
  ScreenCalibration c;
  c.ppi_ = std::sqrt(static_cast<double>(width_px) * width_px + static_cast<double>(height_px) * height_px) / diagonal_inches;
  return c;
}

std::optional<double> ScreenCalibration::ModelWidthAtOneToOne(UnitSystem unit, double viewport_px) const {
  const double m = MetersPerUnit(unit);
  if (!(m > 0.0) || !(viewport_px >= 0.0) || !std::isfinite(viewport_px)) return {};
  return viewport_px * (0.0254 / ppi_) / m;
}

std::string ScreenCalibration::ToText() const {
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.17g", ppi_);   // 17 significant digits always read back to the same number
  return std::string("screen_pixels_per_inch=") + buf + "\n";
}

bool ScreenCalibration::FromText(const std::string& text, ScreenCalibration& out) {
  std::string v;
  double d{};
  if (!OneValue(text, "screen_pixels_per_inch", v) || !ReadNumber(v, d) || !(d > 0.0)) return false;
  out.ppi_ = d;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------
Ink InkForBackground(Rgb background) {
  const double on_white = ContrastRatio(background, Rgb{255, 255, 255});
  const double on_black = ContrastRatio(background, Rgb{0, 0, 0});
  return on_white >= on_black ? Ink::White : Ink::Black;
}

Rgb InkRgb(Ink ink) { return ink == Ink::White ? Rgb{255, 255, 255} : Rgb{0, 0, 0}; }

ElementColours DisplayColoursFor(bool switch_by_background, Rgb background, const ElementColours& configured) {
  if (!switch_by_background) return configured;
  const Rgb ink = InkRgb(InkForBackground(background));
  return ElementColours{ink, ink};
}

}  // namespace dino8::kernel::ux
