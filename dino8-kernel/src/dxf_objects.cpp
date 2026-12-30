#include "dino8/kernel/dxf_objects.h"

#include <array>
#include <cerrno>
#include <cstddef>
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

bool ParseIntText(const std::string& text, long long lo, long long hi, long long& out) {
  const char first = text[0];  // the terminating zero for an empty text, which no number starts with
  if (!(first == '-' || first == '+' || (first >= '0' && first <= '9'))) return false;
  errno = 0;
  char* end = nullptr;
  const long long v = std::strtoll(text.c_str(), &end, 10);
  if (errno != 0 || end != text.c_str() + text.size() || v < lo || v > hi) return false;
  out = v;
  return true;
}

bool IntFits(const std::string& text, long long lo, long long hi) {
  long long unused;
  return ParseIntText(text, lo, hi, unused);
}

bool DoubleFits(const std::string& text) {
  const char first = text[0];
  if (!(first == '-' || first == '+' || first == '.' || (first >= '0' && first <= '9'))) return false;
  for (char c : text) {  // decimal text only: no hexadecimal floats, no inf or nan words
    if (!((c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.' || c == 'e' || c == 'E')) return false;
  }
  char* end = nullptr;
  const double v = std::strtod(text.c_str(), &end);
  return end == text.c_str() + text.size() && std::isfinite(v);
}

bool IsHexDigit(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

bool IsHexText(const std::string& s) {
  for (char c : s) {
    if (!IsHexDigit(c)) return false;
  }
  return true;
}

bool IsHandle(const std::string& text) {
  unsigned long long unused;
  return ParseHandle(text, unused);
}

enum class Check { Any, Flag, Handle, NonEmpty, Cloning };

// True when `value` is acceptable for group `code` under `check`. Any means: the value fits the value type of the code.
bool CheckValue(int code, const std::string& value, Check check) {
  if (value.find('\n') != std::string::npos || value.find('\r') != std::string::npos) return false;
  switch (check) {
    case Check::Flag: return value == "0" || value == "1";
    case Check::Handle: return IsHandle(value);
    case Check::NonEmpty: return !value.empty();
    case Check::Cloning: return IntFits(value, 0, 5);
    case Check::Any: break;
  }
  switch (KindOfGroupCode(code)) {
    case ValueKind::Double: return DoubleFits(value);
    case ValueKind::Int16: return IntFits(value, -32768, 32767);
    case ValueKind::Int32: return IntFits(value, -2147483648LL, 2147483647LL);
    case ValueKind::Int64: return IntFits(value, INT64_MIN, INT64_MAX);
    case ValueKind::Bool: return value == "0" || value == "1";
    case ValueKind::Chunk: return value.size() % 2 == 0 && IsHexText(value);
    default: return true;
  }
}

// ---------------------------------------------------------------------------------------------------------------- OBJECTS schemas
enum class SlotKind { Marker, Tuple, Free };
enum class CountMode { None, Items, Bytes };

struct Slot {
  SlotKind kind = SlotKind::Marker;
  std::string marker;
  std::vector<int> codes;
  std::vector<Check> checks;
  int min_rep = 1;
  int max_rep = 1;
  bool unbounded = false;  // the tuple repeats without limit (max_rep is not used)
  int lo = 0;
  int hi = 0;
};

struct Schema {
  std::vector<std::string> types;
  std::vector<Slot> slots;
  int count_field = 0;  // index (markers left out) of the field whose value must match what is counted
  int counted_code = 0;
  CountMode count_mode = CountMode::None;  // Items: the number of groups of counted_code; Bytes: their total bytes, a hex chunk being two characters per byte
};

Slot Marker(const char* text) {
  Slot s;
  s.marker = text;
  return s;
}
Slot One(int code, Check check) {
  Slot s;
  s.kind = SlotKind::Tuple;
  s.codes = {code};
  s.checks = {check};
  return s;
}
Slot Many(int code, Check check) {
  Slot s = One(code, check);
  s.min_rep = 0;
  s.unbounded = true;
  return s;
}
Slot Tuple(std::vector<int> codes, std::vector<Check> checks) {
  Slot s;
  s.kind = SlotKind::Tuple;
  s.codes = std::move(codes);
  s.checks = std::move(checks);
  s.min_rep = 0;
  s.unbounded = true;
  return s;
}
Slot Free(int lo, int hi) {
  Slot s;
  s.kind = SlotKind::Free;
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
      s.slots = {Marker("AcDbIndex"), One(40, Check::Any), Marker("AcDbLayerIndex"), Tuple({8, 360, 90}, {Check::NonEmpty, Check::Handle, Check::Any})};
      v.push_back(s);
    }
    {
      Schema s;
      s.types = {"LIGHTLIST"};
      s.slots = {Marker("AcDbLightList"), One(90, Check::Any), One(90, Check::Any), Tuple({5, 1}, {Check::Handle, Check::NonEmpty})};
      s.count_field = 1;
      s.counted_code = 5;
      s.count_mode = CountMode::Items;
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
      s.count_mode = CountMode::Items;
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
      s.counted_code = 310;
      s.count_mode = CountMode::Bytes;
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
  const Schema* found = nullptr;
  for (const Schema& s : Schemas()) {
    for (const std::string& t : s.types) {
      if (t == type) found = &s;
    }
  }
  return found;
}

// The group at index `at` of `groups`, or null past the end.
const Group* Peek(const std::vector<Group>& groups, size_t at) { return at < groups.size() ? &groups[at] : nullptr; }

// Reads `in` slot by slot (with or without the markers) and writes the checked groups to `out` (with or without the markers).
bool Walk(const Schema& schema, const std::vector<Group>& in, bool in_marked, std::vector<Group>& out, bool out_marked) {
  size_t at = 0;
  for (const Slot& slot : schema.slots) {
    if (slot.kind == SlotKind::Marker) {
      if (in_marked) {
        const Group* g = Peek(in, at);
        if (!g || g->code != 100 || g->value != slot.marker) return false;
        ++at;
      }
      if (out_marked) out.push_back({100, slot.marker});
    } else if (slot.kind == SlotKind::Tuple) {
      int reps = 0;
      while (slot.unbounded || reps < slot.max_rep) {
        const Group* first = Peek(in, at);
        if (!first || first->code != slot.codes[0]) break;
        for (size_t i = 0; i < slot.codes.size(); ++i) {
          const Group* g = Peek(in, at + i);
          if (!g || g->code != slot.codes[i] || !CheckValue(g->code, g->value, slot.checks[i])) return false;
          out.push_back(*g);
        }
        at += slot.codes.size();
        ++reps;
      }
      if (reps < slot.min_rep) return false;
    } else {
      for (const Group* g = Peek(in, at); g && g->code >= slot.lo && g->code <= slot.hi; g = Peek(in, at)) {
        if (g->code == 5 || g->code == 100 || g->code == 102 || g->code == 105) break;
        // codes 320 to 369 hold handles; the slot ends at 369
        if (!CheckValue(g->code, g->value, g->code >= 320 ? Check::Handle : Check::Any)) return false;
        out.push_back(*g);
        ++at;
      }
    }
  }
  return at == in.size();
}

bool CheckCounts(const Schema& schema, const std::vector<Group>& fields) {
  if (schema.count_mode == CountMode::None) return true;
  long long declared;
  if (!ParseIntText(fields.at(static_cast<size_t>(schema.count_field)).value, 0, 2147483647LL, declared)) return false;
  long long counted = 0;
  for (const Group& g : fields) {
    if (g.code != schema.counted_code) continue;
    long long amount = 1;
    if (schema.count_mode == CountMode::Bytes) amount = static_cast<long long>(g.value.size() / 2);
    counted += amount;
  }
  return counted == declared;
}

}  // namespace

bool IsKnownObjectType(const std::string& type) { return FindSchema(type) != nullptr; }

bool BuildObjectRecord(const ObjectData& object, Record& out) {
  const Schema* schema = FindSchema(object.type);
  if (!schema || !IsHandle(object.handle) || !IsHandle(object.owner)) return false;
  for (const std::string& r : object.reactors) {
    if (!IsHandle(r)) return false;
  }
  std::vector<Group> body;
  if (!Walk(*schema, object.fields, false, body, true)) return false;
  if (!CheckCounts(*schema, object.fields)) return false;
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

bool ParseObjectRecord(const Record& record, ObjectData& out) {
  const Group* head = Peek(record, 0);
  const Schema* schema = head && head->code == 0 ? FindSchema(head->value) : nullptr;
  if (!schema) return false;
  ObjectData obj;
  obj.type = head->value;
  const Group* handle = Peek(record, 1);
  if (!handle || handle->code != 5 || !IsHandle(handle->value)) return false;
  obj.handle = handle->value;
  size_t at = 2;
  const Group* open = Peek(record, at);
  if (open && open->code == 102 && open->value == "{ACAD_REACTORS") {
    ++at;
    for (const Group* r = Peek(record, at); r && r->code == 330; r = Peek(record, ++at)) {
      if (!IsHandle(r->value)) return false;
      obj.reactors.push_back(r->value);
    }
    const Group* close = Peek(record, at);
    if (!close || close->code != 102 || close->value != "}") return false;
    ++at;
  }
  const Group* owner = Peek(record, at);
  if (!owner || owner->code != 330 || !IsHandle(owner->value)) return false;
  obj.owner = owner->value;
  ++at;
  const std::vector<Group> body(record.begin() + static_cast<std::ptrdiff_t>(at), record.end());
  if (!Walk(*schema, body, true, obj.fields, false)) return false;
  if (!CheckCounts(*schema, obj.fields)) return false;
  out = obj;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------- CLASSES
bool BuildClassRecord(const ClassRecord& c, Record& out) {
  if (c.record_name.empty() || c.cpp_name.empty()) return false;
  if (c.proxy_flags < 0 || c.proxy_flags > 2147483647LL) return false;
  if (c.instance_count < 0 || c.instance_count > 2147483647LL) return false;
  if ((c.was_proxy != 0 && c.was_proxy != 1) || (c.is_entity != 0 && c.is_entity != 1)) return false;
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

bool ParseClassRecord(const Record& record, ClassRecord& out) {
  static const std::array<int, 8> kCodes = {0, 1, 2, 3, 90, 91, 280, 281};
  if (record.size() != kCodes.size()) return false;
  for (size_t i = 0; i < record.size(); ++i) {
    if (record.at(i).code != kCodes.at(i)) return false;
  }
  if (record[0].value != "CLASS") return false;
  ClassRecord c;
  c.record_name = record[1].value;
  c.cpp_name = record[2].value;
  c.application = record[3].value;
  long long flag;
  if (!ParseIntText(record[4].value, 0, 2147483647LL, c.proxy_flags)) return false;
  if (!ParseIntText(record[5].value, 0, 2147483647LL, c.instance_count)) return false;
  if (!ParseIntText(record[6].value, 0, 1, flag)) return false;
  c.was_proxy = static_cast<int>(flag);
  if (!ParseIntText(record[7].value, 0, 1, flag)) return false;
  c.is_entity = static_cast<int>(flag);
  if (c.record_name.empty() || c.cpp_name.empty()) return false;
  out = c;
  return true;
}

bool BuildClassesSection(const std::vector<ClassRecord>& classes, const std::string& version, Section& out) {
  if (!SectionExistsIn("CLASSES", version)) return false;
  Section s;
  s.name = "CLASSES";
  std::set<std::string> seen;
  for (const ClassRecord& c : classes) {
    Record r;
    if (!BuildClassRecord(c, r)) return false;
    if (!seen.insert(c.record_name).second) return false;
    s.groups.insert(s.groups.end(), r.begin(), r.end());
  }
  out = s;
  return true;
}

bool ParseClassesSection(const Section& section, std::vector<ClassRecord>& out) {
  if (section.name != "CLASSES") return false;
  if (!section.groups.empty() && section.groups[0].code != 0) return false;
  std::vector<ClassRecord> list;
  std::set<std::string> seen;
  for (const Record& r : SplitRecords(section.groups)) {
    ClassRecord c;
    if (!ParseClassRecord(r, c)) return false;
    if (!seen.insert(c.record_name).second) return false;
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
  const KnownVar* found = nullptr;
  for (const KnownVar& k : KnownVars()) {
    if (name == k.name) found = &k;
  }
  return found;
}

// Braces around 8-4-4-4-12 hexadecimal digits: 38 characters, dashes at 9, 14, 19 and 24.
bool IsGuidText(const std::string& s) {
  if (s.size() != 38 || s.front() != '{' || s.back() != '}') return false;
  for (size_t i = 1; i + 1 < s.size(); ++i) {
    const bool dash = (i == 9 || i == 14 || i == 19 || i == 24);
    if (dash ? s[i] != '-' : !IsHexDigit(s[i])) return false;
  }
  return true;
}

bool CheckVar(const HeaderVar& v) {
  if (v.name.size() < 2 || v.name[0] != '$') return false;
  if (v.values.empty()) return false;
  const KnownVar* known = FindKnown(v.name);
  if (!known) {
    for (const Group& g : v.values) {
      if (g.code < 1 || g.code > 1071 || g.code == 9 || !CheckValue(g.code, g.value, Check::Any)) return false;
    }
    return true;
  }
  if (v.values.size() != known->codes.size()) return false;
  for (size_t i = 0; i < known->codes.size(); ++i) {
    const Group& g = v.values[i];
    if (g.code != known->codes[i]) return false;
    if (!CheckValue(g.code, g.value, known->check == VarCheck::Handle ? Check::Handle : Check::Any)) return false;
    if (known->check == VarCheck::Version && !IsKnownVersion(g.value)) return false;
    if (known->check == VarCheck::Guid && !IsGuidText(g.value)) return false;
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

bool BuildHeaderSection(const std::vector<HeaderVar>& vars, Section& out) {
  Section s;
  s.name = "HEADER";
  std::set<std::string> seen;
  for (const HeaderVar& v : vars) {
    if (!CheckVar(v)) return false;
    if (!seen.insert(v.name).second) return false;
    s.groups.push_back({9, v.name});
    s.groups.insert(s.groups.end(), v.values.begin(), v.values.end());
  }
  out = s;
  return true;
}

bool ParseHeaderSection(const Section& section, std::vector<HeaderVar>& out) {
  if (section.name != "HEADER") return false;
  std::vector<HeaderVar> list;
  std::set<std::string> seen;
  for (const Group& g : section.groups) {
    if (g.code == 9) {
      HeaderVar v;
      v.name = g.value;
      list.push_back(v);
    } else {
      if (list.empty()) return false;
      list.back().values.push_back(g);
    }
  }
  for (const HeaderVar& v : list) {
    if (!CheckVar(v)) return false;
    if (!seen.insert(v.name).second) return false;
  }
  out = list;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------- Julian dates
namespace {

// Days from 1970-01-01 of a proleptic Gregorian date in the years 1 to 9999 (no negative years, so every quotient is of a non-negative number), after the
// public civil-calendar day count with years starting in March.
long long DaysFromCivil(long long y, int m, int d) {
  if (m <= 2) --y;
  const long long era = y / 400;
  const long long yoe = y - era * 400;
  const long long doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  const long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

// The calendar date of a day count in the years 1 to 9999: the year is the largest one whose first day is not after the day (a search over the day count of
// each year's first day), the month the largest one counted back from December, the day the rest.
void CivilFromDays(long long z, long long& y, int& m, int& d) {
  long long lo = 1;
  long long hi = 9999;
  while (lo < hi) {
    const long long mid = (lo + hi + 1) / 2;
    if (DaysFromCivil(mid, 1, 1) <= z) {
      lo = mid;
    } else {
      hi = mid - 1;
    }
  }
  y = lo;
  m = 12;
  while (DaysFromCivil(y, m, 1) > z) --m;
  d = static_cast<int>(z - DaysFromCivil(y, m, 1)) + 1;
}

constexpr double kUnixEpochJulian = 2440587.5;

}  // namespace

bool JulianDateOf(int year, int month, int day, int hour, int minute, double second, double& jd) {
  if (year < 1 || year > 9999 || month < 1 || month > 12 || day < 1) return false;
  const long long first = DaysFromCivil(year, month, 1);
  const long long next = DaysFromCivil(year, month + 1, 1);  // month 13 counts as the January that follows, the year starting in March
  if (day > next - first) return false;  // the month does not have that day
  if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || !(second >= 0.0 && second < 60.0)) return false;
  const double seconds_of_day = hour * 3600.0 + minute * 60.0 + second;
  jd = static_cast<double>(first + day - 1) + kUnixEpochJulian + seconds_of_day / 86400.0;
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
  long long y;
  CivilFromDays(static_cast<long long>(days), y, month, day);
  year = static_cast<int>(y);
  hour = static_cast<int>(whole_seconds / 3600);
  const long long rest = whole_seconds - hour * 3600LL;
  minute = static_cast<int>(rest / 60);
  second = static_cast<int>(rest - minute * 60LL);
  return true;
}

double DaysOfSeconds(double seconds) { return seconds / 86400.0; }

}  // namespace dino8::kernel::dxf
