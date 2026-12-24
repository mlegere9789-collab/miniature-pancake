// SQ12 ux squad: panel pin and auto-hide behaviour (ux_panels.h) for D8-REVIT-REQ-0043.
//
// Oracle: every sequence of enter, leave and time is a small timetable (milliseconds) whose expected visibility is read off by hand in the comments:
// a panel left at time t with a delay d is shown for times below t + d and hidden from t + d on; docked width is the sum of pinned widths.
#include <string>

#include "dino8/kernel/ux_panels.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::ux;
}

D8_EXTRA_TEST(Sq12UxPanelPinAndAutoHide) {
  PanelDock d;
  d8test::Check(d.HideDelay() == 400 && d.DefaultMode() == PanelMode::Pinned && d.Count() == 0, "defaults: delay 400 ms, new panels pinned, no panels");
  d8test::Check(d.Add("browser", 300) && d.Add("properties", 250) && d.Add("tools", 60), "three panels added (300, 250 and 60 px wide)");
  d8test::Check(!d.Add("browser", 100) && !d.Add("", 100) && !d.Add("x", 0) && !d.Add("y", -5) && d.Count() == 3, "a repeated id, an empty id and a width of 0 or less are refused");
  d8test::Check(d.Mode("browser") == PanelMode::Pinned && d.Visible("browser", 0) && d.Visible("properties", 99999) && d.DockedWidth() == 610 && d.OverlayWidth(0) == 0, "all pinned: all shown, 300 + 250 + 60 = 610 px docked, nothing overlaid");
  d8test::Check(!d.Visible("nothing", 0) && d.Mode("nothing") == PanelMode::Pinned && !d.SetMode("nothing", PanelMode::AutoHide, 0), "an unknown panel is not shown and cannot be set");
  // One call sets a panel to auto-hide; it collapses at once because nothing is in it.
  d8test::Check(d.SetMode("properties", PanelMode::AutoHide, 1000), "properties set to auto-hide");
  d8test::Check(d.Mode("properties") == PanelMode::AutoHide && !d.Visible("properties", 1000) && !d.Visible("properties", 1001), "it is collapsed from that moment");
  d8test::Check(d.DockedWidth() == 360 && d.OverlayWidth(1000) == 0 && d.Visible("browser", 1000), "the work area gets its 250 px back: docked width 300 + 60 = 360; the other panels are untouched");
  // Hover: shown while the pointer is in it; after it leaves at 2000 shown until 2400 (exclusive).
  d.PointerEnter("properties", 1500);
  d8test::Check(d.Visible("properties", 1500) && d.Visible("properties", 9000) && d.OverlayWidth(1500) == 250 && d.DockedWidth() == 360, "while the pointer is over it the panel is shown, drawn over the work area (overlay 250 px), docked width unchanged");
  d.PointerLeave("properties", 2000);
  d8test::Check(d.Visible("properties", 2000) && d.Visible("properties", 2399) && !d.Visible("properties", 2400) && !d.Visible("properties", 5000), "after the pointer leaves at 2000 it stays until 2399 and is hidden from 2400 (delay 400)");
  d8test::Check(d.OverlayWidth(2399) == 250 && d.OverlayWidth(2400) == 0, "the overlay follows");
  // Coming back within the delay cancels the hide.
  d.PointerEnter("properties", 2300);
  d.PointerLeave("properties", 2350);
  d8test::Check(d.Visible("properties", 2749) && !d.Visible("properties", 2750), "leaving again at 2350 restarts the delay: shown to 2749, hidden from 2750");
  d.PointerEnter("properties", 3000);
  d8test::Check(d.Visible("properties", 3000) && d.Visible("properties", 3399) && d.Visible("properties", 3400), "re-entering while shown keeps it shown (before leaving there is no timer)");
  // Keyboard focus keeps it open like the pointer.
  d.FocusIn("properties", 3100);
  d.PointerLeave("properties", 3200);
  d8test::Check(d.Visible("properties", 4000) && d.Visible("properties", 50000), "with the focus in the panel it stays shown after the pointer leaves");
  d.FocusOut("properties", 5000);
  d8test::Check(d.Visible("properties", 5399) && !d.Visible("properties", 5400), "when the focus leaves at 5000 the delay starts: hidden from 5400");
  // Pointer and focus both: the delay starts when the last of them leaves.
  d.PointerEnter("properties", 6000);
  d.FocusIn("properties", 6000);
  d.FocusOut("properties", 6100);
  d8test::Check(d.Visible("properties", 7000), "focus out while the pointer is still in: stays");
  d.PointerLeave("properties", 7000);
  d8test::Check(d.Visible("properties", 7399) && !d.Visible("properties", 7400), "the delay counts from the last one leaving (7000)");
  // Pin it again: shown always and docked; unpinning it far from the pointer collapses it at once.
  d8test::Check(d.SetMode("properties", PanelMode::Pinned, 8000) && d.Visible("properties", 8000) && d.DockedWidth() == 610 && d.OverlayWidth(8000) == 0, "pinned again: shown, docked width back to 610");
  d8test::Check(d.SetMode("properties", PanelMode::AutoHide, 9000) && !d.Visible("properties", 9000) && d.DockedWidth() == 360, "unpinned at 9000 with the pointer away: hidden at once");
  // Setting auto-hide while the pointer is inside keeps it shown until the pointer has left and the delay passed.
  d.SetMode("properties", PanelMode::Pinned, 9500);
  d.PointerEnter("properties", 9600);
  d.SetMode("properties", PanelMode::AutoHide, 9700);
  d8test::Check(d.Visible("properties", 9700) && d.Visible("properties", 12000), "set to auto-hide with the pointer inside: still shown");
  d.PointerLeave("properties", 12000);
  d8test::Check(d.Visible("properties", 12399) && !d.Visible("properties", 12400), "and hidden 400 ms after the pointer leaves");
  // Several auto-hide panels at once.
  d.SetMode("browser", PanelMode::AutoHide, 13000);
  d.PointerEnter("browser", 13100);
  d.PointerEnter("properties", 13100);
  d8test::Check(d.OverlayWidth(13100) == 550 && d.DockedWidth() == 60 && d.Visible("tools", 13100), "browser and properties both shown over the work area: overlay 300 + 250 = 550, docked 60");
  // Setting auto-hide again while the panel is only waiting out its delay collapses it from that moment (nothing is in it).
  d.PointerLeave("browser", 14000);
  d.PointerLeave("properties", 14000);
  d8test::Check(d.Visible("browser", 14200) && d.Visible("properties", 14200), "both left at 14000: still shown at 14200 (delay 400)");
  d8test::Check(d.SetMode("browser", PanelMode::AutoHide, 14200) && !d.Visible("browser", 14200) && d.Visible("properties", 14200), "setting auto-hide on browser at 14200 collapses it from that moment; properties keeps waiting out its delay");
  d8test::Check(d.SetMode("properties", PanelMode::AutoHide, 14300) && d.Visible("properties", 14299) == true && !d.Visible("properties", 14300), "and the same for properties at 14300");
}

D8_EXTRA_TEST(Sq12UxPanelDelayDefaultAndSettingsText) {
  PanelDock d;
  d8test::Check(d.SetHideDelay(0) && d.HideDelay() == 0 && d.SetHideDelay(5000) && d.HideDelay() == 5000 && d.SetHideDelay(250) && d.HideDelay() == 250, "the delay can be 0, 5000 or 250 ms");
  d8test::Check(!d.SetHideDelay(-1) && !d.SetHideDelay(5001) && d.HideDelay() == 250, "-1 and 5001 are refused and 250 stays");
  d.SetDefaultMode(PanelMode::AutoHide);
  d8test::Check(d.DefaultMode() == PanelMode::AutoHide && d.Add("a", 100) && d.Mode("a") == PanelMode::AutoHide && !d.Visible("a", 0), "with auto-hide as the default a new panel starts auto-hide and collapsed");
  d.SetDefaultMode(PanelMode::Pinned);
  d.Add("b", 80);
  d8test::Check(d.Mode("a") == PanelMode::AutoHide && d.Mode("b") == PanelMode::Pinned, "changing the default does not change panels that exist");
  // Delay 0: hidden the moment the pointer leaves.
  d.SetHideDelay(0);
  d.PointerEnter("a", 10);
  d.PointerLeave("a", 20);
  d8test::Check(!d.Visible("a", 20), "with a delay of 0 the panel is hidden the moment the pointer leaves");
  d.SetHideDelay(1000);
  d.PointerEnter("a", 30);
  d.PointerLeave("a", 40);
  d8test::Check(d.Visible("a", 1039) && !d.Visible("a", 1040), "with a delay of 1000 left at 40: hidden from 1040");
  // Settings text.
  d.SetHideDelay(250);
  d8test::Check(d.ToText() == "panel.default=pinned\npanel.hide_delay_ms=250\npanel.a=autohide\npanel.b=pinned\n", "saved: the default, the delay and each panel's mode sorted by id");
  PanelDock e;
  e.Add("a", 100);
  e.Add("b", 80);
  e.Add("c", 40);
  d8test::Check(e.ApplyText(d.ToText(), 0), "the text applies to another dock that has the panels");
  d8test::Check(e.Mode("a") == PanelMode::AutoHide && e.Mode("b") == PanelMode::Pinned && e.Mode("c") == PanelMode::Pinned && e.HideDelay() == 250 && !e.Visible("a", 0) && e.DockedWidth() == 120, "panel a auto-hide and collapsed, b pinned, c untouched, delay 250, docked 80 + 40");
  PanelDock g;
  g.Add("a", 1);
  d8test::Check(g.ApplyText("panel.default=autohide\n", 0) && g.DefaultMode() == PanelMode::AutoHide && g.HideDelay() == 400 && g.Mode("a") == PanelMode::Pinned, "a text with only some lines changes only those settings");
  // Refusals change nothing at all.
  PanelDock h;
  h.Add("a", 10);
  h.Add("b", 10);
  h.SetHideDelay(111);
  auto refuses = [&h](const std::string& t) { return !h.ApplyText(t, 0) && h.HideDelay() == 111 && h.Mode("a") == PanelMode::Pinned && h.Mode("b") == PanelMode::Pinned && h.DefaultMode() == PanelMode::Pinned; };
  d8test::Check(refuses("panel.a=autohide\npanel.c=autohide\n"), "an unknown panel c refuses the whole text, even though a was fine");
  d8test::Check(refuses("panel.a=autohide\npanel.b=sideways\n") && refuses("panel.a=Pinned\n") && refuses("panel.a=\n"), "a mode word that is not pinned or autohide refuses it");
  d8test::Check(refuses("panel.hide_delay_ms=5001\npanel.a=autohide\n") && refuses("panel.hide_delay_ms=-1\n") && refuses("panel.hide_delay_ms=\n") && refuses("panel.hide_delay_ms=1x\n"), "a delay that is out of range or not a number refuses it");
  d8test::Check(refuses("panel.a=autohide\npanel.a=pinned\n") && refuses("panel.default=up\n") && refuses("a=autohide\n") && refuses("panel.a\n") && refuses("panel.=pinned\n"), "a repeated panel, a bad default, a line without the panel. prefix or without =, or an empty id refuses it");
  d8test::Check(h.ApplyText("", 0) && h.ApplyText("\n\n", 0), "empty text and blank lines are fine");
  d8test::Check(h.ApplyText("panel.a=autohide\n\npanel.b=autohide\n\n", 0) && h.Mode("a") == PanelMode::AutoHide && h.Mode("b") == PanelMode::AutoHide, "blank lines between settings lines do not stop the reading: both panels after them are set");
}
