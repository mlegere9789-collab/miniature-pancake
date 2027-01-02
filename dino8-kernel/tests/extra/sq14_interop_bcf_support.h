// SQ14 interop squad: helpers for tests/extra/sq14_interop_bcf_*.cpp. Written from the public ZIP (PKWARE APPNOTE) and XML 1.0 descriptions; they share no
// code with the kernel's zip_pkg.cpp and bcf.cpp. The archive reader checks CRC-32 and inflates with zlib directly; the XML reader is a small tree builder.
#pragma once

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

#include "zlib.h"

namespace sq14b {

inline std::string TempPath(const std::string& leaf) { return (std::filesystem::temp_directory_path() / ("d8_sq14b_" + std::to_string(static_cast<long>(getpid())) + "_" + leaf)).string(); }

inline std::string ReadBytes(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

inline void WriteBytes(const std::string& path, const std::string& bytes) {
  std::ofstream out(path, std::ios::binary);
  out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

inline uint32_t U16(const std::string& d, size_t at) {
  return static_cast<uint32_t>(static_cast<unsigned char>(d[at])) | (static_cast<uint32_t>(static_cast<unsigned char>(d[at + 1])) << 8);
}
inline uint32_t U32(const std::string& d, size_t at) { return U16(d, at) | (U16(d, at + 2) << 16); }

struct ZEntry {
  std::string name;
  std::string data;
  int method = 0;
  uint32_t crc = 0;
  uint32_t flags = 0;
  size_t comp = 0;
};

// Reads an archive through its central directory; ok is false for anything unexpected; every CRC is checked here.
inline std::vector<ZEntry> ReadZip(const std::string& bytes, bool& ok) {
  ok = true;
  std::vector<ZEntry> out;
  if (bytes.size() < 22) {
    ok = false;
    return out;
  }
  size_t e = bytes.size() - 22;
  while (e > 0 && U32(bytes, e) != 0x06054b50u) --e;
  if (U32(bytes, e) != 0x06054b50u) {
    ok = false;
    return out;
  }
  const size_t count = U16(bytes, e + 10);
  size_t p = U32(bytes, e + 16);
  for (size_t i = 0; i < count; ++i) {
    if (p + 46 > bytes.size() || U32(bytes, p) != 0x02014b50u) {
      ok = false;
      return out;
    }
    ZEntry z;
    z.flags = U16(bytes, p + 8);
    z.method = static_cast<int>(U16(bytes, p + 10));
    z.crc = U32(bytes, p + 16);
    const size_t comp = U32(bytes, p + 20), uncomp = U32(bytes, p + 24);
    z.comp = comp;
    const size_t nl = U16(bytes, p + 28), xl = U16(bytes, p + 30), cl = U16(bytes, p + 32);
    const size_t lo = U32(bytes, p + 42);
    z.name = bytes.substr(p + 46, nl);
    p += 46 + nl + xl + cl;
    if (U32(bytes, lo) != 0x04034b50u) {
      ok = false;
      return out;
    }
    const size_t at = lo + 30 + U16(bytes, lo + 26) + U16(bytes, lo + 28);
    const std::string raw = bytes.substr(at, comp);
    if (z.method == 0) {
      z.data = raw;
    } else if (z.method == 8) {
      z.data.assign(uncomp, '\0');
      z_stream zs{};
      inflateInit2(&zs, -15);
      zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(raw.data()));
      zs.avail_in = static_cast<uInt>(raw.size());
      zs.next_out = reinterpret_cast<Bytef*>(&z.data[0]);
      zs.avail_out = static_cast<uInt>(z.data.size());
      const int rc = inflate(&zs, Z_FINISH);
      inflateEnd(&zs);
      if (rc != Z_STREAM_END || zs.total_out != uncomp) ok = false;
    } else {
      ok = false;
    }
    if (static_cast<uint32_t>(crc32(0L, reinterpret_cast<const Bytef*>(z.data.data()), static_cast<uInt>(z.data.size()))) != z.crc) ok = false;
    if (z.data.size() != uncomp) ok = false;
    out.push_back(std::move(z));
  }
  return out;
}

// Builds an archive: entries with method 0 (stored) or 8 (deflate). `corrupt_crc` flips the stored CRC of the entry with that name.
inline std::string BuildZip(const std::vector<ZEntry>& entries, const std::string& corrupt_crc = std::string()) {
  auto p16 = [](std::string& s, uint32_t v) { s.push_back(static_cast<char>(v & 255)); s.push_back(static_cast<char>((v >> 8) & 255)); };
  auto p32 = [&](std::string& s, uint32_t v) { p16(s, v & 0xFFFF); p16(s, v >> 16); };
  std::string out, cd;
  for (const ZEntry& z : entries) {
    uint32_t crc = static_cast<uint32_t>(crc32(0L, reinterpret_cast<const Bytef*>(z.data.data()), static_cast<uInt>(z.data.size())));
    if (z.name == corrupt_crc) crc ^= 0x1u;
    std::string body = z.data;
    if (z.method == 8) {
      z_stream zs{};
      deflateInit2(&zs, 6, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY);
      body.assign(deflateBound(&zs, static_cast<uLong>(z.data.size())), '\0');
      zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(z.data.data()));
      zs.avail_in = static_cast<uInt>(z.data.size());
      zs.next_out = reinterpret_cast<Bytef*>(&body[0]);
      zs.avail_out = static_cast<uInt>(body.size());
      deflate(&zs, Z_FINISH);
      body.resize(zs.total_out);
      deflateEnd(&zs);
    }
    const uint32_t off = static_cast<uint32_t>(out.size());
    p32(out, 0x04034b50u); p16(out, 20); p16(out, 0); p16(out, static_cast<uint32_t>(z.method)); p16(out, 0); p16(out, 0x21);
    p32(out, crc); p32(out, static_cast<uint32_t>(body.size())); p32(out, static_cast<uint32_t>(z.data.size())); p16(out, static_cast<uint32_t>(z.name.size())); p16(out, 0);
    out += z.name;
    out += body;
    p32(cd, 0x02014b50u); p16(cd, 20); p16(cd, 20); p16(cd, 0); p16(cd, static_cast<uint32_t>(z.method)); p16(cd, 0); p16(cd, 0x21);
    p32(cd, crc); p32(cd, static_cast<uint32_t>(body.size())); p32(cd, static_cast<uint32_t>(z.data.size())); p16(cd, static_cast<uint32_t>(z.name.size()));
    p16(cd, 0); p16(cd, 0); p16(cd, 0); p16(cd, 0); p32(cd, 0); p32(cd, off);
    cd += z.name;
  }
  const uint32_t cdStart = static_cast<uint32_t>(out.size());
  out += cd;
  p32(out, 0x06054b50u); p16(out, 0); p16(out, 0); p16(out, static_cast<uint32_t>(entries.size())); p16(out, static_cast<uint32_t>(entries.size()));
  p32(out, static_cast<uint32_t>(cd.size())); p32(out, cdStart); p16(out, 0);
  return out;
}

// ---- XML ---------------------------------------------------------------------------------------------------------------------------------
struct X {
  std::string name;
  std::vector<std::pair<std::string, std::string>> attrs;
  std::vector<X> kids;
  std::string text;
  const X* Find(const std::string& n) const {
    for (const X& k : kids) {
      if (k.name == n) return &k;
    }
    return nullptr;
  }
  std::vector<const X*> All(const std::string& n) const {
    std::vector<const X*> v;
    for (const X& k : kids) {
      if (k.name == n) v.push_back(&k);
    }
    return v;
  }
  bool Has(const std::string& a) const {
    for (const auto& p : attrs) {
      if (p.first == a) return true;
    }
    return false;
  }
  std::string At(const std::string& a) const {
    for (const auto& p : attrs) {
      if (p.first == a) return p.second;
    }
    return std::string();
  }
  std::vector<std::string> KidNames() const {
    std::vector<std::string> v;
    for (const X& k : kids) v.push_back(k.name);
    return v;
  }
};

inline void PutUtf8(std::string& out, unsigned long cp) {
  if (cp < 0x80) out.push_back(static_cast<char>(cp));
  else if (cp < 0x800) { out.push_back(static_cast<char>(0xC0 | (cp >> 6))); out.push_back(static_cast<char>(0x80 | (cp & 63))); }
  else if (cp < 0x10000) { out.push_back(static_cast<char>(0xE0 | (cp >> 12))); out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 63))); out.push_back(static_cast<char>(0x80 | (cp & 63))); }
  else { out.push_back(static_cast<char>(0xF0 | (cp >> 18))); out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 63))); out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 63))); out.push_back(static_cast<char>(0x80 | (cp & 63))); }
}

inline std::string Unescape(const std::string& s) {
  std::string out;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] != '&') { out.push_back(s[i]); continue; }
    const size_t e = s.find(';', i);
    const std::string n = s.substr(i + 1, e - i - 1);
    if (n == "amp") out.push_back('&');
    else if (n == "lt") out.push_back('<');
    else if (n == "gt") out.push_back('>');
    else if (n == "quot") out.push_back('"');
    else if (n == "apos") out.push_back('\'');
    else if (n[0] == '#') PutUtf8(out, n[1] == 'x' ? std::strtoul(n.c_str() + 2, nullptr, 16) : std::strtoul(n.c_str() + 1, nullptr, 10));
    i = e;
  }
  return out;
}

// Parses well-formed XML (no DOCTYPE); returns false on a mismatch of tags. Namespaces are not interpreted, names keep their prefix.
inline bool ParseX(const std::string& s, size_t& i, X& node) {
  while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) ++i;
  if (i >= s.size() || s[i] != '<') return false;
  ++i;
  size_t a = i;
  while (i < s.size() && s[i] != ' ' && s[i] != '>' && s[i] != '/' && s[i] != '\n' && s[i] != '\r' && s[i] != '\t') ++i;
  node.name = s.substr(a, i - a);
  for (;;) {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) ++i;
    if (i >= s.size()) return false;
    if (s[i] == '/') { i += 2; return true; }
    if (s[i] == '>') { ++i; break; }
    a = i;
    while (i < s.size() && s[i] != '=') ++i;
    const std::string an = s.substr(a, i - a);
    ++i;
    const char q = s[i++];
    a = i;
    while (i < s.size() && s[i] != q) ++i;
    node.attrs.emplace_back(an, Unescape(s.substr(a, i - a)));
    ++i;
  }
  for (;;) {
    if (i >= s.size()) return false;
    if (s[i] != '<') {
      const size_t e = s.find('<', i);
      if (e == std::string::npos) return false;
      node.text += Unescape(s.substr(i, e - i));
      i = e;
    } else if (s.compare(i, 2, "</") == 0) {
      const size_t e = s.find('>', i);
      if (e == std::string::npos || s.substr(i + 2, e - i - 2) != node.name) return false;
      i = e + 1;
      return true;
    } else if (s.compare(i, 4, "<!--") == 0) {
      i = s.find("-->", i) + 3;
    } else if (s.compare(i, 9, "<![CDATA[") == 0) {
      const size_t e = s.find("]]>", i);
      node.text += s.substr(i + 9, e - i - 9);
      i = e + 3;
    } else {
      X k;
      if (!ParseX(s, i, k)) return false;
      node.kids.push_back(std::move(k));
    }
  }
}

inline bool ParseDoc(const std::string& raw, X& root) {
  // XML 1.0 end-of-line handling: CR LF and a lone CR are read as LF (an escaped &#13; stays a CR).
  std::string s;
  for (size_t k = 0; k < raw.size(); ++k) {
    if (raw[k] == '\r') {
      s.push_back('\n');
      if (k + 1 < raw.size() && raw[k + 1] == '\n') ++k;
    } else {
      s.push_back(raw[k]);
    }
  }
  size_t i = 0;
  if (s.compare(0, 3, "\xEF\xBB\xBF") == 0) i = 3;
  for (;;) {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) ++i;
    if (s.compare(i, 2, "<?") == 0) i = s.find("?>", i) + 2;
    else if (s.compare(i, 4, "<!--") == 0) i = s.find("-->", i) + 3;
    else break;
  }
  return ParseX(s, i, root);
}

inline double Num(const X* n) { return n ? std::strtod(n->text.c_str(), nullptr) : -12345.678; }

}  // namespace sq14b

namespace sq14b {
// Size of the raw deflate stream zlib makes of `data` (level 6, 15 bit window, memory level 8).
inline size_t DeflatedSize(const std::string& data) {
  z_stream zs{};
  deflateInit2(&zs, 6, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY);
  std::string body(deflateBound(&zs, static_cast<uLong>(data.size())), '\0');
  zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.data()));
  zs.avail_in = static_cast<uInt>(data.size());
  zs.next_out = reinterpret_cast<Bytef*>(&body[0]);
  zs.avail_out = static_cast<uInt>(body.size());
  deflate(&zs, Z_FINISH);
  const size_t n = zs.total_out;
  deflateEnd(&zs);
  return n;
}
}  // namespace sq14b
