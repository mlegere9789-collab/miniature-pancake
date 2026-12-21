#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

namespace dino8::kernel {

// Property values of elements as a spreadsheet: exported as a comma-separated-values file (RFC 4180) that a consultant fills in with any spreadsheet
// application, and imported again into the matching elements.
//
// File form. First row: the name of the key column, then the property columns in the order given. Then one row per element in the order given: the element's
// key, then its value for each column (an element that has no value for a column gives an empty cell). Rows end with CR LF (also the last). A cell is put in
// double quotes when it contains a comma, a double quote, CR or LF, or starts or ends with a blank; a quote inside is doubled.
// Reading accepts CR LF or LF row ends, an optional last row end, a leading byte-order mark, quoted cells with embedded commas, quotes and line breaks, and
// skips rows that are completely empty (no characters at all) outside quotes. Every non-empty row must have as many cells as the first row.
struct SheetElement {
  std::string key;                           // identifying value (an id, a GlobalId, a mark)
  std::map<std::string, std::string> values; // property name -> value; missing means undefined
};

std::string WritePropertySheet(const std::string& key_column, const std::vector<std::string>& columns, const std::vector<SheetElement>& elements);

// The table of cells, row by row. False with a message (and the row number) for an unterminated quote, text after a closing quote before the next comma or
// row end, a quote in the middle of an unquoted cell, an empty text and rows of unequal length. `rows` is left unchanged on failure.
bool ParseCsvTable(const std::string& text, std::vector<std::vector<std::string>>& rows, std::string* error = nullptr);

// Import. The sheet's first row must contain `key_column` exactly once; its other cells name properties. Each later row is matched to the element with the
// same key (exact text comparison). For a matched row and each column named in `editable`: an empty cell leaves the value alone, a cell equal to the current
// value changes nothing, any other cell sets the value (the property becomes defined when it was not). Columns not in `editable` are never changed: a cell that
// differs from the current value there is counted in `read_only_conflicts`. Columns that appear in the sheet but in neither `editable` nor `read_only` are
// listed in `unknown_columns` and ignored. Rows whose key matches no element are listed in `unmatched_keys` (in sheet order) and skipped.
// The import is all or nothing: nothing is applied and false is returned (with a message) when the text is not valid CSV, the key column is missing or
// repeated, a row has an empty key, two rows have the same key, or two columns have the same name.
struct SheetImportReport {
  int rows = 0;                        // data rows in the sheet
  int matched_rows = 0;
  int updated_elements = 0;            // elements with at least one changed cell
  int changed_cells = 0;
  int read_only_conflicts = 0;
  std::vector<std::string> unmatched_keys;
  std::vector<std::string> unknown_columns;
};
bool ImportPropertySheet(const std::string& text, const std::string& key_column, const std::set<std::string>& editable, const std::set<std::string>& read_only,
                         std::vector<SheetElement>& elements, SheetImportReport* report = nullptr, std::string* error = nullptr);

}  // namespace dino8::kernel
