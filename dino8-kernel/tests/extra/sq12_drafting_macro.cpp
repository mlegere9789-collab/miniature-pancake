// SQ12 drafting: the macro interpreter (D8-AUTOCAD-CMDLINE-0123), DIESEL in macros (D8-AUTOCAD-CMDLINE-0104), menu item states
// (D8-AUTOCAD-CMDLINE-0129) and the system variable monitor (D8-AUTOCAD-SYSVAR-0038); kernel header cad2d_sq12_macro.h. Expected values are
// worked out by hand in the comment above each test (from the rules of the row statements and from the DIESEL function definitions), never
// read back from the code under test.
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq12_macro.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace s12 = dino8::kernel::cad2d::sq12;
using E = s12::MacroEvent;

E T(const std::string& s) { return {E::Text, s}; }
E En() { return {E::Enter, ""}; }
E In(const std::string& s) { return {E::Input, s}; }
E SelEnd() { return {E::SelectionEnd, ""}; }

c2::DieselHost HostOf(std::map<std::string, std::string>& vars) {
  c2::DieselHost h;
  h.getvar = [&vars](const std::string& n, std::string& v) {
    const auto it = vars.find(n);
    if (it == vars.end()) return false;
    v = it->second;
    return true;
  };
  return h;
}

// D8-AUTOCAD-CMDLINE-0123: the macro interpreter suspends at a backslash for one user input (and for a whole selection after SELECT),
// treats a semicolon as Enter and resumes afterwards.
// Macro  LINE;\;\;   : "LINE" is sent, ; = Enter, \ waits; the user types 0,0; then ; = Enter, \ waits; the user types 5,5; ; = Enter.
//   events: LINE, Enter, 0,0, Enter, 5,5, Enter.
// Macro  SELECT;\;MOVE;P;\  : SELECT, Enter, then the backslash waits for a selection: each input adds to it, an empty input ends it; then
//   ; = Enter, MOVE, Enter, P, Enter and a last backslash that waits for one input.
// Macro  ZOOM;\  : the backslash after another command word takes exactly one input and then the macro is finished.
D8_EXTRA_TEST(Sq12DraftingMacroInterpreter) {
  {
    s12::MacroRun m("LINE;\\;\\;");
    d8test::Check(m.Waiting() && !m.WaitingForSelection() && !m.Finished() && m.Events() == std::vector<E>({T("LINE"), En()}), "LINE;\\ : LINE and Enter are sent, then the macro waits for one input");
    d8test::Check(m.Provide("0,0") && !m.WaitingForSelection() && m.Waiting() && m.Events() == std::vector<E>({T("LINE"), En(), In("0,0"), En()}), "the input is taken, Enter follows, the second backslash waits");
    d8test::Check(!m.Finished() && m.Provide("5,5") && !m.Waiting() && m.Finished() && m.Events() == std::vector<E>({T("LINE"), En(), In("0,0"), En(), In("5,5"), En()}), "the second input is taken, the final Enter is sent and the macro is finished");
    d8test::Check(!m.Provide("extra") && m.Events().size() == 6, "an input given to a finished macro is not taken");
  }
  {
    s12::MacroRun m("SELECT;\\;MOVE;P;\\");
    d8test::Check(m.Waiting() && m.WaitingForSelection() && m.Events() == std::vector<E>({T("SELECT"), En()}), "after SELECT; the backslash waits for a selection");
    d8test::Check(m.Provide("a") && m.Waiting() && m.WaitingForSelection() && m.Provide("b") && m.WaitingForSelection() && m.Events() == std::vector<E>({T("SELECT"), En(), In("a"), In("b")}), "each pick is taken and the macro keeps waiting");
    d8test::Check(m.Provide("") && m.Events() == std::vector<E>({T("SELECT"), En(), In("a"), In("b"), SelEnd(), En(), T("MOVE"), En(), T("P"), En()}) && m.Waiting() && !m.WaitingForSelection(), "an empty input ends the selection and the macro goes on to the last backslash, which takes one input");
    d8test::Check(m.Provide("") && m.Finished() && m.Events().back() == In(""), "an empty input is a valid single input");
  }
  {
    s12::MacroRun m("ZOOM;\\");
    d8test::Check(m.Waiting() && !m.Finished() && !m.WaitingForSelection() && m.Provide("W") && m.Finished() && m.Events() == std::vector<E>({T("ZOOM"), En(), In("W")}), "ZOOM;\\ takes one input and finishes");
  }
  {
    s12::MacroRun m("select;\\");
    d8test::Check(m.WaitingForSelection(), "SELECT is recognised in lower case");
    s12::MacroRun m2("SELECT\\");
    d8test::Check(m2.Waiting() && !m2.WaitingForSelection() && m2.Events() == std::vector<E>({T("SELECT")}), "without Enter between the word and the backslash this is a single input");
    s12::MacroRun m3("SELECTX;\\");
    s12::MacroRun m4("XSELECT;\\");
    d8test::Check(m3.Waiting() && !m3.WaitingForSelection() && m4.Waiting() && !m4.WaitingForSelection(), "another command word is not SELECT");
    s12::MacroRun m5("SELECT;ERASE;\\");
    d8test::Check(m5.Waiting() && !m5.WaitingForSelection(), "SELECT followed by another command: one input");
  }
  {
    s12::MacroRun m("\\\\");
    d8test::Check(m.Waiting() && m.Events().empty() && m.Provide("1") && m.Waiting() && m.Provide("2") && m.Finished() && m.Events() == std::vector<E>({In("1"), In("2")}), "two backslashes in a row take two inputs");
    s12::MacroRun p("CIRCLE 0,0 5");
    d8test::Check(p.Finished() && !p.Waiting() && p.Events() == std::vector<E>({T("CIRCLE 0,0 5")}) && !p.Provide("x"), "a macro without semicolon or backslash is one piece of text");
    s12::MacroRun e("");
    d8test::Check(e.Finished() && e.Events().empty(), "an empty macro does nothing");
    s12::MacroRun s(";;A;");
    d8test::Check(s.Finished() && s.Events() == std::vector<E>({En(), En(), T("A"), En()}), "semicolons are Enter each, also in a row");
  }
}

// D8-AUTOCAD-CMDLINE-0104: inside a macro "$M=<expression>" is replaced by the value of the DIESEL expression computed from the current state
// (here cvport, userr1 and the text variable name); the expression ends at a space, semicolon or backslash outside brackets and quotes; text
// around it stays; "$(...)" outside "$M=" is not evaluated.
// By hand: $(eq,1,1) = 1 so $(if,1,MSPACE,PSPACE) = MSPACE; with cvport 2, $(eq,2,1) = 0 so the else branch PSPACE; $(*,3.5,2) = 7;
// $(+,1,2) = 3 and $(+,3,4) = 7; $(upper,abc) = ABC.
D8_EXTRA_TEST(Sq12DraftingMacroDiesel) {
  std::map<std::string, std::string> vars = {{"cvport", "1"}, {"userr1", "3.5"}, {"name", "abc"}};
  const c2::DieselHost host = HostOf(vars);
  const std::string toggle = "$M=$(if,$(eq,$(getvar,cvport),1),MSPACE,PSPACE)";
  d8test::Check(s12::ExpandMacroDiesel(toggle, host).text == "MSPACE" && s12::ExpandMacroDiesel(toggle, host).ok, "cvport 1: the toggle gives MSPACE");
  vars["cvport"] = "2";
  d8test::Check(s12::ExpandMacroDiesel(toggle, host).text == "PSPACE", "cvport 2: the same macro now gives PSPACE (evaluated from the current state each time)");
  d8test::Check(s12::ExpandMacroDiesel("^C^C" + toggle + ";ZOOM;E", host).text == "^C^CPSPACE;ZOOM;E", "the expression ends at the semicolon, the text before and after stays");
  d8test::Check(s12::ExpandMacroDiesel("CIRCLE;0,0;$M=$(*,$(getvar,userr1),2)", host).text == "CIRCLE;0,0;7", "a computed value: 3.5 x 2 = 7");
  d8test::Check(s12::ExpandMacroDiesel("$M=$(+,1,2) $M=$(+,3,4)", host).text == "3 7", "two expressions separated by a space");
  d8test::Check(s12::ExpandMacroDiesel("$M=$(+,1,2)\\", host).text == "3\\" && s12::ExpandMacroDiesel("A;$M=$(upper,$(getvar,name));B", host).text == "A;ABC;B", "a backslash also ends the expression; a nested call");
  d8test::Check(s12::ExpandMacroDiesel("$M=$(+,1,2);$(+,3,4)", host).text == "3;$(+,3,4)" && s12::ExpandMacroDiesel("$M=$(+,1,2) $(+,3,4)", host).text == "3 $(+,3,4)" && s12::ExpandMacroDiesel("$M=$(+,1,2)\\$(+,3,4)", host).text == "3\\$(+,3,4)",
                "the expression stops at the semicolon, the space and the backslash: a $() call after them is plain text");
  d8test::Check(s12::ExpandMacroDiesel("$M=$(if,1,two words,x) next", host).text == "two words next" && s12::ExpandMacroDiesel("$M=$(if,1,a;b,c);d", host).text == "a;b;d" && s12::ExpandMacroDiesel("$M=$(if,0,x,a\\b)", host).text == "a\\b",
                "a space, semicolon or backslash inside the brackets does not end the expression");
  d8test::Check(s12::ExpandMacroDiesel("ABC$(+,1,2)", host).text == "ABC$(+,1,2)" && s12::ExpandMacroDiesel("$(+,1,2)", host).text == "$(+,1,2)", "a $() call outside $M= is plain text");
  d8test::Check(s12::ExpandMacroDiesel("", host).text.empty() && s12::ExpandMacroDiesel("LINE;1,1", host).text == "LINE;1,1" && s12::ExpandMacroDiesel("$M", host).text == "$M" && s12::ExpandMacroDiesel("$M:1", host).text == "$M:1", "text without $M= is unchanged");
  d8test::Check(s12::ExpandMacroDiesel("$M=$(eq,\");\",\");\")", host).text == "1" && s12::ExpandMacroDiesel("$M=$(eq,\");\",\"x\")", host).text == "0", "a quoted bracket and semicolon do not end the expression");
  const s12::MacroText bad = s12::ExpandMacroDiesel("A;$M=$(foo,1);B", host);
  d8test::Check(!bad.ok && bad.text == "A;$?;B", "an expression that fails gives $? and the macro text is marked not ok");
  const std::map<std::string, std::string> before = vars;
  s12::ExpandMacroDiesel(toggle, host);
  d8test::Check(vars == before, "evaluating changes nothing in the state");
  d8test::Check(s12::ExpandMacroDiesel("$M=", host).text.empty() && s12::ExpandMacroDiesel("$M=;X", host).text == ";X", "an empty expression gives nothing");
  // the expression ends at the FIRST space, semicolon or backslash even when that is its first character: the call after it stays text
  d8test::Check(s12::ExpandMacroDiesel("$M= $(+,1,2)", host).text == " $(+,1,2)" && s12::ExpandMacroDiesel("$M=;$(+,1,2)", host).text == ";$(+,1,2)" && s12::ExpandMacroDiesel("$M=\\$(+,1,2)", host).text == "\\$(+,1,2)",
                "a separator right after $M= gives an empty expression and the rest stays text");
}

// D8-AUTOCAD-CMDLINE-0129: a menu item name is evaluated each time the menu is shown; after the DIESEL calls are replaced a leading "~"
// marks the item disabled and a leading "!." marks it checked (either order, each once). By hand: with cmdactive 0 the call
// $(if,0,~) gives the empty string (no else branch), so the name is Move; with cmdactive 1 it is ~Move: disabled item "Move".
D8_EXTRA_TEST(Sq12DraftingMenuItemStates) {
  std::map<std::string, std::string> vars = {{"cmdactive", "0"}, {"orthomode", "1"}};
  const c2::DieselHost host = HostOf(vars);
  const std::string label = "$(if,$(getvar,cmdactive),~)Move";
  s12::MenuItemState m = s12::EvalMenuItem(label, host);
  d8test::Check(m.ok && m.enabled && !m.checked && m.text == "Move", "no command active: Move is enabled");
  vars["cmdactive"] = "1";
  m = s12::EvalMenuItem(label, host);
  d8test::Check(m.ok && !m.enabled && !m.checked && m.text == "Move", "a command is active: the same name is disabled, evaluated again from the new state");
  m = s12::EvalMenuItem("$(if,$(getvar,orthomode),!.)Ortho", host);
  d8test::Check(m.enabled && m.checked && m.text == "Ortho", "orthomode 1: the item is checked");
  vars["orthomode"] = "0";
  m = s12::EvalMenuItem("$(if,$(getvar,orthomode),!.)Ortho", host);
  d8test::Check(m.enabled && !m.checked && m.text == "Ortho", "orthomode 0: not checked");
  m = s12::EvalMenuItem("~!.Both", host);
  d8test::Check(!m.enabled && m.checked && m.text == "Both", "~!. : disabled and checked");
  m = s12::EvalMenuItem("!.~Both", host);
  d8test::Check(!m.enabled && m.checked && m.text == "Both", "!.~ : disabled and checked, the other order");
  m = s12::EvalMenuItem("Plain item", host);
  d8test::Check(m.ok && m.enabled && !m.checked && m.text == "Plain item", "a plain name is enabled and not checked");
  m = s12::EvalMenuItem("Save~As !.x", host);
  d8test::Check(m.enabled && !m.checked && m.text == "Save~As !.x", "markers that are not at the start are part of the name");
  m = s12::EvalMenuItem("~~X", host);
  d8test::Check(!m.enabled && m.text == "~X", "a second tilde stays in the name");
  m = s12::EvalMenuItem("!.!.X", host);
  d8test::Check(m.checked && m.text == "!.X", "a second check marker stays in the name");
  m = s12::EvalMenuItem("~", host);
  d8test::Check(!m.enabled && m.text.empty(), "a tilde alone gives a disabled item with no name");
  m = s12::EvalMenuItem("$(foo)Item", host);
  d8test::Check(!m.ok && m.text == "$?Item" && m.enabled, "a failing call gives $? in the name and is reported");
  m = s12::EvalMenuItem("$(if,$(getvar,cmdactive),~)!.Both2", host);
  d8test::Check(!m.enabled && m.checked && m.text == "Both2", "a marker produced by DIESEL followed by a written marker");
}

// D8-AUTOCAD-SYSVAR-0038: the monitor holds a list of variables with preferred values. Defaults of the variables used: FILLETRAD 0,
// OSMODE 4133, CELTYPE BYLAYER, LASTPOINT 0,0, DWGTITLED 0 (read-only). SYSMON: 0 off, 1 command line and status bar, 2 also a balloon;
// default 1. A value differs when it is not equal as a number (0.0 equals 0), a point (both coordinates) or text.
D8_EXTRA_TEST(Sq12DraftingSysvarMonitor) {
  s12::SysMonitor mon;
  d8test::Check(mon.Level() == 1, "SYSMON starts at 1");
  d8test::Check(mon.SetLevel(0) && mon.Level() == 0 && mon.SetLevel(2) && mon.Level() == 2 && mon.SetLevel(1) && mon.Level() == 1, "levels 0, 2 and 1 are accepted");
  d8test::Check(!mon.SetLevel(3) && !mon.SetLevel(-1) && mon.Level() == 1, "3 and -1 are refused and the level stays");
  c2::sv::Store s(false);
  d8test::Check(!mon.Add("NOSUCHVARIABLE", "1") && !mon.Add("OSMODE", "abc") && !mon.Add("OSMODE", "99999") && !mon.Add("FILLETRAD", "-1") && mon.Size() == 0, "an unknown variable and values the variable would refuse are not added");
  d8test::Check(mon.Add("FILLETRAD", "0.0") && mon.Add("osmode", "4133") && mon.Add("CELTYPE", "BYLAYER") && mon.Add("LASTPOINT", "0,0") && mon.Size() == 4, "four variables with their default values");
  d8test::Check(mon.Check(s).empty(), "all at their preferred values: nothing to report (0.0 equals 0)");
  s.SetText("FILLETRAD", "2");
  std::vector<s12::MonitorAlert> a = mon.Check(s);
  d8test::Check(a.size() == 1 && a[0].name == "FILLETRAD" && a[0].current == "2" && a[0].preferred == "0" && a[0].command_line && a[0].status_bar && !a[0].balloon, "FILLETRAD 2 against 0: one alert on the command line and status bar, no balloon at level 1");
  mon.SetLevel(2);
  a = mon.Check(s);
  d8test::Check(a.size() == 1 && a[0].command_line && a[0].status_bar && a[0].balloon, "level 2 adds the balloon");
  mon.SetLevel(0);
  d8test::Check(mon.Check(s).empty(), "level 0: no notification");
  mon.SetLevel(1);
  s.SetText("CELTYPE", "DASHED");
  s.SetText("LASTPOINT", "0,3");
  s.SetText("OSMODE", "1");
  a = mon.Check(s);
  d8test::Check(a.size() == 4 && a[0].name == "FILLETRAD" && a[1].name == "OSMODE" && a[1].current == "1" && a[1].preferred == "4133" && a[2].name == "CELTYPE" && a[2].current == "DASHED" && a[2].preferred == "BYLAYER" &&
                    a[3].name == "LASTPOINT" && a[3].current == "0,3" && a[3].preferred == "0,0",
                "four differences in the order the variables were added, numbers, text and a point (a change of Y alone counts)");
  d8test::Check(mon.Add("FILLETRAD", "2") && mon.Size() == 4 && mon.Check(s).size() == 3, "adding a listed variable again replaces its preferred value (FILLETRAD 2 now matches)");
  d8test::Check(mon.ResetAll(s) == 3 && mon.Check(s).empty() && s.Num("OSMODE") == 4133 && s.Str("CELTYPE") == "BYLAYER" && s.Num("FILLETRAD") == 2, "Reset All restores the three differing values and reports 3");
  d8test::Check(mon.ResetAll(s) == 0, "a second Reset All changes nothing");
  d8test::Check(mon.Remove("celtype") && !mon.Remove("CELTYPE") && mon.Size() == 3, "a variable can be removed from the list once");
  s.SetText("CELTYPE", "HIDDEN");
  d8test::Check(mon.Check(s).empty(), "a removed variable is no longer watched");
  // a read-only variable can be watched but not reset
  d8test::Check(mon.Add("DWGTITLED", "0") && mon.Check(s).empty(), "DWGTITLED preferred 0 equals its value");
  s.SetInternal("DWGTITLED", "1");
  d8test::Check(mon.Check(s).size() == 1 && mon.ResetAll(s) == 0 && mon.Check(s).size() == 1, "a read-only variable is reported but Reset All cannot change it");
  // removing the last and the first entry of the list
  d8test::Check(mon.Size() == 4 && mon.Remove("DWGTITLED") && mon.Size() == 3 && mon.Check(s).empty(), "the last entry (DWGTITLED) is removed and no longer reported");
  s.SetText("FILLETRAD", "7");
  d8test::Check(mon.Check(s).size() == 1 && mon.Remove("FILLETRAD") && mon.Size() == 2 && mon.Check(s).empty() && !mon.Remove("FILLETRAD"), "the first entry (FILLETRAD) is removed and no longer reported");
  s.SetText("OSMODE", "2");
  d8test::Check(mon.Check(s).size() == 1 && mon.Check(s)[0].name == "OSMODE", "the entries that are left are still watched");
}

}  // namespace
