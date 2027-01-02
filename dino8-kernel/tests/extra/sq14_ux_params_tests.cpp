// SQ14 ux squad: the layout of a parameter list (ux_params.h): groups, order, hiding, pinning, help text.
//
// Oracles: every expected listing is written out by hand from the plain meaning of the operation (the order a person arranging the list would see);
// the "same order in every dialog" clause is checked against a subsequence test written here.
#include <algorithm>
#include <string>
#include <vector>

#include "dino8/kernel/ux_params.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using Strings = std::vector<std::string>;

Strings Names(const std::vector<ParameterLayout::Row>& rows) {
  Strings v;
  for (const auto& r : rows) v.push_back(r.name);
  return v;
}

ParameterLayout Sample() {
  ParameterLayout p;
  p.AddGroup("Dimensions");
  p.AddGroup("Materials");
  p.AddParameter("Width", "Dimensions");
  p.AddParameter("Height", "Dimensions");
  p.AddParameter("Depth", "Dimensions");
  p.AddParameter("Finish", "Materials");
  p.AddParameter("Colour", "Materials");
  p.AddParameter("Notes", "Other");
  return p;
}

// True when `sub` appears in `full` in the same relative order.
bool IsSubsequence(const Strings& sub, const Strings& full) {
  size_t j = 0;
  for (const std::string& f : full) if (j < sub.size() && f == sub[j]) ++j;
  return j == sub.size();
}

// D8-REVIT-PAIN-0050: sort, group and pin properties, with the same order in every dialog.
D8_EXTRA_TEST(Sq14UxParamsSortGroupPinOrder) {
  ParameterLayout p = Sample();
  d8test::Check(Names(p.Display()) == Strings({"Notes", "Width", "Height", "Depth", "Finish", "Colour"}) && p.ParameterCount() == 6, "the list shows the groups in order (Other first, then Dimensions, Materials) and the parameters in the order they were added");
  // Sort one group.
  d8test::Check(p.SortGroup("Dimensions", true) && Names(p.Display()) == Strings({"Notes", "Depth", "Height", "Width", "Finish", "Colour"}), "sorting Dimensions ascending gives Depth, Height, Width; other groups keep their order");
  d8test::Check(p.SortGroup("dimensions", false) && Names(p.Display()) == Strings({"Notes", "Width", "Height", "Depth", "Finish", "Colour"}), "sorting descending gives Width, Height, Depth (group name in any letter case)");
  ParameterLayout cs;
  cs.AddParameter("beta", "Other");
  cs.AddParameter("Alpha", "Other");
  cs.AddParameter("alpha2", "Other");
  cs.AddParameter("Gamma", "Other");
  cs.SortGroup("Other", true);
  d8test::Check(Names(cs.Display()) == Strings({"Alpha", "alpha2", "beta", "Gamma"}), "sorting ignores letter case: Alpha, alpha2, beta, Gamma");
  d8test::Check(!p.SortGroup("Nope", true), "sorting an unknown group is refused");
  // Group: moving a parameter into a group appends it there.
  d8test::Check(p.SetGroup("Notes", "Materials") && Names(p.Display()) == Strings({"Width", "Height", "Depth", "Finish", "Colour", "Notes"}) && p.Display().back().group == "Materials" && !p.SetGroup("Notes", "Nope") && !p.SetGroup("Nope", "Materials"), "SetGroup moves Notes to the end of Materials; an unknown group or parameter is refused");
  // Pin: pinned first within the group, each part in the group's own order.
  d8test::Check(p.SetPinned("Colour", true) && Names(p.Display()) == Strings({"Width", "Height", "Depth", "Colour", "Finish", "Notes"}), "pinning Colour lists it first in Materials");
  d8test::Check(p.SetPinned("Notes", true) && Names(p.Display()) == Strings({"Width", "Height", "Depth", "Colour", "Notes", "Finish"}), "pinning Notes too lists the pinned ones first, in their own order: Colour, Notes, then Finish");
  const auto rows = p.Display();
  d8test::Check(rows[3].pinned && rows[4].pinned && !rows[5].pinned && !rows[0].pinned, "the listing says which rows are pinned");
  d8test::Check(p.SetPinned("Colour", false) && Names(p.Display()) == Strings({"Width", "Height", "Depth", "Notes", "Finish", "Colour"}), "unpinning Colour leaves Notes first in Materials, then Finish and Colour in their own order");
  // Consistent order: a dialog that shows a subset lists them in the same relative order, whatever order it asks in.
  p.SetPinned("Notes", false);
  const Strings full = Names(p.Display());
  const Strings ask1 = {"colour", "WIDTH", "Finish"};
  const Strings ask2 = {"Finish", "Colour", "Width"};
  const Strings sub1 = Names(p.Display(false, &ask1)), sub2 = Names(p.Display(false, &ask2));
  d8test::Check(sub1 == Strings({"Width", "Finish", "Colour"}) && sub1 == sub2 && IsSubsequence(sub1, full), "two dialogs asking for Colour, Width, Finish in different orders and letter cases both list Width, Finish, Colour: the order of the full list");
  // After a change every dialog follows.
  p.SetPinned("Colour", true);
  const Strings after_full = Names(p.Display());
  const Strings sub3 = Names(p.Display(false, &ask1));
  d8test::Check(sub3 == Strings({"Width", "Colour", "Finish"}) && IsSubsequence(sub3, after_full) && sub3 != sub1, "after pinning Colour both the full list and the dialog subset list Colour before Finish");
  // A dialog that asks only for a parameter that comes after unrequested ones still gets it; the first parameter of the list can be pinned and moved.
  const Strings only_depth = {"Depth"};
  d8test::Check(Names(p.Display(false, &only_depth)) == Strings({"Depth"}), "a dialog asking only for Depth (after Width and Height in its group) gets Depth");
  ParameterLayout f;
  f.AddGroup("G");
  f.AddParameter("p1", "Other");
  f.AddParameter("p2", "Other");
  d8test::Check(f.SetPinned("p1", true) && f.SetGroup("p1", "G") && Names(f.Display()) == Strings({"p2", "p1"}) && f.Display()[1].pinned && f.Display()[1].group == "G" && !f.SetPinned("nope", true) && !f.SetGroup("nope", "G"), "the first parameter of the layout can be pinned and moved to another group: p2 stays in Other, p1 (pinned) is in G");
  // Control: an unfiltered Display is not affected by an empty request list.
  const Strings none;
  d8test::Check(Names(p.Display(false, &none)).empty() && !Names(p.Display()).empty(), "a dialog that asks for no parameters lists none");
}

// D8-REVIT-REQ-0032: users define and order their own parameter groups.
D8_EXTRA_TEST(Sq14UxParamsUserGroups) {
  ParameterLayout p;
  d8test::Check(p.Groups() == Strings({"Other"}) && std::string(ParameterLayout::kDefaultGroup) == "Other", "a new layout has one group, Other");
  d8test::Check(p.AddGroup("Structure") && p.AddGroup("  Finishes ") && p.Groups() == Strings({"Other", "Structure", "Finishes"}), "new groups go to the end; blanks around a name are removed");
  d8test::Check(!p.AddGroup("") && !p.AddGroup("   ") && !p.AddGroup("structure") && !p.AddGroup("OTHER") && !p.AddGroup("a|b") && p.Groups().size() == 3, "an empty name, a repeat in another letter case (also of Other) and a name with | are refused");
  // Order.
  d8test::Check(p.MoveGroup("Finishes", 0) && p.Groups() == Strings({"Finishes", "Other", "Structure"}), "moving Finishes to 0 puts it first, the others keep their order");
  d8test::Check(p.MoveGroup("finishes", 2) && p.Groups() == Strings({"Other", "Structure", "Finishes"}) && p.MoveGroup("Other", 1) && p.Groups() == Strings({"Structure", "Other", "Finishes"}), "moving to 2 puts it last; Other can be moved too (any letter case in the name)");
  d8test::Check(!p.MoveGroup("Nope", 0) && !p.MoveGroup("Other", -1) && !p.MoveGroup("Other", 3) && p.Groups() == Strings({"Structure", "Other", "Finishes"}), "an unknown group or an index outside 0..2 is refused and changes nothing");
  // The listing follows the group order.
  p.AddParameter("Beam", "Structure");
  p.AddParameter("Column", "Structure");
  p.AddParameter("Paint", "Finishes");
  p.AddParameter("Misc", "Other");
  d8test::Check(Names(p.Display()) == Strings({"Beam", "Column", "Misc", "Paint"}) && p.Display()[0].group == "Structure" && p.Display()[2].group == "Other" && p.Display()[3].group == "Finishes", "the listing follows the group order Structure, Other, Finishes");
  p.MoveGroup("Finishes", 0);
  d8test::Check(Names(p.Display()) == Strings({"Paint", "Beam", "Column", "Misc"}), "moving Finishes first changes the listing at once");
  // Parameters need an existing group.
  d8test::Check(!p.AddParameter("Lost", "Nope") && !p.AddParameter("", "Other") && !p.AddParameter("beam", "Other") && !p.AddParameter("a|b", "Other") && p.ParameterCount() == 4 && p.AddParameter("  Slab ", "structure") && Names(p.Display()) == Strings({"Paint", "Beam", "Column", "Slab", "Misc"}), "a parameter needs an existing group and a new name (not a repeat in another letter case); the group name can be in any letter case");
  // Removing a group: its parameters go to the end of Other, in their order. The default group stays.
  d8test::Check(p.RemoveGroup("Structure") && p.Groups() == Strings({"Finishes", "Other"}) && Names(p.Display()) == Strings({"Paint", "Misc", "Beam", "Column", "Slab"}) && p.Display()[2].group == "Other", "removing Structure moves Beam, Column, Slab behind Misc in Other");
  d8test::Check(!p.RemoveGroup("Other") && !p.RemoveGroup("OTHER") && !p.RemoveGroup("Nope") && p.Groups() == Strings({"Finishes", "Other"}), "the default group and unknown groups cannot be removed");
  // An empty group is not listed.
  p.AddGroup("Empty");
  d8test::Check(p.Groups().size() == 3 && Names(p.Display()).size() == 5, "a group with no parameter adds no row");
  // Text round trip keeps the groups and their order.
  const std::string text = p.ToText();
  ParameterLayout back;
  d8test::Check(ParameterLayout::FromText(text, back) && back.Groups() == p.Groups() && Names(back.Display()) == Names(p.Display()) && back.ToText() == text, "the text reads back to the same groups, order and listing");
  d8test::Check(text.find("group=Finishes\ngroup=Other\ngroup=Empty\n") == 0, "the text lists the groups first, in their order");
  ParameterLayout keep = Sample();
  d8test::Check(!ParameterLayout::FromText("group=Other\ngroup=Other\n", keep) && !ParameterLayout::FromText("group=A\ngroup=A\n", keep) && !ParameterLayout::FromText("group=Other\nparam=P|Missing|0|0|\n", keep) && !ParameterLayout::FromText("group=Other\nparam=P|Other|2|0|\n", keep) && !ParameterLayout::FromText("group=Other\nparam=P|Other|0|0|\nparam=p|Other|0|0|\n", keep) && !ParameterLayout::FromText("group=Other\nbogus\n", keep) && !ParameterLayout::FromText("group=X\n", keep) && !ParameterLayout::FromText("group=Other\ngroup= A\n", keep) && !ParameterLayout::FromText("group=Other\nparam=|Other|0|0|\n", keep) && !ParameterLayout::FromText("group=Other\nparam= P|Other|0|0|\n", keep) && !ParameterLayout::FromText("group=Other\nparam=P|Other|0|2|\n", keep) && !ParameterLayout::FromText("group=Other\nparam=P|Other|0\n", keep) && keep.ParameterCount() == 6, "text with a repeated group or parameter, an unknown group, a bad flag, an unknown line, no default group, a name with blanks around it or too few fields is refused and leaves the layout alone");
  d8test::Check(ParameterLayout::FromText("group=Other\n\nparam=P|other|1|1|help\n", keep) && keep.ParameterCount() == 1 && keep.Display(true)[0].group == "Other" && keep.Display(true)[0].pinned && keep.Display(true)[0].help == "help" && keep.Display().empty(), "a good text loads (blank lines skipped, the group named in any letter case, hidden 1, pinned 1, help)");
}

// D8-REVIT-PAIN-0033: hide, group, order and annotate parameters.
D8_EXTRA_TEST(Sq14UxParamsHideOrderAnnotate) {
  ParameterLayout p = Sample();
  // Hide.
  d8test::Check(p.SetHidden("Height", true) && Names(p.Display()) == Strings({"Notes", "Width", "Depth", "Finish", "Colour"}) && p.ParameterCount() == 6, "a hidden parameter is left out of the listing but is still there");
  d8test::Check(Names(p.Display(true)) == Strings({"Notes", "Width", "Height", "Depth", "Finish", "Colour"}), "the listing with show-hidden has it back in its place");
  p.SetHidden("Finish", true);
  p.SetHidden("Colour", true);
  d8test::Check(Names(p.Display()) == Strings({"Notes", "Width", "Depth"}) && p.Display().size() == 3, "when every parameter of Materials is hidden the group adds no row");
  d8test::Check(p.SetHidden("height", false) && p.SetHidden("FINISH", false) && p.SetHidden("Colour", false) && Names(p.Display()) == Strings({"Notes", "Width", "Height", "Depth", "Finish", "Colour"}) && !p.SetHidden("Nope", true), "unhiding (any letter case) brings them back; an unknown parameter is refused");
  // The first parameter of a layout can be hidden and given help like any other.
  ParameterLayout one;
  one.AddParameter("first", "Other");
  one.AddParameter("second", "Other");
  d8test::Check(one.SetHidden("first", true) && Names(one.Display()) == Strings({"second"}) && Names(one.Display(true)) == Strings({"first", "second"}) && one.SetHelp("first", "h") && one.Help("first") == "h", "the first parameter can be hidden, listed with show-hidden and given help");
  // Hidden and pinned: hidden wins.
  p.SetPinned("Depth", true);
  p.SetHidden("Depth", true);
  d8test::Check(Names(p.Display()) == Strings({"Notes", "Width", "Height", "Finish", "Colour"}) && Names(p.Display(true))[1] == "Depth", "a hidden pinned parameter is not listed; with show-hidden it is first in its group");
  p.SetPinned("Depth", false);
  p.SetHidden("Depth", false);
  // Order inside a group.
  d8test::Check(p.MoveParameter("Depth", 0) && Names(p.Display()) == Strings({"Notes", "Depth", "Width", "Height", "Finish", "Colour"}), "moving Depth to 0 puts it first in Dimensions");
  d8test::Check(p.MoveParameter("Depth", 2) && Names(p.Display()) == Strings({"Notes", "Width", "Height", "Depth", "Finish", "Colour"}), "moving it to 2 puts it last in the group of three");
  d8test::Check(p.MoveParameter("Height", 0) && Names(p.Display()) == Strings({"Notes", "Height", "Width", "Depth", "Finish", "Colour"}) && p.MoveParameter("Height", 1) && Names(p.Display()) == Strings({"Notes", "Width", "Height", "Depth", "Finish", "Colour"}), "moving Height to 0 and back to 1 gives Height, Width, Depth and then Width, Height, Depth");
  d8test::Check(!p.MoveParameter("Depth", 3) && !p.MoveParameter("Depth", -1) && !p.MoveParameter("Nope", 0) && !p.MoveParameter("Finish", 2), "an index outside the parameter's own group (0..2 for Dimensions, 0..1 for Materials) or an unknown name is refused");
  // The order counts hidden parameters too.
  ParameterLayout h;
  h.AddParameter("a", "Other");
  h.AddParameter("b", "Other");
  h.AddParameter("c", "Other");
  h.SetHidden("b", true);
  h.MoveParameter("c", 1);
  d8test::Check(Names(h.Display(true)) == Strings({"a", "c", "b"}) && Names(h.Display()) == Strings({"a", "c"}), "positions count hidden parameters: c moved to 1 sits before the hidden b");
  // Annotate: inline help.
  d8test::Check(p.SetHelp("Width", "Overall width, mm") && p.Help("Width") == "Overall width, mm" && p.Help("width") == "Overall width, mm" && p.Help("Height").empty() && p.Help("Nope").empty() && !p.SetHelp("Nope", "x"), "help text is kept per parameter (name in any letter case); a parameter without help and an unknown one have none");
  const auto rows = p.Display();
  const auto it = std::find_if(rows.begin(), rows.end(), [](const auto& r) { return r.name == "Width"; });
  d8test::Check(it != rows.end() && it->help == "Overall width, mm" && std::find_if(rows.begin(), rows.end(), [](const auto& r) { return r.name == "Height"; })->help.empty(), "the listing carries the help of each row");
  p.SetHelp("Width", "two\nlines\r\nhere");
  d8test::Check(p.Help("Width") == "two lines  here", "a line break in help text becomes a blank (\\r\\n two blanks)");
  p.SetHelp("Width", "");
  d8test::Check(p.Help("Width").empty(), "help can be cleared");
  // Persistence.
  p.SetHelp("Colour", "a|b | c");
  p.SetHidden("Depth", true);
  p.SetPinned("Finish", true);
  const std::string text = p.ToText();
  ParameterLayout back;
  d8test::Check(ParameterLayout::FromText(text, back) && back.Help("Colour") == "a|b | c" && Names(back.Display(true)) == Names(p.Display(true)) && Names(back.Display()) == Names(p.Display()) && back.ToText() == text, "hidden, pinned and help (even with | inside) survive the text round trip");
}

}  // namespace
