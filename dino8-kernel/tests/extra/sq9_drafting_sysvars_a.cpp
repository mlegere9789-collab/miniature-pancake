// SQ9 drafting squad, group A of system-variable rows (kernel header cad2d_sysvars.h). Every expected value is taken from the row statement
// (defaults, ranges, units) or worked out on paper in the comment above its test; none is read back from the code under test.
// Negative controls (refused values, a variable that must not be saved, a unit code that must not scale) end each test.
#include <cmath>
#include <string>

#include "sq9_drafting_support.h"

namespace {

using namespace sq9;

// D8-AUTOCAD-SYSVAR-0030 (narrowed): new-hatch defaults. HPNAME ANSI31 in an imperial and ANGLE in a metric drawing, HPSCALE 1, HPANG 0
// (these three kept for the session, not written into the drawing); HPCOLOR, HPLAYER, HPTRANSPARENCY default "." (use the current one) and,
// with HPORIGIN (0,0), are written into the drawing; HPASSOC 0 or 1, default 1; HPGAPTOL 0 to 5000 inclusive, default 0 (both kept for the session).
// Paper check of a new hatch: with current layer WALLS, colour 3 and transparency 20, a default "." takes the current value, an explicit value (layer
// HATCH, colour 1, transparency 50) replaces it; scale, angle, origin, association and gap tolerance are copied as set.
D8_EXTRA_TEST(Sq9DraftingHatchDefaults) {
  ExpectRegistryBasics();
  ExpectTextDefault("HPNAME", "ANSI31", "ANGLE");
  ExpectDefault("HPSCALE", 1, 1);
  ExpectDefault("HPANG", 0, 0);
  ExpectTextDefault("HPCOLOR", ".", ".");
  ExpectTextDefault("HPLAYER", ".", ".");
  ExpectTextDefault("HPTRANSPARENCY", ".", ".");
  ExpectDefault("HPASSOC", 1, 1);
  ExpectDefault("HPGAPTOL", 0, 0);
  {
    sv::Store s(false);
    double x = 9, y = 9;
    d8test::Check(s.GetPoint("HPORIGIN", x, y) && x == 0 && y == 0, "HPORIGIN: default (0,0)");
    d8test::Check(s.SetText("HPORIGIN", "12.5, -3") == sv::Res::Ok && s.GetPoint("HPORIGIN", x, y) && x == 12.5 && y == -3, "HPORIGIN: '12.5, -3' stored as the point");
    d8test::Check(s.SetText("HPORIGIN", "7") == sv::Res::BadType && s.SetText("HPORIGIN", "a,b") == sv::Res::BadType && s.SetText("HPORIGIN", "1,2,3") == sv::Res::BadType &&
                      s.GetPoint("HPORIGIN", x, y) && x == 12.5 && y == -3,
                  "HPORIGIN: one number, letters or three numbers refused, point kept");
  }
  ExpectRange("HPASSOC", 0, 1, 1);
  ExpectRange("HPGAPTOL", 0, 5000, 0.001);
  ExpectBadType("HPASSOC", "1.5");
  ExpectBadType("HPASSOC", "yes");
  ExpectBadType("HPSCALE", "big");
  ExpectBadType("HPANG", "");
  ExpectBadType("HPGAPTOL", "5,");
  {
    sv::Store s(false);
    d8test::Check(s.SetText("HPGAPTOL", "2.5") == sv::Res::Ok && s.Num("HPGAPTOL") == 2.5, "HPGAPTOL: a real gap tolerance 2.5 is stored");
    d8test::Check(s.SetText("HPANG", "-30.5") == sv::Res::Ok && s.Num("HPANG") == -30.5 && s.SetText("HPSCALE", "0.25") == sv::Res::Ok && s.Num("HPSCALE") == 0.25,
                  "HPANG and HPSCALE take real values");
    d8test::Check(s.SetText("HPNAME", "SOLID") == sv::Res::Ok && s.Str("HPNAME") == "SOLID", "HPNAME: a pattern name is stored");
  }
  // Which variables are written into the drawing.
  d8test::Check(InDrawing("HPCOLOR", "1", "2") == 1 && InDrawing("HPLAYER", "WALLS", "A-DOOR") == 1 && InDrawing("HPTRANSPARENCY", "40", "10") == 1 && InDrawing("HPORIGIN", "5,6", "1,1") == 1,
                "HPCOLOR, HPLAYER, HPTRANSPARENCY and HPORIGIN are written into the drawing");
  d8test::Check(InDrawing("HPNAME", "SOLID", "NET") == 0 && InDrawing("HPSCALE", "3", "7") == 0 && InDrawing("HPANG", "45", "10") == 0 && InDrawing("HPASSOC", "0", "1") == 0 &&
                    InDrawing("HPGAPTOL", "9", "1") == 0,
                "HPNAME, HPSCALE, HPANG, HPASSOC and HPGAPTOL are kept for the session, not written into the drawing");
  {
    sv::Store a(false), b(false);
    a.SetText("HPCOLOR", "1");
    b.SetText("HPCOLOR", "2");
    b.LoadDrawing("");  // a drawing without the line: the default is back
    d8test::Check(b.Str("HPCOLOR") == ".", "a drawing without an HPCOLOR line gives the default '.'");
    b.SetText("HPSCALE", "7");
    b.LoadDrawing(a.SaveDrawing());
    d8test::Check(b.Str("HPCOLOR") == "1" && b.Num("HPSCALE") == 7, "loading a drawing sets HPCOLOR and leaves the session value HPSCALE 7");
  }
  // A new hatch.
  {
    sv::Store s(false);
    const sv::HatchDefaults h = sv::NewHatchDefaults(s, "WALLS", "3", "20");
    d8test::Check(h.pattern == "ANSI31" && h.scale == 1 && h.angle == 0 && h.color == "3" && h.layer == "WALLS" && h.transparency == "20" && h.origin_x == 0 &&
                      h.origin_y == 0 && h.associative && h.gap_tolerance == 0,
                  "new hatch from the defaults: ANSI31, scale 1, angle 0, current colour 3, layer WALLS, transparency 20, origin (0,0), associative, gap 0");
    s.SetText("HPNAME", "ANGLE");
    s.SetText("HPSCALE", "2");
    s.SetText("HPANG", "15");
    s.SetText("HPCOLOR", "1");
    s.SetText("HPLAYER", "HATCH");
    s.SetText("HPTRANSPARENCY", "50");
    s.SetText("HPORIGIN", "4,-5");
    s.SetText("HPASSOC", "0");
    s.SetText("HPGAPTOL", "12");
    const sv::HatchDefaults g = sv::NewHatchDefaults(s, "WALLS", "3", "20");
    d8test::Check(g.pattern == "ANGLE" && g.scale == 2 && g.angle == 15 && g.color == "1" && g.layer == "HATCH" && g.transparency == "50" && g.origin_x == 4 && g.origin_y == -5 &&
                      !g.associative && g.gap_tolerance == 12,
                  "new hatch with every default set: the explicit values win over the current layer, colour and transparency");
    s.SetText("HPLAYER", ".");
    const sv::HatchDefaults k = sv::NewHatchDefaults(s, "DOORS", "7", "0");
    d8test::Check(k.layer == "DOORS" && k.color == "1" && k.transparency == "50", "only the defaults still '.' follow the current layer");
  }
}

// D8-AUTOCAD-SYSVAR-0015 (narrowed): HIGHLIGHT 0 or 1 (default 1) switches the highlight of selected objects; SELECTIONPREVIEW is a bitcode 0 to 3 (default 3):
// bit 1 shows the rollover highlight when no command is active, bit 2 while a command asks for objects; SELECTIONCYCLING 0 off (default), 1 overlap badge,
// 2 badge plus selection list. Paper table (idle, prompt) for SELECTIONPREVIEW 0,1,2,3 = (no,no), (yes,no), (no,yes), (yes,yes); another command never shows it.
D8_EXTRA_TEST(Sq9DraftingSelectionFeedback) {
  ExpectDefault("HIGHLIGHT", 1, 1);
  ExpectDefault("SELECTIONPREVIEW", 3, 3);
  ExpectDefault("SELECTIONCYCLING", 0, 0);
  ExpectRange("HIGHLIGHT", 0, 1, 1);
  ExpectRange("SELECTIONPREVIEW", 0, 3, 1);
  ExpectRange("SELECTIONCYCLING", 0, 2, 1);
  ExpectBadType("HIGHLIGHT", "on");
  ExpectBadType("SELECTIONPREVIEW", "2.5");
  ExpectBadType("SELECTIONCYCLING", "");
  const bool idle[4] = {false, true, false, true}, prompt[4] = {false, false, true, true};
  for (int v = 0; v < 4; ++v) {
    sv::Store s(false);
    s.SetNumber("SELECTIONPREVIEW", v);
    const std::string w = "SELECTIONPREVIEW " + std::to_string(v);
    d8test::Check(sv::RolloverHighlightShown(s, sv::SelectionContext::Idle) == idle[v], (w + ": rollover highlight when idle").c_str());
    d8test::Check(sv::RolloverHighlightShown(s, sv::SelectionContext::ObjectSelectionPrompt) == prompt[v], (w + ": rollover highlight at an object-selection prompt").c_str());
    d8test::Check(!sv::RolloverHighlightShown(s, sv::SelectionContext::OtherCommand), (w + ": never during another command").c_str());
  }
  {
    sv::Store s(false);
    d8test::Check(sv::SelectedObjectsHighlighted(s), "HIGHLIGHT 1: selected objects are highlighted");
    s.SetNumber("HIGHLIGHT", 0);
    d8test::Check(!sv::SelectedObjectsHighlighted(s), "HIGHLIGHT 0: selected objects are not highlighted");
  }
  const bool badge[3] = {false, true, true}, list[3] = {false, false, true};
  for (int v = 0; v < 3; ++v) {
    sv::Store s(false);
    s.SetNumber("SELECTIONCYCLING", v);
    const std::string w = "SELECTIONCYCLING " + std::to_string(v);
    d8test::Check(sv::CyclingBadgeShown(s) == badge[v], (w + ": overlap badge").c_str());
    d8test::Check(sv::CyclingListShown(s) == list[v], (w + ": selection list").c_str());
  }
}

// D8-AUTOCAD-SYSVAR-0021 (narrowed): SAVETIME 0 to 600 minutes (0 off, default 10), ISAVEBAK 0/1 (default 1), ISAVEPERCENT 0 to 100 (default 50), SAVEFIDELITY 0/1
// (default 1), SAVEFILE read-only (set only by the program), SAVEFILEPATH the autosave folder; the autosave file is SAVEFILEPATH plus SAVEFILE.
// Paper check of the timer: SAVETIME 10 is due at 10 minutes (not at 9.99), 0 is never due, 600 is due at 600 but not 599.
D8_EXTRA_TEST(Sq9DraftingSaveSettings) {
  ExpectDefault("SAVETIME", 10, 10);
  ExpectDefault("ISAVEBAK", 1, 1);
  ExpectDefault("ISAVEPERCENT", 50, 50);
  ExpectDefault("SAVEFIDELITY", 1, 1);
  ExpectRange("SAVETIME", 0, 600, 1);
  ExpectRange("ISAVEBAK", 0, 1, 1);
  ExpectRange("ISAVEPERCENT", 0, 100, 1);
  ExpectRange("SAVEFIDELITY", 0, 1, 1);
  ExpectBadType("SAVETIME", "10.5");
  ExpectBadType("ISAVEPERCENT", "half");
  {
    sv::Store s(false);
    d8test::Check(s.Str("SAVEFILE").empty() && s.SetText("SAVEFILE", "x.sv") == sv::Res::ReadOnly && s.SetNumber("SAVEFILE", 1) == sv::Res::ReadOnly && s.Str("SAVEFILE").empty(),
                  "SAVEFILE is read-only: both setters refuse and the value stays empty");
    d8test::Check(s.SetInternal("SAVEFILE", "draw_1.sv") == sv::Res::Ok && s.Str("SAVEFILE") == "draw_1.sv", "the program itself can record the autosave file name in SAVEFILE");
    d8test::Check(s.SetText("SAVEFILEPATH", "/var/auto") == sv::Res::Ok && s.Str("SAVEFILEPATH") == "/var/auto", "SAVEFILEPATH holds the autosave folder");
    d8test::Check(sv::AutosavePath(s) == "/var/auto/draw_1.sv", "autosave path: folder + '/' + file name");
    s.SetText("SAVEFILEPATH", "/var/auto/");
    d8test::Check(sv::AutosavePath(s) == "/var/auto/draw_1.sv", "autosave path: a folder that ends in '/' gets no second separator");
    s.SetText("SAVEFILEPATH", "C:\\auto\\");
    d8test::Check(sv::AutosavePath(s) == "C:\\auto\\draw_1.sv", "autosave path: a folder that ends in a backslash gets no separator either");
    s.SetText("SAVEFILEPATH", "");
    d8test::Check(sv::AutosavePath(s) == "draw_1.sv", "autosave path: no folder gives the bare file name");
  }
  {
    sv::Store s(false);
    d8test::Check(!sv::AutosaveDue(s, 9.99) && sv::AutosaveDue(s, 10) && sv::AutosaveDue(s, 25), "SAVETIME 10: not due at 9.99 minutes, due at 10 and at 25");
    d8test::Check(!sv::AutosaveDue(s, 0), "SAVETIME 10: not due right after a save");
    s.SetNumber("SAVETIME", 0);
    d8test::Check(!sv::AutosaveDue(s, 0) && !sv::AutosaveDue(s, 1e9), "SAVETIME 0: autosave off, never due");
    s.SetNumber("SAVETIME", 600);
    d8test::Check(!sv::AutosaveDue(s, 599) && sv::AutosaveDue(s, 600), "SAVETIME 600: not due at 599 minutes, due at 600");
    s.SetNumber("SAVETIME", 1);
    d8test::Check(!sv::AutosaveDue(s, 0.5) && sv::AutosaveDue(s, 1), "SAVETIME 1: due at 1 minute");
  }
}

// D8-AUTOCAD-SYSVAR-0018 (narrowed): MEASUREMENT 0 imperial or 1 metric (default 0, 1 in a metric drawing) selects the imperial or the metric hatch pattern and linetype
// files; INSUNITS is the unit code 0 (unspecified) to 20, initial 1 (inch) in an imperial and 4 (millimetre) in a metric drawing; INSUNITSDEFSOURCE 0 to 20, default 0.
// Paper table of the unit codes in metres (the DXF $INSUNITS list): 1 in 0.0254, 2 ft 0.3048, 3 mile 1609.344, 4 mm 1e-3, 5 cm 1e-2, 6 m 1, 7 km 1e3, 8 microinch 2.54e-8,
// 9 mil 2.54e-5, 10 yard 0.9144, 11 angstrom 1e-10, 12 nm 1e-9, 13 micron 1e-6, 14 dm 0.1, 15 dam 10, 16 hm 100, 17 Gm 1e9, 18 AU 149597870700 (exact),
// 19 light year 299792458 x 31557600 = 9460730472580800, 20 parsec 648000/pi x AU = 3.0856775814913673e16. Inserting content of unit c into a drawing of unit d scales by
// metres(c) / metres(d): mm into a metre drawing 0.001, metre into mm 1000, inch into mm 25.4, foot into inches 12, mile into feet 5280, yard into feet 3; an unspecified
// unit on either side or a code beyond 20 does not scale.
D8_EXTRA_TEST(Sq9DraftingMeasurementAndInsertUnits) {
  ExpectDefault("MEASUREMENT", 0, 1);
  ExpectDefault("INSUNITS", 1, 4);
  ExpectDefault("INSUNITSDEFSOURCE", 0, 0);
  ExpectRange("MEASUREMENT", 0, 1, 1);
  ExpectRange("INSUNITS", 0, 20, 1);
  ExpectRange("INSUNITSDEFSOURCE", 0, 20, 1);
  ExpectBadType("INSUNITS", "mm");
  ExpectBadType("MEASUREMENT", "0.5");
  d8test::Check(InDrawing("MEASUREMENT", "1", "0") == 1 && InDrawing("INSUNITS", "6", "2") == 1, "MEASUREMENT and INSUNITS are written into the drawing");
  d8test::Check(InDrawing("INSUNITSDEFSOURCE", "5", "9") == 0, "INSUNITSDEFSOURCE is a session setting, not written into the drawing");
  {
    sv::Store imp(false), met(true);
    d8test::Check(sv::HatchPatternFile(imp) == "imperial.pat" && sv::LinetypeFile(imp) == "imperial.lin", "MEASUREMENT 0: imperial pattern and linetype files");
    d8test::Check(sv::HatchPatternFile(met) == "metric.pat" && sv::LinetypeFile(met) == "metric.lin", "MEASUREMENT 1: metric pattern and linetype files");
    imp.SetNumber("MEASUREMENT", 1);
    d8test::Check(sv::HatchPatternFile(imp) == "metric.pat" && sv::LinetypeFile(imp) == "metric.lin", "switching an imperial drawing to MEASUREMENT 1 selects the metric files");
    met.SetNumber("MEASUREMENT", 0);
    d8test::Check(sv::HatchPatternFile(met) == "imperial.pat" && sv::LinetypeFile(met) == "imperial.lin" && met.Num("INSUNITS") == 4, "switching a metric drawing to MEASUREMENT 0 selects the imperial files, INSUNITS unchanged");
  }
  const double pi = std::acos(-1.0);
  const double metres[21] = {0, 0.0254, 0.3048, 1609.344, 1e-3, 1e-2, 1, 1e3, 2.54e-8, 2.54e-5, 0.9144, 1e-10, 1e-9, 1e-6, 0.1, 10, 100, 1e9,
                             149597870700.0, 299792458.0 * 31557600.0, 648000.0 / pi * 149597870700.0};
  for (int c = 1; c <= 20; ++c) {
    sv::Store s(true);  // INSUNITS 4: millimetres
    const double want = metres[c] / 1e-3;
    const double got = sv::InsertionScale(s, c);
    d8test::Check(std::fabs(got - want) <= 1e-12 * want, ("insert unit " + std::to_string(c) + " into a millimetre drawing scales by metres/0.001").c_str());
  }
  {
    sv::Store s(false);
    s.SetNumber("INSUNITS", 6);
    d8test::Check(Near(sv::InsertionScale(s, 4), 0.001, 1e-15), "millimetre content into a metre drawing: 0.001");
    s.SetNumber("INSUNITS", 4);
    d8test::Check(Near(sv::InsertionScale(s, 6), 1000, 1e-9) && Near(sv::InsertionScale(s, 1), 25.4, 1e-12), "metre content into millimetres: 1000, inch content: 25.4");
    s.SetNumber("INSUNITS", 1);
    d8test::Check(Near(sv::InsertionScale(s, 2), 12, 1e-12) && Near(sv::InsertionScale(s, 1), 1, 1e-15), "foot into inches: 12; inch into inches: 1");
    s.SetNumber("INSUNITS", 2);
    d8test::Check(Near(sv::InsertionScale(s, 3), 5280, 1e-9) && Near(sv::InsertionScale(s, 10), 3, 1e-12), "mile into feet: 5280; yard into feet: 3");
    d8test::Check(sv::InsertionScale(s, 0) == 1 && sv::InsertionScale(s, 21) == 1 && sv::InsertionScale(s, -1) == 1, "unspecified content, code 21 and code -1 are not scaled");
    s.SetNumber("INSUNITS", 0);
    d8test::Check(sv::InsertionScale(s, 6) == 1 && sv::InsertionScale(s, 1) == 1, "INSUNITS 0 (unspecified): nothing is scaled");
  }
}

// D8-AUTOCAD-SYSVAR-0004 (narrowed): grid on/off GRIDMODE (initial 1), snap on/off SNAPMODE (initial 0), X/Y spacings GRIDUNIT and SNAPUNIT, one set per viewport and
// saved in the drawing; defaults 0.5 in an imperial and 10 in a metric drawing; a grid spacing of 0 on an axis follows the snap spacing on that axis, so 0,0 follows both.
// Paper check: snap spacing (4,6): grid (0,0) shows (4,6); grid (2,0) shows (2,6); grid (0,3) shows (4,3); grid (5,7) shows (5,7).
D8_EXTRA_TEST(Sq9DraftingGridSnapPerViewport) {
  ExpectDefault("GRIDMODE", 1, 1);
  ExpectDefault("SNAPMODE", 0, 0);
  ExpectRange("GRIDMODE", 0, 1, 1);
  ExpectRange("SNAPMODE", 0, 1, 1);
  {
    sv::Store i(false), m(true);
    double x = 0, y = 0;
    d8test::Check(i.GetPoint("GRIDUNIT", x, y) && x == 0.5 && y == 0.5 && i.GetPoint("SNAPUNIT", x, y) && x == 0.5 && y == 0.5, "imperial default grid and snap spacing 0.5 x 0.5");
    d8test::Check(m.GetPoint("GRIDUNIT", x, y) && x == 10 && y == 10 && m.GetPoint("SNAPUNIT", x, y) && x == 10 && y == 10, "metric default grid and snap spacing 10 x 10");
  }
  {
    sv::Store s(false);
    d8test::Check(s.SetText("GRIDUNIT", "-1,2") == sv::Res::OutOfRange && s.SetText("GRIDUNIT", "2,-1") == sv::Res::OutOfRange && s.SetText("GRIDUNIT", "2") == sv::Res::BadType, "GRIDUNIT: a negative spacing on either axis and a single number are refused");
    d8test::Check(s.SetText("SNAPUNIT", "0,5") == sv::Res::OutOfRange && s.SetText("SNAPUNIT", "5,0") == sv::Res::OutOfRange && s.SetText("SNAPUNIT", "-1,5") == sv::Res::OutOfRange &&
                      s.SetText("SNAPUNIT", "5,-1") == sv::Res::OutOfRange,
                  "SNAPUNIT: a zero or negative spacing on either axis is refused");
    double x = 0, y = 0;
    d8test::Check(s.GetPoint("GRIDUNIT", x, y) && x == 0.5 && y == 0.5 && s.GetPoint("SNAPUNIT", x, y) && x == 0.5 && y == 0.5, "refused spacings left the defaults");
    d8test::Check(s.SetText("GRIDUNIT", "0,0") == sv::Res::Ok && s.SetText("SNAPUNIT", "0.001,0.001") == sv::Res::Ok, "a grid spacing of 0,0 and a tiny positive snap spacing are accepted");
  }
  {  // viewports are independent
    sv::Store s(false);
    s.SetCurrentViewport(1);
    s.SetNumber("GRIDMODE", 0);
    s.SetNumber("SNAPMODE", 1);
    s.SetText("GRIDUNIT", "2,3");
    s.SetText("SNAPUNIT", "0.25,0.5");
    s.SetCurrentViewport(2);
    double x = 0, y = 0;
    d8test::Check(s.Num("GRIDMODE") == 1 && s.Num("SNAPMODE") == 0 && s.GetPoint("GRIDUNIT", x, y) && x == 0.5 && y == 0.5, "viewport 2 still has the defaults after viewport 1 was changed");
    s.SetNumber("GRIDMODE", 0);
    s.SetNumber("SNAPMODE", 0);
    s.SetCurrentViewport(1);
    d8test::Check(s.Num("GRIDMODE") == 0 && s.Num("SNAPMODE") == 1 && s.GetPoint("GRIDUNIT", x, y) && x == 2 && y == 3 && s.GetPoint("SNAPUNIT", x, y) && x == 0.25 && y == 0.5,
                  "viewport 1 keeps its own grid off, snap on, spacings 2,3 and 0.25,0.5");
    s.SetCurrentViewport(2);
    d8test::Check(s.Num("GRIDMODE") == 0 && s.Num("SNAPMODE") == 0, "viewport 2 keeps its own values (grid off, snap off)");
    s.SetCurrentViewport(7);
    d8test::Check(s.Num("GRIDMODE") == 1 && s.Num("SNAPMODE") == 0, "an untouched viewport 7 has the defaults");
  }
  {  // the grid follows the snap spacing
    sv::Store s(false);
    s.SetText("SNAPUNIT", "4,6");
    s.SetText("GRIDUNIT", "0,0");
    sv::Spacing g = sv::EffectiveGridSpacing(s);
    d8test::Check(g.x == 4 && g.y == 6, "grid 0,0 follows snap 4,6");
    s.SetText("GRIDUNIT", "2,0");
    g = sv::EffectiveGridSpacing(s);
    d8test::Check(g.x == 2 && g.y == 6, "grid 2,0 shows 2 and the snap spacing 6");
    s.SetText("GRIDUNIT", "0,3");
    g = sv::EffectiveGridSpacing(s);
    d8test::Check(g.x == 4 && g.y == 3, "grid 0,3 shows the snap spacing 4 and 3");
    s.SetText("GRIDUNIT", "5,7");
    g = sv::EffectiveGridSpacing(s);
    d8test::Check(g.x == 5 && g.y == 7, "grid 5,7 does not follow the snap spacing");
    s.SetCurrentViewport(2);
    s.SetText("SNAPUNIT", "1,1");
    s.SetText("GRIDUNIT", "0,0");
    g = sv::EffectiveGridSpacing(s);
    d8test::Check(g.x == 1 && g.y == 1, "viewport 2 follows its own snap spacing 1,1");
    s.SetCurrentViewport(1);
    g = sv::EffectiveGridSpacing(s);
    d8test::Check(g.x == 5 && g.y == 7, "viewport 1 is unaffected");
  }
  {  // saved in the drawing
    sv::Store a(false), b(false);
    a.SetCurrentViewport(1);
    a.SetNumber("GRIDMODE", 0);
    a.SetText("SNAPUNIT", "8,9");
    a.SetCurrentViewport(2);
    a.SetNumber("SNAPMODE", 1);
    a.SetText("GRIDUNIT", "3,4");
    b.SetCurrentViewport(3);
    b.SetNumber("GRIDMODE", 0);  // not in the file: back to the default after loading
    b.LoadDrawing(a.SaveDrawing());
    double x = 0, y = 0;
    b.SetCurrentViewport(1);
    d8test::Check(b.Num("GRIDMODE") == 0 && b.GetPoint("SNAPUNIT", x, y) && x == 8 && y == 9 && b.Num("SNAPMODE") == 0, "viewport 1 settings come back from the drawing");
    b.SetCurrentViewport(2);
    d8test::Check(b.Num("SNAPMODE") == 1 && b.GetPoint("GRIDUNIT", x, y) && x == 3 && y == 4 && b.Num("GRIDMODE") == 1, "viewport 2 settings come back from the drawing");
    b.SetCurrentViewport(3);
    d8test::Check(b.Num("GRIDMODE") == 1, "a viewport that is not in the drawing has the default again");
  }
}

}  // namespace
