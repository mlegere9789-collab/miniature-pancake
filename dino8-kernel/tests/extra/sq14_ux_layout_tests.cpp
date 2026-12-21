// SQ14 ux squad: area split and join, page setup, virtual lists (ux_layout.h).
//
// Oracles: rectangles worked out by hand; the "areas tile the window" invariant is checked pixel by pixel by painting every area into a grid written here;
// paper sizes follow the ISO 216 halving rule written out in this file and the inch definition (25.4 mm); the visible rows follow
// the arithmetic of rows and pixels worked out in the comments.
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "dino8/kernel/ux_layout.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;

bool Same(const std::optional<AreaRect>& r, int x, int y, int w, int h) { return r && r->x == x && r->y == y && r->w == w && r->h == h; }

// Paints every area into a pixel grid; true when every pixel of the window is covered exactly once and no area is below the minimum side.
bool TilesWindow(const AreaLayout& l, int W, int H) {
  std::vector<int> grid(static_cast<size_t>(W) * H, 0);
  for (int id : l.Ids()) {
    const auto r = l.Rect(id);
    if (!r || r->w < AreaLayout::kMinSide || r->h < AreaLayout::kMinSide || r->x < 0 || r->y < 0 || r->x + r->w > W || r->y + r->h > H) return false;
    for (int y = r->y; y < r->y + r->h; ++y) for (int x = r->x; x < r->x + r->w; ++x) ++grid[static_cast<size_t>(y) * W + x];
  }
  for (int v : grid) if (v != 1) return false;
  return true;
}

// D8-BLENDER-CENSUS-1690: splitting an area horizontally (and vertically).
D8_EXTRA_TEST(Sq14UxAreaSplit) {
  AreaLayout l(800, 600);
  d8test::Check(l.Count() == 1 && Same(l.Rect(1), 0, 0, 800, 600) && l.Ids() == std::vector<int>({1}), "a window of 800 x 600 starts as one area, id 1, covering all of it");
  // Horizontal split at 200: the top part keeps the id and is 200 high, the new area below takes the rest.
  const int b = l.Split(1, SplitDirection::Horizontal, 200);
  d8test::Check(b == 2 && l.Count() == 2 && Same(l.Rect(1), 0, 0, 800, 200) && Same(l.Rect(2), 0, 200, 800, 400) && TilesWindow(l, 800, 600), "a horizontal split of area 1 at 200 gives area 1 = 0,0 800 x 200 and the new area 2 = 0,200 800 x 400");
  // Vertical split of the new area at 300.
  const int c = l.Split(2, SplitDirection::Vertical, 300);
  d8test::Check(c == 3 && Same(l.Rect(2), 0, 200, 300, 400) && Same(l.Rect(3), 300, 200, 500, 400) && Same(l.Rect(1), 0, 0, 800, 200) && TilesWindow(l, 800, 600), "a vertical split of area 2 at 300 gives area 2 = 0,200 300 x 400 and area 3 = 300,200 500 x 400; area 1 is untouched");
  // The directions differ: a vertical split of a fresh window.
  AreaLayout v(800, 600);
  d8test::Check(v.Split(1, SplitDirection::Vertical, 300) == 2 && Same(v.Rect(1), 0, 0, 300, 600) && Same(v.Rect(2), 300, 0, 500, 600), "control: a vertical split of 800 x 600 at 300 gives 300 x 600 and 500 x 600 side by side");
  // Minimum side 20: both parts must keep it.
  AreaLayout m(800, 600);
  const int before = static_cast<int>(m.Count());
  d8test::Check(m.Split(1, SplitDirection::Horizontal, 19) == 0 && m.Split(1, SplitDirection::Horizontal, 0) == 0 && m.Split(1, SplitDirection::Horizontal, -5) == 0 && m.Split(1, SplitDirection::Horizontal, 581) == 0 && m.Split(1, SplitDirection::Horizontal, 600) == 0 && m.Split(1, SplitDirection::Horizontal, 700) == 0 && static_cast<int>(m.Count()) == before && Same(m.Rect(1), 0, 0, 800, 600), "offsets 19, 0, -5, 581 (leaves 19), 600 and 700 are refused for a 600 high area and change nothing");
  d8test::Check(m.Split(1, SplitDirection::Horizontal, 20) == 2 && Same(m.Rect(1), 0, 0, 800, 20) && Same(m.Rect(2), 0, 20, 800, 580), "offset 20 is allowed: parts 20 and 580 high");
  d8test::Check(m.Split(2, SplitDirection::Horizontal, 560) == 3 && Same(m.Rect(2), 0, 20, 800, 560) && Same(m.Rect(3), 0, 580, 800, 20) && m.Split(2, SplitDirection::Horizontal, 541) == 0 && m.Split(2, SplitDirection::Vertical, 780) == 3 + 1 && m.Split(2, SplitDirection::Vertical, 781) == 0, "the second part may also be exactly 20: 560 leaves 20; a vertical split of the 800 wide area 2 at 780 leaves 20 (new area 4), and 781 is then beyond the 780 wide area");
  d8test::Check(m.Split(99, SplitDirection::Horizontal, 100) == 0 && m.Split(0, SplitDirection::Vertical, 100) == 0 && !m.Rect(99) && !m.Rect(0), "an unknown id cannot be split and has no rectangle");
  d8test::Check(TilesWindow(m, 800, 600), "after those splits the areas still tile the window");
  AreaLayout tiny(5, 5);
  d8test::Check(Same(tiny.Rect(1), 0, 0, 20, 20) && tiny.Split(1, SplitDirection::Horizontal, 10) == 0, "a window smaller than 20 is raised to 20 x 20 and cannot be split");
  // A pseudo-random series of splits and joins always leaves a tiling: a simple linear congruential generator written here.
  AreaLayout r(1000, 700);
  std::uint32_t s = 12345;
  auto next = [&s](int n) { s = s * 1664525u + 1013904223u; return static_cast<int>((s >> 8) % static_cast<std::uint32_t>(n)); };
  bool ok = true;
  for (int step = 0; step < 300 && ok; ++step) {
    const std::vector<int> ids = r.Ids();
    const int id = ids[static_cast<size_t>(next(static_cast<int>(ids.size())))];
    if (next(3) != 0) {
      const auto rect = r.Rect(id);
      const SplitDirection d = next(2) ? SplitDirection::Horizontal : SplitDirection::Vertical;
      const int span = d == SplitDirection::Horizontal ? rect->h : rect->w;
      r.Split(id, d, 1 + next(span));
    } else {
      r.Join(id, ids[static_cast<size_t>(next(static_cast<int>(ids.size())))]);
    }
    ok = TilesWindow(r, 1000, 700);
  }
  d8test::Check(ok && r.Count() > 1, "300 pseudo-random splits and joins always leave every pixel of a 1000 x 700 window in exactly one area, none below 20 wide or high");
}

// D8-BLENDER-CENSUS-0029: joining two areas.
D8_EXTRA_TEST(Sq14UxAreaJoin) {
  AreaLayout l(800, 600);
  l.Split(1, SplitDirection::Horizontal, 200);   // 1 above, 2 below
  d8test::Check(l.Join(1, 2) && l.Count() == 1 && Same(l.Rect(1), 0, 0, 800, 600) && !l.Rect(2), "joining the two stacked areas gives one area 800 x 600 that keeps the id 1");
  AreaLayout k(800, 600);
  k.Split(1, SplitDirection::Horizontal, 200);
  d8test::Check(k.Join(2, 1) && Same(k.Rect(2), 0, 0, 800, 600) && !k.Rect(1) && k.Ids() == std::vector<int>({2}), "joining the other way round keeps id 2 and removes 1: the area is 800 x 600 from 0,0");
  // Side by side.
  AreaLayout s(800, 600);
  s.Split(1, SplitDirection::Vertical, 300);
  d8test::Check(s.Join(2, 1) && Same(s.Rect(2), 0, 0, 800, 600) && s.Count() == 1, "two areas side by side join into one");
  // Three areas: 1 on top (0,0,800,200), 2 bottom left (0,200,300,400), 3 bottom right (300,200,500,400).
  AreaLayout t(800, 600);
  t.Split(1, SplitDirection::Horizontal, 200);
  t.Split(2, SplitDirection::Vertical, 300);
  d8test::Check(!t.Join(1, 2) && !t.Join(2, 1) && !t.Join(1, 3) && !t.Join(3, 1) && t.Count() == 3 && Same(t.Rect(1), 0, 0, 800, 200) && Same(t.Rect(2), 0, 200, 300, 400) && Same(t.Rect(3), 300, 200, 500, 400), "area 1 shares only part of a side with 2 and with 3 (widths 800 against 300 and 500): both joins are refused, in both orders, and nothing changes");
  d8test::Check(t.Join(2, 3) && Same(t.Rect(2), 0, 200, 800, 400) && !t.Rect(3) && t.Count() == 2, "areas 2 and 3 share a whole side (same y and height, touching): they join into 0,200 800 x 400");
  d8test::Check(t.Join(1, 2) && Same(t.Rect(1), 0, 0, 800, 600) && t.Count() == 1, "after that area 1 and the merged area share a whole side and join into the full window");
  // Not touching: three stacked rows 1 (0..200), 2 (200..400), 3 (400..600): 1 and 3 have the same x and width but another area lies between.
  AreaLayout g(800, 600);
  g.Split(1, SplitDirection::Horizontal, 200);
  g.Split(2, SplitDirection::Horizontal, 200);   // 2 = 200..400, 3 = 400..600
  d8test::Check(!g.Join(1, 3) && !g.Join(3, 1) && g.Count() == 3 && g.Join(1, 2) && Same(g.Rect(1), 0, 0, 800, 400), "rows 1 and 3 do not touch, so they cannot be joined; 1 and 2 can");
  // Corner contact only: a 2 x 2 grid. 1 = top left, 2 = bottom left, 3 = top right (split of 1 vertically), 4 = bottom right.
  AreaLayout q(800, 600);
  q.Split(1, SplitDirection::Horizontal, 300);   // 1 top, 2 bottom
  q.Split(1, SplitDirection::Vertical, 400);     // 1 top left, 3 top right
  q.Split(2, SplitDirection::Vertical, 400);     // 2 bottom left, 4 bottom right
  d8test::Check(Same(q.Rect(1), 0, 0, 400, 300) && Same(q.Rect(3), 400, 0, 400, 300) && Same(q.Rect(2), 0, 300, 400, 300) && Same(q.Rect(4), 400, 300, 400, 300), "setup: a 2 x 2 grid");
  d8test::Check(!q.Join(1, 4) && !q.Join(4, 1) && !q.Join(2, 3) && !q.Join(3, 2) && q.Count() == 4, "areas that only meet at a corner cannot be joined");
  d8test::Check(q.Join(1, 3) && Same(q.Rect(1), 0, 0, 800, 300) && q.Join(2, 4) && Same(q.Rect(2), 0, 300, 800, 300) && q.Join(2, 1) && Same(q.Rect(2), 0, 0, 800, 600), "neighbours in the grid join pairwise into rows and then into the window");
  // Misaligned: left column split at a different height than the right column.
  AreaLayout w(800, 600);
  w.Split(1, SplitDirection::Vertical, 400);     // 1 left, 2 right
  w.Split(1, SplitDirection::Horizontal, 200);   // 1 left top 400 x 200, 3 left bottom 400 x 400
  d8test::Check(!w.Join(3, 2) && !w.Join(1, 2) && w.Join(1, 3) && Same(w.Rect(1), 0, 0, 400, 600), "the right column (400 x 600) shares only part of a side with each left part: refused; the two left parts join");
  // Same id, unknown ids.
  AreaLayout u(800, 600);
  u.Split(1, SplitDirection::Horizontal, 200);
  d8test::Check(!u.Join(1, 1) && !u.Join(1, 9) && !u.Join(9, 1) && !u.Join(0, 0) && !u.Join(9, 2) && !u.Join(2, 9) && !u.Join(0, 2) && !u.Join(1, 0) && u.Count() == 2 && Same(u.Rect(1), 0, 0, 800, 200) && Same(u.Rect(2), 0, 200, 800, 400), "joining an area with itself or with an unknown id (also when the other one is a neighbour) is refused and changes nothing");
  // Ids of removed areas are not used again.
  AreaLayout v(800, 600);
  v.Split(1, SplitDirection::Horizontal, 200);   // 2
  v.Join(1, 2);
  d8test::Check(v.Split(1, SplitDirection::Horizontal, 100) == 3 && v.Ids() == std::vector<int>({1, 3}), "after 2 was removed the next new area is 3");
  d8test::Check(TilesWindow(v, 800, 600) && TilesWindow(t, 800, 600) && TilesWindow(q, 800, 600), "the areas tile the window after joins too");
}

// D8-ARCHICAD-CENSUS-0011: paper size and orientation of the page setup.
D8_EXTRA_TEST(Sq14UxPageSetupPaperAndOrientation) {
  // ISO 216: A0 is 841 x 1189 mm; each next size is half the long side, rounded down, by the old short side.
  double w = 841, h = 1189;
  bool iso = true;
  const PaperSize a[] = {PaperSize::A0, PaperSize::A1, PaperSize::A2, PaperSize::A3, PaperSize::A4, PaperSize::A5};
  for (PaperSize p : a) {
    const auto mm = PaperMillimetres(p);
    if (mm.first != w || mm.second != h) iso = false;
    const double nw = std::floor(h / 2.0);
    h = w;
    w = nw;
  }
  d8test::Check(iso, "A0 to A5 follow the ISO 216 halving rule from A0 = 841 x 1189 mm");
  d8test::Check(PaperMillimetres(PaperSize::A4).first == 210 && PaperMillimetres(PaperSize::A4).second == 297 && PaperMillimetres(PaperSize::A3).first == 297 && PaperMillimetres(PaperSize::A3).second == 420, "A4 is 210 x 297 mm and A3 297 x 420 mm");
  const double a0 = PaperMillimetres(PaperSize::A0).first * PaperMillimetres(PaperSize::A0).second;
  const double ratio = PaperMillimetres(PaperSize::A0).second / PaperMillimetres(PaperSize::A0).first;
  d8test::Check(std::fabs(a0 / 1e6 - 1.0) < 1e-3 && std::fabs(ratio - std::sqrt(2.0)) < 1e-3, "A0 is one square metre and its sides are in the ratio of the square root of 2, to 0.1 %");
  // Inch sizes: 8.5 x 11, 8.5 x 14 and 11 x 17 inches of 25.4 mm.
  const auto let = PaperMillimetres(PaperSize::Letter), leg = PaperMillimetres(PaperSize::Legal), tab = PaperMillimetres(PaperSize::Tabloid);
  d8test::Check(std::fabs(let.first - 8.5 * 25.4) < 1e-9 && std::fabs(let.second - 11 * 25.4) < 1e-9 && std::fabs(leg.first - 8.5 * 25.4) < 1e-9 && std::fabs(leg.second - 14 * 25.4) < 1e-9 && std::fabs(tab.first - 11 * 25.4) < 1e-9 && std::fabs(tab.second - 17 * 25.4) < 1e-9, "Letter is 8.5 x 11 in, Legal 8.5 x 14 in, Tabloid 11 x 17 in (25.4 mm to the inch)");
  // Names.
  PaperSize p = PaperSize::A4;
  d8test::Check(ParsePaper("a3", p) && p == PaperSize::A3 && ParsePaper("  LETTER ", p) && p == PaperSize::Letter && ParsePaper("Tabloid", p) && p == PaperSize::Tabloid && !ParsePaper("A6", p) && !ParsePaper("", p) && !ParsePaper("A 4", p) && p == PaperSize::Tabloid && std::string(PaperName(PaperSize::Legal)) == "Legal" && std::string(PaperName(PaperSize::A0)) == "A0", "paper names are read in any letter case with blanks around; A6 and the empty text are unknown");
  // Defaults and orientation.
  PageSetup s;
  d8test::Check(s.Paper() == PaperSize::A4 && s.GetOrientation() == Orientation::Portrait && s.SheetMillimetres() == std::make_pair(210.0, 297.0), "the default is A4 portrait, 210 x 297");
  s.SetOrientation(Orientation::Landscape);
  d8test::Check(s.SheetMillimetres() == std::make_pair(297.0, 210.0), "landscape swaps the sides: 297 x 210");
  s.SetPaper(PaperSize::Letter);
  d8test::Check(std::fabs(s.SheetMillimetres().first - 279.4) < 1e-9 && std::fabs(s.SheetMillimetres().second - 215.9) < 1e-9, "Letter landscape is 279.4 x 215.9 mm");
  // Printable area: A4 portrait with margins left 10, top 15, right 20, bottom 25 is at 10,15 and 180 x 257; landscape 267 x 170.
  PageSetup m;
  d8test::Check(m.SetMargins({10, 15, 20, 25}), "margins 10, 15, 20, 25 are accepted on A4");
  PageSetup::Printable pa = m.PrintableArea();
  d8test::Check(pa.x == 10 && pa.y == 15 && pa.w == 180 && pa.h == 257, "A4 portrait with margins 10, 15, 20, 25 prints in 180 x 257 at 10,15");
  m.SetOrientation(Orientation::Landscape);
  pa = m.PrintableArea();
  d8test::Check(pa.x == 10 && pa.y == 15 && pa.w == 267 && pa.h == 170, "the same margins on landscape A4 leave 267 x 170");
  PageSetup z;
  pa = z.PrintableArea();
  d8test::Check(pa.x == 0 && pa.y == 0 && pa.w == 210 && pa.h == 297, "without margins the whole sheet prints");
  // Margin limits (A4 portrait 210 x 297).
  PageSetup lim;
  d8test::Check(!lim.SetMargins({-1, 0, 0, 0}) && !lim.SetMargins({0, 0, 0, -0.5}) && !lim.SetMargins({std::nan(""), 0, 0, 0}) && !lim.SetMargins({105, 0, 105, 0}) && !lim.SetMargins({0, 150, 0, 147}) && lim.GetMargins().left == 0 && lim.GetMargins().top == 0, "negative and NaN margins, left + right = 210 and top + bottom = 297 are refused and change nothing");
  d8test::Check(lim.SetMargins({104.9, 148.4, 105, 148.5}) && lim.SetMargins({0, 0, 0, 0}) && lim.GetMargins().right == 0, "104.9 + 105 and 148.4 + 148.5 leave a sliver: accepted; zero margins are accepted");
  // Switching to a smaller paper clears margins that no longer fit.
  PageSetup n;
  n.SetPaper(PaperSize::A3);
  n.SetMargins({200, 10, 10, 10});
  n.SetPaper(PaperSize::A5);
  n.Normalise();
  d8test::Check(n.GetMargins().left == 0 && n.GetMargins().top == 0 && n.PrintableArea().w == 148, "margins of 200 on A3 do not fit A5 (148 wide): Normalise clears them to 0");
  PageSetup edge;
  edge.SetMargins({74, 0, 74, 0});   // 148 mm of margin: leaves a 62 mm strip on A4 (210 wide), none on A5 (148 wide)
  edge.SetPaper(PaperSize::A5);
  edge.Normalise();
  d8test::Check(edge.GetMargins().left == 0 && edge.GetMargins().right == 0 && edge.PrintableArea().w == 148, "margins that add up to exactly the sheet width leave no printable area and are cleared too (74 + 74 on A5)");
  PageSetup tall;
  tall.SetPaper(PaperSize::A3);
  tall.SetMargins({0, 100, 0, 100});   // 200 mm of 420: fine; on landscape A5 (148 high) it is too much
  tall.SetPaper(PaperSize::A5);
  tall.SetOrientation(Orientation::Landscape);
  tall.Normalise();
  d8test::Check(tall.GetMargins().top == 0 && tall.GetMargins().bottom == 0 && tall.PrintableArea().h == 148, "top and bottom margins that add up to more than the sheet height are cleared (100 + 100 on landscape A5, 148 high)");
  PageSetup tall_edge;
  tall_edge.SetMargins({0, 100, 0, 110});   // 210 of 297 on A4
  tall_edge.SetPaper(PaperSize::A5);        // 210 high: exactly used up
  tall_edge.Normalise();
  d8test::Check(tall_edge.GetMargins().top == 0 && tall_edge.GetMargins().bottom == 0 && tall_edge.PrintableArea().h == 210, "vertical margins that add up to exactly the sheet height are cleared too (100 + 110 on A5)");
  PageSetup keep;
  keep.SetMargins({5, 5, 5, 5});
  keep.SetPaper(PaperSize::A3);
  keep.Normalise();
  d8test::Check(keep.GetMargins().left == 5 && keep.PrintableArea().w == 287, "margins that still fit are kept (A3: 297 - 10 = 287)");
  // Text round trip.
  PageSetup t;
  t.SetPaper(PaperSize::Tabloid);
  t.SetOrientation(Orientation::Landscape);
  t.SetMargins({6.35, 12.7, 6.35, 0.1});
  const std::string text = t.ToText();
  d8test::Check(text == "paper=Tabloid\norientation=landscape\nmargins=6.35,12.7,6.35,0.1\n", "the setup is written as three lines: paper, orientation, margins");
  PageSetup back;
  d8test::Check(PageSetup::FromText(text, back) && back.Paper() == PaperSize::Tabloid && back.GetOrientation() == Orientation::Landscape && back.GetMargins().left == 6.35 && back.GetMargins().top == 12.7 && back.GetMargins().bottom == 0.1, "the text reads back to the same setup");
  PageSetup lc;
  d8test::Check(PageSetup::FromText("paper=a4\norientation=LANDSCAPE\nmargins= 1 , 2 ,3,4 \n", lc) && lc.Paper() == PaperSize::A4 && lc.GetOrientation() == Orientation::Landscape && lc.GetMargins().top == 2 && lc.GetMargins().bottom == 4, "the paper and orientation words are read in any letter case and blanks around the margin numbers are ignored");
  PageSetup ws;
  d8test::Check(PageSetup::FromText("  paper=A4 \n   \n\n orientation=portrait\nmargins=0,0,0,0 \n\n", ws) && ws.Paper() == PaperSize::A4 && ws.GetOrientation() == Orientation::Portrait, "blanks around lines and blank or blank-only lines between them are ignored");
  PageSetup keepme;
  keepme.SetPaper(PaperSize::A2);
  d8test::Check(!PageSetup::FromText("paper=A4\norientation=portrait\n", keepme) && !PageSetup::FromText("paper=A4\norientation=portrait\nmargins=1,2,3\n", keepme) && !PageSetup::FromText("paper=A4\npaper=A4\norientation=portrait\nmargins=0,0,0,0\n", keepme) && !PageSetup::FromText("paper=A4\nbogus\norientation=portrait\nmargins=0,0,0,0\n", keepme) && !PageSetup::FromText("paper=A4\norientation=portrait\norientation=portrait\nmargins=0,0,0,0\n", keepme) && !PageSetup::FromText("paper=A4\norientation=portrait\nmargins=0,0,0,0\nmargins=1,1,1,1\n", keepme) && !PageSetup::FromText("paper=A9\norientation=portrait\nmargins=0,0,0,0\n", keepme) && !PageSetup::FromText("paper=A4\norientation=sideways\nmargins=0,0,0,0\n", keepme) && !PageSetup::FromText("paper=A4\norientation=portrait\nmargins=-1,0,0,0\n", keepme) && !PageSetup::FromText("paper=A4\norientation=portrait\nmargins=0,0,0,0\nfoo=1\n", keepme) && !PageSetup::FromText("paper=A5\norientation=portrait\nmargins=100,0,100,0\n", keepme) && keepme.Paper() == PaperSize::A2, "text with a missing, repeated or invalid line, a bad margin list, an unknown key or margins that do not fit is refused and leaves the setup alone");
}

// D8-AUTOCAD-PAIN-0006: a virtual list draws only the visible rows and redraws only the rows that changed.
D8_EXTRA_TEST(Sq14UxVirtualLayerList) {
  // 1,000,000 rows of 20 px in a 400 px window with 2 rows of overscan.
  const VirtualList big(1000000, 20, 400, 2);
  auto r = big.Visible(0);
  d8test::Check(r.first == 0 && r.last == 22, "at the top rows 0 to 19 are in the window; two more below make 0 .. 22");
  r = big.Visible(10000);   // first row 500, one past the last row ceil(10400 / 20) = 520
  d8test::Check(r.first == 498 && r.last == 522, "scrolled 10000 px (row 500 at the top) rows 500 .. 519 show, 498 .. 521 are drawn");
  r = big.Visible(10010);   // first row 500; ceil(10410 / 20) = 521
  d8test::Check(r.first == 498 && r.last == 523, "scrolled 10010 px the window straddles row 520: 498 .. 522 are drawn");
  d8test::Check(big.MaxScroll() == 19999600, "the largest scroll is 1,000,000 x 20 - 400 = 19,999,600");
  r = big.Visible(1000000000000LL);
  d8test::Check(r.first == 999978 && r.last == 1000000, "scrolled far past the end the list stops at its end: rows 999978 .. 999999 are drawn");
  r = big.Visible(-500);
  d8test::Check(r.first == 0 && r.last == 22, "a negative scroll is the top");
  // The number of rows drawn does not depend on the length of the list.
  const VirtualList small(1000, 20, 400, 2), huge(1000000000, 20, 400, 2);
  const auto a = small.Visible(5000), b = big.Visible(5000), c = huge.Visible(5000);
  d8test::Check(a.last - a.first == 24 && b.last - b.first == 24 && c.last - c.first == 24 && c.first == 248, "1,000, 1,000,000 and 1,000,000,000 rows all draw 24 rows at 5000 px (rows 248 .. 271)");
  // Short list: no scrolling.
  const VirtualList shortlist(5, 20, 400, 2);
  d8test::Check(shortlist.MaxScroll() == 0 && shortlist.Visible(0).first == 0 && shortlist.Visible(0).last == 5 && shortlist.Visible(777).last == 5 && shortlist.Visible(777).first == 0, "a 5 row list in a 400 px window draws rows 0 .. 4 whatever the scroll");
  // No overscan, empty window, bad numbers.
  const VirtualList plain(100, 20, 100, 0);
  d8test::Check(plain.Visible(940).first == 47 && plain.Visible(940).last == 52 && plain.Visible(0).first == 0 && plain.Visible(0).last == 5, "100 px window, no overscan: scrolled 940 px rows 47 .. 51, at the top rows 0 .. 4");
  const VirtualList closed(100, 20, 0, 0);
  d8test::Check(closed.Visible(0).first == closed.Visible(0).last && closed.Visible(40).first == closed.Visible(40).last, "a window of 0 px shows no rows");
  const VirtualList odd(10, 0, 5, -3);
  d8test::Check(odd.Visible(0).first == 0 && odd.Visible(0).last == 5 && odd.MaxScroll() == 5, "a row height below 1 is taken as 1 and a negative overscan as 0: 10 one-pixel rows, 5 px window, rows 0 .. 4");
  const VirtualList none(0, 20, 400, 2);
  d8test::Check(none.Visible(0).first == 0 && none.Visible(0).last == 0, "an empty list draws no rows");
  // Changed rows.
  using S = std::vector<std::string>;
  d8test::Check(VirtualList::ChangedRows(S{"a", "b", "c", "d"}, S{"a", "X", "c", "d", "e"}) == std::vector<int>({1, 4}), "changed rows: b -> X at 1 and the new row 4");
  d8test::Check(VirtualList::ChangedRows(S{"a", "b", "c", "d"}, S{"a", "b"}) == std::vector<int>({2, 3}) && VirtualList::ChangedRows(S{"a", "b"}, S{"a", "b"}).empty() && VirtualList::ChangedRows(S{}, S{}).empty() && VirtualList::ChangedRows(S{}, S{"x"}) == std::vector<int>({0}), "removed rows count as changed; equal lists have no changed rows; one new row in an empty list is row 0");
  // Redraw: only changed rows that are drawn.
  S before(100), after;
  for (int i = 0; i < 100; ++i) before[static_cast<size_t>(i)] = "layer " + std::to_string(i);
  after = before;
  after[3] = "renamed";
  after[50] = "renamed";
  after[95] = "renamed";
  d8test::Check(plain.RowsToRedraw(before, after, 940) == std::vector<int>({50}) && plain.RowsToRedraw(before, after, 0) == std::vector<int>({3}) && plain.RowsToRedraw(before, after, 1900) == std::vector<int>({95}), "100 layers, rows 3, 50 and 95 renamed: at the top only row 3 is redrawn, at 940 px only row 50, at the bottom only row 95");
  after[52] = "renamed";
  const VirtualList wide(100, 20, 100, 1);
  d8test::Check(plain.RowsToRedraw(before, after, 940) == std::vector<int>({50}) && wide.RowsToRedraw(before, after, 940) == std::vector<int>({50, 52}), "row 52 lies one row below the window (rows 47 .. 51): redrawn with an overscan of 1, not with 0");
  S shorter(before.begin(), before.begin() + 96);
  d8test::Check(plain.RowsToRedraw(before, shorter, 1900).empty() && plain.RowsToRedraw(before, before, 940).empty(), "rows that no longer exist are not redrawn (the old scroll of 1900 px is held to the 96 row list: rows 91 .. 95 show), and an unchanged list redraws nothing");
}

}  // namespace
