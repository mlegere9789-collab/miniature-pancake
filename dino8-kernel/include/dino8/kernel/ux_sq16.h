#pragma once

// Interface logic of the sixteenth wave (namespace dino8::kernel::ux), headless and written from the plain behaviour of each item:
//  * ReopenRecent: opening an entry of the recent files list;
//  * ResetShortcuts: back to the default keyboard shortcuts;
//  * SequenceShortcuts: two-letter key sequences that start commands;
//  * PromptHistory: how many lines of the command line history are kept;
//  * CrosshairSize: the length of the arms of the cursor crosshair;
//  * SelectionSets: named selections that can be recalled;
//  * PolarPoint, SnapFromReference, OrthoConstrain: typed offsets (distance and angle, or x,y,z) and the ortho constraint of a picked point;
//  * ViewCamera with RollView, DollyView, ToggleProjection and FrameAllBoxes: view changes that never touch model data;
//  * ScreenCalibration: pixels per inch of the screen, for a zoom that shows true size;
//  * InkForBackground and DisplayColoursFor: black or white crosshair and dynamic-draw colours by the brightness of the background.

#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/types.h"
#include "dino8/kernel/units.h"
#include "dino8/kernel/ux_select.h"
#include "dino8/kernel/ux_settings.h"
#include "dino8/kernel/ux_theme.h"
#include "dino8/kernel/ux_view.h"

namespace dino8::kernel::ux {

// ---------------------------------------------------------------------------------------------------------------------------------
struct ReopenResult {
  enum class Status { Opened, Missing, BadIndex };
  Status status = Status::BadIndex;
  std::string path;   // the entry that was chosen (empty for BadIndex)
};
// Opens entry `index` of the list (0 is the newest). `exists` says whether a path can still be opened. Opened: the entry becomes the newest one (the others keep
// their order). Missing: the file is gone, so the entry is removed from the list (the others keep their order) and nothing is opened. BadIndex: the index is
// negative or past the last entry, nothing changes.
ReopenResult ReopenRecent(RecentFileList& list, int index, const std::function<bool(const std::string&)>& exists);

// ---------------------------------------------------------------------------------------------------------------------------------
struct ResetReport {
  int removed = 0;    // bindings that were in the map and are not default bindings (a default chord now bound to another command counts here too)
  int restored = 0;   // default bindings that were missing from the map
  int kept = 0;       // bindings that were already exactly a default binding
};
// Makes the map equal to DefaultShortcuts(): every user binding goes, every default binding is back.
ResetReport ResetShortcuts(ShortcutMap& map);

// ---------------------------------------------------------------------------------------------------------------------------------
// Key sequences of exactly two letters (the letters are read in either case) bound to command names. After a first letter that starts some sequence the
// next key completes it; a second key that does not complete a bound sequence ends the attempt (and is not read again as a first key).
class SequenceShortcuts {
 public:
  enum class BindResult { Bound, Unchanged, Replaced, Conflict, Invalid };
  enum class KeyStatus { Pending, Run, NoMatch };
  struct KeyResult {
    KeyStatus status = KeyStatus::NoMatch;
    std::string command;   // set for Run
  };
  static constexpr int kDefaultTimeoutMs = 1500;
  static constexpr int kMinTimeoutMs = 200;
  static constexpr int kMaxTimeoutMs = 10000;

  // Binds two letters to a command. Invalid: not exactly two ASCII letters, or an empty command. A sequence bound to another command is a Conflict (nothing
  // changes) unless `replace` is true (then Replaced); the same pair again is Unchanged.
  BindResult Bind(const std::string& keys, const std::string& command, bool replace = false);
  bool Unbind(const std::string& keys);                    // false if it was not bound
  std::string CommandFor(const std::string& keys) const;   // empty if none
  size_t Size() const { return bindings_.size(); }
  // The time allowed between the two keys, 200 to 10000 ms (default 1500); anything else is refused (false, unchanged).
  bool SetTimeoutMs(int ms);
  int TimeoutMs() const { return timeout_ms_; }
  // A key is pressed at `time_ms` (any steady scale). A key that is not an ASCII letter ends a pending sequence and gives NoMatch. With nothing pending a letter
  // that starts a bound sequence gives Pending, any other letter NoMatch. With a first letter pending: if more than TimeoutMs() ms have passed since it (exactly
  // the timeout still counts), the attempt is dropped and this key is read as a first key; otherwise the pair gives Run with its command when it is bound and
  // NoMatch when it is not, and either way nothing is pending afterwards.
  KeyResult Press(char key, long long time_ms);
  bool IsPending() const { return pending_; }
  // "<KEYS>=<command>" per line, upper case keys sorted, ends with a newline.
  std::string ToText() const;

 private:
  std::map<std::string, std::string> bindings_;   // upper case keys -> command
  int timeout_ms_ = kDefaultTimeoutMs;
  bool pending_ = false;
  char first_ = 0;
  long long first_time_ = 0;
};

// ---------------------------------------------------------------------------------------------------------------------------------
// The lines of the command line history that are kept, newest last. A text with line breaks is stored as one line per non-empty piece.
class PromptHistory {
 public:
  static constexpr int kMaxLines = 2048;
  static constexpr int kDefaultLines = 400;
  bool SetCapacity(int n);   // 0 to 2048 inclusive, else refused (false, unchanged); lowering it drops the oldest lines at once
  int Capacity() const { return capacity_; }
  void Add(const std::string& text);
  const std::vector<std::string>& Lines() const { return lines_; }   // oldest first
  // The last `n` lines (all of them if fewer; none for n <= 0), oldest first.
  std::vector<std::string> Last(int n) const;
  std::string ToText() const;   // "prompt_history_lines=N"
  static bool FromText(const std::string& text, PromptHistory& out);   // false (out unchanged) if missing, repeated, not a whole number or out of 0..2048

 private:
  void Trim();
  int capacity_ = kDefaultLines;
  std::vector<std::string> lines_;
};

// ---------------------------------------------------------------------------------------------------------------------------------
struct CrosshairArms {
  double hx0 = 0, hx1 = 0, hy = 0;   // the horizontal line runs from (hx0, hy) to (hx1, hy)
  double vx = 0, vy0 = 0, vy1 = 0;   // the vertical line runs from (vx, vy0) to (vx, vy1)
};
class CrosshairSize {
 public:
  static constexpr int kMinPercent = 1;
  static constexpr int kMaxPercent = 100;
  static constexpr int kDefaultPercent = 5;
  bool SetPercent(int p);   // 1 to 100 inclusive, else refused (false, unchanged)
  int Percent() const { return percent_; }
  // The lines through the cursor (screen pixels, x right, y down) in a viewport `view_w` x `view_h` pixels: the horizontal line is percent / 100 of the width
  // long and the vertical one percent / 100 of the height long, each centred on the cursor. At 100 percent both run across the whole viewport (x from 0 to
  // view_w, y from 0 to view_h) wherever the cursor is. Nullopt for a viewport side that is not above 0 or any non-finite number.
  std::optional<CrosshairArms> Arms(double cursor_x, double cursor_y, double view_w, double view_h) const;
  std::string ToText() const;   // "crosshair_percent=N"
  static bool FromText(const std::string& text, CrosshairSize& out);   // false (out unchanged) if missing, repeated, not a whole number or out of 1..100

 private:
  int percent_ = kDefaultPercent;
};

// ---------------------------------------------------------------------------------------------------------------------------------
// Named selections. Names have blanks around them removed and are case sensitive.
class SelectionSets {
 public:
  // Stores `ids` under a name (replacing an earlier set of that name; an empty set is allowed). False (nothing changes) for an empty name.
  bool Store(const std::string& name, const std::set<int>& ids);
  // Stores the current selection of the model.
  bool StoreCurrent(const std::string& name, const SelectionModel& model);
  bool Has(const std::string& name) const;
  bool Remove(const std::string& name);                // false if there is no such set
  std::vector<std::string> Names() const;              // sorted
  // The ids of a set, ascending; empty for an unknown name.
  std::vector<int> Members(const std::string& name) const;
  // The model's selection is replaced by the members of the set that can be picked now (they exist, are visible unless hidden objects are revealed, and pass
  // the picking filters). Returns how many were selected; nullopt (the selection unchanged) for an unknown name.
  std::optional<int> Recall(SelectionModel& model, const std::string& name) const;

 private:
  static std::string Trim(const std::string& s);
  std::map<std::string, std::set<int>> sets_;
};

// ---------------------------------------------------------------------------------------------------------------------------------
// Typed offsets. The drawing plane is given by its x and y directions (any length above 0, at right angles); the plane's z direction is x cross y.
// "distance<angle": the point at `distance` from `from` in the direction `angle` degrees counter-clockwise from the plane's x direction, in the plane.
// A negative distance goes the opposite way. Blanks around the parts are ignored. Nullopt for any other text (a missing part, a second '<', letters, a
// number that is not finite), or for plane directions that are zero or not at right angles.
std::optional<Point3d> PolarPoint(const std::string& text, const Point3d& from, const Vector3d& x_dir = Vector3d(1, 0, 0), const Vector3d& y_dir = Vector3d(0, 1, 0));
// The From snap: the point at an offset from a reference point. The offset is typed either as "distance<angle" (as above) or as "dx,dy" or "dx,dy,dz" along the
// plane's x, y and z directions (blanks around each number ignored). Nullopt for anything else.
std::optional<Point3d> SnapFromReference(const Point3d& reference, const std::string& offset, const Vector3d& x_dir = Vector3d(1, 0, 0),
                                         const Vector3d& y_dir = Vector3d(0, 1, 0));
// The ortho constraint: the picked point `cursor` is moved onto the line through `base` along the view's right direction or the view's up direction, whichever
// of the two the cursor lies nearer to (its larger offset component; a tie goes to the right direction); the part of the offset along the viewing direction is
// dropped. Nullopt for directions that are zero or not at right angles.
std::optional<Point3d> OrthoConstrain(const Point3d& base, const Point3d& cursor, const Vector3d& right, const Vector3d& up);

// ---------------------------------------------------------------------------------------------------------------------------------
struct ViewCamera {
  Point3d eye{0, -10, 0};
  Point3d target{0, 0, 0};
  Vector3d up{0, 0, 1};
  bool orthographic = false;
  double fov_degrees = 50.0;          // full angle across the narrower side, perspective only
  double ortho_half_height = 1.0;     // half the height of the visible area, orthographic only
};
// All of these return a new camera and never change their input; nullopt (the caller keeps its view) when the camera is not valid: eye and target apart, an up
// direction that is not zero and not along the view, a field of view above 0 and below 180 degrees, an orthographic half height above 0, finite numbers.
// Roll: the camera turns by `degrees` about its viewing axis, counter-clockwise as seen from behind the camera (right-hand rule about the direction from the
// target to the eye); eye and target stay; the up direction of the result is a unit vector.
std::optional<ViewCamera> RollView(const ViewCamera& v, double degrees);
// Dolly: the eye moves `distance` towards the target (a negative distance moves it away), the target stays. Refused when the eye would reach or pass the target.
// An orthographic camera also scales its visible area by the new distance over the old (it shows less when moved closer).
std::optional<ViewCamera> DollyView(const ViewCamera& v, double distance);
// Switches projection keeping the same visible area on the plane through the target at right angles to the view: to orthographic the half height becomes
// d tan(fov / 2) (d = eye to target); to perspective the eye moves along the viewing axis to d = half height / tan(fov / 2).
std::optional<ViewCamera> ToggleProjection(const ViewCamera& v);
// Frame all: the target becomes the centre of the union of the boxes and the whole union fits (its bounding sphere, radius half its diagonal): a perspective eye
// moves along its viewing direction to d = radius / sin(fov / 2); an orthographic camera keeps its distance and gets half height = radius. Refused as FrameBoxes
// is (no boxes, a box with a minimum above its maximum, a union of zero size).
std::optional<ViewCamera> FrameAllBoxes(const ViewCamera& v, const std::vector<Box3>& boxes);

// ---------------------------------------------------------------------------------------------------------------------------------
class ScreenCalibration {
 public:
  // A line the program drew `drawn_px` pixels long measures `measured_mm` millimetres on a ruler held against the screen. Nullopt unless both are finite and above 0.
  static std::optional<ScreenCalibration> FromMeasurement(double drawn_px, double measured_mm);
  // The pixel size of the screen and the length of its diagonal in inches (square pixels). Nullopt unless all three are finite and above 0.
  static std::optional<ScreenCalibration> FromDiagonal(int width_px, int height_px, double diagonal_inches);
  double PixelsPerInch() const { return ppi_; }
  double MillimetresPerPixel() const { return 25.4 / ppi_; }
  // The width in model units that a viewport `viewport_px` pixels wide shows at zoom 1 to 1, where a length of the model unit takes up exactly that length on
  // the screen (a metre of model is a metre on the glass). Nullopt for a unit with no length, or a width below 0.
  std::optional<double> ModelWidthAtOneToOne(UnitSystem unit, double viewport_px) const;
  std::string ToText() const;   // "screen_pixels_per_inch=<shortest text that reads back exactly>"
  static bool FromText(const std::string& text, ScreenCalibration& out);   // false (out unchanged) if missing, repeated or not a number above 0

 private:
  double ppi_ = 96.0;
};

// ---------------------------------------------------------------------------------------------------------------------------------
enum class Ink { Black, White };
// The colour that shows best on the background: black or white, whichever has the higher WCAG 2 contrast ratio against it.
Ink InkForBackground(Rgb background);
Rgb InkRgb(Ink ink);
struct ElementColours {
  Rgb crosshair;
  Rgb dynamic_draw;
};
// With the switch on, the crosshair and the dynamic-draw colours are the ink for the background; with it off they are the colours configured.
ElementColours DisplayColoursFor(bool switch_by_background, Rgb background, const ElementColours& configured);

}  // namespace dino8::kernel::ux
