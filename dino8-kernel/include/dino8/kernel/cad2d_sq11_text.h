#pragma once

// Text and command-alias logic of the 2D drafting kernel (header only, namespace dino8::kernel::cad2d::sq11):
//  * command aliases of a program-parameters (PGP) file: "ALIAS, *COMMAND" lines, ';' comments, the first file found along the support
//    paths, an editor that adds, changes and removes aliases and writes the file text back;
//  * the inline formatting codes of multiline text as listed in the public DXF file-format reference (toggles for overline, underline and
//    strike-through, escapes, colour, fonts, height, width factor, tracking, oblique angle, stacked fractions, alignment, paragraph
//    breaks, braces that scope a change), parsed into formatted runs and written back as code text.

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace dino8::kernel::cad2d::sq11 {

// ===========================================================================================================================
// Command aliases.
inline std::string AliasUp(std::string s) {
  for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}
inline std::string AliasTrim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return s.substr(a, b - a);
}

class AliasTable {
 public:
  // Reads PGP text. Each line "ALIAS, *COMMAND" defines an alias (any case, spaces around the parts allowed); text after a ';' is a comment;
  // empty lines are skipped. A later definition of the same alias replaces the earlier one. Returns the number of lines that were neither
  // empty nor valid (no comma, no '*' before the command, an empty part, or a space inside a part).
  int Load(const std::string& text) {
    int bad = 0;
    size_t pos = 0;
    while (pos <= text.size()) {
      size_t nl = text.find('\n', pos);
      if (nl == std::string::npos) nl = text.size();
      std::string line = text.substr(pos, nl - pos);
      pos = nl + 1;
      const size_t semi = line.find(';');
      if (semi != std::string::npos) line.erase(semi);
      line = AliasTrim(line);
      if (line.empty()) continue;
      const size_t comma = line.find(',');
      if (comma == std::string::npos) { ++bad; continue; }
      const std::string alias = AliasTrim(line.substr(0, comma));
      std::string cmd = AliasTrim(line.substr(comma + 1));
      if (cmd.empty() || cmd[0] != '*') { ++bad; continue; }
      cmd = AliasTrim(cmd.substr(1));
      if (!Set(alias, cmd)) ++bad;
    }
    return bad;
  }
  // The alias editor: defines or changes an alias. Refused for an empty alias or command or one containing a space, a comma or a ';'.
  bool Set(const std::string& alias, const std::string& command) {
    auto ok = [](const std::string& s) { return !s.empty() && s.find_first_of(" \t,;*") == std::string::npos; };
    if (!ok(alias) || !ok(command)) return false;
    map_[AliasUp(alias)] = AliasUp(command);
    return true;
  }
  bool Remove(const std::string& alias) { return map_.erase(AliasUp(alias)) > 0; }
  // The command an alias stands for (any case), or the word itself, upper-cased, when it is not an alias.
  std::string Resolve(const std::string& word) const {
    const auto it = map_.find(AliasUp(word));
    return it == map_.end() ? AliasUp(word) : it->second;
  }
  bool Has(const std::string& alias) const { return map_.count(AliasUp(alias)) > 0; }
  size_t Size() const { return map_.size(); }
  // The file text: one "ALIAS, *COMMAND" line per alias in alphabetical order.
  std::string Save() const {
    std::string out;
    for (const auto& kv : map_) out += kv.first + ", *" + kv.second + "\n";
    return out;
  }

 private:
  std::map<std::string, std::string> map_;
};

// The name of the program-parameters file looked for in each support path.
inline const char* PgpFileName() { return "dino8.pgp"; }
// The text of the first PGP file found along the support paths in order (`read` gets the full path and fills the text, false when there
// is no such file); false when none of the paths has one.
inline bool FindFirstPgp(const std::vector<std::string>& support_paths, const std::function<bool(const std::string&, std::string&)>& read, std::string& text,
                         std::string* found_path = nullptr) {
  for (const std::string& dir : support_paths) {
    const std::string path = dir.empty() || dir.back() == '/' ? dir + PgpFileName() : dir + "/" + PgpFileName();
    std::string t;
    if (read(path, t)) {
      text = t;
      if (found_path) *found_path = path;
      return true;
    }
  }
  return false;
}
// The aliases Dino 8 ships.
inline const char* DefaultPgpText() {
  return "; command aliases of Dino 8\n"
         "A,   *ARC\n"
         "AA,  *AREA\n"
         "C,   *CIRCLE\n"
         "IMP, *IMPORT\n"
         "L,   *LINE\n"
         "UN,  *UNITS\n";
}
// The further aliases Dino 8 ships for dimensioning, editing, view and utility commands; DefaultPgpText() stays the short core list.
inline const char* DraftingAliasPgpText() {
  return "; more command aliases of Dino 8\n"
         "AL,  *ALIGN\n"
         "AP,  *APPLOAD\n"
         "DCE, *DIMCENTER\n"
         "DED, *DIMEDIT\n"
         "DLI, *DIMLINEAR\n"
         "DOV, *DIMOVERRIDE\n"
         "EX,  *EXTEND\n"
         "FI,  *FILTER\n"
         "IAD, *IMAGEADJUST\n"
         "LEN, *LENGTHEN\n"
         "LS,  *LIST\n"
         "OS,  *OSNAP\n"
         "PL,  *PLINE\n"
         "REA, *REGENALL\n"
         "T,   *MTEXT\n"
         "TI,  *TILEMODE\n"
         "TOR, *TORUS\n"
         "WE,  *WEDGE\n"
         "XB,  *XBIND\n";
}
// Every alias Dino 8 ships: the core list followed by the drafting list.
inline std::string ShippedPgpText() { return std::string(DefaultPgpText()) + DraftingAliasPgpText(); }
// SQ16 drafting: the aliases for the everyday editing, view, block, plot-space and render commands. ShippedPgpText() keeps its earlier content (core six plus
// the nineteen drafting aliases); FullShippedPgpText() adds these twenty to it.
inline const char* EditingAliasPgpText() {
  return "; editing, view and block command aliases of Dino 8\n"
         "B,   *BLOCK\n"
         "CHA, *CHAMFER\n"
         "D,   *DIMSTYLE\n"
         "DDI, *DIMDIAMETER\n"
         "DS,  *DSETTINGS\n"
         "ED,  *DDEDIT\n"
         "F,   *FILLET\n"
         "G,   *GROUP\n"
         "LTS, *LTSCALE\n"
         "MS,  *MSPACE\n"
         "ORBIT, *3DORBIT\n"
         "PS,  *PSPACE\n"
         "REG, *REGION\n"
         "RO,  *ROTATE\n"
         "RR,  *RENDER\n"
         "SU,  *SUBTRACT\n"
         "TB,  *TABLE\n"
         "W,   *WBLOCK\n"
         "XR,  *XREF\n"
         "Z,   *ZOOM\n";
}
inline std::string FullShippedPgpText() { return ShippedPgpText() + EditingAliasPgpText(); }

// ===========================================================================================================================
// Multiline text codes.
struct MColor {
  int kind = 0;   // 0 as set by the style, 1 colour index, 2 true colour
  int value = 0;  // the index, or 0xRRGGBB
  bool operator==(const MColor& o) const { return kind == o.kind && value == o.value; }
};
struct MFont {
  int kind = 0;  // 0 as set by the style, 1 SHX font file, 2 TrueType font
  std::string name;
  bool bold = false, italic = false;
  int charset = 0, pitch = 0;
  bool operator==(const MFont& o) const { return kind == o.kind && name == o.name && bold == o.bold && italic == o.italic && charset == o.charset && pitch == o.pitch; }
};
struct MFormat {
  bool overline = false, underline = false, strike = false;
  MColor color;
  MFont font;
  double height = 0;       // 0 as set by the style; otherwise the value of \H
  bool height_factor = false;  // \H written with an x: height is a multiple of the current height
  double width = 0;        // \W width factor, 0 as set by the style
  double tracking = 0;     // \T tracking factor, 0 as set by the style
  double oblique = 0;      // \Q oblique angle in degrees
  int align = 0;           // \A: 0 bottom, 1 centre, 2 top
  bool operator==(const MFormat& o) const {
    return overline == o.overline && underline == o.underline && strike == o.strike && color == o.color && font == o.font && height == o.height &&
           height_factor == o.height_factor && width == o.width && tracking == o.tracking && oblique == o.oblique && align == o.align;
  }
};
struct MRun {
  std::string text;      // for a stack: unused
  MFormat format;
  bool stack = false;
  std::string numerator, denominator;
  char stack_kind = '/';  // '/' fraction bar, '#' diagonal, '^' tolerance (no bar)
  bool operator==(const MRun& o) const {
    return text == o.text && format == o.format && stack == o.stack && numerator == o.numerator && denominator == o.denominator && stack_kind == o.stack_kind;
  }
};

namespace detail {
inline bool ReadNumber(const std::string& s, size_t& i, double& out, bool allow_x, bool* has_x) {
  const size_t semi = s.find(';', i);
  if (semi == std::string::npos) return false;
  std::string v = s.substr(i, semi - i);
  if (has_x) *has_x = false;
  if (allow_x && !v.empty() && (v.back() == 'x' || v.back() == 'X')) {
    v.pop_back();
    if (has_x) *has_x = true;
  }
  if (v.empty()) return false;
  {  // plain decimal only: an optional '-', digits with at most one point and at least one digit; no blanks, '+', exponent, hex, inf or nan
    size_t k = (v[0] == '-') ? 1 : 0;
    size_t digits = 0, points = 0;
    for (; k < v.size(); ++k) {
      if (v[k] >= '0' && v[k] <= '9') ++digits;
      else if (v[k] == '.') ++points;
      else return false;
    }
    if (digits == 0 || points > 1) return false;
  }
  char* end = nullptr;
  const double d = std::strtod(v.c_str(), &end);
  if (end == v.c_str() || *end != '\0') return false;
  out = d;
  i = semi + 1;
  return true;
}
}  // namespace detail

// Parses multiline text into runs. Text with the same format that follows a code that changed nothing stays one run. Codes (a backslash
// and one letter): O o, L l, K k switch overline, underline and strike-through on and off; ~ is a non-breaking space (U+00A0 in the
// text), \\ \{ \} are the characters themselves, P ends a paragraph (a newline in the text); C<i>; and c<rgb>; set a colour index (0 to
// 256) or a true colour (0 to 16777215), F<file>; picks an SHX font, f<name>|b0|i0|c0|p0; a TrueType font (the four options in any
// order, bold and italic 0 or 1); H<v>; sets the height, H<v>x; a multiple of the current one; W<v>; T<v>; Q<degrees>; set the width
// factor, the tracking and the oblique angle; A0; A1; A2; align to the bottom, centre or top; S<n>/<d>; S<n>#<d>; S<n>^<d>; stack a
// fraction. '{' starts a group and '}' ends it, restoring the format it began with; a group still open at the end is closed there. Returns
// false (runs as far as they were read) for an unknown code, a value that is missing, not a number or out of range, or a '}' without '{'.
inline bool ParseMText(const std::string& s, std::vector<MRun>& out) {
  out.clear();
  MFormat cur;
  std::vector<MFormat> stack;
  std::string pending;
  auto flush = [&]() {
    if (pending.empty()) return;
    if (!out.empty() && !out.back().stack && out.back().format == cur) out.back().text += pending;
    else { MRun r; r.text = pending; r.format = cur; out.push_back(r); }
    pending.clear();
  };
  for (size_t i = 0; i < s.size();) {
    const char c = s[i];
    if (c == '{') { flush(); stack.push_back(cur); ++i; continue; }
    if (c == '}') {
      if (stack.empty()) return false;
      flush();
      cur = stack.back();
      stack.pop_back();
      ++i;
      continue;
    }
    if (c != '\\') { pending.push_back(c); ++i; continue; }
    if (i + 1 >= s.size()) return false;
    const char k = s[i + 1];
    i += 2;
    switch (k) {
      case '\\': case '{': case '}': pending.push_back(k); break;
      case '~': pending += "\xC2\xA0"; break;
      case 'P': pending.push_back('\n'); break;
      case 'O': flush(); cur.overline = true; break;
      case 'o': flush(); cur.overline = false; break;
      case 'L': flush(); cur.underline = true; break;
      case 'l': flush(); cur.underline = false; break;
      case 'K': flush(); cur.strike = true; break;
      case 'k': flush(); cur.strike = false; break;
      case 'C': case 'c': {
        double v = 0;
        if (!detail::ReadNumber(s, i, v, false, nullptr) || v != std::floor(v)) return false;
        if (k == 'C' && (v < 0 || v > 256)) return false;
        if (k == 'c' && (v < 0 || v > 16777215)) return false;
        flush();
        cur.color.kind = k == 'C' ? 1 : 2;
        cur.color.value = static_cast<int>(v);
        break;
      }
      case 'F': case 'f': {
        const size_t semi = s.find(';', i);
        if (semi == std::string::npos) return false;
        const std::string body = s.substr(i, semi - i);
        i = semi + 1;
        std::vector<std::string> parts;
        size_t p = 0;
        while (true) {
          const size_t bar = body.find('|', p);
          parts.push_back(body.substr(p, bar == std::string::npos ? std::string::npos : bar - p));
          if (bar == std::string::npos) break;
          p = bar + 1;
        }
        if (parts[0].empty()) return false;
        MFont f;
        f.kind = k == 'F' ? 1 : 2;
        f.name = parts[0];
        if (k == 'F' && parts.size() != 1) return false;
        for (size_t q = 1; q < parts.size(); ++q) {
          if (parts[q].size() < 2) return false;
          char* end = nullptr;
          const long n = std::strtol(parts[q].c_str() + 1, &end, 10);
          if (*end != '\0') return false;
          switch (parts[q][0]) {
            case 'b': if (n != 0 && n != 1) return false; f.bold = n == 1; break;
            case 'i': if (n != 0 && n != 1) return false; f.italic = n == 1; break;
            case 'c': f.charset = static_cast<int>(n); break;
            case 'p': f.pitch = static_cast<int>(n); break;
            default: return false;
          }
        }
        flush();
        cur.font = f;
        break;
      }
      case 'H': {
        double v = 0;
        bool x = false;
        if (!detail::ReadNumber(s, i, v, true, &x) || !(v > 0)) return false;
        flush();
        cur.height = v;
        cur.height_factor = x;
        break;
      }
      case 'W': case 'T': case 'Q': {
        double v = 0;
        if (!detail::ReadNumber(s, i, v, false, nullptr)) return false;
        if (k != 'Q' && !(v > 0)) return false;
        flush();
        (k == 'W' ? cur.width : k == 'T' ? cur.tracking : cur.oblique) = v;
        break;
      }
      case 'A': {
        double v = 0;
        if (!detail::ReadNumber(s, i, v, false, nullptr) || (v != 0 && v != 1 && v != 2)) return false;
        flush();
        cur.align = static_cast<int>(v);
        break;
      }
      case 'S': {
        const size_t semi = s.find(';', i);
        if (semi == std::string::npos) return false;
        const std::string body = s.substr(i, semi - i);
        const size_t at = body.find_first_of("/#^");
        if (at == std::string::npos) return false;
        i = semi + 1;
        flush();
        MRun r;
        r.stack = true;
        r.format = cur;
        r.numerator = body.substr(0, at);
        r.denominator = body.substr(at + 1);
        r.stack_kind = body[at];
        out.push_back(r);
        break;
      }
      default: return false;
    }
  }
  flush();
  return true;
}

namespace detail {
inline std::string Num(double v) {
  char b[48];
  std::snprintf(b, sizeof b, "%.15g", v);
  return b;
}
inline std::string EscapeText(const std::string& t) {
  std::string o;
  for (size_t i = 0; i < t.size(); ++i) {
    const char c = t[i];
    if (c == '\\') o += "\\\\";
    else if (c == '{') o += "\\{";
    else if (c == '}') o += "\\}";
    else if (c == '\n') o += "\\P";
    else if (c == '\xC2' && i + 1 < t.size() && t[i + 1] == '\xA0') { o += "\\~"; ++i; }
    else o.push_back(c);
  }
  return o;
}
}  // namespace detail

// Writes runs as code text that ParseMText reads back into the same runs. A run whose format is not the plain one is written as a group
// "{codes text}" holding the codes of everything that differs from the plain format, so that the format ends with the group; the text
// has \ { } newline and the non-breaking space escaped, and a stacked fraction is written as \S numerator separator denominator ;.
inline std::string WriteMText(const std::vector<MRun>& runs) {
  std::string o;
  const MFormat plain;
  for (const MRun& r : runs) {
    const MFormat& f = r.format;
    std::string codes;
    if (f.overline) codes += "\\O";
    if (f.underline) codes += "\\L";
    if (f.strike) codes += "\\K";
    if (f.color.kind == 2) codes += "\\c" + std::to_string(f.color.value) + ";";
    else if (f.color.kind == 1) codes += "\\C" + std::to_string(f.color.value) + ";";
    if (f.font.kind == 2)
      codes += "\\f" + f.font.name + "|b" + (f.font.bold ? "1" : "0") + "|i" + (f.font.italic ? "1" : "0") + "|c" + std::to_string(f.font.charset) + "|p" + std::to_string(f.font.pitch) + ";";
    else if (f.font.kind == 1) codes += "\\F" + f.font.name + ";";
    if (f.height != plain.height) codes += "\\H" + detail::Num(f.height) + (f.height_factor ? "x" : "") + ";";
    if (f.width != plain.width) codes += "\\W" + detail::Num(f.width) + ";";
    if (f.tracking != plain.tracking) codes += "\\T" + detail::Num(f.tracking) + ";";
    if (f.oblique != plain.oblique) codes += "\\Q" + detail::Num(f.oblique) + ";";
    if (f.align != plain.align) codes += "\\A" + std::to_string(f.align) + ";";
    const std::string body = r.stack ? "\\S" + r.numerator + std::string(1, r.stack_kind) + r.denominator + ";" : detail::EscapeText(r.text);
    if (codes.empty()) o += body;
    else o += "{" + codes + body + "}";
  }
  return o;
}

}  // namespace dino8::kernel::cad2d::sq11
