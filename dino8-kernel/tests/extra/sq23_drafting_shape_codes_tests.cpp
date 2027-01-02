// SQ23 drafting: the special codes 0 to 14 of a shape definition (cad2d_sq23_shape.h, InterpretShape).
// Row D8-AUTOCAD-TEXT-0049 ("the special shape specification codes 0 through 14 ... including the position stack overflow and underflow messages"; the
// fractional arc code 11 is not part of this row, it is the open split row D8-AUTOCAD-SPLITB-1401).
// Oracle: the public layout of shape bytes. A byte of 15 or more is a vector: high nibble the length, low nibble one of sixteen directions whose unit steps are
// (1,0) (1,.5) (1,1) (.5,1) (0,1) (-.5,1) (-1,1) (-1,.5) (-1,0) (-1,-.5) (-1,-1) (-.5,-1) (0,-1) (.5,-1) (1,-1) (1,-.5); the codes 0 end, 1 pen down, 2 pen up, 3 divide the
// lengths, 4 multiply the lengths, 5 push, 6 pop (four deep), 7 sub-shape, 8 one (dx,dy), 9 (dx,dy) pairs until (0,0), 10 octant arc (radius, +-0SC), 12 bulge arc (dx,dy,bulge),
// 13 bulge arcs until (0,0), 14 skip the next command unless the text is vertical. All the expected positions below are worked out by hand from these rules (the
// comments give the arithmetic); arcs are checked by centre and angle from the circle through the start with the stated start octant, and the bulge arcs by the sagitta
// (bulge ratio * chord / 2) and by the half circle for the bulge of 127.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq23_shape.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::cad2d;
using namespace dino8::kernel::cad2d::sq23;

bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
bool At(P2 p, double x, double y, double t = 1e-9) { return Near(p.x, x, t) && Near(p.y, y, t); }

ShpRun Go(const ShpBytes& bytes, bool vertical = false, ShpLib* keep = nullptr) {
  ShpLib lib;
  lib[7].bytes = bytes;
  ShpState st = ShpStart(vertical);
  const ShpRun r = InterpretShape(lib, 7, st);
  if (keep) *keep = lib;
  return r;
}
// Runs shape `number` of a library with several shapes.
ShpRun GoLib(ShpLib& lib, int number, ShpState& st) { return InterpretShape(lib, number, st); }

// Vectors, pen, scale, end, the two displacement codes.
D8_EXTRA_TEST(Sq23ShpCodesMovesPenScaleEnd) {
  // clause: D8-AUTOCAD-TEXT-0049 1
  // The sixteen directions, length 3 each: the worked table of unit steps times 3.
  const double ex[16] = {1, 1, 1, 0.5, 0, -0.5, -1, -1, -1, -1, -1, -0.5, 0, 0.5, 1, 1};
  const double ey[16] = {0, 0.5, 1, 1, 1, 1, 1, 0.5, 0, -0.5, -1, -1, -1, -1, -1, -0.5};
  bool all = true;
  for (int d = 0; d < 16; ++d) {
    const ShpRun r = Go({static_cast<uint8_t>(0x30 | d), 0});
    all = all && r.ok && r.pieces.size() == 1 && At(r.pos, 3 * ex[d], 3 * ey[d]) && At(r.pieces[0].a, 0, 0) && At(r.pieces[0].b, 3 * ex[d], 3 * ey[d]) && !r.pieces[0].arc;
  }
  d8test::Check(all, "the sixteen direction nibbles step by 3 times (1,0) (1,.5) (1,1) (.5,1) (0,1) (-.5,1) (-1,1) (-1,.5) (-1,0) (-1,-.5) (-1,-1) (-.5,-1) (0,-1) (.5,-1) (1,-1) (1,-.5)");
  // The length nibble: 15 along a diagonal is (15,15); length 1 east is (1,0); byte 0x0F is a vector of length 0 and moves nothing.
  ShpRun r = Go({0xF2, 0});
  d8test::Check(r.ok && At(r.pos, 15, 15), "length 15, direction 2 gives (15,15)");
  r = Go({0x10, 0x0F, 0});
  d8test::Check(r.ok && At(r.pos, 1, 0) && r.pieces.size() == 1, "byte 15 is a zero vector: it draws and moves nothing");
  // Pen up and down: 2, east 3 (not drawn), 1, north 3 (drawn from (3,0) to (3,3)).
  r = Go({2, 0x30, 1, 0x34, 0});
  d8test::Check(r.ok && At(r.pos, 3, 3) && r.pieces.size() == 1 && At(r.pieces[0].a, 3, 0) && At(r.pieces[0].b, 3, 3) && r.pen_down, "pen up moves without drawing, pen down draws");
  r = Go({2, 0x30, 0});
  d8test::Check(r.ok && r.pieces.empty() && !r.pen_down && At(r.pos, 3, 0), "with the pen up nothing is drawn and the pen stays up at the end");
  r = Go({0x30, 0});
  d8test::Check(r.pen_down && r.pieces.size() == 1, "a shape starts with the pen down");
  // End: the bytes after code 0 are not run.
  r = Go({0x10, 0, 0x10});
  d8test::Check(r.ok && At(r.pos, 1, 0) && r.pieces.size() == 1, "code 0 ends the shape");
  // Scale: multiply by 3 then east 2 = 6; divide by 2 then east 4 = 2; multiply by 2 then divide by 4 leaves 0.5 so east 4 = 2.
  r = Go({4, 3, 0x20, 0});
  d8test::Check(r.ok && At(r.pos, 6, 0) && Near(r.scale, 3), "multiply by 3: a vector of 2 is 6");
  r = Go({3, 2, 0x40, 0});
  d8test::Check(r.ok && At(r.pos, 2, 0) && Near(r.scale, 0.5), "divide by 2: a vector of 4 is 2");
  r = Go({4, 2, 3, 4, 0x40, 0});
  d8test::Check(r.ok && At(r.pos, 2, 0) && Near(r.scale, 0.5), "multiply by 2 then divide by 4 leaves a scale of 0.5");
  r = Go({3, 0, 0x10, 0});
  d8test::Check(!r.ok && !r.error.empty(), "dividing by 0 is an error");
  r = Go({4, 0, 0x10, 0});
  d8test::Check(!r.ok, "multiplying by 0 is an error");
  r = Go({4, 2, 8, 5, 253, 0});
  d8test::Check(r.ok && At(r.pos, 10, -6), "the scale applies to a displacement: 2 * (5,-3) = (10,-6)");
  r = Go({4, 2, 9, 1, 2, 3, 0, 0, 0, 0});
  d8test::Check(r.ok && At(r.pos, 8, 4), "the scale applies to every pair of a displacement list: 2 * ((1,2) + (3,0))");
  // The scale left by one shape carries on into the next one run in the same state; a new state starts at 1.
  ShpLib lib;
  lib[1].bytes = {4, 2, 0};
  lib[2].bytes = {0x10, 0};
  ShpState st = ShpStart();
  GoLib(lib, 1, st);
  r = GoLib(lib, 2, st);
  d8test::Check(r.ok && At(r.pos, 2, 0), "the scale of an earlier shape stays: east 1 is 2");
  ShpState fresh = ShpStart();
  r = GoLib(lib, 2, fresh);
  d8test::Check(r.ok && At(r.pos, 1, 0), "a fresh state has scale 1");
  // Code 8: (-10,3) is 10 left and 3 up; 246 is the byte of -10.
  r = Go({8, 246, 3, 0});
  d8test::Check(r.ok && At(r.pos, -10, 3) && r.pieces.size() == 1, "code 8 with (-10,3) moves 10 left and 3 up");
  r = Go({8, 127, 128, 0});
  d8test::Check(r.ok && At(r.pos, 127, -128), "the bytes 127 and 128 are +127 and -128");
  r = Go({2, 8, 4, 4, 0});
  d8test::Check(r.ok && r.pieces.empty() && At(r.pos, 4, 4), "code 8 with the pen up moves without drawing");
  r = Go({8, 4});
  d8test::Check(!r.ok, "code 8 without its two bytes is an error");
  // Code 9: (5,0) (0,5) (-3,-4) then (0,0) closes the list; a vector after the list still runs.
  r = Go({9, 5, 0, 0, 5, 253, 252, 0, 0, 0x10, 0});
  d8test::Check(r.ok && At(r.pos, 3, 1) && r.pieces.size() == 4 && At(r.pieces[0].b, 5, 0) && At(r.pieces[1].b, 5, 5) && At(r.pieces[2].b, 2, 1) && At(r.pieces[3].b, 3, 1),
                "code 9: (5,0) (0,5) (-3,-4) ends the list at (2,1), the east 1 after it at (3,1)");
  r = Go({9, 1, 1});
  d8test::Check(!r.ok, "a displacement list that is not closed by (0,0) is an error");
  r = Go({9, 0, 0, 0});
  d8test::Check(r.ok && r.pieces.empty() && At(r.pos, 0, 0), "an empty list is allowed");
}

// Push and pop (four deep), the two messages, sub-shapes, the vertical flag.
D8_EXTRA_TEST(Sq23ShpCodesStackSubshapeFlag) {
  // Push, east 3, push, north 3, pop, pop: back to (3,0) and then to (0,0).
  ShpRun r = Go({5, 0x30, 5, 0x34, 6, 6, 0});
  d8test::Check(r.ok && At(r.pos, 0, 0) && r.pieces.size() == 2, "push and pop return to the pushed positions, last in first out");
  r = Go({5, 0x30, 5, 0x34, 6, 0});
  d8test::Check(r.ok && At(r.pos, 3, 0), "one pop of two returns to the second pushed position (3,0)");
  // Four pushes at (0,0) (1,0) (2,0) (3,0) and four pops come back through them; the last pop ends at (0,0).
  r = Go({5, 0x10, 5, 0x10, 5, 0x10, 5, 0x10, 6, 0});
  d8test::Check(r.ok && At(r.pos, 3, 0), "four deep: the first pop returns to the fourth push (3,0)");
  r = Go({5, 0x10, 5, 0x10, 5, 0x10, 5, 0x10, 6, 6, 6, 6, 0});
  d8test::Check(r.ok && At(r.pos, 0, 0), "four deep: four pops end at the first push (0,0)");
  // A fifth push without a pop is the overflow, naming the shape (7 here).
  r = Go({5, 0x10, 5, 0x10, 5, 0x10, 5, 0x10, 5, 0});
  d8test::Check(!r.ok && r.error == "Position stack overflow in shape 7", "the fifth push is 'Position stack overflow in shape 7'");
  // A pop with an empty stack is the underflow; so is the second pop after one push.
  r = Go({6, 0});
  d8test::Check(!r.ok && r.error == "Position stack underflow in shape 7", "a pop with nothing pushed is 'Position stack underflow in shape 7'");
  r = Go({5, 6, 6, 0});
  d8test::Check(!r.ok && r.error == "Position stack underflow in shape 7", "one push and two pops underflow");
  r = Go({5, 6, 5, 6, 5, 6, 5, 6, 5, 6, 0});
  d8test::Check(r.ok, "pushes that are popped again never overflow, however many");
  // The stack is shared with sub-shapes, and the message names the shape that fails.
  ShpLib lib;
  lib[30].bytes = {7, 31, 0};
  lib[31].bytes = {6, 0};
  ShpState st = ShpStart();
  r = GoLib(lib, 30, st);
  d8test::Check(!r.ok && r.error == "Position stack underflow in shape 31", "the underflow is reported in the sub-shape 31");
  // A sub-shape that fails stops the caller: shape 50 draws nothing after the failing call of shape 51 (east 1 would be drawn otherwise).
  lib[50].bytes = {7, 51, 0x10, 0};
  lib[51].bytes = {6, 0};
  st = ShpStart();
  r = GoLib(lib, 50, st);
  d8test::Check(!r.ok && r.error == "Position stack underflow in shape 51" && r.pieces.empty() && At(r.pos, 0, 0), "after a failing sub-shape the caller does not go on: nothing drawn, the pen has not moved");
  lib[40].bytes = {5, 0x30, 7, 41, 0};
  lib[41].bytes = {6, 0x10, 0};
  st = ShpStart();
  r = GoLib(lib, 40, st);
  d8test::Check(r.ok && At(r.pos, 1, 0), "a sub-shape pops the position its caller pushed: back to (0,0) and east 1");
  lib[42].bytes = {5, 5, 5, 5, 7, 43, 0};
  lib[43].bytes = {5, 0};
  st = ShpStart();
  r = GoLib(lib, 42, st);
  d8test::Check(!r.ok && r.error == "Position stack overflow in shape 43", "the fifth push, made in a sub-shape, overflows in shape 43");
  // Sub-shape: east 1, call 21 (north 1, end, the rest is not run), east 1 again: (2,1) and three pieces.
  lib[20].bytes = {0x10, 7, 21, 0x10, 0};
  lib[21].bytes = {0x14, 0, 0x14};
  st = ShpStart();
  r = GoLib(lib, 20, st);
  d8test::Check(r.ok && At(r.pos, 2, 1) && r.pieces.size() == 3 && At(r.pieces[1].a, 1, 0) && At(r.pieces[1].b, 1, 1), "code 7 draws the sub-shape, its end returns to the caller");
  lib[22].bytes = {7, 99, 0};
  st = ShpStart();
  r = GoLib(lib, 22, st);
  d8test::Check(!r.ok, "a sub-shape that is not defined is an error");
  lib[23].bytes = {7, 23, 0};
  st = ShpStart();
  r = GoLib(lib, 23, st);
  d8test::Check(!r.ok, "a shape that calls itself is stopped, not run for ever");
  st = ShpStart();
  st.pos = {3, 4};
  r = GoLib(lib, 5, st);
  d8test::Check(!r.ok && !r.error.empty() && At(r.pos, 3, 4) && r.pieces.empty(), "a shape that is not defined is an error and the pen stays where it was, (3,4)");
  // The start state is for horizontal text: the flag skips the next command.
  lib[60].bytes = {14, 0x10, 0x20, 0};
  st = ShpStart();
  r = GoLib(lib, 60, st);
  d8test::Check(r.ok && At(r.pos, 2, 0) && !st.vertical, "a fresh state is for horizontal text: the vector after 14 is skipped");
  ShpState sv = ShpStart(true);
  r = GoLib(lib, 60, sv);
  d8test::Check(r.ok && At(r.pos, 3, 0) && sv.vertical, "a state made for vertical text runs it");
  // The pen and the scale of the caller carry into the sub-shape: pen up in the caller, sub-shape east 2 with scale 3 = 6, nothing drawn.
  lib[24].bytes = {2, 4, 3, 7, 25, 0};
  lib[25].bytes = {0x20, 0};
  st = ShpStart();
  r = GoLib(lib, 24, st);
  d8test::Check(r.ok && At(r.pos, 6, 0) && r.pieces.empty(), "the sub-shape runs with the caller's pen and scale");
  // The flag, code 14: horizontal text skips the next command with its bytes, vertical text runs it.
  r = Go({14, 0x10, 0x20, 0}, false);
  d8test::Check(r.ok && At(r.pos, 2, 0), "horizontal: the vector after 14 is skipped, the one after it runs");
  r = Go({14, 0x10, 0x20, 0}, true);
  d8test::Check(r.ok && At(r.pos, 3, 0), "vertical: the vector after 14 runs");
  r = Go({14, 8, 5, 5, 0x10, 0}, false);
  d8test::Check(r.ok && At(r.pos, 1, 0), "horizontal: a displacement after 14 is skipped with both its bytes");
  r = Go({14, 8, 5, 5, 0x10, 0}, true);
  d8test::Check(r.ok && At(r.pos, 6, 5), "vertical: the displacement after 14 runs");
  r = Go({14, 9, 1, 1, 2, 2, 0, 0, 0x10, 0}, false);
  d8test::Check(r.ok && At(r.pos, 1, 0), "horizontal: a whole displacement list after 14 is skipped");
  r = Go({14, 9, 1, 1, 2, 2, 0, 0, 0x10, 0}, true);
  d8test::Check(r.ok && At(r.pos, 4, 3), "vertical: the displacement list after 14 runs");
  r = Go({14, 4, 2, 0x10, 0}, false);
  d8test::Check(r.ok && At(r.pos, 1, 0) && Near(r.scale, 1), "horizontal: a scale code after 14 is skipped with its byte");
  r = Go({14, 4, 2, 0x10, 0}, true);
  d8test::Check(r.ok && At(r.pos, 2, 0) && Near(r.scale, 2), "vertical: the scale code after 14 runs");
  r = Go({14, 2, 0x10, 0}, false);
  d8test::Check(r.ok && r.pen_down && r.pieces.size() == 1, "horizontal: a pen-up code after 14 is skipped");
  r = Go({14, 5, 6, 0}, false);
  d8test::Check(!r.ok && r.error == "Position stack underflow in shape 7", "horizontal: a push after 14 is skipped, so the pop that follows has nothing to pop");
  r = Go({14, 5, 6, 0}, true);
  d8test::Check(r.ok, "vertical: the push after 14 runs, so the pop that follows is fine");
}

// Arcs: octant arc (10), bulge arcs (12, 13), and the code that is not interpreted (11).
D8_EXTRA_TEST(Sq23ShpCodesArcs) {
  const double s2 = std::sqrt(0.5);
  // Octant arc, radius 5, start octant 0, two octants counter-clockwise: the circle centre is (-5,0), the arc runs from angle 0 to 90 and ends at (-5,5).
  ShpRun r = Go({10, 5, 0x02, 0});
  d8test::Check(r.ok && r.pieces.size() == 1 && r.pieces[0].arc && At(r.pieces[0].c, -5, 0) && Near(r.pieces[0].r, 5) && Near(r.pieces[0].a0, 0) && Near(r.pieces[0].a1, 90) && At(r.pos, -5, 5),
                "octant arc 5, start 0, 2 octants ccw: centre (-5,0), 0 to 90 degrees, ends at (-5,5)");
  d8test::Check(At(r.pieces[0].a, 0, 0) && At(r.pieces[0].b, -5, 5), "the arc piece runs from (0,0) to (-5,5)");
  // From elsewhere: pen up to (4,4), pen down, the same arc: centre (-1,4), from (4,4) to (-1,9).
  r = Go({2, 8, 4, 4, 1, 10, 5, 0x02, 0});
  d8test::Check(r.ok && r.pieces.size() == 1 && At(r.pieces[0].a, 4, 4) && At(r.pieces[0].b, -1, 9) && At(r.pieces[0].c, -1, 4) && At(r.pos, -1, 9), "an octant arc from (4,4): the piece runs from (4,4) to (-1,9) about (-1,4)");
  // The same for a bulge arc: pen up to (3,4), a half circle over (10,0): from (3,4) to (13,4) about (8,4).
  r = Go({2, 8, 3, 4, 1, 12, 10, 0, 127, 0});
  d8test::Check(r.ok && r.pieces.size() == 1 && At(r.pieces[0].a, 3, 4) && At(r.pieces[0].b, 13, 4) && At(r.pieces[0].c, 8, 4), "a bulge arc from (3,4): the piece runs from (3,4) to (13,4) about (8,4)");
  // Clockwise (minus): the byte -2 (254): from angle 0 down to -90, ends at (-5,-5).
  r = Go({10, 5, 0xFE, 0});
  d8test::Check(r.ok && r.pieces.size() == 1 && At(r.pieces[0].c, -5, 0) && Near(r.pieces[0].a0, 0) && Near(r.pieces[0].a1, -90) && At(r.pos, -5, -5) && At(r.pieces[0].a, 0, 0) && At(r.pieces[0].b, -5, -5), "a minus sign turns clockwise: from (0,0) to (-5,-5)");
  // Start octant 2 (90 degrees), one octant: centre (0,-5); ends at angle 135: (5 cos 135, -5 + 5 sin 135).
  r = Go({10, 5, 0x21, 0});
  d8test::Check(r.ok && At(r.pieces[0].c, 0, -5) && Near(r.pieces[0].a0, 90) && Near(r.pieces[0].a1, 135) && At(r.pos, -5 * s2, -5 + 5 * s2), "start octant 2, one octant: centre (0,-5), ends at 135 degrees");
  // Start octant 7 (315 degrees), one octant: centre (-5 cos 315, -5 sin 315) = (-3.5355, 3.5355); ends at angle 360: (-3.5355 + 5, 3.5355).
  r = Go({10, 5, 0x71, 0});
  d8test::Check(r.ok && At(r.pieces[0].c, -5 * s2, 5 * s2) && Near(r.pieces[0].a0, 315) && Near(r.pieces[0].a1, 360) && At(r.pos, 5 - 5 * s2, 5 * s2), "start octant 7, one octant: ends at (5 - 3.5355, 3.5355)");
  // Three octants clockwise from octant 1 (45 degrees): byte -(0x13) = 237: the centre is (-5 cos 45, -5 sin 45); the arc runs 45 down to -90.
  r = Go({10, 5, 0xED, 0});
  d8test::Check(r.ok && At(r.pieces[0].c, -5 * s2, -5 * s2) && Near(r.pieces[0].a0, 45) && Near(r.pieces[0].a1, -90) && At(r.pos, -5 * s2, -5 * s2 - 5), "three octants clockwise from octant 1: 45 to -90 degrees");
  // A count of 0 octants is a full circle: back at the start.
  r = Go({10, 5, 0x00, 0});
  d8test::Check(r.ok && Near(r.pieces[0].a1 - r.pieces[0].a0, 360) && At(r.pos, 0, 0), "0 octants is the full circle, back at the start");
  // The scale applies to the radius; the pen up draws nothing but still moves.
  r = Go({4, 2, 10, 5, 0x02, 0});
  d8test::Check(r.ok && Near(r.pieces[0].r, 10) && At(r.pos, -10, 10), "the scale doubles the radius: ends at (-10,10)");
  r = Go({2, 10, 5, 0x02, 0});
  d8test::Check(r.ok && r.pieces.empty() && At(r.pos, -5, 5), "an arc with the pen up moves and draws nothing");
  r = Go({10, 5});
  d8test::Check(!r.ok, "an octant arc without its second byte is an error");
  // Bulge 127 is a half circle: from (0,0) to (10,0) counter-clockwise it passes below: centre (5,0), radius 5, from 180 to 360 degrees; the point halfway is (5,-5).
  r = Go({12, 10, 0, 127, 0});
  d8test::Check(r.ok && r.pieces.size() == 1 && r.pieces[0].arc && At(r.pieces[0].c, 5, 0) && Near(r.pieces[0].r, 5) && Near(r.pieces[0].a1 - r.pieces[0].a0, 180) && At(r.pos, 10, 0) && At(r.pieces[0].a, 0, 0) && At(r.pieces[0].b, 10, 0),
                "bulge 127 is a half circle about (5,0), from (0,0) to (10,0)");
  {
    const double am = 0.5 * (r.pieces[0].a0 + r.pieces[0].a1) * 3.14159265358979323846 / 180.0;
    d8test::Check(At({r.pieces[0].c.x + 5 * std::cos(am), r.pieces[0].c.y + 5 * std::sin(am)}, 5, -5), "a positive bulge from west to east bulges to the south");
  }
  r = Go({12, 10, 0, 129, 0});
  {
    const double am = 0.5 * (r.pieces[0].a0 + r.pieces[0].a1) * 3.14159265358979323846 / 180.0;
    d8test::Check(r.ok && Near(r.pieces[0].a1 - r.pieces[0].a0, -180) && At({r.pieces[0].c.x + 5 * std::cos(am), r.pieces[0].c.y + 5 * std::sin(am)}, 5, 5), "bulge -127 (byte 129) bulges to the north: the point halfway is (5,5)");
  }
  // Bulge 64 over a chord of 10: the bulge ratio is 64/127, so the sagitta is 64/127 * 10 / 2 = 2.5197 (below the chord), and the arc ends at (10,0).
  r = Go({12, 10, 0, 64, 0});
  {
    const ShpPiece& p = r.pieces[0];
    const double am = 0.5 * (p.a0 + p.a1) * 3.14159265358979323846 / 180.0;
    const P2 mid{p.c.x + p.r * std::cos(am), p.c.y + p.r * std::sin(am)};
    d8test::Check(r.ok && Near(mid.y, -64.0 / 127.0 * 10.0 / 2.0, 1e-9) && Near(mid.x, 5, 1e-9) && At(r.pos, 10, 0), "bulge 64 over a chord of 10: the sagitta is 64/127 * 5 = 2.5197");
  }
  // A slanted chord (6,8) with bulge 127 (half circle): radius 5, centre at the middle (3,4).
  r = Go({12, 6, 8, 127, 0});
  d8test::Check(r.ok && At(r.pieces[0].c, 3, 4) && Near(r.pieces[0].r, 5) && At(r.pos, 6, 8), "a half circle over the chord (6,8): centre (3,4), radius 5");
  // Bulge 0 is a straight line; a chord of no length draws nothing.
  r = Go({12, 10, 0, 0, 0});
  d8test::Check(r.ok && r.pieces.size() == 1 && !r.pieces[0].arc && At(r.pos, 10, 0), "bulge 0 is a straight line");
  r = Go({12, 0, 0, 127, 0});
  d8test::Check(r.ok && r.pieces.empty(), "a chord of no length draws nothing");
  r = Go({12, 10, 0});
  d8test::Check(!r.ok, "a bulge arc without its bulge byte is an error");
  // Code 13: two half circles in a row, then (0,0): two arcs about (5,0) and (15,0), ending at (20,0); one of the arcs negative.
  r = Go({13, 10, 0, 127, 10, 0, 129, 0, 0, 0});
  d8test::Check(r.ok && r.pieces.size() == 2 && At(r.pieces[0].c, 5, 0) && At(r.pieces[1].c, 15, 0) && Near(r.pieces[0].a1 - r.pieces[0].a0, 180) && Near(r.pieces[1].a1 - r.pieces[1].a0, -180) && At(r.pos, 20, 0),
                "code 13: two half circles, the second one clockwise, end at (20,0)");
  // A half circle over a vertical chord (0,10): centre (0,5), from -90 to +90 degrees, the point halfway is (5,5); a pair with dx = 0 is no end of the list.
  r = Go({13, 0, 10, 127, 0, 0, 0});
  {
    const ShpPiece& p = r.pieces[0];
    const double am = 0.5 * (p.a0 + p.a1) * 3.14159265358979323846 / 180.0;
    d8test::Check(r.ok && r.pieces.size() == 1 && At(p.c, 0, 5) && Near(p.r, 5) && Near(p.a1 - p.a0, 180) && At({p.c.x + 5 * std::cos(am), p.c.y + 5 * std::sin(am)}, 5, 5) && At(r.pos, 0, 10),
                  "code 13: a half circle over the vertical chord (0,10), bulging east");
  }
  r = Go({13, 10, 0, 127, 0, 10, 127, 0, 0, 0});
  d8test::Check(r.ok && r.pieces.size() == 2 && At(r.pieces[0].c, 5, 0) && At(r.pieces[1].c, 10, 5) && At(r.pos, 10, 10), "code 13: a horizontal then a vertical half circle: the second about (10,5), ending at (10,10)");
  r = Go({13, 10, 0, 127});
  d8test::Check(!r.ok, "a list of bulge arcs that is not closed by (0,0) is an error");
  r = Go({13, 0, 0, 0x10, 0});
  d8test::Check(r.ok && At(r.pos, 1, 0), "an empty list of bulge arcs is allowed, and the bytes after it run");
  // The fractional arc is not interpreted.
  r = Go({11, 0, 0, 0, 5, 2, 0});
  d8test::Check(!r.ok, "code 11 is refused, not guessed");
}

}  // namespace
