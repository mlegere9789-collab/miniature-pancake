// SQ6 cad squad: text and data rules (kernel header cad2d_text.h): wildcard find and replace, comma separated data linked to a table, the output of extracted data, groups,
// the AutoLISP files a customization file loads, and the sheet set file lock. The wildcard matcher is also compared with std::regex on a pseudo-random corpus; everything else is
// worked out on paper from the published format (RFC 4180 for the CSV text) or from the stated rules.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <regex>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_text.h"
#include "test_registry.h"
#ifdef DINO8_TEST_HAS_APP_DRAFTING
#include "script/Lisp.h"
#endif

namespace {

namespace c2 = dino8::kernel::cad2d;
namespace fs = std::filesystem;

std::string Rd(const std::string& p) {
  std::ifstream f(p);
  std::string s((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  return s;
}
void Wr(const std::string& p, const std::string& t) {
  fs::create_directories(fs::path(p).parent_path());
  std::ofstream f(p);
  f << t;
}
std::string TempDir(const char* tag) {
  const fs::path d = fs::temp_directory_path() / (std::string("d8_sq6_cad_") + tag + "_" + std::to_string(static_cast<long long>(std::hash<std::string>()(std::string(tag) + __TIME__))));
  fs::remove_all(d);
  fs::create_directories(d);
  return d.string();
}

// D8-AUTOCAD-TEXT-0070: "Find and Replace must search drawing text by content with wildcard patterns (digit, alpha, non-alphanumeric, any string, single char, negation,
// character sets and ranges) and replace only the characters while leaving formatting and properties untouched."
// Whole-string matches worked out by hand: "A#?" is A, a digit, any character: "A12" yes, "A1" no (two characters needed), "AB2" no. "#" digit, "@" letter, "." a character that is neither
// ("-" and " " yes, "a" and "5" no); "*" any string including empty; "a*c" takes "abc" and "ac" but not "abd"; "?" exactly one character; [abc] one of them; [~abc] none of them; [a-f]
// a range (not case sensitive unless asked: "C" yes, with case matching only "c"); [1-3]# is a digit 1 to 3 then a digit; a leading ~ negates the pattern; the reverse quote takes the
// next character literally (`* matches "*" only). Broken patterns ([abc, a trailing reverse quote, []) match nothing. Searching "ab12cd345": "#" finds the five digits; "@#" finds "b1" and "d3";
// "*#" finds the whole text (it ends in a digit); "AB" finds (0,2) but not when case matters. Replacing: runs [("Pt ", bold), ("12", italic), ("mm", plain)]: "#" -> "7" gives
// "Pt 77mm" with the same three runs and formats; "t #" -> "X" gives "PX2mm": X takes the bold format of the first replaced character, the 2 stays italic; "##" -> "" removes the italic run; "P*m"
// -> "Q" leaves one bold run "Q". No match changes nothing.
D8_EXTRA_TEST(Sq6CadFindReplaceWildcards) {
  using c2::WildMatch;
  d8test::Check(WildMatch("A12", "A#?") && !WildMatch("A1", "A#?") && !WildMatch("AB2", "A#?"), "wildcards: A#? is A, a digit, any character");
  d8test::Check(WildMatch("5", "#") && !WildMatch("a", "#") && !WildMatch("", "#") && WildMatch("a", "@") && !WildMatch("7", "@") && WildMatch("-", ".") && WildMatch(" ", ".") && !WildMatch("a", ".") && !WildMatch("5", "."),
                "wildcards: # digit, @ letter, . neither");
  d8test::Check(WildMatch("", "*") && WildMatch("anything", "*") && WildMatch("abc", "a*c") && WildMatch("ac", "a*c") && !WildMatch("abd", "a*c") && WildMatch("x", "?") && !WildMatch("", "?") && !WildMatch("xy", "?"),
                "wildcards: * any string, ? one character");
  d8test::Check(WildMatch("b", "[abc]") && !WildMatch("d", "[abc]") && WildMatch("d", "[~abc]") && !WildMatch("a", "[~abc]") && WildMatch("C", "[a-f]") && !WildMatch("C", "[a-f]", true) && WildMatch("c", "[a-f]", true) &&
                    WildMatch("25", "[1-3]#") && !WildMatch("45", "[1-3]#"),
                "wildcards: sets, negated sets and ranges, with and without case matching");
  d8test::Check(WildMatch("xyz", "~*a*") && !WildMatch("bar", "~*a*") && WildMatch("*", "`*") && !WildMatch("a", "`*") && WildMatch("A#", "A`#") && !WildMatch("A1", "A`#"), "wildcards: ~ negates the pattern, the reverse quote takes the next character literally");
  d8test::Check(!WildMatch("abc", "[abc") && !WildMatch("abc", "`") && !WildMatch("", "[]") && !WildMatch("a", "[b-a]"), "wildcards: broken patterns match nothing");
  // Differential check against std::regex (case sensitive, so no engine's case folding is involved): each pair is a wildcard pattern and its regular expression written out by hand.
  const std::pair<const char*, const char*> pairs[] = {{"#", "[0-9]"}, {"@", "[A-Za-z]"}, {".", "[^A-Za-z0-9]"}, {"*", ".*"}, {"?", "."}, {"[abc]", "[abc]"}, {"[~abc]", "[^abc]"}, {"[a-f]", "[a-f]"},
                                                       {"`*", "\\*"}, {"A#?", "A[0-9]."}, {"*#@", ".*[0-9][A-Za-z]"}, {"@@*.", "[A-Za-z][A-Za-z].*[^A-Za-z0-9]"}, {"[1-3]#*", "[1-3][0-9].*"}, {"a?b", "a.b"}};
  const std::string alphabet = "abcABC123.- *";
  unsigned seed = 4242;
  int compared = 0;
  bool all_same = true;
  for (int iter = 0; iter < 300 && all_same; ++iter) {
    seed = seed * 1664525u + 1013904223u;
    std::string s;
    const int len = static_cast<int>((seed >> 24) % 6);
    for (int k = 0; k < len; ++k) { seed = seed * 1664525u + 1013904223u; s += alphabet[(seed >> 16) % alphabet.size()]; }
    for (const auto& pr : pairs) {
      const std::regex re(pr.second, std::regex::ECMAScript);  // case sensitive on both sides, so no regex engine's case folding is involved
      all_same = all_same && (c2::WildMatch(s, pr.first, true) == std::regex_match(s, re));
      ++compared;
    }
  }
  d8test::Check(all_same && compared == 300 * 14, "wildcards: the matcher agrees with std::regex on 4200 pattern and text pairs");

  const auto h1 = c2::FindAll("ab12cd345", "#");
  const auto h2 = c2::FindAll("ab12cd345", "@#");
  const auto h3 = c2::FindAll("ab12cd345", "*#");
  d8test::Check(h1.size() == 5 && h1[0] == std::make_pair<size_t, size_t>(2, 1) && h1[4] == std::make_pair<size_t, size_t>(8, 1) && h2.size() == 2 && h2[0] == std::make_pair<size_t, size_t>(1, 2) && h2[1] == std::make_pair<size_t, size_t>(5, 2) &&
                    h3.size() == 1 && h3[0] == std::make_pair<size_t, size_t>(0, 9) && c2::FindAll("ab12", "AB").size() == 1 && c2::FindAll("ab12", "AB", true).empty() && c2::FindAll("ab", "").empty() && c2::FindAll("ab", "~a").empty(),
                "find: # finds the five digits, @# two letter-digit pairs, *# the whole text; case matching, an empty pattern and ~ find nothing more");

  c2::TextFormat bold, ital, plain;
  bold.bold = true;
  ital.italic = true;
  auto make = [&]() { c2::FormattedText t; t.runs = {{"Pt ", bold}, {"12", ital}, {"mm", plain}}; return t; };
  c2::FormattedText t = make();
  int n = c2::ReplaceAll(t, "#", "7");
  d8test::Check(n == 2 && t.Plain() == "Pt 77mm" && t.runs.size() == 3 && t.runs[0].text == "Pt " && t.runs[0].fmt == bold && t.runs[1].text == "77" && t.runs[1].fmt == ital && t.runs[2].text == "mm" && t.runs[2].fmt == plain,
                "replace: each digit becomes 7 and every run keeps its format");
  t = make();
  n = c2::ReplaceAll(t, "t #", "X");
  d8test::Check(n == 1 && t.Plain() == "PX2mm" && t.runs.size() == 3 && t.runs[0].text == "PX" && t.runs[0].fmt == bold && t.runs[1].text == "2" && t.runs[1].fmt == ital && t.runs[2].fmt == plain,
                "replace: a match across two runs puts the new text in the first character's format and leaves the rest alone");
  t = make();
  n = c2::ReplaceAll(t, "##", "");
  d8test::Check(n == 1 && t.Plain() == "Pt mm" && t.runs.size() == 2 && t.runs[0].fmt == bold && t.runs[1].fmt == plain, "replace: removing a whole run leaves the other runs unchanged");
  t = make();
  n = c2::ReplaceAll(t, "P*m", "Q");
  d8test::Check(n == 1 && t.Plain() == "Q" && t.runs.size() == 1 && t.runs[0].fmt == bold, "replace: P*m takes the whole text; the replacement keeps the first character's bold");
  // H7 hardening. Oracle by hand: replacing each of the two digits of "Pt 12mm" by the three characters XYZ gives "Pt XYZXYZmm" ("Pt " + "XYZ" + "XYZ" + "mm");
  // both replacements take the italic format of the digit they replace, so the runs are "Pt " bold, "XYZXYZ" italic, "mm" plain. A replacement longer than the match must not shift the later matches.
  t = make();
  n = c2::ReplaceAll(t, "#", "XYZ");
  d8test::Check(n == 2 && t.Plain() == "Pt XYZXYZmm" && t.runs.size() == 3 && t.runs[0].text == "Pt " && t.runs[1].text == "XYZXYZ" && t.runs[1].fmt == ital && t.runs[2].text == "mm" && t.runs[2].fmt == plain,
                "replace: a replacement longer than the match, applied to two matches, keeps both in place and in the italic run");
  // A set may hold the escaped closing bracket: "[`]a]" is one of "]" or "a".
  // A reversed range makes the whole pattern broken, so even a negated set or a set with another member around it matches nothing: "[~b-a]" does not take "x" and "[b-aq]" does not take "q".
  d8test::Check(!WildMatch("x", "[~b-a]") && !WildMatch("q", "[b-aq]") && WildMatch("q", "[a-bq]") && WildMatch("x", "[~a-b]"), "wildcards: a reversed range breaks the pattern");
  d8test::Check(WildMatch("]", "[`]a]") && WildMatch("a", "[`]a]") && !WildMatch("b", "[`]a]") && !WildMatch("]a", "[`]a]"), "wildcards: a set holds an escaped closing bracket");
  t = make();
  n = c2::ReplaceAll(t, "zz", "Q");
  d8test::Check(n == 0 && t.Plain() == "Pt 12mm" && t.runs.size() == 3 && t.runs[1].fmt == ital && c2::ReplaceAll(t, "", "Q") == 0 && c2::ReplaceAll(t, "~a", "Q") == 0 && t.Plain() == "Pt 12mm",
                "replace: no match, an empty pattern and a negated pattern change nothing");
}

// D8-AUTOCAD-TEXT-0025: "Link tables to CSV or Excel ranges, show indicators around linked cells, and update changes in either direction with DATALINKUPDATE while allowing cell locking."
// (Narrowed to CSV; Excel ranges are a separate row.) RFC 4180: a quoted field may hold a comma, a doubled quote is one quote. The source "Item,Qty,Note / Bolt,10,"M8, zinc" / Nut,25,"say ""hi""" /
// Washer,40,plain" has four rows; range A2:C3 is the two middle rows: ["Bolt","10","M8, zinc"] and ["Nut","25","say "hi""]. Editing Qty of Bolt to 12 and updating the source gives the same text with 12 and the
// other rows untouched (the writer quotes "M8, zinc" and says ""hi"" again). A locked cell refuses edits. A changed source ("Bolt,99,x / Nail,25,y") refreshes every cell, locked ones too. Range names: B2 is
// (1,1), AA1 is column 26, A0 and 2B and an upside-down C3:A1 are not ranges. A range beyond the data (B2:C3 over "a") grows the source when written: "a", ",x,", ",,". Broken CSV (an unterminated quote) is refused.
D8_EXTRA_TEST(Sq6CadLinkedTableCsv) {
  const std::string src = "Item,Qty,Note\r\nBolt,10,\"M8, zinc\"\r\nNut,25,\"say \"\"hi\"\"\"\r\nWasher,40,plain\r\n";
  c2::Grid g;
  d8test::Check(c2::ParseCsv(src, g) && g.size() == 4 && g[1].size() == 3 && g[1][2] == "M8, zinc" && g[2][2] == "say \"hi\"" && g[3][0] == "Washer", "CSV: quoted commas and doubled quotes read back as RFC 4180 says");
  d8test::Check(c2::ParseCsv("a,b\n1,2", g) && g.size() == 2 && g[1][1] == "2" && c2::ParseCsv("a,\"x\ny\"\n", g) && g.size() == 1 && g[0][1] == "x\ny" && c2::ParseCsv("", g) && g.empty() && !c2::ParseCsv("a,\"b\n", g) && !c2::ParseCsv("ab\"c\n", g),
                "CSV: LF line ends, a line break inside quotes, an empty text, and the broken texts (unterminated quote, quote in a bare field)");
  d8test::Check(c2::WriteCsv({{"a", "b,c"}, {"d\"e", ""}}) == "a,\"b,c\"\r\n\"d\"\"e\",\r\n", "CSV: the writer quotes commas and quotes");
  c2::CellRange r;
  d8test::Check(c2::ParseRange("B2", r) && r.r0 == 1 && r.c0 == 1 && r.r1 == 1 && r.c1 == 1 && c2::ParseRange("AA1", r) && r.c0 == 26 && c2::ParseRange("A2:C3", r) && r.r0 == 1 && r.c1 == 2 && r.r1 == 2 && r.Contains(2, 2) && !r.Contains(3, 0) &&
                    !c2::ParseRange("A0", r) && !c2::ParseRange("2B", r) && !c2::ParseRange("", r) && !c2::ParseRange("C3:A1", r) && !c2::ParseRange("A1:", r),
                "range: B2, AA1 and A2:C3 parse; A0, 2B, empty and an upside-down range do not");
  c2::LinkedTable lt;
  d8test::Check(c2::LinkedTable::Link(src, "A2:C3", lt) && lt.Rows() == 2 && lt.Cols() == 3 && lt.cells()[0][0] == "Bolt" && lt.cells()[0][2] == "M8, zinc" && lt.cells()[1][2] == "say \"hi\"" && lt.IsLinked(1, 2) && !lt.IsLinked(2, 0) && !lt.IsLinked(0, 3),
                "link: the range A2:C3 becomes a 2 x 3 table; every table cell carries the linked indicator");
  lt.Lock(1, 0);
  d8test::Check(lt.SetCell(0, 1, "12") && !lt.SetCell(1, 0, "Nail") && lt.cells()[1][0] == "Nut" && !lt.SetCell(5, 5, "x") && lt.IsLocked(1, 0) && !lt.IsLocked(0, 0), "link: an edit changes the table; a locked cell and a cell outside the table refuse it");
  d8test::Check(lt.UpdateSource() == "Item,Qty,Note\r\nBolt,12,\"M8, zinc\"\r\nNut,25,\"say \"\"hi\"\"\"\r\nWasher,40,plain\r\n", "link: updating the source writes the 12 and leaves the other rows alone");
  d8test::Check(lt.UpdateFromSource("Item,Qty,Note\r\nBolt,99,x\r\nNail,25,y\r\n") && lt.cells()[0][1] == "99" && lt.cells()[1][0] == "Nail" && lt.cells()[1][2] == "y", "link: updating from a changed source refreshes every cell, locked ones too");
  const c2::LinkedTable before = lt;
  d8test::Check(!lt.UpdateFromSource("a,\"b\n") && lt.cells() == before.cells(), "link: a broken source is refused and the table keeps its cells");
  c2::LinkedTable beyond;
  d8test::Check(c2::LinkedTable::Link("a\r\n", "B2:C3", beyond) && beyond.Rows() == 2 && beyond.cells()[0][0].empty() && beyond.SetCell(0, 0, "x") && beyond.UpdateSource() == "a\r\n,x,\r\n,,\r\n", "link: a range beyond the data grows the source when it is written");
  // H7 hardening. Oracle by hand (RFC 4180 and the cell rules above): "a," ends in an empty second field, so it is one row {"a",""}; a quoted empty field "" at the end gives the same row; a field with a line
  // break is quoted when written ("a\nb" -> "\"a\nb\"" then CRLF). A range whose rows are reversed (A3:C1) or whose columns are reversed (C1:A3) is upside down. Unlocking a cell lets edits through again.
  // A source that shrinks leaves the cells beyond it empty, never the old text. Negative cell positions are outside the table. Editing the middle column B2:B3 of a 3 column source and writing back changes only
  // column B: "p,q,r / s,t,u / v,w,x" with B2:B3 = {t,w} edited to {T,W} gives "p,q,r / s,T,u / v,W,x".
  c2::Grid tail;
  d8test::Check(c2::ParseCsv("a,", tail) && tail == c2::Grid({{"a", ""}}) && c2::ParseCsv("x,\"\"", tail) && tail == c2::Grid({{"x", ""}}) && c2::WriteCsv({{"a\nb"}}) == "\"a\nb\"\r\n",
                "CSV: a trailing comma ends in an empty field, an empty quoted field, and a line break in a field is quoted when written");
  c2::CellRange rr;
  d8test::Check(!c2::ParseRange("A3:C1", rr) && !c2::ParseRange("C1:A3", rr) && c2::ParseRange("A1:C3", rr) && c2::ParseRange("B2:B2", rr) && rr.r0 == 1 && rr.r1 == 1 && rr.c0 == 1 && rr.c1 == 1, "range: reversed rows or reversed columns are upside down");
  lt.Unlock(1, 0);
  d8test::Check(!lt.IsLocked(1, 0) && lt.SetCell(1, 0, "Spike") && lt.cells()[1][0] == "Spike" && !lt.IsLinked(-1, 0) && !lt.IsLinked(0, -1) && !lt.SetCell(-1, 0, "x") && !lt.SetCell(0, -1, "x") && !lt.SetCell(2, 0, "x") && !lt.SetCell(0, 3, "x"),
                "link: after unlocking the edit goes through; positions outside the table, negative or past the end, are refused");
  d8test::Check(lt.UpdateFromSource("h\r\n") && lt.cells()[0][0].empty() && lt.cells()[1][2].empty() && lt.cells()[0][1].empty() && lt.cells()[1][0].empty(), "link: a source that shrank leaves the cells beyond it empty, not the old text");
  c2::LinkedTable mid;
  d8test::Check(c2::LinkedTable::Link("p,q,r\ns,t,u\nv,w,x\n", "B2:B3", mid) && mid.Rows() == 2 && mid.Cols() == 1 && mid.cells()[0][0] == "t" && mid.cells()[1][0] == "w" && mid.SetCell(0, 0, "T") && mid.SetCell(1, 0, "W") &&
                    mid.UpdateSource() == "p,q,r\r\ns,T,u\r\nv,W,x\r\n",
                "link: a one column range inside a wider source reads and writes only that column");
  c2::LinkedTable none;
  d8test::Check(!c2::LinkedTable::Link(src, "A0", none) && !c2::LinkedTable::Link("a,\"b", "A1", none), "link: a bad range or broken source gives no table");
}

// D8-AUTOCAD-BLOCK-0131: "output extracted data to a table inserted in the drawing, to an external file, or to both, including selected linked spreadsheet columns in the table output."
// (Narrowed to comma and tab separated files; spreadsheet and database file writing is a separate row.) Data: Block, Count, Room with Door 4 101 and Window 6 102 and a Hatch 1 103 that the spreadsheet does not
// know. The linked sheet has Block, Cost, Supplier. Selecting Supplier and Cost (in that order) joins on Block: Door -> Acme, 120.5; Window -> Beta, 80; Hatch gets empty cells. Output to the table
// gives a header row and three rows; to a CSV file "Block,Count,Room,Supplier,Cost" lines ending in CRLF; to a text file the same with tabs and LF; both at once give both. No target, an unknown format, a column
// that does not exist, or 300 columns for a spreadsheet file (255 allowed) are refused.
D8_EXTRA_TEST(Sq6CadExtractionOutput) {
  c2::ExtractedData d;
  d.headers = {"Block", "Count", "Room"};
  d.rows = {{"Door", "4", "101"}, {"Window", "6", "102"}, {"Hatch", "1", "103"}};
  c2::ExtractedData sheet;
  sheet.headers = {"Block", "Cost", "Supplier"};
  sheet.rows = {{"Door", "120.5", "Acme"}, {"Window", "80", "Beta"}, {"Gate", "10", "Gamma"}};
  c2::ExtractedData bad = d;
  d8test::Check(!c2::AddLinkedColumns(bad, "Block", sheet, {"Nope"}) && bad.headers.size() == 3 && !c2::AddLinkedColumns(bad, "Zone", sheet, {"Cost"}) && !c2::AddLinkedColumns(bad, "Block", sheet, {"Block"}) && bad.rows[0].size() == 3,
                "extraction: a missing key or column, or the key itself as a column, is refused and changes nothing");
  d8test::Check(c2::AddLinkedColumns(d, "Block", sheet, {"Supplier", "Cost"}) && d.headers.size() == 5 && d.headers[3] == "Supplier" && d.headers[4] == "Cost" && d.rows[0][3] == "Acme" && d.rows[0][4] == "120.5" && d.rows[1][3] == "Beta" &&
                    d.rows[2][3].empty() && d.rows[2][4].empty(),
                "extraction: the selected spreadsheet columns join the data by block name");
  c2::ExtractionOutput o = c2::OutputExtraction(d, true, false, "csv");
  d8test::Check(o.ok && o.table.size() == 4 && o.table[0][4] == "Cost" && o.table[1][0] == "Door" && o.file_text.empty(), "extraction: output to a table only gives a header row and three rows, no file text");
  o = c2::OutputExtraction(d, false, true, "csv");
  d8test::Check(o.ok && o.table.empty() && o.file_text == "Block,Count,Room,Supplier,Cost\r\nDoor,4,101,Acme,120.5\r\nWindow,6,102,Beta,80\r\nHatch,1,103,,\r\n", "extraction: a CSV file with CRLF line ends");
  o = c2::OutputExtraction(d, true, true, "txt");
  d8test::Check(o.ok && o.table.size() == 4 && o.file_text == "Block\tCount\tRoom\tSupplier\tCost\nDoor\t4\t101\tAcme\t120.5\nWindow\t6\t102\tBeta\t80\nHatch\t1\t103\t\t\n", "extraction: both outputs at once, the text file tab separated");
  c2::ExtractedData tricky;
  tricky.headers = {"Tag", "Note"};
  tricky.rows = {{"A", "M8, zinc"}};
  d8test::Check(c2::OutputExtraction(tricky, false, true, "csv").file_text == "Tag,Note\r\nA,\"M8, zinc\"\r\n" && c2::OutputExtraction(tricky, false, true, "txt").file_text == "Tag\tNote\nA\tM8, zinc\n", "extraction: a comma is quoted in CSV and left alone in the tab separated file");
  d8test::Check(!c2::OutputExtraction(d, false, false, "csv").ok && !c2::OutputExtraction(d, false, true, "pdf").ok && c2::FormatAllowsColumns("xlsx", 255) && !c2::FormatAllowsColumns("xlsx", 256) && !c2::FormatAllowsColumns("mdb", 300) &&
                    c2::FormatAllowsColumns("csv", 300),
                "extraction: no target, an unknown format and more than 255 spreadsheet or database columns are refused");
  c2::ExtractedData wide;
  for (int i = 0; i < 300; ++i) wide.headers.push_back("c" + std::to_string(i));
  c2::ExtractedData narrow;
  for (int i = 0; i < 200; ++i) narrow.headers.push_back("c" + std::to_string(i));
  d8test::Check(c2::OutputExtraction(wide, false, true, "xlsx").error == "too many columns for this format" && c2::OutputExtraction(wide, false, true, "mdb").error == "too many columns for this format" && c2::OutputExtraction(wide, false, true, "csv").ok &&
                    c2::OutputExtraction(narrow, false, true, "xlsx").error != "too many columns for this format",
                "extraction: a 300 column table goes to CSV, is refused for a spreadsheet or database file for its column count, while 200 columns are not refused for that reason");
  // H7 hardening. Oracle by hand: 255 columns are allowed for a spreadsheet file and 256 are not (the row's limit), and the limit and the format only matter when a file is written, so a table-only output of
  // the 300 column data with a made-up format name is fine. The join key may sit at a different position in each source: data Room,Block / 101,Door / 102,Nope (key in column 1) and sheet Block,Cost,Supplier / Door,5,Acme (key in column 0)
  // give Room,Block,Supplier / 101,Door,Acme / 102,Nope,"" (the Door row gets Acme, the unknown block an empty cell).
  c2::ExtractedData w255, w256;
  for (int i = 0; i < 255; ++i) w255.headers.push_back("c" + std::to_string(i));
  w256 = w255;
  w256.headers.push_back("c255");
  d8test::Check(c2::OutputExtraction(w256, false, true, "xlsx").error == "too many columns for this format" && c2::OutputExtraction(w255, false, true, "xlsx").error != "too many columns for this format" &&
                    c2::OutputExtraction(w256, false, true, "mdb").error == "too many columns for this format" && c2::OutputExtraction(w255, false, true, "mdb").error != "too many columns for this format",
                "extraction: 255 columns pass the spreadsheet and database limit, 256 do not");
  d8test::Check(c2::OutputExtraction(wide, true, false, "pdf").ok && c2::OutputExtraction(wide, true, false, "xlsx").ok && c2::OutputExtraction(wide, true, false, "xlsx").table.size() == 1 &&
                    c2::OutputExtraction(wide, true, false, "xlsx").file_text.empty(),
                "extraction: without a file output the format and the column limit do not matter");
  c2::ExtractedData shifted;
  shifted.headers = {"Room", "Block"};
  shifted.rows = {{"101", "Door"}, {"102", "Nope"}};
  c2::ExtractedData sheet2;
  sheet2.headers = {"Block", "Cost", "Supplier"};
  sheet2.rows = {{"Door", "5", "Acme"}};
  d8test::Check(c2::AddLinkedColumns(shifted, "Block", sheet2, {"Supplier"}) && shifted.headers == std::vector<std::string>({"Room", "Block", "Supplier"}) &&
                    shifted.rows[0] == std::vector<std::string>({"101", "Door", "Acme"}) && shifted.rows[1] == std::vector<std::string>({"102", "Nope", ""}),
                "extraction: the key column may sit at a different position in the data and in the spreadsheet");
}

// D8-AUTOCAD-BLOCK-0094 (named and unnamed groups, selection) and D8-AUTOCAD-BLOCK-0078 (-GROUP options).
// DOORS = {1,2,3} ("front doors"); an unnamed group {3,4} is called *A1 and the next *A2. A duplicate name (any case), a name with a slash, and a group without members are refused. Picking 1 selects
// {1,2,3}; picking 3, which is in both groups, selects {1,2,3,4}; picking 9 selects {9}; with group selection off only the picked object; a group marked not selectable is not expanded but can still be
// selected by name ({1,2,3}). Ungrouping *A1 removes only the definition. -GROUP options: the list shows named groups with their member count and description ("DOORS (3) front doors", not *A1); reorder
// {1,2,3} moving position 0 to 2 gives {2,3,1}; reverse gives {1,3,2}; adding {7,2} gives {1,3,2,7}; removing {1} gives {3,2,7}; removing everything is refused; rename DOORS to PORTALS works, to an
// existing name or of an unnamed group does not.
D8_EXTRA_TEST(Sq6CadGroupsSelection) {
  c2::GroupTable t;
  d8test::Check(t.Create("DOORS", {1, 2, 3}, "front doors") == "DOORS" && t.Create("", {3, 4}) == "*A1" && t.Create("", {5}) == "*A2" && t.Create("doors", {6}).empty() && t.Create("a/b", {6}).empty() && t.Create("EMPTY", {}).empty() &&
                    t.groups().size() == 3 && t.groups()[1].anonymous && !t.groups()[0].anonymous,
                "groups: named and unnamed groups (*A1, *A2); duplicate, forbidden and empty groups are refused");
  d8test::Check(t.Select({1}) == std::vector<int>({1, 2, 3}) && t.Select({3}) == std::vector<int>({1, 2, 3, 4}) && t.Select({9}) == std::vector<int>({9}) && t.Select({1, 5}) == std::vector<int>({1, 2, 3, 5}),
                "groups: picking a member selects the whole group; an object in two groups selects both");
  t.group_selection = false;
  d8test::Check(t.Select({1}) == std::vector<int>({1}), "groups: with group selection off only the picked object is selected");
  t.group_selection = true;
  std::vector<int> byname;
  d8test::Check(t.SetSelectable("doors", false) && t.Select({1}) == std::vector<int>({1}) && t.SelectByName("Doors", byname) && byname == std::vector<int>({1, 2, 3}) && !t.SelectByName("nope", byname) && !t.SetSelectable("nope", true),
                "groups: a group that is not selectable is not expanded, but can be selected by name");
  t.SetSelectable("DOORS", true);
  d8test::Check(t.Ungroup("*A1") && t.groups().size() == 2 && t.Select({3}) == std::vector<int>({1, 2, 3}) && !t.Ungroup("*A1"), "groups: ungrouping removes the definition only");
  d8test::Check(t.List().size() == 1 && t.List()[0] == "DOORS (3) front doors", "-GROUP list: named groups with member count and description");
  d8test::Check(t.Reorder("DOORS", 0, 2) && t.Find("DOORS")->members == std::vector<int>({2, 3, 1}) && t.Reverse("DOORS") && t.Find("DOORS")->members == std::vector<int>({1, 3, 2}) && !t.Reorder("DOORS", 0, 9),
                "-GROUP reorder: position 0 to 2 gives {2,3,1}; reverse gives {1,3,2}; a position outside the group is refused");
  d8test::Check(t.Add("DOORS", {7, 2}) && t.Find("DOORS")->members == std::vector<int>({1, 3, 2, 7}) && t.Remove("DOORS", {1}) && t.Find("DOORS")->members == std::vector<int>({3, 2, 7}) && !t.Remove("DOORS", {3, 2, 7}) && t.Find("DOORS")->members.size() == 3,
                "-GROUP add and remove: {1,3,2,7} then {3,2,7}; removing every member is refused");
  d8test::Check(t.Rename("DOORS", "PORTALS") && !t.Find("DOORS") && t.Find("PORTALS") && t.Create("OTHER", {8}) == "OTHER" && !t.Rename("PORTALS", "other") && !t.Rename("NOPE", "X") && t.Create("", {9}) == "*A3" && !t.Rename("*A3", "NAMED"),
                "-GROUP rename: to a new name works, to an existing name, of a missing group or of an unnamed group does not");
  // H7 hardening. Oracles by hand. A fresh table with DOORS {1,2,3}: positions count from 0, so there is no position 3 (from or to) in a group of three and both are refused with the group unchanged; moving position 2 to 0
  // gives {3,1,2}; then position 1 to 2 gives {3,2,1}; reversing gives {1,2,3}. A missing group is refused by add, remove, reverse and reorder, and nothing is added for an empty list. A name has 1 to 255 characters:
  // 255 'a' is a valid name (create and rename), 256 are not, and the empty name is not a valid new name. The first group in the table can be ungrouped.
  c2::GroupTable u;
  const std::string n255(255, 'a'), n256(256, 'a');
  d8test::Check(u.Create("DOORS", {1, 2, 3}) == "DOORS" && !u.Reorder("DOORS", 3, 0) && !u.Reorder("DOORS", 0, 3) && u.Find("DOORS")->members == std::vector<int>({1, 2, 3}) && u.Reorder("DOORS", 2, 0) && u.Find("DOORS")->members == std::vector<int>({3, 1, 2}) &&
                    u.Reorder("DOORS", 1, 2) && u.Find("DOORS")->members == std::vector<int>({3, 2, 1}) && u.Reverse("DOORS") && u.Find("DOORS")->members == std::vector<int>({1, 2, 3}),
                "-GROUP reorder: positions 3 are outside a group of three; position 2 to 0 gives {3,1,2}, then 1 to 2 gives {3,2,1}; reverse gives {1,2,3}");
  d8test::Check(!u.Add("NOPE", {1}) && !u.Add("DOORS", {}) && !u.Remove("NOPE", {1}) && !u.Reverse("NOPE") && !u.Reorder("NOPE", 0, 1) && u.Find("DOORS")->members == std::vector<int>({1, 2, 3}), "-GROUP: a missing group or an empty list is refused by add, remove, reverse and reorder");
  d8test::Check(!u.Rename("DOORS", "") && u.Rename("DOORS", n255) && u.Find(n255) && !u.Rename(n255, n256) && u.Find(n255) && u.Create(std::string(255, 'b'), {5}) == std::string(255, 'b') && u.Create(n256, {6}).empty() && c2::GroupTable::ValidName(n255) && !c2::GroupTable::ValidName(n256) && !c2::GroupTable::ValidName(""),
                "groups: a name of 255 characters is valid, 256 characters or none is not (create and rename)");
  d8test::Check(u.Ungroup(n255) && !u.Find(n255) && u.groups().size() == 1, "groups: the first group in the table can be ungrouped");
}

// D8-AUTOCAD-CMDLINE-0119: "automatically load AutoLISP when a customization file loads, either through a same-named MNL file beside it or through LSP files listed under the customization file's
// LISP Files node, noting that LT lacks MNL auto-loading."
// Folder: menu.cuix, menu.mnl (defines c:menucmd), lisp/a.lsp (c:acmd), lisp/b.lsp (sets bvar to 7). The node lists lisp/a.lsp, lisp/b.lsp, lisp/missing.lsp and LISP/A.LSP (the same file in other case).
// Full edition: menu.mnl first, then a.lsp, b.lsp, each once; missing.lsp is reported missing. LT: no MNL, a.lsp and b.lsp. Without a menu.mnl beside it there is no MNL entry. An absolute entry is kept as it is.
// Loading the planned files into the interpreter defines c:menucmd, c:acmd and bvar = 7; with the LT plan c:menucmd stays undefined.
D8_EXTRA_TEST(Sq6CadCuixLispAutoload) {
  const std::string dir = TempDir("cuix") + "/";
  Wr(dir + "menu.cuix", "<cui/>");
  Wr(dir + "menu.mnl", "(defun c:menucmd () 1)");
  Wr(dir + "lisp/a.lsp", "(defun c:acmd () 2)");
  Wr(dir + "lisp/b.lsp", "(setq bvar 7)");
  const std::vector<std::string> node = {"lisp/a.lsp", "lisp/b.lsp", "lisp/missing.lsp", "LISP/A.LSP"};
  auto exists = [](const std::string& p) { std::ifstream f(p); return f.good(); };
  const c2::LispLoadPlan full = c2::PlanCustomizationLisp(dir + "menu.cuix", node, false, exists);
  d8test::Check(full.files.size() == 3 && full.files[0] == dir + "menu.mnl" && full.files[1] == dir + "lisp/a.lsp" && full.files[2] == dir + "lisp/b.lsp" && full.missing.size() == 1 && full.missing[0] == dir + "lisp/missing.lsp",
                "CUIx loading: the MNL file first, then the listed LSP files once each; a missing file is reported");
  const c2::LispLoadPlan lt = c2::PlanCustomizationLisp(dir + "menu.cuix", node, true, exists);
  d8test::Check(lt.files.size() == 2 && lt.files[0] == dir + "lisp/a.lsp" && lt.files[1] == dir + "lisp/b.lsp", "CUIx loading: the LT edition has no MNL auto-load");
  const c2::LispLoadPlan other = c2::PlanCustomizationLisp(dir + "other.cuix", {dir + "lisp/b.lsp"}, false, exists);
  d8test::Check(other.files.size() == 1 && other.files[0] == dir + "lisp/b.lsp" && other.missing.empty() && c2::PlanCustomizationLisp(dir + "menu.cuix", {}, false, exists).files.size() == 1,
                "CUIx loading: no MNL beside the file means no MNL entry; an absolute path is kept; an empty node gives only the MNL file");
  // H7 hardening. Oracles by hand from the rules above (every file exists for these checks). The LISP Files node of "dir/m.cuix" (LT, so no MNL) lists "/abs/a.lsp", "\\abs\\b.lsp" and "C:/c.lsp" (absolute: kept as they are),
  // "rel/d.lsp" and "e" (relative: taken from the folder of the customization file, "dir/rel/d.lsp" and "dir/e"). The MNL file of "m.cuix" with no folder is "m.mnl"; of "v1.d/menu" (a dot in the folder name, no extension)
  // it is "v1.d/menu.mnl"; of "dir/m.v2.cuix" it is "dir/m.v2.mnl" (only the last extension goes).
  const auto any_file = [](const std::string&) { return true; };
  const c2::LispLoadPlan abs_plan = c2::PlanCustomizationLisp("dir/m.cuix", {"/abs/a.lsp", "\\abs\\b.lsp", "C:/c.lsp", "rel/d.lsp", "e"}, true, any_file);
  d8test::Check(abs_plan.files == std::vector<std::string>({"/abs/a.lsp", "\\abs\\b.lsp", "C:/c.lsp", "dir/rel/d.lsp", "dir/e"}), "CUIx loading: absolute names (a leading slash, backslash or drive letter) are kept, relative names come from the customization file's folder");
  const c2::LispLoadPlan mnl_a = c2::PlanCustomizationLisp("m.cuix", {}, false, any_file), mnl_b = c2::PlanCustomizationLisp("v1.d/menu", {}, false, any_file), mnl_c = c2::PlanCustomizationLisp("dir/m.v2.cuix", {}, false, any_file);
  d8test::Check(mnl_a.files == std::vector<std::string>({"m.mnl"}) && mnl_b.files == std::vector<std::string>({"v1.d/menu.mnl"}) && mnl_c.files == std::vector<std::string>({"dir/m.v2.mnl"}), "CUIx loading: the MNL file takes the name of the customization file without its last extension");
#ifdef DINO8_TEST_HAS_APP_DRAFTING
  dino8::lisp::Interp in;
  for (const std::string& f : full.files) in.EvalText(Rd(f));
  d8test::Check(in.IsDefined("c:menucmd") && in.IsDefined("c:acmd") && in.EvalText("bvar").i == 7, "CUIx loading: the planned files, evaluated by the interpreter, define c:menucmd, c:acmd and bvar = 7");
  dino8::lisp::Interp in_lt;
  for (const std::string& f : lt.files) in_lt.EvalText(Rd(f));
  d8test::Check(!in_lt.IsDefined("c:menucmd") && in_lt.IsDefined("c:acmd"), "CUIx loading: the LT plan leaves the MNL command undefined");
#endif
  fs::remove_all(dir);
}

// D8-AUTOCAD-SHEETSET-0012: "Lock the sheet set data file automatically and briefly while any user changes it, show lock state and per-sheet status (available, locked, missing) to teammates,
// and refresh status on demand."
// The data file set.dst is locked by creating set.dst.lock exclusively: while it exists a second locker fails. WithLock runs a change with the lock held and releases it afterwards (so the lock is
// brief); while the change runs the file reports locked and a second WithLock is refused; afterwards it is free again. Sheets: a.dwg exists (available), b.dwg exists with b.dwg.lock (locked), c.dwg does
// not exist (missing). After the lock of b is released a refresh shows b available; after a.dwg is deleted a shows missing.
D8_EXTRA_TEST(Sq6CadSheetSetLock) {
  const std::string dir = TempDir("lock") + "/";
  const std::string dst = dir + "set.dst";
  Wr(dst, "sheet set");
  bool locked_inside = false, second_refused = false, ran = false;
  const bool first = c2::WithLock(dst, [&]() {
    ran = true;
    locked_inside = c2::IsLocked(dst);
    second_refused = !c2::WithLock(dst, []() {});
  });
  d8test::Check(first && ran && locked_inside && second_refused && !c2::IsLocked(dst), "sheet set lock: held while the change runs, a second user is refused, released straight afterwards");
  {
    c2::FileLock a(dst), b(dst);
    d8test::Check(a.TryLock() && a.held() && !b.TryLock() && !b.held() && c2::IsLocked(dst), "sheet set lock: a second lock on a locked file fails");
    a.Unlock();
    d8test::Check(!c2::IsLocked(dst) && b.TryLock() && c2::IsLocked(dst), "sheet set lock: after the first lock is released the second succeeds");
  }
  d8test::Check(!c2::IsLocked(dst), "sheet set lock: a lock that goes out of scope is released");
  // H7 hardening. Oracle by hand: a user who holds no lock cannot release somebody else's: with a.lock held by a, b's failed TryLock and b.Unlock() leave set.dst.lock in place and b.held() false. A change
  // handed to a refused WithLock never runs (ran stays false) and the other user's lock file survives the refusal.
  {
    c2::FileLock a(dst), b(dst);
    d8test::Check(a.TryLock() && !a.TryLock() && !b.TryLock(), "sheet set lock: a lock already held cannot be taken again, nor by another user");
    b.Unlock();
    d8test::Check(c2::IsLocked(dst) && a.held() && !b.held(), "sheet set lock: a user who does not hold the lock cannot release it");
    bool refused_ran = false;
    d8test::Check(!c2::WithLock(dst, [&]() { refused_ran = true; }) && !refused_ran && c2::IsLocked(dst), "sheet set lock: a refused change does not run and does not release the other user's lock");
  }
  d8test::Check(!c2::IsLocked(dst), "sheet set lock: the lock is gone when its holder ends");
  Wr(dir + "a.dwg", "x");
  Wr(dir + "b.dwg", "x");
  Wr(dir + "b.dwg.lock", "locked");
  const std::vector<std::string> sheets = {dir + "a.dwg", dir + "b.dwg", dir + "c.dwg"};
  auto st = c2::RefreshSheetStatus(sheets);
  d8test::Check(st[sheets[0]] == "available" && st[sheets[1]] == "locked" && st[sheets[2]] == "missing", "sheet status: available, locked and missing");
  fs::remove(dir + "b.dwg.lock");
  fs::remove(dir + "a.dwg");
  st = c2::RefreshSheetStatus(sheets);
  d8test::Check(st[sheets[0]] == "missing" && st[sheets[1]] == "available" && st[sheets[2]] == "missing", "sheet status: a refresh on demand shows the new state");
  fs::remove_all(dir);
}

}  // namespace
