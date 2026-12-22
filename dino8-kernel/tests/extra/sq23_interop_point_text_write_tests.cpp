// SQ23 interop squad: writing point clouds as delimited XYZ text and as Leica-style .pts text (point_text.h: WritePointTable, WriteLeicaPts).
//
// Rows:
//   D8-RHINO-SPLIT-9976   writing XYZ with delimiter and column options
//   -> Sq23InteropXyzWriteDelimitersColumns, Sq23InteropXyzWriteNumbersAndRefusals
//   D8-RHINO-SPLIT-9977   writing the intensity column of PTS (and the other PTS layouts)
//   -> Sq23InteropPtsWriteLayouts
//
// ORACLE. The text of a plain point table is fixed by its definition: one line per point, fields in the order of the column letters, one delimiter between
// fields, "\n" after every line. The expected texts below are written out by hand from that rule (the numbers are chosen so that their decimal text is
// obvious: 0.5, -2, 1.25, 1000). The numbers are checked a second way with a decimal reader (strtod) in a decoder written for this test, which reads the
// library's text back to the double (exactly) for 300 awkward values. A .pts scan is the count line and then x y z [i] [r g b] lines.
// The library's own parser is not used here.
//
// Clauses (9976): w1 each delimiter (space, comma, semicolon, tab) gives the hand-derived text; w2 the column letters set the order (ZYX, YXZ) and a subset with
//   intensity / colour in any order; w3 the header line holds the letters with the delimiter; w4 decimals gives that many digits (rounded, negative zero never
//   printed, 0 digits has no point); w5 shortest text reads back exactly (300 values, 0.1, 1e-7, 1e20, -0 as 0); the colour scale maps byte * scale / 255; w6
//   refusals leave `out` alone and say why: unknown letter, repeated letter, missing X/Y/Z, I without intensity, I with the wrong count, partial RGB, RGB
//   without colours, bad delimiter, decimals out of range, non-finite value (names the point), empty table, colour scale not positive.
// (9977): p1 count line plus the four layouts (3, 4, 6, 7 fields) with hand texts; p2 integer colours 0..255 in the colour layouts; p3 numbers read back; p4
//   refusals: intensity without values, colours without colours, empty table.
// ============================================================================================================================================
#include <array>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/point_text.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;

PointTable Make(std::initializer_list<std::array<double, 3>> pts, std::vector<double> intensity = {}, std::vector<std::array<int, 3>> colors = {}) {
  PointTable t;
  for (const auto& p : pts) t.cloud.AppendPoint(Point3d(p[0], p[1], p[2]));
  t.intensity = std::move(intensity);
  if (!colors.empty()) {
    std::vector<ON_Color> c;
    for (const auto& k : colors) c.push_back(ON_Color(k[0], k[1], k[2]));
    t.cloud.SetColors(c);
  }
  return t;
}

std::string W(const PointTable& t, const PointTableWriteOptions& o, bool* ok = nullptr, std::string* err = nullptr) {
  std::string out = "<untouched>";
  const Result r = WritePointTable(t, o, out, err);
  if (ok) *ok = (r == Result::Ok);
  return out;
}

PointTableWriteOptions Opt(char d, const std::string& cols) {
  PointTableWriteOptions o;
  o.delimiter = d;
  o.columns = cols;
  return o;
}

// Independent decoder: lines cut at '\n', fields at the delimiter, numbers with strtod. Returns false on any malformed line.
bool Decode(const std::string& text, char d, std::vector<std::vector<double>>& rows) {
  rows.clear();
  size_t p = 0;
  while (p < text.size()) {
    const size_t e = text.find('\n', p);
    if (e == std::string::npos) return false;  // every line ends with "\n"
    const std::string line = text.substr(p, e - p);
    std::vector<double> row;
    size_t q = 0;
    for (;;) {
      const size_t f = line.find(d, q);
      const std::string field = line.substr(q, f == std::string::npos ? std::string::npos : f - q);
      char* end = nullptr;
      const double v = std::strtod(field.c_str(), &end);
      if (field.empty() || end != field.c_str() + field.size()) return false;
      row.push_back(v);
      if (f == std::string::npos) break;
      q = f + 1;
    }
    rows.push_back(row);
    p = e + 1;
  }
  return true;
}

}  // namespace

D8_EXTRA_TEST(Sq23InteropXyzWriteDelimitersColumns) {
  using d8test::Check;
  const PointTable t = Make({{0.5, -2, 1.25}, {1000, 0, -0.125}}, {7, 0.75}, {{255, 0, 51}, {1, 128, 254}});
  // w1: hand-derived. Point 0 = 0.5, -2, 1.25; point 1 = 1000, 0, -0.125.
  Check(W(t, Opt(' ', "XYZ")) == "0.5 -2 1.25\n1000 0 -0.125\n", "xyz write: blank delimiter");
  Check(W(t, Opt(',', "XYZ")) == "0.5,-2,1.25\n1000,0,-0.125\n", "xyz write: comma delimiter");
  Check(W(t, Opt(';', "XYZ")) == "0.5;-2;1.25\n1000;0;-0.125\n", "xyz write: semicolon delimiter");
  Check(W(t, Opt('\t', "XYZ")) == "0.5\t-2\t1.25\n1000\t0\t-0.125\n", "xyz write: tab delimiter");
  PointTableWriteOptions dflt;
  Check(W(t, dflt) == "0.5 -2 1.25\n1000 0 -0.125\n", "xyz write: the defaults are blank-separated X Y Z");
  // w2: the letters set the order.
  Check(W(t, Opt(',', "ZYX")) == "1.25,-2,0.5\n-0.125,0,1000\n", "xyz write: column order ZYX");
  Check(W(t, Opt(',', "YXZ")) == "-2,0.5,1.25\n0,1000,-0.125\n", "xyz write: column order YXZ");
  Check(W(t, Opt(' ', "XYZI")) == "0.5 -2 1.25 7\n1000 0 -0.125 0.75\n", "xyz write: intensity as the fourth column");
  Check(W(t, Opt(' ', "IXYZ")) == "7 0.5 -2 1.25\n0.75 1000 0 -0.125\n", "xyz write: intensity as the first column");
  Check(W(t, Opt(' ', "XYZRGB")) == "0.5 -2 1.25 255 0 51\n1000 0 -0.125 1 128 254\n", "xyz write: colours as 0..255 integers");
  Check(W(t, Opt(' ', "XYZBGR")) == "0.5 -2 1.25 51 0 255\n1000 0 -0.125 254 128 1\n", "xyz write: colour columns in the order B G R");
  Check(W(t, Opt(';', "XYZIRGB")) == "0.5;-2;1.25;7;255;0;51\n1000;0;-0.125;0.75;1;128;254\n", "xyz write: intensity and colours together");
  // w3: header.
  PointTableWriteOptions h = Opt(',', "XYZI");
  h.header = true;
  Check(W(t, h) == "X,Y,Z,I\n0.5,-2,1.25,7\n1000,0,-0.125,0.75\n", "xyz write: header line with the letters and the delimiter");
  h = Opt('\t', "ZYX");
  h.header = true;
  Check(W(t, h) == "Z\tY\tX\n1.25\t-2\t0.5\n-0.125\t0\t1000\n", "xyz write: header follows the column order");
  // w4: decimals.
  const PointTable d = Make({{2.346, -0.0004, 1234.6}, {-2.346, 0.004, 0.5004}});
  PointTableWriteOptions fx = Opt(' ', "XYZ");
  fx.decimals = 2;
  Check(W(d, fx) == "2.35 0.00 1234.60\n-2.35 0.00 0.50\n", "xyz write: two decimals, rounded, negative zero printed as 0.00");
  fx.decimals = 0;
  Check(W(d, fx) == "2 0 1235\n-2 0 1\n", "xyz write: zero decimals has no point and no negative zero");
  fx.decimals = 4;
  Check(W(d, fx) == "2.3460 -0.0004 1234.6000\n-2.3460 0.0040 0.5004\n", "xyz write: four decimals pads with zeros");
  // w5: colour scale. Byte 255 -> 1, byte 0 -> 0, byte 51 -> 51/255 = 0.2.
  PointTableWriteOptions cs = Opt(' ', "XYZRGB");
  cs.color_scale = 1.0;
  Check(W(t, cs).substr(0, 20) == "0.5 -2 1.25 1 0 0.2\n", "xyz write: colour scale 1 writes byte / 255");
  cs.color_scale = 100.0;
  {
    std::vector<std::vector<double>> rows;
    Check(Decode(W(t, cs), ' ', rows) && rows.size() == 2 && rows[1].size() == 6, "xyz write: colour scale 100 decodes");
    if (rows.size() == 2 && rows[1].size() == 6) {
      // byte * 100 / 255: 1 -> 0.392156862745098..., 128 -> 50.19607843137255, 254 -> 99.6078431372549
      Check(std::fabs(rows[1][3] - 100.0 / 255.0) < 1e-12 && std::fabs(rows[1][4] - 12800.0 / 255.0) < 1e-12 && std::fabs(rows[1][5] - 25400.0 / 255.0) < 1e-12,
            "xyz write: colour scale 100 maps byte * 100 / 255");
    }
  }
}

D8_EXTRA_TEST(Sq23InteropXyzWriteNumbersAndRefusals) {
  using d8test::Check;
  // w5: shortest text reads back to the double. 300 values from a mix of magnitudes; a decoder written here reads them.
  PointTable t;
  std::vector<double> vals;
  unsigned s = 99;
  auto lcg = [&]() { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.0; };
  for (int i = 0; i < 300; ++i) {
    const double mag = std::pow(10.0, static_cast<int>(lcg() * 24) - 9);  // 1e-9 .. 1e14
    const double v = (lcg() - 0.5) * 2 * mag;
    vals.push_back(v);
  }
  vals[0] = 0.1; vals[1] = 1e-7; vals[2] = 1e20; vals[3] = -0.0; vals[4] = 123456789.123456789; vals[5] = 5e-324; vals[6] = 1.7976931348623157e308;
  for (size_t i = 0; i + 2 < vals.size(); i += 3) t.cloud.AppendPoint(Point3d(vals[i], vals[i + 1], vals[i + 2]));
  bool ok = false;
  const std::string text = W(t, Opt(',', "XYZ"), &ok);
  std::vector<std::vector<double>> rows;
  Check(ok && Decode(text, ',', rows) && rows.size() == 100, "xyz numbers: 100 lines of three numbers decode");
  bool exact = rows.size() == 100;
  for (size_t i = 0; exact && i < 100; ++i) {
    for (int c = 0; c < 3; ++c)
      if (!(rows[i][static_cast<size_t>(c)] == vals[i * 3 + static_cast<size_t>(c)])) exact = false;
  }
  Check(exact, "xyz numbers: every number reads back as exactly the same double");
  Check(text.find("inf") == std::string::npos && text.find("nan") == std::string::npos && text.find("-0,") == std::string::npos && text.find("-0\n") == std::string::npos,
        "xyz numbers: no inf, nan or negative zero in the text");
  Check(W(Make({{0.1, 1e-7, 1e20}}), Opt(' ', "XYZ")) == "0.1 1e-07 1e+20\n", "xyz numbers: 0.1 stays 0.1, a small and a large value use an exponent");
  Check(W(Make({{999999999999999.0, 1e15, -1e15}}), Opt(' ', "XYZ")) == "999999999999999 1e+15 -1e+15\n", "xyz numbers: 15 digits are written in full, 1e15 and above with an exponent");
  Check(W(Make({{-0.0, 0.0, 100000}}), Opt(' ', "XYZ")) == "0 0 100000\n", "xyz numbers: negative zero is 0, 1e5 is written in full");
  Check(W(Make({{0.00001, 0.000001, 123456789012345.0}}), Opt(' ', "XYZ")) == "0.00001 1e-06 123456789012345\n", "xyz numbers: 1e-5 is written plain, 1e-6 with an exponent");

  // w6: refusals. Each leaves out alone and says why.
  const PointTable ok1 = Make({{1, 2, 3}}, {5}, {{1, 2, 3}});
  struct Case { const char* what; PointTable t; PointTableWriteOptions o; const char* kw; };
  std::vector<Case> cases;
  cases.push_back({"an unknown column letter", ok1, Opt(' ', "XYZQ"), "unknown column letter"});
  cases.push_back({"a repeated letter", ok1, Opt(' ', "XYZX"), "twice"});
  cases.push_back({"a missing Z", ok1, Opt(' ', "XY"), "X, Y and Z"});
  cases.push_back({"a missing X", ok1, Opt(' ', "YZI"), "X, Y and Z"});
  cases.push_back({"a missing Y", ok1, Opt(' ', "XZ"), "X, Y and Z"});
  cases.push_back({"only red", ok1, Opt(' ', "XYZR"), "colour columns"});
  cases.push_back({"partial colours", ok1, Opt(' ', "XYZRG"), "colour columns"});
  cases.push_back({"only blue", ok1, Opt(' ', "XYZB"), "colour columns"});
  cases.push_back({"a lower-case letter", ok1, Opt(' ', "xyz"), "unknown column letter"});
  cases.push_back({"intensity without values", Make({{1, 2, 3}}), Opt(' ', "XYZI"), "intensity"});
  cases.push_back({"intensity with the wrong count", Make({{1, 2, 3}, {4, 5, 6}}, {1.0}), Opt(' ', "XYZI"), "intensity"});
  cases.push_back({"intensity with too many values", Make({{1, 2, 3}, {4, 5, 6}}, {1.0, 2.0, 3.0}), Opt(' ', "XYZI"), "intensity"});
  cases.push_back({"colours without colours", Make({{1, 2, 3}}), Opt(' ', "XYZRGB"), "colours"});
  cases.push_back({"a bad delimiter", ok1, Opt('|', "XYZ"), "delimiter"});
  cases.push_back({"decimals too large", ok1, [] { PointTableWriteOptions o; o.decimals = 16; return o; }(), "decimals"});
  cases.push_back({"decimals below -1", ok1, [] { PointTableWriteOptions o; o.decimals = -2; return o; }(), "decimals"});
  cases.push_back({"a zero colour scale", ok1, [] { PointTableWriteOptions o = Opt(' ', "XYZRGB"); o.color_scale = 0; return o; }(), "color_scale"});
  cases.push_back({"a NaN colour scale", ok1, [] { PointTableWriteOptions o = Opt(' ', "XYZRGB"); o.color_scale = std::nan(""); return o; }(), "color_scale"});
  cases.push_back({"an infinite colour scale", ok1, [] { PointTableWriteOptions o = Opt(' ', "XYZRGB"); o.color_scale = INFINITY; return o; }(), "color_scale"});
  cases.push_back({"an empty table", PointTable(), Opt(' ', "XYZ"), "no points"});
  for (const Case& c : cases) {
    std::string out = "keep", err;
    const bool failed = WritePointTable(c.t, c.o, out, &err) == Result::Failed;
    Check(failed && out == "keep" && err.find(c.kw) != std::string::npos, (std::string("xyz refusal: ") + c.what + " is refused with a message that says \"" + c.kw + "\" and `out` untouched").c_str());
  }
  {
    std::string out = "keep", err;
    PointTable nf = Make({{1, 2, 3}, {4, 5, 6}, {7, 8, 9}});
    nf.cloud.SetPointAt(2, Point3d(7, std::nan(""), 9));
    Check(WritePointTable(nf, Opt(' ', "XYZ"), out, &err) == Result::Failed && out == "keep" && err.find('2') != std::string::npos, "xyz refusal: a NaN coordinate in point 2 is refused and the message names point 2");
    PointTable inf = Make({{1, 2, 3}});
    inf.intensity = {INFINITY};
    err.clear();
    Check(WritePointTable(inf, Opt(' ', "XYZI"), out, &err) == Result::Failed && out == "keep" && err.find('0') != std::string::npos, "xyz refusal: an infinite intensity is refused");
  }
  // Controls: the same options on a good table succeed (so the refusals above come from the named fault).
  Check(W(ok1, Opt(' ', "XYZIRGB")) == "1 2 3 5 1 2 3\n", "xyz refusal: control: the full column set on a good table is written");
  Check(W(ok1, Opt(' ', "XYZ"), &ok) == "1 2 3\n" && ok, "xyz refusal: control: a plain table is written");
}

D8_EXTRA_TEST(Sq23InteropPtsWriteLayouts) {
  using d8test::Check;
  const PointTable t = Make({{1, 2, 3}, {-4.5, 0, 6.25}}, {-2048, 0.5}, {{255, 0, 17}, {1, 2, 3}});
  std::string out, err;
  // p1: count line, then the four layouts; each hand-derived.
  Check(WriteLeicaPts(t, false, false, out, &err) == Result::Ok && out == "2\n1 2 3\n-4.5 0 6.25\n", "pts write: layout x y z with the count line");
  Check(WriteLeicaPts(t, true, false, out) == Result::Ok && out == "2\n1 2 3 -2048\n-4.5 0 6.25 0.5\n", "pts write: layout x y z i writes the intensity column");
  Check(WriteLeicaPts(t, false, true, out) == Result::Ok && out == "2\n1 2 3 255 0 17\n-4.5 0 6.25 1 2 3\n", "pts write: layout x y z r g b writes integer colours");
  Check(WriteLeicaPts(t, true, true, out) == Result::Ok && out == "2\n1 2 3 -2048 255 0 17\n-4.5 0 6.25 0.5 1 2 3\n", "pts write: layout x y z i r g b writes both");
  // p3: a bigger scan: the count equals the number of point lines, every line has the layout's field count, and the numbers read back exactly.
  PointTable big;
  std::vector<double> inten;
  std::vector<ON_Color> col;
  std::vector<std::array<double, 3>> pts;
  unsigned s = 7;
  auto lcg = [&]() { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.0; };
  for (int i = 0; i < 250; ++i) {
    const std::array<double, 3> p = {(lcg() - 0.5) * 1000, (lcg() - 0.5) * 1e-3, lcg() * 1e6};
    pts.push_back(p);
    big.cloud.AppendPoint(Point3d(p[0], p[1], p[2]));
    inten.push_back((lcg() - 0.5) * 4096);
    col.push_back(ON_Color(static_cast<int>(lcg() * 255.99), static_cast<int>(lcg() * 255.99), static_cast<int>(lcg() * 255.99)));
  }
  big.intensity = inten;
  big.cloud.SetColors(col);
  Check(WriteLeicaPts(big, true, true, out) == Result::Ok, "pts write: 250 points with intensity and colour are written");
  const size_t nl = out.find('\n');
  Check(nl != std::string::npos && out.substr(0, nl) == "250", "pts write: the first line is the count 250");
  std::vector<std::vector<double>> rows;
  Check(Decode(out.substr(nl + 1), ' ', rows) && rows.size() == 250, "pts write: 250 point lines follow the count");
  bool all = rows.size() == 250;
  for (size_t i = 0; all && i < 250; ++i) {
    if (rows[i].size() != 7) { all = false; break; }
    if (rows[i][0] != pts[i][0] || rows[i][1] != pts[i][1] || rows[i][2] != pts[i][2] || rows[i][3] != inten[i]) all = false;
    // p2: colours are integers 0..255 equal to the cloud's.
    if (rows[i][4] != col[i].Red() || rows[i][5] != col[i].Green() || rows[i][6] != col[i].Blue()) all = false;
    for (int c = 4; c < 7; ++c)
      if (rows[i][static_cast<size_t>(c)] != std::floor(rows[i][static_cast<size_t>(c)]) || rows[i][static_cast<size_t>(c)] < 0 || rows[i][static_cast<size_t>(c)] > 255) all = false;
  }
  Check(all, "pts write: coordinates and intensity read back exactly, colours are the integers of the cloud");
  Check(WriteLeicaPts(big, false, false, out) == Result::Ok && out.substr(out.rfind('\n', out.size() - 2) + 1).find(' ') != std::string::npos, "pts write: control: the plain layout is also written");
  // p4: refusals; out is left alone.
  out = "keep";
  Check(WriteLeicaPts(Make({{1, 2, 3}}), true, false, out, &err) == Result::Failed && out == "keep" && !err.empty(), "pts write: an intensity layout without intensity values is refused");
  err.clear();
  Check(WriteLeicaPts(Make({{1, 2, 3}}), false, true, out, &err) == Result::Failed && out == "keep" && !err.empty(), "pts write: a colour layout without colours is refused");
  err.clear();
  Check(WriteLeicaPts(PointTable(), false, false, out, &err) == Result::Failed && out == "keep" && !err.empty(), "pts write: an empty table is refused");
  Check(WriteLeicaPts(Make({{1, 2, 3}}, {9}), false, false, out) == Result::Ok && out == "1\n1 2 3\n", "pts write: control: intensity values present but not asked for are not written");
  Check(WriteLeicaPts(Make({{1, 2, 3}}, {9}, {{4, 5, 6}}), true, true, out) == Result::Ok && out == "1\n1 2 3 9 4 5 6\n", "pts write: control: one point with every channel");
}
