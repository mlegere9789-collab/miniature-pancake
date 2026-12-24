// Case types of the census7 family (line construction options, dimension text, regular polygons, arrays, slope angle, view angle from lens).
// Namespace fam_censusseven only; the generated tables in data/fam_censusseven_data.h use these types.
#pragma once

#include <vector>

namespace fam_censusseven {

struct V3 {
  double x;
  double y;
  double z;
};

struct V2 {
  double x;
  double y;
};

// Line from a start point at an angle (radians) from a reference direction, about a plane normal, for a length.
struct AngleLineCase {
  const char* label;
  const char* clause;
  V3 start;
  V3 reference;
  double angle;
  double length;
  V3 normal;
  bool default_normal;  // call without the normal argument (the normal must then be the world z axis, which `normal` also holds)
  bool refuse;
  V3 end;  // expected end point (unused when refuse)
  double tol;
};

// Vertical line: start plus length times the unit up direction.
struct VerticalLineCase {
  const char* label;
  const char* clause;
  V3 start;
  double length;
  V3 up;
  bool default_up;
  bool refuse;
  V3 end;
  double tol;
};

// Line through a middle point to an end point, extended equally to the other side.
struct MidpointLineCase {
  const char* label;
  const char* clause;
  V3 mid;
  V3 end;
  V3 from;  // expected other end
  double tol;
};

// Perpendicular line from a point to a curve (a curve given by degree and control points, no weights).
struct PerpendicularCase {
  const char* label;
  const char* clause;
  int degree;
  std::vector<V3> control;
  V3 from;
  bool expect_line;
  V3 foot;
  double tol;
};

// Tangent lines from a point to a curve, in order of increasing curve parameter.
struct TangentCase {
  const char* label;
  const char* clause;
  int degree;
  std::vector<V3> control;
  V3 from;
  V3 normal;
  std::vector<V3> touches;
  double tol;
};

// Best-fit line through points; the two ends are compared in either order.
struct BestFitCase {
  const char* label;
  const char* clause;
  std::vector<V3> points;
  bool expect_line;
  V3 end_a;
  V3 end_b;
  double rms;
  double tol;
};

// The decimal-unit fields of a dimension text style, in the order of dino8::kernel::bim8::DimTextStyle (the unit codes stay decimal).
struct DimStyleFields {
  int dimdec;
  double dimrnd;
  double dimlfac;
  int dimzin;
  const char* prefix;
  const char* suffix;
  bool dimalt;
  int dimaltd;
  double dimaltf;
  double dimaltrnd;
  int dimaltz;
  const char* altprefix;
  const char* altsuffix;
  bool alt_below;
};

struct DimTextCase {
  const char* label;
  const char* clause;
  DimStyleFields style;
  double measured;
  const char* primary;
  const char* alternate;
  const char* full;
};

// A proposed style: the named field of a valid base style is set to `value`; the style is taken (valid) or refused and the target stays as it was.
struct DimValidCase {
  const char* label;
  const char* clause;
  const char* field;
  double value;
  bool valid;
  const char* text_after;  // LinearText of 12.345 from the target afterwards, the base style being the one of the harness
};

// Regular polygon by centre and radius: circumscribed false puts the corners on the circle, true puts the sides on it.
struct PolygonCase {
  const char* label;
  const char* clause;
  bool circumscribed;
  V2 centre;
  double radius;
  int sides;
  double rotation_deg;
  bool expect_ok;
  int count;                 // expected number of corners
  std::vector<int> index;    // which corners the table lists (all of them when empty)
  std::vector<V2> corners;   // the expected corners at those indexes
  double tol;
};

struct ArrayCase {
  const char* label;
  const char* clause;
  V2 from;
  V2 to;
  int count;
  bool last_anchor;  // false: `to` is where the second item goes, true: where the last item goes
  bool expect_ok;
  int expect_count;          // expected number of positions
  std::vector<int> index;    // which positions the table lists (all of them when empty)
  std::vector<V2> points;
  double tol;
};

struct SlopeAngleCase {
  const char* label;
  const char* clause;
  double rise;
  double run;
  double degrees;
  double tol;
};

struct ViewAngleCase {
  const char* label;
  const char* clause;
  double sensor_mm;
  double focal_mm;
  int width_px;
  int height_px;
  int fit;  // 0 automatic, 1 horizontal, 2 vertical
  double horizontal_rad;
  double vertical_rad;
  double tol;
};

struct LinetypePiece {
  double from;
  double to;
  bool dot;
};

// A linetype pattern (dash positive, space negative, dot 0) laid along a straight line of a length.
struct LinetypeCase {
  const char* label;
  const char* clause;
  std::vector<double> pattern;
  double length;
  double scale;
  bool expect_ok;
  std::vector<LinetypePiece> pieces;
  double tol;
};

// A plot scale text "paper:drawing" read as drawing units per paper unit.
struct PlotScaleCase {
  const char* label;
  const char* clause;
  const char* text;
  bool expect_ok;
  double factor;
  double tol;
};

// A sheet of a paper size, orientation and scale: the sheet in millimetres and the drawing extent it covers.
struct SheetCase {
  const char* label;
  const char* clause;
  const char* paper;
  const char* scale;
  bool landscape;
  bool expect_ok;
  double width;
  double height;
  double covers_width;
  double covers_height;
  double tol;
};

struct PaperSizeCase {
  const char* label;
  const char* clause;
  const char* name;
  bool expect_ok;
  double width;
  double height;
};

}  // namespace fam_censusseven
