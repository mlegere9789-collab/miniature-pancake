#include "dino8/kernel/ux_sq16.h"

#include "dino8/kernel/ux_keys.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace dino8::kernel::ux {

namespace {

const double kPi = 3.14159265358979323846;

std::string TrimBlanks(const std::string& s) {
  size_t b = 0, e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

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

bool WholeNumber(const std::string& s, int& out) {
  if (s.empty() || s.size() > 9) return false;
  for (char c : s) if (c < '0' || c > '9') return false;
  out = std::atoi(s.c_str());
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

bool UnitVectors(const Vector3d& x_dir, const Vector3d& y_dir, Vector3d& xu, Vector3d& yu) {
  const double lx = x_dir.Length(), ly = y_dir.Length();
  if (!(lx > 0.0) || !(ly > 0.0) || !std::isfinite(lx) || !std::isfinite(ly)) return false;
  xu = x_dir / lx;
  yu = y_dir / ly;
  return std::fabs(xu * yu) <= 1e-9;
}

bool FinitePoint(const Point3d& p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
bool FiniteVector(const Vector3d& p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }

// The offset of "distance<angle" in the plane; nullopt for any other text.
std::optional<Vector3d> PolarOffset(const std::string& text, const Vector3d& xu, const Vector3d& yu) {
  const size_t lt = text.find('<');
  if (lt == std::string::npos || text.find('<', lt + 1) != std::string::npos) return std::nullopt;
  double dist = 0, angle = 0;
  if (!ReadNumber(text.substr(0, lt), dist) || !ReadNumber(text.substr(lt + 1), angle)) return std::nullopt;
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
    if (!std::isalpha(static_cast<unsigned char>(c)) || static_cast<unsigned char>(c) > 127) return BindResult::Invalid;
    k.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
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
  for (char c : keys) k.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
  return bindings_.erase(k) > 0;
}

std::string SequenceShortcuts::CommandFor(const std::string& keys) const {
  if (keys.size() != 2) return "";
  std::string k;
  for (char c : keys) k.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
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
  if (!std::isalpha(static_cast<unsigned char>(key)) || static_cast<unsigned char>(key) > 127) {
    pending_ = false;
    return r;
  }
  const char k = static_cast<char>(std::toupper(static_cast<unsigned char>(key)));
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
  if (static_cast<int>(lines_.size()) > capacity_) lines_.erase(lines_.begin(), lines_.end() - capacity_);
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
  if (n <= 0) return {};
  const size_t take = std::min(lines_.size(), static_cast<size_t>(n));
  return std::vector<std::string>(lines_.end() - static_cast<std::ptrdiff_t>(take), lines_.end());
}

std::string PromptHistory::ToText() const { return "prompt_history_lines=" + std::to_string(capacity_) + "\n"; }

bool PromptHistory::FromText(const std::string& text, PromptHistory& out) {
  std::string v;
  int n = 0;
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
  if (!(w > 0.0) || !(h > 0.0) || !std::isfinite(w) || !std::isfinite(h) || !std::isfinite(cx) || !std::isfinite(cy)) return std::nullopt;
  CrosshairArms a;
  a.hy = cy;
  a.vx = cx;
  if (percent_ == kMaxPercent) {
    a.hx0 = 0;
    a.hx1 = w;
    a.vy0 = 0;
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
  int n = 0;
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
  if (it == sets_.end()) return std::nullopt;
  model.Clear();
  return model.Pick(std::vector<int>(it->second.begin(), it->second.end()));
}

// ---------------------------------------------------------------------------------------------------------------------------------
std::optional<Point3d> PolarPoint(const std::string& text, const Point3d& from, const Vector3d& x_dir, const Vector3d& y_dir) {
  Vector3d xu, yu;
  if (!FinitePoint(from) || !UnitVectors(x_dir, y_dir, xu, yu)) return std::nullopt;
  const std::optional<Vector3d> off = PolarOffset(text, xu, yu);
  if (!off) return std::nullopt;
  return from + *off;
}

std::optional<Point3d> SnapFromReference(const Point3d& reference, const std::string& offset, const Vector3d& x_dir, const Vector3d& y_dir) {
  Vector3d xu, yu;
  if (!FinitePoint(reference) || !UnitVectors(x_dir, y_dir, xu, yu)) return std::nullopt;
  if (offset.find('<') != std::string::npos) {
    const std::optional<Vector3d> off = PolarOffset(offset, xu, yu);
    if (!off) return std::nullopt;
    return reference + *off;
  }
  std::vector<double> parts;
  size_t start = 0;
  while (true) {
    const size_t comma = offset.find(',', start);
    double v = 0;
    if (!ReadNumber(offset.substr(start, comma == std::string::npos ? std::string::npos : comma - start), v)) return std::nullopt;
    parts.push_back(v);
    if (comma == std::string::npos) break;
    start = comma + 1;
  }
  if (parts.size() < 2 || parts.size() > 3) return std::nullopt;
  const Vector3d zu = ON_CrossProduct(xu, yu);
  Vector3d off = xu * parts[0] + yu * parts[1];
  if (parts.size() == 3) off += zu * parts[2];
  return reference + off;
}

std::optional<Point3d> OrthoConstrain(const Point3d& base, const Point3d& cursor, const Vector3d& right, const Vector3d& up) {
  Vector3d ru, uu;
  if (!FinitePoint(base) || !FinitePoint(cursor) || !UnitVectors(right, up, ru, uu)) return std::nullopt;
  const Vector3d d = cursor - base;
  const double a = d * ru, b = d * uu;
  if (std::fabs(a) >= std::fabs(b)) return base + ru * a;
  return base + uu * b;
}

// ---------------------------------------------------------------------------------------------------------------------------------
namespace {

bool ValidCamera(const ViewCamera& v, Vector3d& back, Vector3d& up_unit, double& dist) {
  if (!FinitePoint(v.eye) || !FinitePoint(v.target) || !FiniteVector(v.up) || !std::isfinite(v.fov_degrees) || !std::isfinite(v.ortho_half_height)) return false;
  if (!(v.fov_degrees > 0.0 && v.fov_degrees < 180.0)) return false;
  if (v.orthographic && !(v.ortho_half_height > 0.0)) return false;
  const Vector3d to_eye = v.eye - v.target;
  dist = to_eye.Length();
  if (!(dist > 0.0)) return false;
  back = to_eye / dist;
  Vector3d u = v.up - back * (v.up * back);   // the part of the up direction at right angles to the view
  const double ul = u.Length();
  if (!(ul > 1e-9 * v.up.Length())) return false;
  up_unit = u / ul;
  return true;
}

}  // namespace

std::optional<ViewCamera> RollView(const ViewCamera& v, double degrees) {
  Vector3d back, up;
  double dist;
  if (!ValidCamera(v, back, up, dist) || !std::isfinite(degrees)) return std::nullopt;
  const double a = degrees * kPi / 180.0;
  ViewCamera r = v;
  const Vector3d rolled = up * std::cos(a) + ON_CrossProduct(back, up) * std::sin(a);
  r.up = rolled / rolled.Length();
  return r;
}

std::optional<ViewCamera> DollyView(const ViewCamera& v, double distance) {
  Vector3d back, up;
  double dist;
  if (!ValidCamera(v, back, up, dist) || !std::isfinite(distance)) return std::nullopt;
  const double nd = dist - distance;
  if (!(nd > 0.0)) return std::nullopt;
  ViewCamera r = v;
  r.eye = v.target + back * nd;
  if (v.orthographic) r.ortho_half_height = v.ortho_half_height * nd / dist;
  return r;
}

std::optional<ViewCamera> ToggleProjection(const ViewCamera& v) {
  Vector3d back, up;
  double dist;
  if (!ValidCamera(v, back, up, dist)) return std::nullopt;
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
  Vector3d back, up;
  double dist;
  if (!ValidCamera(v, back, up, dist) || boxes.empty()) return std::nullopt;
  Box3 u = boxes[0];
  for (const Box3& b : boxes) {
    if (!(b.min_x <= b.max_x && b.min_y <= b.max_y && b.min_z <= b.max_z)) return std::nullopt;
    if (!std::isfinite(b.min_x + b.max_x + b.min_y + b.max_y + b.min_z + b.max_z)) return std::nullopt;
    u.min_x = std::min(u.min_x, b.min_x);
    u.min_y = std::min(u.min_y, b.min_y);
    u.min_z = std::min(u.min_z, b.min_z);
    u.max_x = std::max(u.max_x, b.max_x);
    u.max_y = std::max(u.max_y, b.max_y);
    u.max_z = std::max(u.max_z, b.max_z);
  }
  const double dx = u.max_x - u.min_x, dy = u.max_y - u.min_y, dz = u.max_z - u.min_z;
  const double radius = 0.5 * std::sqrt(dx * dx + dy * dy + dz * dz);
  if (!(radius > 0.0)) return std::nullopt;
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
  if (!(drawn_px > 0.0) || !(measured_mm > 0.0) || !std::isfinite(drawn_px) || !std::isfinite(measured_mm)) return std::nullopt;
  ScreenCalibration c;
  c.ppi_ = drawn_px / (measured_mm / 25.4);
  return c;
}

std::optional<ScreenCalibration> ScreenCalibration::FromDiagonal(int width_px, int height_px, double diagonal_inches) {
  if (width_px <= 0 || height_px <= 0 || !(diagonal_inches > 0.0) || !std::isfinite(diagonal_inches)) return std::nullopt;
  ScreenCalibration c;
  c.ppi_ = std::sqrt(static_cast<double>(width_px) * width_px + static_cast<double>(height_px) * height_px) / diagonal_inches;
  return c;
}

std::optional<double> ScreenCalibration::ModelWidthAtOneToOne(UnitSystem unit, double viewport_px) const {
  const double m = MetersPerUnit(unit);
  if (!(m > 0.0) || !(viewport_px >= 0.0) || !std::isfinite(viewport_px)) return std::nullopt;
  return viewport_px * (0.0254 / ppi_) / m;
}

std::string ScreenCalibration::ToText() const {
  char buf[64];
  for (int digits = 15; digits <= 17; ++digits) {
    std::snprintf(buf, sizeof buf, "%.*g", digits, ppi_);
    if (std::strtod(buf, nullptr) == ppi_) break;
  }
  return std::string("screen_pixels_per_inch=") + buf + "\n";
}

bool ScreenCalibration::FromText(const std::string& text, ScreenCalibration& out) {
  std::string v;
  double d = 0;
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
