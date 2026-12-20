// SQ8 interop squad: small helpers shared by tests/extra/sq8_interop_*.cpp. Everything here is written from the public file-format
// descriptions (Wavefront OBJ, STL, Stanford PLY) and shares no code with the kernel's writers and readers: the parsers below are
// deliberately plain token scanners that report what is in the bytes, they never call Mesh::Load* or Mesh::Save*.
#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "dino8/kernel/mesh.h"

namespace sq8i {

using dino8::kernel::Mesh;

inline std::string TempPath(const std::string& leaf) {
  return (std::filesystem::temp_directory_path() / ("d8_sq8i_" + leaf)).string();
}

inline std::string ReadFileBytes(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

inline void WriteFileBytes(const std::string& path, const std::string& bytes) {
  std::ofstream out(path, std::ios::binary);
  out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

inline std::vector<std::string> SplitLines(const std::string& text) {
  std::vector<std::string> lines;
  std::string cur;
  for (char c : text) {
    if (c == '\n') {
      lines.push_back(cur);
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  if (!cur.empty()) lines.push_back(cur);
  return lines;
}

inline std::vector<std::string> Tokens(const std::string& line) {
  std::vector<std::string> t;
  std::string cur;
  for (char c : line) {
    if (c == ' ' || c == '\t' || c == '\r') {
      if (!cur.empty()) t.push_back(cur);
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  if (!cur.empty()) t.push_back(cur);
  return t;
}

// True when `s` is a complete decimal floating point number (strtod consumes all of it).
inline bool ParseDouble(const std::string& s, double& out) {
  if (s.empty()) return false;
  char* end = nullptr;
  out = std::strtod(s.c_str(), &end);
  return end != nullptr && *end == '\0';
}

inline float AsFloat(const std::string& s) { return std::strtof(s.c_str(), nullptr); }

// A mesh from explicit points (stored single precision, as ON_Mesh does) and faces of 3 or 4 corner indices.
inline Mesh MakeMesh(const std::vector<std::array<double, 3>>& pts, const std::vector<std::vector<int>>& faces) {
  Mesh m;
  ON_Mesh& raw = m.raw();
  for (const auto& p : pts) raw.m_V.Append(ON_3fPoint(static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])));
  for (const auto& f : faces) {
    ON_MeshFace face;
    face.vi[0] = f[0];
    face.vi[1] = f[1];
    face.vi[2] = f[2];
    face.vi[3] = f.size() == 4 ? f[3] : f[2];
    raw.m_F.Append(face);
  }
  return m;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Wavefront OBJ: a strict line scanner. Every line's first token is recorded; tags this scanner does not know are listed in
// `unknown` so a test can assert that nothing stray was written.
struct ObjCorner {
  int v = 0, vt = 0, vn = 0;  // 1-based as written; 0 when the slot is empty / absent
  bool has_slash = false;
};
struct ObjScan {
  std::vector<std::array<std::string, 3>> v_text;  // the exact text of each coordinate
  std::vector<std::array<float, 3>> v, vn;
  std::vector<std::array<float, 2>> vt;
  std::vector<std::vector<ObjCorner>> f;
  std::vector<std::string> f_group, f_mtl;  // the `g` / `usemtl` in force at each face
  std::vector<std::string> unknown;
  int g_lines = 0, usemtl_lines = 0, o_lines = 0, mtllib_lines = 0;
  bool malformed = false;
};

inline ObjScan ScanObj(const std::string& text) {
  ObjScan s;
  std::string group, mtl;
  for (const std::string& raw_line : SplitLines(text)) {
    const std::vector<std::string> t = Tokens(raw_line);
    if (t.empty() || t[0][0] == '#') continue;
    const std::string& tag = t[0];
    if (tag == "v" || tag == "vn") {
      double a, b, c;
      if (t.size() < 4 || !ParseDouble(t[1], a) || !ParseDouble(t[2], b) || !ParseDouble(t[3], c)) {
        s.malformed = true;
        continue;
      }
      std::array<float, 3> p = {AsFloat(t[1]), AsFloat(t[2]), AsFloat(t[3])};
      if (tag == "v") {
        s.v.push_back(p);
        s.v_text.push_back({t[1], t[2], t[3]});
      } else {
        s.vn.push_back(p);
      }
    } else if (tag == "vt") {
      double a, b;
      if (t.size() < 3 || !ParseDouble(t[1], a) || !ParseDouble(t[2], b)) {
        s.malformed = true;
        continue;
      }
      s.vt.push_back({AsFloat(t[1]), AsFloat(t[2])});
    } else if (tag == "g") {
      ++s.g_lines;
      group = t.size() > 1 ? t[1] : "";
    } else if (tag == "o") {
      ++s.o_lines;
    } else if (tag == "usemtl") {
      ++s.usemtl_lines;
      mtl = t.size() > 1 ? t[1] : "";
    } else if (tag == "mtllib") {
      ++s.mtllib_lines;
    } else if (tag == "f") {
      std::vector<ObjCorner> corners;
      for (size_t i = 1; i < t.size(); ++i) {
        ObjCorner c;
        const std::string& w = t[i];
        const size_t s1 = w.find('/');
        c.v = std::atoi(w.substr(0, s1).c_str());
        if (s1 != std::string::npos) {
          c.has_slash = true;
          const size_t s2 = w.find('/', s1 + 1);
          const std::string mid = w.substr(s1 + 1, s2 == std::string::npos ? std::string::npos : s2 - s1 - 1);
          c.vt = mid.empty() ? 0 : std::atoi(mid.c_str());
          if (s2 != std::string::npos) c.vn = std::atoi(w.substr(s2 + 1).c_str());
        }
        corners.push_back(c);
      }
      s.f.push_back(corners);
      s.f_group.push_back(group);
      s.f_mtl.push_back(mtl);
    } else {
      s.unknown.push_back(tag);
    }
  }
  return s;
}


// ---------------------------------------------------------------------------------------------------------------------------
// Byte packers (little / big endian), for building binary fixtures and for decoding.
inline void PutUInt(std::string& s, uint64_t v, int bytes, bool big) {
  for (int i = 0; i < bytes; ++i) {
    const int shift = 8 * (big ? bytes - 1 - i : i);
    s.push_back(static_cast<char>((v >> shift) & 0xFF));
  }
}
inline void PutF32(std::string& s, float f, bool big) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  PutUInt(s, u, 4, big);
}
inline void PutF64(std::string& s, double d, bool big) {
  uint64_t u;
  std::memcpy(&u, &d, 8);
  PutUInt(s, u, 8, big);
}
inline uint64_t GetUInt(const std::string& s, size_t pos, int bytes, bool big) {
  uint64_t v = 0;
  for (int i = 0; i < bytes; ++i) {
    const uint64_t b = static_cast<unsigned char>(s[pos + static_cast<size_t>(i)]);
    v |= b << (8 * (big ? bytes - 1 - i : i));
  }
  return v;
}
inline float GetF32(const std::string& s, size_t pos, bool big) {
  const uint32_t u = static_cast<uint32_t>(GetUInt(s, pos, 4, big));
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}

// ---------------------------------------------------------------------------------------------------------------------------
// STL. ASCII: a strict scanner of `solid` / `facet normal` / `outer loop` / `vertex` x3 / `endloop` / `endfacet` / `endsolid`.
struct StlFacet {
  std::array<float, 3> n{};
  std::array<std::array<float, 3>, 3> v{};
};
struct StlAsciiScan {
  bool ok = false;           // the grammar was followed from `solid` to `endsolid` with nothing else between
  std::string solid_name;
  std::vector<StlFacet> facets;
};
inline StlAsciiScan ScanStlAscii(const std::string& text) {
  StlAsciiScan r;
  const std::vector<std::string> lines = SplitLines(text);
  size_t i = 0;
  auto next = [&]() -> std::vector<std::string> {
    while (i < lines.size()) {
      std::vector<std::string> t = Tokens(lines[i++]);
      if (!t.empty()) return t;
    }
    return {};
  };
  std::vector<std::string> t = next();
  if (t.empty() || t[0] != "solid") return r;
  r.solid_name = t.size() > 1 ? t[1] : "";
  for (;;) {
    t = next();
    if (t.empty()) return r;  // no endsolid
    if (t[0] == "endsolid") break;
    if (t[0] != "facet" || t.size() != 5 || t[1] != "normal") return r;
    StlFacet f;
    for (int k = 0; k < 3; ++k) f.n[static_cast<size_t>(k)] = AsFloat(t[2 + static_cast<size_t>(k)]);
    t = next();
    if (t.size() != 2 || t[0] != "outer" || t[1] != "loop") return r;
    for (int k = 0; k < 3; ++k) {
      t = next();
      if (t.size() != 4 || t[0] != "vertex") return r;
      for (int c = 0; c < 3; ++c) f.v[static_cast<size_t>(k)][static_cast<size_t>(c)] = AsFloat(t[1 + static_cast<size_t>(c)]);
    }
    t = next();
    if (t.size() != 1 || t[0] != "endloop") return r;
    t = next();
    if (t.size() != 1 || t[0] != "endfacet") return r;
    r.facets.push_back(f);
  }
  r.ok = true;
  return r;
}

// Binary: 80-byte header, uint32 LE count, then count x 50 bytes (normal 3 f32, 3 vertices of 3 f32, uint16 attribute byte count).
struct StlBinaryScan {
  bool ok = false;              // size is exactly 84 + 50 * count
  uint32_t count = 0;
  std::string header;
  std::vector<StlFacet> facets;
  std::vector<uint16_t> attr;
};
inline StlBinaryScan ScanStlBinary(const std::string& b) {
  StlBinaryScan r;
  if (b.size() < 84) return r;
  r.header = b.substr(0, 80);
  r.count = static_cast<uint32_t>(GetUInt(b, 80, 4, false));
  if (b.size() != 84 + 50 * static_cast<size_t>(r.count)) return r;
  for (uint32_t k = 0; k < r.count; ++k) {
    const size_t base = 84 + 50 * static_cast<size_t>(k);
    StlFacet f;
    for (size_t c = 0; c < 3; ++c) f.n[c] = GetF32(b, base + 4 * c, false);
    for (size_t v = 0; v < 3; ++v)
      for (size_t c = 0; c < 3; ++c) f.v[v][c] = GetF32(b, base + 12 + 12 * v + 4 * c, false);
    r.facets.push_back(f);
    r.attr.push_back(static_cast<uint16_t>(GetUInt(b, base + 48, 2, false)));
  }
  r.ok = true;
  return r;
}

// Right-hand-rule unit normal of a facet from its vertices, in double precision.
inline std::array<double, 3> FacetNormal(const StlFacet& f) {
  const double ux = static_cast<double>(f.v[1][0]) - f.v[0][0], uy = static_cast<double>(f.v[1][1]) - f.v[0][1], uz = static_cast<double>(f.v[1][2]) - f.v[0][2];
  const double wx = static_cast<double>(f.v[2][0]) - f.v[0][0], wy = static_cast<double>(f.v[2][1]) - f.v[0][1], wz = static_cast<double>(f.v[2][2]) - f.v[0][2];
  double cx = uy * wz - uz * wy, cy = uz * wx - ux * wz, cz = ux * wy - uy * wx;
  const double len = std::sqrt(cx * cx + cy * cy + cz * cz);
  if (len > 0) {
    cx /= len;
    cy /= len;
    cz /= len;
  }
  return {cx, cy, cz};
}

// ---------------------------------------------------------------------------------------------------------------------------
// PLY: a header-driven decoder for ascii, binary_little_endian and binary_big_endian.
struct PlyProp {
  std::string type, name;
  bool list = false;
  std::string count_type;
};
struct PlyElement {
  std::string name;
  int count = 0;
  std::vector<PlyProp> props;
};
struct PlyScan {
  bool ok = false;              // the header is well formed and the payload is consumed exactly
  std::string format, error;
  std::vector<std::string> header_lines;
  std::vector<PlyElement> elements;
  std::vector<std::map<std::string, double>> vertex;
  std::vector<std::vector<int>> face;
};
inline int PlyTypeBytes(const std::string& t) {
  if (t == "char" || t == "uchar" || t == "int8" || t == "uint8") return 1;
  if (t == "short" || t == "ushort" || t == "int16" || t == "uint16") return 2;
  if (t == "int" || t == "uint" || t == "float" || t == "int32" || t == "uint32" || t == "float32") return 4;
  if (t == "double" || t == "float64") return 8;
  return 0;
}
inline double PlyBinaryValue(const std::string& b, size_t& pos, const std::string& t, bool big) {
  const int n = PlyTypeBytes(t);
  const uint64_t u = GetUInt(b, pos, n, big);
  pos += static_cast<size_t>(n);
  if (t == "float" || t == "float32") {
    uint32_t w = static_cast<uint32_t>(u);
    float f;
    std::memcpy(&f, &w, 4);
    return f;
  }
  if (t == "double" || t == "float64") {
    double d;
    std::memcpy(&d, &u, 8);
    return d;
  }
  if (t == "char" || t == "int8") return static_cast<int8_t>(u);
  if (t == "short" || t == "int16") return static_cast<int16_t>(u);
  if (t == "int" || t == "int32") return static_cast<int32_t>(u);
  return static_cast<double>(u);
}
inline PlyScan ScanPly(const std::string& bytes) {
  PlyScan r;
  const std::string marker = "end_header\n";
  const size_t at = bytes.find(marker);
  if (at == std::string::npos) {
    r.error = "no end_header line";
    return r;
  }
  const size_t body = at + marker.size();
  r.header_lines = SplitLines(bytes.substr(0, body));
  if (r.header_lines.empty() || r.header_lines[0] != "ply") {
    r.error = "first line is not 'ply'";
    return r;
  }
  for (size_t i = 1; i < r.header_lines.size(); ++i) {
    const std::vector<std::string> t = Tokens(r.header_lines[i]);
    if (t.empty()) continue;
    if (t[0] == "format" && t.size() == 3) {
      r.format = t[1];
    } else if (t[0] == "element" && t.size() == 3) {
      PlyElement e;
      e.name = t[1];
      e.count = std::atoi(t[2].c_str());
      r.elements.push_back(e);
    } else if (t[0] == "property" && !r.elements.empty()) {
      PlyProp p;
      if (t.size() == 5 && t[1] == "list") {
        p.list = true;
        p.count_type = t[2];
        p.type = t[3];
        p.name = t[4];
      } else if (t.size() == 3) {
        p.type = t[1];
        p.name = t[2];
      } else {
        r.error = "bad property line";
        return r;
      }
      r.elements.back().props.push_back(p);
    } else if (t[0] == "comment" || t[0] == "obj_info" || t[0] == "end_header") {
    } else {
      r.error = "unknown header line: " + r.header_lines[i];
      return r;
    }
  }
  const bool ascii = r.format == "ascii";
  const bool big = r.format == "binary_big_endian";
  if (!ascii && r.format != "binary_little_endian" && !big) {
    r.error = "unknown format " + r.format;
    return r;
  }
  size_t pos = body;
  std::vector<std::string> body_tokens;
  size_t tok = 0;
  if (ascii) {
    std::string flat(bytes, body);  // the rows are whitespace separated, line breaks included
    for (char& c : flat)
      if (c == '\n') c = ' ';
    body_tokens = Tokens(flat);
  }
  auto take = [&](const std::string& t, double& out) -> bool {
    if (ascii) {
      if (tok >= body_tokens.size()) return false;
      return ParseDouble(body_tokens[tok++], out);
    }
    const int n = PlyTypeBytes(t);
    if (n == 0 || pos + static_cast<size_t>(n) > bytes.size()) return false;
    out = PlyBinaryValue(bytes, pos, t, big);
    return true;
  };
  for (const PlyElement& e : r.elements) {
    for (int row = 0; row < e.count; ++row) {
      std::map<std::string, double> vals;
      std::vector<int> idx;
      for (const PlyProp& p : e.props) {
        if (p.list) {
          double cnt;
          if (!take(p.count_type, cnt)) { r.error = "payload too short"; return r; }
          for (int k = 0; k < static_cast<int>(cnt); ++k) {
            double v;
            if (!take(p.type, v)) { r.error = "payload too short"; return r; }
            idx.push_back(static_cast<int>(v));
          }
        } else {
          double v;
          if (!take(p.type, v)) { r.error = "payload too short"; return r; }
          vals[p.name] = v;
        }
      }
      if (e.name == "vertex") r.vertex.push_back(vals);
      if (e.name == "face") r.face.push_back(idx);
    }
  }
  if (ascii ? tok != body_tokens.size() : pos != bytes.size()) {
    r.error = "trailing data after the last element";
    return r;
  }
  r.ok = true;
  return r;
}

}  // namespace sq8i
