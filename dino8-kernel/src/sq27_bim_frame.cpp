#include "dino8/kernel/sq27_bim_frame.h"

#include <cmath>
#include <cstddef>

namespace dino8::kernel::sq27 {

namespace {

bool AllOf(const EndRelease& e, ReleaseKind translation, ReleaseKind rotation) {
  for (const DofRelease& d : e.translation)
    if (d.kind != translation) return false;
  for (const DofRelease& d : e.rotation)
    if (d.kind != rotation) return false;
  return true;
}

ExportDof Export(const DofRelease& d) {
  ExportDof x;
  switch (d.kind) {
    case ReleaseKind::Rigid: x.rigid = true; break;
    case ReleaseKind::Free: x.rigid = false; x.stiffness = 0.0; break;
    case ReleaseKind::Custom: x.rigid = false; x.stiffness = d.stiffness; break;
  }
  return x;
}

}  // namespace

EndShape ClassifyEnd(const EndRelease& e) {
  if (AllOf(e, ReleaseKind::Rigid, ReleaseKind::Rigid)) return EndShape::Fixed;
  if (AllOf(e, ReleaseKind::Rigid, ReleaseKind::Free)) return EndShape::Hinge;
  if (AllOf(e, ReleaseKind::Free, ReleaseKind::Free)) return EndShape::Free;
  return EndShape::Partial;
}

bool ValidRelease(const EndRelease& e) {
  for (int i = 0; i < 6; ++i) {
    const DofRelease& d = i < 3 ? e.translation[static_cast<size_t>(i)] : e.rotation[static_cast<size_t>(i - 3)];
    if (d.kind == ReleaseKind::Custom && !(d.stiffness > 0.0 && std::isfinite(d.stiffness))) return false;
  }
  return true;
}

std::array<ExportDof, 6> ExportEnd(const EndRelease& e, bool connected, bool rigid_when_unconnected) {
  std::array<ExportDof, 6> out;
  for (int i = 0; i < 6; ++i) {
    if (!connected && rigid_when_unconnected) {
      out[static_cast<size_t>(i)] = ExportDof();       // rigid
    } else {
      out[static_cast<size_t>(i)] = Export(i < 3 ? e.translation[static_cast<size_t>(i)] : e.rotation[static_cast<size_t>(i - 3)]);
    }
  }
  return out;
}

std::vector<std::array<ExportDof, 6>> ExportMember(const std::vector<EndRelease>& ends, const std::vector<bool>& connected, bool rigid_when_unconnected) {
  std::vector<std::array<ExportDof, 6>> out;
  if (ends.size() != connected.size()) return out;
  for (const EndRelease& e : ends)
    if (!ValidRelease(e)) return out;
  for (size_t i = 0; i < ends.size(); ++i) out.push_back(ExportEnd(ends[i], connected[i], rigid_when_unconnected));
  return out;
}

PlacedTruss PlaceTruss(const TrussFamily& f, double span) {
  PlacedTruss r;
  if (!(span > 0.0) || !std::isfinite(span)) {
    r.error = "the span must be positive";
    return r;
  }
  if (f.points.size() < 2 || f.members.empty()) {
    r.error = "a truss needs at least two points and one member";
    return r;
  }
  const int n = static_cast<int>(f.points.size());
  for (const TrussPoint& p : f.points) {
    if (p.anchor == Anchor::Proportional && !(p.offset >= 0.0 && p.offset <= 1.0)) {
      r.error = "a proportional offset must lie between 0 and 1";
      return r;
    }
    if (p.anchor != Anchor::Proportional && !(p.offset >= 0.0)) {
      r.error = "an offset from a reference plane must not be negative";
      return r;
    }
    double x = 0;
    switch (p.anchor) {
      case Anchor::Left: x = p.offset; break;
      case Anchor::Right: x = span - p.offset; break;
      case Anchor::Proportional: x = p.offset * span; break;
    }
    if (x < 0.0 || x > span) {
      r.error = "a point falls outside the span";
      r.x.clear();
      return r;
    }
    r.x.push_back(x);
  }
  for (const TrussMember& m : f.members) {
    if (m.a < 0 || m.b < 0 || m.a >= n || m.b >= n || m.a == m.b) {
      r.error = "a member joins missing or identical points";
      r.x.clear();
      return r;
    }
    const double dx = r.x[static_cast<size_t>(m.b)] - r.x[static_cast<size_t>(m.a)];
    const double dz = f.points[static_cast<size_t>(m.b)].z - f.points[static_cast<size_t>(m.a)].z;
    const double len = std::sqrt(dx * dx + dz * dz);
    if (!(len > 0.0)) {
      r.error = "a member has no length at this span";
      r.x.clear();
      r.length.clear();
      return r;
    }
    r.length.push_back(len);
    if (m.role == MemberRole::TopChord) r.top_chord_length += len;
    else if (m.role == MemberRole::BottomChord) r.bottom_chord_length += len;
    else r.web_length += len;
  }
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel::sq27
