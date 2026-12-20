#include "dino8/kernel/ux_settings.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace dino8::kernel::ux {

namespace {

std::string Trim(const std::string& s) {
  size_t b = 0, e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

std::string LowerAscii(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

// "key=value" lines: the value of the first line whose key (trimmed) equals `key`; false if none.
bool LineValue(const std::string& text, const std::string& key, std::string& value) {
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    const size_t eq = line.find('=');
    if (eq == std::string::npos) continue;
    if (Trim(line.substr(0, eq)) == key) { value = Trim(line.substr(eq + 1)); return true; }
  }
  return false;
}

bool ParseInt(const std::string& s, int& out) {
  if (s.empty()) return false;
  size_t i = 0;
  if (s[0] == '-' || s[0] == '+') i = 1;
  if (i >= s.size()) return false;
  for (size_t k = i; k < s.size(); ++k) if (!std::isdigit(static_cast<unsigned char>(s[k]))) return false;
  if (s.size() - i > 9) return false;
  out = std::atoi(s.c_str());
  return true;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------------------
bool RecentFileList::SetCapacity(int n) {
  if (n < 0 || n > kMaxCapacity) return false;
  capacity_ = n;
  if (static_cast<int>(entries_.size()) > capacity_) entries_.resize(static_cast<size_t>(capacity_));
  return true;
}

void RecentFileList::Add(const std::string& path) {
  if (path.empty()) return;
  entries_.erase(std::remove(entries_.begin(), entries_.end(), path), entries_.end());
  entries_.insert(entries_.begin(), path);
  if (static_cast<int>(entries_.size()) > capacity_) entries_.resize(static_cast<size_t>(capacity_));
}

bool RecentFileList::Remove(const std::string& path) {
  const auto it = std::find(entries_.begin(), entries_.end(), path);
  if (it == entries_.end()) return false;
  entries_.erase(it);
  return true;
}

std::string RecentFileList::ToText() const {
  std::string s = "recent_capacity=" + std::to_string(capacity_) + "\n";
  for (const std::string& e : entries_) s += "recent=" + e + "\n";
  return s;
}

bool RecentFileList::FromText(const std::string& text, RecentFileList& out) {
  std::string v;
  int cap = 0;
  if (!LineValue(text, "recent_capacity", v) || !ParseInt(v, cap) || cap < 0 || cap > kMaxCapacity) return false;
  RecentFileList r;
  r.capacity_ = cap;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (line.rfind("recent=", 0) != 0) continue;
    const std::string path = line.substr(7);
    if (path.empty() || std::find(r.entries_.begin(), r.entries_.end(), path) != r.entries_.end()) continue;
    if (static_cast<int>(r.entries_.size()) < cap) r.entries_.push_back(path);
  }
  out = r;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------
bool UiScale::SetPercent(int p) {
  if (p < kMinPercent || p > kMaxPercent) return false;
  percent_ = p;
  return true;
}

int UiScale::ScalePixels(int px) const {
  const long long n = static_cast<long long>(px) * percent_;
  return static_cast<int>(n >= 0 ? (n + 50) / 100 : -((-n + 50) / 100));
}

double UiScale::EffectiveFactor(double /*system_scale*/) const { return percent_ / 100.0; }

std::string UiScale::ToText() const { return "ui_scale_percent=" + std::to_string(percent_) + "\n"; }

bool UiScale::FromText(const std::string& text, UiScale& out) {
  std::string v;
  int p = 0;
  if (!LineValue(text, "ui_scale_percent", v) || !ParseInt(v, p) || p < kMinPercent || p > kMaxPercent) return false;
  out.percent_ = p;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------
const char* ThemeName(ThemeChoice t) {
  switch (t) {
    case ThemeChoice::Light: return "light";
    case ThemeChoice::Dark: return "dark";
    case ThemeChoice::FollowSystem: return "system";
  }
  return "";
}

bool ParseTheme(const std::string& text, ThemeChoice& out) {
  const std::string t = LowerAscii(Trim(text));
  if (t == "light") { out = ThemeChoice::Light; return true; }
  if (t == "dark") { out = ThemeChoice::Dark; return true; }
  if (t == "system") { out = ThemeChoice::FollowSystem; return true; }
  return false;
}

bool UseDarkColours(ThemeChoice t, bool system_prefers_dark) {
  switch (t) {
    case ThemeChoice::Light: return false;
    case ThemeChoice::Dark: return true;
    case ThemeChoice::FollowSystem: return system_prefers_dark;
  }
  return false;
}

std::string ThemeToText(ThemeChoice t) { return std::string("theme=") + ThemeName(t) + "\n"; }

bool ThemeFromText(const std::string& text, ThemeChoice& out) {
  std::string v;
  ThemeChoice t;
  if (!LineValue(text, "theme", v) || !ParseTheme(v, t)) return false;
  out = t;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------
std::uint64_t UndoHistory::Usage() const {
  std::uint64_t u = 0;
  for (const Entry& e : undo_) u += e.bytes;
  for (const Entry& e : redo_) u += e.bytes;
  return u;
}

void UndoHistory::Trim() {
  if (max_steps_ != kUnlimitedSteps) {
    while (static_cast<int>(undo_.size()) > max_steps_) undo_.erase(undo_.begin());
  }
  std::uint64_t u = Usage();
  while (u > budget_ && !undo_.empty()) {
    u -= undo_.front().bytes;
    undo_.erase(undo_.begin());
  }
  while (u > budget_ && !redo_.empty()) {
    u -= redo_.front().bytes;
    redo_.erase(redo_.begin());
  }
}

UndoHistory::PushResult UndoHistory::Push(const std::string& label, std::uint64_t bytes) {
  redo_.clear();
  if (max_steps_ == 0) {
    undo_.clear();
    return PushResult::Disabled;
  }
  if (bytes > budget_) {
    undo_.clear();
    return PushResult::TooLarge;
  }
  undo_.push_back({label, bytes});
  Trim();
  return PushResult::Stored;
}

bool UndoHistory::SetMaxSteps(int steps) {
  if (steps != kUnlimitedSteps && (steps < 0 || steps > kMaxStepsSetting)) return false;
  max_steps_ = steps;
  Trim();
  return true;
}

bool UndoHistory::Undo(std::string* label) {
  if (undo_.empty()) return false;
  if (label) *label = undo_.back().label;
  redo_.push_back(undo_.back());
  undo_.pop_back();
  return true;
}

bool UndoHistory::Redo(std::string* label) {
  if (redo_.empty()) return false;
  if (label) *label = redo_.back().label;
  undo_.push_back(redo_.back());
  redo_.pop_back();
  Trim();
  return true;
}

void UndoHistory::SetBudget(std::uint64_t budget_bytes) {
  budget_ = budget_bytes;
  Trim();
}

std::vector<std::string> UndoHistory::UndoLabels() const {
  std::vector<std::string> v;
  for (const Entry& e : undo_) v.push_back(e.label);
  return v;
}

// ---------------------------------------------------------------------------------------------------------------------------------
NumberSlider::NumberSlider(long long min_units, long long max_units, long long step_units, int decimals, long long value_units)
    : min_(min_units), max_(max_units), step_(step_units), value_(value_units), decimals_(decimals) {
  if (value_ < min_) value_ = min_;
  if (value_ > max_) value_ = max_;
}

bool NumberSlider::SetFromText(const std::string& raw) {
  const std::string text = Trim(raw);
  size_t i = 0;
  bool neg = false;
  if (i < text.size() && (text[i] == '-' || text[i] == '+')) { neg = text[i] == '-'; ++i; }
  long long whole = 0;
  int whole_digits = 0;
  for (; i < text.size() && std::isdigit(static_cast<unsigned char>(text[i])); ++i) {
    if (++whole_digits > 15) return false;
    whole = whole * 10 + (text[i] - '0');
  }
  std::string frac;
  if (i < text.size() && text[i] == '.') {
    ++i;
    for (; i < text.size() && std::isdigit(static_cast<unsigned char>(text[i])); ++i) frac.push_back(text[i]);
  }
  if (i != text.size() || (whole_digits == 0 && frac.empty())) return false;
  while (static_cast<int>(frac.size()) > decimals_ && !frac.empty() && frac.back() == '0') frac.pop_back();  // trailing zeros are no extra precision
  if (static_cast<int>(frac.size()) > decimals_) return false;
  while (static_cast<int>(frac.size()) < decimals_) frac.push_back('0');
  long long scale = 1;
  for (int k = 0; k < decimals_; ++k) scale *= 10;
  long long fr = 0;
  for (char c : frac) fr = fr * 10 + (c - '0');
  long long units = whole * scale + fr;
  if (neg) units = -units;
  if (units < min_ || units > max_) return false;
  value_ = units;
  return true;
}

long long NumberSlider::Step(int times) {
  long long v = value_ + static_cast<long long>(times) * step_;
  if (v < min_) v = min_;
  if (v > max_) v = max_;
  value_ = v;
  return value_;
}

bool NumberSlider::WidenRange(long long min_units, long long max_units) {
  if (min_units > min_ || max_units < max_) return false;
  min_ = min_units;
  max_ = max_units;
  return true;
}

double NumberSlider::Value() const {
  double scale = 1.0;
  for (int k = 0; k < decimals_; ++k) scale *= 10.0;
  return static_cast<double>(value_) / scale;
}

std::string NumberSlider::Text() const {
  long long scale = 1;
  for (int k = 0; k < decimals_; ++k) scale *= 10;
  const bool neg = value_ < 0;
  const long long a = neg ? -value_ : value_;
  std::string s = (neg ? "-" : "") + std::to_string(a / scale);
  if (decimals_ > 0) {
    std::string f = std::to_string(a % scale);
    while (static_cast<int>(f.size()) < decimals_) f = "0" + f;
    s += "." + f;
  }
  return s;
}

// ---------------------------------------------------------------------------------------------------------------------------------
bool CanonicalChord(const std::string& text, std::string& out) {
  bool ctrl = false, alt = false, shift = false, meta = false;
  std::string key;
  std::vector<std::string> parts;
  {
    std::string cur;
    for (char c : text) {
      if (c == '+') { parts.push_back(Trim(cur)); cur.clear(); }
      else cur.push_back(c);
    }
    parts.push_back(Trim(cur));
  }
  for (const std::string& raw : parts) {
    const std::string p = LowerAscii(raw);
    if (p.empty()) return false;
    if (p == "ctrl" || p == "control") { if (ctrl) return false; ctrl = true; continue; }
    if (p == "alt" || p == "option") { if (alt) return false; alt = true; continue; }
    if (p == "shift") { if (shift) return false; shift = true; continue; }
    if (p == "meta" || p == "cmd" || p == "command" || p == "win" || p == "super") { if (meta) return false; meta = true; continue; }
    if (!key.empty()) return false;
    std::string k;
    if (p.size() == 1 && std::isalpha(static_cast<unsigned char>(p[0]))) k = std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(p[0]))));
    else if (p.size() == 1 && std::isdigit(static_cast<unsigned char>(p[0]))) k = p;
    else if (p[0] == 'f' && p.size() >= 2 && p.size() <= 3 && std::all_of(p.begin() + 1, p.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; })) {
      const int n = std::atoi(p.c_str() + 1);
      if (n < 1 || n > 24 || p[1] == '0') return false;
      k = "F" + std::to_string(n);
    }
    else if (p == "esc" || p == "escape") k = "Esc";
    else if (p == "enter" || p == "return") k = "Enter";
    else if (p == "tab") k = "Tab";
    else if (p == "space") k = "Space";
    else if (p == "backspace") k = "Backspace";
    else if (p == "delete" || p == "del") k = "Delete";
    else if (p == "insert" || p == "ins") k = "Insert";
    else if (p == "home") k = "Home";
    else if (p == "end") k = "End";
    else if (p == "pageup" || p == "pgup") k = "PageUp";
    else if (p == "pagedown" || p == "pgdn") k = "PageDown";
    else if (p == "up") k = "Up";
    else if (p == "down") k = "Down";
    else if (p == "left") k = "Left";
    else if (p == "right") k = "Right";
    else return false;
    key = k;
  }
  if (key.empty()) return false;
  std::string s;
  if (ctrl) s += "Ctrl+";
  if (alt) s += "Alt+";
  if (shift) s += "Shift+";
  if (meta) s += "Meta+";
  out = s + key;
  return true;
}

ShortcutMap::BindResult ShortcutMap::Bind(const std::string& chord, const std::string& command, bool replace, std::string* existing) {
  std::string c;
  if (!CanonicalChord(chord, c) || Trim(command).empty()) return BindResult::Invalid;
  const std::string cmd = Trim(command);
  auto it = std::lower_bound(bindings_.begin(), bindings_.end(), c, [](const std::pair<std::string, std::string>& b, const std::string& k) { return b.first < k; });
  if (it != bindings_.end() && it->first == c) {
    if (it->second == cmd) return BindResult::Unchanged;
    if (existing) *existing = it->second;
    if (!replace) return BindResult::Conflict;
    it->second = cmd;
    return BindResult::Replaced;
  }
  bindings_.insert(it, {c, cmd});
  return BindResult::Bound;
}

bool ShortcutMap::Unbind(const std::string& chord) {
  std::string c;
  if (!CanonicalChord(chord, c)) return false;
  for (auto it = bindings_.begin(); it != bindings_.end(); ++it) {
    if (it->first == c) { bindings_.erase(it); return true; }
  }
  return false;
}

std::string ShortcutMap::CommandFor(const std::string& chord) const {
  std::string c;
  if (!CanonicalChord(chord, c)) return "";
  for (const auto& b : bindings_) if (b.first == c) return b.second;
  return "";
}

std::vector<std::string> ShortcutMap::ChordsFor(const std::string& command) const {
  std::vector<std::string> v;
  for (const auto& b : bindings_) if (b.second == command) v.push_back(b.first);
  return v;
}

std::string ShortcutMap::ToText() const {
  std::string s;
  for (const auto& b : bindings_) s += b.first + "=" + b.second + "\n";
  return s;
}

bool ShortcutMap::SaveFile(const std::string& path) const {
  const std::string tmp = path + ".tmp";
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    const std::string text = ToText();
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    out.flush();
    if (!out) {
      out.close();
      std::remove(tmp.c_str());
      return false;
    }
  }
  std::error_code ec;
  std::filesystem::rename(tmp, path, ec);
  if (ec) {
    std::remove(tmp.c_str());
    return false;
  }
  return true;
}

bool ShortcutMap::ImportFile(const std::string& path, bool replace_existing, ImportReport& report) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  std::ostringstream ss;
  ss << in.rdbuf();
  report = Import(ss.str(), replace_existing);
  return true;
}

ShortcutMap::ImportReport ShortcutMap::Import(const std::string& text, bool replace_existing) {
  ImportReport r;
  std::istringstream in(text);
  std::string line;
  int n = 0;
  while (std::getline(in, line)) {
    ++n;
    const std::string t = Trim(line);
    if (t.empty() || t[0] == '#') continue;
    const size_t eq = t.find('=');
    if (eq == std::string::npos) { r.bad_lines.push_back(n); continue; }
    switch (Bind(Trim(t.substr(0, eq)), Trim(t.substr(eq + 1)), replace_existing)) {
      case BindResult::Bound: ++r.bound; break;
      case BindResult::Replaced: ++r.replaced; break;
      case BindResult::Unchanged: ++r.unchanged; break;
      case BindResult::Conflict: r.conflict_lines.push_back(n); break;
      case BindResult::Invalid: r.bad_lines.push_back(n); break;
    }
  }
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------------
const std::vector<double>& AngleSnap::Presets() {
  static const std::vector<double> p = {90.0, 45.0, 30.0, 15.0, 10.0, 5.0, 1.0};
  return p;
}

bool AngleSnap::SetIncrement(double degrees) {
  if (degrees == 0.0) { increment_ = 0.0; return true; }
  for (double p : Presets()) {
    if (degrees == p) { increment_ = degrees; return true; }
  }
  return false;
}

double AngleSnap::Snap(double degrees) const {
  if (increment_ == 0.0) return degrees;
  return std::round(degrees / increment_) * increment_;
}

std::string AngleSnap::ToText() const {
  std::ostringstream os;
  os << "angle_snap_degrees=" << increment_ << "\n";
  return os.str();
}

bool AngleSnap::FromText(const std::string& text, AngleSnap& out) {
  std::string v;
  if (!LineValue(text, "angle_snap_degrees", v) || v.empty()) return false;
  char* end = nullptr;
  const double d = std::strtod(v.c_str(), &end);
  if (end == v.c_str() || *end != '\0') return false;
  AngleSnap a;
  if (!a.SetIncrement(d)) return false;
  out = a;
  return true;
}

}  // namespace dino8::kernel::ux
