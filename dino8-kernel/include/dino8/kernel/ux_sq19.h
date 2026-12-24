#pragma once
// Interface logic of the nineteenth wave (namespace dino8::kernel::ux), headless and written from the plain behaviour of each item:
//  * SnapMagnet, ApplyMagnet: whether the drawn cursor is pulled onto the snap point it is near;
//  * KeyboardEntryMode, ChooseInputPoint: whether typed coordinates or a running snap decide the point;
//  * ViewUndoLog: undo steps for view changes, with zoom and pan changes merged into one step on request;
//  * ParallelGuide: the guide line through the cursor parallel to an edge;
//  * ParseLocalizedNumber, ParseNumberList: numbers typed with a comma or a period, with grouping marks, and lists of them;
//  * NumpadEmulation: the number row standing in for the numeric keypad;
//  * PanView, PanViewDirection, OrbitView, CenterViewOn: view changes that never touch model data;
//  * ViewRange: the vertical limits of a plan view, the lowest being the view depth;
//  * AutosaveInterval: the time between automatic saves.
#include <optional>
#include <string>
#include <vector>

#include "dino8/kernel/types.h"
#include "dino8/kernel/ux_sq16.h"
#include "dino8/kernel/ux_snap.h"
#include "dino8/kernel/ux_snap_settings.h"

namespace dino8::kernel::ux {

// ---------------------------------------------------------------------------------------------------------------------------------
// Snap magnet. With the magnet on (the default) the cursor that is drawn jumps onto the snap point as soon as one is found within the radius; with it off the
// cursor is drawn where the pointer is, but the snap is still found and a pick still lands on it.
class SnapMagnet {
 public:
  void SetOn(bool on) { on_ = on; }
  bool On() const { return on_; }
  std::string ToText() const;   // "snap_magnet=1" (or 0) and a line break
  static bool FromText(const std::string& text, SnapMagnet& out);   // false (out unchanged) if the line is missing, repeated, has another value, or other text is there
 private:
  bool on_ = true;
};

struct MagnetResult {
  Point3d cursor;                // where the cursor is drawn
  Point3d picked;                // the point a click would give: the snap point if one was found, else the pointer position
  std::optional<SnapHit> hit;    // the snap found (ResolveSnap with the same arguments)
  bool pulled = false;           // the drawn cursor was moved off the pointer position onto the snap point
};
MagnetResult ApplyMagnet(const SnapMagnet& magnet, const SnapSettings& settings, const std::string& tool, const SnapScene& scene, Point3d pointer, double radius,
                         const std::optional<Point3d>& base = std::nullopt);

// ---------------------------------------------------------------------------------------------------------------------------------
// What decides the point when coordinates are typed while a running snap has found a point.
//  Snaps: the snap wins; Keyboard: the typed coordinates win; KeyboardExceptScripts: the typed coordinates win unless they come from a script (then the snap
//  wins).
enum class KeyboardEntryMode { Snaps, Keyboard, KeyboardExceptScripts };
const char* KeyboardEntryName(KeyboardEntryMode m);                          // "snaps", "keyboard", "keyboard-except-scripts"
bool ParseKeyboardEntry(const std::string& text, KeyboardEntryMode& out);    // those names in any letter case, blanks around ignored; else false (out untouched)
std::string KeyboardEntryToText(KeyboardEntryMode m);                        // "keyboard_entry=keyboard" and a line break
bool KeyboardEntryFromText(const std::string& text, KeyboardEntryMode& out); // false (out unchanged) unless exactly one such line and nothing else

struct TypedPoint {
  Point3d point;
  bool from_script = false;   // the coordinates were not typed by the user but come from a script or macro
};
// The point to use. Nothing typed: the snap point if there is one, else the pointer. Typed coordinates with no snap found: the typed point. Both: by the mode.
Point3d ChooseInputPoint(KeyboardEntryMode mode, const std::optional<TypedPoint>& typed, const std::optional<Point3d>& snap, const Point3d& pointer);

// ---------------------------------------------------------------------------------------------------------------------------------
enum class ChangeKind { Edit, Zoom, Pan };
// Undo steps for a drawing. With `combine` on (the default), a zoom or pan that follows directly after another zoom or pan joins that step: the step then counts
// both and shows the label of the newest. An edit never joins and never gets joined, a record after an undo or redo starts its own step (nothing is merged
// across an undo), and recording anything ends the redo chain. With `combine` off every change is a step of its own.
class ViewUndoLog {
 public:
  struct Step {
    ChangeKind kind = ChangeKind::Edit;   // the kind of the first change of the step
    std::string label;                    // the label of the newest change of the step
    int count = 1;                        // how many changes the step holds
  };
  void SetCombine(bool on) { combine_ = on; }
  bool Combine() const { return combine_; }
  // Records a change; true if it joined the previous step (no new step).
  bool Record(ChangeKind kind, const std::string& label);
  const std::vector<Step>& UndoSteps() const { return undo_; }   // oldest first
  size_t RedoDepth() const { return redo_.size(); }
  // Undoes the newest step as a whole; the number of changes it held, 0 if there is nothing to undo. Redo is the same the other way.
  int Undo();
  int Redo();
  std::string ToText() const;   // "combine_zoom_pan=1" (or 0) and a line break
  static bool FromText(const std::string& text, bool& combine_out);   // false (out unchanged) if the line is missing, repeated, has another value or other text is there
 private:
  bool combine_ = true;
  bool fresh_ = false;   // the last thing that happened was a Record
  std::vector<Step> undo_, redo_;
};

// ---------------------------------------------------------------------------------------------------------------------------------
struct ParallelGuideResult {
  double dir_x = 0, dir_y = 0;   // unit direction of the guide: the direction of the edge from a to b
  double offset = 0;             // signed distance from the edge's line to the cursor, positive on the left of a -> b (the side of the quarter turn anticlockwise)
  double distance = 0;           // |offset|
  double t = 0;                  // the cursor projected on the edge's line is a + t (b - a)
  bool on_line = false;          // distance <= 1e-12: the guide is the edge's own line
  bool alongside_edge = false;   // 0 <= t <= 1: the cursor lies between the two ends, seen from the edge
};
// The guide line through `cursor` parallel to the edge a-b (plan view: x and y only). Nullopt for an edge of zero length or any non-finite input.
std::optional<ParallelGuideResult> ParallelGuide(double ax, double ay, double bx, double by, double cx, double cy);

// ---------------------------------------------------------------------------------------------------------------------------------
struct NumberParse {
  bool ok = false;
  double value = 0;
  std::string message;   // for a refused text: what is wrong, in plain words, quoting the text; empty when ok
};
// Reads a number the way people write it in different countries. Blanks around the text are ignored. Parts: an optional sign (+ or -), digits with decimal and
// grouping marks, an optional exponent (e or E, optional sign, digits).
//  * Decimal mark: ',' or '.'. If both appear, the one that comes last is the decimal mark and the other one groups; if only one of them appears, once, it is the
//    decimal mark ("1,5" and "1.5" are 1.5, and so is "1,234" = 1.234); if only one of them appears more than once it groups ("1,234,567" = 1234567).
//  * Grouping marks: ',' '.' (as above), a blank, a no-break space (U+00A0), a narrow no-break space (U+202F), an apostrophe (') and a right single quote (U+2019).
//    Groups must be regular: 1 to 3 digits, then groups of exactly three, or (Indian style) 1 to 2 digits, then groups of two, then a last group of three
//    ("12,34,567"). A grouping mark may not touch the decimal mark, and may not be in the fraction part.
//  * Refused with a message: empty text, a character that does not belong, no digits, two decimal marks, a misplaced grouping mark, an exponent without digits,
//    a result that is not finite.
NumberParse ParseLocalizedNumber(const std::string& text);

struct NumberListParse {
  bool ok = false;
  std::vector<double> values;
  std::string message;   // the message of the first item refused; empty when ok
};
// Items separated by ';', a tab or a line break (any of them, mixed); if none of these appears, by a comma followed by a blank (", "); if neither appears, the
// text is one item. Empty items are refused ("1;;2"), blanks around an item are ignored, a final separator is refused as an empty item.
NumberListParse ParseNumberList(const std::string& text);

// ---------------------------------------------------------------------------------------------------------------------------------
// The number row standing in for the numeric keypad, for keyboards without one. With the setting on (default off) the keys '1' to '9' and '0' of the number
// row give the keypad keys "Numpad1" to "Numpad9" and "Numpad0"; every other key, and every key while the setting is off, is passed on unchanged.
class NumpadEmulation {
 public:
  void SetOn(bool on) { on_ = on; }
  bool On() const { return on_; }
  std::string Translate(const std::string& key) const;
  std::string ToText() const;   // "emulate_numpad=0" (or 1) and a line break
  static bool FromText(const std::string& text, NumpadEmulation& out);   // false (out unchanged) if the line is missing, repeated, has another value or other text is there
 private:
  bool on_ = false;
};

// ---------------------------------------------------------------------------------------------------------------------------------
// View changes of a ViewCamera (ux_sq16.h). They return a new camera and never change their input; nullopt when the camera is not valid (eye and target apart,
// an up direction that is not zero and not along the view, a field of view above 0 and below 180 degrees, an orthographic half height above 0, finite numbers).
// Only the camera moves: the model is not an argument.
// Pan (a drag): the picture follows the pointer. A drag of (dx_px, dy_px) pixels (dy_px positive upwards on the screen) in a viewport `viewport_h_px` pixels high
// moves eye and target by -dx_px s right - dy_px s up, with s = visible height / viewport_h_px (perspective: the height of the plane through the target,
// 2 d tan(fov / 2); orthographic: 2 half height), right = unit(forward x up) and up = right x forward. Refused too for a viewport height not above 0.
std::optional<ViewCamera> PanView(const ViewCamera& v, double dx_px, double dy_px, double viewport_h_px);
enum class PanDirection { Left, Right, Up, Down };
// Pan by a step: eye and target move `fraction` of the visible height (as above) in the named direction of the picture (Left is minus right, Up is plus up).
// Refused too for a fraction below 0.
std::optional<ViewCamera> PanViewDirection(const ViewCamera& v, PanDirection dir, double fraction);
// Orbit about the target keeping the distance: first by `yaw_deg` about the camera's up axis (positive moves the eye towards the right of the picture), then by
// `pitch_deg` about the camera's right axis (positive raises the eye); target, distance, projection and the visible area stay, and the up direction of the result
// is a unit vector that turned with the camera.
std::optional<ViewCamera> OrbitView(const ViewCamera& v, double yaw_deg, double pitch_deg);
// Centre the view on a point: eye and target move together by the vector from the target to `p`; viewing direction, distance, up and projection stay.
std::optional<ViewCamera> CenterViewOn(const ViewCamera& v, Point3d p);

// ---------------------------------------------------------------------------------------------------------------------------------
// The vertical limits of a plan view, as elevations: top >= cut plane >= bottom >= view depth (the view depth is the lowest level that can be seen).
enum class RangeClass {
  Hidden,   // outside the range: wholly above `top` or wholly below `depth`
  Above,    // seen between the cut plane and the top (its lowest point is above the cut plane, its lowest point is not above `top`)
  Cut,      // crossed by the cut plane (lowest point <= cut <= highest point), inside the range
  Below,    // wholly below the cut plane and its highest point is at or above `bottom`
  Beyond,   // its highest point is below `bottom` but at or above the view depth: shown, as what lies beyond the range
};
struct ViewRange {
  double top = 2.3, cut = 1.2, bottom = 0.0, depth = 0.0;
  bool Valid() const;   // all four finite and top >= cut >= bottom >= depth
  // An element spanning the elevations z_low to z_high (any order). Nullopt for a range that is not valid or a non-finite elevation.
  // Hidden when z_high < depth or z_low > top; else Cut when z_low <= cut <= z_high; else Above when z_low > cut; else Below when z_high >= bottom; else Beyond.
  std::optional<RangeClass> Classify(double z_low, double z_high) const;
  std::string ToText() const;   // "view_range=<top>,<cut>,<bottom>,<depth>" with each in the shortest text that reads back exactly, and a line break
  static std::optional<ViewRange> FromText(const std::string& text);   // nullopt unless exactly that one line with four numbers that make a valid range
};

// ---------------------------------------------------------------------------------------------------------------------------------
// The time between automatic saves, in whole minutes: 1 to 1440, or 0 for no automatic saving. The default is 10.
class AutosaveInterval {
 public:
  static constexpr int kMaxMinutes = 1440;
  static constexpr int kDefaultMinutes = 10;
  bool SetMinutes(int minutes);   // 0 to 1440 inclusive, else refused (false, unchanged)
  int Minutes() const { return minutes_; }
  // A save is due when saving is on, the project has changes that are not saved, and `minutes_since_save` (not a NaN) is at least the interval (exactly the interval counts).
  bool Due(double minutes_since_save, bool has_unsaved_changes) const;
  // Minutes left until the next save (0 when it is due now); nullopt when saving is off or there is nothing unsaved. A negative time since the last save counts as 0.
  std::optional<double> MinutesLeft(double minutes_since_save, bool has_unsaved_changes) const;
  std::string ToText() const;   // "autosave_minutes=10" and a line break
  static bool FromText(const std::string& text, AutosaveInterval& out);   // false (out unchanged) if missing, repeated, not a whole number, outside 0..1440 or other text is there
 private:
  int minutes_ = kDefaultMinutes;
};

}  // namespace dino8::kernel::ux
