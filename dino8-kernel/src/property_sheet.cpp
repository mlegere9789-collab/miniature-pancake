#include "dino8/kernel/property_sheet.h"

namespace dino8::kernel {
namespace {

bool NeedsQuotes(const std::string& s) {
  if (s.empty()) return false;
  if (s.front() == ' ' || s.back() == ' ' || s.front() == '\t' || s.back() == '\t') return true;
  for (char c : s)
    if (c == ',' || c == '"' || c == '\r' || c == '\n') return true;
  return false;
}

void Cell(std::string& out, const std::string& s) {
  if (!NeedsQuotes(s)) {
    out += s;
    return;
  }
  out += '"';
  for (char c : s) {
    if (c == '"') out += '"';
    out += c;
  }
  out += '"';
}

bool Fail(std::string* error, const std::string& m) {
  if (error) *error = m;
  return false;
}

}  // namespace

std::string WritePropertySheet(const std::string& key_column, const std::vector<std::string>& columns, const std::vector<SheetElement>& elements) {
  std::string out;
  Cell(out, key_column);
  for (const std::string& c : columns) {
    out += ',';
    Cell(out, c);
  }
  out += "\r\n";
  for (const SheetElement& e : elements) {
    Cell(out, e.key);
    for (const std::string& c : columns) {
      out += ',';
      const auto it = e.values.find(c);
      if (it != e.values.end()) Cell(out, it->second);
    }
    out += "\r\n";
  }
  return out;
}

bool ParseCsvTable(const std::string& text, std::vector<std::vector<std::string>>& rows, std::string* error) {
  std::vector<std::vector<std::string>> table;
  size_t i = 0;
  if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) i = 3;
  std::vector<std::string> row;
  std::string cell;
  bool in_quotes = false, after_quote = false, cell_started = false, any_char_in_row = false;
  int row_no = 1;
  auto end_cell = [&]() {
    row.push_back(cell);
    cell.clear();
    in_quotes = after_quote = cell_started = false;
  };
  auto end_row = [&]() {
    if (any_char_in_row) {
      end_cell();
      table.push_back(row);
    }
    row.clear();
    cell.clear();
    in_quotes = after_quote = cell_started = any_char_in_row = false;
    ++row_no;
  };
  for (; i < text.size(); ++i) {
    const char c = text[i];
    if (in_quotes) {
      if (c == '"') {
        if (i + 1 < text.size() && text[i + 1] == '"') {
          cell += '"';
          ++i;
        } else {
          in_quotes = false;
          after_quote = true;
        }
      } else {
        cell += c;
      }
      continue;
    }
    if (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n') continue;
    if (c == '\n') {
      end_row();
      continue;
    }
    any_char_in_row = true;
    if (c == ',') {
      end_cell();
      continue;
    }
    if (after_quote) return Fail(error, "row " + std::to_string(row_no) + ": text after a closing quote");
    if (c == '"') {
      if (cell_started) return Fail(error, "row " + std::to_string(row_no) + ": a quote inside an unquoted cell");
      in_quotes = true;
      cell_started = true;
      continue;
    }
    cell += c;
    cell_started = true;
  }
  if (in_quotes) return Fail(error, "row " + std::to_string(row_no) + ": a quoted cell is not closed");
  end_row();
  if (table.empty()) return Fail(error, "the text holds no rows");
  for (size_t r = 1; r < table.size(); ++r) {
    if (table[r].size() != table[0].size()) return Fail(error, "data row " + std::to_string(r) + " has " + std::to_string(table[r].size()) + " cells, the first row has " + std::to_string(table[0].size()));
  }
  rows = std::move(table);
  return true;
}

bool ImportPropertySheet(const std::string& text, const std::string& key_column, const std::set<std::string>& editable, const std::set<std::string>& read_only,
                         std::vector<SheetElement>& elements, SheetImportReport* report, std::string* error) {
  std::vector<std::vector<std::string>> t;
  if (!ParseCsvTable(text, t, error)) return false;
  const std::vector<std::string>& head = t[0];
  int key_at = -1;
  std::set<std::string> names;
  for (size_t c = 0; c < head.size(); ++c) {
    if (!names.insert(head[c]).second) return Fail(error, "the column '" + head[c] + "' appears twice");
    if (head[c] == key_column) key_at = static_cast<int>(c);
  }
  if (key_at < 0) return Fail(error, "the key column '" + key_column + "' is missing");
  SheetImportReport rep;
  std::set<std::string> keys_seen;
  for (size_t r = 1; r < t.size(); ++r) {
    const std::string& k = t[r][static_cast<size_t>(key_at)];
    if (k.empty()) return Fail(error, "data row " + std::to_string(r) + " has an empty key");
    if (!keys_seen.insert(k).second) return Fail(error, "the key '" + k + "' is in two rows");
  }
  std::vector<SheetElement> work = elements;
  std::map<std::string, size_t> index;
  for (size_t e = 0; e < work.size(); ++e) index.emplace(work[e].key, e);
  for (size_t c = 0; c < head.size(); ++c) {
    if (static_cast<int>(c) == key_at) continue;
    if (!editable.count(head[c]) && !read_only.count(head[c])) rep.unknown_columns.push_back(head[c]);
  }
  rep.rows = static_cast<int>(t.size()) - 1;
  for (size_t r = 1; r < t.size(); ++r) {
    const auto it = index.find(t[r][static_cast<size_t>(key_at)]);
    if (it == index.end()) {
      rep.unmatched_keys.push_back(t[r][static_cast<size_t>(key_at)]);
      continue;
    }
    ++rep.matched_rows;
    SheetElement& el = work[it->second];
    bool changed = false;
    for (size_t c = 0; c < head.size(); ++c) {
      if (static_cast<int>(c) == key_at) continue;
      const std::string& cellv = t[r][c];
      const bool is_edit = editable.count(head[c]) > 0;
      if (!is_edit) {
        if (read_only.count(head[c]) && !cellv.empty()) {
          const auto cur = el.values.find(head[c]);
          if (cur == el.values.end() || cur->second != cellv) ++rep.read_only_conflicts;
        }
        continue;
      }
      if (cellv.empty()) continue;
      const auto cur = el.values.find(head[c]);
      if (cur != el.values.end() && cur->second == cellv) continue;
      el.values[head[c]] = cellv;
      ++rep.changed_cells;
      changed = true;
    }
    if (changed) ++rep.updated_elements;
  }
  elements = std::move(work);
  if (report) *report = rep;
  return true;
}

}  // namespace dino8::kernel
