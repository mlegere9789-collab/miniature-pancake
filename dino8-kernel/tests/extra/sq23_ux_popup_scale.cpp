// SQ23 ux squad: popup menu placement and the custom drawing scale (ux_sq23.h).
//   D8-RHINO-PAIN-0071 popup menus inside the active monitor, laid out again when the displays change.
//   D8-REVIT-CENSUS-0961 custom scale ratio typed by the user.
//
// Oracle (popup): every expected rectangle is worked out by hand in the comments from the rule "open at the pointer, else open on the other side of it, else
// the nearest place that fits", and a property sweep checks the one thing a menu must never do, clip, with a separate reference that tries the two candidate
// positions in turn on each axis. Oracle (scale): ratio arithmetic by hand (1:50 makes a 5 m wall 0.1 m on paper, 1:37.5 makes 75 m 2 m) and the text
// round trip.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/ux_sq23.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;

bool Same(const std::optional<PopupRect>& r, int x, int y, int w, int h) { return r && r->x == x && r->y == y && r->w == w && r->h == h; }
bool Inside(const PopupRect& r, const PopupRect& m) { return r.x >= m.x && r.y >= m.y && r.x + r.w <= m.x + m.w && r.y + r.h <= m.y + m.h; }

// Reference for one axis: the first of the two candidate positions (at the point, ending at the point) that lies inside lo .. lo + len; else the nearest
// position inside.
int RefAxis(int a, int size, int lo, int len) {
  for (int c : {a, a - size}) if (c >= lo && c + size <= lo + len) return c;
  const int c = a + size > lo + len ? a - size : a;   // the side the rule tries last
  if (c < lo) return lo;
  if (c + size > lo + len) return lo + len - size;
  return c;
}

}  // namespace

D8_EXTRA_TEST(Sq23UxPopupStaysInsideTheActiveMonitor) {
  const PopupRect P{0, 0, 1920, 1080};
  // Fits at the pointer: the top left corner is the pointer. 100 + 300 <= 1920 and 200 + 400 <= 1080.
  d8test::Check(Same(PlacePopup(100, 200, 300, 400, P), 100, 200, 300, 400), "a popup that fits opens with its top left corner at the pointer");
  // Past the right edge (1700 + 300 = 2000 > 1920): opens to the left of the pointer, its right edge at 1700, so x = 1400.
  d8test::Check(Same(PlacePopup(1700, 200, 300, 400, P), 1400, 200, 300, 400), "past the right edge it opens to the left of the pointer (x = 1400)");
  // Past the bottom (900 + 400 = 1300 > 1080): opens above the pointer, its bottom edge at 900, so y = 500.
  d8test::Check(Same(PlacePopup(100, 900, 300, 400, P), 100, 500, 300, 400), "past the bottom it opens above the pointer (y = 500)");
  d8test::Check(Same(PlacePopup(1700, 900, 300, 400, P), 1400, 500, 300, 400), "past the corner it flips on both axes");
  // The edge itself is inside: 1620 + 300 = 1920 fits, 1621 + 300 = 1921 does not (then x = 1321); same for the bottom edge 780 + 300 = 1080 / 781.
  d8test::Check(Same(PlacePopup(1620, 0, 300, 100, P), 1620, 0, 300, 100) && Same(PlacePopup(1621, 0, 300, 100, P), 1321, 0, 300, 100), "ending exactly on the right edge fits; one pixel more flips to the left");
  d8test::Check(Same(PlacePopup(0, 780, 100, 300, P), 0, 780, 100, 300) && Same(PlacePopup(0, 781, 100, 300, P), 0, 481, 100, 300), "ending exactly on the bottom edge fits; one pixel more flips upwards");
  // After flipping it still does not fit: x = 500 - 1500 = -1000 is left of the monitor, so the nearest place inside (x = 0); the same near the right edge:
  // a pointer at 3000, far outside, flips to 3000 - 400 = 2600 which is past the right edge, so the nearest place inside is 1920 - 400 = 1520.
  d8test::Check(Same(PlacePopup(500, 10, 1500, 50, P), 0, 10, 1500, 50), "a popup that fits neither side of the pointer is moved to the nearest place inside (x = 0)");
  d8test::Check(Same(PlacePopup(3000, 900, 400, 300, P), 1520, 600, 400, 300), "a pointer beyond the right edge gives a popup flush with the right edge (x = 1520, y = 600)");
  // A pointer left of / above the monitor: the popup starts at the monitor edge.
  d8test::Check(Same(PlacePopup(-50, -70, 300, 200, P), 0, 0, 300, 200), "a pointer left of and above the monitor gives x = 0 and y = 0");
  // Larger than the monitor: cut down to the monitor size, at its origin.
  d8test::Check(Same(PlacePopup(100, 100, 2000, 1500, P), 0, 0, 1920, 1080), "a popup larger than the monitor is cut down to its size and placed at its origin");
  d8test::Check(Same(PlacePopup(100, 100, 2000, 50, P), 0, 100, 1920, 50), "only the width is cut when only the width is too large");
  // A monitor that does not start at the origin: second monitor 1920,0 1280 x 1024. 3100 + 200 = 3300 > 3200 flips to 2900; the pointer at 1900 (left of it) gives 1920.
  const PopupRect S{1920, 0, 1280, 1024};
  d8test::Check(Same(PlacePopup(3100, 500, 200, 300, S), 2900, 500, 200, 300) && Same(PlacePopup(1900, 500, 200, 300, S), 1920, 500, 200, 300), "on a monitor at x = 1920 the popup flips at 3200 and starts at 1920 for a pointer left of it");
  // A monitor with negative coordinates: -1280,100 1280 x 1024 (right edge at 0, bottom at 1124). Pointer (-100, 1000), popup 200 x 300: -100 + 200 = 100 > 0 flips
  // to -300; 1000 + 300 = 1300 > 1124 flips to 700.
  const PopupRect N{-1280, 100, 1280, 1024};
  d8test::Check(Same(PlacePopup(-100, 1000, 200, 300, N), -300, 700, 200, 300), "on a monitor with negative coordinates the popup flips to (-300, 700)");
  // Refusals.
  d8test::Check(!PlacePopup(10, 10, 0, 50, P) && !PlacePopup(10, 10, 50, 0, P) && !PlacePopup(10, 10, -5, 50, P) && !PlacePopup(10, 10, 50, 50, PopupRect{0, 0, 0, 100}) && !PlacePopup(10, 10, 50, 50, PopupRect{0, 0, 100, -1}), "a popup or a monitor with a size of 0 or less is refused");
  // A sweep: 3 monitors, pointers on a grid reaching 200 pixels outside each, popups of 7 sizes; the result is always inside, has the size min(size, monitor), and
  // equals the reference.
  bool inside = true, ref = true, size_ok = true;
  const PopupRect mons[3] = {P, S, N};
  const int sizes[7][2] = {{1, 1}, {37, 411}, {300, 100}, {1280, 1024}, {1500, 900}, {1921, 1081}, {3000, 2000}};
  int n = 0;
  for (const PopupRect& m : mons)
    for (int ax = m.x - 200; ax <= m.x + m.w + 200; ax += 137)
      for (int ay = m.y - 200; ay <= m.y + m.h + 200; ay += 113)
        for (const auto& sz : sizes) {
          const auto r = PlacePopup(ax, ay, sz[0], sz[1], m);
          ++n;
          if (!r) { inside = false; continue; }
          const int ww = sz[0] < m.w ? sz[0] : m.w, hh = sz[1] < m.h ? sz[1] : m.h;
          if (!Inside(*r, m)) inside = false;
          if (r->w != ww || r->h != hh) size_ok = false;
          if (r->x != RefAxis(ax, ww, m.x, m.w) || r->y != RefAxis(ay, hh, m.y, m.h)) ref = false;
        }
  d8test::Check(n > 3000 && inside && size_ok && ref, "a sweep of more than 3000 pointer and popup combinations on three monitors: never clips, size min(popup, monitor), equals the reference");
}

D8_EXTRA_TEST(Sq23UxPopupFollowsTheActiveMonitorAndDisplayChanges) {
  const PopupRect P{0, 0, 1920, 1080}, S{1920, 0, 1280, 1024};
  // The monitor of a point: left and top edges are inside, right and bottom edges are outside (1919 is the last column of P, 1920 the first of S).
  const std::vector<PopupRect> two{P, S};
  d8test::Check(ActiveMonitor(0, 0, two) == 0u && ActiveMonitor(1919, 0, two) == 0u && ActiveMonitor(1920, 0, two) == 1u && ActiveMonitor(1919, 1079, two) == 0u && ActiveMonitor(3199, 1023, two) == 1u && ActiveMonitor(2000, 500, two) == 1u, "a point belongs to the monitor that contains it; 1919 is on the first monitor, 1920 on the second");
  // Outside both: the nearest monitor. (1925, 1050): distance to S is 27 (below it), to P 6 (right of it): P. (3200, 500) is 1 pixel right of S. (-5, -5) is nearest to P.
  d8test::Check(ActiveMonitor(1925, 1050, two) == 0u && ActiveMonitor(3200, 500, two) == 1u && ActiveMonitor(-5, -5, two) == 0u && ActiveMonitor(5000, 5000, two) == 1u, "a point on no monitor goes to the nearest one");
  // A tie goes to the earlier monitor: {0,0,100,100} and {201,0,100,100}: 150 is 51 away from both.
  const std::vector<PopupRect> tie{{0, 0, 100, 100}, {201, 0, 100, 100}};
  const std::vector<PopupRect> tie_rev{{201, 0, 100, 100}, {0, 0, 100, 100}};
  d8test::Check(ActiveMonitor(150, 50, tie) == 0u && ActiveMonitor(150, 50, tie_rev) == 0u && ActiveMonitor(149, 50, tie) == 0u && ActiveMonitor(152, 50, tie) == 1u, "a tie goes to the earlier monitor in the list (and 152 is nearer the second one)");
  // A pointer below a monitor: (3000, 1100) is 1081 right of P and 21 below its bottom row, but only 77 below S (which it is beside): S is nearest.
  d8test::Check(ActiveMonitor(3000, 1100, two) == 1u && ActiveMonitor(3000, -60, two) == 1u && ActiveMonitor(1000, 1100, two) == 0u, "a pointer below the second monitor and one above it are nearest to it; a pointer below the first monitor is nearest to the first");
  // A tie between a monitor beside the pointer and one below it, both 51 away: A = {0,0,100,100} (pointer (150, 50) is 51 right of it), B = {100,101,100,100} (51 below
  // the pointer, its width holds the pointer): the earlier in the list wins in either order.
  const std::vector<PopupRect> ab{{0, 0, 100, 100}, {100, 101, 100, 100}};
  const std::vector<PopupRect> ba{{100, 101, 100, 100}, {0, 0, 100, 100}};
  d8test::Check(ActiveMonitor(150, 50, ab) == 0u && ActiveMonitor(150, 50, ba) == 0u && ActiveMonitor(150, 49, ab) == 0u && ActiveMonitor(150, 49, ba) == 1u && ActiveMonitor(150, 51, ab) == 1u && ActiveMonitor(150, 51, ba) == 0u, "51 right of one monitor and 51 below another is a tie that goes to the earlier one in either order; one pixel nearer to either decides");
  // Monitors one pixel wide or high are monitors.
  d8test::Check(ActiveMonitor(5, 5, std::vector<PopupRect>{{0, 0, 1, 100}, {4, 4, 100, 1}}) == 1u && ActiveMonitor(0, 0, std::vector<PopupRect>{{0, 0, 1, 1}}) == 0u && ActiveMonitor(0, 7, std::vector<PopupRect>{{0, 0, 100, 1}}) == 0u && ActiveMonitor(9, 0, std::vector<PopupRect>{{0, 0, 1, 100}}) == 0u, "a monitor one pixel high or wide is used");
  // A monitor of no size is ignored; nothing left gives nothing.
  d8test::Check(ActiveMonitor(0, 0, std::vector<PopupRect>{{0, 0, 0, 100}, {500, 0, 100, 100}}) == 1u && !ActiveMonitor(0, 0, std::vector<PopupRect>{}) && !ActiveMonitor(0, 0, std::vector<PopupRect>{{0, 0, 0, 0}, {5, 5, -1, 4}}), "monitors of no size are ignored; an empty list gives nothing");
  // Popup on displays: a popup at (3000, 900) of 400 x 300 on two monitors: the second monitor (2600, 600) after flipping on both axes (3000 + 400 > 3200 and 900 + 300 > 1024).
  const auto before = PlacePopupOnDisplays(3000, 900, 400, 300, two);
  d8test::Check(before && before->monitor == 1u && before->rect.x == 2600 && before->rect.y == 600 && before->rect.w == 400 && before->rect.h == 300, "with two displays the popup at (3000, 900) is on the second monitor at (2600, 600)");
  // The second display is unplugged: the same pointer is now beyond the only monitor; the popup is laid out again on it, flush with its right edge (1520) and flipped up (600).
  const auto after = PlacePopupOnDisplays(3000, 900, 400, 300, std::vector<PopupRect>{P});
  d8test::Check(after && after->monitor == 0u && Same(after->rect, 1520, 600, 400, 300) && Inside(after->rect, P), "after the second display is unplugged the popup is laid out again inside the first monitor at (1520, 600)");
  // The resolution drops from 1920 x 1080 to 1280 x 720: a popup placed for the old size would clip; the new layout is inside.
  const PopupRect small{0, 0, 1280, 720};
  const auto resized = PlacePopupOnDisplays(1500, 600, 400, 300, std::vector<PopupRect>{small});
  d8test::Check(resized && Same(resized->rect, 880, 300, 400, 300) && Inside(resized->rect, small), "after the resolution drops to 1280 x 720 the popup for a pointer at (1500, 600) is at (880, 300), inside");
  // Refusals come through: no monitors, a popup of no size.
  d8test::Check(!PlacePopupOnDisplays(10, 10, 50, 50, std::vector<PopupRect>{}) && !PlacePopupOnDisplays(10, 10, 0, 50, two), "no monitor or a popup of no size gives nothing");
  // The monitor the popup is placed on is the one of the pointer even when the popup is placed in a different place of the desktop: pointer on S, popup 2000 wide is cut to 1280.
  const auto wide = PlacePopupOnDisplays(2000, 100, 2000, 100, two);
  d8test::Check(wide && wide->monitor == 1u && Same(wide->rect, 1920, 100, 1280, 100), "a popup wider than the monitor under the pointer is cut to that monitor (1280) at its left edge");
}

D8_EXTRA_TEST(Sq23UxCustomScaleRatio) {
  // 1:50 -> a 5 m wall is 0.1 m on paper (5 x 1 / 50), 0.1 m on paper is 5 m (0.1 x 50 / 1); the ratio is 1/50 = 0.02.
  const auto s50 = CustomScale::Parse("1:50");
  d8test::Check(s50 && s50->Paper() == 1.0 && s50->Model() == 50.0 && std::fabs(s50->Ratio() - 0.02) < 1e-15 && std::fabs(s50->ToPaper(5.0) - 0.1) < 1e-15 && std::fabs(s50->ToModel(0.1) - 5.0) < 1e-12, "1:50: ratio 0.02, 5 m model is 0.1 m on paper, 0.1 m on paper is 5 m");
  // 1:37.5 -> 75 m is 2 m; 2:1 -> a 3 mm part is 6 mm on paper, and 6 mm on paper is 3 mm.
  const auto s375 = CustomScale::Parse("1:37.5");
  const auto s21 = CustomScale::Parse("2:1");
  d8test::Check(s375 && s375->Model() == 37.5 && std::fabs(s375->ToPaper(75.0) - 2.0) < 1e-12 && std::fabs(s375->ToModel(2.0) - 75.0) < 1e-12, "1:37.5: 75 m of model is 2 m on paper");
  d8test::Check(s21 && std::fabs(s21->Ratio() - 2.0) < 1e-15 && std::fabs(s21->ToPaper(3.0) - 6.0) < 1e-12 && std::fabs(s21->ToModel(6.0) - 3.0) < 1e-12, "2:1 (an enlargement): ratio 2, 3 mm of model is 6 mm on paper");
  // Blanks around the numbers and the colon, leading zeros, decimals on both sides: 1 : 20, " 2.5 :100 ", 01:050.
  const auto b = CustomScale::Parse(" 1 : 20 "), d = CustomScale::Parse("2.5 :100"), z = CustomScale::Parse("01:050");
  d8test::Check(b && b->Paper() == 1.0 && b->Model() == 20.0 && d && d->Paper() == 2.5 && d->Model() == 100.0 && z && z->Paper() == 1.0 && z->Model() == 50.0, "blanks around the numbers and the colon are fine; 2.5 :100 and 01:050 are read as 2.5 : 100 and 1 : 50");
  // A zero digit after the point or in a whole part is a digit: 1.05, 2.0, 12.05, 10, 1000.50.
  const auto z1 = CustomScale::Parse("1.05:1"), z2 = CustomScale::Parse("1:2.0"), z3 = CustomScale::Parse("10:100"), z4 = CustomScale::Parse("1:12.05"), z5 = CustomScale::Parse("100:1000.50"), z6 = CustomScale::Parse("1:10");
  d8test::Check(z1 && z1->Paper() == 1.05 && z1->Model() == 1.0 && z2 && z2->Model() == 2.0 && z3 && z3->Paper() == 10.0 && z3->Model() == 100.0 && z4 && z4->Model() == 12.05 && z5 && z5->Paper() == 100.0 && z5->Model() == 1000.5 && z6 && z6->Model() == 10.0, "1.05:1, 1:2.0, 10:100, 1:12.05, 100:1000.50 and 1:10 are read with their zero digits");
  // Everything else is refused: zero, negative, wrong separator, a second colon, exponent, grouping, a sign, lone point, empty sides, words.
  const char* bad[] = {"1:0", "0:1", "0:0", "-1:50", "1:-50", "+1:50", "1/50", "1;50", "1:50:2", "1:5e1", "1e0:50", "1,5:50", "1:1,000", ".5:1", "5.:1", "1:.5", "1:5.", "1.2.3:4", ":50", "1:", ":", "", "  ", "one:two", "1:fifty", "1 2:50", "1:5 0", "1:50 mm", "1:inf", "nan:1", "1:0.0", "0.0:5", "150", "5", "1.5", "0", "1::50", "::", "1:2:"};
  bool refused = true;
  for (const char* t : bad) if (CustomScale::Parse(t)) { refused = false; d8test::Check(false, (std::string("must be refused: ") + t).c_str()); }
  d8test::Check(refused, "zero or negative numbers, other separators, a second colon, exponents, grouping, signs, empty sides and words are refused");
  // Make: both finite and above zero.
  d8test::Check(CustomScale::Make(1, 50) && CustomScale::Make(1e-6, 1e9) && !CustomScale::Make(0, 5) && !CustomScale::Make(5, 0) && !CustomScale::Make(-1, 5) && !CustomScale::Make(5, -1) && !CustomScale::Make(std::nan(""), 5) && !CustomScale::Make(5, std::nan("")) && !CustomScale::Make(INFINITY, 5) && !CustomScale::Make(5, INFINITY), "Make accepts finite numbers above 0 and refuses 0, negatives, NaN and infinity on either side");
  // The text: shortest form that reads back, no blanks, not reduced (2:100 stays 2:100).
  d8test::Check(CustomScale::Make(1, 50)->Text() == "1:50" && CustomScale::Make(2.5, 100)->Text() == "2.5:100" && CustomScale::Make(1, 37.5)->Text() == "1:37.5" && CustomScale::Make(2, 100)->Text() == "2:100" && CustomScale::Make(0.1, 3)->Text() == "0.1:3" && b->Text() == "1:20", "the text is the shortest form of each number: 1:50, 2.5:100, 1:37.5, 2:100 (not reduced), 0.1:3");
  // Round trip: text -> scale -> text, and a number with no short decimal form (1/3) is read back bit for bit.
  const double third = 1.0 / 3.0;
  const auto t3 = CustomScale::Make(third, 7);
  const auto back = t3 ? CustomScale::Parse(t3->Text()) : std::nullopt;
  d8test::Check(back && back->Paper() == third && back->Model() == 7.0 && back->Text() == t3->Text(), "a scale with 1/3 on the paper side reads back from its text bit for bit");
  // Conversions are inverse to each other over a spread of lengths.
  bool inverse = true;
  for (double len : {0.001, 0.5, 1.0, 12.34, 1000.0, 123456.789}) {
    if (std::fabs(s375->ToModel(s375->ToPaper(len)) - len) > 1e-9 * len || std::fabs(s21->ToPaper(s21->ToModel(len)) - len) > 1e-9 * len) inverse = false;
    if (std::fabs(s375->ToPaper(len) - len / 37.5) > 1e-12 * len) inverse = false;
  }
  d8test::Check(inverse, "ToModel undoes ToPaper for 1:37.5 and 2:1 over six lengths, and ToPaper is length / 37.5");
  // Control: a different scale gives a different result for the same model length.
  d8test::Check(std::fabs(s50->ToPaper(5.0) - s375->ToPaper(5.0)) > 0.01, "control: 1:50 and 1:37.5 give different paper lengths for 5 m");
}
