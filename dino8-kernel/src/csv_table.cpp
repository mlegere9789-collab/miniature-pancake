#include "dino8/kernel/csv_table.h"

#include <charconv>
#include <cmath>

namespace dino8::kernel {

namespace {

bool NeedsQuotes(const std::string& f, char delimiter) {
  for (char c : f)
    if (c == delimiter || c == '"' || c == '\r' || c == '\n') return true;
  return false;
}

void AppendField(std::string& out, const std::string& f, char delimiter) {
  if (!NeedsQuotes(f, delimiter)) {
    out += f;
    return;
  }
  out += '"';
  for (char c : f) {
    if (c == '"') out += '"';
    out += c;
  }
  out += '"';
}

}  // namespace

std::string FormatCsv(const std::vector<std::vector<std::string>>& rows, const CsvOptions& options) {
  std::string out;
  if (options.byte_order_mark) out += "\xEF\xBB\xBF";
  for (const auto& row : rows) {
    if (row.size() == 1 && row[0].empty()) {
      out += "\"\"";
    } else {
      for (size_t i = 0; i < row.size(); ++i) {
        if (i) out += options.delimiter;
        AppendField(out, row[i], options.delimiter);
      }
    }
    out += options.line_end;
  }
  return out;
}

CsvTable ParseCsv(const std::string& text, const CsvOptions& options) {
  CsvTable t;
  size_t p = 0;
  const size_t n = text.size();
  if (n >= 3 && text.compare(0, 3, "\xEF\xBB\xBF") == 0) {
    t.had_byte_order_mark = true;
    p = 3;
  }
  size_t row_no = 0;
  bool have_header = false;
  while (p < n) {
    ++row_no;
    std::vector<std::string> fields;
    std::string reason;
    bool row_done = false;
    if (text[p] == '\n' || text[p] == '\r') {
      reason = "empty line";
      // consume the line break
      if (text[p] == '\r' && p + 1 < n && text[p + 1] == '\n') p += 2;
      else ++p;
      t.bad.push_back({row_no, reason});
      continue;
    }
    // Read fields until a line break outside quotes or the end of the text.
    while (!row_done) {
      std::string field;
      if (p < n && text[p] == '"') {
        ++p;
        bool closed = false;
        while (p < n) {
          if (text[p] == '"') {
            if (p + 1 < n && text[p + 1] == '"') {
              field += '"';
              p += 2;
            } else {
              ++p;
              closed = true;
              break;
            }
          } else {
            field += text[p++];
          }
        }
        if (!closed) {
          if (reason.empty()) reason = "quoted field is not closed";
          p = n;
          row_done = true;
          break;
        }
        if (p < n && text[p] != options.delimiter && text[p] != '\r' && text[p] != '\n') {
          if (reason.empty()) reason = "characters after the closing quote";
          while (p < n && text[p] != options.delimiter && text[p] != '\r' && text[p] != '\n') ++p;
        }
      } else {
        while (p < n && text[p] != options.delimiter && text[p] != '\r' && text[p] != '\n') {
          if (text[p] == '"' && reason.empty()) reason = "quote inside an unquoted field";
          field += text[p++];
        }
      }
      fields.push_back(std::move(field));
      if (p >= n) {
        row_done = true;
      } else if (text[p] == options.delimiter) {
        ++p;
        if (p >= n) {  // a delimiter at the very end: one more, empty field
          fields.emplace_back();
          row_done = true;
        }
      } else {  // line break
        if (text[p] == '\r' && p + 1 < n && text[p + 1] == '\n') p += 2;
        else ++p;
        row_done = true;
      }
    }
    if (reason.empty() && have_header && fields.size() != t.columns)
      reason = "expected " + std::to_string(t.columns) + " fields, found " + std::to_string(fields.size());
    if (!reason.empty()) {
      t.bad.push_back({row_no, reason});
      continue;
    }
    if (!have_header) {
      have_header = true;
      t.columns = fields.size();
    }
    t.rows.push_back(std::move(fields));
    t.row_numbers.push_back(row_no);
  }
  return t;
}

namespace {

std::string Num(double v) {
  char buf[64];
  const auto r = std::to_chars(buf, buf + sizeof buf, v);
  return std::string(buf, r.ptr);
}

}  // namespace

bool WindProbesToCsv(const std::vector<WindProbe>& probes, std::string& out, std::string* error) {
  std::vector<std::vector<std::string>> rows;
  rows.push_back({"x", "y", "z", "u", "v", "w", "speed"});
  for (size_t i = 0; i < probes.size(); ++i) {
    const WindProbe& q = probes[i];
    if (!std::isfinite(q.x) || !std::isfinite(q.y) || !std::isfinite(q.z) || !std::isfinite(q.u) || !std::isfinite(q.v) || !std::isfinite(q.w)) {
      if (error) *error = "probe " + std::to_string(i) + " has a number that is not finite";
      return false;
    }
    const double speed = std::sqrt(q.u * q.u + q.v * q.v + q.w * q.w);
    rows.push_back({Num(q.x), Num(q.y), Num(q.z), Num(q.u), Num(q.v), Num(q.w), Num(speed)});
  }
  out = FormatCsv(rows);
  return true;
}

}  // namespace dino8::kernel
