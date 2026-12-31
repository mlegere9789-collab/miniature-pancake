// Script runner of the UI settings family: executes the commands of a case against the kernel model and returns the transcript.
// The grammar and the expected transcripts are in tools/xo/family_harness/oracle_uisettings.py; nothing here computes an expectation.
#pragma once

#include <cstddef>
#include <cstdlib>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/uisettings_sq44.h"
#include "fam_harness.h"
#include "fam_uisettingsmodel_types.h"
#include "test_registry.h"

namespace fam_uisettingsmodel {

namespace us = dino8::kernel::uisettings;

inline std::vector<std::string> SplitOn(const std::string& s, char sep) {
  std::vector<std::string> out;
  std::size_t from = 0;
  for (;;) {
    const std::size_t at = s.find(sep, from);
    if (at == std::string::npos) {
      out.push_back(s.substr(from));
      return out;
    }
    out.push_back(s.substr(from, at - from));
    from = at + 1;
  }
}

// "~" is the empty text; \n is a line feed, \_ a space, \\ a backslash.
inline std::string Unescape(const std::string& tok) {
  if (tok == "~") return std::string();
  std::string out;
  for (std::size_t i = 0; i < tok.size(); ++i) {
    if (tok[i] == '\\' && i + 1 < tok.size()) {
      ++i;
      out += tok[i] == 'n' ? '\n' : tok[i] == '_' ? ' ' : '\\';
    } else {
      out += tok[i];
    }
  }
  return out;
}

inline std::string Escape(const std::string& s) {
  std::string out;
  for (char c : s) {
    if (c == '\\')
      out += "\\\\";
    else if (c == '\n')
      out += "\\n";
    else
      out += c;
  }
  return out;
}

inline bool IsSetup(const std::string& cmd) {
  return cmd.compare(0, 5, "decl_") == 0 || cmd == "keymap" || cmd == "workspace" || cmd == "contexts";
}

inline std::vector<std::string> Items(const std::string& s) { return s.empty() ? std::vector<std::string>() : SplitOn(s, ','); }

// Runs one command; the outcome carries the detail text of reads.
inline us::Outcome Dispatch(us::Model& m, const std::string& cmd, const std::vector<std::string>& a) {
  auto num = [&a](std::size_t i) { return std::strtod(a.at(i).c_str(), nullptr); };
  auto whole = [&a](std::size_t i) { return std::strtoll(a.at(i).c_str(), nullptr, 10); };
  auto flag = [&a](std::size_t i) { return a.at(i) == "1"; };
  using std::string;
  if (cmd == "decl_bool") return m.DeclareBool(a.at(0), flag(1));
  if (cmd == "decl_int") return m.DeclareInt(a.at(0), whole(1), whole(2), whole(3));
  if (cmd == "decl_float") return m.DeclareFloat(a.at(0), num(1), num(2), num(3));
  if (cmd == "decl_string") return m.DeclareString(a.at(0), static_cast<std::size_t>(whole(1)), a.at(2));
  if (cmd == "decl_enum") return m.DeclareEnum(a.at(0), Items(a.at(2)), static_cast<std::size_t>(whole(1)));
  if (cmd == "set_bool") return m.SetBool(a.at(0), flag(1));
  if (cmd == "set_int") return m.SetInt(a.at(0), whole(1));
  if (cmd == "set_float") return m.SetFloat(a.at(0), num(1));
  if (cmd == "set_string") return m.SetString(a.at(0), a.at(1));
  if (cmd == "set_enum") return m.SetEnum(a.at(0), a.at(1));
  if (cmd == "toggle") return m.Toggle(a.at(0));
  if (cmd == "cycle_int") return m.CycleInt(a.at(0), flag(1), flag(2));
  if (cmd == "cycle_enum") return m.CycleEnum(a.at(0), flag(1), flag(2));
  if (cmd == "scale_int") return m.ScaleInt(a.at(0), num(1));
  if (cmd == "scale_float") return m.ScaleFloat(a.at(0), num(1));
  if (cmd == "reset") return m.ResetToDefault(a.at(0));
  if (cmd == "unset") return m.Unset(a.at(0));
  if (cmd == "op_defaults") return m.OperatorDefaults(a.at(0));
  if (cmd == "get") return m.Describe(a.at(0));
  if (cmd == "isset") return m.IsSet(a.at(0));
  if (cmd == "keymap") return m.DefineKeymap(a.at(0));
  if (cmd == "factory") return m.DefineFactoryItem(a.at(0), a.at(1), a.at(2), a.at(3));
  if (cmd == "key_add") return m.KeyitemAdd(a.at(0), a.at(1), a.at(2), a.at(3));
  if (cmd == "key_remove") return m.KeyitemRemove(a.at(0), static_cast<int>(whole(1)));
  if (cmd == "key_edit") return m.KeyitemEdit(a.at(0), static_cast<int>(whole(1)), a.at(2), a.at(3));
  if (cmd == "key_restore") return m.KeyitemRestore(a.at(0), static_cast<int>(whole(1)));
  if (cmd == "map_restore") return m.KeymapRestore(a.at(0));
  if (cmd == "conflicts") return m.Conflicts(a.at(0));
  if (cmd == "list") return m.ListKeymap(a.at(0));
  if (cmd == "export") {
    us::Outcome o;
    o.ok = true;
    o.detail = m.ExportKeymaps();
    return o;
  }
  if (cmd == "import") return m.ImportKeymaps(a.at(0));
  if (cmd == "workspace") return m.DefineWorkspace(a.at(0));
  if (cmd == "ws_dup") return m.WorkspaceDuplicate(a.at(0));
  if (cmd == "ws_delete") return m.WorkspaceDelete(a.at(0));
  if (cmd == "ws_front") return m.WorkspaceToFront(a.at(0));
  if (cmd == "ws_back") return m.WorkspaceToBack(a.at(0));
  if (cmd == "ws_cycle") return m.WorkspaceCycle(flag(0));
  if (cmd == "screen_set") return m.ScreenSet(a.at(0));
  if (cmd == "pin_toggle") return m.ScenePinToggle(a.at(0));
  if (cmd == "status_set") return m.StatusTextSet(a.at(0));
  if (cmd == "status_get") {
    us::Outcome o;
    o.ok = true;
    o.detail = m.state().status_text;
    return o;
  }
  if (cmd == "ws_list") {
    us::Outcome o;
    o.ok = true;
    o.detail = m.ListWorkspaces();
    return o;
  }
  if (cmd == "contexts") return m.DefineContexts(Items(a.at(0)));
  if (cmd == "toggle_pin") return m.TogglePin();
  if (cmd == "ctx_cycle") return m.SpaceContextCycle(flag(0));
  if (cmd == "ctx_change") return m.ContextChange(a.at(0));
  if (cmd == "filter_start") return m.StartFilter(a.at(0));
  if (cmd == "filter_clear") return m.ClearFilter();
  if (cmd == "editor") {
    us::Outcome o;
    o.ok = true;
    o.detail = m.DescribeEditor();
    return o;
  }
  if (cmd == "undo") return m.Undo();
  if (cmd == "redo") return m.Redo();
  if (cmd == "depth") {
    us::Outcome o;
    o.ok = true;
    o.detail = std::to_string(m.UndoDepth()) + "/" + std::to_string(m.RedoDepth());
    return o;
  }
  throw std::logic_error("unknown command in the table: " + cmd);
}

inline std::string RunScript(const std::string& script) {
  us::Model model;
  std::string transcript;
  for (const std::string& line : SplitOn(script, '\n')) {
    const std::vector<std::string> words = SplitOn(line, ' ');
    std::vector<std::string> args;
    for (std::size_t i = 1; i < words.size(); ++i) args.push_back(Unescape(words[i]));
    const us::Outcome o = Dispatch(model, words[0], args);
    if (o.ok && IsSetup(words[0])) continue;
    if (!transcript.empty()) transcript += "\n";
    if (o.ok)
      transcript += o.detail.empty() ? "ok" : "ok " + Escape(o.detail);
    else
      transcript += "err " + Escape(o.message);
  }
  return transcript;
}

inline void CheckGroup(const char* row, const std::vector<Case>& cases, int group, const char* what) {
  for (const Case& c : cases) {
    if (c.group != group) continue;
    std::string got, diff;
    try {
      got = RunScript(c.script);
    } catch (const std::exception& e) {
      diff = std::string(": threw ") + e.what();
    }
    if (diff.empty() && got != c.expected) diff = ": transcript differs\n--- got\n" + got + "\n--- want\n" + c.expected;
    const std::string name = famh::Where(row, c.label, what) + diff;
    d8test::Check(diff.empty(), name.c_str());
  }
}

}  // namespace fam_uisettingsmodel
