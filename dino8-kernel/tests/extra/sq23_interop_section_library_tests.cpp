// SQ23 interop squad: the cross-section library as a table file (section_library.h).
//
// Row D8-GH-KARAMBA-5741: export cross sections with all their properties to a table file that can be read back as a custom library; (b) an edited table is
// loaded again without restarting and its values are what a lookup gives at once.
// -> Sq23InteropSectionTableWrite, Sq23InteropSectionTableReadBack, Sq23InteropSectionLibraryReload
//
// ORACLE. The properties of the sections in the table are checked against the closed forms of the shapes, written out in the test: rectangle b x h: A = b h,
// Ix = b h^3 / 12, Iy = h b^3 / 12, centroid h/2; circle d: A = pi d^2 / 4, I = pi d^4 / 64; rectangular tube b x h, wall t: A = b h - (b - 2t)(h - 2t),
// Ix = (b h^3 - (b - 2t)(h - 2t)^3) / 12. The table text is decoded by a reader written for this test (RFC 4180 fields split at commas, numbers with strtod), and
// one row is written out by hand. Reading back is compared field by field with exact equality (the file holds the shortest text that reads back exactly) and
// with the 1e-9 relative bound of the row.
//
// Clauses: s1 header text, row order, 14 properties per row with the closed-form values for 50 sections of three shapes, a hand-written row; s2 the library's
// read-back equals the written sections exactly (50 x 14 values), lookups by exact name, order of names, byte order mark / LF accepted, every refusal (header
// wrong in 4 ways, empty text, duplicate / empty name, non-number, NaN, infinity, negative area, wrong field count, malformed record) names the row and leaves the
// output alone, writing refuses duplicate / empty / invalid / non-finite; s3 reload: an edited value is what Find returns after Load, an added section is
// found, a removed one is gone, a failed load changes nothing, a header-only table empties the library.
// ============================================================================================================================================
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/section_library.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;

const double kPi = 3.14159265358979323846;

std::vector<std::vector<std::string>> Split(const std::string& text) {  // fields without quotes or line breaks inside: names in this test are plain
  std::vector<std::vector<std::string>> rows;
  size_t p = 0;
  while (p < text.size()) {
    size_t e = text.find("\r\n", p);
    if (e == std::string::npos) e = text.size();
    const std::string line = text.substr(p, e - p);
    std::vector<std::string> f;
    size_t q = 0;
    for (;;) {
      const size_t c = line.find(',', q);
      f.push_back(line.substr(q, c == std::string::npos ? std::string::npos : c - q));
      if (c == std::string::npos) break;
      q = c + 1;
    }
    rows.push_back(f);
    p = e + 2;
  }
  return rows;
}

bool RelEq(double a, double b, double rel) { return std::fabs(a - b) <= rel * std::fmax(std::fabs(a), std::fabs(b)); }

std::vector<LibrarySection> Fifty() {
  std::vector<LibrarySection> v;
  for (int i = 0; i < 20; ++i) v.push_back({"R" + std::to_string(i + 1) + "x", RectSection(0.1 + 0.013 * i, 0.2 + 0.021 * i)});
  for (int i = 0; i < 15; ++i) v.push_back({"C" + std::to_string(i + 1), CircleSection(0.05 + 0.011 * i)});
  for (int i = 0; i < 15; ++i) v.push_back({"B" + std::to_string(i + 1), BoxSection(0.1 + 0.01 * i, 0.15 + 0.012 * i, 0.006 + 0.0003 * i)});
  return v;
}

SectionProps Simple() {
  SectionProps p;
  p.valid = true;
  p.area = 2; p.ybar = 0.5; p.depth = 1; p.width = 2; p.ix = 0.5; p.iy = 0.25; p.zx_top = 1; p.zx_bottom = 1; p.zx = 1; p.zy = 0.25; p.rx = 0.5; p.ry = 0.25; p.plastic_zx = 1.5; p.j = 0;
  return p;
}

const char* kHeaderText = "name,area,ybar,depth,width,ix,iy,zx_top,zx_bottom,zx,zy,rx,ry,plastic_zx,j\r\n";

bool Same(const SectionProps& a, const SectionProps& b) {
  return a.area == b.area && a.ybar == b.ybar && a.depth == b.depth && a.width == b.width && a.ix == b.ix && a.iy == b.iy && a.zx_top == b.zx_top && a.zx_bottom == b.zx_bottom &&
         a.zx == b.zx && a.zy == b.zy && a.rx == b.rx && a.ry == b.ry && a.plastic_zx == b.plastic_zx && a.j == b.j;
}

}  // namespace

D8_EXTRA_TEST(Sq23InteropSectionTableWrite) {
  using d8test::Check;
  std::string out, err;
  // s1: a hand-written row. 2, 0.5, 1, 2, 0.5, 0.25, 1, 1, 1, 0.25, 0.5, 0.25, 1.5, 0 in the column order.
  Check(SectionsToCsv({{"S1", Simple()}}, out, &err) && out == std::string(kHeaderText) + "S1,2,0.5,1,2,0.5,0.25,1,1,1,0.25,0.5,0.25,1.5,0\r\n", "section table: a one-section table is the header and the hand-written row");
  Check(SectionsToCsv({}, out) && out == kHeaderText, "section table: no sections gives the header only");
  // Names with a comma or a quote are quoted (RFC 4180) and still one field.
  SectionProps p = Simple();
  Check(SectionsToCsv({{"HE 200 A, \"custom\"", p}}, out) && out.find("\"HE 200 A, \"\"custom\"\"\",2,") != std::string::npos, "section table: a name with a comma and quotes is quoted");
  // 50 sections of three shapes: decode and compare with the closed forms.
  const std::vector<LibrarySection> secs = Fifty();
  Check(SectionsToCsv(secs, out, &err), "section table: 50 sections are written");
  const auto rows = Split(out);
  Check(rows.size() == 51 && rows[0].size() == 15 && std::string(kHeaderText) == out.substr(0, std::string(kHeaderText).size()), "section table: the header is the 15 column names and 50 rows follow");
  bool order = rows.size() == 51, count = order, values = order, closed = order;
  for (size_t i = 0; order && i < 50; ++i) {
    const auto& r = rows[i + 1];
    if (r.size() != 15) { count = false; continue; }
    if (r[0] != secs[i].name) order = false;
    double v[14];
    for (int k = 0; k < 14; ++k) v[k] = std::strtod(r[static_cast<size_t>(k) + 1].c_str(), nullptr);
    const SectionProps& s = secs[i].props;
    const double want[14] = {s.area, s.ybar, s.depth, s.width, s.ix, s.iy, s.zx_top, s.zx_bottom, s.zx, s.zy, s.rx, s.ry, s.plastic_zx, s.j};
    for (int k = 0; k < 14; ++k)
      if (v[k] != want[k]) values = false;
    // Closed forms of the shapes.
    if (i < 20) {
      const double b = 0.1 + 0.013 * static_cast<double>(i), h = 0.2 + 0.021 * static_cast<double>(i);
      if (!RelEq(v[0], b * h, 1e-12) || !RelEq(v[4], b * h * h * h / 12, 1e-12) || !RelEq(v[5], h * b * b * b / 12, 1e-12) || !RelEq(v[1], h / 2, 1e-12) || !RelEq(v[2], h, 1e-12) || !RelEq(v[3], b, 1e-12)) closed = false;
    } else if (i < 35) {
      const double d = 0.05 + 0.011 * static_cast<double>(i - 20);
      if (!RelEq(v[0], kPi * d * d / 4, 1e-12) || !RelEq(v[4], kPi * std::pow(d, 4) / 64, 1e-12) || !RelEq(v[5], kPi * std::pow(d, 4) / 64, 1e-12)) closed = false;
    } else {
      const double k = static_cast<double>(i - 35);
      const double b = 0.1 + 0.01 * k, h = 0.15 + 0.012 * k, t = 0.006 + 0.0003 * k;
      if (!RelEq(v[0], b * h - (b - 2 * t) * (h - 2 * t), 1e-12) || !RelEq(v[4], (b * h * h * h - (b - 2 * t) * std::pow(h - 2 * t, 3)) / 12, 1e-12)) closed = false;
    }
  }
  Check(order, "section table: the rows are in the order given with their names");
  Check(count, "section table: every row has the name and 14 numbers");
  Check(values, "section table: every number reads back as exactly the double of the section (700 values)");
  Check(closed, "section table: area and second moments equal the closed forms of rectangle, circle and tube within 1e-12");
  // Refusals leave out alone and name the section.
  std::string keep = "keep";
  Check(!SectionsToCsv({{"A", Simple()}, {"A", Simple()}}, keep, &err) && keep == "keep" && err.find("section 1") != std::string::npos, "section table: a duplicate name is refused naming section 1");
  Check(!SectionsToCsv({{"", Simple()}}, keep, &err) && keep == "keep" && err.find("section 0") != std::string::npos, "section table: an empty name is refused");
  Check(!SectionsToCsv({{"a\nb", Simple()}}, keep, &err) && keep == "keep", "section table: a name with a line break is refused");
  SectionProps bad = Simple();
  bad.valid = false;
  Check(!SectionsToCsv({{"A", Simple()}, {"B", bad}}, keep, &err) && keep == "keep" && err.find("section 1") != std::string::npos, "section table: a section that is not valid is refused");
  bad = Simple();
  bad.ix = std::nan("");
  Check(!SectionsToCsv({{"A", bad}}, keep, &err) && keep == "keep" && err.find("ix") != std::string::npos, "section table: a NaN value is refused naming the column");
  bad = Simple();
  bad.j = INFINITY;
  Check(!SectionsToCsv({{"A", bad}}, keep, &err) && err.find("j") != std::string::npos, "section table: an infinite value is refused");
  // Negative zero is written as 0.
  bad = Simple();
  bad.j = -0.0;
  Check(SectionsToCsv({{"A", bad}}, out) && out.find(",1.5,0\r\n") != std::string::npos, "section table: negative zero is written as 0");
}

D8_EXTRA_TEST(Sq23InteropSectionTableReadBack) {
  using d8test::Check;
  const std::vector<LibrarySection> secs = Fifty();
  std::string text, err;
  Check(SectionsToCsv(secs, text), "section read: the table is written");
  std::vector<LibrarySection> back;
  Check(SectionsFromCsv(text, back, &err) && back.size() == 50, "section read: 50 sections are read back");
  bool exact = back.size() == 50, rel = exact, valid = exact;
  for (size_t i = 0; exact && i < 50; ++i) {
    if (back[i].name != secs[i].name || !Same(back[i].props, secs[i].props)) exact = false;
    const SectionProps &a = back[i].props, &b = secs[i].props;
    const double av[3] = {a.area, a.ix, a.zx}, bv[3] = {b.area, b.ix, b.zx};
    for (int k = 0; k < 3; ++k)
      if (!RelEq(av[k], bv[k], 1e-9)) rel = false;
    if (!a.valid) valid = false;
  }
  Check(exact, "section read: names and all 14 properties of the 50 sections read back exactly");
  Check(rel, "section read: area, Ix and Zx are within the 1e-9 relative bound");
  Check(valid, "section read: every section read is valid");
  SectionLibrary lib;
  Check(lib.Load(text, &err) && lib.Size() == 50, "section read: the library loads the 50 sections");
  const SectionProps* c3 = lib.Find("C3");
  Check(c3 && Same(*c3, secs[22].props), "section read: Find(\"C3\") returns the properties of that section");
  Check(lib.Find("c3") == nullptr && lib.Find("C") == nullptr && lib.Find("") == nullptr && lib.Find("R1") == nullptr && lib.Find("R1x") != nullptr, "section read: lookup is by exact name, case-sensitive");
  const auto names = lib.Names();
  Check(names.size() == 50 && names[0] == "R1x" && names[19] == "R20x" && names[20] == "C1" && names[49] == "B15", "section read: names come in table order");
  // Variations of the text that are accepted.
  const std::string with_bom = "\xEF\xBB\xBF" + text;
  Check(SectionsFromCsv(with_bom, back) && back.size() == 50, "section read: a byte order mark is accepted");
  std::string lf;
  for (char c : text)
    if (c != '\r') lf += c;
  Check(SectionsFromCsv(lf, back) && back.size() == 50 && Same(back[0].props, secs[0].props), "section read: LF line ends are accepted");
  Check(SectionsFromCsv(text.substr(0, text.size() - 2), back) && back.size() == 50, "section read: a missing last line end is accepted");
  Check(SectionsFromCsv(std::string(kHeaderText) + "\"A,b\",2,0.5,1,2,0.5,0.25,1,1,1,0.25,0.5,0.25,1.5,0\r\n", back) && back.size() == 1 && back[0].name == "A,b", "section read: a quoted name with a comma is one name");
  Check(SectionsFromCsv(std::string(kHeaderText) + "A,2,0.5,1,2,5e-1,.25,+1,1,1,0.25,0.5,0.25,1.5,0\r\n", back) && back.size() == 1 && back[0].props.ix == 0.5 && back[0].props.iy == 0.25 && back[0].props.zx_top == 1, "section read: 5e-1, .25 and +1 are numbers");
  Check(SectionsFromCsv(kHeaderText, back) && back.empty(), "section read: a header-only table is an empty list");
  // Refusals: each leaves `back` as it was, with a message that names the place.
  back.assign(3, LibrarySection());
  struct Bad { const char* what; std::string text; const char* where; };
  const std::string good_row = "A,2,0.5,1,2,0.5,0.25,1,1,1,0.25,0.5,0.25,1.5,0\r\n";
  const std::vector<Bad> bad = {
      {"an empty text", "", "empty"},
      {"a swapped header", "name,ybar,area,depth,width,ix,iy,zx_top,zx_bottom,zx,zy,rx,ry,plastic_zx,j\r\n" + good_row, "column 2"},
      {"a missing header column", "name,area,ybar,depth,width,ix,iy,zx_top,zx_bottom,zx,zy,rx,ry,plastic_zx\r\n" + good_row, "row 2"},
      {"a header with 2 columns and no rows", "name,area\r\n", "15"},
      {"an extra header column", std::string(kHeaderText).substr(0, std::string(kHeaderText).size() - 2) + ",extra\r\n" + good_row, "row 2"},
      {"a renamed last header column", "name,area,ybar,depth,width,ix,iy,zx_top,zx_bottom,zx,zy,rx,ry,plastic_zx,J\r\n" + good_row, "column 15"},
      {"a duplicate name", std::string(kHeaderText) + good_row + good_row, "row 3"},
      {"an empty name", std::string(kHeaderText) + ",2,0.5,1,2,0.5,0.25,1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"a text number", std::string(kHeaderText) + good_row + "B,two,0.5,1,2,0.5,0.25,1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 3"},
      {"a NaN", std::string(kHeaderText) + "A,nan,0.5,1,2,0.5,0.25,1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"an infinity", std::string(kHeaderText) + "A,2,0.5,1,2,0.5,0.25,1,1,1,0.25,0.5,0.25,1.5,inf\r\n", "row 2"},
      {"an overflowing number", std::string(kHeaderText) + "A,2,0.5,1,2,1e999,0.25,1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"an empty number", std::string(kHeaderText) + "A,2,,1,2,0.5,0.25,1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"a decimal comma", std::string(kHeaderText) + "A,2,0,5,1,2,0.5,0.25,1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"a negative area", std::string(kHeaderText) + "A,-2,0.5,1,2,0.5,0.25,1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"a negative Ix", std::string(kHeaderText) + "A,2,0.5,1,2,-0.5,0.25,1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"a negative Iy", std::string(kHeaderText) + "A,2,0.5,1,2,0.5,-0.25,1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"a negative depth", std::string(kHeaderText) + "A,2,0.5,-1,2,0.5,0.25,1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"a negative width", std::string(kHeaderText) + "A,2,0.5,1,-2,0.5,0.25,1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"too few fields", std::string(kHeaderText) + "A,2,0.5\r\n", "row 2"},
      {"a stray quote", std::string(kHeaderText) + "A\"x,2,0.5,1,2,0.5,0.25,1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"a blank between digits", std::string(kHeaderText) + "A,2 0,0.5,1,2,0.5,0.25,1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"a plus and a minus (in a column that may be negative)", std::string(kHeaderText) + "A,2,0.5,1,2,0.5,0.25,+-1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"a double plus", std::string(kHeaderText) + "A,2,0.5,1,2,0.5,0.25,++1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"a double minus", std::string(kHeaderText) + "A,2,0.5,1,2,0.5,0.25,--1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"a lone sign", std::string(kHeaderText) + "A,2,0.5,1,2,0.5,0.25,-,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"a lone plus", std::string(kHeaderText) + "A,2,0.5,1,2,0.5,0.25,+,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"a minus after a plus after digits", std::string(kHeaderText) + "A,2,0.5,1,2,0.5,0.25,1+-1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
      {"hex", std::string(kHeaderText) + "A,0x10,0.5,1,2,0.5,0.25,1,1,1,0.25,0.5,0.25,1.5,0\r\n", "row 2"},
  };
  for (const Bad& b : bad) {
    err.clear();
    const bool failed = !SectionsFromCsv(b.text, back, &err) && back.size() == 3;
    Check(failed && err.find(b.where) != std::string::npos, (std::string("section read refusal: ") + b.what + " is refused, the message has \"" + b.where + "\", the output is untouched").c_str());
  }
  // Negative values elsewhere (zx_top etc.) are allowed: a section below its axis can have negative moduli in a hand-edited table; control for the checks above.
  Check(SectionsFromCsv(std::string(kHeaderText) + "A,2,0.5,1,2,0.5,0.25,-1,1,1,0.25,0.5,0.25,1.5,0\r\n", back) && back.size() == 1 && back[0].props.zx_top == -1, "section read refusal: control: a negative section modulus is not refused");
  Check(SectionsFromCsv(std::string(kHeaderText) + "A,0,0,0,0,0,0,0,0,0,0,0,0,0,0\r\n", back) && back.size() == 1, "section read refusal: control: zeros are allowed");
}

D8_EXTRA_TEST(Sq23InteropSectionLibraryReload) {
  using d8test::Check;
  std::string text, err;
  std::vector<LibrarySection> v = {{"R1", Simple()}, {"R2", Simple()}, {"R3", Simple()}};
  v[1].props.area = 4;
  SectionsToCsv(v, text);
  SectionLibrary lib;
  Check(lib.Load(text, &err) && lib.Size() == 3 && lib.Find("R2")->area == 4 && lib.Find("R1")->area == 2, "section reload: the first table loads");
  // The "edit": R2's area becomes 7.5, R3 is deleted, R4 is added.
  v[1].props.area = 7.5;
  v.erase(v.begin() + 2);
  v.push_back({"R4", Simple()});
  v[2].props.ix = 0.125;
  std::string edited;
  SectionsToCsv(v, edited);
  Check(lib.Load(edited, &err) && lib.Size() == 3, "section reload: the edited table loads");
  Check(lib.Find("R2") && lib.Find("R2")->area == 7.5, "section reload: the edited area is what Find returns at once");
  Check(lib.Find("R3") == nullptr, "section reload: a removed section is gone");
  Check(lib.Find("R4") && lib.Find("R4")->ix == 0.125 && lib.Find("R1") && lib.Find("R1")->area == 2, "section reload: an added section is found, an untouched one is unchanged");
  const auto names = lib.Names();
  Check(names == (std::vector<std::string>{"R1", "R2", "R4"}), "section reload: the names are the edited table's");
  // A failed load changes nothing.
  err.clear();
  std::string broken = edited;
  broken.replace(broken.find("7.5"), 3, "x");
  Check(!lib.Load(broken, &err) && !err.empty() && lib.Size() == 3 && lib.Find("R2")->area == 7.5 && lib.Find("R4") != nullptr, "section reload: a table with a bad number is refused and the library keeps its values");
  Check(!lib.Load("", &err) && lib.Size() == 3, "section reload: an empty text is refused and the library keeps its values");
  // A header-only table empties the library.
  Check(lib.Load(kHeaderText, &err) && lib.Size() == 0 && lib.Find("R1") == nullptr && lib.Names().empty(), "section reload: a header-only table empties the library");
  // The same text loads again to the same content (a reload is not cumulative).
  Check(lib.Load(text, &err) && lib.Size() == 3 && lib.Find("R2")->area == 4 && lib.Find("R4") == nullptr, "section reload: loading the first table again restores its content and drops R4");
}
