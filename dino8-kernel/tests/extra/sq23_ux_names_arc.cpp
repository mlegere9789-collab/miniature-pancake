// SQ23 ux squad: English command names without the underscore in a localized build, and the display smoothness of arcs (ux_sq23.h).
//   D8-RHINO-VIEW-0144 run English command names without the underscore prefix in localized builds,
//   D8-AUTOCAD-CENSUS-0873 arc and circle smoothness: the segment count a curve is drawn with.
//
// Oracle (names): a small table of commands with English and German names written out here; the answer for every typed text is stated by hand from the rule
// "_Name is the English name; a bare word is a localized name first, an English name otherwise; case of ASCII letters ignored". Oracle (smoothness): the
// segment count is ceil(N x |sweep| / 360) worked out by hand per case, and the drawn points are checked against polar coordinates and the chord and sagitta
// formulas of a regular polygon inscribed in the circle: chord = 2 r sin(step / 2), the middle of a chord is r cos(step / 2) from the centre.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/ux_sq23.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using dino8::kernel::Point3d;

bool Is(const std::optional<std::string>& r, const char* want) { return r && *r == want; }

CommandNames Table() {
  CommandNames t;
  t.Add("Line", "Linie");
  t.Add("Circle", "Kreis");
  t.Add("Move", "Verschieben");
  t.Add("Arc", "");          // no separate localized name
  t.Add("Offset", "Line");   // its localized name is the English name of another command
  return t;
}

const double kPi = 3.14159265358979323846;

}  // namespace

D8_EXTRA_TEST(Sq23UxEnglishCommandNamesWithoutUnderscore) {
  const CommandNames t = Table();
  // The English name works with the underscore, in any letter case, with blanks around.
  d8test::Check(Is(t.Resolve("_Circle"), "Circle") && Is(t.Resolve("_circle"), "Circle") && Is(t.Resolve("_CIRCLE"), "Circle") && Is(t.Resolve("  _Move\t"), "Move") && Is(t.Resolve("_Arc"), "Arc") && Is(t.Resolve("_Line"), "Line"), "_Circle, _circle, _CIRCLE, _Move with blanks, _Arc and _Line run the English commands");
  // The English name without the underscore works when no localized name is in the way.
  d8test::Check(Is(t.Resolve("Circle"), "Circle") && Is(t.Resolve("circle"), "Circle") && Is(t.Resolve("MOVE"), "Move") && Is(t.Resolve(" Arc "), "Arc"), "Circle, circle, MOVE and Arc without the underscore run the English commands");
  // The localized name works too, in any case.
  d8test::Check(Is(t.Resolve("Kreis"), "Circle") && Is(t.Resolve("kreis"), "Circle") && Is(t.Resolve("VERSCHIEBEN"), "Move") && Is(t.Resolve("Linie"), "Line"), "the German names Kreis, kreis, VERSCHIEBEN and Linie run the commands");
  // The underscore means English: a localized name with an underscore is nothing.
  d8test::Check(!t.Resolve("_Kreis") && !t.Resolve("_Linie") && !t.Resolve("_Verschieben"), "a localized name with the underscore (_Kreis) names no command");
  // A bare word that is the localized name of one command and the English name of another goes to the localized one; the underscore reaches the English one.
  d8test::Check(Is(t.Resolve("Line"), "Offset") && Is(t.Resolve("line"), "Offset") && Is(t.Resolve("_Line"), "Line") && Is(t.Resolve("_line"), "Line"), "Line bare is the German name of Offset; _Line is the English Line command");
  // The command comes back as it was added (the spelling of the English name), whatever was typed.
  d8test::Check(Is(t.Resolve("cIrClE"), "Circle") && Is(t.Resolve("_cIrClE"), "Circle") && Is(t.Resolve("kReIs"), "Circle"), "the command is returned in the spelling it was added with");
  // Nothing: empty, only blanks, the underscore alone, a doubled underscore, unknown words, parts of names, extra words, a name with a blank inside.
  d8test::Check(!t.Resolve("") && !t.Resolve("   ") && !t.Resolve("_") && !t.Resolve(" _ ") && !t.Resolve("__Circle") && !t.Resolve("Unknown") && !t.Resolve("_Unknown") && !t.Resolve("Circ") && !t.Resolve("Circles") && !t.Resolve("_Circ") && !t.Resolve("Cir cle") && !t.Resolve("_ Circle") && !t.Resolve("Circle Move") && !t.Resolve("Circle_") && !t.Resolve("Cir_cle"), "empty text, the underscore alone, __Circle, unknown words, prefixes, longer words and words with a blank inside run nothing");
  // A command with no localized name has only the English one; the empty localized name is not a name.
  d8test::Check(Is(t.Resolve("Arc"), "Arc") && !t.Resolve("") && !t.Resolve("_Arc2"), "Arc has only its English name");
  // An English-only build (no localized names): every English name works with and without the underscore.
  CommandNames en;
  en.Add("Extrude", "");
  en.Add("Loft", "");
  d8test::Check(Is(en.Resolve("Extrude"), "Extrude") && Is(en.Resolve("_Extrude"), "Extrude") && Is(en.Resolve("loft"), "Loft") && Is(en.Resolve("_LOFT"), "Loft") && !en.Resolve("Sweep"), "with no localized names English works with and without the underscore");
  // Add refuses what it cannot keep: bad names, repeated English names, repeated localized names; nothing is added then.
  CommandNames c;
  d8test::Check(c.Add("Line", "Linie") && !c.Add("line", "Strecke") && !c.Add("LINE", "") && !c.Add("Rect", "linie") && !c.Add("Rect", "LINIE") && !c.Add("", "Leer") && !c.Add("Two Words", "") && !c.Add("_Under", "") && !c.Add("Rect", "zwei Worte") && !c.Add("Rect", "_unter") && !c.Add("Rect\t", "") && !c.Add("Ré", ""), "refused: a repeated English name in another case, a repeated German name in another case, empty or blank-containing names, a leading underscore, an English name with a non-ASCII letter");
  d8test::Check(!c.Resolve("Rect") && !c.Resolve("Strecke") && !c.Resolve("Leer") && Is(c.Resolve("Linie"), "Line"), "a refused command is not there");
  // Localized names may be any UTF-8 text; only the ASCII letters ignore case.
  CommandNames u;
  d8test::Check(u.Add("Move", "Ver\xC3\xA4ndern") && u.Add("Copy", "") && Is(u.Resolve("Ver\xC3\xA4ndern"), "Move") && Is(u.Resolve("ver\xC3\xA4ndern"), "Move") && !u.Resolve("VER\xC3\x84NDERN") && Is(u.Resolve("_move"), "Move") && !u.Resolve("_Ver\xC3\xA4ndern"), "a localized name with an umlaut works; case is ignored for ASCII letters only (the capital umlaut is not the same)");
  // Order does not matter for what a name means, apart from the localized-first rule: add in the other order.
  CommandNames rev;
  rev.Add("Offset", "Line");
  rev.Add("Line", "Linie");
  d8test::Check(Is(rev.Resolve("Line"), "Offset") && Is(rev.Resolve("_Line"), "Line") && Is(rev.Resolve("Linie"), "Line"), "adding the commands in the other order gives the same meanings");
}

D8_EXTRA_TEST(Sq23UxArcSmoothnessSetsTheSegmentCount) {
  CurveSmoothness s;
  d8test::Check(s.Segments() == 100 && CurveSmoothness::kDefault == 100 && CurveSmoothness::kMin == 8 && CurveSmoothness::kMax == 20000, "the default is 100 segments for a full circle, the range 8 to 20000");
  // Range: ends accepted, one outside refused (unchanged).
  d8test::Check(s.SetSegments(8) && s.Segments() == 8 && s.SetSegments(20000) && s.Segments() == 20000 && s.SetSegments(360) && s.Segments() == 360, "8, 20000 and 360 are accepted");
  d8test::Check(!s.SetSegments(7) && s.Segments() == 360 && !s.SetSegments(20001) && s.Segments() == 360 && !s.SetSegments(0) && !s.SetSegments(-100) && s.Segments() == 360, "7, 20001, 0 and -100 are refused and the value stays 360");
  // With 100 segments: a quarter (90 degrees) is 25 segments, a tenth of a turn (36) is 10, 100 degrees is 27.78 -> 28, 3.6 is exactly one, 3.7 is 2, a full turn 100.
  CurveSmoothness h;
  auto seg = [&](double sweep) { const auto n = h.ArcSegments(sweep); return n ? *n : -1; };
  d8test::Check(seg(90) == 25 && seg(36) == 10 && seg(100) == 28 && seg(3.6) == 1 && seg(3.7) == 2 && seg(360) == 100 && seg(180) == 50 && seg(270) == 75 && seg(0.001) == 1 && seg(359) == 100 && seg(358) == 100 && seg(357) == 100 && seg(356) == 99, "100 segments: 90 degrees 25, 36 degrees 10, 100 degrees 28, 3.6 degrees 1, 3.7 degrees 2, 360 degrees 100, 359 degrees 100, 356 degrees 99, a tiny arc 1");
  // Clockwise sweeps count the same.
  d8test::Check(seg(-90) == 25 && seg(-100) == 28 && seg(-360) == 100 && seg(-0.001) == 1, "negative sweeps give the same counts");
  // 8 segments: 45 degrees is one, 45.01 two, 90 two, 180 four, 360 eight. 20000 segments: 1 degree is 55.56 -> 56, 90 degrees is 5000.
  CurveSmoothness lo, hi;
  lo.SetSegments(8);
  hi.SetSegments(20000);
  d8test::Check(lo.ArcSegments(45) == std::optional<int>(1) && lo.ArcSegments(45.01) == std::optional<int>(2) && lo.ArcSegments(90) == std::optional<int>(2) && lo.ArcSegments(180) == std::optional<int>(4) && lo.ArcSegments(360) == std::optional<int>(8) && hi.ArcSegments(1) == std::optional<int>(56) && hi.ArcSegments(90) == std::optional<int>(5000) && hi.ArcSegments(360) == std::optional<int>(20000), "8 segments: 45 degrees 1, 45.01 degrees 2, 90 degrees 2, 180 degrees 4, 360 degrees 8; 20000 segments: 1 degree 56, 90 degrees 5000");
  // A different setting changes the count: 50 segments make the quarter 13 (12.5 rounded up).
  h.SetSegments(50);
  d8test::Check(seg(90) == 13 && seg(360) == 50 && seg(7.2) == 1 && seg(7.3) == 2, "50 segments: 90 degrees 13, 360 degrees 50, 7.2 degrees 1, 7.3 degrees 2");
  // Refusals: no sweep, more than a full turn, not a number.
  CurveSmoothness d;
  d8test::Check(!d.ArcSegments(0.0) && !d.ArcSegments(-0.0) && !d.ArcSegments(360.0001) && !d.ArcSegments(-360.0001) && !d.ArcSegments(720) && !d.ArcSegments(std::nan("")) && !d.ArcSegments(INFINITY) && !d.ArcSegments(-INFINITY), "a sweep of 0, above 360 degrees in size, NaN or infinity is refused");
  // The drawn points. Centre (1, 2, 3), radius 5, from 0 degrees through 90, 100 segments: 25 segments, 26 points, each step 3.6 degrees.
  const Point3d c(1, 2, 3);
  const CurveSmoothness def;
  const auto q = ArcPolyline(c, 5.0, 0.0, 90.0, def);
  d8test::Check(q && q->size() == 26, "a quarter circle at 100 segments has 26 points");
  if (q && q->size() == 26) {
    // The ends are the arc ends: (1 + 5, 2, 3) and (1, 2 + 5, 3).
    d8test::Check(std::fabs((*q)[0].x - 6) < 1e-12 && std::fabs((*q)[0].y - 2) < 1e-12 && std::fabs(q->back().x - 1) < 1e-12 && std::fabs(q->back().y - 7) < 1e-12 && (*q)[0].z == 3 && q->back().z == 3, "the first point is (6, 2, 3) and the last (1, 7, 3)");
    // Every point is 5 from the centre in the plane z = 3 and at the polar angle 3.6 k degrees; neighbours are a chord 2 r sin(1.8 degrees) apart.
    bool on_circle = true, angles = true, chords = true, plane = true;
    const double chord = 2.0 * 5.0 * std::sin(1.8 * kPi / 180.0);
    for (size_t i = 0; i < q->size(); ++i) {
      const double dx = (*q)[i].x - 1, dy = (*q)[i].y - 2;
      if (std::fabs(std::sqrt(dx * dx + dy * dy) - 5.0) > 1e-12) on_circle = false;
      if (std::fabs(std::atan2(dy, dx) - 3.6 * static_cast<double>(i) * kPi / 180.0) > 1e-12) angles = false;
      if ((*q)[i].z != 3) plane = false;
      if (i > 0) {
        const double ex = (*q)[i].x - (*q)[i - 1].x, ey = (*q)[i].y - (*q)[i - 1].y;
        if (std::fabs(std::sqrt(ex * ex + ey * ey) - chord) > 1e-12) chords = false;
      }
    }
    d8test::Check(on_circle && angles && chords && plane, "all 26 points are 5 from the centre in the plane z = 3 at the angles 3.6 k degrees, neighbours one chord 2 r sin(1.8 degrees) apart");
    // The middle of a chord is r cos(1.8 degrees) from the centre: the drawn curve is that far inside the true arc at most.
    const double mx = ((*q)[10].x + (*q)[11].x) / 2 - 1, my = ((*q)[10].y + (*q)[11].y) / 2 - 2;
    d8test::Check(std::fabs(std::sqrt(mx * mx + my * my) - 5.0 * std::cos(1.8 * kPi / 180.0)) < 1e-12, "the middle of a chord is r cos(1.8 degrees) from the centre");
  }
  // Fewer segments: 8 segments for a full circle from 90 degrees: 9 points, the last equal to the first; the points are every 45 degrees from 90: (0,5), (-3.5355, 3.5355) ...
  CurveSmoothness eight;
  eight.SetSegments(8);
  const auto full = ArcPolyline(Point3d(0, 0, 0), 5.0, 90.0, 360.0, eight);
  d8test::Check(full && full->size() == 9 && std::fabs((*full)[0].x) < 1e-12 && std::fabs((*full)[0].y - 5) < 1e-12 && std::fabs((*full)[1].x + 5 / std::sqrt(2.0)) < 1e-12 && std::fabs((*full)[1].y - 5 / std::sqrt(2.0)) < 1e-12 && std::fabs((*full)[2].x + 5) < 1e-12 && std::fabs((*full)[2].y) < 1e-12 && std::fabs(full->back().x - (*full)[0].x) < 1e-12 && std::fabs(full->back().y - (*full)[0].y) < 1e-12, "a full circle with 8 segments from 90 degrees: 9 points, the second at (-5/sqrt 2, 5/sqrt 2), the third at (-5, 0), the last equal to the first");
  // A clockwise arc: from 90 degrees through -90 on 100 segments is 25 segments from (1, 7) round to (6, 2) (centre (1, 2), radius 5).
  const auto cw = ArcPolyline(c, 5.0, 90.0, -90.0, def);
  d8test::Check(cw && cw->size() == 26 && std::fabs((*cw)[0].x - 1) < 1e-12 && std::fabs((*cw)[0].y - 7) < 1e-12 && std::fabs(cw->back().x - 6) < 1e-12 && std::fabs(cw->back().y - 2) < 1e-12 && std::fabs((*cw)[1].x - (1 + 5 * std::cos((90 - 3.6) * kPi / 180))) < 1e-12, "a clockwise quarter from 90 degrees runs from (1, 7) to (6, 2) and the second point is at 86.4 degrees");
  // The finer the smoothness the closer the drawn curve is to the arc: the sagitta r (1 - cos(pi / N)) of the full circle falls from N = 8 to N = 100.
  const double sag8 = 5.0 * (1.0 - std::cos(kPi / 8.0)), sag100 = 5.0 * (1.0 - std::cos(kPi / 100.0));
  const double m8 = std::sqrt(((*full)[0].x + (*full)[1].x) * ((*full)[0].x + (*full)[1].x) + ((*full)[0].y + (*full)[1].y) * ((*full)[0].y + (*full)[1].y)) / 2.0;
  d8test::Check(std::fabs((5.0 - m8) - sag8) < 1e-12 && sag100 < sag8 / 100.0, "the 8-segment circle is r (1 - cos(pi / 8)) = 0.38 inside the true circle at the middle of a chord, and 100 segments are more than 100 times closer");
  // Refusals.
  d8test::Check(!ArcPolyline(c, 0.0, 0, 90, def) && !ArcPolyline(c, -1.0, 0, 90, def) && !ArcPolyline(c, std::nan(""), 0, 90, def) && !ArcPolyline(c, INFINITY, 0, 90, def) && !ArcPolyline(c, 5, 0, 0, def) && !ArcPolyline(c, 5, 0, 361, def) && !ArcPolyline(c, 5, std::nan(""), 90, def) && !ArcPolyline(Point3d(std::nan(""), 0, 0), 5, 0, 90, def) && !ArcPolyline(Point3d(0, INFINITY, 0), 5, 0, 90, def), "a radius of 0 or less or not finite, no sweep, more than a full turn, a start or centre that is not finite are refused");
  // Text.
  CurveSmoothness t;
  t.SetSegments(250);
  CurveSmoothness r;
  d8test::Check(t.ToText() == "arc_smoothness=250\n" && CurveSmoothness().ToText() == "arc_smoothness=100\n" && CurveSmoothness::FromText("arc_smoothness=250\n", r) && r.Segments() == 250 && CurveSmoothness::FromText("arc_smoothness=8", r) && r.Segments() == 8 && CurveSmoothness::FromText(" arc_smoothness = 20000 ", r) && r.Segments() == 20000, "the text is arc_smoothness=250 and a line break; it reads back, 8 and 20000 included");
  r.SetSegments(77);
  const char* bad[] = {"arc_smoothness=7", "arc_smoothness=20001", "arc_smoothness=0", "arc_smoothness=-8", "arc_smoothness=abc", "arc_smoothness=10.5", "arc_smoothness=", "smoothness=100", "", "arc_smoothness=100\narc_smoothness=200\n", "arc_smoothness=100\nx=1\n", "arc_smoothness=1 00", "arc_smoothness=99999999999"};
  bool refused = true;
  for (const char* b : bad) if (CurveSmoothness::FromText(b, r) || r.Segments() != 77) { refused = false; d8test::Check(false, (std::string("must be refused: ") + b).c_str()); }
  d8test::Check(refused, "values outside 8..20000, non-numbers, a wrong key and repeated or extra lines are refused and leave the value as it was");
}
