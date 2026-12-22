#include "dino8/kernel/ux_sq23.h"

#include "dino8/kernel/ux_keys.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>

namespace dino8::kernel::ux {

namespace {

const double kPi = 3.14159265358979323846;

bool Finite3(const Point3d& p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
bool Finite3(const Vector3d& p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }

// A camera is valid when every number is finite, the field of view is inside 0..180 degrees (perspective), the half height is above 0 (orthographic), eye and
// target are apart and the up direction is neither zero nor along the view.
bool CameraValid(const ViewCamera& v) {
  if (!Finite3(v.eye) || !Finite3(v.target) || !Finite3(v.up) || !std::isfinite(v.fov_degrees) || !std::isfinite(v.ortho_half_height)) return false;
  if (!(v.fov_degrees > 0.0 && v.fov_degrees < 180.0)) return false;
  if (v.orthographic && !(v.ortho_half_height > 0.0)) return false;
  const Vector3d to_eye = v.eye - v.target;
  const double dist = to_eye.Length();
  if (!(dist > 0.0)) return false;
  const Vector3d back = to_eye / dist;
  const Vector3d u = v.up - back * (v.up * back);
  return u.Length() > 1e-9 * v.up.Length();
}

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

bool WholeNumber(const std::string& v, int lo, int hi, int& out) {
  if (v.empty() || v.size() > 9) return false;
  for (char c : v) if (c < '0' || c > '9') return false;
  const int n = std::atoi(v.c_str());
  if (n < lo || n > hi) return false;
  out = n;
  return true;
}

// A positive number as plain decimal text (no exponent) with the fewest decimals that read back as the same number.
std::string Shortest(double v) {
  std::vector<char> buf(700);
  for (int decimals = 0; decimals <= 340; ++decimals) {
    std::snprintf(buf.data(), buf.size(), "%.*f", decimals, v);
    if (std::strtod(buf.data(), nullptr) == v) return buf.data();
  }
  return buf.data();
}

// Digits, then optionally a point and at least one digit.
bool PlainDecimal(const std::string& s, double& out) {
  size_t i = 0;
  while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
  if (i == 0) return false;
  if (i < s.size()) {
    if (s[i] != '.') return false;
    const size_t frac = ++i;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
    if (i == frac || i != s.size()) return false;
  }
  out = std::strtod(s.c_str(), nullptr);
  return true;
}

char Low(char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }

bool SameName(const std::string& a, const std::string& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) if (Low(a[i]) != Low(b[i])) return false;
  return true;
}

// An English name: ASCII letters, digits and '-'. A localized name: any bytes but blanks and control characters (UTF-8 text is fine); neither starts with '_'.
bool ValidEnglish(const std::string& s) {
  if (s.empty()) return false;
  for (char c : s) {
    const unsigned char u = static_cast<unsigned char>(c);
    if (!(std::isalnum(u) && u < 128) && c != '-') return false;
  }
  return true;
}

bool ValidLocalized(const std::string& s) {
  if (s.empty() || s[0] == '_') return false;
  for (char c : s) {
    const unsigned char u = static_cast<unsigned char>(c);
    if (u <= 0x20 || u == 0x7f) return false;
  }
  return true;
}

std::string ReadAll(const std::string& path, bool& exists) {
  std::ifstream in(path, std::ios::binary);
  exists = static_cast<bool>(in);
  if (!in) return "";
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

bool WriteAll(const std::string& path, const std::string& bytes) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  if (!out) return false;
  out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  out.flush();
  return static_cast<bool>(out);
}

// Where a coordinate a opens a popup of `size` inside lo .. lo + len (size <= len): at a; if that reaches past the end, ending at a instead; then the nearest
// position inside.
int Fit(int a, int size, int lo, int len) {
  int pos = a;
  if (pos + size > lo + len) pos = a - size;
  const int last = lo + len - size;
  if (pos > last) pos = last;
  if (pos < lo) pos = lo;
  return pos;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------------------
std::optional<size_t> ActiveMonitor(int px, int py, const std::vector<PopupRect>& monitors) {
  std::optional<size_t> best;
  long long best_d = 0;
  for (size_t i = 0; i < monitors.size(); ++i) {
    const PopupRect& m = monitors[i];
    if (m.w <= 0 || m.h <= 0) continue;
    const long long dx = px < m.x ? m.x - px : (px > m.x + m.w - 1 ? px - (m.x + m.w - 1) : 0);
    const long long dy = py < m.y ? m.y - py : (py > m.y + m.h - 1 ? py - (m.y + m.h - 1) : 0);
    const long long d = dx * dx + dy * dy;
    if (d == 0) return i;
    if (!best || d < best_d) { best = i; best_d = d; }
  }
  return best;
}

std::optional<PopupRect> PlacePopup(int ax, int ay, int w, int h, const PopupRect& monitor) {
  if (w <= 0 || h <= 0 || monitor.w <= 0 || monitor.h <= 0) return std::nullopt;
  const int ww = std::min(w, monitor.w), hh = std::min(h, monitor.h);
  return PopupRect{Fit(ax, ww, monitor.x, monitor.w), Fit(ay, hh, monitor.y, monitor.h), ww, hh};
}

std::optional<PlacedPopup> PlacePopupOnDisplays(int ax, int ay, int w, int h, const std::vector<PopupRect>& monitors) {
  const auto m = ActiveMonitor(ax, ay, monitors);
  if (!m) return std::nullopt;
  const auto r = PlacePopup(ax, ay, w, h, monitors[*m]);
  if (!r) return std::nullopt;
  return PlacedPopup{*m, *r};
}

// ---------------------------------------------------------------------------------------------------------------------------------
std::optional<CustomScale> CustomScale::Make(double paper, double model) {
  if (!std::isfinite(paper) || !std::isfinite(model) || !(paper > 0.0) || !(model > 0.0)) return std::nullopt;
  CustomScale s;
  s.paper_ = paper;
  s.model_ = model;
  return s;
}

std::optional<CustomScale> CustomScale::Parse(const std::string& text) {
  const size_t colon = text.find(':');
  if (colon == std::string::npos || text.find(':', colon + 1) != std::string::npos) return std::nullopt;
  double p = 0, m = 0;
  if (!PlainDecimal(TrimBlanks(text.substr(0, colon)), p) || !PlainDecimal(TrimBlanks(text.substr(colon + 1)), m)) return std::nullopt;
  return Make(p, m);
}

std::string CustomScale::Text() const { return Shortest(paper_) + ":" + Shortest(model_); }

// ---------------------------------------------------------------------------------------------------------------------------------
std::optional<ViewCamera> ResetViewTarget(const ViewCamera& v, Point3d point) {
  if (!CameraValid(v) || v.orthographic || !Finite3(point)) return std::nullopt;
  ViewCamera r = v;
  r.target = point;
  if (!CameraValid(r)) return std::nullopt;
  return r;
}

std::optional<ViewCamera> ZoomView(const ViewCamera& v, double factor) {
  if (!CameraValid(v) || !std::isfinite(factor) || !(factor > 0.0)) return std::nullopt;
  ViewCamera r = v;
  if (v.orthographic) r.ortho_half_height = v.ortho_half_height / factor;
  else r.eye = v.target + (v.eye - v.target) / factor;
  if (!CameraValid(r)) return std::nullopt;
  return r;
}

std::optional<ViewCamera> FrameSelection(const ViewCamera& v, const std::vector<Box3>& boxes, double margin) {
  if (!CameraValid(v) || boxes.empty() || !std::isfinite(margin) || margin < 0.0 || margin > 1.0) return std::nullopt;
  double lo[3], hi[3];
  for (size_t i = 0; i < boxes.size(); ++i) {
    const Box3& b = boxes[i];
    const double mn[3] = {b.min_x, b.min_y, b.min_z}, mx[3] = {b.max_x, b.max_y, b.max_z};
    for (int k = 0; k < 3; ++k) {
      if (!std::isfinite(mn[k]) || !std::isfinite(mx[k]) || mn[k] > mx[k]) return std::nullopt;
      if (i == 0 || mn[k] < lo[k]) lo[k] = mn[k];
      if (i == 0 || mx[k] > hi[k]) hi[k] = mx[k];
    }
  }
  const double dx = hi[0] - lo[0], dy = hi[1] - lo[1], dz = hi[2] - lo[2];
  const double radius = 0.5 * std::sqrt(dx * dx + dy * dy + dz * dz);
  if (!(radius > 0.0)) return std::nullopt;
  ViewCamera r = v;
  r.target = Point3d(0.5 * (lo[0] + hi[0]), 0.5 * (lo[1] + hi[1]), 0.5 * (lo[2] + hi[2]));
  const double shown = radius * (1.0 + margin);
  if (v.orthographic) {
    r.ortho_half_height = shown;
    const Vector3d back = (v.eye - v.target) / (v.eye - v.target).Length();
    r.eye = r.target + back * (v.eye - v.target).Length();
  } else {
    const Vector3d back = (v.eye - v.target) / (v.eye - v.target).Length();
    r.eye = r.target + back * (shown / std::sin(v.fov_degrees * kPi / 360.0));
  }
  return r;
}

bool ViewLock::LockToActive(std::optional<int> active_id) {
  if (!active_id) return false;
  locked_ = active_id;
  return true;
}

bool ViewLock::Clear() {
  const bool had = locked_.has_value();
  locked_.reset();
  return had;
}

ViewCamera ViewLock::Follow(const ViewCamera& v, int object_id, Point3d from, Point3d to) const {
  if (!locked_ || *locked_ != object_id || !Finite3(from) || !Finite3(to)) return v;
  const Vector3d d = to - from;
  ViewCamera r = v;
  r.eye = v.eye + d;
  r.target = v.target + d;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------------
bool SaveWithBackup(const std::string& path, const std::string& content, bool make_backup) {
  bool existed = false;
  const std::string old = ReadAll(path, existed);
  if (make_backup && existed && !WriteAll(path + ".bak", old)) return false;
  return WriteAll(path, content);
}

bool IncrementalSavePolicy::SetPercent(int percent) {
  if (percent < 0 || percent > 100) return false;
  percent_ = percent;
  return true;
}

std::optional<bool> IncrementalSavePolicy::NeedsFullSave(long long unused_bytes, long long total_bytes) const {
  if (unused_bytes < 0 || total_bytes < 0 || unused_bytes > total_bytes) return std::nullopt;
  return 100 * unused_bytes > static_cast<long long>(percent_) * total_bytes;
}

std::string IncrementalSavePolicy::ToText() const { return "incremental_save_percent=" + std::to_string(percent_) + "\n"; }

bool IncrementalSavePolicy::FromText(const std::string& text, IncrementalSavePolicy& out) {
  std::string v;
  int n = 0;
  if (!SingleLine(text, "incremental_save_percent", v) || !WholeNumber(v, 0, 100, n)) return false;
  out.percent_ = n;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------
bool CommandNames::Add(const std::string& english, const std::string& localized) {
  if (!ValidEnglish(english) || (!localized.empty() && !ValidLocalized(localized))) return false;
  for (const Entry& e : entries_) {
    if (SameName(e.english, english)) return false;
    if (!localized.empty() && !e.localized.empty() && SameName(e.localized, localized)) return false;
  }
  entries_.push_back({english, localized});
  return true;
}

std::optional<std::string> CommandNames::Resolve(const std::string& text) const {
  const std::string t = TrimBlanks(text);
  if (t.empty()) return std::nullopt;
  if (t[0] == '_') {
    const std::string name = t.substr(1);
    for (const Entry& e : entries_) if (SameName(e.english, name)) return e.english;
    return std::nullopt;
  }
  for (const Entry& e : entries_) if (!e.localized.empty() && SameName(e.localized, t)) return e.english;
  for (const Entry& e : entries_) if (SameName(e.english, t)) return e.english;
  return std::nullopt;
}

// ---------------------------------------------------------------------------------------------------------------------------------
bool CurveSmoothness::SetSegments(int n) {
  if (n < kMin || n > kMax) return false;
  segments_ = n;
  return true;
}

std::optional<int> CurveSmoothness::ArcSegments(double sweep_degrees) const {
  const double s = std::fabs(sweep_degrees);
  if (!std::isfinite(s) || !(s > 0.0) || s > 360.0) return std::nullopt;
  const int n = static_cast<int>(std::ceil(segments_ * s / 360.0 - 1e-9));
  return std::max(n, 1);
}

std::string CurveSmoothness::ToText() const { return "arc_smoothness=" + std::to_string(segments_) + "\n"; }

bool CurveSmoothness::FromText(const std::string& text, CurveSmoothness& out) {
  std::string v;
  int n = 0;
  if (!SingleLine(text, "arc_smoothness", v) || !WholeNumber(v, kMin, kMax, n)) return false;
  out.segments_ = n;
  return true;
}

std::optional<std::vector<Point3d>> ArcPolyline(Point3d centre, double radius, double start_degrees, double sweep_degrees, const CurveSmoothness& smooth) {
  if (!Finite3(centre) || !std::isfinite(radius) || !(radius > 0.0) || !std::isfinite(start_degrees)) return std::nullopt;
  const auto n = smooth.ArcSegments(sweep_degrees);
  if (!n) return std::nullopt;
  std::vector<Point3d> pts;
  pts.reserve(static_cast<size_t>(*n) + 1);
  for (int i = 0; i <= *n; ++i) {
    const double a = (start_degrees + sweep_degrees * i / *n) * kPi / 180.0;
    pts.emplace_back(centre.x + radius * std::cos(a), centre.y + radius * std::sin(a), centre.z);
  }
  return pts;
}

// ---------------------------------------------------------------------------------------------------------------------------------
void ShortcutEditor::Push(const ShortcutMap& before) {
  undo_.push_back(before);
  redo_.clear();
}

bool ShortcutEditor::Bind(const std::string& chord, const std::string& command) {
  const ShortcutMap before = map_;
  const auto r = map_.Bind(chord, command, true);
  if (r != ShortcutMap::BindResult::Bound && r != ShortcutMap::BindResult::Replaced) return false;
  Push(before);
  return true;
}

bool ShortcutEditor::RestoreItem(const std::string& chord) {
  std::string c;
  if (!CanonicalChord(chord, c)) return false;
  const ShortcutMap before = map_;
  const std::string want = DefaultShortcuts().CommandFor(c);
  if (!want.empty()) {
    const auto r = map_.Bind(c, want, true);
    if (r != ShortcutMap::BindResult::Bound && r != ShortcutMap::BindResult::Replaced) return false;
  } else if (!map_.Unbind(c)) {
    return false;
  }
  Push(before);
  return true;
}

bool ShortcutEditor::RestoreAll() {
  if (map_.ToText() == DefaultShortcuts().ToText()) return false;
  Push(map_);
  map_ = DefaultShortcuts();
  return true;
}

bool ShortcutEditor::Undo() {
  if (undo_.empty()) return false;
  redo_.push_back(map_);
  map_ = undo_.back();
  undo_.pop_back();
  return true;
}

bool ShortcutEditor::Redo() {
  if (redo_.empty()) return false;
  undo_.push_back(map_);
  map_ = redo_.back();
  redo_.pop_back();
  return true;
}

bool RecentFilesEditor::Add(const std::string& path) {
  const RecentFileList before = list_;
  list_.Add(path);
  if (list_.ToText() == before.ToText()) return false;
  undo_.push_back(before);
  redo_.clear();
  return true;
}

bool RecentFilesEditor::Reset() {
  if (list_.Entries().empty()) return false;
  undo_.push_back(list_);
  redo_.clear();
  RecentFileList cleared;
  cleared.SetCapacity(list_.Capacity());
  list_ = cleared;
  return true;
}

bool RecentFilesEditor::Undo() {
  if (undo_.empty()) return false;
  redo_.push_back(list_);
  list_ = undo_.back();
  undo_.pop_back();
  return true;
}

bool RecentFilesEditor::Redo() {
  if (redo_.empty()) return false;
  undo_.push_back(list_);
  list_ = redo_.back();
  redo_.pop_back();
  return true;
}

}  // namespace dino8::kernel::ux
