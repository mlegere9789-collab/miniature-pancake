// A small headless model of editor operators (create, remove, duplicate, select, flag, reorder and set operators on ordered lists of items) with
// a text save format and an undo/redo session.  The behaviour of every operator is defined here, in Dino 8's own words, and pinned by the table
// tests of tests/extra/fam_censusthirtyone_tests.cpp against an independent oracle (tools/xo/family_harness/gen_censusthirtyone.py).  Nothing in
// this header claims to equal what another program does with an operator of the same name.
#pragma once

#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::editoroperators {

// ---- document ------------------------------------------------------------------------------------------------------------------------
struct Item {
  int id = 0;
  std::string name;
  bool sel = false, hid = false, lock = false, mute = false;
  int group = 0, kind = 0, tag = 0;
  double x = 0.0, y = 0.0, a = 0.0, b = 0.0;
};
struct Collection {
  int active = 0;   // id of the active item, 0 when there is none
  int next_id = 1;  // id the next created item gets
  std::vector<Item> items;
};
struct Document {
  std::map<std::string, std::string> settings;
  std::map<std::string, Collection> collections;
};

inline std::string Num(double v) {
  char buf[40];
  std::snprintf(buf, sizeof buf, "%.10g", v);
  return buf;
}

// Text format: a header line, `setting <name>=<value>` lines, then per collection a `collection <name> active=<id> next=<id>` line followed by its items.
inline std::string Save(const Document& d) {
  std::string s = "dino8-editor-document 1\n";
  for (const auto& kv : d.settings) s += "setting " + kv.first + "=" + kv.second + "\n";
  for (const auto& kv : d.collections) {
    s += "collection " + kv.first + " active=" + std::to_string(kv.second.active) + " next=" + std::to_string(kv.second.next_id) + "\n";
    for (const Item& it : kv.second.items) {
      s += "item id=" + std::to_string(it.id) + " name=" + it.name + " sel=" + (it.sel ? "1" : "0") + " hid=" + (it.hid ? "1" : "0") + " lock=" + (it.lock ? "1" : "0") +
           " mute=" + (it.mute ? "1" : "0") + " group=" + std::to_string(it.group) + " kind=" + std::to_string(it.kind) + " tag=" + std::to_string(it.tag) + " x=" + Num(it.x) +
           " y=" + Num(it.y) + " a=" + Num(it.a) + " b=" + Num(it.b) + "\n";
    }
  }
  return s;
}

struct Status {
  bool ok = true;
  std::string message;
};
inline Status Fail(const std::string& m) { return {false, m}; }

// A whole text (no leading space, nothing after the number) that strtod reads as a finite number; only decimal forms are pinned by the tests (hexadecimal and word forms are not).
inline std::optional<double> ParseDouble(const std::string& s) {
  if (s.empty() || std::isspace(static_cast<unsigned char>(s[0]))) return std::nullopt;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end != s.c_str() + s.size() || !std::isfinite(v)) return std::nullopt;
  return v;
}
inline std::optional<int> ParseInt(const std::string& s) {  // a whole decimal text (optional sign), limited to +-1000000
  if (s.empty() || std::isspace(static_cast<unsigned char>(s[0]))) return std::nullopt;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (end != s.c_str() + s.size() || v < -1000000 || v > 1000000) return std::nullopt;
  return static_cast<int>(v);
}
inline bool ValidName(const std::string& s) {
  if (s.empty()) return false;
  for (char c : s)
    if (c == ' ' || c == '=' || c == '\n' || c == '\t') return false;
  return true;
}
inline std::vector<std::string> Split(const std::string& s, char sep) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : s) {
    if (c == sep) {
      out.push_back(cur);
      cur.clear();
    } else {
      cur += c;
    }
  }
  out.push_back(cur);
  return out;
}

// Reads the text format back.  Refuses a wrong header, an unknown line, a bad number, a repeated id, an item before any collection, an active id that
// names no item and a next id that is not above every id.
inline Status Load(const std::string& text, Document* out) {
  Document d;
  std::vector<std::string> lines = Split(text, '\n');
  if (!lines.empty() && lines.back().empty()) lines.pop_back();
  if (lines.empty() || lines[0] != "dino8-editor-document 1") return Fail("not an editor document");
  Collection* cur = nullptr;
  for (std::size_t li = 1; li < lines.size(); ++li) {
    const std::vector<std::string> w = Split(lines[li], ' ');
    if (w[0] == "setting" && w.size() == 2) {
      const std::size_t eq = w[1].find('=');
      if (eq == std::string::npos || eq == 0) return Fail("bad setting line");
      d.settings[w[1].substr(0, eq)] = w[1].substr(eq + 1);
    } else if (w[0] == "collection" && w.size() == 4 && w[2].rfind("active=", 0) == 0 && w[3].rfind("next=", 0) == 0) {
      if (!ValidName(w[1]) || d.collections.count(w[1])) return Fail("bad collection name");
      Collection c;
      const std::optional<int> active = ParseInt(w[2].substr(7)), next = ParseInt(w[3].substr(5));
      if (!active || !next || *active < 0 || *next < 1) return Fail("bad collection header");
      c.active = *active;
      c.next_id = *next;
      cur = &(d.collections[w[1]] = c);
    } else if (w[0] == "item" && w.size() == 14) {
      if (!cur) return Fail("item before any collection");
      static const char* const keys[13] = {"id", "name", "sel", "hid", "lock", "mute", "group", "kind", "tag", "x", "y", "a", "b"};
      std::string v[13];
      for (int k = 0; k < 13; ++k) {
        const std::string prefix = std::string(keys[k]) + "=";
        if (w[1 + k].compare(0, prefix.size(), prefix) != 0) return Fail("bad item field");
        v[k] = w[1 + k].substr(prefix.size());
      }
      Item it;
      int flags[4];
      for (int k = 0; k < 4; ++k) {
        if (v[2 + k] != "0" && v[2 + k] != "1") return Fail("bad item flag");
        flags[k] = v[2 + k] == "1";
      }
      it.sel = flags[0] != 0;
      it.hid = flags[1] != 0;
      it.lock = flags[2] != 0;
      it.mute = flags[3] != 0;
      const std::optional<int> id = ParseInt(v[0]), group = ParseInt(v[6]), kind = ParseInt(v[7]), tag = ParseInt(v[8]);
      const std::optional<double> x = ParseDouble(v[9]), y = ParseDouble(v[10]), a = ParseDouble(v[11]), b = ParseDouble(v[12]);
      if (!id || *id < 1 || !ValidName(v[1]) || !group || !kind || !tag || !x || !y || !a || !b) return Fail("bad item value");
      it.id = *id;
      it.group = *group;
      it.kind = *kind;
      it.tag = *tag;
      it.x = *x;
      it.y = *y;
      it.a = *a;
      it.b = *b;
      it.name = v[1];
      for (const Item& o : cur->items)
        if (o.id == it.id) return Fail("repeated item id");
      cur->items.push_back(it);
    } else {
      return Fail("unknown line");
    }
  }
  for (const auto& kv : d.collections) {
    int max_id = 0;
    bool active_found = kv.second.active == 0;
    for (const Item& it : kv.second.items) {
      max_id = std::max(max_id, it.id);
      if (it.id == kv.second.active) active_found = true;
    }
    if (!active_found) return Fail("active id names no item");
    if (kv.second.next_id <= max_id) return Fail("next id is not above every id");
  }
  *out = d;
  return {};
}

// ---- operators ------------------------------------------------------------------------------------------------------------------------
enum class Kind {
  SetFlag,       // text = flag (hidden, locked, muted), value = new state, scope
  SelectAll,     // arg action: SELECT, DESELECT, INVERT, TOGGLE (default TOGGLE)
  SelectMore,    // grow the selection by one neighbour each side
  SelectLess,    // shrink it by one neighbour each side
  SelectEnds,    // keep only the first and the last item selected
  SelectAlternate,
  SelectSharing,  // text = field (group, kind), value = anchor (0 selected items, 1 the active item)
  SelectKindArg,  // arg kind
  SelectBox,      // args x0 y0 x1 y1 mode
  SelectCircle,   // args cx cy r mode
  SelectLasso,    // args points mode
  Remove,         // scope
  Add,            // text = base name, value = default kind, da and db = default a and b
  Duplicate,
  MoveActive,    // arg direction UP or DOWN (default UP)
  ReverseSelected,
  SetField,      // text = field (tag, kind, group, a, b), lo..hi range or enum names, arg value
  RangeToItems,  // settings range_start and range_end from the selected items
  SnapSelected,  // arg to
  SwapPair       // exchange `a` of the two selected items
};
enum class Scope { Selected, Unselected, All, Active };

struct OperatorSpec {
  const char* id;
  Kind kind;
  const char* collection;
  const char* text;
  Scope scope;
  int value;
  double lo, hi;       // SetField range
  const char* names;   // SetField enum names separated by |, empty for a numeric range
  double da, db;       // Add defaults
};

using Args = std::map<std::string, std::string>;
struct Call {
  std::string id;
  Args args;
};

// ---- selection helpers ----------------------------------------------------------------------------------------------------------------
inline bool InScope(const Collection& c, const Item& it, Scope s) {
  switch (s) {
    case Scope::Selected: return it.sel;
    case Scope::Unselected: return !it.sel;
    case Scope::All: return true;
    case Scope::Active: return c.active != 0 && it.id == c.active;
  }
  return false;
}

inline std::string UniqueName(const Collection& c, const std::string& base) {
  auto used = [&](const std::string& n) {
    for (const Item& it : c.items)
      if (it.name == n) return true;
    return false;
  };
  if (!used(base)) return base;
  for (int n = 1;; ++n) {
    char suffix[16];
    std::snprintf(suffix, sizeof suffix, ".%03d", n);
    if (!used(base + suffix)) return base + suffix;
  }
}

inline const std::string* ArgOf(const Args& a, const char* key) {
  const auto it = a.find(key);
  return it == a.end() ? nullptr : &it->second;
}

// Region modes: SET replaces the selection by the hit items, EXTEND adds them, SUBTRACT removes them.
inline Status ApplyRegion(Collection& c, const Args& args, bool (*hit)(const Item&, const std::vector<double>&), const std::vector<double>& shape) {
  bool extend = false, subtract = false;
  if (const std::string* m = ArgOf(args, "mode")) {
    extend = *m == "EXTEND";
    subtract = *m == "SUBTRACT";
    if (!extend && !subtract && *m != "SET") return Fail("unknown mode");
  }
  for (Item& it : c.items) {
    const bool h = hit(it, shape);
    it.sel = subtract ? (it.sel && !h) : extend ? (it.sel || h) : h;
  }
  return {};
}
inline bool InBox(const Item& it, const std::vector<double>& s) {
  return it.x >= std::min(s[0], s[2]) && it.x <= std::max(s[0], s[2]) && it.y >= std::min(s[1], s[3]) && it.y <= std::max(s[1], s[3]);
}
inline bool InCircle(const Item& it, const std::vector<double>& s) {
  const double dx = it.x - s[0], dy = it.y - s[1];
  return dx * dx + dy * dy <= s[2] * s[2];
}
// Even-odd rule: the point is inside when a ray towards +x crosses the outline an odd number of times.
inline bool InPolygon(const Item& it, const std::vector<double>& s) {
  bool inside = false;
  const std::size_t n = s.size() / 2;
  for (std::size_t i = 0, j = n - 1; i < n; j = i++) {
    const double xi = s[2 * i], yi = s[2 * i + 1], xj = s[2 * j], yj = s[2 * j + 1];
    if ((yi > it.y) != (yj > it.y) && it.x < (xj - xi) * (it.y - yi) / (yj - yi) + xi) inside = !inside;
  }
  return inside;
}

// ---- the operator table -----------------------------------------------------------------------------------------------------------------
// Every id is Dino 8's own.  Columns: id, kind, collection, text, scope, value, lo, hi, names, da, db.
inline const std::vector<OperatorSpec>& Operators() {
  static const std::vector<OperatorSpec> table = {
      {"strips.lock", Kind::SetFlag, "strips", "locked", Scope::Selected, 1, 0, 0, "", 0, 0},
      {"strips.unlock", Kind::SetFlag, "strips", "locked", Scope::Selected, 0, 0, 0, "", 0, 0},
      {"strips.mute", Kind::SetFlag, "strips", "muted", Scope::Selected, 1, 0, 0, "", 0, 0},
      {"layers.hide", Kind::SetFlag, "layers", "hidden", Scope::Selected, 1, 0, 0, "", 0, 0},
      {"layers.reveal", Kind::SetFlag, "layers", "hidden", Scope::All, 0, 0, 0, "", 0, 0},
      {"layers.lock_all", Kind::SetFlag, "layers", "locked", Scope::All, 1, 0, 0, "", 0, 0},
      {"layers.isolate", Kind::SetFlag, "layers", "hidden", Scope::Unselected, 1, 0, 0, "", 0, 0},
      {"materials.hide", Kind::SetFlag, "materials", "hidden", Scope::Selected, 1, 0, 0, "", 0, 0},
      {"materials.reveal", Kind::SetFlag, "materials", "hidden", Scope::All, 0, 0, 0, "", 0, 0},
      {"materials.lock_unselected", Kind::SetFlag, "materials", "locked", Scope::Unselected, 1, 0, 0, "", 0, 0},
      {"tracks.hide", Kind::SetFlag, "tracks", "hidden", Scope::Selected, 1, 0, 0, "", 0, 0},
      {"splines.hide", Kind::SetFlag, "splines", "hidden", Scope::Selected, 1, 0, 0, "", 0, 0},
      {"splines.reveal", Kind::SetFlag, "splines", "hidden", Scope::All, 0, 0, 0, "", 0, 0},
      {"strips.select_all", Kind::SelectAll, "strips", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"strokes.select_all", Kind::SelectAll, "strokes", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"tracks.select_all", Kind::SelectAll, "tracks", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"points.select_all", Kind::SelectAll, "points", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"strips.select_more", Kind::SelectMore, "strips", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"strips.select_less", Kind::SelectLess, "strips", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"strokes.select_more", Kind::SelectMore, "strokes", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"strokes.select_less", Kind::SelectLess, "strokes", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"points.select_more", Kind::SelectMore, "points", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"points.select_less", Kind::SelectLess, "points", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"strips.select_linked", Kind::SelectSharing, "strips", "group", Scope::All, 0, 0, 0, "", 0, 0},
      {"strips.select_grouped", Kind::SelectSharing, "strips", "group", Scope::All, 1, 0, 0, "", 0, 0},
      {"tracks.select_grouped", Kind::SelectSharing, "tracks", "group", Scope::All, 1, 0, 0, "", 0, 0},
      {"strips.select_by_type", Kind::SelectKindArg, "strips", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"strokes.select_by_type", Kind::SelectKindArg, "strokes", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"strokes.select_similar", Kind::SelectSharing, "strokes", "kind", Scope::All, 0, 0, 0, "", 0, 0},
      {"strokes.select_ends", Kind::SelectEnds, "strokes", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"strokes.select_alternate", Kind::SelectAlternate, "strokes", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"strips.select_box", Kind::SelectBox, "strips", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"tracks.select_box", Kind::SelectBox, "tracks", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"points.select_box", Kind::SelectBox, "points", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"tracks.select_circle", Kind::SelectCircle, "tracks", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"points.select_circle", Kind::SelectCircle, "points", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"tracks.select_lasso", Kind::SelectLasso, "tracks", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"points.select_lasso", Kind::SelectLasso, "points", "", Scope::All, 0, 0, 0, "", 0, 0},
      {"strips.delete", Kind::Remove, "strips", "", Scope::Selected, 0, 0, 0, "", 0, 0},
      {"layers.remove_active", Kind::Remove, "layers", "", Scope::Active, 0, 0, 0, "", 0, 0},
      {"tracks.delete", Kind::Remove, "tracks", "", Scope::Selected, 0, 0, 0, "", 0, 0},
      {"markers.delete", Kind::Remove, "markers", "", Scope::Selected, 0, 0, 0, "", 0, 0},
      {"points.delete", Kind::Remove, "points", "", Scope::Selected, 0, 0, 0, "", 0, 0},
      {"strips.add_scene", Kind::Add, "strips", "Scene", Scope::All, 1, 0, 0, "", 1, 100},
      {"strips.add_movie", Kind::Add, "strips", "Movie", Scope::All, 2, 0, 0, "", 1, 250},
      {"layers.add", Kind::Add, "layers", "Layer", Scope::All, 0, 0, 0, "", 0, 1},
      {"mask_layers.add", Kind::Add, "mask_layers", "MaskLayer", Scope::All, 0, 0, 0, "", 0, 1},
      {"annotations.add", Kind::Add, "annotations", "Note", Scope::All, 3, 0, 0, "", 0, 0},
      {"strips.duplicate", Kind::Duplicate, "strips", "", Scope::Selected, 0, 0, 0, "", 0, 0},
      {"splines.duplicate", Kind::Duplicate, "splines", "", Scope::Selected, 0, 0, 0, "", 0, 0},
      {"layers.duplicate", Kind::Duplicate, "layers", "", Scope::Selected, 0, 0, 0, "", 0, 0},
      {"layers.move", Kind::MoveActive, "layers", "", Scope::Active, 0, 0, 0, "", 0, 0},
      {"mask_layers.move", Kind::MoveActive, "mask_layers", "", Scope::Active, 0, 0, 0, "", 0, 0},
      {"splines.switch_direction", Kind::ReverseSelected, "splines", "", Scope::Selected, 0, 0, 0, "", 0, 0},
      {"strips.set_color_tag", Kind::SetField, "strips", "tag", Scope::Selected, 0, 0, 9, "", 0, 0},
      {"strokes.set_curve_type", Kind::SetField, "strokes", "kind", Scope::Selected, 0, 0, 3, "CATMULL|POLY|BEZIER|NURBS", 0, 0},
      {"strokes.set_opacity", Kind::SetField, "strokes", "a", Scope::Selected, 0, 0.0, 1.0, "", 0, 0},
      {"strips.set_range_to_strips", Kind::RangeToItems, "strips", "", Scope::Selected, 0, 0, 0, "", 0, 0},
      {"strips.snap", Kind::SnapSelected, "strips", "", Scope::Selected, 0, 0, 0, "", 0, 0},
      {"strips.swap", Kind::SwapPair, "strips", "", Scope::Selected, 0, 0, 0, "", 0, 0},
  };
  return table;
}
inline const OperatorSpec* FindOperator(const std::string& id) {
  const std::vector<OperatorSpec>& all = Operators();
  const auto at = std::find_if(all.begin(), all.end(), [&](const OperatorSpec& o) { return id == o.id; });
  return at == all.end() ? nullptr : &*at;
}

inline Status ApplyToDocument(Document& d, const OperatorSpec& op, const Call& call) {
  Collection& c = d.collections[op.collection];
  const Args& args = call.args;
  switch (op.kind) {
    case Kind::SetFlag: {
      bool any = false;
      for (Item& it : c.items) {
        if (!InScope(c, it, op.scope)) continue;
        any = true;
        const bool v = op.value != 0;
        const std::string f = op.text;
        if (f == "hidden") it.hid = v;
        else if (f == "locked") it.lock = v;
        else it.mute = v;
      }
      if (!any) return Fail("no item in scope");
      return {};
    }
    case Kind::SelectAll: {
      std::string action = "TOGGLE";
      if (const std::string* a = ArgOf(args, "action")) action = *a;
      if (action != "SELECT" && action != "DESELECT" && action != "INVERT" && action != "TOGGLE") return Fail("unknown action");
      bool any_sel = false;
      for (const Item& it : c.items) any_sel = any_sel || it.sel;
      for (Item& it : c.items) {
        if (action == "SELECT") it.sel = true;
        else if (action == "DESELECT") it.sel = false;
        else if (action == "INVERT") it.sel = !it.sel;
        else it.sel = !any_sel;
      }
      return {};
    }
    case Kind::SelectMore:
    case Kind::SelectLess: {
      const std::vector<Item> before = c.items;
      const std::size_t n = before.size();
      for (std::size_t i = 0; i < n; ++i) {
        const bool l = i > 0 && before[i - 1].sel, r = i + 1 < n && before[i + 1].sel;
        c.items[i].sel = op.kind == Kind::SelectMore ? (before[i].sel || l || r) : (before[i].sel && l && r);
      }
      return {};
    }
    case Kind::SelectEnds: {
      if (c.items.empty()) return Fail("no items");
      for (Item& it : c.items) it.sel = false;
      c.items.front().sel = true;
      c.items.back().sel = true;
      return {};
    }
    case Kind::SelectAlternate: {
      bool keep = true;
      bool any = false;
      for (Item& it : c.items) {
        if (!it.sel) continue;
        any = true;
        it.sel = keep;
        keep = !keep;
      }
      if (!any) return Fail("nothing selected");
      return {};
    }
    case Kind::SelectSharing: {
      const bool by_group = std::string(op.text) == "group";
      std::vector<int> anchors;
      for (const Item& it : c.items)
        if (op.value == 0 ? it.sel : it.id == c.active) anchors.push_back(by_group ? it.group : it.kind);
      if (anchors.empty()) return Fail(op.value == 0 ? "nothing selected" : "no active item");
      for (Item& it : c.items)
        for (int v : anchors)
          if ((by_group ? it.group : it.kind) == v) it.sel = true;
      return {};
    }
    case Kind::SelectKindArg: {
      const std::string* s = ArgOf(args, "kind");
      const std::optional<int> k = s ? ParseInt(*s) : std::nullopt;
      if (!k || *k < 0) return Fail("argument kind must be a whole number from 0");
      for (Item& it : c.items) it.sel = it.kind == *k;
      return {};
    }
    case Kind::SelectBox:
    case Kind::SelectCircle: {
      const bool box = op.kind == Kind::SelectBox;
      const std::vector<const char*> keys = box ? std::vector<const char*>{"x0", "y0", "x1", "y1"} : std::vector<const char*>{"cx", "cy", "r"};
      std::vector<double> shape;
      for (const char* key : keys) {
        const std::string* s = ArgOf(args, key);
        const std::optional<double> v = s ? ParseDouble(*s) : std::nullopt;
        if (!v) return Fail(std::string("argument ") + key + " must be a finite number");
        shape.push_back(*v);
      }
      if (!box && !(shape[2] > 0.0)) return Fail("radius must be above zero");
      return ApplyRegion(c, args, box ? InBox : InCircle, shape);
    }
    case Kind::SelectLasso: {
      const std::string* s = ArgOf(args, "points");
      if (!s) return Fail("argument points is missing");
      std::vector<double> shape;
      for (const std::string& pt : Split(*s, ';')) {
        const std::vector<std::string> xy = Split(pt, ',');
        const std::optional<double> x = xy.size() == 2 ? ParseDouble(xy[0]) : std::nullopt;
        const std::optional<double> y = xy.size() == 2 ? ParseDouble(xy[1]) : std::nullopt;
        if (!x || !y) return Fail("a lasso point must be x,y");
        shape.push_back(*x);
        shape.push_back(*y);
      }
      if (shape.size() / 2 < 3) return Fail("a lasso needs at least three points");
      return ApplyRegion(c, args, InPolygon, shape);
    }
    case Kind::Remove: {
      std::vector<Item> kept;
      bool any = false;
      for (const Item& it : c.items) {
        if (InScope(c, it, op.scope)) any = true;
        else kept.push_back(it);
      }
      if (!any) return Fail("no item in scope");
      bool active_kept = false;
      for (const Item& it : kept) active_kept = active_kept || it.id == c.active;
      if (!active_kept) c.active = 0;
      c.items = kept;
      return {};
    }
    case Kind::Add: {
      std::string base = op.text;
      if (const std::string* n = ArgOf(args, "name")) {
        if (!ValidName(*n)) return Fail("a name must not be empty or hold a space or an equals sign");
        base = *n;
      }
      int kind = op.value;
      if (const std::string* k = ArgOf(args, "kind")) {
        const std::optional<int> parsed = ParseInt(*k);
        if (!parsed || *parsed < 0 || *parsed > 15) return Fail("kind must be a whole number from 0 to 15");
        kind = *parsed;
      }
      Item it;
      it.id = c.next_id++;
      it.name = UniqueName(c, base);
      it.kind = kind;
      it.a = op.da;
      it.b = op.db;
      for (Item& o : c.items) o.sel = false;
      it.sel = true;
      c.active = it.id;
      c.items.push_back(it);
      return {};
    }
    case Kind::Duplicate: {
      std::vector<Item> copies;
      for (Item& it : c.items)
        if (it.sel) copies.push_back(it);
      if (copies.empty()) return Fail("nothing selected");
      for (Item& it : c.items) it.sel = false;
      for (Item cp : copies) {
        cp.id = c.next_id++;
        cp.name = UniqueName(c, cp.name);
        c.active = cp.id;
        c.items.push_back(cp);
      }
      return {};
    }
    case Kind::MoveActive: {
      std::string dir = "UP";
      if (const std::string* s = ArgOf(args, "direction")) dir = *s;
      if (dir != "UP" && dir != "DOWN") return Fail("direction must be UP or DOWN");
      const auto at = std::find_if(c.items.begin(), c.items.end(), [&](const Item& it) { return c.active != 0 && it.id == c.active; });
      if (at == c.items.end()) return Fail("no active item");
      const std::size_t pos = static_cast<std::size_t>(at - c.items.begin());
      if ((dir == "UP" && pos == 0) || (dir == "DOWN" && pos + 1 == c.items.size())) return Fail("already at the end of the list");
      std::swap(c.items[pos], c.items[dir == "UP" ? pos - 1 : pos + 1]);
      return {};
    }
    case Kind::ReverseSelected: {
      std::vector<Item*> slots;
      std::vector<Item> picked;
      for (Item& it : c.items)
        if (it.sel) {
          slots.push_back(&it);
          picked.push_back(it);
        }
      if (picked.size() < 2) return Fail("select at least two items");
      std::reverse(picked.begin(), picked.end());
      for (std::size_t i = 0; i < picked.size(); ++i) *slots[i] = picked[i];
      return {};
    }
    case Kind::SetField: {
      const std::string* s = ArgOf(args, "value");
      if (!s) return Fail("argument value is missing");
      const std::string field = op.text;
      const bool real = field == "a" || field == "b";
      std::optional<double> val;
      if (op.names[0] != '\0') {
        const std::vector<std::string> names = Split(op.names, '|');
        const auto at = std::find(names.begin(), names.end(), *s);
        if (at == names.end()) return Fail("value is not one of " + std::string(op.names));
        val = static_cast<double>(at - names.begin());
      } else if (real) {
        val = ParseDouble(*s);
        if (!val || *val < op.lo || *val > op.hi) return Fail("value must be a number from " + Num(op.lo) + " to " + Num(op.hi));
      } else {
        const std::optional<int> iv = ParseInt(*s);
        if (!iv || *iv < op.lo || *iv > op.hi) return Fail("value must be a whole number from " + Num(op.lo) + " to " + Num(op.hi));
        val = *iv;
      }
      bool any = false;
      for (Item& it : c.items) {
        if (!it.sel) continue;
        any = true;
        if (field == "tag") it.tag = static_cast<int>(*val);
        else if (field == "kind") it.kind = static_cast<int>(*val);
        else if (field == "group") it.group = static_cast<int>(*val);
        else if (field == "a") it.a = *val;
        else it.b = *val;
      }
      if (!any) return Fail("nothing selected");
      return {};
    }
    case Kind::RangeToItems: {
      std::vector<double> starts, ends;
      for (const Item& it : c.items)
        if (it.sel) {
          starts.push_back(it.a);
          ends.push_back(it.a + it.b);
        }
      if (starts.empty()) return Fail("nothing selected");
      d.settings["range_start"] = Num(*std::min_element(starts.begin(), starts.end()));
      d.settings["range_end"] = Num(*std::max_element(ends.begin(), ends.end()));
      return {};
    }
    case Kind::SnapSelected: {
      const std::string* s = ArgOf(args, "to");
      const std::optional<double> to = s ? ParseDouble(*s) : std::nullopt;
      if (!to) return Fail("argument to must be a finite number");
      bool any = false;
      for (Item& it : c.items)
        if (it.sel) {
          it.a = *to;
          any = true;
        }
      if (!any) return Fail("nothing selected");
      return {};
    }
    case Kind::SwapPair: {
      std::vector<Item*> two;
      for (Item& it : c.items)
        if (it.sel) two.push_back(&it);
      if (two.size() != 2) return Fail("select exactly two items");
      std::swap(two[0]->a, two[1]->a);
      return {};
    }
  }
  return Fail("unhandled kind");
}

// ---- session with undo and redo --------------------------------------------------------------------------------------------------------
class Session {
 public:
  explicit Session(Document d) : doc_(std::move(d)) {}
  const Document& Doc() const { return doc_; }
  // Runs one operator.  A refused call changes nothing and leaves no undo step; a successful one is exactly one undo step and clears the redo steps.
  Status Run(const Call& call) {
    const OperatorSpec* op = FindOperator(call.id);
    if (!op) return Fail("unknown operator " + call.id);
    Document work = doc_;
    const Status st = ApplyToDocument(work, *op, call);
    if (!st.ok) return st;
    undo_.push_back(doc_);
    redo_.clear();
    doc_ = work;
    return {};
  }
  bool Undo() {
    if (undo_.empty()) return false;
    redo_.push_back(doc_);
    doc_ = undo_.back();
    undo_.pop_back();
    return true;
  }
  bool Redo() {
    if (redo_.empty()) return false;
    undo_.push_back(doc_);
    doc_ = redo_.back();
    redo_.pop_back();
    return true;
  }
  std::size_t UndoSteps() const { return undo_.size(); }

 private:
  Document doc_;
  std::vector<Document> undo_, redo_;
};

}  // namespace dino8::kernel::editoroperators
