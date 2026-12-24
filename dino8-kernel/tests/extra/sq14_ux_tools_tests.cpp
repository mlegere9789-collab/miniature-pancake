// SQ14 ux squad: architectural length text, model statistics, journal clean-up, perpendicular guide, zoom to a border (ux_tools.h).
//
// Oracles: every text and number is worked out by hand in the comment above the check from the plain arithmetic (12 inches to the foot, rounding to
// the nearest fraction, the tree of components counted by hand, the perpendicular foot by the dot product, pixels and world units by proportion).
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/ux_tools.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using Strings = std::vector<std::string>;

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }

// D8-SKETCHUP-CENSUS-0237: suppress zero feet and zero inches in architectural length text.
D8_EXTRA_TEST(Sq14UxArchitecturalSuppressZeros) {
  // 63.5 in = 5 ft 3.5 in = 5'-3 1/2".
  d8test::Check(FormatArchitectural(63.5, 2, false, false) == "5'-3 1/2\"" && FormatArchitectural(63.5, 16, false, false) == "5'-3 1/2\"" && FormatArchitectural(63.5, 2, true, true) == "5'-3 1/2\"", "63.5 in is 5'-3 1/2\" (fraction in lowest terms at denominator 2 and 16); nothing is zero, so suppression changes nothing");
  // Zero inches: 60 in = 5'-0"; suppressed 5'.
  d8test::Check(FormatArchitectural(60, 16, false, false) == "5'-0\"" && FormatArchitectural(60, 16, false, true) == "5'" && FormatArchitectural(60, 16, true, false) == "5'-0\"" && FormatArchitectural(60, 16, true, true) == "5'", "60 in: 5'-0\"; with zero inches suppressed 5'; suppressing zero feet changes nothing (the feet are 5)");
  d8test::Check(FormatArchitectural(12, 16, false, false) == "1'-0\"" && FormatArchitectural(12, 16, true, true) == "1'" && FormatArchitectural(120, 4, false, true) == "10'", "12 in is 1'-0\" or 1'; 120 in is 10'");
  // Zero feet: 3.5 in = 0'-3 1/2"; suppressed 3 1/2".
  d8test::Check(FormatArchitectural(3.5, 16, false, false) == "0'-3 1/2\"" && FormatArchitectural(3.5, 16, true, false) == "3 1/2\"" && FormatArchitectural(3.5, 16, false, true) == "0'-3 1/2\"" && FormatArchitectural(3.5, 16, true, true) == "3 1/2\"", "3.5 in: 0'-3 1/2\"; with zero feet suppressed 3 1/2\"; suppressing zero inches changes nothing (they are 3 1/2)");
  d8test::Check(FormatArchitectural(0.5, 16, false, false) == "0'-1/2\"" && FormatArchitectural(0.5, 16, true, false) == "1/2\"" && FormatArchitectural(0.5, 16, true, true) == "1/2\"", "0.5 in is a fraction without whole inches: 0'-1/2\" or 1/2\"");
  d8test::Check(FormatArchitectural(5, 16, true, false) == "5\"" && FormatArchitectural(5, 16, false, false) == "0'-5\"", "5 in with whole inches and no fraction: 5\" or 0'-5\"");
  // Zero length.
  d8test::Check(FormatArchitectural(0, 16, false, false) == "0'-0\"" && FormatArchitectural(0, 16, true, false) == "0\"" && FormatArchitectural(0, 16, false, true) == "0'" && FormatArchitectural(0, 16, true, true) == "0\"", "zero: 0'-0\"; zero feet suppressed 0\"; zero inches suppressed 0'; both suppressed 0\"");
  // Rounding to the nearest 1/16, halves away from zero. 71.99 in x 16 = 1151.84 -> 1152 = 6 ft exactly. 11.96875 = 11 31/32 -> x 16 = 191.5 -> 192 = 1 ft.
  d8test::Check(FormatArchitectural(71.99, 16, false, false) == "6'-0\"" && FormatArchitectural(71.99, 16, false, true) == "6'" && FormatArchitectural(11.96875, 16, false, false) == "1'-0\"" && FormatArchitectural(11.99, 2, false, true) == "1'", "rounding carries into the feet: 71.99 in -> 6'-0\", 11.96875 in (halfway, goes up) -> 1'-0\", 11.99 in at 1/2 -> 1'");
  d8test::Check(FormatArchitectural(0.3, 16, false, false) == "0'-5/16\"" && FormatArchitectural(1.999, 2, false, false) == "0'-2\"" && FormatArchitectural(5.25, 8, false, false) == "0'-5 1/4\"" && FormatArchitectural(5.25, 1, false, false) == "0'-5\"" && FormatArchitectural(5.5, 1, false, false) == "0'-6\"" && FormatArchitectural(150.75, 4, false, false) == "12'-6 3/4\"" && FormatArchitectural(0.00390625, 256, false, false) == "0'-1/256\"", "0.3 in at 1/16 -> 5/16; 1.999 at 1/2 -> 2; 5.25 at 1/8 -> 5 1/4 (2/8 reduced); 5.25 at 1 -> 5; 5.5 at 1 -> 6 (halves up); 150.75 at 1/4 -> 12'-6 3/4\"; 1/256 in");
  // Rounding to zero removes the zero feet / inches even when a value was not zero.
  d8test::Check(FormatArchitectural(0.01, 16, true, true) == "0\"" && FormatArchitectural(0.01, 16, false, false) == "0'-0\"" && FormatArchitectural(59.99, 16, false, true) == "5'", "0.01 in rounds to 0 at 1/16: both suppressed gives 0\"; 59.99 in rounds to 5 ft exactly: 5'");
  // Negative lengths: a minus sign in front, none when the result is zero.
  d8test::Check(FormatArchitectural(-63.5, 2, false, false) == "-5'-3 1/2\"" && FormatArchitectural(-3.5, 16, true, false) == "-3 1/2\"" && FormatArchitectural(-60, 16, false, true) == "-5'" && FormatArchitectural(-0.04, 16, false, false) == "-0'-1/16\"" && FormatArchitectural(-0.01, 16, false, false) == "0'-0\"" && FormatArchitectural(-0.01, 16, true, true) == "0\"", "negative lengths: -5'-3 1/2\", -3 1/2\", -5'; -0.04 in is -0'-1/16\"; -0.01 in rounds to zero and has no sign");
  // One whole inch with a fraction keeps its blank: 1.5 in = 0'-1 1/2"; 17.25 in = 1'-5 1/4" (12 + 5.25).
  d8test::Check(FormatArchitectural(1.5, 16, false, false) == "0'-1 1/2\"" && FormatArchitectural(1.5, 16, true, false) == "1 1/2\"" && FormatArchitectural(17.25, 4, false, false) == "1'-5 1/4\"" && FormatArchitectural(10.75, 4, true, true) == "10 3/4\"", "1.5 in is 0'-1 1/2\" (one whole inch and a fraction), 17.25 in is 1'-5 1/4\", 10.75 in without zero feet is 10 3/4\"");
  // Huge lengths: up to 1e12 inches are written (1e12 in = 83333333333 ft 4 in), above that the text is empty.
  d8test::Check(FormatArchitectural(1e12, 16, false, false) == "83333333333'-4\"" && FormatArchitectural(-1e12, 16, false, false) == "-83333333333'-4\"" && FormatArchitectural(1.5e12, 16, false, false).empty() && FormatArchitectural(-2e12, 16, false, false).empty() && FormatArchitectural(1e12 + 1e5, 16, false, false).empty(), "1e12 in is 83333333333'-4\" and -1e12 in is -83333333333'-4\"; 1e12 + 1e5, 1.5e12 and -2e12 give empty text (beyond what is written)");
  // Refusals: denominator not a power of two in 1..256, or a length that is not finite.
  d8test::Check(FormatArchitectural(5, 3, false, false).empty() && FormatArchitectural(5, 0, false, false).empty() && FormatArchitectural(5, -2, false, false).empty() && FormatArchitectural(5, 512, false, false).empty() && FormatArchitectural(5, 12, false, false).empty() && FormatArchitectural(std::nan(""), 16, false, false).empty() && FormatArchitectural(INFINITY, 16, false, false).empty() && !FormatArchitectural(5, 256, false, false).empty() && !FormatArchitectural(5, 1, false, false).empty(), "denominators 3, 0, -2, 12 and 512, and NaN or infinite lengths give empty text; 1 and 256 are allowed");
}

// D8-SKETCHUP-CENSUS-0317: counting nested entities in the statistics list.
D8_EXTRA_TEST(Sq14UxStatisticsNestedComponents) {
  ModelStatistics m;
  // Window = 12 edges, 6 faces. Sash = 4, 1. Frame = 8, 3 holding two Sashes. Wall = 20, 5 holding a Frame and a Window.
  d8test::Check(m.DefineComponent("Window", 12, 6, {}) && m.DefineComponent("Sash", 4, 1, {}) && m.DefineComponent("Frame", 8, 3, {"Sash", "Sash"}) && m.DefineComponent("Wall", 20, 5, {"Frame", "Window"}), "setup: four component definitions");
  // The model: 10 edges, 2 faces and the instances Wall, Wall, Window.
  d8test::Check(m.SetModel(10, 2, {"Wall", "Wall", "Window"}), "setup: the model holds 10 edges, 2 faces and three instances");
  // Not nested: only what lies directly in the model: 10 edges, 2 faces, 3 components.
  d8test::Check(m.Count(false) == EntityCounts{10, 2, 3}, "without nested components: 10 edges, 2 faces, 3 components");
  // Nested. One Wall: its own 20 e, 5 f; Frame = 8 e + 2 x 4 e = 16 e, 3 f + 2 x 1 f = 5 f; Window 12 e, 6 f. Edges 20 + 16 + 12 = 48, faces 5 + 5 + 6 = 16.
  // Instances in one Wall: the Wall, the Frame, 2 Sashes, the Window = 5. Two Walls: 96 e, 32 f, 10 instances. The Window in the model: 12 e, 6 f, 1.
  // Model total: edges 10 + 96 + 12 = 118; faces 2 + 32 + 6 = 40; components 10 + 1 = 11.
  d8test::Check(m.Count(true) == EntityCounts{118, 40, 11}, "with nested components: 118 edges, 40 faces, 11 components");
  // One instance of Frame only: edges 16 (+0), faces 5, components 3.
  ModelStatistics one;
  one.DefineComponent("Sash", 4, 1, {});
  one.DefineComponent("Frame", 8, 3, {"Sash", "Sash"});
  one.SetModel(0, 0, {"Frame"});
  d8test::Check(one.Count(false) == EntityCounts{0, 0, 1} && one.Count(true) == EntityCounts{16, 5, 3}, "one Frame holding two Sashes: not nested 0 edges, 0 faces, 1 component; nested 16 edges, 5 faces, 3 components");
  // Components with no faces or no edges at all are components too: Wire = 5 edges, Void = nothing, Panel = 2 faces: nested 5 edges, 2 faces, 3 components.
  ModelStatistics zero;
  d8test::Check(zero.DefineComponent("Wire", 5, 0, {}) && zero.DefineComponent("Void", 0, 0, {}) && zero.DefineComponent("Panel", 0, 2, {}) && zero.SetModel(0, 0, {"Wire", "Void", "Panel"}) && zero.Count(true) == EntityCounts{5, 2, 3} && zero.Count(false) == EntityCounts{0, 0, 3}, "components with 0 faces, 0 edges and 0 faces, or 0 edges are accepted: nested 5 edges, 2 faces, 3 components; not nested 0, 0, 3");
  // Empty model.
  ModelStatistics empty;
  d8test::Check(empty.Count(false) == EntityCounts{0, 0, 0} && empty.Count(true) == EntityCounts{0, 0, 0}, "an empty model has no entities either way");
  // Entities only, no components: both counts are equal.
  ModelStatistics flat;
  flat.SetModel(7, 3, {});
  d8test::Check(flat.Count(false) == EntityCounts{7, 3, 0} && flat.Count(true) == EntityCounts{7, 3, 0}, "a model without components counts the same either way");
  // Refusals leave everything as it was.
  d8test::Check(!m.DefineComponent("Wall", 1, 1, {}) && !m.DefineComponent("", 1, 1, {}) && !m.DefineComponent("Bad", -1, 0, {}) && !m.DefineComponent("Bad", 0, -1, {}) && !m.DefineComponent("Bad", 0, 0, {"Unknown"}) && !m.DefineComponent("Self", 0, 0, {"Self"}) && !m.SetModel(-1, 0, {}) && !m.SetModel(0, -1, {}) && !m.SetModel(0, 0, {"Nope"}) && m.Count(true) == EntityCounts{118, 40, 11} && m.Count(false) == EntityCounts{10, 2, 3}, "a repeated or empty name, a negative count, an unknown or self-referring nested name are refused; the counts are unchanged");
}

// D8-REVIT-CENSUS-1122: rules that delete old journal files.
D8_EXTRA_TEST(Sq14UxJournalCleanupRules) {
  const long long D = 86400;
  const long long now = 100 * D;
  auto file = [&](const char* name, double age_days) { return JournalFile{name, now - static_cast<long long>(age_days * D)}; };
  const std::vector<JournalFile> files = {file("a", 50), file("b", 40), file("c", 35), file("d", 5)};
  // Age rule alone (keep none): older than 30 days.
  auto del = [&](const std::vector<JournalFile>& f, CleanupRules r) { const auto v = JournalsToDelete(f, now, r); return v ? *v : Strings({"<nullopt>"}); };
  d8test::Check(del(files, {30, 0, 0}) == Strings({"a", "b", "c"}), "30 days, keep none: a (50), b (40), c (35) are deleted, d (5) is kept");
  // keep_newest protects the newest ones even when old.
  d8test::Check(del(files, {30, 2, 0}) == Strings({"a", "b"}) && del(files, {30, 3, 0}) == Strings({"a"}) && del(files, {30, 4, 0}).empty() && del(files, {30, 1, 0}) == Strings({"a", "b", "c"}), "keep 2 newest (d and c): a, b go; keep 3: only a; keep 4 or more: nothing; keep 1 (d only): a, b, c");
  // Boundary: exactly 30 days is not older.
  const std::vector<JournalFile> edge = {JournalFile{"exact", now - 30 * D}, JournalFile{"over", now - 30 * D - 1}, JournalFile{"under", now - 30 * D + 1}};
  d8test::Check(del(edge, {30, 0, 0}) == Strings({"over"}), "exactly 30 days old is kept, one second more is deleted, one second less is kept");
  d8test::Check(del({JournalFile{"same", now}, JournalFile{"older", now - 1}}, {0, 0, 0}) == Strings({"older"}), "with 0 days a journal written this second is kept, one second older goes");
  // Cap on the count, whatever the age and keep setting.
  const std::vector<JournalFile> five = {file("a", 50), file("b", 40), file("c", 35), file("d", 5), file("e", 1)};
  d8test::Check(del(five, {1000, 0, 2}) == Strings({"a", "b", "c"}) && del(five, {1000, 0, 5}).empty() && del(five, {1000, 0, 4}) == Strings({"a"}) && del(five, {1000, 0, 0}).empty(), "a cap of 2 keeps the two newest (e, d); a cap of 5 or 0 (no cap) deletes none by count; a cap of 4 deletes a");
  d8test::Check(del(five, {1000, 0, 1}) == Strings({"a", "b", "c", "d"}), "a cap of 1 keeps only the newest journal (e): a, b, c, d go");
  d8test::Check(del(five, {30, 4, 2}) == Strings({"a", "b", "c"}) && del(five, {36, 0, 4}) == Strings({"a", "b"}), "the cap overrides the keep setting (keep 4, cap 2: a goes by age, b and c by the cap); the age rule still applies below the cap (36 days, cap 4: a by both, b (40 days) by age, c (35) stays)");
  // Input order and ties: the order of the answer is the order of the input.
  const std::vector<JournalFile> shuffled = {file("d", 5), file("a", 50), file("c", 35), file("b", 40)};
  d8test::Check(del(shuffled, {30, 0, 0}) == Strings({"a", "c", "b"}), "the answer follows the order of the input list");
  d8test::Check(del({JournalFile{"x", 0}, JournalFile{"y", 0}}, {30, 1, 0}) == Strings({"x"}) && del({JournalFile{"y", 0}, JournalFile{"x", 0}}, {30, 1, 0}) == Strings({"y"}), "with equal times the one later in the input counts as newer and is the one kept");
  // Future-dated and empty.
  d8test::Check(del({JournalFile{"future", now + 10 * D}}, {0, 0, 0}).empty() && del({}, {30, 3, 5}).empty(), "a journal dated in the future is not old; no files, nothing to delete");
  // Invalid rules.
  d8test::Check(!JournalsToDelete(files, now, {-1, 0, 0}) && !JournalsToDelete(files, now, {30, -1, 0}) && !JournalsToDelete(files, now, {30, 0, -1}) && JournalsToDelete(files, now, {0, 0, 0}).has_value(), "a negative age, keep count or cap is refused; zeros are valid");
}

// D8-ARCHICAD-CENSUS-0608: the perpendicular guide line from the cursor to an edge.
D8_EXTRA_TEST(Sq14UxPerpendicularGuide) {
  // Edge (0,0)-(10,0), cursor (3,4): foot (3,0), t = 0.3, direction (0,1), distance 4, on the edge.
  auto g = PerpendicularGuide(0, 0, 10, 0, 3, 4);
  d8test::Check(g && Near(g->foot_x, 3) && Near(g->foot_y, 0) && Near(g->t, 0.3) && Near(g->dir_x, 0) && Near(g->dir_y, 1) && Near(g->distance, 4) && g->on_edge, "cursor (3,4) over the edge (0,0)-(10,0): foot (3,0), t 0.3, direction (0,1), distance 4, on the edge");
  g = PerpendicularGuide(0, 0, 10, 0, 3, -4);
  d8test::Check(g && Near(g->foot_x, 3) && Near(g->dir_x, 0) && Near(g->dir_y, -1) && Near(g->distance, 4), "below the edge the direction points down: (0,-1)");
  // Beyond the end: foot on the line but not on the edge.
  g = PerpendicularGuide(0, 0, 10, 0, 15, 2);
  d8test::Check(g && Near(g->foot_x, 15) && Near(g->foot_y, 0) && Near(g->t, 1.5) && !g->on_edge && Near(g->dir_y, 1) && Near(g->distance, 2), "cursor (15,2): foot (15,0) at t 1.5 is not on the edge, direction (0,1)");
  g = PerpendicularGuide(0, 0, 10, 0, -2, -3);
  d8test::Check(g && Near(g->t, -0.2) && !g->on_edge && Near(g->foot_x, -2) && Near(g->dir_y, -1) && Near(g->distance, 3), "cursor (-2,-3): t -0.2, not on the edge, direction (0,-1)");
  // The ends belong to the edge.
  d8test::Check(PerpendicularGuide(0, 0, 10, 0, 0, 5)->on_edge && PerpendicularGuide(0, 0, 10, 0, 10, 5)->on_edge && !PerpendicularGuide(0, 0, 10, 0, 10.001, 5)->on_edge && !PerpendicularGuide(0, 0, 10, 0, -0.001, 5)->on_edge, "t = 0 and t = 1 are on the edge; 10.001 and -0.001 are not");
  // A slanted edge: (0,0)-(4,4), cursor (0,4): foot (2,2), t 0.5, direction (-1,1)/sqrt2, distance sqrt8.
  const double r2 = std::sqrt(2.0);
  g = PerpendicularGuide(0, 0, 4, 4, 0, 4);
  d8test::Check(g && Near(g->foot_x, 2) && Near(g->foot_y, 2) && Near(g->t, 0.5) && Near(g->dir_x, -1 / r2) && Near(g->dir_y, 1 / r2) && Near(g->distance, 2 * r2), "slanted edge (0,0)-(4,4), cursor (0,4): foot (2,2), direction (-0.7071, 0.7071), distance 2.828");
  // The direction points to the cursor whichever way the edge runs.
  g = PerpendicularGuide(4, 4, 0, 0, 0, 4);
  d8test::Check(g && Near(g->foot_x, 2) && Near(g->t, 0.5) && Near(g->dir_x, -1 / r2) && Near(g->dir_y, 1 / r2), "the same edge written the other way round (4,4)-(0,0): same foot, same direction toward the cursor, t still 0.5");
  g = PerpendicularGuide(0, 0, 4, 4, 4, 0);
  d8test::Check(g && Near(g->dir_x, 1 / r2) && Near(g->dir_y, -1 / r2), "cursor (4,0) on the other side: direction (0.7071, -0.7071)");
  // The direction is a unit vector at right angles to the edge: random-looking edges and cursors.
  bool unit = true;
  for (int i = 1; i <= 25; ++i) {
    const double ax = i * 1.3, ay = -i * 0.7, bx = ax + 3 + i, by = ay + 2 - 0.4 * i, cx = 5 - i, cy = 2 * i - 9;
    const auto h = PerpendicularGuide(ax, ay, bx, by, cx, cy);
    if (!h) { unit = false; continue; }
    const double ex = bx - ax, ey = by - ay;
    if (!Near(std::hypot(h->dir_x, h->dir_y), 1.0, 1e-12) || std::fabs(h->dir_x * ex + h->dir_y * ey) > 1e-9 || !Near(std::hypot(cx - h->foot_x, cy - h->foot_y), h->distance, 1e-9)) unit = false;
    // The cursor lies on the guide: cursor = foot + distance x direction.
    if (!Near(h->foot_x + h->distance * h->dir_x, cx, 1e-9) || !Near(h->foot_y + h->distance * h->dir_y, cy, 1e-9)) unit = false;
  }
  d8test::Check(unit, "for 25 edges and cursors the direction is a unit vector at right angles to the edge and cursor = foot + distance x direction");
  // On the line: distance 0 and the edge direction turned a quarter turn anticlockwise.
  g = PerpendicularGuide(0, 0, 10, 0, 4, 0);
  d8test::Check(g && Near(g->distance, 0) && Near(g->dir_x, 0) && Near(g->dir_y, 1), "a cursor on the line: distance 0, direction (0,1) (the edge direction turned a quarter turn anticlockwise)");
  g = PerpendicularGuide(0, 0, 0, 10, 0, 4);
  d8test::Check(g && Near(g->dir_x, -1) && Near(g->dir_y, 0), "an upward edge with the cursor on it: the quarter turn gives (-1,0)");
  // Short edges work too: (0,0)-(0.5,0) with the cursor at (0.25,1): foot (0.25,0), t 0.5, direction (0,1), distance 1; (1,1)-(1,1.000001) is a valid, tiny edge.
  g = PerpendicularGuide(0, 0, 0.5, 0, 0.25, 1);
  d8test::Check(g && Near(g->foot_x, 0.25) && Near(g->t, 0.5) && Near(g->dir_y, 1) && Near(g->distance, 1) && g->on_edge, "a half-unit edge gives a guide: foot (0.25,0), t 0.5, direction (0,1), distance 1");
  g = PerpendicularGuide(1, 1, 1, 1.000001, 2, 1.0000005);
  d8test::Check(g && Near(g->t, 0.5, 1e-6) && Near(g->dir_x, 1, 1e-9) && Near(g->dir_y, 0, 1e-9) && Near(g->distance, 1, 1e-9), "an edge of length 1e-6 is still an edge: cursor to its right, direction (1,0), distance 1");
  // Refusals.
  d8test::Check(!PerpendicularGuide(1, 1, 1, 1, 3, 3) && !PerpendicularGuide(0, 0, std::nan(""), 0, 1, 1) && !PerpendicularGuide(0, 0, 1, 0, INFINITY, 1), "an edge of zero length and non-finite numbers give no guide");
}

// D8-BLENDER-VIEW3D-0065: zoom to a border dragged on the screen.
D8_EXTRA_TEST(Sq14UxZoomToBorder) {
  const PlanView v{0, 0, 8, 6};   // 800 x 600 px, 0.02 world units per pixel
  // Border (200,150)-(400,300): 200 x 150 px: f = min(800/200, 600/150) = 4; middle (300,225): x = (300 - 400) x 0.02 = -2, y = -(225 - 300) x 0.02 = 1.5.
  auto z = ZoomToBorder(v, 800, 600, {200, 150, 400, 300});
  d8test::Check(z && Near(z->centre_x, -2) && Near(z->centre_y, 1.5) && Near(z->half_width, 2) && Near(z->half_height, 1.5), "border 200 x 150 px: zoom 4, new centre (-2, 1.5), half sizes 2 and 1.5");
  z = ZoomToBorder(v, 800, 600, {400, 300, 200, 150});
  d8test::Check(z && Near(z->centre_x, -2) && Near(z->centre_y, 1.5) && Near(z->half_width, 2) && Near(z->half_height, 1.5), "the corners given in the opposite order give the same view");
  // Border wider than the window ratio: (0,0)-(800,300): f = min(1, 2) = 1: no zoom, centre moves up to y = -(150 - 300) x 0.02 = 3.
  z = ZoomToBorder(v, 800, 600, {0, 0, 800, 300});
  d8test::Check(z && Near(z->centre_x, 0) && Near(z->centre_y, 3) && Near(z->half_width, 8) && Near(z->half_height, 6), "a border 800 x 300 px limits the zoom by its width: zoom 1, centre (0, 3), the same half sizes");
  // (100,100)-(300,200): 200 x 100: f = min(4, 6) = 4; middle (200,150): x = -4, y = 3.
  z = ZoomToBorder(v, 800, 600, {100, 100, 300, 200});
  d8test::Check(z && Near(z->centre_x, -4) && Near(z->centre_y, 3) && Near(z->half_width, 2) && Near(z->half_height, 1.5), "border 200 x 100 px: the width limits the zoom to 4; centre (-4, 3)");
  // A view that is not at the origin: centre (10,20), half 4 x 3, window 400 x 300 (0.02 per pixel), border (0,0)-(100,75): f = 4; middle (50, 37.5): x = 10 + (50 - 200) x 0.02 = 7; y = 20 - (37.5 - 150) x 0.02 = 22.25.
  z = ZoomToBorder(PlanView{10, 20, 4, 3}, 400, 300, {0, 0, 100, 75});
  d8test::Check(z && Near(z->centre_x, 7) && Near(z->centre_y, 22.25) && Near(z->half_width, 1) && Near(z->half_height, 0.75), "view centre (10,20) half 4 x 3 in 400 x 300 px: border (0,0)-(100,75) gives centre (7, 22.25), half sizes 1 and 0.75");
  // A tall border is limited by its height: (0,0)-(100,600): f = min(800/100, 600/600) = 1; middle (50,300): x = (50 - 400) x 0.02 = -7, y = 0.
  z = ZoomToBorder(v, 800, 600, {0, 0, 100, 600});
  d8test::Check(z && Near(z->centre_x, -7) && Near(z->centre_y, 0) && Near(z->half_width, 8) && Near(z->half_height, 6), "a border 100 x 600 px is limited by its height: zoom 1, centre (-7, 0)");
  // Small views and borders under one pixel: view half 0.5 x 0.25 in 100 x 50 px (0.01 per pixel), border (0,0)-(10,5): f = 10, middle (5,2.5): x = -0.45, y = 0.225, half 0.05 x 0.025.
  z = ZoomToBorder(PlanView{0, 0, 0.5, 0.25}, 100, 50, {0, 0, 10, 5});
  d8test::Check(z && Near(z->centre_x, -0.45) && Near(z->centre_y, 0.225) && Near(z->half_width, 0.05) && Near(z->half_height, 0.025), "a view with half sizes 0.5 and 0.25 (below 1) zooms by 10: centre (-0.45, 0.225), half 0.05 x 0.025");
  // A border of half a pixel: (0,0)-(0.5,0.25) in 800 x 600: f = min(1600, 2400) = 1600; middle (0.25, 0.125): x = -7.995, y = 5.9975; half 8/1600 = 0.005 and 6/1600 = 0.00375.
  z = ZoomToBorder(v, 800, 600, {0, 0, 0.5, 0.25});
  d8test::Check(z && Near(z->centre_x, -7.995) && Near(z->centre_y, 5.9975) && Near(z->half_width, 0.005) && Near(z->half_height, 0.00375), "a border smaller than a pixel still zooms: factor 1600, centre (-7.995, 5.9975)");
  // Zooming out: a border larger than the window (1600 x 1200 px around the window): f = 0.5, half sizes double.
  z = ZoomToBorder(v, 800, 600, {-400, -300, 1200, 900});
  d8test::Check(z && Near(z->centre_x, 0) && Near(z->centre_y, 0) && Near(z->half_width, 16) && Near(z->half_height, 12), "a border twice the window around it zooms out: half sizes 16 and 12");
  // The world point under the middle of the border ends up at the window centre; the pixel size changes by f.
  z = ZoomToBorder(PlanView{3, -2, 5, 2.5}, 1000, 500, {620, 80, 720, 130});
  // The border middle is pixel (670,105); the window middle is (500,250); one pixel is 0.01 world units: x = 3 + 170 x 0.01 = 4.7, y = -2 + 145 x 0.01 = -0.55.
  const double wx = 4.7, wy = -0.55;
  d8test::Check(z && Near(z->centre_x, wx) && Near(z->centre_y, wy) && Near(z->half_width, 5.0 / 10) && Near(z->half_height, 2.5 / 10), "a 100 x 50 px border in a 1000 x 500 window: zoom 10; the new centre is the world point under the middle of the border");
  // Refusals.
  d8test::Check(!ZoomToBorder(v, 800, 600, {100, 100, 100, 200}) && !ZoomToBorder(v, 800, 600, {100, 100, 200, 100}) && !ZoomToBorder(v, 0, 600, {0, 0, 10, 10}) && !ZoomToBorder(v, 800, -1, {0, 0, 10, 10}) && !ZoomToBorder(PlanView{0, 0, 0, 6}, 800, 600, {0, 0, 10, 10}) && !ZoomToBorder(PlanView{0, 0, 8, -1}, 800, 600, {0, 0, 10, 10}) && !ZoomToBorder(v, 800, 600, {0, 0, std::nan(""), 10}) && !ZoomToBorder(PlanView{INFINITY, 0, 8, 6}, 800, 600, {0, 0, 10, 10}), "a border of zero width or height, a window of zero or negative size, a view half size not above 0 and non-finite numbers give no view");
}

}  // namespace
