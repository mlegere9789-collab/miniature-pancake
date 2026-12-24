// Shared checks of the census5 family: one function per clause group, each looping over the cases of one Register row.
// Expected values are in data/fam_censusfive_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstdio>
#include <limits>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/bim8_dimtext.h"
#include "dino8/kernel/bimdoc_calc.h"
#include "data/fam_censusfive_data.h"
#include "fam_censusfive_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusfive {

namespace bd = dino8::kernel::bimdoc;
namespace b8 = dino8::kernel::bim8;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) {
  d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str());
}

// ---------------------------------------------------------------------------------------------------------------------------------
// filter rules
// ---------------------------------------------------------------------------------------------------------------------------------
inline bd::Op OpOf(const std::string& n) {
  if (n == "Eq") return bd::Op::Eq;
  if (n == "Ne") return bd::Op::Ne;
  if (n == "Gt") return bd::Op::Gt;
  if (n == "Ge") return bd::Op::Ge;
  if (n == "Lt") return bd::Op::Lt;
  if (n == "Le") return bd::Op::Le;
  if (n == "Contains") return bd::Op::Contains;
  if (n == "NotContains") return bd::Op::NotContains;
  if (n == "BeginsWith") return bd::Op::BeginsWith;
  if (n == "NotBeginsWith") return bd::Op::NotBeginsWith;
  if (n == "EndsWith") return bd::Op::EndsWith;
  if (n == "NotEndsWith") return bd::Op::NotEndsWith;
  if (n == "HasValue") return bd::Op::HasValue;
  if (n == "HasNoValue") return bd::Op::HasNoValue;
  d8test::Check(false, ("unknown operator name in the table: " + n).c_str());
  return bd::Op::Eq;
}

inline bd::Value ValueOf(const FilterValue& v) {
  if (v.kind == 1) return bd::Value::Of(v.number);
  if (v.kind == 2) return bd::Value::Of(std::string(v.text));
  return bd::Value();
}

// Runs every case of the clause group `group`; the element always has a parameter "Other" so that "absent" means the named parameter only.
inline void CheckFilterGroup(const char* row, const std::vector<FilterCase>& cases, const char* group) {
  int n = 0;
  for (const FilterCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    bd::Record rec;
    rec["Other"] = bd::Value::Of("present");
    if (c.field.kind != 0) rec["P"] = ValueOf(c.field);
    bd::Condition cond;
    cond.field = "P";
    cond.op = OpOf(c.op);
    cond.value = ValueOf(c.operand);
    const bool got = bd::Test(cond, rec);
    Ck(got == c.expect, row, c.label, std::string(c.op) + " gave " + (got ? "true" : "false") + ", expected " + (c.expect ? "true" : "false"));
  }
  Ck(n > 0, row, group, std::string("the clause group has cases"));
}

// ---------------------------------------------------------------------------------------------------------------------------------
// phases
// ---------------------------------------------------------------------------------------------------------------------------------
inline std::vector<std::string> PhaseOrder() {
  std::vector<std::string> o;
  for (const char* p : k_phase_order) o.push_back(p);
  return o;
}

inline const char* StatusName(bd::PhaseStatus s) {
  switch (s) {
    case bd::PhaseStatus::New: return "New";
    case bd::PhaseStatus::Existing: return "Existing";
    case bd::PhaseStatus::Demolished: return "Demolished";
    case bd::PhaseStatus::Temporary: return "Temporary";
  }
  return "?";
}

inline std::string StatusOf(const PhaseStatusCase& c) {
  bd::PhaseStatus st = bd::PhaseStatus::New;
  if (!bd::StatusInPhase(PhaseOrder(), c.created, c.demolished, c.view, st)) return "-";
  return StatusName(st);
}

inline bool PhaseKnown(const std::vector<std::string>& order, const std::string& p) {
  for (const std::string& o : order)
    if (o == p) return true;
  return false;
}

// select 0: the cases that have a status; 1: known names but no status; 2: some name is not in the order
inline void CheckPhaseStatusSelect(const char* row, const std::vector<PhaseStatusCase>& table, int select) {
  const std::vector<std::string> order = PhaseOrder();
  int n = 0;
  std::set<std::string> seen;
  for (const PhaseStatusCase& c : table) {
    const std::string expected = c.status;
    const bool known = PhaseKnown(order, c.created) && PhaseKnown(order, c.view) && (std::string(c.demolished).empty() || PhaseKnown(order, c.demolished));
    if (select == 0 && expected == "-") continue;
    if (select == 1 && !(expected == "-" && known)) continue;
    if (select == 2 && known) continue;
    ++n;
    seen.insert(expected);
    const std::string label = std::string(c.created) + " / " + c.demolished + " seen in " + c.view;
    const std::string got = StatusOf(c);
    Ck(got == expected, row, label.c_str(), "status " + got + ", expected " + expected);
  }
  Ck(n > 0, row, "phase status table", std::string("the selected group has cases"));
  if (select == 0) Ck(seen.size() == 4, row, "phase status table", std::string("all four statuses occur"));
}
inline void CheckPhaseStatusKinds(const char* row, const std::vector<PhaseStatusCase>& table) { CheckPhaseStatusSelect(row, table, 0); }
inline void CheckPhaseStatusAbsent(const char* row, const std::vector<PhaseStatusCase>& table) { CheckPhaseStatusSelect(row, table, 1); }
inline void CheckPhaseStatusUnknown(const char* row, const std::vector<PhaseStatusCase>& table) { CheckPhaseStatusSelect(row, table, 2); }

inline std::vector<bd::Record> PhaseRecords() {
  std::vector<bd::Record> recs;
  for (const PhaseElementCase& e : k_phase_elements) {
    bd::Record r;
    r["Id"] = bd::Value::Of(std::string(e.id));
    r["PhaseCreated"] = bd::Value::Of(std::string(e.created));
    if (std::string(e.demolished).size() > 0) r["PhaseDemolished"] = bd::Value::Of(std::string(e.demolished));
    recs.push_back(r);
  }
  return recs;
}

inline std::vector<bd::Record> RunPreset(const PhaseKeepCase& c, const std::string& preset) {
  return bd::FilterByPhase(PhaseRecords(), PhaseOrder(), c.view, bd::PhasePreset(preset));
}

inline void CheckPhaseKeepIds(const char* row, const std::vector<PhaseKeepCase>& cases) {
  for (const PhaseKeepCase& c : cases) {
    const std::vector<bd::Record> out = RunPreset(c, c.preset);
    std::string got, want;
    for (const bd::Record& r : out) got += bd::Get(r, "Id").s + ",";
    for (const char* id : c.ids) want += std::string(id) + ",";
    Ck(got == want, row, c.view, "kept [" + got + "], expected [" + want + "]");
  }
}

inline void CheckPhaseKeepStatusField(const char* row, const std::vector<PhaseKeepCase>& cases) {
  int n = 0;
  for (const PhaseKeepCase& c : cases) {
    const std::vector<bd::Record> out = RunPreset(c, c.preset);
    for (size_t i = 0; i < out.size() && i < c.statuses.size(); ++i) {
      ++n;
      const std::string got = bd::Get(out[i], "PhaseStatus").s;
      Ck(got == c.statuses[i], row, c.view, "PhaseStatus of " + bd::Get(out[i], "Id").s + " is " + got + ", expected " + c.statuses[i]);
    }
  }
  Ck(n > 0, row, "phase filter", std::string("some element is kept in some phase"));
}

// Every element that the filter keeps has, in the status table, a status of the preset; every element left out has none or a status outside it.
inline void CheckPhaseDropsOthers(const char* row, const std::vector<PhaseKeepCase>& cases, const char* preset) {
  int dropped = 0;
  for (const PhaseKeepCase& c : cases) {
    const std::vector<bd::Record> out = RunPreset(c, preset);
    std::set<std::string> kept;
    for (const bd::Record& r : out) kept.insert(bd::Get(r, "Id").s);
    std::set<std::string> allowed;
    for (const char* a : c.allowed) allowed.insert(a);
    for (const PhaseElementCase& e : k_phase_elements) {
      // the expected status comes from the oracle's status table (k_phase_status), not from StatusInPhase
      std::string st = "?";
      for (const PhaseStatusCase& q : k_phase_status)
        if (std::string(q.created) == e.created && std::string(q.demolished) == e.demolished && std::string(q.view) == c.view) st = q.status;
      Ck(st != "?", row, c.view, std::string("element ") + e.id + " has an entry in the status table");
      const bool should = st != "-" && allowed.count(st) > 0;
      if (!should) ++dropped;
      Ck(kept.count(e.id) == (should ? 1u : 0u), row, c.view, std::string("element ") + e.id + (should ? " is kept" : " is dropped") + " (status " + st + ")");
    }
  }
  Ck(dropped > 0, row, "phase filter", std::string("some element is dropped in some phase"));
}

// ---------------------------------------------------------------------------------------------------------------------------------
// dimension text
// ---------------------------------------------------------------------------------------------------------------------------------
inline b8::DimTextStyle StyleOf(const DimStyleFields& f) {
  b8::DimTextStyle s;
  s.dimlunit = f.dimlunit;
  s.dimdec = f.dimdec;
  s.dimrnd = f.dimrnd;
  s.dimlfac = f.dimlfac;
  s.dimzin = f.dimzin;
  s.dimfrac = f.dimfrac;
  s.prefix = f.prefix;
  s.suffix = f.suffix;
  s.dimaunit = f.dimaunit;
  s.dimadec = f.dimadec;
  s.dimalt = f.dimalt;
  s.dimaltu = f.dimaltu;
  s.dimaltd = f.dimaltd;
  s.dimaltf = f.dimaltf;
  s.dimaltrnd = f.dimaltrnd;
  s.dimaltz = f.dimaltz;
  s.altprefix = f.altprefix;
  s.altsuffix = f.altsuffix;
  s.alt_below = f.alt_below;
  return s;
}

// Linear text, alternate text and the whole dimension text of every case of the clause group `group`.
inline void CheckDimGroup(const char* row, const std::vector<DimCase>& cases, const char* group) {
  int n = 0;
  for (const DimCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    const b8::DimTextStyle st = StyleOf(c.style);
    Ck(b8::StyleValid(st), row, c.label, std::string("the case style is valid"));
    const std::string p = b8::LinearText(st, c.measured), a = b8::AlternateText(st, c.measured), f = b8::DimensionText(st, c.measured);
    Ck(p == c.primary, row, c.label, "primary text [" + p + "], expected [" + c.primary + "]");
    Ck(a == c.alternate, row, c.label, "alternate text [" + a + "], expected [" + c.alternate + "]");
    Ck(f == c.full, row, c.label, "dimension text [" + f + "], expected [" + c.full + "]");
  }
  Ck(n > 0, row, group, std::string("the clause group has cases"));
}

inline bool SameStyle(const b8::DimTextStyle& a, const b8::DimTextStyle& b) {
  return a.dimlunit == b.dimlunit && a.dimdec == b.dimdec && a.dimrnd == b.dimrnd && a.dimlfac == b.dimlfac && a.dimzin == b.dimzin && a.dimfrac == b.dimfrac &&
         a.prefix == b.prefix && a.suffix == b.suffix && a.dimaunit == b.dimaunit && a.dimadec == b.dimadec && a.dimalt == b.dimalt && a.dimaltu == b.dimaltu &&
         a.dimaltd == b.dimaltd && a.dimaltf == b.dimaltf && a.dimaltrnd == b.dimaltrnd && a.dimaltz == b.dimaltz && a.altprefix == b.altprefix &&
         a.altsuffix == b.altsuffix && a.alt_below == b.alt_below;
}

inline void SetField(b8::DimTextStyle& s, const std::string& field, double v) {
  const int i = static_cast<int>(v);
  if (field == "dimlunit") s.dimlunit = i;
  else if (field == "dimdec") s.dimdec = i;
  else if (field == "dimrnd") s.dimrnd = v;
  else if (field == "dimlfac") s.dimlfac = v;
  else if (field == "dimzin") s.dimzin = i;
  else if (field == "dimfrac") s.dimfrac = i;
  else if (field == "dimaunit") s.dimaunit = i;
  else if (field == "dimadec") s.dimadec = i;
  else if (field == "dimaltu") s.dimaltu = i;
  else if (field == "dimaltd") s.dimaltd = i;
  else if (field == "dimaltf") s.dimaltf = v;
  else if (field == "dimaltrnd") s.dimaltrnd = v;
  else if (field == "dimaltz") s.dimaltz = i;
  else d8test::Check(false, ("unknown style field in the table: " + field).c_str());
}

// A valid style with one numeric field set to the case value: StyleValid says valid or not, and SetDimStyle takes the style or leaves the target as it was.
inline void CheckValidGroup(const char* row, const std::vector<ValidCase>& cases, const char* group) {
  int n = 0;
  for (const ValidCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    b8::DimTextStyle proposed;
    SetField(proposed, c.field, c.value);
    b8::DimTextStyle target;
    target.dimdec = 5;
    target.prefix = "old";
    const b8::DimTextStyle before = target;
    const bool valid = b8::StyleValid(proposed);
    const bool taken = b8::SetDimStyle(target, proposed);
    Ck(valid == c.valid, row, c.label, std::string("StyleValid gave ") + (valid ? "true" : "false") + ", expected " + (c.valid ? "true" : "false"));
    Ck(taken == c.valid, row, c.label, std::string("SetDimStyle gave ") + (taken ? "true" : "false") + ", expected " + (c.valid ? "true" : "false"));
    Ck(SameStyle(target, c.valid ? proposed : before), row, c.label, c.valid ? std::string("the target took the proposed style") : std::string("the refused style left the target unchanged"));
  }
  Ck(n > 0, row, group, std::string("the clause group has cases"));
}

}  // namespace fam_censusfive
