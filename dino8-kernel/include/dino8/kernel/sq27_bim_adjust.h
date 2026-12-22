#pragma once

#include <array>
#include <string>
#include <vector>

namespace dino8::kernel::sq27 {

// SQ27 bim: analytical members of a structural model and the ordered adjustment rules that connect two groups of them. The adjusted axes are new
// copies; the input members (the physical model) are never changed.
struct AV {
  double x = 0, y = 0, z = 0;
};
struct AxisMember {
  AV a, b;            // the analytical axis from a to b
};
enum class AdjustKind { Offset, Stretch, Cutback, Snap };
struct AdjustRule {
  AdjustKind kind = AdjustKind::Snap;
  double max_distance = 0;   // the largest movement the rule may make, inclusive
};
// What happened to one end of a moving member.
struct EndAdjustment {
  bool connected = false;    // the end lies on a target axis in the end (it did already, or a rule put it there)
  int rule = -1;             // index of the rule that was applied, -1 when the end was connected already or no rule applied
  int target = -1;           // index of the target axis the end is connected to, -1 when unconnected
  double distance = 0;       // the movement measured as the rule defines it
};
struct AdjustResult {
  bool ok = false;
  std::string error;
  std::vector<AxisMember> adjusted;                  // one per moving member, same order
  std::vector<std::array<EndAdjustment, 2>> ends;    // [member][0 = a, 1 = b]
  int connected_ends = 0;
};
// Each end of each moving member is treated in the order a, then b, on the member as it stands at that moment. An end that already lies within `tolerance` (1e-9)
// of a target axis (a segment) is connected and left alone. Otherwise the rules are tried in the given order and the first one that can put the end on a target
// within its maximum distance is applied; among targets the least movement wins, a tie going to the lower target index. The rules:
//   Stretch: the end moves forward along its own axis (away from the other end) to where that line meets a target axis; the movement is the length of the extension.
//   Cutback: the end moves back along its own axis to where the axis meets a target axis, which must lie within the member (movement less than the member length).
//   Snap:    the end moves to the closest point of the target axis; the other end stays.
//   Offset:  the whole member is shifted, without turning, by the vector from the end to the closest point of the target axis.
// An axis parallel to a target axis cannot be stretched or cut back to it. Refused (ok false): a rule with a negative or NaN maximum distance, a member of zero length,
// a coordinate that is not finite. No rules is allowed (nothing changes).
AdjustResult AdjustMembers(const std::vector<AxisMember>& moving, const std::vector<AxisMember>& targets, const std::vector<AdjustRule>& rules);

}  // namespace dino8::kernel::sq27
