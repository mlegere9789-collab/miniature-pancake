#include "dino8/kernel/zip_pkg.h"

#include <cstdint>
#include <fstream>
#include <iterator>
#include <set>

#include "zlib.h"

namespace dino8::kernel::zip {

namespace {

constexpr uint32_t kLocalSig = 0x04034b50u;
constexpr uint32_t kCentralSig = 0x02014b50u;
constexpr uint32_t kEndSig = 0x06054b50u;
constexpr size_t kMaxPartBytes = size_t{1} << 30;

bool Fail(std::string* error, const std::string& message) {
  if (error) *error = message;
  return false;
}

void Put16(std::string& out, uint32_t v) {
  out.push_back(static_cast<char>(v & 0xFF));
  out.push_back(static_cast<char>((v >> 8) & 0xFF));
}
void Put32(std::string& out, uint32_t v) {
  for (int i = 0; i < 4; ++i) out.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
}
uint32_t Get16(const std::string& d, size_t at) {
  return static_cast<uint32_t>(static_cast<unsigned char>(d[at])) | (static_cast<uint32_t>(static_cast<unsigned char>(d[at + 1])) << 8);
}
uint32_t Get32(const std::string& d, size_t at) { return Get16(d, at) | (Get16(d, at + 2) << 16); }

uint32_t Crc(const std::string& data) {
  return static_cast<uint32_t>(crc32(crc32(0L, Z_NULL, 0), reinterpret_cast<const Bytef*>(data.data()), static_cast<uInt>(data.size())));
}

bool Deflate(const std::string& in, std::string& out) {
  z_stream zs{};
  if (deflateInit2(&zs, 6, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) != Z_OK) return false;
  out.resize(deflateBound(&zs, static_cast<uLong>(in.size())));
  zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(in.data()));
  zs.avail_in = static_cast<uInt>(in.size());
  zs.next_out = reinterpret_cast<Bytef*>(&out[0]);
  zs.avail_out = static_cast<uInt>(out.size());
  const int rc = deflate(&zs, Z_FINISH);
  const bool ok = rc == Z_STREAM_END;
  out.resize(zs.total_out);
  deflateEnd(&zs);
  return ok;
}

bool Inflate(const std::string& in, size_t expected, std::string& out) {
  out.assign(expected, '\0');
  z_stream zs{};
  if (inflateInit2(&zs, -15) != Z_OK) return false;
  zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(in.data()));
  zs.avail_in = static_cast<uInt>(in.size());
  zs.next_out = reinterpret_cast<Bytef*>(&out[0]);
  zs.avail_out = static_cast<uInt>(out.size());
  const int rc = inflate(&zs, Z_FINISH);
  const bool ok = rc == Z_STREAM_END && zs.total_out == expected;
  inflateEnd(&zs);
  return ok;
}

}  // namespace

bool IsSafePartName(const std::string& name) {
  if (name.empty() || name.front() == '/' || name.back() == '/') return false;
  size_t start = 0;
  for (size_t i = 0; i <= name.size(); ++i) {
    if (i == name.size() || name[i] == '/') {
      const std::string seg = name.substr(start, i - start);
      if (seg.empty() || seg == "." || seg == "..") return false;
      start = i + 1;
      continue;
    }
    const unsigned char c = static_cast<unsigned char>(name[i]);
    if (c < 0x20 || c == 0x7F || c == '\\') return false;
  }
  return true;
}

bool WriteArchive(const std::string& path, const std::vector<Part>& parts, bool compress, std::string* error) {
  struct Central {
    std::string name;
    uint32_t method, crc, comp, uncomp, offset;
  };
  std::string out;
  std::vector<Central> central;
  std::set<std::string> seen;
  for (const Part& p : parts) {
    if (!IsSafePartName(p.name)) return Fail(error, "unsafe part name: " + p.name);
    if (!seen.insert(p.name).second) return Fail(error, "repeated part name: " + p.name);
    if (p.data.size() >= 0xFFFFFFFFu) return Fail(error, "part too large: " + p.name);
    Central c;
    c.name = p.name;
    c.crc = Crc(p.data);
    c.uncomp = static_cast<uint32_t>(p.data.size());
    std::string body;
    c.method = 0;
    if (compress && !p.data.empty() && Deflate(p.data, body) && body.size() < p.data.size()) {
      c.method = 8;
    } else {
      body = p.data;
    }
    c.comp = static_cast<uint32_t>(body.size());
    c.offset = static_cast<uint32_t>(out.size());
    Put32(out, kLocalSig);
    Put16(out, 20);      // version needed
    Put16(out, 0x0800);  // UTF-8 names
    Put16(out, c.method);
    Put16(out, 0);       // time 00:00:00
    Put16(out, 0x0021);  // date 1980-01-01
    Put32(out, c.crc);
    Put32(out, c.comp);
    Put32(out, c.uncomp);
    Put16(out, static_cast<uint32_t>(c.name.size()));
    Put16(out, 0);
    out += c.name;
    out += body;
    central.push_back(c);
  }
  const uint32_t cdStart = static_cast<uint32_t>(out.size());
  for (const Central& c : central) {
    Put32(out, kCentralSig);
    Put16(out, 20);
    Put16(out, 20);
    Put16(out, 0x0800);
    Put16(out, c.method);
    Put16(out, 0);
    Put16(out, 0x0021);
    Put32(out, c.crc);
    Put32(out, c.comp);
    Put32(out, c.uncomp);
    Put16(out, static_cast<uint32_t>(c.name.size()));
    Put16(out, 0);  // extra
    Put16(out, 0);  // comment
    Put16(out, 0);  // disk
    Put16(out, 0);  // internal attributes
    Put32(out, 0);  // external attributes
    Put32(out, c.offset);
    out += c.name;
  }
  const uint32_t cdSize = static_cast<uint32_t>(out.size()) - cdStart;
  Put32(out, kEndSig);
  Put16(out, 0);
  Put16(out, 0);
  Put16(out, static_cast<uint32_t>(central.size()));
  Put16(out, static_cast<uint32_t>(central.size()));
  Put32(out, cdSize);
  Put32(out, cdStart);
  Put16(out, 0);
  std::ofstream f(path, std::ios::binary);
  if (!f) return Fail(error, "cannot write " + path);
  f.write(out.data(), static_cast<std::streamsize>(out.size()));
  return f ? true : Fail(error, "write failed");
}

bool ReadArchive(const std::string& path, std::vector<Part>& parts, std::string* error) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return Fail(error, "cannot open " + path);
  const std::string d((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  if (d.size() < 22) return Fail(error, "not a zip file");
  size_t eocd = std::string::npos;
  const size_t lowest = d.size() > 22 + 65535 ? d.size() - 22 - 65535 : 0;
  for (size_t i = d.size() - 22 + 1; i-- > lowest;) {
    if (Get32(d, i) == kEndSig) {
      eocd = i;
      break;
    }
  }
  if (eocd == std::string::npos) return Fail(error, "no end of central directory record");
  const size_t count = Get16(d, eocd + 10);
  const size_t cdSize = Get32(d, eocd + 12);
  const size_t cdStart = Get32(d, eocd + 16);
  if (Get16(d, eocd + 4) != 0 || Get16(d, eocd + 6) != 0 || Get16(d, eocd + 8) != count) return Fail(error, "multi-disk archive");
  if (cdStart > d.size() || cdSize > d.size() - cdStart) return Fail(error, "central directory outside the file");
  std::vector<Part> out;
  std::set<std::string> seen;
  size_t p = cdStart;
  for (size_t i = 0; i < count; ++i) {
    if (p + 46 > d.size() || Get32(d, p) != kCentralSig) return Fail(error, "bad central directory entry");
    const uint32_t flags = Get16(d, p + 8);
    const uint32_t method = Get16(d, p + 10);
    const uint32_t crc = Get32(d, p + 16);
    const size_t comp = Get32(d, p + 20);
    const size_t uncomp = Get32(d, p + 24);
    const size_t nameLen = Get16(d, p + 28);
    const size_t extraLen = Get16(d, p + 30);
    const size_t commentLen = Get16(d, p + 32);
    const size_t local = Get32(d, p + 42);
    if (p + 46 + nameLen + extraLen + commentLen > d.size()) return Fail(error, "bad central directory entry");
    const std::string name = d.substr(p + 46, nameLen);
    p += 46 + nameLen + extraLen + commentLen;
    if (!name.empty() && name.back() == '/') continue;  // directory entry
    if (!IsSafePartName(name)) return Fail(error, "unsafe part name: " + name);
    if (!seen.insert(name).second) return Fail(error, "repeated part name: " + name);
    if ((flags & 1u) != 0) return Fail(error, "encrypted entry: " + name);
    if (method != 0 && method != 8) return Fail(error, "unsupported compression method in " + name);
    if (comp == 0xFFFFFFFFu || uncomp == 0xFFFFFFFFu || uncomp > kMaxPartBytes) return Fail(error, "entry too large or ZIP64: " + name);
    if (local + 30 > d.size() || Get32(d, local) != kLocalSig) return Fail(error, "bad local header of " + name);
    const size_t dataAt = local + 30 + Get16(d, local + 26) + Get16(d, local + 28);
    if (dataAt > d.size() || comp > d.size() - dataAt) return Fail(error, "entry data outside the file: " + name);
    const std::string raw = d.substr(dataAt, comp);
    Part part;
    part.name = name;
    if (method == 0) {
      if (comp != uncomp) return Fail(error, "stored entry with different sizes: " + name);
      part.data = raw;
    } else if (!Inflate(raw, uncomp, part.data)) {
      return Fail(error, "corrupt deflate data in " + name);
    }
    if (Crc(part.data) != crc) return Fail(error, "CRC mismatch in " + name);
    out.push_back(std::move(part));
  }
  parts = std::move(out);
  return true;
}

}  // namespace dino8::kernel::zip
