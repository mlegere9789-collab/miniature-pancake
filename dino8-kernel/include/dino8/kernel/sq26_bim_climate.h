#pragma once

#include <string>
#include <vector>

#include "dino8/kernel/sq24_bim_wind.h"

namespace dino8::kernel {

// SQ26 bim: climate and daylight arithmetic that builds on sq24_bim_climate.h and sq24_bim_wind.h: the adaptive comfort chart, electric
// lighting schedules from annual daylight, and hourly wind series read from weather files. Plain numbers.

// ---------------------------------------------------------------------------------------------------------------------------
// Adaptive comfort chart (ASHRAE 55-2017 section 5.4): the acceptability bands and the operative temperature points against the prevailing
// outdoor temperature. The model applies for prevailing temperatures from 10.0 to 33.5 C inclusive; the neutral temperature is 0.31 t + 17.8,
// the half width 3.5 K (80 %) or 2.5 K (90 %), and the upper limit is raised by the air-speed allowance (0 below 0.6 m/s, 1.2 K from 0.6, 1.8 K from
// 0.9, 2.2 K from 1.2 m/s).
struct ChartPt {
  double x = 0, y = 0;
};
struct AdaptiveChartPoint {
  double prevailing = 0, operative = 0;
  bool applicable = false;  // prevailing inside 10 .. 33.5
  int condition = 0;        // against the chosen band: -1 below it, +1 above it, 0 inside it (limits inclusive) and 0 for a point that does not apply
};
struct AdaptiveChartData {
  bool ok = false;
  std::string error;
  std::vector<ChartPt> neutral_line;  // two points, at prevailing 10 and 33.5
  std::vector<ChartPt> band80, band90;  // closed outlines of four vertices: lower-left, lower-right, upper-right, upper-left
  std::vector<AdaptiveChartPoint> points;  // in input order
  int below = 0, inside = 0, above = 0, not_applicable = 0;  // counts of the points by condition
};
// Builds the chart for pairs (prevailing[i], operative[i]) and a chosen acceptability of 80 or 90 percent. Refused (ok false): lists of different
// length, an acceptability other than 80 or 90, a negative air speed.
AdaptiveChartData BuildAdaptiveChart(const std::vector<double>& prevailing, const std::vector<double>& operative, int acceptability_percent = 80, double air_speed = 0.0);

// ---------------------------------------------------------------------------------------------------------------------------
// Electric lighting schedule from annual daylight. For one sensor with daylight illuminance E (negative values count as 0) and setpoint S, the
// required light output fraction is f = clamp((S - E) / S, 0, 1). Continuous dimming: f <= min_light_fraction gives min_power_fraction; above it the
// power rises linearly from min_power_fraction at f = min_light_fraction to 1 at f = 1. With `switch_off`, f = 0 (daylight alone reaches the
// setpoint) gives 0 instead.
struct DaylightControlSettings {
  double setpoint_lux = 300.0;
  double min_power_fraction = 0.1;  // 0 .. 1
  double min_light_fraction = 0.2;  // 0 .. below 1
  bool switch_off = false;
};
// The power fraction of one sensor; -1 for settings out of range (setpoint <= 0, a fraction outside its range).
double DimmedPowerFraction(double lux, const DaylightControlSettings& s);
struct LightingSchedule {
  bool ok = false;
  std::string error;
  std::vector<double> fraction;  // one value per hour of the series
};
// The schedule of one sensor grid: per hour the mean of the sensor power fractions (weighted by `weights` when given, equal otherwise); an hour
// with a zero `occupied` flag (when `occupied` is given) has fraction 0. Refused: no sensors, series of different length, empty series, a weights
// list of the wrong size or with a negative value or a zero sum, an occupied list of the wrong size, bad settings.
LightingSchedule DaylightControlSchedule(const std::vector<std::vector<double>>& lux_by_sensor, const std::vector<double>& weights, const std::vector<int>& occupied, const DaylightControlSettings& s);

// ---------------------------------------------------------------------------------------------------------------------------
// Hourly wind series from weather files.
struct WeatherLocation {
  std::string city, state, country, source, wmo;
  double latitude = 0, longitude = 0, time_zone = 0, elevation = 0;
};
struct HourlyWind {
  int year = 0, month = 1, day = 1;
  int hour = 0;                  // hour of the day, 0 .. 23 (the interval from hour:00 to hour+1:00)
  double speed = 0;              // m/s
  double direction = 0;          // degrees clockwise from north, the direction the wind comes from, 0 .. below 360
};
struct WindSeries {
  bool ok = false;
  std::string error;             // names the line of the problem
  WeatherLocation location;      // EPW files only
  std::vector<HourlyWind> hours; // in file order; rows with a missing value are left out
  int missing = 0;               // rows left out for a missing wind value
};
// EnergyPlus weather file (EPW): 8 header lines, the first "LOCATION,city,state,country,source,WMO,latitude,longitude,time zone,elevation"; then
// one line per hour of comma separated fields: year, month, day, hour (1 .. 24), minute, flags, ... wind direction in field 21 and wind speed in field
// 22 (1-based; 999 marks a missing value). Years are kept as written. Refused: the first line is not LOCATION, fewer than 8 header lines, no data
// line, a data line with fewer than 22 fields or a non-numeric field in a field read, an hour outside 1..24, a month outside 1..12, a day outside
// 1..31, a speed below 0 or above 99, a direction outside 0..360.
WindSeries ReadEpwWind(const std::string& text);
// Comma separated values with a header line naming the columns (case-insensitive). Columns: year, month, day, hour (0 .. 23) and either speed and
// direction (from, degrees) or the eastward and northward components u and v (m/s, the direction the wind blows towards), from which speed =
// sqrt(u^2 + v^2) and direction = the compass bearing the wind comes from = atan2(-u, -v) in degrees, 0 .. below 360 (0 for u = v = 0). An empty
// field or NaN is a missing value (the row is left out and counted). Refused: a missing required column, a row with too few fields, a field that
// is not a number, a month, day or hour out of range, a negative speed.
WindSeries ReadWindCsv(const std::string& text);
// Month of every entry with its speed and direction, in the form AnalyseWind takes.
std::vector<WindSample> ToWindSamples(const std::vector<HourlyWind>& hours);

}  // namespace dino8::kernel
