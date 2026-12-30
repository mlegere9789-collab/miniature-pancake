#include "dino8/kernel/dxf_objects.h"

#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/dxf_handles.h"

namespace dino8::kernel::dxf {

namespace {

bool Fail(std::string* error, const std::string& text) {
  if (error) *error = text;
  return false;
}

bool ParseIntText(const std::string& text, long long lo, long long hi, long long& out) {
  if (text.empty()) return false;
  const char first = text[0];
  if (!(first == '-' || first == '+' || (first >= '0' && first <= '9'))) return false;
  errno = 0;
  char* end = nullptr;
  const long long v = std::strtoll(text.c_str(), &end, 10);
  if (errno != 0 || end != text.c_str() + text.size() || v < lo || v > hi) return false;
  out = v;
  return true;
}

bool ParseDoubleText(const std::string& text, double& out) {
  if (text.empty()) return false;
  const char first = text[0];
  if (!(first == '-' || first == '+' || first == '.' || (first >= '0' && first <= '9'))) return false;
  char* end = nullptr;
  const double v = std::strtod(text.c_str(), &end);
  if (end != text.c_str() + text.size() || !std::isfinite(v)) return false;
  out = v;
  return true;
}

bool IsHexText(const std::string& s) {
  for (char c : s) {
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return false;
  }
  return true;
}

enum class Check { Any, Flag, Handle, NonEmpty, Cloning };

// True when `value` is acceptable for group `code` under `check`. Any means: the value fits the value type of the code.
bool CheckValue(int code, const std::string& value, Check check) {
  if (value.find('\n') != std::string::npos || value.find('\r') != std::string::npos) return false;
  unsigned long long handle = 0;
  switch (check) {
    case Check::Flag: return value == "0" || value == "1";
    case Check::Handle: return ParseHandle(value, handle);
    case Check::NonEmpty: return !value.empty();
    case Check::Cloning: {
      long long mode = 0;
      return ParseIntText(value, 0, 5, mode);
    }
    case Check::Any: break;
  }
  long long iv = 0;
  double dv = 0;
  switch (KindOfGroupCode(code)) {
    case ValueKind::Double: return ParseDoubleText(value, dv);
    case ValueKind::Int16: return ParseIntText(value, -32768, 32767, iv);
    case ValueKind::Int32: return ParseIntText(value, -2147483648LL, 2147483647LL, iv);
    case ValueKind::Int64: return ParseIntText(value, INT64_MIN, INT64_MAX, iv);
    case ValueKind::Bool: return value == "0" || value == "1";
    case ValueKind::Chunk: return value.size() % 2 == 0 && IsHexText(value);
    default: return true;
  }
}

// ---------------------------------------------------------------------------------------------------------------- OBJECTS schemas
struct Slot {
  int kind = 0;  // 0 marker, 1 tuple of groups repeated min_rep..max_rep times (-1 = no limit), 2 free groups with codes lo..hi
  std::string marker;
  std::vector<int> codes;
  std::vector<Check> checks;
  int min_rep = 1;
  int max_rep = 1;
  int lo = 0;
  int hi = 0;
};

struct Schema {
  std::vector<std::string> types;
  std::vector<Slot> slots;
  int count_field = -1;    // index (markers left out) of the field whose value must match what is counted
  int counted_code = 0;    // the code counted: number of groups of that code (mode 1) or their total bytes, a hex chunk being two characters per byte (mode 2)
  int count_mode = 0;
};

Slot Marker(const char* text) {
  Slot s;
  s.kind = 0;
  s.marker = text;
  return s;
}
Slot One(int code, Check check) {
  Slot s;
  s.kind = 1;
  s.codes = {code};
  s.checks = {check};
  return s;
}
Slot Many(int code, Check check) {
  Slot s = One(code, check);
  s.min_rep = 0;
  s.max_rep = -1;
  return s;
}
Slot Tuple(std::vector<int> codes, std::vector<Check> checks) {
  Slot s;
  s.kind = 1;
  s.codes = std::move(codes);
  s.checks = std::move(checks);
  s.min_rep = 0;
  s.max_rep = -1;
  return s;
}
Slot Free(int lo, int hi) {
  Slot s;
  s.kind = 2;
  s.lo = lo;
  s.hi = hi;
  return s;
}

const std::vector<Schema>& Schemas() {
  static const std::vector<Schema> all = [] {
    std::vector<Schema> v;
    {
      Schema s;
      s.types = {"GROUP"};
      s.slots = {Marker("AcDbGroup"), One(300, Check::Any), One(70, Check::Flag), One(71, Check::Flag), Many(340, Check::Handle)};
      v.push_back(s);
    }
    {
      Schema s;
      s.types = {"IDBUFFER"};
      s.slots = {Marker("AcDbIdBuffer"), Many(330, Check::Handle)};
      v.push_back(s);
    }
    {
      Schema s;
      s.types = {"IMAGEDEF"};
      s.slots = {Marker("AcDbRasterImageDef"), One(90, Check::Any), One(1, Check::NonEmpty), One(10, Check::Any), One(20, Check::Any), One(11, Check::Any), One(21, Check::Any)};
      v.push_back(s);
    }
    {
      Schema s;
      s.types = {"IMAGEDEF_REACTOR"};
      s.slots = {Marker("AcDbRasterImageDefReactor"), One(90, Check::Any), One(330, Check::Handle)};
      v.push_back(s);
    }
    {
      Schema s;
      s.types = {"LAYER_FILTER"};
      s.slots = {Marker("AcDbFilter"), Marker("AcDbLayerFilter"), Many(8, Check::NonEmpty)};
      v.push_back(s);
    }
    {
      Schema s;
      s.types = {"LAYER_INDEX"};
      s.slots = {Marker("AcDbIndex"), One(40, Check::Any), Marker("AcDbLayerIndex"),
                 Tuple({8, 360, 90}, {Check::NonEmpty, Check::Handle, Check::Any})};
      v.push_back(s);
    }
    {
      Schema s;
      s.types = {"LIGHTLIST"};
      s.slots = {Marker("AcDbLightList"), One(90, Check::Any), One(90, Check::Any), Tuple({5, 1}, {Check::Handle, Check::NonEmpty})};
      s.count_field = 1;
      s.counted_code = 5;
      s.count_mode = 1;
      v.push_back(s);
    }
    {
      Schema s;
      s.types = {"RASTERVARIABLES"};
      s.slots = {Marker("AcDbRasterVariables"), One(90, Check::Any), One(70, Check::Any), One(71, Check::Flag), One(72, Check::Any)};
      v.push_back(s);
    }
    {
      Schema s;
      s.types = {"SECTIONMANAGER"};
      s.slots = {Marker("AcDbSectionManager"), One(70, Check::Flag), One(90, Check::Any), Many(330, Check::Handle)};
      s.count_field = 1;
      s.counted_code = 330;
      s.count_mode = 1;
      v.push_back(s);
    }
    {
      Schema s;
      s.types = {"SORTENTSTABLE"};
      s.slots = {Marker("AcDbSortentsTable"), One(330, Check::Handle), Tuple({331, 5}, {Check::Handle, Check::Handle})};
      v.push_back(s);
    }
    {
      Schema s;
      s.types = {"PDFDEFINITION", "DGNDEFINITION", "DWFDEFINITION"};
      s.slots = {Marker("AcDbUnderlayDefinition"), One(1, Check::NonEmpty), One(2, Check::Any)};
      v.push_back(s);
    }
    {
      Schema s;
      s.types = {"VBA_PROJECT"};
      s.slots = {Marker("AcDbVbaProject"), One(90, Check::Any), Many(310, Check::Any)};
      s.count_field = 0;
      s.counted_code = 310;
      s.count_mode = 2;
      v.push_back(s);
    }
    {
      Schema s;
      s.types = {"WIPEOUTVARIABLES"};
      s.slots = {Marker("AcDbWipeoutVariables"), One(90, Check::Any), One(70, Check::Flag)};
      v.push_back(s);
    }
    {
      Schema s;
      s.types = {"XRECORD"};
      s.slots = {Marker("AcDbXrecord"), One(280, Check::Cloning), Free(1, 369)};
      v.push_back(s);
    }
    return v;
  }();
  return all;
}

const Schema* FindSchema(const std::string& type) {
  for (const Schema& s : Schemas()) {
    for (const std::string& t : s.types) {
      if (t == type) return &s;
    }
  }
  return nullptr;
}

// Reads `in` slot by slot (with or without the markers) and writes the checked groups to `out` (with or without the markers).
bool Walk(const Schema& schema, const std::vector<Group>& in, bool in_marked, std::vector<Group>& out, bool out_marked, std::string* error) {
  size_t at = 0;
  for (const Slot& slot : schema.slots) {
    if (slot.kind == 0) {
      if (in_marked) {
        if (at >= in.size() || in[at].code != 100 || in[at].value != slot.marker) return Fail(error, "missing subclass marker " + slot.marker);
        ++at;
      }
      if (out_marked) out.push_back({100, slot.marker});
    } else if (slot.kind == 1) {
      int reps = 0;
      while (slot.max_rep < 0 || reps < slot.max_rep) {
        if (at >= in.size() || in[at].code != slot.codes[0]) break;
        if (at + slot.codes.size() > in.size()) return Fail(error, "incomplete group tuple");
        for (size_t i = 0; i < slot.codes.size(); ++i) {
          const Group& g = in[at + i];
          if (g.code != slot.codes[i]) return Fail(error, "unexpected group code " + std::to_string(g.code));
          if (!CheckValue(g.code, g.value, slot.checks[i])) return Fail(error, "bad value for group code " + std::to_string(g.code));
          out.push_back(g);
        }
        at += slot.codes.size();
        ++reps;
      }
      if (reps < slot.min_rep) return Fail(error, "missing group code " + std::to_string(slot.codes[0]));
    } else {
      while (at < in.size()) {
        const Group& g = in[at];
        if (g.code < slot.lo || g.code > slot.hi || g.code == 5 || g.code == 100 || g.code == 102 || g.code == 105) break;
        const Check check = (g.code >= 320 && g.code <= 369) ? Check::Handle : Check::Any;
        if (!CheckValue(g.code, g.value, check)) return Fail(error, "bad value for group code " + std::to_string(g.code));
        out.push_back(g);
        ++at;
      }
    }
  }
  if (at != in.size()) return Fail(error, "unexpected group code " + std::to_string(in[at].code));
  return true;
}

bool CheckCounts(const Schema& schema, const std::vector<Group>& fields, std::string* error) {
  if (schema.count_mode == 0) return true;
  long long declared = 0;
  if (!ParseIntText(fields.at(static_cast<size_t>(schema.count_field)).value, 0, 2147483647LL, declared)) return Fail(error, "negative count");
  long long counted = 0;
  for (const Group& g : fields) {
    if (g.code != schema.counted_code) continue;
    long long amount = 1;
    if (schema.count_mode == 2) amount = static_cast<long long>(g.value.size() / 2);
    counted += amount;
  }
  if (counted != declared) return Fail(error, "count does not match the groups that follow");
  return true;
}

}  // namespace

bool IsKnownObjectType(const std::string& type) { return FindSchema(type) != nullptr; }

bool BuildObjectRecord(const ObjectData& object, Record& out, std::string* error) {
  const Schema* schema = FindSchema(object.type);
  if (!schema) return Fail(error, "unknown object type " + object.type);
  unsigned long long handle = 0;
  if (!ParseHandle(object.handle, handle)) return Fail(error, "bad handle");
  if (!ParseHandle(object.owner, handle)) return Fail(error, "bad owner handle");
  for (const std::string& r : object.reactors) {
    if (!ParseHandle(r, handle)) return Fail(error, "bad reactor handle");
  }
  std::vector<Group> body;
  if (!Walk(*schema, object.fields, false, body, true, error)) return false;
  if (!CheckCounts(*schema, object.fields, error)) return false;
  Record rec;
  rec.push_back({0, object.type});
  rec.push_back({5, object.handle});
  if (!object.reactors.empty()) {
    rec.push_back({102, "{ACAD_REACTORS"});
    for (const std::string& r : object.reactors) rec.push_back({330, r});
    rec.push_back({102, "}"});
  }
  rec.push_back({330, object.owner});
  rec.insert(rec.end(), body.begin(), body.end());
  out = rec;
  return true;
}

bool ParseObjectRecord(const Record& record, ObjectData& out, std::string* error) {
  if (record.size() < 3 || record[0].code != 0) return Fail(error, "not an object record");
  const Schema* schema = FindSchema(record[0].value);
  if (!schema) return Fail(error, "unknown object type " + record[0].value);
  ObjectData obj;
  obj.type = record[0].value;
  unsigned long long handle = 0;
  if (record[1].code != 5 || !ParseHandle(record[1].value, handle)) return Fail(error, "missing or bad handle");
  obj.handle = record[1].value;
  size_t at = 2;
  if (record[at].code == 102 && record[at].value == "{ACAD_REACTORS") {
    ++at;
    while (at < record.size() && record[at].code == 330) {
      if (!ParseHandle(record[at].value, handle)) return Fail(error, "bad reactor handle");
      obj.reactors.push_back(record[at].value);
      ++at;
    }
    if (at >= record.size() || record[at].code != 102 || record[at].value != "}") return Fail(error, "reactor block is not closed");
    ++at;
  }
  if (at >= record.size() || record[at].code != 330 || !ParseHandle(record[at].value, handle)) return Fail(error, "missing or bad owner handle");
  obj.owner = record[at].value;
  ++at;
  const std::vector<Group> body(record.begin() + static_cast<std::ptrdiff_t>(at), record.end());
  if (!Walk(*schema, body, true, obj.fields, false, error)) return false;
  if (!CheckCounts(*schema, obj.fields, error)) return false;
  out = obj;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------- CLASSES
bool BuildClassRecord(const ClassRecord& c, Record& out, std::string* error) {
  if (c.record_name.empty() || c.cpp_name.empty()) return Fail(error, "a class needs a record name and a C++ class name");
  if (c.proxy_flags < 0 || c.proxy_flags > 2147483647LL) return Fail(error, "proxy flags out of range");
  if (c.instance_count < 0 || c.instance_count > 2147483647LL) return Fail(error, "instance count out of range");
  if ((c.was_proxy != 0 && c.was_proxy != 1) || (c.is_entity != 0 && c.is_entity != 1)) return Fail(error, "flags must be 0 or 1");
  out = {{0, "CLASS"},
         {1, c.record_name},
         {2, c.cpp_name},
         {3, c.application},
         {90, std::to_string(c.proxy_flags)},
         {91, std::to_string(c.instance_count)},
         {280, std::to_string(c.was_proxy)},
         {281, std::to_string(c.is_entity)}};
  return true;
}

bool ParseClassRecord(const Record& record, ClassRecord& out, std::string* error) {
  static const int kCodes[8] = {0, 1, 2, 3, 90, 91, 280, 281};
  if (record.size() != 8) return Fail(error, "a CLASS record has eight groups");
  for (size_t i = 0; i < 8; ++i) {
    if (record[i].code != kCodes[i]) return Fail(error, "unexpected group code " + std::to_string(record[i].code));
  }
  if (record[0].value != "CLASS") return Fail(error, "not a CLASS record");
  ClassRecord c;
  c.record_name = record[1].value;
  c.cpp_name = record[2].value;
  c.application = record[3].value;
  long long flag = 0;
  if (!ParseIntText(record[4].value, 0, 2147483647LL, c.proxy_flags)) return Fail(error, "bad proxy flags");
  if (!ParseIntText(record[5].value, 0, 2147483647LL, c.instance_count)) return Fail(error, "bad instance count");
  if (!ParseIntText(record[6].value, 0, 1, flag)) return Fail(error, "bad was-a-proxy flag");
  c.was_proxy = static_cast<int>(flag);
  if (!ParseIntText(record[7].value, 0, 1, flag)) return Fail(error, "bad is-an-entity flag");
  c.is_entity = static_cast<int>(flag);
  if (c.record_name.empty() || c.cpp_name.empty()) return Fail(error, "a class needs a record name and a C++ class name");
  out = c;
  return true;
}

bool BuildClassesSection(const std::vector<ClassRecord>& classes, const std::string& version, Section& out, std::string* error) {
  if (!SectionExistsIn("CLASSES", version)) return Fail(error, "this release has no CLASSES section");
  Section s;
  s.name = "CLASSES";
  std::set<std::string> seen;
  for (const ClassRecord& c : classes) {
    Record r;
    if (!BuildClassRecord(c, r, error)) return false;
    if (!seen.insert(c.record_name).second) return Fail(error, "class declared twice: " + c.record_name);
    s.groups.insert(s.groups.end(), r.begin(), r.end());
  }
  out = s;
  return true;
}

bool ParseClassesSection(const Section& section, std::vector<ClassRecord>& out, std::string* error) {
  if (section.name != "CLASSES") return Fail(error, "not the CLASSES section");
  if (!section.groups.empty() && section.groups[0].code != 0) return Fail(error, "a group before the first record");
  std::vector<ClassRecord> list;
  std::set<std::string> seen;
  for (const Record& r : SplitRecords(section.groups)) {
    ClassRecord c;
    if (!ParseClassRecord(r, c, error)) return false;
    if (!seen.insert(c.record_name).second) return Fail(error, "class declared twice: " + c.record_name);
    list.push_back(c);
  }
  out = list;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------- HEADER
namespace {

enum class VarCheck { Plain, Version, Handle, Guid };

struct KnownVar {
  const char* name;
  std::vector<int> codes;
  VarCheck check;
};

const std::vector<KnownVar>& KnownVars() {
  static const std::vector<KnownVar> all = {
      {"$ACADVER", {1}, VarCheck::Version},
      {"$HANDSEED", {5}, VarCheck::Handle},
      {"$INSUNITS", {70}, VarCheck::Plain},
      {"$MEASUREMENT", {70}, VarCheck::Plain},
      {"$LTSCALE", {40}, VarCheck::Plain},
      {"$DIMSTYLE", {2}, VarCheck::Plain},
      {"$CLAYER", {8}, VarCheck::Plain},
      {"$EXTMIN", {10, 20, 30}, VarCheck::Plain},
      {"$EXTMAX", {10, 20, 30}, VarCheck::Plain},
      {"$LIMMIN", {10, 20}, VarCheck::Plain},
      {"$LIMMAX", {10, 20}, VarCheck::Plain},
      {"$UCSORG", {10, 20, 30}, VarCheck::Plain},
      {"$TDCREATE", {40}, VarCheck::Plain},
      {"$TDUCREATE", {40}, VarCheck::Plain},
      {"$TDUPDATE", {40}, VarCheck::Plain},
      {"$TDUUPDATE", {40}, VarCheck::Plain},
      {"$TDINDWG", {40}, VarCheck::Plain},
      {"$TDUSRTIMER", {40}, VarCheck::Plain},
      {"$FINGERPRINTGUID", {2}, VarCheck::Guid},
      {"$VERSIONGUID", {2}, VarCheck::Guid},
  };
  return all;
}

const KnownVar* FindKnown(const std::string& name) {
  for (const KnownVar& k : KnownVars()) {
    if (name == k.name) return &k;
  }
  return nullptr;
}

bool IsGuidText(const std::string& s) {
  if (s.size() != 38 || s[0] != '{' || s[37] != '}') return false;
  for (size_t i = 1; i < 37; ++i) {
    const bool dash = (i == 9 || i == 14 || i == 19 || i == 24);
    if (dash) {
      if (s[i] != '-') return false;
    } else if (!IsHexText(std::string(1, s[i]))) {
      return false;
    }
  }
  return true;
}

bool CheckVar(const HeaderVar& v, std::string* error) {
  if (v.name.size() < 2 || v.name[0] != '$') return Fail(error, "a header variable name starts with $");
  if (v.values.empty()) return Fail(error, "a header variable has at least one value group");
  const KnownVar* known = FindKnown(v.name);
  if (!known) {
    for (const Group& g : v.values) {
      if (g.code < 1 || g.code > 1071 || g.code == 9 || !CheckValue(g.code, g.value, Check::Any)) return Fail(error, "bad value group in " + v.name);
    }
    return true;
  }
  if (v.values.size() != known->codes.size()) return Fail(error, "wrong number of value groups in " + v.name);
  for (size_t i = 0; i < known->codes.size(); ++i) {
    const Group& g = v.values[i];
    if (g.code != known->codes[i]) return Fail(error, "wrong group code in " + v.name);
    Check check = Check::Any;
    if (known->check == VarCheck::Handle) check = Check::Handle;
    if (!CheckValue(g.code, g.value, check)) return Fail(error, "bad value in " + v.name);
    if (known->check == VarCheck::Version && !IsKnownVersion(g.value)) return Fail(error, "unknown release in " + v.name);
    if (known->check == VarCheck::Guid && !IsGuidText(g.value)) return Fail(error, "malformed GUID in " + v.name);
  }
  return true;
}

}  // namespace

bool HeaderVariableCodes(const std::string& name, std::vector<int>& codes) {
  const KnownVar* k = FindKnown(name);
  if (!k) return false;
  codes = k->codes;
  return true;
}

bool BuildHeaderSection(const std::vector<HeaderVar>& vars, Section& out, std::string* error) {
  Section s;
  s.name = "HEADER";
  std::set<std::string> seen;
  for (const HeaderVar& v : vars) {
    if (!CheckVar(v, error)) return false;
    if (!seen.insert(v.name).second) return Fail(error, "variable written twice: " + v.name);
    s.groups.push_back({9, v.name});
    s.groups.insert(s.groups.end(), v.values.begin(), v.values.end());
  }
  out = s;
  return true;
}

bool ParseHeaderSection(const Section& section, std::vector<HeaderVar>& out, std::string* error) {
  if (section.name != "HEADER") return Fail(error, "not the HEADER section");
  std::vector<HeaderVar> list;
  std::set<std::string> seen;
  for (const Group& g : section.groups) {
    if (g.code == 9) {
      HeaderVar v;
      v.name = g.value;
      list.push_back(v);
    } else {
      if (list.empty()) return Fail(error, "a value group before the first variable name");
      list.back().values.push_back(g);
    }
  }
  for (const HeaderVar& v : list) {
    if (!CheckVar(v, error)) return false;
    if (!seen.insert(v.name).second) return Fail(error, "variable written twice: " + v.name);
  }
  out = list;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------- Julian dates
namespace {

long long DaysFromCivil(long long y, int m, int d) {
  if (m <= 2) --y;
  const long long era = (y >= 0 ? y : y - 399) / 400;
  const long long yoe = y - era * 400;
  const long long doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  const long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

void CivilFromDays(long long z, long long& y, int& m, int& d) {
  z += 719468;
  const long long era = (z >= 0 ? z : z - 146096) / 146097;
  const long long doe = z - era * 146097;
  const long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const long long mp = (5 * doy + 2) / 153;
  d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  y = yoe + era * 400 + (m <= 2 ? 1 : 0);
}

bool IsLeap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

int DaysInMonth(int y, int m) {
  static const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return (m == 2 && IsLeap(y)) ? 29 : kDays[m - 1];
}

constexpr double kUnixEpochJulian = 2440587.5;

}  // namespace

bool JulianDateOf(int year, int month, int day, int hour, int minute, double second, double& jd) {
  if (year < 1 || year > 9999 || month < 1 || month > 12 || day < 1 || day > DaysInMonth(year, month)) return false;
  if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || !(second >= 0.0 && second < 60.0)) return false;
  const double seconds_of_day = hour * 3600.0 + minute * 60.0 + second;
  jd = static_cast<double>(DaysFromCivil(year, month, day)) + kUnixEpochJulian + seconds_of_day / 86400.0;
  return true;
}

bool CalendarOfJulianDate(double jd, int& year, int& month, int& day, int& hour, int& minute, int& second) {
  if (!std::isfinite(jd)) return false;
  const double t = jd - kUnixEpochJulian;
  double days = std::floor(t);
  long long whole_seconds = static_cast<long long>(std::floor((t - days) * 86400.0 + 0.5));
  if (whole_seconds >= 86400) {
    whole_seconds -= 86400;
    days += 1.0;
  }
  if (days < -719162.0 || days > 2932896.0) return false;  // outside the years 1 to 9999
  long long y = 0;
  CivilFromDays(static_cast<long long>(days), y, month, day);
  year = static_cast<int>(y);
  hour = static_cast<int>(whole_seconds / 3600);
  minute = static_cast<int>((whole_seconds % 3600) / 60);
  second = static_cast<int>(whole_seconds % 60);
  return true;
}

double DaysOfSeconds(double seconds) { return seconds / 86400.0; }

}  // namespace dino8::kernel::dxf
