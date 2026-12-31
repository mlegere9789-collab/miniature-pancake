#pragma once

// View, model-info, preference, style and camera options (header only, namespace dino8::kernel::viewoptions).
//
// Three small parts built on the typed settings table of model_settings_table.h (its Spec, builders and Canonical rule):
//   Options    a second registry of typed options (edge, face, backdrop and modeling display options, animation, geo-location,
//              drawing, compatibility, general, graphics, workspace, folder and credit options). Set checks the typed text,
//              stores the canonical spelling and refuses anything else with a message naming the option. A change is one undo
//              step; ResetGroup puts every option of one group back to its default as one undo step; Save writes one key=value
//              line per option in key order; Load reads such text back.
//   Camera     the seven standard views (look direction and up direction), and a visit history that steps back and forward.
//   StyleSet   a named collection of snapshots of the style-owned options (edges, faces, backdrop, modeling) with create,
//              update, select, mix of one group from another style, scene assignment and purge of unused styles.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::viewoptions {

namespace ms = dino8::kernel::modelsettings;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      ms::MkSwitch("edges.show", true),
      ms::MkSwitch("edges.show_back", false),
      ms::MkSwitch("edges.profiles", true),
      ms::MkWhole("edges.profile_width", 2, 1, 10),
      ms::MkSwitch("edges.depth_cue", false),
      ms::MkWhole("edges.depth_cue_width", 3, 1, 10),
      ms::MkSwitch("edges.extension", false),
      ms::MkWhole("edges.extension_length", 6, 1, 100),
      ms::MkSwitch("edges.endpoints", false),
      ms::MkSwitch("edges.jitter", false),
      ms::MkChoice("faces.style", {"wireframe", "hidden_line", "shaded", "textured", "monochrome"}, "textured"),
      ms::MkColour("faces.front_color", "#FAFAFA"),
      ms::MkColour("faces.back_color", "#6E7B8B"),
      ms::MkSwitch("backdrop.show_sky", true),
      ms::MkSwitch("backdrop.show_ground", true),
      ms::MkColour("backdrop.sky_color", "#A0C8F0"),
      ms::MkColour("backdrop.background_color", "#FFFFFF"),
      ms::MkColour("backdrop.ground_color", "#A09070"),
      ms::MkReal("backdrop.ground_opacity", 0.5, 0, 1, false),
      ms::MkSwitch("modeling.show_hidden_geometry", false),
      ms::MkSwitch("modeling.show_hidden_objects", false),
      ms::MkSwitch("modeling.show_guides", true),
      ms::MkSwitch("modeling.show_section_planes", true),
      ms::MkSwitch("modeling.show_section_cuts", true),
      ms::MkSwitch("modeling.show_section_fill", false),
      ms::MkSwitch("modeling.show_axes", true),
      ms::MkSwitch("animation.transitions", true),
      ms::MkReal("animation.transition_seconds", 2, 0, 60, true),
      ms::MkReal("animation.scene_delay_seconds", 1, 0, 60, false),
      ms::MkReal("geo.latitude", 0, -90, 90, false),
      ms::MkReal("geo.longitude", 0, -180, 180, false),
      ms::MkReal("geo.elevation", 0, -1000, 10000, false),
      ms::MkReal("geo.north_angle", 0, 0, 360, false),
      ms::MkWhole("geo.time_zone_offset", 0, -12, 14),
      ms::MkSwitch("drawing.dynamic_tips", true),
      ms::MkSwitch("drawing.sticky_axes", false),
      ms::MkSwitch("drawing.rubber_band", true),
      ms::MkWhole("drawing.circle_segments", 24, 3, 360),
      ms::MkSwitch("compat.invert_zoom", false),
      ms::MkChoice("compat.middle_drag", {"orbit", "pan"}, "orbit"),
      ms::MkSwitch("compat.double_click_edit", true),
      ms::MkWhole("compat.key_repeat_ms", 300, 50, 1000),
      ms::MkSwitch("general.autosave", true),
      ms::MkWhole("general.autosave_interval", 10, 1, 60),
      ms::MkSwitch("general.backup_copy", true),
      ms::MkSwitch("general.update_check", true),
      ms::MkSwitch("general.model_check", true),
      ms::MkChoice("graphics.multisample", {"off", "2x", "4x", "8x"}, "4x"),
      ms::MkChoice("graphics.max_texture", {"512", "1024", "2048", "4096"}, "2048"),
      ms::MkSwitch("graphics.use_gpu", true),
      ms::MkWhole("graphics.frame_limit", 60, 15, 240),
      ms::MkChoice("workspace.tray_side", {"left", "right"}, "right"),
      ms::MkSwitch("workspace.large_icons", false),
      ms::MkSwitch("workspace.show_status_bar", true),
      ms::MkWhole("workspace.tray_width", 300, 200, 800),
      ms::MkText("files.project_name", "Untitled", 64, false),
      ms::MkText("files.models_dir", "", 260, true),
      ms::MkText("files.components_dir", "", 260, true),
      ms::MkText("files.materials_dir", "", 260, true),
      ms::MkText("files.styles_dir", "", 260, true),
      ms::MkText("files.templates_dir", "", 260, true),
      ms::MkText("apps.image_editor", "", 260, true),
      ms::MkText("template.default", "", 260, true),
      ms::MkText("credit.author", "", 64, true),
      ms::MkSwitch("credit.show", false),
  };
}

inline const std::vector<ms::Spec>& Registry() {
  static const std::vector<ms::Spec> r = BuildRegistry();
  return r;
}

inline const ms::Spec* FindSpec(const std::string& key) {
  for (const ms::Spec& s : Registry())
    if (s.key == key) return &s;
  return nullptr;
}

// true when key begins with group followed by a dot
inline bool InGroup(const std::string& key, const std::string& group) {
  return key.compare(0, group.size(), group) == 0 && key[group.size()] == '.';
}

class Options {
 public:
  Options() { Reset(); }

  bool Has(const std::string& key) const { return values_.count(key) != 0; }
  std::string Get(const std::string& key) const {
    auto it = values_.find(key);
    return it == values_.end() ? std::string() : it->second;
  }
  double Number(const std::string& key) const { return std::strtod(Get(key).c_str(), nullptr); }

  // Sets one option from typed text. Returns false and fills msg when refused (nothing changes).
  bool Set(const std::string& key, const std::string& text, std::string& msg) {
    const ms::Spec* sp = FindSpec(key);
    if (!sp) { msg = key + ": no such option"; return false; }
    std::string canon;
    if (!ms::Canonical(*sp, text, canon, msg)) return false;
    if (canon == values_[key]) return true;  // unchanged: accepted, nothing to undo
    Push({{key, values_[key], canon}});
    values_[key] = canon;
    return true;
  }

  // Puts every option of the group back to its default as one undo step; returns how many options changed.
  size_t ResetGroup(const std::string& group) {
    std::vector<Change> step;
    for (const ms::Spec& s : Registry())
      if (InGroup(s.key, group) && values_[s.key] != s.def) step.push_back({s.key, values_[s.key], s.def});
    for (const Change& c : step) values_[c.key] = c.after;
    if (!step.empty()) Push(step);
    return step.size();
  }

  // Applies already canonical values (key, value) as one undo step (no step when nothing differs).
  void Apply(const std::vector<std::pair<std::string, std::string>>& kv) {
    std::vector<Change> step;
    for (const auto& p : kv)
      if (values_[p.first] != p.second) step.push_back({p.first, values_[p.first], p.second});
    if (step.empty()) return;
    for (const Change& c : step) values_[c.key] = c.after;
    Push(step);
  }

  bool Undo() {
    if (cursor_ == 0) return false;
    --cursor_;
    for (size_t i = journal_[cursor_].size(); i-- > 0;) values_[journal_[cursor_][i].key] = journal_[cursor_][i].before;
    return true;
  }
  bool Redo() {
    if (cursor_ >= journal_.size()) return false;
    for (const Change& c : journal_[cursor_]) values_[c.key] = c.after;
    ++cursor_;
    return true;
  }
  size_t UndoDepth() const { return cursor_; }
  size_t RedoDepth() const { return journal_.size() - cursor_; }

  // One "key=value" line per option, in key order.
  std::string Save() const {
    std::string out;
    for (const auto& kv : values_) out += kv.first + "=" + kv.second + "\n";
    return out;
  }

  // Resets every option to its default, clears the journal, then applies the lines of text; returns how many lines were not applied.
  int Load(const std::string& text) {
    Reset();
    int bad = 0;
    size_t pos = 0;
    while (pos < text.size()) {
      size_t nl = text.find('\n', pos);
      if (nl == std::string::npos) nl = text.size();
      std::string line = text.substr(pos, nl - pos);
      pos = nl + 1;
      if (!line.empty() && line.back() == '\r') line.pop_back();
      const std::string t = ms::TrimBlanks(line);
      if (t.empty() || t[0] == '#') continue;
      const size_t eq = t.find('=');
      if (eq == std::string::npos) { ++bad; continue; }
      const ms::Spec* sp = FindSpec(ms::TrimBlanks(t.substr(0, eq)));
      std::string canon, msg;
      if (!sp || !ms::Canonical(*sp, t.substr(eq + 1), canon, msg)) { ++bad; continue; }
      values_[sp->key] = canon;
    }
    return bad;
  }

 private:
  struct Change {
    std::string key, before, after;
  };
  void Push(const std::vector<Change>& step) {
    journal_.resize(cursor_);
    journal_.push_back(step);
    cursor_ = journal_.size();
  }
  void Reset() {
    for (const ms::Spec& s : Registry()) values_[s.key] = s.def;
    journal_.clear();
    cursor_ = 0;
  }
  std::map<std::string, std::string> values_;
  std::vector<std::vector<Change>> journal_;
  size_t cursor_ = 0;
};

// ---------------------------------------------------------------------------------------------------------------- camera

struct Vec3 {
  double x = 0, y = 0, z = 0;
};

inline double Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

inline Vec3 Unit(const Vec3& v) {
  const double n = std::sqrt(Dot(v, v));
  return {v.x / n, v.y / n, v.z / n};
}

// A camera view: the direction the camera looks along, the up direction on screen, and whether the projection is parallel.
struct CameraView {
  Vec3 dir, up;
  bool parallel = false;
};

inline bool SameView(const CameraView& a, const CameraView& b) {
  return a.dir.x == b.dir.x && a.dir.y == b.dir.y && a.dir.z == b.dir.z && a.up.x == b.up.x && a.up.y == b.up.y && a.up.z == b.up.z &&
         a.parallel == b.parallel;
}

enum class StdView { Top, Bottom, Front, Back, Left, Right, Iso };

// The standard view v. The projection stays as it was (parallel_now) except for Iso, which is parallel.
//  Top    looks straight down, screen-up is +Y;      Bottom looks straight up, screen-up is +Y
//  Front  looks along +Y (eye on the -Y side);       Back   looks along -Y
//  Right  looks along -X (eye on the +X side);       Left   looks along +X;  side views have screen-up +Z
//  Iso    looks along (-1, 1, -1) (eye above, front and right), screen-up is +Z with its component along the look direction removed.
inline CameraView StandardView(StdView v, bool parallel_now) {
  CameraView c;
  c.parallel = parallel_now;
  c.up = {0, 0, 1};
  switch (v) {
    case StdView::Top: c.dir = {0, 0, -1}; c.up = {0, 1, 0}; break;
    case StdView::Bottom: c.dir = {0, 0, 1}; c.up = {0, 1, 0}; break;
    case StdView::Front: c.dir = {0, 1, 0}; break;
    case StdView::Back: c.dir = {0, -1, 0}; break;
    case StdView::Right: c.dir = {-1, 0, 0}; break;
    case StdView::Left: c.dir = {1, 0, 0}; break;
    case StdView::Iso: {
      c.dir = Unit({-1, 1, -1});
      const double k = Dot(c.up, c.dir);
      c.up = Unit({c.up.x - k * c.dir.x, c.up.y - k * c.dir.y, c.up.z - k * c.dir.z});
      c.parallel = true;
      break;
    }
  }
  return c;
}

// The views visited, with a position: Visit appends after the current one (a visit of the view already current adds nothing and
// a visit after stepping back drops the later views), Previous and Next move the position and report false at the ends.
class ViewHistory {
 public:
  void Visit(const CameraView& v) {
    if (pos_ < views_.size() && SameView(views_[pos_], v)) return;
    if (!views_.empty()) views_.resize(pos_ + 1);
    views_.push_back(v);
    pos_ = views_.size() - 1;
  }
  bool Previous() {
    if (views_.empty() || pos_ == 0) return false;
    --pos_;
    return true;
  }
  bool Next() {
    if (pos_ + 1 >= views_.size()) return false;
    ++pos_;
    return true;
  }
  bool HasCurrent() const { return !views_.empty(); }
  const CameraView& Current() const { return views_[pos_]; }
  size_t Count() const { return views_.size(); }
  size_t Position() const { return pos_; }

 private:
  std::vector<CameraView> views_;
  size_t pos_ = 0;
};

// ---------------------------------------------------------------------------------------------------------------- styles

inline bool IsStyleKey(const std::string& key) {
  return InGroup(key, "edges") || InGroup(key, "faces") || InGroup(key, "backdrop") || InGroup(key, "modeling");
}

inline bool IsStyleGroup(const std::string& g) { return g == "edges" || g == "faces" || g == "backdrop" || g == "modeling"; }

// Named styles over an Options object. "Default" exists from the start and is the selected style.
class StyleSet {
 public:
  explicit StyleSet(Options& opts) : opts_(opts) {
    styles_["Default"] = Snapshot();
    current_ = "Default";
  }

  // Saves the current style options as a new style and selects it; the name must be 1 to 64 printable characters (blanks around it
  // are removed) and not used (letter case ignored).
  bool Create(const std::string& raw, std::string& msg) {
    const std::string name = ms::TrimBlanks(raw);
    if (name.empty() || name.size() > 64) { msg = "style name: 1 to 64 characters"; return false; }
    for (char c : name)
      if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) { msg = "style name: control characters are not allowed"; return false; }
    if (Find(name) != styles_.end()) { msg = "style " + name + ": already exists"; return false; }
    styles_[name] = Snapshot();
    current_ = name;
    return true;
  }

  // Writes the current style options into the named style (and selects it).
  bool Update(const std::string& raw, std::string& msg) {
    auto it = Find(ms::TrimBlanks(raw));
    if (it == styles_.end()) { msg = "style " + raw + ": no such style"; return false; }
    it->second = Snapshot();
    current_ = it->first;
    return true;
  }

  // Makes the named style current: its saved values replace the style options (one undo step).
  bool Select(const std::string& raw, std::string& msg) {
    auto it = Find(ms::TrimBlanks(raw));
    if (it == styles_.end()) { msg = "style " + raw + ": no such style"; return false; }
    opts_.Apply(std::vector<std::pair<std::string, std::string>>(it->second.begin(), it->second.end()));
    current_ = it->first;
    return true;
  }

  // Copies the saved values of one group (edges, faces, backdrop or modeling) of the named style into the current options
  // (one undo step). The selected style does not change.
  bool Mix(const std::string& raw, const std::string& group, std::string& msg) {
    auto it = Find(ms::TrimBlanks(raw));
    if (it == styles_.end()) { msg = "style " + raw + ": no such style"; return false; }
    if (!IsStyleGroup(group)) { msg = "group " + group + ": no such style group"; return false; }
    std::vector<std::pair<std::string, std::string>> kv;
    for (const auto& p : it->second)
      if (InGroup(p.first, group)) kv.push_back(p);
    opts_.Apply(kv);
    return true;
  }

  // A scene uses the named style.
  bool AssignScene(const std::string& scene, const std::string& raw, std::string& msg) {
    auto it = Find(ms::TrimBlanks(raw));
    if (it == styles_.end()) { msg = "style " + raw + ": no such style"; return false; }
    scene_style_[scene] = it->first;
    return true;
  }

  // Removes every style that is neither selected nor used by a scene; returns how many were removed.
  size_t PurgeUnused() {
    size_t removed = 0;
    for (auto it = styles_.begin(); it != styles_.end();) {
      bool used = it->first == current_;
      for (const auto& s : scene_style_)
        if (s.second == it->first) used = true;
      if (used) ++it;
      else { it = styles_.erase(it); ++removed; }
    }
    return removed;
  }

  std::vector<std::string> Names() const {
    std::vector<std::string> out;
    for (const auto& s : styles_) out.push_back(s.first);
    return out;
  }
  const std::string& Current() const { return current_; }
  std::string SceneStyle(const std::string& scene) const {
    auto it = scene_style_.find(scene);
    return it == scene_style_.end() ? std::string() : it->second;
  }

 private:
  using Snap = std::map<std::string, std::string>;
  Snap Snapshot() const {
    Snap s;
    for (const ms::Spec& sp : Registry())
      if (IsStyleKey(sp.key)) s[sp.key] = opts_.Get(sp.key);
    return s;
  }
  std::map<std::string, Snap>::iterator Find(const std::string& name) {
    auto lower = [](std::string s) { return ms::Lower(s); };
    for (auto it = styles_.begin(); it != styles_.end(); ++it)
      if (lower(it->first) == lower(name)) return it;
    return styles_.end();
  }
  Options& opts_;
  std::map<std::string, Snap> styles_;
  std::map<std::string, std::string> scene_style_;
  std::string current_;
};

}  // namespace dino8::kernel::viewoptions
