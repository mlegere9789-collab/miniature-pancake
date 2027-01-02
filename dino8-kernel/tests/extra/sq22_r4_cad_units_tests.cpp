// SQ22 r4 repair tests for the kernel header cad2d_units_calc.h (rows D8-AUTOCAD-SYSVAR-0006, SYSVAR-0019, DIM-0047, DIM-0066). Every expected value is derived
// on paper in the comment above its test; none is read back from the code under test.
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_units_calc.h"
#include "test_registry.h"

namespace {

namespace c2 = dino8::kernel::cad2d;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
double Rad(double deg) { return deg * c2::kPi / 180.0; }

}  // namespace

// D8-AUTOCAD-SYSVAR-0006. A style that holds only some of the variables: the variables it lacks are read as the imperial template values the row names, DIMSCALE 1
// (a size is then the raw size), DIMLFAC 1 and DIMDEC 4. Hand values: DIMTXT 0.5 at the default scale 1 draws 0.5; 2.0 at factor 1 and 4 places prints 2.0000; a style that
// holds only DIMLFAC 25.4 shows 1.0 as 25.4 at 4 places (25.4000); a style that holds only DIMDEC 2 shows 3.14159 as 3.14 (factor 1); a name that is no variable draws nothing
// (size 0), and a dimension of a style that is not stored has no value for any variable.
D8_EXTRA_TEST(Sq22R4CadDimVarsMissingValuesReadAsTheStatedDefaults) {
  std::map<std::string, c2::DimStyle> styles;
  styles["Bare"] = c2::DimStyle{"Bare", {}};
  c2::SetDimVar(styles["Bare"].vars, "DIMTXT", 0.5);
  styles["Lfac"] = c2::DimStyle{"Lfac", {}};
  c2::SetDimVar(styles["Lfac"].vars, "DIMLFAC", 25.4);
  styles["Dec"] = c2::DimStyle{"Dec", {}};
  c2::SetDimVar(styles["Dec"].vars, "DIMDEC", 2);
  c2::Dimension bare{"Bare", {}}, lfac{"Lfac", {}}, dec{"Dec", {}}, ghost{"Ghost", {}};
  double v = -7;
  d8test::Check(c2::EffectiveDimVar(styles, bare, "DIMTXT", v) && Near(v, 0.5), "a style that holds DIMTXT gives 0.5");
  v = -7;
  d8test::Check(!c2::EffectiveDimVar(styles, bare, "DIMLFAC", v) && !c2::EffectiveDimVar(styles, bare, "DIMDEC", v) && !c2::EffectiveDimVar(styles, bare, "DIMSCALE", v) && Near(v, -7),
                "a style without DIMLFAC, DIMDEC or DIMSCALE has no value for them and leaves the output alone");
  d8test::Check(!c2::EffectiveDimVar(styles, ghost, "DIMTXT", v) && !c2::EffectiveDimVar(styles, ghost, "DIMLFAC", v), "a dimension of a style that is not stored has no value");
  d8test::Check(Near(c2::DimScaledSize(styles, bare, "DIMTXT"), 0.5), "DIMTXT 0.5 with no stored DIMSCALE draws 0.5 (scale 1)");
  d8test::Check(Near(c2::DimScaledSize(styles, bare, "DIMFOO"), 0.0) && Near(c2::DimScaledSize(styles, ghost, "DIMTXT"), 0.0), "a name that is no variable, or a style that is not stored, draws size 0");
  c2::Dimension over{"Bare", {}}, over_ghost{"Ghost", {}};
  over.overrides["DIMTXT"] = 0.9;
  over_ghost.overrides["DIMTXT"] = 0.9;
  v = -7;
  d8test::Check(c2::EffectiveDimVar(styles, over, "DIMTXT", v) && Near(v, 0.9) && c2::EffectiveDimVar(styles, over_ghost, "DIMTXT", v) && Near(v, 0.9) && Near(c2::DimScaledSize(styles, over, "DIMTXT"), 0.9),
                "a dimension that carries its own value reads it, whatever its style holds (0.9 instead of the style's 0.5, and for a style that is not stored)");
  d8test::Check(c2::DimMeasurementText(styles, bare, 2.0) == "2.0000", "no stored DIMLFAC and DIMDEC: factor 1 and 4 places, 2.0 shows 2.0000");
  d8test::Check(c2::DimMeasurementText(styles, lfac, 1.0) == "25.4000", "only DIMLFAC 25.4 stored: 1.0 shows 25.4000 (4 places)");
  d8test::Check(c2::DimMeasurementText(styles, dec, 3.14159) == "3.14", "only DIMDEC 2 stored: 3.14159 shows 3.14 (factor 1)");
}

// D8-AUTOCAD-DIM-0047. DIMOVERRIDE takes the same value rules as the variable table (by hand: DIMASZ range starts at 0 inclusive, so 0 is accepted; DIMTAD, DIMDEC and
// DIMTOFL take whole numbers, so 2.5 and 0.5 are refused; DIMLFAC refuses 0 but takes -0.5), the style template defaults of DIMTOFL are 0 (imperial) and 1 (metric), and a
// dimension whose style does not store DIMSCALE draws raw sizes (scale 1): DIMTXT overridden to 0.5 draws 0.5.
D8_EXTRA_TEST(Sq22R4CadDimOverrideValueRulesAndStyleDefaults) {
  std::map<std::string, c2::DimStyle> styles;
  styles["Plan"] = c2::DimStyle{"Plan", c2::DimDefaults(false)};
  styles["ISO"] = c2::DimStyle{"ISO", c2::DimDefaults(true)};
  styles["Bare"] = c2::DimStyle{"Bare", {}};
  c2::Dimension d{"Plan", {}}, iso{"ISO", {}}, bare{"Bare", {}};
  std::vector<c2::Dimension*> sel{&d};
  double v = -1;
  d8test::Check(c2::EffectiveDimVar(styles, d, "DIMTOFL", v) && Near(v, 0) && c2::EffectiveDimVar(styles, iso, "DIMTOFL", v) && Near(v, 1),
                "the style defaults of DIMTOFL are 0 imperial and 1 metric");
  d8test::Check(c2::DimOverrideSet(sel, "DIMASZ", 0) && c2::EffectiveDimVar(styles, d, "DIMASZ", v) && Near(v, 0), "DIMASZ 0 is accepted (the range starts at 0 inclusive)");
  d8test::Check(!c2::DimOverrideSet(sel, "DIMTAD", 2.5) && !c2::DimOverrideSet(sel, "DIMDEC", 2.5) && !c2::DimOverrideSet(sel, "DIMTOFL", 0.5) && !c2::DimOverrideSet(sel, "DIMTIH", 0.5) &&
                    d.overrides.count("DIMTAD") == 0 && d.overrides.count("DIMDEC") == 0 && d.overrides.count("DIMTOFL") == 0 && d.overrides.count("DIMTIH") == 0,
                "a fractional value for an integer variable is refused and stored nowhere");
  d8test::Check(c2::DimOverrideSet(sel, "DIMTOFL", 1) && c2::EffectiveDimVar(styles, d, "DIMTOFL", v) && Near(v, 1) && c2::EffectiveDimVar(styles, iso, "DIMTOFL", v) && Near(v, 1),
                "DIMTOFL 1 is accepted on the selected dimension");
  d8test::Check(!c2::DimOverrideSet(sel, "DIMLFAC", 0) && d.overrides.count("DIMLFAC") == 0 && c2::DimOverrideSet(sel, "DIMLFAC", -0.5) && c2::EffectiveDimVar(styles, d, "DIMLFAC", v) && Near(v, -0.5),
                "DIMLFAC 0 is refused, -0.5 is accepted");
  d8test::Check(!c2::DimOverrideSet(sel, "DIMTXT", 0) && !c2::DimOverrideSet(sel, "DIMASZ", -0.001) && !c2::DimOverrideSet(sel, "DIMTAD", 5), "values under the range start, or over the end, are refused");
  // The later variables are found by name too: tolerance text scale DIMTFAC (range from 1e-9: 1e-8 accepted, 0 refused), the switch DIMFXLON (0 or 1, whole numbers) and the length DIMFXL (0 accepted, -1 refused).
  d8test::Check(c2::DimOverrideSet(sel, "DIMTFAC", 1e-8) && c2::EffectiveDimVar(styles, d, "DIMTFAC", v) && Near(v, 1e-8, 1e-15) && !c2::DimOverrideSet(sel, "DIMTFAC", 0) && !c2::DimOverrideSet(sel, "DIMTFAC", 2e9) &&
                    c2::DimOverrideSet(sel, "DIMFXLON", 1) && c2::DimOverrideSet(sel, "DIMFXLON", 0) && !c2::DimOverrideSet(sel, "DIMFXLON", 0.5) && !c2::DimOverrideSet(sel, "DIMFXLON", 2) &&
                    c2::DimOverrideSet(sel, "DIMFXL", 0) && c2::DimOverrideSet(sel, "dimfxl", 12.5) && c2::EffectiveDimVar(styles, d, "DIMFXL", v) && Near(v, 12.5) && !c2::DimOverrideSet(sel, "DIMFXL", -1),
                "the later variables DIMTFAC, DIMFXLON and DIMFXL are overridden by name with their own ranges");
  std::vector<c2::Dimension*> only_bare{&bare};
  c2::DimOverrideSet(only_bare, "DIMTXT", 0.5);
  d8test::Check(Near(c2::DimScaledSize(styles, bare, "DIMTXT"), 0.5), "a dimension whose style stores no DIMSCALE draws the overridden DIMTXT 0.5 at scale 1");
}

// D8-AUTOCAD-DIM-0066. Hand-checked cases.
//  * Base on the outermost dimension: positions 13, 5, 7 spaced 4 from the one at 13 (the largest): sorted 5, 7, 13, rank 2, so 13 + (k - 2) 4 gives 5, 9, 13.
//  * Tie in position: two dimensions at 7 and one at 12 spaced 3 from the second selected one: ties keep the order of the selection, so the first at 7 gets 4 and the
//    second stays 7, the one at 12 gets 10.
//  * Concentric angular dimensions about the centre (3, 4) are one family; (3, 4) and (3, -4) are 8 apart and are not; so are (3, 4) and (-3, 4).
//  * Directions 30, 210 and -150 degrees are one line direction; so 0 and 180 are, while 0 and 179.99995 differ by 5e-5 degrees and are not parallel.
//  * Two vertical dimensions (direction 90) with first points (1e6, 5) and (-1e6, 5) share the extension line y = 5 although their x are 2e6 apart.
D8_EXTRA_TEST(Sq22R4CadDimSpaceBaseTiesCentresAndDirections) {
  auto lin = [](double x1, double pos, double dir = 0, double x0 = 0) {
    c2::SpacedDim d;
    d.p0 = {x0, 0};
    d.p1 = {x1, 0};
    d.dir_deg = dir;
    d.pos = pos;
    return d;
  };
  std::vector<c2::SpacedDim> dims = {lin(40, 13), lin(10, 5), lin(25, 7)};
  d8test::Check(c2::DimSpace(dims, 0, 4) && Near(dims[1].pos, 5) && Near(dims[2].pos, 9) && Near(dims[0].pos, 13), "base on the outermost dimension: 5, 9, 13 (not 13, 17, 21)");
  dims = {lin(10, 7), lin(25, 7), lin(40, 12)};
  d8test::Check(c2::DimSpace(dims, 1, 3) && Near(dims[0].pos, 4) && Near(dims[1].pos, 7) && Near(dims[2].pos, 10), "a tie in position keeps the order of the selection: 4, 7, 10");

  auto ang = [](double cx, double cy, double a1, double radius) {
    c2::SpacedDim d;
    d.angular = true;
    d.centre = {cx, cy};
    d.a0 = 0;
    d.a1 = a1;
    d.pos = radius;
    return d;
  };
  std::vector<c2::SpacedDim> arcs = {ang(3, 4, 90, 12), ang(3, 4, 30, 5)};
  d8test::Check(c2::DimSpace(arcs, 1, 3) && Near(arcs[1].pos, 5) && Near(arcs[0].pos, 8), "arcs about (3, 4) are one family: 5 and 8");
  arcs = {ang(3, 4, 90, 12), ang(3, -4, 30, 5)};
  d8test::Check(!c2::DimSpace(arcs, 1, 3) && Near(arcs[0].pos, 12) && Near(arcs[1].pos, 5), "arcs about (3, 4) and (3, -4) are refused");
  arcs = {ang(3, 4, 90, 12), ang(-3, 4, 30, 5)};
  d8test::Check(!c2::DimSpace(arcs, 1, 3) && Near(arcs[0].pos, 12), "arcs about (3, 4) and (-3, 4) are refused");

  dims = {lin(10, 5, 30), lin(20, 9, 210), lin(30, 13, -150)};
  d8test::Check(c2::DimSpace(dims, 0, 2) && Near(dims[0].pos, 5) && Near(dims[1].pos, 7) && Near(dims[2].pos, 9), "directions 30, 210 and -150 degrees are parallel: 5, 7, 9");
  dims = {lin(10, 5, 0), lin(20, 9, 180)};
  d8test::Check(c2::DimSpace(dims, 0, 2) && Near(dims[1].pos, 7), "directions 0 and 180 are parallel");
  dims = {lin(10, 5, 0), lin(20, 9, 179.99995)};
  d8test::Check(!c2::DimSpace(dims, 0, 2) && Near(dims[1].pos, 9), "directions 0 and 179.99995 differ by 5e-5 degrees: not parallel, refused");

  c2::SpacedDim va, vb;
  va.p0 = {1e6, 5};
  va.p1 = {1e6, 15};
  va.dir_deg = 90;
  va.pos = 3;
  vb.p0 = {-1e6, 5};
  vb.p1 = {-1e6, 30};
  vb.dir_deg = 90;
  vb.pos = 6;
  std::vector<c2::SpacedDim> vert = {va, vb};
  d8test::Check(c2::DimSpace(vert, 0, 2) && Near(vert[0].pos, 3) && Near(vert[1].pos, 5), "vertical dimensions that share the line y = 5 far apart in x are spaced: 3 and 5");
}

// D8-AUTOCAD-SYSVAR-0019. Hand values. Engineering at 2 places: 66.125 in = 5 ft 6.125 in, and 6.125 = 49/8 is exact in binary, so 612.5 hundredths round half up to
// 613: 5'-6.13". Decimal degrees at 2 places: 359.9999 is 360.00 when shown, a full turn, which is 0.00. Surveyor's units at precision 3: 269.5 degrees is in the south-west
// quadrant, a bearing of 270 - 269.5 = 0.5 degree = 30 minutes from south toward west: S 0d30'0" W (S0d30'0"W in input format). A saved text with a line that is no unit
// setting still reads, the settings it names are taken (LUNITS 4) and the others keep their defaults.
D8_EXTRA_TEST(Sq22R4CadUnitFormatsRoundingBearingsAndSavedText) {
  c2::DrawingUnits u;
  c2::SetLunits(u, 3);
  c2::SetLuprec(u, 2);
  d8test::Check(c2::FormatLength(66.125, u) == "5'-6.13\"", "engineering 66.125 in at 2 places is 5'-6.13\"");
  c2::DrawingUnits a;
  c2::SetAuprec(a, 2);
  d8test::Check(c2::FormatAngle(Rad(359.9999), a) == "0.00", "decimal degrees: 359.9999 at 2 places is a full turn, 0.00");
  d8test::Check(c2::FormatAngle(Rad(359.99), a) == "359.99", "decimal degrees: 359.99 stays 359.99");
  c2::DrawingUnits sv;
  c2::SetAunits(sv, 4);
  c2::SetAuprec(sv, 3);
  d8test::Check(c2::FormatAngle(Rad(269.5), sv) == "S 0d30'0\" W", "surveyor: 269.5 degrees is S 0d30'0\" W");
  c2::SetUnitmode(sv, 1);
  d8test::Check(c2::FormatAngle(Rad(269.5), sv) == "S0d30'0\"W", "surveyor input format: S0d30'0\"W");
  c2::DrawingUnits back;
  const bool read = c2::UnitsFromText("LUNITS=4\nFUTURESETTING=3\nAUPREC=2\n", back);
  d8test::Check(read && back.lunits == 4 && back.auprec == 2 && back.luprec == 4 && back.aunits == 0, "a saved text with an unknown line still reads: LUNITS 4, AUPREC 2, the rest default");
  c2::DrawingUnits kept;
  kept.lunits = 5;
  d8test::Check(!c2::UnitsFromText("LUNITS=9\n", kept) && kept.lunits == 5, "an out-of-range value is refused and the target is untouched");
}
