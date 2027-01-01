// Shared checks of the census112 family (multiline text codes, percent codes, UTF-8 escape and the scaled linetype variants).
// Expected values are in data/fam_censusonehundredtwelve_data.h, written by tools/xo/family_harness/gen_censusonehundredtwelve.py from an
// independent oracle; nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "dino8/kernel/cad2d_censusonehundredtwelve.h"
#include "dino8/kernel/cad2d_draft_extra.h"
#include "dino8/kernel/cad2d_sq11_text.h"
#include "dino8/kernel/cad2d_sq12_lin.h"
#include "data/fam_censusonehundredtwelve_data.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusonehundredtwelve {

namespace dx = dino8::kernel::cad2d::dx;
namespace ns = dino8::kernel::cad2d::censusonehundredtwelve;
namespace s11 = dino8::kernel::cad2d::sq11;
namespace s12 = dino8::kernel::cad2d::sq12;

inline std::string G15(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.15g", v);
  return b;
}
inline std::string G12(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.12g", v);
  return b;
}

// printable ASCII as is (quote and backslash escaped), every other byte as \xHH
inline std::string EscBytes(const std::string& t) {
  std::string o = "\"";
  for (char ch : t) {
    const unsigned char b = static_cast<unsigned char>(ch);
    char tmp[8];
    if (b == 0x5C) o += "\\\\";
    else if (b == 0x22) o += "\\\"";
    else if (b >= 32 && b < 127) o.push_back(ch);
    else {
      std::snprintf(tmp, sizeof tmp, "\\x%02x", static_cast<unsigned>(b));
      o += tmp;
    }
  }
  return o + "\"";
}

inline std::string RenderFormat(const s11::MFormat& f) {
  char b[512];
  std::snprintf(b, sizeof b, "o%d u%d k%d col%d:%d font%d:%s:%d:%d:%d:%d h%s:%d w%s t%s q%s a%d", f.overline ? 1 : 0, f.underline ? 1 : 0, f.strike ? 1 : 0, f.color.kind,
                f.color.value, f.font.kind, f.font.name.c_str(), f.font.bold ? 1 : 0, f.font.italic ? 1 : 0, f.font.charset, f.font.pitch, G15(f.height).c_str(),
                f.height_factor ? 1 : 0, G15(f.width).c_str(), G15(f.tracking).c_str(), G15(f.oblique).c_str(), f.align);
  return b;
}

inline std::string RenderRuns(const std::vector<s11::MRun>& runs) {
  std::string o;
  for (size_t i = 0; i < runs.size(); ++i) {
    if (i) o += "\n";
    const s11::MRun& r = runs[i];
    if (r.stack) o += std::string("stack ") + r.stack_kind + "|" + r.numerator + "|" + r.denominator + " " + RenderFormat(r.format);
    else o += "text " + EscBytes(r.text) + " " + RenderFormat(r.format);
  }
  return o;
}

inline std::string RenderSegs(const std::vector<ns::TextSeg>& segs) {
  std::string o;
  for (size_t i = 0; i < segs.size(); ++i) {
    if (i) o += "\n";
    o += "seg " + EscBytes(segs[i].text) + " o" + (segs[i].overline ? "1" : "0") + " u" + (segs[i].underline ? "1" : "0");
  }
  return o;
}

inline std::string RenderResolved(const std::string& name) {
  const ns::Resolved r = ns::ResolveLinetype(name);
  if (!r.found) return "NO";
  const std::vector<double> scaled = ns::ScaledPattern(name);
  std::string o = "OK factor=" + G12(r.factor) + " scaled=";
  for (size_t i = 0; i < scaled.size(); ++i) o += (i ? "," : "") + G12(scaled[i]);
  return o;
}

inline std::vector<std::string> Split(const std::string& s, char sep) {
  std::vector<std::string> out(1);
  for (char c : s) {
    if (c == sep) out.emplace_back();
    else out.back().push_back(c);
  }
  return out;
}

// the layout against the expected text: "REFUSED", or pieces "from,to,dot" joined by ';' compared within 1e-9
inline void CheckLayout(const char* row, const std::string& label, const s12::LtLayout& lay, const std::string& want) {
  if (want == "REFUSED") {
    famh::CheckBytes(row, label.c_str(), "layout refused", lay.ok ? "accepted" : "REFUSED", "REFUSED");
    d8test::Check(!lay.error.empty() && lay.pieces.empty(), famh::Where(row, label.c_str(), "a refusal carries a message and no pieces").c_str());
    return;
  }
  famh::CheckBytes(row, label.c_str(), "layout accepted", lay.ok ? "accepted" : "REFUSED", "accepted");
  const std::vector<std::string> pieces = Split(want, ';');
  famh::CheckNumber(row, label.c_str(), "piece count", static_cast<double>(lay.pieces.size()), static_cast<double>(pieces.size()), 0);
  if (lay.pieces.size() != pieces.size()) return;
  for (size_t i = 0; i < pieces.size(); ++i) {
    const std::vector<std::string> f = Split(pieces[i], ',');
    const std::string at = "piece " + std::to_string(i);
    famh::CheckNumber(row, label.c_str(), at + " from", lay.pieces[i].from, std::strtod(f[0].c_str(), nullptr), 1e-9);
    famh::CheckNumber(row, label.c_str(), at + " to", lay.pieces[i].to, std::strtod(f[1].c_str(), nullptr), 1e-9);
    famh::CheckNumber(row, label.c_str(), at + " dot", lay.pieces[i].dot ? 1.0 : 0.0, std::strtod(f[2].c_str(), nullptr), 0);
  }
}

inline void CheckCase(const Case& cs, unsigned index) {
  // the table holds string views (some texts contain NUL); the checks below work on copies
  struct Copy {
    std::string row, clause, kind, a, b, c, expect;
  } c = {std::string(cs.row), std::string(cs.clause), std::string(cs.kind), std::string(cs.a), std::string(cs.b), std::string(cs.c), std::string(cs.expect)};
  const std::string label = c.clause + " #" + std::to_string(index) + " " + c.kind;
  const char* row = c.row.c_str();
  if (c.kind == "mtext") {
    std::vector<s11::MRun> runs(1);  // a reused output list: the parser starts by emptying it
    runs[0].text = "left over";
    const bool ok = s11::ParseMText(c.a, runs);
    const std::string got = ok ? "OK\n" + RenderRuns(runs) : "FAIL";
    famh::CheckBytes(row, label.c_str(), ("parse of " + EscBytes(c.a)).c_str(), got, c.expect);
  } else if (c.kind == "mtext_rt") {
    std::vector<s11::MRun> runs, back;
    const bool ok = s11::ParseMText(c.a, runs);
    d8test::Check(ok, famh::Where(row, label.c_str(), "text reads").c_str());
    const std::string written = s11::WriteMText(runs);
    famh::CheckBytes(row, label.c_str(), ("written form of " + EscBytes(c.a)).c_str(), written, c.expect);
    const bool ok2 = s11::ParseMText(written, back);
    d8test::Check(ok2 && back == runs, famh::Where(row, label.c_str(), "written text reads back as the same runs").c_str());
  } else if (c.kind == "pct") {
    famh::CheckBytes(row, label.c_str(), ("expansion of " + EscBytes(c.a)).c_str(), dx::ExpandTextCodes(c.a), c.expect);
  } else if (c.kind == "pctruns") {
    famh::CheckBytes(row, label.c_str(), ("runs of " + EscBytes(c.a)).c_str(), RenderSegs(ns::ExpandPercentRuns(c.a)), c.expect);
  } else if (c.kind == "utf8") {
    std::string got;
    dx::AppendUtf8(got, static_cast<unsigned>(std::strtoul(c.a.c_str(), nullptr, 10)));
    famh::CheckBytes(row, label.c_str(), ("UTF-8 of code point " + c.a).c_str(), got, c.expect);
  } else if (c.kind == "ltres") {
    famh::CheckBytes(row, label.c_str(), ("resolution of " + EscBytes(c.a)).c_str(), RenderResolved(c.a), c.expect);
  } else if (c.kind == "ltlay") {
    const s12::LtLayout lay = ns::LayoutNamedLinetype(c.a, std::strtod(c.b.c_str(), nullptr), std::strtod(c.c.c_str(), nullptr));
    CheckLayout(row, label + " " + c.a + " L=" + c.b + " s=" + c.c, lay, c.expect);
  } else if (c.kind == "ltraw") {
    std::vector<double> pat;
    if (!c.a.empty())
      for (const std::string& e : Split(c.a, ',')) pat.push_back(std::strtod(e.c_str(), nullptr));
    const double length = std::strtod(c.b.c_str(), nullptr);
    // an empty scale text stands for the call without the scale argument (its default is 1)
    const s12::LtLayout lay = c.c.empty() ? s12::LayoutLinetype(pat, length) : s12::LayoutLinetype(pat, length, std::strtod(c.c.c_str(), nullptr));
    CheckLayout(row, label + " [" + c.a + "] L=" + c.b + " s=" + c.c, lay, c.expect);
  } else {
    d8test::Check(false, famh::Where(row, label.c_str(), "unknown case kind").c_str());
  }
}

// Runs every case of one clause of one row; a clause without a case fails (so a tag can never stand over nothing).
inline void CheckClause(const char* row, const char* clause) {
  unsigned n = 0;
  for (unsigned i = 0; i < kCaseCount; ++i) {
    if (kCases[i].row == row && kCases[i].clause == clause) {
      CheckCase(kCases[i], i);
      ++n;
    }
  }
  d8test::Check(n > 0, famh::Where(row, clause, "the clause has cases").c_str());
}

}  // namespace fam_censusonehundredtwelve
