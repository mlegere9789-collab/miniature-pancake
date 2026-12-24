#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace dino8::kernel {

// Tables as delimited text (RFC 4180 "comma-separated values", with a choosable delimiter) and the wind-probe table built on it.
//
// Writing (FormatCsv). Every record ends with the line break `line_end` (CR LF by default), also the last one. A field is put in double quotes when it
// contains the delimiter, a double quote, CR or LF; a double quote inside is doubled; any other field is written as it is (blanks are part of a field and are not
// quoted). A record whose only field is empty is written as "" (two quotes), because an empty line is not a record. With `byte_order_mark` the text begins with
// the UTF-8 byte order mark EF BB BF.
//
// Reading (ParseCsv). The text is cut into records at CR LF, LF or a lone CR outside quotes; a last record without a line break is a record; a line break at the
// very end of the text does not start another. A byte order mark at the start is dropped once (`had_byte_order_mark`). A quoted field may hold the delimiter,
// line breaks and doubled quotes. Rows are numbered from 1 by their position in the text (an empty line also takes a number).
// A row is BAD, is listed in `bad` with its number and a reason, and is left out of `rows`, when
//   - a double quote appears inside an unquoted field ("a\"b"),
//   - characters follow the closing quote of a quoted field before the delimiter or the line break,
//   - a quoted field is never closed (the row, and with it the rest of the text, is bad),
//   - the line is empty,
//   - it has a different number of fields from the first row that was not bad (the "header"); the header sets `columns`.
// Every other row is kept, in order, with its number in `row_numbers`. Reading never fails as a whole.
struct CsvOptions {
  char delimiter = ',';
  bool byte_order_mark = false;     // FormatCsv only
  std::string line_end = "\r\n";    // FormatCsv only: "\r\n" or "\n"
};

std::string FormatCsv(const std::vector<std::vector<std::string>>& rows, const CsvOptions& options = {});

struct CsvBadRow {
  size_t row = 0;       // 1-based row number in the text
  std::string reason;
};

struct CsvTable {
  std::vector<std::vector<std::string>> rows;  // the good rows
  std::vector<size_t> row_numbers;             // row_numbers[i] = number in the text of rows[i]
  std::vector<CsvBadRow> bad;
  size_t columns = 0;                          // fields of the first good row; 0 when there is none
  bool had_byte_order_mark = false;
};

CsvTable ParseCsv(const std::string& text, const CsvOptions& options = {});

// One probe of a wind study: where it sits (metres) and the velocity there (metres per second).
struct WindProbe {
  double x = 0, y = 0, z = 0;
  double u = 0, v = 0, w = 0;
};

// The CSV text of probed wind results: header "x,y,z,u,v,w,speed", then one record per probe in the order given. Numbers are the shortest decimal text that reads
// back as the same double, with "." as decimal point whatever the locale. speed = sqrt(u*u + v*v + w*w). Fails (text untouched, message names the probe, 0
// based) for a probe with a number that is not finite.
bool WindProbesToCsv(const std::vector<WindProbe>& probes, std::string& out, std::string* error = nullptr);

}  // namespace dino8::kernel
