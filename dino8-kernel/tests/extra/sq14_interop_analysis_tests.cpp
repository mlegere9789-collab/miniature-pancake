// SQ14 interop squad: analysis results as CSV tables and GeoTIFF grids (analysis_export.h).
//
// Row D8-FORMA-ANALYSIS-0035 (analysis results exported as tables and grids, CSV and GeoTIFF)
//   -> Sq14InteropAnalysisCsvDecoded, Sq14InteropAnalysisGeoTiffDecoded, Sq14InteropAnalysisRefusals
//
// ORACLE. CSV: RFC 4180 (records end in CRLF, fields separated by commas, a field with a comma, double quote, CR or LF is quoted and its quotes doubled,
// the header is the first record), read here by a separate parser written from the RFC grammar. GeoTIFF: TIFF 6.0 (little endian header "II" 42, the first
// IFD offset, 12 byte entries with tag, type, count and a value that is stored in the entry when it fits in 4 bytes and otherwise at an even offset,
// ascending tags, a zero next-IFD offset; baseline tags ImageWidth 256, ImageLength 257, BitsPerSample 258, Compression 259, PhotometricInterpretation 262,
// StripOffsets 273, SamplesPerPixel 277, RowsPerStrip 278, StripByteCounts 279, SampleFormat 339 = 3 for IEEE float) and the GeoTIFF 1.0 tags (ModelPixelScale
// 33550, ModelTiepoint 33922, GeoKeyDirectory 34735 with header 1, 1, 0, key count and keys GTModelType 1024, GTRasterType 1025, ProjectedCSType 3072 or
// GeographicType 2048), plus the GDAL no-data tag 42113. The decoder below reads only the bytes; the expected pixel words are IEEE 754 binary32 patterns
// worked out by hand (1.0 = 0x3F800000, 2.5 = 0x40200000, -3.75 = 0xC0700000, 0 = 0) and the georeference of a pixel centre follows from the tie point and
// pixel scale: x = x0 + (c + 1/2) sx, y = y0 - (r + 1/2) sy.
//
// Clauses:
//  c1 CSV: header and rows, CRLF after every record, fields with comma, quote, CR or LF quoted with doubled quotes, plain fields (spaces, empty, non ASCII)
//     unquoted; a row of another width, no columns or a NUL byte is refused;
//  c2 grid table: header x,y,<name> (the name quoted when needed), one record per cell with data in row order from the top, x and y the cell centre, the
//     value as the shortest text that reads back as the same float, cells with no data left out;
//  g1 GeoTIFF layout: the header, one strip of float32 pixels in row order from the top (NaN for no data), the baseline tags with the values above, the
//     georeference (pixel scale, tie point at pixel (0,0), geokeys for a projected or a geographic EPSG code, raster type pixel-is-area), the no-data tag only
//     when a cell has no data, ascending tags, even offsets, no second IFD;
//  g2 the georeference agrees with the CSV: the centre of every pixel computed from the tags equals the x, y of its CSV record;
//  r1 refused: no cells, a value count that is not columns x rows, a non positive or non finite cell size, a non finite origin, an infinite value, an EPSG
//     code outside 1..32766 (GeoTIFF only), an unwritable path.
// ============================================================================================================================================
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <string>
#include <vector>

#include <unistd.h>

#include "dino8/kernel/analysis_export.h"
#include "test_registry.h"

namespace {

using dino8::kernel::AnalysisGrid;
using dino8::kernel::AnalysisGridToCsv;
using dino8::kernel::SaveAnalysisGeoTiff;
using dino8::kernel::WriteCsv;

std::string TempPath(const std::string& leaf) { return "/tmp/d8_sq14a_" + std::to_string(static_cast<long>(getpid())) + "_" + leaf; }

std::string ReadBytes(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// RFC 4180 reader. ok=false for an unterminated quote, a quote inside an unquoted field, or text after a closing quote.
std::vector<std::vector<std::string>> ParseCsv(const std::string& text, bool& ok) {
  ok = true;
  std::vector<std::vector<std::string>> rows;
  std::vector<std::string> rec;
  std::string field;
  bool quoted = false, any = false, afterQuote = false;
  for (size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (quoted) {
      if (c == '"') {
        if (i + 1 < text.size() && text[i + 1] == '"') {
          field.push_back('"');
          ++i;
        } else {
          quoted = false;
          afterQuote = true;
        }
      } else {
        field.push_back(c);
      }
      continue;
    }
    if (c == '"') {
      if (!field.empty() || afterQuote) ok = false;
      quoted = true;
      any = true;
    } else if (c == ',') {
      rec.push_back(field);
      field.clear();
      afterQuote = false;
      any = true;
    } else if (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n') {
      rec.push_back(field);
      rows.push_back(rec);
      rec.clear();
      field.clear();
      afterQuote = false;
      any = false;
      ++i;
    } else if (afterQuote) {
      ok = false;
    } else {
      field.push_back(c);
      any = true;
    }
  }
  if (quoted) ok = false;
  if (any || !field.empty()) {
    rec.push_back(field);
    rows.push_back(rec);
  }
  return rows;
}

struct Tag {
  int type = 0;
  uint32_t offset = 0;  // where the value bytes are (the entry's own value field when they fit in 4 bytes)
  uint32_t count = 0;
  std::string bytes;  // the value bytes, as stored
};

struct Tiff {
  bool ok = false;
  std::string why;
  std::map<int, Tag> tags;
  std::vector<int> order;
  uint32_t next_ifd = 99;
  size_t size = 0;
  size_t end = 0;  // offset just after the IFD and its next-IFD word
};

uint32_t Rd(const std::string& b, size_t at, int n) {
  uint32_t v = 0;
  for (int i = n - 1; i >= 0; --i) v = (v << 8) | static_cast<unsigned char>(b[at + static_cast<size_t>(i)]);
  return v;
}

Tiff DecodeTiff(const std::string& b) {
  Tiff t;
  t.size = b.size();
  if (b.size() < 8 || b[0] != 'I' || b[1] != 'I' || Rd(b, 2, 2) != 42) {
    t.why = "header";
    return t;
  }
  const size_t ifd = Rd(b, 4, 4);
  if (ifd % 2 != 0 || ifd + 2 > b.size()) {
    t.why = "ifd offset";
    return t;
  }
  const size_t n = Rd(b, ifd, 2);
  if (ifd + 2 + 12 * n + 4 > b.size()) {
    t.why = "ifd size";
    return t;
  }
  for (size_t i = 0; i < n; ++i) {
    const size_t e = ifd + 2 + 12 * i;
    const int tag = static_cast<int>(Rd(b, e, 2));
    Tag g;
    g.type = static_cast<int>(Rd(b, e + 2, 2));
    g.count = Rd(b, e + 4, 4);
    static const std::map<int, int> kSize = {{1, 1}, {2, 1}, {3, 2}, {4, 4}, {5, 8}, {12, 8}};
    const auto sz = kSize.find(g.type);
    if (sz == kSize.end()) {
      t.why = "type";
      return t;
    }
    const size_t total = static_cast<size_t>(sz->second) * g.count;
    size_t at = e + 8;
    g.offset = static_cast<uint32_t>(at);
    if (total > 4) {
      at = Rd(b, e + 8, 4);
      if (at % 2 != 0 || at + total > b.size()) {
        t.why = "value offset";
        return t;
      }
      g.offset = static_cast<uint32_t>(at);
    }
    g.bytes = b.substr(at, total);
    if (!t.order.empty() && tag <= t.order.back()) {
      t.why = "tags not ascending";
      return t;
    }
    t.order.push_back(tag);
    t.tags[tag] = g;
  }
  t.next_ifd = Rd(b, ifd + 2 + 12 * n, 4);
  t.end = ifd + 2 + 12 * n + 4;
  t.ok = true;
  return t;
}

uint32_t Word(const Tiff& t, int tag, size_t index = 0) {
  const auto it = t.tags.find(tag);
  if (it == t.tags.end()) return 0xDEADBEEF;
  const int n = it->second.type == 3 ? 2 : 4;
  if ((index + 1) * static_cast<size_t>(n) > it->second.bytes.size()) return 0xDEADBEEF;
  return Rd(it->second.bytes, index * static_cast<size_t>(n), n);
}

double Dbl(const Tiff& t, int tag, size_t index) {
  const auto it = t.tags.find(tag);
  if (it == t.tags.end() || (index + 1) * 8 > it->second.bytes.size()) return -1e300;
  uint64_t u = 0;
  for (int i = 7; i >= 0; --i) u = (u << 8) | static_cast<unsigned char>(it->second.bytes[index * 8 + static_cast<size_t>(i)]);
  double d;
  std::memcpy(&d, &u, 8);
  return d;
}

float Flt(uint32_t w) {
  float f;
  std::memcpy(&f, &w, 4);
  return f;
}

AnalysisGrid SampleGrid() {
  AnalysisGrid g;
  g.columns = 3;
  g.rows = 2;
  g.origin_x = 500000.0;
  g.origin_y = 4649776.5;
  g.cell_width = 2.5;
  g.cell_height = 4.0;
  const float nan = std::numeric_limits<float>::quiet_NaN();
  g.values = {1.0f, 2.5f, nan, -3.75f, 0.0f, 0.001f};
  g.epsg = 32633;
  g.name = "daylight hours";
  return g;
}

D8_EXTRA_TEST(Sq14InteropAnalysisCsvDecoded) {
  // c1: generic table.
  std::string out;
  std::string err;
  const std::vector<std::string> head = {"id", "note, with comma", "say \"hi\""};
  const std::vector<std::vector<std::string>> rows = {{"1", "plain text", "\"quoted\""}, {"2", "line1\nline2", "a\r\nb"}, {"3", "", " padded "}, {"4", "caf\xC3\xA9 \xE2\x82\xAC", "x,y"}, {"5", "\r", ","}};
  d8test::Check(WriteCsv(head, rows, out, &err), "CSV: a table is written");
  bool ok = false;
  const auto parsed = ParseCsv(out, ok);
  d8test::Check(ok && parsed.size() == 6 && parsed[0] == head, "CSV: the header is the first record, quoted where needed");
  bool same = ok && parsed.size() == 6;
  for (size_t i = 0; same && i < rows.size(); ++i) same = parsed[i + 1] == rows[i];
  d8test::Check(same, "CSV: every field reads back as written (comma, quote, CR, LF, spaces, empty, accented and euro characters)");
  d8test::Check(out.size() >= 2 && out.compare(out.size() - 2, 2, "\r\n") == 0, "CSV: the last record ends with CRLF too");
  const std::string expected = "id,\"note, with comma\",\"say \"\"hi\"\"\"\r\n1,plain text,\"\"\"quoted\"\"\"\r\n2,\"line1\nline2\",\"a\r\nb\"\r\n3,, padded \r\n4,caf\xC3\xA9 \xE2\x82\xAC,\"x,y\"\r\n5,\"\r\",\",\"\r\n";
  d8test::Check(out == expected, "CSV: the bytes are exactly the RFC 4180 form (quotes only on fields with comma, quote, CR or LF; quotes doubled; spaces kept)");
  std::string only;
  d8test::Check(WriteCsv({"a", "b"}, {}, only) && only == "a,b\r\n", "CSV: a header with no rows is one record");
  // refusals
  std::string e1, e2, e3;
  std::string e4, e5;
  d8test::Check(!WriteCsv({"a", "b"}, {{"1"}}, only, &e1) && !e1.empty() && !WriteCsv({"a"}, {{"1", "2"}}, only, &e2) && !e2.empty() && !WriteCsv({}, {}, only, &e3) && !e3.empty() &&
                    !WriteCsv({"a"}, {{std::string("x\0y", 3)}}, only, &e4) && !e4.empty() && !WriteCsv({std::string("a\0", 2)}, {}, only, &e5) && !e5.empty(),
                "CSV: a row wider or narrower than the header, no columns and a NUL byte are refused with a message");
  std::string kept = "kept";
  WriteCsv({"a", "b"}, {{"1"}}, kept);
  d8test::Check(kept == "kept", "CSV: a refused table leaves the output as it was");

  // c2: the grid table.
  const AnalysisGrid g = SampleGrid();
  std::string csv;
  d8test::Check(AnalysisGridToCsv(g, csv, &err), "CSV: a grid is written as a table");
  const auto gp = ParseCsv(csv, ok);
  d8test::Check(ok && gp.size() == 6 && gp[0] == std::vector<std::string>({"x", "y", "daylight hours"}), "CSV: the grid header is x, y and the value name, with one record per cell that has data (5 of 6)");
  // Cell centres: x = 500000 + (c + 1/2) 2.5, y = 4649776.5 - (r + 1/2) 4.
  struct Cell { double x, y; float v; };
  const Cell want[5] = {{500001.25, 4649774.5, 1.0f}, {500003.75, 4649774.5, 2.5f}, {500001.25, 4649770.5, -3.75f}, {500003.75, 4649770.5, 0.0f}, {500006.25, 4649770.5, 0.001f}};
  bool cells = ok && gp.size() == 6;
  for (size_t i = 0; cells && i < 5; ++i) {
    const std::vector<std::string>& rec = gp[i + 1];
    cells = rec.size() == 3 && std::strtod(rec[0].c_str(), nullptr) == want[i].x && std::strtod(rec[1].c_str(), nullptr) == want[i].y && std::strtof(rec[2].c_str(), nullptr) == want[i].v;
  }
  d8test::Check(cells, "CSV: records come from the top row down, left to right; x and y are the cell centres; the value reads back as the same float; the no-data cell is left out");
  d8test::Check(gp.size() == 6 && gp[1][2] == "1" && gp[2][2] == "2.5" && gp[3][2] == "-3.75" && gp[4][2] == "0" && gp[5][2] == "0.001" && gp[1][0] == "500001.25" && gp[5][1] == "4649770.5",
                "CSV: numbers are written in their shortest form (1, 2.5, -3.75, 0, 0.001, 500001.25)");
  AnalysisGrid named = g;
  named.name = "a,\"b\"";
  std::string csv2;
  const std::string wantHead = "x,y,\"a,\"\"b\"\"\"\r\n";
  d8test::Check(AnalysisGridToCsv(named, csv2) && csv2.compare(0, wantHead.size(), wantHead) == 0, "CSV: a value name with a comma and quotes is quoted");
  // A grid of one cell, and a grid with every cell empty (header only).
  AnalysisGrid one;
  one.columns = 1;
  one.rows = 1;
  one.origin_x = -10;
  one.origin_y = 5;
  one.cell_width = 0.5;
  one.cell_height = 0.25;
  one.values = {7.0f};
  std::string c1;
  d8test::Check(AnalysisGridToCsv(one, c1) && c1 == "x,y,value\r\n-9.75,4.875,7\r\n", "CSV: a one cell grid has its centre at (x0 + w/2, y0 - h/2)");
  one.values = {std::numeric_limits<float>::quiet_NaN()};
  d8test::Check(AnalysisGridToCsv(one, c1) && c1 == "x,y,value\r\n", "CSV: a grid without data is the header alone");
  // Wide grid: column order inside a row and the row stride.
  AnalysisGrid wide;
  wide.columns = 4;
  wide.rows = 3;
  wide.origin_x = 0;
  wide.origin_y = 3;
  wide.values.resize(12);
  for (int i = 0; i < 12; ++i) wide.values[static_cast<size_t>(i)] = static_cast<float>(i);
  std::string c3;
  const bool wok = AnalysisGridToCsv(wide, c3);
  const auto wp = ParseCsv(c3, ok);
  bool order = wok && ok && wp.size() == 13;
  for (int i = 0; order && i < 12; ++i) {
    const int r = i / 4, c = i % 4;
    order = std::strtod(wp[static_cast<size_t>(i) + 1][0].c_str(), nullptr) == c + 0.5 && std::strtod(wp[static_cast<size_t>(i) + 1][1].c_str(), nullptr) == 3 - (r + 0.5) && std::strtof(wp[static_cast<size_t>(i) + 1][2].c_str(), nullptr) == static_cast<float>(i);
  }
  d8test::Check(order, "CSV: in a 4 x 3 grid cell (c, r) holds value 4 r + c at x = c + 1/2, y = 3 - r - 1/2");
}

D8_EXTRA_TEST(Sq14InteropAnalysisGeoTiffDecoded) {
  const AnalysisGrid g = SampleGrid();
  const std::string path = TempPath("grid.tif");
  std::string err;
  d8test::Check(SaveAnalysisGeoTiff(path, g, &err), "GeoTIFF: the sample grid is written");
  const std::string bytes = ReadBytes(path);
  const Tiff t = DecodeTiff(bytes);
  d8test::Check(t.ok && t.next_ifd == 0 && t.end == bytes.size(), "GeoTIFF: little endian header 42, an IFD with ascending tags and even offsets, no second IFD, and nothing after the IFD (the file ends with its next-IFD word)");
  if (!t.ok) return;
  d8test::Check(t.order == std::vector<int>({256, 257, 258, 259, 262, 273, 277, 278, 279, 339, 33550, 33922, 34735, 42113}), "GeoTIFF: the tags are the baseline set, SampleFormat, the three GeoTIFF tags and the GDAL no-data tag");
  d8test::Check(Word(t, 256) == 3 && Word(t, 257) == 2 && Word(t, 258) == 32 && Word(t, 259) == 1 && Word(t, 262) == 1 && Word(t, 277) == 1 && Word(t, 278) == 2 && Word(t, 279) == 24 && Word(t, 339) == 3,
                "GeoTIFF: width 3, height 2, 32 bits, no compression, BlackIsZero, one sample, 2 rows per strip, 24 strip bytes, IEEE float samples");
  const std::map<int, int> wantTypes = {{256, 4}, {257, 4}, {258, 3}, {259, 3}, {262, 3}, {273, 4}, {277, 3}, {278, 4}, {279, 4}, {339, 3}, {33550, 12}, {33922, 12}, {34735, 3}, {42113, 2}};
  bool typesOk = t.tags.size() == wantTypes.size();
  for (const auto& kv : wantTypes) typesOk = typesOk && t.tags.count(kv.first) == 1 && t.tags.at(kv.first).type == kv.second;
  d8test::Check(typesOk, "GeoTIFF: the tag types are LONG for sizes and offsets (256, 257, 273, 278, 279), SHORT for bits, compression, photometric, samples, format and the geokeys, DOUBLE for the model tags, ASCII for no-data");
  // The values of the three model tags lie one after the other in the file (3 + 6 doubles, then 16 shorts) without overlap, after the pixel strip.
  d8test::Check(t.tags.at(33550).offset >= Word(t, 273) + 24 && t.tags.at(33550).offset + 24 <= t.tags.at(33922).offset && t.tags.at(33922).offset + 48 <= t.tags.at(34735).offset && t.tags.at(34735).offset + 32 <= bytes.size(),
                "GeoTIFF: the values of ModelPixelScale (24 bytes), ModelTiepoint (48 bytes) and the geokeys (32 bytes) follow the strip one after the other without overlap");
  const uint32_t at = Word(t, 273);
  d8test::Check(at + 24 <= bytes.size() && at % 2 == 0, "GeoTIFF: the strip lies inside the file at an even offset");
  if (at + 24 <= bytes.size()) {
    // Row by row from the top: 1.0, 2.5, NaN / -3.75, 0, 0.001.
    const uint32_t w[6] = {0x3F800000u, 0x40200000u, 0, 0xC0700000u, 0x00000000u, 0};
    bool px = Rd(bytes, at, 4) == w[0] && Rd(bytes, at + 4, 4) == w[1] && std::isnan(Flt(Rd(bytes, at + 8, 4))) && Rd(bytes, at + 12, 4) == w[3] && Rd(bytes, at + 16, 4) == w[4] && Flt(Rd(bytes, at + 20, 4)) == 0.001f;
    d8test::Check(px, "GeoTIFF: the pixels are the float32 words 1.0, 2.5, NaN / -3.75, 0, 0.001 in row order from the top");
  }
  d8test::Check(Dbl(t, 33550, 0) == 2.5 && Dbl(t, 33550, 1) == 4.0 && Dbl(t, 33550, 2) == 0.0 && t.tags.at(33550).count == 3, "GeoTIFF: ModelPixelScale is (2.5, 4, 0)");
  d8test::Check(t.tags.at(33922).count == 6 && Dbl(t, 33922, 0) == 0 && Dbl(t, 33922, 1) == 0 && Dbl(t, 33922, 2) == 0 && Dbl(t, 33922, 3) == 500000.0 && Dbl(t, 33922, 4) == 4649776.5 && Dbl(t, 33922, 5) == 0,
                "GeoTIFF: ModelTiepoint ties pixel (0, 0, 0) to the outer top-left corner (500000, 4649776.5, 0)");
  const uint32_t keys[16] = {1, 1, 0, 3, 1024, 0, 1, 1, 1025, 0, 1, 1, 3072, 0, 1, 32633};
  bool keysOk = t.tags.at(34735).count == 16;
  for (size_t i = 0; keysOk && i < 16; ++i) keysOk = Word(t, 34735, i) == keys[i];
  d8test::Check(keysOk, "GeoTIFF: the geokey directory is version 1.1.0 with 3 keys: projected model, pixel-is-area raster, ProjectedCSType 32633");
  d8test::Check(t.tags.at(42113).count == 4 && t.tags.at(42113).bytes == std::string("nan\0", 4), "GeoTIFF: the no-data tag says nan");
  // g2: the georeference agrees with the CSV.
  std::string csv;
  AnalysisGridToCsv(g, csv);
  bool ok = false;
  const auto rows = ParseCsv(csv, ok);
  size_t k = 1;
  bool agree = ok;
  for (int r = 0; agree && r < 2; ++r) {
    for (int c = 0; agree && c < 3; ++c) {
      const uint32_t word = Rd(bytes, at + 4 * (static_cast<size_t>(r) * 3 + static_cast<size_t>(c)), 4);
      if (std::isnan(Flt(word))) continue;
      const double x = Dbl(t, 33922, 3) + (c + 0.5) * Dbl(t, 33550, 0);
      const double y = Dbl(t, 33922, 4) - (r + 0.5) * Dbl(t, 33550, 1);
      agree = k < rows.size() && std::strtod(rows[k][0].c_str(), nullptr) == x && std::strtod(rows[k][1].c_str(), nullptr) == y && std::strtof(rows[k][2].c_str(), nullptr) == Flt(word);
      ++k;
    }
  }
  d8test::Check(agree && k == rows.size(), "GeoTIFF: the centre and value of every pixel computed from the tie point, pixel scale and strip equal the CSV record of that cell");

  // No no-data cell: no tag, 13 entries. A geographic code. A larger grid.
  AnalysisGrid full = g;
  full.values[2] = 9.0f;
  full.geographic = true;
  full.epsg = 4326;
  const std::string p2 = TempPath("full.tif");
  d8test::Check(SaveAnalysisGeoTiff(p2, full), "GeoTIFF: a grid without empty cells and with a geographic code is written");
  const Tiff t2 = DecodeTiff(ReadBytes(p2));
  d8test::Check(t2.ok && t2.order == std::vector<int>({256, 257, 258, 259, 262, 273, 277, 278, 279, 339, 33550, 33922, 34735}) && Word(t2, 34735, 7) == 2 && Word(t2, 34735, 12) == 2048 && Word(t2, 34735, 15) == 4326 &&
                    Word(t2, 34735, 4) == 1024 && Word(t2, 34735, 8) == 1025 && Word(t2, 34735, 11) == 1,
                "GeoTIFF: with no empty cell there is no no-data tag; a geographic code gives model type 2 and GeographicType (2048) = 4326");
  AnalysisGrid big;
  big.columns = 40;
  big.rows = 30;
  big.origin_x = -122.5;
  big.origin_y = 37.75;
  big.cell_width = 1e-4;
  big.cell_height = 2e-4;
  big.epsg = 4269;
  big.geographic = true;
  big.values.resize(1200);
  for (size_t i = 0; i < 1200; ++i) big.values[i] = static_cast<float>(i) * 0.37f - 100.1f;
  const std::string p3 = TempPath("big.tif");
  d8test::Check(SaveAnalysisGeoTiff(p3, big), "GeoTIFF: a 40 x 30 grid is written");
  const std::string b3 = ReadBytes(p3);
  const Tiff t3 = DecodeTiff(b3);
  bool allPx = t3.ok && Word(t3, 256) == 40 && Word(t3, 257) == 30 && Word(t3, 278) == 30 && Word(t3, 279) == 4800 && Word(t3, 273) + 4800 <= b3.size();
  for (size_t i = 0; allPx && i < 1200; ++i) allPx = Flt(Rd(b3, Word(t3, 273) + 4 * i, 4)) == big.values[i];
  d8test::Check(allPx && Dbl(t3, 33550, 0) == 1e-4 && Dbl(t3, 33550, 1) == 2e-4 && Dbl(t3, 33922, 3) == -122.5 && Dbl(t3, 33922, 4) == 37.75 && Word(t3, 34735, 15) == 4269, "GeoTIFF: all 1200 pixels, the non round cell sizes and the origin are exact");
  // The strip is followed by the model data, all in the file, nothing beyond the last tag value.
  d8test::Check(t3.ok && t3.size == b3.size() && t3.end == b3.size() && Word(t3, 273) == 8 && Flt(Rd(b3, 8, 4)) == -100.1f, "GeoTIFF: the strip follows the 8 byte header, its first word untouched by the IFD offset");
  // A NaN with a payload is written as the canonical quiet NaN; every other bit pattern is kept.
  AnalysisGrid nanGrid;
  nanGrid.columns = 3;
  nanGrid.rows = 1;
  nanGrid.epsg = 3857;
  nanGrid.values.resize(3);
  const uint32_t payloadBits = 0x7FC12345u, negNanBits = 0xFFC00000u, normal = 0x3F800001u;
  std::memcpy(&nanGrid.values[0], &payloadBits, 4);
  std::memcpy(&nanGrid.values[1], &negNanBits, 4);
  std::memcpy(&nanGrid.values[2], &normal, 4);
  const std::string pn = TempPath("nan.tif");
  const bool wroteNan = SaveAnalysisGeoTiff(pn, nanGrid);
  const std::string bn = ReadBytes(pn);
  const Tiff tn = DecodeTiff(bn);
  d8test::Check(wroteNan && tn.ok && Word(tn, 273) + 12 <= bn.size() && Rd(bn, Word(tn, 273), 4) == 0x7FC00000u && Rd(bn, Word(tn, 273) + 4, 4) == 0x7FC00000u && Rd(bn, Word(tn, 273) + 8, 4) == 0x3F800001u && tn.tags.count(42113) == 1,
                "GeoTIFF: every NaN is written as the quiet NaN 0x7FC00000 whatever its payload or sign, the nearest float to 1 is kept, and the no-data tag is present");
}

D8_EXTRA_TEST(Sq14InteropAnalysisRefusals) {
  struct Case {
    const char* what;
    AnalysisGrid grid;
    bool csv_ok;
    bool tiff_ok;
  };
  auto base = [] { return SampleGrid(); };
  std::vector<Case> cases;
  auto add = [&](const char* what, bool csv_ok, bool tiff_ok, const std::function<void(AnalysisGrid&)>& f) {
    AnalysisGrid g = base();
    f(g);
    cases.push_back({what, g, csv_ok, tiff_ok});
  };
  add("the sample", true, true, [](AnalysisGrid&) {});
  add("no columns", false, false, [](AnalysisGrid& g) { g.columns = 0; g.values.clear(); });
  add("no rows", false, false, [](AnalysisGrid& g) { g.rows = 0; g.values.clear(); });
  add("negative columns", false, false, [](AnalysisGrid& g) { g.columns = -3; });
  add("too few values", false, false, [](AnalysisGrid& g) { g.values.pop_back(); });
  add("too many values", false, false, [](AnalysisGrid& g) { g.values.push_back(1.0f); });
  add("cell width zero", false, false, [](AnalysisGrid& g) { g.cell_width = 0; });
  add("cell height negative", false, false, [](AnalysisGrid& g) { g.cell_height = -1; });
  add("cell width nan", false, false, [](AnalysisGrid& g) { g.cell_width = std::nan(""); });
  add("cell height inf", false, false, [](AnalysisGrid& g) { g.cell_height = std::numeric_limits<double>::infinity(); });
  add("origin x nan", false, false, [](AnalysisGrid& g) { g.origin_x = std::nan(""); });
  add("origin y inf", false, false, [](AnalysisGrid& g) { g.origin_y = std::numeric_limits<double>::infinity(); });
  add("a value is +inf", false, false, [](AnalysisGrid& g) { g.values[0] = std::numeric_limits<float>::infinity(); });
  add("a value is -inf", false, false, [](AnalysisGrid& g) { g.values[1] = -std::numeric_limits<float>::infinity(); });
  add("epsg 0", true, false, [](AnalysisGrid& g) { g.epsg = 0; });
  add("epsg negative", true, false, [](AnalysisGrid& g) { g.epsg = -5; });
  add("epsg 32767 (user defined)", true, false, [](AnalysisGrid& g) { g.epsg = 32767; });
  add("epsg 32766", true, true, [](AnalysisGrid& g) { g.epsg = 32766; });
  add("epsg 1", true, true, [](AnalysisGrid& g) { g.epsg = 1; });
  add("all cells empty", true, true, [](AnalysisGrid& g) { for (float& v : g.values) v = std::numeric_limits<float>::quiet_NaN(); });
  add("negative origin and tiny cells", true, true, [](AnalysisGrid& g) { g.origin_x = -1e9; g.origin_y = -1e-9; g.cell_width = 1e-12; g.cell_height = 1e12; });
  int wrong = 0;
  std::string wrongWhat;
  for (const Case& c : cases) {
    std::string e1, e2, csv;
    const bool v = dino8::kernel::ValidateAnalysisGrid(c.grid, &e1);
    const bool a = AnalysisGridToCsv(c.grid, csv, &e1);
    const bool b = SaveAnalysisGeoTiff(TempPath("refuse.tif"), c.grid, &e2);
    if (v != c.csv_ok || a != c.csv_ok || b != c.tiff_ok) {
      ++wrong;
      wrongWhat += std::string(c.what) + "; ";
    }
    if ((!c.csv_ok && e1.empty()) || (!c.tiff_ok && e2.empty())) {
      ++wrong;
      wrongWhat += std::string(c.what) + " (no message); ";
    }
  }
  d8test::Check(wrong == 0, wrongWhat.empty() ? "analysis export: an invalid grid is refused with a message (CSV needs a valid grid, GeoTIFF also an EPSG code in 1..32766), the neighbouring valid ones are written" : wrongWhat.c_str());
  std::string err;
  d8test::Check(!SaveAnalysisGeoTiff("/nonexistent_dir_sq14/x.tif", SampleGrid(), &err) && !err.empty(), "analysis export: an unwritable path fails with a message");
  // A refused grid leaves the output string alone.
  std::string keep = "kept";
  AnalysisGrid bad = SampleGrid();
  bad.columns = 0;
  AnalysisGridToCsv(bad, keep);
  d8test::Check(keep == "kept", "analysis export: a refused grid leaves the CSV output as it was");
}

}  // namespace
