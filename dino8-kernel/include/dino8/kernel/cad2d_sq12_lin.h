#pragma once

// SQ12 drafting, linetypes and hatch pattern libraries (header only, namespace dino8::kernel::cad2d::sq12):
//  * how a simple linetype pattern (the numbers of a LIN file line "A,dash,-space,0,...") is laid out along a line or a polyline;
//  * hatch patterns read from PAT text (a name line and one line family per row of numbers);
//  * the choice of the LIN and PAT library files along the support paths.
// Written from the public file layouts (LIN and PAT are plain text) and from plane geometry; no vendor code or text.

#include <cctype>
#include <cmath>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_draft_extra.h"
#include "dino8/kernel/cad2d_sysvars.h"
#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d::sq12 {

// ===========================================================================================================================
// Laying a simple linetype along a line.
//
// The pattern is the list of numbers of the definition: a positive number is a dash (pen down), a negative one a space (pen up), 0 a dot.
// The first number must be a dash and the pattern must contain at least one space. One repeat is the sum of the absolute lengths. The
// pattern starts at the start of the line with its first dash; it is repeated whole as often as a whole repeat AND a closing dash (as
// long as the first dash) still fit, and the closing dash sits flush at the end of the line, so a line always ends with a dash. Any
// length left over between the last whole repeat and the closing dash widens the last space. A line too short for one repeat and the
// closing dash is drawn as one continuous dash. `scale` multiplies every length of the pattern (LTSCALE).
struct LtPiece {
  double from = 0, to = 0;  // distances along the line; a dot has from == to
  bool dot = false;
};
struct LtLayout {
  bool ok = false;
  std::string error;
  std::vector<LtPiece> pieces;
};
inline LtLayout LayoutLinetype(const std::vector<double>& pattern, double length, double scale = 1.0) {
  LtLayout r;
  if (pattern.empty()) { r.error = "empty pattern"; return r; }
  if (!(scale > 0) || !std::isfinite(scale)) { r.error = "scale must be positive"; return r; }
  if (!(length > 0) || !std::isfinite(length)) { r.error = "length must be positive"; return r; }
  bool has_space = false;
  double period = 0;
  for (double e : pattern) {
    if (!std::isfinite(e)) { r.error = "pattern has a value that is not a number"; return r; }
    if (e < 0) has_space = true;
    period += std::fabs(e) * scale;
  }
  if (!(pattern[0] > 0)) { r.error = "the first element must be a dash"; return r; }
  if (!has_space) { r.error = "the pattern has no space"; return r; }
  const double d0 = pattern[0] * scale;
  if (length < d0 + period - 1e-12) {
    r.pieces.push_back({0, length, false});
    r.ok = true;
    return r;
  }
  const long long n = static_cast<long long>(std::floor((length - d0) / period + 1e-9));
  auto add_dash = [&](double a, double b) {
    if (!r.pieces.empty() && !r.pieces.back().dot && std::fabs(r.pieces.back().to - a) < 1e-12) r.pieces.back().to = b;
    else r.pieces.push_back({a, b, false});
  };
  double pos = 0;
  for (long long k = 0; k < n; ++k) {
    for (double e : pattern) {
      const double len = std::fabs(e) * scale;
      if (e > 0) add_dash(pos, pos + len);
      else if (e == 0) r.pieces.push_back({pos, pos, true});
      pos += len;
    }
  }
  add_dash(length - d0, length);
  r.ok = true;
  return r;
}
// The pieces drawn along a polyline: the pattern runs on over the corners (distances are measured along the polyline). Each dash is the
// list of points it passes (its two ends and every vertex between them); a dot is one point.
struct DrawnPiece {
  std::vector<P2> pts;
  bool dot = false;
};
inline std::vector<DrawnPiece> LinetypeAlongPolyline(const std::vector<double>& pattern, const std::vector<P2>& poly, double scale, bool* ok = nullptr) {
  std::vector<DrawnPiece> out;
  if (ok) *ok = false;
  if (poly.size() < 2) return out;
  std::vector<double> cum(poly.size(), 0.0);
  for (size_t i = 1; i < poly.size(); ++i) cum[i] = cum[i - 1] + Dist(poly[i - 1], poly[i]);
  const LtLayout lay = LayoutLinetype(pattern, cum.back(), scale);
  if (!lay.ok) return out;
  auto at = [&](double d) {
    size_t i = 1;
    while (i + 1 < poly.size() && cum[i] < d) ++i;
    const double seg = cum[i] - cum[i - 1];
    const double t = seg > 0 ? (d - cum[i - 1]) / seg : 0.0;
    return P2{poly[i - 1].x + t * (poly[i].x - poly[i - 1].x), poly[i - 1].y + t * (poly[i].y - poly[i - 1].y)};
  };
  for (const LtPiece& p : lay.pieces) {
    DrawnPiece dp;
    dp.dot = p.dot;
    dp.pts.push_back(at(p.from));
    if (!p.dot) {
      for (size_t i = 1; i + 1 < poly.size(); ++i)
        if (cum[i] > p.from + 1e-12 && cum[i] < p.to - 1e-12) dp.pts.push_back(poly[i]);
      dp.pts.push_back(at(p.to));
    }
    out.push_back(dp);
  }
  if (ok) *ok = true;
  return out;
}

// ===========================================================================================================================
// Hatch patterns (PAT text). "*NAME[, description]" starts a pattern; every following row is one line family
//   angle, x-origin, y-origin, delta-x, delta-y [, dash, -space, ...]
// where delta-x is the shift of each next line along the line direction and delta-y the perpendicular distance between lines. Lines whose
// first character is ';' and empty lines are skipped. A pattern with no row, or with a row that has fewer than five numbers or more than six dash numbers
// (eleven numbers in all), a value that is not a number or a zero delta-y, is not loaded at all.
struct PatLine {
  double angle_deg = 0, x0 = 0, y0 = 0, dx = 0, dy = 0;
  std::vector<double> dashes;
};
struct HatchPattern {
  std::string name, description;
  std::vector<PatLine> lines;
};
inline std::vector<HatchPattern> ParsePat(const std::string& text) {
  std::vector<HatchPattern> out;
  std::istringstream in(text);
  std::string line;
  HatchPattern cur;
  bool open = false, bad = false;
  auto close = [&]() {
    if (open && !bad && !cur.lines.empty()) out.push_back(cur);
    open = false;
    bad = false;
  };
  while (std::getline(in, line)) {
    line = dx::TrimLin(line);
    if (line.empty() || line[0] == ';') continue;
    if (line[0] == '*') {
      close();
      const size_t comma = line.find(',');
      cur = HatchPattern();
      cur.name = dx::TrimLin(line.substr(1, comma == std::string::npos ? std::string::npos : comma - 1));
      cur.description = comma == std::string::npos ? "" : dx::TrimLin(line.substr(comma + 1));
      open = !cur.name.empty();
      continue;
    }
    if (!open || bad) continue;
    std::vector<double> v;
    size_t pos = 0;
    while (pos <= line.size()) {
      const size_t comma = line.find(',', pos);
      const std::string part = dx::TrimLin(line.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos));
      char* end = nullptr;
      const double x = std::strtod(part.c_str(), &end);
      if (part.empty() || end == part.c_str() || *end != '\0' || !std::isfinite(x)) { bad = true; break; }
      v.push_back(x);
      if (comma == std::string::npos) break;
      pos = comma + 1;
    }
    if (bad || v.size() < 5 || v[4] == 0 || v.size() > 11) { bad = true; continue; }  // up to six dash numbers per line (SQ23)
    PatLine pl;
    pl.angle_deg = v[0];
    pl.x0 = v[1];
    pl.y0 = v[2];
    pl.dx = v[3];
    pl.dy = v[4];
    pl.dashes.assign(v.begin() + 5, v.end());
    cur.lines.push_back(pl);
  }
  close();
  return out;
}
// The shift from one line of a family to the next, in drawing coordinates: (dx, dy) turned by the line angle.
inline P2 PatStep(const PatLine& l) {
  const double a = l.angle_deg * kPi / 180.0, c = std::cos(a), s = std::sin(a);
  return {c * l.dx - s * l.dy, s * l.dx + c * l.dy};
}
// A point of the n-th line of the family (n may be negative).
inline P2 PatLineOrigin(const PatLine& l, int n) {
  const P2 st = PatStep(l);
  return {l.x0 + n * st.x, l.y0 + n * st.y};
}
inline const HatchPattern* FindPattern(const std::vector<HatchPattern>& list, const std::string& name) {
  for (const HatchPattern& p : list)
    if (sv::Up(p.name) == sv::Up(name)) return &p;
  return nullptr;
}

// ===========================================================================================================================
// Library files along the support paths.
// The library file of a unit system is "dino8.<ext>" (inch drawings, MEASUREMENT 0) or "dino8iso.<ext>" (metric, MEASUREMENT 1). The
// support paths are searched in order and the first directory that has the file wins; the file of the other unit system is not used.
struct LibraryFile {
  bool found = false;
  std::string path, text;
};
inline std::string LibraryFileName(const std::string& ext, bool metric) { return std::string(metric ? "dino8iso." : "dino8.") + ext; }
inline LibraryFile FindLibrary(const std::vector<std::string>& support_paths, const std::string& ext, bool metric,
                               const std::function<bool(const std::string&, std::string&)>& read) {
  LibraryFile r;
  for (const std::string& dir : support_paths) {
    const std::string path = dir.empty() || dir.back() == '/' ? dir + LibraryFileName(ext, metric) : dir + "/" + LibraryFileName(ext, metric);
    std::string t;
    if (read(path, t)) {
      r.found = true;
      r.path = path;
      r.text = t;
      return r;
    }
  }
  return r;
}
struct Libraries {
  LibraryFile lin_file, pat_file;
  std::vector<dx::Linetype> linetypes;
  std::vector<HatchPattern> patterns;
};
// Loads the linetypes and the hatch patterns for the drawing's unit system (MEASUREMENT of the store).
inline Libraries LoadLibraries(const sv::Store& s, const std::vector<std::string>& support_paths, const std::function<bool(const std::string&, std::string&)>& read) {
  Libraries l;
  const bool metric = s.Num("MEASUREMENT") == 1;
  l.lin_file = FindLibrary(support_paths, "lin", metric, read);
  l.pat_file = FindLibrary(support_paths, "pat", metric, read);
  if (l.lin_file.found) l.linetypes = dx::ParseLin(l.lin_file.text);
  if (l.pat_file.found) l.patterns = ParsePat(l.pat_file.text);
  return l;
}

}  // namespace dino8::kernel::cad2d::sq12
