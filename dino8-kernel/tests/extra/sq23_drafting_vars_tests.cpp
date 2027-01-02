// SQ23 drafting: ERHIGHLIGHT, TEXTOUTPUTFILEFORMAT and the equal X and Y snap spacing (cad2d_sq23_vars.h, cad2d_sysvars.h).
// Rows: D8-AUTOCAD-CENSUS-0342 (ERHIGHLIGHT: highlights the reference in the references palette on selection), D8-AUTOCAD-CENSUS-0564 (TEXTOUTPUTFILEFORMAT: the Unicode
// format of log files), D8-AUTOCAD-CENSUS-0982 (Equal X and Y spacing: keeps the snap intervals equal).
// Oracle: the Unicode standard for the encodings (UTF-8 bytes of a code point, UTF-16 units and surrogate pairs v = cp - 0x10000: high 0xD800 + (v >> 10), low 0xDC00 + (v & 0x3FF),
// the byte order marks EF BB BF, FF FE and FE FF) worked out by hand below, and plain arithmetic on the spacing values.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq23_vars.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::cad2d;
using namespace dino8::kernel::cad2d::sq23;
namespace sv = dino8::kernel::cad2d::sv;

bool Near(double a, double b, double t = 1e-12) { return std::fabs(a - b) <= t; }

D8_EXTRA_TEST(Sq23ErhighlightHighlightsPickedReferences) {
  sv::Store s(false);
  const sv::Def* d = sv::Find("erhighlight");
  d8test::Check(d != nullptr && Near(s.Num("ERHIGHLIGHT"), 1) && !d->drawing && !d->readonly, "ERHIGHLIGHT is found in any case, starts at 1, belongs to the user's settings (not the drawing) and can be set");
  // Pick: an object of the reference A, one of the drawing, one of B, another of A, and an object of the drawing again: A and B, once each, in the order first picked.
  const std::vector<PickedObject> picked{{"A"}, {""}, {"B"}, {"A"}, {""}};
  std::vector<std::string> h = HighlightedReferences(s, picked);
  d8test::Check(h == std::vector<std::string>({"A", "B"}), "ERHIGHLIGHT 1: the references A and B are highlighted, each once, in the order first picked");
  d8test::Check(HighlightedReferences(s, {{""}, {""}}).empty() && HighlightedReferences(s, {}).empty(), "objects of the drawing alone, or nothing picked, highlight nothing");
  d8test::Check(HighlightedReferences(s, {{"B"}, {"A"}}) == std::vector<std::string>({"B", "A"}) && HighlightedReferences(s, {{"a"}, {"A"}}).size() == 2, "the order of picking is kept, and names are compared as written");
  // 0: nothing is highlighted, whatever is picked; and 1 again.
  d8test::Check(s.SetNumber("ERHIGHLIGHT", 0) == sv::Res::Ok && HighlightedReferences(s, picked).empty(), "ERHIGHLIGHT 0: nothing is highlighted");
  d8test::Check(s.SetText("ERHIGHLIGHT", "1") == sv::Res::Ok && HighlightedReferences(s, picked).size() == 2, "set to 1 again: highlighted");
  // Values: only 0 and 1.
  d8test::Check(s.SetNumber("ERHIGHLIGHT", 2) == sv::Res::OutOfRange && s.SetNumber("ERHIGHLIGHT", -1) == sv::Res::OutOfRange && s.SetNumber("ERHIGHLIGHT", 0.5) != sv::Res::Ok && s.SetText("ERHIGHLIGHT", "yes") == sv::Res::BadType && Near(s.Num("ERHIGHLIGHT"), 1),
                "2, -1, 0.5 and a word are refused and leave 1");
}

D8_EXTRA_TEST(Sq23TextoutputfileformatEncodesLogText) {
  sv::Store s(false);
  const sv::Def* d = sv::Find("textoutputfileformat");
  d8test::Check(d != nullptr && Near(s.Num("TEXTOUTPUTFILEFORMAT"), 0) && !d->drawing, "TEXTOUTPUTFILEFORMAT starts at 0 and belongs to the user's settings");
  // The text A, e-acute (U+00E9), euro sign (U+20AC), grinning face (U+1F600). UTF-8: 41 / C3 A9 / E2 82 AC / F0 9F 98 80.
  // UTF-16: 0041 00E9 20AC and the pair: v = 0xF600; high 0xD800 + 0x3D = 0xD83D, low 0xDC00 + 0x200 = 0xDE00.
  const std::string text = "A\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80";
  d8test::Check(EncodeLogText(s, text) == "A\xE9??", "0: one byte per character, E9 for e-acute, '?' for the euro sign and for the face");
  d8test::Check(EncodeLogText(s, "plain") == "plain" && EncodeLogText(s, "") == "", "0: plain text stays, empty text is empty (no mark)");
  s.SetNumber("TEXTOUTPUTFILEFORMAT", 1);
  d8test::Check(EncodeLogText(s, text) == std::string("\xEF\xBB\xBF") + text, "1: UTF-8 with the mark EF BB BF");
  d8test::Check(EncodeLogText(s, "") == "\xEF\xBB\xBF", "1: empty text is the mark alone");
  s.SetNumber("TEXTOUTPUTFILEFORMAT", 2);
  d8test::Check(EncodeLogText(s, text) == std::string("\xFF\xFE" "\x41\x00" "\xE9\x00" "\xAC\x20" "\x3D\xD8\x00\xDE", 2 + 2 + 2 + 2 + 4), "2: UTF-16 little endian: FF FE, 41 00, E9 00, AC 20, 3D D8 00 DE");
  d8test::Check(EncodeLogText(s, "") == "\xFF\xFE", "2: empty text is the mark alone");
  s.SetNumber("TEXTOUTPUTFILEFORMAT", 3);
  d8test::Check(EncodeLogText(s, text) == std::string("\xFE\xFF" "\x00\x41" "\x00\xE9" "\x20\xAC" "\xD8\x3D\xDE\x00", 2 + 2 + 2 + 2 + 4), "3: UTF-16 big endian: FE FF, 00 41, 00 E9, 20 AC, D8 3D DE 00");
  // The edges of the UTF-8 ranges: U+0080 is C2 80 (two bytes, not one 80), U+07FF is DF BF, U+0800 is E0 A0 80, U+FFFF is EF BF BF, U+10000 is F0 90 80 80, U+7F is the single byte 7F.
  // In UTF-16 (little endian): 80 00, FF 07, 00 08, FF FF, and the pair D800 DC00 = 00 D8 00 DC, 7F 00.
  const std::string edges = "\x7F\xC2\x80\xDF\xBF\xE0\xA0\x80\xEF\xBF\xBF\xF0\x90\x80\x80";
  s.SetNumber("TEXTOUTPUTFILEFORMAT", 1);
  d8test::Check(EncodeLogText(s, edges) == std::string("\xEF\xBB\xBF") + edges, "1: the range edges U+7F, U+80, U+7FF, U+800, U+FFFF and U+10000 come out as they went in");
  s.SetNumber("TEXTOUTPUTFILEFORMAT", 2);
  d8test::Check(EncodeLogText(s, edges) == std::string("\xFF\xFE" "\x7F\x00" "\x80\x00" "\xFF\x07" "\x00\x08" "\xFF\xFF" "\x00\xD8\x00\xDC", 2 + 2 * 5 + 4), "2: the same edges in UTF-16 little endian");
  s.SetNumber("TEXTOUTPUTFILEFORMAT", 3);
  // A line break is a character like another one: 0A (UTF-16: 000A).
  d8test::Check(EncodeLogText(s, "\n") == std::string("\xFE\xFF\x00\x0A", 4), "3: a line feed is 00 0A");
  s.SetNumber("TEXTOUTPUTFILEFORMAT", 2);
  d8test::Check(EncodeLogText(s, "\n") == std::string("\xFF\xFE\x0A\x00", 4), "2: a line feed is 0A 00");
  // Text that is not valid UTF-8 gives U+FFFD (EF BF BD in UTF-8, FD FF in UTF-16 LE, '?' in one byte): a cut-off two-byte start, an overlong C0 80 (two bad bytes),
  // an encoded surrogate ED A0 80 (three bad bytes) and a cut-off four-byte start after x (three bad bytes).
  s.SetNumber("TEXTOUTPUTFILEFORMAT", 1);
  const std::string bom = "\xEF\xBB\xBF", rep = "\xEF\xBF\xBD";
  d8test::Check(EncodeLogText(s, "\xC3") == bom + rep && EncodeLogText(s, "\xC0\x80") == bom + rep + rep && EncodeLogText(s, "\xED\xA0\x80") == bom + rep + rep + rep && EncodeLogText(s, "x\xF0\x9F\x98") == bom + "x" + rep + rep + rep,
                "1: malformed bytes are U+FFFD, one for each byte that cannot be read");
  s.SetNumber("TEXTOUTPUTFILEFORMAT", 0);
  d8test::Check(EncodeLogText(s, "a\xC3") == "a?", "0: a malformed byte is '?'");
  // Values 0 to 3 only.
  d8test::Check(s.SetNumber("TEXTOUTPUTFILEFORMAT", 4) == sv::Res::OutOfRange && s.SetNumber("TEXTOUTPUTFILEFORMAT", -1) == sv::Res::OutOfRange && s.SetNumber("TEXTOUTPUTFILEFORMAT", 1.5) != sv::Res::Ok && Near(s.Num("TEXTOUTPUTFILEFORMAT"), 0),
                "4, -1 and 1.5 are refused and leave 0");
  d8test::Check(s.SetText("TEXTOUTPUTFILEFORMAT", "3") == sv::Res::Ok && Near(s.Num("TEXTOUTPUTFILEFORMAT"), 3), "text 3 is read");
}

D8_EXTRA_TEST(Sq23EqualXYSnapSpacingKeepsTheIntervalsEqual) {
  sv::Store s(false), m(true);
  SnapSpacing sp(s);
  double x = 0, y = 0;
  sp.Get(x, y);
  d8test::Check(!sp.Equal() && Near(x, 0.5) && Near(y, 0.5), "the start is 0.5 by 0.5 with the setting off");
  SnapSpacing spm(m);
  spm.Get(x, y);
  d8test::Check(Near(x, 10) && Near(y, 10), "a metric drawing starts at 10 by 10");
  // Off: X and Y are independent: X 2 gives (2,0.5); Y 3 gives (2,3).
  d8test::Check(sp.EnterX(2) && sp.EnterY(3), "X 2 and Y 3 are accepted with the setting off");
  sp.Get(x, y);
  d8test::Check(Near(x, 2) && Near(y, 3), "off: (2,3)");
  // Turning it on makes Y equal to X: (2,2).
  d8test::Check(sp.SetEqual(true) && sp.Equal(), "equal is switched on");
  sp.Get(x, y);
  d8test::Check(Near(x, 2) && Near(y, 2), "on: Y becomes X: (2,2)");
  // On: entering X sets both; entering Y sets both.
  d8test::Check(sp.EnterX(4), "X 4 is accepted");
  sp.Get(x, y);
  d8test::Check(Near(x, 4) && Near(y, 4), "on: X 4 gives (4,4)");
  d8test::Check(sp.EnterY(5), "Y 5 is accepted");
  sp.Get(x, y);
  d8test::Check(Near(x, 5) && Near(y, 5), "on: Y 5 gives (5,5)");
  // Off again: the values stay, and they are independent again: X 1 gives (1,5), then Y 2 gives (1,2).
  d8test::Check(sp.SetEqual(false) && !sp.Equal(), "equal is switched off");
  sp.Get(x, y);
  d8test::Check(Near(x, 5) && Near(y, 5), "switching off changes nothing: (5,5)");
  sp.EnterX(1);
  sp.Get(x, y);
  d8test::Check(Near(x, 1) && Near(y, 5), "off: X 1 gives (1,5)");
  sp.EnterY(2);
  sp.Get(x, y);
  d8test::Check(Near(x, 1) && Near(y, 2), "off: Y 2 gives (1,2)");
  // Refusals change nothing, with the setting on and off: 0, a negative number, not a number, infinity.
  sp.EnterX(3);
  d8test::Check(!sp.EnterX(0) && !sp.EnterY(0) && !sp.EnterX(-1) && !sp.EnterY(-1) && !sp.EnterX(std::nan("")) && !sp.EnterY(std::nan("")) && !sp.EnterX(INFINITY) && !sp.EnterY(INFINITY), "0, negative, NaN and infinity are refused");
  sp.Get(x, y);
  d8test::Check(Near(x, 3) && Near(y, 2), "nothing changed: (3,2)");
  sp.SetEqual(true);
  sp.Get(x, y);
  d8test::Check(Near(x, 3) && Near(y, 3) && !sp.EnterY(-2) && !sp.EnterX(0), "on: Y follows X (3,3); refusals leave it");
  sp.Get(x, y);
  d8test::Check(Near(x, 3) && Near(y, 3), "still (3,3)");
  // The grid spacing is a separate setting and never moves.
  double gx = 0, gy = 0;
  s.GetPoint("GRIDUNIT", gx, gy);
  d8test::Check(Near(gx, 0.5) && Near(gy, 0.5), "GRIDUNIT stays 0.5 by 0.5 through all of it");
  // Another drawing's spacing is not touched by this one's setting.
  spm.Get(x, y);
  d8test::Check(Near(x, 10) && Near(y, 10), "the metric drawing is still 10 by 10");
}

}  // namespace
