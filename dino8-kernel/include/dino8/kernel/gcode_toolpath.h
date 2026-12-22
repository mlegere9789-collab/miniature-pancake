#pragma once

#include <array>
#include <string>
#include <vector>

namespace dino8::kernel {

// CNC-style G-code (the ISO 6983 / RS-274 word-address language) read as a toolpath and turned into robot motions.
//
// Program text. One block per line. A comment is text in parentheses or from ';' to the end of the line; blanks are ignored; letters may be upper or lower case;
// a line that holds only '%' is ignored; a leading '/' (block delete) is ignored (the block is executed). A block is a list of words: a letter and a number
// (sign and decimal point allowed). The words N (line number), M (miscellaneous), S (spindle) and T (tool) are read and ignored. Any other letter than
// G X Y Z I J K R F A B C is an error.
// Modal state, at the start: G21 (millimetres), G17 (XY plane), G90 (absolute), no feed, no motion mode, position (0, 0, 0), rotary axes A = B = C = 0.
//   G20 / G21 inch / millimetre input (lengths X Y Z I J K R, and F per minute, are multiplied by 25.4 for inch);
//   G17 / G18 / G19 arc plane XY / ZX / YZ: its axes (a, b) are (X, Y), (Z, X), (Y, Z) in that order, so that turning from a to b is counter-clockwise looking
//     against the plane's normal (Z, Y, X); the arc centre offsets of the plane are (I, J), (K, I), (J, K);
//   G90 / G91 absolute / incremental X Y Z (the arc centre offsets I J K are always incremental from the start point);
//   G0 rapid line, G1 line, G2 clockwise arc, G3 counter-clockwise arc (as seen looking against the plane normal); a motion mode stays until another is given, and
//     a block that has axis words but no G motion word repeats the current mode (an error when there has been none). A block without axis words and without a
//     motion word changes only the modal state. A motion block with no axis word of its own still moves (to the same place) only for G2 / G3 (a full circle).
//   F feed in length units per minute, modal, must be positive; G1, G2 and G3 need a feed to have been given.
// Arcs: either by centre offsets (the plane's two offset words; a missing one is 0, at least one must be given) or by radius R (positive: the arc of at most a half
// circle, negative: more than a half circle; the end point must differ from the start in the plane). Offsets and R are not allowed together, and a non-zero offset along the plane's normal axis is refused. With offsets the
// radius is the distance from the centre to the start point and the end point must lie on that circle within `radius_tolerance_mm` (the move is refused
// otherwise); a start and end point that coincide in the plane make a full circle (sweep +-2 pi). The third axis moves linearly (a helix). With R, a
// half chord longer than |R| by more than the tolerance is refused (a shortfall within it puts the centre on the chord), shorter than that gives a centre on the side of the chord given by the direction and the sign.
// Rotary words A, B, C (degrees, modal, absolute) set the tool orientation: the tool points along -Z when A = B = C = 0, with its x axis along +X; the
// orientation matrix is Rz(C) * Ry(B) * Rx(A) * Base where Base has the columns x = (1, 0, 0), y = (0, -1, 0), z = (0, 0, -1) (the tool's z axis is the
// direction it points), stored row by row.
struct GcodeOptions {
  double rapid_speed_mm_s = 250.0;      // speed given to G0 moves
  double max_speed_mm_s = 0.0;          // 0 = no limit; else a feed above it is lowered to it and the move is marked `clamped`
  double radius_tolerance_mm = 0.01;    // see above
};

struct RobotMotion {
  enum class Kind { Linear, Arc };
  Kind kind = Kind::Linear;
  bool rapid = false;                       // G0
  int line = 0;                             // 1-based line of the block in the program text
  std::array<double, 3> end{};              // millimetres
  std::array<double, 9> orientation{};      // at the end point, row-major rotation matrix (see above)
  double speed_mm_s = 0;                    // feed / 60, or the rapid speed, then limited by max_speed_mm_s
  bool clamped = false;
  // Arcs only:
  std::array<double, 3> via{};              // the point halfway along the arc (halfway in angle; the axis normal to the plane halfway between the end values)
  std::array<double, 3> center{};           // centre in the plane; the normal axis holds the start value
  double radius = 0;                        // millimetres
  double sweep = 0;                         // radians, positive counter-clockwise, |sweep| in (0, 2 pi]
};

// False (motions untouched) with a message that starts "line <n>:" for the first block that cannot be read or executed.
bool GcodeToMotions(const std::string& program, const GcodeOptions& options, std::vector<RobotMotion>& motions, std::string* error = nullptr);

}  // namespace dino8::kernel
