#pragma once

#include <string>
#include <vector>

#include "dino8/kernel/point_cloud.h"
#include "dino8/kernel/types.h"

namespace dino8::kernel {

// ASPRS LAS 1.4 (revision R15) point clouds with the point data record formats 6, 7 and 8, written clean from the public specification. The older versions
// and formats 0 to 3 stay with las.h. All numbers are little-endian.
//
// Header (375 bytes): "LASF" at 0, version 1 and 4 at 24 and 25, header size 375 at 94 (u16), offset to point data at 96 (u32), number of VLRs at 100, point
// data format at 104, record length at 105 (u16), the legacy number of point records at 107 (u32) and the legacy numbers by return at 111 (5 x u32) are 0 for
// formats 6 and above, scale factors at 131, 139, 147 and offsets at 155, 163, 171 (f64, X Y Z), maximum and minimum X, Y, Z at 179 .. 226 (f64: maxX minX maxY
// minY maxZ minZ), the number of point records at 247 (u64) and the number of points by return (15 x u64) at 255. The global encoding (u16 at 6) has bit 0 set when
// the GPS times are adjusted standard GPS time and bit 4 (well-known text) set, which the specification requires for formats 6 to 10.
// The writer fills the system identifier (26, 32 bytes) with "Dino 8 kernel", the generating software (58, 32 bytes) with "Dino 8 LAS 1.4 writer", the file creation
// day (u16 at 90) with 1 and the year (u16 at 92) with 2026, so that the same cloud always gives the same bytes; the rest of the header is 0.
// Record formats (bytes): X Y Z (3 x i32) 0 .. 11, intensity (u16) 12, return number (low 4 bits) and number of returns (high 4 bits) 14, flags 15 (classification
// flags 4 bits, scanner channel 2 bits, scan direction 1 bit, edge of flight line 1 bit), classification (u8) 16, user data 17, scan angle (i16) 18, point source id
// (u16) 20, GPS time (f64) 22 -- 30 bytes (format 6); format 7 adds red, green, blue (3 x u16) at 30 (36 bytes); format 8 adds near infrared (u16) at 36 (38 bytes).
// A coordinate is the integer times the scale plus the offset. RGB is 16 bits: written as 8-bit value * 257, read back as the nearest 8-bit value (v + 128) / 257.
struct LasChannels {
  std::vector<unsigned short> intensity;
  std::vector<unsigned char> classification;
  std::vector<double> gps_time;
  std::vector<unsigned char> return_number;      // 1 .. 15
  std::vector<unsigned char> number_of_returns;  // 1 .. 15
};

struct Las14WriteOptions {
  double scale = 0.001;
  bool write_colors = true;                  // format 7 when the cloud has colours and this is set, else format 6
  const LasChannels* channels = nullptr;     // each non-empty channel must hold one value per point; empty channels are written as 0 (return number and
                                             // number of returns as 1)
};

struct Las14Report {
  int point_format = 0;
  double scale[3] = {0, 0, 0};
  double offset[3] = {0, 0, 0};
  unsigned long long point_count = 0;
  unsigned short global_encoding = 0;
  bool has_colors = false;
  bool has_nir = false;                      // format 8
};

// Writes `cloud`: offsets are the minimum of each axis, coordinates are round((x - offset) / scale), the header minimum and maximum are those of the stored
// (quantised) coordinates, the number of points by return counts return_number 1 .. 15, the legacy counts are 0. Result::Failed (no file, `error` says why) for an
// empty cloud, a non-finite coordinate, a scale that is not finite and positive, a range that does not fit 32 bits at that scale, a channel of the wrong length,
// a return number or number of returns outside 1 .. 15, and a file that cannot be opened.
Result SaveLas14(const PointCloud& cloud, const std::string& path, const Las14WriteOptions& options = {}, std::string* error = nullptr);

// Reads a LAS 1.4 file with point format 6, 7 or 8 into `out_cloud` (and the channels, when asked: one value per point; the colours of formats 7 and 8 go into the
// cloud). Result::Failed (everything left unchanged, `error` says why) for a missing file, a signature other than LASF, a version other than 1.4, a header
// size below 375, any other point format (or the compressed-format flag, bit 7), a record length below the format's, a scale that is zero, negative or not
// finite, an offset to the point data beyond the file, a file shorter than offset + count x record length, and a point count above 2^31 - 1. The count is the u64
// at 247; the legacy counts are not used.
Result LoadLas14(const std::string& path, PointCloud& out_cloud, LasChannels* channels = nullptr, Las14Report* report = nullptr, std::string* error = nullptr);

}  // namespace dino8::kernel
