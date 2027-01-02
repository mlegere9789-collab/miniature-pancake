// SQ9 drafting squad, group C of system-variable rows (kernel header cad2d_sysvars.h): running object snap, fields, text defaults, limits and extents,
// user variables, polyline defaults, drawing names, code-loading rules and the results of the last commands. Expected values come from the row statements
// or from the arithmetic written above each test.
#include <cmath>
#include <string>

#include "sq9_drafting_support.h"

namespace {

using namespace sq9;

// D8-AUTOCAD-SYSVAR-0001 (narrowed): OSMODE is a bit-coded running object snap mode, default 4133, saved in the drawing, 0 to 32767. Bits in the statement's order: 1 endpoint,
// 2 midpoint, 4 center, 8 node, 16 quadrant, 32 intersection, 64 insertion, 128 perpendicular, 256 tangent, 512 nearest, 1024 geometric center, 2048 apparent intersection,
// 4096 extension, 8192 parallel; bit 16384 suppresses all running snaps. Paper: 4133 = 4096 + 32 + 4 + 1 = extension, intersection, center, endpoint; 16383 turns all fourteen on.
D8_EXTRA_TEST(Sq9DraftingRunningObjectSnap) {
  ExpectDefault("OSMODE", 4133, 4133);
  ExpectRange("OSMODE", 0, 32767, 1);
  ExpectBadType("OSMODE", "endpoint");
  d8test::Check(InDrawing("OSMODE", "1", "2") == 1, "OSMODE is written into the drawing");
  const sv::SnapBit bits[14] = {sv::kSnapEndpoint, sv::kSnapMidpoint, sv::kSnapCenter, sv::kSnapNode, sv::kSnapQuadrant, sv::kSnapIntersection, sv::kSnapInsertion,
                                sv::kSnapPerpendicular, sv::kSnapTangent, sv::kSnapNearest, sv::kSnapGeometricCenter, sv::kSnapApparentIntersection, sv::kSnapExtension, sv::kSnapParallel};
  const int values[14] = {1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192};
  for (int i = 0; i < 14; ++i) {
    d8test::Check(bits[i] == values[i], ("snap bit " + std::to_string(i) + " has the value " + std::to_string(values[i])).c_str());
    sv::Store s(false);
    s.SetNumber("OSMODE", values[i]);
    bool only_this = sv::RunningSnapMask(s) == values[i];
    for (int j = 0; j < 14; ++j) only_this = only_this && (sv::RunningSnapOn(s, bits[j]) == (i == j));
    d8test::Check(only_this, ("OSMODE " + std::to_string(values[i]) + " turns on exactly one snap").c_str());
    s.SetNumber("OSMODE", values[i] + 16384);
    bool none = sv::RunningSnapMask(s) == 0;
    for (int j = 0; j < 14; ++j) none = none && !sv::RunningSnapOn(s, bits[j]);
    d8test::Check(none, ("OSMODE " + std::to_string(values[i] + 16384) + ": bit 16384 suppresses every running snap").c_str());
  }
  sv::Store s(false);
  d8test::Check(sv::RunningSnapMask(s) == 4133 && sv::RunningSnapOn(s, sv::kSnapEndpoint) && sv::RunningSnapOn(s, sv::kSnapCenter) && sv::RunningSnapOn(s, sv::kSnapIntersection) &&
                    sv::RunningSnapOn(s, sv::kSnapExtension) && !sv::RunningSnapOn(s, sv::kSnapMidpoint) && !sv::RunningSnapOn(s, sv::kSnapNode) && !sv::RunningSnapOn(s, sv::kSnapParallel),
                "default 4133: endpoint, center, intersection and extension on; midpoint, node and parallel off");
  s.SetNumber("OSMODE", 16383);
  d8test::Check(sv::RunningSnapMask(s) == 16383 && sv::RunningSnapOn(s, sv::kSnapParallel) && sv::RunningSnapOn(s, sv::kSnapEndpoint), "OSMODE 16383: all fourteen on");
  s.SetNumber("OSMODE", 32767);
  d8test::Check(sv::RunningSnapMask(s) == 0, "OSMODE 32767: bit 16384 set, so none is in force");
  s.SetNumber("OSMODE", 16384);
  d8test::Check(sv::RunningSnapMask(s) == 0, "OSMODE 16384 alone: none in force");
  s.SetNumber("OSMODE", 0);
  d8test::Check(sv::RunningSnapMask(s) == 0 && !sv::RunningSnapOn(s, sv::kSnapEndpoint), "OSMODE 0: none on");
}

// D8-AUTOCAD-SYSVAR-0029 (narrowed): FIELDEVAL is a bit code 0 to 31, default 31: 1 update fields on open, 2 on save, 4 on plot, 8 on transmit, 16 on regeneration; FIELDDISPLAY 0 or 1,
// default 1, shows fields with a grey background that is never plotted. Paper: for FIELDEVAL v, the event with value e updates iff (v / e) is odd, for example 5 = open + plot.
D8_EXTRA_TEST(Sq9DraftingFieldUpdateAndDisplay) {
  ExpectDefault("FIELDEVAL", 31, 31);
  ExpectDefault("FIELDDISPLAY", 1, 1);
  ExpectRange("FIELDEVAL", 0, 31, 1);
  ExpectRange("FIELDDISPLAY", 0, 1, 1);
  ExpectBadType("FIELDEVAL", "all");
  ExpectBadType("FIELDDISPLAY", "1.0");
  const sv::FieldEvent ev[5] = {sv::FieldEvent::Open, sv::FieldEvent::Save, sv::FieldEvent::Plot, sv::FieldEvent::ETransmit, sv::FieldEvent::Regeneration};
  const int val[5] = {1, 2, 4, 8, 16};
  for (int v = 0; v <= 31; ++v) {
    sv::Store s(false);
    s.SetNumber("FIELDEVAL", v);
    bool all = true;
    for (int k = 0; k < 5; ++k) all = all && (sv::FieldsUpdateOn(s, ev[k]) == (((v / val[k]) % 2) == 1));
    d8test::Check(all, ("FIELDEVAL " + std::to_string(v) + ": every event follows its bit").c_str());
  }
  sv::Store s(false);
  d8test::Check(sv::FieldsUpdateOn(s, sv::FieldEvent::Open) && sv::FieldsUpdateOn(s, sv::FieldEvent::Save) && sv::FieldsUpdateOn(s, sv::FieldEvent::Plot) &&
                    sv::FieldsUpdateOn(s, sv::FieldEvent::ETransmit) && sv::FieldsUpdateOn(s, sv::FieldEvent::Regeneration),
                "default 31: fields update on open, save, plot, transmit and regeneration");
  d8test::Check(sv::FieldBackgroundDrawn(s, false) && !sv::FieldBackgroundDrawn(s, true), "FIELDDISPLAY 1: grey background on the screen, not when plotting");
  s.SetNumber("FIELDDISPLAY", 0);
  d8test::Check(!sv::FieldBackgroundDrawn(s, false) && !sv::FieldBackgroundDrawn(s, true), "FIELDDISPLAY 0: no background on the screen or in the plot");
}

// D8-AUTOCAD-SYSVAR-0007 (narrowed): TEXTSIZE (default 0.2 imperial, 2.5 metric, positive) is the height of new text unless the style has a fixed height; TEXTSTYLE (default
// Standard); TEXTFILL 0 or 1 (default 1, filled TrueType text when plotting); TEXTQLTY 0 to 100 (default 50); all four are saved in the drawing.
D8_EXTRA_TEST(Sq9DraftingTextDefaults) {
  ExpectDefault("TEXTSIZE", 0.2, 2.5);
  ExpectTextDefault("TEXTSTYLE", "Standard", "Standard");
  ExpectDefault("TEXTFILL", 1, 1);
  ExpectDefault("TEXTQLTY", 50, 50);
  ExpectRange("TEXTFILL", 0, 1, 1);
  ExpectRange("TEXTQLTY", 0, 100, 1);
  ExpectBadType("TEXTSIZE", "tall");
  ExpectBadType("TEXTQLTY", "50%");
  {
    sv::Store s(false);
    d8test::Check(s.SetNumber("TEXTSIZE", 0) == sv::Res::OutOfRange && s.SetNumber("TEXTSIZE", -1) == sv::Res::OutOfRange && s.Num("TEXTSIZE") == 0.2, "TEXTSIZE: zero and negative heights refused");
    d8test::Check(s.SetNumber("TEXTSIZE", 1e-6) == sv::Res::Ok && s.Num("TEXTSIZE") == 1e-6, "TEXTSIZE: a tiny positive height accepted");
  }
  d8test::Check(InDrawing("TEXTSIZE", "5", "1") == 1 && InDrawing("TEXTSTYLE", "Notes", "Standard") == 1 && InDrawing("TEXTFILL", "0", "1") == 1 && InDrawing("TEXTQLTY", "80", "10") == 1,
                "the four text defaults are written into the drawing");
  sv::Store s(false);
  d8test::Check(Near(sv::NewTextHeight(s, 0), 0.2, 1e-12), "a style without a fixed height gives the new text TEXTSIZE 0.2");
  d8test::Check(Near(sv::NewTextHeight(sv::Store(true), 0), 2.5, 1e-12), "metric drawing: 2.5");
  s.SetNumber("TEXTSIZE", 3.5);
  d8test::Check(Near(sv::NewTextHeight(s, 0), 3.5, 1e-12) && Near(sv::NewTextHeight(s, 5), 5, 1e-12) && Near(sv::NewTextHeight(s, 0.25), 0.25, 1e-12),
                "TEXTSIZE 3.5 is used for a free style; a fixed-height style (5, 0.25) ignores it");
  d8test::Check(sv::TrueTypeTextFilled(s), "TEXTFILL 1: TrueType text plots filled");
  s.SetNumber("TEXTFILL", 0);
  d8test::Check(!sv::TrueTypeTextFilled(s), "TEXTFILL 0: TrueType text plots as outlines");
  d8test::Check(s.SetText("TEXTSTYLE", "Notes") == sv::Res::Ok && s.Str("TEXTSTYLE") == "Notes", "TEXTSTYLE takes a style name");
}

// D8-AUTOCAD-SYSVAR-0034 (narrowed): LIMMIN (default 0,0) and LIMMAX (12,9 imperial, 420,297 metric) per space, saved in the drawing; LIMCHECK 0 or 1 (default 0): with 1 an object
// cannot be created outside the limits of the current space (the edges are inside); EXTMIN and EXTMAX are read-only, hold the lower-left and upper-right corner of the drawing
// extents (an empty drawing holds the sentinels 1e20,1e20 and -1e20,-1e20). Paper: points (3,4), (-2,9), (7,-1): lower-left (-2,-1), upper-right (7,9).
D8_EXTRA_TEST(Sq9DraftingLimitsAndExtents) {
  {
    sv::Store i(false), m(true);
    double x = 9, y = 9;
    d8test::Check(i.GetPoint("LIMMIN", x, y) && x == 0 && y == 0 && m.GetPoint("LIMMIN", x, y) && x == 0 && y == 0, "LIMMIN default 0,0 in both systems");
    d8test::Check(i.GetPoint("LIMMAX", x, y) && x == 12 && y == 9, "LIMMAX default 12,9 imperial");
    d8test::Check(m.GetPoint("LIMMAX", x, y) && x == 420 && y == 297, "LIMMAX default 420,297 metric");
    d8test::Check(i.GetPoint("EXTMIN", x, y) && x == 1e20 && y == 1e20 && i.GetPoint("EXTMAX", x, y) && x == -1e20 && y == -1e20, "empty drawing: EXTMIN 1e20,1e20 and EXTMAX -1e20,-1e20");
  }
  ExpectDefault("LIMCHECK", 0, 0);
  ExpectRange("LIMCHECK", 0, 1, 1);
  ExpectBadType("LIMCHECK", "on");
  {
    sv::Store s(false);
    d8test::Check(s.SetText("LIMMIN", "-5,-4") == sv::Res::Ok && s.SetText("LIMMAX", "5,4.5") == sv::Res::Ok, "LIMMIN and LIMMAX take points");
    double x = 0, y = 0;
    d8test::Check(s.GetPoint("LIMMIN", x, y) && x == -5 && y == -4 && s.GetPoint("LIMMAX", x, y) && x == 5 && y == 4.5, "the points are stored");
    d8test::Check(s.SetText("LIMMAX", "7") == sv::Res::BadType && s.SetNumber("LIMMIN", 3) == sv::Res::BadType && s.GetPoint("LIMMAX", x, y) && x == 5, "a single number is not a limit point");
    d8test::Check(s.SetText("EXTMIN", "0,0") == sv::Res::ReadOnly && s.SetPoint("EXTMAX", 1, 1) == sv::Res::ReadOnly && s.GetPoint("EXTMIN", x, y) && x == 1e20, "EXTMIN and EXTMAX are read-only");
  }
  {  // limits per space
    sv::Store s(false);
    s.SetCurrentSpace(0);
    s.SetText("LIMMAX", "100,50");
    s.SetCurrentSpace(1);
    double x = 0, y = 0;
    d8test::Check(s.GetPoint("LIMMAX", x, y) && x == 12 && y == 9, "the paper-space limits are still the default after the model-space limits were changed");
    s.SetText("LIMMIN", "1,2");
    s.SetCurrentSpace(0);
    d8test::Check(s.GetPoint("LIMMAX", x, y) && x == 100 && y == 50 && s.GetPoint("LIMMIN", x, y) && x == 0 && y == 0, "model space keeps its own limits");
    sv::Store t(false);
    t.SetCurrentSpace(1);
    t.SetText("LIMMAX", "30,20");
    t.SetCurrentSpace(0);
    t.SetText("LIMMAX", "60,40");
    sv::Store u(false);
    u.SetCurrentSpace(0);
    u.SetText("LIMMAX", "9,9");  // replaced by the loaded drawing
    d8test::Check(u.LoadDrawing(t.SaveDrawing()) > 0, "the limits are loaded");
    u.SetCurrentSpace(1);
    d8test::Check(u.GetPoint("LIMMAX", x, y) && x == 30 && y == 20, "paper-space limits come back from the drawing");
    u.SetCurrentSpace(0);
    d8test::Check(u.GetPoint("LIMMAX", x, y) && x == 60 && y == 40, "model-space limits come back from the drawing");
  }
  {  // LIMCHECK
    sv::Store s(false);
    d8test::Check(sv::PointWithinLimits(s, 100, 100) && sv::PointWithinLimits(s, -3, -3), "LIMCHECK 0: any point may be used");
    s.SetNumber("LIMCHECK", 1);
    d8test::Check(sv::PointWithinLimits(s, 0, 0) && sv::PointWithinLimits(s, 12, 9) && sv::PointWithinLimits(s, 6, 4.5) && sv::PointWithinLimits(s, 12, 0) && sv::PointWithinLimits(s, 0, 9),
                  "LIMCHECK 1: the corners and the inside of 0,0 to 12,9 are allowed");
    d8test::Check(!sv::PointWithinLimits(s, 12.001, 9) && !sv::PointWithinLimits(s, 12, 9.001) && !sv::PointWithinLimits(s, -0.001, 0) && !sv::PointWithinLimits(s, 0, -0.001) &&
                      !sv::PointWithinLimits(s, 50, 50) && !sv::PointWithinLimits(s, 6, 20) && !sv::PointWithinLimits(s, 20, 4),
                  "LIMCHECK 1: points just beyond any of the four edges are refused");
    s.SetText("LIMMIN", "-5,-5");
    s.SetText("LIMMAX", "5,5");
    d8test::Check(sv::PointWithinLimits(s, -5, -5) && sv::PointWithinLimits(s, 5, 5) && sv::PointWithinLimits(s, 0, 0) && !sv::PointWithinLimits(s, -5.1, 0) && !sv::PointWithinLimits(s, 0, -5.1) &&
                      !sv::PointWithinLimits(s, 5.1, 0) && !sv::PointWithinLimits(s, 0, 5.1),
                  "limits -5,-5 to 5,5: edges inside, 5.1 outside on every side");
    s.SetCurrentSpace(1);
    d8test::Check(sv::PointWithinLimits(s, 12, 9) && !sv::PointWithinLimits(s, 13, 5), "the other space is checked against its own limits (default 0,0 to 12,9)");
  }
  {  // extents
    sv::Store s(false);
    sv::RecordExtents(s, {});
    double x = 0, y = 0;
    d8test::Check(s.GetPoint("EXTMIN", x, y) && x == 1e20 && s.GetPoint("EXTMAX", x, y) && x == -1e20, "no points leave the sentinels");
    sv::RecordExtents(s, {{3, 4}, {-2, 9}, {7, -1}});
    d8test::Check(s.GetPoint("EXTMIN", x, y) && x == -2 && y == -1 && s.GetPoint("EXTMAX", x, y) && x == 7 && y == 9, "extents of (3,4), (-2,9), (7,-1): (-2,-1) and (7,9)");
    sv::RecordExtents(s, {{5, 6}});
    d8test::Check(s.GetPoint("EXTMIN", x, y) && x == 5 && y == 6 && s.GetPoint("EXTMAX", x, y) && x == 5 && y == 6, "one point: both corners are that point");
    sv::RecordExtents(s, {{-8, 2}, {-1, -3}});
    d8test::Check(s.GetPoint("EXTMIN", x, y) && x == -8 && y == -3 && s.GetPoint("EXTMAX", x, y) && x == -1 && y == 2, "negative coordinates: (-8,-3) and (-1,2)");
  }
  d8test::Check(InDrawing("LIMCHECK", "1", "0") == 1 && InDrawing("LIMMIN", "1,2", "0,0") == 1 && InDrawing("LIMMAX", "30,40", "12,9") == 1, "LIMCHECK, LIMMIN and LIMMAX are written into the drawing");
  {
    sv::Store s(false);
    sv::RecordExtents(s, {{1, 1}, {2, 2}});
    d8test::Check(s.SaveDrawing().find("EXTM") == std::string::npos, "EXTMIN and EXTMAX are computed, not stored in the drawing text");
  }
}

// D8-AUTOCAD-SYSVAR-0023 (narrowed): USERS1 to USERS5 are text variables (empty, not saved); USERI1 to USERI5 integers and USERR1 to USERR5 reals (all 0, saved in the drawing);
// each of the fifteen holds its own value; other names (USERS6, USERI0) do not exist.
D8_EXTRA_TEST(Sq9DraftingUserVariables) {
  ExpectRegistryBasics();
  for (int k = 1; k <= 5; ++k) {
    const std::string us = "USERS" + std::to_string(k), ui = "USERI" + std::to_string(k), ur = "USERR" + std::to_string(k);
    sv::Store s(false);
    d8test::Check(s.Str(us).empty() && s.Num(ui) == 0 && s.Num(ur) == 0, (us + ", " + ui + ", " + ur + ": defaults empty, 0, 0").c_str());
    d8test::Check(s.SetText(us, "tag " + std::to_string(k)) == sv::Res::Ok && s.Str(us) == "tag " + std::to_string(k), (us + " stores text").c_str());
    d8test::Check(s.SetText(ui, std::to_string(100 * k)) == sv::Res::Ok && s.Num(ui) == 100 * k, (ui + " stores an integer").c_str());
    d8test::Check(s.SetText(ur, std::to_string(k) + ".25") == sv::Res::Ok && s.Num(ur) == k + 0.25, (ur + " stores a real").c_str());
    d8test::Check(s.SetText(ui, "2.5") == sv::Res::BadType && s.SetText(ui, "x") == sv::Res::BadType && s.Num(ui) == 100 * k, (ui + ": 2.5 and x refused, value kept").c_str());
    d8test::Check(s.SetText(ur, "abc") == sv::Res::BadType && s.SetText(ur, "") == sv::Res::BadType && s.Num(ur) == k + 0.25, (ur + ": abc and an empty value refused, value kept").c_str());
    d8test::Check(s.SetNumber(us, 3) == sv::Res::BadType && s.Str(us) == "tag " + std::to_string(k), (us + ": a number is not text").c_str());
    d8test::Check(s.SetNumber(ui, -7) == sv::Res::Ok && s.Num(ui) == -7 && s.SetNumber(ur, -0.5) == sv::Res::Ok && s.Num(ur) == -0.5, (ui + " and " + ur + " take negative values").c_str());
    d8test::Check(s.SetText(us, "") == sv::Res::Ok && s.Str(us).empty(), (us + " can be cleared").c_str());
  }
  {  // independence of the fifteen
    sv::Store s(false);
    s.SetText("USERI3", "33");
    s.SetText("USERR2", "2.5");
    s.SetText("USERS5", "five");
    bool others_zero = true;
    for (int k = 1; k <= 5; ++k) {
      others_zero = others_zero && (k == 3 || s.Num("USERI" + std::to_string(k)) == 0);
      others_zero = others_zero && (k == 2 || s.Num("USERR" + std::to_string(k)) == 0);
      others_zero = others_zero && (k == 5 || s.Str("USERS" + std::to_string(k)).empty());
    }
    d8test::Check(others_zero && s.Num("USERI3") == 33 && s.Num("USERR2") == 2.5 && s.Str("USERS5") == "five", "setting USERI3, USERR2 and USERS5 changes only those three");
    d8test::Check(s.SetText("USERS6", "x") == sv::Res::Unknown && s.SetText("USERI0", "1") == sv::Res::Unknown && s.SetText("USERR6", "1") == sv::Res::Unknown, "USERS6, USERI0 and USERR6 do not exist");
    d8test::Check(s.SetText("userI1", "9") == sv::Res::Ok && s.Num("USERI1") == 9, "names are not case sensitive");
  }
  for (int k = 1; k <= 5; ++k) {
    d8test::Check(InDrawing(("USERI" + std::to_string(k)).c_str(), "7", "1") == 1 && InDrawing(("USERR" + std::to_string(k)).c_str(), "7.5", "1") == 1,
                  ("USERI" + std::to_string(k) + " and USERR" + std::to_string(k) + " are written into the drawing").c_str());
    d8test::Check(InDrawing(("USERS" + std::to_string(k)).c_str(), "kept", "other") == 0, ("USERS" + std::to_string(k) + " is not written into the drawing").c_str());
  }
}

// D8-AUTOCAD-SYSVAR-0031 (narrowed): PLINEWID (default 0, not negative) and PLINEGEN (0 restarts the linetype at each vertex, 1 runs it on; default 0) and PELLIPSE (0 true ellipse,
// 1 polyline; default 0) are saved in the drawing; PLINETYPE 0, 1 or 2 (default 2) is a session setting. Paper: with PLINEGEN 1 and a pattern 2 long, the phase after 7.5 units is
// 7.5 - 3 x 2 = 1.5; after 4 units it is 0; after 1.9 it is 1.9; with PLINEGEN 0 it is 0.
D8_EXTRA_TEST(Sq9DraftingPolylineDefaults) {
  ExpectDefault("PLINEWID", 0, 0);
  ExpectDefault("PLINEGEN", 0, 0);
  ExpectDefault("PLINETYPE", 2, 2);
  ExpectDefault("PELLIPSE", 0, 0);
  ExpectRange("PLINEWID", 0, kNoLimit, 0.001);
  ExpectRange("PLINEGEN", 0, 1, 1);
  ExpectRange("PLINETYPE", 0, 2, 1);
  ExpectRange("PELLIPSE", 0, 1, 1);
  ExpectBadType("PLINEWID", "wide");
  ExpectBadType("PLINETYPE", "1.5");
  d8test::Check(InDrawing("PLINEWID", "2", "0") == 1 && InDrawing("PLINEGEN", "1", "0") == 1 && InDrawing("PELLIPSE", "1", "0") == 1, "PLINEWID, PLINEGEN and PELLIPSE are written into the drawing");
  d8test::Check(InDrawing("PLINETYPE", "0", "1") == 0, "PLINETYPE is a session setting");
  sv::Store s(false);
  d8test::Check(sv::PolylinePatternPhaseAtVertex(s, 7.5, 2) == 0 && sv::PolylinePatternPhaseAtVertex(s, 4, 2) == 0, "PLINEGEN 0: the pattern restarts at every vertex");
  s.SetNumber("PLINEGEN", 1);
  d8test::Check(Near(sv::PolylinePatternPhaseAtVertex(s, 7.5, 2), 1.5, 1e-12) && Near(sv::PolylinePatternPhaseAtVertex(s, 4, 2), 0, 1e-12) && Near(sv::PolylinePatternPhaseAtVertex(s, 1.9, 2), 1.9, 1e-12) &&
                    Near(sv::PolylinePatternPhaseAtVertex(s, 10, 3), 1, 1e-12),
                "PLINEGEN 1: phases 1.5, 0, 1.9 and 1 (10 mod 3)");
  d8test::Check(sv::PolylinePatternPhaseAtVertex(s, 5, 0) == 0 && sv::PolylinePatternPhaseAtVertex(s, 5, -2) == 0, "PLINEGEN 1 with no pattern length: phase 0");
  d8test::Check(!sv::EllipseCommandMakesPolyline(s), "PELLIPSE 0: the ellipse command makes a true ellipse");
  s.SetNumber("PELLIPSE", 1);
  d8test::Check(sv::EllipseCommandMakesPolyline(s), "PELLIPSE 1: the ellipse command makes a polyline");
}

// D8-AUTOCAD-SYSVAR-0022 (narrowed): DWGNAME (Drawing1.dwg for an unsaved drawing, else the file name), DWGPREFIX (folder path with its closing separator), DWGTITLED (0 or 1) and
// DWGCODEPAGE (always equal to SYSCODEPAGE) are read-only and not stored in the drawing; DWGCHECK 0 or 1, default 1. Paper: C:\proj\plans\a.dwg gives a.dwg and C:\proj\plans\;
// /home/u/b.dwg gives b.dwg and /home/u/; c.dwg gives c.dwg and an empty prefix.
D8_EXTRA_TEST(Sq9DraftingDrawingNameVariables) {
  ExpectDefault("DWGCHECK", 1, 1);
  ExpectRange("DWGCHECK", 0, 1, 1);
  ExpectBadType("DWGCHECK", "warn");
  sv::Store s(false);
  d8test::Check(s.Str("DWGNAME") == "Drawing1.dwg" && s.Str("DWGPREFIX").empty() && s.Num("DWGTITLED") == 0, "an unsaved drawing: Drawing1.dwg, no folder, DWGTITLED 0");
  d8test::Check(s.SetText("DWGNAME", "x.dwg") == sv::Res::ReadOnly && s.SetText("DWGPREFIX", "/x/") == sv::Res::ReadOnly && s.SetNumber("DWGTITLED", 1) == sv::Res::ReadOnly &&
                    s.SetText("DWGCODEPAGE", "ansi_932") == sv::Res::ReadOnly && s.SetText("SYSCODEPAGE", "ansi_932") == sv::Res::ReadOnly && s.Str("DWGNAME") == "Drawing1.dwg" && s.Num("DWGTITLED") == 0,
                "DWGNAME, DWGPREFIX, DWGTITLED, DWGCODEPAGE and SYSCODEPAGE are read-only");
  sv::RecordDrawingPath(s, "C:\\proj\\plans\\a.dwg");
  d8test::Check(s.Str("DWGNAME") == "a.dwg" && s.Str("DWGPREFIX") == "C:\\proj\\plans\\" && s.Num("DWGTITLED") == 1, "a named drawing C:\\proj\\plans\\a.dwg: a.dwg, C:\\proj\\plans\\, titled");
  sv::RecordDrawingPath(s, "/home/u/b.dwg");
  d8test::Check(s.Str("DWGNAME") == "b.dwg" && s.Str("DWGPREFIX") == "/home/u/" && s.Num("DWGTITLED") == 1, "a named drawing /home/u/b.dwg: b.dwg, /home/u/, titled");
  sv::RecordDrawingPath(s, "c.dwg");
  d8test::Check(s.Str("DWGNAME") == "c.dwg" && s.Str("DWGPREFIX").empty() && s.Num("DWGTITLED") == 1, "a name without a folder: c.dwg, empty prefix, titled");
  sv::RecordNewDrawing(s, 3);
  d8test::Check(s.Str("DWGNAME") == "Drawing3.dwg" && s.Str("DWGPREFIX").empty() && s.Num("DWGTITLED") == 0, "a new drawing number 3: Drawing3.dwg, no folder, untitled again");
  sv::RecordDrawingPath(s, "C:\\x\\y.dwg");
  sv::RecordNewDrawing(s, 4);
  d8test::Check(s.Str("DWGNAME") == "Drawing4.dwg" && s.Str("DWGPREFIX").empty() && s.Num("DWGTITLED") == 0, "a new drawing after a named one has no folder again: Drawing4.dwg, empty prefix, untitled");
  d8test::Check(!s.Str("SYSCODEPAGE").empty() && s.Str("DWGCODEPAGE") == s.Str("SYSCODEPAGE"), "DWGCODEPAGE equals SYSCODEPAGE");
  s.SetInternal("SYSCODEPAGE", "ansi_932");
  d8test::Check(s.Str("SYSCODEPAGE") == "ansi_932" && s.Str("DWGCODEPAGE") == "ansi_932", "after the system code page changes, DWGCODEPAGE shows the same value");
  s.SetInternal("DWGCODEPAGE", "other");
  d8test::Check(s.Str("DWGCODEPAGE") == "ansi_932", "DWGCODEPAGE cannot differ from SYSCODEPAGE");
  const std::string text = s.SaveDrawing();
  d8test::Check(text.find("DWG") == std::string::npos && text.find("SYSCODEPAGE") == std::string::npos, "none of the read-only name variables is written into the drawing text");
}

// D8-AUTOCAD-SYSVAR-0028 (narrowed): SECURELOAD 0 (any location), 1 (warn outside the trusted folders, default) or 2 (only trusted folders) decides about code files (ARX, DLL, LSP, FAS,
// VLX, DVB macros, SCR scripts); files of other kinds always load. TRUSTEDPATHS lists folders separated by ';' (a folder matches the files directly in it; an entry ending in "..." also
// matches the folders below it; case and the kind of slash do not matter). The program start folder and the drawing folder are searched for code only when LEGACYCODESEARCH is 1 (default 0).
D8_EXTRA_TEST(Sq9DraftingSecureLoad) {
  ExpectDefault("SECURELOAD", 1, 1);
  ExpectDefault("LEGACYCODESEARCH", 0, 0);
  ExpectRange("SECURELOAD", 0, 2, 1);
  ExpectRange("LEGACYCODESEARCH", 0, 1, 1);
  ExpectBadType("SECURELOAD", "strict");
  ExpectTextDefault("TRUSTEDPATHS", "", "");
  using D = sv::LoadDecision;
  sv::Store s(false);
  s.SetText("TRUSTEDPATHS", "C:\\Tools\\Lisp; /opt/cad/plugins ;D:/shared/macros...");
  const char* code[] = {"a.arx", "a.dll", "a.lsp", "a.fas", "a.vlx", "a.dvb", "a.scr", "A.LSP"};
  for (const char* c : code) {
    const std::string untrusted = std::string("E:\\downloads\\") + c, trusted = std::string("C:\\Tools\\Lisp\\") + c;
    s.SetNumber("SECURELOAD", 1);
    d8test::Check(sv::DecideCodeLoad(s, untrusted) == D::Warn && sv::DecideCodeLoad(s, trusted) == D::Allow, (std::string("SECURELOAD 1, ") + c + ": warn outside the trusted folders, allow inside").c_str());
    s.SetNumber("SECURELOAD", 2);
    d8test::Check(sv::DecideCodeLoad(s, untrusted) == D::Deny && sv::DecideCodeLoad(s, trusted) == D::Allow, (std::string("SECURELOAD 2, ") + c + ": refuse outside the trusted folders, allow inside").c_str());
    s.SetNumber("SECURELOAD", 0);
    d8test::Check(sv::DecideCodeLoad(s, untrusted) == D::Allow && sv::DecideCodeLoad(s, trusted) == D::Allow, (std::string("SECURELOAD 0, ") + c + ": allowed from anywhere").c_str());
  }
  for (const char* n : {"E:\\downloads\\drawing.dwg", "E:\\downloads\\readme.txt", "E:\\downloads\\pattern.pat", "E:\\downloads\\noext"}) {
    s.SetNumber("SECURELOAD", 2);
    d8test::Check(sv::DecideCodeLoad(s, n) == D::Allow, (std::string("a file that is not code (") + n + ") loads at SECURELOAD 2").c_str());
  }
  s.SetNumber("SECURELOAD", 2);
  d8test::Check(sv::DecideCodeLoad(s, "c:/tools/lisp/x.lsp") == D::Allow && sv::DecideCodeLoad(s, "C:\\TOOLS\\LISP\\x.lsp") == D::Allow, "trusted folder: case and slash style do not matter");
  d8test::Check(sv::DecideCodeLoad(s, "/opt/cad/plugins/p.arx") == D::Allow && sv::DecideCodeLoad(s, "/opt/cad/plugins/sub/p.arx") == D::Deny && sv::DecideCodeLoad(s, "/opt/cad/plugins2/p.arx") == D::Deny &&
                    sv::DecideCodeLoad(s, "/opt/cad/p.arx") == D::Deny,
                "an entry without '...' covers only that folder: not a subfolder, not a folder that merely starts with the same letters, not the parent");
  d8test::Check(sv::DecideCodeLoad(s, "D:\\shared\\macros\\m.lsp") == D::Allow && sv::DecideCodeLoad(s, "D:\\shared\\macros\\a\\b\\m.lsp") == D::Allow && sv::DecideCodeLoad(s, "D:/shared/macros2/m.lsp") == D::Deny &&
                    sv::DecideCodeLoad(s, "D:/shared/m.lsp") == D::Deny && sv::DecideCodeLoad(s, "D:/shared/macrosx/a/m.lsp") == D::Deny,
                "an entry 'D:/shared/macros...' covers the folder and every folder below it, not a sibling with a longer name");
  d8test::Check(sv::DecideCodeLoad(s, "C:\\Tools\\Lisp\\deep\\x.lsp") == D::Deny, "C:\\Tools\\Lisp (no '...') does not cover C:\\Tools\\Lisp\\deep");
  d8test::Check(sv::DecideCodeLoad(s, "x.lsp") == D::Deny, "a bare file name has no trusted folder");
  s.SetText("TRUSTEDPATHS", ";  ;/opt/first;;  ; /opt/second ;");
  d8test::Check(sv::DecideCodeLoad(s, "/opt/first/a.lsp") == D::Allow && sv::DecideCodeLoad(s, "/opt/second/a.lsp") == D::Allow && sv::DecideCodeLoad(s, "/opt/third/a.lsp") == D::Deny && sv::DecideCodeLoad(s, "a.lsp") == D::Deny,
                "empty entries between the semicolons are skipped and do not hide the entries after them");
  s.SetText("TRUSTEDPATHS", "");
  d8test::Check(sv::DecideCodeLoad(s, "C:\\Tools\\Lisp\\x.lsp") == D::Deny && sv::DecideCodeLoad(s, "x.lsp") == D::Deny, "no trusted folders: every code file is refused at SECURELOAD 2");
  s.SetText("TRUSTEDPATHS", "C:\\Tools\\Lisp\\");
  d8test::Check(sv::DecideCodeLoad(s, "C:\\Tools\\Lisp\\x.lsp") == D::Allow, "a trusted folder written with a closing backslash still matches");
  sv::Store t(false);
  d8test::Check(!sv::MaySearchForCode(t, sv::SearchPlace::ProgramStartFolder) && !sv::MaySearchForCode(t, sv::SearchPlace::DrawingFolder) && sv::MaySearchForCode(t, sv::SearchPlace::SupportPath),
                "LEGACYCODESEARCH 0: only the support paths are searched");
  t.SetNumber("LEGACYCODESEARCH", 1);
  d8test::Check(sv::MaySearchForCode(t, sv::SearchPlace::ProgramStartFolder) && sv::MaySearchForCode(t, sv::SearchPlace::DrawingFolder) && sv::MaySearchForCode(t, sv::SearchPlace::SupportPath),
                "LEGACYCODESEARCH 1: the start folder and the drawing folder are searched too");
}

// D8-AUTOCAD-SYSVAR-0033 (narrowed): LASTPOINT (settable, not saved) is the point that "@" refers to ("@" alone is the point, "@x,y" is relative to it, "x,y" is absolute); LASTANGLE is the read-only
// end tangent direction in degrees 0 to 360 of the last line (its direction), arc (end angle + 90 counterclockwise, - 90 clockwise); DISTANCE is set by DIST; AREA by AREA and MEASUREGEOM;
// PERIMETER by AREA, LIST, DBLIST and MEASUREGEOM; all four are read-only and not saved. Paper: LASTPOINT (10,20): "@3,-4" is (13,16); a line (0,0)-(1,1) points at 45, (0,0)-(-1,0) at 180,
// (0,0)-(0,-1) at 270, (0,0)-(1,-1) at 315; an arc ending at 90 counterclockwise ends tangent at 180, ending at 0 clockwise at 270, ending at 350 counterclockwise at 80.
D8_EXTRA_TEST(Sq9DraftingLastResultVariables) {
  {
    sv::Store s(false);
    double x = 9, y = 9;
    d8test::Check(s.GetPoint("LASTPOINT", x, y) && x == 0 && y == 0, "LASTPOINT starts at 0,0");
    d8test::Check(s.SetText("LASTPOINT", "10,20") == sv::Res::Ok && s.GetPoint("LASTPOINT", x, y) && x == 10 && y == 20, "LASTPOINT is settable");
    d8test::Check(s.SetText("LASTPOINT", "10") == sv::Res::BadType && s.GetPoint("LASTPOINT", x, y) && x == 10, "LASTPOINT: one number refused");
    d8test::Check(sv::ResolveCoordinate(s, "@", x, y) && x == 10 && y == 20, "'@' alone is the last point");
    d8test::Check(sv::ResolveCoordinate(s, "@3,-4", x, y) && x == 13 && y == 16, "'@3,-4' is (13,16)");
    d8test::Check(sv::ResolveCoordinate(s, " @ 0.5 , 1 ", x, y) && x == 10.5 && y == 21, "'@ 0.5 , 1' with blanks is (10.5,21)");
    d8test::Check(sv::ResolveCoordinate(s, "3,-4", x, y) && x == 3 && y == -4, "'3,-4' without the prefix is absolute");
    x = 1;
    y = 1;
    d8test::Check(!sv::ResolveCoordinate(s, "@abc", x, y) && !sv::ResolveCoordinate(s, "@1", x, y) && !sv::ResolveCoordinate(s, "", x, y) && !sv::ResolveCoordinate(s, "5", x, y) && x == 1 && y == 1,
                  "'@abc', '@1', an empty entry and '5' are not coordinates, the result is untouched");
    d8test::Check(s.SaveDrawing().find("LASTPOINT") == std::string::npos, "LASTPOINT is not written into the drawing");
  }
  {
    sv::Store s(false);
    d8test::Check(s.Num("LASTANGLE") == 0 && s.SetNumber("LASTANGLE", 5) == sv::Res::ReadOnly && s.Num("LASTANGLE") == 0, "LASTANGLE is read-only");
    struct L { double x0, y0, x1, y1, deg; };
    const L lines[] = {{0, 0, 1, 1, 45}, {0, 0, -1, 0, 180}, {0, 0, 0, -1, 270}, {0, 0, 1, -1, 315}, {0, 0, 1, 0, 0}, {0, 0, 0, 1, 90}, {2, 3, 2, 8, 90}, {5, 5, 4, 6, 135}, {1, 1, 0, 0, 225}};
    for (const L& l : lines) {
      d8test::Check(sv::RecordLineEnd(s, l.x0, l.y0, l.x1, l.y1) && Near(s.Num("LASTANGLE"), l.deg, 1e-9), ("line (" + std::to_string(l.x0) + "," + std::to_string(l.y0) + ")-(" + std::to_string(l.x1) + "," + std::to_string(l.y1) + ") ends at " + std::to_string(l.deg) + " degrees").c_str());
    }
    sv::RecordLineEnd(s, 0, 0, 1, 1);
    d8test::Check(!sv::RecordLineEnd(s, 5, 5, 5, 5) && Near(s.Num("LASTANGLE"), 45, 1e-9), "a zero-length line has no direction and leaves LASTANGLE at 45");
    struct A { double end_deg; bool ccw; double tangent; };
    const A arcs[] = {{90, true, 180}, {0, true, 90}, {90, false, 0}, {0, false, 270}, {350, true, 80}, {180, true, 270}, {45, false, 315}, {270, true, 0}};
    for (const A& a : arcs) {
      sv::RecordArcEnd(s, a.end_deg, a.ccw);
      d8test::Check(Near(s.Num("LASTANGLE"), a.tangent, 1e-9), ("arc ending at " + std::to_string(a.end_deg) + (a.ccw ? " counterclockwise" : " clockwise") + " has end tangent " + std::to_string(a.tangent)).c_str());
    }
  }
  {
    sv::Store s(false);
    const char* names[4] = {"DISTANCE", "AREA", "PERIMETER", "LASTANGLE"};
    d8test::Check(s.Num("DISTANCE") == 0 && s.Num("AREA") == 0 && s.Num("PERIMETER") == 0 && s.Num("LASTANGLE") == 0, "DISTANCE, AREA, PERIMETER and LASTANGLE are 0 until a command sets them");
    for (const char* n : names) d8test::Check(s.SetNumber(n, 1) == sv::Res::ReadOnly && s.SetText(n, "1") == sv::Res::ReadOnly, (std::string(n) + " is read-only").c_str());
    sv::RecordMeasurement(s, sv::MeasureCommand::Dist, 5, 99, 98);
    d8test::Check(s.Num("DISTANCE") == 5 && s.Num("AREA") == 0 && s.Num("PERIMETER") == 0, "DIST sets DISTANCE only");
    sv::RecordMeasurement(s, sv::MeasureCommand::Area, 77, 12, 14);
    d8test::Check(s.Num("DISTANCE") == 5 && s.Num("AREA") == 12 && s.Num("PERIMETER") == 14, "AREA sets AREA and PERIMETER");
    sv::RecordMeasurement(s, sv::MeasureCommand::MeasureGeom, 66, 20, 18);
    d8test::Check(s.Num("DISTANCE") == 5 && s.Num("AREA") == 20 && s.Num("PERIMETER") == 18, "MEASUREGEOM sets AREA and PERIMETER");
    sv::RecordMeasurement(s, sv::MeasureCommand::List, 55, 1000, 33);
    d8test::Check(s.Num("DISTANCE") == 5 && s.Num("AREA") == 20 && s.Num("PERIMETER") == 33, "LIST sets PERIMETER only");
    sv::RecordMeasurement(s, sv::MeasureCommand::DbList, 44, 2000, 44.5);
    d8test::Check(s.Num("DISTANCE") == 5 && s.Num("AREA") == 20 && s.Num("PERIMETER") == 44.5, "DBLIST sets PERIMETER only");
    sv::RecordMeasurement(s, sv::MeasureCommand::Dist, 8.25, 0, 0);
    d8test::Check(s.Num("DISTANCE") == 8.25 && s.Num("AREA") == 20 && s.Num("PERIMETER") == 44.5, "a second DIST replaces DISTANCE and leaves the rest");
    const std::string text = s.SaveDrawing();
    d8test::Check(text.find("DISTANCE") == std::string::npos && text.find("AREA") == std::string::npos && text.find("PERIMETER") == std::string::npos && text.find("LASTANGLE") == std::string::npos,
                  "DISTANCE, AREA, PERIMETER and LASTANGLE are not written into the drawing");
  }
}

}  // namespace
