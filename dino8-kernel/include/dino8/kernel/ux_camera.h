#pragma once

// The lens of the viewport camera (namespace dino8::kernel::ux): focal length in millimetres and the field of view it gives on the sensor.

#include <string>

namespace dino8::kernel::ux {

class ViewLens {
 public:
  static constexpr double kMinLensMm = 1.0;
  static constexpr double kMaxLensMm = 250.0;
  static constexpr double kDefaultLensMm = 50.0;
  static constexpr double kDefaultSensorMm = 36.0;   // the 36 mm width of the full-frame 35 mm film format

  bool SetLensMm(double mm);                // 1 to 250 inclusive; anything else (NaN included) is refused and changes nothing
  double LensMm() const { return lens_; }
  bool SetSensorMm(double mm);              // 1 to 100 inclusive, else refused
  double SensorMm() const { return sensor_; }
  // The angle of view across the sensor in degrees: 2 atan(sensor / (2 lens)), so tan(fov / 2) = sensor / (2 lens).
  double FovDegrees() const;
  // Chooses the lens that gives this angle of view on the sensor: lens = sensor / (2 tan(fov / 2)). Refused (false, unchanged) unless 0 < fov < 180
  // and the lens it needs is within 1 to 250 mm (a lens a relative 1e-9 outside the range, a rounding error of the angle of the 1 or 250 mm lens itself, counts as its end).
  bool SetFromFovDegrees(double fov_degrees);
  std::string ToText() const;               // "view_lens_mm=50": the lens, shortest text that reads back exactly
  static bool FromText(const std::string& text, ViewLens& out);   // false (out unchanged) if missing, not a number or out of range

 private:
  double lens_ = kDefaultLensMm;
  double sensor_ = kDefaultSensorMm;
};

}  // namespace dino8::kernel::ux
