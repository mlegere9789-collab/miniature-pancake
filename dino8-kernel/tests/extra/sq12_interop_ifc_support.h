// SQ12 interop squad: helpers for the IFC export tests. A STEP physical-file scan (sq8_interop_step.h, shares nothing with src/ifc_writer.cpp) and
// small lookups over the scanned entities. The attribute counts that the tests compare with come from the EXPRESS schemas (IFC4 ISO 16739-1:2018 and
// IFC2x3 TC1), written down in each test.
#pragma once

#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/ifc_writer.h"
#include "sq8_interop_step.h"

namespace sq12i {

using Ents = std::map<int, sq8i::Entity>;
using sq8i::RefId;
using sq8i::RefList;
using sq8i::Unquote;

struct File {
  bool ok = false;
  Ents ents;
  std::string text;
};

inline File Parse(const std::string& text) {
  File f;
  f.text = text;
  f.ents = sq8i::ParseStep(text, f.ok);
  return f;
}

inline std::vector<int> IdsOf(const Ents& e, const std::string& name) {
  std::vector<int> v;
  for (const auto& kv : e)
    if (kv.second.name == name) v.push_back(kv.first);
  return v;
}

inline bool IsElementClass(const std::string& n) {
  static const char* c[] = {"IFCWALL", "IFCSLAB", "IFCCOLUMN", "IFCBEAM", "IFCCOVERING", "IFCMEMBER", "IFCPLATE", "IFCFOOTING", "IFCBUILDINGELEMENTPROXY"};
  for (const char* k : c)
    if (n == k) return true;
  return false;
}

// The building element entity whose Name (attribute 3) is `name`; -1 when absent.
inline int ElementId(const Ents& e, const std::string& name) {
  for (const auto& kv : e)
    if (IsElementClass(kv.second.name) && kv.second.args.size() > 2 && Unquote(kv.second.args[2]) == name) return kv.first;
  return -1;
}

inline std::string GlobalIdOf(const Ents& e, int id) {
  const auto it = e.find(id);
  return it == e.end() || it->second.args.empty() ? std::string() : Unquote(it->second.args[0]);
}

inline double Real(const std::string& s) { return std::strtod(s.c_str(), nullptr); }
inline bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol * std::max(1.0, std::fabs(b)); }

// The 128 bits of a 22-character IfcGloballyUniqueId (IFC alphabet 0-9 A-Z a-z _ $, six bits per character after the first, which holds two bits), as
// two 64-bit halves; false when the text is not such an identifier.
inline bool DecodeGuid(const std::string& g, unsigned long long& hi, unsigned long long& lo) {
  static const std::string alpha = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_$";
  if (g.size() != 22) return false;
  unsigned __int128 v = 0;
  for (size_t i = 0; i < 22; ++i) {
    const size_t d = alpha.find(g[i]);
    if (d == std::string::npos) return false;
    if (i == 0 && d > 3) return false;
    v = (v << (i == 0 ? 0 : 6)) | static_cast<unsigned __int128>(d);
  }
  hi = static_cast<unsigned long long>(v >> 64);
  lo = static_cast<unsigned long long>(v);
  return true;
}

inline dino8::kernel::IfcElementSpec Elem(dino8::kernel::IfcElementKind k, const std::string& name, double x, double y, double d) {
  dino8::kernel::IfcElementSpec e;
  e.kind = k;
  e.name = name;
  e.x_dim = x;
  e.y_dim = y;
  e.depth = d;
  return e;
}

// Every #id mentioned outside quoted strings is defined.
inline bool RefsResolve(const File& f) {
  for (const auto& kv : f.ents) {
    for (const std::string& a : kv.second.args) {
      bool in = false;
      for (size_t i = 0; i < a.size(); ++i) {
        if (a[i] == '\'') in = !in;
        if (!in && a[i] == '#' && !f.ents.count(std::atoi(a.c_str() + i + 1))) return false;
      }
    }
  }
  return true;
}

}  // namespace sq12i
