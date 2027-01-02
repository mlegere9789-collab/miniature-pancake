#pragma once

// Which snaps are active (namespace dino8::kernel::ux): one switch for all snapping, one default set of snap kinds, and an own set per tool that
// replaces the default for that tool. The settings are saved as text. Resolve runs only the active kinds against a scene and returns the nearest hit.

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/curve.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/types.h"
#include "dino8/kernel/ux_snap.h"

namespace dino8::kernel::ux {

const char* SnapKindName(SnapKind k);   // "point", "vertex", "end", "knot", "near", "center", "between", "quadrant", "mid", "perpendicular", "tangent", "intersection"

class SnapSettings {
 public:
  // All snapping on (default) or off. While off no kind is active for any tool; the kind sets are kept and apply again when it is switched on.
  void SetEnabled(bool on) { enabled_ = on; }
  bool Enabled() const { return enabled_; }
  // The default set (used by tools without their own set): every kind is on until switched off.
  void SetKind(SnapKind k, bool on);
  bool KindOn(SnapKind k) const { return default_off_.count(k) == 0; }
  // An own set for a tool, replacing the default one for it (an empty list switches every snap off for that tool). False (nothing changes) for a tool name
  // that is empty or contains '=', ',' or a line break.
  bool SetToolKinds(const std::string& tool, const std::vector<SnapKind>& kinds);
  bool ClearTool(const std::string& tool);              // back to the default set; false if the tool had no own set
  bool HasToolSet(const std::string& tool) const { return tool_sets_.count(tool) != 0; }
  // Is this snap kind in use for this tool now?
  bool Active(const std::string& tool, SnapKind k) const;
  std::vector<SnapKind> ActiveKinds(const std::string& tool) const;   // in the order of SnapKind

  // "snap.enabled=1", "snap.kinds=<names of the default set, comma separated, in kind order>" and one "snap.tool.<tool>=<names>" per own set, sorted by tool.
  std::string ToText() const;
  // False (out untouched) for a missing line, a repeated line, an unknown kind name, a repeated kind in one list or any other line.
  static bool FromText(const std::string& text, SnapSettings& out);

 private:
  bool enabled_ = true;
  std::set<SnapKind> default_off_;
  std::map<std::string, std::set<SnapKind>> tool_sets_;
};

struct SnapScene {
  std::vector<Point3d> points;
  const Mesh* mesh = nullptr;
  std::vector<NurbsCurve> curves;
};

// The nearest hit among the kinds that are active for the tool: Point (points), Vertex (mesh), End, Knot, Near, Center, Quadrant, Mid, Intersection
// (curves), and Perpendicular and Tangent when `base` is given. Kinds that are not active are not even looked for. The first kind in SnapKind order wins
// an exact tie. None when snapping is off, or nothing active is within the radius.
std::optional<SnapHit> ResolveSnap(const SnapSettings& settings, const std::string& tool, const SnapScene& scene, Point3d cursor, double radius,
                                   const std::optional<Point3d>& base = std::nullopt);

}  // namespace dino8::kernel::ux
