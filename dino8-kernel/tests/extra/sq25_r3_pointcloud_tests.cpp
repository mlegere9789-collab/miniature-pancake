// SQ25 repair squad r3: the XYZ and PTS point-cloud text files and the colour / normal arrays they fill.
//
// Rows: D8-RHINO-CENSUS-0362 (XYZ write and read), D8-RHINO-CENSUS-0350 (PTS write and read).
//
// ORACLES. (1) An IEEE-754 double needs up to 17 significant decimal digits to be recovered exactly; 0.1 + 0.2 is the double 0.3000000000000000444
//   (its shortest exact text is 0.30000000000000004, 17 digits) and 1 + 2^-52 is 1.0000000000000002220 (17 digits), so a file written with 16
//   digits would read back as a different double. (2) The XYZ format is one point per line with 3 numbers (x y z) or 6 (x y z nx ny nz); the PTS
//   format is a point count line and then x y z or x y z r g b lines; any other number of columns, a mix of 3 and 6, a count that disagrees with the
//   points, a missing count, non-integers or values outside 0..255 for a colour channel are errors. (3) A colour or normal array belongs to the cloud
//   only when it has exactly one entry per point.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "dino8/kernel/point_cloud.h"
#include "sq8_interop_helpers.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Point3d;
using dino8::kernel::PointCloud;
using dino8::kernel::Result;
using dino8::kernel::Vector3d;
using sq8i::TempPath;

std::string WriteText(const std::string& leaf, const std::string& text) {
  const std::string p = TempPath(leaf);
  sq8i::WriteFileBytes(p, text);
  return p;
}

PointCloud Pts(int n) {
  PointCloud c;
  for (int i = 0; i < n; ++i) c.AppendPoint(Point3d(i + 0.5, 2.0 * i, -1.0 * i));
  return c;
}

}  // namespace

D8_EXTRA_TEST(Sq25R3PointCloudColourAndNormalArraysNeedOneEntryPerPoint) {
  PointCloud c = Pts(2);
  d8test::Check(!c.HasColors() && !c.HasNormals(), "a cloud of points has no colours and no normals");
  c.SetColors({ON_Color(1, 2, 3), ON_Color(4, 5, 6)});
  d8test::Check(c.HasColors() && c.ColorAt(0).Red() == 1 && c.ColorAt(0).Green() == 2 && c.ColorAt(0).Blue() == 3 && c.ColorAt(1).Red() == 4 && c.ColorAt(1).Blue() == 6,
                "two colours for two points are stored, in order");
  c.SetColors({ON_Color(9, 9, 9)});
  d8test::Check(!c.HasColors(), "one colour for two points is refused and the old colours are gone");
  c.SetColors({ON_Color(1, 2, 3), ON_Color(4, 5, 6)});
  c.SetColors({ON_Color(1, 2, 3), ON_Color(4, 5, 6), ON_Color(7, 8, 9)});
  d8test::Check(!c.HasColors(), "three colours for two points are refused and the old colours are gone");
  c.SetColors({ON_Color(7, 8, 9), ON_Color(10, 11, 12)});
  c.SetColors({});
  d8test::Check(!c.HasColors(), "an empty colour list clears the colours of a cloud with points");

  c.SetNormals({Vector3d(0.25, -0.5, 0.75), Vector3d(1, 2, 3)});
  d8test::Check(c.HasNormals() && c.NormalAt(0).x == 0.25 && c.NormalAt(0).y == -0.5 && c.NormalAt(0).z == 0.75 && c.NormalAt(1).z == 3, "two normals for two points are stored, in order");
  c.SetNormals({Vector3d(0, 0, 1)});
  d8test::Check(!c.HasNormals(), "one normal for two points is refused and the old normals are gone");
  c.SetNormals({Vector3d(0, 0, 1), Vector3d(0, 0, 1)});
  c.SetNormals({Vector3d(0, 0, 1), Vector3d(0, 0, 1), Vector3d(0, 0, 1)});
  d8test::Check(!c.HasNormals(), "three normals for two points are refused and the old normals are gone");
  c.SetNormals({Vector3d(0, 0, 1), Vector3d(0, 0, 1)});
  c.SetNormals({});
  d8test::Check(!c.HasNormals(), "an empty normal list clears the normals");

  // A cloud of one point: sizes 0 and 2 are wrong, 1 is right. A refused call must leave nothing behind, also when the arrays held an entry
  // before (a count of one would then match the single point again).
  PointCloud one = Pts(1);
  one.SetColors({});
  one.SetNormals({});
  d8test::Check(!one.HasColors() && !one.HasNormals(), "no colours and no normals for a one-point cloud when none are given");
  one.SetColors({ON_Color(200, 100, 50)});
  one.SetNormals({Vector3d(0, 1, 0)});
  d8test::Check(one.HasColors() && one.HasNormals() && one.ColorAt(0).Red() == 200 && one.NormalAt(0).y == 1, "one colour and one normal for one point are kept");
  one.SetColors({ON_Color(1, 2, 3), ON_Color(1, 2, 3)});
  one.SetNormals({Vector3d(1, 0, 0), Vector3d(1, 0, 0)});
  d8test::Check(!one.HasColors() && !one.HasNormals(), "two colours or normals for one point are refused and the earlier ones are gone");
  one.SetColors({ON_Color(7, 7, 7)});
  one.SetNormals({Vector3d(0, 0, 1)});
  one.SetColors({});
  one.SetNormals({});
  d8test::Check(!one.HasColors() && !one.HasNormals(), "empty lists clear the colour and normal of a one-point cloud");
  one.SetColors({ON_Color(9, 8, 7)});
  one.SetNormals({Vector3d(0, 1, 0)});
  d8test::Check(one.HasColors() && one.HasNormals() && one.ColorAt(0).Green() == 8 && one.NormalAt(0).y == 1, "and they can be set again");
}

D8_EXTRA_TEST(Sq25R3PointCloudTextFilesKeepEveryBitAndRefuseMalformedInput) {
  // 17 significant digits: values that differ from a 16-digit text.
  const double tricky[3][3] = {{0.1 + 0.2, 1.0 + std::ldexp(1.0, -52), 123456789.12345679}, {-(0.1 + 0.2), 1e22, 1.0 / 3.0}, {2.2250738585072014e-308, 4.9406564584124654e-300, 7e-5}};
  PointCloud c;
  for (const auto& p : tricky) c.AppendPoint(Point3d(p[0], p[1], p[2]));
  {
    const std::string p = TempPath("sq25_exact.xyz");
    PointCloud back;
    d8test::Check(c.SaveXyz(p) == Result::Ok && PointCloud::LoadXyz(p, back) == Result::Ok && back.PointCount() == 3, "XYZ: three points with 17-digit coordinates save and load");
    bool exact = back.PointCount() == 3;
    for (int i = 0; exact && i < 3; ++i) exact = back.PointAt(i).x == tricky[i][0] && back.PointAt(i).y == tricky[i][1] && back.PointAt(i).z == tricky[i][2];
    d8test::Check(exact, "XYZ: every coordinate is read back as exactly the double that was written (17 significant digits)");
    std::remove(p.c_str());
  }
  {
    const std::string p = TempPath("sq25_exact.pts");
    PointCloud back;
    d8test::Check(c.SavePts(p) == Result::Ok && PointCloud::LoadPts(p, back) == Result::Ok && back.PointCount() == 3, "PTS: three points with 17-digit coordinates save and load");
    bool exact = back.PointCount() == 3;
    for (int i = 0; exact && i < 3; ++i) exact = back.PointAt(i).x == tricky[i][0] && back.PointAt(i).y == tricky[i][1] && back.PointAt(i).z == tricky[i][2];
    d8test::Check(exact, "PTS: every coordinate is read back as exactly the double that was written (17 significant digits)");
    d8test::Check(!back.HasColors() && !back.HasNormals(), "PTS: a cloud saved without colours loads without colours");
    std::remove(p.c_str());
  }

  // Normals in XYZ: three different numbers so a swapped or repeated column shows.
  {
    const std::string p = WriteText("sq25_n.xyz", "1 2 3 0.25 -0.5 0.75\n4 5 6 0.125 0.375 -0.875\n");
    PointCloud back;
    d8test::Check(PointCloud::LoadXyz(p, back) == Result::Ok && back.PointCount() == 2 && back.HasNormals(), "XYZ: two 6-column lines give two points with normals");
    if (back.PointCount() == 2 && back.HasNormals()) {
      d8test::Check(back.PointAt(0).x == 1 && back.PointAt(0).y == 2 && back.PointAt(0).z == 3 && back.PointAt(1).x == 4 && back.PointAt(1).y == 5 && back.PointAt(1).z == 6, "XYZ: the first three columns are the position");
      d8test::Check(back.NormalAt(0).x == 0.25 && back.NormalAt(0).y == -0.5 && back.NormalAt(0).z == 0.75, "XYZ: columns four to six of line one are the normal (0.25, -0.5, 0.75) in order");
      d8test::Check(back.NormalAt(1).x == 0.125 && back.NormalAt(1).y == 0.375 && back.NormalAt(1).z == -0.875, "XYZ: columns four to six of line two are the normal (0.125, 0.375, -0.875) in order");
    }
    std::remove(p.c_str());
    // and the same values written by the writer come back through the file
    PointCloud n = Pts(2);
    n.SetNormals({Vector3d(0.25, -0.5, 0.75), Vector3d(0.125, 0.375, -0.875)});
    const std::string q = TempPath("sq25_n2.xyz");
    PointCloud again;
    d8test::Check(n.SaveXyz(q) == Result::Ok && PointCloud::LoadXyz(q, again) == Result::Ok && again.HasNormals() && again.NormalAt(1).y == 0.375 && again.NormalAt(0).z == 0.75,
                  "XYZ: normals survive a save and a load");
    std::remove(q.c_str());
  }
  // Colours in PTS: all three channels different.
  {
    const std::string p = WriteText("sq25_c.pts", "2\n1 2 3 10 20 30\n4 5 6 40 50 60\n");
    PointCloud back;
    d8test::Check(PointCloud::LoadPts(p, back) == Result::Ok && back.PointCount() == 2 && back.HasColors(), "PTS: two 6-column lines give two points with colours");
    if (back.PointCount() == 2 && back.HasColors()) {
      d8test::Check(back.ColorAt(0).Red() == 10 && back.ColorAt(0).Green() == 20 && back.ColorAt(0).Blue() == 30 && back.ColorAt(1).Red() == 40 && back.ColorAt(1).Green() == 50 && back.ColorAt(1).Blue() == 60,
                    "PTS: the last three columns are red, green, blue, in order");
      d8test::Check(back.PointAt(1).x == 4 && back.PointAt(1).y == 5 && back.PointAt(1).z == 6 && !back.HasNormals(), "PTS: the first three columns are the position and there are no normals");
    }
    std::remove(p.c_str());
  }

  // Refusals: every one must be Failed and must not touch the target cloud.
  {
    const char* bad_xyz[][2] = {{"five", "1 2 3 4 5\n"}, {"seven", "1 2 3 4 5 6 7\n"}, {"one", "7\n"}, {"mixed63", "1 2 3 4 5 6\n1 2 3\n"}, {"mixed36", "1 2 3\n1 2 3 4 5 6\n"},
                                {"textcol", "1 2 3 4 5 six\n"}, {"trailing", "1 2 3 x\n"}};
    for (const auto& b : bad_xyz) {
      const std::string p = WriteText(std::string("sq25_bad_") + b[0] + ".xyz", b[1]);
      PointCloud keep = Pts(2), c2 = keep;
      d8test::Check(PointCloud::LoadXyz(p, c2) == Result::Failed && c2.PointCount() == 2, (std::string("XYZ refused: ") + b[0] + " (the target cloud is left as it was)").c_str());
      std::remove(p.c_str());
    }
    const char* bad_pts[][2] = {{"empty", ""},          {"blank_only", "\n  \n\n"},      {"no_count", "1 2 3\n4 5 6\n"},   {"two_cols", "1\n1 2\n"},
                                {"five_cols", "1\n1 2 3 4 5\n"}, {"seven_cols", "1\n1 2 3 4 5 6 7\n"}, {"count_two_numbers", "2 3\n1 2 3\n4 5 6\n"},
                                {"count_negative", "-1\n"},      {"count_zero_pts", "0\n1 2 3\n"}, {"text_after", "1\n1 2 q\n"},        {"green_256", "1\n1 2 3 0 256 0\n"},
                                {"blue_256", "1\n1 2 3 0 0 256\n"}, {"green_neg", "1\n1 2 3 0 -1 0\n"}, {"blue_neg", "1\n1 2 3 0 0 -1\n"}, {"red_frac", "1\n1 2 3 0.5 0 0\n"},
                                {"green_frac", "1\n1 2 3 0 0.5 0\n"}, {"blue_frac", "1\n1 2 3 0 0 0.5\n"}};
    for (const auto& b : bad_pts) {
      const std::string p = WriteText(std::string("sq25_bad_") + b[0] + ".pts", b[1]);
      PointCloud keep = Pts(2), c2 = keep;
      d8test::Check(PointCloud::LoadPts(p, c2) == Result::Failed && c2.PointCount() == 2, (std::string("PTS refused: ") + b[0] + " (the target cloud is left as it was)").c_str());
      std::remove(p.c_str());
    }
    // a count line that is not the first non-blank line of a valid file but is preceded by blanks is fine
    const std::string ok = WriteText("sq25_ok.pts", "  \n\t\n1\n9 8 7\n");
    PointCloud good;
    d8test::Check(PointCloud::LoadPts(ok, good) == Result::Ok && good.PointCount() == 1 && good.PointAt(0).x == 9 && good.PointAt(0).z == 7 && !good.HasColors(),
                  "PTS: blank lines before the count are skipped (negative control)");
    std::remove(ok.c_str());
  }
  // Writers refuse a path they cannot create and report a write that fails.
  {
    const PointCloud w = Pts(2);
    const std::string nowhere = (std::filesystem::path(TempPath("sq25_no_such_dir")) / "deeper" / "f.txt").string();
    d8test::Check(w.SaveXyz(nowhere) == Result::Failed && w.SavePts(nowhere) == Result::Failed, "SaveXyz and SavePts return Failed when the file cannot be created");
#ifdef __linux__
    if (std::filesystem::exists("/dev/full")) {
      d8test::Check(w.SaveXyz("/dev/full") == Result::Failed, "SaveXyz to a device that refuses every write returns Failed");
      d8test::Check(w.SavePts("/dev/full") == Result::Failed, "SavePts to a device that refuses every write returns Failed");
    }
#endif
  }
}
