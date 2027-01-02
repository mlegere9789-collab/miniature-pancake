// SQ12 drafting: laying a simple linetype along a line (D8-AUTOCAD-LAYER-0055) and loading the linetype and hatch pattern libraries from the
// support paths (D8-AUTOCAD-CMDLINE-0175), kernel header cad2d_sq12_lin.h. Every expected value is worked out by hand in the comment above its
// test from the file layouts and from plane geometry; none is read back from the code under test.
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq12_lin.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace s12 = dino8::kernel::cad2d::sq12;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool NearPt(c2::P2 p, double x, double y) { return Near(p.x, x) && Near(p.y, y); }

// True when the layout has exactly the given pieces (from, to, dot), each within 1e-9.
struct Want { double from, to; bool dot; };
bool Same(const s12::LtLayout& l, const std::vector<Want>& w) {
  if (!l.ok || l.pieces.size() != w.size()) return false;
  for (size_t i = 0; i < w.size(); ++i)
    if (!Near(l.pieces[i].from, w[i].from) || !Near(l.pieces[i].to, w[i].to) || l.pieces[i].dot != w[i].dot) return false;
  return true;
}

// D8-AUTOCAD-LAYER-0055 (narrowed): a simple linetype is two lines, the name with an optional description and then "A" followed by the
// pen-down, pen-up and dot lengths (semicolon lines are comments); it is drawn repeating along the object and always ends with a dash.
// Rule used (Dino 8 definition of "ending with a dash"): the first number is a dash of length d0, one repeat is the sum of the absolute
// lengths P; the pattern repeats from the start while a whole repeat plus a closing dash of length d0 still fit, the closing dash sits flush at
// the end, and any length left over widens the last space. A line shorter than d0 + P is one continuous dash. LTSCALE multiplies all lengths.
// Pattern DASHDOT = A,.5,-.25,0,-.25: d0 = 0.5, P = 0.5 + 0.25 + 0 + 0.25 = 1.0.
//  length 2.0: n = floor((2.0 - 0.5) / 1.0) = 1 repeat: dash [0,0.5], dot at 0.75, then the closing dash [1.5,2.0] (the last space is 0.5 wide).
//  length 3.0: n = 2: dash [0,.5], dot .75, dash [1,1.5], dot 1.75, closing dash [2.5,3.0].
//  length 2.5: n = 2 and the closing dash [2.0,2.5] starts exactly where the second repeat ended (nothing left over).
//  length 1.5 = d0 + P: n = 1, the closing dash [1.0,1.5] is the next repeat's dash.  length 1.4 < 1.5: one dash [0,1.4]. length 0.3: [0,0.3].
// LTSCALE 2 on length 4: d0 = 1, P = 2, n = floor((4-1)/2) = 1: dash [0,1], dot 1.5, closing dash [3,4].
// Pattern {1,-1,1}: P = 3, length 8: n = floor(7/3) = 2; repeat 1: dash [0,1], dash [2,3]; repeat 2: dash [3,4] joins the previous one to [2,4],
// dash [5,6]; closing dash [7,8]: pieces [0,1], [2,4], [5,6], [7,8].
// Pattern {0.1,-0.2} (P = 0.3), length 1.0: n = floor(0.9/0.3) = 3 (float noise must not give 2): dashes [0,.1], [.3,.4], [.6,.7], closing [.9,1].
D8_EXTRA_TEST(Sq12DraftingLinetypeLayout) {
  const std::vector<c2::dx::Linetype> parsed = c2::dx::ParseLin("; custom linetype\n*DASHDOT, Dash dot\n; the pattern\nA,.5,-.25,0,-.25\n");
  d8test::Check(parsed.size() == 1 && parsed[0].name == "DASHDOT" && parsed[0].description == "Dash dot" && parsed[0].pattern == std::vector<double>({0.5, -0.25, 0, -0.25}),
                "the definition DASHDOT with its description and the numbers .5,-.25,0,-.25 loads (comment lines skipped)");
  if (parsed.size() != 1) return;
  const std::vector<double>& dd = parsed[0].pattern;
  d8test::Check(Same(s12::LayoutLinetype(dd, 2.0), {{0, 0.5, false}, {0.75, 0.75, true}, {1.5, 2.0, false}}), "DASHDOT on 2.0: dash, dot at 0.75, closing dash [1.5,2.0]");
  d8test::Check(Same(s12::LayoutLinetype(dd, 3.0), {{0, 0.5, false}, {0.75, 0.75, true}, {1.0, 1.5, false}, {1.75, 1.75, true}, {2.5, 3.0, false}}), "DASHDOT on 3.0: two repeats and the closing dash [2.5,3.0]");
  d8test::Check(Same(s12::LayoutLinetype(dd, 2.5), {{0, 0.5, false}, {0.75, 0.75, true}, {1.0, 1.5, false}, {1.75, 1.75, true}, {2.0, 2.5, false}}), "DASHDOT on 2.5: the closing dash follows the last repeat directly");
  d8test::Check(Same(s12::LayoutLinetype(dd, 1.5), {{0, 0.5, false}, {0.75, 0.75, true}, {1.0, 1.5, false}}), "DASHDOT on 1.5 = dash + one repeat: one repeat and the closing dash");
  d8test::Check(Same(s12::LayoutLinetype(dd, 1.4), {{0, 1.4, false}}) && Same(s12::LayoutLinetype(dd, 0.3), {{0, 0.3, false}}), "a line shorter than dash + repeat is one continuous dash");
  d8test::Check(Same(s12::LayoutLinetype(dd, 4.0, 2.0), {{0, 1.0, false}, {1.5, 1.5, true}, {3.0, 4.0, false}}), "LTSCALE 2 on length 4: all lengths doubled");
  d8test::Check(Same(s12::LayoutLinetype({1, -1, 1}, 8.0), {{0, 1, false}, {2, 4, false}, {5, 6, false}, {7, 8, false}}), "a pattern that ends with a dash: touching dashes join");
  d8test::Check(Same(s12::LayoutLinetype({0.1, -0.2}, 1.0), {{0, 0.1, false}, {0.3, 0.4, false}, {0.6, 0.7, false}, {0.9, 1.0, false}}), "float noise does not lose the last repeat");
  // every layout ends with a dash that reaches the end of the line
  for (double len : {0.2, 1.4, 1.6, 2.2, 2.9, 3.33, 7.77}) {
    const s12::LtLayout l = s12::LayoutLinetype(dd, len);
    d8test::Check(l.ok && !l.pieces.empty() && !l.pieces.back().dot && Near(l.pieces.back().to, len) && l.pieces.front().from == 0, "the line starts at 0 and ends with a dash that reaches its end");
  }
  // refusals (negative controls)
  d8test::Check(!s12::LayoutLinetype({}, 2).ok && !s12::LayoutLinetype({-1, 1}, 2).ok && !s12::LayoutLinetype({0, -0.5}, 2).ok, "an empty pattern and a pattern that does not start with a dash are refused");
  d8test::Check(!s12::LayoutLinetype({1, 1}, 2).ok && !s12::LayoutLinetype({1, 0}, 2).ok && !s12::LayoutLinetype({1}, 2).ok, "a pattern without a space is refused");
  d8test::Check(!s12::LayoutLinetype(dd, 0).ok && !s12::LayoutLinetype(dd, -1).ok && !s12::LayoutLinetype(dd, 2, 0).ok && !s12::LayoutLinetype(dd, 2, -1).ok, "a length or scale that is not positive is refused");
  d8test::Check(!s12::LayoutLinetype({1, std::nan("")}, 2).ok && !s12::LayoutLinetype({1, -1}, std::nan("")).ok && !s12::LayoutLinetype({1, -1}, 2, std::nan("")).ok, "a value that is not a number is refused");
  d8test::Check(s12::LayoutLinetype({1, -1}, 5.0).ok && Same(s12::LayoutLinetype({1, -1}, 5.0), {{0, 1, false}, {2, 3, false}, {4, 5, false}}), "{1,-1} on 5: dashes at 0, 2 and 4 (n = 2, the closing dash [4,5] touches the repeat end)");

  // along a polyline the pattern runs on over the corners: {3,-1} (d0 = 3, P = 4) on (0,0)-(2,0)-(2,6), length 8: n = floor(5/4) = 1,
  // dash [0,3] = (0,0),(2,0) corner,(2,1); closing dash [5,8] = (2,3),(2,6).
  bool ok = false;
  std::vector<s12::DrawnPiece> pcs = s12::LinetypeAlongPolyline({3, -1}, {{0, 0}, {2, 0}, {2, 6}}, 1.0, &ok);
  d8test::Check(ok && pcs.size() == 2 && pcs[0].pts.size() == 3 && Near(pcs[0].pts[0].x, 0) && Near(pcs[0].pts[0].y, 0) && Near(pcs[0].pts[1].x, 2) && Near(pcs[0].pts[1].y, 0) && Near(pcs[0].pts[2].x, 2) && Near(pcs[0].pts[2].y, 1),
                "a dash that crosses a corner passes through the corner vertex");
  d8test::Check(pcs.size() == 2 && pcs[1].pts.size() == 2 && Near(pcs[1].pts[0].x, 2) && Near(pcs[1].pts[0].y, 3) && Near(pcs[1].pts[1].x, 2) && Near(pcs[1].pts[1].y, 6) && !pcs[1].dot, "the closing dash runs from (2,3) to the end (2,6)");
  // a dot is one point: {1,-0.5,0,-0.5} (d0 = 1, P = 2) on (0,0)-(4,0): n = floor(3/2) = 1: dash [0,1], dot at 1.5, closing [3,4]
  pcs = s12::LinetypeAlongPolyline({1, -0.5, 0, -0.5}, {{0, 0}, {4, 0}}, 1.0, &ok);
  d8test::Check(ok && pcs.size() == 3 && pcs[1].dot && pcs[1].pts.size() == 1 && Near(pcs[1].pts[0].x, 1.5) && Near(pcs[1].pts[0].y, 0) && Near(pcs[2].pts[0].x, 3) && Near(pcs[2].pts[1].x, 4), "a dot is a single point at 1.5, the closing dash is [3,4]");
  // LTSCALE on a polyline: {1,-1} scaled 3 (d0 = 3, P = 6) on length 9: n = floor(6/6) = 1: dash [0,3] and the closing dash [6,9]
  pcs = s12::LinetypeAlongPolyline({1, -1}, {{0, 0}, {0, 9}}, 3.0, &ok);
  d8test::Check(ok && pcs.size() == 2 && Near(pcs[0].pts.back().y, 3) && Near(pcs[1].pts[0].y, 6) && Near(pcs[1].pts.back().y, 9), "LTSCALE 3 on a line of 9: dashes [0,3] and [6,9]");
  // an oblique polyline (0,0)-(3,4)-(3,10): the first part is 5 long (the 3-4-5 triangle), the second 6, together 11.
  //  {3,-1} (d0 = 3, P = 4): n = floor(8/4) = 2: dashes [0,3], [4,7] and the closing dash [8,11]. [0,3] ends 3/5 along the first part: (1.8,2.4);
  //  [4,7] starts at (2.4,3.2), passes the corner (3,4) at 5 and ends 2 along the second part at (3,6); [8,11] is (3,7) to (3,10).
  pcs = s12::LinetypeAlongPolyline({3, -1}, {{0, 0}, {3, 4}, {3, 10}}, 1.0, &ok);
  d8test::Check(ok && pcs.size() == 3 && pcs[0].pts.size() == 2 && NearPt(pcs[0].pts[0], 0, 0) && NearPt(pcs[0].pts[1], 1.8, 2.4), "oblique polyline: the first dash runs 3 along the slanted part to (1.8,2.4)");
  d8test::Check(pcs.size() == 3 && pcs[1].pts.size() == 3 && NearPt(pcs[1].pts[0], 2.4, 3.2) && NearPt(pcs[1].pts[1], 3, 4) && NearPt(pcs[1].pts[2], 3, 6) && pcs[2].pts.size() == 2 && NearPt(pcs[2].pts[0], 3, 7) && NearPt(pcs[2].pts[1], 3, 10),
                "oblique polyline: the second dash bends at the corner (3,4), the closing dash is (3,7) to (3,10)");
  //  {5,-1} (d0 = 5, P = 6): n = 1: dash [0,5] ends exactly at the corner: two points (0,0), (3,4); the closing dash [6,11] is (3,5) to (3,10).
  pcs = s12::LinetypeAlongPolyline({5, -1}, {{0, 0}, {3, 4}, {3, 10}}, 1.0, &ok);
  d8test::Check(ok && pcs.size() == 2 && pcs[0].pts.size() == 2 && NearPt(pcs[0].pts[0], 0, 0) && NearPt(pcs[0].pts[1], 3, 4) && pcs[1].pts.size() == 2 && NearPt(pcs[1].pts[0], 3, 5) && NearPt(pcs[1].pts[1], 3, 10), "a dash that ends exactly at a corner has no repeated corner point");
  //  {1,-4} (d0 = 1, P = 5): n = 2: dashes [0,1], [5,6] and the closing dash [10,11]; the dash [5,6] starts exactly at the corner: (3,4), (3,5).
  pcs = s12::LinetypeAlongPolyline({1, -4}, {{0, 0}, {3, 4}, {3, 10}}, 1.0, &ok);
  d8test::Check(ok && pcs.size() == 3 && pcs[1].pts.size() == 2 && NearPt(pcs[1].pts[0], 3, 4) && NearPt(pcs[1].pts[1], 3, 5) && pcs[2].pts.size() == 2 && NearPt(pcs[2].pts[0], 3, 9) && NearPt(pcs[2].pts[1], 3, 10) && NearPt(pcs[0].pts[1], 0.6, 0.8),
                "a dash that starts exactly at a corner has no repeated corner point");
  // a polyline that does not start at the origin: {2,-1} (d0 = 2, P = 3) on (5,3)-(5,9), length 6: n = floor(4/3) = 1: dash [0,2] is (5,3) to (5,5),
  // the closing dash [4,6] is (5,7) to (5,9).
  pcs = s12::LinetypeAlongPolyline({2, -1}, {{5, 3}, {5, 9}}, 1.0, &ok);
  d8test::Check(ok && pcs.size() == 2 && pcs[0].pts.size() == 2 && NearPt(pcs[0].pts[0], 5, 3) && NearPt(pcs[0].pts[1], 5, 5) && pcs[1].pts.size() == 2 && NearPt(pcs[1].pts[0], 5, 7) && NearPt(pcs[1].pts[1], 5, 9),
                "a polyline starting at (5,3): the first dash starts there, the closing dash ends at (5,9)");
  pcs = s12::LinetypeAlongPolyline({1, -1}, {{0, 0}}, 1.0, &ok);
  d8test::Check(!ok && pcs.empty(), "one point is not a line");
  pcs = s12::LinetypeAlongPolyline({1, -1}, {{1, 1}, {1, 1}}, 1.0, &ok);
  d8test::Check(!ok && pcs.empty(), "a line of no length is refused");
  pcs = s12::LinetypeAlongPolyline({1, 1}, {{0, 0}, {3, 0}}, 1.0, &ok);
  d8test::Check(!ok && pcs.empty(), "a pattern without a space is refused along a polyline too");
}

// D8-AUTOCAD-CMDLINE-0175 (narrowed): linetypes and hatch patterns come from plain-text LIN and PAT files in the support paths; the first
// library file found is used (the inch file "dino8.<ext>" for MEASUREMENT 0, the metric file "dino8iso.<ext>" for 1) and the patterns it
// defines are offered.
// PAT layout: "*NAME[, description]", then rows "angle, x, y, delta-x, delta-y[, dash, -space...]". delta-x shifts each next line along its
// direction and delta-y is the perpendicular distance, so the step to the next line is R(angle) * (delta-x, delta-y):
//  45 deg, (0, 1): (-sin45, cos45) = (-0.70710678, 0.70710678);  90 deg, (1, 1): (-1, 1);  0 deg, (0.5, 0.25): (0.5, 0.25);
//  30 deg, (2, 0): (2 cos30, 2 sin30) = (1.7320508, 1) is refused as a row because delta-y = 0.
// Origin of line n = (x0, y0) + n * step: 45 deg row with origin (1,2) and n = 3 is (1 - 2.1213203, 2 + 2.1213203); n = -1 is (1.7071068, 1.2928932).
D8_EXTRA_TEST(Sq12DraftingLibrariesFromSupportPaths) {
  const std::string lin_a = "; user linetypes\n*ONE, first\nA,1,-1\n";
  const std::string lin_b = "*TWO,second\nA,2,-1\n";
  const std::string pat_text =
      "; hatch patterns\n"
      "*DIAG, Diagonal lines\n"
      "45, 1,2, 0,1\n"
      "*CROSS\n"
      "0, 0,0, 0,0.25\n"
      "90, 0,0, 0,0.25\n"
      "*DASHED, with dashes ; trailing words are part of the description\n"
      "0, 0,0, 0.5,0.25, 0.5,-0.25\n"
      "*SHORT\n"
      "0, 0,0, 1\n"
      "*NOSPACING\n"
      "30, 0,0, 2,0\n"
      "*LETTER\n"
      "0, 0,0, 0,0.5\n"
      "x, 0,0, 0,0.5\n"
      "*EMPTY, no rows\n"
      "*LAST,tail\n"
      "15, -1,-2, 3,4, 1,-2,0,-2\n";
  const std::vector<s12::HatchPattern> pats = s12::ParsePat(pat_text);
  d8test::Check(pats.size() == 4, "four of the eight patterns load (DIAG, CROSS, DASHED, LAST)");
  if (pats.size() != 4) return;
  d8test::Check(pats[0].name == "DIAG" && pats[0].description == "Diagonal lines" && pats[0].lines.size() == 1 && Near(pats[0].lines[0].angle_deg, 45) && Near(pats[0].lines[0].x0, 1) && Near(pats[0].lines[0].y0, 2) &&
                    Near(pats[0].lines[0].dx, 0) && Near(pats[0].lines[0].dy, 1) && pats[0].lines[0].dashes.empty(),
                "DIAG: name, description and the five numbers of its row, no dashes");
  d8test::Check(pats[1].name == "CROSS" && pats[1].description.empty() && pats[1].lines.size() == 2 && Near(pats[1].lines[1].angle_deg, 90) && Near(pats[1].lines[1].dy, 0.25), "CROSS: no description, two rows");
  d8test::Check(pats[2].name == "DASHED" && pats[2].description == "with dashes ; trailing words are part of the description" && pats[2].lines.size() == 1 && pats[2].lines[0].dashes == std::vector<double>({0.5, -0.25}) && Near(pats[2].lines[0].dx, 0.5),
                "DASHED: the dashes after the five numbers are kept; a semicolon inside a header line stays in the description");
  d8test::Check(pats[3].name == "LAST" && pats[3].description == "tail" && pats[3].lines.size() == 1 && Near(pats[3].lines[0].x0, -1) && Near(pats[3].lines[0].y0, -2) && Near(pats[3].lines[0].dx, 3) && Near(pats[3].lines[0].dy, 4) &&
                    pats[3].lines[0].dashes == std::vector<double>({1, -2, 0, -2}),
                "LAST: negative origin, four dash entries including a dot");
  d8test::Check(s12::FindPattern(pats, "diag") == &pats[0] && s12::FindPattern(pats, "Last") == &pats[3] && !s12::FindPattern(pats, "SHORT") && !s12::FindPattern(pats, "NOSPACING") && !s12::FindPattern(pats, "LETTER") && !s12::FindPattern(pats, "EMPTY") && !s12::FindPattern(pats, ""),
                "names are found in any case; a row with four numbers, a zero delta-y, a letter, or no row at all leaves its pattern out");
  d8test::Check(s12::ParsePat("").empty() && s12::ParsePat("; nothing\n").empty() && s12::ParsePat("45,0,0,0,1\n").empty(), "no text, only a comment, a row without a name: nothing loads");
  d8test::Check(s12::ParsePat("*A\r\n0,0,0,0,1\r\n").size() == 1 && s12::ParsePat("*A\n0,0,0,0,1").size() == 1 && s12::ParsePat("*A\n 0 , 0 ,0, 0 ,1 \n").size() == 1, "line ends, a missing final line end and blanks are fine");
  {
    const std::vector<s12::HatchPattern> ind = s12::ParsePat("   ; indented comment\n  *INDENT, x\n  0,0,0,0,1\n   \n\r\n");
    d8test::Check(ind.size() == 1 && ind[0].name == "INDENT" && ind[0].description == "x" && ind[0].lines.size() == 1, "indented comment, indented header and row, blank lines: one pattern INDENT with one row");
    const std::vector<s12::HatchPattern> mid = s12::ParsePat("*C1\n; inside\n0,0,0,0,1\n\n; again\n90,0,0,0,2\n");
    d8test::Check(mid.size() == 1 && mid[0].lines.size() == 2 && Near(mid[0].lines[1].angle_deg, 90) && Near(mid[0].lines[1].dy, 2), "a comment line and a blank line between the rows of a pattern are skipped");
  }
  {
    const s12::PatLine& d = pats[0].lines[0];
    const c2::P2 st = s12::PatStep(d);
    d8test::Check(Near(st.x, -0.70710678118, 1e-9) && Near(st.y, 0.70710678118, 1e-9), "45 degrees, (0,1): the step is (-0.7071, 0.7071)");
    const c2::P2 o3 = s12::PatLineOrigin(d, 3), o_1 = s12::PatLineOrigin(d, -1), o0 = s12::PatLineOrigin(d, 0);
    d8test::Check(Near(o3.x, 1 - 2.12132034356, 1e-9) && Near(o3.y, 2 + 2.12132034356, 1e-9) && Near(o_1.x, 1.70710678118, 1e-9) && Near(o_1.y, 1.29289321881, 1e-9) && Near(o0.x, 1) && Near(o0.y, 2), "line 3, line -1 and line 0 of DIAG");
    s12::PatLine l90;
    l90.angle_deg = 90;
    l90.dx = 1;
    l90.dy = 1;
    const c2::P2 s90 = s12::PatStep(l90);
    s12::PatLine l0;
    l0.dx = 0.5;
    l0.dy = 0.25;
    const c2::P2 s0 = s12::PatStep(l0);
    d8test::Check(Near(s90.x, -1) && Near(s90.y, 1) && Near(s0.x, 0.5) && Near(s0.y, 0.25), "90 degrees, (1,1): (-1,1); 0 degrees, (0.5,0.25): (0.5,0.25)");
  }

  // library files along the support paths
  std::map<std::string, std::string> files = {
      {"/home/u/support/dino8iso.lin", "*METRIC,m\nA,5,-2\n"},
      {"/site/lib/dino8.lin", lin_a},
      {"/site/lib/dino8.pat", pat_text},
      {"/shared/dino8.lin", lin_b},
      {"/shared/dino8iso.pat", "*ISOPAT\n0,0,0,0,5\n"},
  };
  auto read = [&](const std::string& p, std::string& t) {
    const auto it = files.find(p);
    if (it == files.end()) return false;
    t = it->second;
    return true;
  };
  const std::vector<std::string> paths = {"/home/u/support", "/site/lib/", "/shared"};
  {
    const s12::LibraryFile f = s12::FindLibrary(paths, "lin", false, read);
    d8test::Check(f.found && f.path == "/site/lib/dino8.lin" && f.text == lin_a, "inch drawing: the first directory with dino8.lin is /site/lib (the metric file in the first directory is not used); a trailing slash is fine");
    const s12::LibraryFile m = s12::FindLibrary(paths, "lin", true, read);
    d8test::Check(m.found && m.path == "/home/u/support/dino8iso.lin" && m.text == "*METRIC,m\nA,5,-2\n", "metric drawing: dino8iso.lin of the first directory");
    const s12::LibraryFile p = s12::FindLibrary(paths, "pat", true, read);
    d8test::Check(p.found && p.path == "/shared/dino8iso.pat", "metric pattern file: found in the third directory");
    d8test::Check(!s12::FindLibrary(paths, "pat", false, read).path.empty() && s12::FindLibrary(paths, "pat", false, read).path == "/site/lib/dino8.pat", "inch pattern file: /site/lib/dino8.pat");
    d8test::Check(!s12::FindLibrary({"/nowhere", ""}, "lin", false, read).found && !s12::FindLibrary({}, "lin", false, read).found && !s12::FindLibrary(paths, "shx", false, read).found, "no file along the paths, no paths, another extension: not found");
    d8test::Check(s12::FindLibrary({"/shared", "/site/lib"}, "lin", false, read).path == "/shared/dino8.lin", "the order of the support paths decides: /shared first gives its dino8.lin");
  }
  {
    c2::sv::Store inch(false);
    const s12::Libraries l = s12::LoadLibraries(inch, paths, read);
    d8test::Check(l.lin_file.path == "/site/lib/dino8.lin" && l.pat_file.path == "/site/lib/dino8.pat", "MEASUREMENT 0 loads the inch files");
    d8test::Check(l.linetypes.size() == 1 && l.linetypes[0].name == "ONE" && l.patterns.size() == 4 && l.patterns[0].name == "DIAG",
                  "the linetype ONE and four patterns are offered; the linetype TWO of a later file is not added");
    c2::sv::Store metric(true);
    const s12::Libraries m = s12::LoadLibraries(metric, paths, read);
    d8test::Check(m.lin_file.path == "/home/u/support/dino8iso.lin" && m.pat_file.path == "/shared/dino8iso.pat" && m.linetypes.size() == 1 && m.linetypes[0].name == "METRIC" && m.patterns.size() == 1 && m.patterns[0].name == "ISOPAT",
                  "MEASUREMENT 1 loads the metric files from their own directories");
    c2::sv::Store inch2(true);
    inch2.SetText("MEASUREMENT", "0");
    d8test::Check(s12::LoadLibraries(inch2, paths, read).lin_file.path == "/site/lib/dino8.lin", "setting MEASUREMENT to 0 on a metric drawing switches to the inch file");
    const s12::Libraries none = s12::LoadLibraries(inch, {"/nowhere"}, read);
    d8test::Check(!none.lin_file.found && !none.pat_file.found && none.linetypes.empty() && none.patterns.empty(), "no library file: nothing is offered");
  }
}

}  // namespace
