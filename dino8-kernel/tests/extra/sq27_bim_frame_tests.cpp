// SQ27 bim: tests of include/dino8/kernel/sq27_bim_frame.h for the Register rows D8-ARCHICAD-STRUCT-0019 (releases at member ends and edges, rigid override on export)
// and D8-REVIT-STRUCT-0047 (a truss family stretched to the span of each placed truss). Expected values are worked out by hand: the release table of each end shape, and
// right triangles with whole-number sides for the truss (2, 1.5, 2.5) with the lengths of the chords from Pythagoras.
#include <cmath>
#include <cstddef>
#include <vector>

#include "dino8/kernel/sq27_bim_frame.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq27;

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }

EndRelease Fixed() { return EndRelease(); }
EndRelease Hinge() {
  EndRelease e;
  for (DofRelease& d : e.rotation) d.kind = ReleaseKind::Free;
  return e;
}
EndRelease AllFree() {
  EndRelease e = Hinge();
  for (DofRelease& d : e.translation) d.kind = ReleaseKind::Free;
  return e;
}
bool RigidAll(const std::array<ExportDof, 6>& x) {
  for (const ExportDof& d : x)
    if (!d.rigid) return false;
  return true;
}

// D8-ARCHICAD-STRUCT-0019: "Set translation and rotation release values (rigid, free or custom) at the ends of one-dimensional members and edges of two-dimensional members, with an
// export option that treats unconnected ends as rigid."
// Clauses: (1) each of the six components of an end or edge is rigid, free or custom (a spring stiffness above zero); invalid custom values are refused; (2) an end with rigid translations
// and free rotations is a hinge, all rigid is fixed, all free is free, anything else (custom values, one free translation, one rigid rotation) is partial; (3) the export gives rigid, or
// a stiffness (0 for free, the custom value); (4) the rigid-when-unconnected option exports every component of an unconnected end rigid, and does nothing for a connected end or when off;
// (5) a member exports all its ends or edges together (two for a beam, any number for a plate); (6) refusals: lists of different length or an invalid release.
D8_EXTRA_TEST(Sq27BimMemberEndReleases) {
  d8test::Check(ClassifyEnd(Fixed()) == EndShape::Fixed && ClassifyEnd(Hinge()) == EndShape::Hinge && ClassifyEnd(AllFree()) == EndShape::Free, "classification: all rigid is fixed, rigid translations with free rotations a hinge, all free is free");
  EndRelease slide = Fixed();
  slide.translation[0].kind = ReleaseKind::Free;
  EndRelease torsion = Hinge();
  torsion.rotation[0].kind = ReleaseKind::Rigid;
  EndRelease spring = Hinge();
  spring.rotation[1].kind = ReleaseKind::Custom;
  spring.rotation[1].stiffness = 5000.0;
  EndRelease custom_t = Fixed();
  custom_t.translation[2].kind = ReleaseKind::Custom;
  custom_t.translation[2].stiffness = 1e6;
  EndRelease free_rot_only_one = Fixed();
  free_rot_only_one.rotation[2].kind = ReleaseKind::Free;
  EndRelease trans_free_rot_rigid = Fixed();
  for (DofRelease& d : trans_free_rot_rigid.translation) d.kind = ReleaseKind::Free;
  d8test::Check(ClassifyEnd(slide) == EndShape::Partial && ClassifyEnd(torsion) == EndShape::Partial && ClassifyEnd(spring) == EndShape::Partial && ClassifyEnd(custom_t) == EndShape::Partial && ClassifyEnd(free_rot_only_one) == EndShape::Partial && ClassifyEnd(trans_free_rot_rigid) == EndShape::Partial,
                "classification: a sliding end, a hinge with rigid torsion, a custom rotation or translation, a single free rotation and free translations with rigid rotations are all partial");
  EndRelease zero = spring;
  zero.rotation[1].stiffness = 0.0;
  EndRelease neg = spring;
  neg.rotation[1].stiffness = -1.0;
  EndRelease nan = spring;
  nan.rotation[1].stiffness = std::nan("");
  EndRelease inf = spring;
  inf.rotation[1].stiffness = INFINITY;
  EndRelease junk = Hinge();
  junk.translation[0].stiffness = std::nan("");     // ignored for a rigid component
  junk.rotation[0].stiffness = -7.0;                // ignored for a free component
  EndRelease bad_t = Fixed();
  bad_t.translation[1].kind = ReleaseKind::Custom;
  bad_t.translation[1].stiffness = -3.0;
  d8test::Check(ValidRelease(spring) && ValidRelease(Fixed()) && ValidRelease(Hinge()) && ValidRelease(junk) && !ValidRelease(zero) && !ValidRelease(neg) && !ValidRelease(nan) && !ValidRelease(inf) && !ValidRelease(bad_t),
                "validity: a custom stiffness must be above zero and finite (also on a translation); stiffness values of rigid and free components are ignored");
  const std::array<ExportDof, 6> eh = ExportEnd(Hinge(), true, false);
  d8test::Check(eh[0].rigid && eh[1].rigid && eh[2].rigid && !eh[3].rigid && !eh[4].rigid && !eh[5].rigid && eh[3].stiffness == 0.0 && eh[5].stiffness == 0.0, "export of a connected hinge: three rigid translations, three rotations with stiffness 0 (free)");
  const std::array<ExportDof, 6> es = ExportEnd(spring, true, false);
  d8test::Check(es[0].rigid && !es[4].rigid && es[4].stiffness == 5000.0 && !es[3].rigid && es[3].stiffness == 0.0 && RigidAll(ExportEnd(Fixed(), true, false)), "export of a spring: the Y rotation exports stiffness 5000, the other rotations 0; a fixed end exports all rigid");
  const std::array<ExportDof, 6> ec = ExportEnd(custom_t, true, false), ef = ExportEnd(AllFree(), true, true);
  d8test::Check(!ec[2].rigid && ec[2].stiffness == 1e6 && ec[0].rigid && ec[5].rigid && RigidAll(ef) == false && !ef[0].rigid && ef[0].stiffness == 0.0, "a custom translation exports 1e6 N/m on z; a connected all-free end stays free with the option on");
  d8test::Check(RigidAll(ExportEnd(Hinge(), false, true)) && RigidAll(ExportEnd(AllFree(), false, true)) && RigidAll(ExportEnd(spring, false, true)) && !RigidAll(ExportEnd(Hinge(), false, false)) && !RigidAll(ExportEnd(Hinge(), true, true)) && !ExportEnd(spring, false, false)[4].rigid && ExportEnd(spring, false, false)[4].stiffness == 5000.0,
                "rigid override: an unconnected end exports all six rigid with the option on (whatever its release); off it keeps its release; a connected end keeps it even with the option on");
  const std::vector<std::array<ExportDof, 6>> beam = ExportMember({Hinge(), Hinge()}, {true, false}, true);
  const std::vector<std::array<ExportDof, 6>> beam2 = ExportMember({Hinge(), Hinge()}, {true, false}, false);
  d8test::Check(beam.size() == 2 && !RigidAll(beam[0]) && RigidAll(beam[1]) && beam2.size() == 2 && !RigidAll(beam2[0]) && !RigidAll(beam2[1]), "a beam with hinges at both ends, only the first connected: with the option the second end exports rigid, without it both stay hinges");
  const std::vector<std::array<ExportDof, 6>> plate = ExportMember({AllFree(), AllFree(), Hinge(), spring}, {true, false, false, true}, true);
  d8test::Check(plate.size() == 4 && !plate[0][0].rigid && RigidAll(plate[1]) && RigidAll(plate[2]) && !plate[3][4].rigid && plate[3][4].stiffness == 5000.0 && plate[3][0].rigid, "a plate with four edges, edges 1 and 2 unconnected: those two export rigid, edges 0 and 3 keep their releases (all free; a spring on the Y rotation)");
  d8test::Check(ExportMember({Hinge()}, {true, false}, false).empty() && ExportMember({Hinge(), Hinge()}, {true}, false).empty() && ExportMember({Hinge(), zero}, {true, true}, false).empty() && ExportMember({}, {}, true).empty() && ExportMember({Hinge()}, {true}, false).size() == 1,
                "refused: different list lengths and an invalid release give nothing; no ends give nothing; one valid end gives one export");
}

// D8-REVIT-STRUCT-0047: "A custom truss is defined in a family file by sketching top chord, bottom chord and web layout lines against reference planes, and the layout stretches to the
// span of each placed truss."
// Clauses: (1) layout points are locked to the left plane (x = offset), the right plane (x = span - offset) or a fraction of the span (x = fraction x span), their heights are kept;
// (2) member lengths follow from the stretched positions and the kept heights (chords and diagonal webs change, vertical webs do not); (3) lengths are summed by role;
// (4) refusals: a span that is not positive or finite, too few points or no members, a bad member, a fraction outside [0, 1], a negative offset, a point outside the span, a member of no length.
// Hand values: points B0 (left 0, z 0), B1 (half, 0), B2 (right 0, 0), T3 (left 0, z 1), T4 (half, 1.5), T5 (right 0, 1), B6 (left 2, 0); members bottom 0-6, 6-1, 1-2, top 3-4, 4-5,
// webs 0-3, 1-4, 2-5, 6-4. Span 8: bottom 2 + 2 + 4 = 8, top 2 x sqrt(16.25) = 8.06226, webs 1 + 1.5 + 1 + 2.5 (the 2, 1.5, 2.5 triangle) = 6. Span 12: bottom 2 + 4 + 6, top 2 x sqrt(36.25) =
// 12.04159, webs 1 + 1.5 + 1 + sqrt(18.25) = 7.77200.
D8_EXTRA_TEST(Sq27BimTrussStretchesToSpan) {
  TrussFamily f;
  f.points = {{Anchor::Left, 0, 0}, {Anchor::Proportional, 0.5, 0}, {Anchor::Right, 0, 0}, {Anchor::Left, 0, 1}, {Anchor::Proportional, 0.5, 1.5}, {Anchor::Right, 0, 1}, {Anchor::Left, 2, 0}};
  f.members = {{0, 6, MemberRole::BottomChord}, {6, 1, MemberRole::BottomChord}, {1, 2, MemberRole::BottomChord}, {3, 4, MemberRole::TopChord}, {4, 5, MemberRole::TopChord}, {0, 3, MemberRole::Web}, {1, 4, MemberRole::Web}, {2, 5, MemberRole::Web}, {6, 4, MemberRole::Web}};
  const PlacedTruss a = PlaceTruss(f, 8.0);
  d8test::Check(a.ok && a.x.size() == 7 && Near(a.x[0], 0) && Near(a.x[1], 4) && Near(a.x[2], 8) && Near(a.x[3], 0) && Near(a.x[4], 4) && Near(a.x[5], 8) && Near(a.x[6], 2), "span 8: nodes at x = 0, 4, 8, 0, 4, 8 and the left-locked point at 2");
  d8test::Check(a.ok && a.length.size() == 9 && Near(a.length[0], 2) && Near(a.length[1], 2) && Near(a.length[2], 4) && Near(a.length[3], std::sqrt(16.25)) && Near(a.length[4], std::sqrt(16.25)) && Near(a.length[5], 1) && Near(a.length[6], 1.5) && Near(a.length[7], 1) && Near(a.length[8], 2.5),
                "span 8: member lengths 2, 2, 4 (bottom), 4.0311, 4.0311 (top), 1, 1.5, 1 (verticals) and 2.5 (diagonal)");
  d8test::Check(Near(a.bottom_chord_length, 8.0) && Near(a.top_chord_length, 2.0 * std::sqrt(16.25)) && Near(a.web_length, 6.0), "span 8: bottom chord 8, top chord 8.06226, webs 6");
  const PlacedTruss b = PlaceTruss(f, 12.0);
  d8test::Check(b.ok && Near(b.x[1], 6) && Near(b.x[2], 12) && Near(b.x[5], 12) && Near(b.x[6], 2) && Near(b.length[0], 2) && Near(b.length[1], 4) && Near(b.length[2], 6) && Near(b.length[3], std::sqrt(36.25)) && Near(b.length[5], 1) && Near(b.length[6], 1.5) && Near(b.length[8], std::sqrt(18.25)) &&
                    Near(b.bottom_chord_length, 12.0) && Near(b.top_chord_length, 2.0 * std::sqrt(36.25)) && Near(b.web_length, 3.5 + std::sqrt(18.25)),
                "span 12: the proportional and right-locked points move (x = 6, 12), the left-locked one stays at 2; vertical webs keep their length, the diagonal becomes sqrt 18.25, bottom chord 12, top chord 12.04159, webs 7.77200");
  d8test::Check(PlaceTruss(f, 2.0).ok && Near(PlaceTruss(f, 2.0).x[6], 2.0) && !PlaceTruss(f, 1.9999).ok && !PlaceTruss(f, 0.0).ok && !PlaceTruss(f, -8.0).ok && !PlaceTruss(f, std::nan("")).ok && !PlaceTruss(f, INFINITY).ok,
                "a span of 2 just holds the point locked 2 from the left plane (inclusive); 1.9999, 0, negative, NaN and infinite spans are refused");
  TrussFamily right = f;
  right.points[2].offset = 3.0;           // 3 in from the right plane
  const PlacedTruss r3 = PlaceTruss(right, 8.0);
  d8test::Check(r3.ok && Near(r3.x[2], 5.0) && Near(r3.length[2], 1.0) && !PlaceTruss(right, 2.5).ok && PlaceTruss(right, 3.0).ok && Near(PlaceTruss(right, 3.0).x[2], 0.0), "a point locked 3 from the right plane sits at x = 5 on span 8, and fits down to a span of 3 (x = 0) but not 2.5");
  TrussFamily few;
  few.points = {{Anchor::Left, 0, 0}};
  few.members = {{0, 0, MemberRole::Web}};
  TrussFamily nomem;
  nomem.points = f.points;
  TrussFamily badidx = f;
  badidx.members.push_back({0, 7, MemberRole::Web});
  TrussFamily selfm = f;
  selfm.members.push_back({3, 3, MemberRole::Web});
  TrussFamily negidx = f;
  negidx.members.push_back({-1, 2, MemberRole::Web});
  TrussFamily negidx2 = f;
  negidx2.members.push_back({2, -1, MemberRole::Web});
  TrussFamily frac = f;
  frac.points[1].offset = 1.2;
  TrussFamily fracneg = f;
  fracneg.points[1].offset = -0.1;
  TrussFamily negoff = f;
  negoff.points[6].offset = -1.0;
  TrussFamily zerolen = f;
  zerolen.members.push_back({0, 6, MemberRole::Web});
  zerolen.points[6] = {Anchor::Left, 0, 0};           // now point 6 coincides with point 0 and member 0-6 has no length
  TrussFamily edge;
  edge.points = {{Anchor::Proportional, 0.0, 0}, {Anchor::Proportional, 1.0, 0}};     // the fractions 0 and 1 are allowed
  edge.members = {{0, 1, MemberRole::BottomChord}};
  d8test::Check(!PlaceTruss(few, 5.0).ok && !PlaceTruss(nomem, 5.0).ok && !PlaceTruss(badidx, 8.0).ok && !PlaceTruss(selfm, 8.0).ok && !PlaceTruss(negidx, 8.0).ok && !PlaceTruss(negidx2, 8.0).ok && !PlaceTruss(frac, 8.0).ok && !PlaceTruss(fracneg, 8.0).ok && !PlaceTruss(negoff, 8.0).ok && !PlaceTruss(zerolen, 8.0).ok && PlaceTruss(edge, 8.0).ok && Near(PlaceTruss(edge, 8.0).x[1], 8.0) && Near(PlaceTruss(edge, 8.0).bottom_chord_length, 8.0),
                "refused: one point, no members, a member index 7 or -1 or joining a point to itself, a fraction of 1.2 or -0.1, a negative offset, a member of no length; a fraction of exactly 1 is allowed");
  d8test::Check(!PlaceTruss(f, 0.0).error.empty() && !PlaceTruss(few, 5.0).error.empty() && !PlaceTruss(badidx, 8.0).error.empty() && !PlaceTruss(frac, 8.0).error.empty() && !PlaceTruss(negoff, 8.0).error.empty() && !PlaceTruss(zerolen, 8.0).error.empty() && !PlaceTruss(f, 1.5).error.empty() && PlaceTruss(f, 8.0).error.empty() &&
                    PlaceTruss(f, 1.5).x.empty() && PlaceTruss(zerolen, 8.0).length.empty() && PlaceTruss(badidx, 8.0).x.empty(),
                "truss refusals carry a message and leave no nodes or lengths behind");
}

}  // namespace
