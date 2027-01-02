#pragma once

// Headless logic of user-interface settings (namespace dino8::kernel::ux), written from the plain behaviour of each setting:
//  * RecentFileList: the number of recent files kept, newest first;
//  * UiScale: interface scale in percent, 75 to 300, independent of the system scale;
//  * ThemeChoice: light, dark or follow the system colour scheme;
//  * UndoHistory: undo / redo entries under a strict byte budget;
//  * NumberSlider: a slider that holds exact decimal values (typing, stepping, widening the range);
//  * ShortcutMap: keyboard chords bound to command names, with conflicts, removal, text export and import.
// Every setting that is saved has a ToText / FromText pair (one `key=value` per line).

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::ux {

// ---------------------------------------------------------------------------------------------------------------------------------
class RecentFileList {
 public:
  static constexpr int kMaxCapacity = 50;
  static constexpr int kDefaultCapacity = 10;

  // False (and nothing changes) outside 0..50. Lowering the capacity drops the oldest entries at once.
  bool SetCapacity(int n);
  int Capacity() const { return capacity_; }
  // Opening a file: it becomes the newest entry; an entry with the same path moves instead of repeating; the oldest falls off past the capacity.
  // An empty path is ignored.
  void Add(const std::string& path);
  bool Remove(const std::string& path);
  const std::vector<std::string>& Entries() const { return entries_; }

  std::string ToText() const;                                   // "recent_capacity=N" then "recent=<path>" per entry, newest first
  static bool FromText(const std::string& text, RecentFileList& out);  // false (out unchanged) if the capacity is missing or outside 0..50

 private:
  int capacity_ = kDefaultCapacity;
  std::vector<std::string> entries_;
};

// ---------------------------------------------------------------------------------------------------------------------------------
class UiScale {
 public:
  static constexpr int kMinPercent = 75;
  static constexpr int kMaxPercent = 300;
  static constexpr int kDefaultPercent = 100;

  bool SetPercent(int p);                       // 75..300 inclusive, else refused and unchanged
  int Percent() const { return percent_; }
  // A size in logical pixels as drawn at this scale: px x percent / 100 rounded to the nearest whole pixel, halves away from zero.
  int ScalePixels(int px) const;
  // The factor the interface is drawn at. The user's percentage is the whole story: the scale the operating system reports is not multiplied in.
  double EffectiveFactor(double system_scale) const;

  std::string ToText() const;                   // "ui_scale_percent=N"
  static bool FromText(const std::string& text, UiScale& out);  // false (out unchanged) if missing or outside 75..300

 private:
  int percent_ = kDefaultPercent;
};

// ---------------------------------------------------------------------------------------------------------------------------------
enum class ThemeChoice { Light, Dark, FollowSystem };

const char* ThemeName(ThemeChoice t);                              // "light", "dark", "system"
bool ParseTheme(const std::string& text, ThemeChoice& out);        // those names in any letter case, blanks around ignored; else false
// True when the dark colour scheme is to be used: Dark always, Light never, FollowSystem as the system says.
bool UseDarkColours(ThemeChoice t, bool system_prefers_dark);
std::string ThemeToText(ThemeChoice t);                            // "theme=dark"
bool ThemeFromText(const std::string& text, ThemeChoice& out);     // the `theme=` line; false (out unchanged) if missing or unknown

// ---------------------------------------------------------------------------------------------------------------------------------
class UndoHistory {
 public:
  enum class PushResult { Stored, TooLarge, Disabled };
  static constexpr int kUnlimitedSteps = -1;
  static constexpr int kMaxStepsSetting = 256;

  explicit UndoHistory(std::uint64_t budget_bytes) : budget_(budget_bytes) {}
  // Records an edit that took `bytes` of memory. A new edit ends the redo chain. The oldest undo entries are dropped until usage fits the budget.
  // An edit bigger than the whole budget cannot be kept: the history is cleared (an undo chain with a gap would be wrong) and TooLarge is returned.
  // With a step limit of 0 no edit is kept (Disabled; the redo chain still ends, the undo entries are cleared).
  PushResult Push(const std::string& label, std::uint64_t bytes);
  // The number of undo steps kept: kUnlimitedSteps (the default: only the byte budget limits the history) or 0..256. Anything else is refused (false,
  // nothing changes). The limit applies at once: the oldest undo entries go first. Redo entries are not counted against it, but a redo never lifts the undo list above the limit (the oldest undo entry goes).
  bool SetMaxSteps(int steps);
  int MaxSteps() const { return max_steps_; }
  bool Undo(std::string* label = nullptr);   // moves the newest undo entry to redo; false if there is none
  bool Redo(std::string* label = nullptr);
  // Changing the budget applies at once: oldest undo entries go first, then (if undo is empty) the farthest redo entries.
  void SetBudget(std::uint64_t budget_bytes);
  std::uint64_t Budget() const { return budget_; }
  std::uint64_t Usage() const;               // bytes of all undo and redo entries together; never above Budget()
  size_t UndoDepth() const { return undo_.size(); }
  size_t RedoDepth() const { return redo_.size(); }
  std::vector<std::string> UndoLabels() const;  // oldest first

 private:
  struct Entry { std::string label; std::uint64_t bytes; };
  void Trim();
  std::vector<Entry> undo_, redo_;   // undo_: oldest first; redo_: the next redo is the back
  std::uint64_t budget_;
  int max_steps_ = kUnlimitedSteps;
};

// ---------------------------------------------------------------------------------------------------------------------------------
// A slider whose value is a whole number of 10^-decimals, so every value typed or stepped to is held exactly (0.1 ten times is exactly 1).
class NumberSlider {
 public:
  NumberSlider(long long min_units, long long max_units, long long step_units, int decimals, long long value_units);
  // Typed text: an optional sign, digits, an optional fraction. Refused (false, nothing changes) if it is not a number, needs more decimals than the
  // slider holds, or lies outside the range.
  bool SetFromText(const std::string& text);
  // Steps by `times` x the step (negative goes down), stopping at the range ends. Returns the value reached, in units.
  long long Step(int times);
  // Widens the range; refused (false) unless the new range contains the old one.
  bool WidenRange(long long min_units, long long max_units);
  long long ValueUnits() const { return value_; }
  long long MinUnits() const { return min_; }
  long long MaxUnits() const { return max_; }
  double Value() const;                  // the exact decimal, as the double nearest to it
  std::string Text() const;              // fixed decimals, built from the whole numbers, e.g. "1.0"

 private:
  long long min_, max_, step_, value_;
  int decimals_;
};

// ---------------------------------------------------------------------------------------------------------------------------------
// The canonical spelling of a key chord: modifiers in the order Ctrl, Alt, Shift, Meta, then the key, joined with "+" ("Ctrl+Shift+V").
// Modifier and key names are read in any letter case, with the aliases Control, Option (Alt), Cmd / Command / Win / Super (Meta), Escape, Return,
// Del, Ins, PgUp, PgDn. Keys: A-Z, 0-9, F1-F24, Esc, Enter, Tab, Space, Backspace, Delete, Insert, Home, End, PageUp, PageDown, Up, Down, Left, Right.
// False for text with no key, two keys, a repeated modifier or an unknown word.
bool CanonicalChord(const std::string& text, std::string& out);

class ShortcutMap {
 public:
  enum class BindResult { Bound, Unchanged, Replaced, Conflict, Invalid };
  // Binds a chord to a command name. A chord already bound to another command is a Conflict (nothing changes, `existing` gets that command) unless
  // `replace` is true (then Replaced). Binding the same pair again is Unchanged. An invalid chord or an empty command is Invalid.
  BindResult Bind(const std::string& chord, const std::string& command, bool replace = false, std::string* existing = nullptr);
  // Removes the binding of a chord (any spelling of it). False if it was not bound.
  bool Unbind(const std::string& chord);
  std::string CommandFor(const std::string& chord) const;      // empty if none
  std::vector<std::string> ChordsFor(const std::string& command) const;  // canonical chords, sorted
  size_t Size() const { return bindings_.size(); }

  std::string ToText() const;     // one "chord=command" per line, sorted by chord, ends with a newline
  // Writes ToText() to the file at `path`, replacing whatever was there (nothing of the old content is left). False if the file cannot be written.
  // The text goes to the temporary file <path>.tmp first and replaces the file only when it was written completely, so a failed save leaves the old
  // file as it was and no temporary file behind.
  bool SaveFile(const std::string& path) const;
  struct ImportReport {
    int bound = 0;                // lines that added a binding
    int replaced = 0;             // lines that replaced another command's binding
    int unchanged = 0;            // lines that repeat an existing binding
    std::vector<int> bad_lines;   // 1-based numbers of lines that are neither blank, a comment ('#') nor a valid `chord = command`
    std::vector<int> conflict_lines;  // 1-based numbers of lines skipped because the chord belongs to another command and replace_existing is false
  };
  // Loads lines `chord = command` (blanks around both ignored; blank lines and lines starting with '#' skipped). Good lines load even if others are bad.
  ImportReport Import(const std::string& text, bool replace_existing);
  // Reads the file at `path` and imports its text; false (nothing changes, `report` untouched) if the file cannot be read.
  bool ImportFile(const std::string& path, bool replace_existing, ImportReport& report);

 private:
  std::vector<std::pair<std::string, std::string>> bindings_;   // canonical chord, command; kept sorted by chord
};

// ---------------------------------------------------------------------------------------------------------------------------------
// The angle snap increment of a model: one of the presets 90, 45, 30, 15, 10, 5, 1 degrees (default 15), or 0 for no angle snapping.
class AngleSnap {
 public:
  static constexpr double kDefaultDegrees = 15.0;
  static const std::vector<double>& Presets();   // 90, 45, 30, 15, 10, 5, 1 (largest first)
  bool SetIncrement(double degrees);             // a preset or 0; anything else refused (false, unchanged)
  double Increment() const { return increment_; }
  // The angle (degrees) rounded to the nearest multiple of the increment, halves away from zero: 22.5 -> 30 and -22.5 -> -30 at 15 degrees.
  // With no snapping (0) the angle is returned as it is.
  double Snap(double degrees) const;
  std::string ToText() const;                    // "angle_snap_degrees=15"
  static bool FromText(const std::string& text, AngleSnap& out);   // false (out unchanged) if missing or not a preset or 0

 private:
  double increment_ = kDefaultDegrees;
};

}  // namespace dino8::kernel::ux
