// SQ8 interop squad: point-cloud exchange files: XYZ and PTS text (PointCloud::SaveXyz / LoadXyz / SavePts / LoadPts) and ASPRS LAS (SaveLas / LoadLas).
//
// Rows: D8-RHINO-CENSUS-0362 (XYZ)  -> Sq8InteropXyzWriteAndRead
//       D8-RHINO-CENSUS-0350 (PTS)  -> Sq8InteropPtsWriteAndRead
//       D8-RHINO-CENSUS-0344 (LAS)  -> Sq8InteropLasWriteDecodedByOffsets, Sq8InteropLasReadBuiltFiles
//
// ORACLE. XYZ is one point per line, whitespace separated numbers (x y z, optionally followed by a normal); PTS is a point count line and then
// x y z (optionally r g b as 0-255 integers); both are scanned here by a plain token scanner. LAS follows the public ASPRS LAS 1.2
// specification: a fixed 227-byte little-endian header (signature LASF at 0, version bytes at 24/25, header size at 94, offset to the point data
// at 96, point data format at 104, record length at 105, record count at 107, scale factors at 131, offsets at 155, then max x / min x /
// max y / min y / max z / min z at 179..226) and records of three int32 (X Y Z) followed by the rest of the format (format 0: 20 bytes,
// format 2: 26 bytes with 16-bit red, green, blue at record offsets 20, 22, 24). A coordinate is int32 * scale + offset. Files for the
// reader are assembled byte by byte in this file; expected coordinates are computed from the integers placed there.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "dino8/kernel/las.h"
#include "dino8/kernel/point_cloud.h"
#include "sq8_interop_helpers.h"
#include "test_registry.h"

namespace {

using dino8::kernel::LasReport;
using dino8::kernel::LasWriteOptions;
using dino8::kernel::LoadLas;
using dino8::kernel::Point3d;
using dino8::kernel::PointCloud;
using dino8::kernel::Result;
using dino8::kernel::SaveLas;
using dino8::kernel::Vector3d;
using sq8i::TempPath;

bool NearF(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// Rows of numbers of a text file: one vector of tokens per non-empty line.
std::vector<std::vector<std::string>> Rows(const std::string& text) {
  std::vector<std::vector<std::string>> rows;
  for (const std::string& l : sq8i::SplitLines(text)) {
    std::vector<std::string> t = sq8i::Tokens(l);
    if (!t.empty()) rows.push_back(t);
  }
  return rows;
}

std::string WriteText(const std::string& leaf, const std::string& text) {
  const std::string p = TempPath(leaf);
  sq8i::WriteFileBytes(p, text);
  return p;
}

// Points whose digits matter: more than 6 and more than 9 significant digits, tiny and negative values.
const double kPts[4][3] = {{0.1, 12345.678901234, -1e-9}, {-98765.4321098765, 2.5, 1000000.000001}, {0, 0, 0}, {3.14159265358979, -2.71828182845905, 1.0 / 3.0}};

PointCloud Cloud(bool colors, bool normals) {
  PointCloud c;
  for (const auto& p : kPts) c.AppendPoint(Point3d(p[0], p[1], p[2]));
  if (colors) c.SetColors({ON_Color(255, 0, 0), ON_Color(0, 255, 0), ON_Color(0, 0, 255), ON_Color(10, 20, 30)});
  if (normals) c.SetNormals({Vector3d(0, 0, 1), Vector3d(1, 0, 0), Vector3d(0, 1, 0), Vector3d(0.6, 0.8, 0)});
  return c;
}

// ===========================================================================================================================
D8_EXTRA_TEST(Sq8InteropXyzWriteAndRead) {
  // WRITE: 3 columns per point; 6 (x y z nx ny nz) when the cloud has normals; no header; colours have no column in XYZ.
  {
    const std::string p = TempPath("w.xyz");
    d8test::Check(Cloud(true, false).SaveXyz(p) == Result::Ok, "SaveXyz of a cloud with colours succeeds");
    const auto rows = Rows(sq8i::ReadFileBytes(p));
    std::remove(p.c_str());
    d8test::Check(rows.size() == 4, "4 points are 4 lines, no header line");
    bool ok = rows.size() == 4;
    for (size_t i = 0; ok && i < 4; ++i) {
      ok = rows[i].size() == 3;
      for (size_t c = 0; ok && c < 3; ++c) {
        double v;
        ok = sq8i::ParseDouble(rows[i][c], v) && v == kPts[i][c];
      }
    }
    d8test::Check(ok, "every line is exactly three numbers that read back as exactly the stored double (0.1, 12345.678901234, -1e-9, 1000000.000001, 1/3)");
  }
  {
    const std::string p = TempPath("wn.xyz");
    d8test::Check(Cloud(false, true).SaveXyz(p) == Result::Ok, "SaveXyz of a cloud with normals succeeds");
    const auto rows = Rows(sq8i::ReadFileBytes(p));
    std::remove(p.c_str());
    bool ok = rows.size() == 4;
    const double nrm[4][3] = {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}, {0.6, 0.8, 0}};
    for (size_t i = 0; ok && i < 4; ++i) {
      ok = rows[i].size() == 6;
      for (size_t c = 0; ok && c < 6; ++c) {
        double v;
        ok = sq8i::ParseDouble(rows[i][c], v) && v == (c < 3 ? kPts[i][c] : nrm[i][c - 3]);
      }
    }
    d8test::Check(ok, "with normals every line is x y z nx ny nz, normal after position");
  }
  // READ: whitespace is any run of blanks or tabs, blank lines are skipped, numbers may use exponents, CRLF is fine
  {
    const std::string p = WriteText("r.xyz", "1.5\t2   3e0\r\n\r\n  -4 5.25E1 6\n   \n7 8 9\n");
    PointCloud c;
    d8test::Check(PointCloud::LoadXyz(p, c) == Result::Ok, "tabs, runs of spaces, blank lines, exponents and CRLF load");
    std::remove(p.c_str());
    d8test::Check(c.PointCount() == 3, "3 points");
    if (c.PointCount() == 3) {
      d8test::Check(c.PointAt(0).x == 1.5 && c.PointAt(0).y == 2 && c.PointAt(0).z == 3 && c.PointAt(1).x == -4 && c.PointAt(1).y == 52.5 && c.PointAt(1).z == 6 && c.PointAt(2).z == 9,
                    "the points are (1.5,2,3) (-4,52.5,6) (7,8,9)");
      d8test::Check(!c.HasNormals() && !c.HasColors(), "a 3-column file has no normals and no colours");
    }
  }
  {
    const std::string p = WriteText("r6.xyz", "1 2 3 0 0 1\n4 5 6 1 0 0\n");
    PointCloud c;
    d8test::Check(PointCloud::LoadXyz(p, c) == Result::Ok && c.PointCount() == 2 && c.HasNormals(), "a 6-column file loads with normals");
    std::remove(p.c_str());
    if (c.PointCount() == 2 && c.HasNormals()) {
      d8test::Check(c.PointAt(1).z == 6 && c.NormalAt(0).z == 1 && c.NormalAt(1).x == 1 && c.NormalAt(1).z == 0, "the last three columns are the normal");
    }
  }
  // round trip of the precise values
  {
    const std::string p = TempPath("rt.xyz");
    PointCloud back;
    d8test::Check(Cloud(false, true).SaveXyz(p) == Result::Ok && PointCloud::LoadXyz(p, back) == Result::Ok && back.PointCount() == 4, "save then load of the 4 points with normals");
    std::remove(p.c_str());
    bool exact = back.PointCount() == 4;
    for (int i = 0; exact && i < 4; ++i) exact = back.PointAt(i).x == kPts[i][0] && back.PointAt(i).y == kPts[i][1] && back.PointAt(i).z == kPts[i][2];
    d8test::Check(exact, "every coordinate comes back as exactly the same double");
  }
  // refusals; the corrected file loads
  {
    const char* bad[][2] = {
        {"mixed", "1 2 3\n4 5 6 7 8 9\n"},       // 3 then 6 columns
        {"four", "1 2 3 4\n"},                    // an extra column is not a point
        {"two", "1 2\n"},
        {"text", "1 2 x\n"},
        {"empty", ""},
        {"blank_only", "\n   \n\n"},
    };
    for (const auto& b : bad) {
      const std::string p = WriteText(std::string("bad_") + b[0] + ".xyz", b[1]);
      PointCloud c;
      d8test::Check(PointCloud::LoadXyz(p, c) == Result::Failed, (std::string("refused: ") + b[0]).c_str());
      std::remove(p.c_str());
    }
    PointCloud c;
    d8test::Check(PointCloud::LoadXyz(TempPath("no_such_file.xyz"), c) == Result::Failed, "refused: a missing file");
    const std::string ok = WriteText("ok.xyz", "1 2 3\n4 5 6\n");
    d8test::Check(PointCloud::LoadXyz(ok, c) == Result::Ok && c.PointCount() == 2, "negative control: the consistent 3-column file loads");
    std::remove(ok.c_str());
  }
}

// ===========================================================================================================================
D8_EXTRA_TEST(Sq8InteropPtsWriteAndRead) {
  // WRITE: the first line is the point count, then x y z, or x y z r g b (0-255 integers) when the cloud has colours; normals are not written.
  {
    const std::string p = TempPath("w.pts");
    d8test::Check(Cloud(true, true).SavePts(p) == Result::Ok, "SavePts of a cloud with colours and normals succeeds");
    const auto rows = Rows(sq8i::ReadFileBytes(p));
    std::remove(p.c_str());
    d8test::Check(rows.size() == 5 && rows[0].size() == 1 && rows[0][0] == "4", "the first line is the count 4 and then come 4 point lines");
    bool ok = rows.size() == 5;
    const int col[4][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {10, 20, 30}};
    for (size_t i = 0; ok && i < 4; ++i) {
      const auto& r = rows[i + 1];
      ok = r.size() == 6;
      for (size_t c = 0; ok && c < 3; ++c) {
        double v;
        ok = sq8i::ParseDouble(r[c], v) && v == kPts[i][c];
      }
      for (size_t c = 3; ok && c < 6; ++c) ok = r[c] == std::to_string(col[i][c - 3]);
    }
    d8test::Check(ok, "each point line is x y z r g b: exact doubles, then the colour as plain integers (255 0 0, 0 255 0, ...), no normal column");
  }
  {
    const std::string p = TempPath("wp.pts");
    d8test::Check(Cloud(false, false).SavePts(p) == Result::Ok, "SavePts of a plain cloud succeeds");
    const auto rows = Rows(sq8i::ReadFileBytes(p));
    std::remove(p.c_str());
    bool ok = rows.size() == 5 && rows[0].size() == 1 && rows[0][0] == "4";
    for (size_t i = 1; ok && i < 5; ++i) ok = rows[i].size() == 3;
    d8test::Check(ok, "without colours each point line is just x y z (negative control to the 6-column form)");
  }
  // READ
  {
    const std::string p = WriteText("r.pts", "\n3\n1 2 3 255 128 0\n\n4.5 5 6 1 2 3\r\n7 8 9 0 0 255\n");
    PointCloud c;
    d8test::Check(PointCloud::LoadPts(p, c) == Result::Ok, "a count line, blank lines, CRLF and 6-column points load");
    std::remove(p.c_str());
    d8test::Check(c.PointCount() == 3 && c.HasColors(), "3 points with colours");
    if (c.PointCount() == 3 && c.HasColors()) {
      d8test::Check(c.PointAt(1).x == 4.5 && c.PointAt(2).z == 9, "positions (1,2,3) (4.5,5,6) (7,8,9)");
      d8test::Check(c.ColorAt(0).Red() == 255 && c.ColorAt(0).Green() == 128 && c.ColorAt(0).Blue() == 0 && c.ColorAt(2).Blue() == 255, "colours are the last three integers of each line");
    }
  }
  {
    const std::string p = TempPath("rt.pts");
    PointCloud back;
    d8test::Check(Cloud(true, false).SavePts(p) == Result::Ok && PointCloud::LoadPts(p, back) == Result::Ok && back.PointCount() == 4 && back.HasColors(), "save then load of 4 coloured points");
    std::remove(p.c_str());
    bool exact = back.PointCount() == 4 && back.HasColors();
    for (int i = 0; exact && i < 4; ++i)
      exact = back.PointAt(i).x == kPts[i][0] && back.PointAt(i).y == kPts[i][1] && back.PointAt(i).z == kPts[i][2] && back.ColorAt(i).Green() == (i == 1 ? 255 : (i == 3 ? 20 : 0));
    d8test::Check(exact, "positions come back exactly and colours as the original bytes");
  }
  // refusals
  {
    const char* bad[][2] = {
        {"count_high", "3\n1 2 3\n4 5 6\n"},           // header says 3, two lines
        {"count_low", "1\n1 2 3\n4 5 6\n"},            // header says 1, two lines
        {"count_zero", "0\n"},
        {"count_text", "abc\n1 2 3\n"},
        {"count_frac", "2.5\n1 2 3\n4 5 6\n"},
        {"color_256", "1\n1 2 3 256 0 0\n"},            // 256 is outside 0-255
        {"color_neg", "1\n1 2 3 -1 0 0\n"},
        {"color_frac", "1\n1 2 3 1.5 0 0\n"},
        {"four_cols", "1\n1 2 3 4\n"},
        {"mixed", "2\n1 2 3\n4 5 6 1 2 3\n"},
    };
    for (const auto& b : bad) {
      const std::string p = WriteText(std::string("bad_") + b[0] + ".pts", b[1]);
      PointCloud c;
      d8test::Check(PointCloud::LoadPts(p, c) == Result::Failed, (std::string("refused: ") + b[0]).c_str());
      std::remove(p.c_str());
    }
    PointCloud c;
    d8test::Check(PointCloud::LoadPts(TempPath("no_such_file.pts"), c) == Result::Failed, "refused: a missing file");
    const std::string ok = WriteText("ok.pts", "2\n1 2 3 255 255 255\n4 5 6 0 0 0\n");
    d8test::Check(PointCloud::LoadPts(ok, c) == Result::Ok && c.PointCount() == 2, "negative control: the consistent file with colours 255 and 0 loads (the bounds are inclusive)");
    std::remove(ok.c_str());
  }
}

// ===========================================================================================================================
// LAS
uint64_t Le(const std::string& b, size_t at, int bytes) { return sq8i::GetUInt(b, at, bytes, false); }
double F64At(const std::string& b, size_t at) {
  const uint64_t u = Le(b, at, 8);
  double d;
  std::memcpy(&d, &u, 8);
  return d;
}

D8_EXTRA_TEST(Sq8InteropLasWriteDecodedByOffsets) {
  // Cloud: 3 points with scale 0.01 so the arithmetic is by hand:
  //   (10.00, 20.00, 30.00) (10.50, 19.25, 31.75) (12.34, 21.00, 29.50)
  //   min = (10.00, 19.25, 29.50), max = (12.34, 21.00, 31.75); the writer's documented offset is the minimum per axis.
  //   integers = round((v - min) / 0.01): p0 (0, 75, 50), p1 (50, 0, 225), p2 (234, 175, 0)
  PointCloud c;
  c.AppendPoint(Point3d(10.00, 20.00, 30.00));
  c.AppendPoint(Point3d(10.50, 19.25, 31.75));
  c.AppendPoint(Point3d(12.34, 21.00, 29.50));
  LasWriteOptions opt;
  opt.scale = 0.01;
  const std::string path = TempPath("w.las");
  d8test::Check(SaveLas(c, path, opt) == Result::Ok, "SaveLas of 3 points succeeds");
  const std::string b = sq8i::ReadFileBytes(path);
  std::remove(path.c_str());
  d8test::Check(b.size() == 227 + 3 * 20, "format 0: 227 header bytes + 3 records of 20 bytes");
  if (b.size() != 227 + 3 * 20) return;
  d8test::Check(b.compare(0, 4, "LASF") == 0, "the signature at offset 0 is LASF");
  d8test::Check(static_cast<unsigned char>(b[24]) == 1 && static_cast<unsigned char>(b[25]) == 2, "version 1.2 at offsets 24 and 25");
  d8test::Check(Le(b, 94, 2) == 227 && Le(b, 96, 4) == 227, "header size 227 at 94 and offset to point data 227 at 96");
  d8test::Check(Le(b, 100, 4) == 0, "no variable length records (count 0 at 100)");
  d8test::Check(static_cast<unsigned char>(b[104]) == 0 && Le(b, 105, 2) == 20, "point data format 0 with record length 20 (offsets 104 and 105)");
  d8test::Check(Le(b, 107, 4) == 3, "number of point records 3 at offset 107");
  d8test::Check(F64At(b, 131) == 0.01 && F64At(b, 139) == 0.01 && F64At(b, 147) == 0.01, "x, y and z scale factors 0.01 at 131, 139, 147");
  const double mn[3] = {10.00, 19.25, 29.50}, mx[3] = {12.34, 21.00, 31.75};
  d8test::Check(F64At(b, 155) == mn[0] && F64At(b, 163) == mn[1] && F64At(b, 171) == mn[2], "x, y and z offsets are the minima 10, 19.25, 29.5 at 155, 163, 171");
  bool bounds = true;
  for (int a = 0; a < 3; ++a) bounds = bounds && NearF(F64At(b, 179 + 16 * static_cast<size_t>(a)), mx[a], 1e-9) && NearF(F64At(b, 187 + 16 * static_cast<size_t>(a)), mn[a], 1e-9);
  d8test::Check(bounds, "max x, min x, max y, min y, max z, min z at 179, 187, ..., 219 are the extremes of the points (12.34/10, 21/19.25, 31.75/29.5)");
  const int32_t want[3][3] = {{0, 75, 50}, {50, 0, 225}, {234, 175, 0}};
  bool recs = true;
  for (size_t i = 0; i < 3; ++i)
    for (size_t a = 0; a < 3; ++a) recs = recs && static_cast<int32_t>(Le(b, 227 + 20 * i + 4 * a, 4)) == want[i][a];
  d8test::Check(recs, "the records hold the integers (0,75,50) (50,0,225) (234,175,0): (value - offset) / scale");
  // the return-number byte of format 0 (offset 14): return 1 (bits 0-2) of 1 (bits 3-5)
  bool ret = true;
  for (size_t i = 0; i < 3; ++i) ret = ret && (static_cast<unsigned char>(b[227 + 20 * i + 14]) & 0x07) == 1 && ((static_cast<unsigned char>(b[227 + 20 * i + 14]) >> 3) & 0x07) == 1;
  d8test::Check(ret, "every record says return number 1 of 1 return (bits 0-2 and 3-5 of the byte at 14)");

  // colours: format 2, 26-byte records, 16-bit channels = 8-bit value * 257 at record offsets 20, 22, 24
  PointCloud cc = c;
  cc.SetColors({ON_Color(255, 0, 128), ON_Color(0, 1, 2), ON_Color(10, 20, 30)});
  const std::string p2 = TempPath("wc.las");
  d8test::Check(SaveLas(cc, p2, opt) == Result::Ok, "SaveLas with colours succeeds");
  const std::string b2 = sq8i::ReadFileBytes(p2);
  std::remove(p2.c_str());
  d8test::Check(b2.size() == 227 + 3 * 26 && static_cast<unsigned char>(b2[104]) == 2 && Le(b2, 105, 2) == 26, "colours: format 2, record length 26");
  if (b2.size() == 227 + 3 * 26) {
    const int rgb[3][3] = {{255, 0, 128}, {0, 1, 2}, {10, 20, 30}};
    bool ok = true;
    for (size_t i = 0; i < 3; ++i)
      for (size_t k = 0; k < 3; ++k) ok = ok && Le(b2, 227 + 26 * i + 20 + 2 * k, 2) == static_cast<uint64_t>(rgb[i][k]) * 257;
    d8test::Check(ok, "red, green, blue are 16-bit 257 * the 8-bit value (255 -> 65535, 128 -> 32896)");
    d8test::Check(Le(b2, 227 + 26 * 2, 4) == 234, "the coordinates are unchanged by the colour channels");
  }
  PointCloud nocol = cc;
  LasWriteOptions off = opt;
  off.write_colors = false;
  const std::string p3 = TempPath("wnc.las");
  d8test::Check(SaveLas(nocol, p3, off) == Result::Ok && static_cast<unsigned char>(sq8i::ReadFileBytes(p3)[104]) == 0, "write_colors = false gives format 0 even for a coloured cloud");
  std::remove(p3.c_str());

  // refusals: empty cloud, non-finite coordinate, non-positive or nan scale, a range that does not fit 32 bits
  const std::string pr = TempPath("refuse.las");
  std::remove(pr.c_str());
  d8test::Check(SaveLas(PointCloud(), pr, opt) == Result::Failed, "an empty cloud fails");
  PointCloud nanc;
  nanc.AppendPoint(Point3d(0, 0, 0));
  nanc.AppendPoint(Point3d(std::nan(""), 0, 0));
  d8test::Check(SaveLas(nanc, pr, opt) == Result::Failed, "a nan coordinate fails");
  LasWriteOptions z = opt;
  z.scale = 0.0;
  d8test::Check(SaveLas(c, pr, z) == Result::Failed, "scale 0 fails");
  z.scale = -0.01;
  d8test::Check(SaveLas(c, pr, z) == Result::Failed, "a negative scale fails");
  PointCloud wide;
  wide.AppendPoint(Point3d(0, 0, 0));
  wide.AppendPoint(Point3d(30000000.0, 0, 0));
  z.scale = 0.01;  // 3e9 steps > 2^31 - 1
  d8test::Check(SaveLas(wide, pr, z) == Result::Failed, "a range that needs more than 2^31 - 1 steps at that scale fails");
  z.scale = 0.1;   // 3e8 steps fit
  d8test::Check(SaveLas(wide, pr, z) == Result::Ok, "negative control: the same range at scale 0.1 (3e8 steps) is written");
  std::remove(pr.c_str());
  d8test::Check(SaveLas(c, (std::filesystem::temp_directory_path() / "d8_sq8i_no_such_dir_xyz" / "x.las").string(), opt) == Result::Failed, "an unwritable path fails");
}

// A LAS file assembled byte by byte: `minor` 0..3, format 0..3, `vlr` junk bytes between the header and the points, `extra` bytes per record.
struct LasPoint { int32_t x, y, z; uint16_t r, g, b; };
std::string BuildLas(int minor, int fmt, const std::vector<LasPoint>& pts, const double scale[3], const double offset[3], size_t vlr = 0, size_t extra = 0) {
  const size_t header = minor == 3 ? 235 : 227;
  const size_t base[4] = {20, 28, 26, 34};
  const size_t rec = base[fmt] + extra;
  std::string s(header + vlr + rec * pts.size(), '\xEE');
  std::memset(&s[0], 0, header);
  std::memcpy(&s[0], "LASF", 4);
  s[24] = 1;
  s[25] = static_cast<char>(minor);
  auto put = [&](size_t at, uint64_t v, int n) { for (int i = 0; i < n; ++i) s[at + static_cast<size_t>(i)] = static_cast<char>((v >> (8 * i)) & 0xFF); };
  put(94, header, 2);
  put(96, header + vlr, 4);
  put(100, vlr ? 1 : 0, 4);
  s[104] = static_cast<char>(fmt);
  put(105, rec, 2);
  put(107, pts.size(), 4);
  for (int a = 0; a < 3; ++a) {
    uint64_t u;
    std::memcpy(&u, &scale[a], 8);
    put(131 + 8 * static_cast<size_t>(a), u, 8);
    std::memcpy(&u, &offset[a], 8);
    put(155 + 8 * static_cast<size_t>(a), u, 8);
  }
  for (size_t i = 0; i < pts.size(); ++i) {
    const size_t r = header + vlr + rec * i;
    put(r, static_cast<uint32_t>(pts[i].x), 4);
    put(r + 4, static_cast<uint32_t>(pts[i].y), 4);
    put(r + 8, static_cast<uint32_t>(pts[i].z), 4);
    std::memset(&s[r + 12], 0, base[fmt] - 12);
    const size_t color_at = fmt == 2 ? 20 : (fmt == 3 ? 28 : 0);
    if (color_at) {
      put(r + color_at, pts[i].r, 2);
      put(r + color_at + 2, pts[i].g, 2);
      put(r + color_at + 4, pts[i].b, 2);
    }
  }
  return s;
}

D8_EXTRA_TEST(Sq8InteropLasReadBuiltFiles) {
  // coordinates = int * scale + offset:  scale (0.01, 0.01, 0.001), offset (1000, -500, 20)
  //   p0 (0, 0, 0)       -> (1000.00, -500.00, 20.000)
  //   p1 (12345, -250, 1500) -> (1123.45, -502.50, 21.500)
  //   p2 (-100, 7, -2000)    -> (999.00, -499.93, 18.000)
  const double scale[3] = {0.01, 0.01, 0.001}, offset[3] = {1000, -500, 20};
  const std::vector<LasPoint> pts = {{0, 0, 0, 129, 128, 0}, {12345, -250, 1500, 65535, 32896, 257}, {-100, 7, -2000, 0, 514, 65535}};
  const double want[3][3] = {{1000.00, -500.00, 20.000}, {1123.45, -502.50, 21.500}, {999.00, -499.93, 18.000}};
  // colour: 16-bit v -> nearest 8-bit v/257: 65535 -> 255, 32896 -> 128, 257 -> 1, 514 -> 2, 0 -> 0, and 129 -> 0.502 -> 1, 128 -> 0.498 -> 0
  const int wantc[3][3] = {{1, 0, 0}, {255, 128, 1}, {0, 2, 255}};
  for (int minor = 0; minor <= 3; ++minor) {
    for (int fmt = 0; fmt <= 3; ++fmt) {
      const bool vlr = (minor + fmt) % 2 == 1;
      const bool extra = fmt == 1;
      const std::string tag = "LAS 1." + std::to_string(minor) + " format " + std::to_string(fmt) + (vlr ? " with a VLR gap" : "") + (extra ? " and 3 extra bytes per record" : "");
      const std::string path = TempPath("built.las");
      sq8i::WriteFileBytes(path, BuildLas(minor, fmt, pts, scale, offset, vlr ? 37 : 0, extra ? 3 : 0));
      PointCloud c;
      LasReport rep;
      d8test::Check(LoadLas(path, c, &rep) == Result::Ok, (tag + ": loads").c_str());
      std::remove(path.c_str());
      d8test::Check(c.PointCount() == 3, (tag + ": 3 points").c_str());
      if (c.PointCount() != 3) continue;
      bool ok = true;
      for (int i = 0; i < 3; ++i) ok = ok && NearF(c.PointAt(i).x, want[i][0], 1e-9) && NearF(c.PointAt(i).y, want[i][1], 1e-9) && NearF(c.PointAt(i).z, want[i][2], 1e-9);
      d8test::Check(ok, (tag + ": points are int * scale + offset per axis (the z scale 0.001 differs from x and y)").c_str());
      d8test::Check(rep.version_major == 1 && rep.version_minor == minor && rep.point_format == fmt && rep.scale[2] == 0.001 && rep.offset[0] == 1000, (tag + ": the report carries version, format, scale and offset").c_str());
      const bool has_color = fmt == 2 || fmt == 3;
      d8test::Check(c.HasColors() == has_color && rep.has_colors == has_color, (tag + ": colours present exactly for formats 2 and 3").c_str());
      if (has_color && c.HasColors()) {
        bool cok = true;
        for (int i = 0; i < 3; ++i) cok = cok && c.ColorAt(i).Red() == wantc[i][0] && c.ColorAt(i).Green() == wantc[i][1] && c.ColorAt(i).Blue() == wantc[i][2];
        d8test::Check(cok, (tag + ": 16-bit channels become the nearest 8-bit values").c_str());
      }
    }
  }
  // refusals, each against the same good file with ONE field damaged
  const std::vector<LasPoint> one = {{1, 2, 3, 0, 0, 0}, {4, 5, 6, 0, 0, 0}};
  const std::string good = BuildLas(2, 0, one, scale, offset);
  auto load = [&](std::string bytes, const char* name, Result want_result) {
    const std::string p = TempPath("dmg.las");
    sq8i::WriteFileBytes(p, bytes);
    PointCloud c;
    d8test::Check(LoadLas(p, c) == want_result, (std::string(want_result == Result::Ok ? "accepted: " : "refused: ") + name).c_str());
    std::remove(p.c_str());
  };
  load(good, "the undamaged 2-point file", Result::Ok);
  { std::string b = good; b[0] = 'X'; load(b, "bad signature", Result::Failed); }
  { std::string b = good; b[25] = 4; load(b, "version 1.4", Result::Failed); }
  { std::string b = good; b[24] = 2; load(b, "version 2.0", Result::Failed); }
  { std::string b = good; b[104] = 4; load(b, "point data format 4", Result::Failed); }
  { std::string b = good; b[104] = static_cast<char>(0x80); load(b, "compressed (LAZ) format flag", Result::Failed); }
  { std::string b = good; b.resize(b.size() - 1); load(b, "one byte short of the declared points", Result::Failed); }
  { std::string b = good; b.resize(100); load(b, "shorter than the header", Result::Failed); }
  { std::string b = good; std::memset(&b[131], 0, 8); load(b, "x scale 0", Result::Failed); }
  { std::string b = good; const double neg = -0.01; std::memcpy(&b[139], &neg, 8); load(b, "negative y scale", Result::Failed); }
  { std::string b = good; b[96] = static_cast<char>(0xFF); b[97] = static_cast<char>(0xFF); load(b, "offset to point data beyond the file", Result::Failed); }
  { std::string b = good; b[105] = 19; b[106] = 0; load(b, "record length 19 shorter than format 0", Result::Failed); }
  { std::string b = good; b[94] = 100; load(b, "header size below the version's minimum", Result::Failed); }
  PointCloud keep;
  keep.AppendPoint(Point3d(9, 9, 9));
  { std::string b = good; b[0] = 'X'; const std::string p = TempPath("keep.las"); sq8i::WriteFileBytes(p, b); LoadLas(p, keep); std::remove(p.c_str()); }
  d8test::Check(keep.PointCount() == 1 && keep.PointAt(0).x == 9, "a refused load leaves the caller's cloud unchanged");
  PointCloud missing;
  d8test::Check(LoadLas(TempPath("no_such_file.las"), missing) == Result::Failed, "refused: a missing file");
}

}  // namespace
