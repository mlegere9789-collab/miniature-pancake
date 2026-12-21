#pragma once

// Thermal comfort of a person indoors by Fanger's heat balance as standardised in ISO 7730 (predicted mean vote and predicted percentage dissatisfied).
// SI units: air and radiant temperature in degrees Celsius, air speed in m/s, relative humidity as a fraction (0..1), metabolic rate in met (1 met = 58.15 W/m2),
// clothing insulation in clo (1 clo = 0.155 m2 K/W). External work is taken as 0. Standard library only.
#include <string>

namespace dino8::kernel::sq17 {

struct ComfortInput {
  double air_temperature = 22.0;        // C
  double radiant_temperature = 22.0;    // C, mean radiant temperature
  double air_speed = 0.1;               // m/s
  double relative_humidity = 0.5;       // 0..1
  double metabolic_rate = 1.2;          // met
  double clothing = 0.5;                // clo
};
struct ComfortResult {
  bool ok = false;
  std::string error;
  double pmv = 0;                       // -3 (cold) .. +3 (hot)
  double ppd = 0;                       // percent, from 5 (at pmv 0) up to 100
  double clothing_surface_temperature = 0;   // C
};
// Valid ranges of ISO 7730: air 10..30 C, radiant 10..40 C, speed 0..1 m/s, humidity 0..1 (a fraction), metabolic rate 0.8..4 met, clothing 0..2 clo; a value outside
// (or not a number) is refused. The clothing surface temperature is solved to 1e-10 K (the iteration of the standard with a much tighter stop).
ComfortResult PredictedMeanVote(const ComfortInput& in);
// PPD = 100 - 95 exp(-0.03353 PMV^4 - 0.2179 PMV^2).
double PredictedPercentDissatisfied(double pmv);

}  // namespace dino8::kernel::sq17
