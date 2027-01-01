#pragma once

// Drafting text codes with toggles and the scaled linetype variants (header only, namespace dino8::kernel::cad2d::censusonehundredtwelve).
//  * ExpandPercentRuns: the percent codes of single-line text. %%o and %%u (either letter case) switch overline and underline on and off;
//    %%d, %%p and %%c and the escape \U+XXXX become their symbols as in dx::ExpandTextCodes. The result is a list of runs of equal format.
//  * A small library of named linetypes (own numbers, written for this program): eight base names and, for each, the variant with the
//    suffix 2 (every length halved) and the variant with the suffix X2 (every length doubled). The pattern of a variant is the base
//    pattern times its factor; a variant is laid out along a line as the base pattern with the scale multiplied by the factor.

#include <cctype>
#include <cstddef>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_draft_extra.h"
#include "dino8/kernel/cad2d_sq12_lin.h"

namespace dino8::kernel::cad2d::censusonehundredtwelve {

// ===========================================================================================================================
// Percent codes that switch a line on and off.
struct TextSeg {
  std::string text;
  bool overline = false, underline = false;
};

inline std::vector<TextSeg> ExpandPercentRuns(const std::string& in) {
  std::vector<TextSeg> out;
  bool over = false, under = false;
  std::string chunk;
  auto flush = [&]() {
    if (chunk.empty()) return;
    const std::string t = dx::ExpandTextCodes(chunk);
    chunk.clear();
    if (!out.empty() && out.back().overline == over && out.back().underline == under) out.back().text += t;
    else out.push_back({t, over, under});
  };
  size_t i = 0;
  while (i < in.size()) {
    if (in[i] == '%' && i + 2 < in.size() && in[i + 1] == '%') {
      const char c = static_cast<char>(std::tolower(static_cast<unsigned char>(in[i + 2])));
      if (c == 'o' || c == 'u') {
        flush();
        if (c == 'o') over = !over;
        else under = !under;
        i += 3;
        continue;
      }
    }
    chunk.push_back(in[i++]);
  }
  flush();
  return out;
}

// ===========================================================================================================================
// Named linetypes and their half and double scale variants.
struct NamedLinetype {
  const char* name;
  std::vector<double> pattern;  // dash (+), space (-), dot (0); the unit is the drawing unit
};

inline const std::vector<NamedLinetype>& BaseLinetypes() {
  static const std::vector<NamedLinetype> table = {
      {"BORDER", {0.5, -0.25, 0.5, -0.25, 0.0, -0.25}},
      {"CENTER", {1.25, -0.25, 0.25, -0.25}},
      {"DASHDOT", {0.5, -0.25, 0.0, -0.25}},
      {"DASHED", {0.5, -0.25}},
      {"DIVIDE", {0.5, -0.25, 0.0, -0.25, 0.0, -0.25}},
      {"DOT", {0.05, -0.25}},
      {"HIDDEN", {0.25, -0.125}},
      {"PHANTOM", {1.25, -0.25, 0.25, -0.25, 0.25, -0.25}},
  };
  return table;
}

inline std::string UpperAscii(std::string s) {
  for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}

// Finds a base name or a variant (names compared without regard to letter case). On success `base` is the base pattern and `factor` is 1 for
// a base name, 0.5 for a name with the suffix 2 and 2 for a name with the suffix X2; otherwise false and the outputs are untouched.
inline bool ResolveLinetype(const std::string& name, std::vector<double>& base, double& factor) {
  std::string n = UpperAscii(name);
  double f = 1.0;
  if (n.size() > 2 && n.compare(n.size() - 2, 2, "X2") == 0) {
    f = 2.0;
    n.resize(n.size() - 2);
  } else if (n.size() > 1 && n.back() == '2') {
    f = 0.5;
    n.pop_back();
  }
  for (const NamedLinetype& t : BaseLinetypes()) {
    if (n == t.name) {
      base = t.pattern;
      factor = f;
      return true;
    }
  }
  return false;
}

// The pattern of a named linetype with every length multiplied by the factor of its variant; empty when the name is unknown.
inline std::vector<double> ScaledPattern(const std::string& name) {
  std::vector<double> base;
  double f = 1.0;
  if (!ResolveLinetype(name, base, f)) return {};
  for (double& e : base) e *= f;
  return base;
}

// Lays a named linetype (base or variant) along a straight line; `ltscale` is the global linetype scale.
inline sq12::LtLayout LayoutNamedLinetype(const std::string& name, double length, double ltscale) {
  std::vector<double> base;
  double f = 1.0;
  if (!ResolveLinetype(name, base, f)) {
    sq12::LtLayout r;
    r.error = "unknown linetype";
    return r;
  }
  return sq12::LayoutLinetype(base, length, ltscale * f);
}

}  // namespace dino8::kernel::cad2d::censusonehundredtwelve
