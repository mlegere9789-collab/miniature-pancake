#pragma once

// Workspace layout model (header only, namespace dino8::kernel::workspacelayout_censuseightynine).
// A layout holds tabs, panels, toolbars and palettes. Each item has a kind, a name, an optional parent (the tab or palette a panel sits
// in), an ordered list of button names and a shown/hidden switch. The ribbon also has one minimize state. Every change goes through a
// checked entry point that refuses bad input with a message naming the item and leaves the layout as it was; each change that alters
// the layout is journaled so Undo and Redo walk it back and forth. Save writes one "key=value" line per field in a fixed order and
// Load reads such text back, counting the lines it could not apply.

#include <cctype>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::workspacelayout_censuseightynine {

enum class Kind { Tab = 0, Panel = 1, Toolbar = 2, Palette = 3 };
enum class Minimize { Full = 0, Tabs = 1, PanelTitles = 2, PanelButtons = 3 };

constexpr std::size_t kMaxButtons = 40;
constexpr std::size_t kMaxButtonName = 32;

struct Item {
  Kind kind = Kind::Tab;
  std::string name;
  std::string parent;
  std::vector<std::string> buttons;
  bool visible = true;
};

struct Outcome {
  bool ok = true;
  std::string message;
};

inline const char* KindWord(Kind k) {
  switch (k) {
    case Kind::Tab: return "tab";
    case Kind::Panel: return "panel";
    case Kind::Toolbar: return "toolbar";
    default: return "palette";
  }
}

inline const char* MinimizeWord(Minimize m) {
  switch (m) {
    case Minimize::Full: return "full";
    case Minimize::Tabs: return "tabs";
    case Minimize::PanelTitles: return "panel_titles";
    default: return "panel_buttons";
  }
}

inline std::string Trim(const std::string& s) {
  std::size_t a = 0, b = s.size();
  while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) --b;
  return s.substr(a, b - a);
}

inline std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

inline bool ReadSwitch(const std::string& text, bool* v) {
  const std::string t = Lower(Trim(text));
  if (t == "true" || t == "1" || t == "on") {
    *v = true;
    return true;
  }
  if (t == "false" || t == "0" || t == "off") {
    *v = false;
    return true;
  }
  return false;
}

inline bool ReadMinimize(const std::string& text, Minimize* m) {
  const std::string t = Lower(Trim(text));
  for (int i = 0; i < 4; ++i) {
    if (t == MinimizeWord(static_cast<Minimize>(i))) {
      *m = static_cast<Minimize>(i);
      return true;
    }
  }
  return false;
}

inline bool ValidButtonName(const std::string& s) {
  if (s.empty() || s.size() > kMaxButtonName) return false;
  if (s != Trim(s)) return false;
  return s.find(',') == std::string::npos && s.find('\n') == std::string::npos && s.find('\r') == std::string::npos &&
         s.find('=') == std::string::npos;
}

inline Item MkItem(Kind k, const char* name, const char* parent, std::vector<std::string> buttons) {
  Item it;
  it.kind = k;
  it.name = name;
  it.parent = parent;
  it.buttons = std::move(buttons);
  return it;
}

// The declared layout: the tabs, panels, toolbars and palettes this model starts with.
inline std::vector<Item> DeclaredItems() {
  const Kind T = Kind::Tab, P = Kind::Panel, B = Kind::Toolbar, L = Kind::Palette;
  return {
      MkItem(T, "Architecture", "", {}),
      MkItem(T, "Structure", "", {}),
      MkItem(T, "Steel", "", {}),
      MkItem(T, "Precast", "", {}),
      MkItem(T, "Systems", "", {}),
      MkItem(T, "Insert", "", {}),
      MkItem(T, "Annotate", "", {}),
      MkItem(T, "Analyze", "", {}),
      MkItem(T, "Massing & Site", "", {}),
      MkItem(T, "Collaborate", "", {}),
      MkItem(T, "Manage", "", {}),
      MkItem(T, "Modify", "", {}),
      MkItem(T, "Docs", "", {}),
      MkItem(T, "Concrete Detailing", "", {}),
      MkItem(P, "Properties", "Modify", {"properties", "type_properties"}),
      MkItem(P, "Clipboard", "Modify", {"paste", "copy", "cut"}),
      MkItem(P, "Geometry", "Modify", {"join", "cut_geometry"}),
      MkItem(P, "Modify", "Modify", {"move", "copy", "rotate", "mirror", "trim", "offset"}),
      MkItem(P, "View", "Modify", {"hide", "override"}),
      MkItem(P, "Measure", "Modify", {"measure_between", "measure_chain"}),
      MkItem(P, "Mode", "Modify", {"finish", "cancel"}),
      MkItem(P, "Draw", "Modify", {"line", "rectangle", "circle", "arc"}),
      MkItem(P, "Build", "Architecture", {"wall", "door", "window", "column", "floor", "roof", "ceiling"}),
      MkItem(P, "Circulation", "Architecture", {"stair", "ramp", "railing"}),
      MkItem(P, "Model", "Architecture", {"model_text", "model_line", "group"}),
      MkItem(P, "Room & Area", "Architecture", {"room", "area", "tag_room"}),
      MkItem(P, "Datum", "Architecture", {"level", "grid", "reference_plane"}),
      MkItem(P, "Foundation", "Structure", {"wall_foundation", "isolated", "slab"}),
      MkItem(P, "Dimension", "Annotate", {"aligned", "linear", "angular", "radial"}),
      MkItem(P, "Detail", "Annotate", {"detail_line", "region", "component"}),
      MkItem(P, "Tag", "Annotate", {"tag_by_category", "tag_all"}),
      MkItem(P, "Text", "Annotate", {"text", "spell_check"}),
      MkItem(B, "Getting Started", "", {"select", "line", "rectangle", "push_pull", "orbit", "zoom"}),
      MkItem(B, "Large Tool Set", "", {"select", "make_component", "paint", "erase", "line", "rectangle", "arc", "move", "rotate", "push_pull", "tape", "orbit", "pan", "zoom"}),
      MkItem(B, "Standard", "", {"new", "open", "save", "cut", "copy", "paste", "erase", "undo", "redo", "print"}),
      MkItem(B, "Principal", "", {"select", "make_component", "paint", "erase"}),
      MkItem(B, "Drawing", "", {"line", "rectangle", "circle", "arc", "freehand"}),
      MkItem(B, "Edit", "", {"move", "push_pull", "rotate", "follow_me", "scale", "offset"}),
      MkItem(B, "Construction", "", {"tape", "protractor", "axes", "dimensions", "text"}),
      MkItem(B, "Camera", "", {"orbit", "pan", "zoom", "zoom_window", "previous_view", "next_view", "zoom_extents"}),
      MkItem(B, "Walkthrough", "", {"position_camera", "walk", "look_around"}),
      MkItem(B, "Sections", "", {"section_plane", "display_planes", "display_cuts", "display_fill"}),
      MkItem(B, "Styles", "", {"wireframe", "hidden_line", "shaded", "textured", "monochrome"}),
      MkItem(B, "Views", "", {"iso", "top", "front", "right", "back", "left"}),
      MkItem(B, "Layers", "", {"tag_selector"}),
      MkItem(B, "Tags", "", {"active_tag", "tags_dialog"}),
      MkItem(B, "Sandbox", "", {"from_contours", "from_scratch", "smoove", "stamp", "drape", "add_detail", "flip_edge"}),
      MkItem(B, "Dynamic Components", "", {"interact", "options", "attributes"}),
      MkItem(B, "Warehouse", "", {"get_models", "share_model", "share_component", "extension_store"}),
      MkItem(B, "Location", "", {"add_location", "toggle_terrain"}),
      MkItem(B, "Standard Row", "", {"new", "open", "save", "undo", "redo", "print"}),
      MkItem(L, "Tool Box", "", {"select", "wall", "slab", "column", "beam", "door", "window"}),
      MkItem(L, "Tool Settings", "", {}),
      MkItem(P, "Geometry and Positioning", "Tool Settings", {"size", "position", "story_link"}),
      MkItem(P, "Floor Plan and Section", "Tool Settings", {"display_2d", "pens", "fills"}),
      MkItem(P, "Listing and Labeling", "Tool Settings", {"id", "layer", "structural_role"}),
      MkItem(P, "Parameters", "Tool Settings", {"parameter_list"}),
  };
}

inline std::string Key(Kind k, const std::string& name) { return std::string(KindWord(k)) + "." + name; }

class Layout {
 public:
  Layout() : items_(DeclaredItems()) {}

  const std::vector<Item>& Items() const { return items_; }
  Minimize minimize() const { return minimize_; }
  std::size_t UndoDepth() const { return undo_.size(); }
  std::size_t RedoDepth() const { return redo_.size(); }

  const Item* Find(Kind k, const std::string& name) const {
    for (const Item& it : items_)
      if (it.kind == k && it.name == name) return &it;
    return nullptr;
  }

  std::vector<std::string> Children(const std::string& parent) const {
    std::vector<std::string> out;
    for (const Item& it : items_)
      if (it.kind == Kind::Panel && it.parent == parent) out.push_back(it.name);
    return out;
  }

  Outcome SetVisible(Kind k, const std::string& name, const std::string& text) {
    Item* it = Lookup(k, name);
    if (!it) return Missing(k, name);
    bool v = true;
    if (!ReadSwitch(text, &v)) return Refuse(Key(k, name) + ".visible needs true, false, 1, 0, on or off");
    const std::string before = Save();
    it->visible = v;
    Commit(before);
    return Outcome{};
  }

  Outcome AddButton(Kind k, const std::string& name, const std::string& button, int pos) {
    Item* it = Lookup(k, name);
    if (!it) return Missing(k, name);
    if (k == Kind::Tab) return Refuse(Key(k, name) + " holds panels, not buttons");
    if (!ValidButtonName(button)) return Refuse("button name must be 1 to 32 characters without commas, equal signs, line breaks or outer blanks");
    for (const std::string& b : it->buttons)
      if (b == button) return Refuse(Key(k, name) + " already has button " + button);
    if (it->buttons.size() >= kMaxButtons) return Refuse(Key(k, name) + " cannot hold more than 40 buttons");
    const int n = static_cast<int>(it->buttons.size());
    if (pos < -1 || pos > n) return Refuse("position " + std::to_string(pos) + " is outside -1 to " + std::to_string(n));
    const std::string before = Save();
    if (pos == -1) pos = n;
    it->buttons.insert(it->buttons.begin() + pos, button);
    Commit(before);
    return Outcome{};
  }

  Outcome RemoveButton(Kind k, const std::string& name, const std::string& button) {
    Item* it = Lookup(k, name);
    if (!it) return Missing(k, name);
    if (k == Kind::Tab) return Refuse(Key(k, name) + " holds panels, not buttons");
    for (std::size_t i = 0; i < it->buttons.size(); ++i) {
      if (it->buttons[i] == button) {
        const std::string before = Save();
        it->buttons.erase(it->buttons.begin() + static_cast<std::ptrdiff_t>(i));
        Commit(before);
        return Outcome{};
      }
    }
    return Refuse(Key(k, name) + " has no button " + button);
  }

  Outcome MoveButton(Kind k, const std::string& name, int from, int to) {
    Item* it = Lookup(k, name);
    if (!it) return Missing(k, name);
    if (k == Kind::Tab) return Refuse(Key(k, name) + " holds panels, not buttons");
    const int n = static_cast<int>(it->buttons.size());
    if (from < 0 || from >= n || to < 0 || to >= n) return Refuse("move positions must be from 0 to " + std::to_string(n - 1));
    const std::string before = Save();
    const std::string b = it->buttons[static_cast<std::size_t>(from)];
    it->buttons.erase(it->buttons.begin() + from);
    it->buttons.insert(it->buttons.begin() + to, b);
    Commit(before);
    return Outcome{};
  }

  Outcome SetMinimize(const std::string& text) {
    Minimize m = Minimize::Full;
    if (!ReadMinimize(text, &m)) return Refuse("ribbon.minimize needs full, tabs, panel_titles or panel_buttons");
    const std::string before = Save();
    minimize_ = m;
    Commit(before);
    return Outcome{};
  }

  Outcome CycleMinimize() {
    const std::string before = Save();
    minimize_ = static_cast<Minimize>((static_cast<int>(minimize_) + 1) % 4);
    Commit(before);
    return Outcome{};
  }

  Outcome Reset() {
    const std::string before = Save();
    Declare();
    Commit(before);
    return Outcome{};
  }

  bool Undo() {
    if (undo_.empty()) return false;
    const std::string now = Save();
    const std::string back = undo_.back();
    undo_.pop_back();
    Apply(back);
    redo_.push_back(now);
    return true;
  }

  bool Redo() {
    if (redo_.empty()) return false;
    const std::string now = Save();
    const std::string fwd = redo_.back();
    redo_.pop_back();
    Apply(fwd);
    undo_.push_back(now);
    return true;
  }

  std::string Save() const {
    std::string s = std::string("ribbon.minimize=") + MinimizeWord(minimize_) + "\n";
    for (const Item& it : items_) {
      const std::string key = Key(it.kind, it.name);
      s += key + ".visible=" + (it.visible ? "true" : "false") + "\n";
      s += key + ".buttons=";
      for (std::size_t i = 0; i < it.buttons.size(); ++i) {
        if (i) s += ",";
        s += it.buttons[i];
      }
      s += "\n";
    }
    return s;
  }

  // Replaces the layout by the declared one and applies every line of the text that is valid; returns the number of lines not applied.
  // The journal is cleared.
  int Load(const std::string& text) {
    undo_.clear();
    redo_.clear();
    return Apply(text);
  }

 private:
  std::vector<Item> items_;
  Minimize minimize_ = Minimize::Full;
  std::vector<std::string> undo_, redo_;

  void Declare() {
    items_ = DeclaredItems();
    minimize_ = Minimize::Full;
  }

  Item* Lookup(Kind k, const std::string& name) {
    for (Item& it : items_)
      if (it.kind == k && it.name == name) return &it;
    return nullptr;
  }

  static Outcome Refuse(const std::string& why) { return Outcome{false, "workspace: " + why}; }
  static Outcome Missing(Kind k, const std::string& name) { return Refuse(std::string("no ") + KindWord(k) + " named " + name); }

  void Commit(const std::string& before) {
    if (Save() == before) return;
    undo_.push_back(before);
    redo_.clear();
  }

  static bool ReadButtons(const std::string& v, std::vector<std::string>* out) {
    out->clear();
    if (v.empty()) return true;
    std::size_t a = 0;
    while (true) {
      const std::size_t c = v.find(',', a);
      const std::string part = v.substr(a, c == std::string::npos ? std::string::npos : c - a);
      if (!ValidButtonName(part)) return false;
      for (const std::string& b : *out)
        if (b == part) return false;
      out->push_back(part);
      if (c == std::string::npos) break;
      a = c + 1;
    }
    return out->size() <= kMaxButtons;
  }

  bool ApplyLine(const std::string& line) {
    const std::size_t eq = line.find('=');
    if (eq == std::string::npos) return false;
    const std::string key = line.substr(0, eq), val = line.substr(eq + 1);
    if (key == "ribbon.minimize") return ReadMinimize(val, &minimize_);
    const std::size_t dot = key.rfind('.');
    const std::size_t first = key.find('.');
    if (dot == std::string::npos || first == dot) return false;
    const std::string field = key.substr(dot + 1), kind = key.substr(0, first), name = key.substr(first + 1, dot - first - 1);
    Item* it = nullptr;
    for (Item& c : items_)
      if (kind == KindWord(c.kind) && c.name == name) it = &c;
    if (!it) return false;
    if (field == "visible") return ReadSwitch(val, &it->visible);
    if (field == "buttons") {
      std::vector<std::string> list;
      if (!ReadButtons(val, &list)) return false;
      if (it->kind == Kind::Tab && !list.empty()) return false;
      it->buttons = list;
      return true;
    }
    return false;
  }

  int Apply(const std::string& text) {
    Declare();
    int bad = 0;
    std::size_t a = 0;
    while (a <= text.size()) {
      const std::size_t nl = text.find('\n', a);
      const std::string line = text.substr(a, nl == std::string::npos ? std::string::npos : nl - a);
      if (!Trim(line).empty() && !ApplyLine(line)) ++bad;
      if (nl == std::string::npos) break;
      a = nl + 1;
    }
    return bad;
  }
};

}  // namespace dino8::kernel::workspacelayout_censuseightynine
