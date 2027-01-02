// SQ16 ux squad: preference-style settings (ux_settings.h, ux_prefs.h, ux_theme.h, ux_sq16.h).
//
// Oracles, none taken from the code under test:
//  * grid: line k (0 the axis) is thick exactly when k is a multiple of n, so n - 1 thin lines lie between two thick lines (counted in the test by scanning);
//  * recent list: the expected order is listed by hand (newest first); the capacity bounds 0 and 50 come from the row;
//  * dark theme: judged by the WCAG 2 contrast measure re-derived in this file (the 0.03928 break point of WCAG 2.0, not the 0.04045 the code uses);
//  * slider limits: exact decimals worked out by hand in units of 10^-decimals.
#include <climits>
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/ux_prefs.h"
#include "dino8/kernel/ux_settings.h"
#include "dino8/kernel/ux_sq16.h"
#include "dino8/kernel/ux_theme.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

std::string P(int i) { return "/models/file" + std::to_string(i) + ".d8"; }

double RefLin(int v) {
  const double c = v / 255.0;
  return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}
double RefLum(Rgb c) { return 0.2126 * RefLin(c.r) + 0.7152 * RefLin(c.g) + 0.0722 * RefLin(c.b); }
double RefContrast(Rgb a, Rgb b) {
  const double x = RefLum(a), y = RefLum(b);
  return x > y ? (x + 0.05) / (y + 0.05) : (y + 0.05) / (x + 0.05);
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-RHINO-CENSUS-0041: the number of grid lines between thick lines.
D8_EXTRA_TEST(Sq16UxGridThickEveryNLines) {
  DisplayColours d;
  const Rgb thick{1, 2, 3}, thin{4, 5, 6};
  d.SetThickGridLine(thick);
  d.SetThinGridLine(thin);
  d8test::Check(d.ThickEvery() == 5, "the default is a thick line every 5th line");

  // For every allowed spacing in a spread (both ends included) scan 600 lines: thick lines are exactly 0, n, 2n, ... and n - 1 thin lines lie between two of them.
  const int spacings[] = {1, 2, 3, 4, 5, 7, 10, 25, 64, 99, 100};
  bool all_ok = true, between_ok = true, thick_count_ok = true;
  for (int n : spacings) {
    d8test::Check(d.SetThickEvery(n) && d.ThickEvery() == n, ("spacing " + std::to_string(n) + " is accepted").c_str());
    int thick_seen = 0, last_thick = -1;
    for (int k = 0; k <= 600; ++k) {
      const bool want_thick = (k / n) * n == k;   // a multiple of n, found without the modulo operator
      const Rgb got = d.GridLineColour(k);
      all_ok = all_ok && got == (want_thick ? thick : thin);
      if (want_thick) {
        if (last_thick >= 0) between_ok = between_ok && k - last_thick - 1 == n - 1;
        last_thick = k;
        ++thick_seen;
      }
    }
    thick_count_ok = thick_count_ok && thick_seen == 600 / n + 1;
  }
  d8test::Check(all_ok, "line k is thick exactly when k is a multiple of the spacing, for 11 spacings and 601 lines each");
  d8test::Check(between_ok, "n - 1 thin lines lie between two thick lines");
  d8test::Check(thick_count_ok, "the number of thick lines among lines 0 to 600 is 600 / n + 1");

  // Spot values worked out by hand with spacing 4: lines 0, 4, 8, 12 are thick; 1, 2, 3, 5, 6, 7, 9, 10, 11 are thin.
  d.SetThickEvery(4);
  d8test::Check(d.GridLineColour(0) == thick && d.GridLineColour(4) == thick && d.GridLineColour(8) == thick && d.GridLineColour(12) == thick, "spacing 4: lines 0, 4, 8 and 12 are thick");
  d8test::Check(d.GridLineColour(1) == thin && d.GridLineColour(3) == thin && d.GridLineColour(5) == thin && d.GridLineColour(11) == thin && d.GridLineColour(13) == thin, "spacing 4: lines 1, 3, 5, 11 and 13 are thin");

  // Out of range spacings are refused and nothing changes.
  const int bad[] = {0, -1, -5, 101, 1000, INT_MAX, INT_MIN};
  bool refused = true;
  for (int b : bad) refused = refused && !d.SetThickEvery(b) && d.ThickEvery() == 4;
  d8test::Check(refused, "0, negative values and anything above 100 are refused and the spacing stays 4");
  d8test::Check(d.SetThickEvery(1) && d.GridLineColour(1) == thick && d.GridLineColour(2) == thick, "spacing 1 makes every line thick");
  d8test::Check(d.SetThickEvery(100) && d.GridLineColour(100) == thick && d.GridLineColour(99) == thin && d.GridLineColour(101) == thin && d.GridLineColour(200) == thick,
                "spacing 100: lines 100 and 200 are thick, 99 and 101 are thin");

  // The spacing is saved and read back.
  DisplayColours a;
  a.SetThickEvery(7);
  DisplayColours b;
  d8test::Check(DisplayColours::FromText(a.ToText(), b) && b.ThickEvery() == 7 && b.GridLineColour(14) == a.ThickGridLine() && b.GridLineColour(15) == a.ThinGridLine(), "the spacing 7 reads back from the saved text and drives the lines");
  std::string text = a.ToText();
  const size_t at = text.find("grid.thick_every=7");
  d8test::Check(at != std::string::npos, "the saved text has the line grid.thick_every=7");
  if (at != std::string::npos) {
    std::string too_big = text, zero = text, hundred = text;
    too_big.replace(at, 18, "grid.thick_every=101");
    zero.replace(at, 18, "grid.thick_every=0");
    hundred.replace(at, 18, "grid.thick_every=100");
    DisplayColours c;
    c.SetThickEvery(9);
    d8test::Check(!DisplayColours::FromText(too_big, c) && !DisplayColours::FromText(zero, c) && c.ThickEvery() == 9, "saved text with 101 or 0 is refused and the target is left alone");
    d8test::Check(DisplayColours::FromText(hundred, c) && c.ThickEvery() == 100, "saved text with 100 is accepted");
  }
  // The whole saved text: the defaults written out line by line (hand-written fixture), every line needed, nothing repeated or unknown, numbers as digits only.
  const DisplayColours defaults;
  const std::string default_text = "colour.background=#F0F0F0\ncolour.grid_thick=#808080\ncolour.grid_thin=#C8C8C8\ncolour.locked=#969696\ncolour.selection=#FFA500\ncolour.grip_unselected=#0000FF\n"
                                   "colour.grip_hover=#FF8000\ncolour.grip_selected=#FF0000\ngrid.thick_every=5\nselection.translucent=0\nselection.opacity=50\n";
  d8test::Check(defaults.ToText() == default_text, "a new set of display colours is saved as the 11 default lines, spacing 5, translucent 0, opacity 50");
  DisplayColours custom;
  custom.SetBackground(Rgb{1, 2, 3});
  custom.SetThickGridLine(Rgb{4, 5, 6});
  custom.SetThinGridLine(Rgb{7, 8, 9});
  custom.SetLockedObject(Rgb{10, 11, 12});
  custom.SetSelectionColour(Rgb{13, 14, 15});
  custom.SetGrip(GripState::Unselected, Rgb{16, 17, 18});
  custom.SetGrip(GripState::Hover, Rgb{19, 20, 21});
  custom.SetGrip(GripState::Selected, Rgb{22, 23, 24});
  custom.SetThickEvery(12);
  custom.SetSelectionTranslucent(true);
  d8test::Check(custom.SetSelectionOpacity(30) && custom.SelectionOpacity() == 30 && custom.SetSelectionOpacity(0) && custom.SelectionOpacity() == 0 && custom.SetSelectionOpacity(100) && custom.SelectionOpacity() == 100 && !custom.SetSelectionOpacity(101) && !custom.SetSelectionOpacity(-1) &&
                    custom.SelectionOpacity() == 100 && custom.SetSelectionOpacity(30), "the selection opacity is 0 to 100; 101 and -1 are refused and leave it");
  DisplayColours cback;
  const bool cread = DisplayColours::FromText(custom.ToText(), cback);
  d8test::Check(cread && cback.Background() == Rgb{1, 2, 3} && cback.ThickGridLine() == Rgb{4, 5, 6} && cback.ThinGridLine() == Rgb{7, 8, 9} && cback.LockedObject() == Rgb{10, 11, 12} && cback.SelectionColour() == Rgb{13, 14, 15} && cback.Grip(GripState::Unselected) == Rgb{16, 17, 18} &&
                    cback.Grip(GripState::Hover) == Rgb{19, 20, 21} && cback.Grip(GripState::Selected) == Rgb{22, 23, 24} && cback.ThickEvery() == 12 && cback.SelectionTranslucent() && cback.SelectionOpacity() == 30,
                "all 8 colours, the spacing 12, translucent on and opacity 30 read back one by one");
  // Each line removed in turn, or written twice, or an unknown line added: refused, the target is left alone.
  std::vector<std::string> dlines;
  for (size_t b = 0; b < default_text.size();) {
    const size_t e = default_text.find('\n', b);
    dlines.push_back(default_text.substr(b, e - b));
    b = e + 1;
  }
  bool lines_ok = dlines.size() == 11;
  DisplayColours target;
  target.SetThickEvery(33);
  for (size_t drop = 0; lines_ok && drop < dlines.size(); ++drop) {
    std::string without, twice;
    for (size_t i = 0; i < dlines.size(); ++i) {
      if (i != drop) without += dlines[i] + "\n";
      twice += dlines[i] + "\n" + (i == drop ? dlines[i] + "\n" : "");
    }
    lines_ok = lines_ok && !DisplayColours::FromText(without, target) && !DisplayColours::FromText(twice, target) && target.ThickEvery() == 33;
  }
  d8test::Check(lines_ok, "saved text with any one of the 11 lines missing, or any one written twice, is refused and the target keeps its spacing");
  d8test::Check(!DisplayColours::FromText(default_text + "colour.extra=#000000\n", target) && !DisplayColours::FromText(default_text + "no equals sign\n", target) && target.ThickEvery() == 33, "an unknown line or a line without = is refused");
  auto with = [&](const std::string& key, const std::string& value) {
    std::string s;
    for (const std::string& l : dlines) s += (l.rfind(key + "=", 0) == 0 ? key + "=" + value : l) + "\n";
    return s;
  };
  d8test::Check(!DisplayColours::FromText(with("grid.thick_every", "1x"), target) && !DisplayColours::FromText(with("grid.thick_every", ""), target) && !DisplayColours::FromText(with("grid.thick_every", "-5"), target) && !DisplayColours::FromText(with("grid.thick_every", "0000000005"), target) &&
                    !DisplayColours::FromText(with("selection.opacity", "101"), target) && !DisplayColours::FromText(with("selection.opacity", "x"), target) && !DisplayColours::FromText(with("selection.translucent", "2"), target) && !DisplayColours::FromText(with("colour.locked", "#12345"), target) &&
                    !DisplayColours::FromText(with("colour.locked", "red"), target) && target.ThickEvery() == 33,
                "numbers with letters, a sign, nothing or 10 digits, an opacity of 101, a translucent flag of 2 and bad colours are refused");
  DisplayColours lim;
  d8test::Check(DisplayColours::FromText(with("selection.opacity", "0"), lim) && lim.SelectionOpacity() == 0 && DisplayColours::FromText(with("selection.opacity", "100"), lim) && lim.SelectionOpacity() == 100 && DisplayColours::FromText(with("grid.thick_every", "000000007"), lim) && lim.ThickEvery() == 7 &&
                    DisplayColours::FromText("  colour.background  =  #F0F0F0  \n" + default_text.substr(default_text.find('\n') + 1), lim) && lim.ThickEvery() == 5,
                "opacity 0 and 100, 9 digits (000000007) and blanks around a key and value are accepted");
  // The other saved display settings do not disturb the spacing: with the translucent selection on, the text still reads back with the default spacing 5.
  DisplayColours tr_on;
  tr_on.SetSelectionTranslucent(true);
  DisplayColours tr_back;
  tr_back.SetThickEvery(33);
  d8test::Check(DisplayColours::FromText(tr_on.ToText(), tr_back) && tr_back.SelectionTranslucent() && tr_back.ThickEvery() == 5, "a saved text with the translucent selection on reads back, with the default spacing 5");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-CENSUS-0898: the number of items in the recent list.
D8_EXTRA_TEST(Sq16UxRecentListItemCount) {
  RecentFileList r;
  d8test::Check(r.Capacity() == 10 && r.Entries().empty(), "a new list keeps 10 items and is empty");
  for (int i = 1; i <= 12; ++i) r.Add(P(i));
  std::vector<std::string> want;
  for (int i = 12; i >= 3; --i) want.push_back(P(i));   // newest first, the two oldest (1 and 2) have fallen off
  d8test::Check(r.Entries() == want, "after 12 opens the list holds files 12 down to 3 (10 items), newest first");

  // Opening a file that is in the list moves it to the front, no repeat, nothing falls off.
  r.Add(P(7));
  want.erase(want.begin() + 5);   // P(7) was the 6th item (12 11 10 9 8 7 ...)
  want.insert(want.begin(), P(7));
  d8test::Check(r.Entries() == want && r.Entries().size() == 10, "reopening file 7 moves it to the front and does not repeat it");

  // The capacity bounds.
  d8test::Check(!r.SetCapacity(-1) && !r.SetCapacity(51) && !r.SetCapacity(1000) && r.Capacity() == 10 && r.Entries() == want, "-1, 51 and 1000 are refused and nothing changes");
  d8test::Check(r.SetCapacity(50) && r.Capacity() == 50 && r.Entries() == want, "50 is the largest allowed count and keeps the list");
  for (int i = 20; i < 80; ++i) r.Add(P(i));
  d8test::Check(r.Entries().size() == 50 && r.Entries().front() == P(79) && r.Entries().back() == P(30), "with 50 items, 60 more opens leave files 79 down to 30");

  // Lowering the count drops the oldest at once.
  d8test::Check(r.SetCapacity(3) && r.Entries() == std::vector<std::string>({P(79), P(78), P(77)}), "lowering to 3 keeps the 3 newest immediately");
  d8test::Check(r.SetCapacity(8) && r.Entries().size() == 3, "raising it again does not bring files back");
  r.Add(P(1));
  d8test::Check(r.Entries() == std::vector<std::string>({P(1), P(79), P(78), P(77)}), "and new opens fill the larger list");

  // Zero items: the list is switched off.
  d8test::Check(r.SetCapacity(0) && r.Entries().empty(), "0 is allowed and empties the list");
  r.Add(P(5));
  d8test::Check(r.Entries().empty(), "with 0 items an open is not remembered");
  d8test::Check(r.SetCapacity(1), "1 is allowed");
  r.Add(P(5));
  r.Add(P(6));
  d8test::Check(r.Entries() == std::vector<std::string>({P(6)}), "with 1 item only the newest file is kept");
  r.Add("");
  d8test::Check(r.Entries() == std::vector<std::string>({P(6)}), "an empty path is ignored");

  // Remove.
  r.SetCapacity(5);
  r.Add(P(7));
  r.Add(P(8));
  d8test::Check(r.Remove(P(7)) && r.Entries() == std::vector<std::string>({P(8), P(6)}) && !r.Remove(P(7)), "removing an item works once; a second try finds nothing");

  // Saved and read back, with the count.
  RecentFileList s;
  s.SetCapacity(4);
  s.Add("/a"); s.Add("/b"); s.Add("/c");
  RecentFileList back;
  d8test::Check(RecentFileList::FromText(s.ToText(), back) && back.Capacity() == 4 && back.Entries() == std::vector<std::string>({"/c", "/b", "/a"}), "the count 4 and the order /c /b /a read back");
  RecentFileList keep;
  keep.SetCapacity(6);
  d8test::Check(!RecentFileList::FromText("recent_capacity=51\nrecent=/a\n", keep) && !RecentFileList::FromText("recent_capacity=-1\n", keep) && !RecentFileList::FromText("recent=/a\n", keep) && keep.Capacity() == 6,
                "saved text with a count of 51 or -1, or without a count, is refused and the target is left alone");
  RecentFileList zero;
  zero.SetCapacity(7);
  d8test::Check(RecentFileList::FromText("recent_capacity=0\nrecent=/a\n", zero) && zero.Capacity() == 0 && zero.Entries().empty(), "saved text with a count of 0 is accepted and keeps nothing");
  RecentFileList fifty;
  d8test::Check(RecentFileList::FromText("recent_capacity=50\nrecent=/a\nrecent=/b\nrecent=/a\nrecent=\n", fifty) && fifty.Capacity() == 50 && fifty.Entries() == std::vector<std::string>({"/a", "/b"}), "a count of 50 is accepted; a repeated path and an empty path in the saved text are left out");
  RecentFileList mid;
  d8test::Check(RecentFileList::FromText("recent_capacity=5\nxrecent=/z\n recent=/y\nrecent=/a\nrecent=/a\nrecent=\nrecent=/b\n", mid) && mid.Entries() == std::vector<std::string>({"/a", "/b"}), "saved lines that do not start with recent= are ignored, a repeated or empty path is skipped and the lines after it are still read");
  // How the count is read: blanks around key and value are ignored, a plus sign is allowed, a sign alone, an empty value, letters after the digits or more than 9 digits are not.
  RecentFileList cnt;
  cnt.SetCapacity(6);
  d8test::Check(RecentFileList::FromText("  recent_capacity  =  12  \n", cnt) && cnt.Capacity() == 12 && RecentFileList::FromText("recent_capacity=+5\n", cnt) && cnt.Capacity() == 5 && RecentFileList::FromText("recent_capacity=000000007\n", cnt) && cnt.Capacity() == 7,
                "a count with blanks around it, with a plus sign and with 9 digits (000000007) is read");
  d8test::Check(RecentFileList::FromText("a line without an equals sign\nrecent_capacity=3\nrecent=/q\n", cnt) && cnt.Capacity() == 3 && cnt.Entries() == std::vector<std::string>({"/q"}), "a line without = before the count is skipped");
  cnt.SetCapacity(6);
  d8test::Check(!RecentFileList::FromText("recent_capacity=\n", cnt) && !RecentFileList::FromText("recent_capacity=-\n", cnt) && !RecentFileList::FromText("recent_capacity=+\n", cnt) && !RecentFileList::FromText("recent_capacity=12x\n", cnt) &&
                    !RecentFileList::FromText("recent_capacity=1 2\n", cnt) && !RecentFileList::FromText("recent_capacity=0000000007\n", cnt) && !RecentFileList::FromText("recent_capacity=x5\n", cnt) && cnt.Capacity() == 6,
                "an empty count, a sign alone, a count with letters or a blank inside, and one of 10 digits are refused; the target keeps 6");
  RecentFileList big;
  d8test::Check(RecentFileList::FromText("recent_capacity=2\nrecent=/x\nrecent=/y\nrecent=/z\n", big) && big.Entries() == std::vector<std::string>({"/x", "/y"}), "saved text with more entries than the count keeps the first (newest) ones");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-GH-CENSUS-0054: opening an entry of the recent files list.
D8_EXTRA_TEST(Sq16UxReopenRecentDocument) {
  RecentFileList r;
  r.Add("/d/a.d8"); r.Add("/d/b.d8"); r.Add("/d/c.d8"); r.Add("/d/d.d8");   // newest first: d c b a
  std::vector<std::string> asked;
  auto exists = [&asked](const std::string& p) { asked.push_back(p); return p != "/d/b.d8"; };

  ReopenResult o = ReopenRecent(r, 2, exists);   // entry 2 is /d/b.d8, which is gone
  d8test::Check(o.status == ReopenResult::Status::Missing && o.path == "/d/b.d8", "entry 2 (b.d8) is reported missing, with its path");
  d8test::Check(r.Entries() == std::vector<std::string>({"/d/d.d8", "/d/c.d8", "/d/a.d8"}), "a missing file is dropped from the list, the others keep their order");
  d8test::Check(asked == std::vector<std::string>({"/d/b.d8"}), "only the chosen path was checked");

  asked.clear();
  o = ReopenRecent(r, 2, exists);   // now entry 2 is /d/a.d8
  d8test::Check(o.status == ReopenResult::Status::Opened && o.path == "/d/a.d8", "entry 2 is now a.d8 and it opens");
  d8test::Check(r.Entries() == std::vector<std::string>({"/d/a.d8", "/d/d.d8", "/d/c.d8"}), "an opened file moves to the front, the others keep their order");

  o = ReopenRecent(r, 0, exists);
  d8test::Check(o.status == ReopenResult::Status::Opened && o.path == "/d/a.d8" && r.Entries() == std::vector<std::string>({"/d/a.d8", "/d/d.d8", "/d/c.d8"}), "opening the newest entry changes nothing in the list");

  const std::vector<std::string> before = r.Entries();
  asked.clear();
  o = ReopenRecent(r, 3, exists);
  d8test::Check(o.status == ReopenResult::Status::BadIndex && o.path.empty() && r.Entries() == before && asked.empty(), "index 3 of a 3-entry list is refused; nothing changes and nothing is checked");
  o = ReopenRecent(r, -1, exists);
  d8test::Check(o.status == ReopenResult::Status::BadIndex && r.Entries() == before, "index -1 is refused");
  RecentFileList empty;
  o = ReopenRecent(empty, 0, exists);
  d8test::Check(o.status == ReopenResult::Status::BadIndex, "index 0 of an empty list is refused");
  o = ReopenRecent(r, 2, [](const std::string&) { return true; });
  d8test::Check(o.status == ReopenResult::Status::Opened && o.path == "/d/c.d8" && r.Entries() == std::vector<std::string>({"/d/c.d8", "/d/a.d8", "/d/d.d8"}), "the last entry opens and goes to the front");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-REVIT-CENSUS-0990: the dark colour theme of the application.
D8_EXTRA_TEST(Sq16UxDarkThemeColours) {
  const Surface all[] = {Surface::Panel, Surface::Dialog, Surface::Viewport, Surface::Canvas, Surface::Menu, Surface::StatusBar};
  const Theme dark = Theme::FromPreset(ThemePreset::Dark);
  const Theme light = Theme::FromPreset(ThemePreset::Light);
  bool dark_bg = true, light_text = true, text_ok = true, border_ok = true, differs = true, lighter_than_light = true;
  for (Surface s : all) {
    const SurfaceColours& d = dark.Colours(s);
    const SurfaceColours& l = light.Colours(s);
    dark_bg = dark_bg && RefLum(d.background) < 0.05 && RefLum(d.background) > 0.005;   // a dark surface: relative luminance below 0.05 (about #3F3F3F) but not black (the black surfaces are the high-contrast preset's)
    light_text = light_text && RefLum(d.text) > 0.5 && RefLum(d.text) < 0.9;   // text clearly lighter than middle grey, not pure white
    text_ok = text_ok && RefContrast(d.text, d.background) >= 4.5;    // WCAG 2 level AA for text
    border_ok = border_ok && RefContrast(d.border, d.background) >= 3.0;
    differs = differs && (d.background != l.background);
    lighter_than_light = lighter_than_light && RefLum(l.background) > RefLum(d.background) + 0.3;
  }
  d8test::Check(dark_bg, "every one of the 6 surfaces of the dark theme has a dark but not black background (luminance between 0.005 and 0.05)");
  d8test::Check(light_text, "and light, not pure white, text (luminance between 0.5 and 0.9)");
  d8test::Check(text_ok, "text reaches 4.5:1 on its background on every surface");
  d8test::Check(border_ok, "borders reach 3:1 on their background on every surface");
  const Theme high = Theme::FromPreset(ThemePreset::HighContrast);
  d8test::Check(dark.ToText() != high.ToText() && dark.ToText() != light.ToText() && dark.Colours(Surface::Panel).background != high.Colours(Surface::Panel).background, "the dark theme is its own preset: not the high-contrast one and not the light one");
  d8test::Check(differs && lighter_than_light, "the light theme is the opposite: different, and at least 0.3 brighter on every surface");
  d8test::Check(dark.ContrastShortfalls(4.5, 3.0).empty() && light.Colours(Surface::Canvas).text != light.Colours(Surface::Canvas).background, "the built-in checker agrees that the dark theme passes AA");

  // Choosing dark: the user's choice always wins; following the system looks at the system.
  d8test::Check(ChoosePreset(ThemeChoice::Dark, false, false) == ThemePreset::Dark && ChoosePreset(ThemeChoice::Dark, true, false) == ThemePreset::Dark, "choice Dark gives the dark preset whatever the system prefers");
  d8test::Check(ChoosePreset(ThemeChoice::Light, true, false) == ThemePreset::Light, "choice Light stays light on a dark system");
  d8test::Check(ChoosePreset(ThemeChoice::FollowSystem, true, false) == ThemePreset::Dark && ChoosePreset(ThemeChoice::FollowSystem, false, false) == ThemePreset::Light, "following the system gives dark exactly when the system prefers dark");
  d8test::Check(UseDarkColours(ThemeChoice::Dark, false) && !UseDarkColours(ThemeChoice::Light, true) && UseDarkColours(ThemeChoice::FollowSystem, true) && !UseDarkColours(ThemeChoice::FollowSystem, false), "UseDarkColours follows the same rules");

  // The theme is applied to every surface at once, and the choice is saved.
  ThemeSwitcher sw;   // starts light
  const std::vector<Surface> changed = sw.Select(ThemePreset::Dark);
  d8test::Check(changed == std::vector<Surface>(all, all + 6), "switching from light to dark changes all 6 surfaces, in order");
  bool drawn = true;
  for (Surface s : all) drawn = drawn && sw.Drawn(s).background == dark.Colours(s).background && sw.Drawn(s).text == dark.Colours(s).text;
  d8test::Check(drawn, "every surface is then drawn with the dark colours");
  d8test::Check(sw.Select(ThemePreset::Dark).empty(), "choosing dark again changes nothing");
  d8test::Check(ThemeToText(ThemeChoice::Dark) == "theme=dark\n", "the choice is saved as the line theme=dark");
  ThemeChoice t = ThemeChoice::Light;
  d8test::Check(ThemeFromText("theme=dark\n", t) && t == ThemeChoice::Dark && ThemeFromText("theme= DARK \n", t) && t == ThemeChoice::Dark, "it reads back, letter case and blanks ignored");
  t = ThemeChoice::Light;
  d8test::Check(!ThemeFromText("theme=darker\n", t) && !ThemeFromText("", t) && t == ThemeChoice::Light, "an unknown name or no line is refused and leaves the choice alone");
  ThemePreset pr = ThemePreset::Light;
  d8test::Check(ParsePreset(" DARK ", pr) && pr == ThemePreset::Dark && std::string(PresetName(ThemePreset::Dark)) == "dark" && !ParsePreset("dar", pr) && !ParsePreset("", pr) && pr == ThemePreset::Dark, "the preset is named dark, read in any letter case with blanks around; other names are refused and leave the target alone");
  std::string tt = dark.ToText();
  const size_t bg = tt.find("panel.background=");
  d8test::Check(bg != std::string::npos, "the saved theme has a panel.background line");
  if (bg != std::string::npos) {
    std::string badhex = tt, dup = tt + "panel.text=#FFFFFF\n", missing = tt;
    badhex.replace(bg + 17, 7, "#12345G");
    missing.erase(bg, tt.find('\n', bg) + 1 - bg);
    Theme keep = Theme::FromPreset(ThemePreset::Light);
    d8test::Check(!Theme::FromText(badhex, keep) && !Theme::FromText(dup, keep) && !Theme::FromText(missing, keep) && keep.Colours(Surface::Panel).background == Theme::FromPreset(ThemePreset::Light).Colours(Surface::Panel).background,
                  "a theme text with an invalid colour, a repeated line or a missing line is refused and leaves the target alone");
  }
  Theme back;
  d8test::Check(Theme::FromText(dark.ToText(), back) && back.Colours(Surface::Viewport).background == dark.Colours(Surface::Viewport).background && back.Name() == "dark", "the dark theme reads back from its text");
  bool same_all = true;
  for (Surface s : all) same_all = same_all && back.Colours(s).background == dark.Colours(s).background && back.Colours(s).text == dark.Colours(s).text && back.Colours(s).border == dark.Colours(s).border;
  d8test::Check(same_all, "all 18 colours (background, text and border of 6 surfaces) read back unchanged");
  // Hexadecimal digits a to f are read in lower case too: #e6e6e6 is 230 in each channel.
  std::string lower = dark.ToText();
  const size_t tx = lower.find("panel.text=");
  if (tx != std::string::npos) {
    lower.replace(tx + 11, 7, "#e6e6e6");
    Theme lo;
    d8test::Check(Theme::FromText(lower, lo) && lo.Colours(Surface::Panel).text == dark.Colours(Surface::Panel).text && lo.Colours(Surface::Panel).text.r == 230, "a colour written in lower-case hexadecimal reads as the same colour");
  }
  d8test::Check(ParsePreset("High-Contrast", pr) && pr == ThemePreset::HighContrast && std::string(PresetName(ThemePreset::HighContrast)) == "high-contrast" && std::string(PresetName(ThemePreset::Light)) == "light", "the other presets are named light and high-contrast");

  // The contrast checker reports every pair below the asked ratio, surfaces in order, text before border; the ratios are the WCAG 2 ones worked out in the test.
  const std::vector<Theme::Shortfall> all_text = dark.ContrastShortfalls(21.0, 0.0);
  bool text_list = all_text.size() == 6;
  for (size_t i = 0; text_list && i < 6; ++i) {
    const SurfaceColours& c = dark.Colours(all[i]);
    text_list = all_text[i].surface == all[i] && all_text[i].role == "text" && Near(all_text[i].ratio, RefContrast(c.text, c.background), 1e-9) && all_text[i].required == 21.0;
  }
  d8test::Check(text_list, "asking for 21:1 on text lists all 6 dark surfaces with their ratios and the asked 21");
  const std::vector<Theme::Shortfall> all_border = dark.ContrastShortfalls(0.0, 21.0);
  bool border_list = all_border.size() == 6;
  for (size_t i = 0; border_list && i < 6; ++i) {
    const SurfaceColours& c = dark.Colours(all[i]);
    border_list = all_border[i].surface == all[i] && all_border[i].role == "border" && Near(all_border[i].ratio, RefContrast(c.border, c.background), 1e-9);
  }
  d8test::Check(border_list, "asking for 21:1 on borders lists all 6 with their ratios");
  const std::vector<Theme::Shortfall> both = dark.ContrastShortfalls(21.0, 21.0);
  d8test::Check(both.size() == 12 && both[0].role == "text" && both[1].role == "border" && both[1].surface == Surface::Panel && both[2].surface == Surface::Dialog && both[11].surface == Surface::StatusBar && both[11].role == "border", "both asked: 12 entries, per surface text then border");
  d8test::Check(dark.ContrastShortfalls(1.0, 1.0).empty() && dark.ContrastShortfalls(4.5, 3.0).empty() && high.ContrastShortfalls(21.5, 1.0).size() == 6 && high.ContrastShortfalls(20.5, 1.0).empty(), "ratios of 1 are always reached; the high-contrast theme (white on black, 21:1) fails 21.5 on all 6 surfaces and passes 20.5");
  // The test is strict: a pair is listed only when its ratio is below the asked one, so asking for exactly its own ratio lists nothing for it, the next larger number does.
  const double r_text = all_text[0].ratio, r_border = all_border[0].ratio;
  bool strict = true;
  for (const Theme::Shortfall& s : dark.ContrastShortfalls(r_text, 0.0)) strict = strict && !(s.surface == Surface::Panel);
  for (const Theme::Shortfall& s : dark.ContrastShortfalls(0.0, r_border)) strict = strict && !(s.surface == Surface::Panel);
  const std::vector<Theme::Shortfall> just_above_t = dark.ContrastShortfalls(std::nextafter(r_text, 100.0), 0.0), just_above_b = dark.ContrastShortfalls(0.0, std::nextafter(r_border, 100.0));
  d8test::Check(strict && !just_above_t.empty() && just_above_t[0].surface == Surface::Panel && !just_above_b.empty() && just_above_b[0].surface == Surface::Panel, "a ratio exactly at the asked value is not a shortfall; just above it is");
  // The ratio follows the colour maths for dark channel values (15 is above the linear part of the transfer curve): panel text #E6E6E6 on #0F0F0F.
  std::string dim = dark.ToText();
  const size_t pb = dim.find("panel.background=");
  if (pb != std::string::npos) {
    dim.replace(pb + 17, 7, "#0F0F0F");
    Theme dm;
    const bool read = Theme::FromText(dim, dm);
    const std::vector<Theme::Shortfall> sf = read ? dm.ContrastShortfalls(21.0, 0.0) : std::vector<Theme::Shortfall>();
    d8test::Check(read && !sf.empty() && sf[0].surface == Surface::Panel && Near(sf[0].ratio, RefContrast(Rgb{230, 230, 230}, Rgb{15, 15, 15}), 1e-9), "text #E6E6E6 on #0F0F0F has the contrast the WCAG formula gives");
  }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-GH-CENSUS-0099: the lower and upper bounds of a number slider.
D8_EXTRA_TEST(Sq16UxSliderLowerAndUpperBounds) {
  // Range -2.50 .. 7.25 with two decimals: units of 0.01, so -250 .. 725; step 0.25 = 25 units; start at 1.00.
  NumberSlider s(-250, 725, 25, 2, 100);
  d8test::Check(s.MinUnits() == -250 && s.MaxUnits() == 725 && s.ValueUnits() == 100, "the slider holds its bounds -2.50 and 7.25 and the start value 1.00");

  // Typed values: both bounds are inside; one unit beyond either is out.
  d8test::Check(s.SetFromText("7.25") && s.ValueUnits() == 725, "the upper bound 7.25 can be typed");
  d8test::Check(!s.SetFromText("7.26") && s.ValueUnits() == 725, "7.26 is above the upper bound: refused, the value stays");
  d8test::Check(s.SetFromText("-2.5") && s.ValueUnits() == -250, "the lower bound -2.5 can be typed (one decimal is fine)");
  d8test::Check(!s.SetFromText("-2.51") && s.ValueUnits() == -250, "-2.51 is below the lower bound: refused");
  d8test::Check(!s.SetFromText("100") && !s.SetFromText("-100") && !s.SetFromText("7.250001") && s.ValueUnits() == -250, "far outside values and a value needing a third decimal beyond the bound are refused");
  d8test::Check(s.SetFromText("0") && s.ValueUnits() == 0 && s.SetFromText("+3.1") && s.ValueUnits() == 310, "values inside the range are taken");

  d8test::Check(s.SetFromText("7.2500") && s.ValueUnits() == 725 && s.SetFromText("-2.50") && s.ValueUnits() == -250 && !s.SetFromText("7.2501"), "trailing zeros beyond the decimals are no extra precision: 7.2500 is 7.25, 7.2501 is refused");
  d8test::Check(!s.SetFromText("1.005") && !s.SetFromText("-1.005") && !s.SetFromText("0.001") && s.ValueUnits() == -250 && s.SetFromText("1.000") && s.ValueUnits() == 100, "a value that needs a third decimal (1.005, -1.005, 0.001) is refused although it lies inside the range; 1.000 is 1.00");
  const long long before = s.ValueUnits();
  const char* junk[] = {"", " ", "abc", "-", "+", ".", "1..2", "1.5x", "1,5", "--1", "1e1", "0x10", "1 2"};
  bool junk_refused = true;
  for (const char* j : junk) junk_refused = junk_refused && !s.SetFromText(j) && s.ValueUnits() == before;
  d8test::Check(junk_refused, "text that is not a number (empty, letters, a lone sign or point, two points, exponents, hexadecimal, a blank inside) is refused and the value stays");
  d8test::Check(s.SetFromText(" 3.5 ") && s.ValueUnits() == 350 && s.SetFromText(".5") && s.ValueUnits() == 50 && s.SetFromText("2.") && s.ValueUnits() == 200, "blanks around, a leading point and a trailing point are read");
  d8test::Check(s.SetFromText("0") && s.Text() == "0.00" && s.SetFromText("-0.05") && s.Text() == "-0.05" && s.SetFromText("0.05") && s.Text() == "0.05", "the value 0 is written 0.00 without a minus sign; -0.05 and 0.05 keep theirs");
  // Stepping stops at the bounds.
  s.SetFromText("7.00");
  d8test::Check(s.Step(1) == 725 && s.ValueUnits() == 725, "from 7.00 one step of 0.25 lands exactly on the upper bound 7.25");
  d8test::Check(s.Step(1) == 725 && s.Step(100) == 725, "further steps up stay on the upper bound");
  s.SetFromText("-2.00");
  d8test::Check(s.Step(-1) == -225 && s.Step(-1) == -250, "stepping down from -2.00: -2.25 then the lower bound -2.50");
  d8test::Check(s.Step(-1) == -250 && s.Step(-1000) == -250, "further steps down stay on the lower bound");
  d8test::Check(s.Step(2) == -200 && s.Step(4) == -100, "stepping up works again: two steps give -2.00, four more give -1.00");
  d8test::Check(s.Step(0) == -100, "zero steps change nothing");

  // The start value is held to the range.
  NumberSlider hi(0, 10, 1, 0, 99), lo(5, 10, 1, 0, -3);
  d8test::Check(hi.ValueUnits() == 10 && lo.ValueUnits() == 5, "a start value above the upper bound becomes the upper bound, one below the lower bound becomes the lower bound");
  d8test::Check(hi.Text() == "10" && lo.Text() == "5" && hi.SetFromText("7") && hi.ValueUnits() == 7 && !hi.SetFromText("11") && !hi.SetFromText("7.5"), "with no decimals the value is written and read as a whole number: 10, 5, 7; 11 is above the bound and 7.5 needs a decimal");
  d8test::Check(!s.SetFromText("1234567890123456") && !s.SetFromText("-1234567890123456") && !s.SetFromText("99999999999999999999") && s.ValueUnits() == -100, "a number with 16 or more digits is refused and the value stays");

  // Widening the bounds: only to a range that contains the old one.
  NumberSlider w(0, 100, 10, 1, 50);   // 0.0 .. 10.0
  d8test::Check(!w.WidenRange(1, 100) && !w.WidenRange(0, 99) && !w.WidenRange(5, 90) && w.MinUnits() == 0 && w.MaxUnits() == 100, "a range that cuts off either old bound is refused and nothing changes");
  d8test::Check(w.WidenRange(0, 100) && w.MinUnits() == 0 && w.MaxUnits() == 100, "the same range is accepted");
  d8test::Check(w.WidenRange(-50, 300) && w.MinUnits() == -50 && w.MaxUnits() == 300 && w.ValueUnits() == 50, "a larger range is taken and the value is kept");
  d8test::Check(w.SetFromText("30.0") && w.ValueUnits() == 300 && w.SetFromText("-5") && w.ValueUnits() == -50 && !w.SetFromText("30.1") && !w.SetFromText("-5.1"), "typing now follows the new bounds 30.0 and -5.0");
  d8test::Check(w.Text() == "-5.0" && w.Value() == -5.0, "the value reads as -5.0");
  d8test::Check(w.WidenRange(-50, 100000) && w.SetFromText("9999.9") && w.Text() == "9999.9", "bounds can grow to 10000.0 and 9999.9 is then accepted");
}
