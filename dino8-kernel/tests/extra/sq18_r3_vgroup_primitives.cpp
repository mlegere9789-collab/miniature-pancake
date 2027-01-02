// SQ18 r3 test repair: the primitives under the vertex-group operators of vertex_weights.h (Weight lookup, the first group becoming active,
// the argument checks of AssignToGroup and CleanGroup). The operator rows (assign selected, clean, remove, quantize) build their data with these
// primitives, so a defect here would corrupt every one of those tests' inputs.
//
// Oracle: the contract written in vertex_weights.h and the set-theoretic meaning of "membership" (a vertex belongs to a group when it has an entry,
// whatever the weight, a weight of 0 included). Every expected table below is written out by hand from what the test stores; nothing is computed with
// the code under test.
#include <cmath>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/vertex_weights.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

bool Refused(const std::function<void()>& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

// Number of (vertex, group) memberships, counted straight from the per-vertex maps.
size_t Entries(const VertexGroupSet& s) {
  size_t n = 0;
  for (const auto& m : s.weights) n += m.size();
  return n;
}
}  // namespace

// Weight(vertex, group, out): false for a vertex outside 0..count-1 (both ends), for a group that the vertex is not in and for a group index that does not exist,
// and then the output is left alone; true with the stored value for a member, a weight of 0 included.
// 3 vertices, 2 groups: v0 in A at 0.25, v2 in B at 0 (still a member), v1 in nothing.
D8_EXTRA_TEST(Sq18R3VgWeightLookupRefusesWhatIsNotAMember) {
  VertexGroupSet set(3);
  const int a = AddVertexGroup(set, "A"), b = AddVertexGroup(set, "B");
  AssignToGroup(set, a, {0}, 0.25f);
  AssignToGroup(set, b, {2}, 0.0f);
  float w = 7.0f;
  d8test::Check(set.Weight(0, a, w) && w == 0.25f, "Weight: vertex 0 is in A at 0.25");
  w = 7.0f;
  d8test::Check(set.Weight(2, b, w) && w == 0.0f, "Weight: a member at weight 0 is a member, reported with 0");
  w = 7.0f;
  d8test::Check(!set.Weight(-1, a, w) && w == 7.0f, "Weight: vertex -1 is not a vertex (false, output untouched)");
  d8test::Check(!set.Weight(3, a, w) && w == 7.0f, "Weight: vertex 3 of 3 is not a vertex (false, output untouched)");
  d8test::Check(!set.Weight(5, b, w) && w == 7.0f, "Weight: vertex 5 of 3 is not a vertex (false, output untouched)");
  d8test::Check(!set.Weight(1, a, w) && !set.Weight(1, b, w) && !set.Weight(0, b, w) && !set.Weight(2, a, w) && w == 7.0f,
                "Weight: a vertex that is not in the group gives false, whichever group (output untouched)");
  d8test::Check(!set.Weight(0, 2, w) && !set.Weight(0, -1, w) && w == 7.0f, "Weight: a group index that does not exist gives false");
  VertexGroupSet empty;
  d8test::Check(!empty.Weight(0, 0, w) && w == 7.0f && empty.VertexCount() == 0 && empty.GroupCount() == 0, "Weight: an empty set has no vertex 0");
}

// AddVertexGroup returns the new group's index (names.size() - 1) and makes the group active only when it is the first group. The default active is 0; the set may hold -1
// ("no group", header comment): the first group then becomes active (0), a later group does not move it, and -1 stays -1 when a second group is added.
D8_EXTRA_TEST(Sq18R3VgFirstGroupBecomesActiveAndOnlyTheFirst) {
  VertexGroupSet set(2);
  set.active = -1;
  d8test::Check(AddVertexGroup(set, "A") == 0 && set.active == 0 && set.GroupCount() == 1, "the first group gets index 0 and becomes active when none was");
  set.active = -1;
  d8test::Check(AddVertexGroup(set, "B") == 1 && set.active == -1 && set.GroupCount() == 2, "the second group (index 1) does not become active: -1 stays");
  set.active = 1;
  d8test::Check(AddVertexGroup(set, "C") == 2 && set.active == 1 && set.names[2] == "C", "the third group (index 2) leaves the active group (1) alone");
  VertexGroupSet fresh;
  fresh.active = 5;  // a stale index: the first group still resets it to 0
  d8test::Check(AddVertexGroup(fresh, "X") == 0 && fresh.active == 0, "the first group always makes itself active");
}

// AssignToGroup arguments. Weight range is closed [0, 1]: 0 and 1 are stored, a value just above 1 (1.0001), 1.5, -0.25 and NaN are refused with nothing stored. A group
// index of -1 or equal to the group count is refused, a vertex out of range anywhere in the list (first, last, -1, count) is refused with nothing assigned (not even the valid
// vertices before it), and a valid call replaces a previous weight and keeps one entry.
D8_EXTRA_TEST(Sq18R3VgAssignToGroupChecksGroupWeightAndVertices) {
  VertexGroupSet set(4);
  const int a = AddVertexGroup(set, "A");
  AddVertexGroup(set, "B");
  AssignToGroup(set, a, {0}, 0.0f);
  float w = -1.0f;
  d8test::Check(set.Weight(0, a, w) && w == 0.0f && Entries(set) == 1, "weight 0 is accepted and makes the vertex a member");
  AssignToGroup(set, a, {0, 3}, 1.0f);
  d8test::Check(set.Weight(0, a, w) && w == 1.0f && set.Weight(3, a, w) && w == 1.0f && Entries(set) == 2, "weight 1 is accepted and replaces the previous weight (two entries)");
  const size_t before = Entries(set);
  d8test::Check(Refused([&] { AssignToGroup(set, a, {1}, 1.0001f); }) && Refused([&] { AssignToGroup(set, a, {1}, 1.5f); }) && Refused([&] { AssignToGroup(set, a, {1}, 2.0f); }) &&
                    Refused([&] { AssignToGroup(set, a, {1}, -0.25f); }) && Refused([&] { AssignToGroup(set, a, {1}, std::nanf("")); }) && Entries(set) == before,
                "weights 1.0001, 1.5, 2, -0.25 and NaN are refused and nothing is stored");
  d8test::Check(Refused([&] { AssignToGroup(set, -1, {1}, 0.5f); }) && Refused([&] { AssignToGroup(set, 2, {1}, 0.5f); }) && Refused([&] { AssignToGroup(set, 7, {1}, 0.5f); }) && Entries(set) == before,
                "group -1, group 2 (= the group count) and group 7 are refused and nothing is stored");
  d8test::Check(Refused([&] { AssignToGroup(set, a, {1, 4}, 0.5f); }) && Refused([&] { AssignToGroup(set, a, {2, -1}, 0.5f); }) && Refused([&] { AssignToGroup(set, a, {-1, 2}, 0.5f); }) &&
                    Entries(set) == before,
                "a vertex out of range (4 of 4, -1) anywhere in the list refuses the whole call: the valid vertices in it are not assigned either");
  AssignToGroup(set, a, {}, 0.5f);
  d8test::Check(Entries(set) == before, "an empty vertex list assigns nothing");
  AssignToGroup(set, 1, {1, 2}, 0.5f);
  d8test::Check(Entries(set) == before + 2 && set.Weight(1, 1, w) && w == 0.5f && set.Weight(2, 1, w) && w == 0.5f && !set.Weight(1, a, w), "group 1 (the last, index = count - 1) accepts an assignment");
}

// CleanGroup argument check and arithmetic on one group: the group index must exist (-1 and the count are refused, nothing changes); with limit 0.25 a weight of exactly
// 0.25 goes (inclusive), 0.5 stays; keep_single keeps a vertex's only membership even at or under the limit but a vertex with two memberships loses the small one.
// v0: A 0.25 only; v1: A 0.25 and B 0.75; v2: A 0.5.
D8_EXTRA_TEST(Sq18R3VgCleanGroupChecksTheGroupAndKeepsALoneMembership) {
  VertexGroupSet set(3);
  const int a = AddVertexGroup(set, "A"), b = AddVertexGroup(set, "B");
  AssignToGroup(set, a, {0, 1}, 0.25f);
  AssignToGroup(set, a, {2}, 0.5f);
  AssignToGroup(set, b, {1}, 0.75f);
  VertexGroupSet bad = set;
  d8test::Check(Refused([&] { CleanGroup(bad, -1, 0.25f, false); }) && Refused([&] { CleanGroup(bad, 2, 0.25f, false); }) && Refused([&] { CleanGroup(bad, 9, 0.25f, true); }) && Entries(bad) == Entries(set),
                "CleanGroup refuses group -1, 2 (= the group count) and 9 and changes nothing");
  VertexGroupSet s = set;
  CleanGroup(s, a, 0.25f, false);
  float w = 0.0f;
  d8test::Check(!s.Weight(0, a, w) && !s.Weight(1, a, w) && s.Weight(2, a, w) && w == 0.5f && s.Weight(1, b, w) && w == 0.75f && Entries(s) == 2,
                "limit 0.25, keep single off: the weights at 0.25 go (inclusive), 0.5 and B 0.75 stay");
  s = set;
  CleanGroup(s, a, 0.25f, true);
  d8test::Check(s.Weight(0, a, w) && w == 0.25f && !s.Weight(1, a, w) && s.Weight(1, b, w) && w == 0.75f && s.Weight(2, a, w) && w == 0.5f && Entries(s) == 3,
                "keep single: v0's only membership A 0.25 stays, v1 (two memberships) loses A 0.25, v2 unchanged");
  s = set;
  CleanGroup(s, b, 0.25f, false);
  d8test::Check(Entries(s) == Entries(set), "limit 0.25 on B: B 0.75 is above it, nothing goes");
  s = set;
  CleanGroup(s, b, 0.75f, true);
  d8test::Check(!s.Weight(1, b, w) && s.Weight(1, a, w) && w == 0.25f && Entries(s) == 3,
                "limit 0.75 on B with keep single: v1 also has A, so B 0.75 (at the limit, inclusive) goes and A 0.25 stays");
}
