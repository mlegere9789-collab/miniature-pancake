// SQ6 cad squad: annotation, command and sheet rules (kernel header cad2d_ann.h): the report on a nested object, the text style library, repeating commands and the command history, view templates, and swapping
// the view of a sheet viewport. The expected values are worked out in the comments from the stated rules (by-layer and by-block inheritance, arrow-key browsing order, viewport geometry).
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_ann.h"
#include "test_registry.h"

namespace {

namespace c2 = dino8::kernel::cad2d;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

// D8-AUTOCAD-EXPRESS-0078: "The program must report the type, block name, layer, linetype and color for a nested object chosen inside a block or xref, shown in a dialog, with a command-line counterpart."
// (Narrowed to the report and its one-line text; the dialog is a separate row.) Layers: 0 (colour 7, CONTINUOUS), WALLS (1, DASHED), DOORS (3, HIDDEN). A LINE on layer 0, colour by block, linetype by
// block, inside the insert INNER (layer 0, by block) which sits in the insert OUTER (layer DOORS, colour and linetype by layer): OUTER is DOORS, 3, HIDDEN; INNER takes the layer DOORS from it and, by block,
// colour 3 and HIDDEN; the line takes the same: "LINE in block INNER on layer DOORS, linetype HIDDEN, color 3". The same line with its own layer WALLS, colour 5 and linetype by layer: layer WALLS, colour 5, linetype
// DASHED (its own layer's). A line on layer 0 by layer inside them: layer DOORS, colour 3 (DOORS's), HIDDEN. At the top level a WALLS line by layer: colour 1, DASHED, no block; a by-block line with no insert: layer 0,
// colour 7, CONTINUOUS. An insert with its own colour 2 and linetype PHANTOM on WALLS gives a by-block line colour 2, PHANTOM, layer WALLS. Three levels A (WALLS, by layer), B (0, by layer), C (0, by block):
// the line is WALLS, colour 1 (B's by-layer colour resolves on WALLS), DASHED. An unknown layer on the line or on an insert gives no report.
D8_EXTRA_TEST(Sq6CadXlistNestedReport) {
  const std::map<std::string, c2::LayerDef> layers = {{"0", {7, "CONTINUOUS"}}, {"WALLS", {1, "DASHED"}}, {"DOORS", {3, "HIDDEN"}}};
  auto props = [](const std::string& layer, int color, const std::string& lt) { c2::Props p; p.layer = layer; p.color = color; p.linetype = lt; return p; };
  const std::vector<c2::XInsertLevel> chain = {{"OUTER", props("DOORS", c2::kColorByLayer, "BYLAYER")}, {"INNER", props("0", c2::kColorByBlock, "BYBLOCK")}};
  c2::XlistReport r = c2::Xlist(chain, "LINE", props("0", c2::kColorByBlock, "BYBLOCK"), layers);
  d8test::Check(r.ok && r.type == "LINE" && r.block == "INNER" && r.layer == "DOORS" && r.linetype == "HIDDEN" && r.color == 3 && c2::XlistText(r) == "LINE in block INNER on layer DOORS, linetype HIDDEN, color 3", "XLIST: a by-block line in two nested inserts takes DOORS, HIDDEN and colour 3 from the outer one");
  r = c2::Xlist(chain, "LINE", props("WALLS", 5, "BYLAYER"), layers);
  d8test::Check(r.ok && r.layer == "WALLS" && r.color == 5 && r.linetype == "DASHED", "XLIST: a line with its own layer WALLS, colour 5 and linetype by layer reports WALLS, 5, DASHED");
  r = c2::Xlist(chain, "CIRCLE", props("0", c2::kColorByLayer, "BYLAYER"), layers);
  d8test::Check(r.ok && r.type == "CIRCLE" && r.layer == "DOORS" && r.color == 3 && r.linetype == "HIDDEN", "XLIST: a by-layer object on layer 0 inside the inserts is on DOORS with that layer's colour 3 and HIDDEN");
  r = c2::Xlist({}, "LINE", props("WALLS", c2::kColorByLayer, "BYLAYER"), layers);
  const c2::XlistReport top = c2::Xlist({}, "LINE", props("0", c2::kColorByBlock, "BYBLOCK"), layers);
  d8test::Check(r.ok && r.block.empty() && r.color == 1 && r.linetype == "DASHED" && c2::XlistText(r) == "LINE on layer WALLS, linetype DASHED, color 1" && top.ok && top.layer == "0" && top.color == 7 && top.linetype == "CONTINUOUS", "XLIST: at the top level there is no block; a by-block object with no insert is white and continuous");
  const std::vector<c2::XInsertLevel> own = {{"BOX", props("WALLS", 2, "PHANTOM")}};
  r = c2::Xlist(own, "LINE", props("0", c2::kColorByBlock, "BYBLOCK"), layers);
  d8test::Check(r.ok && r.layer == "WALLS" && r.color == 2 && r.linetype == "PHANTOM" && r.block == "BOX", "XLIST: an insert with its own colour 2 and linetype PHANTOM gives a by-block line those values");
  const std::vector<c2::XInsertLevel> three = {{"A", props("WALLS", c2::kColorByLayer, "BYLAYER")}, {"B", props("0", c2::kColorByLayer, "BYLAYER")}, {"C", props("0", c2::kColorByBlock, "BYBLOCK")}};
  r = c2::Xlist(three, "LINE", props("0", c2::kColorByBlock, "BYBLOCK"), layers);
  d8test::Check(r.ok && r.block == "C" && r.layer == "WALLS" && r.color == 1 && r.linetype == "DASHED", "XLIST: three levels resolve by layer and by block down to WALLS, colour 1, DASHED");
  const c2::XlistReport bad1 = c2::Xlist(chain, "LINE", props("NOPE", 1, "BYLAYER"), layers);
  const c2::XlistReport bad2 = c2::Xlist({{"X", props("GHOST", 1, "BYLAYER")}}, "LINE", props("0", 1, "BYLAYER"), layers);
  d8test::Check(!bad1.ok && bad1.error.find("NOPE") != std::string::npos && !bad2.ok && c2::XlistText(bad1).find("NOPE") != std::string::npos, "XLIST: an unknown layer on the object or on an insert gives no report");
}

// D8-AUTOCAD-WEB-0101: "The web app must provide a Styles Library where named text styles (font, line spacing, justification, color) can be created and modified, with all text objects using a style updating when
// it changes, per-object overrides allowed, styles governing notes, leaders, dimensions, tables and block attribute text, and an undeletable STANDARD style." (Narrowed to the library and its rules; the library palette is a
// separate row.) STANDARD (Arial, 1, left, colour 7) exists and cannot be deleted. Notes (Verdana, 1.5, centre, 3) is created; a duplicate (any case), an empty font, a spacing of 0, the justification "middle" and
// colour 0 or 256 are refused. A note, a leader, a table and an attribute text using Notes read Verdana, 1.5, centre, 3, while a dimension on STANDARD reads Arial. Modifying Notes to Courier, colour 5 changes the four and
// not the dimension. An override of the font to Times on the note changes only that note, and a later change of the style colour still reaches it. Deleting Notes sends the texts back to STANDARD (the override stays).
D8_EXTRA_TEST(Sq6CadTextStyleLibrary) {
  c2::TextStyleLibrary lib;
  d8test::Check(lib.Has("standard") && !lib.Delete("STANDARD") && !lib.Delete("standard") && lib.Has("STANDARD") && !lib.Delete("nope"), "text styles: STANDARD exists and cannot be deleted");
  c2::StyleDef notes;
  notes.font = "Verdana";
  notes.line_spacing = 1.5;
  notes.justification = "center";
  notes.color = 3;
  c2::StyleDef bad = notes;
  bad.font = "";
  c2::StyleDef bad2 = notes;
  bad2.line_spacing = 0;
  c2::StyleDef bad3 = notes;
  bad3.justification = "middle";
  c2::StyleDef bad4 = notes;
  bad4.color = 0;
  c2::StyleDef bad5 = notes;
  bad5.color = 256;
  d8test::Check(lib.Create("Notes", notes) && !lib.Create("NOTES", notes) && !lib.Create("", notes) && !lib.Create("B1", bad) && !lib.Create("B2", bad2) && !lib.Create("B3", bad3) && !lib.Create("B4", bad4) && !lib.Create("B5", bad5) && !lib.Has("B1"),
                "text styles: Notes is created; a duplicate, an empty name, an empty font, spacing 0, justification middle and colours 0 and 256 are refused");
  c2::StyledText note{c2::TextUse::Note, "Notes", {}}, leader{c2::TextUse::Leader, "Notes", {}}, table{c2::TextUse::Table, "Notes", {}}, attr{c2::TextUse::AttributeText, "Notes", {}}, dim{c2::TextUse::Dimension, "STANDARD", {}};
  std::string v;
  d8test::Check(lib.Effective(note, "font", v) && v == "Verdana" && lib.Effective(leader, "line_spacing", v) && v == "1.5" && lib.Effective(table, "justification", v) && v == "center" && lib.Effective(attr, "color", v) && v == "3" && lib.Effective(dim, "font", v) && v == "Arial" && !lib.Effective(note, "weight", v),
                "text styles: notes, leaders, tables and attribute text read the style's font, spacing, justification and colour; STANDARD gives Arial; an unknown property is refused");
  c2::StyleDef courier = notes;
  courier.font = "Courier";
  courier.color = 5;
  d8test::Check(lib.Modify("notes", courier) && !lib.Modify("nope", courier) && !lib.Modify("Notes", bad) && lib.Effective(note, "font", v) && v == "Courier" && lib.Effective(leader, "color", v) && v == "5" && lib.Effective(table, "font", v) && v == "Courier" && lib.Effective(attr, "font", v) && v == "Courier" &&
                    lib.Effective(dim, "font", v) && v == "Arial",
                "text styles: modifying Notes changes every text that uses it and none that does not; an invalid change or an unknown style is refused");
  d8test::Check(c2::TextStyleLibrary::SetOverride(note, "font", "Times") && !c2::TextStyleLibrary::SetOverride(note, "weight", "bold") && !c2::TextStyleLibrary::SetOverride(note, "font", "") && lib.Effective(note, "font", v) && v == "Times" && lib.Effective(leader, "font", v) && v == "Courier", "text styles: an override changes one text only");
  courier.color = 6;
  lib.Modify("Notes", courier);
  d8test::Check(lib.Effective(note, "color", v) && v == "6" && lib.Effective(note, "font", v) && v == "Times", "text styles: a later style change still reaches the overridden text for the properties it did not override");
  d8test::Check(lib.Delete("notes") && !lib.Has("Notes") && lib.Effective(table, "font", v) && v == "Arial" && lib.Effective(note, "font", v) && v == "Times" && lib.Effective(table, "color", v) && v == "7", "text styles: deleting Notes sends its texts back to STANDARD; an override stays");
  // H7 hardening. Oracles by hand from the comment above (colours 1 to 255 are the valid ones, so 1 and 255 are accepted and 0 and 256 refused; a positive spacing is valid whatever its size, so 0.25 and 1 are accepted and
  // -1 refused; the justifications left, center and right are the valid ones). A style created with colour 1, spacing 1 and justification left reads back "1", "1" and "left"; with colour 255, spacing 0.25 and right
  // it reads back "255", "0.25" and "right".
  c2::TextStyleLibrary edge;
  c2::StyleDef low, high, neg;
  low.font = "F1";
  low.color = 1;
  low.line_spacing = 1;
  low.justification = "left";
  high.font = "F2";
  high.color = 255;
  high.line_spacing = 0.25;
  high.justification = "right";
  neg = low;
  neg.line_spacing = -1;
  c2::StyledText on_low{c2::TextUse::Note, "Low", {}}, on_high{c2::TextUse::Note, "High", {}};
  std::string w;
  d8test::Check(edge.Create("Low", low) && edge.Create("High", high) && !edge.Create("Neg", neg) && edge.Effective(on_low, "color", w) && w == "1" && edge.Effective(on_low, "line_spacing", w) && w == "1" && edge.Effective(on_low, "justification", w) && w == "left" &&
                    edge.Effective(on_high, "color", w) && w == "255" && edge.Effective(on_high, "line_spacing", w) && w == "0.25" && edge.Effective(on_high, "justification", w) && w == "right",
                "text styles: colours 1 and 255, spacings 1 and 0.25 and the justifications left and right are accepted and read back; a negative spacing is refused");
}

// D8-AUTOCAD-CMDLINE-0006: "Repeat a typed command until Esc with MULTIPLE (parameters are re-prompted each time and dialog commands are not repeated), and re-run recent commands from the Recent Input list or with the Up arrow."
// LINE asked three times with different answers and then answered with Escape runs three rounds (the prompt is called four times, each round with its own parameters). Escape at once runs none. LAYER opens a dialog: it runs once even
// though the prompt would keep answering, and the log says it is not repeated. An unknown command is refused. History: LINE, CIRCLE, LINE, LINE, ERASE is stored as LINE, CIRCLE, LINE, ERASE (a repeat directly after itself is
// kept once). The Up arrow gives ERASE, LINE, CIRCLE, LINE and stays on the oldest; the Down arrow then gives CIRCLE, LINE, ERASE and finally an empty line, and stays there. The recent input list holds the last distinct commands, the most recent
// first: ERASE, LINE, CIRCLE. An empty history gives empty answers.
D8_EXTRA_TEST(Sq6CadMultipleAndHistory) {
  const std::map<std::string, c2::CommandDef> cmds = {{"LINE", {"LINE", false}}, {"CIRCLE", {"CIRCLE", false}}, {"LAYER", {"LAYER", true}}};
  int calls = 0;
  const std::vector<std::string> answers = {"0,0 5,0", "1,1 6,1", "2,2 7,2"};
  auto prompt = [&](const std::string&, int round) -> std::optional<std::string> { ++calls; if (round < 3) return answers[static_cast<size_t>(round)]; return std::nullopt; };
  c2::MultipleResult r = c2::RunMultiple("LINE", cmds, prompt);
  d8test::Check(r.rounds == 3 && calls == 4 && r.log.size() == 3 && r.log[0] == "LINE 0,0 5,0" && r.log[1] == "LINE 1,1 6,1" && r.log[2] == "LINE 2,2 7,2" && !r.refused, "MULTIPLE: LINE repeats until Esc, asking for its parameters afresh each round (3 rounds, 4 prompts)");
  calls = 0;
  r = c2::RunMultiple("CIRCLE", cmds, [&](const std::string&, int) -> std::optional<std::string> { ++calls; return std::nullopt; });
  d8test::Check(r.rounds == 0 && calls == 1 && r.log.empty(), "MULTIPLE: Esc at the first prompt runs nothing");
  calls = 0;
  r = c2::RunMultiple("LAYER", cmds, [&](const std::string&, int) -> std::optional<std::string> { ++calls; return std::string("x"); });
  d8test::Check(r.rounds == 1 && calls == 1 && r.log.size() == 2 && r.log[1].find("not repeated") != std::string::npos, "MULTIPLE: a command that opens a dialog runs once and is not repeated");
  d8test::Check(c2::RunMultiple("NOSUCH", cmds, prompt).refused && c2::RunMultiple("NOSUCH", cmds, prompt).rounds == 0, "MULTIPLE: an unknown command is refused");
  c2::CommandHistory h;
  d8test::Check(h.Up().empty() && h.Down().empty() && h.Recent(5).empty(), "history: an empty history gives empty answers");
  for (const char* c : {"LINE", "CIRCLE", "LINE", "LINE", "ERASE"}) h.Add(c);
  h.Add("");
  d8test::Check(h.Up() == "ERASE" && h.Up() == "LINE" && h.Up() == "CIRCLE" && h.Up() == "LINE" && h.Up() == "LINE", "history: the Up arrow gives ERASE, LINE, CIRCLE, LINE and stays on the oldest");
  d8test::Check(h.Down() == "CIRCLE" && h.Down() == "LINE" && h.Down() == "ERASE" && h.Down().empty() && h.Down().empty(), "history: the Down arrow comes back to an empty command line");
  const auto recent = h.Recent(3);
  d8test::Check(recent == std::vector<std::string>({"ERASE", "LINE", "CIRCLE"}) && h.Recent(1) == std::vector<std::string>({"ERASE"}) && h.Recent(10).size() == 3, "history: the recent input list holds the last distinct commands, most recent first");
  h.Add("ZOOM");
  d8test::Check(h.Up() == "ZOOM" && h.Up() == "ERASE", "history: a new command puts the browsing position back at the end");
  // H7 hardening. Oracle by hand: a history A, B, C of three different commands gives the recent list C, B, A (the oldest included) and its last two entries C, B for a limit of 2.
  c2::CommandHistory abc;
  for (const char* c : {"A", "B", "C"}) abc.Add(c);
  d8test::Check(abc.Recent(10) == std::vector<std::string>({"C", "B", "A"}) && abc.Recent(2) == std::vector<std::string>({"C", "B"}) && abc.Recent(0).empty(), "history: the recent input list reaches back to the oldest command, and a limit cuts it");
}

// D8-REVIT-VCTRL-0003: "Assign a template to a view so settings follow the template and cannot drift."
// Template "Plan 1:100": scale 1:100, detail Fine, crop off, discipline Architecture, with discipline left to the view. Assigning it copies scale, detail and crop (not discipline) into the view and records the template.
// Changing the scale of that view is refused (the value stays 1:100), changing its discipline or a setting the template does not mention is allowed. When the template's scale becomes 1:200 every view with the template
// follows (V1 and V3, not V2 which has none); a change of the discipline in the template does not reach the views. Assigning no template frees the view and it stops following. Assigning "Section" (scale 1:20) to V1 makes
// its scale 1:20 and now controls it; the detail Fine stays and may be edited because Section does not control it. An unknown template is refused and changes nothing. A template needs a unique non-empty name.
D8_EXTRA_TEST(Sq6CadViewTemplates) {
  c2::ViewTemplates tpl;
  c2::ViewTemplate plan;
  plan.name = "Plan 1:100";
  plan.settings = {{"scale", "1:100"}, {"detail", "Fine"}, {"crop", "off"}, {"discipline", "Architecture"}};
  plan.not_controlled = {"discipline"};
  c2::ViewTemplate section;
  section.name = "Section";
  section.settings = {{"scale", "1:20"}};
  d8test::Check(tpl.Add(plan) && tpl.Add(section) && !tpl.Add(plan) && !tpl.Add(c2::ViewTemplate()), "view templates: two templates are added; a duplicate and an unnamed template are refused");
  c2::ViewState v1{"Level 1", "", {}}, v2{"Level 2", "", {}}, v3{"Level 3", "", {}};
  d8test::Check(tpl.Assign(v1, "Plan 1:100") && tpl.Assign(v3, "Plan 1:100") && v1.template_name == "Plan 1:100" && v1.settings["scale"] == "1:100" && v1.settings["detail"] == "Fine" && v1.settings["crop"] == "off" && v1.settings.count("discipline") == 0,
                "view templates: assigning copies the controlled settings (not the discipline) and records the template");
  d8test::Check(!tpl.SetSetting(v1, "scale", "1:50") && v1.settings["scale"] == "1:100" && tpl.SetSetting(v1, "discipline", "Structure") && v1.settings["discipline"] == "Structure" && tpl.SetSetting(v1, "custom", "x") && tpl.SetSetting(v2, "scale", "1:75") && v2.settings["scale"] == "1:75",
                "view templates: a controlled setting cannot be changed (no drift); other settings can; a view without a template is free");
  std::vector<c2::ViewState*> all = {&v1, &v2, &v3};
  d8test::Check(tpl.UpdateTemplate("Plan 1:100", "scale", "1:200", all) && v1.settings["scale"] == "1:200" && v3.settings["scale"] == "1:200" && v2.settings["scale"] == "1:75" && tpl.UpdateTemplate("Plan 1:100", "discipline", "Mixed", all) && v1.settings["discipline"] == "Structure" && !tpl.UpdateTemplate("None", "scale", "1:1", all),
                "view templates: changing the template's scale reaches the views that use it only; its uncontrolled discipline reaches no view; an unknown template is refused");
  d8test::Check(tpl.Assign(v3, "") && v3.template_name.empty() && tpl.SetSetting(v3, "scale", "1:10") && tpl.UpdateTemplate("Plan 1:100", "scale", "1:300", all) && v3.settings["scale"] == "1:10" && v1.settings["scale"] == "1:300", "view templates: removing the template frees the view and it stops following");
  d8test::Check(tpl.Assign(v1, "Section") && v1.settings["scale"] == "1:20" && !tpl.SetSetting(v1, "scale", "1:5") && tpl.SetSetting(v1, "detail", "Coarse") && v1.settings["detail"] == "Coarse" && !tpl.Assign(v1, "Missing") && v1.template_name == "Section" && v1.settings["scale"] == "1:20",
                "view templates: another template takes over (scale 1:20, now controlled); the setting it does not control stays editable; an unknown template changes nothing");
}

// D8-REVIT-VIEW-0042: "Replace the view shown in a viewport with another compatible view from a searchable list while keeping the viewport at its center or view origin."
// Viewport of "Level 1 Plan": centre (10,20), view origin 2 left and 1 above the centre, so the origin is at (8,21). Swapping to "Level 3 Plan" (6 x 3, origin offset (-3,1.5)): kept at the centre it stays at (10,20); kept at the view
// origin the new centre is (8,21) - (-3,1.5) = (11,19.5), which puts the new view's origin at (8,21) again. The list offers the views of the same type that are not on a sheet: from Level 1 Plan, Level 2 Plan (already on a sheet),
// Section A, Level 3 Plan and Site Plan it offers Level 1 Plan, Level 3 Plan and Site Plan; searching "level" leaves two, "SITE" one, "zzz" none.
D8_EXTRA_TEST(Sq6CadSwapSheetView) {
  c2::SheetViewport vp{"Level 1 Plan", {10, 20}, {-2, 1}, 4, 2};
  const c2::ViewInfo next{"Level 3 Plan", "plan", false, 6, 3, {-3, 1.5}};
  const c2::SheetViewport kc = c2::SwapView(vp, next, false), ko = c2::SwapView(vp, next, true);
  d8test::Check(kc.view == "Level 3 Plan" && Near(kc.centre.x, 10) && Near(kc.centre.y, 20) && Near(kc.width, 6) && Near(kc.height, 3), "swap view: kept at the centre, the viewport stays at (10,20) and takes the new size");
  d8test::Check(Near(ko.centre.x, 11) && Near(ko.centre.y, 19.5) && Near(ko.centre.x + ko.origin_offset.x, 8) && Near(ko.centre.y + ko.origin_offset.y, 21) && Near(vp.centre.x, 10), "swap view: kept at the view origin, the new centre is (11,19.5) and the origin stays at (8,21); the old viewport is untouched");
  const std::vector<c2::ViewInfo> views = {{"Level 1 Plan", "plan", false, 4, 2, {}}, {"Level 2 Plan", "plan", true, 4, 2, {}}, {"Section A", "section", false, 4, 2, {}}, {"Level 3 Plan", "plan", false, 6, 3, {}}, {"Site Plan", "plan", false, 9, 9, {}}};
  d8test::Check(c2::CompatibleViews("plan", views, "") == std::vector<std::string>({"Level 1 Plan", "Level 3 Plan", "Site Plan"}) && c2::CompatibleViews("plan", views, "level") == std::vector<std::string>({"Level 1 Plan", "Level 3 Plan"}) &&
                    c2::CompatibleViews("plan", views, "SITE") == std::vector<std::string>({"Site Plan"}) && c2::CompatibleViews("plan", views, "zzz").empty() && c2::CompatibleViews("section", views, "") == std::vector<std::string>({"Section A"}),
                "swap view: the list holds views of the same type that are not on a sheet, filtered by the search text");
}

}  // namespace
