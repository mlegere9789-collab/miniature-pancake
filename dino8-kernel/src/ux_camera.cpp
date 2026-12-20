#include "dino8/kernel/ux_camera.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace dino8::kernel::ux {

namespace {
const double kPi = 3.14159265358979323846;
}

bool ViewLens::SetLensMm(double mm) {
  if (!(mm >= kMinLensMm && mm <= kMaxLensMm)) return false;
  lens_ = mm;
  return true;
}

bool ViewLens::SetSensorMm(double mm) {
  if (!(mm >= 1.0 && mm <= 100.0)) return false;
  sensor_ = mm;
  return true;
}

double ViewLens::FovDegrees() const { return 2.0 * std::atan(sensor_ / (2.0 * lens_)) * 180.0 / kPi; }

bool ViewLens::SetFromFovDegrees(double fov_degrees) {
  if (!(fov_degrees > 0.0 && fov_degrees < 180.0)) return false;
  double lens = sensor_ / (2.0 * std::tan(0.5 * fov_degrees * kPi / 180.0));
  // A lens a rounding error outside the range (the angle of the 1 mm or 250 mm lens itself) is the end of the range.
  if (lens < kMinLensMm && lens >= kMinLensMm * (1.0 - 1e-9)) lens = kMinLensMm;
  if (lens > kMaxLensMm && lens <= kMaxLensMm * (1.0 + 1e-9)) lens = kMaxLensMm;
  return SetLensMm(lens);
}

std::string ViewLens::ToText() const {
  char buf[64];
  for (int digits = 15; digits <= 17; ++digits) {
    std::snprintf(buf, sizeof buf, "%.*g", digits, lens_);
    if (std::strtod(buf, nullptr) == lens_) break;
  }
  return std::string("view_lens_mm=") + buf + "\n";
}

bool ViewLens::FromText(const std::string& text, ViewLens& out) {
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    const size_t eq = line.find('=');
    if (eq == std::string::npos) continue;
    std::string key = line.substr(0, eq), value = line.substr(eq + 1);
    while (!key.empty() && std::isspace(static_cast<unsigned char>(key.back()))) key.pop_back();
    while (!key.empty() && std::isspace(static_cast<unsigned char>(key.front()))) key.erase(key.begin());
    if (key != "view_lens_mm") continue;
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back()))) value.pop_back();
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.front()))) value.erase(value.begin());
    if (value.empty()) return false;
    char* end = nullptr;
    const double d = std::strtod(value.c_str(), &end);
    if (end == value.c_str() || *end != '\0') return false;
    ViewLens v;
    if (!v.SetLensMm(d)) return false;
    v.sensor_ = out.sensor_;
    out = v;
    return true;
  }
  return false;
}

}  // namespace dino8::kernel::ux
