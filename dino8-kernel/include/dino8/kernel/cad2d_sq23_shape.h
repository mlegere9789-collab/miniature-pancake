#pragma once

// SQ23 drafting: shape (SHP) definitions (header only, namespace dino8::kernel::cad2d::sq23). Written from the plain, public layout of the shape-file
// text format and plane geometry; no vendor text or code.
//  * ParseShpSource: "*number,bytecount,name" followed by the comma separated bytes of the definition (decimal; a leading 0 makes a number hexadecimal; a
//    pair "(x,y)" is two bytes; a minus sign gives the two's complement byte). The byte count has to equal the bytes found and the last byte has to be 0.
//  * InterpretShape: runs the bytes of a shape. A byte of 15 or more is a vector, length = high nibble, direction = low nibble; the sixteen directions
//    are the unit steps (1,0) (1,.5) (1,1) (.5,1) (0,1) (-.5,1) (-1,1) (-1,.5) (-1,0) (-1,-.5) (-1,-1) (-.5,-1) (0,-1) (.5,-1) (1,-1) (1,-.5), so a diagonal
//    vector of length n moves n in x and n in y. The codes 0 to 14 are:
//      0 end of the shape     1 pen down            2 pen up           3 divide all lengths by the next byte   4 multiply all lengths by the next byte
//      5 push the position (four deep)              6 pop the position  7 draw the sub-shape of the next byte
//      8 one displacement (two signed bytes)        9 displacements until the pair (0,0)
//      10 octant arc: radius, then a signed byte whose sign is the direction (minus clockwise) and whose high nibble S is the start octant (45 degrees
//         each, counted from the x axis) and low nibble C the number of octants (0 means 8)
//      11 fractional arc (not interpreted: it stops the shape with an error)
//      12 one arc by bulge: dx, dy, bulge (signed byte; bulge 127 is a half circle, bulge b is tan(sweep / 4) * 127)
//      13 arcs by bulge until the pair (0,0)
//      14 flag: the next command is carried out only when the text is vertical.
//    The scale set by 3 and 4 applies to every length that follows, also in the shapes that run after (it is not reset at the end of a shape).
//    A fifth push is the error "Position stack overflow in shape N", a pop with nothing pushed "Position stack underflow in shape N", N being the shape in which it happens.
//  * LayoutShpText: text drawn with a font (shape numbers are character codes; shape 0 gives the font name in its own definition line, above, below and modes
//    0 horizontal or 2 dual orientation; shape 10 is the line feed, its downward move is the line spacing).
//  * MakeShapeFromStrokes: a shape definition made from lines and polylines.

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d::sq23 {

using ShpBytes = std::vector<uint8_t>;
struct ShpDef {
  std::string name;
  ShpBytes bytes;
};
using ShpLib = std::map<int, ShpDef>;

// One drawn piece: a line from a to b, or an arc about c with radius r from angle a0 to angle a1 (degrees, a1 - a0 is the signed sweep).
struct ShpPiece {
  bool arc = false;
  P2 a, b;
  P2 c;
  double r = 0, a0 = 0, a1 = 0;
};
struct ShpRun {
  bool ok = true;
  std::string error;
  std::vector<ShpPiece> pieces;
  P2 pos;           // where the pen is at the end
  bool pen_down = true;
  double scale = 1;  // the length scale left by 3 and 4
};
struct ShpState {
  P2 pos;
  bool pen_down = true;
  double scale = 1;
  bool vertical = false;
  std::vector<P2> stack;
};

namespace shp_detail {
inline const double kDirX[16] = {1, 1, 1, 0.5, 0, -0.5, -1, -1, -1, -1, -1, -0.5, 0, 0.5, 1, 1};
inline const double kDirY[16] = {0, 0.5, 1, 1, 1, 1, 1, 0.5, 0, -0.5, -1, -1, -1, -1, -1, -0.5};

inline std::string Trim(const std::string& s) {
  size_t b = 0, e = s.size();
  while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r')) ++b;
  while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r')) --e;
  return s.substr(b, e - b);
}
// A number of a shape file: decimal, or hexadecimal when it has a leading 0 and more digits; a leading minus negates.
inline bool ReadNum(const std::string& tok, int& out) {
  std::string t = Trim(tok);
  if (t.empty()) return false;
  bool neg = false;
  if (t[0] == '-') { neg = true; t.erase(0, 1); }
  else if (t[0] == '+') t.erase(0, 1);
  if (t.empty()) return false;
  const bool hex = t.size() > 1 && t[0] == '0';
  long v = 0;
  for (char ch : t) {
    int d;
    if (ch >= '0' && ch <= '9') d = ch - '0';
    else if (hex && ch >= 'A' && ch <= 'F') d = ch - 'A' + 10;
    else if (hex && ch >= 'a' && ch <= 'f') d = ch - 'a' + 10;
    else return false;
    if (!hex && d > 9) return false;
    v = v * (hex ? 16 : 10) + d;
    if (v > 100000) return false;
  }
  out = static_cast<int>(neg ? -v : v);
  return true;
}
}  // namespace shp_detail

// Reads shape-file text into `lib`. Returns the number of problems; `errors` (if given) receives one message per problem. A shape with a problem is not stored.
inline int ParseShpSource(const std::string& text, ShpLib& lib, std::vector<std::string>* errors = nullptr) {
  int bad = 0;
  std::istringstream in(text);
  std::string line;
  int line_no = 0;
  struct Open {
    bool on = false;
    int number = 0, count = 0, start_line = 0;
    std::string name;
    std::vector<int> vals;
  } cur;
  auto err = [&](const std::string& m) {
    ++bad;
    if (errors) errors->push_back(m);
  };
  auto close = [&]() {
    if (!cur.on) return;
    cur.on = false;
    if (static_cast<int>(cur.vals.size()) != cur.count) {
      err("shape " + std::to_string(cur.number) + ": the byte count is " + std::to_string(cur.count) + " but " + std::to_string(cur.vals.size()) + " bytes are given");
      return;
    }
    if (cur.vals.empty() || (cur.vals.back() & 0xFF) != 0) {
      err("shape " + std::to_string(cur.number) + ": the last byte is not 0");
      return;
    }
    ShpDef d;
    d.name = cur.name;
    for (int v : cur.vals) d.bytes.push_back(static_cast<uint8_t>(v & 0xFF));
    lib[cur.number] = d;
  };
  while (std::getline(in, line)) {
    ++line_no;
    line = shp_detail::Trim(line);
    if (line.empty() || line[0] == ';') continue;
    if (line[0] == '*') {
      close();
      std::vector<std::string> parts;
      size_t pos = 1;
      while (true) {
        const size_t c = line.find(',', pos);
        parts.push_back(line.substr(pos, c == std::string::npos ? std::string::npos : c - pos));
        if (c == std::string::npos) break;
        pos = c + 1;
      }
      int number = 0, count = 0;
      if (parts.size() < 3 || !shp_detail::ReadNum(parts[0], number) || !shp_detail::ReadNum(parts[1], count) || number < 0 || count <= 0) {
        err("line " + std::to_string(line_no) + ": a shape header is *number,bytes,name");
        continue;
      }
      cur = Open();
      cur.on = true;
      cur.number = number;
      cur.count = count;
      cur.start_line = line_no;
      cur.name = shp_detail::Trim(parts[2]);
      continue;
    }
    if (!cur.on) {
      err("line " + std::to_string(line_no) + ": bytes without a shape header");
      continue;
    }
    // Bytes: numbers and (x,y) pairs separated by commas.
    std::string flat;
    for (char ch : line) flat += (ch == '(' || ch == ')') ? ',' : ch;
    size_t pos = 0;
    while (pos <= flat.size()) {
      const size_t c = flat.find(',', pos);
      const std::string tok = shp_detail::Trim(flat.substr(pos, c == std::string::npos ? std::string::npos : c - pos));
      if (!tok.empty()) {
        int v = 0;
        if (!shp_detail::ReadNum(tok, v) || v < -128 || v > 255) {
          err("line " + std::to_string(line_no) + ": '" + tok + "' is not a byte");
          cur.on = false;
          break;
        }
        cur.vals.push_back(v);
      }
      if (c == std::string::npos) break;
      pos = c + 1;
    }
  }
  close();
  return bad;
}

namespace shp_detail {
inline double Deg(double r) { return r * 180.0 / kPi; }
inline int8_t Sgn(uint8_t b) { return static_cast<int8_t>(b); }

struct Machine {
  const ShpLib& lib;
  ShpState& st;
  ShpRun& run;
  int depth = 0;

  bool Fail(const std::string& m) {
    if (run.ok) { run.ok = false; run.error = m; }
    return false;
  }
  void Move(double dx, double dy) {
    const P2 from = st.pos;
    st.pos = {st.pos.x + dx, st.pos.y + dy};
    if (st.pen_down && (dx != 0 || dy != 0)) {
      ShpPiece p;
      p.a = from;
      p.b = st.pos;
      run.pieces.push_back(p);
    }
  }
  void Arc(P2 c, double r, double a0_deg, double sweep_deg) {
    const double a1_deg = a0_deg + sweep_deg;
    const P2 from = st.pos;
    st.pos = {c.x + r * std::cos(a1_deg * kPi / 180.0), c.y + r * std::sin(a1_deg * kPi / 180.0)};
    if (st.pen_down) {
      ShpPiece p;
      p.arc = true;
      p.a = from;
      p.b = st.pos;
      p.c = c;
      p.r = r;
      p.a0 = a0_deg;
      p.a1 = a1_deg;
      run.pieces.push_back(p);
    }
  }
  void BulgeArc(double dx, double dy, int h) {
    if (dx == 0 && dy == 0) return;
    if (h == 0) { Move(dx, dy); return; }
    const double b = h / 127.0;
    const double chord = std::hypot(dx, dy);
    const double sweep = 4.0 * std::atan(b);  // signed, radians
    const double r = chord / (2.0 * std::sin(std::fabs(sweep) / 2.0));
    const P2 p = st.pos, q{p.x + dx, p.y + dy};
    const P2 m{(p.x + q.x) / 2, (p.y + q.y) / 2};
    const P2 left{-dy / chord, dx / chord};
    const double d = (chord / 2.0) * (1.0 - b * b) / (2.0 * b);
    const P2 c{m.x + d * left.x, m.y + d * left.y};
    const double a0 = Deg(std::atan2(p.y - c.y, p.x - c.x));
    Arc(c, r, a0, Deg(sweep));
  }

  // Runs `bytes` of shape `number`; false after an error.
  bool Run(int number, const ShpBytes& bytes) {
    if (++depth > 32) { --depth; return Fail("shape " + std::to_string(number) + ": sub-shapes nest too deep"); }
    size_t i = 0;
    bool skip_next = false;  // set by code 14 when the text is horizontal
    auto need = [&](size_t n) { return i + n <= bytes.size(); };
    while (i < bytes.size()) {
      const uint8_t b = bytes[i++];
      const bool skip = skip_next;
      if (b != 14) skip_next = false;
      if (b >= 15) {
        if (skip) continue;
        const int len = b >> 4, dir = b & 15;
        Move(len * kDirX[dir] * st.scale, len * kDirY[dir] * st.scale);
        continue;
      }
      switch (b) {
        case 0:
          --depth;
          return true;
        case 1:
          if (!skip) st.pen_down = true;
          break;
        case 2:
          if (!skip) st.pen_down = false;
          break;
        case 3:
        case 4: {
          if (!need(1)) { --depth; return Fail("shape " + std::to_string(number) + ": a scale code lacks its byte"); }
          const uint8_t k = bytes[i++];
          if (skip) break;
          if (k == 0) { --depth; return Fail("shape " + std::to_string(number) + ": a scale of 0"); }
          if (b == 3) st.scale /= k;
          else st.scale *= k;
          break;
        }
        case 5:
          if (!skip) {
            if (st.stack.size() >= 4) { --depth; return Fail("Position stack overflow in shape " + std::to_string(number)); }
            st.stack.push_back(st.pos);
          }
          break;
        case 6:
          if (!skip) {
            if (st.stack.empty()) { --depth; return Fail("Position stack underflow in shape " + std::to_string(number)); }
            st.pos = st.stack.back();
            st.stack.pop_back();
          }
          break;
        case 7: {
          if (!need(1)) { --depth; return Fail("shape " + std::to_string(number) + ": a sub-shape code lacks its byte"); }
          const int sub = bytes[i++];
          if (skip) break;
          const auto it = lib.find(sub);
          if (it == lib.end()) { --depth; return Fail("shape " + std::to_string(number) + ": sub-shape " + std::to_string(sub) + " is not defined"); }
          if (!Run(sub, it->second.bytes)) { --depth; return false; }
          break;
        }
        case 8: {
          if (!need(2)) { --depth; return Fail("shape " + std::to_string(number) + ": a displacement lacks its bytes"); }
          const int dx = Sgn(bytes[i]), dy = Sgn(bytes[i + 1]);
          i += 2;
          if (!skip) Move(dx * st.scale, dy * st.scale);
          break;
        }
        case 9: {
          while (true) {
            if (!need(2)) { --depth; return Fail("shape " + std::to_string(number) + ": a displacement list is not closed by (0,0)"); }
            const int dx = Sgn(bytes[i]), dy = Sgn(bytes[i + 1]);
            i += 2;
            if (dx == 0 && dy == 0) break;
            if (!skip) Move(dx * st.scale, dy * st.scale);
          }
          break;
        }
        case 10: {
          if (!need(2)) { --depth; return Fail("shape " + std::to_string(number) + ": an octant arc lacks its bytes"); }
          const double r = bytes[i] * st.scale;
          const int v = Sgn(bytes[i + 1]);
          i += 2;
          if (skip) break;
          const bool cw = v < 0;
          const int m = cw ? -v : v;
          const int s = (m >> 4) & 7;
          int c = m & 15;
          if (c == 0) c = 8;
          const double a0 = s * 45.0;
          const P2 centre{st.pos.x - r * std::cos(a0 * kPi / 180.0), st.pos.y - r * std::sin(a0 * kPi / 180.0)};
          Arc(centre, r, a0, cw ? -c * 45.0 : c * 45.0);
          break;
        }
        case 11:
          --depth;
          return Fail("shape " + std::to_string(number) + ": the fractional arc code 11 is not interpreted");
        case 12: {
          if (!need(3)) { --depth; return Fail("shape " + std::to_string(number) + ": a bulge arc lacks its bytes"); }
          const int dx = Sgn(bytes[i]), dy = Sgn(bytes[i + 1]), h = Sgn(bytes[i + 2]);
          i += 3;
          if (!skip) BulgeArc(dx * st.scale, dy * st.scale, h);
          break;
        }
        case 13: {
          while (true) {
            if (!need(2)) { --depth; return Fail("shape " + std::to_string(number) + ": a bulge arc list is not closed by (0,0)"); }
            const int dx = Sgn(bytes[i]), dy = Sgn(bytes[i + 1]);
            i += 2;
            if (dx == 0 && dy == 0) break;
            if (!need(1)) { --depth; return Fail("shape " + std::to_string(number) + ": a bulge arc lacks its bulge"); }
            const int h = Sgn(bytes[i++]);
            if (!skip) BulgeArc(dx * st.scale, dy * st.scale, h);
          }
          break;
        }
        case 14:
          skip_next = !st.vertical;
          break;
      }
    }
    --depth;
    return true;
  }
};
}  // namespace shp_detail

// Runs shape `number` of `lib` from the state `st` (the pen, scale and stack carry on in `st`).
inline ShpRun InterpretShape(const ShpLib& lib, int number, ShpState& st) {
  ShpRun run;
  const auto it = lib.find(number);
  if (it == lib.end()) {
    run.ok = false;
    run.error = "shape " + std::to_string(number) + " is not defined";
    run.pos = st.pos;
    return run;
  }
  shp_detail::Machine m{lib, st, run};
  m.Run(number, it->second.bytes);
  run.pos = st.pos;
  run.pen_down = st.pen_down;
  run.scale = st.scale;
  return run;
}
// A fresh state at the origin: pen down, scale 1, empty stack.
inline ShpState ShpStart(bool vertical = false) {
  ShpState s;
  s.vertical = vertical;
  return s;
}

// ===========================================================================================================================
// Text fonts.
struct ShpFont {
  bool ok = false;
  std::string error;
  std::string name;
  int above = 0, below = 0, modes = 0;
  ShpLib lib;
};
// A font from shape-file text: shape 0 holds four bytes (above, below, modes, 0) and gives the font its name; modes 0 is horizontal text only, 2 horizontal or
// vertical. A file with a problem in its text, without shape 0, with a shape 0 of another length, an above of 0 or modes other than 0 and 2 is no font.
inline ShpFont LoadShpFont(const std::string& text) {
  ShpFont f;
  std::vector<std::string> errors;
  if (ParseShpSource(text, f.lib, &errors) != 0) { f.error = errors.empty() ? "bad shape text" : errors[0]; return f; }
  const auto it = f.lib.find(0);
  if (it == f.lib.end()) { f.error = "the font has no shape 0"; return f; }
  const ShpBytes& b = it->second.bytes;
  if (b.size() != 4) { f.error = "shape 0 has to be four bytes: above, below, modes and 0"; return f; }
  if (b[0] == 0) { f.error = "above is 0"; return f; }
  if (b[2] != 0 && b[2] != 2) { f.error = "modes has to be 0 or 2"; return f; }
  f.name = it->second.name;
  f.above = b[0];
  f.below = b[1];
  f.modes = b[2];
  f.ok = true;
  return f;
}

struct ShpGlyph {
  int code = 0;
  P2 origin;  // where the character starts (the pen position after the characters before it, scaled to the text height)
  bool drawn = false;
};
struct ShpLayout {
  bool ok = true;
  std::string error;
  std::vector<ShpGlyph> glyphs;
  std::vector<ShpPiece> pieces;  // all pen-down pieces, scaled to the text height
  P2 end;                        // the pen after the last character
  std::vector<int> missing;      // character codes the font has no shape for
};
// Draws `text` at height `height` (the above value of the font stands for one text height) starting at the origin. A character is drawn by its shape (shape number =
// character code); shape 10 (LF) moves to the next line: the start x stays and the vertical move of that shape is added (a font without shape 10 has no line
// spacing and a line feed in the text is an error). A character without a shape is left out and listed. The length scale left by a character (3, 4) carries on to the
// next character; every character starts with the pen down. Vertical text needs modes 2.
inline ShpLayout LayoutShpText(const ShpFont& font, const std::string& text, double height, bool vertical = false) {
  ShpLayout out;
  if (!font.ok || !(height > 0)) { out.ok = false; out.error = "no font or height"; return out; }
  if (vertical && font.modes != 2) { out.ok = false; out.error = "the font does not allow vertical text"; return out; }
  const double k = height / font.above;
  ShpState st = ShpStart(vertical);
  double line_x = 0;
  for (unsigned char ch : text) {
    ShpGlyph g;
    g.code = ch;
    g.origin = {st.pos.x * k, st.pos.y * k};
    if (ch == 10) {
      const auto it = font.lib.find(10);
      if (it == font.lib.end()) { out.ok = false; out.error = "the font has no line feed shape 10"; return out; }
      ShpState lf = ShpStart(vertical);
      const ShpRun r = InterpretShape(font.lib, 10, lf);
      if (!r.ok) { out.ok = false; out.error = r.error; return out; }
      st.pos = {line_x + r.pos.x, st.pos.y + r.pos.y};
      out.glyphs.push_back(g);
      continue;
    }
    if (ch == 0 || font.lib.find(ch) == font.lib.end()) {
      out.missing.push_back(ch);
      out.glyphs.push_back(g);
      continue;
    }
    st.pen_down = true;
    const ShpRun r = InterpretShape(font.lib, ch, st);
    if (!r.ok) { out.ok = false; out.error = r.error; return out; }
    g.drawn = true;
    for (ShpPiece p : r.pieces) {
      p.a = {p.a.x * k, p.a.y * k};
      p.b = {p.b.x * k, p.b.y * k};
      p.c = {p.c.x * k, p.c.y * k};
      p.r *= k;
      out.pieces.push_back(p);
    }
    out.glyphs.push_back(g);
  }
  out.end = {st.pos.x * k, st.pos.y * k};
  return out;
}

// ===========================================================================================================================
// A shape definition from geometry.
struct MadeShape {
  bool ok = false;
  std::string error;
  int first = 0;                    // the number of the shape to draw
  std::vector<int> numbers;         // every shape made: `first` and its sub-shapes in order
  ShpLib lib;                       // the shapes
  int ignored_points = 0, ignored_segments = 0;
  std::string text;                 // shape-file text of all the shapes
};
// Makes a shape from `strokes` (each a list of points: a line is two points, a polyline more; coordinates times `units` and rounded to whole numbers are the shape
// units). A stroke of one point is ignored (counted), and so is every zero-length segment (two equal points once rounded; counted). The shape starts at the origin with
// a pen-up code; each stroke moves to its first point with the pen up (code 9) and draws its segments with the pen down (code 9), a displacement beyond +-127 is split into
// several. When the next displacement pair would take a shape past `limit` bytes (default 2000, the end byte and the call of the next part included) the shape calls a new
// sub-shape (code 7) and carries on in it; sub-shapes have the numbers first + 1, first + 2, ... Every shape ends with 0. The pen is left where the last stroke ends.
inline MadeShape MakeShapeFromStrokes(const std::vector<std::vector<P2>>& strokes, int first, const std::string& name, double units = 1.0, size_t limit = 2000) {
  MadeShape m;
  if (first < 1 || first > 255 || limit < 12 || !(units > 0)) { m.error = "bad number, size limit or units"; return m; }
  m.first = first;
  std::vector<std::pair<bool, std::pair<int, int>>> moves;  // (pen down, displacement) in order; displacements are within +-127
  int cx = 0, cy = 0;
  auto go = [&](bool down, int tx, int ty) {
    int dx = tx - cx, dy = ty - cy;
    while (dx != 0 || dy != 0) {
      const int sx = dx > 127 ? 127 : dx < -127 ? -127 : dx;
      const int sy = dy > 127 ? 127 : dy < -127 ? -127 : dy;
      moves.push_back({down, {sx, sy}});
      dx -= sx;
      dy -= sy;
    }
    cx = tx;
    cy = ty;
  };
  for (const auto& s : strokes) {
    std::vector<std::pair<int, int>> pts;
    for (const P2& p : s) pts.push_back({static_cast<int>(std::lround(p.x * units)), static_cast<int>(std::lround(p.y * units))});
    if (pts.size() < 2) { ++m.ignored_points; continue; }
    // Drop zero-length segments.
    std::vector<std::pair<int, int>> kept{pts[0]};
    for (size_t i = 1; i < pts.size(); ++i) {
      if (pts[i] == kept.back()) { ++m.ignored_segments; continue; }
      kept.push_back(pts[i]);
    }
    if (kept.size() < 2) continue;
    go(false, kept[0].first, kept[0].second);
    for (size_t i = 1; i < kept.size(); ++i) go(true, kept[i].first, kept[i].second);
  }
  // Pack the moves into shapes. The interpreter starts with the pen down, so the first move of a shape that begins with a pen-up move writes a 2.
  std::vector<ShpBytes> shapes(1);
  bool list_open = false;
  bool pen_down = true;
  auto close_list = [&]() {
    if (list_open) { shapes.back().push_back(0); shapes.back().push_back(0); list_open = false; }
  };
  for (const auto& mv : moves) {
    const bool change = mv.first != pen_down;
    const size_t need = (list_open && change ? 2 : 0) + (change ? 1 : 0) + ((!list_open || change) ? 1 : 0) + 2 + 2 + 3;
    if (shapes.back().size() + need > limit) {
      close_list();
      shapes.back().push_back(7);
      shapes.back().push_back(static_cast<uint8_t>(first + static_cast<int>(shapes.size())));
      shapes.back().push_back(0);
      shapes.emplace_back();
    }
    if (change) {
      close_list();
      shapes.back().push_back(mv.first ? 1 : 2);
      pen_down = mv.first;
    }
    if (!list_open) { shapes.back().push_back(9); list_open = true; }
    shapes.back().push_back(static_cast<uint8_t>(static_cast<int8_t>(mv.second.first)));
    shapes.back().push_back(static_cast<uint8_t>(static_cast<int8_t>(mv.second.second)));
  }
  close_list();
  shapes.back().push_back(0);
  std::ostringstream txt;
  for (size_t k = 0; k < shapes.size(); ++k) {
    const int num = first + static_cast<int>(k);
    if (num > 255) { m.error = "too many sub-shapes"; return m; }
    ShpDef d;
    d.name = k == 0 ? name : name + std::to_string(k);
    d.bytes = shapes[k];
    m.lib[num] = d;
    m.numbers.push_back(num);
    txt << "*" << num << "," << d.bytes.size() << "," << d.name << "\n";
    for (size_t q = 0; q < d.bytes.size(); ++q) txt << (q ? "," : "") << static_cast<int>(d.bytes[q]);
    txt << "\n";
  }
  m.text = txt.str();
  m.ok = true;
  return m;
}

}  // namespace dino8::kernel::cad2d::sq23
