#pragma once

#include <string>
#include <vector>

namespace dino8::kernel::dxf {

// External-reference rules of a drawing exchange, as a deterministic model written from public conventions (nothing from a vendor binary or help text).
//
// Paths. A path is text with / or \ as separator (both are read, / is written). It is absolute when it starts with a separator or with a drive letter, a colon and a
// separator ("c:/x"); the drive letter is written in upper case. Normalising drops "." segments and empty segments, resolves ".." against the segment before it (a
// ".." above the root is refused, a relative path keeps the leading ".."), and drops a trailing separator.
bool NormalizePath(const std::string& path, std::string& out);
enum class PathKind { Full, Relative, NoPath };
// The path written for a reference to the absolute file `target` from a drawing in the absolute folder `host_dir`: Full = the normalised absolute path; NoPath =
// the file name; Relative = "./" or one or more "../" followed by the remaining folders and the file name; refused when the two roots (drive or "/") differ.
bool SavedPathFor(const std::string& host_dir, const std::string& target, PathKind kind, std::string& out);
// Finds the file of a saved path. Candidates, in this order: the saved path itself (only when it has a folder part; a relative one is taken from host_dir), the
// file name in host_dir, in each project folder in order, in each support folder in order, in start_in (skipped when empty). The first candidate that is in
// `existing` (normalised absolute paths) wins; `found` is empty when none exists (not found). False = invalid input (a path that does not normalise, a relative host
// folder, a saved path without a file name).
bool ResolveReference(const std::string& host_dir, const std::string& saved, const std::vector<std::string>& project_dirs,
                      const std::vector<std::string>& support_dirs, const std::string& start_in, const std::vector<std::string>& existing, std::string& found);

// Names. A dependent name is "xref|name", one bar, both parts non-empty.
bool MakeDependentName(const std::string& xref, const std::string& name, std::string& out);
bool SplitDependentName(const std::string& full, std::string& xref, std::string& name);
enum class BindMode { Bind, Insert };
// Brings dependent names into the host, in the order given. Bind: "xref|name" becomes "xref$n$name" with the smallest n from 0 on such that the result is
// not (ignoring ASCII case) a name in `existing` or an earlier result of this call. Insert: the result is "name" (it merges with a local name of the same
// spelling, or becomes new). A name that is not dependent is refused.
bool BindSymbols(const std::vector<std::string>& dependents, const std::vector<std::string>& existing, BindMode mode, std::vector<std::string>& out);

// Nesting. An edge says that drawing `host` references `ref`, attached or overlaid. Loading `root` lists, in depth-first order following the edge order, every
// reference found: the references of the root (attached or overlaid) and, below an attached or overlaid reference, only its attached references (overlays below
// the root are ignored). An edge that leads back to a drawing on the chain from the root is not followed and is reported in `dropped` as "host>ref".
struct XrefEdge {
  std::string host;
  std::string ref;
  bool overlay = false;
};
struct XrefUse {
  int depth = 0;  // 1 for a reference of the root
  std::string name;
  bool overlay = false;
};
void LoadReferenceTree(const std::vector<XrefEdge>& edges, const std::string& root, std::vector<XrefUse>& out, std::vector<std::string>* dropped);
// True when adding "host references ref" would close a chain: ref is host, or host can be reached from ref by following the edges (of either type).
bool WouldCloseChain(const std::vector<XrefEdge>& edges, const std::string& host, const std::string& ref);

// Adjusting images and underlays. Values are whole numbers 0 to 100; -1 = not given. Raster: brightness, contrast and fade (no monochrome). Bitonal raster:
// nothing to adjust. PDF, DGN and DWF underlay: contrast, fade and monochrome (0/1) (no brightness).
enum class MediaKind { Raster, BitonalRaster, Pdf, Dgn, Dwf };
struct AdjustValues {
  int brightness = -1;
  int contrast = -1;
  int fade = -1;
  int monochrome = -1;
};
// `selected` objects are being adjusted. One object: a value that is not given keeps `current`. Several objects: raster defaults 50 (brightness), 50 (contrast) and
// 0 (fade); an underlay's contrast defaults to 75, while its fade and monochrome must then be given. A value that does not apply to the kind must not be given.
bool AdjustMedia(MediaKind kind, int selected, const AdjustValues& current, const AdjustValues& requested, AdjustValues& out);
// A colour channel (0 to 255) faded toward the background by `fade` percent (0 to 100): c + (background - c) * fade / 100. Plotting fades toward white (255).
bool FadeBlend(double channel, double background, int fade, double& out);
bool FadeBlendPlotted(double channel, int fade, double& out);
// Dimming of reference drawings: the setting is -90 to 90; a negative value keeps the amount but switches dimming off, 0 is off, a positive value is on.
struct DimState {
  bool enabled = false;
  int amount = 0;         // 0 to 90
  double fraction = 0.0;  // amount / 100 when enabled, else 0
};
bool DimFromSetting(int setting, DimState& out);
int SettingFromDim(const DimState& state);

}  // namespace dino8::kernel::dxf
