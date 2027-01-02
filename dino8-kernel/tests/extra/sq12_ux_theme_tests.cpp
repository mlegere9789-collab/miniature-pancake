// SQ12 ux squad: interface themes (ux_theme.h) for D8-SKETCHUP-REQ-0021, D8-GH-PAIN-0045 and D8-AUTOCAD-PAIN-0014.
//
// Oracle: the WCAG 2 definitions. Relative luminance L = 0.2126 R + 0.7152 G + 0.0722 B on linearised channels and contrast = (L1 + 0.05) / (L2 + 0.05)
// are re-derived in this file (the older 0.03928 break point of WCAG 2.0 rather than the 0.04045 the code uses, so the two cannot share a bug); the
// published worked values (black on white 21:1, #767676 on white 4.54:1, #777777 on white 4.48:1, #FF0000 on white 4.0:1) are the fixed points.
// The presets themselves are judged by those measures (text 4.5:1 for light and dark, 7:1 for high contrast, borders 3:1), never by the colours the
// code holds.
#include <chrono>
#include <cmath>
#include <string>

#include "dino8/kernel/ux_theme.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;

double RefLin(int v) {
  const double c = v / 255.0;
  return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}
double RefLum(Rgb c) { return 0.2126 * RefLin(c.r) + 0.7152 * RefLin(c.g) + 0.0722 * RefLin(c.b); }
double RefContrast(Rgb a, Rgb b) {
  const double x = RefLum(a), y = RefLum(b);
  return x > y ? (x + 0.05) / (y + 0.05) : (y + 0.05) / (x + 0.05);
}
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

const Surface kAll[] = {Surface::Panel, Surface::Dialog, Surface::Viewport, Surface::Canvas, Surface::Menu, Surface::StatusBar};

}  // namespace

// The colour text and the contrast measure.
D8_EXTRA_TEST(Sq12UxThemeContrastMath) {
  const Rgb black{0, 0, 0}, white{255, 255, 255};
  d8test::Check(Near(ContrastRatio(black, white), 21.0, 1e-9) && Near(ContrastRatio(white, black), 21.0, 1e-9), "black on white and white on black are 21:1");
  d8test::Check(Near(ContrastRatio(white, white), 1.0, 1e-12) && Near(ContrastRatio(Rgb{0x12, 0x34, 0x56}, Rgb{0x12, 0x34, 0x56}), 1.0, 1e-12), "equal colours are 1:1");
  d8test::Check(Near(RelativeLuminance(black), 0.0, 1e-12) && Near(RelativeLuminance(white), 1.0, 1e-9), "luminance of black 0 and white 1");
  d8test::Check(Near(RelativeLuminance(Rgb{255, 0, 0}), 0.2126, 1e-9) && Near(RelativeLuminance(Rgb{0, 255, 0}), 0.7152, 1e-9) && Near(RelativeLuminance(Rgb{0, 0, 255}), 0.0722, 1e-9), "the channel weights 0.2126, 0.7152, 0.0722");
  d8test::Check(Near(ContrastRatio(Rgb{0x76, 0x76, 0x76}, white), 4.54, 0.005), "#767676 on white is 4.54:1 (published)");
  d8test::Check(Near(ContrastRatio(Rgb{0x77, 0x77, 0x77}, white), 4.48, 0.005), "#777777 on white is 4.48:1 (published)");
  d8test::Check(Near(ContrastRatio(Rgb{255, 0, 0}, white), 4.0, 0.005), "red on white is 4.0:1 (published)");
  // Against the re-derived reference on a spread of colours (the dark end below the linear break point included).
  bool all = true;
  const Rgb samples[] = {{10, 10, 10}, {0x0A, 0x14, 0x1E}, {200, 30, 90}, {0x2B, 0x2B, 0x2B}, {255, 255, 0}, {0x00, 0x7A, 0xCC}, {1, 2, 3}, {128, 128, 128}};
  for (const Rgb& a : samples) {
    all = all && Near(RelativeLuminance(a), RefLum(a), 1e-5);
    for (const Rgb& b : samples) all = all && Near(ContrastRatio(a, b), RefContrast(a, b), 1e-4);
  }
  d8test::Check(all, "luminance and contrast agree with the re-derived reference on eight colours and all their pairs");

  Rgb c;
  d8test::Check(ParseHexColour("#1a2B3c", c) && c == Rgb{0x1A, 0x2B, 0x3C}, "#1a2B3c reads in mixed case");
  d8test::Check(ParseHexColour("1A2B3C", c) && c == Rgb{0x1A, 0x2B, 0x3C}, "the # is optional");
  d8test::Check(ParseHexColour("  #f0a  ", c) && c == Rgb{0xFF, 0x00, 0xAA}, "#f0a is #FF00AA, blanks around ignored");
  d8test::Check(ParseHexColour("abc", c) && c == Rgb{0xAA, 0xBB, 0xCC}, "abc without # is #AABBCC");
  const Rgb keep{9, 9, 9};
  c = keep;
  const char* bad[] = {"", "#", "#12", "#1234", "#12345", "#1234567", "#12345G", "#GGG", "12 34 56", "0x123456", "#-12345"};
  bool refused = true;
  for (const char* b : bad) refused = refused && !ParseHexColour(b, c) && c == keep;
  d8test::Check(refused, "wrong lengths, non-hex digits and blanks inside are refused and leave the colour alone");
  d8test::Check(FormatHexColour(Rgb{0, 15, 255}) == "#000FFF" && FormatHexColour(Rgb{0xAB, 0xCD, 0xEF}) == "#ABCDEF", "formatting uses upper case and two digits per channel");
  bool rt = true;
  for (int v = 0; v < 256; v += 5) {
    const Rgb x{static_cast<std::uint8_t>(v), static_cast<std::uint8_t>(255 - v), static_cast<std::uint8_t>((v * 7) & 255)};
    Rgb y;
    rt = rt && ParseHexColour(FormatHexColour(x), y) && y == x;
  }
  d8test::Check(rt, "format then parse returns the same colour");
}

// The three presets: judged by contrast, not by the colours held.
D8_EXTRA_TEST(Sq12UxThemePresetsAreLegible) {
  const ThemePreset presets[] = {ThemePreset::Light, ThemePreset::Dark, ThemePreset::HighContrast};
  const double want_text[] = {4.5, 4.5, 7.0};
  for (int p = 0; p < 3; ++p) {
    const Theme t = Theme::FromPreset(presets[p]);
    bool text_ok = true, border_ok = true;
    double worst_text = 100, worst_border = 100;
    for (Surface s : kAll) {
      const SurfaceColours& c = t.Colours(s);
      const double rt = RefContrast(c.text, c.background), rb = RefContrast(c.border, c.background);
      worst_text = std::fmin(worst_text, rt);
      worst_border = std::fmin(worst_border, rb);
      text_ok = text_ok && rt >= want_text[p];
      border_ok = border_ok && rb >= 3.0;
    }
    const std::string name = PresetName(presets[p]);
    d8test::Check(text_ok, (name + ": every surface's text reaches the contrast target on its own background").c_str());
    d8test::Check(border_ok, (name + ": every surface's border reaches 3:1 on its own background").c_str());
    d8test::Check(t.ContrastShortfalls(want_text[p], 3.0).empty(), (name + ": the theme's own check lists no shortfall at the same targets").c_str());
  }
  // The character of each preset: light backgrounds are light, dark backgrounds dark, high contrast is black and white at full contrast.
  const Theme light = Theme::FromPreset(ThemePreset::Light), dark = Theme::FromPreset(ThemePreset::Dark), hc = Theme::FromPreset(ThemePreset::HighContrast);
  bool shades = true, hcfull = true;
  for (Surface s : kAll) {
    shades = shades && RefLum(light.Colours(s).background) > 0.5 && RefLum(dark.Colours(s).background) < 0.05;
    hcfull = hcfull && RefContrast(hc.Colours(s).text, hc.Colours(s).background) >= 20.99 && RefContrast(hc.Colours(s).border, hc.Colours(s).background) >= 7.0;
  }
  d8test::Check(shades, "every light background has luminance above 0.5 and every dark one below 0.05");
  d8test::Check(hcfull, "high contrast: text is black and white at 21:1 and every border is at least 7:1");
  // Negative controls: a pale text on a white surface does fail the target, so the checks above can fail.
  Theme bad = Theme::FromPreset(ThemePreset::Light);
  bad.SetColour(Surface::Viewport, "text", Rgb{0xCC, 0xCC, 0xCC});
  d8test::Check(RefContrast(Rgb{0xCC, 0xCC, 0xCC}, bad.Colours(Surface::Viewport).background) < 4.5 && !bad.ContrastShortfalls(4.5, 3.0).empty(), "pale text on a light viewport fails the 4.5:1 check");
  // Names.
  ThemePreset p;
  d8test::Check(std::string(PresetName(ThemePreset::Light)) == "light" && std::string(PresetName(ThemePreset::Dark)) == "dark" && std::string(PresetName(ThemePreset::HighContrast)) == "high-contrast", "preset names");
  d8test::Check(ParsePreset(" High-Contrast ", p) && p == ThemePreset::HighContrast && ParsePreset("DARK", p) && p == ThemePreset::Dark && ParsePreset("Light", p) && p == ThemePreset::Light, "preset names read in any letter case with blanks around");
  p = ThemePreset::Dark;
  d8test::Check(!ParsePreset("highcontrast", p) && !ParsePreset("", p) && !ParsePreset("system", p) && p == ThemePreset::Dark, "other words are refused and leave the preset alone");
  const char* names[] = {"panel", "dialog", "viewport", "canvas", "menu", "statusbar"};
  bool nm = true;
  for (int i = 0; i < kSurfaceCount; ++i) nm = nm && std::string(SurfaceName(kAll[i])) == names[i];
  d8test::Check(nm && kSurfaceCount == 6, "six surfaces: panel, dialog, viewport, canvas, menu, statusbar");
}

// Switching applies to every surface at once.
D8_EXTRA_TEST(Sq12UxThemeSwitchAppliesToEverySurface) {
  ThemeSwitcher sw;
  // The window starts light: its surfaces are drawn with the light preset's colours.
  const Theme light = Theme::FromPreset(ThemePreset::Light), dark = Theme::FromPreset(ThemePreset::Dark), hc = Theme::FromPreset(ThemePreset::HighContrast);
  bool start = true;
  for (Surface s : kAll) start = start && sw.Drawn(s).background == light.Colours(s).background && sw.Drawn(s).text == light.Colours(s).text;
  d8test::Check(start, "a new window draws every surface in the light preset");
  // Every surface of the three presets differs from the same surface of the other two (so a switch is visible everywhere).
  bool differ = true;
  for (Surface s : kAll) {
    differ = differ && light.Colours(s).background != dark.Colours(s).background && dark.Colours(s).background != hc.Colours(s).background &&
             light.Colours(s).background != hc.Colours(s).background;
  }
  d8test::Check(differ, "on every surface the three presets have three different backgrounds");

  auto changed = sw.Select(ThemePreset::Dark);
  d8test::Check(changed.size() == 6, "light to dark changes all six surfaces in one call");
  bool order = changed.size() == 6;
  for (size_t i = 0; i < changed.size() && order; ++i) order = changed[i] == kAll[i];
  d8test::Check(order, "and lists them in the surface order");
  bool now_dark = true;
  for (Surface s : kAll) now_dark = now_dark && sw.Drawn(s).background == dark.Colours(s).background && sw.Drawn(s).text == dark.Colours(s).text && sw.Drawn(s).border == dark.Colours(s).border;
  d8test::Check(now_dark, "afterwards every surface (panel, dialog, viewport, canvas, menu, status bar) is drawn in the dark preset");
  d8test::Check(RefLum(sw.Drawn(Surface::Viewport).background) < 0.05 && RefLum(sw.Drawn(Surface::Dialog).background) < 0.05 && RefLum(sw.Drawn(Surface::Panel).background) < 0.05, "the panel, dialog and viewport backgrounds are dark");
  d8test::Check(sw.Select(ThemePreset::Dark).empty(), "selecting the preset already in force changes nothing");
  changed = sw.Select(ThemePreset::HighContrast);
  d8test::Check(changed.size() == 6 && sw.Drawn(Surface::Canvas).background == Rgb{0, 0, 0} && sw.Drawn(Surface::Canvas).text == Rgb{255, 255, 255}, "dark to high contrast changes all six; the canvas is white text on black");
  changed = sw.Select(ThemePreset::Light);
  d8test::Check(changed.size() == 6 && sw.Drawn(Surface::Viewport).background == light.Colours(Surface::Viewport).background, "and back to light");

  // Environment: the choice and the system's state give the preset.
  struct Row { ThemeChoice c; bool dark, hc; ThemePreset want; };
  const Row rows[] = {
      {ThemeChoice::Light, false, false, ThemePreset::Light},        {ThemeChoice::Light, true, false, ThemePreset::Light},
      {ThemeChoice::Light, true, true, ThemePreset::Light},          {ThemeChoice::Dark, false, false, ThemePreset::Dark},
      {ThemeChoice::Dark, false, true, ThemePreset::Dark},           {ThemeChoice::FollowSystem, false, false, ThemePreset::Light},
      {ThemeChoice::FollowSystem, true, false, ThemePreset::Dark},   {ThemeChoice::FollowSystem, false, true, ThemePreset::HighContrast},
      {ThemeChoice::FollowSystem, true, true, ThemePreset::HighContrast}};
  bool env = true;
  for (const Row& r : rows) env = env && ChoosePreset(r.c, r.dark, r.hc) == r.want;
  d8test::Check(env, "the preset for a choice and the system state: explicit choices as chosen; following the system gives high contrast before dark before light");
}

// The custom theme editor.
D8_EXTRA_TEST(Sq12UxThemeCustomEditorAndCheck) {
  Theme t = Theme::FromPreset(ThemePreset::Light);
  d8test::Check(t.Name() == "light", "a theme made from a preset carries its name");
  const SurfaceColours before_dialog = t.Colours(Surface::Dialog), before_canvas = t.Colours(Surface::Canvas);
  // Editing one colour changes that colour only.
  d8test::Check(t.SetColour(Surface::Canvas, "background", Rgb{1, 2, 3}), "the canvas background can be set");
  d8test::Check(t.Colours(Surface::Canvas).background == Rgb{1, 2, 3} && t.Colours(Surface::Canvas).text == before_canvas.text && t.Colours(Surface::Canvas).border == before_canvas.border, "only that colour of that surface changed");
  d8test::Check(t.Colours(Surface::Dialog).background == before_dialog.background && t.Colours(Surface::Panel).background == Theme::FromPreset(ThemePreset::Light).Colours(Surface::Panel).background, "other surfaces did not change");
  d8test::Check(t.SetColour(Surface::Menu, "text", Rgb{4, 5, 6}) && t.Colours(Surface::Menu).text == Rgb{4, 5, 6}, "text can be set");
  d8test::Check(t.SetColour(Surface::StatusBar, "border", Rgb{7, 8, 9}) && t.Colours(Surface::StatusBar).border == Rgb{7, 8, 9}, "border can be set");
  const SurfaceColours snap = t.Colours(Surface::Panel);
  d8test::Check(!t.SetColour(Surface::Panel, "foreground", Rgb{9, 9, 9}) && !t.SetColour(Surface::Panel, "Text", Rgb{9, 9, 9}) && !t.SetColour(Surface::Panel, "", Rgb{9, 9, 9}) &&
                    t.Colours(Surface::Panel).background == snap.background && t.Colours(Surface::Panel).text == snap.text && t.Colours(Surface::Panel).border == snap.border,
                "another role name is refused and changes nothing");
  t.SetName("my theme");
  d8test::Check(t.Name() == "my theme", "a theme can be renamed");

  // Saved text: 1 name line + 18 colour lines, in the surface order, parsing back to the same theme.
  const std::string text = t.ToText();
  size_t lines = 0;
  for (char c : text) lines += c == '\n';
  d8test::Check(lines == 19 && text.rfind("theme=my theme\n", 0) == 0, "the saved text is the name line and 18 colour lines");
  d8test::Check(text.find("panel.background=#F5F5F5\n") != std::string::npos && text.find("canvas.background=#010203\n") != std::string::npos && text.find("statusbar.border=#070809\n") != std::string::npos,
                "lines read <surface>.<role>=#RRGGBB");
  Theme back = Theme::FromPreset(ThemePreset::Dark);
  d8test::Check(Theme::FromText(text, back) && back.Name() == "my theme", "the text reads back");
  bool same = true;
  for (Surface s : kAll) same = same && back.Colours(s).background == t.Colours(s).background && back.Colours(s).text == t.Colours(s).text && back.Colours(s).border == t.Colours(s).border;
  d8test::Check(same, "with every one of the 18 colours");
  // Refusals leave the target alone.
  const Theme keep = Theme::FromPreset(ThemePreset::Dark);
  auto refuses = [&keep](const std::string& s) {
    Theme x = keep;
    return !Theme::FromText(s, x) && x.Name() == keep.Name() && x.Colours(Surface::Panel).background == keep.Colours(Surface::Panel).background;
  };
  const size_t nl = text.find('\n', text.find("panel.background"));
  const std::string without_first = text.substr(0, text.find("panel.background=")) + text.substr(nl + 1);
  d8test::Check(refuses(without_first), "a missing colour line is refused");
  d8test::Check(refuses(text + "panel.text=#FFFFFF\n"), "a repeated colour line is refused");
  d8test::Check(refuses(text + "toolbar.text=#FFFFFF\n"), "an unknown surface is refused");
  d8test::Check(refuses(text + "panel.glow=#FFFFFF\n"), "an unknown role is refused");
  std::string badc = text;
  badc.replace(badc.find("#F5F5F5"), 7, "#F5F5G5");
  d8test::Check(refuses(badc), "a colour that is not hex is refused");
  d8test::Check(refuses(text.substr(text.find('\n') + 1)), "a missing name line is refused");
  d8test::Check(refuses(text + "theme=again\n"), "a repeated name line is refused");
  d8test::Check(refuses("theme=\n" + text.substr(text.find('\n') + 1)), "an empty name is refused");
  d8test::Check(refuses(text + "garbage\n"), "a line without = is refused");

  // The contrast check lists exactly the pairs under target, surfaces in order, text before border.
  Theme c = Theme::FromPreset(ThemePreset::Light);
  c.SetColour(Surface::Dialog, "background", Rgb{255, 255, 255});
  c.SetColour(Surface::Dialog, "text", Rgb{0x77, 0x77, 0x77});     // 4.48 on white: just under 4.5
  c.SetColour(Surface::Canvas, "background", Rgb{255, 255, 255});
  c.SetColour(Surface::Canvas, "text", Rgb{0x76, 0x76, 0x76});     // 4.54: passes
  c.SetColour(Surface::Canvas, "border", Rgb{0xD0, 0xD0, 0xD0});   // light grey on white: under 3
  const auto sf = c.ContrastShortfalls(4.5, 3.0);
  d8test::Check(sf.size() == 2, "exactly two pairs fall short: the dialog text and the canvas border");
  d8test::Check(sf.size() == 2 && sf[0].surface == Surface::Dialog && sf[0].role == "text" && Near(sf[0].ratio, 4.48, 0.005) && sf[0].required == 4.5, "the dialog text at 4.48 against 4.5");
  d8test::Check(sf.size() == 2 && sf[1].surface == Surface::Canvas && sf[1].role == "border" && Near(sf[1].ratio, RefContrast(Rgb{0xD0, 0xD0, 0xD0}, Rgb{255, 255, 255}), 1e-4) && sf[1].required == 3.0, "and the canvas border against 3");
  d8test::Check(c.ContrastShortfalls(4.5, 1.0).size() == 1 && c.ContrastShortfalls(4.5, 1.0)[0].role == "text", "a lower border target drops the border");
  d8test::Check(c.ContrastShortfalls(4.4, 3.0).size() == 1 && c.ContrastShortfalls(4.4, 3.0)[0].role == "border", "a lower text target (4.4 < 4.48) drops the text");
  d8test::Check(c.ContrastShortfalls(7.0, 3.0).size() >= 3, "a higher text target reports more pairs");
  // Both text and border of one surface can fail together: text listed first.
  Theme both = Theme::FromPreset(ThemePreset::Dark);
  both.SetColour(Surface::Menu, "text", both.Colours(Surface::Menu).background);
  both.SetColour(Surface::Menu, "border", both.Colours(Surface::Menu).background);
  const auto sb = both.ContrastShortfalls(4.5, 3.0);
  d8test::Check(sb.size() == 2 && sb[0].role == "text" && sb[1].role == "border" && sb[0].surface == Surface::Menu && Near(sb[0].ratio, 1.0, 1e-12), "equal colours fail both, the text first, at ratio 1");

  // The target is "must reach": a pair exactly at the target (ratio 1 for equal colours against a target of 1) passes; a hair above it fails.
  Theme eq = Theme::FromPreset(ThemePreset::Light);
  eq.SetColour(Surface::Dialog, "text", eq.Colours(Surface::Dialog).background);
  eq.SetColour(Surface::Menu, "border", eq.Colours(Surface::Menu).background);
  const auto at = eq.ContrastShortfalls(1.0, 1.0);
  d8test::Check(at.empty(), "a text and a border pair at exactly the target (equal colours, ratio 1.0, target 1.0) are not shortfalls");
  const auto above = eq.ContrastShortfalls(1.0000001, 1.0);
  d8test::Check(above.size() >= 1 && above[0].surface == Surface::Dialog && above[0].role == "text" && above[0].required == 1.0000001, "a target a hair above the ratio lists the dialog text");
  const auto above_b = eq.ContrastShortfalls(1.0, 1.0000001);
  bool menu_border = false;
  for (const auto& x : above_b) menu_border = menu_border || (x.surface == Surface::Menu && x.role == "border");
  d8test::Check(menu_border, "and a border target a hair above lists the menu border");

  // Applying a custom theme to the window changes exactly the surfaces that differ.
  ThemeSwitcher sw;
  Theme edited = Theme::FromPreset(ThemePreset::Light);
  edited.SetColour(Surface::Viewport, "background", Rgb{10, 20, 30});
  edited.SetColour(Surface::Menu, "border", Rgb{40, 50, 60});
  const auto ch = sw.SelectCustom(edited);
  d8test::Check(ch.size() == 2 && ch[0] == Surface::Viewport && ch[1] == Surface::Menu, "a custom theme that edits two colours changes exactly those two surfaces");
  d8test::Check(sw.Drawn(Surface::Viewport).background == Rgb{10, 20, 30} && sw.Drawn(Surface::Menu).border == Rgb{40, 50, 60} && sw.Active().Name() == "light", "and they are drawn with the edit");
  d8test::Check(sw.SelectCustom(edited).empty(), "applying the same custom theme again changes nothing");
}

// The measured clauses of the rows: a switch restyles all surfaces in under 300 ms, a custom theme is made and saved in under 2 minutes.
D8_EXTRA_TEST(Sq12UxThemeSwitchTimeAndCustomThemeTime) {
  ThemeSwitcher sw;
  double slowest_ms = 0.0;
  bool all_surfaces = true;
  const ThemePreset seq[] = {ThemePreset::Dark, ThemePreset::HighContrast, ThemePreset::Light};
  for (int i = 0; i < 300; ++i) {
    const ThemePreset p = seq[i % 3];
    const auto t0 = std::chrono::steady_clock::now();
    const auto changed = sw.Select(p);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    slowest_ms = std::fmax(slowest_ms, ms);
    const Theme want = Theme::FromPreset(p);
    all_surfaces = all_surfaces && changed.size() == 6;
    for (Surface s : kAll) all_surfaces = all_surfaces && sw.Drawn(s).background == want.Colours(s).background && sw.Drawn(s).text == want.Colours(s).text;
  }
  d8test::Check(all_surfaces, "300 switches among the three presets: every one restyles all six surfaces completely (100 percent of panels, dialogs and the rest)");
  d8test::Check(slowest_ms < 300.0, "and the slowest of the 300 switches took under 300 ms");
  // A custom theme: start from a preset, set all 18 colours, save as text and read back, in well under 2 minutes.
  const auto t0 = std::chrono::steady_clock::now();
  Theme t = Theme::FromPreset(ThemePreset::Dark);
  t.SetName("mine");
  int n = 0;
  for (Surface s : kAll) {
    for (const char* role : {"background", "text", "border"}) {
      t.SetColour(s, role, Rgb{static_cast<std::uint8_t>(10 * n), static_cast<std::uint8_t>(255 - 10 * n), static_cast<std::uint8_t>(n)});
      ++n;
    }
  }
  Theme back;
  const bool ok = Theme::FromText(t.ToText(), back);
  const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  d8test::Check(ok && n == 18 && back.Name() == "mine" && back.Colours(Surface::StatusBar).border == Rgb{170, 85, 17} && back.Colours(Surface::Panel).background == Rgb{0, 255, 0}, "a custom theme with all 18 colours set is saved and read back (the last border is (170, 85, 17), the first background (0, 255, 0))");
  d8test::Check(secs < 120.0, "creating and saving it took under 2 minutes");
}
