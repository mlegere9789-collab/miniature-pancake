// SQ19 interop squad: point-cloud text with a chosen layout (point_text.h): delimited XYZ-style tables and Leica-style .pts with an intensity column.
//
// Rows -> tests
//   D8-RHINO-SPLIT-8004 (XYZ delimiter, column, colour or intensity columns, header lines)  -> Sq19InteropPointTableLayouts, Sq19InteropPointTableRefusals
//   D8-RHINO-SPLIT-8005 (PTS with the Leica intensity column)                                -> Sq19InteropLeicaPtsLayouts, Sq19InteropLeicaPtsRefusals
//
// ORACLE. The two layouts are plain text; each test file is typed out below and every expected number is read off the text by hand (comment beside the
// case). The colour conversion rule of the table reader (byte = floor(v * 255 / scale + 0.5)) is applied by hand to the listed values:
//   scale 255:   255 -> 255, 128 -> 128, 0 -> 0
//   scale 1:     1 -> 255, 0.5 -> floor(127.5 + 0.5) = 128
//   scale 65535: 65535 -> 255, 32768 -> floor(127.5019 + 0.5) = 128, 1000 -> floor(3.8909 + 0.5) = 4, 257 -> floor(1.0000 + 0.5) = 1
//   scale 256:   256 -> 255
// The Leica layout is a count line followed by that many "x y z [i] [r g b]" lines (the layout of Leica Cyclone point exports), further scans following with
// their own count line.
//
// Clauses:
//  t1 delimiters: runs of blanks (default), comma, semicolon with blanks around fields, tab, a single space; with a single-character delimiter an empty field
//     ("1,,3", "1,2,3,") is refused where the blank-run default would take the doubled blanks; a plus sign, an exponent and a leading point are numbers;
//  t2 header lines: skip_lines drops that many leading lines of any content (counted even when blank or a comment); the same header unskipped is refused;
//     comment lines ("#", "//", also indented) and blank lines are skipped, or refused when skip_comments is off; CRLF and a missing final newline are fine;
//  t3 columns: x, y, z may point at any columns, extra columns are ignored (and not parsed), colour columns with scale 255, 1, 65535 and 256 give the bytes
//     listed above, an intensity column is kept beside the cloud in point order, colour plus intensity together; a cloud without colour columns has no colours;
//  t4 refusals: a non-number, nan, inf, 1e999, a hex number, "--1", a lone minus, too few fields, a colour above the scale or below 0, an empty text, a text
//     of comments only, bad options (negative column, one column used twice, only some colour columns, scale 0, negative skip_lines); the message names
//     the line (counting skipped lines) and the output table is left as it was;
//  p1 Leica layouts 3, 4, 6 and 7 fields give the right points, intensity (kept as written: -2048, 2047, 0.75, 1e3) and colours; blank lines and CRLF are fine;
//  p2 several scans are appended in order and counted; a later scan must have the first scan's layout;
//  p3 refusals: no count line, count 0, -1, 2.5 or text, fewer points than declared, more lines than declared (the extra line is read as a count line and is
//     none), 2 and 5 fields, a changed field count inside a scan, colour 256, -1 or 1.5, nan intensity, empty text; the table is left as it was.
// ============================================================================================================================================
#include <string>

#include "dino8/kernel/point_text.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;

bool Pt(const PointCloud& c, int i, double x, double y, double z) {
  const Point3d p = c.PointAt(i);
  return p.x == x && p.y == y && p.z == z;
}

bool Col(const PointCloud& c, int i, int r, int g, int b) {
  const ON_Color k = c.ColorAt(i);
  return k.Red() == r && k.Green() == g && k.Blue() == b;
}

struct Sentinel {
  PointTable t;
  Sentinel() {
    t.cloud.AppendPoint(Point3d(-9, -9, -9));
    t.intensity = {42.0};
    t.scans = 7;
  }
  bool Untouched() const { return t.cloud.PointCount() == 1 && Pt(t.cloud, 0, -9, -9, -9) && t.intensity.size() == 1 && t.intensity[0] == 42.0 && t.scans == 7; }
};

Result Parse(const std::string& text, const PointTableOptions& o, PointTable& t, std::string* err = nullptr) { return ParsePointTable(text, o, t, err); }

}  // namespace

D8_EXTRA_TEST(Sq19InteropPointTableLayouts) {
  using d8test::Check;
  PointTable t;
  PointTableOptions o;
  // t1: blank runs
  Check(Parse("1 2 3\n4.5  -6e1\t+7\n", o, t) == Result::Ok && t.cloud.PointCount() == 2 && Pt(t.cloud, 0, 1, 2, 3) && Pt(t.cloud, 1, 4.5, -60, 7) && !t.cloud.HasColors() && t.intensity.empty() && t.scans == 0,
        "table: blank runs, a plus sign and an exponent: (1,2,3) and (4.5,-60,7)");
  Check(Parse("  .5 -.25 1e2  \n", o, t) == Result::Ok && Pt(t.cloud, 0, 0.5, -0.25, 100), "table: a leading point and leading and trailing blanks");
  o.delimiter = ',';
  Check(Parse("1,2,3\n4,5,6", o, t) == Result::Ok && t.cloud.PointCount() == 2 && Pt(t.cloud, 1, 4, 5, 6), "table: comma separated, no final newline");
  Check(Parse("1,,3\n", o, t) != Result::Ok && Parse("1,2,3,\n", o, t) != Result::Ok, "table: an empty field and a trailing comma are refused with a comma delimiter");
  Check(Parse("1;2;3\n", o, t) != Result::Ok, "table: semicolons are not commas (negative control)");
  o.delimiter = ';';
  Check(Parse(" 1 ; 2 ;3 \n", o, t) == Result::Ok && Pt(t.cloud, 0, 1, 2, 3), "table: semicolons with blanks around the fields");
  o.delimiter = '\t';
  Check(Parse("1\t2\t3\n", o, t) == Result::Ok && Pt(t.cloud, 0, 1, 2, 3), "table: tab separated");
  o.delimiter = ' ';
  Check(Parse("1 2 3\n", o, t) == Result::Ok && Pt(t.cloud, 0, 1, 2, 3), "table: a single space as delimiter");
  Check(Parse("1  2 3\n", o, t) != Result::Ok, "table: doubled spaces are an empty field with a single-space delimiter");
  o.delimiter = 0;
  Check(Parse("1  2   3\n", o, t) == Result::Ok && Pt(t.cloud, 0, 1, 2, 3), "table: the default takes doubled blanks");

  // t2: header, comments, line endings
  o.skip_lines = 2;
  Check(Parse("X Y Z\nunits mm\n1 2 3\n", o, t) == Result::Ok && t.cloud.PointCount() == 1 && Pt(t.cloud, 0, 1, 2, 3), "table: two header lines are skipped");
  o.skip_lines = 0;
  std::string err;
  Check(Parse("X Y Z\nunits mm\n1 2 3\n", o, t, &err) != Result::Ok && err.find("line 1") != std::string::npos, "table: the same header unskipped is refused at line 1");
  o.skip_lines = 1;
  Check(Parse("#c\n\n1 2 3\n", o, t) == Result::Ok && t.cloud.PointCount() == 1, "table: a skipped comment line, then a blank line, then one point");
  o.skip_lines = 1;
  Check(Parse("bad\n# hi\n// there\n1 2 3\n   \n  # indented\n 4 5 6\n", o, t) == Result::Ok && t.cloud.PointCount() == 2 && Pt(t.cloud, 1, 4, 5, 6),
        "table: comment lines (#, //, indented) and blank lines are skipped");
  o.skip_lines = 0;
  o.skip_comments = false;
  Check(Parse("# hi\n1 2 3\n", o, t, &err) != Result::Ok && err.find("line 1") != std::string::npos, "table: without skip_comments a comment line is data and fails");
  Check(Parse("1 2 3\n\n4 5 6\n", o, t) != Result::Ok, "table: without skip_comments a blank line fails (too few fields)");
  o.skip_comments = true;
  Check(Parse("1 2 3\r\n4 5 6\r\n", o, t) == Result::Ok && t.cloud.PointCount() == 2 && Pt(t.cloud, 1, 4, 5, 6), "table: CRLF line endings");
  o.delimiter = ',';
  Check(Parse("1,2,3\r\n4,5,6\r\n", o, t) == Result::Ok && Pt(t.cloud, 1, 4, 5, 6), "table: CRLF with a comma delimiter");
  o.delimiter = 0;

  // t3: columns
  o.x = 2;
  o.y = 0;
  o.z = 1;
  Check(Parse("10 20 30\n", o, t) == Result::Ok && Pt(t.cloud, 0, 30, 10, 20), "table: x, y, z from columns 3, 1, 2 give (30,10,20)");
  o = PointTableOptions();
  Check(Parse("1 2 3 99 abc\n", o, t) == Result::Ok && Pt(t.cloud, 0, 1, 2, 3), "table: extra columns are ignored and not parsed");
  o.r = 3;
  o.g = 4;
  o.b = 5;
  Check(Parse("0 0 0 255 128 0\n", o, t) == Result::Ok && t.cloud.HasColors() && Col(t.cloud, 0, 255, 128, 0), "table: colour columns with scale 255");
  o.color_scale = 1.0;
  Check(Parse("0 0 0 1 0.5 0\n", o, t) == Result::Ok && Col(t.cloud, 0, 255, 128, 0), "table: scale 1: 1 -> 255, 0.5 -> 128");
  o.color_scale = 65535.0;
  Check(Parse("0 0 0 65535 32768 0\n0 0 0 1000 257 1\n", o, t) == Result::Ok && Col(t.cloud, 0, 255, 128, 0) && Col(t.cloud, 1, 4, 1, 0), "table: scale 65535: 32768 -> 128, 1000 -> 4, 257 -> 1, 1 -> 0");
  o.color_scale = 256.0;
  Check(Parse("0 0 0 256 0 0\n", o, t) == Result::Ok && Col(t.cloud, 0, 255, 0, 0), "table: scale 256: 256 -> 255");
  o.color_scale = 255.0;
  Check(Parse("0 0 0 256 0 0\n", o, t) != Result::Ok, "table: 256 is above scale 255");
  Check(Parse("0 0 0 -1 0 0\n", o, t) != Result::Ok, "table: a negative colour is refused");
  o = PointTableOptions();
  o.intensity = 3;
  Check(Parse("1 2 3 0.25\n4 5 6 -2048\n", o, t) == Result::Ok && t.intensity.size() == 2 && t.intensity[0] == 0.25 && t.intensity[1] == -2048 && !t.cloud.HasColors(),
        "table: an intensity column is kept beside the cloud in point order");
  o.r = 3;
  o.g = 4;
  o.b = 5;
  o.intensity = 6;
  Check(Parse("1 2 3 10 20 30 0.5\n4 5 6 40 50 60 -1\n", o, t) == Result::Ok && Col(t.cloud, 1, 40, 50, 60) && t.intensity[0] == 0.5 && t.intensity[1] == -1 && Pt(t.cloud, 1, 4, 5, 6),
        "table: colour columns 4-6 and intensity column 7 together");
  o = PointTableOptions();
  Check(Parse("1 2 3 7\n", o, t) == Result::Ok && t.intensity.empty(), "table: no intensity column, no intensity (negative control)");
  // colour and intensity columns in front of the position columns
  o = PointTableOptions();
  o.r = 0;
  o.g = 1;
  o.b = 2;
  o.x = 3;
  o.y = 4;
  o.z = 5;
  Check(Parse("255 128 0 1 2 3\n", o, t) == Result::Ok && Pt(t.cloud, 0, 1, 2, 3) && Col(t.cloud, 0, 255, 128, 0), "table: colour columns 1-3 in front of x y z in columns 4-6");
  o = PointTableOptions();
  o.intensity = 0;
  o.x = 1;
  o.y = 2;
  o.z = 3;
  Check(Parse("0.5 1 2 3\n", o, t) == Result::Ok && Pt(t.cloud, 0, 1, 2, 3) && t.intensity.size() == 1 && t.intensity[0] == 0.5, "table: the intensity in the first column");
}

D8_EXTRA_TEST(Sq19InteropPointTableRefusals) {
  using d8test::Check;
  PointTableOptions o;
  const char* bad[] = {"1 2 3\n/ 4 5 6\n", "1 2 x\n", "1 2 nan\n", "1 2 inf\n", "1 2 1e999\n", "0x10 2 3\n", "--1 2 3\n", "- 2 3\n", "1 2\n", "1 2 3\n4 5\n", "", "# only\n// comments\n\n", "1 2 3e\n", "1 2 +\n"};
  for (const char* text : bad) {
    Sentinel s;
    std::string err;
    Check(Parse(text, o, s.t, &err) == Result::Failed && !err.empty() && s.Untouched(), (std::string("table refused and untouched: ") + text).c_str());
  }
  {
    Sentinel s;
    std::string err;
    o.skip_lines = 1;
    Check(Parse("hdr\n1 2 3\n1 2 x\n", o, s.t, &err) == Result::Failed && err.find("line 3") != std::string::npos && err.find("field 3") != std::string::npos,
          "table: the message names line 3 (skipped lines counted) and field 3");
    o.skip_lines = 0;
  }
  {
    Sentinel s;
    std::string err;
    Check(Parse("1 2 3\n4 5 6\n7 8 9 \n1 2\n", o, s.t, &err) == Result::Failed && err.find("line 4") != std::string::npos, "table: too few fields on line 4 is named");
  }
  struct Bad {
    PointTableOptions o;
    const char* what;
  };
  std::vector<Bad> opts;
  PointTableOptions p;
  p.x = -1;
  opts.push_back({p, "a negative position column"});
  p = PointTableOptions();
  p.y = 0;
  opts.push_back({p, "x and y on one column"});
  p = PointTableOptions();
  p.r = 3;
  opts.push_back({p, "only the red column"});
  p = PointTableOptions();
  p.r = 3;
  p.g = 4;
  p.b = 2;
  opts.push_back({p, "blue on the z column"});
  p = PointTableOptions();
  p.intensity = 1;
  opts.push_back({p, "intensity on the y column"});
  p = PointTableOptions();
  p.r = 3;
  p.g = 4;
  p.b = 5;
  p.intensity = 5;
  opts.push_back({p, "intensity on the blue column"});
  p = PointTableOptions();
  p.r = 3;
  p.g = 4;
  p.b = 5;
  p.intensity = 3;
  opts.push_back({p, "intensity on the red column"});
  p = PointTableOptions();
  p.r = 2;
  p.g = 4;
  p.b = 5;
  opts.push_back({p, "red on the z column"});
  for (int which = 0; which < 3; ++which) {
    p = PointTableOptions();
    p.x = 3;
    p.y = 4;
    p.z = 5;
    (which == 0 ? p.r : which == 1 ? p.g : p.b) = 0;
    opts.push_back({p, which == 0 ? "only the red column, in column 0" : which == 1 ? "only the green column, in column 0" : "only the blue column, in column 0"});
  }
  p = PointTableOptions();
  p.color_scale = 0;
  opts.push_back({p, "scale 0"});
  p = PointTableOptions();
  p.skip_lines = -1;
  opts.push_back({p, "a negative skip_lines"});
  for (const Bad& b : opts) {
    Sentinel s;
    std::string err;
    Check(Parse("1 2 3 4 5 6\n", b.o, s.t, &err) == Result::Failed && !err.empty() && s.Untouched(), (std::string("table: bad options refused: ") + b.what).c_str());
  }
  {
    // a refused colour range: the first point is fine, the second is not: nothing is delivered
    Sentinel s;
    PointTableOptions c;
    c.r = 3;
    c.g = 4;
    c.b = 5;
    Check(Parse("0 0 0 1 2 3\n0 0 0 1 300 3\n", c, s.t) == Result::Failed && s.Untouched(), "table: a colour out of range in the second point delivers nothing");
  }
}

D8_EXTRA_TEST(Sq19InteropLeicaPtsLayouts) {
  using d8test::Check;
  PointTable t;
  Check(ParseLeicaPts("3\n1 2 3\n4 5 6\n7 8 9\n", t) == Result::Ok && t.cloud.PointCount() == 3 && Pt(t.cloud, 2, 7, 8, 9) && t.intensity.empty() && !t.cloud.HasColors() && t.scans == 1,
        "leica: three fields give three points, no intensity, no colour, one scan");
  Check(ParseLeicaPts("2\n1 2 3 -2048\n4 5 6 2047\n", t) == Result::Ok && t.intensity.size() == 2 && t.intensity[0] == -2048 && t.intensity[1] == 2047 && !t.cloud.HasColors(),
        "leica: four fields are x y z i with i kept as written (-2048, 2047)");
  Check(ParseLeicaPts("2\n1 2 3 0.75 \n4 5 6 1e3\n", t) == Result::Ok && t.intensity[0] == 0.75 && t.intensity[1] == 1000.0, "leica: a fractional and an exponent intensity");
  Check(ParseLeicaPts("1\n1 2 3 255 0 128\n", t) == Result::Ok && t.intensity.empty() && t.cloud.HasColors() && Col(t.cloud, 0, 255, 0, 128), "leica: six fields are x y z r g b");
  Check(ParseLeicaPts("2\n1 2 3 10 255 0 128\n4 5 6 20 1 2 3\n", t) == Result::Ok && t.intensity.size() == 2 && t.intensity[0] == 10 && t.intensity[1] == 20 && Col(t.cloud, 0, 255, 0, 128) && Col(t.cloud, 1, 1, 2, 3) &&
                                                                       Pt(t.cloud, 1, 4, 5, 6),
        "leica: seven fields are x y z i r g b");
  Check(ParseLeicaPts("\n\n2\r\n\r\n1 2 3 5\r\n  4 5 6 6  \r\n\r\n", t) == Result::Ok && t.cloud.PointCount() == 2 && t.intensity[1] == 6, "leica: blank lines and CRLF");
  Check(ParseLeicaPts("2\n1 2 3 5\n4 5 6 6\n1\n7 8 9 7\n", t) == Result::Ok && t.scans == 2 && t.cloud.PointCount() == 3 && t.intensity.size() == 3 && Pt(t.cloud, 2, 7, 8, 9) && t.intensity[2] == 7,
        "leica: a second scan is appended and counted");
  Check(ParseLeicaPts("1\n1 2 3\n2\n4 5 6\n7 8 9\n1\n0 0 1", t) == Result::Ok && t.scans == 3 && t.cloud.PointCount() == 4 && Pt(t.cloud, 3, 0, 0, 1), "leica: three scans, no final newline");
  Check(ParseLeicaPts("2\n1 2 3\n4 5 6\n", t) == Result::Ok && t.scans == 1, "leica: a count of 2 and two points is one scan");
}

D8_EXTRA_TEST(Sq19InteropLeicaPtsRefusals) {
  using d8test::Check;
  const char* bad[] = {
      "",                                   // empty text
      "\n \n",                              // blank only
      "1 2 3\n",                            // no count line
      "0\n",                                // count 0
      "-1\n1 2 3\n",                        // negative count
      "2.5\n1 2 3\n4 5 6\n",                // fractional count
      "abc\n1 2 3\n",                       // text count
      "3\n1 2 3\n4 5 6\n",                  // fewer points than declared
      "1\n1 2 3\n4 5 6\n",                  // an extra line that is not a count line
      "1\n1 2 3\n5\n",                      // a second count and no points
      "1\n1 2\n",                           // two fields
      "1\n1 2 3 4 5\n",                     // five fields
      "2\n1 2 3 4\n5 6 7\n",                // layout changes inside a scan
      "1\n1 2 3 256 0 0\n",                 // red 256
      "1\n1 2 3 0 -1 0\n",                  // green -1
      "1\n1 2 3 0 0 1.5\n",                 // blue 1.5
      "1\n1 2 3 nan\n",                     // nan intensity
      "1\n1 2 3 inf\n",                     // infinite intensity
      "1\n1 2 x\n",                         // not a number
      "1\n1 2 +\n",                         // a lone plus sign
      "1\n1 2 3x\n",                        // text after the number
      "1\n1 2 -\n",                         // a lone minus sign
      "1\n1 2 1e999\n",                     // out of range
      "1\n1 2 3\n1\n4 5 6 7\n",             // second scan with another layout
      "1\n1 2 3 4\n1\n4 5 6\n",             // second scan with another layout (the other way)
      "1 2\n1 2 3\n",                       // two tokens on the count line
  };
  for (const char* text : bad) {
    Sentinel s;
    std::string err;
    Check(ParseLeicaPts(text, s.t, &err) == Result::Failed && !err.empty() && s.Untouched(), (std::string("leica refused and untouched: ") + text).c_str());
  }
  Sentinel s;
  std::string err;
  Check(ParseLeicaPts("2\n1 2 3\n4 5 6 7\n", s.t, &err) == Result::Failed && err.find("line 3") != std::string::npos, "leica: a changed field count names line 3");
  Check(ParseLeicaPts("2\n1 2 3\n", s.t, &err) == Result::Failed && err.find("2 points") != std::string::npos, "leica: a short scan names the declared count");
  Check(ParseLeicaPts("\n\nabc\n1 2 3\n", s.t, &err) == Result::Failed && err.find("line 3") != std::string::npos, "leica: a bad count names line 3 (blank lines counted)");
  Check(ParseLeicaPts("1\n1 2 3\n2.5\n1 2 3\n", s.t, &err) == Result::Failed && err.find("line 3") != std::string::npos, "leica: a bad count of a second scan names its line");
  PointTable ok;
  Check(ParseLeicaPts("1\n1 2 3\n", ok) == Result::Ok && ParseLeicaPts("1\n1 2 3 4\n", ok) == Result::Ok && ok.intensity.size() == 1, "leica: the well-formed twins of the refused files load (the damage is the reason)");
}
