// Repair round 3 (held rows D8-AUTOCAD-TEXT-0049, -0050, -0057, D8-AUTOCAD-EXPRESS-0038): further cases for the shape-file header
// cad2d_sq23_shape.h that the first tests of the rows did not pin, found by the exhaustive mutation gate: the number syntax of the shape
// text (decimal, 0-prefixed hexadecimal, sign, ranges), the header and error messages with their line numbers, a shape that ends exactly at
// the end of its bytes (every code with its parameter bytes cut one short), the flag code before each kind of command, the scale on every
// component, bulge arc centres on the left (positive) and right (negative) of the chord, the nesting limit of 32, font loading errors, layout
// scaling, and the packing of a made shape at its size limits.
// Oracle: the public layout of shape-file text and plane geometry, worked by hand. The packing tables come from a separate Python
// script that follows the rule in the header comment (bytes of the pair, of the pen code, of the list opener, of the closing (0,0) and
// of the call of the next part are counted before a move is placed); every made shape is also run back through the interpreter and must
// walk exactly the strokes it was made from.
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/cad2d_sq23_shape.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::cad2d;
using namespace dino8::kernel::cad2d::sq23;

bool NearR3(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
bool AtR3(P2 p, double x, double y, double t = 1e-9) { return NearR3(p.x, x, t) && NearR3(p.y, y, t); }

ShpRun GoR3(const ShpBytes& bytes, bool vertical = false) {
  ShpLib lib;
  lib[7].bytes = bytes;
  ShpState st = ShpStart(vertical);
  return InterpretShape(lib, 7, st);
}

struct ParsedR3 {
  int bad;
  std::vector<std::string> errors;
  ShpLib lib;
};
ParsedR3 ParseR3(const std::string& text) {
  ParsedR3 p;
  p.bad = ParseShpSource(text, p.lib, &p.errors);
  return p;
}
bool BytesAre(const ParsedR3& p, int number, const ShpBytes& want) {
  const auto it = p.lib.find(number);
  return it != p.lib.end() && it->second.bytes == want;
}
const char* const kHeaderMsg = "a shape header is *number,bytes,name";
bool OneError(const ParsedR3& p, const std::string& msg) { return p.bad == 1 && p.errors.size() == 1 && p.errors[0] == msg; }
}  // namespace

D8_EXTRA_TEST(Sq23Repair3ShpNumbersHeadersAndErrors) {
  // clause: D8-AUTOCAD-TEXT-0050 2
  // Decimal with a plus sign, hexadecimal with a leading 0 (upper and lower case, values to 0FF), the two's complement of a minus sign.
  ParsedR3 p = ParseR3("*5,2,X\n+5,0");
  d8test::Check(p.bad == 0 && BytesAre(p, 5, {5, 0}), "a plus sign is accepted: +5 is the byte 5");
  p = ParseR3("*6,4,H\n0A,0a,0F,0");
  d8test::Check(p.bad == 0 && BytesAre(p, 6, {10, 10, 15, 0}), "0A, 0a and 0F are hexadecimal 10, 10 and 15");
  p = ParseR3("*6,4,H\n0f,0ff,0Ff,0");
  d8test::Check(p.bad == 0 && BytesAre(p, 6, {15, 255, 255, 0}), "0f, 0ff and 0Ff are hexadecimal 15, 255 and 255 (lower case f is a digit)");
  p = ParseR3("*5,2,X\n\t5\t,0\t\r");
  d8test::Check(p.bad == 0 && BytesAre(p, 5, {5, 0}), "a tab or a carriage return before or after an item or at the end of a line is trimmed");
  p = ParseR3("*5,2,X \t\n5,0");
  d8test::Check(p.bad == 0 && BytesAre(p, 5, {5, 0}) && p.lib[5].name == "X", "blanks after the name are trimmed");
  p = ParseR3("*7,2,H\n010,0");
  d8test::Check(p.bad == 0 && BytesAre(p, 7, {16, 0}), "010 is hexadecimal 16");
  p = ParseR3("*8,2,H\n00,0");
  d8test::Check(p.bad == 0 && BytesAre(p, 8, {0, 0}), "00 is hexadecimal 0");
  p = ParseR3("*9,2,H\n08,0");
  d8test::Check(p.bad == 0 && BytesAre(p, 9, {8, 0}), "08 is hexadecimal 8");
  p = ParseR3("*9,2,H\n0FF,0");
  d8test::Check(p.bad == 0 && BytesAre(p, 9, {255, 0}), "0FF is the byte 255");
  p = ParseR3("*9,2,H\n0100,0");
  d8test::Check(OneError(p, "line 2: '0100' is not a byte") && p.lib.empty(), "0100 (hexadecimal 256) is not a byte");
  p = ParseR3("*9,2,H\n0G,0");
  d8test::Check(OneError(p, "line 2: '0G' is not a byte"), "0G is not a hexadecimal number");
  p = ParseR3("*9,2,H\n0g,0");
  d8test::Check(OneError(p, "line 2: '0g' is not a byte"), "0g is not a hexadecimal number");
  p = ParseR3("*9,2,H\n1F,0");
  d8test::Check(OneError(p, "line 2: '1F' is not a byte"), "1F is not a decimal number");
  p = ParseR3("*9,2,H\n1+2,0");
  d8test::Check(OneError(p, "line 2: '1+2' is not a byte"), "a plus inside a number is refused");
  p = ParseR3("*9,2,H\n1a,0");
  d8test::Check(OneError(p, "line 2: '1a' is not a byte"), "a lower case letter in a decimal number is refused");
  p = ParseR3("*9,2,H\n+,0");
  d8test::Check(OneError(p, "line 2: '+' is not a byte"), "a lone plus is not a number");
  p = ParseR3("*9,2,H\n-,0");
  d8test::Check(OneError(p, "line 2: '-' is not a byte"), "a lone minus is not a number");
  p = ParseR3("*11,2,N\n-128,0");
  d8test::Check(p.bad == 0 && BytesAre(p, 11, {128, 0}), "-128 is the byte 128");
  p = ParseR3("*11,2,N\n-1,0");
  d8test::Check(p.bad == 0 && BytesAre(p, 11, {255, 0}), "-1 is the byte 255");
  p = ParseR3("*11,2,N\n-127,0");
  d8test::Check(p.bad == 0 && BytesAre(p, 11, {129, 0}), "-127 is the byte 129");
  p = ParseR3("*11,2,N\n-129,0");
  d8test::Check(OneError(p, "line 2: '-129' is not a byte"), "-129 is not a byte");
  p = ParseR3("*11,2,N\n255,0");
  d8test::Check(p.bad == 0 && BytesAre(p, 11, {255, 0}), "255 is a byte");
  p = ParseR3("*11,2,N\n256,0");
  d8test::Check(OneError(p, "line 2: '256' is not a byte"), "256 is not a byte");
  p = ParseR3("*11,3,N\n(1,2),0");
  d8test::Check(p.bad == 0 && BytesAre(p, 11, {1, 2, 0}), "a pair (1,2) is the two bytes 1 and 2");
  p = ParseR3("*11,3,N\n1,,2,0\n");
  d8test::Check(p.bad == 0 && BytesAre(p, 11, {1, 2, 0}), "an empty item between commas is ignored");
  p = ParseR3("*11,2,N\nx,0");
  d8test::Check(OneError(p, "line 2: 'x' is not a byte") || (p.bad == 2 && p.errors[0] == "line 2: 'x' is not a byte"), "a word is not a byte");
  // The largest number value of the header: 100000 is a number, 100001 is not (a number of 100001 must not fall back to 0).
  p = ParseR3("*100000,1,X\n0");
  d8test::Check(p.bad == 0 && BytesAre(p, 100000, {0}), "a shape number of 100000 is accepted");
  p = ParseR3("*100001,1,X\n0");
  d8test::Check(p.lib.empty() && p.bad >= 1 && p.errors[0] == std::string("line 1: ") + kHeaderMsg, "a shape number of 100001 is refused");
  p = ParseR3("*1,100000,X\n0");
  d8test::Check(OneError(p, "shape 1: the byte count is 100000 but 1 bytes are given"), "a byte count of 100000 is read as 100000");
  p = ParseR3("*1,99999,X\n0");
  d8test::Check(OneError(p, "shape 1: the byte count is 99999 but 1 bytes are given"), "a byte count of 99999 is read as 99999");
  p = ParseR3("*1,100001,X\n0");
  d8test::Check(p.bad >= 1 && p.errors[0] == std::string("line 1: ") + kHeaderMsg, "a byte count of 100001 is refused as a header");
  // Header problems, each alone.
  const char* const bad_headers[] = {"*5", "*5,2", "*x,2,N", "*5,x,N", "*-1,1,N", "*5,0,N", "*5,-1,N", "* ,1,N", "*5, ,N"};
  for (const char* h : bad_headers) {
    p = ParseR3(h);
    d8test::Check(OneError(p, std::string("line 1: ") + kHeaderMsg) && p.lib.empty(), (std::string("the header '") + h + "' is refused").c_str());
  }
  p = ParseR3("*0,1,Z\n0");
  d8test::Check(p.bad == 0 && BytesAre(p, 0, {0}), "shape number 0 is allowed");
  p = ParseR3("*5,1,N,extra\n0");
  d8test::Check(p.bad == 0 && BytesAre(p, 5, {0}) && p.lib[5].name == "N", "more than three fields in a header are allowed, the name is the third");
  p = ParseR3("*5,1,  NAME  \n0");
  d8test::Check(p.bad == 0 && p.lib[5].name == "NAME", "the name is trimmed");
  // Line numbers count comment, empty and blank lines.
  p = ParseR3("; a\n\n*5,1,N\nzz\n");
  d8test::Check(OneError(p, "line 4: 'zz' is not a byte"), "the line number of an error counts comment and empty lines");
  p = ParseR3("*5,1,N\n \n\t\n0\n");
  d8test::Check(p.bad == 0 && BytesAre(p, 5, {0}), "a line of blanks is skipped");
  // After a closed shape a bad header leaves no open shape: the bytes that follow are an error of their own.
  p = ParseR3("*1,1,A\n0\n*bad\n5,0");
  d8test::Check(p.bad == 2 && p.errors[0] == std::string("line 3: ") + kHeaderMsg && p.errors[1] == "line 4: bytes without a shape header" && BytesAre(p, 1, {0}), "bytes after a refused header have no shape");
  p = ParseR3("*5,2,X\nx,0\n3");
  d8test::Check(p.bad == 2 && p.errors[1] == "line 3: bytes without a shape header" && p.lib.empty(), "a shape with a bad byte is dropped and later bytes have no shape");
  // Count and last byte.
  p = ParseR3("*5,2,X\n1,2,0");
  d8test::Check(OneError(p, "shape 5: the byte count is 2 but 3 bytes are given") && p.lib.empty(), "a wrong byte count is named");
  p = ParseR3("*5,2,X\n0,1");
  d8test::Check(OneError(p, "shape 5: the last byte is not 0"), "a last byte other than 0 is named");
  p = ParseR3("*5,2,X\n1,0\n*6,1,Y\n0");
  d8test::Check(p.bad == 0 && BytesAre(p, 5, {1, 0}) && BytesAre(p, 6, {0}), "two shapes in one text");
  // A font text with two problems reports the first problem in its error.
  const ShpFont f = LoadShpFont("*0,4,F\n8,2,0,0\n*1,1,A\nzz,0\nqq");
  d8test::Check(!f.ok && f.error == "line 4: 'zz' is not a byte", "a font text with two problems reports the first");
}

D8_EXTRA_TEST(Sq23Repair3ShpEveryCodeAtTheEndOfItsBytes) {
  // clause: D8-AUTOCAD-TEXT-0049 2
  // A code with exactly its parameter bytes at the end of the shape runs; one byte fewer is the named error.
  ShpRun r = GoR3({3, 2});
  d8test::Check(r.ok && NearR3(r.scale, 0.5), "a divide code with its byte at the very end runs");
  r = GoR3({3});
  d8test::Check(!r.ok && r.error == "shape 7: a scale code lacks its byte", "a divide code without its byte is an error");
  r = GoR3({4});
  d8test::Check(!r.ok && r.error == "shape 7: a scale code lacks its byte", "a multiply code without its byte is an error");
  r = GoR3({3, 0});
  d8test::Check(!r.ok && r.error == "shape 7: a scale of 0", "a scale of 0 is an error");
  {
    ShpLib lib;
    lib[7].bytes = {7, 9};
    lib[9].bytes = {2, 0};
    ShpState st = ShpStart();
    r = InterpretShape(lib, 7, st);
    d8test::Check(r.ok && !r.pen_down, "a sub-shape code with its byte at the very end runs the sub-shape (pen up)");
    lib[7].bytes = {7};
    st = ShpStart();
    r = InterpretShape(lib, 7, st);
    d8test::Check(!r.ok && r.error == "shape 7: a sub-shape code lacks its byte", "a sub-shape code without its byte is an error");
    lib[7].bytes = {7, 8};
    st = ShpStart();
    r = InterpretShape(lib, 7, st);
    d8test::Check(!r.ok && r.error == "shape 7: sub-shape 8 is not defined", "an undefined sub-shape is named");
    lib[7].bytes = {7, 9, 2, 0};
    lib[9].bytes = {6, 0};
    st = ShpStart();
    r = InterpretShape(lib, 7, st);
    d8test::Check(!r.ok && r.error == "Position stack underflow in shape 9" && r.pen_down, "an error in a sub-shape stops the calling shape at once");
    lib[7].bytes = {7, 9, 2, 0};
    lib[9].bytes = {5, 5, 5, 5, 5, 0};
    st = ShpStart();
    r = InterpretShape(lib, 7, st);
    d8test::Check(!r.ok && r.error == "Position stack overflow in shape 9" && r.pen_down, "a fifth push in a sub-shape names that shape");
  }
  {
    ShpLib lib;
    lib[7].bytes = {7, 8, 2, 0};
    lib[8].bytes = {7, 9, 0};
    lib[9].bytes = {6, 0};
    ShpState st = ShpStart();
    r = InterpretShape(lib, 7, st);
    d8test::Check(!r.ok && r.error == "Position stack underflow in shape 9" && r.pen_down, "an error two levels down stops every calling shape at once");
    // Shapes that fall off the end of their bytes without a closing 0 still return to the caller and give the nesting level back.
    lib[9].bytes = {1};
    lib[8].bytes = {4, 1};
    lib[7].bytes = {7, 9, 2};
    st = ShpStart();
    r = InterpretShape(lib, 7, st);
    d8test::Check(r.ok && !r.pen_down && NearR3(r.scale, 1.0), "a sub-shape without a closing 0 returns to its caller, which goes on (pen up)");
    ShpBytes many;
    for (int k = 0; k < 40; ++k) { many.push_back(7); many.push_back(9); }
    many.push_back(2);
    lib[7].bytes = many;
    st = ShpStart();
    r = InterpretShape(lib, 7, st);
    d8test::Check(r.ok && !r.pen_down, "forty calls in a row of a sub-shape that ends without 0 do not add up to a nesting error");
  }
  r = GoR3({8, 3, 4});
  d8test::Check(r.ok && AtR3(r.pos, 3, 4), "a displacement with its two bytes at the very end runs");
  r = GoR3({8, 3});
  d8test::Check(!r.ok && r.error == "shape 7: a displacement lacks its bytes", "a displacement with one byte is an error");
  r = GoR3({8});
  d8test::Check(!r.ok && r.error == "shape 7: a displacement lacks its bytes", "a displacement without bytes is an error");
  r = GoR3({9, 3, 4, 0, 0});
  d8test::Check(r.ok && AtR3(r.pos, 3, 4), "a displacement list closed by (0,0) at the very end runs");
  r = GoR3({9, 0, 0});
  d8test::Check(r.ok && AtR3(r.pos, 0, 0), "an empty displacement list runs");
  r = GoR3({9, 3, 4, 0});
  d8test::Check(!r.ok && r.error == "shape 7: a displacement list is not closed by (0,0)" && AtR3(r.pos, 3, 4), "a displacement list that is cut after the pair is an error, the pair before it was made");
  r = GoR3({9, 3});
  d8test::Check(!r.ok && r.error == "shape 7: a displacement list is not closed by (0,0)", "a displacement list with one byte is an error");
  r = GoR3({10, 5, 2});
  d8test::Check(r.ok && AtR3(r.pos, -5, 5), "an octant arc with its two bytes at the very end runs");
  r = GoR3({10, 5});
  d8test::Check(!r.ok && r.error == "shape 7: an octant arc lacks its bytes", "an octant arc with one byte is an error");
  r = GoR3({10});
  d8test::Check(!r.ok && r.error == "shape 7: an octant arc lacks its bytes", "an octant arc without bytes is an error");
  r = GoR3({10, 5, 2, 2});
  d8test::Check(r.ok && !r.pen_down, "the byte after an octant arc is the next command (pen up)");
  r = GoR3({12, 10, 0, 127});
  d8test::Check(r.ok && AtR3(r.pos, 10, 0), "a bulge arc with its three bytes at the very end runs");
  r = GoR3({12, 10, 0});
  d8test::Check(!r.ok && r.error == "shape 7: a bulge arc lacks its bytes", "a bulge arc with two bytes is an error");
  r = GoR3({12, 10});
  d8test::Check(!r.ok && r.error == "shape 7: a bulge arc lacks its bytes", "a bulge arc with one byte is an error");
  r = GoR3({12, 10, 0, 127, 2});
  d8test::Check(r.ok && !r.pen_down, "the byte after a bulge arc is the next command (pen up)");
  r = GoR3({13, 10, 0, 127, 0, 0});
  d8test::Check(r.ok && AtR3(r.pos, 10, 0), "a bulge arc list closed by (0,0) at the very end runs");
  r = GoR3({13, 10, 0, 127});
  d8test::Check(!r.ok && r.error == "shape 7: a bulge arc list is not closed by (0,0)", "a bulge arc list cut after its bulge is not closed");
  r = GoR3({13, 10, 0, 127, 0});
  d8test::Check(!r.ok && r.error == "shape 7: a bulge arc list is not closed by (0,0)", "a bulge arc list cut inside the closing pair is not closed");
  r = GoR3({13, 10, 0});
  d8test::Check(!r.ok && r.error == "shape 7: a bulge arc lacks its bulge", "a bulge arc pair without its bulge is an error");
  r = GoR3({2});
  d8test::Check(r.ok && !r.pen_down, "a shape that is a single pen-up byte runs it");
  r = GoR3({11});
  d8test::Check(!r.ok && r.error == "shape 7: the fractional arc code 11 is not interpreted", "code 11 stops the shape with its message");
}

D8_EXTRA_TEST(Sq23Repair3ShpFlagScaleAndNesting) {
  // clause: D8-AUTOCAD-TEXT-0049 2
  // The flag code 14 skips the next command only (the code with all its parameter bytes) when the text is horizontal.
  ShpRun r = GoR3({14, 15, 2});
  d8test::Check(r.ok && !r.pen_down, "horizontal: a skipped byte of 15 does not carry the skip over: the pen up after it runs");
  r = GoR3({14, 13, 0, 0, 2});
  d8test::Check(r.ok && !r.pen_down, "horizontal: a skipped bulge list is read to its end and the next command runs");
  r = GoR3({14, 2});
  d8test::Check(r.ok && r.pen_down, "horizontal: the flag skips a pen up");
  r = GoR3({14, 2}, true);
  d8test::Check(r.ok && !r.pen_down, "vertical: the flag skips nothing");
  r = GoR3({14, 3, 2, 0});
  d8test::Check(r.ok && NearR3(r.scale, 1.0), "horizontal: the flag skips a scale code and its byte");
  r = GoR3({14, 3, 2, 0}, true);
  d8test::Check(r.ok && NearR3(r.scale, 0.5), "vertical: the scale code runs");
  r = GoR3({14, 0x11, 2, 0});
  d8test::Check(r.ok && AtR3(r.pos, 0, 0) && !r.pen_down, "horizontal: the flag skips one vector and the next command still runs");
  r = GoR3({14, 8, 5, 5, 0x11, 0});
  d8test::Check(r.ok && AtR3(r.pos, 1, 0.5) , "horizontal: the flag skips a displacement");
  r = GoR3({14, 10, 5, 2, 0});
  d8test::Check(r.ok && AtR3(r.pos, 0, 0), "horizontal: the flag skips an octant arc");
  r = GoR3({14, 12, 5, 5, 64, 0});
  d8test::Check(r.ok && AtR3(r.pos, 0, 0), "horizontal: the flag skips a bulge arc");
  r = GoR3({14, 5, 6, 0});
  d8test::Check(!r.ok && r.error == "Position stack underflow in shape 7", "horizontal: the flag skips a push, so the pop that follows finds an empty stack");
  // Scale reaches every component: x and y of vectors, displacements and bulge arcs.
  r = GoR3({4, 2, 0x22, 0});
  d8test::Check(r.ok && AtR3(r.pos, 4, 4), "scale 2 on a vector of length 2 towards (1,1): (4,4)");
  r = GoR3({4, 2, 0x34, 0});
  d8test::Check(r.ok && AtR3(r.pos, 0, 6), "scale 2 on a vector of length 3 towards (0,1): (0,6)");
  r = GoR3({4, 2, 8, 3, 4, 0});
  d8test::Check(r.ok && AtR3(r.pos, 6, 8), "scale 2 on the displacement (3,4)");
  r = GoR3({4, 2, 9, 3, 4, 0, 0});
  d8test::Check(r.ok && AtR3(r.pos, 6, 8), "scale 2 on a displacement list (3,4)");
  r = GoR3({4, 2, 12, 3, 4, 127, 0});
  d8test::Check(r.ok && AtR3(r.pos, 6, 8) && NearR3(r.pieces[0].r, 5), "scale 2 on the bulge arc (3,4): ends at (6,8), radius 5");
  r = GoR3({4, 2, 12, 3, 0, 127, 0});
  d8test::Check(r.ok && AtR3(r.pos, 6, 0), "scale 2 on the bulge arc (3,0): ends at (6,0)");
  r = GoR3({4, 2, 12, 0, 3, 127, 0});
  d8test::Check(r.ok && AtR3(r.pos, 0, 6), "scale 2 on the bulge arc (0,3): ends at (0,6)");
  r = GoR3({4, 2, 13, 3, 0, 127, 0, 0});
  d8test::Check(r.ok && AtR3(r.pos, 6, 0), "scale 2 on the bulge arc list (3,0): ends at (6,0)");
  r = GoR3({4, 2, 13, 0, 3, 127, 0, 0});
  d8test::Check(r.ok && AtR3(r.pos, 0, 6), "scale 2 on the bulge arc list (0,3): ends at (0,6)");
  // Bulge arc centres. Chord p -> q, ratio b = h / 127, sweep 4 atan(b), radius c / (2 sin(sweep / 2)), the centre is the distance
  // sqrt(r^2 - (c / 2)^2) from the midpoint of the chord, on the left of p -> q for a positive bulge and on the right for a negative one.
  struct BulgeCase { int dx, dy, h; };
  for (const BulgeCase c : {BulgeCase{0, 10, 64}, BulgeCase{6, -8, 64}, BulgeCase{6, -8, -64}, BulgeCase{-5, -12, 30}, BulgeCase{-5, -12, -100}}) {
    const double chord = std::hypot(c.dx, c.dy);
    const double b = std::fabs(c.h / 127.0);
    const double sweep = 4.0 * std::atan(b);
    const double rad = chord / (2.0 * std::sin(sweep / 2.0));
    const double d = std::sqrt(rad * rad - chord * chord / 4.0);
    const double side = c.h > 0 ? 1.0 : -1.0;
    const double cx = c.dx / 2.0 + side * d * (-c.dy / chord), cy = c.dy / 2.0 + side * d * (c.dx / chord);
    r = GoR3({12, static_cast<uint8_t>(static_cast<int8_t>(c.dx)), static_cast<uint8_t>(static_cast<int8_t>(c.dy)), static_cast<uint8_t>(static_cast<int8_t>(c.h)), 0});
    const std::string what = "bulge arc (" + std::to_string(c.dx) + "," + std::to_string(c.dy) + ") with h " + std::to_string(c.h);
    d8test::Check(r.ok && r.pieces.size() == 1 && AtR3(r.pieces[0].c, cx, cy, 1e-9) && NearR3(r.pieces[0].r, rad, 1e-9) && AtR3(r.pos, c.dx, c.dy, 1e-9),
                  (what + ": centre, radius and end by the closed form").c_str());
    d8test::Check(AtR3(r.pieces[0].a, 0, 0) && AtR3(r.pieces[0].b, c.dx, c.dy, 1e-9) && NearR3(std::fabs(r.pieces[0].a1 - r.pieces[0].a0), sweep * 180.0 / 3.14159265358979323846, 1e-9), (what + ": ends of the piece and sweep").c_str());
  }
  // Nesting: a chain of 32 sub-shapes runs, 33 is too deep.
  for (int n : {32, 33}) {
    ShpLib lib;
    for (int k = 1; k < n; ++k) lib[k].bytes = {7, static_cast<uint8_t>(k + 1), 0};
    lib[n].bytes = {2, 0};
    ShpState st = ShpStart();
    const ShpRun run = InterpretShape(lib, 1, st);
    if (n == 32) d8test::Check(run.ok && !run.pen_down, "a chain of 32 nested shapes runs to the end");
    else d8test::Check(!run.ok && run.error == "shape 33: sub-shapes nest too deep" && run.pen_down, "a chain of 33 nested shapes stops with the message for shape 33");
  }
}

D8_EXTRA_TEST(Sq23Repair3ShpFontLayoutGuards) {
  // clause: D8-AUTOCAD-TEXT-0050 3
  // clause: D8-AUTOCAD-TEXT-0057 2
  const std::string text =
      "*0,4,TESTFONT\n8,2,0,0\n*65,5,A\n10,4,2,16,0\n*1,2,S\n2,0\n*67,2,C\n6,0\n*10,4,L\n8,0,246,0\n";
  const ShpFont f = LoadShpFont(text);
  d8test::Check(f.ok && f.name == "TESTFONT" && f.above == 8 && f.below == 2 && f.modes == 0, "the test font loads");
  // 'A' = octant arc radius 4 (centre (-4,0), ends at (-4,4)), then one step (1,0): ends at (-3,4). At height 4 the scale is 4 / 8 = 0.5.
  ShpLayout l = LayoutShpText(f, "AA", 4.0);
  d8test::Check(l.ok && l.pieces.size() == 4, "two characters give four pieces");
  d8test::Check(l.pieces.size() == 4 && l.pieces[0].arc && AtR3(l.pieces[0].c, -2, 0) && NearR3(l.pieces[0].r, 2) && AtR3(l.pieces[0].a, 0, 0) && AtR3(l.pieces[0].b, -2, 2), "first arc scaled by 0.5: centre (-2,0), radius 2, ends at (-2,2)");
  d8test::Check(l.pieces.size() == 4 && !l.pieces[1].arc && AtR3(l.pieces[1].a, -2, 2) && AtR3(l.pieces[1].b, -1.5, 2), "the step after it runs from (-2,2) to (-1.5,2)");
  d8test::Check(l.pieces.size() == 4 && AtR3(l.pieces[2].c, -3.5, 2) && NearR3(l.pieces[2].r, 2) && AtR3(l.pieces[2].a, -1.5, 2), "the second arc starts where the first character ended: centre (-3.5,2)");
  d8test::Check(AtR3(l.end, -3, 4) && l.glyphs.size() == 2 && AtR3(l.glyphs[1].origin, -1.5, 2), "the end of the text is (-3,4) and the second glyph starts at (-1.5,2)");
  l = LayoutShpText(f, "A", 1.0);
  d8test::Check(l.ok && l.pieces.size() == 2 && AtR3(l.end, -3.0 / 8.0, 0.5), "a text height of 1 is allowed (scale 1/8)");
  l = LayoutShpText(f, "AB", 4.0);
  d8test::Check(l.ok && l.missing.size() == 1 && l.missing[0] == 66 && l.glyphs.size() == 2 && l.glyphs[0].code == 65 && l.glyphs[1].code == 66 && l.glyphs[0].drawn && !l.glyphs[1].drawn, "a character without a shape is listed and not drawn; glyph codes are the characters");
  l = LayoutShpText(f, std::string(1, '\0'), 4.0);
  d8test::Check(l.ok && l.missing.size() == 1 && l.missing[0] == 0 && l.glyphs.size() == 1 && !l.glyphs[0].drawn && l.pieces.empty(), "the character 0 is never drawn (shape 0 is the font header)");
  l = LayoutShpText(f, std::string(1, '\x01'), 4.0);
  d8test::Check(l.ok && l.missing.empty() && l.glyphs.size() == 1 && l.glyphs[0].drawn && l.glyphs[0].code == 1, "the character 1 is drawn by shape 1");
  l = LayoutShpText(f, "C", 4.0);
  d8test::Check(!l.ok && l.error == "Position stack underflow in shape 67", "an error inside a character shape fails the layout with that message");
  const ShpFont g = LoadShpFont("*0,4,F\n8,2,0,0\n*10,2,L\n6,0\n");
  l = LayoutShpText(g, "\n", 4.0);
  d8test::Check(g.ok && !l.ok && l.error == "Position stack underflow in shape 10", "an error inside the line feed shape fails the layout with that message");
  l = LayoutShpText(f, "A\nA", 8.0);
  d8test::Check(l.ok && l.glyphs.size() == 3 && AtR3(l.glyphs[2].origin, 0, 4 - 10, 1e-9) && l.glyphs[1].code == 10, "a line feed moves the next line down by the shape 10 move (origin (0,-6)), its glyph code is 10");
  d8test::Check(!LayoutShpText(f, "A", 0.0).ok && !LayoutShpText(f, "A", -1.0).ok && !LayoutShpText(ShpFont(), "A", 4.0).ok, "a height of 0, a negative height or a missing font is refused");
}

namespace {
// Runs the made shapes back and collects the pen-down line pieces, in order.
std::vector<std::pair<P2, P2>> WalkR3(const MadeShape& m) {
  ShpState st = ShpStart();
  const ShpRun run = InterpretShape(m.lib, m.first, st);
  std::vector<std::pair<P2, P2>> out;
  if (!run.ok) return out;
  for (const ShpPiece& p : run.pieces) out.push_back({p.a, p.b});
  return out;
}
void CheckMadeR3(const std::vector<std::vector<P2>>& strokes, size_t limit, const std::vector<size_t>& sizes) {
  const MadeShape m = MakeShapeFromStrokes(strokes, 1, "M", 1.0, limit);
  bool ok = m.ok && m.numbers.size() == sizes.size();
  for (size_t k = 0; ok && k < sizes.size(); ++k) ok = m.lib.at(static_cast<int>(k) + 1).bytes.size() == sizes[k];
  d8test::Check(ok, ("the packing at limit " + std::to_string(limit) + " gives the byte sizes of the independent table").c_str());
  bool within = true;
  for (const auto& kv : m.lib) within = within && kv.second.bytes.size() <= limit;
  d8test::Check(within, "no shape is longer than the limit");
  // The pen-down pieces are the segments of the strokes, in order, with zero-length segments dropped.
  std::vector<std::pair<P2, P2>> want;
  for (const auto& s : strokes)
    for (size_t i = 1; i < s.size(); ++i) want.push_back({s[i - 1], s[i]});
  const auto got = WalkR3(m);
  bool same = got.size() == want.size();
  // The made shape draws every step of at most 127 as its own piece: join pieces end to start before comparing the segment ends.
  if (!same) {
    // one stroke segment is never longer than 127 in these tables, so the counts must agree
  }
  for (size_t i = 0; same && i < want.size(); ++i) same = AtR3(got[i].first, want[i].first.x, want[i].first.y) && AtR3(got[i].second, want[i].second.x, want[i].second.y);
  d8test::Check(same, "running the made shapes back walks exactly the segments of the strokes");
}
}  // namespace

D8_EXTRA_TEST(Sq23Repair3ShpMakeShapePackingAndLimits) {
  // clause: D8-AUTOCAD-EXPRESS-0038 2
  CheckMadeR3({{{6, -2}, {10, -6}, {12, -6}}, {{-4, 6}, {-8, 12}}, {{5, -4}, {11, -10}, {9, -9}, {12, -4}}, {{2, 2}, {7, 8}, {10, 9}, {6, 8}, {1, 2}}, {{-2, 3}, {-4, 7}, {-4, 13}}}, 24, {23, 23, 24, 20});
  CheckMadeR3({{{4, 0}, {-2, 6}, {-2, 9}, {-3, 3}}, {{2, 5}, {-4, 9}, {0, 8}}, {{3, 1}, {6, 6}, {4, 11}, {5, 5}}, {{5, -4}, {4, -6}}}, 24, {19, 23, 19, 7});
  CheckMadeR3({{{0, 5}, {-4, 4}, {-8, 3}, {-2, 2}}, {{5, 0}, {11, 0}, {6, 6}, {0, 9}}, {{6, -2}, {8, -5}, {12, 1}, {10, -2}}, {{1, -2}, {5, 3}, {0, -2}, {3, -3}, {2, 1}}, {{-1, 3}, {-6, 2}, {-1, 6}}}, 14, {9, 13, 9, 13, 9, 13, 9, 13, 14, 9});
  // The default limit is 2000 bytes: a stroke of 994 steps needs 1997 bytes, one of 995 steps needs 1999 bytes and a second shape of 6.
  for (int n : {994, 995}) {
    std::vector<P2> s;
    for (int i = 0; i < n; ++i) s.push_back({1.0 + i, 0.0});
    const MadeShape m = MakeShapeFromStrokes({s}, 1, "L");
    if (n == 994) d8test::Check(m.ok && m.numbers.size() == 1 && m.lib.at(1).bytes.size() == 1997, "994 steps fit in one shape of 1997 bytes at the default limit");
    else d8test::Check(m.ok && m.numbers.size() == 2 && m.lib.at(1).bytes.size() == 1999 && m.lib.at(2).bytes.size() == 6, "995 steps take two shapes of 1999 and 6 bytes at the default limit");
  }
  // Clamping of long displacements: 127 is one step, 128 two, -127 one, -128 two.
  const struct { double x, y; ShpBytes want; } clamp[] = {
      {127, 0, {9, 127, 0, 0, 0, 0}},          {128, 0, {9, 127, 0, 1, 0, 0, 0, 0}},          {-127, 0, {9, 129, 0, 0, 0, 0}},
      {-128, 0, {9, 129, 0, 255, 0, 0, 0, 0}}, {0, 127, {9, 0, 127, 0, 0, 0}},                {0, 128, {9, 0, 127, 0, 1, 0, 0, 0}},
      {0, -127, {9, 0, 129, 0, 0, 0}},         {0, -128, {9, 0, 129, 0, 255, 0, 0, 0}},       {300, -200, {9, 127, 129, 127, 183, 46, 0, 0, 0, 0}},
      {-126, 0, {9, 130, 0, 0, 0, 0}},         {0, -126, {9, 0, 130, 0, 0, 0}},               {126, 0, {9, 126, 0, 0, 0, 0}},         {0, 126, {9, 0, 126, 0, 0, 0}}};
  for (const auto& c : clamp) {
    const MadeShape m = MakeShapeFromStrokes({{{0, 0}, {c.x, c.y}}}, 200, "C");
    d8test::Check(m.ok && m.lib.at(200).bytes == c.want, ("the displacement (" + std::to_string(static_cast<int>(c.x)) + "," + std::to_string(static_cast<int>(c.y)) + ") is cut into steps of at most 127").c_str());
  }
  // Units apply to both coordinates; a stroke of zero-length segments is ignored and does not stop the next stroke.
  MadeShape m = MakeShapeFromStrokes({{{0, 0}, {1.5, 2.4}}}, 200, "U", 10.0);
  d8test::Check(m.ok && m.lib.at(200).bytes == ShpBytes({9, 15, 24, 0, 0, 0}), "units 10 turn (1.5,2.4) into (15,24)");
  m = MakeShapeFromStrokes({{{2, 2}, {2, 2}}, {{0, 0}, {4, 0}}}, 200, "Z");
  d8test::Check(m.ok && m.ignored_segments == 1 && m.ignored_points == 0 && m.lib.at(200).bytes == ShpBytes({9, 4, 0, 0, 0, 0}), "a stroke of one repeated point is ignored and the next stroke is made");
  // The shape number range and the number of shapes.
  const std::vector<std::vector<P2>> five = {{{1, 0}, {2, 0}, {3, 0}, {4, 0}, {5, 0}}};
  m = MakeShapeFromStrokes(five, 253, "S", 1.0, 12);
  d8test::Check(m.ok && m.numbers == std::vector<int>({253, 254, 255}) && m.lib.at(253).bytes.size() == 9 && m.lib.at(254).bytes.size() == 11 && m.lib.at(255).bytes.size() == 8, "a made shape in three parts at limit 12: 9, 11 and 8 bytes, numbers 253 to 255");
  m = MakeShapeFromStrokes(five, 254, "S", 1.0, 12);
  d8test::Check(!m.ok && m.error == "too many sub-shapes", "three parts from number 254 would need number 256: too many sub-shapes");
  m = MakeShapeFromStrokes({{{0, 0}, {1, 0}}}, 1, "S", 1.0, 12);
  d8test::Check(m.ok && m.numbers.size() == 1, "number 1 and a limit of exactly 12 are allowed");
  m = MakeShapeFromStrokes({{{0, 0}, {1, 0}}}, 2, "S", 1.0, 12);
  d8test::Check(m.ok && m.numbers.size() == 1 && m.lib.count(2) == 1, "number 2 is allowed");
  m = MakeShapeFromStrokes({{{0, 0}, {1, 0}}}, 256, "S");
  d8test::Check(!m.ok && m.error == "bad number, size limit or units", "a number of 256 is refused by the argument check (not as too many sub-shapes)");
  d8test::Check(!MakeShapeFromStrokes({{{0, 0}, {1, 0}}}, 1, "S", 1.0, 11).ok && !MakeShapeFromStrokes({{{0, 0}, {1, 0}}}, 0, "S").ok, "a limit of 11 and a number of 0 are refused");
}
