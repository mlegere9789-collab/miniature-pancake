// SQ29 cadnext: residual drafting rows of the cad-2d split family and two residual rows of the Revit split family, all with kernel code.
// Kernel code under test: cad2d_sq16_input.h (ParsePolarEntry), cad2d_sq11_geom.h (ParseAngleInput, ReferenceRotation), cad2d_geom.h (RotateAbout, EllipseSemiAxes,
// ExplodeBlock), cad2d_model.h (ChangeProperty), cad2d_units_calc.h (the lineweight table), bim4_calc.h (MultistoryRisers, NumberRooms, FormatNumber).
// Oracle: data/sq29_cadnext_data.h from tools/xo/family_harness/gen_cadnext.py: unit-quaternion rotation, the eigenvalues of the Gram matrix of a 2 x 2 map, the polar and
// bearing conventions of surveying, exact rational arithmetic for the risers and printf-style zero padding, all computed outside the C++.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "data/sq29_cadnext_data.h"
#include "dino8/kernel/bim4_calc.h"
#include "dino8/kernel/cad2d_geom.h"
#include "dino8/kernel/cad2d_model.h"
#include "dino8/kernel/cad2d_sq11_geom.h"
#include "dino8/kernel/cad2d_sq16_input.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace b4 = dino8::kernel::bim4;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol * std::max(1.0, std::fabs(b)); }

void Report(const char* row, const std::string& label, bool ok, const std::string& why = std::string()) {
  const std::string what = std::string(row) + ": " + label + (ok ? "" : " - " + why);
  d8test::Check(ok, what.c_str());
}

std::string Num(double v) {
  std::ostringstream o;
  o.precision(17);
  o << v;
  return o.str();
}

// Two directions in degrees agree as lines (modulo 180).
bool SameLineDirection(double a, double b, double tol) {
  double d = std::fmod(std::fabs(a - b), 180.0);
  if (d > 90.0) d = 180.0 - d;
  return d <= tol;
}
// Two angles in degrees name the same direction (modulo 360).
bool SameDirection(double a, double b, double tol) {
  double d = std::fmod(std::fabs(a - b), 360.0);
  if (d > 180.0) d = 360.0 - d;
  return d <= tol;
}
// The direction of a major axis is folded into 0 up to (not including) 180 degrees, 180 counting as 0 within 1e-9; away from the ends it must be the expected value itself.
bool MajorDirectionOk(double got, double want) {
  if (!(got >= -1e-9 && got < 180.0 - 1e-9)) return false;
  if (want > 1e-8 && want < 180.0 - 1e-8) return std::fabs(got - want) <= 1e-8;
  return SameLineDirection(got, want, 1e-8);
}
}  // namespace

// D8-AUTOCAD-SPLIT-0011 (narrowed): the typed polar point "distance<angle", absolute from the origin or relative with @.
D8_EXTRA_TEST(Sq29CadnextPolarEntryAbsoluteRelativeAnglesAndBearings) {
  // clause: D8-AUTOCAD-SPLIT-0011 1
  // An entry without @ is measured from the origin whatever the last point is: the point at the typed distance in the typed direction; a negative distance goes the
  // opposite way, a distance of zero is the origin, blanks round the parts do not matter.
  // clause: D8-AUTOCAD-SPLIT-0011 2
  // An entry with @ is measured from the last point in the same way, a distance of zero giving the last point itself.
  // clause: D8-AUTOCAD-SPLIT-0011 3
  // The angle is read as a prompt angle: a bare number in the angle unit of the drawing (degrees, grads or radians), suffixes d (with minutes and seconds), g and r that
  // override the unit, and bearings N or S, 0 to 90 degrees, E or W that no unit changes; a negative degree keeps its sign for the minutes and seconds.
  // clause: D8-AUTOCAD-SPLIT-0011 4
  // The base direction of the drawing is the direction of angle zero and a clockwise sense subtracts the typed angle, for absolute and relative entries.
  // clause: D8-AUTOCAD-SPLIT-0011 5
  // Anything that is not distance, one bracket and an angle is refused and leaves the output point untouched: no bracket, no distance, no angle, a second bracket, a
  // distance that is not a finite number, a malformed degrees-minutes-seconds angle, an unknown suffix and a bearing outside 0 to 90 degrees or without east or west.
  for (const sq29data::PolarCase& c : sq29data::kPolar) {
    c2::DrawingUnits u;
    u.aunits = c.aunits;
    u.angbase = c.angbase;
    u.angdir = c.angdir;
    c2::P2 out{-777, -777};
    const bool ok = dino8::kernel::cad2d::sq16::ParsePolarEntry(c.text, {c.lx, c.ly}, u, out);
    bool same = ok == c.ok;
    std::string why = ok ? "accepted, expected refusal" : "refused, expected a point";
    if (same && c.ok) {
      same = Near(out.x, c.ex, 1e-12) && Near(out.y, c.ey, 1e-12);
      why = "point (" + Num(out.x) + ", " + Num(out.y) + ") instead of (" + Num(c.ex) + ", " + Num(c.ey) + ")";
    } else if (same) {
      same = out.x == -777 && out.y == -777;
      why = "the output point was changed by a refusal";
    }
    Report("polar entry", c.label, same, why);
  }
}

// D8-AUTOCAD-SPLIT-0036 (narrowed): rotation of points about a 3-D axis through a point, with a reference angle.
D8_EXTRA_TEST(Sq29CadnextRotateAboutAxisThroughPointWithReferenceAngle) {
  // clause: D8-AUTOCAD-SPLIT-0036 1
  // A point turned by an angle about the X, Y or Z axis through any point, or about any axis through a point given by a unit direction (two points, the view direction,
  // the last axis), follows the right-hand rule: it lands where the unit-quaternion rotation puts it; points on the axis stay, a full turn comes back, a reversed axis
  // turns the other way, negative angles and angles beyond a turn work.
  // clause: D8-AUTOCAD-SPLIT-0036 2
  // With a reference angle the turn is the new angle less the reference angle, and the objects are turned by that.
  for (const sq29data::Rot3Case& c : sq29data::kRot3) {
    const double turn = c2::sq11::ReferenceRotation(c.ref, c.now);
    const c2::V3 got = c2::RotateAbout({c.p[0], c.p[1], c.p[2]}, {c.pt[0], c.pt[1], c.pt[2]}, {c.axis[0], c.axis[1], c.axis[2]}, turn);
    const bool ok = Near(turn, c.turn, 1e-12) && Near(got.x, c.want[0], 1e-12) && Near(got.y, c.want[1], 1e-12) && Near(got.z, c.want[2], 1e-12);
    Report("rotate about an axis", c.label, ok, "(" + Num(got.x) + ", " + Num(got.y) + ", " + Num(got.z) + ") for a turn of " + Num(turn) + " instead of (" + Num(c.want[0]) + ", " +
                                                    Num(c.want[1]) + ", " + Num(c.want[2]) + ") for " + Num(c.turn));
  }
}

// D8-AUTOCAD-SPLIT-0034 (narrowed): the properties option of the legacy change command for linetype, scale, lineweight, thickness, transparency, material and annotative.
D8_EXTRA_TEST(Sq29CadnextChangePropertiesLinetypeLineweightThicknessTransparencyMaterial) {
  c2::ChangeContext ctx;
  ctx.layers = {"0", "WALLS"};
  ctx.linetypes = std::set<std::string>(sq29data::kLinetypes.begin(), sq29data::kLinetypes.end());
  ctx.materials = std::set<std::string>(sq29data::kMaterials.begin(), sq29data::kMaterials.end());
  // clause: D8-AUTOCAD-SPLIT-0034 1
  // Linetype: a name that is loaded (any case, always BYLAYER, BYBLOCK and CONTINUOUS) is stored with the spelling of the loaded linetype; any other name is refused.
  // clause: D8-AUTOCAD-SPLIT-0034 2
  // Linetype scale: a positive finite number; zero, negative, not finite or not a number is refused.
  // clause: D8-AUTOCAD-SPLIT-0034 3
  // Lineweight: BYLAYER, BYBLOCK, DEFAULT or one of the 24 standard widths 0 to 2.11 millimetres, stored in hundredths of a millimetre; other widths, negatives and text are refused.
  // clause: D8-AUTOCAD-SPLIT-0034 4
  // Thickness: any finite number, negative and zero included; text and non-finite values are refused.
  // clause: D8-AUTOCAD-SPLIT-0034 5
  // Transparency: BYLAYER, BYBLOCK or a whole percentage from 0 to 90 inclusive; 91, negatives, fractions and text are refused.
  // clause: D8-AUTOCAD-SPLIT-0034 6
  // Material: a loaded material in any case, stored with the loaded spelling; annotative: yes, y, no or n in any case; an unknown property, an empty property name and a
  // refused value change nothing.
  for (const sq29data::ChpCase& c : sq29data::kChp) {
    c2::ChObj o;
    o.color = 7;
    o.elevation = 1.5;
    o.layer = "WALLS";
    o.linetype = "CONTINUOUS";
    o.material = "Global";
    o.ltscale = 2.5;
    o.thickness = 0.75;
    o.lineweight = c.start_lw;
    o.transparency = 30;
    o.annotative = c.start_annot;
    const bool ok = c2::ChangeProperty(o, c.which, c.value, ctx);
    const bool same = ok == c.ok && o.linetype == c.linetype && o.material == c.material && o.ltscale == c.ltscale && o.thickness == c.thickness && o.lineweight == c.lw &&
                      o.transparency == c.transp && o.annotative == c.annot && o.color == 7 && o.elevation == 1.5 && o.layer == "WALLS";
    Report("change property", c.label, same, "accepted " + std::string(ok ? "yes" : "no") + ", linetype " + o.linetype + ", lineweight " + std::to_string(o.lineweight) + ", transparency " +
                                                std::to_string(o.transparency) + ", scale " + Num(o.ltscale) + ", thickness " + Num(o.thickness));
  }
}

// D8-AUTOCAD-SPLIT-0007 (narrowed): the axes and the start and end points of ellipses and of elliptical arcs.
D8_EXTRA_TEST(Sq29CadnextEllipseSemiAxesAndEllipticalArcsOfScaledBlocks) {
  // clause: D8-AUTOCAD-SPLIT-0007 1
  // The semi-axes of an ellipse given by its centre and the images of the unit vectors: the major and minor lengths and the direction of the major axis in 0 to 180
  // degrees, for ellipses turned to any direction, started at any phase, drawn in either sense, flat or very elongated.
  for (const sq29data::EllCase& c : sq29data::kEll) {
    c2::Ent e;
    e.kind = c2::EntKind::Ellipse;
    e.c = {c.c[0], c.c[1]};
    e.ex = {c.ex[0], c.ex[1]};
    e.ey = {c.ey[0], c.ey[1]};
    const c2::EllipseAxes ax = c2::EllipseSemiAxes(e);
    const bool ok = Near(ax.major, c.major, 1e-12) && Near(ax.minor, c.minor, 1e-9) && MajorDirectionOk(ax.major_dir_deg, c.dir);
    Report("ellipse axes", c.label, ok, "major " + Num(ax.major) + ", minor " + Num(ax.minor) + ", direction " + Num(ax.major_dir_deg));
  }
  // clause: D8-AUTOCAD-SPLIT-0007 2
  // An arc or circle in a block with unequal scales becomes an elliptical arc over the same sweep: its start and end points are the images of the original start and
  // end points under the scale, turn and move of the insertion (also when mirrored), a circle gives a full turn, an arc of equal start and end angle a full turn, and its
  // semi-axes are the singular values of the map times the radius.
  for (const sq29data::ExpCase& c : sq29data::kExp) {
    c2::BlockRef br;
    br.insert = {c.ix, c.iy};
    br.sx = c.sx;
    br.sy = c.sy;
    br.rot_deg = c.rot;
    c2::Ent e;
    e.kind = c.circle ? c2::EntKind::Circle : c2::EntKind::Arc;
    e.c = {c.cx, c.cy};
    e.r = c.r;
    e.a0 = c.a0;
    e.a1 = c.a1;
    br.content = {e};
    const std::vector<c2::Ent> out = c2::ExplodeBlock(br);
    bool ok = out.size() == 1 && out[0].kind == c2::EntKind::Ellipse;
    std::string why = "not a single ellipse";
    if (ok) {
      const c2::Ent& x = out[0];
      auto at = [&](double t) { return c2::P2{x.c.x + std::cos(t) * x.ex.x + std::sin(t) * x.ey.x, x.c.y + std::cos(t) * x.ex.y + std::sin(t) * x.ey.y}; };
      const c2::P2 s0 = at(x.t0), s1 = at(x.t1);
      const c2::EllipseAxes ax = c2::EllipseSemiAxes(x);
      ok = Near(x.c.x, c.centre[0], 1e-12) && Near(x.c.y, c.centre[1], 1e-12) && Near(s0.x, c.start[0], 1e-12) && Near(s0.y, c.start[1], 1e-12) &&
           Near(s1.x, c.end[0], 1e-12) && Near(s1.y, c.end[1], 1e-12) && Near(x.t1 - x.t0, c.sweep, 1e-12) && Near(ax.major, c.major, 1e-11) && Near(ax.minor, c.minor, 1e-11) &&
           (c.dir < 0 || MajorDirectionOk(ax.major_dir_deg, c.dir));
      why = "start (" + Num(s0.x) + ", " + Num(s0.y) + "), end (" + Num(s1.x) + ", " + Num(s1.y) + "), sweep " + Num(x.t1 - x.t0) + ", axes " + Num(ax.major) + " and " + Num(ax.minor);
    }
    Report("elliptical arc of a scaled block", c.label, ok, why);
  }
  // clause: D8-AUTOCAD-SPLIT-0007 3
  // With equal scales (equal in size to within 1e-12, mirrored or not) an arc stays an arc and a circle a circle: no ellipse is made. The centre is the image of the
  // centre, the radius the radius times the scale size, and the start and end angles of an arc are those of the images of its end points about the new centre, the
  // old end point starting the new arc when the scales are mirrored; angles are compared as directions to 1e-9 degrees and lie in 0 up to (not including) 360 degrees; every content of the
  // block is exploded.
  for (const sq29data::EqCase& c : sq29data::kEqual) {
    c2::BlockRef br;
    br.insert = {c.ix, c.iy};
    br.sx = c.sx;
    br.sy = c.sy;
    br.rot_deg = c.rot;
    c2::Ent e;
    e.kind = c.circle ? c2::EntKind::Circle : c2::EntKind::Arc;
    e.c = {c.cx, c.cy};
    e.r = c.r;
    e.a0 = c.a0;
    e.a1 = c.a1;
    br.content = {e, e};  // two copies: every one of the contents is exploded
    const std::vector<c2::Ent> out = c2::ExplodeBlock(br);
    bool ok = out.size() == 2 && out[0].kind == e.kind && out[1].kind == e.kind;
    std::string why = "an ellipse, a different object or the wrong number of objects was made";
    for (std::size_t k = 0; ok && k < out.size(); ++k) {
      const c2::Ent& x = out[k];
      ok = Near(x.c.x, c.centre[0], 1e-9) && Near(x.c.y, c.centre[1], 1e-9) && Near(x.r, c.radius, 1e-9);
      if (ok && !c.circle) ok = SameDirection(x.a0, c.n0, 1e-9) && SameDirection(x.a1, c.n1, 1e-9) && x.a0 >= 0.0 && x.a0 < 360.0 && x.a1 >= 0.0 && x.a1 < 360.0;
      why = "centre (" + Num(x.c.x) + ", " + Num(x.c.y) + "), radius " + Num(x.r) + ", angles " + Num(x.a0) + " and " + Num(x.a1) + " instead of centre (" + Num(c.centre[0]) + ", " +
            Num(c.centre[1]) + "), radius " + Num(c.radius) + ", angles " + Num(c.n0) + " and " + Num(c.n1);
    }
    Report("equal scales keep the kind", c.label, ok, why);
  }
}

// D8-REVIT-SPLIT-0016 (narrowed): the risers of a stair repeated on several levels follow the level heights when they change.
D8_EXTRA_TEST(Sq29CadnextRepeatedStairRisersFollowTheLevelHeights) {
  // clause: D8-REVIT-SPLIT-0016 1
  // Every repeated level keeps the base riser count while its riser lies within the allowed range (both limits included, with a rounding slack of 1e-12), and is
  // recomputed otherwise to the smallest count whose riser does not exceed the largest riser (a quotient less than 1e-9 above a whole count rounds down).
  // clause: D8-REVIT-SPLIT-0016 2
  // The risers of every level divide its height equally, so they add up to the level height, and each level is decided on its own: evaluating the list again with a
  // changed height of one level changes the entry of that level only.
  for (const sq29data::StairCase& c : sq29data::kStair) {
    const std::vector<std::pair<int, double>> got = b4::MultistoryRisers(c.heights, c.base, c.lo, c.hi);
    bool ok = got.size() == c.out.size();
    std::string why = "count " + std::to_string(got.size()) + " instead of " + std::to_string(c.out.size());
    for (std::size_t i = 0; ok && i < got.size(); ++i) {
      const bool level_ok = got[i].first == c.out[i].n && Near(got[i].second, c.out[i].riser, 1e-12) && Near(got[i].first * got[i].second, c.heights[i], 1e-12);
      if (!level_ok) {
        ok = false;
        why = "level " + std::to_string(i) + " height " + Num(c.heights[i]) + " gives " + std::to_string(got[i].first) + " risers of " + Num(got[i].second) + " instead of " +
              std::to_string(c.out[i].n) + " of " + Num(c.out[i].riser);
      }
    }
    Report("stair risers", c.label, ok, why);
  }
}

// D8-REVIT-SPLIT-0023 (narrowed): numbering rooms in sequences, per partition and again after edits.
D8_EXTRA_TEST(Sq29CadnextRoomNumbersSkipHandTypedAndFormatWide) {
  // clause: D8-REVIT-SPLIT-0023 1
  // A sequence starts at its start value and advances by its step (a step of zero or below advances by one): prefix, zero-padded number of at least the digit count
  // (never truncated, no padding for zero digits) and suffix; asking again with the same rule and the same set gives the same sequence, which is what renumbering after
  // an edit relies on.
  // clause: D8-REVIT-SPLIT-0023 2
  // Numbers already in use (typed by hand, compared as whole texts with prefix and suffix) are skipped without being counted among the rooms, and a number of another
  // spelling is not a clash; every partition starts from its own start value, so two partitions with the same set give separate sequences.
  for (const sq29data::NumCase& c : sq29data::kNumbering) {
    b4::NumberingRule r;
    r.prefix = c.prefix;
    r.suffix = c.suffix;
    r.start = c.start;
    r.step = c.step;
    r.digits = c.digits;
    const std::set<std::string> in_use(c.in_use.begin(), c.in_use.end());
    const std::vector<std::string> got = b4::NumberRooms(static_cast<std::size_t>(c.count), r, in_use);
    const std::vector<std::string> again = b4::NumberRooms(static_cast<std::size_t>(c.count), r, in_use);
    std::string why = "got";
    for (const std::string& g : got) why += " " + g;
    Report("room numbers", c.label, got == c.want && again == c.want, why);
  }
  // clause: D8-REVIT-SPLIT-0023 1
  for (const sq29data::FmtCase& c : sq29data::kFormats) {
    b4::NumberingRule r;
    r.prefix = c.prefix;
    r.suffix = c.suffix;
    r.digits = c.digits;
    const std::string got = b4::FormatNumber(r, c.n);
    Report("room number text", std::string(c.want), got == c.want, "got " + got);
  }
}
