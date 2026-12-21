// SQ14 interop squad: helpers for tests/extra/sq14_interop_dxf_*.cpp. Everything here is written from the public DXF reference (group code value
// types, the ASCII and binary file layouts) and shares no code with the kernel's dxf_doc.cpp: the scanners report what is in the bytes.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include <unistd.h>

#include "dino8/kernel/dxf_doc.h"

namespace sq14d {

using Pair = std::pair<int, std::string>;

inline std::string TempPath(const std::string& leaf) { return (std::filesystem::temp_directory_path() / ("d8_sq14d_" + std::to_string(static_cast<long>(getpid())) + "_" + leaf)).string(); }

inline std::string ReadBytes(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

inline void WriteBytes(const std::string& path, const std::string& bytes) {
  std::ofstream out(path, std::ios::binary);
  out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

// The reference's value-type table, as data: first code, last code, type letter (s string, d double, h int16, i int32, l int64, b boolean,
// c binary chunk). A code in no row has no defined type.
struct SpecRow { int lo, hi; char kind; };
inline const std::vector<SpecRow>& SpecTable() {
  static const std::vector<SpecRow> t = {
      {0, 9, 's'},     {10, 59, 'd'},    {60, 79, 'h'},    {90, 99, 'i'},    {100, 102, 's'},  {105, 105, 's'},  {110, 149, 'd'},
      {160, 169, 'l'}, {170, 179, 'h'},  {210, 239, 'd'},  {270, 289, 'h'},  {290, 299, 'b'},  {300, 309, 's'},  {310, 319, 'c'},
      {320, 369, 's'}, {370, 389, 'h'},  {390, 399, 's'},  {400, 409, 'h'},  {410, 419, 's'},  {420, 429, 'i'},  {430, 439, 's'},
      {440, 459, 'i'}, {460, 469, 'd'},  {470, 481, 's'},  {999, 999, 's'},  {1000, 1009, 's'}, {1010, 1059, 'd'}, {1060, 1070, 'h'},
      {1071, 1071, 'i'}};
  return t;
}
inline char SpecKind(int code) {
  for (const SpecRow& r : SpecTable()) {
    if (code >= r.lo && code <= r.hi) return r.kind;
  }
  return '?';
}

// ASCII scanner: the file is lines; code and value alternate; CR before LF is dropped. ok=false for an odd number of lines or a non-integer code.
inline std::vector<Pair> AsciiPairs(const std::string& text, bool& ok) {
  ok = true;
  std::vector<std::string> lines;
  std::string cur;
  for (char c : text) {
    if (c == '\n') {
      if (!cur.empty() && cur.back() == '\r') cur.pop_back();
      lines.push_back(cur);
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  if (!cur.empty()) lines.push_back(cur);
  if (lines.size() % 2 != 0) ok = false;
  std::vector<Pair> out;
  for (size_t i = 0; i + 1 < lines.size(); i += 2) {
    char* end = nullptr;
    const long code = std::strtol(lines[i].c_str(), &end, 10);
    if (end == lines[i].c_str()) ok = false;
    out.emplace_back(static_cast<int>(code), lines[i + 1]);
  }
  return out;
}

inline uint64_t Le(const std::string& b, size_t at, int n) {
  uint64_t v = 0;
  for (int i = n - 1; i >= 0; --i) v = (v << 8) | static_cast<unsigned char>(b[at + static_cast<size_t>(i)]);
  return v;
}

inline std::string HexOf(const std::string& bytes, size_t at, size_t n) {
  static const char* d = "0123456789ABCDEF";
  std::string s;
  for (size_t i = 0; i < n; ++i) {
    const unsigned char c = static_cast<unsigned char>(bytes[at + i]);
    s.push_back(d[c >> 4]);
    s.push_back(d[c & 15]);
  }
  return s;
}

// Binary scanner. Sentinel "AutoCAD Binary DXF", CR, LF, SUB, NUL; then (code, value) pairs; the code is one byte (255 then an int16 for larger
// codes) up to release 12 and an int16 after; int16 / int32 / int64 / double little endian; boolean one byte; string NUL-terminated; chunk one
// length byte and the bytes (given back as hex). Numbers come back as text: integers decimal, doubles %.17g.
inline std::vector<Pair> BinaryPairs(const std::string& b, bool narrow_codes, bool& ok) {
  ok = true;
  std::vector<Pair> out;
  const std::string sentinel("AutoCAD Binary DXF\r\n\x1a\0", 22);
  if (b.size() < 22 || b.compare(0, 22, sentinel) != 0) {
    ok = false;
    return out;
  }
  size_t p = 22;
  while (p < b.size()) {
    int code;
    if (narrow_codes) {
      code = static_cast<unsigned char>(b[p++]);
      if (code == 255) {
        if (p + 2 > b.size()) { ok = false; return out; }
        code = static_cast<int>(Le(b, p, 2));
        p += 2;
      }
    } else {
      if (p + 2 > b.size()) { ok = false; return out; }
      code = static_cast<int>(Le(b, p, 2));
      p += 2;
    }
    const char k = SpecKind(code);
    char buf[64];
    auto need = [&](size_t n) { if (p + n > b.size()) ok = false; return ok; };
    if (k == 's' || k == '?') {
      const size_t e = b.find('\0', p);
      if (e == std::string::npos) { ok = false; return out; }
      out.emplace_back(code, b.substr(p, e - p));
      p = e + 1;
    } else if (k == 'd') {
      if (!need(8)) return out;
      const uint64_t u = Le(b, p, 8);
      double d;
      std::memcpy(&d, &u, 8);
      std::snprintf(buf, sizeof buf, "%.17g", d);
      out.emplace_back(code, buf);
      p += 8;
    } else if (k == 'h') {
      if (!need(2)) return out;
      out.emplace_back(code, std::to_string(static_cast<int16_t>(Le(b, p, 2))));
      p += 2;
    } else if (k == 'i') {
      if (!need(4)) return out;
      out.emplace_back(code, std::to_string(static_cast<int32_t>(Le(b, p, 4))));
      p += 4;
    } else if (k == 'l') {
      if (!need(8)) return out;
      out.emplace_back(code, std::to_string(static_cast<int64_t>(Le(b, p, 8))));
      p += 8;
    } else if (k == 'b') {
      if (!need(1)) return out;
      out.emplace_back(code, std::to_string(static_cast<int>(static_cast<unsigned char>(b[p]))));
      p += 1;
    } else {  // 'c'
      if (!need(1)) return out;
      const size_t n = static_cast<unsigned char>(b[p++]);
      if (!need(n)) return out;
      out.emplace_back(code, HexOf(b, p, n));
      p += n;
    }
  }
  return out;
}

inline bool SameNumber(const std::string& a, const std::string& b) {
  char *ea = nullptr, *eb = nullptr;
  const double x = std::strtod(a.c_str(), &ea);
  const double y = std::strtod(b.c_str(), &eb);
  return *ea == '\0' && *eb == '\0' && x == y;
}

// Group lists compare equal when codes agree and values agree as text, or as numbers for numeric codes.
inline bool SameGroups(const std::vector<dino8::kernel::dxf::Group>& a, const std::vector<dino8::kernel::dxf::Group>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    if (a[i].code != b[i].code) return false;
    const char k = SpecKind(a[i].code);
    if (k == 's' || k == '?' || k == 'c') {
      if (a[i].value != b[i].value) return false;
    } else if (!SameNumber(a[i].value, b[i].value)) {
      return false;
    }
  }
  return true;
}

using dino8::kernel::dxf::Group;
using dino8::kernel::dxf::Record;
using dino8::kernel::dxf::Section;

inline Record Rec(std::initializer_list<Group> g) { return Record(g); }

inline std::string AscText(const std::vector<Pair>& pairs, const char* eol = "\r\n") {
  std::string s;
  for (const Pair& p : pairs) {
    char code[16];
    std::snprintf(code, sizeof code, "%3d", p.first);
    s += code;
    s += eol;
    s += p.second;
    s += eol;
  }
  return s;
}

}  // namespace sq14d
