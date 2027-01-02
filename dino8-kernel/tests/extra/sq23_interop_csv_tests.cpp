// SQ23 interop squad: delimited text tables (csv_table.h) and the wind-probe table built on them.
//
// Rows:
//   D8-GH-LUNCHBOX-8601   formatting lists into CSV text and parsing it back, RFC 4180 samples, malformed rows reported with their row index
//   -> Sq23InteropCsvFormatMatchesRfc4180, Sq23InteropCsvRoundTrip200Rows, Sq23InteropCsvMalformedRowsReported
//   D8-GH-EDDY3D-5582     probed wind results as a CSV with positions, velocity components and speed
//   -> Sq23InteropWindProbesCsv
//
// ORACLE. RFC 4180 section 2 is the grammar: records end with CRLF; a field that holds a comma, a double quote or a line break is enclosed in double quotes
// and each double quote inside is written twice; other fields are written as they are. Three separate things stand in for the code under test:
//  (1) expected texts worked out by hand from that grammar, written next to each case;
//  (2) RefDecode below: a character-at-a-time decoder written for this test (it knows nothing about the library's parser) that reads the library's output;
//  (3) RefEncodeAll: an encoder that puts EVERY field in quotes (also legal RFC 4180 text, and a different encoding from the library's), whose output the
//      library's parser has to read back to the original fields.
// The wind rows use Pythagorean quadruples (a, b, c, d with a^2 + b^2 + c^2 = d^2), whose speed is the integer d, and a decimal reader (strtod) for the
// numbers that were written.
//
// Clauses (LUNCHBOX-8601 a): c1 minimal quoting (comma, quote, CR, LF, and the chosen delimiter; blanks, unicode, tabs left bare), doubled quotes, CRLF after every
//   record including the last, "" for a single empty field, "," for two empty fields, BOM only when asked, a semicolon or tab delimiter quoting itself and not the
//   comma, LF line end option; c2 200 rows of hostile content round trip exactly in every combination of delimiter, BOM and line end; the independent decoder
//   agrees; the parser reads the quote-everything encoding; a BOM at the start is dropped once and reported; c3 separation of unquoted CR LF / LF / CR.
// (b): c4 stray quote in an unquoted field, characters after a closing quote, wrong field count, empty line and an unterminated quote are each reported with the
//   row number, good rows are still returned with their row numbers, the header sets the column count, rows before the unterminated quote survive.
// EDDY3D-5582 (a): c5 header, 100 data rows in order, each number reads back as the same double, speed = sqrt(u^2+v^2+w^2) within 1e-9 and exactly the integer
//   d for the quadruples, a decimal point never a comma, refusal of a non-finite number naming the probe, no data rows for no probes.
// ============================================================================================================================================
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/csv_table.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using Rows = std::vector<std::vector<std::string>>;

// Independent decoder: RFC 4180 as a plain state machine. Accepts CRLF, LF and CR as record ends outside quotes. Returns false for anything not in the grammar.
bool RefDecode(const std::string& s, char delim, Rows& out) {
  out.clear();
  std::vector<std::string> rec;
  std::string cur;
  enum { Start, Unq, Q, QQ } st = Start;
  bool in_record = false;
  size_t i = 0;
  if (s.compare(0, 3, "\xEF\xBB\xBF") == 0) i = 3;
  for (; i < s.size(); ++i) {
    const char c = s[i];
    in_record = true;
    switch (st) {
      case Start:
        if (c == '"') st = Q;
        else if (c == delim) { rec.push_back(cur); cur.clear(); }
        else if (c == '\n' || c == '\r') {
          if (c == '\r' && i + 1 < s.size() && s[i + 1] == '\n') ++i;
          rec.push_back(cur); cur.clear(); out.push_back(rec); rec.clear(); in_record = false;
        } else { cur += c; st = Unq; }
        break;
      case Unq:
        if (c == '"') return false;
        if (c == delim) { rec.push_back(cur); cur.clear(); st = Start; }
        else if (c == '\n' || c == '\r') {
          if (c == '\r' && i + 1 < s.size() && s[i + 1] == '\n') ++i;
          rec.push_back(cur); cur.clear(); out.push_back(rec); rec.clear(); st = Start; in_record = false;
        } else cur += c;
        break;
      case Q:
        if (c == '"') st = QQ; else cur += c;
        break;
      case QQ:
        if (c == '"') { cur += '"'; st = Q; }
        else if (c == delim) { rec.push_back(cur); cur.clear(); st = Start; }
        else if (c == '\n' || c == '\r') {
          if (c == '\r' && i + 1 < s.size() && s[i + 1] == '\n') ++i;
          rec.push_back(cur); cur.clear(); out.push_back(rec); rec.clear(); st = Start; in_record = false;
        } else return false;
        break;
    }
  }
  if (st == Q) return false;
  if (in_record) { rec.push_back(cur); out.push_back(rec); }
  return true;
}

// Independent encoder: every field in quotes, quotes doubled, CRLF after each record.
std::string RefEncodeAll(const Rows& rows, char delim) {
  std::string o;
  for (const auto& r : rows) {
    for (size_t i = 0; i < r.size(); ++i) {
      if (i) o += delim;
      o += '"';
      for (char c : r[i]) { if (c == '"') o += "\"\""; else o += c; }
      o += '"';
    }
    o += "\r\n";
  }
  return o;
}

unsigned Lcg(unsigned& s) { s = s * 1664525u + 1013904223u; return s >> 8; }

}  // namespace

D8_EXTRA_TEST(Sq23InteropCsvFormatMatchesRfc4180) {
  using d8test::Check;
  // c1. Each expected text is derived from the RFC 4180 rules in the comment.
  // a, "b c" (blank is part of the field, no quotes), "d,e" has a comma so it is quoted:
  Check(FormatCsv({{"a", "b c", "d,e"}}) == "a,b c,\"d,e\"\r\n", "csv: a comma quotes the field, a blank does not");
  // 'say "hi"' has quotes: enclosed, each quote doubled. "line1<LF>line2" has LF: quoted. "x<CR><LF>y" has CR LF: quoted.
  Check(FormatCsv({{"say \"hi\"", "line1\nline2", "x\r\ny"}}) == "\"say \"\"hi\"\"\",\"line1\nline2\",\"x\r\ny\"\r\n", "csv: quote, LF and CR LF fields are quoted, quotes doubled");
  Check(FormatCsv({{"cr\rhere"}}) == "\"cr\rhere\"\r\n", "csv: a lone CR quotes the field");
  // A record with one empty field would be an empty line, which is not a record: written as two quotes. Two empty fields are one comma.
  Check(FormatCsv({{""}}) == "\"\"\r\n", "csv: a single empty field is two quotes");
  Check(FormatCsv({{"", ""}}) == ",\r\n", "csv: two empty fields are a comma");
  Check(FormatCsv({{"a", ""}}) == "a,\r\n" && FormatCsv({{"", "a"}}) == ",a\r\n", "csv: an empty field next to another stays empty");
  Check(FormatCsv({{" lead", "trail "}}) == " lead,trail \r\n", "csv: leading and trailing blanks are part of the field and stay bare");
  Check(FormatCsv({{"caf\xC3\xA9", "\xE6\x97\xA5\xE6\x9C\xAC"}}) == "caf\xC3\xA9,\xE6\x97\xA5\xE6\x9C\xAC\r\n", "csv: UTF-8 text is copied byte for byte");
  Check(FormatCsv({{"t\tab"}}) == "t\tab\r\n", "csv: a tab is bare under the comma delimiter");
  Check(FormatCsv({}) == "", "csv: no records is the empty text");
  Check(FormatCsv({{"1"}, {"2"}}) == "1\r\n2\r\n", "csv: every record ends with CR LF, the last too");
  CsvOptions semi;
  semi.delimiter = ';';
  Check(FormatCsv({{"a;b", "c,d"}}, semi) == "\"a;b\";c,d\r\n", "csv: with a semicolon delimiter the semicolon quotes and the comma does not");
  CsvOptions tab;
  tab.delimiter = '\t';
  Check(FormatCsv({{"a\tb", "c,d", "e"}}, tab) == "\"a\tb\"\tc,d\te\r\n", "csv: with a tab delimiter the tab quotes and the comma does not");
  CsvOptions lf;
  lf.line_end = "\n";
  Check(FormatCsv({{"a", "b"}, {"c"}}, lf) == "a,b\nc\n", "csv: the line end option replaces CR LF");
  CsvOptions bom;
  bom.byte_order_mark = true;
  Check(FormatCsv({{"a"}}, bom) == "\xEF\xBB\xBF" "a\r\n", "csv: the byte order mark is written only when asked");
  Check(FormatCsv({{"a"}}).compare(0, 1, "\xEF") != 0, "csv: no byte order mark by default");
  Check(FormatCsv({}, bom) == "\xEF\xBB\xBF", "csv: a byte order mark is written even for no records");
  // The delimiter is quoted by its own value only: a semicolon under comma is bare.
  Check(FormatCsv({{"a;b"}}) == "a;b\r\n", "csv: a semicolon is bare under the comma delimiter");
  // The independent decoder agrees with the hand-derived text.
  Rows dec;
  Check(RefDecode("a,b c,\"d,e\"\r\n", ',', dec) && dec == Rows{{"a", "b c", "d,e"}}, "csv: the reference decoder reads the sample");
  Check(!RefDecode("a\"b\r\n", ',', dec), "csv: the reference decoder rejects a stray quote (negative control for the decoder)");
}

D8_EXTRA_TEST(Sq23InteropCsvRoundTrip200Rows) {
  using d8test::Check;
  // c2. 200 rows of 5 fields over an alphabet made of the awkward characters; a fixed seed makes the table reproducible.
  const std::string alphabet[] = {",", "\"", "\r", "\n", " ", "a", "\xC3\xA9", ";", "\t", "\r\n", "\"\"", "x"};
  const size_t nalpha = sizeof alphabet / sizeof alphabet[0];
  unsigned seed = 12345;
  Rows table;
  for (int r = 0; r < 200; ++r) {
    std::vector<std::string> row;
    for (int c = 0; c < 5; ++c) {
      std::string f;
      const unsigned len = Lcg(seed) % 6;  // 0..5 pieces; 0 gives an empty field
      for (unsigned k = 0; k < len; ++k) f += alphabet[Lcg(seed) % nalpha];
      row.push_back(f);
    }
    table.push_back(row);
  }
  // Make sure the awkward cases are in the table.
  table[0] = {"", "", "", "", ""};
  table[1] = {"\"", "\"\"", ",", "\r\n", "\n"};
  int with_comma = 0, with_quote = 0, with_lf = 0, empty = 0;
  for (const auto& row : table)
    for (const auto& f : row) {
      if (f.find(',') != std::string::npos) ++with_comma;
      if (f.find('"') != std::string::npos) ++with_quote;
      if (f.find('\n') != std::string::npos) ++with_lf;
      if (f.empty()) ++empty;
    }
  Check(with_comma > 100 && with_quote > 100 && with_lf > 100 && empty > 50, "csv: the test table is hostile enough (commas, quotes, line breaks, empty fields)");

  const char delims[] = {',', ';', '\t'};
  const char* line_ends[] = {"\r\n", "\n"};
  int combos = 0, exact = 0, ref_agree = 0, ref_quote_all = 0, bom_ok = 0;
  for (char d : delims)
    for (const char* le : line_ends)
      for (int b = 0; b < 2; ++b) {
        CsvOptions o;
        o.delimiter = d;
        o.line_end = le;
        o.byte_order_mark = b != 0;
        ++combos;
        const std::string text = FormatCsv(table, o);
        const CsvTable t = ParseCsv(text, o);
        if (t.rows == table && t.bad.empty() && t.columns == 5 && t.had_byte_order_mark == (b != 0)) ++exact;
        Rows ref;
        if (RefDecode(text, d, ref) && ref == table) ++ref_agree;
        // The library's parser reads the quote-everything encoding (CRLF, optional BOM).
        const std::string all = std::string(b ? "\xEF\xBB\xBF" : "") + RefEncodeAll(table, d);
        const CsvTable t2 = ParseCsv(all, o);
        if (t2.rows == table && t2.bad.empty()) ++ref_quote_all;
        if (t.row_numbers.size() == table.size() && t.row_numbers.front() == 1 && t.row_numbers.back() == 200) ++bom_ok;
      }
  Check(combos == 12, "csv: 12 combinations of delimiter, line end and byte order mark");
  Check(exact == 12, "csv: parse(format(x)) equals x for all 200 rows in every combination, and the byte order mark is reported");
  Check(ref_agree == 12, "csv: the independent decoder reads the library's text back to the same table in every combination");
  Check(ref_quote_all == 12, "csv: the library's parser reads an independent quote-everything encoding back to the same table");
  Check(bom_ok == 12, "csv: rows are numbered from 1 to 200");

  // Single-column tables with empty fields: [""] must survive (written as two quotes), and so must a first field that starts with U+FEFF when the BOM is written.
  const Rows one = {{""}, {"a"}, {""}, {"b,c"}};
  Check(ParseCsv(FormatCsv(one)).rows == one, "csv: single-column rows with empty fields round trip");
  const Rows feff = {{"\xEF\xBB\xBF" "x", "y"}};
  CsvOptions withbom;
  withbom.byte_order_mark = true;
  Check(ParseCsv(FormatCsv(feff, withbom)).rows == feff, "csv: a field that itself begins with U+FEFF survives when the file starts with a byte order mark");
  // Negative controls: a different table, and damaged text, must not compare equal / must be reported.
  Rows other = table;
  other[7][2] += "!";
  Check(ParseCsv(FormatCsv(other)).rows != table, "csv: control: a table that differs in one field is not equal after the round trip");
  std::string damaged = FormatCsv(table);
  const size_t q = damaged.find('"');
  damaged.erase(q, 1);
  const CsvTable td = ParseCsv(damaged);
  Check(td.rows != table || !td.bad.empty(), "csv: control: text with a quote removed does not read back as the same table silently");
  // c3. Unquoted line breaks: CRLF, LF and CR separate records alike.
  Check(ParseCsv("a,b\r\nc,d\ne,f\rg,h").rows == (Rows{{"a", "b"}, {"c", "d"}, {"e", "f"}, {"g", "h"}}), "csv: CR LF, LF and CR all end a record; the last record needs no line break");
  Check(ParseCsv("a,b\r\n").rows.size() == 1, "csv: a line break at the very end does not start another record");
  Check(ParseCsv("").rows.empty() && ParseCsv("").bad.empty(), "csv: the empty text has no records and nothing bad");
  Check(ParseCsv("\"a\nb\",\"c\"\"d\"\n").rows == (Rows{{"a\nb", "c\"d"}}), "csv: a quoted field may hold a line break and a doubled quote");
  Check(ParseCsv("a,\n").rows == (Rows{{"a", ""}}), "csv: a trailing delimiter makes an empty last field");
  Check(ParseCsv("a,").rows == (Rows{{"a", ""}}), "csv: a trailing delimiter at the end of the text makes an empty last field");
  Check(ParseCsv("\xEF\xBB\xBF\xEF\xBB\xBF" "a").rows == (Rows{{"\xEF\xBB\xBF" "a"}}), "csv: only one byte order mark is dropped");
  CsvOptions semi;
  semi.delimiter = ';';
  Check(ParseCsv("a;b,c\n", semi).rows == (Rows{{"a", "b,c"}}), "csv: with a semicolon delimiter the comma is data");
  Check(ParseCsv("a;b,c\n").rows == (Rows{{"a;b", "c"}}), "csv: with a comma delimiter the semicolon is data");
}

D8_EXTRA_TEST(Sq23InteropCsvMalformedRowsReported) {
  using d8test::Check;
  // c4. A file whose rows 3, 5 and 7 are bad (one of each kind) between good rows. Row numbers count lines of the text, 1 based, from the header.
  const std::string text =
      "id,name,note\r\n"            // row 1: header, 3 fields
      "1,alpha,first\r\n"           // row 2: good
      "2,be\"ta,second\r\n"         // row 3: BAD, a quote inside an unquoted field
      "3,gamma,\"third\"\r\n"       // row 4: good
      "4,\"delta\"x,fourth\r\n"     // row 5: BAD, characters after the closing quote
      "5,epsilon,fifth\r\n"         // row 6: good
      "6,zeta\r\n"                  // row 7: BAD, 2 fields instead of 3
      "7,\"eta\r\nmulti\",seventh\r\n";  // rows 8 and 9 by lines, but ONE row (a quoted line break): row 8
  const CsvTable t = ParseCsv(text);
  Check(t.columns == 3, "csv bad: the header sets the column count to 3");
  Check(t.bad.size() == 3, "csv bad: exactly three bad rows are reported");
  if (t.bad.size() == 3) {
    Check(t.bad[0].row == 3 && t.bad[1].row == 5 && t.bad[2].row == 7, "csv bad: bad rows are reported at row numbers 3, 5 and 7, in order");
    Check(!t.bad[0].reason.empty() && !t.bad[1].reason.empty() && !t.bad[2].reason.empty(), "csv bad: every bad row says why");
    Check(t.bad[0].reason != t.bad[1].reason && t.bad[1].reason != t.bad[2].reason && t.bad[0].reason != t.bad[2].reason, "csv bad: the three kinds have three different reasons");
  }
  if (t.bad.size() == 3) {
    Check(t.bad[0].reason.find("quote inside an unquoted field") != std::string::npos, "csv bad: row 3 says there is a quote inside an unquoted field");
    Check(t.bad[1].reason.find("after the closing quote") != std::string::npos, "csv bad: row 5 says there are characters after the closing quote");
    Check(t.bad[2].reason == "expected 3 fields, found 2", "csv bad: row 7 says it has 2 fields where 3 are expected");
  }
  const Rows good = {{"id", "name", "note"}, {"1", "alpha", "first"}, {"3", "gamma", "third"}, {"5", "epsilon", "fifth"}, {"7", "eta\r\nmulti", "seventh"}};
  Check(t.rows == good, "csv bad: the good rows, including one with a quoted line break, are still parsed");
  const std::vector<size_t> nums = {1, 2, 4, 6, 8};
  Check(t.row_numbers == nums, "csv bad: the good rows carry their row numbers in the text (a quoted line break is one row)");
  // Single-fault controls: each kind alone.
  Check(ParseCsv("a,b\n1,x\"y\n").bad.size() == 1 && ParseCsv("a,b\n1,x\"y\n").bad[0].row == 2, "csv bad: a stray quote alone is bad row 2");
  Check(ParseCsv("a,b\n1,\"x\"y\n").bad.size() == 1 && ParseCsv("a,b\n1,\"x\"y\n").rows.size() == 1, "csv bad: text after a closing quote alone is one bad row");
  Check(ParseCsv("a,b\n1,2,3\n").bad.size() == 1 && ParseCsv("a,b\n1,2,3\n").bad[0].row == 2, "csv bad: too many fields is bad");
  Check(ParseCsv("a,b\n1\n").bad.size() == 1, "csv bad: too few fields is bad");
  Check(ParseCsv("a,b\n1,2\n").bad.empty() && ParseCsv("a,b\n1,2\n").rows.size() == 2, "csv bad: control: a clean file has no bad rows");
  // An empty line is a bad row (an empty record is written as two quotes).
  const CsvTable e = ParseCsv("a,b\r\n\r\n1,2\r\n");
  Check(!e.bad.empty() && !e.bad[0].reason.empty(), "csv bad: an empty line says why it is bad");
  const CsvTable e2 = ParseCsv("a,b\n\n1,2\n\n\n3,4\n");
  Check(e2.bad.size() == 3 && e2.bad[0].row == 2 && e2.bad[1].row == 4 && e2.bad[2].row == 5 && e2.row_numbers == (std::vector<size_t>{1, 3, 6}), "csv bad: empty lines with LF ends are bad rows 2, 4 and 5, each takes a number, the good rows are 1, 3 and 6");
  Check(e.bad.size() == 1 && e.bad[0].row == 2 && e.rows == (Rows{{"a", "b"}, {"1", "2"}}) && e.row_numbers == (std::vector<size_t>{1, 3}), "csv bad: an empty line is bad row 2 and takes a number");
  Check(ParseCsv("\"\"\r\n\"\"\r\n").rows == (Rows{{""}, {""}}) && ParseCsv("\"\"\r\n").bad.empty(), "csv bad: two quotes alone are a good record with one empty field");
  // An unterminated quote swallows the rest of the text: reported once at its row; earlier rows survive.
  const CsvTable u = ParseCsv("a,b\r\n1,2\r\n3,\"never closed\r\n4,5\r\n");
  Check(u.bad.size() == 1 && u.bad[0].reason.find("not closed") != std::string::npos, "csv bad: an unterminated quote says it is not closed");
  Check(u.bad.size() == 1 && u.bad[0].row == 3 && u.rows == (Rows{{"a", "b"}, {"1", "2"}}), "csv bad: an unterminated quote is bad row 3 and the rows before it survive");
  const CsvTable two = ParseCsv("a,b\nx\"y,\"open\n");
  Check(two.bad.size() == 1 && two.bad[0].reason.find("quote inside an unquoted field") != std::string::npos, "csv bad: when a row has two faults the first one found is the reason given");
  // A bad first row does not become the header: the first good row does.
  const CsvTable h = ParseCsv("x\"y,b\r\n1,2\r\n3,4\r\n");
  Check(h.bad.size() == 1 && h.bad[0].row == 1 && h.columns == 2 && h.rows == (Rows{{"1", "2"}, {"3", "4"}}) && h.row_numbers == (std::vector<size_t>{2, 3}), "csv bad: a bad first row is reported and the next good row sets the columns");
  // The byte order mark is not part of the first field and is reported.
  const CsvTable b = ParseCsv("\xEF\xBB\xBF" "id,v\n1,2\n");
  Check(b.had_byte_order_mark && b.rows.size() == 2 && b.rows[0][0] == "id", "csv bad: a byte order mark is dropped and reported");
  Check(!ParseCsv("id,v\n").had_byte_order_mark, "csv bad: control: no byte order mark is reported when there is none");
}

D8_EXTRA_TEST(Sq23InteropWindProbesCsv) {
  using d8test::Check;
  // 100 probes. Probe i takes one of four Pythagorean quadruples (a, b, c, d) scaled by k = 1 + i/4 (so the speed is d*k, exactly representable), with signs
  // varying, and non-integer positions so the numbers need a decimal point: x = 0.5 * i, y = -1.25 * i + 0.1, z = 10 + i / 8.0.
  const int quad[4][4] = {{3, 4, 12, 13}, {2, 3, 6, 7}, {1, 4, 8, 9}, {6, 6, 7, 11}};
  std::vector<WindProbe> probes;
  std::vector<double> want_speed;
  for (int i = 0; i < 100; ++i) {
    const int* q = quad[i % 4];
    const int k = 1 + i / 4;
    WindProbe p;
    p.x = 0.5 * i;
    p.y = -1.25 * i + 0.1;
    p.z = 10 + i / 8.0;
    p.u = (i % 2 ? -1.0 : 1.0) * q[0] * k;
    p.v = (i % 3 ? 1.0 : -1.0) * q[1] * k;
    p.w = (i % 5 ? 1.0 : -1.0) * q[2] * k;
    probes.push_back(p);
    want_speed.push_back(1.0 * q[3] * k);
  }
  std::string csv, err;
  Check(WindProbesToCsv(probes, csv, &err) && err.empty(), "wind csv: 100 probes are written");
  Rows rows;
  Check(RefDecode(csv, ',', rows), "wind csv: the text is valid RFC 4180");
  Check(csv.size() > 2 && csv.compare(csv.size() - 2, 2, "\r\n") == 0, "wind csv: records end with CR LF");
  Check(csv.compare(0, 19, "x,y,z,u,v,w,speed\r\n") == 0, "wind csv: the header is x,y,z,u,v,w,speed");
  Check(rows.size() == 101, "wind csv: one header row and 100 data rows");
  bool shape = rows.size() == 101;
  bool values = shape, speeds = shape, exact_speed = shape, point = shape;
  for (size_t i = 0; shape && i < 100; ++i) {
    const auto& r = rows[i + 1];
    if (r.size() != 7) { shape = false; break; }
    double v[7];
    for (int c = 0; c < 7; ++c) {
      char* end = nullptr;
      v[c] = std::strtod(r[c].c_str(), &end);
      if (end == r[c].c_str() || *end != 0) values = false;
      if (r[c].find(',') != std::string::npos) point = false;
    }
    const WindProbe& p = probes[i];
    if (v[0] != p.x || v[1] != p.y || v[2] != p.z || v[3] != p.u || v[4] != p.v || v[5] != p.w) values = false;
    if (std::fabs(v[6] - std::sqrt(v[3] * v[3] + v[4] * v[4] + v[5] * v[5])) > 1e-9) speeds = false;
    if (v[6] != want_speed[i]) exact_speed = false;
  }
  Check(shape, "wind csv: every data row has 7 fields");
  Check(values, "wind csv: positions and components read back as the same doubles, in probe order");
  Check(speeds, "wind csv: speed equals the square root of the sum of squared components within 1e-9 on every row");
  Check(exact_speed, "wind csv: speed is exactly the integer of the Pythagorean quadruple on every row");
  Check(point, "wind csv: no field holds a comma (decimal point, not decimal comma)");
  Check(rows.size() > 3 && rows[1][0] == "0" && rows[2][0] == "0.5" && rows[3][0] == "1", "wind csv: numbers are written in the shortest form (0, 0.5, 1)");
  // Control: a wrong speed is detected by the same check (speed column of row 1 changed).
  Rows broken = rows;
  broken[1][6] = "14";
  {
    const double u = std::strtod(broken[1][3].c_str(), nullptr), v = std::strtod(broken[1][4].c_str(), nullptr), w = std::strtod(broken[1][5].c_str(), nullptr);
    Check(std::fabs(std::strtod(broken[1][6].c_str(), nullptr) - std::sqrt(u * u + v * v + w * w)) > 1e-9, "wind csv: control: a speed of 14 where the components give 13 is outside 1e-9");
  }
  // Refusals and the empty case.
  std::string keep = "keep", e2;
  std::vector<WindProbe> bad = probes;
  bad[37].w = std::nan("");
  Check(!WindProbesToCsv(bad, keep, &e2) && keep == "keep" && e2.find("37") != std::string::npos, "wind csv: a NaN component refuses the export, names probe 37 and leaves the output alone");
  bad = probes;
  bad[5].x = INFINITY;
  e2.clear();
  Check(!WindProbesToCsv(bad, keep, &e2) && e2.find("5") != std::string::npos, "wind csv: an infinite position is refused too");
  // every one of the six numbers is checked, for NaN and for both infinities, and the message names the probe
  {
    int refused = 0, total = 0;
    for (int field = 0; field < 6; ++field)
      for (double bad_value : {std::nan(""), HUGE_VAL, -HUGE_VAL}) {
        std::vector<WindProbe> one = {probes[0], probes[1]};
        double* f[6] = {&one[1].x, &one[1].y, &one[1].z, &one[1].u, &one[1].v, &one[1].w};
        *f[field] = bad_value;
        std::string o = "keep", e3;
        ++total;
        if (!WindProbesToCsv(one, o, &e3) && o == "keep" && e3.find("probe 1") != std::string::npos) ++refused;
      }
    Check(total == 18 && refused == 18, "wind csv: NaN, +inf and -inf in any of x, y, z, u, v, w refuse the export and name probe 1");
  }
  std::string none;
  Check(WindProbesToCsv({}, none) && none == "x,y,z,u,v,w,speed\r\n", "wind csv: no probes gives the header only");
  Check(WindProbesToCsv(probes, keep) && keep == csv, "wind csv: the same probes give the same text");
}
