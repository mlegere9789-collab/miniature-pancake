#pragma once

// A spatial index for point snaps (namespace dino8::kernel::ux): points live in a uniform grid of square cells (x and y; z is part of the
// distance but not of the cell), and a snap query looks only at the cells the snap circle touches, never at the whole scene. The index is
// updated one point at a time (insert, remove, move) and always answers as a scan of all points would.

#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

#include "dino8/kernel/types.h"

namespace dino8::kernel::ux {

class PointSnapIndex {
 public:
  struct Hit {
    int id = -1;
    Point3d point;
    double distance = 0.0;
  };
  // `cell` is the edge length of a grid cell (a value of 0 or less becomes 1).
  explicit PointSnapIndex(double cell);
  // Adds a point under `id`; an id that exists already is refused (false). Ids are any ints.
  bool Insert(int id, Point3d p);
  bool Remove(int id);                    // false if the id is unknown
  bool Move(int id, Point3d p);           // false if the id is unknown; the point is at its new place for the next query
  size_t Size() const { return points_.size(); }
  // The point nearest the cursor among those within `radius` (edge included), the smaller id winning an exact tie; none for a negative radius.
  std::optional<Hit> Query(Point3d cursor, double radius) const;
  // The number of points whose distance was computed by the last Query.
  size_t LastExamined() const { return examined_; }

 private:
  using Key = std::int64_t;
  static Key Pack(std::int64_t cx, std::int64_t cy) {
    return static_cast<Key>((static_cast<std::uint64_t>(cx) << 32) ^ (static_cast<std::uint64_t>(cy) & 0xffffffffULL));
  }
  std::int64_t Cell(double v) const;
  double cell_;
  std::unordered_map<int, Point3d> points_;
  std::unordered_map<Key, std::vector<int>> cells_;
  mutable size_t examined_ = 0;
};

}  // namespace dino8::kernel::ux
