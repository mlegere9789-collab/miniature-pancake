#pragma once

// Interface logic of the twenty-third wave (namespace dino8::kernel::ux), headless and written from the plain behaviour of each item:
//  * ActiveMonitor, PlacePopup: a popup menu is placed inside the monitor the pointer is on and never clips;
//  * CustomScale: a drawing scale ratio typed by the user ("1:50");
//  * ResetViewTarget, ZoomView, ViewLock: view changes of a ViewCamera that never touch model data;
//  * SaveWithBackup, IncrementalSavePolicy: the backup copy written with each save and the unused space an incremental save may leave in a file;
//  * CommandNames: English command names typed with or without the underscore prefix in a localized build;
//  * CurveSmoothness, ArcPolyline: the number of straight segments an arc or circle is drawn with;
//  * ShortcutEditor, RecentFilesEditor: preference edits (restore a key map item, restore all key maps, reset the recent files) that are one undo step each.

#include <optional>
#include <string>
#include <vector>

#include "dino8/kernel/types.h"
#include "dino8/kernel/ux_settings.h"
#include "dino8/kernel/ux_sq16.h"

namespace dino8::kernel::ux {

// ---------------------------------------------------------------------------------------------------------------------------------
struct PopupRect { int x = 0, y = 0, w = 0, h = 0; };   // pixels; x to the right, y downwards; covers x..x+w-1 and y..y+h-1

// The monitor a point (the pointer) belongs to: the first monitor whose rectangle contains it (left and top edges inside, right and bottom edges outside); a
// point on no monitor belongs to the monitor nearest to it (the distance to the rectangle, ties to the earlier one). Monitors with a width or height not above 0
// are ignored. Nullopt when no monitor is left. Returns the index in `monitors`.
std::optional<size_t> ActiveMonitor(int px, int py, const std::vector<PopupRect>& monitors);

// The place of a popup of size w x h opened at the point (ax, ay) inside `monitor`: first with its top left corner at the point; a popup that would reach past
// the right edge opens to the left of the point instead (its right edge at ax), a popup that would reach past the bottom opens above it (its bottom edge at ay);
// a popup that then still does not fit is moved to the nearest place inside the monitor; a popup larger than the monitor is cut down to the size of the monitor.
// The result is always inside the monitor, also for a point outside it. Nullopt for a popup or monitor with a width or height not above 0.
std::optional<PopupRect> PlacePopup(int ax, int ay, int w, int h, const PopupRect& monitor);

struct PlacedPopup { size_t monitor = 0; PopupRect rect; };
// ActiveMonitor then PlacePopup: used again with the new list whenever the displays change. Nullopt as either of them.
std::optional<PlacedPopup> PlacePopupOnDisplays(int ax, int ay, int w, int h, const std::vector<PopupRect>& monitors);

// ---------------------------------------------------------------------------------------------------------------------------------
// A drawing scale "paper : model": `paper` units on the sheet stand for `model` units of the model (1:50 draws a 5 m wall 0.1 m long).
class CustomScale {
 public:
  // Both numbers finite and above 0, else refused.
  static std::optional<CustomScale> Make(double paper, double model);
  // "paper:model" with a plain decimal number on each side (digits, then optionally a point and at least one digit; no sign, exponent or grouping), blanks around both
  // numbers and around the colon allowed; both numbers above 0. Refused for anything else.
  static std::optional<CustomScale> Parse(const std::string& text);
  double Paper() const { return paper_; }
  double Model() const { return model_; }
  double Ratio() const { return paper_ / model_; }               // paper length per model length
  double ToPaper(double model_length) const { return model_length * paper_ / model_; }
  double ToModel(double paper_length) const { return paper_length * model_ / paper_; }
  std::string Text() const;                                      // "1:50": each number in the shortest form that reads back exactly, no blanks
 private:
  double paper_ = 1, model_ = 1;
};

// ---------------------------------------------------------------------------------------------------------------------------------
// View changes of a ViewCamera (ux_sq16.h): they return a new camera, never change their input and take no model. Nullopt (the caller keeps its view) for a camera
// that is not valid (eye and target apart, an up direction that is not zero and not along the view, a field of view above 0 and below 180 degrees, an orthographic
// half height above 0, finite numbers) and for the other refusals named at each one.
//
// Reset target: the target of a perspective view goes back to `point` (the world origin by default); the eye, the field of view and the up direction stay. Refused
// for an orthographic camera, for a point that is not finite or is the eye, and for a point that puts the new viewing direction along the up direction.
std::optional<ViewCamera> ResetViewTarget(const ViewCamera& v, Point3d point = Point3d(0, 0, 0));
// Zoom by a factor (finite, above 0; above 1 shows less): the target stays; a perspective eye moves along its viewing direction to the distance d / factor (d the
// old distance); an orthographic camera keeps its eye and gets half height / factor.
std::optional<ViewCamera> ZoomView(const ViewCamera& v, double factor);

// Zoom to selection: frames the boxes of the selected objects with a margin. The target becomes the centre of the box that contains them all; the frame must show the
// bounding sphere of that box (radius r = half its diagonal) enlarged by `margin` (a fraction of r, 0 to 1: 0.1 leaves a tenth of the radius free all round): a
// perspective eye moves along its viewing direction (target to eye, kept) to the distance r (1 + margin) / sin(fov / 2); an orthographic camera keeps its distance
// and gets half height r (1 + margin). Refused for no boxes, a box with a minimum above its maximum or a number that is not finite, a box union of zero size, a
// margin outside 0..1, and an invalid camera.
std::optional<ViewCamera> FrameSelection(const ViewCamera& v, const std::vector<Box3>& boxes, double margin);

// The view locked to an object: while the lock is on, moving the locked object by a vector moves the eye and target of the view by the same vector.
class ViewLock {
 public:
  // Locks to the active object (a lock to another object is replaced). False (nothing changes) when no object is active.
  bool LockToActive(std::optional<int> active_id);
  // Removes the lock; true when there was one. The view stays where it is.
  bool Clear();
  std::optional<int> Locked() const { return locked_; }
  // The object `object_id` moved from `from` to `to`: with the lock on that object eye and target move by to - from (direction, distance, up and projection
  // stay); with no lock, a lock on another object, or a point that is not finite, the camera comes back as it was.
  ViewCamera Follow(const ViewCamera& v, int object_id, Point3d from, Point3d to) const;
 private:
  std::optional<int> locked_;
};

// ---------------------------------------------------------------------------------------------------------------------------------
// Saves `content` to the file `path`, replacing what was there. With `make_backup` on and an existing file at `path`, the bytes it held are first written to
// "<path>.bak" (an older .bak is replaced); with no file there yet no .bak is made; with `make_backup` off an existing .bak is left as it is. False when either
// file cannot be written; the file at `path` is then as it was.
bool SaveWithBackup(const std::string& path, const std::string& content, bool make_backup);

// How much unused space an incremental save may leave in a file, as a percentage of the whole file: 0 to 100, default 50.
class IncrementalSavePolicy {
 public:
  static constexpr int kDefaultPercent = 50;
  bool SetPercent(int percent);   // 0 to 100 inclusive, else refused (false, unchanged)
  int Percent() const { return percent_; }
  // A file of `total_bytes` (the unused space included) holds `unused_bytes` that no longer belong to the document. A full save (which leaves no unused space)
  // is needed when the unused space is more than Percent() of the file: 100 x unused > Percent() x total (exactly at the limit an incremental save is still fine).
  // An empty file (total 0) needs none. Nullopt for a negative size or unused space above the total.
  std::optional<bool> NeedsFullSave(long long unused_bytes, long long total_bytes) const;
  std::string ToText() const;   // "incremental_save_percent=50" and a line break
  static bool FromText(const std::string& text, IncrementalSavePolicy& out);   // false (out unchanged) if missing, repeated, not a whole number, outside 0..100 or other text is there
 private:
  int percent_ = kDefaultPercent;
};

// ---------------------------------------------------------------------------------------------------------------------------------
// The commands of a build in another interface language, each with its English name and its name in that language. A name is one word of letters, digits and
// '-' (no blanks, no leading '_'); names are compared without regard to the case of ASCII letters.
class CommandNames {
 public:
  // Adds a command. `localized` may be empty (the command has only its English name). Refused (false, nothing added) for a name that is not a valid name, an English
  // name already used by another command's English name, or a localized name already used by another command's localized name.
  bool Add(const std::string& english, const std::string& localized);
  // What typed text runs (blanks around it removed): "_Name" is the English name Name of a command; a bare word is first a localized name, then an English name.
  // Returns the English name of the command as it was added; nullopt when the text names no command (also "_" alone and a word with a blank inside).
  std::optional<std::string> Resolve(const std::string& text) const;
 private:
  struct Entry { std::string english, localized; };
  std::vector<Entry> entries_;
};

// ---------------------------------------------------------------------------------------------------------------------------------
// The number of straight segments a full circle is drawn with (display smoothness): 8 to 20000, default 100. An arc is drawn with the share of them that its
// sweep is of a full turn, rounded up: ceil(segments x |sweep| / 360), at least 1.
class CurveSmoothness {
 public:
  static constexpr int kMin = 8;
  static constexpr int kMax = 20000;
  static constexpr int kDefault = 100;
  bool SetSegments(int n);        // kMin to kMax inclusive, else refused (false, unchanged)
  int Segments() const { return segments_; }
  // The segments an arc of `sweep_degrees` is drawn with; nullopt for a sweep that is not finite, is 0, or is above 360 degrees in size.
  std::optional<int> ArcSegments(double sweep_degrees) const;
  std::string ToText() const;     // "arc_smoothness=100" and a line break
  static bool FromText(const std::string& text, CurveSmoothness& out);   // false (out unchanged) if missing, repeated, not a whole number, outside the range or other text is there
 private:
  int segments_ = kDefault;
};

// The corner points of the drawn arc about `centre` in the plane of centre.z: from `start_degrees` (counter-clockwise from the x direction) through
// `sweep_degrees` (negative: clockwise), ArcSegments(sweep) equal steps, so segments + 1 points, the first and last on the arc ends and every point at
// `radius` from the centre. Nullopt for a radius not above 0 or not finite, a centre or start that is not finite, or the refusals of ArcSegments.
std::optional<std::vector<Point3d>> ArcPolyline(Point3d centre, double radius, double start_degrees, double sweep_degrees, const CurveSmoothness& smooth);

// ---------------------------------------------------------------------------------------------------------------------------------
// The keyboard shortcut map of the preferences with undo. Every edit that changes the map is exactly one undo step; an edit that changes nothing is none. A new
// edit ends the redo chain. The map is the one the drawing window follows (DrawingWindow takes it) and the one saved as text (ShortcutMap::ToText).
class ShortcutEditor {
 public:
  explicit ShortcutEditor(const ShortcutMap& start) : map_(start) {}
  const ShortcutMap& Map() const { return map_; }
  // Binds a chord to a command, taking the chord from the command that held it. True when the map changed (a new chord, or another command on the chord).
  bool Bind(const std::string& chord, const std::string& command);
  // Restore Key Map Item: the binding of one chord (any spelling) goes back to the default map (DefaultShortcuts() in ux_keys.h): a chord the default map binds gets
  // the default command again (replacing another command), a chord the default map does not bind loses its binding. Other bindings are not touched. True when the
  // map changed; false for a chord that is not valid and for a binding that already is the default.
  bool RestoreItem(const std::string& chord);
  // Restore Key Maps: the whole map becomes the default map: every user binding goes and every default binding is back. True when the map changed.
  bool RestoreAll();
  bool Undo();   // puts back the map as it was before the last step; false when there is none
  bool Redo();   // false when there is none
  size_t UndoDepth() const { return undo_.size(); }
  size_t RedoDepth() const { return redo_.size(); }
 private:
  void Push(const ShortcutMap& before);
  ShortcutMap map_;
  std::vector<ShortcutMap> undo_, redo_;
};

// The recent files list of the preferences with undo; the same step rules as ShortcutEditor.
class RecentFilesEditor {
 public:
  explicit RecentFilesEditor(const RecentFileList& start) : list_(start) {}
  const RecentFileList& List() const { return list_; }
  // A file is opened (RecentFileList::Add). A step when the list changes (a new file, or an old one moved to the front); none when the file already is the
  // newest entry, or the path is empty.
  bool Add(const std::string& path);
  // Reset Recent: the list is emptied; the capacity (how many are kept) stays. True when there was an entry.
  bool Reset();
  bool Undo();   // puts back the entries in their order (and the capacity as it was)
  bool Redo();
  size_t UndoDepth() const { return undo_.size(); }
  size_t RedoDepth() const { return redo_.size(); }
 private:
  RecentFileList list_;
  std::vector<RecentFileList> undo_, redo_;
};

}  // namespace dino8::kernel::ux
