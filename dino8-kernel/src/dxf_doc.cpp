#include "dino8/kernel/shortest_text.h"
#include "dino8/kernel/dxf_doc.h"

#include <algorithm>
#include <charconv>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <set>

namespace dino8::kernel::dxf {

namespace {

const char* const kVersions[] = {"AC1009", "AC1012", "AC1014", "AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"};
const char kBinarySentinel[] = "AutoCAD Binary DXF\r\n\x1a";  // followed by one NUL byte: 22 bytes in all
constexpr size_t kSentinelBytes = 22;

const char* const kTableNames[] = {"APPID", "BLOCK_RECORD", "DIMSTYLE", "LAYER", "LTYPE", "STYLE", "UCS", "VIEW", "VPORT"};

const char* const kStandardObjects[] = {
    "ACAD_PROXY_OBJECT", "ACDBDICTIONARYWDFLT", "ACDBPLACEHOLDER", "CELLSTYLEMAP", "DATATABLE", "DBCOLOR", "DICTIONARY", "DICTIONARYVAR",
    "DIMASSOC", "FIELD", "FIELDLIST", "GEODATA", "GROUP", "IDBUFFER", "IMAGEDEF", "IMAGEDEF_REACTOR", "LAYER_FILTER", "LAYER_INDEX", "LAYOUT",
    "LIGHTLIST", "MATERIAL", "MLEADERSTYLE", "MLINESTYLE", "OBJECT_PTR", "PLOTSETTINGS", "RASTERVARIABLES", "RENDER", "SCALE", "SECTION",
    "SORTENTSTABLE", "SPATIAL_FILTER", "SPATIAL_INDEX", "SUNSTUDY", "TABLESTYLE", "UNDERLAYDEFINITION", "VBA_PROJECT", "VISUALSTYLE",
    "WIPEOUTVARIABLES", "XRECORD"};

bool Fail(std::string* error, const std::string& message) {
  if (error) *error = message;
  return false;
}

int HexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

std::string Trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
  return s.substr(a, b - a);
}

void AppendUtf8(std::string& out, uint32_t cp) {
  if (cp < 0x80) {
    out.push_back(static_cast<char>(cp));
  } else if (cp < 0x800) {
    out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else if (cp < 0x10000) {
    out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else {
    out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  }
}

// Next code point of a UTF-8 string at `i` (advanced); 0xFFFD for a malformed sequence (one byte consumed).
uint32_t NextCodePoint(const std::string& s, size_t& i) {
  const unsigned char c = static_cast<unsigned char>(s[i]);
  int extra = 0;
  uint32_t cp = 0;
  uint32_t minimum = 0;
  if (c < 0x80) {
    ++i;
    return c;
  } else if (c >= 0xC2 && c <= 0xDF) {
    extra = 1; cp = c & 0x1F; minimum = 0x80;
  } else if (c >= 0xE0 && c <= 0xEF) {
    extra = 2; cp = c & 0x0F; minimum = 0x800;
  } else if (c >= 0xF0 && c <= 0xF4) {
    extra = 3; cp = c & 0x07; minimum = 0x10000;
  } else {
    ++i;
    return 0xFFFD;
  }
  if (i + static_cast<size_t>(extra) >= s.size()) {
    ++i;
    return 0xFFFD;
  }
  for (int k = 1; k <= extra; ++k) {
    const unsigned char d = static_cast<unsigned char>(s[i + static_cast<size_t>(k)]);
    if ((d & 0xC0) != 0x80) {
      ++i;
      return 0xFFFD;
    }
    cp = (cp << 6) | (d & 0x3F);
  }
  if (cp < minimum || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
    ++i;
    return 0xFFFD;
  }
  i += static_cast<size_t>(extra) + 1;
  return cp;
}

void AppendEscape(std::string& out, uint32_t unit) {
  static const char kHex[] = "0123456789ABCDEF";
  out += "\\U+";
  out.push_back(kHex[(unit >> 12) & 0xF]);
  out.push_back(kHex[(unit >> 8) & 0xF]);
  out.push_back(kHex[(unit >> 4) & 0xF]);
  out.push_back(kHex[unit & 0xF]);
}

bool IsHexString(const std::string& s) {
  for (char c : s) {
    if (HexDigit(c) < 0) return false;
  }
  return true;
}

bool ParseInt(const std::string& text, long long lo, long long hi, long long& out) {
  const std::string t = Trim(text);
  if (t.empty()) return false;
  char* end = nullptr;
  errno = 0;
  const long long v = std::strtoll(t.c_str(), &end, 10);
  if (errno != 0 || end == t.c_str() || *end != '\0') return false;
  if (v < lo || v > hi) return false;
  out = v;
  return true;
}

bool ParseDouble(const std::string& text, double& out) {
  const std::string t = Trim(text);
  if (t.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(t.c_str(), &end);
  if (end == t.c_str() || *end != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

// True when `value` is a legal text for `kind` (Undefined and String accept anything).
bool ValueFits(ValueKind kind, const std::string& value) {
  long long iv;
  double dv;
  switch (kind) {
    case ValueKind::Double: return ParseDouble(value, dv);
    case ValueKind::Int16: return ParseInt(value, -32768, 32767, iv);
    case ValueKind::Int32: return ParseInt(value, -2147483648LL, 2147483647LL, iv);
    case ValueKind::Int64: return ParseInt(value, INT64_MIN, INT64_MAX, iv);
    case ValueKind::Bool: return ParseInt(value, 0, 1, iv);
    case ValueKind::Chunk: return value.size() % 2 == 0 && IsHexString(value);
    default: return true;
  }
}

std::string NumberText(double v) {
  return dino8::kernel::ShortestDoubleText(v);
}

// ---------------------------------------------------------------------------------------------------- writing
void PutLe(std::string& out, uint64_t v, int bytes) {
  for (int i = 0; i < bytes; ++i) out.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
}

bool EncodeBinaryValue(std::string& out, int code, const std::string& text, const std::string& version) {
  const ValueKind kind = KindOfGroupCode(code);
  long long iv;
  double dv;
  switch (kind) {
    case ValueKind::Double: {
      if (!ParseDouble(text, dv)) return false;
      uint64_t u;
      std::memcpy(&u, &dv, 8);
      PutLe(out, u, 8);
      return true;
    }
    case ValueKind::Int16:
      if (!ParseInt(text, -32768, 32767, iv)) return false;
      PutLe(out, static_cast<uint64_t>(iv), 2);
      return true;
    case ValueKind::Int32:
      if (!ParseInt(text, -2147483648LL, 2147483647LL, iv)) return false;
      PutLe(out, static_cast<uint64_t>(iv), 4);
      return true;
    case ValueKind::Int64:
      if (!ParseInt(text, INT64_MIN, INT64_MAX, iv)) return false;
      PutLe(out, static_cast<uint64_t>(iv), 8);
      return true;
    case ValueKind::Bool:
      if (!ParseInt(text, 0, 1, iv)) return false;
      out.push_back(static_cast<char>(iv));
      return true;
    case ValueKind::Chunk: {
      if (!ValueFits(kind, text) || text.size() / 2 > 255) return false;
      out.push_back(static_cast<char>(text.size() / 2));
      for (size_t i = 0; i < text.size(); i += 2) out.push_back(static_cast<char>(HexDigit(text[i]) * 16 + HexDigit(text[i + 1])));
      return true;
    }
    case ValueKind::String: {
      const std::string enc = EncodeText(text, version);
      if (enc.find('\0') != std::string::npos) return false;
      out += enc;
      out.push_back('\0');
      return true;
    }
    default: return false;
  }
}

bool SectionAllowed(const std::string& name, const std::string& version) { return SectionExistsIn(name, version); }

bool EmitGroup(std::string& out, const Group& g, const std::string& version, bool binary) {
  const ValueKind kind = KindOfGroupCode(g.code);
  if (g.code < 0 || g.code > 1071) return false;
  if (!ValueFits(kind, g.value)) return false;
  if (binary) {
    if (version == "AC1009") {
      if (g.code >= 255) {
        out.push_back(static_cast<char>(255));
        PutLe(out, static_cast<uint64_t>(g.code), 2);
      } else {
        out.push_back(static_cast<char>(g.code));
      }
    } else {
      PutLe(out, static_cast<uint64_t>(g.code), 2);
    }
    return EncodeBinaryValue(out, g.code, g.value, version);
  }
  char codeLine[16];
  std::snprintf(codeLine, sizeof(codeLine), "%3d", g.code);
  out += codeLine;
  out += "\r\n";
  const std::string text = (kind == ValueKind::String || kind == ValueKind::Undefined) ? EncodeText(g.value, version) : Trim(g.value);
  if (text.find('\n') != std::string::npos || text.find('\r') != std::string::npos) return false;
  out += text;
  out += "\r\n";
  return true;
}

// ---------------------------------------------------------------------------------------------------- reading
struct Cursor {
  const std::string& bytes;
  size_t pos = 0;
  bool binary = false;
  bool wide_codes = true;
  explicit Cursor(const std::string& b) : bytes(b) {}
};

bool ReadLine(Cursor& c, std::string& line) {
  if (c.pos >= c.bytes.size()) return false;
  size_t e = c.bytes.find('\n', c.pos);
  if (e == std::string::npos) e = c.bytes.size();
  line = c.bytes.substr(c.pos, e - c.pos);
  if (!line.empty() && line.back() == '\r') line.pop_back();
  c.pos = e < c.bytes.size() ? e + 1 : e;
  return true;
}

uint64_t GetLe(const std::string& b, size_t at, int bytes) {
  uint64_t v = 0;
  for (int i = bytes - 1; i >= 0; --i) v = (v << 8) | static_cast<unsigned char>(b[at + static_cast<size_t>(i)]);
  return v;
}

bool ReadGroupAscii(Cursor& c, Group& g, std::string* error) {
  std::string codeLine, valueLine;
  if (!ReadLine(c, codeLine)) return Fail(error, "unexpected end of file");
  long long code;
  if (!ParseInt(codeLine, -1000000, 1000000, code)) return Fail(error, "group code is not an integer: " + codeLine);
  if (code < 0 || code > 1071) return Fail(error, "group code out of range: " + codeLine);
  if (!ReadLine(c, valueLine)) return Fail(error, "group code without a value");
  g.code = static_cast<int>(code);
  const ValueKind kind = KindOfGroupCode(g.code);
  if (kind == ValueKind::String || kind == ValueKind::Undefined) {
    g.value = DecodeText(valueLine);
  } else {
    if (!ValueFits(kind, valueLine)) return Fail(error, "value does not fit the type of group code " + std::to_string(g.code) + ": " + valueLine);
    g.value = Trim(valueLine);
  }
  return true;
}

bool ReadGroupBinary(Cursor& c, Group& g, std::string* error) {
  const std::string& b = c.bytes;
  size_t p = c.pos;
  if (p >= b.size()) return Fail(error, "unexpected end of file");
  int code = 0;
  if (c.wide_codes) {
    if (p + 2 > b.size()) return Fail(error, "truncated group code");
    code = static_cast<int>(GetLe(b, p, 2));
    p += 2;
  } else {
    code = static_cast<unsigned char>(b[p++]);
    if (code == 255) {
      if (p + 2 > b.size()) return Fail(error, "truncated group code");
      code = static_cast<int>(GetLe(b, p, 2));
      p += 2;
    }
  }
  const ValueKind kind = KindOfGroupCode(code);
  g.code = code;
  auto need = [&](size_t n) { return p + n <= b.size(); };
  switch (kind) {
    case ValueKind::Double: {
      if (!need(8)) return Fail(error, "truncated value");
      const uint64_t u = GetLe(b, p, 8);
      double d;
      std::memcpy(&d, &u, 8);
      if (!std::isfinite(d)) return Fail(error, "non-finite double");
      g.value = NumberText(d);
      p += 8;
      break;
    }
    case ValueKind::Int16:
      if (!need(2)) return Fail(error, "truncated value");
      g.value = std::to_string(static_cast<int16_t>(GetLe(b, p, 2)));
      p += 2;
      break;
    case ValueKind::Int32:
      if (!need(4)) return Fail(error, "truncated value");
      g.value = std::to_string(static_cast<int32_t>(GetLe(b, p, 4)));
      p += 4;
      break;
    case ValueKind::Int64:
      if (!need(8)) return Fail(error, "truncated value");
      g.value = std::to_string(static_cast<int64_t>(GetLe(b, p, 8)));
      p += 8;
      break;
    case ValueKind::Bool:
      if (!need(1)) return Fail(error, "truncated value");
      if (static_cast<unsigned char>(b[p]) > 1) return Fail(error, "boolean other than 0 or 1");
      g.value = std::to_string(static_cast<int>(static_cast<unsigned char>(b[p])));
      p += 1;
      break;
    case ValueKind::Chunk: {
      if (!need(1)) return Fail(error, "truncated value");
      const size_t n = static_cast<unsigned char>(b[p++]);
      if (!need(n)) return Fail(error, "truncated binary chunk");
      static const char kHex[] = "0123456789ABCDEF";
      g.value.clear();
      for (size_t i = 0; i < n; ++i) {
        const unsigned char v = static_cast<unsigned char>(b[p + i]);
        g.value.push_back(kHex[v >> 4]);
        g.value.push_back(kHex[v & 15]);
      }
      p += n;
      break;
    }
    case ValueKind::String: {
      const size_t e = b.find('\0', p);
      if (e == std::string::npos) return Fail(error, "unterminated string");
      g.value = DecodeText(b.substr(p, e - p));
      p = e + 1;
      break;
    }
    default: return Fail(error, "binary value of an undefined group code " + std::to_string(code));
  }
  c.pos = p;
  return true;
}

bool NextGroup(Cursor& c, Group& g, std::string* error) { return c.binary ? ReadGroupBinary(c, g, error) : ReadGroupAscii(c, g, error); }

std::string Handle(const Record& r, int code) {
  for (const Group& g : r) {
    if (g.code == code) return g.value;
  }
  return std::string();
}

bool HasGroup(const Record& r, int code) {
  for (const Group& g : r) {
    if (g.code == code) return true;
  }
  return false;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------- types and text
ValueKind KindOfGroupCode(int c) {
  if (c >= 0 && c <= 9) return ValueKind::String;
  if (c >= 10 && c <= 59) return ValueKind::Double;
  if (c >= 60 && c <= 79) return ValueKind::Int16;
  if (c >= 90 && c <= 99) return ValueKind::Int32;
  if (c >= 100 && c <= 102) return ValueKind::String;
  if (c == 105) return ValueKind::String;
  if (c >= 110 && c <= 149) return ValueKind::Double;
  if (c >= 160 && c <= 169) return ValueKind::Int64;
  if (c >= 170 && c <= 179) return ValueKind::Int16;
  if (c >= 210 && c <= 239) return ValueKind::Double;
  if (c >= 270 && c <= 289) return ValueKind::Int16;
  if (c >= 290 && c <= 299) return ValueKind::Bool;
  if (c >= 300 && c <= 309) return ValueKind::String;
  if (c >= 310 && c <= 319) return ValueKind::Chunk;
  if (c >= 320 && c <= 369) return ValueKind::String;
  if (c >= 370 && c <= 389) return ValueKind::Int16;
  if (c >= 390 && c <= 399) return ValueKind::String;
  if (c >= 400 && c <= 409) return ValueKind::Int16;
  if (c >= 410 && c <= 419) return ValueKind::String;
  if (c >= 420 && c <= 429) return ValueKind::Int32;
  if (c >= 430 && c <= 439) return ValueKind::String;
  if (c >= 440 && c <= 459) return ValueKind::Int32;
  if (c >= 460 && c <= 469) return ValueKind::Double;
  if (c >= 470 && c <= 481) return ValueKind::String;
  if (c == 999) return ValueKind::String;
  if (c >= 1000 && c <= 1009) return ValueKind::String;
  if (c >= 1010 && c <= 1059) return ValueKind::Double;
  if (c >= 1060 && c <= 1070) return ValueKind::Int16;
  if (c == 1071) return ValueKind::Int32;
  return ValueKind::Undefined;
}

bool IsKnownVersion(const std::string& version) {
  for (const char* v : kVersions) {
    if (version == v) return true;
  }
  return false;
}

bool SectionExistsIn(const std::string& section, const std::string& version) {
  if (!IsKnownVersion(version)) return false;
  if (section == "CLASSES" || section == "OBJECTS") return version >= "AC1012";
  if (section == "THUMBNAILIMAGE") return version >= "AC1015";
  if (section == "ACDSDATA") return version >= "AC1027";
  return true;
}

std::string EncodeText(const std::string& utf8, const std::string& version) {
  std::string out;
  if (version >= "AC1021") {
    // UTF-8 as it is; only a backslash that would read back as an escape is written as one.
    for (size_t i = 0; i < utf8.size(); ++i) {
      if (utf8[i] == '\\' && i + 2 < utf8.size() && utf8[i + 1] == 'U' && utf8[i + 2] == '+') {
        AppendEscape(out, '\\');
      } else {
        out.push_back(utf8[i]);
      }
    }
    return out;
  }
  size_t i = 0;
  while (i < utf8.size()) {
    const uint32_t cp = NextCodePoint(utf8, i);
    if (cp == '\\' && i + 1 < utf8.size() && utf8[i] == 'U' && utf8[i + 1] == '+') {
      AppendEscape(out, '\\');
    } else if (cp < 0x80) {
      out.push_back(static_cast<char>(cp));
    } else if (cp < 0x10000) {
      AppendEscape(out, cp);
    } else {
      const uint32_t v = cp - 0x10000;
      AppendEscape(out, 0xD800 + (v >> 10));
      AppendEscape(out, 0xDC00 + (v & 0x3FF));
    }
  }
  return out;
}

namespace {
// \U+XXXX at s[i]: returns the unit and advances, else -1.
long ReadEscape(const std::string& s, size_t i) {
  if (i + 7 > s.size() || s[i] != '\\' || s[i + 1] != 'U' || s[i + 2] != '+') return -1;
  long v = 0;
  for (size_t k = 3; k < 7; ++k) {
    const int d = HexDigit(s[i + k]);
    if (d < 0) return -1;
    v = v * 16 + d;
  }
  return v;
}
}  // namespace

std::string DecodeText(const std::string& text) {
  std::string out;
  size_t i = 0;
  while (i < text.size()) {
    long unit = ReadEscape(text, i);
    if (unit < 0) {
      out.push_back(text[i]);
      ++i;
      continue;
    }
    i += 7;
    if (unit >= 0xD800 && unit <= 0xDBFF) {
      const long low = ReadEscape(text, i);
      if (low >= 0xDC00 && low <= 0xDFFF) {
        i += 7;
        AppendUtf8(out, 0x10000 + (static_cast<uint32_t>(unit - 0xD800) << 10) + static_cast<uint32_t>(low - 0xDC00));
      } else {
        AppendUtf8(out, 0xFFFD);
      }
    } else if (unit >= 0xDC00 && unit <= 0xDFFF) {
      AppendUtf8(out, 0xFFFD);
    } else {
      AppendUtf8(out, static_cast<uint32_t>(unit));
    }
  }
  return out;
}

const Section* File::Find(const std::string& name) const {
  for (const Section& s : sections) {
    if (s.name == name) return &s;
  }
  return nullptr;
}

Section* File::Find(const std::string& name) {
  for (Section& s : sections) {
    if (s.name == name) return &s;
  }
  return nullptr;
}

// ---------------------------------------------------------------------------------------------------- write / read
Result Write(const std::string& path, const File& file, const WriteOptions& options) {
  if (!IsKnownVersion(file.version)) return Result::Failed;
  File work = file;
  {
    std::set<std::string> seen;
    for (const Section& s : work.sections) {
      if (s.name.empty() || !seen.insert(s.name).second) return Result::Failed;
    }
  }
  if (Section* objs = work.Find("OBJECTS")) {
    if (options.order_objects && SectionExistsIn("OBJECTS", work.version)) {
      std::vector<Record> ordered;
      if (!OrderObjects(SplitRecords(objs->groups), ordered)) return Result::Failed;
      objs->groups = JoinRecords(ordered);
    }
  }
  // The header always comes first and starts with $ACADVER.
  Section header;
  header.name = "HEADER";
  header.groups.push_back({9, "$ACADVER"});
  header.groups.push_back({1, work.version});
  if (const Section* old = work.Find("HEADER")) {
    for (size_t i = 0; i < old->groups.size(); ++i) {
      if (old->groups[i].code == 9 && old->groups[i].value == "$ACADVER") {
        ++i;  // its value group
        continue;
      }
      header.groups.push_back(old->groups[i]);
    }
  }
  std::vector<const Section*> order;
  order.push_back(&header);
  for (const Section& s : work.sections) {
    if (s.name == "HEADER") continue;
    if (!SectionAllowed(s.name, work.version)) continue;
    order.push_back(&s);
  }
  // Checks run on what is written.
  File check;
  check.version = work.version;
  for (const Section* s : order) check.sections.push_back(*s);
  if (!CheckFile(check)) return Result::Failed;

  std::string out;
  if (options.binary) out.append(kBinarySentinel, kSentinelBytes);
  const bool bin = options.binary;
  for (const Section* s : order) {
    if (!EmitGroup(out, {0, "SECTION"}, work.version, bin) || !EmitGroup(out, {2, s->name}, work.version, bin)) return Result::Failed;
    for (const Group& g : s->groups) {
      if (!EmitGroup(out, g, work.version, bin)) return Result::Failed;
    }
    if (!EmitGroup(out, {0, "ENDSEC"}, work.version, bin)) return Result::Failed;
  }
  if (!EmitGroup(out, {0, "EOF"}, work.version, bin)) return Result::Failed;
  std::ofstream f(path, std::ios::binary);
  if (!f) return Result::Failed;
  f.write(out.data(), static_cast<std::streamsize>(out.size()));
  return f ? Result::Ok : Result::Failed;
}

Result Read(const std::string& path, File& out_file, std::string* error) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    Fail(error, "cannot open file");
    return Result::Failed;
  }
  const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  Cursor c(bytes);
  if (bytes.size() >= kSentinelBytes && std::memcmp(bytes.data(), kBinarySentinel, kSentinelBytes - 1) == 0 && bytes[kSentinelBytes - 1] == '\0') {
    c.binary = true;
    c.pos = kSentinelBytes;
    // The first group is "0 SECTION": one code byte (0) then 'S' in the narrow form, two code bytes then 'S' in the wide form.
    c.wide_codes = !(c.pos + 1 < bytes.size() && bytes[c.pos + 1] == 'S');
  }
  File file;
  file.version = "AC1009";
  bool saw_eof = false;
  Group g;
  while (!saw_eof) {
    if (!NextGroup(c, g, error)) return Result::Failed;
    if (g.code != 0) {
      Fail(error, "expected a group 0, found code " + std::to_string(g.code));
      return Result::Failed;
    }
    if (g.value == "EOF") {
      saw_eof = true;
      break;
    }
    if (g.value != "SECTION") {
      Fail(error, "expected SECTION, found " + g.value);
      return Result::Failed;
    }
    if (!NextGroup(c, g, error)) return Result::Failed;
    if (g.code != 2 || g.value.empty()) {
      Fail(error, "SECTION without a name");
      return Result::Failed;
    }
    Section s;
    s.name = g.value;
    for (;;) {
      if (!NextGroup(c, g, error)) return Result::Failed;
      if (g.code == 0 && g.value == "ENDSEC") break;
      s.groups.push_back(g);
    }
    file.sections.push_back(std::move(s));
  }
  if (!saw_eof) {
    Fail(error, "no EOF");
    return Result::Failed;
  }
  if (const Section* h = file.Find("HEADER")) {
    for (size_t i = 0; i + 1 < h->groups.size(); ++i) {
      if (h->groups[i].code == 9 && h->groups[i].value == "$ACADVER" && h->groups[i + 1].code == 1) {
        file.version = h->groups[i + 1].value;
        break;
      }
    }
  }
  out_file = std::move(file);
  return Result::Ok;
}

// ---------------------------------------------------------------------------------------------------- structure helpers
std::vector<Record> SplitRecords(const std::vector<Group>& groups) {
  std::vector<Record> out;
  for (const Group& g : groups) {
    if (g.code == 0) out.emplace_back();
    if (!out.empty()) out.back().push_back(g);
  }
  return out;
}

std::vector<Group> JoinRecords(const std::vector<Record>& records) {
  std::vector<Group> out;
  for (const Record& r : records) out.insert(out.end(), r.begin(), r.end());
  return out;
}

Section MakeThumbnailSection(const std::string& bytes) {
  static const char kHex[] = "0123456789ABCDEF";
  Section s;
  s.name = "THUMBNAILIMAGE";
  s.groups.push_back({90, std::to_string(bytes.size())});
  for (size_t i = 0; i < bytes.size(); i += 127) {
    std::string hex;
    const size_t n = std::min<size_t>(127, bytes.size() - i);
    for (size_t k = 0; k < n; ++k) {
      const unsigned char v = static_cast<unsigned char>(bytes[i + k]);
      hex.push_back(kHex[v >> 4]);
      hex.push_back(kHex[v & 15]);
    }
    s.groups.push_back({310, hex});
  }
  return s;
}

bool ThumbnailBytes(const Section& section, std::string& out) {
  if (section.groups.empty() || section.groups[0].code != 90) return false;
  long long size = 0;
  if (!ParseInt(section.groups[0].value, 0, 2147483647LL, size)) return false;
  std::string bytes;
  for (size_t i = 1; i < section.groups.size(); ++i) {
    const Group& g = section.groups[i];
    if (g.code != 310 || !ValueFits(ValueKind::Chunk, g.value) || g.value.size() > 254) return false;
    for (size_t k = 0; k < g.value.size(); k += 2) bytes.push_back(static_cast<char>(HexDigit(g.value[k]) * 16 + HexDigit(g.value[k + 1])));
  }
  if (static_cast<long long>(bytes.size()) != size) return false;
  out = std::move(bytes);
  return true;
}

// ---------------------------------------------------------------------------------------------------- tables
bool IsTableName(const std::string& name) {
  for (const char* t : kTableNames) {
    if (name == t) return true;
  }
  return false;
}

bool BuildTablesSection(const std::vector<Table>& tables, Section& out, std::string* error) {
  Section s;
  s.name = "TABLES";
  for (const Table& t : tables) {
    if (!IsTableName(t.name)) return Fail(error, "unknown table " + t.name);
    s.groups.push_back({0, "TABLE"});
    s.groups.push_back({2, t.name});
    for (const Group& g : t.header) {
      if (g.code == 70) return Fail(error, "the 70 count is written by the builder");
      s.groups.push_back(g);
    }
    s.groups.push_back({70, std::to_string(t.entries.size())});
    for (const Record& e : t.entries) {
      if (e.empty() || e[0].code != 0 || e[0].value != t.name) return Fail(error, "entry of another type in table " + t.name);
      s.groups.insert(s.groups.end(), e.begin(), e.end());
    }
    s.groups.push_back({0, "ENDTAB"});
  }
  out = std::move(s);
  return true;
}

bool ParseTablesSection(const Section& section, std::vector<Table>& out, std::string* error) {
  std::vector<Table> tables;
  const std::vector<Record> records = SplitRecords(section.groups);
  size_t i = 0;
  if (!section.groups.empty() && section.groups[0].code != 0) return Fail(error, "groups before the first table");
  while (i < records.size()) {
    const Record& head = records[i];
    if (head[0].value != "TABLE") return Fail(error, "expected TABLE, found " + head[0].value);
    Table t;
    if (head.size() < 2 || head[1].code != 2 || !IsTableName(head[1].value)) return Fail(error, "TABLE without a known name");
    t.name = head[1].value;
    long long count = -1;
    for (size_t k = 2; k < head.size(); ++k) {
      if (head[k].code == 70) {
        if (count >= 0 || !ParseInt(head[k].value, 0, 2147483647LL, count)) return Fail(error, "bad 70 count in table " + t.name);
      } else {
        t.header.push_back(head[k]);
      }
    }
    if (count < 0) return Fail(error, "table " + t.name + " has no 70 count");
    ++i;
    bool ended = false;
    while (i < records.size()) {
      const Record& r = records[i];
      ++i;
      if (r[0].value == "ENDTAB") {
        ended = true;
        break;
      }
      if (r[0].value != t.name) return Fail(error, "entry " + r[0].value + " in table " + t.name);
      t.entries.push_back(r);
    }
    if (!ended) return Fail(error, "table " + t.name + " has no ENDTAB");
    if (static_cast<long long>(t.entries.size()) != count) return Fail(error, "table " + t.name + " lists " + std::to_string(count) + " but holds " + std::to_string(t.entries.size()));
    tables.push_back(std::move(t));
  }
  out = std::move(tables);
  return true;
}

// ---------------------------------------------------------------------------------------------------- blocks
namespace {
bool SameNameNoCase(const std::string& a, const std::string& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    char x = a[i], y = b[i];
    if (x >= 'a' && x <= 'z') x = static_cast<char>(x - 'a' + 'A');
    if (y >= 'a' && y <= 'z') y = static_cast<char>(y - 'a' + 'A');
    if (x != y) return false;
  }
  return true;
}
bool IsBlockFramingType(const std::string& t) { return t == "BLOCK" || t == "ENDBLK" || t == "SECTION" || t == "ENDSEC" || t == "EOF"; }
}  // namespace

bool IsValidBlockName(const std::string& name) {
  if (name.empty() || name.size() > 255) return false;
  for (size_t i = 0; i < name.size(); ++i) {
    const char c = name[i];
    if (c == '*' && i == 0) continue;
    if (std::strchr("<>/\\\":;?*|,=`", c) != nullptr) return false;
  }
  return true;
}

bool BuildBlocksSection(const std::vector<BlockDef>& blocks, const std::string& version, Section& out, std::string* error) {
  if (!IsKnownVersion(version)) return Fail(error, "unknown release " + version);
  const bool r13 = version != "AC1009";
  Section s;
  s.name = "BLOCKS";
  std::vector<std::string> names;
  for (const BlockDef& b : blocks) {
    if (!IsValidBlockName(b.name)) return Fail(error, "invalid block name '" + b.name + "'");
    for (const std::string& n : names) {
      if (SameNameNoCase(n, b.name)) return Fail(error, "block " + b.name + " is defined twice");
    }
    names.push_back(b.name);
    if (b.flags < 0 || b.flags > 127) return Fail(error, "block " + b.name + ": flags out of range");
    const bool xref_flag = (b.flags & 12) != 0;
    if (xref_flag != !b.xref_path.empty()) return Fail(error, "block " + b.name + ": the xref flag and the xref path disagree");
    if (b.layer.empty()) return Fail(error, "block " + b.name + ": no layer");
    if (r13 && (b.handle.empty() || b.owner.empty() || b.end_handle.empty())) return Fail(error, "block " + b.name + ": handles and owner are required from AC1012");
    s.groups.push_back({0, "BLOCK"});
    if (r13) {
      s.groups.push_back({5, b.handle});
      s.groups.push_back({330, b.owner});
      s.groups.push_back({100, "AcDbEntity"});
    }
    s.groups.push_back({8, b.layer});
    if (r13) s.groups.push_back({100, "AcDbBlockBegin"});
    s.groups.push_back({2, b.name});
    s.groups.push_back({70, std::to_string(b.flags)});
    s.groups.push_back({10, NumberText(b.base_x)});
    s.groups.push_back({20, NumberText(b.base_y)});
    s.groups.push_back({30, NumberText(b.base_z)});
    s.groups.push_back({3, b.name});
    if (!b.xref_path.empty()) s.groups.push_back({1, b.xref_path});
    for (const Record& e : b.entities) {
      if (e.empty() || e[0].code != 0 || IsBlockFramingType(e[0].value)) return Fail(error, "block " + b.name + ": malformed entity record");
      s.groups.insert(s.groups.end(), e.begin(), e.end());
    }
    s.groups.push_back({0, "ENDBLK"});
    if (r13) {
      s.groups.push_back({5, b.end_handle});
      s.groups.push_back({330, b.owner});
      s.groups.push_back({100, "AcDbEntity"});
    }
    s.groups.push_back({8, b.layer});
    if (r13) s.groups.push_back({100, "AcDbBlockEnd"});
  }
  out = std::move(s);
  return true;
}

bool ParseBlocksSection(const Section& section, std::vector<BlockDef>& out, std::string* error) {
  std::vector<BlockDef> blocks;
  if (!section.groups.empty() && section.groups[0].code != 0) return Fail(error, "groups before the first record");
  const std::vector<Record> records = SplitRecords(section.groups);
  bool open = false;
  for (const Record& r : records) {
    const std::string& type = r[0].value;
    if (type == "BLOCK") {
      if (open) return Fail(error, "BLOCK inside a block");
      BlockDef b;
      b.layer.clear();
      bool have_name = false, have_name3 = false, have_flags = false;
      std::string name3;
      for (size_t i = 1; i < r.size(); ++i) {
        const Group& g = r[i];
        switch (g.code) {
          case 5: b.handle = g.value; break;
          case 330: b.owner = g.value; break;
          case 8: b.layer = g.value; break;
          case 2:
            if (have_name) return Fail(error, "BLOCK with two names");
            have_name = true;
            b.name = g.value;
            break;
          case 3: have_name3 = true; name3 = g.value; break;
          case 70: {
            long long f = 0;
            if (have_flags || !ParseInt(g.value, 0, 127, f)) return Fail(error, "bad flags in a BLOCK");
            have_flags = true;
            b.flags = static_cast<int>(f);
            break;
          }
          case 10: case 20: case 30: {
            double v = 0;
            if (!ParseDouble(g.value, v)) return Fail(error, "bad base point in a BLOCK");
            (g.code == 10 ? b.base_x : g.code == 20 ? b.base_y : b.base_z) = v;
            break;
          }
          case 1: b.xref_path = g.value; break;
          default: break;
        }
      }
      if (!have_name || !IsValidBlockName(b.name)) return Fail(error, "BLOCK without a valid name");
      if (have_name3 && name3 != b.name) return Fail(error, "BLOCK names (2 and 3) differ");
      if (b.layer.empty()) b.layer = "0";
      for (const BlockDef& o : blocks) {
        if (SameNameNoCase(o.name, b.name)) return Fail(error, "block " + b.name + " is defined twice");
      }
      if (((b.flags & 12) != 0) != !b.xref_path.empty()) return Fail(error, "block " + b.name + ": the xref flag and the xref path disagree");
      blocks.push_back(std::move(b));
      open = true;
    } else if (type == "ENDBLK") {
      if (!open) return Fail(error, "ENDBLK without BLOCK");
      BlockDef& b = blocks.back();
      for (const Group& g : r) {
        if (g.code == 5) b.end_handle = g.value;
        if (g.code == 330 && !b.owner.empty() && g.value != b.owner) return Fail(error, "ENDBLK owner differs from the BLOCK owner");
      }
      open = false;
    } else {
      if (!open) return Fail(error, "record " + type + " outside a block");
      if (IsBlockFramingType(type)) return Fail(error, "record " + type + " inside a block");
      blocks.back().entities.push_back(r);
    }
  }
  if (open) return Fail(error, "block " + blocks.back().name + " has no ENDBLK");
  out = std::move(blocks);
  return true;
}

// ---------------------------------------------------------------------------------------------------- objects
bool IsStandardObjectType(const std::string& type) {
  for (const char* t : kStandardObjects) {
    if (type == t) return true;
  }
  return false;
}

bool OrderObjects(const std::vector<Record>& objects, std::vector<Record>& ordered, std::string* error) {
  if (objects.empty()) {
    ordered.clear();
    return true;
  }
  std::map<std::string, size_t> index;
  size_t root = objects.size();
  for (size_t i = 0; i < objects.size(); ++i) {
    const std::string h = Handle(objects[i], 5);
    if (h.empty()) return Fail(error, "object without a handle");
    if (!index.emplace(h, i).second) return Fail(error, "duplicate handle " + h);
    if (objects[i][0].value == "DICTIONARY" && Handle(objects[i], 330) == "0") {
      if (root != objects.size()) return Fail(error, "more than one root dictionary");
      root = i;
    }
  }
  if (root == objects.size()) return Fail(error, "no root dictionary");
  // Kahn's algorithm that always takes the earliest input position among the objects whose owner is already placed (or is not an object).
  std::map<std::string, std::vector<size_t>> children;
  std::set<size_t> ready;
  for (size_t i = 0; i < objects.size(); ++i) {
    if (i == root) continue;
    const std::string owner = Handle(objects[i], 330);
    if (index.count(owner) != 0) {
      children[owner].push_back(i);
    } else {
      ready.insert(i);
    }
  }
  std::vector<Record> out;
  out.push_back(objects[root]);
  for (size_t child : children[Handle(objects[root], 5)]) ready.insert(child);
  while (!ready.empty()) {
    const size_t next = *ready.begin();
    ready.erase(ready.begin());
    out.push_back(objects[next]);
    for (size_t child : children[Handle(objects[next], 5)]) ready.insert(child);
  }
  if (out.size() != objects.size()) return Fail(error, "ownership cycle");
  ordered = std::move(out);
  return true;
}

bool IsObjectHeapOrdered(const std::vector<Record>& objects, std::string* error) {
  if (objects.empty()) return Fail(error, "no objects");
  if (objects[0][0].value != "DICTIONARY" || Handle(objects[0], 330) != "0") return Fail(error, "the first object is not the root dictionary");
  std::set<std::string> later;
  for (const Record& r : objects) later.insert(Handle(r, 5));
  std::set<std::string> seen;
  for (const Record& r : objects) {
    const std::string owner = Handle(r, 330);
    if (later.count(owner) != 0 && seen.count(owner) == 0) return Fail(error, "object " + Handle(r, 5) + " precedes its owner " + owner);
    seen.insert(Handle(r, 5));
  }
  return true;
}

bool CheckFile(const File& file, std::string* error) {
  std::set<std::string> handles;
  auto add_handle = [&](const Record& r) {
    for (int code : {5, 105}) {
      const std::string h = Handle(r, code);
      if (!h.empty() && !handles.insert(h).second) return false;
    }
    return true;
  };
  for (const char* name : {"TABLES", "BLOCKS", "ENTITIES", "OBJECTS"}) {
    const Section* s = file.Find(name);
    if (!s) continue;
    for (const Record& r : SplitRecords(s->groups)) {
      if (!add_handle(r)) return Fail(error, "duplicate handle in " + std::string(name));
    }
  }
  if (const Section* blocks = file.Find("BLOCKS")) {
    std::vector<BlockDef> parsed;
    std::string block_error;
    if (!ParseBlocksSection(*blocks, parsed, &block_error)) return Fail(error, "BLOCKS: " + block_error);
  }
  if (const Section* tables = file.Find("TABLES")) {
    std::vector<Table> parsed;
    std::string table_error;
    if (!ParseTablesSection(*tables, parsed, &table_error)) return Fail(error, "TABLES: " + table_error);
  }
  const Section* objs = file.Find("OBJECTS");
  if (!objs) return true;
  const std::vector<Record> objects = SplitRecords(objs->groups);
  std::map<std::string, const Record*> by_handle;
  for (const Record& r : objects) by_handle[Handle(r, 5)] = &r;
  std::set<std::string> classes;
  if (const Section* cl = file.Find("CLASSES")) {
    for (const Record& r : SplitRecords(cl->groups)) {
      if (r[0].value == "CLASS" && !Handle(r, 1).empty() && !Handle(r, 2).empty()) classes.insert(Handle(r, 1));
    }
  }
  for (const Record& r : objects) {
    const std::string owner = Handle(r, 330);
    if (!HasGroup(r, 330)) return Fail(error, "object " + Handle(r, 5) + " has no owner");
    if (owner != "0" && handles.count(owner) == 0) return Fail(error, "owner " + owner + " is not defined");
    if (!IsStandardObjectType(r[0].value) && classes.count(r[0].value) == 0) return Fail(error, "object type " + r[0].value + " has no CLASS record");
    if (r[0].value == "DICTIONARY" || r[0].value == "ACDBDICTIONARYWDFLT") {
      for (const Group& g : r) {
        if (g.code != 350 && g.code != 360) continue;
        const auto it = by_handle.find(g.value);
        if (it == by_handle.end()) return Fail(error, "dictionary entry " + g.value + " is not an object");
        if (Handle(*it->second, 330) != Handle(r, 5)) return Fail(error, "dictionary entry " + g.value + " is not owned by its dictionary");
      }
    }
  }
  return true;
}

}  // namespace dino8::kernel::dxf
