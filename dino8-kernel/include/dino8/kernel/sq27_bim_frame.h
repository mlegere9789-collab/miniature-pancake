#pragma once

#include <array>
#include <string>
#include <vector>

namespace dino8::kernel::sq27 {

// SQ27 bim: member end releases and parametric trusses. Plain numbers.

// ---------------------------------------------------------------------------------------------------------------------------
// Releases at the ends of a one-dimensional member and the edges of a two-dimensional member. Each of the six components (translation along the local
// x, y, z and rotation about them) is Rigid (fully transmitted), Free (nothing transmitted) or Custom with a spring stiffness (N/m for a translation,
// N m/rad for a rotation, strictly positive and finite).
enum class ReleaseKind { Rigid, Free, Custom };
struct DofRelease {
  ReleaseKind kind = ReleaseKind::Rigid;
  double stiffness = 0;    // used for Custom only
};
struct EndRelease {
  std::array<DofRelease, 3> translation;
  std::array<DofRelease, 3> rotation;
};
// What an end looks like in a drawing: Fixed (all six rigid), Hinge (three translations rigid, three rotations free), Free (all six free), Partial (anything else,
// custom values included).
enum class EndShape { Fixed, Hinge, Free, Partial };
EndShape ClassifyEnd(const EndRelease& e);
// A release is valid when every Custom component has a stiffness above zero and not infinite or NaN.
bool ValidRelease(const EndRelease& e);
// The value exported for one component: rigid (an infinitely stiff link), or a finite stiffness (0 for Free, the given value for Custom).
struct ExportDof {
  bool rigid = true;
  double stiffness = 0;    // meaningful when !rigid
};
// Export of one end: translations x, y, z then rotations x, y, z. With `rigid_when_unconnected` an end that is not connected to anything exports all six components
// rigid whatever its release says; a connected end always exports its own release.
std::array<ExportDof, 6> ExportEnd(const EndRelease& e, bool connected, bool rigid_when_unconnected);
// Export of every end or edge of a member (two ends for a beam, one per edge for a plate); connected[i] belongs to ends[i]. Refused (empty): lists of different
// length, or an invalid release.
std::vector<std::array<ExportDof, 6>> ExportMember(const std::vector<EndRelease>& ends, const std::vector<bool>& connected, bool rigid_when_unconnected);

// ---------------------------------------------------------------------------------------------------------------------------
// A truss family laid out against reference planes and stretched to the span of each placed truss. Points lie in the vertical plane of the truss: x along
// the span from the left end plane (x = 0) to the right end plane (x = span), z the elevation above the bottom chord level.
enum class Anchor { Left, Right, Proportional };
struct TrussPoint {
  Anchor anchor = Anchor::Left;
  double offset = 0;       // Left: distance from the left plane; Right: distance from the right plane (inward); Proportional: fraction of the span, 0 to 1
  double z = 0;
};
enum class MemberRole { TopChord, BottomChord, Web };
struct TrussMember {
  int a = 0, b = 0;        // point indices
  MemberRole role = MemberRole::Web;
};
struct TrussFamily {
  std::vector<TrussPoint> points;
  std::vector<TrussMember> members;
};
struct PlacedTruss {
  bool ok = false;
  std::string error;
  std::vector<double> x;               // node positions along the span
  std::vector<double> length;          // one per member
  double top_chord_length = 0, bottom_chord_length = 0, web_length = 0;   // sums by role
};
// x of a Left point = offset, of a Right point = span - offset, of a Proportional point = offset x span; z is kept. The members keep their connectivity, so their lengths
// change with the span. Refused (ok false): a span that is not positive, a family with fewer than 2 points or no members, a member index out of range or joining a point
// to itself, a Proportional offset outside [0, 1], a negative Left or Right offset, a node that falls outside [0, span] at this span, two joined points that coincide.
PlacedTruss PlaceTruss(const TrussFamily& family, double span);

}  // namespace dino8::kernel::sq27
