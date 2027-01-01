#pragma once

// Small closed-form units, climate, daylight, energy-model, geometry and data functions behind fifteen Grasshopper census rows (unit conversion, humidity,
// wind chill and heat index, day length, true-north bearing, local map coordinates, occupant load, outdoor air, opaque layer stacks, glazing ratio windows,
// space area and volume, daylight factor, spatial daylight autonomy, objective conversion, grouped aggregation). The definitions are Dino 8's own, written in
// the Register rows; none claims equality with another program. Every function returns false and leaves its outputs untouched when the input cannot give a
// defined answer; none throws.
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::gh_censusonehundredtwentyseven {

// Unit categories 0 length, 1 area, 2 force, 3 stress; the declared unit names of a category (empty for any other category).
std::vector<std::string> UnitNames(int category);
// value in unit `from` to unit `to` of the same category (case counts); refused for unknown names, mixed categories and non-finite values.
bool ConvertUnit(double value, const std::string& from, const std::string& to, double& out);

struct Humidity {
  double saturation_pa;  // saturation vapour pressure over water
  double vapour_pa;      // relative humidity times saturation
  double ratio;          // kg water per kg dry air
  double enthalpy_kj;    // kJ per kg dry air
};
// dry bulb -40 to 60 degrees C, relative humidity 0 to 100 percent, pressure above the vapour pressure and up to 120000 Pa.
bool HumidityFromRh(double dry_bulb_c, double rh_percent, double pressure_pa, Humidity& out);
// relative humidity above 0 up to 100 percent.
bool DewPointFromRh(double dry_bulb_c, double rh_percent, double& dew_c);
// dew point -80 up to the dry bulb.
bool RhFromDewPoint(double dry_bulb_c, double dew_c, double& rh_percent);

// air temperature -50 to 10 degrees C, wind speed 4.8 up to 200 km/h.
bool WindChillC(double air_c, double wind_kmh, double& chill_c);
// air temperature from 26.7 degrees C (about 80 F) up to 60, relative humidity 40 to 100 percent.
bool HeatIndexC(double air_c, double rh_percent, double& index_c);

struct SunDay {
  double declination_deg;
  double day_length_h;
  double sunrise_h;  // solar time
  double sunset_h;
  double noon_altitude_deg;
  int state;  // 0 sun rises and sets, 1 sun stays up all day, 2 sun stays below the horizon all day
};
// latitude -89.9 to 89.9, day of year 1 to 365, depression 0 to 18 degrees below the horizon.
bool SunDayFacts(double latitude_deg, int day_of_year, double depression_deg, SunDay& out);

// true bearing = magnetic + declination wrapped to [0, 360); magnetic 0 up to 360 (exclusive), declination -180 to 180.
bool MagneticToTrue(double magnetic_deg, double declination_deg, double& true_deg);
bool TrueToMagnetic(double true_deg, double declination_deg, double& magnetic_deg);

// local east/north offsets in metres (|x|,|y| up to 100000) from an anchor (latitude -80 to 80, longitude -180 to 180) to longitude and latitude in degrees, and back.
bool LocalToLonLat(double x_m, double y_m, double anchor_lon_deg, double anchor_lat_deg, double& lon_deg, double& lat_deg);
bool LonLatToLocal(double lon_deg, double lat_deg, double anchor_lon_deg, double anchor_lat_deg, double& x_m, double& y_m);

struct OccupantLoad {
  double people;
  double total_w;
  double latent_w;
  double sensible_w;
  double radiant_w;
  double convective_w;
};
bool OccupantLoadOf(double people_per_m2, double floor_area_m2, double watts_per_person, double latent_fraction, double radiant_fraction, double schedule_fraction, OccupantLoad& out);

// the declared combination words of OutdoorAirFlow.
std::vector<std::string> OutdoorAirModes();
// flow in m3/s from the four terms (per person, per m2, per zone, air changes per hour); mode "sum" adds them, "max" takes the largest; times the schedule fraction.
bool OutdoorAirFlow(double per_person_m3s, double per_area_m3s_m2, double per_zone_m3s, double air_changes_per_hour, double people, double floor_area_m2, double volume_m3,
                    double schedule_fraction, const std::string& mode, double& flow_m3s);

// thermal resistance t/k (m2 K/W) and heat capacity per area rho c t (J/m2 K) of one mass layer.
bool MassLayer(double thickness_m, double conductivity, double density, double specific_heat, double& resistance, double& capacity);
// layers outside to inside; U = 1/(rsi + sum R + rse), total heat capacity is the sum.
bool LayerStack(const std::vector<double>& resistances, const std::vector<double>& capacities, double r_inside, double r_outside, double& r_total, double& u_value, double& capacity);

struct Window {
  double width;
  double height;
  double x0;  // from the left edge of the wall
  double y0;  // from the bottom edge of the wall
};
// wall width and height above 0; ratio above 0 up to 0.95 of the wall area. Centred: the window has the wall's shape scaled by sqrt(ratio), centred both ways.
bool WindowCentred(double wall_w, double wall_h, double ratio, Window& out);
// a band window: given height and sill, width = ratio * wall area / height, centred horizontally; refused when it does not fit in the wall.
bool WindowBand(double wall_w, double wall_h, double ratio, double sill, double window_h, Window& out);

struct SpaceFacts {
  double area;
  double perimeter;
  double volume;
};
// closed boundary given by its corners in order (first not repeated), at least three, simple (no crossing or touching, decided in double arithmetic, between edges that do not share a corner), height above 0.
bool SpaceOf(const std::vector<std::pair<double, double>>& corners, double height, SpaceFacts& out);

struct DaylightStats {
  double average_df;
  double minimum_df;
  double uniformity;  // minimum over average
  double fraction_meeting;
};
// sensor and sky illuminances in lux; factor = 100 sensor / sky; the target is in percent and met when the factor is at least the target.
bool DaylightFactors(const std::vector<double>& sensor_lux, double sky_lux, double target_percent, std::vector<double>& factors, DaylightStats& stats);

// per sensor the illuminance of every occupied hour; a sensor passes when the share of hours at or above `lux` reaches `min_hour_share`; result = area share of passing sensors.
bool SpatialDaylightAutonomy(const std::vector<std::vector<double>>& lux_by_sensor, const std::vector<double>& sensor_area, double lux, double min_hour_share, double& sda);

// the declared objective words of ObjectiveToMinimise.
std::vector<std::string> ObjectiveWords();
// "minimise" keeps the value, "maximise" negates it, "target" gives the distance |value - target|.
bool ObjectiveToMinimise(const std::string& word, double value, double target, double& out);

// the declared aggregation words of AggregateGroups.
std::vector<std::string> AggregateWords();
// consecutive groups of the given sizes (sizes positive and summing to the number of values); op "average", "total", "maximum" or "minimum".
bool AggregateGroups(const std::vector<double>& values, const std::vector<int>& group_sizes, const std::string& op, std::vector<double>& out);

}  // namespace dino8::kernel::gh_censusonehundredtwentyseven
