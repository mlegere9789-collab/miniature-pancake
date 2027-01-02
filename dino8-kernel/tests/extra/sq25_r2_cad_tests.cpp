// SQ25 r2 test repair, drafting rows (kernel headers cad2d_*.h and the application's hatch pattern library). Each expected value is derived in the comment above its check from closed
// forms (line-of-sight algebra, the PAT line definition, plain counting); none is an output of the code under test.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_geom.h"
#include "dino8/kernel/cad2d_text.h"
#include "test_registry.h"

#ifdef DINO8_TEST_HAS_APP_DRAFTING
#include "drafting/HatchLibrary.h"
#endif

namespace {

namespace c2 = dino8::kernel::cad2d;
namespace fs = std::filesystem;
using c2::V3;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool Near3(V3 p, double x, double y, double z, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }

}  // namespace

// D8-AUTOCAD-SHEETSET-0012 (sheet set data file lock). By hand: a lock that cannot create its lock file (the folder does not exist) is not a lock: TryLock reports false, the holder flag stays
// false and nothing appears as locked. After Unlock the holder flag is false (held() is the only way to see who holds the lock) and the same object can take the lock again, because a
// lock that had been released is free; a second Unlock changes nothing.
D8_EXTRA_TEST(Sq25R2SheetSetLockNeedsAWritableFolderAndReleaseClearsTheHolderFlag) {
  const std::string dir = (fs::temp_directory_path() / "dino8_sq25_r2_lock").string() + "/";
  fs::remove_all(dir);
  fs::create_directories(dir);
  const std::string dst = dir + "set.dst";
  {
    std::ofstream f(dst);
    f << "sheet set";
  }
  const std::string nowhere = dir + "no_such_folder/set.dst";
  {
    c2::FileLock bad(nowhere);
    d8test::Check(!bad.TryLock(), "sheet set lock: a lock file that cannot be created is not a lock (TryLock is false)");
    d8test::Check(!bad.held() && !c2::IsLocked(nowhere) && !fs::exists(dir + "no_such_folder"), "sheet set lock: a failed lock holds nothing and leaves no lock file");
  }
  c2::FileLock a(dst);
  d8test::Check(!a.held() && a.TryLock() && a.held() && fs::exists(dst + ".lock"), "sheet set lock: a fresh lock is not held, is held after TryLock, and the lock file exists");
  a.Unlock();
  d8test::Check(!a.held() && !fs::exists(dst + ".lock") && !c2::IsLocked(dst), "sheet set lock: after Unlock the holder flag is false and the lock file is gone");
  a.Unlock();
  d8test::Check(!a.held() && !c2::IsLocked(dst), "sheet set lock: a second Unlock changes nothing");
  d8test::Check(a.TryLock() && a.held() && c2::IsLocked(dst), "sheet set lock: a released lock can be taken again by the same object");
  c2::FileLock other(dst);
  d8test::Check(!other.TryLock() && !other.held() && a.held(), "sheet set lock: while it is held, another user is refused and the holder keeps it");
  a.Unlock();
  d8test::Check(other.TryLock() && other.held() && !a.held(), "sheet set lock: after the release the other user gets it");
  other.Unlock();
  fs::remove_all(dir);
}

// D8-AUTOCAD-SNAP-0008 (apparent intersection). All values by hand.
// (1) A view that is not along an axis and a segment A that does not start at the origin: view (1,1,1) (any length), A through (1,2,3) running along x from (-1,2,3) to (3,2,3) (the point
//     (1,2,3) is at parameter 0.5), B along y through (3,4,5) from (3,2,5) to (3,6,5) (the point (3,4,5) is at parameter 0.5). The line of sight from (1,2,3) in direction (1,1,1) reaches
//     (1+u, 2+u, 3+u) = (3,4,5) at u = 2, so the two objects appear to cross there: on_a = (1,2,3), on_b = (3,4,5), ta = tb = 0.5, gap = |(2,2,2)| = 2 sqrt3. Moving B so that it is
//     (3,2,5) to (3,3,5) leaves the point (3,4,5) beyond its end (it is at parameter 2 on that piece), so it is found only with extensions, tb = 2.
// (2) Two zero-length segments (points) never cross: a point has no direction, so nothing is found, with or without extensions, whatever the view; likewise one point and one segment.
// (3) Parallel in the view is judged relative to the lengths: A from (0,0,0) to (1000,0,0), B from (0,1,0) to (1000,1+1e-11,0) seen from above: the sine of the angle between them is
//     1e-14, far below the 1e-12 relative tolerance, so they are parallel and never cross, even with extensions. With B rising 1e-3 over its 1000 (sine 1e-6) they do cross, at the
//     extension of A: B meets y = 0 where 1 + 1e-6 x = 0, that is x = -1e6, parameter -1000 on A (found only with extensions).
D8_EXTRA_TEST(Sq25R2ApparentSnapObliqueViewPointsAndRelativeParallelTolerance) {
  const V3 view{1, 1, 1};
  const V3 a0{-1, 2, 3}, a1{3, 2, 3}, b0{3, 2, 5}, b1{3, 6, 5};
  c2::ApparentHit h = c2::ApparentIntersection(a0, a1, b0, b1, view, false);
  d8test::Check(h.found && Near3(h.on_a, 1, 2, 3) && Near3(h.on_b, 3, 4, 5) && Near(h.ta, 0.5) && Near(h.tb, 0.5) && Near(h.gap, 2 * std::sqrt(3.0)), "apparent snap: oblique view (1,1,1), A not at the origin: crossing (1,2,3) / (3,4,5), gap 2 sqrt3");
  h = c2::ApparentIntersection(a0, a1, V3{3, 2, 5}, V3{3, 3, 5}, view, false);
  d8test::Check(!h.found, "apparent snap: oblique view, B stops short of the sight line: not found");
  h = c2::ApparentIntersection(a0, a1, V3{3, 2, 5}, V3{3, 3, 5}, view, true);
  d8test::Check(h.found && Near(h.ta, 0.5) && Near(h.tb, 2.0) && Near3(h.on_b, 3, 4, 5), "apparent snap: oblique view, extension of B crosses at its parameter 2");
  const V3 p{1, 2, 3}, q{4, 5, 6};
  d8test::Check(!c2::ApparentIntersection(p, p, q, q, V3{0, 0, 1}, false).found && !c2::ApparentIntersection(p, p, q, q, V3{0, 0, 1}, true).found && !c2::ApparentIntersection(p, p, q, q, view, true).found,
                "apparent snap: two zero-length segments never cross");
  d8test::Check(!c2::ApparentIntersection(p, p, V3{0, 0, 0}, V3{10, 0, 0}, V3{0, 0, 1}, true).found && !c2::ApparentIntersection(V3{0, 0, 0}, V3{10, 0, 0}, p, p, V3{0, 0, 1}, true).found,
                "apparent snap: a zero-length segment and a segment never cross");
  const V3 down{0, 0, -1};
  d8test::Check(!c2::ApparentIntersection(V3{0, 0, 0}, V3{1000, 0, 0}, V3{0, 1, 0}, V3{1000, 1 + 1e-11, 0}, down, true).found, "apparent snap: long lines at an angle of 1e-14 are parallel in the view");
  h = c2::ApparentIntersection(V3{0, 0, 0}, V3{1000, 0, 0}, V3{0, 1, 0}, V3{1000, 2, 0}, down, true);
  d8test::Check(h.found && Near(h.ta, -1.0, 1e-6) && Near(h.on_a.x, -1000.0, 1e-3), "apparent snap: long lines at a clear angle meet on the extension");
  h = c2::ApparentIntersection(V3{0, 0, 0}, V3{1000, 0, 0}, V3{0, 1, 0}, V3{1000, 1.001, 0}, down, true);
  d8test::Check(h.found && Near(h.ta, -1000.0, 1e-3) && Near(h.on_a.x, -1e6, 1.0) && !c2::ApparentIntersection(V3{0, 0, 0}, V3{1000, 0, 0}, V3{0, 1, 0}, V3{1000, 1.001, 0}, down, false).found,
                "apparent snap: long lines at 1e-6 rise meet 1e6 away, found only with extensions");
}

// D8-AUTOCAD-SNAP-0008 (perspective). Eye (0,0,10), B from (1,-3,5) to (1,3,5): the ray from the eye through B's middle (1,0,5) runs (1,0,-5) per step and reaches z = 0 after two steps
// at (2,0,0). A from (-5,0,0) to (1,0,0) stops short of x = 2: the crossing is at parameter (2+5)/6 = 7/6 on A and 0.5 on B: not found without extensions, found with them (ta = 7/6,
// tb = 0.5). A from (3,0,0) to (9,0,0) starts beyond it: parameter (2-3)/6 = -1/6. B from (1,1,5) to (1,3,5) stops short of the ray (parameter -0.5). The end of a segment is accepted
// within 1e-9 in parameter and not 5e-7 beyond it: eye (0,0,0), A at z = 10 from (-1,0,10) to (-1+L,0,10) with L = 1/(1+5e-7) is crossed by the sight line along +z at x = 0, that is at
// parameter 1/L = 1+5e-7 > 1+1e-9: refused; B at z = 20 from (0,-1,20) to (0,1,20) is crossed at 0.5 by the same sight line; with extensions the crossing has ta = 1+5e-7. With
// L2 = 1/(1+5e-10) the parameter 1+5e-10 is within the tolerance and the crossing is found.
D8_EXTRA_TEST(Sq25R2ApparentSnapPerspectiveRangesAreCheckedOnEachSegment) {
  const V3 eye{0, 0, 10};
  const V3 b0{1, -3, 5}, b1{1, 3, 5};
  c2::ApparentHit h = c2::ApparentIntersectionPerspective(V3{-5, 0, 0}, V3{1, 0, 0}, b0, b1, eye, false);
  d8test::Check(!h.found, "apparent snap (perspective): A stops short of the crossing: not found");
  h = c2::ApparentIntersectionPerspective(V3{-5, 0, 0}, V3{1, 0, 0}, b0, b1, eye, true);
  d8test::Check(h.found && Near(h.ta, 7.0 / 6) && Near(h.tb, 0.5) && Near3(h.on_a, 2, 0, 0) && Near3(h.on_b, 1, 0, 5), "apparent snap (perspective): the extension of A crosses at parameter 7/6");
  d8test::Check(!c2::ApparentIntersectionPerspective(V3{3, 0, 0}, V3{9, 0, 0}, b0, b1, eye, false).found, "apparent snap (perspective): A starts beyond the crossing: not found");
  h = c2::ApparentIntersectionPerspective(V3{3, 0, 0}, V3{9, 0, 0}, b0, b1, eye, true);
  d8test::Check(h.found && Near(h.ta, -1.0 / 6) && Near(h.tb, 0.5), "apparent snap (perspective): the extension backwards crosses at parameter -1/6");
  d8test::Check(!c2::ApparentIntersectionPerspective(V3{-5, 0, 0}, V3{5, 0, 0}, V3{1, 1, 5}, V3{1, 3, 5}, eye, false).found, "apparent snap (perspective): B stops short of the crossing: not found");
  const double len = 1.0 / (1.0 + 5e-7);
  const V3 eye0{0, 0, 0};
  const V3 sa0{-1, 0, 10}, sa1{-1 + len, 0, 10}, sb0{0, -1, 20}, sb1{0, 1, 20};
  d8test::Check(!c2::ApparentIntersectionPerspective(sa0, sa1, sb0, sb1, eye0, false).found, "apparent snap (perspective): 5e-7 beyond the end of a segment is not on it");
  h = c2::ApparentIntersectionPerspective(sa0, sa1, sb0, sb1, eye0, true);
  d8test::Check(h.found && Near(h.ta, 1.0 + 5e-7, 1e-9) && Near(h.tb, 0.5), "apparent snap (perspective): the same crossing with extensions has parameter 1 + 5e-7 on A");
  const double inside = 1.0 / (1.0 + 5e-10);
  d8test::Check(c2::ApparentIntersectionPerspective(sa0, V3{-1 + inside, 0, 10}, sb0, sb1, eye0, false).found, "apparent snap (perspective): 5e-10 beyond the end of a segment is accepted");
}

#ifdef DINO8_TEST_HAS_APP_DRAFTING
namespace {
namespace hl = dino8::app::drafting;
using dino8::kernel::Point3d;

hl::Loop Square(double size) { return {Point3d(0, 0, 0), Point3d(size, 0, 0), Point3d(size, size, 0), Point3d(0, size, 0)}; }
}  // namespace

// D8-AUTOCAD-HATCH-0029 (PAT parsing and the density cap). By hand:
// (1) Parsing. The text "  *PADDED  , desc with space  \r\n\t\n   \n 0, 0,0, 0,8, 4,-4,  ,  \n" has one pattern named PADDED with the description "desc with space" (white space around the name and the
//     description is not part of them, CR counts as white space), two blank lines (a tab, spaces) that are skipped without an error, and one definition line with angle 0, origin (0,0),
//     offsets 0 and 8 and the dashes 4 and -4: the field made only of spaces and the empty field after the last comma are not dashes. The error stays empty.
// (2) Error lines are physical line numbers counted from 1: ";c\n\n0, 0,0, 0,1\n" has a definition before any header at line 3; "*A\n\n0, 0,0\n" has a short definition at line 3.
// (3) Lines of the square [0,4]^2: the family "0, 0,1, 0,2" is horizontal with the lines y = 1 and 3 (two segments); "90, 1,0, 0,2" is vertical with x = 1 and 3 (two segments): four in
//     all. A cap of 3 stops after 3 and reports the truncation; a cap of 4 holds all four and reports none; a cap of 5 as well. The preview (the same square of side 4) gives 4 segments
//     = 16 numbers; with the cap 2 it stops after the first family (2 segments = 8 numbers) and with the cap 3 it has gone on to the second family (4 segments, the cap is only checked
//     between families).
D8_EXTRA_TEST(Sq25R2HatchPatTextWhiteSpaceErrorLinesAndSegmentCap) {
  std::vector<hl::HatchPattern> pats;
  std::string err;
  const int n = hl::ParsePatText("  *PADDED  , desc with space  \r\n\t\n   \n 0, 0,0, 0,8, 4,-4,  ,  \n", pats, &err);
  d8test::Check(n == 1 && pats.size() == 1 && pats[0].name == "PADDED" && pats[0].description == "desc with space", "PAT: white space around the name and the description is trimmed");
  d8test::Check(err.empty() && pats[0].families.size() == 1, "PAT: blank lines made of white space are skipped without an error");
  const hl::HatchFamily& f = pats[0].families[0];
  d8test::Check(f.angle == 0 && f.x0 == 0 && f.y0 == 0 && f.dx == 0 && f.dy == 8 && f.dashes.size() == 2 && f.dashes[0] == 4 && f.dashes[1] == -4, "PAT: a trailing comma adds no dash");
  std::vector<hl::HatchPattern> p2;
  std::string e2;
  hl::ParsePatText(";c\n\n0, 0,0, 0,1\n", p2, &e2);
  d8test::Check(e2.rfind("line 3:", 0) == 0, "PAT: a definition before any header is reported at its physical line (3)");
  std::string e3;
  hl::ParsePatText("*A\n\n0, 0,0\n", p2, &e3);
  d8test::Check(e3.rfind("line 3:", 0) == 0 && p2.size() == 1 && p2[0].families.empty(), "PAT: a short definition line is reported at its physical line (3) and adds no family");
  std::vector<hl::HatchPattern> p3;
  hl::ParsePatText("*G\n0, 0,1, 0,2\n90, 1,0, 0,2\n", p3, nullptr);
  const ON_Plane plane(ON_origin, ON_xaxis, ON_yaxis);
  const std::vector<hl::Loop> loops = {Square(4)};
  bool trunc = true;
  auto all = hl::HatchPatternCurves(p3[0], loops, plane, 1.0, 0.0, Point3d(0, 0, 0), 200000, &trunc);
  d8test::Check(all.size() == 4 && !trunc, "hatch: the grid in the square [0,4]^2 has 4 segments and is not truncated");
  auto c3 = hl::HatchPatternCurves(p3[0], loops, plane, 1.0, 0.0, Point3d(0, 0, 0), 3, &trunc);
  d8test::Check(c3.size() == 3 && trunc, "hatch: a cap of 3 stops after 3 segments and reports the truncation");
  auto c4 = hl::HatchPatternCurves(p3[0], loops, plane, 1.0, 0.0, Point3d(0, 0, 0), 4, &trunc);
  d8test::Check(c4.size() == 4 && !trunc, "hatch: a cap that exactly holds all the segments reports no truncation");
  // A scale of 0 or below is not a scale: it is taken as 1 (the same four segments, in the same places as for scale 1).
  const auto sc0 = hl::HatchPatternCurves(p3[0], loops, plane, 0.0, 0.0, Point3d(0, 0, 0), 200000, nullptr);
  const auto scn = hl::HatchPatternCurves(p3[0], loops, plane, -3.0, 0.0, Point3d(0, 0, 0), 200000, nullptr);
  double len0 = 0, lenn = 0, len1 = 0;
  for (const auto& c : sc0) len0 += c.ControlPointAt(0).DistanceTo(c.ControlPointAt(c.ControlPointCount() - 1));
  for (const auto& c : scn) lenn += c.ControlPointAt(0).DistanceTo(c.ControlPointAt(c.ControlPointCount() - 1));
  for (const auto& c : all) len1 += c.ControlPointAt(0).DistanceTo(c.ControlPointAt(c.ControlPointCount() - 1));
  d8test::Check(sc0.size() == 4 && scn.size() == 4 && Near(len0, 16.0) && Near(lenn, 16.0) && Near(len1, 16.0), "hatch: a scale of 0 or below is taken as 1 (four lines of length 4)");
  auto c5 = hl::HatchPatternCurves(p3[0], loops, plane, 1.0, 0.0, Point3d(0, 0, 0), 5, &trunc);
  d8test::Check(c5.size() == 4 && !trunc, "hatch: a cap above the count reports no truncation");
  const std::vector<double> full = hl::HatchPatternPreview(p3[0], 4.0, 1.0, 0.0);
  d8test::Check(full.size() == 16, "hatch preview: 4 segments (16 numbers) in the square of side 4");
  // The preview square is [0,4]^2 exactly: the horizontal lines run (0,1)-(4,1) and (0,3)-(4,3), the vertical ones (1,0)-(1,4) and (3,0)-(3,4), each given as x0 y0 x1 y1 in either direction.
  auto has_seg = [&](const std::vector<double>& v, double ax, double ay, double bx, double by) {
    for (size_t i = 0; i + 3 < v.size(); i += 4) {
      const bool fwd = Near(v[i], ax) && Near(v[i + 1], ay) && Near(v[i + 2], bx) && Near(v[i + 3], by);
      const bool bwd = Near(v[i], bx) && Near(v[i + 1], by) && Near(v[i + 2], ax) && Near(v[i + 3], ay);
      if (fwd || bwd) return true;
    }
    return false;
  };
  d8test::Check(has_seg(full, 0, 1, 4, 1) && has_seg(full, 0, 3, 4, 3) && has_seg(full, 1, 0, 1, 4) && has_seg(full, 3, 0, 3, 4), "hatch preview: the lines span the whole square [0,4]^2");
  const std::vector<double> cap2 = hl::HatchPatternPreview(p3[0], 4.0, 1.0, 0.0, 2);
  d8test::Check(cap2.size() == 8, "hatch preview: a cap reached after the first family skips the second");
  const std::vector<double> cap3 = hl::HatchPatternPreview(p3[0], 4.0, 1.0, 0.0, 3);
  d8test::Check(cap3.size() == 16, "hatch preview: below the cap after the first family the second family is added");
  // (5) Three families: the two above and the diagonal "45, 0,1, 0,100" (one line y = x + 1 from (0,1) to (3,4) in the square; the next lines are 100 / sqrt 2 away). The preview holds 5 segments
  //     = 20 numbers; with the cap 5 the check after two families (4 segments) is below the cap so the third family is added (20 numbers); with the cap 4 it stops after two (16 numbers).
  std::vector<hl::HatchPattern> p5;
  hl::ParsePatText("*G3\n0, 0,1, 0,2\n90, 1,0, 0,2\n45, 0,1, 0,100\n", p5, nullptr);
  const std::vector<double> three = hl::HatchPatternPreview(p5[0], 4.0, 1.0, 0.0);
  d8test::Check(three.size() == 20 && has_seg(three, 0, 1, 3, 4), "hatch preview: three families give 5 segments, the diagonal from (0,1) to (3,4)");
  d8test::Check(hl::HatchPatternPreview(p5[0], 4.0, 1.0, 0.0, 5).size() == 20, "hatch preview: a cap of 5 is not reached after two families (4 segments), the third family is added");
  d8test::Check(hl::HatchPatternPreview(p5[0], 4.0, 1.0, 0.0, 4).size() == 16, "hatch preview: a cap of 4 is reached after two families");
  // (4) A fine dash pattern is dashed, not drawn as a solid line: one family "0, 0,5e-6, 0,1e-5, 1e-7,-1e-7" has a period of 2e-7; in the rectangle [0,1e-4] x [0,1.2e-5] the only line is y = 5e-6
  //     (the next ones are at -5e-6 and 1.5e-5, outside) and it carries a dash of 1e-7 at the start of every period: n x 2e-7 for
  //     n = 0 to 499, that is 500 dashes of 1e-7 each, 5e-5 long in all.
  std::vector<hl::HatchPattern> p4;
  hl::ParsePatText("*FINE\n0, 0,5e-6, 0,1e-5, 1e-7,-1e-7\n", p4, nullptr);
  const hl::Loop fine_loop = {Point3d(0, 0, 0), Point3d(1e-4, 0, 0), Point3d(1e-4, 1.2e-5, 0), Point3d(0, 1.2e-5, 0)};
  const auto fine = hl::HatchPatternCurves(p4[0], {fine_loop}, plane, 1.0, 0.0, Point3d(0, 0, 0));
  double fine_len = 0;
  for (const auto& c : fine) fine_len += c.ControlPointAt(0).DistanceTo(c.ControlPointAt(c.ControlPointCount() - 1));
  d8test::Check(fine.size() == 500 && std::fabs(fine_len - 5e-5) <= 1e-9, "hatch: a dash period of 2e-7 is honoured (500 dashes of 1e-7, 5e-5 long in all)");
}
#endif  // DINO8_TEST_HAS_APP_DRAFTING
