#pragma once

// SQ12 drafting, macros and monitors (header only, namespace dino8::kernel::cad2d::sq12):
//  * a macro interpreter that suspends at a backslash for user input and treats a semicolon as Enter;
//  * DIESEL expressions inside macros ("$M=<expression>") and in menu item names (disabled and checked markers);
//  * a system variable monitor with preferred values.
// Written from the stated behaviour of each feature; no vendor code or text.

#include <cctype>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_expr.h"
#include "dino8/kernel/cad2d_sysvars.h"

namespace dino8::kernel::cad2d::sq12 {

// ===========================================================================================================================
// Macro interpreter. The macro text is scanned from left to right:
//   a semicolon is Enter (the text before it is sent first);
//   a backslash suspends the macro and waits for one input of the user; the macro resumes with the characters after the backslash;
//   after the command word SELECT a backslash waits for a complete selection instead: every input adds to the selection and an empty
//   input (Enter) ends it, then the macro resumes.
// Any other character is command text. Events are what the macro sent to the command line and what the user supplied.
struct MacroEvent {
  enum Kind { Text, Enter, Input, SelectionEnd };
  Kind kind = Text;
  std::string text;
  bool operator==(const MacroEvent& o) const { return kind == o.kind && text == o.text; }
};
class MacroRun {
 public:
  explicit MacroRun(const std::string& macro) : macro_(macro) { Advance(); }
  bool Waiting() const { return waiting_ != 0; }
  bool WaitingForSelection() const { return waiting_ == 2; }
  bool Finished() const { return waiting_ == 0 && pos_ >= macro_.size(); }
  const std::vector<MacroEvent>& Events() const { return events_; }
  // Gives the macro the user's input. Returns false (nothing happens) when the macro is not waiting.
  bool Provide(const std::string& input) {
    if (waiting_ == 0) return false;
    if (waiting_ == 2) {
      if (input.empty()) {
        events_.push_back({MacroEvent::SelectionEnd, ""});
        waiting_ = 0;
        Advance();
      } else {
        events_.push_back({MacroEvent::Input, input});
      }
      return true;
    }
    events_.push_back({MacroEvent::Input, input});
    waiting_ = 0;
    Advance();
    return true;
  }

 private:
  void Flush() {
    if (!pending_.empty()) events_.push_back({MacroEvent::Text, pending_});
    pending_.clear();
  }
  static std::string Word(const std::string& s) {
    std::string w;
    for (char c : s) w += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return w;
  }
  void Advance() {
    while (pos_ < macro_.size() && waiting_ == 0) {
      const char c = macro_[pos_++];
      if (c == ';') {
        Flush();
        events_.push_back({MacroEvent::Enter, ""});
      } else if (c == '\\') {
        Flush();
        const bool select = last_text_ == "SELECT" && !events_.empty() && events_.back().kind == MacroEvent::Enter;
        waiting_ = select ? 2 : 1;
      } else {
        pending_ += c;
        last_text_ = Word(pending_);
      }
    }
    if (waiting_ == 0) Flush();
  }
  std::string macro_, pending_, last_text_;
  size_t pos_ = 0;
  int waiting_ = 0;  // 0 running, 1 one input, 2 a selection
  std::vector<MacroEvent> events_;
};

// ===========================================================================================================================
// DIESEL in macros and menus.
struct MacroText {
  std::string text;
  bool ok = true;
};
// Replaces every "$M=<expression>" of a macro by the value of the DIESEL expression. The expression is the text after "$M=" up to the
// first space, semicolon or backslash outside brackets and quotes; the value is computed from the current state and the other text of
// the macro stays as it was (evaluation changes nothing and does not interrupt a command). Calls "$(...)" outside a "$M=" are plain text.
inline MacroText ExpandMacroDiesel(const std::string& macro, const DieselHost& host) {
  MacroText r;
  size_t i = 0;
  while (i < macro.size()) {
    if (macro.compare(i, 3, "$M=") == 0) {
      size_t j = i + 3;
      int depth = 0;
      bool quoted = false;
      while (j < macro.size()) {
        const char c = macro[j];
        if (c == '"') quoted = !quoted;
        else if (!quoted) {
          if (c == '(') ++depth;
          else if (c == ')') --depth;
          else if (depth <= 0 && (c == ' ' || c == ';' || c == '\\')) break;
        }
        ++j;
      }
      const DieselResult d = DieselEval(macro.substr(i + 3, j - (i + 3)), host);
      r.text += d.text;
      if (!d.ok) r.ok = false;
      i = j;
    } else {
      r.text += macro[i++];
    }
  }
  return r;
}
// A menu item name is evaluated each time the menu is shown. After the DIESEL calls are replaced, a leading "~" marks the item as disabled
// and a leading "!." as checked (either order, each once); the rest is the name shown.
struct MenuItemState {
  std::string text;
  bool enabled = true, checked = false, ok = true;
};
inline MenuItemState EvalMenuItem(const std::string& name, const DieselHost& host) {
  MenuItemState m;
  const DieselResult d = DieselEval(name, host);
  m.ok = d.ok;
  std::string t = d.text;
  bool tilde = false, check = false;
  for (;;) {
    if (!tilde && !t.empty() && t[0] == '~') { tilde = true; t.erase(0, 1); continue; }
    if (!check && t.compare(0, 2, "!.") == 0) { check = true; t.erase(0, 2); continue; }
    break;
  }
  m.enabled = !tilde;
  m.checked = check;
  m.text = t;
  return m;
}

// ===========================================================================================================================
// System variable monitor. A list of variables with the values the user prefers. SYSMON holds the notification level: 0 off, 1 the
// command line and the status bar, 2 the same and a balloon (default 1, other values refused).
struct MonitorAlert {
  std::string name, current, preferred;
  bool command_line = false, status_bar = false, balloon = false;
};
class SysMonitor {
 public:
  int Level() const { return level_; }
  bool SetLevel(int v) {
    if (v < 0 || v > 2) return false;
    level_ = v;
    return true;
  }
  // Adds a variable with its preferred value (text as typed); a variable that is already listed gets the new value. Refused for a name
  // that is not a variable and for a value the variable would not accept.
  bool Add(const std::string& name, const std::string& preferred) {
    const sv::Def* d = sv::Find(name);
    if (!d) return false;
    sv::Store scratch(false);
    if (scratch.SetInternal(name, preferred) != sv::Res::Ok) return false;
    const std::string key = Key(scratch, *d);
    for (Entry& e : entries_)
      if (e.name == d->name) { e.preferred = preferred; e.key = key; return true; }
    entries_.push_back({d->name, preferred, key});
    return true;
  }
  bool Remove(const std::string& name) {
    const std::string u = sv::Up(name);
    for (size_t i = 0; i < entries_.size(); ++i)
      if (entries_[i].name == u) { entries_.erase(entries_.begin() + static_cast<long>(i)); return true; }
    return false;
  }
  size_t Size() const { return entries_.size(); }
  // The variables whose value differs from the preferred one, in the order they were added; none when the level is 0.
  std::vector<MonitorAlert> Check(const sv::Store& s) const {
    std::vector<MonitorAlert> out;
    if (level_ == 0) return out;
    for (const Entry& e : entries_) {
      const sv::Def* d = sv::Find(e.name);
      const std::string now = Key(s, *d);
      if (now == e.key) continue;
      MonitorAlert a;
      a.name = e.name;
      a.current = now;
      a.preferred = e.key;
      a.command_line = true;
      a.status_bar = true;
      a.balloon = level_ == 2;
      out.push_back(a);
    }
    return out;
  }
  // Reset All: sets every listed variable to its preferred value; returns how many values were changed.
  int ResetAll(sv::Store& s) const {
    int changed = 0;
    for (const Entry& e : entries_) {
      const sv::Def* d = sv::Find(e.name);
      if (Key(s, *d) == e.key) continue;
      if (s.SetText(e.name, e.preferred) == sv::Res::Ok) ++changed;
    }
    return changed;
  }

 private:
  struct Entry {
    std::string name, preferred, key;
  };
  static std::string Key(const sv::Store& s, const sv::Def& d) {
    char b[96];
    if (d.type == sv::Type::Text) return s.Str(d.name);
    if (d.type == sv::Type::Point) {
      double x = 0, y = 0;
      s.GetPoint(d.name, x, y);
      std::snprintf(b, sizeof b, "%.12g,%.12g", x, y);
      return b;
    }
    std::snprintf(b, sizeof b, "%.12g", s.Num(d.name));
    return b;
  }
  int level_ = 1;
  std::vector<Entry> entries_;
};

}  // namespace dino8::kernel::cad2d::sq12
