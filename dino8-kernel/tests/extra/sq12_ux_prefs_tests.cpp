// SQ12 ux squad: file location and display colour preferences (ux_prefs.h).
//   Locations: D8-SKETCHUP-CENSUS-0250 components, -0251 materials, -0252 styles, -0253 textures, -0254 watermark images, -0255 templates (default folder).
//   Colours: D8-REVIT-CENSUS-1131 background, D8-RHINO-CENSUS-0008 thick grid lines, D8-RHINO-CENSUS-0010 locked objects, D8-AUTOCAD-CENSUS-0967 unselected grips,
//   D8-REVIT-CENSUS-1133 translucent selection.
//
// Oracle: folders and file paths are written out literally for each spelling of a path; colour lines are the hex text of the colours; the grid line
// pattern is k mod n; the highlight is round((opacity x selection + (100 - opacity) x object) / 100) per channel, worked out by hand in the comments.
#include <string>
#include <vector>

#include "dino8/kernel/ux_prefs.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;

const LocationKind kKinds[] = {LocationKind::Components, LocationKind::Materials, LocationKind::Styles, LocationKind::Templates, LocationKind::Textures, LocationKind::Watermarks};
const char* const kDirs[] = {"Components", "Materials", "Styles", "Templates", "Textures", "Watermarks"};

void CheckLocation(LocationKind k, const char* key, const char* dir, const char* what) {
  const std::string w = what;
  const std::string name = std::string("location.") + key + "=";
  FileLocations f("/home/u/Dino8");
  d8test::Check(std::string(LocationKindKey(k)) == key, (w + ": the setting's key is " + key).c_str());
  d8test::Check(f.Folder(k) == std::string("/home/u/Dino8/") + dir && !f.IsCustom(k) && f.PathFor(k, "a.dat") == std::string("/home/u/Dino8/") + dir + "/a.dat", (w + ": by default the folder is <data root>/" + dir).c_str());
  d8test::Check(f.ToText().empty(), (w + ": nothing is saved while the folder is the default").c_str());
  // A folder set by the user.
  d8test::Check(f.Set(k, "/data/lib/parts/") && f.Folder(k) == "/data/lib/parts" && f.IsCustom(k), (w + ": a folder set with a closing slash is kept without it").c_str());
  d8test::Check(f.PathFor(k, "door.file") == "/data/lib/parts/door.file", (w + ": files of this kind go to that folder").c_str());
  d8test::Check(f.PathFor(k, "") .empty(), (w + ": an empty file name gives no path").c_str());
  d8test::Check(f.ToText() == name + "/data/lib/parts\n", (w + ": the saved line is " + name + "<folder>").c_str());
  // The other five kinds are untouched.
  bool others = true;
  for (int i = 0; i < kLocationKindCount; ++i) {
    if (kKinds[i] == k) continue;
    others = others && !f.IsCustom(kKinds[i]) && f.Folder(kKinds[i]) == std::string("/home/u/Dino8/") + kDirs[i];
  }
  d8test::Check(others, (w + ": the other five kinds keep their own folders").c_str());
  // Other spellings of a path.
  d8test::Check(f.Set(k, "  /srv///x//  ") && f.Folder(k) == "/srv///x", (w + ": blanks around are removed and every closing slash dropped").c_str());
  d8test::Check(f.Set(k, "/") && f.Folder(k) == "/" && f.PathFor(k, "a.b") == "/a.b", (w + ": the root folder keeps its slash and joins without doubling it").c_str());
  d8test::Check(f.Set(k, "C:\\Users\\me\\Parts\\") && f.Folder(k) == "C:\\Users\\me\\Parts" && f.PathFor(k, "a.b") == "C:\\Users\\me\\Parts\\a.b", (w + ": a drive path keeps its backslashes and joins with one").c_str());
  d8test::Check(f.Set(k, "C:/Users/me") && f.Folder(k) == "C:/Users/me" && f.PathFor(k, "a.b") == "C:/Users/me/a.b", (w + ": a drive path with slashes joins with a slash").c_str());
  d8test::Check(f.Set(k, "C:\\") && f.Folder(k) == "C:\\" && f.PathFor(k, "a.b") == "C:\\a.b", (w + ": the drive root keeps its backslash").c_str());
  d8test::Check(f.Set(k, "\\\\server\\share\\x\\") && f.Folder(k) == "\\\\server\\share\\x" && f.PathFor(k, "a.b") == "\\\\server\\share\\x\\a.b", (w + ": a network path is absolute").c_str());
  // Refusals leave the folder as it was.
  d8test::Check(f.Set(k, "/keep"), "set /keep");
  bool refused = true;
  for (const char* bad : {"", "   ", "relative/dir", "./x", "../x", "~/x", "C:", "C:x", "\\", "\\\\", "1:/x", "dir\\x"}) refused = refused && !f.Set(k, bad) && f.Folder(k) == "/keep";
  d8test::Check(refused, (w + ": a relative path, a bare drive, blanks only or an empty path is refused and the folder stays").c_str());
  // Reset and the text round trip.
  f.Set(k, "/data/lib/parts");
  FileLocations back("/home/u/Dino8");
  d8test::Check(FileLocations::FromText(f.ToText(), "/home/u/Dino8", back) && back.Folder(k) == "/data/lib/parts" && back.IsCustom(k), (w + ": the saved text reads back").c_str());
  FileLocations other("/other/root");
  d8test::Check(FileLocations::FromText(f.ToText(), "/other/root", other) && other.Folder(k) == "/data/lib/parts", (w + ": into an installation with another data root").c_str());
  f.Reset(k);
  d8test::Check(!f.IsCustom(k) && f.Folder(k) == std::string("/home/u/Dino8/") + dir && f.ToText().empty(), (w + ": reset returns to the default folder").c_str());
}

}  // namespace

D8_EXTRA_TEST(Sq12UxLocationComponents) { CheckLocation(LocationKind::Components, "components", "Components", "components"); }
D8_EXTRA_TEST(Sq12UxLocationMaterials) { CheckLocation(LocationKind::Materials, "materials", "Materials", "materials"); }
D8_EXTRA_TEST(Sq12UxLocationStyles) { CheckLocation(LocationKind::Styles, "styles", "Styles", "styles"); }
D8_EXTRA_TEST(Sq12UxLocationTextures) { CheckLocation(LocationKind::Textures, "textures", "Textures", "textures"); }
D8_EXTRA_TEST(Sq12UxLocationWatermarks) { CheckLocation(LocationKind::Watermarks, "watermarks", "Watermarks", "watermark images"); }
D8_EXTRA_TEST(Sq12UxLocationTemplates) { CheckLocation(LocationKind::Templates, "templates", "Templates", "templates"); }

D8_EXTRA_TEST(Sq12UxLocationTextAllKinds) {
  FileLocations f("/r");
  f.Set(LocationKind::Watermarks, "/w");
  f.Set(LocationKind::Components, "/c");
  f.Set(LocationKind::Textures, "D:\\t");
  d8test::Check(f.ToText() == "location.components=/c\nlocation.textures=D:\\t\nlocation.watermarks=/w\n", "the saved lines come in the kind order and only for the folders that were set");
  FileLocations g("/r");
  d8test::Check(FileLocations::FromText(f.ToText() + "\n\n", "/r", g) && g.Folder(LocationKind::Components) == "/c" && g.Folder(LocationKind::Textures) == "D:\\t" && g.Folder(LocationKind::Watermarks) == "/w" &&
                    g.Folder(LocationKind::Styles) == "/r/Styles" && !g.IsCustom(LocationKind::Materials) && !g.IsCustom(LocationKind::Templates),
                "three folders read back, the other three are default, blank lines are fine");
  FileLocations keep("/r");
  keep.Set(LocationKind::Styles, "/keep");
  auto refuses = [&keep](const std::string& t) {
    FileLocations x = keep;
    return !FileLocations::FromText(t, "/r", x) && x.Folder(LocationKind::Styles) == "/keep";
  };
  d8test::Check(refuses("location.fonts=/x\n") && refuses("location.styles=/a\nlocation.styles=/b\n") && refuses("location.styles=rel/x\n") && refuses("location.styles\n") && refuses("styles=/a\n") && refuses("location.=/a\n"),
                "an unknown kind, a repeated kind, a relative path, a line without = or without the location. prefix is refused and the target stays");
  FileLocations empty("/r");
  d8test::Check(FileLocations::FromText("", "/r", empty) && !empty.IsCustom(LocationKind::Components), "empty text is the all-default settings");
}

namespace {

Rgb C(unsigned v) { return Rgb{static_cast<std::uint8_t>(v >> 16), static_cast<std::uint8_t>(v >> 8), static_cast<std::uint8_t>(v)}; }

bool Roundtrips(const DisplayColours& d) {
  DisplayColours back;
  return DisplayColours::FromText(d.ToText(), back) && back.ToText() == d.ToText();
}

}  // namespace

D8_EXTRA_TEST(Sq12UxColourBackground) {
  DisplayColours d;
  const DisplayColours fresh;
  d.SetBackground(C(0x102030));
  d8test::Check(d.Background() == C(0x102030), "the background colour can be set");
  d8test::Check(d.ThickGridLine() == fresh.ThickGridLine() && d.ThinGridLine() == fresh.ThinGridLine() && d.LockedObject() == fresh.LockedObject() && d.SelectionColour() == fresh.SelectionColour() &&
                    d.Grip(GripState::Unselected) == fresh.Grip(GripState::Unselected) && d.Grip(GripState::Hover) == fresh.Grip(GripState::Hover) && d.Grip(GripState::Selected) == fresh.Grip(GripState::Selected),
                "no other colour changed");
  d8test::Check(d.ToText().find("colour.background=#102030\n") != std::string::npos, "the saved text has the line colour.background=#102030");
  DisplayColours back;
  d8test::Check(DisplayColours::FromText(d.ToText(), back) && back.Background() == C(0x102030), "it reads back");
  d.SetBackground(C(0x000000));
  d8test::Check(d.Background() == C(0) && d.ToText().find("colour.background=#000000\n") != std::string::npos, "black is a valid background");
  // The saved text of the whole set, literally (fixed defaults are not a claim about the row, only about the format).
  const std::string t = d.ToText();
  size_t lines = 0;
  for (char c : t) lines += c == '\n';
  d8test::Check(lines == 11, "eleven lines: eight colours, the thick-line interval, the translucency flag and the opacity");
  // Refusals.
  DisplayColours keep;
  keep.SetBackground(C(0x123456));
  auto refuses = [&keep](const std::string& text) {
    DisplayColours x = keep;
    return !DisplayColours::FromText(text, x) && x.Background() == C(0x123456);
  };
  std::string good = DisplayColours().ToText();
  d8test::Check(refuses(""), "empty text is refused (every setting must be present)");
  std::string no_bg = good.substr(good.find('\n') + 1);
  d8test::Check(refuses(no_bg), "a missing background line is refused");
  d8test::Check(refuses(good + "colour.background=#FFFFFF\n"), "a repeated line is refused");
  d8test::Check(refuses(good + "colour.sky=#FFFFFF\n"), "an unknown line is refused");
  std::string bad = good;
  bad.replace(bad.find("colour.background=#") + 19, 6, "12345G");
  d8test::Check(refuses(bad), "a colour that is not hex is refused");
  d8test::Check(refuses("colour.background\n" + good.substr(good.find('\n') + 1)), "a line without = is refused");
  // Every one of the eleven lines is required: leaving out any single one refuses the whole text.
  {
    std::vector<std::string> lines;
    size_t at = 0;
    while (at < good.size()) {
      const size_t nl = good.find('\n', at);
      lines.push_back(good.substr(at, nl - at));
      at = nl + 1;
    }
    bool each_required = lines.size() == 11;
    for (size_t skip = 0; skip < lines.size(); ++skip) {
      std::string t;
      for (size_t i = 0; i < lines.size(); ++i) if (i != skip) t += lines[i] + "\n";
      each_required = each_required && refuses(t);
    }
    d8test::Check(each_required, "leaving out any one of the eleven saved lines refuses the text");
    // Numbers must be digits only: a trailing letter, a sign, a blank value or a ten digit number refuses it.
    bool digits = true;
    for (const char* key : {"grid.thick_every=", "selection.translucent=", "selection.opacity="}) {
      for (const char* bad_value : {"5x", "-1", "", "+5", "1.5", "12345678901"}) {
        std::string t;
        for (const std::string& l : lines) t += (l.rfind(key, 0) == 0 ? std::string(key) + bad_value : l) + "\n";
        digits = digits && refuses(t);
      }
    }
    d8test::Check(digits, "a thick interval, flag or opacity that is not plain digits (5x, -1, empty, +5, 1.5, 12345678901) refuses the text");
    // Blank lines anywhere are fine: every setting after one is still read.
    std::string spaced;
    for (const std::string& l : lines) spaced += l + "\n\n";
    DisplayColours withblank;
    d8test::Check(DisplayColours::FromText(spaced, withblank) && withblank.ToText() == good, "blank lines between the saved lines are skipped and all eleven settings are read");
  }
  // By default the drawing area is lighter than the thin grid lines, and the thin lines lighter than the thick ones (a light drawing area with heavier dark lines).
  {
    const DisplayColours dflt;
    auto sum = [](Rgb c) { return static_cast<int>(c.r) + c.g + c.b; };
    d8test::Check(sum(dflt.Background()) > sum(dflt.ThinGridLine()) && sum(dflt.ThinGridLine()) > sum(dflt.ThickGridLine()), "by default the background is lighter than the thin grid lines and the thin lines are lighter than the thick ones");
    d8test::Check(dflt.LockedObject() != dflt.Background() && dflt.SelectionColour() != dflt.Background() && dflt.LockedObject() != dflt.SelectionColour(), "and the locked and selection colours differ from the background and from each other");
  }
}

D8_EXTRA_TEST(Sq12UxColourThickGridLines) {
  DisplayColours d;
  d.SetThickGridLine(C(0xAA0000));
  d.SetThinGridLine(C(0x00AA00));
  d8test::Check(d.ThickEvery() == 5 && d.ThickGridLine() == C(0xAA0000) && d.ThinGridLine() == C(0x00AA00), "default every fifth line is thick; the two colours are as set");
  // Every 5th: lines 0, 5, 10, 15 are thick; the others thin.
  bool p5 = true;
  for (int k = 0; k <= 20; ++k) p5 = p5 && d.GridLineColour(k) == (k % 5 == 0 ? C(0xAA0000) : C(0x00AA00));
  d8test::Check(p5, "lines 0 to 20: 0, 5, 10, 15 and 20 are thick, all others thin");
  d8test::Check(d.SetThickEvery(3) && d.ThickEvery() == 3, "every third line can be chosen");
  bool p3 = true;
  for (int k = 0; k <= 12; ++k) p3 = p3 && d.GridLineColour(k) == (k % 3 == 0 ? C(0xAA0000) : C(0x00AA00));
  d8test::Check(p3, "with every third: 0, 3, 6, 9, 12 thick");
  d8test::Check(d.SetThickEvery(1) && d.GridLineColour(0) == C(0xAA0000) && d.GridLineColour(1) == C(0xAA0000) && d.GridLineColour(7) == C(0xAA0000), "every first line: all lines are thick");
  d8test::Check(d.SetThickEvery(100) && d.GridLineColour(100) == C(0xAA0000) && d.GridLineColour(99) == C(0x00AA00) && d.GridLineColour(0) == C(0xAA0000), "every 100th is the largest interval");
  d.SetThickEvery(4);
  d8test::Check(!d.SetThickEvery(0) && !d.SetThickEvery(101) && !d.SetThickEvery(-5) && d.ThickEvery() == 4, "an interval of 0, 101 or below zero is refused and the interval stays");
  // Changing the thick colour changes only thick lines, changing the thin colour only thin lines.
  d.SetThickGridLine(C(0x0000FF));
  d8test::Check(d.GridLineColour(4) == C(0x0000FF) && d.GridLineColour(8) == C(0x0000FF) && d.GridLineColour(5) == C(0x00AA00), "a new thick colour shows on lines 4 and 8 and not on line 5");
  d.SetThinGridLine(C(0x123456));
  d8test::Check(d.GridLineColour(4) == C(0x0000FF) && d.GridLineColour(5) == C(0x123456) && d.GridLineColour(6) == C(0x123456), "a new thin colour shows on 5 and 6 and not on 4");
  const DisplayColours fresh;
  d8test::Check(d.Background() == fresh.Background() && d.LockedObject() == fresh.LockedObject(), "other colours are unchanged");
  d8test::Check(d.ToText().find("colour.grid_thick=#0000FF\n") != std::string::npos && d.ToText().find("colour.grid_thin=#123456\n") != std::string::npos && d.ToText().find("grid.thick_every=4\n") != std::string::npos, "the saved lines hold both colours and the interval");
  DisplayColours back;
  d8test::Check(DisplayColours::FromText(d.ToText(), back) && back.ThickEvery() == 4 && back.ThickGridLine() == C(0x0000FF) && back.GridLineColour(8) == C(0x0000FF) && back.GridLineColour(9) == C(0x123456), "they read back");
  // A saved interval outside 1..100 is refused.
  std::string t = d.ToText();
  t.replace(t.find("grid.thick_every=4"), 18, "grid.thick_every=0");
  DisplayColours keep;
  d8test::Check(!DisplayColours::FromText(t, keep) && keep.ThickEvery() == 5, "a saved interval of 0 is refused and the target keeps 5");
  t = d.ToText();
  t.replace(t.find("grid.thick_every=4"), 18, "grid.thick_every=101");
  d8test::Check(!DisplayColours::FromText(t, keep) && keep.ThickEvery() == 5, "so is 101");
  t = d.ToText();
  t.replace(t.find("grid.thick_every=4"), 18, "grid.thick_every=x");
  d8test::Check(!DisplayColours::FromText(t, keep) && keep.ThickEvery() == 5, "and text that is not a number");
}

D8_EXTRA_TEST(Sq12UxColourLockedObjects) {
  DisplayColours d;
  d.SetLockedObject(C(0x808080));
  d8test::Check(d.LockedObject() == C(0x808080), "the locked colour can be set");
  d8test::Check(d.ObjectColour(C(0xFF0000), true) == C(0x808080) && d.ObjectColour(C(0x00FF00), true) == C(0x808080) && d.ObjectColour(C(0x808080), true) == C(0x808080), "a locked object is drawn in the locked colour whatever its own colour");
  d8test::Check(d.ObjectColour(C(0xFF0000), false) == C(0xFF0000) && d.ObjectColour(C(0x00FF00), false) == C(0x00FF00), "an unlocked object keeps its own colour");
  d.SetLockedObject(C(0x010203));
  d8test::Check(d.ObjectColour(C(0xFF0000), true) == C(0x010203) && d.ObjectColour(C(0xFF0000), false) == C(0xFF0000), "a changed locked colour applies at once and only to locked objects");
  const DisplayColours fresh;
  d8test::Check(d.Background() == fresh.Background() && d.ThickGridLine() == fresh.ThickGridLine() && d.SelectionColour() == fresh.SelectionColour(), "other colours are unchanged");
  d8test::Check(d.ToText().find("colour.locked=#010203\n") != std::string::npos && Roundtrips(d), "the saved line is colour.locked=#010203 and the text round trips");
  DisplayColours back;
  DisplayColours::FromText(d.ToText(), back);
  d8test::Check(back.LockedObject() == C(0x010203) && back.ObjectColour(C(0x777777), true) == C(0x010203), "and behaves the same after reading back");
}

D8_EXTRA_TEST(Sq12UxColourUnselectedGrips) {
  DisplayColours d;
  d.SetGrip(GripState::Unselected, C(0x112233));
  d8test::Check(d.Grip(GripState::Unselected) == C(0x112233), "the unselected grip colour can be set");
  const DisplayColours fresh;
  d8test::Check(d.Grip(GripState::Hover) == fresh.Grip(GripState::Hover) && d.Grip(GripState::Selected) == fresh.Grip(GripState::Selected), "the hover and selected grips are unchanged");
  d8test::Check(fresh.Grip(GripState::Unselected) != fresh.Grip(GripState::Hover) && fresh.Grip(GripState::Hover) != fresh.Grip(GripState::Selected) && fresh.Grip(GripState::Unselected) != fresh.Grip(GripState::Selected), "the three states start with three different colours");
  d.SetGrip(GripState::Hover, C(0x445566));
  d.SetGrip(GripState::Selected, C(0x778899));
  d8test::Check(d.Grip(GripState::Unselected) == C(0x112233) && d.Grip(GripState::Hover) == C(0x445566) && d.Grip(GripState::Selected) == C(0x778899), "each state keeps its own colour");
  d8test::Check(d.ToText().find("colour.grip_unselected=#112233\n") != std::string::npos && d.ToText().find("colour.grip_hover=#445566\n") != std::string::npos && d.ToText().find("colour.grip_selected=#778899\n") != std::string::npos, "three saved lines");
  DisplayColours back;
  d8test::Check(DisplayColours::FromText(d.ToText(), back) && back.Grip(GripState::Unselected) == C(0x112233) && back.Grip(GripState::Hover) == C(0x445566) && back.Grip(GripState::Selected) == C(0x778899), "and they read back to the right states");
  d8test::Check(d.Background() == fresh.Background() && d.LockedObject() == fresh.LockedObject(), "no other colour changed");
}

D8_EXTRA_TEST(Sq12UxColourTranslucentSelection) {
  DisplayColours d;
  d8test::Check(!d.SelectionTranslucent() && d.SelectionOpacity() == 50, "translucency is off by default, at 50 percent when switched on");
  d.SetSelectionColour(C(0xFFFFFF));
  d8test::Check(d.Highlighted(C(0x000000)) == C(0xFFFFFF) && d.Highlighted(C(0x123456)) == C(0xFFFFFF), "with translucency off the selection colour covers the object");
  d.SetSelectionTranslucent(true);
  // 50 percent of white over black: (50 x 255 + 50 x 0) / 100 = 127.5, halves round up: 128.
  d8test::Check(d.Highlighted(C(0x000000)) == C(0x808080), "50 percent white over black is 127.5 per channel, rounded up to 128");
  // 50 percent of black over white: (50 x 0 + 50 x 255) / 100 = 127.5: 128.
  d.SetSelectionColour(C(0x000000));
  d8test::Check(d.Highlighted(C(0xFFFFFF)) == C(0x808080), "50 percent black over white is also 128");
  // Per channel: selection (200, 100, 0) over object (0, 100, 255) at 50: (100, 100, 127.5 -> 128).
  d.SetSelectionColour(C(0xC86400));
  d8test::Check(d.Highlighted(C(0x0064FF)) == C(0x646480), "channels are mixed one by one: (200,100,0) over (0,100,255) gives (100,100,128)");
  // Rounding at the other edge: 49 percent of 1 over 0 is 0.49 and rounds down to 0 (a constant of 51 instead of 50 would give 1).
  d.SetSelectionColour(C(0x010101));
  d.SetSelectionOpacity(49);
  d8test::Check(d.Highlighted(C(0x000000)) == C(0x000000), "49 percent of 1 over 0 is 0.49: rounded down to 0");
  d.SetSelectionColour(C(0xFFFFFF));
  d.SetSelectionOpacity(50);
  d.SetSelectionColour(C(0xC86400));
  // Opacity 0 shows the object, 100 the selection colour.
  d8test::Check(d.SetSelectionOpacity(0) && d.Highlighted(C(0x0064FF)) == C(0x0064FF), "opacity 0 percent leaves the object colour");
  d8test::Check(d.SetSelectionOpacity(100) && d.Highlighted(C(0x0064FF)) == C(0xC86400), "opacity 100 percent is the selection colour");
  // 25 percent: selection 200 over object 100: (25 x 200 + 75 x 100) / 100 = 125 exactly.
  d.SetSelectionColour(C(0xC8C8C8));
  d.SetSelectionOpacity(25);
  d8test::Check(d.Highlighted(C(0x646464)) == C(0x7D7D7D), "25 percent of 200 over 100 is 125");
  // 33 percent: selection 10 over object 1: (33 x 10 + 67 x 1) / 100 = 3.97, rounded to 4 (truncating would give 3).
  d.SetSelectionColour(C(0x0A0A0A));
  d.SetSelectionOpacity(33);
  d8test::Check(d.Highlighted(C(0x010101)) == C(0x040404), "33 percent of 10 over 1 is 3.97, rounded to 4");
  // 20 percent: selection 1 over object 10: (20 x 1 + 80 x 10) / 100 = 8.2 rounds down to 8.
  d.SetSelectionColour(C(0x010101));
  d.SetSelectionOpacity(20);
  d8test::Check(d.Highlighted(C(0x0A0A0A)) == C(0x080808), "20 percent of 1 over 10 is 8.2, rounded to 8");
  d8test::Check(!d.SetSelectionOpacity(-1) && !d.SetSelectionOpacity(101) && d.SelectionOpacity() == 20, "opacity -1 and 101 are refused and 20 stays");
  d.SetSelectionTranslucent(false);
  d8test::Check(d.Highlighted(C(0x0A0A0A)) == C(0x010101), "switching translucency off again gives the opaque selection colour");
  d.SetSelectionTranslucent(true);
  d.SetSelectionOpacity(60);
  d.SetSelectionColour(C(0xABCDEF));
  DisplayColours back;
  d8test::Check(d.ToText().find("selection.translucent=1\n") != std::string::npos && d.ToText().find("selection.opacity=60\n") != std::string::npos && d.ToText().find("colour.selection=#ABCDEF\n") != std::string::npos, "the saved lines hold the flag, the opacity and the colour");
  d8test::Check(DisplayColours::FromText(d.ToText(), back) && back.SelectionTranslucent() && back.SelectionOpacity() == 60 && back.Highlighted(C(0x000000)) == d.Highlighted(C(0x000000)), "they read back and give the same highlight");
  std::string t = d.ToText();
  DisplayColours keep;
  t.replace(t.find("selection.translucent=1"), 22, "selection.translucent=2");
  d8test::Check(!DisplayColours::FromText(t, keep) && !keep.SelectionTranslucent(), "a flag value of 2 is refused");
  t = d.ToText();
  t.replace(t.find("selection.opacity=60"), 20, "selection.opacity=101");
  d8test::Check(!DisplayColours::FromText(t, keep) && keep.SelectionOpacity() == 50, "an opacity of 101 is refused");
}
