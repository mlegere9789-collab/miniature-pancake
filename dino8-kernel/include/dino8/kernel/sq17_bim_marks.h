#pragma once

// Reinforcement bar marks: bars are grouped by partition (the host or zone they belong to) and numbered by a per-partition scheme into marks that are
// unique across the project. Standard library only.
#include <map>
#include <string>
#include <vector>

namespace dino8::kernel::sq17 {

struct BarKind {
  std::string partition;
  double diameter = 0;   // m
  double length = 0;     // m, cut length
  std::string shape;     // shape code, e.g. "straight", "L"
};
struct NumberScheme {
  std::string prefix;    // marks read prefix + number
  int start = 1;         // first number of the scheme
};
struct MarkResult {
  bool ok = false;
  std::string error;
  std::vector<std::string> marks;    // one per bar, in the order of the bars
  std::vector<int> numbers;          // the numeric part of each mark
  int distinct = 0;                  // number of different marks
};
// Two bars are identical when they have the same partition, shape and diameter (within 1e-9 m) and cut length (within 1e-6 m). Within a partition, identical bars
// share one mark and each new kind takes the next number in order of first appearance, beginning at the start of the partition's scheme (a partition without a
// scheme uses prefix "" and start 1). Marks are unique over the whole project: partitions whose schemes share a prefix continue one sequence, a later
// partition starting after the highest number the earlier ones used with that prefix (but not below its own start). Bars with a non-positive diameter or
// length, or a scheme start below 1, are refused.
MarkResult NumberBars(const std::vector<BarKind>& bars, const std::map<std::string, NumberScheme>& schemes);

}  // namespace dino8::kernel::sq17
