// SQ6 cad squad: drafting settings and spacing rules (kernel header cad2d_units_calc.h). Every expected value below is derived on paper in the comment
// above its test (unit conversions, the DXF lineweight table, the published defaults of the dimension variables, the arithmetic of even spacing) and
// is not read back from the code under test. Each test ends with negative controls: inputs that must be refused or must give a different answer.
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

// D8-AUTOCAD-SYSVAR-0019: "drawing-saved unit settings: LUNITS (1 scientific to 5 fractional, default 2), LUPREC (0 to 8, default 4), AUNITS (0 decimal
// degrees to 4 surveyor, default 0), AUPREC (0 to 8, default 0), ANGBASE (zero angle relative to the UCS), ANGDIR (0 counterclockwise, 1 clockwise) and
// UNITMODE (report or input display format of measured values)."
// Hand-derived expectations. Decimal: 1234.56789 at 4 places is 1234.5679, at 2 places 1234.57. Scientific: 1234.5678 = 1.2345678 E+03, so 2 places
// give 1.23E+03 and 4 places 1.2346E+03. Engineering (inches, feet + decimal inches): 66.5 in = 5 ft 6.5 in; 11.999 in at 2 places rounds to 12.00 in, which
// carries into 1 ft 0.00 in; -18 in = -1 ft 6 in. Architectural at 3 (denominator 8): 15.5 in = 1 ft 3 1/2 in; 15.3 in = 122.4/8 -> 122/8 = 15 2/8 = 15 1/4
// in (1 ft 3 1/4 in); 24 in = 2 ft 0 in; 0 = 0 ft 0 in; 11.99 in = 95.92/8 -> 96/8 = 12 in, so 1 ft 0 in; at precision 0, 15.6 in -> 16 in = 1 ft 4 in.
// Fractional at 4 (denominator 16): 2.75 = 44/16 = 2 12/16 = 2 3/4; 3.0 = 3; 0.5 = 1/2; at precision 0, 2.75 -> 3. Input format joins the parts
// with hyphens and drops the spaces: 1'3-1/2" and 2-3/4. Angles: 45.5 deg at 2 places is 45.50; with the zero angle at 90 deg, 135 deg is 45 deg
// from it; clockwise positive turns 30 deg into 330 deg; both together turn 0 deg into 90 deg and 90 deg into 0 deg. 45 deg 30' 15" = 45 + 30/60 +
// 15/3600 degrees: precision 0 rounds to 46d, precisions 1 and 2 print minutes (45d30'), 3 and 4 seconds (45d30'15"), 5 one decimal of seconds (45d30'15.0"), 6 two; 359.9999 deg rounds to a full turn, which
// is 0d. Rounding carries: 45d30'45" is 2730.75 minutes, shown as 45d31' at precisions 1 and 2; 45d59'45" is 2759.75 minutes = 46d0'; 45d59'59.6" is 165599.6 seconds, shown as 46d0'0" at
// precision 4. Grads: 90 deg = 100 g. Radians: 180 deg = 3.14 at 2 places. Surveyor: 45 deg is N 45d E, 135 deg is N 45d W (from north toward west), 225 deg is
// S 45d W, 315 deg is S 45d E; 30 deg is N 60d E; 30d30'15" is N 59d29'45" E (90 - 30d30'15"); the four axis directions are E, N, W and S.
D8_EXTRA_TEST(Sq6CadUnitSettingsAndFormats) {
  c2::DrawingUnits u;
  d8test::Check(u.lunits == 2 && u.luprec == 4 && u.aunits == 0 && u.auprec == 0 && u.angbase == 0 && u.angdir == 0 && u.unitmode == 0,
                "units: defaults LUNITS 2, LUPREC 4, AUNITS 0, AUPREC 0, ANGBASE 0, ANGDIR 0, UNITMODE 0");
  // Ranges: refused values leave the setting unchanged (negative controls).
  d8test::Check(!c2::SetLunits(u, 0) && !c2::SetLunits(u, 6) && !c2::SetLuprec(u, -1) && !c2::SetLuprec(u, 9) && !c2::SetAunits(u, -1) &&
                    !c2::SetAunits(u, 5) && !c2::SetAuprec(u, 9) && !c2::SetAngdir(u, 2) && !c2::SetUnitmode(u, 2) && u.lunits == 2 && u.luprec == 4,
                "units: LUNITS outside 1..5, LUPREC and AUPREC outside 0..8, AUNITS outside 0..4, ANGDIR and UNITMODE other than 0/1 are refused");
  d8test::Check(c2::SetLunits(u, 1) && c2::SetLunits(u, 5) && c2::SetLuprec(u, 0) && c2::SetLuprec(u, 8) && c2::SetAunits(u, 0) && c2::SetAunits(u, 4) &&
                    c2::SetAuprec(u, 8) && c2::SetAngdir(u, 1) && c2::SetUnitmode(u, 1),
                "units: the end values of every range are accepted");
  u = c2::DrawingUnits();

  d8test::Check(c2::FormatLength(1234.56789, u) == "1234.5679", "units: decimal at 4 places 1234.5679");
  c2::SetLuprec(u, 2);
  d8test::Check(c2::FormatLength(1234.56789, u) == "1234.57" && c2::FormatLength(-0.001, u) == "0.00", "units: decimal at 2 places 1234.57; a value that rounds to zero has no sign");
  c2::SetLunits(u, 1);
  d8test::Check(c2::FormatLength(1234.5678, u) == "1.23E+03", "units: scientific at 2 places 1.23E+03");
  c2::SetLuprec(u, 4);
  d8test::Check(c2::FormatLength(1234.5678, u) == "1.2346E+03", "units: scientific at 4 places 1.2346E+03");
  c2::SetLunits(u, 3);
  c2::SetLuprec(u, 2);
  d8test::Check(c2::FormatLength(66.5, u) == "5'-6.50\"" && c2::FormatLength(11.999, u) == "1'-0.00\"" && c2::FormatLength(-18, u) == "-1'-6.00\"" &&
                    c2::FormatLength(0.5, u) == "0'-0.50\"",
                "units: engineering 5'-6.50\", the carry 11.999 -> 1'-0.00\", -1'-6.00\"");
  c2::SetLunits(u, 4);
  c2::SetLuprec(u, 3);
  d8test::Check(c2::FormatLength(15.5, u) == "1'-3 1/2\"" && c2::FormatLength(15.3, u) == "1'-3 1/4\"" && c2::FormatLength(24, u) == "2'-0\"" &&
                    c2::FormatLength(0, u) == "0'-0\"" && c2::FormatLength(11.99, u) == "1'-0\"",
                "units: architectural at 1/8: 1'-3 1/2\", 15.3 -> 1'-3 1/4\", 2'-0\", 0'-0\", the carry 11.99 -> 1'-0\"");
  c2::SetLuprec(u, 0);
  d8test::Check(c2::FormatLength(15.6, u) == "1'-4\"", "units: architectural at precision 0 rounds to whole inches (1'-4\")");
  c2::SetLuprec(u, 3);
  c2::SetUnitmode(u, 1);
  d8test::Check(c2::FormatLength(15.5, u) == "1'3-1/2\"", "units: UNITMODE 1 prints the input format 1'3-1/2\"");
  c2::SetUnitmode(u, 0);
  c2::SetLunits(u, 5);
  c2::SetLuprec(u, 4);
  d8test::Check(c2::FormatLength(2.75, u) == "2 3/4" && c2::FormatLength(3.0, u) == "3" && c2::FormatLength(0.5, u) == "1/2" && c2::FormatLength(-2.75, u) == "-2 3/4",
                "units: fractional at 1/16: 2 3/4, 3, 1/2, -2 3/4");
  c2::SetLuprec(u, 0);
  d8test::Check(c2::FormatLength(2.75, u) == "3", "units: fractional at precision 0 rounds 2.75 to 3");
  c2::SetLuprec(u, 4);
  c2::SetUnitmode(u, 1);
  d8test::Check(c2::FormatLength(2.75, u) == "2-3/4", "units: fractional input format 2-3/4");

  c2::DrawingUnits a;
  c2::SetAuprec(a, 2);
  d8test::Check(c2::FormatAngle(Rad(45.5), a) == "45.50", "angles: 45.5 degrees at 2 places is 45.50");
  c2::SetAngbase(a, Rad(90));
  d8test::Check(c2::FormatAngle(Rad(135), a) == "45.00" && c2::FormatAngle(Rad(45), a) == "315.00", "angles: with the zero angle at 90 degrees, 135 shows 45.00 and 45 shows 315.00");
  c2::SetAngbase(a, 0);
  c2::SetAngdir(a, 1);
  d8test::Check(c2::FormatAngle(Rad(30), a) == "330.00", "angles: clockwise positive shows 30 degrees as 330.00");
  c2::SetAngbase(a, Rad(90));
  d8test::Check(c2::FormatAngle(0, a) == "90.00" && c2::FormatAngle(Rad(90), a) == "0.00", "angles: base 90 and clockwise together: 0 shows 90.00, 90 shows 0.00");
  c2::DrawingUnits d;
  c2::SetAunits(d, 1);
  const double dms = Rad(45 + 30.0 / 60 + 15.0 / 3600);
  auto at = [&](int prec) { c2::SetAuprec(d, prec); return c2::FormatAngle(dms, d); };
  d8test::Check(at(0) == "46d" && at(1) == "45d30'" && at(2) == "45d30'" && at(3) == "45d30'15\"" && at(4) == "45d30'15\"" && at(5) == "45d30'15.0\"" && at(6) == "45d30'15.00\"", "angles: 45d30'15\" at precision 0 to 6 (46d, minutes, minutes, seconds, seconds, 0.1 s, 0.01 s)");
  auto deg_at = [&](int prec, double deg) { c2::SetAuprec(d, prec); return c2::FormatAngle(Rad(deg), d); };
  d8test::Check(deg_at(2, 45 + 30.0 / 60 + 45.0 / 3600) == "45d31'" && deg_at(1, 45 + 30.0 / 60 + 45.0 / 3600) == "45d31'" && deg_at(2, 45 + 59.0 / 60 + 45.0 / 3600) == "46d0'" && deg_at(4, 45 + 59.0 / 60 + 59.6 / 3600) == "46d0'0\"",
                "angles: minutes and seconds round to the nearest and carry into the next unit (45d31', 46d0', 46d0'0\")");
  c2::SetAuprec(d, 0);
  d8test::Check(c2::FormatAngle(Rad(359.9999), d) == "0d", "angles: 359.9999 degrees rounds to a full turn and shows 0d");
  c2::DrawingUnits g;
  c2::SetAunits(g, 2);
  c2::SetAuprec(g, 1);
  c2::DrawingUnits r;
  c2::SetAunits(r, 3);
  c2::SetAuprec(r, 2);
  d8test::Check(c2::FormatAngle(Rad(90), g) == "100.0g" && c2::FormatAngle(Rad(180), r) == "3.14r", "angles: 90 degrees is 100.0g, 180 degrees is 3.14r");
  c2::DrawingUnits sv;
  c2::SetAunits(sv, 4);
  d8test::Check(c2::FormatAngle(Rad(45), sv) == "N 45d E" && c2::FormatAngle(Rad(135), sv) == "N 45d W" && c2::FormatAngle(Rad(225), sv) == "S 45d W" &&
                    c2::FormatAngle(Rad(315), sv) == "S 45d E" && c2::FormatAngle(Rad(30), sv) == "N 60d E",
                "angles: surveyor bearings N 45d E, N 45d W, S 45d W, S 45d E, N 60d E");
  d8test::Check(c2::FormatAngle(0, sv) == "E" && c2::FormatAngle(Rad(90), sv) == "N" && c2::FormatAngle(Rad(180), sv) == "W" && c2::FormatAngle(Rad(270), sv) == "S",
                "angles: surveyor axis directions E, N, W, S");
  c2::SetAuprec(sv, 4);
  const double d30 = Rad(30 + 30.0 / 60 + 15.0 / 3600);
  d8test::Check(c2::FormatAngle(d30, sv) == "N 59d29'45\" E", "angles: surveyor 30d30'15\" is N 59d29'45\" E");
  c2::SetUnitmode(sv, 1);
  d8test::Check(c2::FormatAngle(d30, sv) == "N59d29'45\"E", "angles: surveyor UNITMODE 1 prints the input format N59d29'45\"E");

  // Saved with the drawing: the text round trip keeps every value; a bad value refuses the whole text and leaves the target alone.
  c2::DrawingUnits s;
  c2::SetLunits(s, 4);
  c2::SetLuprec(s, 6);
  c2::SetAunits(s, 1);
  c2::SetAuprec(s, 5);
  c2::SetAngbase(s, Rad(30));
  c2::SetAngdir(s, 1);
  c2::SetUnitmode(s, 1);
  c2::DrawingUnits back;
  const bool rt = c2::UnitsFromText(c2::UnitsToText(s), back);
  d8test::Check(rt && back.lunits == 4 && back.luprec == 6 && back.aunits == 1 && back.auprec == 5 && Near(back.angbase, Rad(30), 1e-15) && back.angdir == 1 && back.unitmode == 1,
                "units: the settings survive the drawing text round trip");
  c2::DrawingUnits keep;
  c2::SetLunits(keep, 5);
  d8test::Check(!c2::UnitsFromText("LUNITS=9\nLUPREC=3\n", keep) && keep.lunits == 5 && !c2::UnitsFromText("ANGDIR=3\n", keep),
                "units: saved text with an out-of-range value is refused and the target is unchanged");
}

// D8-AUTOCAD-LAYER-0022: "Assign lineweights from 0 to 2.11 mm to layers and objects, with a default value (LWDEFAULT), an on/off display toggle (LWDISPLAY),
// mm or inch units (LWUNITS), and different screen versus plotted rendering."
// The standard weights are the DXF reference list (group code 370), in hundredths of a millimetre: 0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40, 50, 53, 60, 70, 80,
// 90, 100, 106, 120, 140, 158, 200, 211. A request snaps to the nearest one: 22 -> 20 (distance 2 against 3), 23 -> 25, 4 -> 5, 160 -> 158; above 211 or
// negative is refused. Inches are mm / 25.4 to 3 places: 0.25 mm = 0.00984 -> 0.010", 2.11 mm = 0.08307 -> 0.083", 0.50 mm = 0.019685 -> 0.020",
// 0.13 mm = 0.005118 -> 0.005". The screen shows one pixel when LWDISPLAY is off; on, the true width at 96 dpi: 0.5 mm = 1.890 px -> 2, 2.11 mm = 7.972 -> 8,
// 1.00 mm = 3.78 -> 4, 0.05 mm = 0.19 px -> at least 1. The plot is exactly the assigned width.
D8_EXTRA_TEST(Sq6CadLineweights) {
  const int dxf[] = {0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40, 50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211};
  const auto& tab = c2::StandardLineweights();
  bool same = tab.size() == sizeof(dxf) / sizeof(dxf[0]);
  for (size_t i = 0; same && i < tab.size(); ++i) same = tab[i] == dxf[i];
  d8test::Check(same && c2::IsStandardLineweight(211) && c2::IsStandardLineweight(0) && !c2::IsStandardLineweight(212) && !c2::IsStandardLineweight(22),
                "lineweight: the table is the 24 standard weights from 0 to 2.11 mm");
  d8test::Check(c2::NearestStandardLineweight(22) == 20 && c2::NearestStandardLineweight(23) == 25 && c2::NearestStandardLineweight(4) == 5 &&
                    c2::NearestStandardLineweight(160) == 158 && c2::NearestStandardLineweight(50) == 50 && c2::NearestStandardLineweight(0) == 0 &&
                    c2::NearestStandardLineweight(211) == 211,
                "lineweight: requests snap to the nearest standard weight");
  d8test::Check(c2::NearestStandardLineweight(212) == -100 && c2::NearestStandardLineweight(-1) == -100, "lineweight: weights above 2.11 mm and negative weights are refused");

  c2::LineweightSettings s;
  d8test::Check(s.lwdefault == 25 && !s.lwdisplay && s.lwunits == 1, "lineweight: defaults LWDEFAULT 0.25 mm, LWDISPLAY off, LWUNITS millimetres");
  d8test::Check(c2::SetLwdefault(s, 30) && s.lwdefault == 30 && !c2::SetLwdefault(s, 22) && s.lwdefault == 30 && !c2::SetLwunits(s, 2) && c2::SetLwunits(s, 0) && s.lwunits == 0,
                "lineweight: LWDEFAULT takes standard weights only; LWUNITS is 0 or 1");
  c2::SetLwdefault(s, 25);
  c2::SetLwunits(s, 1);
  // Resolution: an object's own weight, BYLAYER -> the layer, BYBLOCK -> the insert, DEFAULT -> LWDEFAULT; a layer or insert without a weight falls back to LWDEFAULT.
  d8test::Check(c2::ResolveLineweight(50, 35, 70, s) == 50 && c2::ResolveLineweight(c2::kLwByLayer, 35, 70, s) == 35 && c2::ResolveLineweight(c2::kLwByBlock, 35, 70, s) == 70 &&
                    c2::ResolveLineweight(c2::kLwDefault, 35, 70, s) == 25,
                "lineweight: own weight, by layer, by block and default resolve to 50, 35, 70, 25");
  d8test::Check(c2::ResolveLineweight(c2::kLwByLayer, c2::kLwDefault, 70, s) == 25 && c2::ResolveLineweight(c2::kLwByBlock, 35, c2::kLwByLayer, s) == 25,
                "lineweight: a layer or insert without a weight falls back to LWDEFAULT");
  c2::SetLwdefault(s, 40);
  d8test::Check(c2::ResolveLineweight(c2::kLwDefault, 35, 70, s) == 40, "lineweight: changing LWDEFAULT changes the default objects");
  // Units.
  d8test::Check(c2::FormatLineweight(25, 1) == "0.25 mm" && c2::FormatLineweight(211, 1) == "2.11 mm" && c2::FormatLineweight(25, 0) == "0.010\"" &&
                    c2::FormatLineweight(211, 0) == "0.083\"" && c2::FormatLineweight(50, 0) == "0.020\"" && c2::FormatLineweight(13, 0) == "0.005\"",
                "lineweight: millimetre and inch display of 0.25, 2.11, 0.50 and 0.13 mm");
  // Screen versus plot.
  d8test::Check(c2::ScreenLineweightPixels(50, false, 96) == 1 && c2::ScreenLineweightPixels(211, false, 96) == 1, "lineweight: with LWDISPLAY off every weight shows one pixel wide");
  d8test::Check(c2::ScreenLineweightPixels(50, true, 96) == 2 && c2::ScreenLineweightPixels(211, true, 96) == 8 && c2::ScreenLineweightPixels(100, true, 96) == 4 &&
                    c2::ScreenLineweightPixels(5, true, 96) == 1 && c2::ScreenLineweightPixels(0, true, 96) == 1,
                "lineweight: with LWDISPLAY on 0.50, 2.11 and 1.00 mm show 2, 8 and 4 pixels at 96 dpi, thin weights at least 1");
  d8test::Check(Near(c2::PlottedLineweightMm(50), 0.5) && Near(c2::PlottedLineweightMm(211), 2.11) && Near(c2::PlottedLineweightMm(0), 0.0) && c2::ScreenLineweightPixels(50, true, 192) == 4,
                "lineweight: the plot uses the assigned width exactly while the screen follows the resolution (192 dpi doubles 0.50 mm to 4 pixels)");
  // H7 hardening. Oracles by hand. The DXF codes are -1 for BYLAYER, -2 for BYBLOCK and -3 for DEFAULT. A request exactly between two standard weights takes the lower one (the comment on the function): 16.5 lies
  // between 15 and 18 -> 15, 7 between 5 and 9 -> 5, 45 between 40 and 50 -> 40, 205 between 200 and 211 is nearer 200 (5 against 6) -> 200. Switching LWUNITS to 1 is accepted. A layer or insert
  // weight of 0 (the thinnest line) is a real weight, not "none": BYLAYER with a layer weight of 0 resolves to 0 and BYBLOCK with an insert weight of 0 to 0.
  d8test::Check(c2::kLwByLayer == -1 && c2::kLwByBlock == -2 && c2::kLwDefault == -3 && c2::NearestStandardLineweight(16.5) == 15 && c2::NearestStandardLineweight(7) == 5 && c2::NearestStandardLineweight(45) == 40 && c2::NearestStandardLineweight(205) == 200,
                "lineweight: the codes are -1, -2 and -3; a request exactly between two standard weights takes the lower one");
  c2::LineweightSettings s2;
  d8test::Check(c2::SetLwunits(s2, 1) && s2.lwunits == 1 && c2::SetLwunits(s2, 0) && s2.lwunits == 0 && c2::ResolveLineweight(c2::kLwByLayer, 0, 70, s2) == 0 && c2::ResolveLineweight(c2::kLwByBlock, 35, 0, s2) == 0,
                "lineweight: LWUNITS 1 and 0 are accepted; a layer or insert weight of 0 is a real weight");
}

// D8-AUTOCAD-SYSVAR-0006: "the dimension system variables stored in the drawing and in dimension styles, including DIMSCALE (overall scale, default 1), DIMTXT,
// DIMASZ, DIMEXO and DIMEXE, DIMGAP, DIMDLI, DIMDEC, DIMLFAC, and the DIMTAD, DIMTIH, DIMTOH and DIMTOFL switches, with imperial and metric defaults."
// Published defaults of the imperial and the metric (ISO) template: DIMTXT 0.18 / 2.5, DIMASZ 0.18 / 2.5, DIMEXO 0.0625 / 0.625, DIMEXE 0.18 / 1.25, DIMGAP 0.09 /
// 0.625, DIMDLI 0.38 / 3.75, DIMDEC 4 / 2, DIMLFAC 1, DIMTAD 0 / 1, DIMTIH 1 / 0, DIMTOH 1 / 0, DIMTOFL 0 / 1, DIMSCALE 1. Effects: the arrow of a dimension is
// DIMASZ x DIMSCALE (2.5 x 2 = 5; 0.18 x 3 = 0.54); the measured value is shown as measured x DIMLFAC at DIMDEC places (1.0 x 25.4 at 2 places = 25.40, at 0 places 25).
D8_EXTRA_TEST(Sq6CadDimensionVariables) {
  const c2::DimVars imp = c2::DimDefaults(false), met = c2::DimDefaults(true);
  struct Row { const char* n; double i, m; };
  const Row rows[] = {{"DIMSCALE", 1, 1}, {"DIMTXT", 0.18, 2.5}, {"DIMASZ", 0.18, 2.5}, {"DIMEXO", 0.0625, 0.625}, {"DIMEXE", 0.18, 1.25}, {"DIMGAP", 0.09, 0.625},
                      {"DIMDLI", 0.38, 3.75}, {"DIMDEC", 4, 2}, {"DIMLFAC", 1, 1}, {"DIMTAD", 0, 1}, {"DIMTIH", 1, 0}, {"DIMTOH", 1, 0}, {"DIMTOFL", 0, 1}};
  bool ok = imp.size() == 13 && met.size() == 13;
  for (const Row& r : rows) ok = ok && imp.count(r.n) && met.count(r.n) && Near(imp.at(r.n), r.i) && Near(met.at(r.n), r.m);
  d8test::Check(ok, "dimension variables: all 13 variables carry the imperial and the metric defaults");

  c2::DimVars v = imp;
  d8test::Check(c2::SetDimVar(v, "DIMTXT", 3.5) && Near(v["DIMTXT"], 3.5) && c2::SetDimVar(v, "dimscale", 2) && Near(v["DIMSCALE"], 2), "dimension variables: DIMTXT 3.5 and (lower case) dimscale 2 are accepted");
  const double before = v["DIMDEC"];
  d8test::Check(!c2::SetDimVar(v, "DIMDEC", 9) && !c2::SetDimVar(v, "DIMDEC", -1) && !c2::SetDimVar(v, "DIMDEC", 2.5) && !c2::SetDimVar(v, "DIMTAD", 5) &&
                    !c2::SetDimVar(v, "DIMTIH", 2) && !c2::SetDimVar(v, "DIMSCALE", -1) && !c2::SetDimVar(v, "DIMTXT", 0) && !c2::SetDimVar(v, "DIMLFAC", 0) &&
                    !c2::SetDimVar(v, "DIMFOO", 1) && Near(v["DIMDEC"], before),
                "dimension variables: out-of-range, fractional integer, zero text height, zero DIMLFAC and unknown names are refused");
  // H7 hardening. Oracles by hand from the row's table: every size variable takes a fraction (0.5) and the sizes DIMASZ, DIMEXO, DIMEXE, DIMDLI and DIMSCALE also take 0 (their range starts at 0, inclusive); the limit of 1e9 is
  // inclusive and 2e9 is over it; DIMDEC takes 0 to 8, DIMTAD 0 to 4 and the switches DIMTIH, DIMTOH and DIMTOFL 0 or 1, all inclusive, and take whole numbers only (0.5 is refused for each of them); DIMGAP and DIMLFAC also take
  // negative values (-0.5), DIMLFAC not zero.
  c2::DimVars w = imp;
  bool fractions = true, zeros = true, whole_only = true;
  for (const char* n : {"DIMSCALE", "DIMTXT", "DIMASZ", "DIMEXO", "DIMEXE", "DIMGAP", "DIMDLI", "DIMLFAC"}) fractions = fractions && c2::SetDimVar(w, n, 0.5) && Near(w[n], 0.5);
  for (const char* n : {"DIMSCALE", "DIMASZ", "DIMEXO", "DIMEXE", "DIMDLI", "DIMDEC", "DIMTAD", "DIMTIH", "DIMTOH", "DIMTOFL"}) zeros = zeros && c2::SetDimVar(w, n, 0) && Near(w[n], 0);
  for (const char* n : {"DIMDEC", "DIMTAD", "DIMTIH", "DIMTOH", "DIMTOFL"}) whole_only = whole_only && !c2::SetDimVar(w, n, 0.5);
  bool uppers = true;  // the limit of 1e9 is inclusive and 2e9 is over it for every size variable
  for (const char* n : {"DIMSCALE", "DIMTXT", "DIMASZ", "DIMEXO", "DIMEXE", "DIMGAP", "DIMDLI", "DIMLFAC"}) uppers = uppers && c2::SetDimVar(w, n, 1e9) && !c2::SetDimVar(w, n, 2e9);
  d8test::Check(fractions && zeros && whole_only && c2::SetDimVar(w, "DIMSCALE", 1e9) && !c2::SetDimVar(w, "DIMSCALE", 2e9) && c2::SetDimVar(w, "DIMDEC", 8) && c2::SetDimVar(w, "DIMTAD", 4) && c2::SetDimVar(w, "DIMTIH", 1) && c2::SetDimVar(w, "DIMTOH", 1) && c2::SetDimVar(w, "DIMTOFL", 1) &&
                    c2::SetDimVar(w, "DIMGAP", -0.5) && c2::SetDimVar(w, "DIMLFAC", -0.5) && !c2::SetDimVar(w, "DIMTAD", -1) && !c2::SetDimVar(w, "DIMTOFL", 2) && !c2::SetDimVar(w, "DIMTOH", -1) && !c2::SetDimVar(w, "DIMTOH", 2) && !c2::SetDimVar(w, "DIMTAD", 5) && Near(w["DIMTOFL"], 1) && uppers,
                "dimension variables: fractions, the inclusive ends of every range, whole numbers only for the integer variables, negative DIMGAP and DIMLFAC");

  // Stored in dimension styles: two styles, two dimensions, different effective values.
  std::map<std::string, c2::DimStyle> styles;
  styles["Plan"] = c2::DimStyle{"Plan", c2::DimDefaults(false)};
  styles["ISO-25"] = c2::DimStyle{"ISO-25", c2::DimDefaults(true)};
  c2::SetDimVar(styles["ISO-25"].vars, "DIMSCALE", 2);
  c2::SetDimVar(styles["Plan"].vars, "DIMSCALE", 3);
  c2::Dimension d_plan{"Plan", {}}, d_iso{"ISO-25", {}};
  d8test::Check(Near(c2::DimScaledSize(styles, d_iso, "DIMASZ"), 5.0) && Near(c2::DimScaledSize(styles, d_plan, "DIMASZ"), 0.54) &&
                    Near(c2::DimScaledSize(styles, d_iso, "DIMTXT"), 5.0),
                "dimension variables: the arrow of a dimension is DIMASZ x DIMSCALE (5 in ISO-25 at scale 2, 0.54 in Plan at scale 3)");
  c2::SetDimVar(styles["Plan"].vars, "DIMTXT", 3.5);
  c2::SetDimVar(styles["Plan"].vars, "DIMSCALE", 1);
  d8test::Check(Near(c2::DimScaledSize(styles, d_plan, "DIMTXT"), 3.5) && Near(c2::DimScaledSize(styles, d_iso, "DIMTXT"), 5.0), "dimension variables: DIMTXT 3.5 reaches the next dimension of that style only");
  c2::SetDimVar(styles["Plan"].vars, "DIMLFAC", 25.4);
  c2::SetDimVar(styles["Plan"].vars, "DIMDEC", 2);
  d8test::Check(c2::DimMeasurementText(styles, d_plan, 1.0) == "25.40" && c2::DimMeasurementText(styles, d_iso, 1.0) == "1.00", "dimension variables: DIMLFAC 25.4 at DIMDEC 2 shows 1.0 as 25.40; the other style shows 1.00");
  c2::SetDimVar(styles["Plan"].vars, "DIMDEC", 0);
  d8test::Check(c2::DimMeasurementText(styles, d_plan, 1.0) == "25", "dimension variables: DIMDEC 0 shows 25");
  c2::Dimension orphan{"nope", {}};
  double out = -1;
  d8test::Check(!c2::EffectiveDimVar(styles, orphan, "DIMTXT", out) && !c2::EffectiveDimVar(styles, d_plan, "DIMBAR", out), "dimension variables: a dimension of a missing style or a name outside the table has no value");
}

// D8-AUTOCAD-DIM-0047: "override a named dimension variable on selected dimensions or clear all overrides so the dimensions revert to their dimension style values."
// Plan style DIMTXT 0.18, DIMSCALE 1. Overriding DIMTXT 0.5 on d1 only: d1 reads 0.5, d2 reads 0.18, the style stays 0.18. DIMSCALE 2 on both: the arrow of each
// is 0.18 x 2 = 0.36. Clear on d1: it reads 0.18 again while d2 keeps 2. An unknown name or a refused value (DIMDEC 12) changes nothing.
D8_EXTRA_TEST(Sq6CadDimOverride) {
  std::map<std::string, c2::DimStyle> styles;
  styles["Plan"] = c2::DimStyle{"Plan", c2::DimDefaults(false)};
  c2::Dimension d1{"Plan", {}}, d2{"Plan", {}};
  double v = 0;
  std::vector<c2::Dimension*> only1{&d1}, both{&d1, &d2};
  d8test::Check(c2::DimOverrideSet(only1, "DIMTXT", 0.5) && c2::EffectiveDimVar(styles, d1, "DIMTXT", v) && Near(v, 0.5) && c2::EffectiveDimVar(styles, d2, "DIMTXT", v) && Near(v, 0.18) &&
                    Near(styles["Plan"].vars["DIMTXT"], 0.18),
                "DIMOVERRIDE: DIMTXT 0.5 on one selected dimension; the other dimension and the style keep 0.18");
  d8test::Check(c2::DimOverrideSet(both, "dimscale", 2) && Near(c2::DimScaledSize(styles, d1, "DIMASZ"), 0.36) && Near(c2::DimScaledSize(styles, d2, "DIMASZ"), 0.36) &&
                    Near(c2::DimScaledSize(styles, d1, "DIMTXT"), 1.0) && Near(c2::DimScaledSize(styles, d2, "DIMTXT"), 0.36),
                "DIMOVERRIDE: DIMSCALE 2 on both gives arrows of 0.36; d1 keeps its own text height 0.5 x 2 = 1.0");
  d8test::Check(!c2::DimOverrideSet(both, "DIMFOO", 1) && !c2::DimOverrideSet(both, "DIMDEC", 12) && d1.overrides.size() == 2 && d2.overrides.size() == 1,
                "DIMOVERRIDE: an unknown variable or a refused value changes no dimension");
  c2::DimOverrideClear(only1);
  d8test::Check(c2::EffectiveDimVar(styles, d1, "DIMTXT", v) && Near(v, 0.18) && c2::EffectiveDimVar(styles, d1, "DIMSCALE", v) && Near(v, 1) && d1.overrides.empty() &&
                    c2::EffectiveDimVar(styles, d2, "DIMSCALE", v) && Near(v, 2),
                "DIMOVERRIDE: Clear reverts d1 to its style values (0.18, scale 1) and leaves the unselected d2 overridden");
  styles["Plan"].vars["DIMTXT"] = 0.25;
  d8test::Check(c2::EffectiveDimVar(styles, d1, "DIMTXT", v) && Near(v, 0.25) && c2::EffectiveDimVar(styles, d2, "DIMTXT", v) && Near(v, 0.25),
                "DIMOVERRIDE: a cleared dimension follows later style changes (0.25)");
  c2::DimOverrideClear(both);
  d8test::Check(d2.overrides.empty() && c2::EffectiveDimVar(styles, d2, "DIMSCALE", v) && Near(v, 1), "DIMOVERRIDE: Clear on both leaves no override");
  // H7 hardening. Oracles by hand: a dimension on a style that does not exist, or on a style that does not hold the variable, reads no value unless it carries its own override (the override is read first, so 0.7 comes back
  // for the dimension that has one); a name outside the table reads nothing, with or without an override.
  styles["Bare"] = c2::DimStyle{"Bare", {}};
  c2::Dimension orphan{"Missing", {}}, bare{"Bare", {}};
  std::vector<c2::Dimension*> only_bare{&bare}, only_orphan{&orphan};
  d8test::Check(!c2::EffectiveDimVar(styles, orphan, "DIMTXT", v) && !c2::EffectiveDimVar(styles, bare, "DIMTXT", v) && !c2::EffectiveDimVar(styles, d1, "DIMFOO", v) && c2::DimOverrideSet(only_bare, "DIMTXT", 0.7) && c2::DimOverrideSet(only_orphan, "DIMTXT", 0.7) &&
                    c2::EffectiveDimVar(styles, bare, "DIMTXT", v) && Near(v, 0.7) && c2::EffectiveDimVar(styles, orphan, "DIMTXT", v) && Near(v, 0.7) && !c2::EffectiveDimVar(styles, bare, "DIMFOO", v),
                "DIMOVERRIDE: a dimension of a missing style or of a style without the variable has no value until it is overridden; unknown names never have one");
}

// D8-AUTOCAD-DIM-0066: "DIMSPACE must evenly space or align (spacing 0) selected parallel linear or concentric angular dimensions of the same type that lie on
// each other's extension lines, independent of later DIMDLI changes."
// Three horizontal dimensions measure from the same first point x = 0 (so they lie on one extension line) to x = 10, 25 and 40; their dimension lines sit 5, 7 and
// 13 from the points. Spacing 4 from base A: 5, 9, 13. From base B (stays 7): 3, 7, 11. Spacing 0 aligns all with the base: 13 for base C. Three concentric angular
// dimensions about (0,0) share the ray at 0 degrees (radii 5, 8, 12): spacing 3 from the inner one gives 5, 8, 11. Refused, changing nothing: a vertical dimension
// among horizontal ones, a dimension whose extension lines meet none of the others, a linear with an angular, angular dimensions about different centres, one dimension,
// a negative spacing. The automatic spacing is twice the text height (0.36 for 0.18). A baseline dimension added after a DIMDLI change starts from the stored position.
D8_EXTRA_TEST(Sq6CadDimSpace) {
  auto lin = [](double x1, double pos, double dir = 0) {
    c2::SpacedDim d;
    d.p0 = {0, 0};
    d.p1 = {x1, 0};
    d.dir_deg = dir;
    d.pos = pos;
    return d;
  };
  std::vector<c2::SpacedDim> dims = {lin(40, 13), lin(10, 5), lin(25, 7)};  // shuffled on purpose
  d8test::Check(c2::DimSpace(dims, 1, 4) && Near(dims[1].pos, 5) && Near(dims[2].pos, 9) && Near(dims[0].pos, 13), "DIMSPACE: spacing 4 from the 10-long dimension gives 5, 9, 13 in order of position");
  dims = {lin(40, 13), lin(10, 5), lin(25, 7)};
  d8test::Check(c2::DimSpace(dims, 2, 4) && Near(dims[1].pos, 3) && Near(dims[2].pos, 7) && Near(dims[0].pos, 11), "DIMSPACE: the base dimension stays at 7, the others follow at 3 and 11");
  dims = {lin(40, 13), lin(10, 5), lin(25, 7)};
  d8test::Check(c2::DimSpace(dims, 0, 0) && Near(dims[0].pos, 13) && Near(dims[1].pos, 13) && Near(dims[2].pos, 13), "DIMSPACE: spacing 0 aligns every dimension line with the base (13)");
  // Negative controls.
  dims = {lin(40, 13), lin(10, 5), lin(25, 7, 90)};
  auto snapshot = dims;
  d8test::Check(!c2::DimSpace(dims, 1, 4) && Near(dims[0].pos, snapshot[0].pos) && Near(dims[2].pos, 7), "DIMSPACE: a dimension in another direction refuses the whole call");
  dims = {lin(40, 13), lin(10, 5), lin(25, 7)};
  dims[0].p0 = {3, 0};
  dims[0].p1 = {30, 0};
  d8test::Check(!c2::DimSpace(dims, 1, 4) && Near(dims[0].pos, 13), "DIMSPACE: a dimension whose extension lines meet none of its neighbours' is refused");
  dims = {lin(40, 13)};
  d8test::Check(!c2::DimSpace(dims, 0, 4), "DIMSPACE: one dimension alone is refused");
  dims = {lin(40, 13), lin(10, 5)};
  d8test::Check(!c2::DimSpace(dims, 0, -1) && !c2::DimSpace(dims, 5, 1) && Near(dims[0].pos, 13), "DIMSPACE: a negative spacing or a base outside the selection is refused");

  auto ang = [](double a1, double radius, double cx = 0) {
    c2::SpacedDim d;
    d.angular = true;
    d.centre = {cx, 0};
    d.a0 = 0;
    d.a1 = a1;
    d.pos = radius;
    return d;
  };
  std::vector<c2::SpacedDim> arcs = {ang(90, 12), ang(30, 5), ang(60, 8)};
  d8test::Check(c2::DimSpace(arcs, 1, 3) && Near(arcs[1].pos, 5) && Near(arcs[2].pos, 8) && Near(arcs[0].pos, 11), "DIMSPACE: concentric angular dimensions are spaced 3 apart (5, 8, 11)");
  arcs = {ang(90, 12), ang(30, 5, 4)};
  d8test::Check(!c2::DimSpace(arcs, 1, 3) && Near(arcs[0].pos, 12), "DIMSPACE: angular dimensions about different centres are refused");
  std::vector<c2::SpacedDim> mixed = {lin(10, 5), ang(30, 8)};
  d8test::Check(!c2::DimSpace(mixed, 0, 3), "DIMSPACE: a linear and an angular dimension are not of the same type");

  d8test::Check(Near(c2::DimSpaceAuto(0.18), 0.36), "DIMSPACE: the automatic spacing is twice the text height");
  dims = {lin(40, 13), lin(10, 5), lin(25, 7)};
  c2::DimSpace(dims, 1, 4);
  const double dli_before = 0.38, dli_after = 1.5;
  d8test::Check(Near(dims[1].pos, 5) && Near(dims[2].pos, 9) && Near(dims[0].pos, 13) && Near(c2::NextBaselinePos(dims[0].pos, dli_before), 13.38) && Near(c2::NextBaselinePos(dims[0].pos, dli_after), 14.5),
                "DIMSPACE: the spaced positions are stored values; a later DIMDLI only affects dimensions added afterwards (13.38 then 14.5)");
  // H7 hardening. Oracles by hand. Two dimensions are enough: lin(10,5) and lin(25,7) spaced 4 from the first give 5 and 9; a base index equal to the count is outside the selection. Dimensions measured along 45 degrees share an
  // extension line when a measured point of each lies on the same line square to that direction: (1,1) and (3,-1) are both at x + y = 2, so the two dimensions measured from them are spaced (positions 3 and 8, spacing 2 from the
  // first: 3 and 5); with the second dimension's points at (3,-0.9) and (5,2) (x + y = 2.1 and 7; the first one's are at 2 and 8) they share none and the call is refused. Rays 60 and 60.0000001 differ by 1e-7 degree,
  // far below the tolerance, and are the same ray whichever dimension comes first. Angular dimensions about (0,0) with rays 30 and 60 (radius 5) and 60 and 90
  // (radius 8) share the ray at 60 and are spaced 3 apart (5, 8); the same with a ray written as 420 (60 + 360) or -300 (60 - 360) shares it too; with the second one's rays at 60.001 and 90 they share none (the tolerance is
  // far below 0.001 degree) and are refused.
  dims = {lin(10, 5), lin(25, 7)};
  const std::vector<c2::SpacedDim> three = {lin(10, 5), lin(25, 7), lin(40, 9)};
  std::vector<c2::SpacedDim> three_copy = three;
  d8test::Check(c2::DimSpace(dims, 0, 4) && Near(dims[0].pos, 5) && Near(dims[1].pos, 9) && !c2::DimSpace(three_copy, 3, 1) && Near(three_copy[0].pos, 5) && Near(three_copy[2].pos, 9), "DIMSPACE: two dimensions are enough; a base index equal to the count is refused");
  c2::SpacedDim d45a, d45b;
  d45a.p0 = {1, 1};
  d45a.p1 = {4, 4};
  d45a.dir_deg = 45;
  d45a.pos = 3;
  d45b.p0 = {3, -1};
  d45b.p1 = {5, 2};
  d45b.dir_deg = 45;
  d45b.pos = 8;
  std::vector<c2::SpacedDim> slant = {d45a, d45b};
  d8test::Check(c2::DimSpace(slant, 0, 2) && Near(slant[0].pos, 3) && Near(slant[1].pos, 5), "DIMSPACE: dimensions measured along 45 degrees that share an extension line are spaced");
  slant = {d45a, d45b};
  slant[1].p0 = {3, -0.9};
  d8test::Check(!c2::DimSpace(slant, 0, 2) && Near(slant[1].pos, 8), "DIMSPACE: dimensions along 45 degrees that share no extension line are refused");
  auto rays = [](double r0, double r1, double radius) { c2::SpacedDim d; d.angular = true; d.a0 = r0; d.a1 = r1; d.pos = radius; return d; };
  std::vector<c2::SpacedDim> shared = {rays(30, 60, 5), rays(60, 90, 8)}, shared360 = {rays(30, 60, 5), rays(420, 90, 8)}, shared_neg = {rays(30, 60, 5), rays(-300, 90, 8)}, apart = {rays(30, 60, 5), rays(60.001, 90, 8)}, near_a = {rays(30, 60, 5), rays(60.0000001, 90, 8)}, near_b = {rays(30, 60.0000001, 5), rays(60, 90, 8)};
  d8test::Check(c2::DimSpace(shared, 0, 3) && Near(shared[0].pos, 5) && Near(shared[1].pos, 8) && c2::DimSpace(shared360, 0, 3) && Near(shared360[1].pos, 8) && c2::DimSpace(shared_neg, 0, 3) && Near(shared_neg[1].pos, 8) && !c2::DimSpace(apart, 0, 3) && Near(apart[1].pos, 8) && c2::DimSpace(near_a, 0, 3) && c2::DimSpace(near_b, 0, 3) && Near(near_b[1].pos, 8),
                "DIMSPACE: angular dimensions sharing a ray (also written 360 degrees apart, or 1e-7 degree apart) are spaced; rays 0.001 degree apart are not shared");
}

// D8-AUTOCAD-SYSVAR-0013: "FILEDIA (default 1, 0 suppresses file dialogs in favor of command-line prompts, with a tilde forcing the dialog), CMDDIA (default 1, 0 hides
// the on-canvas text editor and some dialogs so scripts can run) and CMDECHO (default 1, not saved, 0 stops prompts and input echoing during AutoLISP command calls)."
// Truth table of the file selection: FILEDIA 1 and no name -> dialog; FILEDIA 0 and no name -> command line; a typed "~" -> dialog for either; a typed name -> no dialog
// for either. CMDDIA 1 -> on-canvas editor, 0 -> command line. A command call with two prompts prints four lines with CMDECHO 1 and none with 0. Saved text holds FILEDIA
// and CMDDIA and never CMDECHO, so a session started from a text saved with CMDECHO 0 has CMDECHO 1.
D8_EXTRA_TEST(Sq6CadSessionVariables) {
  c2::SessionVars s;
  d8test::Check(s.filedia == 1 && s.cmddia == 1 && s.cmdecho == 1, "FILEDIA, CMDDIA, CMDECHO: defaults are 1, 1, 1");
  d8test::Check(c2::FileSelectionMode(1, "") == "dialog" && c2::FileSelectionMode(0, "") == "command line" && c2::FileSelectionMode(0, "~") == "dialog" &&
                    c2::FileSelectionMode(1, "~") == "dialog" && c2::FileSelectionMode(1, "a.dwg") == "typed" && c2::FileSelectionMode(0, "a.dwg") == "typed",
                "FILEDIA: 1 opens the dialog, 0 prompts on the command line, a tilde forces the dialog, a typed name opens none");
  d8test::Check(c2::FileDialogOpens(1, "") && !c2::FileDialogOpens(0, "") && c2::FileDialogOpens(0, "~") && !c2::FileDialogOpens(1, "x.dwg"), "FILEDIA: the dialog predicate agrees with the table");
  d8test::Check(c2::TextEntryMode(1) == "on-canvas editor" && c2::TextEntryMode(0) == "command line", "CMDDIA: 0 replaces the on-canvas editor by command-line prompts");
  const std::vector<std::pair<std::string, std::string>> call = {{"Specify first point:", "0,0"}, {"Specify next point:", "5,0"}};
  d8test::Check(c2::CommandCallTranscript(1, call).size() == 4 && c2::CommandCallTranscript(1, call)[1] == "0,0" && c2::CommandCallTranscript(0, call).empty() &&
                    c2::EchoesDuringCommandCall(1) && !c2::EchoesDuringCommandCall(0),
                "CMDECHO: a command call prints two prompts and two inputs with 1 and nothing with 0");
  d8test::Check(!c2::SetSessionVar(s, "FILEDIA", 2) && !c2::SetSessionVar(s, "CMDDIA", -1) && !c2::SetSessionVar(s, "CMDFOO", 1) && c2::SetSessionVar(s, "filedia", 0) &&
                    c2::SetSessionVar(s, "CMDDIA", 0) && c2::SetSessionVar(s, "CMDECHO", 0) && s.filedia == 0 && s.cmddia == 0 && s.cmdecho == 0,
                "FILEDIA, CMDDIA, CMDECHO: only 0 and 1 are accepted, names are not case sensitive, unknown names are refused");
  const std::string saved = c2::SaveSessionVars(s);
  const c2::SessionVars fresh = c2::LoadSessionVars(saved);
  d8test::Check(saved.find("FILEDIA=0") != std::string::npos && saved.find("CMDDIA=0") != std::string::npos && saved.find("CMDECHO") == std::string::npos && fresh.filedia == 0 &&
                    fresh.cmddia == 0 && fresh.cmdecho == 1 && c2::IsSavedSessionVar("FILEDIA") && c2::IsSavedSessionVar("CMDDIA") && !c2::IsSavedSessionVar("CMDECHO"),
                "FILEDIA, CMDDIA, CMDECHO: FILEDIA and CMDDIA are saved, CMDECHO is not and starts at 1 in the next session");
  // H7 hardening. Oracles by hand: every combination of the two saved variables comes back as it was saved (FILEDIA 1 and CMDDIA 0 gives "FILEDIA=1" and "CMDDIA=0" and loads as 1 and 0, and so on for 0/0, 0/1, 1/1);
  // CMDECHO is never restored, even from a text that names it: "FILEDIA=0, CMDECHO=0, CMDDIA=0" loads as FILEDIA 0, CMDDIA 0 and CMDECHO 1; a value that is not 0 or 1 or a line that is not a setting leaves the default:
  // "FILEDIA=5, junk, CMDDIA=0" loads as FILEDIA 1 (default) and CMDDIA 0.
  bool round_trips = true;
  for (int f = 0; f <= 1; ++f)
    for (int d = 0; d <= 1; ++d) {
      c2::SessionVars a;
      a.filedia = f;
      a.cmddia = d;
      a.cmdecho = 0;
      const std::string text = c2::SaveSessionVars(a);
      const c2::SessionVars b = c2::LoadSessionVars(text);
      round_trips = round_trips && text == "FILEDIA=" + std::to_string(f) + "\nCMDDIA=" + std::to_string(d) + "\n" && b.filedia == f && b.cmddia == d && b.cmdecho == 1;
    }
  const c2::SessionVars from_echo = c2::LoadSessionVars("FILEDIA=0\nCMDECHO=0\nCMDDIA=0\n");
  const c2::SessionVars from_junk = c2::LoadSessionVars("FILEDIA=5\njunk\nCMDDIA=0\n");
  d8test::Check(round_trips && from_echo.filedia == 0 && from_echo.cmddia == 0 && from_echo.cmdecho == 1 && from_junk.filedia == 1 && from_junk.cmddia == 0 && from_junk.cmdecho == 1,
                "FILEDIA, CMDDIA, CMDECHO: all four saved combinations round trip, a saved CMDECHO is ignored, an invalid value or a stray line leaves the default");
}

}  // namespace
