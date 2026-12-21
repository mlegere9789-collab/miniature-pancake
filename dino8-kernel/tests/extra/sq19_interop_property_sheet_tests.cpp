// SQ19 interop squad: element property values exchanged through a spreadsheet file (property_sheet.h).
//
// Row D8-ARCHICAD-IFC-0062 (export the property values of a schedule scheme to a spreadsheet for consultants to fill in, then import the revised values into the
// matching elements) -> Sq19InteropSheetWrite, Sq19InteropSheetParse, Sq19InteropSheetImport, Sq19InteropSheetImportRefusals
//
// ORACLE. RFC 4180 (comma-separated values): rows end with CR LF, a cell holding a comma, a quote or a line break is wrapped in double quotes and a quote inside is
// doubled. The exported text of the test elements is typed out below byte for byte; the parser is checked on hand-written files (the shapes spreadsheet programs
// produce: a byte-order mark, quoted line breaks, LF only, no final row end); the import is checked against a consultant's sheet written by hand whose effect on
// each element is worked out in the comments (what changes, what is the same, what is unknown). Nothing is expected from the output of the code under test.
//
// Clauses:
//  s1 export: the header row is the key column and the columns in order; one row per element in order; an undefined value is an empty cell; CR LF after every
//     row including the last; quoting of cells with a comma, a quote, CR, LF or an edge blank; quote doubling; UTF-8 text unchanged; no elements gives just the header;
//  s2 parse: CR LF and LF row ends, with and without the last row end, a byte-order mark, quoted commas / quotes / line breaks, empty cells, empty rows skipped,
//     a lone CR kept as data; refusals: an unterminated quote, text after a closing quote, a quote inside an unquoted cell, an empty text, a ragged row;
//     the output is left as it was when refused;
//  s3 write then parse gives the same cells for awkward values;
//  s4 import: columns in another order, an extra unknown column, matching by the key text; exactly the three elements W2, W3 and W5 get a fire rating, W5 also a
//     comment; a cell equal to the current value changes nothing (W4); an empty cell changes nothing (W1); a read-only column that differs is counted and not applied;
//     an unmatched key is listed; the report counts; untouched elements are equal to before; an awkward value (comma, quote, line break) arrives exactly;
//     importing the unedited export changes nothing;
//  s5 refusals (nothing is applied): no key column, the key column twice, a column twice, an empty key, a key in two rows, a ragged row, an unterminated quote, an
//     empty text.
// ============================================================================================================================================
#include <string>
#include <vector>

#include "dino8/kernel/property_sheet.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using Table = std::vector<std::vector<std::string>>;

SheetElement El(const std::string& key, std::map<std::string, std::string> values) { return {key, std::move(values)}; }

std::vector<SheetElement> Walls() {
  return {El("W1", {{"Name", "Wall 1"}, {"Area", "12.5"}}),
          El("W2", {{"Name", "Wall 2"}, {"Area", "8"}}),
          El("W3", {{"Name", "Wall 3"}, {"Area", "3"}}),
          El("W4", {{"Name", "Wall 4"}, {"Area", "5"}, {"FireRating", "EI30"}}),
          El("W5", {{"Name", "Wall 5"}, {"Area", "20"}}),
          El("W6", {{"Name", "Wall 6"}, {"Area", "7"}})};
}

bool Equal(const std::vector<SheetElement>& a, const std::vector<SheetElement>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (a[i].key != b[i].key || a[i].values != b[i].values) return false;
  return true;
}

const std::set<std::string> kEditable = {"Name", "FireRating", "Comment"};
const std::set<std::string> kReadOnly = {"Area"};

}  // namespace

D8_EXTRA_TEST(Sq19InteropSheetWrite) {
  using d8test::Check;
  const std::vector<std::string> cols = {"Name", "Area", "FireRating", "Comment"};
  std::vector<SheetElement> w = Walls();
  Check(WritePropertySheet("Key", cols, w) ==
            "Key,Name,Area,FireRating,Comment\r\n"
            "W1,Wall 1,12.5,,\r\n"
            "W2,Wall 2,8,,\r\n"
            "W3,Wall 3,3,,\r\n"
            "W4,Wall 4,5,EI30,\r\n"
            "W5,Wall 5,20,,\r\n"
            "W6,Wall 6,7,,\r\n",
        "write: header, six rows, undefined values empty, CR LF after every row");
  Check(WritePropertySheet("Key", cols, {}) == "Key,Name,Area,FireRating,Comment\r\n", "write: no elements gives the header row only");
  Check(WritePropertySheet("Key", {}, {El("W1", {{"Name", "x"}})}) == "Key\r\nW1\r\n", "write: no columns gives the key alone");
  w[1].values["Comment"] = "He said \"hi\", twice";
  w[2].values["Comment"] = "two\nlines";
  w[4].values["Name"] = " padded";
  w[5].values["Name"] = "ünï, Ω";
  w[0].values["Comment"] = "cr\rhere";
  w[3].values["Comment"] = "trail ";
  w[0].key = "A,1";
  Check(WritePropertySheet("Key", cols, w) ==
            "Key,Name,Area,FireRating,Comment\r\n"
            "\"A,1\",Wall 1,12.5,,\"cr\rhere\"\r\n"
            "W2,Wall 2,8,,\"He said \"\"hi\"\", twice\"\r\n"
            "W3,Wall 3,3,,\"two\nlines\"\r\n"
            "W4,Wall 4,5,EI30,\"trail \"\r\n"
            "W5,\" padded\",20,,\r\n"
            "W6,\"ünï, Ω\",7,,\r\n",
        "write: cells with a comma, quote, line break, CR or an edge blank are quoted and quotes doubled; UTF-8 text is kept");
  Check(WritePropertySheet("Key \"id\"", {"a,b"}, {}) == "\"Key \"\"id\"\"\",\"a,b\"\r\n", "write: the header cells are quoted by the same rule");
  w[0].values["Comment"] = "tab\there";
  Check(WritePropertySheet("Key", {"Comment"}, {w[0]}) == "Key,Comment\r\n\"A,1\",tab\there\r\n", "write: a tab inside a cell is not a reason to quote");
  Check(WritePropertySheet("Key", {"Comment"}, {El("T", {{"Comment", "\tx"}})}) == "Key,Comment\r\nT,\"\tx\"\r\n", "write: a leading tab is quoted like a leading blank");
}

D8_EXTRA_TEST(Sq19InteropSheetParse) {
  using d8test::Check;
  Table t;
  std::string err;
  Check(ParseCsvTable("a,b\r\n1,2\r\n", t, &err) && t == Table{{"a", "b"}, {"1", "2"}}, "parse: CR LF rows with a last row end");
  Check(ParseCsvTable("a,b\n1,2", t) && t == Table{{"a", "b"}, {"1", "2"}}, "parse: LF rows without a last row end");
  Check(ParseCsvTable("\xEF\xBB\xBF" "a,b\r\n1,2\r\n", t) && t == Table{{"a", "b"}, {"1", "2"}}, "parse: a byte-order mark is skipped");
  Check(ParseCsvTable("a,b\r\n\"x,y\",\"say \"\"hi\"\"\"\r\n", t) && t == Table{{"a", "b"}, {"x,y", "say \"hi\""}}, "parse: quoted comma and doubled quotes");
  Check(ParseCsvTable("a,b\r\n\"two\r\nlines\",\"x\ny\"\r\n", t) && t == Table{{"a", "b"}, {"two\r\nlines", "x\ny"}}, "parse: line breaks inside quotes are kept");
  Check(ParseCsvTable("a,b,c\r\n,,\r\n1,,3\r\n", t) && t == Table{{"a", "b", "c"}, {"", "", ""}, {"1", "", "3"}}, "parse: empty cells");
  Check(ParseCsvTable("a\n\n\nb\n\n", t) && t == Table{{"a"}, {"b"}}, "parse: completely empty rows are skipped");
  Check(ParseCsvTable("a,b\n\"\",\"\"\n", t) && t == Table{{"a", "b"}, {"", ""}}, "parse: a row of two quoted empty cells is a row, not an empty line");
  Check(ParseCsvTable("a\n\"\"\n", t) && t == Table{{"a"}, {""}}, "parse: a single quoted empty cell is a row");
  Check(ParseCsvTable("a,b\nx\ry,z\n", t) && t == Table{{"a", "b"}, {"x\ry", "z"}}, "parse: a lone CR is data");
  Check(ParseCsvTable("a, b ,c\n", t) && t == Table{{"a", " b ", "c"}}, "parse: blanks around an unquoted cell are data");
  Check(ParseCsvTable("ünï,Ω\n", t) && t == Table{{"ünï", "Ω"}}, "parse: UTF-8 text");
  Check(ParseCsvTable("a,b\n", t) && t == Table{{"a", "b"}}, "parse: a header row alone");
  // refusals leave the table alone
  const char* bad[] = {"a,b\n\"unclosed,2\n", "a,b\n\"x\"y,2\n", "a,b\nx\"y,2\n", "", "\n\n", "a,b\n1\n", "a,b\n1,2,3\n", "a,b\n\"x\" ,2\n"};
  for (const char* b : bad) {
    Table keep = {{"keep"}};
    std::string e2;
    Check(!ParseCsvTable(b, keep, &e2) && !e2.empty() && keep == Table{{"keep"}}, (std::string("parse refused and untouched: ") + b).c_str());
  }
  Table keep2 = {{"keep"}};
  Check(!ParseCsvTable("a,b\n1\n", keep2, &err) && err.find("row 1") != std::string::npos, "parse: a ragged data row is named");
  Check(!ParseCsvTable("a,b\n1,2\n\"x\"y,2\n", keep2, &err) && err.find("row 3") != std::string::npos, "parse: the line of a bad quote is named");
  // s3 write then parse
  std::vector<SheetElement> w = {El("A,1", {{"Name", "He said \"hi\", twice"}, {"Comment", "two\nlines\r\nand more"}}), El("W 2", {{"Name", " padded "}, {"Comment", ""}}), El("W\"3", {{"Name", "ünï"}, {"Comment", "x"}})};
  const std::string text = WritePropertySheet("Key", {"Name", "Comment"}, w);
  Check(ParseCsvTable(text, t, &err) && t.size() == 4 && t[0] == std::vector<std::string>{"Key", "Name", "Comment"} && t[1] == std::vector<std::string>{"A,1", "He said \"hi\", twice", "two\nlines\r\nand more"} &&
            t[2] == std::vector<std::string>{"W 2", " padded ", ""} && t[3] == std::vector<std::string>{"W\"3", "ünï", "x"},
        "write then parse gives the same cells for awkward values");
}

D8_EXTRA_TEST(Sq19InteropSheetImport) {
  using d8test::Check;
  std::vector<SheetElement> els = Walls();
  const std::vector<SheetElement> before = els;
  // The consultant's file: columns reordered, a column Notes the scheme does not know, Area edited by mistake on W5.
  //   W2: FireRating EI60 (new); Area 8 equals; Comment empty              -> 1 change
  //   W5: FireRating EI90 (new); Comment "hello" (new); Area 21 != 20      -> 2 changes, 1 read-only conflict
  //   W1: FireRating empty                                                 -> none
  //   W4: FireRating EI30 equals the current value                         -> none
  //   W99: not an element                                                  -> unmatched
  //   W3: FireRating EI45 (new)                                            -> 1 change
  const std::string sheet =
      "FireRating,Key,Area,Notes,Comment\r\n"
      "EI60,W2,8,n1,\r\n"
      "EI90,W5,21,n2,hello\r\n"
      ",W1,12.5,,\r\n"
      "EI30,W4,5,,\r\n"
      "EI120,W99,1,,\r\n"
      "EI45,W3,3,,\r\n";
  SheetImportReport rep;
  std::string err;
  Check(ImportPropertySheet(sheet, "Key", kEditable, kReadOnly, els, &rep, &err), "import: the consultant's sheet is accepted");
  Check(rep.rows == 6 && rep.matched_rows == 5 && rep.updated_elements == 3 && rep.changed_cells == 4 && rep.read_only_conflicts == 1, "import: 6 rows, 5 matched, 3 elements updated, 4 cells changed, 1 read-only conflict");
  Check(rep.unmatched_keys == std::vector<std::string>{"W99"} && rep.unknown_columns == std::vector<std::string>{"Notes"}, "import: W99 is unmatched, Notes is an unknown column");
  Check(els[1].values.at("FireRating") == "EI60" && els[2].values.at("FireRating") == "EI45" && els[4].values.at("FireRating") == "EI90" && els[4].values.at("Comment") == "hello",
        "import: W2 gets EI60, W3 EI45, W5 EI90 and the comment");
  Check(els[0].values == before[0].values && els[3].values == before[3].values && els[5].values == before[5].values, "import: W1, W4 and W6 are unchanged");
  Check(els[4].values.at("Area") == "20" && els[1].values.at("Area") == "8", "import: the read-only Area is not applied");
  int with_rating = 0;
  for (const SheetElement& e : els) with_rating += e.values.count("FireRating") ? 1 : 0;
  Check(with_rating == 4, "import: exactly W2, W3, W4 (before) and W5 have a fire rating (three new ones)");
  Check(els[1].values.size() == 3 && els[2].values.size() == 3 && els[4].values.size() == 4 && els[0].values.size() == 2, "import: no other property appeared");
  // the unedited export changes nothing
  els = Walls();
  Check(ImportPropertySheet(WritePropertySheet("Key", {"Name", "Area", "FireRating", "Comment"}, els), "Key", kEditable, kReadOnly, els, &rep) && Equal(els, before) && rep.updated_elements == 0 &&
            rep.changed_cells == 0 && rep.matched_rows == 6 && rep.unmatched_keys.empty() && rep.unknown_columns.empty() && rep.read_only_conflicts == 0,
        "import: the unedited export changes nothing and reports nothing");
  // an awkward value arrives exactly, and a key with a comma
  els = Walls();
  els.push_back(El("A,1", {{"Name", "odd"}}));
  Check(ImportPropertySheet("Key,Comment\r\n\"A,1\",\"He said \"\"hi\"\",\r\ntwice\"\r\nW6,\r\n", "Key", kEditable, kReadOnly, els, &rep) && els.back().values.at("Comment") == "He said \"hi\",\r\ntwice" && rep.changed_cells == 1 &&
            rep.updated_elements == 1 && !els[5].values.count("Comment"),
        "import: a quoted value with a comma, quote and line break arrives exactly; the key may contain a comma; an empty cell defines nothing");
  // keys are compared exactly
  els = Walls();
  Check(ImportPropertySheet("Key,FireRating\nw2,EI60\n W3,EI60\nW4 ,EI60\n", "Key", kEditable, kReadOnly, els, &rep) && rep.matched_rows == 0 && rep.unmatched_keys.size() == 3 && Equal(els, before),
        "import: keys are compared as text (case and blanks count)");
  // a changed name is an edit of an editable column
  els = Walls();
  Check(ImportPropertySheet("Key,Name\nW1,Renamed\nW2,Wall 2\n", "Key", kEditable, kReadOnly, els, &rep) && els[0].values.at("Name") == "Renamed" && rep.updated_elements == 1 && rep.changed_cells == 1,
        "import: an editable column that already has a value can be changed, an equal value cannot");
  // a read-only column for an element that has no value counts as a conflict
  els = Walls();
  els[0].values.erase("Area");
  Check(ImportPropertySheet("Key,Area\nW1,3\nW2,\n", "Key", kEditable, kReadOnly, els, &rep) && rep.read_only_conflicts == 1 && !els[0].values.count("Area"), "import: a value for a read-only column that has none is a conflict and is not applied");
  // an empty editable cell in front of a filled one: the filled one still counts (Comment is empty, FireRating is set)
  els = Walls();
  Check(ImportPropertySheet("Key,Comment,Name,FireRating\nW1,,,EI15\nW2,note,,\n", "Key", kEditable, kReadOnly, els, &rep) && els[0].values.at("FireRating") == "EI15" && !els[0].values.count("Comment") && els[1].values.at("Comment") == "note" &&
            rep.changed_cells == 2 && rep.updated_elements == 2,
        "import: empty editable cells do not stop the cells after them");
  // a sheet with only the key column
  els = Walls();
  Check(ImportPropertySheet("Key\r\nW1\r\n", "Key", kEditable, kReadOnly, els, &rep) && rep.matched_rows == 1 && rep.changed_cells == 0 && Equal(els, before), "import: a sheet with only the key column matches and changes nothing");
  // the report is optional
  els = Walls();
  Check(ImportPropertySheet("Key,FireRating\nW1,EI15\n", "Key", kEditable, kReadOnly, els) && els[0].values.at("FireRating") == "EI15", "import: the report and the message are optional");
}

D8_EXTRA_TEST(Sq19InteropSheetImportRefusals) {
  using d8test::Check;
  const char* bad[] = {"Name,FireRating\nW1,EI60\n",          // no key column
                       "Key,Key,FireRating\nW1,W1,EI60\n",    // key column twice
                       "Key,FireRating,FireRating\nW1,a,b\n", // a column twice
                       "Key,FireRating\n,EI60\n",             // empty key
                       "Key,FireRating\nW1,EI60\nW1,EI90\n",  // a key in two rows
                       "Key,FireRating\nW1\n",                // ragged row
                       "Key,FireRating\nW1,\"EI60\n",         // unterminated quote
                       "",                                     // empty text
                       "Key,FireRating\nW1,EI60\nW2,EI90,extra\n"};
  for (const char* b : bad) {
    std::vector<SheetElement> els = Walls();
    const std::vector<SheetElement> before = els;
    SheetImportReport rep;
    rep.rows = 77;
    std::string err;
    Check(!ImportPropertySheet(b, "Key", kEditable, kReadOnly, els, &rep, &err) && !err.empty() && Equal(els, before) && rep.rows == 77, (std::string("import refused and nothing applied: ") + b).c_str());
  }
  // the well-formed twin of the first refusals is accepted (the damage is the reason)
  std::vector<SheetElement> els = Walls();
  Check(ImportPropertySheet("Key,FireRating\nW1,EI60\nW2,EI90\n", "Key", kEditable, kReadOnly, els) && els[0].values.at("FireRating") == "EI60", "import: the well-formed twin is accepted");
  // a valid first row followed by a bad second row applies nothing of the first
  els = Walls();
  const std::vector<SheetElement> before = els;
  Check(!ImportPropertySheet("Key,FireRating\nW1,EI60\nW2,\"EI90\n", "Key", kEditable, kReadOnly, els) && Equal(els, before), "import: a bad last row means the good rows before it are not applied either");
  std::string err;
  Check(!ImportPropertySheet("Key,FireRating\nW1,a\nW1,b\n", "Key", kEditable, kReadOnly, els, nullptr, &err) && err.find("W1") != std::string::npos, "import: the repeated key is named");
  Check(!ImportPropertySheet("Id,FireRating\nW1,a\n", "Key", kEditable, kReadOnly, els, nullptr, &err) && err.find("Key") != std::string::npos, "import: the missing key column is named");
}
