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

// The text is read through std::string's guaranteed terminating NUL, so a percent pair at the very end simply has no third character.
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
    if (in[i] == '%' && in[i + 1] == '%') {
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

// The result of looking a name up: the base pattern and the factor of the variant (1 for a base name, 0.5 for the suffix 2, 2 for the suffix X2).
struct Resolved {
  bool found = false;
  std::vector<double> base;
  double factor;
};

// Finds a base name or a variant (names compared without regard to letter case).
inline Resolved ResolveLinetype(const std::string& name) {
  struct Variant {
    const char* suffix;
    double factor;
  };
  static const Variant variants[] = {{"X2", 2.0}, {"2", 0.5}, {"", 1.0}};
  const std::string n = UpperAscii(name);
  for (const Variant& v : variants) {
    const std::string suffix = v.suffix;
    const size_t at = n.rfind(suffix);
    if (at == std::string::npos || at + suffix.size() != n.size()) continue;
    const std::string head = n.substr(0, at);
    for (const NamedLinetype& t : BaseLinetypes()) {
      if (head == t.name) {
        Resolved r;
        r.found = true;
        r.base = t.pattern;
        r.factor = v.factor;
        return r;
      }
    }
  }
  return Resolved();
}

// The pattern of a named linetype with every length multiplied by the factor of its variant; empty when the name is unknown.
inline std::vector<double> ScaledPattern(const std::string& name) {
  Resolved r = ResolveLinetype(name);
  for (double& e : r.base) e *= r.factor;
  return r.base;
}

// Lays a named linetype (base or variant) along a straight line; `ltscale` is the global linetype scale.
inline sq12::LtLayout LayoutNamedLinetype(const std::string& name, double length, double ltscale) {
  const Resolved r = ResolveLinetype(name);
  if (!r.found) {
    sq12::LtLayout none;
    none.error = "unknown linetype";
    return none;
  }
  return sq12::LayoutLinetype(r.base, length, ltscale * r.factor);
}

}  // namespace dino8::kernel::cad2d::censusonehundredtwelve
