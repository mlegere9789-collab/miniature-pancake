// Declared settings tables (header only, namespace dino8::kernel::setting_tables): a settings table holds named settings, each declared with a kind
// (on/off flag, whole number in a range, real number in a range, or one choice out of a list) and a default. A value is accepted only when it is
// valid for its declaration and is then stored in one canonical text; anything else is refused with a message that names the setting and what was
// expected, and the table is left untouched. A table can be saved to text and loaded again, and every change (one setting, a batch, a reset, a
// load) is one undo step that can be redone. On top of the table: the view template (which view parameters a template controls, and applying it to
// a view) and the plain-text layout of a schedule under its display options. Plain C++17; nothing here reads a file, a model or a clock.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::setting_tables {

enum class Kind { Flag, Count, Real, Choice };

struct Spec {
  std::string name;
  Kind kind = Kind::Flag;
  double lo = 0, hi = 0;             // Count and Real: inclusive range
  std::vector<std::string> choices;  // Choice: the declared values
  std::string def;                   // the default, in canonical text
};

struct Result {
  bool ok = false;
  std::string message;  // refusal: names the setting and what was expected
  std::string value;    // accepted: the canonical text
};

inline std::string FormatReal(double v) {
  if (v == 0.0) v = 0.0;  // no negative zero
  char buf[40];
  std::snprintf(buf, sizeof buf, "%.9g", v);
  return buf;
}

inline Spec FlagSpec(const std::string& name, bool on) { return {name, Kind::Flag, 0, 0, {}, on ? "on" : "off"}; }
inline Spec CountSpec(const std::string& name, long lo, long hi, long def) {
  return {name, Kind::Count, static_cast<double>(lo), static_cast<double>(hi), {}, std::to_string(def)};
}
inline Spec RealSpec(const std::string& name, double lo, double hi, double def) { return {name, Kind::Real, lo, hi, {}, FormatReal(def)}; }
inline Spec ChoiceSpec(const std::string& name, const std::vector<std::string>& choices, const std::string& def) {
  return {name, Kind::Choice, 0, 0, choices, def};
}

inline bool ParseWhole(const std::string& t, long* out) {
  const size_t first = (!t.empty() && t[0] == '-') ? 1 : 0;
  if (first >= t.size() || t.size() - first > 9) return false;
  for (size_t k = first; k < t.size(); ++k)
    if (t[k] < '0' || t[k] > '9') return false;
  *out = std::strtol(t.c_str(), nullptr, 10);
  return true;
}

inline bool ParseReal(const std::string& t, double* out) {
  if (t.empty()) return false;
  for (char c : t)
    if (!((c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+' || c == 'e' || c == 'E')) return false;
  char* end = nullptr;
  const double v = std::strtod(t.c_str(), &end);
  if (end != t.c_str() + t.size() || !std::isfinite(v)) return false;
  *out = v;
  return true;
}

// Checks one text against one declaration; on success `value` is the canonical text.
inline Result Normalise(const Spec& s, const std::string& text) {
  Result r;
  if (s.kind == Kind::Flag) {
    if (text == "on" || text == "off") { r.ok = true; r.value = text; }
    else r.message = s.name + ": expected on or off";
  } else if (s.kind == Kind::Count) {
    long v = 0;
    if (ParseWhole(text, &v) && v >= s.lo && v <= s.hi) { r.ok = true; r.value = std::to_string(v); }
    else r.message = s.name + ": expected a whole number from " + FormatReal(s.lo) + " to " + FormatReal(s.hi);
  } else if (s.kind == Kind::Real) {
    double v = 0;
    if (ParseReal(text, &v) && v >= s.lo && v <= s.hi) { r.ok = true; r.value = FormatReal(v); }
    else r.message = s.name + ": expected a number from " + FormatReal(s.lo) + " to " + FormatReal(s.hi);
  } else {
    if (std::find(s.choices.begin(), s.choices.end(), text) != s.choices.end()) { r.ok = true; r.value = text; }
    else {
      r.message = s.name + ": expected one of ";
      for (size_t i = 0; i < s.choices.size(); ++i) r.message += (i ? ", " : "") + s.choices[i];
    }
  }
  return r;
}

class Table {
 public:
  explicit Table(const std::vector<Spec>& specs) : specs_(specs) {
    for (const Spec& s : specs_) values_.push_back(s.def);
  }
  const std::vector<Spec>& Specs() const { return specs_; }
  const Spec* Find(const std::string& name) const {
    const size_t i = IndexOf(name);
    return i == specs_.size() ? nullptr : &specs_[i];
  }
  // The stored text of a setting; empty for a name that is not declared.
  std::string Get(const std::string& name) const {
    const size_t i = IndexOf(name);
    return i == specs_.size() ? std::string() : values_[i];
  }
  Result Set(const std::string& name, const std::string& text) { return SetMany({{name, text}}); }
  // All changes or none: the first refused one is reported and nothing is stored. One undo step (none when no value changes).
  Result SetMany(const std::vector<std::pair<std::string, std::string>>& changes) {
    std::vector<std::string> next = values_;
    for (const auto& c : changes) {
      const size_t i = IndexOf(c.first);
      if (i == specs_.size()) return Refuse("unknown setting: " + c.first);
      const Result r = Normalise(specs_[i], c.second);
      if (!r.ok) return r;
      next[i] = r.value;
    }
    Commit(next);
    Result ok;
    ok.ok = true;
    return ok;
  }
  void Reset() {
    std::vector<std::string> next;
    for (const Spec& s : specs_) next.push_back(s.def);
    Commit(next);
  }
  bool Undo() {
    if (undo_.empty()) return false;
    redo_.push_back(values_);
    values_ = undo_.back();
    undo_.pop_back();
    return true;
  }
  bool Redo() {
    if (redo_.empty()) return false;
    undo_.push_back(values_);
    values_ = redo_.back();
    redo_.pop_back();
    return true;
  }
  // One line "name=value" per setting, in declaration order, each ended by a newline.
  std::string Save() const {
    std::string out;
    for (size_t i = 0; i < specs_.size(); ++i) out += specs_[i].name + "=" + values_[i] + "\n";
    return out;
  }
  // Reads the text written by Save. A setting that is not named takes its default. A refused line leaves the table untouched.
  Result Load(const std::string& text) {
    std::vector<std::string> next;
    for (const Spec& s : specs_) next.push_back(s.def);
    std::vector<bool> seen(specs_.size(), false);
    size_t pos = 0;
    int line_no = 0;
    while (pos < text.size()) {
      size_t end = text.find('\n', pos);
      if (end == std::string::npos) end = text.size();
      const std::string line = text.substr(pos, end - pos);
      pos = end + 1;
      ++line_no;
      const std::string where = "line " + std::to_string(line_no) + ": ";
      const size_t eq = line.find('=');
      if (eq == std::string::npos) return Refuse(where + "expected name=value");
      const size_t i = IndexOf(line.substr(0, eq));
      if (i == specs_.size()) return Refuse(where + "unknown setting: " + line.substr(0, eq));
      if (seen[i]) return Refuse(where + "repeated setting: " + line.substr(0, eq));
      seen[i] = true;
      const Result r = Normalise(specs_[i], line.substr(eq + 1));
      if (!r.ok) return Refuse(where + r.message);
      next[i] = r.value;
    }
    Commit(next);
    Result ok;
    ok.ok = true;
    return ok;
  }

 private:
  size_t IndexOf(const std::string& name) const {
    size_t i = 0;
    while (i < specs_.size() && specs_[i].name != name) ++i;
    return i;
  }
  static Result Refuse(const std::string& message) {
    Result r;
    r.message = message;
    return r;
  }
  void Commit(const std::vector<std::string>& next) {
    if (next == values_) return;
    undo_.push_back(values_);
    redo_.clear();
    values_ = next;
  }
  std::vector<Spec> specs_;
  std::vector<std::string> values_;
  std::vector<std::vector<std::string>> undo_, redo_;
};

// ---------------------------------------------------------------------------------------------------------------------------
// View templates. The parameters a template can control (the values here are Dino 8's own declarations). A template holds a value for every
// parameter and an include flag for every parameter (default off); applying it to a view copies the values of the included parameters and leaves
// every other parameter of the view as it is. The application is one undo step of the view.
inline std::vector<Spec> ViewTemplateParameters() {
  return {
      CountSpec("model_category_overrides", 0, 500, 0),
      CountSpec("annotation_category_overrides", 0, 500, 0),
      CountSpec("analytical_category_overrides", 0, 500, 0),
      CountSpec("import_category_overrides", 0, 500, 0),
      CountSpec("filter_overrides", 0, 200, 0),
      CountSpec("workset_overrides", 0, 200, 0),
      CountSpec("link_overrides", 0, 200, 0),
      ChoiceSpec("model_display", {"wireframe", "hidden", "shaded", "flat", "realistic"}, "shaded"),
      FlagSpec("shadows", false),
      FlagSpec("sketchy_lines", false),
      ChoiceSpec("lighting", {"none", "sun", "artificial", "both"}, "sun"),
      RealSpec("exposure", -5, 5, 0),
      FlagSpec("depth_cueing", false),
      ChoiceSpec("detail_level", {"coarse", "medium", "fine"}, "medium"),
      CountSpec("scale", 1, 10000, 100),
      RealSpec("view_range_cut_height", 0, 10, 1.2),
      ChoiceSpec("phase_filter", {"show_all", "show_new", "show_existing", "show_demolished"}, "show_all"),
      ChoiceSpec("discipline", {"architecture", "structure", "mechanical", "electrical", "plumbing", "coordination"}, "coordination"),
      ChoiceSpec("underlay_orientation", {"look_down", "look_up"}, "look_down"),
      ChoiceSpec("far_clipping", {"none", "clip_without_line", "clip_with_line"}, "none"),
      ChoiceSpec("parts_visibility", {"parts", "original", "both"}, "original"),
      ChoiceSpec("show_hidden_lines", {"by_discipline", "all", "none"}, "by_discipline"),
      ChoiceSpec("color_scheme_location", {"background", "foreground"}, "background"),
      ChoiceSpec("color_scheme", {"none", "rooms", "areas", "departments"}, "none"),
      FlagSpec("system_color_schemes", false),
      ChoiceSpec("analysis_display_style", {"none", "surface", "markers", "vectors"}, "none"),
      FlagSpec("sun_path", false),
      ChoiceSpec("orientation", {"project_north", "true_north"}, "project_north"),
      ChoiceSpec("visible_in_option", {"primary_only", "all_options"}, "primary_only"),
  };
}

// The include flags of a template: one flag per parameter, named like it, all off.
inline std::vector<Spec> ViewTemplateIncludes() {
  std::vector<Spec> out;
  for (const Spec& s : ViewTemplateParameters()) out.push_back(FlagSpec(s.name, false));
  return out;
}

inline Result ApplyViewTemplate(const Table& values, const Table& includes, Table& view) {
  std::vector<std::pair<std::string, std::string>> changes;
  for (const Spec& s : values.Specs())
    if (includes.Get(s.name) == "on") changes.push_back({s.name, values.Get(s.name)});
  return view.SetMany(changes);
}

// ---------------------------------------------------------------------------------------------------------------------------
// Other declared groups of settings.
inline std::vector<Spec> ViewCubeSettings() {
  return {
      FlagSpec("show_cube", true),
      FlagSpec("show_compass", true),
      ChoiceSpec("screen_position", {"top_right", "top_left", "bottom_right", "bottom_left"}, "top_right"),
      ChoiceSpec("size", {"tiny", "small", "normal", "large"}, "normal"),
      CountSpec("inactive_opacity", 0, 100, 50),
      FlagSpec("snap_to_closest", true),
      FlagSpec("keep_upright", true),
      FlagSpec("orient_to_view", true),
  };
}

inline std::vector<Spec> ScriptEditorSettings() {
  return {
      FlagSpec("show_run_preview", false),
      FlagSpec("show_edges", false),
      FlagSpec("isolate_selected", false),
      CountSpec("render_precision", 1, 1000, 128),
      CountSpec("backup_interval", 1, 1440, 60),
      ChoiceSpec("python_engine", {"classic", "modern"}, "modern"),
      FlagSpec("show_preview_bubbles", true),
      ChoiceSpec("connector_type", {"curved", "polyline"}, "curved"),
  };
}

inline std::vector<Spec> PrintSetupSettings() {
  return {
      ChoiceSpec("paper_size", {"a4", "a3", "a2", "a1", "a0", "letter", "tabloid"}, "a4"),
      ChoiceSpec("orientation", {"portrait", "landscape"}, "landscape"),
      ChoiceSpec("paper_placement", {"center", "offset"}, "center"),
      ChoiceSpec("hidden_line_views", {"vector", "raster"}, "vector"),
      CountSpec("zoom_percent", 25, 400, 100),
      ChoiceSpec("raster_quality", {"low", "general", "high", "presentation"}, "general"),
      ChoiceSpec("colors", {"color", "gray_scale", "black_lines"}, "color"),
  };
}

inline std::vector<Spec> ScheduleDisplaySettings() {
  return {
      FlagSpec("itemize_every_instance", true),
      FlagSpec("grand_totals", false),
      FlagSpec("grid_lines", true),
      FlagSpec("outline", false),
      FlagSpec("show_title", true),
      FlagSpec("show_headers", true),
      FlagSpec("blank_row_before_data", false),
      FlagSpec("totals_only", false),
  };
}

// ---------------------------------------------------------------------------------------------------------------------------
// The text layout of a schedule with two columns (Type, Count) under its display options. Lines, top to bottom: the title (show_title), the
// header (show_headers), a blank row (blank_row_before_data) and the data rows (hidden by totals_only) - one row per item when
// itemize_every_instance is on, else one row per distinct type in order of first appearance with the quantities added - then the grand total row
// (grand_totals). A row joins its two cells with " | " when grid_lines is on and with two spaces when it is off. outline adds a line of '-' as
// wide as the widest line above and below.
struct ScheduleItem {
  std::string type;
  long quantity = 0;
};

inline std::vector<std::string> ScheduleLines(const Table& options, const std::string& title, const std::vector<ScheduleItem>& items) {
  const std::string sep = options.Get("grid_lines") == "on" ? " | " : "  ";
  std::vector<std::string> lines;
  if (options.Get("show_title") == "on") lines.push_back(title);
  if (options.Get("show_headers") == "on") lines.push_back("Type" + sep + "Count");
  if (options.Get("totals_only") != "on") {
    if (options.Get("blank_row_before_data") == "on") lines.push_back(sep);
    if (options.Get("itemize_every_instance") == "on") {
      for (const ScheduleItem& it : items) lines.push_back(it.type + sep + std::to_string(it.quantity));
    } else {
      std::vector<ScheduleItem> groups;
      for (const ScheduleItem& it : items) {
        auto g = std::find_if(groups.begin(), groups.end(), [&](const ScheduleItem& x) { return x.type == it.type; });
        if (g == groups.end()) groups.push_back(it);
        else g->quantity += it.quantity;
      }
      for (const ScheduleItem& g : groups) lines.push_back(g.type + sep + std::to_string(g.quantity));
    }
  }
  if (options.Get("grand_totals") == "on") {
    long total = 0;
    for (const ScheduleItem& it : items) total += it.quantity;
    lines.push_back("Total" + sep + std::to_string(total));
  }
  if (options.Get("outline") == "on") {
    size_t width = 0;
    for (const std::string& l : lines) width = std::max(width, l.size());
    lines.insert(lines.begin(), std::string(width, '-'));
    lines.push_back(std::string(width, '-'));
  }
  return lines;
}

}  // namespace dino8::kernel::setting_tables
