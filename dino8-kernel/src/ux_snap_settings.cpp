#include "dino8/kernel/ux_snap_settings.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace dino8::kernel::ux {

namespace {

const SnapKind kAll[] = {SnapKind::Point, SnapKind::Vertex, SnapKind::End, SnapKind::Knot, SnapKind::Near, SnapKind::Center,
                         SnapKind::Between, SnapKind::Quadrant, SnapKind::Mid, SnapKind::Perpendicular, SnapKind::Tangent, SnapKind::Intersection};

std::string Names(const std::set<SnapKind>& on) {
  std::string s;
  for (SnapKind k : kAll) {
    if (on.count(k) == 0) continue;
    if (!s.empty()) s += ",";
    s += SnapKindName(k);
  }
  return s;
}

bool ParseList(const std::string& text, std::set<SnapKind>& out) {
  out.clear();
  if (text.empty()) return true;
  std::istringstream in(text);
  std::string tok;
  while (std::getline(in, tok, ',')) {
    bool found = false;
    for (SnapKind k : kAll) {
      if (tok == SnapKindName(k)) {
        if (!out.insert(k).second) return false;
        found = true;
      }
    }
    if (!found) return false;
  }
  return text.back() != ',';
}

bool GoodTool(const std::string& t) { return !t.empty() && t.find_first_of("=,\n\r") == std::string::npos; }

}  // namespace

const char* SnapKindName(SnapKind k) {
  switch (k) {
    case SnapKind::Point: return "point";
    case SnapKind::Vertex: return "vertex";
    case SnapKind::End: return "end";
    case SnapKind::Knot: return "knot";
    case SnapKind::Near: return "near";
    case SnapKind::Center: return "center";
    case SnapKind::Between: return "between";
    case SnapKind::Quadrant: return "quadrant";
    case SnapKind::Mid: return "mid";
    case SnapKind::Perpendicular: return "perpendicular";
    case SnapKind::Tangent: return "tangent";
    case SnapKind::Intersection: return "intersection";
  }
  return "";
}

void SnapSettings::SetKind(SnapKind k, bool on) {
  if (on) default_off_.erase(k);
  else default_off_.insert(k);
}

bool SnapSettings::SetToolKinds(const std::string& tool, const std::vector<SnapKind>& kinds) {
  if (!GoodTool(tool)) return false;
  tool_sets_[tool] = std::set<SnapKind>(kinds.begin(), kinds.end());
  return true;
}

bool SnapSettings::ClearTool(const std::string& tool) { return tool_sets_.erase(tool) != 0; }

bool SnapSettings::Active(const std::string& tool, SnapKind k) const {
  if (!enabled_) return false;
  const auto it = tool_sets_.find(tool);
  if (it != tool_sets_.end()) return it->second.count(k) != 0;
  return KindOn(k);
}

std::vector<SnapKind> SnapSettings::ActiveKinds(const std::string& tool) const {
  std::vector<SnapKind> v;
  for (SnapKind k : kAll) if (Active(tool, k)) v.push_back(k);
  return v;
}

std::string SnapSettings::ToText() const {
  std::set<SnapKind> on;
  for (SnapKind k : kAll) if (KindOn(k)) on.insert(k);
  std::string s = std::string("snap.enabled=") + (enabled_ ? "1" : "0") + "\n";
  s += "snap.kinds=" + Names(on) + "\n";
  for (const auto& t : tool_sets_) s += "snap.tool." + t.first + "=" + Names(t.second) + "\n";
  return s;
}

bool SnapSettings::FromText(const std::string& text, SnapSettings& out) {
  SnapSettings r;
  bool have_enabled = false, have_kinds = false;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty()) continue;
    const size_t eq = line.find('=');
    if (eq == std::string::npos) return false;
    const std::string key = line.substr(0, eq), val = line.substr(eq + 1);
    if (key == "snap.enabled") {
      if (have_enabled || (val != "0" && val != "1")) return false;
      have_enabled = true;
      r.enabled_ = val == "1";
    } else if (key == "snap.kinds") {
      std::set<SnapKind> on;
      if (have_kinds || !ParseList(val, on)) return false;
      have_kinds = true;
      for (SnapKind k : kAll) if (on.count(k) == 0) r.default_off_.insert(k);
    } else if (key.rfind("snap.tool.", 0) == 0) {
      const std::string tool = key.substr(10);
      std::set<SnapKind> on;
      if (!GoodTool(tool) || r.tool_sets_.count(tool) != 0 || !ParseList(val, on)) return false;
      r.tool_sets_[tool] = on;
    } else {
      return false;
    }
  }
  if (!have_enabled || !have_kinds) return false;
  out = r;
  return true;
}

std::optional<SnapHit> ResolveSnap(const SnapSettings& settings, const std::string& tool, const SnapScene& scene, Point3d cursor, double radius,
                                   const std::optional<Point3d>& base) {
  std::optional<SnapHit> best;
  auto consider = [&best](const std::optional<SnapHit>& h) {
    if (h && (!best || h->distance < best->distance)) best = h;
  };
  for (SnapKind k : kAll) {
    if (!settings.Active(tool, k)) continue;
    switch (k) {
      case SnapKind::Point: consider(SnapToPoints(scene.points, cursor, radius)); break;
      case SnapKind::Vertex: if (scene.mesh != nullptr) consider(SnapToMeshVertices(*scene.mesh, cursor, radius)); break;
      case SnapKind::End: consider(SnapToCurveEnds(scene.curves, cursor, radius)); break;
      case SnapKind::Knot: consider(SnapToCurveKnots(scene.curves, cursor, radius)); break;
      case SnapKind::Near: consider(SnapToNearestOnCurves(scene.curves, cursor, radius)); break;
      case SnapKind::Center: consider(SnapToCurveCentres(scene.curves, cursor, radius)); break;
      case SnapKind::Quadrant: consider(SnapToQuadrants(scene.curves, cursor, radius)); break;
      case SnapKind::Mid: consider(SnapToMidpoints(scene.curves, cursor, radius)); break;
      case SnapKind::Intersection: consider(SnapToIntersections(scene.curves, cursor, radius)); break;
      case SnapKind::Perpendicular: if (base) consider(SnapPerpendicular(scene.curves, *base, cursor, radius)); break;
      case SnapKind::Tangent: if (base) consider(SnapTangent(scene.curves, *base, cursor, radius)); break;
      case SnapKind::Between: break;   // needs two picked points: not a query on the scene
    }
  }
  return best;
}

}  // namespace dino8::kernel::ux
