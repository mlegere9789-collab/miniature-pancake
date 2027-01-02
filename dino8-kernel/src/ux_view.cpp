#include "dino8/kernel/ux_view.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace dino8::kernel::ux {

namespace {

const double kPi = 3.14159265358979323846;

// The shortest decimal text that reads back as exactly `v` (floating-point std::to_chars is not in every standard library the project builds with).
std::string ShortestDouble(double v) {
  char buf[40];
  for (int p = 1; p <= 17; ++p) {
    std::snprintf(buf, sizeof buf, "%.*g", p, v);
    if (std::strtod(buf, nullptr) == v) break;
  }
  return buf;
}

std::string Trim(const std::string& s) {
  size_t b = 0, e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

double Rad(double deg) { return deg * kPi / 180.0; }

}  // namespace

std::optional<PerspectiveView> FrameBoxes(const PerspectiveView& view, const std::vector<Box3>& boxes) {
  if (boxes.empty() || !(view.fov_degrees > 0.0 && view.fov_degrees < 180.0)) return std::nullopt;
  Box3 u = boxes[0];
  for (const Box3& b : boxes) {
    if (b.min_x > b.max_x || b.min_y > b.max_y || b.min_z > b.max_z) return std::nullopt;
    u.min_x = std::min(u.min_x, b.min_x);
    u.min_y = std::min(u.min_y, b.min_y);
    u.min_z = std::min(u.min_z, b.min_z);
    u.max_x = std::max(u.max_x, b.max_x);
    u.max_y = std::max(u.max_y, b.max_y);
    u.max_z = std::max(u.max_z, b.max_z);
  }
  const ON_3dVector dir = view.target - view.eye;
  const double len = dir.Length();
  if (!(len > 0.0)) return std::nullopt;
  const double dx = u.max_x - u.min_x, dy = u.max_y - u.min_y, dz = u.max_z - u.min_z;
  const double radius = 0.5 * std::sqrt(dx * dx + dy * dy + dz * dz);
  if (!(radius > 0.0)) return std::nullopt;
  const Point3d centre(0.5 * (u.min_x + u.max_x), 0.5 * (u.min_y + u.max_y), 0.5 * (u.min_z + u.max_z));
  const double d = radius / std::sin(Rad(view.fov_degrees) / 2.0);
  PerspectiveView out = view;
  out.target = centre;
  out.eye = centre - dir * (d / len);
  return out;
}

PlanArea VisibleAreaOnTargetPlane(const PerspectiveView& v, double aspect) {
  const double d = v.eye.DistanceTo(v.target);
  const double hh = d * std::tan(Rad(v.fov_degrees) / 2.0);
  return PlanArea{v.target.x, v.target.y, hh * aspect, hh};
}

PlanView ToPlan(const PerspectiveView& v, double aspect) {
  const PlanArea a = VisibleAreaOnTargetPlane(v, aspect);
  return PlanView{a.centre_x, a.centre_y, a.half_width, a.half_height};
}

PerspectiveView ToPerspective(const PlanView& plan, double target_z, double fov_degrees) {
  PerspectiveView v;
  v.fov_degrees = fov_degrees;
  v.target = Point3d(plan.centre_x, plan.centre_y, target_z);
  v.eye = Point3d(plan.centre_x, plan.centre_y, target_z + plan.half_height / std::tan(Rad(fov_degrees) / 2.0));
  return v;
}

void TogglePlanPerspective(ViewToggle& t, double aspect) {
  if (!t.plan) {
    t.plan_view = ToPlan(t.perspective, aspect);
    t.plan = true;
  } else {
    t.perspective = ToPerspective(t.plan_view, t.perspective.target.z, t.perspective.fov_degrees);
    t.plan = false;
  }
}

// ---------------------------------------------------------------------------------------------------------------------------------
std::optional<CustomUnit> CustomUnit::Make(const std::string& name, const std::string& abbreviation, double metres_per_unit) {
  const std::string n = Trim(name), a = Trim(abbreviation);
  if (n.empty() || a.empty() || !(metres_per_unit > 0.0) || !std::isfinite(metres_per_unit)) return std::nullopt;
  if (n.find('|') != std::string::npos || a.find('|') != std::string::npos) return std::nullopt;
  CustomUnit u;
  u.name_ = n;
  u.abbr_ = a;
  u.metres_ = metres_per_unit;
  return u;
}

std::string CustomUnit::Format(double v, int decimals) const {
  const int d = decimals < 0 ? 0 : decimals > 12 ? 12 : decimals;
  char buf[400];
  std::snprintf(buf, sizeof buf, "%.*f", d, v);
  return std::string(buf) + " " + abbr_;
}

std::string CustomUnit::ToText() const {
  return "custom_unit=" + name_ + "|" + abbr_ + "|" + ShortestDouble(metres_) + "\n";
}

std::optional<CustomUnit> CustomUnit::FromText(const std::string& text) {
  const std::string t = Trim(text);
  if (t.rfind("custom_unit=", 0) != 0 || t.find('\n') != std::string::npos) return std::nullopt;
  const std::string body = t.substr(12);
  const size_t p1 = body.find('|');
  if (p1 == std::string::npos) return std::nullopt;
  const size_t p2 = body.find('|', p1 + 1);
  if (p2 == std::string::npos) return std::nullopt;
  const std::string num = body.substr(p2 + 1);
  char* end = nullptr;
  const double m = std::strtod(num.c_str(), &end);
  if (num.empty() || end == num.c_str() || *end != '\0') return std::nullopt;
  return Make(body.substr(0, p1), body.substr(p1 + 1, p2 - p1 - 1), m);
}

// ---------------------------------------------------------------------------------------------------------------------------------
std::vector<std::string> FilterNames(const std::vector<std::string>& names, const std::string& query) {
  const std::string q = Lower(Trim(query));
  std::vector<std::string> out;
  for (const std::string& n : names) if (q.empty() || Lower(n).find(q) != std::string::npos) out.push_back(n);
  return out;
}

void TypeAheadFilter::Refilter() {
  // Always from the whole list: deleting a character widens the list again.
  visible_ = FilterNames(all_, text_);
}

void TypeAheadFilter::Type(char c) {
  text_.push_back(c);
  Refilter();
}

void TypeAheadFilter::Backspace() {
  if (!text_.empty()) text_.pop_back();
  Refilter();
}

void TypeAheadFilter::Clear() {
  text_.clear();
  Refilter();
}

std::vector<std::string> SearchRecentFiles(const std::vector<std::string>& recent, const std::string& query) {
  return FilterNames(recent, query);
}

}  // namespace dino8::kernel::ux
