#pragma once

#include <string>

namespace dino8::kernel {

// Geographic position entry for a position marker (the input side of a "mark latitude and longitude" command).
//
// One angle is typed either as decimal degrees or as degrees, minutes and seconds:
//   decimal   [sign] digits [. digits]                   12.5   -33.8688   +0.25   .5   7.
//   DMS       [sign] D <d|D|degree sign> [M '] [S "]     12d30'30"   -33 d 52' 7.5"   12d   12d30'   12°30'30"
//   Either form may end with a hemisphere letter instead of a sign: N or S for a latitude, E or W for a longitude (any case); S and W are negative.
//   A sign together with a hemisphere letter, a hemisphere letter of the other axis, a second letter, or any other character is refused.
//   D is a whole number, M a whole number 0..59, S a decimal number 0 up to but not including 60; the components come in the order D, M, S, spaces may
//   stand between components and around the whole text, a component may be left out only from the end (minutes before seconds is required for seconds).
//   The value is sign * (D + M / 60 + S / 3600).
// A latitude must lie within -90 to +90 and a longitude within -180 to +180 degrees, both ends included; anything outside is refused.
enum class GeoAxis { Latitude, Longitude };

// Parses one entry; false (out untouched, `error` says why) for text that is not valid in the grammar above or outside the range of the axis.
bool ParseGeoAngle(const std::string& text, GeoAxis axis, double& out_degrees, std::string* error = nullptr);

struct GeoPosition {
  double latitude = 0;   // degrees, -90..90
  double longitude = 0;  // degrees, -180..180
};

// The position of a marker from the two typed entries. The command is available only for a drawing that has geographic location data: with
// `drawing_has_location` false it is refused whatever the entries are (and `error` says so). Both entries are validated; the first fault is reported
// (latitude before longitude); `out` is untouched when refused.
bool MakeGeoPosition(const std::string& latitude_text, const std::string& longitude_text, bool drawing_has_location, GeoPosition& out, std::string* error = nullptr);

}  // namespace dino8::kernel
