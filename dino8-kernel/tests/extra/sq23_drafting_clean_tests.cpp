// SQ23 drafting: clean-up of line strokes (cad2d_sq23_clean.h, CleanStrokes). Row D8-RHINO-PAIN-0040: merge collinear and coincident lines, order the strokes by depth
// (from the farthest to the nearest), and give a clean-up report.
// Oracle: plane geometry worked out by hand for every case in the comments: strokes on one line merge into the span from the lowest to the highest end when they overlap,
// touch or are a gap apart that does not exceed the tolerance (the gap is measured along the line, the sideways offset of the end points from the line of the first stroke
// has to be within the tolerance too); strokes of another depth or style, or not on the same line, stay.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq23_clean.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::cad2d;
using namespace dino8::kernel::cad2d::sq23;

bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
Stroke S(double ax, double ay, double bx, double by, double depth = 0, int style = 0) { return Stroke{{ax, ay}, {bx, by}, depth, style}; }
bool Is(const Stroke& s, double ax, double ay, double bx, double by) { return Near(s.a.x, ax) && Near(s.a.y, ay) && Near(s.b.x, bx) && Near(s.b.y, by); }

D8_EXTRA_TEST(Sq23CleanMergesCollinearAndCoincidentStrokes) {
  // Two strokes that touch end to end: (0,0)-(5,0) and (5,0)-(10,0) are (0,0)-(10,0).
  CleanResult r = CleanStrokes({S(0, 0, 5, 0), S(5, 0, 10, 0)});
  d8test::Check(r.ok && r.strokes.size() == 1 && Is(r.strokes[0], 0, 0, 10, 0) && r.report.merged == 1 && r.report.duplicates == 0 && r.report.zero_length == 0, "touching strokes merge into (0,0)-(10,0)");
  // Overlapping: (0,0)-(6,0) and (4,0)-(10,0) are (0,0)-(10,0).
  r = CleanStrokes({S(0, 0, 6, 0), S(4, 0, 10, 0)});
  d8test::Check(r.strokes.size() == 1 && Is(r.strokes[0], 0, 0, 10, 0) && r.report.merged == 1, "overlapping strokes merge");
  // One inside the other: (0,0)-(10,0) and (2,0)-(3,0) leave (0,0)-(10,0); in either order.
  r = CleanStrokes({S(0, 0, 10, 0), S(2, 0, 3, 0)});
  d8test::Check(r.strokes.size() == 1 && Is(r.strokes[0], 0, 0, 10, 0) && r.report.merged == 1, "a stroke inside another is absorbed");
  r = CleanStrokes({S(2, 0, 3, 0), S(0, 0, 10, 0)});
  d8test::Check(r.strokes.size() == 1 && Is(r.strokes[0], 0, 0, 10, 0) && r.report.merged == 1, "... also when it comes first");
  // The same stroke twice, and reversed: duplicates, not merges.
  r = CleanStrokes({S(0, 0, 5, 0), S(0, 0, 5, 0)});
  d8test::Check(r.strokes.size() == 1 && Is(r.strokes[0], 0, 0, 5, 0) && r.report.duplicates == 1 && r.report.merged == 0, "an identical stroke is a duplicate");
  r = CleanStrokes({S(0, 0, 5, 0), S(5, 0, 0, 0)});
  d8test::Check(r.strokes.size() == 1 && Is(r.strokes[0], 0, 0, 5, 0) && r.report.duplicates == 1 && r.report.merged == 0, "a reversed stroke is a duplicate, the first one's direction stays");
  // A gap: (0,0)-(4,0) and (6,0)-(10,0) stay two with tolerance 1e-9 and 1.999; they merge with 2 (a gap equal to the tolerance counts) and larger.
  r = CleanStrokes({S(0, 0, 4, 0), S(6, 0, 10, 0)});
  d8test::Check(r.strokes.size() == 2 && r.report.merged == 0, "a gap of 2 is kept at the default tolerance");
  r = CleanStrokes({S(0, 0, 4, 0), S(6, 0, 10, 0)}, 1.999);
  d8test::Check(r.strokes.size() == 2, "tolerance 1.999 keeps the gap of 2");
  r = CleanStrokes({S(0, 0, 4, 0), S(6, 0, 10, 0)}, 2.0);
  d8test::Check(r.strokes.size() == 1 && Is(r.strokes[0], 0, 0, 10, 0) && r.report.merged == 1, "tolerance 2 closes the gap of 2");
  // Sideways offset: (0,0)-(5,0) and (5,0.05)-(10,0.05) are on one line within 0.1 (the merged stroke runs from (0,0) to (10,0.05)), not within 0.01.
  r = CleanStrokes({S(0, 0, 5, 0), S(5, 0.05, 10, 0.05)}, 0.1);
  d8test::Check(r.strokes.size() == 1 && Is(r.strokes[0], 0, 0, 10, 0.05), "an offset of 0.05 merges at tolerance 0.1");
  r = CleanStrokes({S(0, 0, 5, 0), S(5, 0.05, 10, 0.05)}, 0.01);
  d8test::Check(r.strokes.size() == 2, "... but not at tolerance 0.01");
  // Not collinear: an L (0,0)-(5,0) and (5,0)-(5,5), parallel strokes 1 apart, and a stroke at a small angle stay separate.
  r = CleanStrokes({S(0, 0, 5, 0), S(5, 0, 5, 5)});
  d8test::Check(r.strokes.size() == 2 && r.report.merged == 0, "strokes at a right angle are not merged");
  r = CleanStrokes({S(0, 0, 5, 0), S(0, 1, 5, 1)});
  d8test::Check(r.strokes.size() == 2, "parallel strokes 1 apart are not merged");
  r = CleanStrokes({S(0, 0, 5, 0), S(5, 0, 10, 0.5)});
  d8test::Check(r.strokes.size() == 2, "a stroke that leaves the line at a small angle is not merged");
  // A slanted line: (0,0)-(3,4) and (3,4)-(6,8) are (0,0)-(6,8); a vertical one (2,0)-(2,3) and (2,3)-(2,9) are (2,0)-(2,9); a reversed second one gives the same span.
  r = CleanStrokes({S(0, 0, 3, 4), S(3, 4, 6, 8)});
  d8test::Check(r.strokes.size() == 1 && Is(r.strokes[0], 0, 0, 6, 8), "a slanted line merges");
  r = CleanStrokes({S(2, 0, 2, 3), S(2, 9, 2, 3)});
  d8test::Check(r.strokes.size() == 1 && Is(r.strokes[0], 2, 0, 2, 9), "a vertical line merges, one stroke given upside down");
  // A chain given out of order: A-B, C-D, B-C along x: 0-2, 4-6, 2-4 is 0-6.
  r = CleanStrokes({S(0, 0, 2, 0), S(4, 0, 6, 0), S(2, 0, 4, 0)});
  d8test::Check(r.strokes.size() == 1 && Is(r.strokes[0], 0, 0, 6, 0) && r.report.merged == 2, "a chain given out of order is one stroke: two merges");
  // Depth and style: strokes at different depths or of different styles are not merged.
  r = CleanStrokes({S(0, 0, 5, 0, 1), S(5, 0, 10, 0, 2)});
  d8test::Check(r.strokes.size() == 2, "different depths stay apart");
  r = CleanStrokes({S(0, 0, 5, 0, 1), S(5, 0, 10, 0, 1.0 + 1e-12)});
  d8test::Check(r.strokes.size() == 1, "depths within the tolerance merge");
  r = CleanStrokes({S(0, 0, 5, 0, 0, 1), S(5, 0, 10, 0, 0, 2)});
  d8test::Check(r.strokes.size() == 2, "different styles stay apart");
  r = CleanStrokes({S(0, 0, 5, 0, 0, 3), S(0, 0, 5, 0, 0, 4)});
  d8test::Check(r.strokes.size() == 2 && r.report.duplicates == 0, "the same stroke in two styles is not a duplicate");
  // Zero length: (1,1)-(1,1) and a stroke 1e-12 long are removed; a stroke of length 0.001 stays at the default tolerance and goes with tolerance 0.001 (length not above it).
  r = CleanStrokes({S(1, 1, 1, 1), S(2, 2, 2 + 1e-12, 2), S(0, 0, 5, 0)});
  d8test::Check(r.strokes.size() == 1 && r.report.zero_length == 2 && Is(r.strokes[0], 0, 0, 5, 0), "zero-length strokes are removed and counted");
  r = CleanStrokes({S(0, 0, 0.001, 0)});
  d8test::Check(r.strokes.size() == 1 && r.report.zero_length == 0, "a stroke 0.001 long stays at the default tolerance");
  r = CleanStrokes({S(0, 0, 0.001, 0)}, 0.001);
  d8test::Check(r.strokes.empty() && r.report.zero_length == 1, "and goes at tolerance 0.001 (not longer than the tolerance)");
  // The default tolerance is 1e-9: a stroke 5e-7 long stays, a gap or a sideways offset of 5e-7 keeps strokes apart.
  r = CleanStrokes({S(0, 0, 5e-7, 0)});
  d8test::Check(r.strokes.size() == 1 && r.report.zero_length == 0, "at the default tolerance a stroke 5e-7 long stays");
  r = CleanStrokes({S(0, 0, 4, 0), S(4 + 5e-7, 0, 8, 0)});
  d8test::Check(r.strokes.size() == 2, "... and a gap of 5e-7 keeps two strokes apart");
  r = CleanStrokes({S(0, 0, 5, 0), S(5, 5e-7, 10, 5e-7)});
  d8test::Check(r.strokes.size() == 2, "... as does a sideways offset of 5e-7");
  // A stroke that is on the line of two groups joins the first one: tolerance 1, lines y = 0 (0 to 4) and y = 1.5 (0 to 10); a stroke at y = 0.75 from x 6 to 8 is within 1 of both,
  // joins the first (a gap of 2 from its stroke, so it stays a piece of its own) and is not absorbed by the long second one.
  r = CleanStrokes({S(0, 0, 4, 0), S(0, 1.5, 10, 1.5), S(6, 0.75, 8, 0.75)}, 1.0);
  d8test::Check(r.strokes.size() == 3 && Is(r.strokes[0], 0, 0, 4, 0) && Is(r.strokes[1], 6, 0.75, 8, 0.75) && Is(r.strokes[2], 0, 1.5, 10, 1.5), "a stroke near two lines joins the first group");
  // Nothing in, nothing out; a bad tolerance is refused.
  r = CleanStrokes({});
  d8test::Check(r.ok && r.strokes.empty() && r.report.input == 0 && r.report.Text() == "0 strokes in, 0 out: 0 zero-length removed, 0 duplicates removed, 0 merged", "no strokes: an empty result and report");
  d8test::Check(!CleanStrokes({S(0, 0, 1, 0)}, -1).ok && !CleanStrokes({S(0, 0, 1, 0)}, std::nan("")).ok, "a negative or NaN tolerance is refused");
}

D8_EXTRA_TEST(Sq23CleanOrdersByDepthAndReports) {
  // Order: four separate strokes at depths 5, 1, 9 and 3 come out 9, 5, 3, 1 (farthest first).
  CleanResult r = CleanStrokes({S(0, 0, 1, 0, 5), S(0, 2, 1, 2, 1), S(0, 4, 1, 4, 9), S(0, 6, 1, 6, 3)});
  d8test::Check(r.strokes.size() == 4 && Near(r.strokes[0].depth, 9) && Near(r.strokes[1].depth, 5) && Near(r.strokes[2].depth, 3) && Near(r.strokes[3].depth, 1), "ordered from the farthest to the nearest: 9, 5, 3, 1");
  d8test::Check(Is(r.strokes[0], 0, 4, 1, 4) && Is(r.strokes[3], 0, 2, 1, 2), "each stroke keeps its own geometry: depth 9 at y = 4, depth 1 at y = 2");
  // Equal depths keep the input order of their groups: three strokes at depth 2 at y = 0, 2, 4 in that order stay in it.
  r = CleanStrokes({S(0, 0, 1, 0, 2), S(0, 2, 1, 2, 2), S(0, 4, 1, 4, 2)});
  d8test::Check(r.strokes.size() == 3 && Is(r.strokes[0], 0, 0, 1, 0) && Is(r.strokes[1], 0, 2, 1, 2) && Is(r.strokes[2], 0, 4, 1, 4), "equal depths keep the input order");
  // Merged strokes are ordered by their depth too: the pair at depth 7 (merged) comes before the one at depth 4 although it came later in the input.
  r = CleanStrokes({S(0, 0, 1, 0, 4), S(0, 2, 2, 2, 7), S(2, 2, 5, 2, 7)});
  d8test::Check(r.strokes.size() == 2 && Near(r.strokes[0].depth, 7) && Is(r.strokes[0], 0, 2, 5, 2) && Near(r.strokes[1].depth, 4), "a merged stroke is ordered by its depth");
  // Negative depths (behind) are ordered numerically: 3, 0, -2.
  r = CleanStrokes({S(0, 0, 1, 0, 0), S(0, 2, 1, 2, -2), S(0, 4, 1, 4, 3)});
  d8test::Check(Near(r.strokes[0].depth, 3) && Near(r.strokes[1].depth, 0) && Near(r.strokes[2].depth, -2), "depths 3, 0, -2 in that order");
  // The report: nine strokes: two zero-length, one duplicate, three that merge into one (two merges), and three others: (1,1)-(1,1); (2,2)-(2,2); A (0,0)-(4,0) twice
  // (one duplicate); B (10,0)-(12,0), (12,0)-(15,0), (14,0)-(20,0) (two merges, one stroke (10,0)-(20,0)); C (0,5)-(3,5); D (0,6)-(0,9) -> 9 in,
  // output A, B, C, D = 4, with zero-length 2, duplicates 1, merged 2.
  const std::vector<Stroke> in{S(1, 1, 1, 1), S(0, 0, 4, 0), S(10, 0, 12, 0), S(0, 0, 4, 0), S(12, 0, 15, 0), S(0, 5, 3, 5), S(2, 2, 2, 2), S(14, 0, 20, 0), S(0, 6, 0, 9)};
  r = CleanStrokes(in);
  d8test::Check(r.ok && r.report.input == 9 && r.report.output == 4 && r.report.zero_length == 2 && r.report.duplicates == 1 && r.report.merged == 2 && r.strokes.size() == 4, "report: 9 in, 4 out, 2 zero-length, 1 duplicate, 2 merged");
  d8test::Check(r.report.Text() == "9 strokes in, 4 out: 2 zero-length removed, 1 duplicates removed, 2 merged", "the report text");
  d8test::Check(Is(r.strokes[0], 0, 0, 4, 0) && Is(r.strokes[1], 10, 0, 20, 0) && Is(r.strokes[2], 0, 5, 3, 5) && Is(r.strokes[3], 0, 6, 0, 9), "the four strokes that remain, in order of first appearance");
  // Counts add up: in = out + zero-length + duplicates + merged.
  d8test::Check(r.report.input == r.report.output + r.report.zero_length + r.report.duplicates + r.report.merged, "in = out + zero-length + duplicates + merged");
  // Running the clean-up again changes nothing.
  const CleanResult again = CleanStrokes(r.strokes);
  d8test::Check(again.report.output == 4 && again.report.zero_length == 0 && again.report.duplicates == 0 && again.report.merged == 0 && Is(again.strokes[1], 10, 0, 20, 0), "a second run changes nothing");
}

}  // namespace
