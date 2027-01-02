// SQ19 ux squad: the cursor magnet, keyboard entry against running snaps, undo of view changes, the parallel guide, number-row emulation, the autosave interval
// and the view range (ux_sq19.h).
//
// Oracles, none taken from the code under test: every expected value below is worked out by hand in the comment of its case (3-4-5 triangles, quarter turns,
// the signed distance of a point from a line by the cross product, calendar-free arithmetic on minutes and elevations).
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "opennurbs.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/ux_sq19.h"
#include "test_registry.h"

namespace {

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }

using dino8::kernel::NurbsCurve;
using dino8::kernel::Point3d;
using namespace dino8::kernel::ux;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool NearP(const Point3d& p, double x, double y, double z, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }

const double kNaN = std::numeric_limits<double>::quiet_NaN();
const double kInf = std::numeric_limits<double>::infinity();

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-CENSUS-0941: the magnet pulls the drawn cursor onto the snap point.
D8_EXTRA_TEST(Sq19UxMagnetPullsTheCursorOntoTheSnapPoint) {
  SnapScene scene;
  scene.points = {Point3d(0, 0, 0), Point3d(10, 0, 0)};
  SnapSettings settings;
  SnapMagnet magnet;
  Chk(magnet.On(), "the magnet is on by default");

  // Pointer (0.3, 0.4, 0) is 0.5 from the point at the origin (3-4-5 scaled by 0.1): inside the radius 1.
  const Point3d p1(0.3, 0.4, 0.0);
  MagnetResult r = ApplyMagnet(magnet, settings, "line", scene, p1, 1.0);
  Chk(r.hit && r.hit->kind == SnapKind::Point && NearP(r.hit->point, 0, 0, 0), "a point within the radius is found");
  Chk(r.pulled && NearP(r.cursor, 0, 0, 0) && NearP(r.picked, 0, 0, 0), "magnet on: the drawn cursor sits on the snap point and a pick lands there");

  // Magnet off: the cursor stays under the pointer, the snap is still found and the pick still lands on it.
  magnet.SetOn(false);
  r = ApplyMagnet(magnet, settings, "line", scene, p1, 1.0);
  Chk(!r.pulled && NearP(r.cursor, 0.3, 0.4, 0.0), "magnet off: the drawn cursor stays where the pointer is");
  Chk(r.hit && NearP(r.picked, 0, 0, 0), "magnet off: a pick still lands on the snap point");
  magnet.SetOn(true);

  // Pointer (3, 4, 0) is 5 from the origin and 8.06 from (10, 0, 0): nothing within 1, so the cursor and the pick stay at the pointer.
  const Point3d p2(3, 4, 0);
  r = ApplyMagnet(magnet, settings, "line", scene, p2, 1.0);
  Chk(!r.hit && !r.pulled && NearP(r.cursor, 3, 4, 0) && NearP(r.picked, 3, 4, 0), "nothing within the radius: no pull, the pick is the pointer");

  // Of two points in range the nearer one: points 0 and 1 on the x axis, pointer 0.7: distances 0.7 and 0.3.
  SnapScene two;
  two.points = {Point3d(0, 0, 0), Point3d(1, 0, 0)};
  r = ApplyMagnet(magnet, settings, "line", two, Point3d(0.7, 0, 0), 1.0);
  Chk(r.pulled && NearP(r.cursor, 1, 0, 0), "the cursor is pulled to the nearer of two snap points (0.3 away, not 0.7)");
  r = ApplyMagnet(magnet, settings, "line", two, Point3d(0.2, 0, 0), 1.0);
  Chk(r.pulled && NearP(r.cursor, 0, 0, 0), "and to the other one when that is nearer (0.2 against 0.8)");

  // Snapping switched off, a snap kind switched off, or a tool that has its own set without the kind: no snap, so no pull.
  SnapSettings off;
  off.SetEnabled(false);
  r = ApplyMagnet(magnet, off, "line", scene, p1, 1.0);
  Chk(!r.hit && !r.pulled && NearP(r.cursor, 0.3, 0.4, 0) && NearP(r.picked, 0.3, 0.4, 0), "all snapping off: no pull and the pick is the pointer");
  SnapSettings nopoint;
  nopoint.SetKind(SnapKind::Point, false);
  r = ApplyMagnet(magnet, nopoint, "line", scene, p1, 1.0);
  Chk(!r.pulled && NearP(r.cursor, 0.3, 0.4, 0), "the point snap switched off: no pull onto a point");
  SnapSettings tool;
  tool.SetToolKinds("line", {SnapKind::End});
  r = ApplyMagnet(magnet, tool, "line", scene, p1, 1.0);
  Chk(!r.pulled, "a tool whose own set holds only End is not pulled onto a point");
  r = ApplyMagnet(magnet, tool, "other", scene, p1, 1.0);
  Chk(r.pulled && NearP(r.cursor, 0, 0, 0), "another tool, with the default set, is");

  // A curve end: a line from (0,0,0) to (4,0,0) and a pointer at (4.2, 0.3, 0): sqrt(0.2^2 + 0.3^2) = sqrt(0.13) = 0.3606 from the end.
  SnapScene curve;
  curve.curves = {NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(4, 0, 0)}, 1)};
  SnapSettings ends;
  ends.SetToolKinds("line", {SnapKind::End});
  r = ApplyMagnet(magnet, ends, "line", curve, Point3d(4.2, 0.3, 0), 0.5);
  Chk(r.pulled && r.hit && r.hit->kind == SnapKind::End && NearP(r.cursor, 4, 0, 0), "a curve end within the radius pulls the cursor onto the end (distance sqrt(0.13) = 0.36 < 0.5)");
  r = ApplyMagnet(magnet, ends, "line", curve, Point3d(4.2, 0.3, 0), 0.3);
  Chk(!r.pulled && NearP(r.cursor, 4.2, 0.3, 0), "the same pointer with radius 0.3 (below 0.36) is not pulled");

  // A snap that needs a base point (tangent): circle of radius 1 about the origin, base point (5, 0, 0): the tangent points are (r^2 / d, +-r sqrt(1 - r^2 / d^2)) =
  // (0.2, +-0.9797958971). A pointer at (0.2, 0.95, 0) is 0.0298 from the upper one.
  SnapScene circle;
  NurbsCurve ring;
  ON_Arc(ON_Plane(Point3d(0, 0, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, 1, 0)), 1.0, 2.0 * 3.14159265358979323846).GetNurbForm(ring.raw());
  circle.curves = {ring};
  SnapSettings tan_only;
  tan_only.SetToolKinds("t", {SnapKind::Tangent});
  r = ApplyMagnet(magnet, tan_only, "t", circle, Point3d(0.2, 0.95, 0), 0.3, Point3d(5, 0, 0));
  Chk(r.pulled && NearP(r.cursor, 0.2, 0.9797958971132712, 0, 1e-6) && r.hit && r.hit->kind == SnapKind::Tangent, "with a base point the tangent snap pulls the cursor onto (0.2, 0.9798)");
  r = ApplyMagnet(magnet, tan_only, "t", circle, Point3d(0.2, 0.95, 0), 0.3);
  Chk(!r.pulled && !r.hit && NearP(r.cursor, 0.2, 0.95, 0), "without a base point there is no tangent snap and no pull");

  // The setting is kept as text.
  Chk(magnet.ToText() == "snap_magnet=1\n", "the setting is written as snap_magnet=1");
  magnet.SetOn(false);
  Chk(magnet.ToText() == "snap_magnet=0\n", "and as snap_magnet=0 when off");
  SnapMagnet back;
  Chk(SnapMagnet::FromText("snap_magnet=0\n", back) && !back.On(), "text with 0 reads back as off");
  Chk(SnapMagnet::FromText("snap_magnet=1", back) && back.On(), "text with 1 (no final line break) reads back as on");
  for (const char* bad : {"", "snap_magnet=2\n", "snap_magnet=\n", "snap_magnet=1\nsnap_magnet=0\n", "magnet=1\n", "snap_magnet=1\nother=1\n", "snap_magnet=on\n"}) {
    SnapMagnet keep;
    keep.SetOn(false);
    Chk(!SnapMagnet::FromText(bad, keep) && !keep.On(), std::string("refused and unchanged: ") + (*bad ? bad : "empty text"));
  }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-CENSUS-0937: typed coordinates against running snaps.
D8_EXTRA_TEST(Sq19UxKeyboardEntryBeatsRunningSnaps) {
  const Point3d pointer(1, 1, 0), snap(5, 6, 0), typed(20, 30, 0);
  const TypedPoint by_user{typed, false}, by_script{typed, true};

  // Keyboard mode: typed coordinates win over a snap, from the user or from a script.
  Chk(NearP(ChooseInputPoint(KeyboardEntryMode::Keyboard, by_user, snap, pointer), 20, 30, 0), "keyboard: typed coordinates beat the snap");
  Chk(NearP(ChooseInputPoint(KeyboardEntryMode::Keyboard, by_script, snap, pointer), 20, 30, 0), "keyboard: coordinates from a script beat the snap too");
  // Snaps mode: the snap wins.
  Chk(NearP(ChooseInputPoint(KeyboardEntryMode::Snaps, by_user, snap, pointer), 5, 6, 0), "snaps: the snap beats typed coordinates");
  Chk(NearP(ChooseInputPoint(KeyboardEntryMode::Snaps, by_script, snap, pointer), 5, 6, 0), "snaps: and beats coordinates from a script");
  // Without a snap the typed point is used in every mode.
  for (KeyboardEntryMode m : {KeyboardEntryMode::Snaps, KeyboardEntryMode::Keyboard, KeyboardEntryMode::KeyboardExceptScripts}) {
    Chk(NearP(ChooseInputPoint(m, by_user, std::nullopt, pointer), 20, 30, 0), std::string("no snap found: the typed point is used (") + KeyboardEntryName(m) + ")");
    Chk(NearP(ChooseInputPoint(m, by_script, std::nullopt, pointer), 20, 30, 0), std::string("no snap found: a script's point is used (") + KeyboardEntryName(m) + ")");
    Chk(NearP(ChooseInputPoint(m, std::nullopt, snap, pointer), 5, 6, 0), std::string("nothing typed: the snap point is used (") + KeyboardEntryName(m) + ")");
    Chk(NearP(ChooseInputPoint(m, std::nullopt, std::nullopt, pointer), 1, 1, 0), std::string("nothing typed and no snap: the pointer is used (") + KeyboardEntryName(m) + ")");
  }

  // The names and the saved text.
  Chk(std::string(KeyboardEntryName(KeyboardEntryMode::Snaps)) == "snaps" && std::string(KeyboardEntryName(KeyboardEntryMode::Keyboard)) == "keyboard", "the modes are called snaps and keyboard");
  Chk(KeyboardEntryToText(KeyboardEntryMode::Keyboard) == "keyboard_entry=keyboard\n", "keyboard is saved as keyboard_entry=keyboard");
  Chk(KeyboardEntryToText(KeyboardEntryMode::Snaps) == "keyboard_entry=snaps\n", "snaps is saved as keyboard_entry=snaps");
  KeyboardEntryMode m = KeyboardEntryMode::Snaps;
  Chk(KeyboardEntryFromText("keyboard_entry=keyboard\n", m) && m == KeyboardEntryMode::Keyboard, "keyboard reads back");
  Chk(KeyboardEntryFromText("keyboard_entry=snaps", m) && m == KeyboardEntryMode::Snaps, "snaps reads back");
  Chk(ParseKeyboardEntry("  KeyBoard ", m) && m == KeyboardEntryMode::Keyboard, "a name is read in any letter case with blanks around it");
  Chk(ParseKeyboardEntry("SNAPS", m) && m == KeyboardEntryMode::Snaps && ParseKeyboardEntry("KEYBOARD", m) && m == KeyboardEntryMode::Keyboard, "SNAPS and KEYBOARD in capitals are read (the letters A and Z of the alphabet included)");
  for (const char* bad : {"", "keyboard_entry=\n", "keyboard_entry=mouse\n", "keyboard_entry=keyboard\nkeyboard_entry=snaps\n", "entry=keyboard\n", "keyboard_entry=keyboard\nx=1\n"}) {
    KeyboardEntryMode keep = KeyboardEntryMode::Snaps;
    Chk(!KeyboardEntryFromText(bad, keep) && keep == KeyboardEntryMode::Snaps, std::string("refused and unchanged: ") + (*bad ? bad : "empty text"));
  }
  KeyboardEntryMode keep = KeyboardEntryMode::Snaps;
  Chk(!ParseKeyboardEntry("key board", keep) && !ParseKeyboardEntry("", keep) && !ParseKeyboardEntry("keyboards", keep) && keep == KeyboardEntryMode::Snaps, "other words are refused and leave the mode alone");
}

// D8-AUTOCAD-CENSUS-0938: keyboard entry except scripts.
D8_EXTRA_TEST(Sq19UxKeyboardEntryExceptScriptsYieldsToSnaps) {
  const Point3d pointer(1, 1, 0), snap(5, 6, 0), typed(20, 30, 0);
  const KeyboardEntryMode m = KeyboardEntryMode::KeyboardExceptScripts;
  Chk(NearP(ChooseInputPoint(m, TypedPoint{typed, false}, snap, pointer), 20, 30, 0), "typed by the user: the typed coordinates win over the snap");
  Chk(NearP(ChooseInputPoint(m, TypedPoint{typed, true}, snap, pointer), 5, 6, 0), "from a script: the snap wins");
  Chk(NearP(ChooseInputPoint(m, TypedPoint{typed, true}, std::nullopt, pointer), 20, 30, 0), "from a script with no snap found: the coordinates are used");
  Chk(NearP(ChooseInputPoint(m, TypedPoint{typed, false}, std::nullopt, pointer), 20, 30, 0), "typed by the user with no snap found: the coordinates are used");
  Chk(NearP(ChooseInputPoint(m, std::nullopt, snap, pointer), 5, 6, 0), "nothing typed: the snap point");
  Chk(NearP(ChooseInputPoint(m, std::nullopt, std::nullopt, pointer), 1, 1, 0), "nothing typed and no snap: the pointer");
  // It differs from both plain modes exactly in the script case.
  Chk(NearP(ChooseInputPoint(KeyboardEntryMode::Keyboard, TypedPoint{typed, true}, snap, pointer), 20, 30, 0), "keyboard mode would use the script's coordinates");
  Chk(NearP(ChooseInputPoint(KeyboardEntryMode::Snaps, TypedPoint{typed, false}, snap, pointer), 5, 6, 0), "snaps mode would use the snap for the user's coordinates");
  // Name and saved text.
  Chk(std::string(KeyboardEntryName(m)) == "keyboard-except-scripts", "the mode is called keyboard-except-scripts");
  Chk(KeyboardEntryToText(m) == "keyboard_entry=keyboard-except-scripts\n", "saved as keyboard_entry=keyboard-except-scripts");
  KeyboardEntryMode back = KeyboardEntryMode::Snaps;
  Chk(KeyboardEntryFromText("keyboard_entry=keyboard-except-scripts\n", back) && back == m, "reads back");
  Chk(ParseKeyboardEntry(" Keyboard-Except-Scripts", back) && back == m, "read in any letter case with blanks around it");
  back = KeyboardEntryMode::Snaps;
  Chk(!ParseKeyboardEntry("keyboard except scripts", back) && !ParseKeyboardEntry("keyboard-except", back) && back == KeyboardEntryMode::Snaps, "near misses of the name are refused");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-AUTOCAD-CENSUS-0940: combining zoom and pan changes in undo.
D8_EXTRA_TEST(Sq19UxCombineZoomAndPanInUndo) {
  ViewUndoLog log;
  Chk(log.Combine(), "combining is on by default");
  // zoom, pan, zoom: one step of three changes, labelled by the newest.
  Chk(!log.Record(ChangeKind::Zoom, "zoom in"), "the first zoom starts a step");
  Chk(log.Record(ChangeKind::Pan, "pan left"), "a pan after a zoom joins it");
  Chk(log.Record(ChangeKind::Zoom, "zoom out"), "and a zoom after that");
  Chk(log.UndoSteps().size() == 1 && log.UndoSteps()[0].count == 3 && log.UndoSteps()[0].label == "zoom out" && log.UndoSteps()[0].kind == ChangeKind::Zoom,
                "one step of 3 changes, labelled with the newest, kind of the first");
  // An edit starts its own step; the view change after it cannot join the edit.
  Chk(!log.Record(ChangeKind::Edit, "move"), "an edit is a step of its own");
  Chk(!log.Record(ChangeKind::Zoom, "zoom"), "a zoom after an edit does not join the edit");
  Chk(log.Record(ChangeKind::Pan, "pan"), "a pan after that zoom joins it");
  Chk(!log.Record(ChangeKind::Edit, "rotate") && !log.Record(ChangeKind::Edit, "scale"), "edits never join each other");
  Chk(log.UndoSteps().size() == 5, "steps: view(3), move, view(2), rotate, scale");
  Chk(log.UndoSteps()[1].label == "move" && log.UndoSteps()[1].kind == ChangeKind::Edit && log.UndoSteps()[2].label == "pan" && log.UndoSteps()[2].kind == ChangeKind::Zoom &&
          log.UndoSteps()[3].label == "rotate" && log.UndoSteps()[4].label == "scale", "the steps carry the labels move, pan (the newest of the joined zoom and pan), rotate and scale");
  Chk(log.UndoSteps()[1].count == 1 && log.UndoSteps()[2].count == 2 && log.UndoSteps()[3].count == 1 && log.UndoSteps()[4].count == 1, "counts 1, 2, 1, 1 after the first step");
  Chk(log.Undo() == 1 && log.Undo() == 1, "undo takes back the last two edits one at a time");
  Chk(log.Undo() == 2, "the next undo takes back the combined zoom and pan (2 changes) in one step");
  Chk(log.Undo() == 1, "then the first edit");
  Chk(log.Undo() == 3, "then the first combined step (3 changes)");
  Chk(log.Undo() == 0 && log.UndoSteps().empty() && log.RedoDepth() == 5, "nothing left to undo: 0, five steps wait in redo");
  Chk(log.Redo() == 3 && log.Redo() == 1 && log.Redo() == 2, "redo gives the steps back whole: 3, 1, 2 changes");
  Chk(log.RedoDepth() == 2, "two steps are still in redo");
  // A new change ends the redo chain.
  Chk(!log.Record(ChangeKind::Edit, "new") && log.RedoDepth() == 0, "recording ends the redo chain");

  // Nothing is merged across an undo or a redo.
  ViewUndoLog b;
  b.Record(ChangeKind::Zoom, "z1");
  b.Record(ChangeKind::Pan, "p1");
  Chk(b.Undo() == 2 && b.UndoSteps().empty(), "undo takes back both");
  Chk(!b.Record(ChangeKind::Zoom, "z2") && b.Record(ChangeKind::Pan, "p2"), "after the undo a zoom starts a step and the pan after it joins");
  ViewUndoLog c;
  c.Record(ChangeKind::Zoom, "z1");
  c.Undo();
  c.Redo();
  Chk(!c.Record(ChangeKind::Zoom, "z2") && c.UndoSteps().size() == 2, "after an undo and a redo a zoom does not join the restored step");
  Chk(c.Record(ChangeKind::Pan, "p"), "but the pan after it does");

  ViewUndoLog d;
  d.Record(ChangeKind::Zoom, "z1");
  d.Record(ChangeKind::Edit, "e");
  Chk(d.Undo() == 1 && d.UndoSteps().size() == 1, "undoing the edit leaves the zoom step");
  Chk(!d.Record(ChangeKind::Zoom, "z2") && d.UndoSteps().size() == 2 && d.UndoSteps()[0].count == 1, "a zoom after that undo starts its own step instead of joining the older zoom");
  ViewUndoLog n;
  Chk(n.Undo() == 0 && n.Redo() == 0, "undo and redo with nothing there return 0");
  n.Record(ChangeKind::Zoom, "z");
  Chk(n.Redo() == 0 && n.Record(ChangeKind::Pan, "p") && n.UndoSteps().size() == 1, "a redo with nothing to redo does not stop the next pan from joining the zoom");
  ViewUndoLog n2;
  n2.Record(ChangeKind::Zoom, "z");
  Chk(n2.Undo() == 1 && n2.Undo() == 0 && !n2.Record(ChangeKind::Pan, "p") && n2.RedoDepth() == 0, "an undo with nothing left to undo returns 0, and a later record ends the redo chain");

  // With combining off every change is a step; the setting is read when the change is made.
  ViewUndoLog off;
  off.SetCombine(false);
  Chk(!off.Combine(), "combining can be switched off");
  Chk(!off.Record(ChangeKind::Zoom, "z") && !off.Record(ChangeKind::Pan, "p") && !off.Record(ChangeKind::Zoom, "z"), "each zoom and pan is its own step");
  Chk(off.UndoSteps().size() == 3 && off.Undo() == 1, "three steps, undone one change at a time");
  ViewUndoLog sw;
  sw.SetCombine(false);
  sw.Record(ChangeKind::Zoom, "z");
  sw.SetCombine(true);
  Chk(sw.Record(ChangeKind::Pan, "p") && sw.UndoSteps().size() == 1 && sw.UndoSteps()[0].count == 2, "switching it on makes the next view change join the step before it");
  ViewUndoLog toggled;
  toggled.Record(ChangeKind::Zoom, "z");
  toggled.SetCombine(false);
  Chk(!toggled.Record(ChangeKind::Pan, "p") && toggled.UndoSteps().size() == 2, "switched off after a zoom: the pan does not join it");

  // The saved text.
  Chk(log.ToText() == "combine_zoom_pan=1\n" && sw.ToText() == "combine_zoom_pan=1\n" && off.ToText() == "combine_zoom_pan=0\n", "on is saved as combine_zoom_pan=1");
  Chk(toggled.ToText() == "combine_zoom_pan=0\n", "off is saved as combine_zoom_pan=0");
  bool v = true;
  Chk(ViewUndoLog::FromText("combine_zoom_pan=0\n", v) && !v && ViewUndoLog::FromText("combine_zoom_pan=1", v) && v, "0 and 1 read back");
  for (const char* bad : {"", "combine_zoom_pan=2\n", "combine_zoom_pan=\n", "combine_zoom_pan=1\ncombine_zoom_pan=1\n", "combine=1\n", "combine_zoom_pan=1\nx\n"}) {
    bool keep = true;
    Chk(!ViewUndoLog::FromText(bad, keep) && keep, std::string("refused and unchanged: ") + (*bad ? bad : "empty text"));
  }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-ARCHICAD-CENSUS-0609: the guide parallel to an edge.
D8_EXTRA_TEST(Sq19UxParallelGuideThroughTheCursor) {
  // Edge (0,0)-(4,0), cursor (1,3): direction (1,0); signed offset = (dx wy - dy wx) / len = (4 * 3 - 0) / 4 = 3 (the left of +x is +y); t = 1/4.
  auto g = ParallelGuide(0, 0, 4, 0, 1, 3);
  Chk(g && Near(g->dir_x, 1) && Near(g->dir_y, 0) && Near(g->offset, 3) && Near(g->distance, 3) && Near(g->t, 0.25) && g->alongside_edge && !g->on_line,
                "horizontal edge, cursor above: direction (1, 0), offset 3, distance 3, t 0.25, alongside, not on the line");
  // The edge written the other way: direction (-1, 0); offset = (-4 * 3 - 0) / 4 = -3 (the cursor is on the right of the travel direction); t = ((1-4)(-4)) / 16 = 0.75.
  g = ParallelGuide(4, 0, 0, 0, 1, 3);
  Chk(g && Near(g->dir_x, -1) && Near(g->dir_y, 0) && Near(g->offset, -3) && Near(g->distance, 3) && Near(g->t, 0.75) && g->alongside_edge,
                "the edge written the other way: direction (-1, 0), offset -3, distance 3, t 0.75");
  // 3-4-5 edge (0,0)-(3,4), cursor (4,3): direction (0.6, 0.8); offset = (3 * 3 - 4 * 4) / 5 = -1.4; t = (4 * 3 + 3 * 4) / 25 = 0.96.
  g = ParallelGuide(0, 0, 3, 4, 4, 3);
  Chk(g && Near(g->dir_x, 0.6) && Near(g->dir_y, 0.8) && Near(g->offset, -1.4) && Near(g->distance, 1.4) && Near(g->t, 0.96) && g->alongside_edge,
                "slanted 3-4-5 edge: direction (0.6, 0.8), offset -1.4, t 0.96");
  // The mirror cursor (-1, 7) is on the left: w = (-1, 7), offset = (3 * 7 - 4 * -1) / 5 = 5; t = (-1 * 3 + 7 * 4) / 25 = 1.
  g = ParallelGuide(0, 0, 3, 4, -1, 7);
  Chk(g && Near(g->offset, 5) && Near(g->distance, 5) && Near(g->t, 1.0) && g->alongside_edge, "cursor (-1, 7): offset +5 and t exactly 1: the end counts as alongside");
  // Vertical edge (2,0)-(2,5), cursor (5,2): direction (0,1); offset = (0 * 2 - 5 * 3) / 5 = -3; t = 2 / 5 = 0.4.
  g = ParallelGuide(2, 0, 2, 5, 5, 2);
  Chk(g && Near(g->dir_x, 0) && Near(g->dir_y, 1) && Near(g->offset, -3) && Near(g->t, 0.4), "vertical edge: direction (0, 1), offset -3, t 0.4");
  // Beyond the ends: edge (0,0)-(4,0), cursor (6,-2): t = 1.5; offset = (4 * -2) / 4 = -2.  Before the start: cursor (-1, 2): t = -0.25.
  g = ParallelGuide(0, 0, 4, 0, 6, -2);
  Chk(g && Near(g->t, 1.5) && Near(g->offset, -2) && !g->alongside_edge, "past the end: t 1.5, offset -2, not alongside");
  g = ParallelGuide(0, 0, 4, 0, -1, 2);
  Chk(g && Near(g->t, -0.25) && Near(g->offset, 2) && !g->alongside_edge, "before the start: t -0.25, not alongside");
  g = ParallelGuide(0, 0, 4, 0, 0, 5);
  Chk(g && Near(g->t, 0.0) && g->alongside_edge, "straight above the start: t 0, alongside (the end counts)");
  g = ParallelGuide(0, 0, 4, 0, 4.001, 5);
  Chk(g && g->t > 1.0 && !g->alongside_edge, "just past the end (t = 1.00025): not alongside");
  g = ParallelGuide(0, 0, 4, 0, -0.001, 5);
  Chk(g && g->t < 0.0 && !g->alongside_edge, "just before the start: not alongside");
  // On the line: distance 0.
  g = ParallelGuide(0, 0, 4, 0, 2, 0);
  Chk(g && Near(g->offset, 0) && Near(g->distance, 0) && g->on_line && g->alongside_edge, "cursor on the edge: distance 0, on the line");
  g = ParallelGuide(0, 0, 4, 0, 7, 0);
  Chk(g && g->on_line && !g->alongside_edge && Near(g->t, 1.75), "cursor on the line beyond the end: on the line, t 1.75, not alongside");
  g = ParallelGuide(0, 0, 4, 0, 2, 1e-13);
  Chk(g && g->on_line, "1e-13 from the line still counts as on it");
  g = ParallelGuide(0, 0, 4, 0, 2, 1e-12);
  Chk(g && g->on_line, "exactly 1e-12 from the line still counts as on it (the limit is included)");
  g = ParallelGuide(0, 0, 4, 0, 2, 1e-11);
  Chk(g && !g->on_line && Near(g->distance, 1e-11, 1e-20), "1e-11 from the line does not");
  // Far from the origin the 3-4-5 case still gives -1.4 (the numbers are taken relative to the edge start).
  g = ParallelGuide(1e6, 1e6, 1e6 + 3, 1e6 + 4, 1e6 + 4, 1e6 + 3);
  Chk(g && Near(g->offset, -1.4, 1e-6) && Near(g->t, 0.96, 1e-9) && Near(g->dir_x, 0.6) && Near(g->dir_y, 0.8), "the same 3-4-5 case at (1e6, 1e6): offset -1.4, t 0.96");
  // The direction is a unit vector for a long edge too: (0,0)-(300,400) gives (0.6, 0.8).
  g = ParallelGuide(0, 0, 300, 400, 0, 0);
  Chk(g && Near(g->dir_x, 0.6) && Near(g->dir_y, 0.8) && g->on_line && Near(g->t, 0.0), "a long edge still gives the unit direction (0.6, 0.8)");
  // A very short edge still gives a guide: (0,0)-(1e-6,0), cursor (0.5e-6, 2): direction (1, 0), offset (1e-6 x 2 - 0) / 1e-6 = 2, t = 0.5. So does one of length 1:
  // (0,0)-(0.6,0.8), cursor (0,1): offset (0.6 x 1 - 0.8 x 0) / 1 = 0.6, t = (0 x 0.6 + 1 x 0.8) / 1 = 0.8.
  g = ParallelGuide(0, 0, 1e-6, 0, 0.5e-6, 2);
  Chk(g && Near(g->dir_x, 1) && Near(g->dir_y, 0) && Near(g->offset, 2) && Near(g->t, 0.5) && !g->on_line, "an edge 1e-6 long still gives a guide: direction (1, 0), offset 2, t 0.5");
  g = ParallelGuide(0, 0, 0.6, 0.8, 0, 1);
  Chk(g && Near(g->dir_x, 0.6) && Near(g->dir_y, 0.8) && Near(g->offset, 0.6) && Near(g->t, 0.8), "an edge of length 1: offset 0.6, t 0.8");
  // Refusals.
  Chk(!ParallelGuide(1, 1, 1, 1, 5, 5), "an edge of zero length gives no guide");
  Chk(!ParallelGuide(kNaN, 0, 4, 0, 1, 1) && !ParallelGuide(0, kNaN, 4, 0, 1, 1) && !ParallelGuide(0, 0, kNaN, 0, 1, 1) && !ParallelGuide(0, 0, 4, kNaN, 1, 1) &&
                !ParallelGuide(0, 0, 4, 0, kNaN, 1) && !ParallelGuide(0, 0, 4, 0, 1, kNaN), "a NaN in any of the six numbers gives no guide");
  Chk(!ParallelGuide(kInf, 0, 4, 0, 1, 1) && !ParallelGuide(0, 0, 4, 0, 1, -kInf), "an infinite number gives no guide");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-1128: the number row acts as the numeric keypad.
D8_EXTRA_TEST(Sq19UxNumberRowActsAsNumpad) {
  NumpadEmulation e;
  Chk(!e.On(), "the setting is off by default");
  const char* digits[] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
  const char* keypad[] = {"Numpad0", "Numpad1", "Numpad2", "Numpad3", "Numpad4", "Numpad5", "Numpad6", "Numpad7", "Numpad8", "Numpad9"};
  for (int i = 0; i < 10; ++i) Chk(e.Translate(digits[i]) == digits[i], std::string("off: the key ") + digits[i] + " is passed on unchanged");
  e.SetOn(true);
  for (int i = 0; i < 10; ++i) Chk(e.Translate(digits[i]) == keypad[i], std::string("on: the key ") + digits[i] + " gives " + keypad[i]);
  for (const char* other : {"a", "Z", "F1", "Numpad5", "10", "", "-", ".", "Space", " ", "/"}) Chk(e.Translate(other) == other, std::string("on: the key '") + other + "' is passed on unchanged");
  e.SetOn(false);
  Chk(e.Translate("5") == "5" && e.Translate("0") == "0", "switched off again: unchanged");

  Chk(e.ToText() == "emulate_numpad=0\n", "off is saved as emulate_numpad=0");
  e.SetOn(true);
  Chk(e.ToText() == "emulate_numpad=1\n", "on is saved as emulate_numpad=1");
  NumpadEmulation back;
  Chk(NumpadEmulation::FromText("emulate_numpad=1\n", back) && back.On() && back.Translate("7") == "Numpad7", "the saved text reads back as on and works");
  Chk(NumpadEmulation::FromText("emulate_numpad=0", back) && !back.On(), "0 reads back as off");
  for (const char* bad : {"", "emulate_numpad=2\n", "emulate_numpad=\n", "emulate_numpad=1\nemulate_numpad=1\n", "numpad=1\n", "emulate_numpad=1\nx=1\n"}) {
    NumpadEmulation keep;
    keep.SetOn(true);
    Chk(!NumpadEmulation::FromText(bad, keep) && keep.On(), std::string("refused and unchanged: ") + (*bad ? bad : "empty text"));
  }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-ARCHICAD-CENSUS-0224: the time between automatic saves.
D8_EXTRA_TEST(Sq19UxAutosaveIntervalSetting) {
  AutosaveInterval a;
  Chk(a.Minutes() == 10, "the default interval is 10 minutes");
  Chk(a.SetMinutes(1) && a.Minutes() == 1 && a.SetMinutes(1440) && a.Minutes() == 1440 && a.SetMinutes(0) && a.Minutes() == 0, "1, 1440 and 0 (off) are accepted");
  a.SetMinutes(7);
  Chk(!a.SetMinutes(-1) && !a.SetMinutes(1441) && !a.SetMinutes(100000) && a.Minutes() == 7, "-1, 1441 and 100000 are refused and leave 7");
  a.SetMinutes(10);
  // Due at the interval, inclusive.
  Chk(!a.Due(9.99, true) && !a.Due(0.0, true) && !a.Due(9.0, true), "10 minute interval: not due after 9.99, 0 or 9 minutes");
  Chk(a.Due(10.0, true) && a.Due(10.01, true) && a.Due(500.0, true), "due at exactly 10 minutes and after");
  Chk(!a.Due(10.0, false) && !a.Due(500.0, false), "never due when nothing is unsaved");
  Chk(!a.Due(kNaN, true), "a time that is not a number is never due");
  AutosaveInterval off;
  off.SetMinutes(0);
  Chk(!off.Due(1e9, true) && !off.Due(0.0, true), "interval 0 (off): never due");
  AutosaveInterval one;
  one.SetMinutes(1);
  Chk(!one.Due(0.99, true) && one.Due(1.0, true), "1 minute interval: due from 1 minute");
  // Minutes left.
  auto left = a.MinutesLeft(4.0, true);
  Chk(left && Near(*left, 6.0), "after 4 of 10 minutes 6 are left");
  left = a.MinutesLeft(0.0, true);
  Chk(left && Near(*left, 10.0), "right after a save 10 are left");
  left = a.MinutesLeft(10.0, true);
  Chk(left && Near(*left, 0.0), "at the interval 0 are left");
  left = a.MinutesLeft(15.5, true);
  Chk(left && Near(*left, 0.0), "past it 0 are left (never negative)");
  left = a.MinutesLeft(-3.0, true);
  Chk(left && Near(*left, 10.0), "a negative time counts as 0");
  Chk(!off.MinutesLeft(1.0, true) && !a.MinutesLeft(1.0, false) && !a.MinutesLeft(kNaN, true), "off, nothing unsaved or no time: nothing is scheduled");
  // Saved text.
  Chk(a.ToText() == "autosave_minutes=10\n" && off.ToText() == "autosave_minutes=0\n", "saved as autosave_minutes=10 and autosave_minutes=0");
  AutosaveInterval back;
  Chk(AutosaveInterval::FromText("autosave_minutes=25\n", back) && back.Minutes() == 25, "25 reads back");
  Chk(AutosaveInterval::FromText("autosave_minutes=1440", back) && back.Minutes() == 1440 && AutosaveInterval::FromText("autosave_minutes=0\n", back) && back.Minutes() == 0, "1440 and 0 read back");
  for (const char* bad : {"", "autosave_minutes=1441\n", "autosave_minutes=-1\n", "autosave_minutes=\n", "autosave_minutes=1.5\n", "autosave_minutes=10 minutes\n", "autosave_minutes=5\nautosave_minutes=6\n", "interval=5\n",
                          "autosave_minutes=5\nx=1\n", "autosave_minutes=99999\n"}) {
    AutosaveInterval keep;
    keep.SetMinutes(7);
    Chk(!AutosaveInterval::FromText(bad, keep) && keep.Minutes() == 7, std::string("refused and unchanged: ") + (*bad ? bad : "empty text"));
  }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-REVIT-CENSUS-0782: the view depth, the lowest limit of the view range.
D8_EXTRA_TEST(Sq19UxViewDepthIsTheLowestVisibleLimit) {
  ViewRange def;
  Chk(Near(def.top, 2.3) && Near(def.cut, 1.2) && Near(def.bottom, 0.0) && Near(def.depth, 0.0) && def.Valid(), "the default range is top 2.3, cut plane 1.2, bottom 0 and view depth 0");
  ViewRange r;
  r.top = 3.0;
  r.cut = 1.2;
  r.bottom = 0.0;
  r.depth = -1.5;
  Chk(r.Valid(), "top 3, cut 1.2, bottom 0, depth -1.5 is a valid range");
  struct Case { double lo, hi; RangeClass want; const char* what; };
  const Case cases[] = {
      {-2.0, -1.6, RangeClass::Hidden, "wholly below the view depth (top -1.6 < -1.5)"},
      {-2.0, -1.5, RangeClass::Beyond, "its top exactly at the view depth is still shown, beyond the bottom"},
      {-3.0, -1.0, RangeClass::Beyond, "straddling the view depth from below, top at -1: shown beyond"},
      {-1.4, -0.1, RangeClass::Beyond, "between the view depth and the bottom: beyond"},
      {-0.1, 0.0, RangeClass::Below, "top exactly at the bottom: below the cut plane in range"},
      {0.2, 1.0, RangeClass::Below, "wholly between the bottom and the cut plane"},
      {0.5, 1.2, RangeClass::Cut, "top exactly at the cut plane: cut"},
      {1.2, 2.0, RangeClass::Cut, "bottom exactly at the cut plane: cut"},
      {0.0, 3.0, RangeClass::Cut, "spanning the cut plane: cut"},
      {-5.0, 10.0, RangeClass::Cut, "spanning the whole range: cut"},
      {1.3, 2.8, RangeClass::Above, "between the cut plane and the top: seen above"},
      {3.0, 3.5, RangeClass::Above, "bottom exactly at the top limit: still in range, seen above"},
      {3.01, 4.0, RangeClass::Hidden, "wholly above the top"},
      {1.0, 0.2, RangeClass::Below, "the two elevations in the other order give the same answer as 0.2 to 1.0"},
      {2.0, 0.5, RangeClass::Cut, "2.0 and 0.5 in the other order span the cut plane: cut"},
  };
  for (const Case& c : cases) {
    const auto got = r.Classify(c.lo, c.hi);
    Chk(got && *got == c.want, c.what);
  }
  // Limits may coincide: top = cut is valid, and so is a range with all four equal.
  ViewRange same_tc = r;
  same_tc.top = 1.2;
  Chk(same_tc.Valid() && same_tc.Classify(1.2, 1.2) == RangeClass::Cut && same_tc.Classify(1.21, 2.0) == RangeClass::Hidden && same_tc.Classify(0.5, 1.0) == RangeClass::Below,
      "top = cut is valid: 1.2 is cut, wholly above 1.2 hidden, below it as usual");
  ViewRange point_range;
  point_range.top = point_range.cut = point_range.bottom = point_range.depth = 2.0;
  Chk(point_range.Valid() && point_range.Classify(2.0, 2.0) == RangeClass::Cut && point_range.Classify(1.0, 1.99) == RangeClass::Hidden && point_range.Classify(2.01, 3.0) == RangeClass::Hidden,
      "all four limits equal is valid: only what touches 2.0 is shown");
  // With the depth equal to the bottom there is no beyond zone: everything below the bottom is hidden.
  ViewRange flat;
  flat.top = 3.0;
  flat.cut = 1.2;
  flat.bottom = 0.0;
  flat.depth = 0.0;
  Chk(flat.Classify(-1.0, -0.5) == RangeClass::Hidden, "depth = bottom: an element wholly below is hidden");
  Chk(flat.Classify(-1.0, 0.0) == RangeClass::Below, "depth = bottom: top exactly at 0 is shown");
  // Moving only the depth changes what is seen at the bottom end.
  ViewRange deeper = r;
  deeper.depth = -4.0;
  Chk(r.Classify(-3.5, -3.0) == RangeClass::Hidden && deeper.Classify(-3.5, -3.0) == RangeClass::Beyond, "lowering the depth from -1.5 to -4 brings an element at -3.5..-3 into view");
  // Invalid ranges and elevations.
  ViewRange bad = r;
  bad.top = 1.0;
  Chk(!bad.Valid() && !bad.Classify(0, 1), "top below the cut plane is not valid");
  bad = r;
  bad.cut = -0.5;
  Chk(!bad.Valid() && !bad.Classify(0, 1), "a cut plane below the bottom is not valid");
  bad = r;
  bad.bottom = -2.0;
  Chk(!bad.Valid() && !bad.Classify(0, 1), "a bottom below the view depth is not valid");
  bad = r;
  bad.depth = kNaN;
  Chk(!bad.Valid() && !bad.Classify(0, 1), "a NaN limit is not valid");
  bad = r;
  bad.top = kInf;
  Chk(!bad.Valid(), "an infinite limit is not valid");
  Chk(!r.Classify(kNaN, 1.0) && !r.Classify(0.0, kInf) && !r.Classify(-kInf, 0.0), "a non-finite elevation gives no answer");
  // Text.
  const ViewRange odd = [] { ViewRange v; v.top = 0.1; v.cut = 0.07; v.bottom = 1e-7; v.depth = -1.5; return v; }();
  const auto back = ViewRange::FromText(odd.ToText());
  Chk(back && back->top == 0.1 && back->cut == 0.07 && back->bottom == 1e-7 && back->depth == -1.5, "the saved text reads back to exactly the same four numbers");
  const auto spaced = ViewRange::FromText("view_range= 3 , 1.2 ,0, -1.5 \n");
  Chk(spaced && spaced->top == 3.0 && spaced->cut == 1.2 && spaced->bottom == 0.0 && spaced->depth == -1.5, "blanks around the four numbers are ignored");
  const auto lit = ViewRange::FromText("view_range=3,1.2,0,-1.5\n");
  Chk(lit && lit->top == 3.0 && lit->cut == 1.2 && lit->bottom == 0.0 && lit->depth == -1.5, "a literal text reads as top 3, cut 1.2, bottom 0, depth -1.5");
  Chk(odd.ToText().rfind("view_range=", 0) == 0 && odd.ToText().back() == '\n', "the saved line starts with view_range= and ends with a line break");
  for (const char* t : {"", "view_range=3,1.2,0\n", "view_range=3,1.2,0,-1.5,-2\n", "view_range=1,2,0,-1\n", "view_range=3,1.2,0,nan\n", "view_range=3,1.2,0,-1.5,\n", "view_range=3,,0,-1.5\n",
                        "view_range=3,1.2,0,-1.5\nview_range=3,1.2,0,-1.5\n", "range=3,1.2,0,-1.5\n", "view_range=3,1.2,0,abc\n"}) {
    Chk(!ViewRange::FromText(t), std::string("refused: ") + (*t ? t : "empty text"));
  }
}
