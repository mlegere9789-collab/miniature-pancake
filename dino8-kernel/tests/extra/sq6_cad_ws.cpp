// SQ6 cad squad: workspaces (kernel header cad2d_ws.h) and attribute editing. The expected layouts follow from what was saved (the exact palette states are written in the tests), and the attribute edits from the stated filters.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_ws.h"
#include "test_registry.h"

namespace {

namespace c2 = dino8::kernel::cad2d;
using c2::DockState;
using c2::PaletteState;

bool Same(const c2::InterfaceLayout& a, const c2::InterfaceLayout& b) { return a == b; }

// D8-AUTOCAD-CMDLINE-0089: "The program must save the current interface configuration as a named workspace, via a dialog or prompts when invoked as -WSSAVE." (Narrowed to saving the configuration under a name; the dialog and the prompts
// are a separate row.) The Tool Palettes window is floated at (120,240), 300 x 500, transparency 40, and Layers is anchored left; saving as "MyWS" puts MyWS in the list next to Drafting with exactly that layout. Changing the live interface afterwards
// does not change the saved layout. A second save under the same name, in any case, is refused unless replacing is asked for; replacing keeps the first spelling. An empty name, a name with a slash and a name of 256 characters are refused, and a live
// interface with an invalid palette (width 10) is not saved.
D8_EXTRA_TEST(Sq6CadWorkspaceSave) {
  c2::WorkspaceManager m;
  m.ui()["ToolPalettes"] = {300, 500, 120, 240, DockState::Floating, 40};
  m.ui()["Layers"].dock = DockState::AnchorLeft;
  const c2::InterfaceLayout arranged = m.ui();
  d8test::Check(m.Save("MyWS") && m.Has("myws") && m.List().size() == 2 && m.List()[0] == "Drafting" && m.List()[1] == "MyWS" && Same(*m.Layout("MyWS"), arranged) && (*m.Layout("MyWS")).at("ToolPalettes").x == 120 && (*m.Layout("MyWS")).at("ToolPalettes").transparency == 40,
                "WSSAVE: the arranged interface is saved as MyWS beside Drafting with exactly that layout");
  m.ui()["Layers"].x = 1;
  d8test::Check(Same(*m.Layout("MyWS"), arranged) && !m.Save("MyWS") && !m.Save("myws") && m.List().size() == 2, "WSSAVE: later changes of the live interface do not reach the saved layout; saving again under the same name is refused");
  d8test::Check(m.Save("myws", true) && m.List()[1] == "MyWS" && (*m.Layout("MyWS")).at("Layers").x == 1 && m.List().size() == 2, "WSSAVE: replacing keeps the first spelling of the name and stores the new layout");
  d8test::Check(!m.Save("") && !m.Save("a/b") && !m.Save(std::string(256, 'x')) && m.Save(std::string(255, 'y')) && m.List().size() == 3, "WSSAVE: an empty name, a slash and 256 characters are refused; 255 characters are accepted");
  m.ui()["Layers"].width = 10;
  d8test::Check(!m.Save("Broken") && !m.Has("Broken"), "WSSAVE: a live interface with an invalid palette is not saved");
}

// D8-AUTOCAD-CMDLINE-0088: "The program must create, set current, save, edit, rename, delete, list and configure settings of workspaces from one command."
// (Narrowed to the operations on workspaces; the command's prompts are a separate row.) Save the arranged interface as Test, set Drafting current: the screen shows Drafting's own layout again (Tool Palettes docked left); set Test current: the saved layout
// returns, Tool Palettes floating at (120,240). Editing a palette of Test while it is current also changes the screen; an unknown palette and a transparency of 95 are refused. Renaming the current Test to Review makes Review current; renaming onto Drafting is refused.
// The current workspace cannot be deleted; after going back to Drafting, Review is deleted and gone from the list, and setting it current fails. Settings are kept per workspace: units = mm for Drafting, unknown workspaces refused.
D8_EXTRA_TEST(Sq6CadWorkspaceCommand) {
  c2::WorkspaceManager m;
  const c2::InterfaceLayout drafting = m.ui();
  m.ui()["ToolPalettes"] = {300, 500, 120, 240, DockState::Floating, 40};
  const c2::InterfaceLayout test_layout = m.ui();
  d8test::Check(m.Save("Test") && m.SetCurrent("Drafting") && m.current() == "Drafting" && Same(m.ui(), drafting) && m.ui().at("ToolPalettes").dock == DockState::DockLeft, "WORKSPACE: after setting Drafting current the screen shows Drafting's layout, not the arrangement saved as Test");
  d8test::Check(m.SetCurrent("test") && m.current() == "Test" && Same(m.ui(), test_layout) && m.ui().at("ToolPalettes").dock == DockState::Floating && m.ui().at("ToolPalettes").x == 120 && m.ui().at("ToolPalettes").y == 240, "WORKSPACE: setting Test current brings the saved layout back, Tool Palettes floating at (120,240)");
  PaletteState moved = m.ui().at("Layers");
  moved.x = 640;
  moved.y = 360;
  PaletteState too_clear = moved;
  too_clear.transparency = 95;
  d8test::Check(m.Edit("Test", "Layers", moved) && m.ui().at("Layers").x == 640 && (*m.Layout("Test")).at("Layers").y == 360 && !m.Edit("Test", "Nope", moved) && !m.Edit("Test", "Layers", too_clear) && !m.Edit("Missing", "Layers", moved) && m.ui().at("Layers").x == 640,
                "WORKSPACE edit: a palette of the current workspace moves in the saved layout and on the screen; an unknown palette, transparency 95 and an unknown workspace are refused");
  d8test::Check(m.Rename("Test", "Review") && m.current() == "Review" && !m.Has("Test") && m.Has("review") && !m.Rename("Review", "drafting") && m.Rename("Review", "REVIEW") && m.current() == "REVIEW" && !m.Rename("Nope", "X") && !m.Rename("REVIEW", "a|b"), "WORKSPACE rename: the current workspace keeps being current under its new name; a taken name, a missing workspace and a bad name are refused");
  d8test::Check(!m.Delete("REVIEW") && m.SetCurrent("Drafting") && m.Delete("review") && !m.Has("REVIEW") && m.List().size() == 1 && !m.SetCurrent("REVIEW") && !m.Delete("Drafting") && !m.Delete("Nope"), "WORKSPACE delete: the current workspace cannot be deleted; after going back to Drafting, Review is deleted and cannot be set current");
  std::string v;
  d8test::Check(m.SetSetting("Drafting", "units", "mm") && m.GetSetting("drafting", "units", v) && v == "mm" && !m.GetSetting("Drafting", "grid", v) && !m.GetSetting("Nope", "units", v) && !m.SetSetting("Nope", "units", "mm") && !m.SetSetting("Drafting", "", "x") && m.Save("Copy") && !m.GetSetting("Copy", "units", v),
                "WORKSPACE settings: kept per workspace; unknown workspaces and empty keys refused; a new workspace starts without them");
}

// D8-AUTOCAD-CMDLINE-0157: "Dino 8 workspaces must store per-palette size, location, dock/anchor/float state and transparency for palettes such as Properties, Layers, Tool Palettes and Command Line, and apply them when the workspace is set current."
// The Tool Palettes window is floated at (250,130), 280 x 520, transparency 35 in workspace Review; after switching to Drafting (where it is docked left) and back, its size, location, state and transparency are exactly those again. Every dock state
// (floating, docked left, right, top, bottom, anchored left, right) is stored and restored for its own palette. Palette states outside the limits (width or height under 50, transparency under 0 or over 90, a location that is not a number) are refused
// when saving or editing; transparency 0 and 90 and size 50 are accepted.
D8_EXTRA_TEST(Sq6CadWorkspacePaletteStates) {
  c2::WorkspaceManager m;
  m.ui()["ToolPalettes"] = {280, 520, 250, 130, DockState::Floating, 35};
  d8test::Check(m.Save("Review") && m.SetCurrent("Review") && m.SetCurrent("Drafting") && m.ui().at("ToolPalettes").dock == DockState::DockLeft && m.ui().at("ToolPalettes").transparency == 0 && m.SetCurrent("Review"), "palettes: Tool Palettes floated in Review, then Drafting and Review again");
  const PaletteState& tp = m.ui().at("ToolPalettes");
  d8test::Check(tp.width == 280 && tp.height == 520 && tp.x == 250 && tp.y == 130 && tp.dock == DockState::Floating && tp.transparency == 35, "palettes: size 280 x 520, location (250,130), floating and transparency 35 are restored exactly");
  const DockState all[] = {DockState::Floating, DockState::DockLeft, DockState::DockRight, DockState::DockTop, DockState::DockBottom, DockState::AnchorLeft, DockState::AnchorRight};
  const char* names[] = {"Properties", "Layers", "ToolPalettes", "CommandLine"};
  bool restored = true;
  for (int k = 0; k < 7; ++k) {
    const std::string ws = "ws" + std::to_string(k);
    for (int p = 0; p < 4; ++p) m.ui()[names[p]].dock = all[(k + p) % 7];
    m.Save(ws);
    m.SetCurrent("Drafting");
    m.SetCurrent(ws);
    for (int p = 0; p < 4; ++p) restored = restored && m.ui().at(names[p]).dock == all[(k + p) % 7];
  }
  d8test::Check(restored, "palettes: all seven dock states are stored and restored for each of the four palettes (28 combinations)");
  PaletteState bad = m.ui().at("Layers");
  const PaletteState good = bad;
  bool refused = true;
  for (int i = 0; i < 5; ++i) {
    bad = good;
    if (i == 0) bad.width = 49;
    if (i == 1) bad.height = 10;
    if (i == 2) bad.transparency = -1;
    if (i == 3) bad.transparency = 91;
    if (i == 4) bad.x = std::nan("");
    refused = refused && !c2::PaletteStateValid(bad) && !m.Edit("Review", "Layers", bad);
  }
  PaletteState edge = good;
  edge.width = 50;
  edge.height = 50;
  edge.transparency = 90;
  PaletteState edge0 = good;
  edge0.transparency = 0;
  d8test::Check(refused && c2::PaletteStateValid(edge) && c2::PaletteStateValid(edge0) && m.Edit("Review", "Layers", edge) && (*m.Layout("Review")).at("Layers").transparency == 90, "palettes: widths or heights under 50, transparency under 0 or over 90 and a location that is not a number are refused; the limits are accepted");
  // H7 hardening. Oracles by hand from the row: a height of 49 is under 50 and refused (the width of 49 is tested above), transparency 90 is accepted and 91 refused, a location whose y is not a number or whose x is infinite
  // is not a number in the row's sense and refused, a size that is infinite is refused; two palette states are equal exactly when all six fields (width, height, x, y, dock, transparency) are equal.
  PaletteState h49 = good, ynan = good, xinf = good, winf = good;
  h49.height = 49;
  ynan.y = std::nan("");
  xinf.x = INFINITY;
  winf.width = INFINITY;
  d8test::Check(!c2::PaletteStateValid(h49) && !c2::PaletteStateValid(ynan) && !c2::PaletteStateValid(xinf) && !c2::PaletteStateValid(winf) && !m.Edit("Review", "Layers", h49) && !m.Edit("Review", "Layers", ynan) && c2::PaletteStateValid(good),
                "palettes: a height of 49, a location with y not a number or x infinite, and an infinite width are refused");
  PaletteState a = good, b = good;
  bool equal_when_same = a == b;
  bool differs = true;
  for (int i = 0; i < 6; ++i) {
    b = good;
    if (i == 0) b.width += 1;
    if (i == 1) b.height += 1;
    if (i == 2) b.x += 1;
    if (i == 3) b.y += 1;
    if (i == 4) b.dock = good.dock == DockState::Floating ? DockState::DockLeft : DockState::Floating;
    if (i == 5) b.transparency += 1;
    differs = differs && !(good == b);
  }
  // Setting a workspace that does not exist current is refused and leaves the current one and the screen as they were; an edit of the workspace that is current also reaches the screen: with Review current,
  // editing its Layers palette to transparency 55 gives transparency 55 on the screen at once, while an edit of another workspace (Drafting) leaves the screen alone.
  m.SetCurrent("Review");
  PaletteState t55 = good;
  t55.transparency = 55;
  const std::string before_current = m.current();
  d8test::Check(!m.SetCurrent("NoSuchWorkspace") && m.current() == before_current && m.Edit("Review", "Layers", t55) && m.ui().at("Layers").transparency == 55 && m.Edit("Drafting", "Layers", good) && m.ui().at("Layers").transparency == 55,
                "palettes: an unknown workspace cannot be set current; an edit of the current workspace shows on the screen, an edit of another one does not");
  d8test::Check(equal_when_same && differs, "palettes: two states are equal exactly when width, height, location, dock and transparency all agree");
}

// D8-AUTOCAD-BLOCK-0009: "Edit attribute values on a block reference, one at a time or globally with filters, and edit values, text options and properties through the Enhanced Attribute Editor." (Narrowed to the edits; the editor dialog is a
// separate row.) Three ROOM references with NAME and AREA (Kitchen 12, Bedroom 14, Bath 5) and one DOOR with NAME D-01. One at a time: AREA of the first becomes 13 (the tag is not case sensitive); an unknown tag is refused. Globally: block ROOM, tag NAME
// and any value renames the three room names (3 changed, the door untouched); block R?OM, tag A*, value 1? matches the areas 13 and 14 (2) and not 5; an empty filter reaches all 7 attributes; a filter that matches nothing changes 0. Text options on tag NAME:
// the four names get height 0.5, rotation 90, width factor 0.8 and justification center and the areas keep height 0.2; height 0, width factor 0.001 and justification "diagonal" are refused (-1) and change nothing. Properties for block ROOM: layer ANNO, colour 3,
// linetype DASHED on 6 attributes; colour 300 and an empty layer are refused.
D8_EXTRA_TEST(Sq6CadAttributeEditing) {
  using c2::AttFilter;
  using c2::AttributeRec;
  auto room = [](const char* name, const char* area) { c2::BlockRefAttrs b; b.block = "ROOM"; AttributeRec n; n.tag = "NAME"; n.value = name; AttributeRec a; a.tag = "AREA"; a.value = area; b.attrs = {n, a}; return b; };
  std::vector<c2::BlockRefAttrs> blocks = {room("Kitchen", "12"), room("Bedroom", "14"), room("Bath", "5")};
  c2::BlockRefAttrs door;
  door.block = "DOOR";
  AttributeRec dn;
  dn.tag = "NAME";
  dn.value = "D-01";
  door.attrs = {dn};
  blocks.push_back(door);
  d8test::Check(c2::EditAttributeValue(blocks[0], "area", "13") && blocks[0].attrs[1].value == "13" && !c2::EditAttributeValue(blocks[0], "COLOR", "x") && blocks[0].attrs[0].value == "Kitchen", "ATTEDIT one at a time: AREA of the first room becomes 13 (any case); an unknown tag is refused");
  AttFilter f1;
  f1.block = "ROOM";
  f1.tag = "NAME";
  f1.value = "*";
  d8test::Check(c2::EditAttributesGlobally(blocks, f1, "Unnamed") == 3 && blocks[0].attrs[0].value == "Unnamed" && blocks[2].attrs[0].value == "Unnamed" && blocks[3].attrs[0].value == "D-01" && blocks[1].attrs[1].value == "14", "ATTEDIT globally: block ROOM, tag NAME, any value renames the three room names and leaves the door and the areas");
  AttFilter f2;
  f2.block = "r?om";
  f2.tag = "A*";
  f2.value = "1?";
  d8test::Check(c2::EditAttributesGlobally(blocks, f2, "0") == 2 && blocks[0].attrs[1].value == "0" && blocks[1].attrs[1].value == "0" && blocks[2].attrs[1].value == "5", "ATTEDIT globally: wildcard filters R?OM, A* and 1? match the areas 13 and 14 but not 5");
  AttFilter none;
  none.tag = "NOSUCH";
  d8test::Check(c2::EditAttributesGlobally(blocks, none, "z") == 0 && c2::EditAttributesGlobally(blocks, AttFilter(), "all") == 7 && blocks[3].attrs[0].value == "all" && blocks[2].attrs[1].value == "all", "ATTEDIT globally: a filter that matches nothing changes 0; an empty filter reaches all 7 attributes");
  AttFilter names;
  names.tag = "NAME";
  c2::TextOptions t;
  t.height = 0.5;
  t.rotation = 90;
  t.width_factor = 0.8;
  t.justification = "center";
  d8test::Check(c2::EditTextOptions(blocks, names, t) == 4 && blocks[0].attrs[0].height == 0.5 && blocks[0].attrs[0].rotation == 90 && blocks[0].attrs[0].width_factor == 0.8 && blocks[3].attrs[0].justification == "center" && blocks[0].attrs[1].height == 0.2,
                "ATTEDIT text options: the four NAME attributes take height 0.5, rotation 90, width factor 0.8 and centre justification; the areas keep theirs");
  c2::TextOptions bad1 = t, bad2 = t, bad3 = t;
  bad1.height = 0;
  bad2.width_factor = 0.001;
  bad3.justification = "diagonal";
  AttFilter areas;
  areas.tag = "AREA";
  d8test::Check(c2::EditTextOptions(blocks, areas, bad1) == -1 && c2::EditTextOptions(blocks, areas, bad2) == -1 && c2::EditTextOptions(blocks, areas, bad3) == -1 && blocks[0].attrs[1].height == 0.2 && blocks[0].attrs[1].justification == "left", "ATTEDIT text options: height 0, width factor 0.001 and justification diagonal are refused and change nothing");
  AttFilter rooms;
  rooms.block = "ROOM";
  d8test::Check(c2::EditProperties(blocks, rooms, "ANNO", 3, "DASHED") == 6 && blocks[0].attrs[0].layer == "ANNO" && blocks[2].attrs[1].color == 3 && blocks[1].attrs[0].linetype == "DASHED" && blocks[3].attrs[0].layer == "0" && c2::EditProperties(blocks, rooms, "X", 300, "DASHED") == -1 && c2::EditProperties(blocks, rooms, "", 3, "DASHED") == -1 && blocks[0].attrs[0].layer == "ANNO",
                "ATTEDIT properties: layer ANNO, colour 3 and DASHED on the six room attributes, not the door; colour 300 and an empty layer are refused");
  // H7 hardening. Oracles by hand from the comment on the options: a width factor of 0.01 and of 100 are in the range 0.01 to 100 and accepted, 0.009 and 100.5 are outside and refused; a tiny positive height is a height;
  // colour 0 (by block) and 256 (by layer) are accepted, 257 and -1 refused, and an empty linetype is refused; a default set of text options is height 0.2, rotation 0, width factor 1, justification left.
  c2::TextOptions lo = t, hi = t, under = t, over = t, tiny = t;
  lo.width_factor = 0.01;
  hi.width_factor = 100;
  under.width_factor = 0.009;
  over.width_factor = 100.5;
  tiny.height = 0.0001;
  const c2::TextOptions defaults;
  d8test::Check(c2::EditTextOptions(blocks, areas, lo) == 3 && c2::EditTextOptions(blocks, areas, hi) == 3 && c2::EditTextOptions(blocks, areas, tiny) == 3 && c2::EditTextOptions(blocks, areas, under) == -1 && c2::EditTextOptions(blocks, areas, over) == -1 &&
                    blocks[0].attrs[1].width_factor == 0.8 && defaults.height == 0.2 && defaults.rotation == 0 && defaults.width_factor == 1 && defaults.justification == "left",
                "ATTEDIT text options: width factors 0.01 and 100 are accepted, 0.009 and 100.5 refused; a tiny positive height is accepted; the default options are 0.2, 0, 1 and left");
  d8test::Check(c2::EditProperties(blocks, rooms, "L", 0, "K") == 6 && blocks[0].attrs[0].color == 0 && c2::EditProperties(blocks, rooms, "L", 256, "K") == 6 && blocks[0].attrs[0].color == 256 && c2::EditProperties(blocks, rooms, "L", 257, "K") == -1 && c2::EditProperties(blocks, rooms, "L", -1, "K") == -1 &&
                    c2::EditProperties(blocks, rooms, "L", 3, "") == -1 && blocks[0].attrs[0].color == 256 && blocks[0].attrs[0].linetype == "K",
                "ATTEDIT properties: colours 0 and 256 are accepted, 257 and -1 and an empty linetype are refused and change nothing");
}

}  // namespace
