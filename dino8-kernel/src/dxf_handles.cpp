#include "dino8/kernel/dxf_handles.h"

#include <cctype>
#include <set>

namespace dino8::kernel::dxf {
namespace {

bool Fail(std::string* error, const std::string& message) {
  if (error) *error = message;
  return false;
}

int HandleCodeOf(const std::string& type) { return type == "DIMSTYLE" ? 105 : 5; }

// Index of the value group of "9 $HANDSEED" in HEADER, or npos.
size_t FindSeedIndex(const Section& header) {
  for (size_t i = 0; i + 1 < header.groups.size(); ++i) {
    if (header.groups[i].code == 9 && header.groups[i].value == "$HANDSEED" && header.groups[i + 1].code == 5) return i + 1;
  }
  return std::string::npos;
}

}  // namespace

bool ParseHandle(const std::string& text, unsigned long long& value) {
  if (text.empty() || text.size() > 16) return false;
  unsigned long long v = 0;
  for (char c : text) {
    int d;
    if (c >= '0' && c <= '9') d = c - '0';
    else if (c >= 'a' && c <= 'f') d = 10 + (c - 'a');
    else if (c >= 'A' && c <= 'F') d = 10 + (c - 'A');
    else return false;
    v = v * 16 + static_cast<unsigned long long>(d);
  }
  if (v == 0) return false;
  value = v;
  return true;
}

std::string FormatHandle(unsigned long long value) {
  if (value == 0) return "0";
  std::string s;
  while (value) {
    s.insert(s.begin(), "0123456789ABCDEF"[value & 15]);
    value >>= 4;
  }
  return s;
}

HandleScan ScanHandles(const File& file) {
  HandleScan scan;
  std::set<unsigned long long> seen;
  for (const char* name : {"TABLES", "BLOCKS", "ENTITIES", "OBJECTS"}) {
    const Section* s = file.Find(name);
    if (!s) continue;
    for (const Record& r : SplitRecords(s->groups)) {
      const int code = HandleCodeOf(r[0].value);
      for (const Group& g : r) {
        if (g.code != code) continue;
        HandleScan::Entry entry;
        if (!ParseHandle(g.value, entry.value)) {
          scan.invalid.push_back(g.value);
          continue;
        }
        entry.section = name;
        entry.record_type = r[0].value;
        entry.text = g.value;
        scan.handles.push_back(entry);
        if (!seen.insert(entry.value).second) scan.duplicates.push_back(g.value);
        if (entry.value > scan.max_handle) scan.max_handle = entry.value;
      }
    }
  }
  if (const Section* h = file.Find("HEADER")) {
    const size_t at = FindSeedIndex(*h);
    if (at != std::string::npos) {
      scan.has_seed = true;
      scan.seed_valid = ParseHandle(h->groups[at].value, scan.seed);
    }
  }
  return scan;
}

bool CheckHandles(const File& file, std::string* error) {
  const HandleScan scan = ScanHandles(file);
  if (!scan.invalid.empty()) return Fail(error, "not a handle: '" + scan.invalid[0] + "'");
  if (!scan.duplicates.empty()) return Fail(error, "handle used twice: " + scan.duplicates[0]);
  if (scan.handles.empty()) return true;
  if (!scan.has_seed) return Fail(error, "$HANDSEED is missing");
  if (!scan.seed_valid) return Fail(error, "$HANDSEED is not a handle value");
  if (scan.seed <= scan.max_handle) return Fail(error, "$HANDSEED " + FormatHandle(scan.seed) + " is not greater than the handle " + FormatHandle(scan.max_handle));
  return true;
}

bool AssignMissingHandles(File& file, int* assigned, std::string* error) {
  if (assigned) *assigned = 0;
  if (file.version < "AC1012") return Fail(error, "release " + file.version + " has no handles");
  const HandleScan scan = ScanHandles(file);
  if (!scan.invalid.empty()) return Fail(error, "not a handle: '" + scan.invalid[0] + "'");
  if (!scan.duplicates.empty()) return Fail(error, "handle used twice: " + scan.duplicates[0]);
  unsigned long long next = scan.max_handle + 1;
  if (scan.seed_valid && scan.seed > next) next = scan.seed;
  if (scan.max_handle >= 0xFFFFFFFFFFFFFFFFULL || next == 0) return Fail(error, "no handle values are left");
  File work = file;
  int count = 0;
  for (Section& sec : work.sections) {
    if (sec.name != "BLOCKS" && sec.name != "ENTITIES") continue;
    Section* s = &sec;
    std::vector<Record> records = SplitRecords(s->groups);
    for (Record& r : records) {
      bool has = false;
      for (const Group& g : r) has = has || g.code == 5;
      if (has) continue;
      if (next == 0xFFFFFFFFFFFFFFFFULL) return Fail(error, "no handle values are left");
      r.insert(r.begin() + 1, Group{5, FormatHandle(next)});
      ++next;
      ++count;
    }
    s->groups = JoinRecords(records);
  }
  Section* header = work.Find("HEADER");
  if (!header) {
    Section h;
    h.name = "HEADER";
    work.sections.insert(work.sections.begin(), h);
    header = &work.sections.front();
  }
  const size_t at = FindSeedIndex(*header);
  if (at != std::string::npos) {
    header->groups[at].value = FormatHandle(next);
  } else {
    header->groups.push_back(Group{9, "$HANDSEED"});
    header->groups.push_back(Group{5, FormatHandle(next)});
  }
  file = work;
  if (assigned) *assigned = count;
  return true;
}

}  // namespace dino8::kernel::dxf
