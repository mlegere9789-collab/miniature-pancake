#include "dino8/kernel/ux_snap_index.h"

#include <algorithm>
#include <cmath>

namespace dino8::kernel::ux {

PointSnapIndex::PointSnapIndex(double cell) : cell_(cell > 0.0 ? cell : 1.0) {}

std::int64_t PointSnapIndex::Cell(double v) const { return static_cast<std::int64_t>(std::floor(v / cell_)); }

bool PointSnapIndex::Insert(int id, Point3d p) {
  if (points_.count(id) != 0) return false;
  points_[id] = p;
  cells_[Pack(Cell(p.x), Cell(p.y))].push_back(id);
  return true;
}

bool PointSnapIndex::Remove(int id) {
  const auto it = points_.find(id);
  if (it == points_.end()) return false;
  std::vector<int>& v = cells_[Pack(Cell(it->second.x), Cell(it->second.y))];
  v.erase(std::remove(v.begin(), v.end(), id), v.end());
  if (v.empty()) cells_.erase(Pack(Cell(it->second.x), Cell(it->second.y)));
  points_.erase(it);
  return true;
}

bool PointSnapIndex::Move(int id, Point3d p) {
  if (points_.count(id) == 0) return false;
  Remove(id);
  Insert(id, p);
  return true;
}

std::optional<PointSnapIndex::Hit> PointSnapIndex::Query(Point3d cursor, double radius) const {
  examined_ = 0;
  if (!(radius >= 0.0)) return std::nullopt;
  const double reach = radius * (1.0 + 1e-12) + 1e-12;   // a rounding error in the cell numbers must not lose a point exactly on the circle
  const std::int64_t x0 = Cell(cursor.x - reach), x1 = Cell(cursor.x + reach);
  const std::int64_t y0 = Cell(cursor.y - reach), y1 = Cell(cursor.y + reach);
  std::optional<Hit> best;
  auto consider = [&](int id) {
    ++examined_;
    const Point3d& p = points_.at(id);
    const double d = std::sqrt((p.x - cursor.x) * (p.x - cursor.x) + (p.y - cursor.y) * (p.y - cursor.y) + (p.z - cursor.z) * (p.z - cursor.z));
    if (d > radius) return;
    if (!best || d < best->distance || (d == best->distance && id < best->id)) best = Hit{id, p, d};
  };
  // A circle that touches more cells than there are points is answered from the points themselves (never more work than a scan).
  const double span = static_cast<double>(x1 - x0 + 1) * static_cast<double>(y1 - y0 + 1);
  if (span > static_cast<double>(points_.size())) {
    for (const auto& kv : points_) consider(kv.first);
    return best;
  }
  for (std::int64_t cx = x0; cx <= x1; ++cx) {
    for (std::int64_t cy = y0; cy <= y1; ++cy) {
      const auto it = cells_.find(Pack(cx, cy));
      if (it == cells_.end()) continue;
      for (int id : it->second) consider(id);
    }
  }
  return best;
}

}  // namespace dino8::kernel::ux
