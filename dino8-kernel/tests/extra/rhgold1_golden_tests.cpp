// Table-driven check of the kernel against recorded reference measurements (numbers only), for the operation families whose
// runner mapping was brought into line with the recorded behaviour: loft through two circles (orientation convention), curve /
// curve intersection of circles (a shared span is one overlap event), plane / sphere (closed form, no document tolerance).
//
// The table is tests/data/rhgold1_golden.jsonl: one line per case, {"id","op","args","measure","ok","out","tolerance"}, where "out"
// holds the recorded values. tests/data/check_rhgold1_data.py (independent of this file) verifies that the table equals the
// recorded file record for record. Each case runs through extra::OracleRhino's own routes (d8oracle::RunCaseLine) and every
// recorded field is compared with the SAME rule and tolerance classes as the oracle comparer: area/volume/length relative 1e-4
// (with the document tolerance as the absolute floor), bbox corners and points within the document tolerance (points as sorted
// sets), counts / flags exact. The tolerance is the recorded one (0.001); nothing here is looser than the comparer.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "test_registry.h"

namespace d8oracle {
std::string RunCaseLine(const std::string& case_json);
}

namespace rhgold1 {

struct J {
  enum T { Null, Bool, Num, Str, Arr, Obj } t = Null;
  bool b = false;
  double n = 0;
  std::string s;
  std::vector<J> a;
  std::vector<std::pair<std::string, J>> o;
  const J* find(const std::string& k) const {
    for (const auto& kv : o) if (kv.first == k) return &kv.second;
    return nullptr;
  }
};

struct Parser {
  const std::string& x;
  size_t i = 0;
  explicit Parser(const std::string& text) : x(text) {}
  void ws() { while (i < x.size() && (x[i] == ' ' || x[i] == '\t' || x[i] == '\r' || x[i] == '\n')) ++i; }
  std::string str() {
    std::string r;
    ++i;
    while (i < x.size() && x[i] != '"') { if (x[i] == '\\' && i + 1 < x.size()) ++i; r += x[i++]; }
    ++i;
    return r;
  }
  J value() {
    ws();
    if (i >= x.size()) throw std::runtime_error("json: end");
    J v;
    const char c = x[i];
    if (c == '{') {
      v.t = J::Obj; ++i; ws();
      if (x[i] == '}') { ++i; return v; }
      for (;;) {
        ws(); std::string k = str(); ws(); ++i;  // ':'
        v.o.emplace_back(k, value()); ws();
        if (x[i] == ',') { ++i; continue; }
        ++i; break;
      }
    } else if (c == '[') {
      v.t = J::Arr; ++i; ws();
      if (x[i] == ']') { ++i; return v; }
      for (;;) {
        v.a.push_back(value()); ws();
        if (x[i] == ',') { ++i; continue; }
        ++i; break;
      }
    } else if (c == '"') { v.t = J::Str; v.s = str();
    } else if (x.compare(i, 4, "true") == 0) { v.t = J::Bool; v.b = true; i += 4;
    } else if (x.compare(i, 5, "false") == 0) { v.t = J::Bool; v.b = false; i += 5;
    } else {
      char* end = nullptr;
      v.n = std::strtod(x.c_str() + i, &end);
      if (end == x.c_str() + i) throw std::runtime_error("json: number");
      v.t = J::Num; i = static_cast<size_t>(end - x.c_str());
    }
    return v;
  }
};

bool Close(double a, double b, double rel, double absol) { return std::fabs(a - b) <= std::max(absol, rel * std::max(std::fabs(a), std::fabs(b))); }

// The comparer's rule per output key; returns "" when equal, else a description.
std::string CompareField(const std::string& key, const J& g, const J& d, double tol) {
  char buf[200];
  if (key == "area" || key == "volume" || key == "length") {
    if (d.t != J::Num || !Close(g.n, d.n, 1e-4, tol)) { std::snprintf(buf, sizeof buf, "%s: recorded %.12g, kernel %.12g", key.c_str(), g.n, d.n); return buf; }
    return "";
  }
  if (key == "bbox") {
    if (d.t != J::Arr || d.a.size() != g.a.size()) return "bbox: size";
    for (size_t i = 0; i < g.a.size(); ++i)
      if (!Close(g.a[i].n, d.a[i].n, 0.0, tol)) { std::snprintf(buf, sizeof buf, "bbox[%zu]: recorded %.12g, kernel %.12g", i, g.a[i].n, d.a[i].n); return buf; }
    return "";
  }
  if (key == "points") {
    if (d.t != J::Arr || d.a.size() != g.a.size()) return "points: count differs";
    auto key3 = [](const J& p) { return std::vector<double>{p.a[0].n, p.a[1].n, p.a[2].n}; };
    std::vector<std::vector<double>> gs, ds;
    for (const J& p : g.a) gs.push_back(key3(p));
    for (const J& p : d.a) ds.push_back(key3(p));
    std::sort(gs.begin(), gs.end());
    std::sort(ds.begin(), ds.end());
    for (size_t i = 0; i < gs.size(); ++i)
      for (int c = 0; c < 3; ++c)
        if (!Close(gs[i][c], ds[i][c], 0.0, tol)) return "points: a point differs";
    return "";
  }
  if (g.t == J::Bool) return (d.t == J::Bool && d.b == g.b) ? "" : key + ": flag differs";
  return (d.t == J::Num && d.n == g.n) ? "" : key + ": count differs";
}

std::string FindData() {
  std::string here = __FILE__;  // <repo>/dino8-kernel/tests/extra/rhgold1_golden_tests.cpp
  const size_t p = here.find_last_of('/');
  std::vector<std::string> cand;
  if (const char* e = std::getenv("D8_RHGOLD1_DATA")) cand.push_back(e);
  if (p != std::string::npos) cand.push_back(here.substr(0, p) + "/../data/rhgold1_golden.jsonl");
  cand.push_back("dino8-kernel/tests/data/rhgold1_golden.jsonl");
  cand.push_back("../tests/data/rhgold1_golden.jsonl");
  for (const auto& c : cand) { std::ifstream f(c); if (f.good()) return c; }
  return "";
}

}  // namespace rhgold1

D8_EXTRA_TEST(Rhgold1GoldenFamilies) {
  using namespace rhgold1;
  const std::string path = FindData();
  d8test::Check(!path.empty(), "rhgold1: golden table found");
  if (path.empty()) return;
  std::ifstream in(path);
  std::string line;
  int total = 0, matched = 0;
  while (std::getline(in, line)) {
    if (line.find_first_not_of(" \t\r\n") == std::string::npos) continue;
    ++total;
    std::string what;
    std::string id = "?";
    try {
      const J row = Parser(line).value();
      id = row.find("id")->s;
      const double tol = row.find("tolerance") ? row.find("tolerance")->n : 0.001;
      const std::string rec_text = d8oracle::RunCaseLine(line);
      const J rec = Parser(rec_text).value();
      const bool g_ok = row.find("ok")->b, d_ok = rec.find("ok")->b;
      if (g_ok != d_ok) {
        what = std::string("outcome: recorded ok=") + (g_ok ? "true" : "false") + ", kernel ok=" + (d_ok ? "true" : "false");
      } else if (g_ok) {
        const J* dout = rec.find("out");
        for (const auto& kv : row.find("out")->o) {
          const J* dv = dout ? dout->find(kv.first) : nullptr;
          if (!dv) { what = kv.first + ": missing from kernel record"; break; }
          what = CompareField(kv.first, kv.second, *dv, tol);
          if (!what.empty()) break;
        }
      }
    } catch (const std::exception& e) {
      what = std::string("exception: ") + e.what();
    }
    if (what.empty()) ++matched;
    d8test::Check(what.empty(), ("rhgold1: " + id + (what.empty() ? " matches the recorded values" : " " + what)).c_str());
  }
  d8test::Check(total > 0, "rhgold1: table is not empty");
  std::printf("rhgold1: %d of %d table cases match\n", matched, total);
}
