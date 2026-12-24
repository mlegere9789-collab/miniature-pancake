// SQ9 ux squad: recent-file count, interface scale, theme choice, undo memory budget, exact-value slider and keyboard shortcut map (ux_settings.h).
//
// Oracles: all expected values are worked out by hand in the comments from the plain definitions (list order, rounding to the nearest whole
// pixel with halves away from zero, byte sums, decimal arithmetic on whole numbers, canonical spelling of a chord).  The slider's exact values are also
// compared with std::strtod, which rounds a decimal text to the nearest double and shares no code with the slider.
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/ux_settings.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using Strings = std::vector<std::string>;

// D8-RHINO-CENSUS-0025: the number of recent files kept.
D8_EXTRA_TEST(Sq9UxRecentFileListSize) {
  RecentFileList r;
  d8test::Check(r.Capacity() == 10, "the default is 10 recent files");
  for (int i = 1; i <= 12; ++i) r.Add("f" + std::to_string(i));
  d8test::Check(r.Entries().size() == 10 && r.Entries().front() == "f12" && r.Entries().back() == "f3", "12 files opened with the default capacity keep f12 down to f3 (10 entries, newest first)");
  d8test::Check(r.SetCapacity(3) && r.Capacity() == 3 && r.Entries() == Strings({"f12", "f11", "f10"}), "lowering the capacity to 3 drops the oldest at once");
  r.Add("f11");
  d8test::Check(r.Entries() == Strings({"f11", "f12", "f10"}), "opening a listed file moves it to the front without repeating it");
  r.Add("f13");
  d8test::Check(r.Entries() == Strings({"f13", "f11", "f12"}), "a new file at capacity pushes out the oldest");
  r.Add("");
  d8test::Check(r.Entries().size() == 3 && r.Entries().front() == "f13", "an empty path is ignored");
  d8test::Check(!r.SetCapacity(51) && !r.SetCapacity(-1) && r.Capacity() == 3 && r.Entries().size() == 3, "51 and -1 are refused and change nothing");
  d8test::Check(r.SetCapacity(50) && r.Capacity() == 50 && r.Entries().size() == 3, "50 is the largest allowed and keeps the entries");
  d8test::Check(r.SetCapacity(1) && r.Entries() == Strings({"f13"}), "capacity 1 keeps only the newest");
  d8test::Check(r.SetCapacity(0) && r.Entries().empty(), "capacity 0 is allowed and keeps nothing");
  r.Add("g");
  d8test::Check(r.Entries().empty(), "with capacity 0 nothing is added");
  r.SetCapacity(4);
  r.Add("a");
  r.Add("b");
  d8test::Check(r.Remove("a") && !r.Remove("a") && r.Entries() == Strings({"b"}), "a listed file can be removed, once");
  // Text round trip.
  RecentFileList s;
  s.SetCapacity(4);
  s.Add("x");
  s.Add("y");
  s.Add("z");
  const std::string text = s.ToText();
  d8test::Check(text == "recent_capacity=4\nrecent=z\nrecent=y\nrecent=x\n", "saved text lists the capacity then the files, newest first");
  RecentFileList back;
  d8test::Check(RecentFileList::FromText(text, back) && back.Capacity() == 4 && back.Entries() == Strings({"z", "y", "x"}), "the text reads back to the same list");
  RecentFileList u;
  u.Add("keep");
  d8test::Check(!RecentFileList::FromText("recent=a\n", u) && !RecentFileList::FromText("recent_capacity=51\nrecent=a\n", u) && !RecentFileList::FromText("recent_capacity=-1\n", u) && !RecentFileList::FromText("recent_capacity=abc\n", u) && u.Entries() == Strings({"keep"}) && u.Capacity() == 10, "text without a valid capacity is refused and leaves the list as it was");
  RecentFileList v;
  d8test::Check(RecentFileList::FromText("recent_capacity=2\nrecent=a\nrecent=b\nrecent=a\nrecent=c\n", v) && v.Entries() == Strings({"a", "b"}), "reading text with more files than the capacity, or a repeat, keeps the first ones without repeats");
  d8test::Check(RecentFileList::FromText("recent_capacity=0\nrecent=a\n", v) && v.Capacity() == 0 && v.Entries().empty(), "capacity 0 in the text keeps nothing");
  RecentFileList x;
  d8test::Check(RecentFileList::FromText(" recent_capacity = 3 \nrecent=\nrecent=a\n", x) && x.Capacity() == 3 && x.Entries() == Strings({"a"}), "blanks around the capacity are ignored and an empty recent= line is skipped");
  d8test::Check(!RecentFileList::FromText("recent_capacity=\n", x) && !RecentFileList::FromText("recent_capacity=-\n", x) && !RecentFileList::FromText("recent_capacity=1x\n", x) && !RecentFileList::FromText("recent_capacity=1234567890\n", x) && x.Capacity() == 3, "an empty, signed-only, partly numeric or huge capacity is refused");
  d8test::Check(RecentFileList::FromText("recent_capacity=50\n", x) && x.Capacity() == 50 && RecentFileList::FromText("recent_capacity=+4\n", x) && x.Capacity() == 4, "50 is read, and so is a plus sign");
  d8test::Check(RecentFileList::FromText("recent_capacity=000000005\n", x) && x.Capacity() == 5 && !RecentFileList::FromText("recent_capacity=0000000005\n", x) && x.Capacity() == 5, "nine digits are read (000000005 is 5); ten digits are refused");
  d8test::Check(RecentFileList::FromText("recent_capacity=3\n recent=lead\nxrecent=junk\nrecent=a\n", x) && x.Entries() == Strings({"a"}), "only lines that start with recent= count: a leading blank or letter makes the line foreign");
}

// D8-SKETCHUP-UX-0107: interface scale 75 to 300 percent independent of the system scale.
D8_EXTRA_TEST(Sq9UxUiScale75To300) {
  UiScale u;
  d8test::Check(u.Percent() == 100, "the default is 100 percent");
  d8test::Check(u.SetPercent(75) && u.Percent() == 75, "75 is accepted");
  d8test::Check(!u.SetPercent(74) && u.Percent() == 75, "74 is refused and the value stays");
  d8test::Check(u.SetPercent(300) && u.Percent() == 300, "300 is accepted");
  d8test::Check(!u.SetPercent(301) && !u.SetPercent(0) && !u.SetPercent(-100) && !u.SetPercent(100000) && u.Percent() == 300, "301, 0, -100 and 100000 are refused");
  // Whole-pixel sizes: px x percent / 100 to the nearest pixel, halves away from zero.
  u.SetPercent(75);
  d8test::Check(u.ScalePixels(16) == 12 && u.ScalePixels(14) == 11 && u.ScalePixels(0) == 0 && u.ScalePixels(2) == 2, "at 75 %: 16 -> 12, 14 -> 10.5 -> 11, 0 -> 0, 2 -> 1.5 -> 2");
  d8test::Check(u.ScalePixels(-14) == -11 && u.ScalePixels(-16) == -12, "at 75 %: negative sizes round the same way: -14 -> -11");
  u.SetPercent(125);
  d8test::Check(u.ScalePixels(14) == 18 && u.ScalePixels(16) == 20 && u.ScalePixels(1) == 1, "at 125 %: 14 -> 17.5 -> 18, 16 -> 20, 1 -> 1.25 -> 1");
  u.SetPercent(300);
  d8test::Check(u.ScalePixels(10) == 30 && u.ScalePixels(7) == 21, "at 300 %: 10 -> 30");
  u.SetPercent(100);
  d8test::Check(u.ScalePixels(13) == 13 && u.ScalePixels(-13) == -13, "at 100 % sizes are unchanged");
  u.SetPercent(150);
  d8test::Check(u.ScalePixels(3) == 5 && u.ScalePixels(1) == 2 && u.ScalePixels(-3) == -5, "at 150 %: 3 -> 4.5 -> 5, 1 -> 1.5 -> 2, -3 -> -5");
  // The system scale does not enter.
  u.SetPercent(75);
  d8test::Check(u.EffectiveFactor(1.0) == 0.75 && u.EffectiveFactor(1.5) == 0.75 && u.EffectiveFactor(2.0) == 0.75, "at 75 % the factor is 0.75 whatever the system scale (1, 1.5, 2)");
  u.SetPercent(300);
  d8test::Check(u.EffectiveFactor(1.0) == 3.0 && u.EffectiveFactor(0.5) == 3.0 && u.EffectiveFactor(4.0) == 3.0, "at 300 % the factor is 3 whatever the system scale");
  u.SetPercent(125);
  d8test::Check(u.EffectiveFactor(2.0) == 1.25, "at 125 % the factor is 1.25");
  // Text.
  d8test::Check(u.ToText() == "ui_scale_percent=125\n", "saved text is ui_scale_percent=125");
  UiScale w;
  d8test::Check(UiScale::FromText(u.ToText(), w) && w.Percent() == 125, "the text reads back to 125");
  d8test::Check(UiScale::FromText("x=1\n ui_scale_percent = 75 \n", w) && w.Percent() == 75, "blanks and other lines are ignored when reading");
  d8test::Check(UiScale::FromText("ui_scale_percent=000000300\n", w) && w.Percent() == 300 && !UiScale::FromText("ui_scale_percent=0000000100\n", w) && w.Percent() == 300, "nine digits are read (000000300 is 300); ten digits are refused");
  UiScale w2;
  d8test::Check(UiScale::FromText("ui_scale_percent=75\n", w2) && w2.Percent() == 75 && UiScale::FromText("ui_scale_percent=300\n", w2) && w2.Percent() == 300 && !UiScale::FromText("ui_scale_percent=\n", w2) && !UiScale::FromText("ui_scale_percent=+\n", w2) && w2.Percent() == 300, "75 and 300 read back; an empty or sign-only value is refused");
  d8test::Check(!UiScale::FromText("ui_scale_percent=74\n", w) && !UiScale::FromText("ui_scale_percent=301\n", w) && !UiScale::FromText("ui_scale_percent=abc\n", w) && !UiScale::FromText("other=100\n", w) && w.Percent() == 300, "text with 74, 301, a word or no value is refused and the value stays");
}

// D8-RHINO-CENSUS-0006: theme setting light, dark or follow the system.
D8_EXTRA_TEST(Sq9UxThemeLightDarkSystem) {
  d8test::Check(std::string(ThemeName(ThemeChoice::Light)) == "light" && std::string(ThemeName(ThemeChoice::Dark)) == "dark" && std::string(ThemeName(ThemeChoice::FollowSystem)) == "system", "the three choices are named light, dark and system");
  ThemeChoice t = ThemeChoice::Dark;
  d8test::Check(ParseTheme("LIGHT", t) && t == ThemeChoice::Light, "LIGHT parses as light");
  d8test::Check(ParseTheme("  Dark ", t) && t == ThemeChoice::Dark, "Dark with blanks parses as dark");
  d8test::Check(ParseTheme("System", t) && t == ThemeChoice::FollowSystem, "System parses as follow-system");
  t = ThemeChoice::Light;
  d8test::Check(!ParseTheme("auto", t) && !ParseTheme("", t) && !ParseTheme("darker", t) && t == ThemeChoice::Light, "other words are refused and leave the value alone");
  // Which scheme is drawn: 3 x 2 cases.
  d8test::Check(!UseDarkColours(ThemeChoice::Light, true) && !UseDarkColours(ThemeChoice::Light, false), "light is never dark, even when the system is dark");
  d8test::Check(UseDarkColours(ThemeChoice::Dark, true) && UseDarkColours(ThemeChoice::Dark, false), "dark is always dark, even when the system is light");
  d8test::Check(UseDarkColours(ThemeChoice::FollowSystem, true) && !UseDarkColours(ThemeChoice::FollowSystem, false), "follow-system takes the system's choice");
  // Text round trip for each.
  const ThemeChoice all[] = {ThemeChoice::Light, ThemeChoice::Dark, ThemeChoice::FollowSystem};
  bool ok = true;
  for (ThemeChoice c : all) {
    ThemeChoice back = ThemeChoice::Light;
    if (c == ThemeChoice::Light) back = ThemeChoice::Dark;
    ok = ok && ThemeFromText(ThemeToText(c), back) && back == c;
  }
  d8test::Check(ok, "each choice reads back from its saved text");
  d8test::Check(ThemeToText(ThemeChoice::Dark) == "theme=dark\n" && ThemeToText(ThemeChoice::FollowSystem) == "theme=system\n", "saved text is theme=dark, theme=system");
  t = ThemeChoice::Dark;
  d8test::Check(!ThemeFromText("theme=blue\n", t) && !ThemeFromText("colour=dark\n", t) && t == ThemeChoice::Dark, "an unknown theme or a missing line is refused and leaves the value alone");
  d8test::Check(ThemeFromText("a=b\ntheme = Light\n", t) && t == ThemeChoice::Light, "other lines and blanks are ignored when reading");
}

// D8-BLENDER-PAIN-0020: the undo memory budget is a hard cap.
D8_EXTRA_TEST(Sq9UxUndoBudgetStrict) {
  // Budget 100: 40 + 40 + 40 = 120 does not fit, so the oldest (A) goes.
  UndoHistory h(100);
  h.Push("A", 40);
  h.Push("B", 40);
  d8test::Check(h.Usage() == 80 && h.UndoDepth() == 2, "A and B (80 bytes) fit in 100");
  h.Push("C", 40);
  d8test::Check(h.Usage() == 80 && h.UndoLabels() == Strings({"B", "C"}), "adding C (120 bytes) drops the oldest, A: usage 80");
  h.Push("D", 30);
  d8test::Check(h.Usage() == 70 && h.UndoLabels() == Strings({"C", "D"}), "adding D (30) gives 110, so B goes: C and D, 70 bytes");
  std::string lab;
  d8test::Check(h.Undo(&lab) && lab == "D" && h.UndoDepth() == 1 && h.RedoDepth() == 1 && h.Usage() == 70, "undo moves D to redo; the bytes still count: 70");
  d8test::Check(h.Undo(&lab) && lab == "C" && h.UndoDepth() == 0 && h.RedoDepth() == 2 && !h.Undo(&lab), "undo moves C too; nothing is left to undo");
  d8test::Check(h.Redo(&lab) && lab == "C" && h.UndoLabels() == Strings({"C"}) && h.RedoDepth() == 1, "redo brings back C first");
  // A new edit ends the redo chain (D is gone): C 40 + E 60 = 100, exactly the cap, which is allowed.
  h.Push("E", 60);
  d8test::Check(h.RedoDepth() == 0 && h.Usage() == 100 && h.UndoLabels() == Strings({"C", "E"}), "a new edit drops the redo chain; 40 + 60 = 100 equals the cap and is kept");
  h.Push("F", 1);
  d8test::Check(h.Usage() == 61 && h.UndoLabels() == Strings({"E", "F"}), "one byte more (101) drops C: E and F, 61 bytes");
  h.Push("G", 100);
  d8test::Check(h.Usage() == 100 && h.UndoLabels() == Strings({"G"}), "an edit as big as the whole cap pushes out everything older");
  d8test::Check(h.Push("H", 101) == UndoHistory::PushResult::TooLarge && h.Usage() == 0 && h.UndoDepth() == 0 && h.RedoDepth() == 0, "an edit of 101 bytes cannot be kept: refused and the history is cleared (no gap in the chain)");
  d8test::Check(h.Push("I", 100) == UndoHistory::PushResult::Stored && h.Usage() == 100, "exactly the cap is stored");
  UndoHistory e(10);
  std::string none_label = "unchanged";
  d8test::Check(!e.Undo(&none_label) && !e.Redo(&none_label) && none_label == "unchanged" && e.Usage() == 0 && e.UndoDepth() == 0 && e.RedoDepth() == 0 && e.Budget() == 10, "undo and redo on an empty history report false and touch nothing");
  // Shrinking the budget applies at once.
  UndoHistory s(100);
  s.Push("a", 30);
  s.Push("b", 30);
  s.Push("c", 30);
  s.SetBudget(70);
  d8test::Check(s.Budget() == 70 && s.Usage() == 60 && s.UndoLabels() == Strings({"b", "c"}), "lowering the budget to 70 drops a at once: 60 bytes");
  s.SetBudget(60);
  d8test::Check(s.Usage() == 60 && s.UndoDepth() == 2, "a budget equal to the usage drops nothing");
  s.SetBudget(59);
  d8test::Check(s.Usage() == 30 && s.UndoLabels() == Strings({"c"}), "59 drops b as well");
  s.SetBudget(1000);
  d8test::Check(s.Usage() == 30 && s.UndoDepth() == 1, "raising the budget never brings anything back");
  // Redo entries are dropped, farthest first, only after the undo entries.
  UndoHistory q(100);
  q.Push("x", 20);
  q.Push("y", 20);
  q.Push("z", 20);
  q.Undo();
  q.Undo();    // undo [x], redo [z, y]: the next redo is y, the farthest is z
  q.SetBudget(40);
  d8test::Check(q.Usage() == 40 && q.UndoDepth() == 0 && q.RedoDepth() == 2, "budget 40 with 60 used drops the undo entry x first");
  q.SetBudget(20);
  std::string rl;
  d8test::Check(q.Usage() == 20 && q.RedoDepth() == 1 && q.Redo(&rl) && rl == "y", "budget 20 then drops the farthest redo entry z and keeps y");
  q.SetBudget(0);
  d8test::Check(q.Usage() == 0 && q.UndoDepth() == 0 && q.RedoDepth() == 0, "budget 0 keeps nothing");
  // Never above the cap through 2000 mixed operations (a fixed pseudo-random sequence).
  UndoHistory p(500);
  std::uint32_t seed = 12345;
  bool never_over = true;
  size_t pushes = 0;
  for (int i = 0; i < 2000; ++i) {
    seed = seed * 1664525u + 1013904223u;
    const unsigned op = (seed >> 24) % 10;
    if (op < 6) { p.Push("p" + std::to_string(i), (seed >> 8) % 300); ++pushes; }
    else if (op < 8) p.Undo();
    else if (op < 9) p.Redo();
    else p.SetBudget(200 + (seed >> 8) % 600);
    if (p.Usage() > p.Budget()) never_over = false;
  }
  d8test::Check(never_over && pushes > 1000 && p.UndoDepth() + p.RedoDepth() < pushes, "usage never exceeded the budget in 2000 mixed operations");
}

// D8-GH-REQ-0005: a slider that accepts typing, steps, widens its range and holds exact values.
D8_EXTRA_TEST(Sq9UxSliderExactValues) {
  // Range 0 .. 10.0 in tenths (units of 0.1), step 0.1.
  NumberSlider s(0, 100, 1, 1, 0);
  double naive = 0.0;
  for (int i = 0; i < 10; ++i) naive += 0.1;
  d8test::Check(naive != 1.0, "control: adding 0.1 ten times in a double does not give 1");
  for (int i = 0; i < 10; ++i) s.Step(1);
  d8test::Check(s.ValueUnits() == 10 && s.Value() == 1.0 && s.Text() == "1.0", "ten steps of 0.1 give exactly 1: units 10, value 1.0, text 1.0");
  s.Step(-4);
  d8test::Check(s.ValueUnits() == 6 && s.Value() == 0.6 && s.Text() == "0.6", "four steps down give exactly 0.6");
  d8test::Check(s.Step(3) == 9 && s.Value() == 0.9, "three steps up give 0.9");
  d8test::Check(s.Step(1000) == 100 && s.Text() == "10.0", "stepping past the top stops at the maximum 10.0");
  d8test::Check(s.Step(-100000) == 0 && s.Text() == "0.0", "stepping past the bottom stops at the minimum 0.0");
  // Typing.
  d8test::Check(s.SetFromText("0.3") && s.ValueUnits() == 3 && s.Value() == 0.3, "typing 0.3 holds exactly 0.3");
  d8test::Check(s.SetFromText("+2.5") && s.ValueUnits() == 25 && s.SetFromText("0.0") && s.ValueUnits() == 0 && s.SetFromText("0.3") && s.ValueUnits() == 3, "a plus sign is allowed and 0.0 is 0");
  d8test::Check(s.SetFromText(" 7.0 ") && s.ValueUnits() == 70, "typing 7.0 with blanks gives 70 units");
  d8test::Check(s.SetFromText("0.30") && s.ValueUnits() == 3, "typing 0.30 is the same as 0.3 (a trailing zero is not more precision)");
  d8test::Check(s.SetFromText(".5") && s.ValueUnits() == 5, "typing .5 gives 0.5");
  d8test::Check(s.SetFromText("10.0") && s.ValueUnits() == 100, "the maximum itself can be typed");
  d8test::Check(s.SetFromText("0") && s.ValueUnits() == 0, "the minimum itself can be typed");
  s.SetFromText("2.5");
  d8test::Check(!s.SetFromText("0.35") && s.ValueUnits() == 25, "0.35 needs two decimals: refused, value stays");
  d8test::Check(!s.SetFromText("abc") && !s.SetFromText("") && !s.SetFromText("1.2.3") && !s.SetFromText("--1") && !s.SetFromText("1e2") && !s.SetFromText("-") && !s.SetFromText(".") && s.ValueUnits() == 25, "words, empty, 1.2.3, --1, 1e2, - and . are refused");
  d8test::Check(!s.SetFromText("10.1") && !s.SetFromText("-0.5") && s.ValueUnits() == 25, "10.1 above the range and -0.5 below it are refused");
  // Widening on demand.
  d8test::Check(!s.WidenRange(10, 100) && !s.WidenRange(0, 99) && s.MinUnits() == 0 && s.MaxUnits() == 100, "a new range that does not contain the old one is refused");
  d8test::Check(s.WidenRange(-50, 2000) && s.MinUnits() == -50 && s.MaxUnits() == 2000 && s.ValueUnits() == 25, "widening to -5.0 .. 200.0 keeps the value 2.5");
  d8test::Check(s.SetFromText("10.1") && s.ValueUnits() == 101 && s.SetFromText("-0.5") && s.ValueUnits() == -5 && s.Text() == "-0.5" && s.Value() == -0.5, "values outside the old range can now be typed; -0.5 shows as -0.5");
  d8test::Check(s.WidenRange(-50, 2000), "widening to the same range is allowed");
  // No decimals, and three decimals.
  NumberSlider n(0, 100, 5, 0, 0);
  d8test::Check(n.SetFromText("12") && n.ValueUnits() == 12 && n.SetFromText("12.0") && !n.SetFromText("12.5") && n.Text() == "12" && n.Step(2) == 22, "an integer slider takes 12 and 12.0, refuses 12.5, steps by 5");
  NumberSlider m(0, 5000, 25, 3, 0);
  for (int i = 0; i < 5; ++i) m.Step(1);
  d8test::Check(m.ValueUnits() == 125 && m.Value() == 0.125 && m.Text() == "0.125", "five steps of 0.025 give exactly 0.125");
  d8test::Check(m.SetFromText("1.5") && m.ValueUnits() == 1500 && m.Value() == 1.5 && m.SetFromText("2") && m.ValueUnits() == 2000 && m.SetFromText("0.07") && m.ValueUnits() == 70 && m.Text() == "0.070", "short text is padded to the decimals the slider holds: 1.5 is 1.500, 2 is 2.000, 0.07 is 0.070");
  d8test::Check(!m.SetFromText("1234567890123456") && !m.SetFromText("12345678901234567890") && m.ValueUnits() == 70, "text with 16 or more integer digits is refused and changes nothing");
  d8test::Check(m.SetFromText("1.005") && m.ValueUnits() == 1005 && m.Text() == "1.005" && !m.SetFromText("1.0051"), "1.005 is held as typed; 1.0051 needs a fourth decimal");
  // The row's own figure: a typed value comes back exactly. 1001 values k/1000 typed as text equal the nearest double of the same text.
  NumberSlider t(0, 1000, 1, 3, 0);
  bool exact = true;
  for (int k = 0; k <= 1000; ++k) {
    std::string txt = std::to_string(k / 1000) + "." + std::string(k % 1000 < 10 ? "00" : k % 1000 < 100 ? "0" : "") + std::to_string(k % 1000);
    exact = exact && t.SetFromText(txt) && t.ValueUnits() == k && t.Value() == std::strtod(txt.c_str(), nullptr) && t.Text() == txt;
  }
  d8test::Check(exact, "1001 typed values 0.000 .. 1.000 each come back exactly (value, units and text)");
  // The initial value is held inside the range.
  NumberSlider c(10, 20, 1, 0, 99);
  NumberSlider d(10, 20, 1, 0, -5);
  d8test::Check(c.ValueUnits() == 20 && d.ValueUnits() == 10, "an initial value outside the range is brought to the nearest end");
}

// D8-SKETCHUP-CENSUS-0267 and D8-SKETCHUP-CENSUS-0269 and D8-REVIT-CENSUS-0978: see the tests below.
D8_EXTRA_TEST(Sq9UxShortcutMapping) {
  const struct { const char* in; const char* want; } good[] = {
      {"ctrl+shift+v", "Ctrl+Shift+V"}, {"Shift+Ctrl+V", "Ctrl+Shift+V"}, {"CONTROL + alt + del", "Ctrl+Alt+Delete"}, {"cmd+Return", "Meta+Enter"},
      {"f5", "F5"}, {"F24", "F24"}, {"Alt+F8", "Alt+F8"}, {"Option+Space", "Alt+Space"}, {"PgUp", "PageUp"}, {"1", "1"}, {"super+shift+ctrl+alt+Esc", "Ctrl+Alt+Shift+Meta+Esc"},
      {"command+pgdn", "Meta+PageDown"}, {"  Ctrl + z ", "Ctrl+Z"}, {"ins", "Insert"}, {"escape", "Esc"}, {"win+left", "Meta+Left"},
  };
  bool all = true;
  for (const auto& g : good) {
    std::string c;
    all = all && CanonicalChord(g.in, c) && c == g.want;
  }
  d8test::Check(all, "16 spellings of chords reduce to their canonical form (modifier order Ctrl, Alt, Shift, Meta)");
  const char* bad[] = {"", "Ctrl", "Ctrl+", "+A", "A+B", "Ctrl+Ctrl+A", "Ctrl+Foo", "F25", "F0", "F05", "Shift+Alt", "Ctrl+Alt+Shift+Meta+Alt+K", "AB", "Ctrl++"};
  bool none = true;
  for (const char* b : bad) {
    std::string c = "unchanged";
    none = none && !CanonicalChord(b, c) && c == "unchanged";
  }
  d8test::Check(none, "14 invalid chords (no key, two keys, repeated modifier, unknown name, F0, F25, F05) are refused and leave the result alone");

  // Every key name, in its canonical spelling, in lower case and in capitals; and every alias.
  Strings keys = {"Esc", "Enter", "Tab", "Space", "Backspace", "Delete", "Insert", "Home", "End", "PageUp", "PageDown", "Up", "Down", "Left", "Right"};
  for (char c = 'A'; c <= 'Z'; ++c) keys.push_back(std::string(1, c));
  for (char c = '0'; c <= '9'; ++c) keys.push_back(std::string(1, c));
  for (int n = 1; n <= 24; ++n) keys.push_back("F" + std::to_string(n));
  bool every_key = keys.size() == 15 + 26 + 10 + 24;
  for (const std::string& k : keys) {
    std::string lo = k, up = k, c1, c2, c3;
    for (char& ch : lo) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    for (char& ch : up) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    every_key = every_key && CanonicalChord(k, c1) && c1 == k && CanonicalChord(lo, c2) && c2 == k && CanonicalChord(up, c3) && c3 == k;
  }
  d8test::Check(every_key, "all 75 key names (letters, digits, F1 to F24, 15 named keys) read in canonical spelling, lower case and capitals");
  const struct { const char* alias; const char* canon; } aliases[] = {{"escape", "Esc"}, {"return", "Enter"}, {"del", "Delete"}, {"ins", "Insert"}, {"pgup", "PageUp"}, {"pgdn", "PageDown"},
                                                                      {"control+a", "Ctrl+A"}, {"option+a", "Alt+A"}, {"cmd+a", "Meta+A"}, {"command+a", "Meta+A"}, {"win+a", "Meta+A"}, {"super+a", "Meta+A"}, {"meta+a", "Meta+A"}};
  bool alias_ok = true;
  for (const auto& a : aliases) {
    std::string c;
    alias_ok = alias_ok && CanonicalChord(a.alias, c) && c == a.canon;
  }
  d8test::Check(alias_ok, "13 aliases (escape, return, del, ins, pgup, pgdn, control, option, cmd, command, win, super, meta) read as their canonical names");
  bool dup_refused = true;
  for (const char* d : {"Ctrl+Ctrl+A", "Alt+Alt+A", "Shift+Shift+A", "Meta+Meta+A", "Ctrl+Control+A", "F100", "F1F2", "Ctrl+A+"}) {
    std::string c;
    dup_refused = dup_refused && !CanonicalChord(d, c);
  }
  d8test::Check(dup_refused, "a repeated modifier (also through an alias), F100, F1F2 and a trailing + are refused");

  ShortcutMap m;
  d8test::Check(m.Bind("Ctrl+Shift+V", "paste_as_block") == ShortcutMap::BindResult::Bound && m.Bind("F5", "cycle_isoplane") == ShortcutMap::BindResult::Bound && m.Size() == 2, "two chords bind");
  d8test::Check(m.CommandFor("shift+ctrl+v") == "paste_as_block" && m.CommandFor("f5") == "cycle_isoplane" && m.CommandFor("F6").empty() && m.CommandFor("Ctrl+").empty(), "a chord finds its command in any spelling; unbound or invalid chords find nothing");
  std::string existing;
  d8test::Check(m.Bind("shift+ctrl+v", "other", false, &existing) == ShortcutMap::BindResult::Conflict && existing == "paste_as_block" && m.CommandFor("Ctrl+Shift+V") == "paste_as_block" && m.Size() == 2, "binding a taken chord is a conflict that names the holder and changes nothing");
  d8test::Check(m.Bind("Ctrl+Shift+V", "paste_as_block") == ShortcutMap::BindResult::Unchanged && m.Size() == 2, "binding the same pair again changes nothing");
  d8test::Check(m.Bind("Ctrl+Shift+V", "other", true) == ShortcutMap::BindResult::Replaced && m.CommandFor("Ctrl+Shift+V") == "other" && m.Size() == 2, "with replace the chord moves to the new command");
  d8test::Check(m.Bind("Ctrl+Foo", "x") == ShortcutMap::BindResult::Invalid && m.Bind("F6", "") == ShortcutMap::BindResult::Invalid && m.Bind("F6", "   ") == ShortcutMap::BindResult::Invalid && m.Size() == 2, "an invalid chord or an empty command is refused");
  m.Bind("F7", "c");
  m.Bind("Alt+F7", "c");
  d8test::Check(m.ChordsFor("c") == Strings({"Alt+F7", "F7"}) && m.ChordsFor("cycle_isoplane") == Strings({"F5"}) && m.ChordsFor("nothing").empty(), "one command can have several chords, listed sorted; a command with none lists none");
  ShortcutMap e;
  e.Bind("F5", "cycle_isoplane");
  e.Bind("Ctrl+Shift+V", "paste_as_block");
  e.Bind("Alt+F8", "open_macro");
  d8test::Check(e.ToText() == "Alt+F8=open_macro\nCtrl+Shift+V=paste_as_block\nF5=cycle_isoplane\n", "the text lists chords in sorted order, one per line");
  d8test::Check(ShortcutMap().ToText().empty(), "an empty map has empty text");
}

D8_EXTRA_TEST(Sq9UxShortcutRemove) {
  ShortcutMap m;
  m.Bind("Ctrl+Shift+V", "paste_as_block");
  m.Bind("F5", "cycle_isoplane");
  m.Bind("Alt+F5", "cycle_isoplane");
  d8test::Check(m.Unbind("shift+ctrl+v") && m.CommandFor("Ctrl+Shift+V").empty() && m.Size() == 2, "a chord is removed through another spelling of it");
  d8test::Check(!m.Unbind("Ctrl+Shift+V") && !m.Unbind("F9") && !m.Unbind("Ctrl+") && m.Size() == 2, "removing an unbound or invalid chord reports false and changes nothing");
  d8test::Check(m.CommandFor("F5") == "cycle_isoplane" && m.CommandFor("Alt+F5") == "cycle_isoplane", "other chords stay bound");
  d8test::Check(m.Unbind("F5") && m.ChordsFor("cycle_isoplane") == Strings({"Alt+F5"}), "removing one chord of a command leaves its other chord");
  d8test::Check(m.Bind("Ctrl+Shift+V", "something_else") == ShortcutMap::BindResult::Bound && m.CommandFor("ctrl+shift+v") == "something_else", "a removed chord can be bound again with no conflict");
  d8test::Check(m.ToText() == "Alt+F5=cycle_isoplane\nCtrl+Shift+V=something_else\n", "the saved text no longer has the removed chords");
}

D8_EXTRA_TEST(Sq9UxShortcutImport) {
  const std::string text =
      "# shortcuts\n"                         // 1
      "Ctrl+Shift+V = paste_as_block\n"       // 2 bound
      "F5=cycle_isoplane\n"                   // 3 bound
      "\n"                                    // 4
      "alt+f8 =  open_macro\n"                // 5 bound
      "bad line without equals\n"             // 6 bad
      "Ctrl+Foo=nothing\n"                    // 7 bad (chord)
      "F6=\n"                                 // 8 bad (command)
      "shift+ctrl+v=other_command\n"          // 9 conflict with line 2
      "F5=cycle_isoplane\n";                  // 10 repeat
  ShortcutMap a;
  const ShortcutMap::ImportReport ra = a.Import(text, false);
  d8test::Check(ra.bound == 3 && ra.replaced == 0 && ra.unchanged == 1 && ra.bad_lines == std::vector<int>({6, 7, 8}) && ra.conflict_lines == std::vector<int>({9}), "import into an empty map: 3 bound, 1 repeat, bad lines 6, 7, 8, conflict line 9");
  d8test::Check(a.ToText() == "Alt+F8=open_macro\nCtrl+Shift+V=paste_as_block\nF5=cycle_isoplane\n", "the good lines loaded with chords and commands intact; the conflicting line did not overwrite");
  ShortcutMap b;
  const ShortcutMap::ImportReport rb = b.Import(text, true);
  d8test::Check(rb.bound == 3 && rb.replaced == 1 && rb.unchanged == 1 && rb.conflict_lines.empty() && rb.bad_lines == std::vector<int>({6, 7, 8}) && b.CommandFor("Ctrl+Shift+V") == "other_command", "with replace the later line wins: 1 replaced, no conflict lines");
  // Existing bindings: kept unless the file says otherwise.
  ShortcutMap c;
  c.Bind("F9", "keep_me");
  c.Bind("F5", "old");
  const ShortcutMap::ImportReport rc = c.Import(text, false);
  d8test::Check(rc.bound == 2 && rc.conflict_lines == std::vector<int>({3, 9, 10}) && c.CommandFor("F9") == "keep_me" && c.CommandFor("F5") == "old" && c.CommandFor("Alt+F8") == "open_macro", "without replace an existing F5 is kept (lines 3 and 10 conflict, and line 9 conflicts with line 2) and unrelated bindings stay");
  ShortcutMap d;
  d.Bind("F9", "keep_me");
  d.Bind("F5", "old");
  d.Import(text, true);
  d8test::Check(d.CommandFor("F5") == "cycle_isoplane" && d.CommandFor("F9") == "keep_me", "with replace the file's F5 wins and F9 is still there");
  // Windows line ends, and a round trip of the saved text.
  ShortcutMap w;
  const ShortcutMap::ImportReport rw = w.Import("F10=cmd10\r\nCtrl+Alt+K=cmd_k\r\n", false);
  d8test::Check(rw.bound == 2 && w.CommandFor("F10") == "cmd10" && w.CommandFor("Ctrl+Alt+K") == "cmd_k", "CRLF line ends load with clean command names");
  ShortcutMap back;
  const ShortcutMap::ImportReport rr = back.Import(a.ToText(), false);
  d8test::Check(rr.bound == 3 && rr.bad_lines.empty() && rr.conflict_lines.empty() && back.ToText() == a.ToText(), "saved text imports into a new map as an identical map");
  ShortcutMap empty;
  const ShortcutMap::ImportReport re = empty.Import("", false);
  d8test::Check(re.bound == 0 && re.bad_lines.empty() && empty.Size() == 0, "empty text imports nothing");
  ShortcutMap bl;
  const ShortcutMap::ImportReport rbl = bl.Import("   \n\t \nF6=   \n  F7 =  cmd7  \n   # a comment with blanks before it\n", false);
  d8test::Check(rbl.bound == 1 && rbl.bad_lines == std::vector<int>({3}) && rbl.conflict_lines.empty() && bl.Size() == 1 && bl.CommandFor("F7") == "cmd7", "blank-only lines are skipped, an all-blank command is a bad line, blanks around chord, = and command are trimmed, and an indented # line is a comment");
  ShortcutMap eq;
  eq.Import("F1 = a=b\n", false);
  d8test::Check(eq.CommandFor("F1") == "a=b", "the line splits at the first = only: a command may contain =");
}

}  // namespace
