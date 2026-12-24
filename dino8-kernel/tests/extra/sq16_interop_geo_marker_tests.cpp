// SQ16 interop squad: the entry of a geographic position for a position marker (dino8-kernel/include/dino8/kernel/geo_marker.h): ParseGeoAngle,
// MakeGeoPosition.
//
// Row D8-AUTOCAD-CLOUD-0029 (position marker at a latitude and longitude typed as decimal or degree-minute-second values, latitude within +-90 and
// longitude within +-180, only for drawings with geographic location data) -> Sq16InteropGeoAngleEntry, Sq16InteropGeoPositionRules
//
// ORACLE. The arithmetic of sexagesimal angles: one degree is 60 minutes and one minute is 60 seconds, so d degrees m minutes s seconds is d + m/60 + s/3600
// degrees (worked by hand below, e.g. 12d30'30" = 12 + 0.5 + 0.0083333... = 12.5083333...; 33d52'7.5" = 33 + 0.8666666... + 0.0020833... = 33.86875
// exactly, since 52/60 + 7.5/3600 = (3120 + 7.5)/3600 = 0.86875), south and west are negative, and the geographic coordinate ranges are -90 to +90 for
// latitude and -180 to +180 for longitude, both ends inclusive (the poles and the antimeridian are valid positions). The text grammar is the one written in
// geo_marker.h (this repository's definition: the row names decimal and degree-minute-second entry but not the spelling).
//
// Clauses:
//  a1 decimal entries read as their number: 12.5, -33.8688, +0.25, .5, 7. and 0, with spaces around; a sign applies to the whole value;
//  a2 DMS entries read as d + m/60 + s/3600: 12d30'30" (12.508333...), 12d, 12d30' (12.5), -33d52'7.5" (-33.86875), 0d0'30" (1/120), 33 d 52' 7.5" with spaces,
//     the degree sign and capital D as the degree mark, a sign in front negates the whole value (not only the degrees: -0d30' is -0.5);
//  a3 hemisphere letters in either case instead of a sign: 45N = 45, 45S = -45, 100E = 100, 100W = -100, 12d30'30"S = -12.508333...; N and S only for a latitude,
//     E and W only for a longitude; a sign together with a letter, a second letter, a leading letter and text after the letter are refused;
//  a4 range of a latitude: 90 and -90 and 90d0'0" are accepted, 90.0000001 and 90d0'1" and 91 and -90.1 are refused; of a longitude: 180, -180 and
//     180d0'0"W accepted, 180.000001, 180d0'1"E and 181 refused; a value just inside (89.9999999, 89d59'59.9"; 179.9999999) is accepted;
//  a5 malformed entries are refused: empty, only a sign, two signs, letters, two points, 1e5, 12d30 (minutes without their mark), 12d30.5' (fractional
//     minutes), 12d 30" (seconds without minutes), 12.5d (fractional degrees with a degree mark), minutes 60 and above, seconds 60 and above, a negative
//     minute, an exponent, a comma decimal; a refused entry leaves the output untouched and sets a message.
// Rules of the position (Sq16InteropGeoPositionRules):
//  p1 with location data and valid entries both values come out (latitude first argument, longitude second: 12.5, -77.25 is not the same as -77.25, 12.5);
//  p2 without location data the entry is refused whatever the entries (also for valid ones), with a message that names the location data;
//  p3 an invalid latitude is refused with a message naming the latitude, an invalid longitude with one naming the longitude; when both are invalid the
//     latitude is reported; the output is untouched in all refusals;
//  p4 a value valid as a longitude but not as a latitude (100, 120d0'0"E) is refused in the latitude slot and the swapped entry is accepted.
// ============================================================================================================================================
#include <cmath>
#include <string>

#include "dino8/kernel/geo_marker.h"
#include "test_registry.h"

namespace {

using dino8::kernel::GeoAxis;
using dino8::kernel::GeoPosition;
using dino8::kernel::MakeGeoPosition;
using dino8::kernel::ParseGeoAngle;

const double kUntouched = 1234.5;

bool Reads(const char* text, GeoAxis axis, double want, double tol = 1e-12) {
  double v = kUntouched;
  return ParseGeoAngle(text, axis, v, nullptr) && std::fabs(v - want) <= tol;
}

bool Refused(const char* text, GeoAxis axis) {
  double v = kUntouched;
  std::string err;
  const bool ok = ParseGeoAngle(text, axis, v, &err);
  return !ok && v == kUntouched && !err.empty();
}

const GeoAxis LAT = GeoAxis::Latitude;
const GeoAxis LON = GeoAxis::Longitude;

}  // namespace

D8_EXTRA_TEST(Sq16InteropGeoAngleEntry) {
  using d8test::Check;
  // a1
  Check(Reads("12.5", LAT, 12.5) && Reads("-33.8688", LAT, -33.8688) && Reads("+0.25", LAT, 0.25) && Reads(".5", LAT, 0.5) && Reads("7.", LAT, 7.0) && Reads("0", LAT, 0.0),
        "a1: decimal entries");
  Check(Reads("  12.5  ", LON, 12.5) && Reads("\t-0.5\t", LON, -0.5) && Reads("- 12.5", LON, -12.5), "a1: spaces around and after the sign");
  // a2
  const double d1 = 12.0 + 30.0 / 60.0 + 30.0 / 3600.0;  // 12.508333...
  Check(Reads("12d30'30\"", LAT, d1) && Reads("12D30'30\"", LAT, d1) && Reads("12\xC2\xB0" "30'30\"", LAT, d1), "a2: 12d30'30\" = 12.508333... (d, D and the degree sign)");
  Check(Reads("12d", LAT, 12.0) && Reads("12d30'", LAT, 12.5), "a2: 12d = 12, 12d30' = 12.5");
  Check(Reads("-33d52'7.5\"", LAT, -33.86875) && Reads("33 d 52' 7.5\"", LAT, 33.86875) && Reads("33 d 52 ' 7.5 \"", LAT, 33.86875), "a2: 33d52'7.5\" = 33.86875 exactly, also with spaces");
  Check(Reads("0d0'30\"", LAT, 1.0 / 120.0) && Reads("-0d30'", LAT, -0.5) && Reads("0d59'59\"", LAT, 59.0 / 60.0 + 59.0 / 3600.0), "a2: 30 seconds = 1/120 degree; the sign covers the minutes too");
  Check(Reads("0d0'0\"", LAT, 0.0) && Reads("1d0'0\"", LAT, 1.0) && Reads("0d1'0\"", LAT, 1.0 / 60.0) && Reads("0d0'1\"", LAT, 1.0 / 3600.0),
        "a2: one degree, one minute and one second are 1, 1/60 and 1/3600");
  // a3
  Check(Reads("45N", LAT, 45) && Reads("45S", LAT, -45) && Reads("45n", LAT, 45) && Reads("45s", LAT, -45) && Reads("45 S", LAT, -45), "a3: N and S for a latitude, either case");
  Check(Reads("100E", LON, 100) && Reads("100W", LON, -100) && Reads("100e", LON, 100) && Reads("100w", LON, -100) && Reads("100 W", LON, -100), "a3: E and W for a longitude, either case");
  Check(Reads("12d30'30\"S", LAT, -d1) && Reads("12d30'30\"N", LAT, d1) && Reads("12d30'30\"W", LON, -d1) && Reads("12d30'30\"E", LON, d1) && Reads("12dS", LAT, -12.0) &&
            Reads("12d30'S", LAT, -12.5),
        "a3: letters after DMS entries");
  Check(Reads("12d30'30\" S", LAT, -d1) && Reads("33d52'7.5\" W", LON, -33.86875) && Reads("45N  ", LAT, 45) && Reads("  45 S  ", LAT, -45) && Reads("100 E ", LON, 100), "a3: spaces before a letter and after it are fine");
  Check(Refused("12\x01\xB0", LAT) && Refused("12\xC2", LAT) && Refused("12\xC2x", LAT) && Refused("12\xB0", LAT) && Refused("12\xC2\xB1", LAT), "a5: a byte that is not the degree sign (also half of it) is refused");
  Check(Refused("45E", LAT) && Refused("45W", LAT) && Refused("45N", LON) && Refused("45S", LON), "a3: a letter of the other axis is refused");
  Check(Refused("-45N", LAT) && Refused("+45N", LAT) && Refused("-45S", LAT) && Refused("-100W", LON) && Refused("+100E", LON), "a3: a sign together with a letter is refused");
  Check(Refused("45NN", LAT) && Refused("45NS", LAT) && Refused("N45", LAT) && Refused("45N 1", LAT) && Refused("45 N S", LAT) && Refused("100WW", LON), "a3: a second letter, a leading letter and text after it");
  // a4
  Check(Reads("90", LAT, 90) && Reads("-90", LAT, -90) && Reads("90d0'0\"", LAT, 90) && Reads("90N", LAT, 90) && Reads("90S", LAT, -90) && Reads("-90d0'0\"", LAT, -90), "a4: the poles are accepted");
  Check(Refused("90.0000001", LAT) && Refused("90d0'1\"", LAT) && Refused("90d1'0\"", LAT) && Refused("91", LAT) && Refused("-90.1", LAT) && Refused("-90d0'1\"", LAT) && Refused("90.0000001N", LAT) &&
            Refused("200", LAT) && Refused("-91S", LAT),
        "a4: beyond the poles is refused");
  Check(Reads("89.9999999", LAT, 89.9999999) && Reads("89d59'59.9\"", LAT, 89.0 + 59.0 / 60.0 + 59.9 / 3600.0) && Reads("-89.9999999", LAT, -89.9999999), "a4: just inside the poles is accepted");
  Check(Reads("180", LON, 180) && Reads("-180", LON, -180) && Reads("180d0'0\"W", LON, -180) && Reads("180E", LON, 180) && Reads("180W", LON, -180), "a4: the antimeridian is accepted");
  Check(Refused("180.000001", LON) && Refused("180d0'1\"E", LON) && Refused("181", LON) && Refused("-180.5", LON) && Refused("181W", LON) && Refused("360", LON) && Refused("-181", LON),
        "a4: beyond the antimeridian is refused");
  Check(Reads("179.9999999", LON, 179.9999999) && Reads("179d59'59.9\"", LON, 179.0 + 59.0 / 60.0 + 59.9 / 3600.0) && Reads("100", LON, 100), "a4: just inside the antimeridian is accepted");
  // a5
  Check(Refused("", LAT) && Refused("   ", LAT) && Refused("+", LAT) && Refused("-", LON) && Refused("++5", LAT) && Refused("+-5", LAT) && Refused("--5", LAT), "a5: empty, only a sign, two signs");
  Check(Refused("abc", LAT) && Refused("1.2.3", LAT) && Refused("1e5", LAT) && Refused("1,5", LAT) && Refused("1.5x", LAT) && Refused("x1.5", LAT) && Refused("0x10", LAT), "a5: letters, two points, an exponent, a comma decimal");
  Check(Refused("12d30", LAT) && Refused("12d30.5'", LAT) && Refused("12d 30\"", LAT) && Refused("12.5d", LAT) && Refused("12d30'30", LAT) && Refused("12d30'30'", LAT) && Refused("12d'", LAT),
        "a5: minutes without their mark, fractional minutes, seconds without minutes, fractional degrees with a mark, seconds without their mark");
  Check(Refused("12d60'0\"", LAT) && Refused("12d61'", LAT) && Refused("12d30'60\"", LAT) && Refused("12d30'61\"", LAT) && Refused("12d-5'", LAT) && Refused("12d30'-5\"", LAT),
        "a5: minutes 60 and above, seconds 60 and above, negative minutes and seconds");
  Check(Reads("12d59'59.999\"", LAT, 12.0 + 59.0 / 60.0 + 59.999 / 3600.0) && Reads("12d59'", LAT, 12.0 + 59.0 / 60.0), "a5 control: minutes 59 and seconds 59.999 are fine");
  // untouched output on the accepted side too: a second parse overwrites.
  {
    double v = 1.0;
    Check(ParseGeoAngle("2.5", LAT, v, nullptr) && v == 2.5 && ParseGeoAngle("3.5", LAT, v, nullptr) && v == 3.5, "a1: the output is overwritten by each accepted entry");
    std::string err = "old";
    Check(ParseGeoAngle("5", LAT, v, &err) && v == 5.0, "a1: an accepted entry works with a message pointer too");
  }
}

D8_EXTRA_TEST(Sq16InteropGeoPositionRules) {
  using d8test::Check;
  GeoPosition p;
  p.latitude = kUntouched;
  p.longitude = kUntouched;
  std::string err;
  Check(MakeGeoPosition("12.5", "-77.25", true, p, &err) && p.latitude == 12.5 && p.longitude == -77.25, "p1: latitude 12.5, longitude -77.25");
  Check(MakeGeoPosition("-77.25", "12.5", true, p, &err) && p.latitude == -77.25 && p.longitude == 12.5, "p1: swapped values are other values (latitude is the first argument)");
  Check(MakeGeoPosition("33d52'7.5\"S", "151d12'30\"E", true, p, &err) && std::fabs(p.latitude + 33.86875) < 1e-12 && std::fabs(p.longitude - (151.0 + 12.0 / 60.0 + 30.0 / 3600.0)) < 1e-12,
        "p1: DMS entries with letters (33d52'7.5\"S, 151d12'30\"E)");
  Check(MakeGeoPosition("90", "180", true, p, &err) && p.latitude == 90 && p.longitude == 180 && MakeGeoPosition("-90", "-180", true, p, &err) && p.latitude == -90 && p.longitude == -180,
        "p1: the corners of the valid range");
  // p2
  p.latitude = p.longitude = kUntouched;
  err.clear();
  Check(!MakeGeoPosition("12.5", "-77.25", false, p, &err) && p.latitude == kUntouched && p.longitude == kUntouched && err.find("location") != std::string::npos,
        "p2: without location data a valid entry is refused and the message names the location data");
  err.clear();
  Check(!MakeGeoPosition("abc", "def", false, p, &err) && err.find("location") != std::string::npos, "p2: also for invalid entries the location data is the reason");
  // p3
  err.clear();
  Check(!MakeGeoPosition("91", "10", true, p, &err) && p.latitude == kUntouched && p.longitude == kUntouched && err.find("latitude") != std::string::npos && err.find("longitude") == std::string::npos,
        "p3: an invalid latitude names the latitude");
  err.clear();
  Check(!MakeGeoPosition("10", "181", true, p, &err) && p.latitude == kUntouched && p.longitude == kUntouched && err.find("longitude") != std::string::npos && err.find("latitude") == std::string::npos,
        "p3: an invalid longitude names the longitude, and the latitude is not stored");
  err.clear();
  Check(!MakeGeoPosition("91", "181", true, p, &err) && err.find("latitude") != std::string::npos && err.find("longitude") == std::string::npos, "p3: both invalid: the latitude is reported");
  err.clear();
  Check(!MakeGeoPosition("", "10", true, p, &err) && !MakeGeoPosition("10", "", true, p, &err) && p.latitude == kUntouched, "p3: empty entries are refused");
  // p4
  err.clear();
  Check(!MakeGeoPosition("100", "50", true, p, &err) && !MakeGeoPosition("120d0'0\"E", "50", true, p, &err) && MakeGeoPosition("50", "100", true, p, &err) && p.latitude == 50 && p.longitude == 100,
        "p4: 100 is a longitude, not a latitude");
  Check(!MakeGeoPosition("45E", "50", true, p, &err) && !MakeGeoPosition("45", "50N", true, p, &err), "p4: a hemisphere letter in the wrong slot is refused");
}
