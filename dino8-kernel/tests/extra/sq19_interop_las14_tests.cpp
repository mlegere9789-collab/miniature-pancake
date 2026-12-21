// SQ19 interop squad: LAS 1.4 point clouds, point data record formats 6, 7 and 8 (las14.h).
//
// Row D8-RHINO-SPLIT-8006 (part: LAS 1.4 and the point formats 6 to 8 with their classification, intensity, return and GPS time channels)
//   -> Sq19InteropLas14Write, Sq19InteropLas14ReadForeign, Sq19InteropLas14Refusals
//
// ORACLE. The public ASPRS LAS 1.4 (R15) specification. Header byte offsets (little-endian): signature "LASF" 0, global encoding u16 6, version 24 / 25, header size
// u16 94 (375), offset to point data u32 96, record format u8 104, record length u16 105, legacy point count u32 107 and legacy counts by return 111 (0 for formats
// 6 and up), scale f64 131 / 139 / 147, offset f64 155 / 163 / 171, max X, min X, max Y, min Y, max Z, min Z f64 179 .. 226, number of point records u64 247, number
// of points by return 15 x u64 255. Record format 6 (30 bytes): X Y Z i32 0..11, intensity u16 12, return number (low nibble) and number of returns (high nibble)
// 14, flags 15, classification 16, user data 17, scan angle i16 18, point source id u16 20, GPS time f64 22; format 7 adds R G B u16 at 30 (36 bytes), format 8
// adds NIR u16 at 36 (38 bytes). X = integer * scale + offset. Everything below is decoded with these offsets by code in this test, or assembled byte by byte.
// Worked values for the written file (scale 0.001, offsets the minima 100.125, 200.5, 9.75): the point (100.1257, 201, 10.5006) is the integers (0.7 -> 1, 500, 750.6 -> 751: rounded, not cut);
// (102, 200.5, 9.75) is (1875, 0, 0); (101, 203, 12) is (875, 2500, 2250). GPS time 1.5 is the bytes 00 00 00 00 00 00 F8 3F. 16-bit colour v reads as the nearest
// 8-bit value (v + 128) / 257: 65535 -> 255, 32896 -> 128, 257 -> 1, 129 -> 1, 128 -> 0.
//
// Clauses:
//  w1 the written header: signature, version 1.4, header size 375 and offset to the points 375, format 6 (30 bytes) without colours and 7 (36 bytes) with, the legacy
//     counts 0, the u64 count, the counts by return (2, 1, 1, 0 ...), scale and offsets, the minimum and maximum of the stored coordinates, global encoding 0x11,
//     file size 375 + n * record length;
//  w2 the record bytes: integers (0 / 1 / 1875 / 875 and so on), intensity, return nibbles, classification, GPS time bytes, RGB = 257 * value, the unused bytes 0;
//     write_colors off with a coloured cloud gives format 6; empty channels give intensity 0, classification 0, GPS time 0, return 1 of 1;
//  w3 write then read gives every point within half a scale step (0.0005), the colours and every channel exactly;
//  w4 refusals: empty cloud, NaN or infinite coordinate, scale 0, negative, NaN, infinite, a range that needs more than 32 bits, channels of the wrong length, return
//     number 0 or 16, number of returns 0 or 16, an unwritable path; return numbers 1 and 15 are accepted; a refusal writes no file;
//  r1 foreign files: formats 6, 7 and 8, a gap of VLR bytes before the points, a record longer than the format, a header longer than 375, a legacy count that
//     disagrees with the u64 count (not used), other scales and offsets, the nibbles of byte 14, 16-bit colour rounding at the edges, GPS time from its bytes;
//  r2 refusals, one damaged field each: signature, version 1.3 / 1.2 / 2.0, formats 0, 3, 5, 9, 10 and the compressed flag, header size 227, a file shorter than the
//     header, record length 29 for format 6 and 35 for format 7, scale 0, negative or NaN, an infinite offset, a count above the file, a count of 2^31, an offset to
//     the points below the header size or beyond the file; the caller's cloud and channels are left unchanged.
// ============================================================================================================================================
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include <unistd.h>

#include "dino8/kernel/las14.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using Bytes = std::vector<unsigned char>;

std::string TempPath(const char* leaf) { return "/tmp/d8_sq19_las14_" + std::to_string(static_cast<long>(getpid())) + "_" + leaf; }

Bytes ReadAll(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  return Bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

void WriteAll(const std::string& path, const Bytes& b) {
  std::ofstream f(path, std::ios::binary);
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

uint64_t U(const Bytes& b, size_t at, int n) {
  uint64_t v = 0;
  for (int i = n - 1; i >= 0; --i) v = (v << 8) | b[at + static_cast<size_t>(i)];
  return v;
}
double F64(const Bytes& b, size_t at) {
  const uint64_t u = U(b, at, 8);
  double d;
  std::memcpy(&d, &u, 8);
  return d;
}
int32_t I32(const Bytes& b, size_t at) { return static_cast<int32_t>(U(b, at, 4)); }

void SetU(Bytes& b, size_t at, uint64_t v, int n) {
  for (int i = 0; i < n; ++i) b[at + static_cast<size_t>(i)] = static_cast<unsigned char>((v >> (8 * i)) & 0xFF);
}
void SetF64(Bytes& b, size_t at, double d) {
  uint64_t u;
  std::memcpy(&u, &d, 8);
  SetU(b, at, u, 8);
}

PointCloud Four(bool colors) {
  PointCloud c;
  c.AppendPoint(Point3d(100.125, 200.5, 10));
  c.AppendPoint(Point3d(100.1257, 201, 10.5006));
  c.AppendPoint(Point3d(102, 200.5, 9.75));
  c.AppendPoint(Point3d(101, 203, 12));
  if (colors) c.SetColors({ON_Color(255, 128, 0), ON_Color(0, 0, 0), ON_Color(1, 2, 3), ON_Color(255, 255, 255)});
  return c;
}

LasChannels Chan() {
  LasChannels ch;
  ch.intensity = {100, 65535, 0, 1234};
  ch.classification = {2, 6, 9, 255};
  ch.gps_time = {1000.5, 1000.75, 1.5, 1e9 + 0.25};
  ch.return_number = {1, 2, 1, 3};
  ch.number_of_returns = {1, 2, 3, 3};
  return ch;
}

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// A LAS 1.4 file assembled byte by byte: `vlr` bytes between header and points, `extra` bytes per record, `header_size` bytes of header.
struct Foreign {
  int fmt = 6;
  size_t vlr = 0, extra = 0, header_size = 375;
  double scale[3] = {0.01, 0.01, 0.001};
  double offset[3] = {1000, 2000, 30};
  struct P {
    int32_t x, y, z;
    uint16_t inten;
    uint8_t rn_nr, cls;
    double gps;
    uint16_t rgb[3];
  };
  std::vector<P> pts;
  Bytes Build() const {
    const size_t min_rec = fmt == 6 ? 30 : (fmt == 7 ? 36 : 38);
    const size_t rec = min_rec + extra;
    const size_t start = header_size + vlr;
    Bytes b(start + pts.size() * rec, 0);
    std::memcpy(&b[0], "LASF", 4);
    b[24] = 1;
    b[25] = 4;
    SetU(b, 94, header_size, 2);
    SetU(b, 96, start, 4);
    b[104] = static_cast<unsigned char>(fmt);
    SetU(b, 105, rec, 2);
    SetU(b, 107, 99, 4);  // a legacy count that is not the count
    for (int k = 0; k < 3; ++k) {
      SetF64(b, 131 + 8 * static_cast<size_t>(k), scale[k]);
      SetF64(b, 155 + 8 * static_cast<size_t>(k), offset[k]);
    }
    SetU(b, 247, pts.size(), 8);
    for (size_t i = 0; i < pts.size(); ++i) {
      unsigned char* r = &b[start + i * rec];
      Bytes tmp(8);
      SetU(b, start + i * rec + 0, static_cast<uint32_t>(pts[i].x), 4);
      SetU(b, start + i * rec + 4, static_cast<uint32_t>(pts[i].y), 4);
      SetU(b, start + i * rec + 8, static_cast<uint32_t>(pts[i].z), 4);
      SetU(b, start + i * rec + 12, pts[i].inten, 2);
      r[14] = pts[i].rn_nr;
      r[16] = pts[i].cls;
      SetF64(b, start + i * rec + 22, pts[i].gps);
      if (fmt >= 7)
        for (int k = 0; k < 3; ++k) SetU(b, start + i * rec + 30 + 2 * static_cast<size_t>(k), pts[i].rgb[k], 2);
      if (fmt == 8) SetU(b, start + i * rec + 36, 9999, 2);
    }
    return b;
  }
};

}  // namespace

D8_EXTRA_TEST(Sq19InteropLas14Write) {
  using d8test::Check;
  const std::string p = TempPath("w.las");
  const LasChannels ch = Chan();
  Las14WriteOptions o;
  o.channels = &ch;
  std::string err;
  Check(SaveLas14(Four(false), p, o, &err) == Result::Ok, "write: four points without colours");
  {
    PointCloud one;
    one.AppendPoint(Point3d(7, 8, 9));
    PointCloud one_back;
    Check(SaveLas14(one, p) == Result::Ok && ReadAll(p).size() == 375 + 30 && LoadLas14(p, one_back) == Result::Ok && one_back.PointCount() == 1 && one_back.PointAt(0).x == 7 && one_back.PointAt(0).z == 9,
          "write: a single point is written and read back exactly (it is its own offset)");
    SaveLas14(Four(false), p, o, &err);
  }
  Bytes b = ReadAll(p);
  Check(b.size() == 375 + 4 * 30, "write: the file is 375 + 4 x 30 bytes");
  Check(std::memcmp(&b[0], "LASF", 4) == 0 && b[24] == 1 && b[25] == 4 && U(b, 94, 2) == 375 && U(b, 96, 4) == 375 && b[104] == 6 && U(b, 105, 2) == 30 && U(b, 100, 4) == 0, "write: LASF, version 1.4, header size 375, points at 375, format 6, 30 bytes, no VLR");
  Check(U(b, 107, 4) == 0 && U(b, 111, 4) == 0 && U(b, 115, 4) == 0 && U(b, 119, 4) == 0 && U(b, 123, 4) == 0 && U(b, 127, 4) == 0, "write: the legacy count and legacy counts by return are 0");
  Check(U(b, 247, 8) == 4 && U(b, 255, 8) == 2 && U(b, 263, 8) == 1 && U(b, 271, 8) == 1 && U(b, 279, 8) == 0 && U(b, 367, 8) == 0, "write: 4 points; by return 2, 1, 1, 0 ... 0");
  Check(F64(b, 131) == 0.001 && F64(b, 139) == 0.001 && F64(b, 147) == 0.001 && F64(b, 155) == 100.125 && F64(b, 163) == 200.5 && F64(b, 171) == 9.75, "write: scales 0.001 and offsets 100.125, 200.5, 9.75");
  Check(Near(F64(b, 179), 102, 1e-9) && Near(F64(b, 187), 100.125, 1e-9) && Near(F64(b, 195), 203, 1e-9) && Near(F64(b, 203), 200.5, 1e-9) && Near(F64(b, 211), 12, 1e-9) && Near(F64(b, 219), 9.75, 1e-9),
        "write: max X 102, min X 100.125, max Y 203, min Y 200.5, max Z 12, min Z 9.75");
  Check(U(b, 6, 2) == 0x11, "write: global encoding 0x11 (adjusted GPS time, WKT)");
  Check(std::memcmp(&b[26], "Dino 8 kernel", 13) == 0 && b[39] == 0 && b[57] == 0 && std::memcmp(&b[58], "Dino 8 LAS 1.4 writer", 21) == 0 && b[79] == 0 && b[89] == 0 && U(b, 90, 2) == 1 && U(b, 92, 2) == 2026 && U(b, 4, 2) == 0 && U(b, 8, 4) == 0,
        "write: the system identifier and software texts are zero padded, day 1, year 2026, file source id 0, GUID 0");
  bool rest_zero = true;
  for (size_t i = 0; i < 375; ++i) {
    const bool known = i < 4 || i == 6 || i == 24 || i == 25 || (i >= 26 && i < 39) || (i >= 58 && i < 79) || (i >= 90 && i < 100) || (i >= 104 && i < 107) || (i >= 131 && i < 227) || (i >= 247 && i < 375);
    if (!known && b[i] != 0) rest_zero = false;
  }
  Check(rest_zero, "write: every header byte that is not named by the specification's fields used here is 0");
  // w2: record bytes
  const int32_t ints[4][3] = {{0, 0, 250}, {1, 500, 751}, {1875, 0, 0}, {875, 2500, 2250}};
  bool ok = true;
  for (int i = 0; i < 4; ++i)
    for (int k = 0; k < 3; ++k) ok = ok && I32(b, 375 + 30 * static_cast<size_t>(i) + 4 * static_cast<size_t>(k)) == ints[i][k];
  Check(ok, "write: the integers are (0,0,250) (1,500,751) (1875,0,0) (875,2500,2250); 0.7 and 750.6 are rounded up");
  const unsigned inten[4] = {100, 65535, 0, 1234}, cls[4] = {2, 6, 9, 255}, rn[4] = {1, 2, 1, 3}, nr[4] = {1, 2, 3, 3};
  const double gps[4] = {1000.5, 1000.75, 1.5, 1e9 + 0.25};
  bool chan = true, zero = true;
  for (int i = 0; i < 4; ++i) {
    const size_t at = 375 + 30 * static_cast<size_t>(i);
    chan = chan && U(b, at + 12, 2) == inten[i] && (b[at + 14] & 15u) == rn[i] && (b[at + 14] >> 4) == nr[i] && b[at + 16] == cls[i] && F64(b, at + 22) == gps[i];
    zero = zero && b[at + 15] == 0 && b[at + 17] == 0 && U(b, at + 18, 2) == 0 && U(b, at + 20, 2) == 0;
  }
  Check(chan, "write: intensity, return nibbles, classification and GPS time of the four records");
  Check(zero, "write: flags, user data, scan angle and point source id are 0");
  Check(b[375 + 30 * 2 + 22 + 6] == 0xF8 && b[375 + 30 * 2 + 22 + 7] == 0x3F && b[375 + 30 * 2 + 22] == 0, "write: GPS time 1.5 is the bytes ... F8 3F");
  // a far point: the integer needs its fourth byte (20000 m at 0.001 is 20000000 = 0x01312D00)
  {
    PointCloud far;
    far.AppendPoint(Point3d(5, 5, 5));
    far.AppendPoint(Point3d(20005, 5, 5));
    Check(SaveLas14(far, p) == Result::Ok, "write: a cloud 20000 m wide");
    const Bytes fb = ReadAll(p);
    Check(I32(fb, 375 + 30) == 20000000 && fb[375 + 30 + 3] == 0x01 && F64(fb, 155) == 5.0, "write: the integer 20000000 has its fourth byte (0x01)");
    PointCloud fback;
    Check(LoadLas14(p, fback) == Result::Ok && Near(fback.PointAt(1).x, 20005, 1e-6), "write: and reads back");
  }
  // colours: format 7
  Check(SaveLas14(Four(true), p, o) == Result::Ok, "write: four points with colours");
  b = ReadAll(p);
  Check(b.size() == 375 + 4 * 36 && b[104] == 7 && U(b, 105, 2) == 36, "write: format 7 and 36 bytes with colours");
  Check(U(b, 375 + 30, 2) == 65535 && U(b, 375 + 32, 2) == 32896 && U(b, 375 + 34, 2) == 0 && U(b, 375 + 36 + 30, 2) == 0 && U(b, 375 + 72 + 30, 2) == 257 && U(b, 375 + 72 + 32, 2) == 514 && U(b, 375 + 72 + 34, 2) == 771,
        "write: colours are 257 times the byte: 65535, 32896, 0; 257, 514, 771");
  Las14WriteOptions off = o;
  off.write_colors = false;
  Check(SaveLas14(Four(true), p, off) == Result::Ok && ReadAll(p).size() == 375 + 4 * 30 && ReadAll(p)[104] == 6, "write: write_colors off gives format 6 for a coloured cloud");
  // empty channels
  Check(SaveLas14(Four(false), p) == Result::Ok, "write: no channels at all");
  b = ReadAll(p);
  bool defaults = U(b, 255, 8) == 4 && U(b, 263, 8) == 0;
  for (int i = 0; i < 4; ++i) {
    const size_t at = 375 + 30 * static_cast<size_t>(i);
    defaults = defaults && U(b, at + 12, 2) == 0 && b[at + 14] == 0x11 && b[at + 16] == 0 && F64(b, at + 22) == 0.0;
  }
  Check(defaults, "write: without channels intensity 0, classification 0, GPS time 0, return 1 of 1 (byte 0x11), 4 points in return 1");
  // w3 round trip
  PointCloud back;
  LasChannels bch;
  Las14Report rep;
  Check(SaveLas14(Four(true), p, o) == Result::Ok && LoadLas14(p, back, &bch, &rep, &err) == Result::Ok && back.PointCount() == 4, "round trip: written and read");
  bool pts = true;
  const PointCloud ref = Four(true);
  for (int i = 0; i < 4; ++i)
    pts = pts && Near(back.PointAt(i).x, ref.PointAt(i).x, 5e-4) && Near(back.PointAt(i).y, ref.PointAt(i).y, 5e-4) && Near(back.PointAt(i).z, ref.PointAt(i).z, 5e-4) && back.ColorAt(i).Red() == ref.ColorAt(i).Red() &&
          back.ColorAt(i).Green() == ref.ColorAt(i).Green() && back.ColorAt(i).Blue() == ref.ColorAt(i).Blue();
  Check(pts && back.HasColors(), "round trip: points within 0.0005 and the colours exact");
  Check(bch.intensity == std::vector<unsigned short>({100, 65535, 0, 1234}) && bch.classification == std::vector<unsigned char>({2, 6, 9, 255}) && bch.return_number == std::vector<unsigned char>({1, 2, 1, 3}) &&
            bch.number_of_returns == std::vector<unsigned char>({1, 2, 3, 3}) && bch.gps_time == ch.gps_time,
        "round trip: every channel exact");
  Check(rep.point_format == 7 && rep.point_count == 4 && rep.global_encoding == 0x11 && rep.has_colors && !rep.has_nir && rep.scale[0] == 0.001 && rep.offset[2] == 9.75, "round trip: the report names format 7, 4 points, encoding 0x11, scale and offset");
  // w4 refusals: nothing written
  struct Case {
    PointCloud cloud;
    Las14WriteOptions opt;
    const char* what;
  };
  std::vector<Case> cases;
  {
    Case c{PointCloud(), {}, "an empty cloud"};
    cases.push_back(c);
  }
  {
    Case c{Four(false), {}, "a NaN coordinate"};
    c.cloud.SetPointAt(1, Point3d(std::nan(""), 0, 0));
    cases.push_back(c);
  }
  {
    Case c{Four(false), {}, "an infinite coordinate"};
    c.cloud.SetPointAt(2, Point3d(0, std::numeric_limits<double>::infinity(), 0));
    cases.push_back(c);
  }
  for (double s : {0.0, -0.001, std::nan(""), std::numeric_limits<double>::infinity()}) {
    Case c{Four(false), {}, "a bad scale"};
    c.opt.scale = s;
    cases.push_back(c);
  }
  {
    Case c{PointCloud(), {}, "a range beyond 32 bits"};
    c.cloud.AppendPoint(Point3d(0, 0, 0));
    c.cloud.AppendPoint(Point3d(3e6, 0, 0));
    cases.push_back(c);
  }
  LasChannels bad1 = Chan(), bad2 = Chan(), bad3 = Chan(), bad4 = Chan(), bad5 = Chan(), bad6 = Chan(), bad7 = Chan(), bad8 = Chan();
  bad1.intensity.pop_back();
  bad2.classification.push_back(1);
  bad3.gps_time.pop_back();
  bad4.return_number[0] = 0;
  bad5.return_number[3] = 16;
  bad6.number_of_returns[1] = 0;
  bad7.number_of_returns[2] = 16;
  bad8.return_number.pop_back();
  const LasChannels* badc[8] = {&bad1, &bad2, &bad3, &bad4, &bad5, &bad6, &bad7, &bad8};
  for (const LasChannels* c : badc) {
    Case k{Four(false), {}, "a bad channel"};
    k.opt.channels = c;
    cases.push_back(k);
  }
  for (Case& c : cases) {
    std::remove(p.c_str());
    std::string e2;
    Check(SaveLas14(c.cloud, p, c.opt, &e2) == Result::Failed && !e2.empty() && ReadAll(p).empty(), (std::string("write refused, no file, with a message: ") + c.what).c_str());
  }
  LasChannels edge;
  edge.return_number = {1, 15, 1, 15};
  edge.number_of_returns = {15, 1, 15, 1};
  Las14WriteOptions eo;
  eo.channels = &edge;
  Check(SaveLas14(Four(false), p, eo) == Result::Ok, "write: return numbers 1 and 15 are accepted");
  b = ReadAll(p);
  Check(U(b, 255, 8) == 2 && U(b, 255 + 8 * 14, 8) == 2 && b[375 + 14] == 0xF1 && b[375 + 30 + 14] == 0x1F, "write: counts by return 1 and 15 are 2 and 2; nibbles 0xF1 and 0x1F");
  std::string e3;
  Check(SaveLas14(Four(false), "/no_such_dir_sq19/x.las", o, &e3) == Result::Failed && !e3.empty(), "write: an unwritable path is refused with a message");
  std::remove(p.c_str());
}

D8_EXTRA_TEST(Sq19InteropLas14ReadForeign) {
  using d8test::Check;
  const std::string p = TempPath("r.las");
  // x = 1000 + 0.01 i, y = 2000 + 0.01 j, z = 30 + 0.001 k
  Foreign f;
  f.fmt = 6;
  f.pts = {{1, 2, 3, 0x1234, 0x32, 17, 1.5, {0, 0, 0}}, {-100, 250, -7, 0, 0x11, 0, -2.25, {0, 0, 0}}};
  PointCloud c;
  LasChannels ch;
  Las14Report rep;
  std::string err;
  WriteAll(p, f.Build());
  Check(LoadLas14(p, c, &ch, &rep, &err) == Result::Ok && c.PointCount() == 2, "foreign: format 6 with two points loads");
  Check(Near(c.PointAt(0).x, 1000.01, 1e-9) && Near(c.PointAt(0).y, 2000.02, 1e-9) && Near(c.PointAt(0).z, 30.003, 1e-9) && Near(c.PointAt(1).x, 999.0, 1e-9) && Near(c.PointAt(1).y, 2002.5, 1e-9) && Near(c.PointAt(1).z, 29.993, 1e-9),
        "foreign: coordinates are integer times scale plus offset, negative integers included");
  Check(ch.intensity == std::vector<unsigned short>({0x1234, 0}) && ch.return_number == std::vector<unsigned char>({2, 1}) && ch.number_of_returns == std::vector<unsigned char>({3, 1}) && ch.classification == std::vector<unsigned char>({17, 0}) &&
            ch.gps_time == std::vector<double>({1.5, -2.25}),
        "foreign: intensity 0x1234, byte 0x32 is return 2 of 3, classification 17, GPS time 1.5 and -2.25");
  Check(rep.point_format == 6 && !rep.has_colors && !c.HasColors() && rep.scale[0] == 0.01 && rep.scale[2] == 0.001 && rep.offset[1] == 2000 && rep.point_count == 2, "foreign: the report; no colours in format 6; the legacy count 99 is not used");
  // format 7 with colours at the rounding edges
  f.fmt = 7;
  f.pts = {{0, 0, 0, 0, 0x11, 0, 0, {65535, 32896, 257}}, {0, 0, 0, 0, 0x11, 0, 0, {129, 128, 0}}, {0, 0, 0, 0, 0x11, 0, 0, {385, 384, 386}}};
  WriteAll(p, f.Build());
  Check(LoadLas14(p, c, &ch, &rep) == Result::Ok && c.HasColors() && rep.has_colors && !rep.has_nir && rep.point_format == 7, "foreign: format 7 has colours");
  Check(c.ColorAt(0).Red() == 255 && c.ColorAt(0).Green() == 128 && c.ColorAt(0).Blue() == 1 && c.ColorAt(1).Red() == 1 && c.ColorAt(1).Green() == 0 && c.ColorAt(1).Blue() == 0, "foreign: 65535, 32896, 257 -> 255, 128, 1; 129 -> 1, 128 -> 0, 0 -> 0");
  Check(c.ColorAt(2).Red() == 1 && c.ColorAt(2).Green() == 1 && c.ColorAt(2).Blue() == 2, "foreign: 385 -> 1 (385 / 257 = 1.498), 384 -> 1 (1.494), 386 -> 2 (1.502): the nearest 8-bit value");
  // format 8 with NIR, a VLR gap, longer records and a longer header
  f.fmt = 8;
  f.vlr = 54;
  f.extra = 4;
  f.header_size = 400;
  f.pts = {{10, 20, 30, 7, 0x21, 5, 3.0, {257, 514, 771}}, {11, 21, 31, 8, 0x12, 6, 4.0, {0, 0, 65535}}};
  WriteAll(p, f.Build());
  Check(LoadLas14(p, c, &ch, &rep) == Result::Ok && c.PointCount() == 2 && rep.point_format == 8 && rep.has_nir && rep.has_colors, "foreign: format 8, a 54-byte gap, 4 extra bytes per record, a 400-byte header");
  Check(Near(c.PointAt(1).x, 1000.11, 1e-9) && Near(c.PointAt(1).z, 30.031, 1e-9) && c.ColorAt(0).Green() == 2 && c.ColorAt(1).Blue() == 255 && ch.intensity[1] == 8 && ch.return_number[1] == 2 && ch.number_of_returns[1] == 1 && ch.gps_time[0] == 3.0,
        "foreign: the second point, its colour and channels are read from the right offsets");
  // channels pointer and report are optional
  PointCloud c2;
  Check(LoadLas14(p, c2) == Result::Ok && c2.PointCount() == 2, "foreign: channels, report and message are optional");
  // an empty file with zero points loads as an empty cloud
  f.fmt = 6;
  f.vlr = 0;
  f.extra = 0;
  f.header_size = 375;
  f.pts.clear();
  WriteAll(p, f.Build());
  Check(LoadLas14(p, c2, &ch, &rep) == Result::Ok && c2.PointCount() == 0 && ch.intensity.empty() && rep.point_count == 0, "foreign: a file with 0 points is an empty cloud");
  std::remove(p.c_str());
}

D8_EXTRA_TEST(Sq19InteropLas14Refusals) {
  using d8test::Check;
  const std::string p = TempPath("d.las");
  Foreign g;
  g.fmt = 6;
  g.pts = {{1, 2, 3, 4, 0x11, 1, 1.0, {0, 0, 0}}, {5, 6, 7, 8, 0x11, 1, 2.0, {0, 0, 0}}};
  const Bytes good = g.Build();
  Foreign g7 = g;
  g7.fmt = 7;
  const Bytes good7 = g7.Build();
  auto run = [&](Bytes b, const char* what, bool want_ok, const char* message = nullptr) {
    WriteAll(p, b);
    PointCloud keep;
    keep.AppendPoint(Point3d(9, 9, 9));
    LasChannels kc;
    kc.intensity = {77};
    std::string err;
    const Result r = LoadLas14(p, keep, &kc, nullptr, &err);
    if (want_ok) {
      d8test::Check(r == Result::Ok && keep.PointCount() == 2, (std::string("accepted: ") + what).c_str());
    } else {
      d8test::Check(r == Result::Failed && !err.empty() && keep.PointCount() == 1 && keep.PointAt(0).x == 9 && kc.intensity.size() == 1 && kc.intensity[0] == 77 && (!message || err.find(message) != std::string::npos),
                    (std::string("refused with a message, outputs untouched: ") + what).c_str());
    }
  };
  run(good, "the undamaged format 6 file", true);
  run(good7, "the undamaged format 7 file", true);
  { Bytes b = good; b[0] = 'X'; run(b, "bad signature", false); }
  { Bytes b = good; b[25] = 3; run(b, "version 1.3", false); }
  { Bytes b = good; b[25] = 2; run(b, "version 1.2", false); }
  { Bytes b = good; b[24] = 2; run(b, "version 2.4", false); }
  for (int fmt : {0, 1, 2, 3, 4, 5, 9, 10}) { Bytes b = good; b[104] = static_cast<unsigned char>(fmt); run(b, ("point format " + std::to_string(fmt)).c_str(), false); }
  { Bytes b = good; b[104] = 0x86; run(b, "the compressed flag on format 6", false, "compressed"); }
  { Bytes b = good; SetU(b, 94, 227, 2); run(b, "header size 227", false); }
  { Bytes b = good; b.resize(300); run(b, "a file shorter than the header", false); }
  { Bytes b = good; b.resize(374); run(b, "a file of 374 bytes", false); }
  { Bytes b = good; SetU(b, 105, 29, 2); run(b, "record length 29 for format 6", false); }
  { Bytes b = good7; SetU(b, 105, 35, 2); run(b, "record length 35 for format 7", false); }
  { Bytes b = good; SetF64(b, 131, 0); run(b, "x scale 0", false); }
  { Bytes b = good; SetF64(b, 139, -0.01); run(b, "negative y scale", false); }
  { Bytes b = good; SetF64(b, 147, std::nan("")); run(b, "NaN z scale", false); }
  { Bytes b = good; SetF64(b, 147, std::numeric_limits<double>::infinity()); run(b, "infinite z scale", false); }
  { Bytes b = good; SetF64(b, 163, std::numeric_limits<double>::infinity()); run(b, "infinite y offset", false); }
  {
    // wide records (80 bytes) so that the point format is the only damage
    Foreign wide = g;
    wide.extra = 50;
    const Bytes wb = wide.Build();
    run(wb, "the wide format 6 file", true);
    for (int fmt : {0, 1, 2, 3, 4, 5, 9, 10}) {
      Bytes b = wb;
      b[104] = static_cast<unsigned char>(fmt);
      run(b, ("point format " + std::to_string(fmt) + " in a file whose records are long enough").c_str(), false);
    }
  }
  { Bytes b = good; SetU(b, 247, 3, 8); run(b, "a count of 3 for two records", false); }
  { Bytes b = good; SetU(b, 247, 2147483648ull, 8); run(b, "a count of 2^31", false, "above"); }
  { Bytes b = good; SetU(b, 4, 7, 2); SetU(b, 6, 0x11, 2); run(b, "a file source id of 7 and a global encoding of 0x11 (nothing to refuse)", true); }
  { Bytes b = good; b[3] = 'X'; run(b, "the signature LASX", false, "signature"); }
  { Bytes b = good; b[25] = 3; run(b, "version 1.3 names the version", false, "1.4"); }
  { Bytes b = good; SetU(b, 247, 0xFFFFFFFFFFFFFFFFull, 8); run(b, "a count of 2^64 - 1", false); }
  { Bytes b = good; SetU(b, 96, 300, 4); run(b, "offset to the points 300, below the header size", false); }
  { Bytes b = good; SetU(b, 96, 1000000, 4); run(b, "offset to the points beyond the file", false); }
  { Bytes b = good; b.resize(b.size() - 1); run(b, "one byte short of the second record", false); }
  {
    Bytes b = good;
    SetU(b, 247, 1, 8);
    WriteAll(p, b);
    PointCloud one;
    Check(LoadLas14(p, one) == Result::Ok && one.PointCount() == 1 && one.PointAt(0).x == 1000.0 + 0.01, "a count of 1 reads only the first record");
  }
  PointCloud missing;
  std::string err;
  Check(LoadLas14(TempPath("no_such_file.las"), missing, nullptr, nullptr, &err) == Result::Failed && !err.empty(), "refused: a missing file");
  std::remove(p.c_str());
}
