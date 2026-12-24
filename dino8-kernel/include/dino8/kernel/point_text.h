#pragma once

#include <string>
#include <vector>

#include "dino8/kernel/point_cloud.h"
#include "dino8/kernel/types.h"

namespace dino8::kernel {

// Point clouds from delimited text with an intensity channel: plain XYZ-style tables with a chosen delimiter, header lines and column map, and the
// Leica-style .pts layout (point count line, then "x y z", "x y z i", "x y z r g b" or "x y z i r g b" lines). The cloud type has no intensity channel, so the
// per-point intensity travels beside it (`intensity`, empty or one value per point, in the order of the points).
struct PointTable {
  PointCloud cloud;
  std::vector<double> intensity;
  int scans = 0;  // number of count-line blocks read (ParseLeicaPts); 0 for a plain table
};

// Plain table. One point per line; the file is first cut into lines at "\n" (a "\r" before it is dropped). The first `skip_lines` lines are ignored
// whatever they hold (a header). After that, with `skip_comments`, an empty or blank line and a line whose first non-blank characters are "#" or "//" are
// skipped; without it such a line is read as data and fails.
//   delimiter 0: fields are separated by runs of spaces and tabs (leading and trailing blanks ignored).
//   any other delimiter (',', ';', '\t' or ' '): fields are separated by exactly one such character, blanks around a field are trimmed, an empty field
//   is an error (so "1,,3" fails), and a trailing delimiter makes an empty last field, which is an error too.
// Columns are zero based. `x`, `y`, `z` name the position columns; `r`, `g`, `b` are either all -1 (no colour) or all set; `intensity` is -1 or a column.
// No column may be used twice; extra columns in a line are ignored; a line with fewer fields than the highest used column fails.
// A field is a decimal number (optional sign, digits with an optional point, optional exponent), finite. Colour fields must lie in [0, color_scale]
// and become the byte floor(value * 255 / color_scale + 0.5).
// On success the table is replaced; on failure it is left untouched and `error` names the line (1 based, counting skipped lines) and the reason.
struct PointTableOptions {
  char delimiter = 0;
  int skip_lines = 0;
  bool skip_comments = true;
  int x = 0, y = 1, z = 2;
  int r = -1, g = -1, b = -1;
  int intensity = -1;
  double color_scale = 255.0;
};
Result ParsePointTable(const std::string& text, const PointTableOptions& options, PointTable& out, std::string* error = nullptr);

// Leica-style .pts text. The first non-blank line is a single positive integer N (the point count of a scan). The next N non-blank lines are points with
// one common layout: 3 fields (x y z), 4 (x y z i), 6 (x y z r g b) or 7 (x y z i r g b), separated by blanks; r, g, b are integers 0..255; i is any
// finite number and is kept as written. After the N points the file ends, or another scan follows: a line with one integer (its count) and its points,
// with the same layout as the first; all scans are appended in order and `scans` counts them. Fails (table untouched, message with the line number) for a
// missing, zero, negative or non-integer count, fewer or more lines than declared, a line whose field count is not the layout of the first point, a colour
// outside 0..255 or not an integer, a non-number, nan or infinity, or a file without any scan.
Result ParseLeicaPts(const std::string& text, PointTable& out, std::string* error = nullptr);


// Writing. The text that ParsePointTable / ParseLeicaPts read back to the same points.
//
// Plain table (WritePointTable). One point per line, lines end with "\n", fields separated by exactly one `delimiter` (' ', ',', ';' or tab). `columns` names, left
// to right, what each column holds: X, Y, Z (position, all three required), I (intensity: needs one value per point in `table.intensity`) and R, G, B (colour:
// all three or none, needs a cloud with colours, order R before G before B is not required). A letter may appear once only; any other letter is refused.
// With `header` the first line holds the column letters separated by the delimiter. A number is written as the shortest decimal text that reads back as the same
// double ("." as the decimal point, no exponent for values between 1e-5 and 1e15, never "inf" or "nan"; a non-finite value is refused) or, with `decimals` >= 0,
// with exactly that many digits after the point. R, G and B are the 8-bit values scaled to 0..color_scale: byte * color_scale / 255, written like the others
// (with the default scale 255 the integer itself). An empty table is refused.
struct PointTableWriteOptions {
  char delimiter = ' ';
  std::string columns = "XYZ";
  bool header = false;
  int decimals = -1;          // -1 = shortest text that reads back exactly; else 0..15
  double color_scale = 255.0;
};
Result WritePointTable(const PointTable& table, const PointTableWriteOptions& options, std::string& out, std::string* error = nullptr);

// Leica-style .pts text for one scan: the point count, then one line per point "x y z", "x y z i", "x y z r g b" or "x y z i r g b" (blank separated, numbers as
// above, colours as integers 0..255). `with_intensity` needs one intensity per point; `with_color` needs a cloud with colours. An empty table is refused.
Result WriteLeicaPts(const PointTable& table, bool with_intensity, bool with_color, std::string& out, std::string* error = nullptr);

}  // namespace dino8::kernel
