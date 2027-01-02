#pragma once

#include <string>
#include <vector>

namespace dino8::kernel {

// Climate, daylight and schedule arithmetic for building analysis: analysis periods and hour-of-year conversion, unit conversion,
// adaptive thermal comfort, annual daylight metrics, glare autonomy and schedules. Plain numbers; hourly series are indexed from
// 00:00 on 1 January, `timestep` entries per hour (1 = hourly).

// ---------------------------------------------------------------------------------------------------------------------------
// Calendar and analysis periods (no leap-second or time-zone handling; a year is 365 days, or 366 when `leap`).
int DaysInMonth(int month, bool leap);  // 0 for a month outside 1..12
int DayOfYear(int month, int day, bool leap);  // 1-based; 0 when the date does not exist (Feb 29 needs a leap year)

struct CalDateTime {
  int month = 1, day = 1, hour = 0, minute = 0;
};
// Hour of the year (zero-based, 0 = 1 Jan 00:00, minutes as fractions of an hour) of a date and time; false for a date that does not
// exist, an hour outside 0..23 or a minute outside 0..59.
bool DateTimeToHour(const CalDateTime& dt, bool leap, double& hoy);
// The inverse, rounding to the nearest minute; false for a negative hour, or one at or beyond the end of the year.
bool HourToDateTime(double hoy, bool leap, CalDateTime& out);

// A set of timesteps: the days from (st_month, st_day) to (end_month, end_day) inclusive, and on each of them the hours st_hour ..
// end_hour inclusive, with `timestep` entries per hour. When the start date is later in the year than the end date the period wraps
// past the end of the year (for example 1 December to 28 February).
struct AnalysisPeriod {
  int st_month = 1, st_day = 1, st_hour = 0;
  int end_month = 12, end_day = 31, end_hour = 23;
  int timestep = 1;   // entries per hour, 1..60
  bool leap = false;
};
// False (and `error`) for a date that does not exist, st_hour > end_hour, an hour outside 0..23 or a timestep outside 1..60.
bool ValidatePeriod(const AnalysisPeriod& p, std::string* error = nullptr);
// Number of entries; 0 for an invalid period.
int PeriodCount(const AnalysisPeriod& p);
// The hour-of-year of every entry in chronological order of the period (a wrapping period lists the days of the first year end
// first). Empty for an invalid period.
std::vector<double> PeriodHours(const AnalysisPeriod& p);
// Picks the entries of a full-year series (365 or 366 days x 24 x timestep values) that fall inside the period; empty when the series
// has the wrong length or the period is invalid.
std::vector<double> SliceToPeriod(const std::vector<double>& year_values, const AnalysisPeriod& p);

// ---------------------------------------------------------------------------------------------------------------------------
// Unit conversion between the units of one data type. Every unit has a dimension and a factor to the base unit of that dimension
// (value_base = value * factor, plus an offset for the temperature scales), all from exact definitions (ft = 0.3048 m, lb = 0.45359237
// kg, mph = 0.44704 m/s, International Table Btu = 1055.05585262 J, atm = 101325 Pa, psi = lbf / in^2).
// Units: length m mm cm km in ft yd mi; area m2 cm2 ft2 in2; volume m3 L ft3 gal; mass kg g lb; time s min h; speed m/s km/h mph ft/s kt;
// temperature C F K; temperature difference dC dF; energy J kJ MJ Wh kWh MWh Btu kBtu; power W kW Btu/h; irradiance W/m2 kW/m2 Btu/h-ft2;
// energy per area kWh/m2 Wh/m2 kBtu/ft2 Btu/ft2; illuminance lux fc; pressure Pa kPa bar atm psi; U value W/m2-K Btu/h-ft2-F.
bool ConvertUnit(double value, const std::string& from, const std::string& to, double& out, std::string* error = nullptr);
// The imperial unit of a SI unit and back (same dimension, the customary pair): C -> F, m -> ft, m/s -> mph, kWh -> kBtu, ... ; an empty string
// when the unit has no counterpart (or is not known).
std::string ImperialUnitOf(const std::string& si_unit);
std::string SiUnitOf(const std::string& ip_unit);
// Converts every value of a collection; false (out untouched) for unknown or incompatible units.
bool ConvertCollection(const std::vector<double>& values, const std::string& from, const std::string& to, std::vector<double>& out, std::string* error = nullptr);

// ---------------------------------------------------------------------------------------------------------------------------
// Adaptive thermal comfort in the form of ASHRAE 55-2017 section 5.4.
// Prevailing mean outdoor temperature: the arithmetic mean of the daily mean outdoor temperatures of the last 30 days given (the last 30
// entries when more are passed); at least 7 days are needed, else NaN.
double PrevailingMeanOutdoor(const std::vector<double>& daily_means);
// The model applies to prevailing means from 10.0 to 33.5 C inclusive.
bool AdaptiveApplies(double t_prevailing);
// Neutral (comfort) operative temperature 0.31 t + 17.8.
double AdaptiveNeutral(double t_prevailing);
// Half width of the acceptable band: 3.5 K for 80 % acceptability, 2.5 K for 90 % (any other percentage: NaN).
double AdaptiveHalfWidth(int acceptability_percent);
// Raise of the upper limit by elevated air speed: 0 below 0.6 m/s, 1.2 K from 0.6, 1.8 K from 0.9, 2.2 K from 1.2 m/s.
double AirSpeedUpperRaise(double air_speed);
struct AdaptiveComfortResult {
  bool applicable = false;   // t_prevailing inside 10 .. 33.5
  double neutral = 0;
  double lower = 0, upper = 0;       // limits of operative temperature (the upper includes the air-speed raise)
  double operative = 0;
  bool comfortable = false;          // lower <= operative <= upper
  int condition = 0;                 // -1 below the band, +1 above it, 0 inside
  double degrees_from_neutral = 0;   // operative - neutral
};
// Operative temperature = (air temperature + mean radiant temperature) / 2; with no MRT (NaN) it is the air temperature.
AdaptiveComfortResult AdaptiveComfort(double t_prevailing, double t_air, double t_mrt, double air_speed, int acceptability_percent = 80);
// Percent of the entries (counted where `occupied` is empty or non-zero) that are cold (-1), neutral (0) and hot (+1). Refused (ok false)
// for no counted entries, a size mismatch or a condition other than -1, 0, 1.
struct ComfortPercents {
  bool ok = false;
  double cold = 0, neutral = 0, hot = 0;
  int counted = 0;
};
ComfortPercents SummariseComfort(const std::vector<int>& condition, const std::vector<int>& occupied);

// ---------------------------------------------------------------------------------------------------------------------------
// Annual daylight and sunlight metrics from hourly illuminance (lux) per sensor. `occupied` is one flag per hour (non-zero = occupied).
struct DaylightMetrics {
  bool ok = false;
  std::string error;
  std::vector<double> da, cda;                    // percent of occupied hours per sensor
  std::vector<double> udi_low, udi_useful, udi_high;
  int occupied_hours = 0;
};
// DA: hours with E >= da_lux; continuous DA: each occupied hour scores min(1, E / da_lux); UDI low: E < udi_min, useful: udi_min <= E <= udi_max,
// high: E > udi_max. Refused: no occupied hour, series of unequal length, da_lux <= 0, udi_min > udi_max.
DaylightMetrics ComputeDaylightMetrics(const std::vector<std::vector<double>>& lux, const std::vector<int>& occupied, double da_lux, double udi_min, double udi_max);
// Spatial daylight autonomy: the share (percent, by area weight) of sensors whose DA is at least `time_fraction_percent`.
double SpatialDaylightAutonomy(const std::vector<double>& da, const std::vector<double>& area, double time_fraction_percent);
// Annual sunlight exposure: percent of the sensor area where direct-sun illuminance is at least `lux` for more than `hours` occupied hours.
// Returns -1 when the input is inconsistent (sizes differ, no sensors, total area not positive).
double AnnualSunlightExposure(const std::vector<std::vector<double>>& direct_lux, const std::vector<int>& occupied, const std::vector<double>& area, double lux, int hours);
// Glare autonomy per sensor: percent of occupied hours at which the daylight glare probability is not above the threshold (default 0.4).
// Spatial glare autonomy at one hour: percent (area weighted) of sensors whose probability is not above the threshold at that hour index.
// Returns an empty vector / -1 for inconsistent input.
std::vector<double> GlareAutonomy(const std::vector<std::vector<double>>& dgp, const std::vector<int>& occupied, double threshold = 0.4);
double SpatialGlareAutonomy(const std::vector<std::vector<double>>& dgp, const std::vector<double>& area, int hour_index, double threshold = 0.4);

// Daily light integral in mol per square metre per day: the sum over a day's hourly photosynthetic photon flux density (umol / m^2 / s) of the
// direct, diffuse and reflected parts, times 3600 s, divided by 1e6. -1 when the three series differ in length or are empty.
double DailyLightIntegral(const std::vector<double>& direct, const std::vector<double>& diffuse, const std::vector<double>& reflected, double seconds_per_entry = 3600.0);

}  // namespace dino8::kernel
