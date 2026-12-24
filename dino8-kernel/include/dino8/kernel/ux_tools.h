#pragma once

// Small pieces of interface logic (namespace dino8::kernel::ux):
//  * FormatArchitectural: a length in inches as feet-and-inches text with zero feet and zero inches optionally left out;
//  * ModelStatistics: entity counts of a model with and without the entities inside nested components;
//  * JournalsToDelete: the clean-up rules that pick old journal files for deletion;
//  * PerpendicularGuide: the guide line through the cursor at right angles to an edge;
//  * ZoomToBorder: the plan view that fills the window with a rectangle dragged on the screen;
//  * LayoutColumns: how many columns of at least a given width fit a panel, and how wide each one is;
//  * LineWeight: how thick the lines of the interface are drawn, as a percentage that works together with the interface scale.

#include <optional>
#include <string>
#include <vector>

#include "dino8/kernel/ux_settings.h"
#include "dino8/kernel/ux_view.h"

namespace dino8::kernel::ux {

// `inches` as architectural text: feet, a quote, a hyphen, whole inches, an optional fraction, a double quote: 5'-3 1/2". The length is rounded to the nearest
// 1/denominator of an inch (halves away from zero) before it is split up; the fraction is written in lowest terms and only when it is not zero; whole inches
// 0 with a fraction give 0'-1/2"; a negative length gets a minus sign in front of everything (none if it rounds to zero). With `suppress_zero_feet` the
// feet part and its hyphen are left out when the feet are 0 (3 1/2" instead of 0'-3 1/2"); with `suppress_zero_inches` the hyphen and the inches part are left
// out when the inches and fraction are both 0 (5' instead of 5'-0"). A length of exactly zero after rounding with both options on is written 0".
// `denominator` must be a power of two from 1 to 256; any other gives the empty text. A length that is not finite, or above 1e12 inches in size, gives the empty text.
std::string FormatArchitectural(double inches, int denominator, bool suppress_zero_feet, bool suppress_zero_inches);

// ---------------------------------------------------------------------------------------------------------------------------------
struct EntityCounts {
  long long edges = 0, faces = 0, components = 0;   // components: instances of components
  bool operator==(const EntityCounts& o) const { return edges == o.edges && faces == o.faces && components == o.components; }
};

class ModelStatistics {
 public:
  // A component definition: the edges and faces it holds itself and the instances of other, already defined components placed in it (by definition name;
  // the same name may be listed several times). False (nothing changes) for an empty or repeated name, a negative count or an unknown nested name.
  bool DefineComponent(const std::string& name, long long edges, long long faces, const std::vector<std::string>& instances);
  // The model's own contents: edges, faces and instances placed directly in the model. False for a negative count or an unknown name.
  bool SetModel(long long edges, long long faces, const std::vector<std::string>& instances);
  // Without `nested` the list counts what lies directly in the model: its own edges and faces, and each instance placed in it as one component. With
  // `nested` every instance counts its definition's edges and faces too, and the instances inside it, at any depth, as often as they are placed.
  EntityCounts Count(bool nested) const;

 private:
  struct Def { std::string name; long long edges, faces; std::vector<int> instances; };
  bool Resolve(const std::vector<std::string>& names, std::vector<int>& out) const;
  EntityCounts Expand(const std::vector<int>& instances) const;
  std::vector<Def> defs_;
  long long edges_ = 0, faces_ = 0;
  std::vector<int> instances_;
};

// ---------------------------------------------------------------------------------------------------------------------------------
struct JournalFile {
  std::string name;
  long long modified_s = 0;   // seconds on any steady scale shared with `now_s`
};
struct CleanupRules {
  int max_age_days = 30;   // a journal older than this many days (strictly) is deleted ...
  int keep_newest = 3;     // ... unless it is one of this many most recently modified journals
  int max_files = 0;       // more than this many journals: the oldest ones beyond it are deleted whatever their age (0 = no limit)
};
// The names of the journals to delete, in the order of the input. A journal is deleted when (now - modified) is strictly more than max_age_days x 86400 seconds
// and it is not among the `keep_newest` newest by modified time (equal times: the one later in the input is the newer), or when it is not among the `max_files`
// newest (same ordering) with max_files above 0. Nullopt for a negative setting.
std::optional<std::vector<std::string>> JournalsToDelete(const std::vector<JournalFile>& files, long long now_s, const CleanupRules& rules);

// ---------------------------------------------------------------------------------------------------------------------------------
struct PerpendicularGuideResult {
  double foot_x = 0, foot_y = 0;   // the point of the edge's line nearest the cursor
  double dir_x = 0, dir_y = 0;     // unit direction of the guide, at right angles to the edge, pointing from the foot to the cursor
  double distance = 0;             // cursor to foot
  double t = 0;                    // foot = a + t (b - a)
  bool on_edge = false;            // 0 <= t <= 1
};
// The guide line through `cursor` at right angles to the edge a-b (plan view: x and y only). When the cursor lies on the edge's line the direction is the
// edge direction turned a quarter turn anticlockwise. Nullopt for an edge of zero length or any non-finite input.
std::optional<PerpendicularGuideResult> PerpendicularGuide(double ax, double ay, double bx, double by, double cx, double cy);

// ---------------------------------------------------------------------------------------------------------------------------------
struct ScreenRect { double x0, y0, x1, y1; };   // pixels, y downwards; the corners may be given in any order
// The plan view after dragging `border` in a window of `window_w` x `window_h` pixels that shows `view`: the centre moves to the world point under the
// middle of the border, and the view is zoomed by f = min(window_w / border width, window_h / border height), so the border fills the window in its
// limiting direction: both half sizes are divided by f. The window shows the view's width over window_w pixels across (x to the right, y up on screen
// means world y up). Nullopt for a window or border of zero or negative size, a view with a half size not above 0, or non-finite input.
std::optional<PlanView> ZoomToBorder(const PlanView& view, double window_w, double window_h, ScreenRect border);

// ---------------------------------------------------------------------------------------------------------------------------------
struct ColumnLayoutResult {
  std::vector<int> widths;   // pixels, left to right
  bool too_narrow = false;   // the panel is narrower than one column of the minimum width: the single column is made as wide as the panel allows
};
// The columns of a panel `panel_width` pixels wide with `padding` pixels at its left and right and `gap` pixels between columns: n is the largest count of
// columns of at least `min_column` pixels that fit (at least 1): n x min_column + (n - 1) x gap <= panel_width - 2 x padding. The columns fill the space
// exactly: their widths and the gaps add up to panel_width - 2 x padding, the widths differ by at most 1 pixel and the wider ones come first. When even one
// column of the minimum does not fit, there is one column as wide as the space (too_narrow). Empty widths for a panel width, minimum column width, gap or
// padding that is not valid (panel width and minimum above 0, gap and padding 0 or more) or a panel with no room inside its padding.
ColumnLayoutResult LayoutColumns(int panel_width, int min_column, int gap, int padding);

// ---------------------------------------------------------------------------------------------------------------------------------
class LineWeight {
 public:
  static constexpr int kMinPercent = 50;
  static constexpr int kMaxPercent = 400;
  static constexpr int kDefaultPercent = 100;
  bool SetPercent(int p);                 // 50..400 inclusive, else refused (false, unchanged)
  int Percent() const { return percent_; }
  // The thickness in whole pixels of an interface line whose thickness at 100 % weight and 100 % scale is `base_px`: base_px x weight / 100 x scale / 100,
  // rounded to the nearest whole pixel (halves up) but never below 1 pixel. 0 for a base that is not above 0 or not finite.
  int Pixels(double base_px, const UiScale& scale) const;
  std::string ToText() const;             // "line_weight_percent=N"
  static bool FromText(const std::string& text, LineWeight& out);   // false (out unchanged) if missing, repeated, not a whole number or outside 50..400

 private:
  int percent_ = kDefaultPercent;
};

}  // namespace dino8::kernel::ux
