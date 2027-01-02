#pragma once

// Text and data rules of 2D drafting (header only, namespace dino8::kernel::cad2d):
//  * Find and Replace with wildcard patterns on formatted text (matches by content, replaces characters only, formatting stays);
//  * comma separated data (RFC 4180) and a table linked to a range of it, updated in both directions, with locked cells;
//  * the output of extracted data to a table, an external file or both, with linked spreadsheet columns;
//  * named and unnamed groups (GROUP, -GROUP, UNGROUP) and their effect on selection;
//  * which AutoLISP files a customization file loads;
//  * the lock of a sheet set data file and the status of its sheets.
// Written from the published rules of those formats and from plain logic; nothing is copied from a vendor product.

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::cad2d {

// ===========================================================================================================================
// Wildcard patterns: # a digit, @ a letter, . any character that is not a letter or digit, * any string (also empty), ? any one character,
// [abc] one of the listed characters, [a-f] a range, [~abc] none of them, ~ in front of a pattern means "anything but this pattern", and
// the reverse quote takes the next character literally.
namespace wild_detail {

struct Tok {
  enum Kind { Lit, Digit, Alpha, NonAlnum, AnyStr, AnyOne, Set } kind = Lit;
  char c = 0;
  bool negate = false;
  std::vector<std::pair<char, char>> ranges;  // for Set
};

inline char Fold(char c, bool match_case) { return match_case ? c : static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }

inline bool Parse(const std::string& p, std::vector<Tok>& out) {
  out.clear();
  for (size_t i = 0; i < p.size(); ++i) {
    Tok t;
    const char c = p[i];
    if (c == '`') {
      if (i + 1 >= p.size()) return false;
      t.kind = Tok::Lit;
      t.c = p[++i];
    } else if (c == '#') t.kind = Tok::Digit;
    else if (c == '@') t.kind = Tok::Alpha;
    else if (c == '.') t.kind = Tok::NonAlnum;
    else if (c == '*') t.kind = Tok::AnyStr;
    else if (c == '?') t.kind = Tok::AnyOne;
    else if (c == '[') {
      t.kind = Tok::Set;
      ++i;
      if (i < p.size() && p[i] == '~') { t.negate = true; ++i; }
      bool any = false;
      while (i < p.size() && p[i] != ']') {
        char lo = p[i];
        if (lo == '`' && i + 1 < p.size()) lo = p[++i];
        char hi = lo;
        if (i + 2 < p.size() && p[i + 1] == '-' && p[i + 2] != ']') { hi = p[i + 2]; i += 2; }
        if (hi < lo) return false;
        t.ranges.push_back({lo, hi});
        any = true;
        ++i;
      }
      if (i >= p.size() || !any) return false;  // unclosed or empty set
    } else {
      t.kind = Tok::Lit;
      t.c = c;
    }
    out.push_back(t);
  }
  return true;
}

inline bool One(const Tok& t, char ch, bool match_case) {
  const unsigned char u = static_cast<unsigned char>(ch);
  switch (t.kind) {
    case Tok::Lit: return Fold(t.c, match_case) == Fold(ch, match_case);
    case Tok::Digit: return std::isdigit(u) != 0;
    case Tok::Alpha: return std::isalpha(u) != 0;
    case Tok::NonAlnum: return std::isalnum(u) == 0;
    case Tok::AnyOne: return true;
    case Tok::Set: {
      bool in = false;
      for (const auto& r : t.ranges) {
        if (match_case) { if (ch >= r.first && ch <= r.second) in = true; }
        else {
          const char f = Fold(ch, false);
          const char u2 = static_cast<char>(std::toupper(u));
          if ((f >= Fold(r.first, false) && f <= Fold(r.second, false)) || (u2 >= r.first && u2 <= r.second) || (ch >= r.first && ch <= r.second)) in = true;
        }
      }
      return in != t.negate;
    }
    default: return false;
  }
}

inline bool MatchToks(const std::string& s, const std::vector<Tok>& toks, bool match_case) {
  const size_t n = s.size(), m = toks.size();
  std::vector<std::vector<char>> dp(m + 1, std::vector<char>(n + 1, 0));
  dp[0][0] = 1;
  for (size_t j = 1; j <= m; ++j) {
    if (toks[j - 1].kind == Tok::AnyStr) dp[j][0] = dp[j - 1][0];
    for (size_t i = 1; i <= n; ++i) {
      if (toks[j - 1].kind == Tok::AnyStr) dp[j][i] = dp[j - 1][i] || dp[j][i - 1];
      else dp[j][i] = dp[j - 1][i - 1] && One(toks[j - 1], s[i - 1], match_case);
    }
  }
  return dp[m][n] != 0;
}

}  // namespace wild_detail

// Does the whole string match the pattern? A pattern starting with ~ matches everything the rest of it does not. An invalid pattern matches nothing.
inline bool WildMatch(const std::string& text, const std::string& pattern, bool match_case = false) {
  using namespace wild_detail;
  bool neg = false;
  std::string p = pattern;
  if (!p.empty() && p[0] == '~') { neg = true; p = p.substr(1); }
  std::vector<Tok> toks;
  if (!Parse(p, toks)) return false;
  return MatchToks(text, toks, match_case) != neg;
}

// Occurrences of the pattern inside the text: from the left, each as long as possible, not overlapping. A leading ~ is not a search pattern and finds nothing.
inline std::vector<std::pair<size_t, size_t>> FindAll(const std::string& text, const std::string& pattern, bool match_case = false) {
  using namespace wild_detail;
  std::vector<std::pair<size_t, size_t>> out;
  std::vector<Tok> toks;
  if (pattern.empty() || pattern[0] == '~' || !Parse(pattern, toks)) return out;
  size_t i = 0;
  while (i < text.size()) {
    size_t best = 0;
    for (size_t len = text.size() - i; len >= 1; --len) {
      if (MatchToks(text.substr(i, len), toks, match_case)) { best = len; break; }
    }
    if (best > 0) { out.push_back({i, best}); i += best; } else ++i;
  }
  return out;
}

struct TextFormat {
  bool bold = false, italic = false;
  int color = 7;
  std::string font = "Standard";
  double height = 0.2;
  bool operator==(const TextFormat& o) const { return bold == o.bold && italic == o.italic && color == o.color && font == o.font && height == o.height; }
};
struct TextRun {
  std::string text;
  TextFormat fmt;
};
struct FormattedText {
  std::vector<TextRun> runs;
  std::string Plain() const { std::string s; for (const TextRun& r : runs) s += r.text; return s; }
};

// Replaces every occurrence of the pattern by `replacement`. Only the matched characters change: the replacement takes the format of the first matched
// character, every other character keeps the format of the run it was in. Returns the number of replacements.
inline int ReplaceAll(FormattedText& t, const std::string& pattern, const std::string& replacement, bool match_case = false) {
  const auto hits = FindAll(t.Plain(), pattern, match_case);
  for (size_t h = hits.size(); h-- > 0;) {
    const size_t start = hits[h].first, len = hits[h].second;
    // Locate the run of the first matched character.
    size_t pos = 0, ri = 0;
    while (ri < t.runs.size() && pos + t.runs[ri].text.size() <= start) { pos += t.runs[ri].text.size(); ++ri; }
    const size_t first_run = ri;
    size_t off = start - pos, remaining = len;
    // Delete the matched characters from the runs they are in.
    size_t k = first_run, o = off;
    while (remaining > 0 && k < t.runs.size()) {
      const size_t take = std::min(remaining, t.runs[k].text.size() - o);
      t.runs[k].text.erase(o, take);
      remaining -= take;
      ++k;
      o = 0;
    }
    t.runs[first_run].text.insert(off, replacement);
  }
  // Runs emptied by a replacement disappear; the others stay as they are.
  t.runs.erase(std::remove_if(t.runs.begin(), t.runs.end(), [](const TextRun& r) { return r.text.empty(); }), t.runs.end());
  return static_cast<int>(hits.size());
}

// ===========================================================================================================================
// Comma separated values (RFC 4180): quoted fields may hold commas, quotes (doubled) and line breaks; rows end with CRLF or LF.
using Grid = std::vector<std::vector<std::string>>;

inline bool ParseCsv(const std::string& text, Grid& out) {
  out.clear();
  std::vector<std::string> row;
  std::string field;
  bool in_quotes = false, field_started = false;
  for (size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (in_quotes) {
      if (c == '"') {
        if (i + 1 < text.size() && text[i + 1] == '"') { field += '"'; ++i; }
        else in_quotes = false;
      } else field += c;
      continue;
    }
    if (c == '"' && !field_started) { in_quotes = true; field_started = true; continue; }
    if (c == '"') return false;  // a quote inside an unquoted field
    if (c == ',') { row.push_back(field); field.clear(); field_started = false; continue; }
    if (c == '\r' || c == '\n') {
      if (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n') ++i;
      row.push_back(field);
      field.clear();
      field_started = false;
      out.push_back(row);
      row.clear();
      continue;
    }
    field += c;
    field_started = true;
  }
  if (in_quotes) return false;  // an unterminated quoted field
  if (field_started || !field.empty() || !row.empty()) { row.push_back(field); out.push_back(row); }
  return true;
}

inline std::string CsvField(const std::string& f, char sep = ',') {
  if (f.find_first_of(std::string("\"\r\n") + sep) == std::string::npos) return f;
  std::string q = "\"";
  for (char c : f) { if (c == '"') q += '"'; q += c; }
  return q + "\"";
}
inline std::string WriteCsv(const Grid& g, char sep = ',', const char* eol = "\r\n") {
  std::string s;
  for (const auto& row : g) {
    for (size_t i = 0; i < row.size(); ++i) { if (i) s += sep; s += CsvField(row[i], sep); }
    s += eol;
  }
  return s;
}

// A spreadsheet-style range such as B2:D4 or a single cell C3, zero based; false for anything else (A0, 2B, empty, an upside-down range).
struct CellRange {
  int r0 = 0, c0 = 0, r1 = 0, c1 = 0;
  bool Contains(int r, int c) const { return r >= r0 && r <= r1 && c >= c0 && c <= c1; }
};
inline bool ParseCell(const std::string& s, int& r, int& c) {
  size_t i = 0;
  long col = 0;
  while (i < s.size() && std::isalpha(static_cast<unsigned char>(s[i]))) { col = col * 26 + (std::toupper(static_cast<unsigned char>(s[i])) - 'A' + 1); ++i; }
  if (i == 0 || i == s.size() || col > 16384) return false;
  long row = 0;
  size_t j = i;
  while (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j]))) { row = row * 10 + (s[j] - '0'); ++j; if (row > 1048576) return false; }
  if (j != s.size() || row < 1) return false;
  r = static_cast<int>(row) - 1;
  c = static_cast<int>(col) - 1;
  return true;
}
inline bool ParseRange(const std::string& s, CellRange& out) {
  const size_t colon = s.find(':');
  CellRange r;
  if (colon == std::string::npos) {
    if (!ParseCell(s, r.r0, r.c0)) return false;
    r.r1 = r.r0;
    r.c1 = r.c0;
  } else {
    if (!ParseCell(s.substr(0, colon), r.r0, r.c0) || !ParseCell(s.substr(colon + 1), r.r1, r.c1)) return false;
    if (r.r1 < r.r0 || r.c1 < r.c0) return false;
  }
  out = r;
  return true;
}

// A table linked to a range of a CSV source. `cells` holds the table (row 0 and column 0 are the first row and column of the range).
class LinkedTable {
 public:
  static bool Link(const std::string& csv, const std::string& range, LinkedTable& out) {
    LinkedTable t;
    if (!ParseRange(range, t.range_) || !ParseCsv(csv, t.source_)) return false;
    t.Refresh();
    out = t;
    return true;
  }
  const Grid& cells() const { return cells_; }
  const Grid& source() const { return source_; }
  // The indicator around linked cells: every cell of the table is inside the linked range.
  bool IsLinked(int r, int c) const { return r >= 0 && c >= 0 && r < Rows() && c < Cols(); }
  int Rows() const { return range_.r1 - range_.r0 + 1; }
  int Cols() const { return range_.c1 - range_.c0 + 1; }
  void Lock(int r, int c) { locked_.insert({r, c}); }
  void Unlock(int r, int c) { locked_.erase({r, c}); }
  bool IsLocked(int r, int c) const { return locked_.count({r, c}) != 0; }
  // An edit in the drawing: refused for a locked cell or a cell outside the table.
  bool SetCell(int r, int c, const std::string& v) {
    if (!IsLinked(r, c) || IsLocked(r, c)) return false;
    cells_[static_cast<size_t>(r)][static_cast<size_t>(c)] = v;
    return true;
  }
  // Update from the source (the source changed): every cell of the table is read again, locked cells included (locking only blocks edits made in the drawing).
  bool UpdateFromSource(const std::string& new_csv) {
    Grid g;
    if (!ParseCsv(new_csv, g)) return false;
    source_ = g;
    Refresh();
    return true;
  }
  // Update the source (the table changed): the table cells are written into the source range; cells outside the range stay as they were; rows and columns are added when the range lies beyond the data.
  std::string UpdateSource() {
    const size_t need_rows = static_cast<size_t>(range_.r1) + 1;
    if (source_.size() < need_rows) source_.resize(need_rows);
    for (int r = 0; r < Rows(); ++r) {
      auto& row = source_[static_cast<size_t>(range_.r0 + r)];
      if (row.size() < static_cast<size_t>(range_.c1) + 1) row.resize(static_cast<size_t>(range_.c1) + 1);
      for (int c = 0; c < Cols(); ++c) row[static_cast<size_t>(range_.c0 + c)] = cells_[static_cast<size_t>(r)][static_cast<size_t>(c)];
    }
    return WriteCsv(source_);
  }

 private:
  void Refresh() {
    cells_.assign(static_cast<size_t>(Rows()), std::vector<std::string>(static_cast<size_t>(Cols())));
    for (int r = 0; r < Rows(); ++r)
      for (int c = 0; c < Cols(); ++c) {
        const size_t sr = static_cast<size_t>(range_.r0 + r), sc = static_cast<size_t>(range_.c0 + c);
        if (sr < source_.size() && sc < source_[sr].size()) cells_[static_cast<size_t>(r)][static_cast<size_t>(c)] = source_[sr][sc];
      }
  }
  CellRange range_;
  Grid source_, cells_;
  std::set<std::pair<int, int>> locked_;
};

// ===========================================================================================================================
// Output of extracted data.
struct ExtractedData {
  std::vector<std::string> headers;
  Grid rows;
};
struct ExtractionOutput {
  bool ok = false;
  std::string error;
  Grid table;            // header row followed by the data rows, for a table inserted in the drawing
  std::string file_text; // the external file's contents
};
// The linked spreadsheet columns named in `selected` (in that order) are added to the data, joined on the key column; a row without a partner gets empty cells.
inline bool AddLinkedColumns(ExtractedData& data, const std::string& key, const ExtractedData& linked, const std::vector<std::string>& selected) {
  auto idx = [](const std::vector<std::string>& h, const std::string& n) { for (size_t i = 0; i < h.size(); ++i) if (h[i] == n) return static_cast<int>(i); return -1; };
  const int k1 = idx(data.headers, key), k2 = idx(linked.headers, key);
  if (k1 < 0 || k2 < 0) return false;
  std::vector<int> cols;
  for (const std::string& s : selected) { const int c = idx(linked.headers, s); if (c < 0 || s == key) return false; cols.push_back(c); }
  for (int c : cols) data.headers.push_back(linked.headers[static_cast<size_t>(c)]);
  for (auto& row : data.rows) {
    const std::string kv = row[static_cast<size_t>(k1)];
    const std::vector<std::string>* match = nullptr;
    for (const auto& lr : linked.rows) if (lr[static_cast<size_t>(k2)] == kv) { match = &lr; break; }
    for (int c : cols) row.push_back(match ? (*match)[static_cast<size_t>(c)] : "");
  }
  return true;
}
// to_table and to_file may both be set; at least one is needed. File formats: "csv" (comma separated) and "txt" (tab separated). The spreadsheet and database formats take
// at most 255 columns.
inline bool FormatAllowsColumns(const std::string& format, size_t columns) {
  if (format == "xlsx" || format == "mdb") return columns <= 255;
  return true;
}
inline ExtractionOutput OutputExtraction(const ExtractedData& d, bool to_table, bool to_file, const std::string& file_format) {
  ExtractionOutput o;
  if (!to_table && !to_file) { o.error = "no output chosen"; return o; }
  if (to_file && file_format != "csv" && file_format != "txt" && file_format != "xlsx" && file_format != "mdb") { o.error = "unknown file format"; return o; }
  if (to_file && !FormatAllowsColumns(file_format, d.headers.size())) { o.error = "too many columns for this format"; return o; }
  Grid g;
  g.push_back(d.headers);
  for (const auto& r : d.rows) g.push_back(r);
  if (to_table) o.table = g;
  if (to_file) {
    if (file_format == "csv") o.file_text = WriteCsv(g, ',', "\r\n");
    else if (file_format == "txt") o.file_text = WriteCsv(g, '\t', "\n");
    else { o.error = "writing this format needs the spreadsheet writer"; return o; }
  }
  o.ok = true;
  return o;
}

// ===========================================================================================================================
// Groups. Objects are numbers.
struct Group {
  std::string name;
  bool anonymous = false;
  std::string description;
  std::vector<int> members;
  bool selectable = true;
};
class GroupTable {
 public:
  bool group_selection = true;  // PICKSTYLE: off lets the members be edited one by one
  // Creates a group; an empty name makes an unnamed group (*A1, *A2, ...). Refused: a duplicate name (not case sensitive), a name with forbidden characters, no members.
  std::string Create(const std::string& name, const std::vector<int>& members, const std::string& description = "") {
    if (members.empty()) return "";
    Group g;
    if (name.empty()) { g.name = "*A" + std::to_string(++anon_counter_); g.anonymous = true; }
    else {
      if (!ValidName(name) || Find(name)) return "";
      g.name = name;
    }
    g.description = description;
    for (int m : members) if (std::find(g.members.begin(), g.members.end(), m) == g.members.end()) g.members.push_back(m);
    groups_.push_back(g);
    return g.name;
  }
  static bool ValidName(const std::string& n) {
    if (n.empty() || n.size() > 255) return false;
    for (char c : n) if (std::string("<>/\\\":;?*|,=`").find(c) != std::string::npos) return false;
    return true;
  }
  const std::vector<Group>& groups() const { return groups_; }
  Group* Find(const std::string& name) {
    for (Group& g : groups_) if (Upper(g.name) == Upper(name)) return &g;
    return nullptr;
  }
  // UNGROUP / Explode: the group definition goes, the objects stay.
  bool Ungroup(const std::string& name) {
    for (size_t i = 0; i < groups_.size(); ++i) if (Upper(groups_[i].name) == Upper(name)) { groups_.erase(groups_.begin() + static_cast<long>(i)); return true; }
    return false;
  }
  bool Add(const std::string& name, const std::vector<int>& objs) {
    Group* g = Find(name);
    if (!g || objs.empty()) return false;
    for (int m : objs) if (std::find(g->members.begin(), g->members.end(), m) == g->members.end()) g->members.push_back(m);
    return true;
  }
  // Removing every member would leave an empty group, which is refused.
  bool Remove(const std::string& name, const std::vector<int>& objs) {
    Group* g = Find(name);
    if (!g) return false;
    std::vector<int> keep;
    for (int m : g->members) if (std::find(objs.begin(), objs.end(), m) == objs.end()) keep.push_back(m);
    if (keep.empty()) return false;
    g->members = keep;
    return true;
  }
  // Reorder: the member at position `from` moves to `to` (positions count from 0).
  bool Reorder(const std::string& name, size_t from, size_t to) {
    Group* g = Find(name);
    if (!g || from >= g->members.size() || to >= g->members.size()) return false;
    const int m = g->members[from];
    g->members.erase(g->members.begin() + static_cast<long>(from));
    g->members.insert(g->members.begin() + static_cast<long>(to), m);
    return true;
  }
  bool Reverse(const std::string& name) {
    Group* g = Find(name);
    if (!g) return false;
    std::reverse(g->members.begin(), g->members.end());
    return true;
  }
  bool Rename(const std::string& name, const std::string& to) {
    Group* g = Find(name);
    if (!g || g->anonymous || !ValidName(to)) return false;
    Group* other = Find(to);
    if (other && other != g) return false;
    g->name = to;
    return true;
  }
  bool SetSelectable(const std::string& name, bool on) {
    Group* g = Find(name);
    if (!g) return false;
    g->selectable = on;
    return true;
  }
  // The listing of named groups (the ? option): name, number of members, description.
  std::vector<std::string> List() const {
    std::vector<std::string> out;
    for (const Group& g : groups_) if (!g.anonymous) out.push_back(g.name + " (" + std::to_string(g.members.size()) + ")" + (g.description.empty() ? "" : " " + g.description));
    return out;
  }
  // Picking `picked` objects: with group selection on, every selectable group that contains one of them contributes all its members (an object in several groups
  // brings all of them in). The result is sorted without duplicates.
  std::vector<int> Select(const std::vector<int>& picked) const {
    std::set<int> sel(picked.begin(), picked.end());
    if (group_selection) {
      for (const Group& g : groups_) {
        if (!g.selectable) continue;
        bool hit = false;
        for (int p : picked) if (std::find(g.members.begin(), g.members.end(), p) != g.members.end()) { hit = true; break; }
        if (hit) sel.insert(g.members.begin(), g.members.end());
      }
    }
    return std::vector<int>(sel.begin(), sel.end());
  }
  // Selecting by name gives the members whatever the selectability or PICKSTYLE says.
  bool SelectByName(const std::string& name, std::vector<int>& out) const {
    for (const Group& g : groups_) if (Upper(g.name) == Upper(name)) { out = g.members; return true; }
    return false;
  }

 private:
  static std::string Upper(std::string s) { for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return s; }
  std::vector<Group> groups_;
  int anon_counter_ = 0;
};

// ===========================================================================================================================
// AutoLISP files a customization file loads: the MNL file of the same name beside it (not in the LT edition, which has no such auto-load), then the files
// listed under its LISP Files node, in that order, once each, only those that exist; relative names are taken from the customization file's folder.
struct LispLoadPlan {
  std::vector<std::string> files;
  std::vector<std::string> missing;
};
inline std::string DirOf(const std::string& path) {
  const size_t k = path.find_last_of("/\\");
  return k == std::string::npos ? "" : path.substr(0, k + 1);
}
inline LispLoadPlan PlanCustomizationLisp(const std::string& cui_path, const std::vector<std::string>& lisp_files_node, bool is_lt,
                                          const std::function<bool(const std::string&)>& exists) {
  LispLoadPlan plan;
  std::set<std::string> seen;
  auto lower = [](std::string s) { for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
  auto add = [&](const std::string& p, bool report_missing) {
    if (seen.count(lower(p))) return;
    if (exists(p)) { plan.files.push_back(p); seen.insert(lower(p)); }
    else if (report_missing) plan.missing.push_back(p);
  };
  if (!is_lt) {
    std::string base = cui_path;
    const size_t dot = base.find_last_of('.');
    const size_t slash = base.find_last_of("/\\");
    if (dot != std::string::npos && (slash == std::string::npos || dot > slash)) base = base.substr(0, dot);
    add(base + ".mnl", false);
  }
  const std::string dir = DirOf(cui_path);
  for (const std::string& f : lisp_files_node) {
    const bool absolute = !f.empty() && (f[0] == '/' || f[0] == '\\' || (f.size() > 1 && f[1] == ':'));
    add(absolute ? f : dir + f, true);
  }
  return plan;
}

// ===========================================================================================================================
// Sheet set data file lock and sheet status. The data file is locked by creating "<file>.lock" exclusively (a second creation fails while the lock exists); sheets are
// "available", "locked" (their own lock file exists) or "missing" (the drawing file does not exist).
class FileLock {
 public:
  explicit FileLock(const std::string& target) : path_(target + ".lock") {}
  bool TryLock() {
    if (held_) return false;
    {
      std::ifstream probe(path_);
      if (probe.good()) return false;
    }
    std::ofstream f(path_, std::ios::out | std::ios::trunc);
    if (!f) return false;
    f << "locked\n";
    held_ = true;
    return true;
  }
  void Unlock() {
    if (!held_) return;
    std::remove(path_.c_str());
    held_ = false;
  }
  bool held() const { return held_; }
  ~FileLock() { Unlock(); }
  FileLock(const FileLock&) = delete;
  FileLock& operator=(const FileLock&) = delete;

 private:
  std::string path_;
  bool held_ = false;
};
// Whether the file is locked right now (a teammate can see this).
inline bool IsLocked(const std::string& target) {
  std::ifstream l(target + ".lock");
  return l.good();
}
// Runs `change` with the file locked and releases the lock afterwards, however briefly; false (nothing run) when somebody else holds the lock.
inline bool WithLock(const std::string& target, const std::function<void()>& change) {
  FileLock lock(target);
  if (!lock.TryLock()) return false;
  change();
  return true;
}
inline std::string SheetStatus(const std::string& drawing_path) {
  {
    std::ifstream d(drawing_path);
    if (!d.good()) return "missing";
  }
  std::ifstream l(drawing_path + ".lock");
  return l.good() ? "locked" : "available";
}
// Refresh on demand: the status of every sheet right now.
inline std::map<std::string, std::string> RefreshSheetStatus(const std::vector<std::string>& sheets) {
  std::map<std::string, std::string> m;
  for (const std::string& s : sheets) m[s] = SheetStatus(s);
  return m;
}


// ===========================================================================================================================
// Signatures of loadable code. Executable code and scripts (ARX, DLL, LSP, FAS, VLX and similar) are checked against a signature file "<name>.sig" next to them before they load: a verified file reports
// its signer; a file with no signature is reported unsigned; a file whose signature does not fit it (edited after signing, signed by another key, damaged signature file) is reported modified.
// Other files are not code and are not checked. The cryptographic check itself is supplied by the caller.
enum class SignatureStatus { NotCode, Signed, Unsigned, Tampered };
struct SignatureCheck {
  SignatureStatus status = SignatureStatus::NotCode;
  std::string signer;   // for a verified file: the fingerprint of the signing key
  std::string warning;  // for an unsigned or modified file
};
inline bool IsLoadableCode(const std::string& path) {
  const size_t dot = path.find_last_of('.');
  const size_t slash = path.find_last_of("/\\");
  if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return false;
  std::string ext = path.substr(dot + 1);
  for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  static const char* const kinds[] = {"arx", "dbx", "crx", "dll", "so", "dylib", "exe", "lsp", "fas", "vlx", "mnl", "scr", "dvb", "lua", "py"};
  for (const char* k : kinds) if (ext == k) return true;
  return false;
}
using SidecarVerifier = std::function<bool(const std::string& path, std::string& signer, std::string& error)>;
inline SignatureCheck CheckLoadableCode(const std::string& path, const SidecarVerifier& verify) {
  SignatureCheck r;
  if (!IsLoadableCode(path)) return r;
  {
    std::ifstream sig(path + ".sig");
    if (!sig.good()) { r.status = SignatureStatus::Unsigned; r.warning = "unsigned code: " + path; return r; }
  }
  std::string signer, error;
  if (verify && verify(path, signer, error)) { r.status = SignatureStatus::Signed; r.signer = signer; return r; }
  r.status = SignatureStatus::Tampered;
  r.warning = "modified or unverifiable code: " + path + " (" + error + ")";
  return r;
}

}  // namespace dino8::kernel::cad2d
