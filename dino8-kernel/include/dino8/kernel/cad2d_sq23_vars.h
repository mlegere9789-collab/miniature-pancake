#pragma once

// SQ23 drafting: three settings with a plain effect (header only, namespace dino8::kernel::cad2d::sq23).
//  * ERHIGHLIGHT: with 1, picking drawing objects that belong to external references highlights those references (each once, in the order first picked) in the references
//    palette; with 0 nothing is highlighted.
//  * TEXTOUTPUTFILEFORMAT: the bytes of a text log file written from UTF-8 text: 0 one byte per character (a character above U+00FF is written as '?'), 1 UTF-8 with the
//    byte order mark EF BB BF, 2 UTF-16 little endian with the mark FF FE, 3 UTF-16 big endian with the mark FE FF; characters beyond U+FFFF are surrogate pairs; a byte
//    sequence that is not valid UTF-8 is written as U+FFFD (as '?' in the single-byte form).
//  * Snap spacing with equal X and Y: the snap interval along X and Y (SNAPUNIT), kept equal when the equal setting is on. Turning it on makes Y equal to X; while it is on
//    entering X or Y sets both. Every spacing has to be a positive finite number, or nothing changes. The grid spacing is not touched.

#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sysvars.h"

namespace dino8::kernel::cad2d::sq23 {

struct PickedObject {
  std::string xref;  // the name of the external reference the object belongs to; empty for an object of the drawing itself
};
inline std::vector<std::string> HighlightedReferences(const sv::Store& s, const std::vector<PickedObject>& picked) {
  std::vector<std::string> out;
  if (s.Num("ERHIGHLIGHT") == 0) return out;
  for (const PickedObject& p : picked) {
    if (p.xref.empty()) continue;
    bool seen = false;
    for (const std::string& n : out) seen = seen || n == p.xref;
    if (!seen) out.push_back(p.xref);
  }
  return out;
}

namespace vars_detail {
// Decodes UTF-8 into code points; a malformed sequence gives U+FFFD for each of its bytes that cannot be read.
inline std::vector<unsigned> DecodeUtf8(const std::string& t) {
  std::vector<unsigned> cps;
  for (size_t i = 0; i < t.size();) {
    const unsigned char c = static_cast<unsigned char>(t[i]);
    int n = 0;
    unsigned cp = 0, min = 0;
    if (c < 0x80) { cps.push_back(c); ++i; continue; }
    if ((c & 0xE0) == 0xC0) { n = 1; cp = c & 0x1F; min = 0x80; }
    else if ((c & 0xF0) == 0xE0) { n = 2; cp = c & 0x0F; min = 0x800; }
    else if ((c & 0xF8) == 0xF0) { n = 3; cp = c & 0x07; min = 0x10000; }
    else { cps.push_back(0xFFFD); ++i; continue; }
    bool ok = i + static_cast<size_t>(n) < t.size();  // the continuation bytes are all there
    for (int k = 1; ok && k <= n; ++k) {
      const unsigned char d = static_cast<unsigned char>(t[i + k]);
      if ((d & 0xC0) != 0x80) { ok = false; break; }
      cp = (cp << 6) | (d & 0x3F);
    }
    if (!ok || cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) { cps.push_back(0xFFFD); ++i; continue; }
    cps.push_back(cp);
    i += static_cast<size_t>(n) + 1;
  }
  return cps;
}
}  // namespace vars_detail

inline std::string EncodeLogText(const sv::Store& s, const std::string& utf8) {
  const int fmt = static_cast<int>(s.Num("TEXTOUTPUTFILEFORMAT"));
  const std::vector<unsigned> cps = vars_detail::DecodeUtf8(utf8);
  std::string out;
  if (fmt == 0) {
    for (unsigned cp : cps) out.push_back(cp <= 0xFF ? static_cast<char>(cp) : '?');
    return out;
  }
  if (fmt == 1) {
    out = "\xEF\xBB\xBF";
    for (unsigned cp : cps) {
      if (cp < 0x80) out.push_back(static_cast<char>(cp));
      else if (cp < 0x800) { out.push_back(static_cast<char>(0xC0 | (cp >> 6))); out.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
      else if (cp < 0x10000) { out.push_back(static_cast<char>(0xE0 | (cp >> 12))); out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F))); out.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
      else { out.push_back(static_cast<char>(0xF0 | (cp >> 18))); out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F))); out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F))); out.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
    }
    return out;
  }
  const bool le = fmt == 2;
  auto unit = [&](unsigned u) {
    const char lo = static_cast<char>(u & 0xFF), hi = static_cast<char>((u >> 8) & 0xFF);
    if (le) { out.push_back(lo); out.push_back(hi); }
    else { out.push_back(hi); out.push_back(lo); }
  };
  unit(0xFEFF);
  for (unsigned cp : cps) {
    if (cp < 0x10000) unit(cp);
    else {
      const unsigned v = cp - 0x10000;
      unit(0xD800 + (v >> 10));
      unit(0xDC00 + (v & 0x3FF));
    }
  }
  return out;
}

// The snap interval along X and Y of the store and the "equal X and Y" setting.
class SnapSpacing {
 public:
  explicit SnapSpacing(sv::Store& s) : s_(s) {}
  bool Equal() const { return equal_; }
  // Turning the setting on makes Y equal to X.
  bool SetEqual(bool on) {
    if (on) {
      double x = 0, y = 0;
      if (!s_.GetPoint("SNAPUNIT", x, y)) return false;
      if (s_.SetPoint("SNAPUNIT", x, x) != sv::Res::Ok) return false;
    }
    equal_ = on;
    return true;
  }
  // Enters the X spacing (with the setting on, Y follows).
  bool EnterX(double x) {
    if (!(x > 0) || !std::isfinite(x)) return false;
    double ox = 0, oy = 0;
    if (!s_.GetPoint("SNAPUNIT", ox, oy)) return false;
    return s_.SetPoint("SNAPUNIT", x, equal_ ? x : oy) == sv::Res::Ok;
  }
  // Enters the Y spacing (with the setting on, X follows).
  bool EnterY(double y) {
    if (!(y > 0) || !std::isfinite(y)) return false;
    double ox = 0, oy = 0;
    if (!s_.GetPoint("SNAPUNIT", ox, oy)) return false;
    return s_.SetPoint("SNAPUNIT", equal_ ? y : ox, y) == sv::Res::Ok;
  }
  void Get(double& x, double& y) const { s_.GetPoint("SNAPUNIT", x, y); }

 private:
  sv::Store& s_;
  bool equal_ = false;
};

}  // namespace dino8::kernel::cad2d::sq23
