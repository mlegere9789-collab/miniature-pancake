#pragma once

// Document commands with undo (namespace dino8::kernel::doccmd): a small model document (entities with a kind, position, tag, hidden and locked
// flags and a group number; a selection; a clipboard; tags; scenes; stories; pages) changed by one-line text commands. Every command either
// succeeds or is refused with a message that starts with the command name; a refused command changes nothing and records nothing. Commands that
// change the document are recorded as one undo step each; selection, clipboard and navigation commands are not.

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::doccmd {

struct Reply {
  bool ok = false;
  std::string message;   // for a refusal: "<command>: <reason>"
};

struct Entity {
  int id = 0;
  std::string kind;
  std::string tag;
  long long x = 0, y = 0, z = 0;
  bool hidden = false, locked = false;
  int group = 0;
};
struct Story {
  std::string name;
  long long height = 0;
};
struct Page {
  std::string name;
  int items = 0;
};

struct State {
  std::vector<Entity> entities;
  std::vector<int> selection;   // ascending ids
  std::vector<std::string> tags;
  std::vector<std::string> scenes;
  int scene_current = -1;
  std::vector<Story> stories;
  int story_active = 0;
  std::vector<Page> pages;
  int page_current = 0;
  int next_id = 1, next_group = 1, page_counter = 1;
};

inline bool IsKind(const std::string& k) {
  static const char* const kinds[] = {"edge", "face", "group", "component", "column", "slab", "zone", "mesh", "polyline", "object"};
  for (const char* s : kinds)
    if (k == s) return true;
  return false;
}

// Names (tags, scenes, stories): 1 to 32 characters from letters, digits, '_' and '-'.
inline bool GoodName(const std::string& n) {
  if (n.empty() || n.size() > 32) return false;
  for (char c : n)
    if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-')) return false;
  return true;
}

inline std::string LowerAscii(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

// A whole number of at most 9 digits with an optional leading '-' (so every sum stays far from overflow).
inline bool ParseInt(const std::string& t, long long& out) {
  size_t i = (!t.empty() && t[0] == '-') ? 1 : 0;
  if (i >= t.size() || t.size() - i > 9) return false;
  for (size_t k = i; k < t.size(); ++k)
    if (t[k] < '0' || t[k] > '9') return false;
  out = std::atoll(t.c_str());
  return true;
}

class Document {
 public:
  Document() {
    state_.tags.push_back("Untagged");
    state_.stories.push_back({"Ground", 3000});
    state_.pages.push_back({"Page1", 0});
  }

  // Runs one command line, or several joined by " ; " as one all-or-nothing group with one undo step.
  Reply Run(const std::string& line) {
    std::vector<std::string> parts;
    size_t pos = 0;
    for (;;) {
      size_t semi = line.find(';', pos);
      if (semi == std::string::npos) {
        parts.push_back(line.substr(pos));
        break;
      }
      parts.push_back(line.substr(pos, semi - pos));
      pos = semi + 1;
    }
    if (parts.size() == 1) return RunOne(parts[0], true);
    const State before = state_;
    const std::vector<Entity> clip = clipboard_;
    bool recorded = false;
    for (size_t i = 0; i < parts.size(); ++i) {
      const std::vector<std::string> w = Words(parts[i]);
      if (!w.empty() && (w[0] == "undo" || w[0] == "redo")) return Fail(before, clip, "group: step " + std::to_string(i + 1) + " is " + w[0]);
      recorded = recorded || (!w.empty() && IsRecorded(w[0]));
      Reply r = RunOne(parts[i], false);
      if (!r.ok) return Fail(before, clip, "group: step " + std::to_string(i + 1) + ": " + r.message);
    }
    if (recorded) Record(before);
    return {true, "group: " + std::to_string(parts.size()) + " steps"};
  }

  const State& state() const { return state_; }
  size_t UndoDepth() const { return undo_.size(); }
  size_t RedoDepth() const { return redo_.size(); }
  size_t ClipboardCount() const { return clipboard_.size(); }

  // One line per fact, in a fixed order; two documents with equal text are equal in every field.
  std::string Dump() const {
    std::string o;
    for (const Entity& e : state_.entities)
      o += "entity " + std::to_string(e.id) + " " + e.kind + " " + e.tag + " " + std::to_string(e.x) + " " + std::to_string(e.y) + " " + std::to_string(e.z) +
           " hidden=" + (e.hidden ? "1" : "0") + " locked=" + (e.locked ? "1" : "0") + " group=" + std::to_string(e.group) + "\n";
    o += "selection " + Join(IdStrings(state_.selection)) + "\n";
    o += "clipboard " + std::to_string(clipboard_.size()) + "\n";
    o += "tags " + Join(state_.tags) + "\n";
    o += "scenes " + Join(state_.scenes) + " current=" + std::to_string(state_.scene_current) + "\n";
    std::string st;
    long long elevation = 0;
    for (const Story& s : state_.stories) {
      if (!st.empty()) st += ",";
      st += s.name + ":" + std::to_string(s.height) + ":" + std::to_string(elevation);
      elevation += s.height;
    }
    o += "stories " + st + " active=" + std::to_string(state_.story_active) + "\n";
    std::string pg;
    for (const Page& p : state_.pages) {
      if (!pg.empty()) pg += ",";
      pg += p.name + ":" + std::to_string(p.items);
    }
    o += "pages " + pg + " current=" + std::to_string(state_.page_current) + "\n";
    return o;
  }

 private:
  static std::vector<std::string> Words(const std::string& s) {
    std::vector<std::string> w;
    std::string cur;
    for (char c : s) {
      if (c == ' ' || c == '\t') {
        if (!cur.empty()) w.push_back(cur);
        cur.clear();
      } else {
        cur += c;
      }
    }
    if (!cur.empty()) w.push_back(cur);
    return w;
  }
  static std::string Join(const std::vector<std::string>& v) {
    if (v.empty()) return "-";
    std::string o;
    for (size_t i = 0; i < v.size(); ++i) o += (i ? "," : "") + v[i];
    return o;
  }
  static std::vector<std::string> IdStrings(const std::vector<int>& ids) {
    std::vector<std::string> o;
    for (int i : ids) o.push_back(std::to_string(i));
    return o;
  }
  static bool IsRecorded(const std::string& c) {
    static const char* const names[] = {"create_edge", "create_face", "create_group", "create_component", "create_column", "create_slab", "create_zone",
                                        "create_mesh", "create_polyline", "create_object", "delete", "clear", "delete_ids", "move_ids", "cut", "paste",
                                        "paste_in_place", "hide", "unhide_selected", "unhide_all", "lock", "unlock_selected", "unlock_all", "group",
                                        "ungroup", "tag_create", "tag_assign", "tag_delete", "tag_purge_unused", "scene_add", "scene_delete",
                                        "scene_remove", "scene_move_up", "scene_move_down", "story_add", "story_insert", "story_delete", "page_add",
                                        "page_delete", "page_duplicate", "page_item_add"};
    for (const char* s : names)
      if (c == s) return true;
    return false;
  }
  Reply Fail(const State& before, const std::vector<Entity>& clip, const std::string& msg) {
    state_ = before;
    clipboard_ = clip;
    return {false, msg};
  }
  void Record(const State& before) {
    undo_.push_back(before);
    redo_.clear();
  }

  Entity* Find(int id) {
    for (Entity& e : state_.entities)
      if (e.id == id) return &e;
    return nullptr;
  }
  bool IsSelected(int id) const { return std::binary_search(state_.selection.begin(), state_.selection.end(), id); }
  std::vector<Entity*> SelectedEntities() {
    std::vector<Entity*> v;
    for (Entity& e : state_.entities)
      if (IsSelected(e.id)) v.push_back(&e);
    return v;
  }
  int FindName(const std::vector<std::string>& v, const std::string& n) const {
    const std::string k = LowerAscii(n);
    for (size_t i = 0; i < v.size(); ++i)
      if (LowerAscii(v[i]) == k) return static_cast<int>(i);
    return -1;
  }
  int FindStoryName(const std::string& n) const {
    const std::string k = LowerAscii(n);
    for (size_t i = 0; i < state_.stories.size(); ++i)
      if (LowerAscii(state_.stories[i].name) == k) return static_cast<int>(i);
    return -1;
  }
  // Parses ids; false if one is not a positive whole number.
  static bool ParseIds(const std::vector<std::string>& w, size_t from, std::vector<int>& ids) {
    for (size_t i = from; i < w.size(); ++i) {
      long long v = 0;
      if (!ParseInt(w[i], v) || v < 1) return false;
      if (std::find(ids.begin(), ids.end(), static_cast<int>(v)) == ids.end()) ids.push_back(static_cast<int>(v));
    }
    return true;
  }
  static Reply Refuse(const std::string& cmd, const std::string& why) { return {false, cmd + ": " + why}; }
  static Reply Done(const std::string& cmd) { return {true, cmd + ": done"}; }

  Reply RunOne(const std::string& text, bool record) {
    const std::vector<std::string> w = Words(text);
    if (w.empty()) return {false, "empty command"};
    const std::string& c = w[0];
    const State before = state_;
    const std::vector<Entity> clip_before = clipboard_;
    Reply r = Dispatch(w);
    if (!r.ok) {
      state_ = before;
      clipboard_ = clip_before;
      return r;
    }
    if (record && IsRecorded(c)) Record(before);
    return r;
  }

  Reply Dispatch(const std::vector<std::string>& w) {
    const std::string& c = w[0];
    if (c.compare(0, 7, "create_") == 0 && IsKind(c.substr(7))) return Create(w, c.substr(7));
    if (c == "delete" || c == "clear") return Delete(w);
    if (c == "delete_ids") return DeleteIds(w);
    if (c == "move_ids") return MoveIds(w);
    if (c == "select_all") return SelectAll(w, false);
    if (c == "select_all_unlocked") return SelectAll(w, true);
    if (c == "select_none") return SelectNone(w);
    if (c == "change_selection") return ChangeSelection(w);
    if (c == "element_select") return ElementSelect(w);
    if (c == "select_same_tag") return SelectSameTag(w);
    if (c == "copy") return Copy(w);
    if (c == "cut") return Cut(w);
    if (c == "paste") return Paste(w, false);
    if (c == "paste_in_place") return Paste(w, true);
    if (c == "hide") return SetFlag(w, true, false, "hide");
    if (c == "unhide_selected") return SetFlag(w, false, false, "unhide_selected");
    if (c == "unhide_all") return AllFlag(w, false, "unhide_all");
    if (c == "lock") return SetFlag(w, true, true, "lock");
    if (c == "unlock_selected") return SetFlag(w, false, true, "unlock_selected");
    if (c == "unlock_all") return AllFlag(w, true, "unlock_all");
    if (c == "group") return Group(w);
    if (c == "ungroup") return Ungroup(w);
    if (c == "tag_create") return TagCreate(w);
    if (c == "tag_assign") return TagAssign(w);
    if (c == "tag_delete") return TagDelete(w);
    if (c == "tag_purge_unused") return TagPurge(w);
    if (c == "scene_add") return SceneAdd(w);
    if (c == "scene_delete") return SceneDelete(w);
    if (c == "scene_remove") return SceneRemove(w);
    if (c == "scene_move_up") return SceneMove(w, -1);
    if (c == "scene_move_down") return SceneMove(w, 1);
    if (c == "scene_prev") return SceneStep(w, -1);
    if (c == "scene_next") return SceneStep(w, 1);
    if (c == "story_add") return StoryAdd(w);
    if (c == "story_insert") return StoryInsert(w);
    if (c == "story_delete") return StoryDelete(w);
    if (c == "story_switch") return StorySwitch(w);
    if (c == "page_add") return PageAdd(w);
    if (c == "page_delete") return PageDelete(w);
    if (c == "page_duplicate") return PageDuplicate(w);
    if (c == "page_item_add") return PageItemAdd(w);
    if (c == "page_next") return PageStep(w, 1);
    if (c == "page_prev") return PageStep(w, -1);
    if (c == "undo") return UndoRedo(w, true);
    if (c == "redo") return UndoRedo(w, false);
    return {false, "unknown command " + c};
  }

  // ---- entities
  Reply Create(const std::vector<std::string>& w, const std::string& kind) {
    const std::string& c = w[0];
    if (w.size() < 4 || (w.size() - 1) % 3 != 0) return Refuse(c, "needs one or more x y z triples");
    std::vector<long long> v;
    for (size_t i = 1; i < w.size(); ++i) {
      long long n = 0;
      if (!ParseInt(w[i], n)) return Refuse(c, "bad number " + w[i]);
      v.push_back(n);
    }
    for (size_t i = 0; i < v.size(); i += 3) {
      Entity e;
      e.id = state_.next_id++;
      e.kind = kind;
      e.tag = "Untagged";
      e.x = v[i];
      e.y = v[i + 1];
      e.z = v[i + 2];
      state_.entities.push_back(e);
    }
    return Done(c);
  }
  Reply Delete(const std::vector<std::string>& w) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    if (state_.selection.empty()) return Refuse(w[0], "nothing selected");
    std::vector<Entity> keep;
    std::vector<int> sel;
    int removed = 0;
    for (const Entity& e : state_.entities) {
      if (IsSelected(e.id) && !e.locked) {
        ++removed;
      } else {
        keep.push_back(e);
        if (IsSelected(e.id)) sel.push_back(e.id);
      }
    }
    if (removed == 0) return Refuse(w[0], "every selected item is locked");
    state_.entities = keep;
    state_.selection = sel;
    return Done(w[0]);
  }
  Reply DeleteIds(const std::vector<std::string>& w) {
    std::vector<int> ids;
    if (w.size() < 2 || !ParseIds(w, 1, ids)) return Refuse(w[0], "needs one or more ids");
    for (int id : ids)
      if (!Find(id)) return Refuse(w[0], "unknown id " + std::to_string(id));
    std::vector<Entity> keep;
    for (const Entity& e : state_.entities)
      if (std::find(ids.begin(), ids.end(), e.id) == ids.end()) keep.push_back(e);
    state_.entities = keep;
    std::vector<int> sel;
    for (int s : state_.selection)
      if (std::find(ids.begin(), ids.end(), s) == ids.end()) sel.push_back(s);
    state_.selection = sel;
    return Done(w[0]);
  }
  static bool ParseVec(const std::vector<std::string>& w, long long v[3]) {
    for (int i = 0; i < 3; ++i)
      if (!ParseInt(w[static_cast<size_t>(i) + 1], v[i])) return false;
    return true;
  }
  Reply MoveIds(const std::vector<std::string>& w) {
    long long d[3] = {0, 0, 0};
    std::vector<int> ids;
    if (w.size() < 5 || !ParseVec(w, d) || !ParseIds(w, 4, ids)) return Refuse(w[0], "needs dx dy dz and ids");
    for (int id : ids) {
      Entity* e = Find(id);
      if (!e) return Refuse(w[0], "unknown id " + std::to_string(id));
      if (e->locked) return Refuse(w[0], "id " + std::to_string(id) + " is locked");
    }
    for (int id : ids) {
      Entity* e = Find(id);
      e->x += d[0];
      e->y += d[1];
      e->z += d[2];
    }
    return Done(w[0]);
  }

  // ---- selection
  Reply SelectAll(const std::vector<std::string>& w, bool unlocked_only) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    state_.selection.clear();
    for (const Entity& e : state_.entities)
      if (!e.hidden && !(unlocked_only && e.locked)) state_.selection.push_back(e.id);
    return Done(w[0]);
  }
  Reply SelectNone(const std::vector<std::string>& w) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    state_.selection.clear();
    return Done(w[0]);
  }
  Reply ChangeSelection(const std::vector<std::string>& w) {
    std::vector<int> ids;
    if (w.size() < 3 || (w[1] != "add" && w[1] != "remove") || !ParseIds(w, 2, ids)) return Refuse(w[0], "needs add or remove and ids");
    for (int id : ids)
      if (!Find(id)) return Refuse(w[0], "unknown id " + std::to_string(id));
    std::set<int> s(state_.selection.begin(), state_.selection.end());
    for (int id : ids) {
      if (w[1] == "add") s.insert(id);
      else s.erase(id);
    }
    state_.selection.assign(s.begin(), s.end());
    return Done(w[0]);
  }
  Reply ElementSelect(const std::vector<std::string>& w) {
    std::vector<int> ids;
    if (w.size() < 2 || !ParseIds(w, 1, ids)) return Refuse(w[0], "needs one or more ids");
    for (int id : ids)
      if (!Find(id)) return Refuse(w[0], "unknown id " + std::to_string(id));
    std::sort(ids.begin(), ids.end());
    state_.selection = ids;
    return Done(w[0]);
  }
  Reply SelectSameTag(const std::vector<std::string>& w) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    if (state_.selection.empty()) return Refuse(w[0], "nothing selected");
    std::set<std::string> tags;
    for (Entity* e : SelectedEntities()) tags.insert(e->tag);
    std::set<int> all(state_.selection.begin(), state_.selection.end());
    for (const Entity& e : state_.entities)
      if (!e.hidden && tags.count(e.tag)) all.insert(e.id);
    state_.selection.assign(all.begin(), all.end());
    return Done(w[0]);
  }

  // ---- clipboard
  Reply Copy(const std::vector<std::string>& w) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    if (state_.selection.empty()) return Refuse(w[0], "nothing selected");
    clipboard_.clear();
    for (Entity* e : SelectedEntities()) clipboard_.push_back(*e);
    return Done(w[0]);
  }
  Reply Cut(const std::vector<std::string>& w) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    if (state_.selection.empty()) return Refuse(w[0], "nothing selected");
    for (Entity* e : SelectedEntities())
      if (e->locked) return Refuse(w[0], "id " + std::to_string(e->id) + " is locked");
    std::vector<Entity> taken;
    for (Entity* e : SelectedEntities()) taken.push_back(*e);
    std::vector<Entity> keep;
    for (const Entity& e : state_.entities)
      if (!IsSelected(e.id)) keep.push_back(e);
    state_.entities = keep;
    state_.selection.clear();
    clipboard_ = taken;
    return Done(w[0]);
  }
  Reply Paste(const std::vector<std::string>& w, bool in_place) {
    long long d[3] = {0, 0, 0};
    if (in_place ? w.size() != 1 : (w.size() != 4 || !ParseVec(w, d))) return Refuse(w[0], in_place ? "takes no arguments" : "needs dx dy dz");
    if (clipboard_.empty()) return Refuse(w[0], "clipboard is empty");
    state_.selection.clear();
    for (const Entity& src : clipboard_) {
      Entity e = src;
      e.id = state_.next_id++;
      e.x += d[0];
      e.y += d[1];
      e.z += d[2];
      e.hidden = false;
      e.locked = false;
      e.group = 0;
      if (FindName(state_.tags, e.tag) < 0) e.tag = "Untagged";
      state_.entities.push_back(e);
      state_.selection.push_back(e.id);
    }
    return Done(w[0]);
  }

  // ---- hidden, locked, groups
  // Sets a flag (hidden or locked) on the selected items; `on` false clears it and needs at least one selected item that has it.
  Reply SetFlag(const std::vector<std::string>& w, bool on, bool locked_flag, const std::string& name) {
    if (w.size() != 1) return Refuse(name, "takes no arguments");
    if (state_.selection.empty()) return Refuse(name, "nothing selected");
    int changed = 0;
    for (Entity* e : SelectedEntities()) {
      bool& f = locked_flag ? e->locked : e->hidden;
      if (f != on) ++changed;
      f = on;
    }
    if (changed == 0) return Refuse(name, on ? "nothing to change" : "none of the selected items is set");
    return Done(name);
  }
  Reply AllFlag(const std::vector<std::string>& w, bool locked_flag, const std::string& name) {
    if (w.size() != 1) return Refuse(name, "takes no arguments");
    int changed = 0;
    for (Entity& e : state_.entities) {
      bool& f = locked_flag ? e.locked : e.hidden;
      if (f) ++changed;
      f = false;
    }
    if (changed == 0) return Refuse(name, "no item is set");
    return Done(name);
  }
  Reply Group(const std::vector<std::string>& w) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    std::vector<Entity*> sel = SelectedEntities();
    if (sel.size() < 2) return Refuse(w[0], "needs at least two selected items");
    for (Entity* e : sel) {
      if (e->locked) return Refuse(w[0], "id " + std::to_string(e->id) + " is locked");
      if (e->group != 0) return Refuse(w[0], "id " + std::to_string(e->id) + " is already grouped");
    }
    const int g = state_.next_group++;
    for (Entity* e : sel) e->group = g;
    return Done(w[0]);
  }
  Reply Ungroup(const std::vector<std::string>& w) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    std::set<int> groups;
    for (Entity* e : SelectedEntities())
      if (e->group != 0) groups.insert(e->group);
    if (groups.empty()) return Refuse(w[0], "no selected item is grouped");
    for (Entity& e : state_.entities)
      if (groups.count(e.group)) e.group = 0;
    return Done(w[0]);
  }

  // ---- tags
  Reply TagCreate(const std::vector<std::string>& w) {
    if (w.size() != 2 || !GoodName(w[1])) return Refuse(w[0], "needs one name of 1 to 32 letters, digits, _ or -");
    if (FindName(state_.tags, w[1]) >= 0) return Refuse(w[0], "tag " + w[1] + " exists");
    state_.tags.push_back(w[1]);
    return Done(w[0]);
  }
  Reply TagAssign(const std::vector<std::string>& w) {
    if (w.size() != 2) return Refuse(w[0], "needs one tag name");
    const int t = FindName(state_.tags, w[1]);
    if (t < 0) return Refuse(w[0], "unknown tag " + w[1]);
    if (state_.selection.empty()) return Refuse(w[0], "nothing selected");
    for (Entity* e : SelectedEntities()) e->tag = state_.tags[static_cast<size_t>(t)];
    return Done(w[0]);
  }
  Reply TagDelete(const std::vector<std::string>& w) {
    if (w.size() < 2) return Refuse(w[0], "needs one or more tag names");
    std::set<std::string> gone;
    for (size_t i = 1; i < w.size(); ++i) {
      const int t = FindName(state_.tags, w[i]);
      if (t < 0) return Refuse(w[0], "unknown tag " + w[i]);
      if (t == 0) return Refuse(w[0], "the tag Untagged cannot be deleted");
      gone.insert(state_.tags[static_cast<size_t>(t)]);
    }
    std::vector<std::string> keep;
    for (const std::string& t : state_.tags)
      if (!gone.count(t)) keep.push_back(t);
    state_.tags = keep;
    for (Entity& e : state_.entities)
      if (gone.count(e.tag)) e.tag = "Untagged";
    return Done(w[0]);
  }
  Reply TagPurge(const std::vector<std::string>& w) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    std::set<std::string> used;
    for (const Entity& e : state_.entities) used.insert(e.tag);
    std::vector<std::string> keep;
    for (size_t i = 0; i < state_.tags.size(); ++i)
      if (i == 0 || used.count(state_.tags[i])) keep.push_back(state_.tags[i]);
    if (keep.size() == state_.tags.size()) return Refuse(w[0], "no unused tag");
    state_.tags = keep;
    return Done(w[0]);
  }

  // ---- scenes
  Reply SceneAdd(const std::vector<std::string>& w) {
    if (w.size() != 2 || !GoodName(w[1])) return Refuse(w[0], "needs one name of 1 to 32 letters, digits, _ or -");
    if (FindName(state_.scenes, w[1]) >= 0) return Refuse(w[0], "scene " + w[1] + " exists");
    state_.scenes.push_back(w[1]);
    state_.scene_current = static_cast<int>(state_.scenes.size()) - 1;
    return Done(w[0]);
  }
  // After the scene at `index` left the list: the current scene follows its scene; if it was the removed one, the scene that took its place
  // (the last scene when it was the last), or none.
  void SceneRemoved(int index) {
    const int n = static_cast<int>(state_.scenes.size());
    if (n == 0) state_.scene_current = -1;
    else if (index < state_.scene_current) state_.scene_current -= 1;
    else if (index == state_.scene_current && state_.scene_current >= n) state_.scene_current = n - 1;
  }
  Reply SceneDelete(const std::vector<std::string>& w) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    if (state_.scene_current < 0) return Refuse(w[0], "there is no scene");
    const int at = state_.scene_current;
    state_.scenes.erase(state_.scenes.begin() + at);
    SceneRemoved(at);
    return Done(w[0]);
  }
  Reply SceneRemove(const std::vector<std::string>& w) {
    if (w.size() != 2) return Refuse(w[0], "needs one scene name");
    const int at = FindName(state_.scenes, w[1]);
    if (at < 0) return Refuse(w[0], "unknown scene " + w[1]);
    state_.scenes.erase(state_.scenes.begin() + at);
    SceneRemoved(at);
    return Done(w[0]);
  }
  Reply SceneMove(const std::vector<std::string>& w, int dir) {
    if (w.size() != 2) return Refuse(w[0], "needs one scene name");
    const int at = FindName(state_.scenes, w[1]);
    if (at < 0) return Refuse(w[0], "unknown scene " + w[1]);
    const int to = at + dir;
    if (to < 0 || to >= static_cast<int>(state_.scenes.size())) return Refuse(w[0], dir < 0 ? "scene is already first" : "scene is already last");
    std::swap(state_.scenes[static_cast<size_t>(at)], state_.scenes[static_cast<size_t>(to)]);
    if (state_.scene_current == at) state_.scene_current = to;
    else if (state_.scene_current == to) state_.scene_current = at;
    return Done(w[0]);
  }
  Reply SceneStep(const std::vector<std::string>& w, int dir) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    const int to = state_.scene_current + dir;
    if (state_.scene_current < 0 || to < 0 || to >= static_cast<int>(state_.scenes.size())) return Refuse(w[0], "no scene in that direction");
    state_.scene_current = to;
    return Done(w[0]);
  }

  // ---- stories
  static bool ParseHeight(const std::string& t, long long& h) { return ParseInt(t, h) && h >= 1 && h <= 100000; }
  Reply StoryAdd(const std::vector<std::string>& w) {
    long long h = 0;
    if (w.size() != 4 || (w[1] != "above" && w[1] != "below") || !GoodName(w[2]) || !ParseHeight(w[3], h))
      return Refuse(w[0], "needs above or below, a name and a height from 1 to 100000");
    if (FindStoryName(w[2]) >= 0) return Refuse(w[0], "story " + w[2] + " exists");
    if (w[1] == "above") {
      state_.stories.push_back({w[2], h});
      state_.story_active = static_cast<int>(state_.stories.size()) - 1;
    } else {
      state_.stories.insert(state_.stories.begin(), Story{w[2], h});
      state_.story_active = 0;
    }
    return Done(w[0]);
  }
  Reply StoryInsert(const std::vector<std::string>& w) {
    long long at = 0, h = 0;
    if (w.size() != 4 || !ParseInt(w[1], at) || !GoodName(w[2]) || !ParseHeight(w[3], h)) return Refuse(w[0], "needs an index, a name and a height from 1 to 100000");
    if (at < 0 || at > static_cast<long long>(state_.stories.size())) return Refuse(w[0], "index out of range");
    if (FindStoryName(w[2]) >= 0) return Refuse(w[0], "story " + w[2] + " exists");
    state_.stories.insert(state_.stories.begin() + at, Story{w[2], h});
    state_.story_active = static_cast<int>(at);
    return Done(w[0]);
  }
  Reply StoryDelete(const std::vector<std::string>& w) {
    long long at = 0;
    if (w.size() != 2 || !ParseInt(w[1], at)) return Refuse(w[0], "needs an index");
    if (at < 0 || at >= static_cast<long long>(state_.stories.size())) return Refuse(w[0], "index out of range");
    if (state_.stories.size() == 1) return Refuse(w[0], "the last story cannot be deleted");
    state_.stories.erase(state_.stories.begin() + at);
    const int n = static_cast<int>(state_.stories.size());
    if (at < state_.story_active) state_.story_active -= 1;
    else if (state_.story_active >= n) state_.story_active = n - 1;
    return Done(w[0]);
  }
  Reply StorySwitch(const std::vector<std::string>& w) {
    long long at = 0;
    if (w.size() != 2 || !ParseInt(w[1], at)) return Refuse(w[0], "needs an index");
    if (at < 0 || at >= static_cast<long long>(state_.stories.size())) return Refuse(w[0], "index out of range");
    state_.story_active = static_cast<int>(at);
    return Done(w[0]);
  }

  // ---- pages
  Reply PageAdd(const std::vector<std::string>& w) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    state_.pages.push_back({"Page" + std::to_string(++state_.page_counter), 0});
    state_.page_current = static_cast<int>(state_.pages.size()) - 1;
    return Done(w[0]);
  }
  Reply PageDelete(const std::vector<std::string>& w) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    if (state_.pages.size() == 1) return Refuse(w[0], "the last page cannot be deleted");
    state_.pages.erase(state_.pages.begin() + state_.page_current);
    const int n = static_cast<int>(state_.pages.size());
    if (state_.page_current >= n) state_.page_current = n - 1;
    return Done(w[0]);
  }
  Reply PageDuplicate(const std::vector<std::string>& w) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    Page copy = state_.pages[static_cast<size_t>(state_.page_current)];
    copy.name += "_copy";
    state_.pages.insert(state_.pages.begin() + state_.page_current + 1, copy);
    state_.page_current += 1;
    return Done(w[0]);
  }
  Reply PageItemAdd(const std::vector<std::string>& w) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    state_.pages[static_cast<size_t>(state_.page_current)].items += 1;
    return Done(w[0]);
  }
  Reply PageStep(const std::vector<std::string>& w, int dir) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    const int to = state_.page_current + dir;
    if (to < 0 || to >= static_cast<int>(state_.pages.size())) return Refuse(w[0], dir > 0 ? "already on the last page" : "already on the first page");
    state_.page_current = to;
    return Done(w[0]);
  }

  // ---- undo and redo
  Reply UndoRedo(const std::vector<std::string>& w, bool undo) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    std::vector<State>& from = undo ? undo_ : redo_;
    std::vector<State>& to = undo ? redo_ : undo_;
    if (from.empty()) return Refuse(w[0], undo ? "nothing to undo" : "nothing to redo");
    to.push_back(state_);
    state_ = from.back();
    from.pop_back();
    return Done(w[0]);
  }

  State state_;
  std::vector<Entity> clipboard_;
  std::vector<State> undo_, redo_;
};

}  // namespace dino8::kernel::doccmd
