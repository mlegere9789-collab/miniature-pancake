#pragma once

#include <string>
#include <vector>

namespace dino8::kernel::sq27 {

// SQ27 bim: arithmetic on hourly series (weather and simulation data). Plain numbers; a series holds `timestep` entries per hour from
// 00:00 on 1 January, a year being 365 days (366 when `leap`).

// ---------------------------------------------------------------------------------------------------------------------------
// Changing the time resolution of a series.
enum class AggOp { Average, Total, Max, Min };

struct Aggregated {
  bool ok = false;
  std::string error;
  std::vector<double> values;   // one value per group, in time order
  std::vector<int> counts;      // number of source entries in every group
};

// Aggregates a full-year series by calendar day (24 x timestep entries per group). Average is the arithmetic mean of the entries of the
// group, Total their sum, Max and Min the largest and the smallest. Refused (ok false): a timestep outside 1..60, or a series whose length is
// not 365 (366) x 24 x timestep.
Aggregated AggregateDaily(const std::vector<double>& series, int timestep, bool leap, AggOp op);
// Aggregates a full-year series by calendar month (31, 28 (29), 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 days): 12 values. Same refusals.
Aggregated AggregateMonthly(const std::vector<double>& series, int timestep, bool leap, AggOp op);
// Aggregates consecutive groups of the given numbers of entries (any series; the sizes must be positive and add up to the series length).
Aggregated AggregateGroups(const std::vector<double>& series, const std::vector<int>& group_sizes, AggOp op);

// Upsamples a series that has `factor` times fewer entries per hour. Hold repeats each entry `factor` times; Linear gives, for entry i and
// sub-step k = 0 .. factor - 1, v[i] + (v[i+1] - v[i]) k / factor, the last entry being repeated (an entry stands for the instant at the start of
// its interval). Refused (empty): factor below 1 or a series without entries. A factor of 1 returns the series as it is.
enum class UpsampleMode { Hold, Linear };
std::vector<double> Upsample(const std::vector<double>& series, int factor, UpsampleMode mode);

// Rate of change per hour: (v[i+1] - v[i]) x timestep for every entry that has a successor (n - 1 values); with `periodic` the last entry
// is followed by the first, giving n values. Empty for a series with fewer than two entries or a timestep below 1.
std::vector<double> RateOfChange(const std::vector<double>& series, int timestep, bool periodic);

// ---------------------------------------------------------------------------------------------------------------------------
// Hours above or below a temperature.
struct HourCount {
  int above = 0;        // entries strictly above the limit
  int below = 0;        // entries strictly below the limit
  int equal = 0;        // entries exactly at the limit
  double hours_above = 0, hours_below = 0;   // the counts divided by the timestep
};
// Counts the entries of a series against a limit. Refused (ok false): a timestep below 1.
struct HourCountResult {
  bool ok = false;
  HourCount count;
};
HourCountResult CountHoursAgainst(const std::vector<double>& temperature, double limit, int timestep);

// Operative temperature: the mean of air and mean radiant temperature weighted by the convective and radiative heat transfer coefficients,
// (hc Ta + hr Tr) / (hc + hr). Both coefficients must be positive, else NaN.
double OperativeTemperature(double air, double mean_radiant, double hc, double hr);
// The operative temperature of every hour from the air and mean radiant series (same length, at least one entry); empty for different
// lengths, no entries or a coefficient that is not positive.
std::vector<double> OperativeSeries(const std::vector<double>& air, const std::vector<double>& mean_radiant, double hc, double hr);
// Area weighted mean radiant temperature of surfaces: sum(A_i T_i) / sum(A_i); NaN for no surfaces, mismatched sizes, a negative area or a
// zero total.
double MeanRadiantFromSurfaces(const std::vector<double>& area, const std::vector<double>& surface_temperature);

// ---------------------------------------------------------------------------------------------------------------------------
// A lumped one-node zone in free float: C dT/dt = UA (To - T) + Q. Exact integration over each step with To and Q held constant: the zone
// temperature relaxes to To + Q/UA with the time constant C / UA.
struct ZoneModel {
  double capacity = 0;     // J/K, positive
  double conductance = 0;  // W/K, positive
  double initial = 20;     // C
};
struct ZoneResult {
  bool ok = false;
  std::string error;
  std::vector<double> temperature;   // at the end of every hour
};
// outdoor and gains hold one value per hour (the same length, at least one). Refused: capacity or conductance not positive, different lengths.
ZoneResult SimulateZone(const ZoneModel& zone, const std::vector<double>& outdoor, const std::vector<double>& gains);

// ---------------------------------------------------------------------------------------------------------------------------
// Pedestrian-level wind from direction-dependent speed ratios.
// The compass is split into 8 sectors of 45 degrees centred on N (0), NE (45), E (90) ... NW (315); a wind coming from a bearing d belongs to
// sector floor(((d mod 360) + 22.5) / 45) mod 8, a boundary bearing (22.5 ...) belonging to the sector it opens (clockwise side).
int WindSector(double bearing_degrees);
// Speed ratio at a probe: probe speed / reference (inlet) speed; NaN for a reference speed that is not positive.
double WindSpeedRatio(double probe_speed, double reference_speed);
struct WindHour {
  double speed = 0;       // weather file speed, m/s (not negative)
  double direction = 0;   // degrees clockwise from north, the bearing the wind comes from
};
struct ProbeWind {
  bool ok = false;
  std::string error;
  std::vector<double> speed;              // hourly speed at the probe = ratio of the hour's sector x weather speed
  double amplification = 0;               // sum of the probe speeds / sum of the weather speeds
};
// ratio_by_sector holds the 8 ratios of one probe. Refused: not 8 ratios, a negative ratio, no hours, a negative speed, total weather speed zero.
ProbeWind ProbeWindSeries(const std::vector<double>& ratio_by_sector, const std::vector<WindHour>& hours);

}  // namespace dino8::kernel::sq27
