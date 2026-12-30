// Shared checks of the dxfspec family: one runner per area (unpacking a table case into a call of the code under test and flattening the result into
// texts) and one comparison with the model's result. Expected values are in data/fam_dxfspec_data.h (Python models); nothing here computes an
// expectation from the code under test.
#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/dxf_objects.h"
#include "dino8/kernel/dxf_xref.h"
#include "fam_dxfspec_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_dxfspec {

namespace dx = dino8::kernel::dxf;
using Texts = std::vector<std::string>;
using Runner = Texts (*)(const Case&);

inline void Refuse(const char* what) { throw std::invalid_argument(what); }
inline void Need(bool ok, const char* what) {
  if (!ok) Refuse(what);
}

inline Texts Split(const std::string& s, char sep) {
  Texts out;
  if (s.empty()) return out;
  std::string cur;
  for (char c : s) {
    if (c == sep) {
      out.push_back(cur);
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  out.push_back(cur);
  return out;
}

inline std::string Join(const Texts& v, char sep) {
  std::string out;
  for (std::size_t i = 0; i < v.size(); ++i) {
    if (i) out.push_back(sep);
    out += v[i];
  }
  return out;
}

inline dx::Group ToGroup(const std::string& line) {
  const std::size_t eq = line.find('=');
  if (eq == std::string::npos) Refuse("group line without =");
  dx::Group g;
  g.code = std::atoi(line.substr(0, eq).c_str());
  g.value = line.substr(eq + 1);
  return g;
}
inline std::string FromGroup(const dx::Group& g) { return std::to_string(g.code) + "=" + g.value; }
inline std::vector<dx::Group> Groups(const Texts& in, std::size_t from) {
  std::vector<dx::Group> out;
  for (std::size_t i = from; i < in.size(); ++i) out.push_back(ToGroup(in[i]));
  return out;
}
inline Texts Lines(const std::vector<dx::Group>& gs) {
  Texts out;
  for (const dx::Group& g : gs) out.push_back(FromGroup(g));
  return out;
}
inline std::string Num(double x) {
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.17g", x);
  return buf;
}
inline double ToDouble(const std::string& s) { return std::strtod(s.c_str(), nullptr); }

// ---------------------------------------------------------------------------------------------------------------------------------- OBJECTS
inline Texts RunObjects(const Case& c) {
  const Texts& in = c.in;
  if (in.at(0) == "build") {
    dx::ObjectData o;
    o.type = in.at(1);
    o.handle = in.at(2);
    o.owner = in.at(3);
    o.reactors = Split(in.at(4), ',');
    o.fields = Groups(in, 5);
    dx::Record rec;
    Need(dx::BuildObjectRecord(o, rec), "object refused");
    return Lines(rec);
  }
  dx::Record rec = Groups(in, 1);
  dx::ObjectData o;
  Need(dx::ParseObjectRecord(rec, o), "record refused");
  Texts out = {o.type, o.handle, o.owner, Join(o.reactors, ',')};
  for (const dx::Group& g : o.fields) out.push_back(FromGroup(g));
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------------- CLASSES
inline dx::ClassRecord ToClass(const Texts& f, std::size_t at) {
  dx::ClassRecord k;
  k.record_name = f.at(at);
  k.cpp_name = f.at(at + 1);
  k.application = f.at(at + 2);
  k.proxy_flags = std::atoll(f.at(at + 3).c_str());
  k.instance_count = std::atoll(f.at(at + 4).c_str());
  k.was_proxy = std::atoi(f.at(at + 5).c_str());
  k.is_entity = std::atoi(f.at(at + 6).c_str());
  return k;
}
inline Texts FromClass(const dx::ClassRecord& k) {
  return {k.record_name, k.cpp_name, k.application, std::to_string(k.proxy_flags), std::to_string(k.instance_count), std::to_string(k.was_proxy), std::to_string(k.is_entity)};
}

inline Texts RunClasses(const Case& c) {
  const Texts& in = c.in;
  const std::string& op = in.at(0);
  if (op == "build") {
    dx::Record rec;
    Need(dx::BuildClassRecord(ToClass(in, 1), rec), "class refused");
    return Lines(rec);
  }
  if (op == "parse") {
    dx::ClassRecord k;
    Need(dx::ParseClassRecord(Groups(in, 1), k), "class record refused");
    return FromClass(k);
  }
  if (op == "section_build") {
    std::vector<dx::ClassRecord> list;
    for (std::size_t i = 2; i < in.size(); ++i) list.push_back(ToClass(Split(in[i], '\t'), 0));
    dx::Section s;
    Need(dx::BuildClassesSection(list, in.at(1), s), "section refused");
    Texts out = {"name=" + s.name};
    for (const dx::Group& g : s.groups) out.push_back(FromGroup(g));
    return out;
  }
  dx::Section s;
  s.name = "CLASSES";
  if (op == "section_parse_as") {
    s.name = in.at(1);
    s.groups = Groups(in, 2);
  } else {
    s.groups = Groups(in, 1);
  }
  std::vector<dx::ClassRecord> list;
  Need(dx::ParseClassesSection(s, list), "section refused");
  Texts out;
  for (const dx::ClassRecord& k : list) out.push_back(Join(FromClass(k), '\t'));
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------------- HEADER, dates
inline Texts RunHeader(const Case& c) {
  const Texts& in = c.in;
  const std::string& op = in.at(0);
  if (op == "julian") {
    double jd = 0;
    Need(dx::JulianDateOf(std::atoi(in.at(1).c_str()), std::atoi(in.at(2).c_str()), std::atoi(in.at(3).c_str()), std::atoi(in.at(4).c_str()),
                          std::atoi(in.at(5).c_str()), ToDouble(in.at(6)), jd), "calendar time refused");
    return {Num(jd)};
  }
  if (op == "calendar") {
    int y, mo, d, h, mi, s;
    Need(dx::CalendarOfJulianDate(ToDouble(in.at(1)), y, mo, d, h, mi, s), "Julian date refused");
    return {std::to_string(y), std::to_string(mo), std::to_string(d), std::to_string(h), std::to_string(mi), std::to_string(s)};
  }
  if (op == "kind") {
    static const char* const kNames[] = {"undefined", "string", "double", "int16", "int32", "int64", "bool", "chunk"};
    return {kNames[static_cast<int>(dx::KindOfGroupCode(std::atoi(in.at(1).c_str())))]};
  }
  if (op == "days") return {Num(dx::DaysOfSeconds(ToDouble(in.at(1))))};
  std::vector<dx::Group> groups;
  if (op != "build_raw" && op != "parse_as") groups = Groups(in, 1);
  dx::Section s;
  s.name = "HEADER";
  std::vector<dx::HeaderVar> vars;
  if (op == "build_raw") {
    dx::HeaderVar v;
    v.name = in.at(1);
    v.values = Groups(in, 2);
    Need(dx::BuildHeaderSection({v}, s), "header refused");
    return Lines(s.groups);
  }
  if (op == "parse_as") {
    s.name = in.at(1);
    groups = Groups(in, 2);
  }
  if (op == "build") {
    for (const dx::Group& g : groups) {
      if (g.code == 9) {
        dx::HeaderVar v;
        v.name = g.value;
        vars.push_back(v);
      } else {
        Need(!vars.empty(), "value group before the first name");
        vars.back().values.push_back(g);
      }
    }
    Need(dx::BuildHeaderSection(vars, s), "header refused");
    Texts out = {"name=" + s.name};
    for (const dx::Group& g : s.groups) out.push_back(FromGroup(g));
    return out;
  }
  s.groups = groups;
  Need(dx::ParseHeaderSection(s, vars), "header refused");
  Texts out;
  for (const dx::HeaderVar& v : vars) {
    out.push_back("9=" + v.name);
    for (const dx::Group& g : v.values) out.push_back(FromGroup(g));
  }
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------------- XREF
inline std::vector<dx::XrefEdge> Edges(const Texts& in, std::size_t from) {
  std::vector<dx::XrefEdge> edges;
  for (std::size_t i = from; i < in.size(); ++i) {
    const Texts p = Split(in[i], '\t');
    Need(p.size() == 3, "edge needs three parts");
    edges.push_back({p[0], p[1], p[2] == "o"});
  }
  return edges;
}
inline dx::AdjustValues Values(const std::string& csv) {
  const Texts p = Split(csv, ',');
  dx::AdjustValues v;
  v.brightness = std::atoi(p.at(0).c_str());
  v.contrast = std::atoi(p.at(1).c_str());
  v.fade = std::atoi(p.at(2).c_str());
  v.monochrome = std::atoi(p.at(3).c_str());
  return v;
}

inline Texts RunXref(const Case& c) {
  const Texts& in = c.in;
  const std::string& op = in.at(0);
  if (op == "saved") {
    const std::string& k = in.at(3);
    const dx::PathKind kind = k == "full" ? dx::PathKind::Full : (k == "relative" ? dx::PathKind::Relative : dx::PathKind::NoPath);
    std::string out;
    Need(dx::SavedPathFor(in.at(1), in.at(2), kind, out), "path refused");
    return {out};
  }
  if (op == "resolve") {
    Texts existing(in.begin() + 6, in.end());
    std::string found = "stale";
    Need(dx::ResolveReference(in.at(1), in.at(2), Split(in.at(3), ';'), Split(in.at(4), ';'), in.at(5), existing, found), "reference refused");
    return {found.empty() ? "NOTFOUND" : found};
  }
  if (op == "bind") {
    std::vector<std::string> out;
    Need(dx::BindSymbols(Texts(in.begin() + 3, in.end()), Split(in.at(2), ';'), in.at(1) == "bind" ? dx::BindMode::Bind : dx::BindMode::Insert, out), "name refused");
    return out;
  }
  if (op == "make") {
    std::string out;
    Need(dx::MakeDependentName(in.at(1), in.at(2), out), "name refused");
    return {out};
  }
  if (op == "split") {
    std::string x, n;
    Need(dx::SplitDependentName(in.at(1), x, n), "name refused");
    return {x, n};
  }
  if (op == "tree") {
    std::vector<dx::XrefUse> uses = {{9, "stale", true}};
    std::vector<std::string> dropped = {"stale"};
    dx::LoadReferenceTree(Edges(in, 2), in.at(1), uses, &dropped);
    Texts out;
    for (const dx::XrefUse& u : uses) out.push_back(std::to_string(u.depth) + "\t" + u.name + "\t" + (u.overlay ? "o" : "a"));
    for (const std::string& d : dropped) out.push_back("D\t" + d);
    return out;
  }
  if (op == "treeuses") {
    std::vector<dx::XrefUse> uses = {{9, "stale", true}};
    dx::LoadReferenceTree(Edges(in, 2), in.at(1), uses, nullptr);
    Texts out;
    for (const dx::XrefUse& u : uses) out.push_back(std::to_string(u.depth) + "\t" + u.name + "\t" + (u.overlay ? "o" : "a"));
    return out;
  }
  if (op == "normalize") {
    std::string out;
    Need(dx::NormalizePath(in.at(1), out), "path refused");
    return {out};
  }
  if (op == "closes") return {dx::WouldCloseChain(Edges(in, 3), in.at(1), in.at(2)) ? "true" : "false"};
  if (op == "adjust") {
    const std::string& k = in.at(1);
    const dx::MediaKind kind = k == "raster" ? dx::MediaKind::Raster : k == "bitonal" ? dx::MediaKind::BitonalRaster : k == "pdf" ? dx::MediaKind::Pdf
                               : k == "dgn" ? dx::MediaKind::Dgn : dx::MediaKind::Dwf;
    dx::AdjustValues out;
    Need(dx::AdjustMedia(kind, std::atoi(in.at(2).c_str()), Values(in.at(3)), Values(in.at(4)), out), "adjustment refused");
    return {std::to_string(out.brightness) + "," + std::to_string(out.contrast) + "," + std::to_string(out.fade) + "," + std::to_string(out.monochrome)};
  }
  if (op == "fade") {
    double out = 0;
    Need(dx::FadeBlend(ToDouble(in.at(1)), ToDouble(in.at(2)), std::atoi(in.at(3).c_str()), out), "fade refused");
    return {Num(out)};
  }
  if (op == "plotfade") {
    double out = 0;
    Need(dx::FadeBlendPlotted(ToDouble(in.at(1)), std::atoi(in.at(2).c_str()), out), "fade refused");
    return {Num(out)};
  }
  if (op == "dim") {
    dx::DimState st;
    Need(dx::DimFromSetting(std::atoi(in.at(1).c_str()), st), "setting refused");
    return {st.enabled ? "true" : "false", std::to_string(st.amount), Num(st.fraction)};
  }
  dx::DimState st;
  st.enabled = in.at(1) == "1";
  st.amount = std::atoi(in.at(2).c_str());
  return {std::to_string(dx::SettingFromDim(st))};
}

// ---------------------------------------------------------------------------------------------------------------------------------- checking
inline bool AsNumber(const std::string& s, double* out) {
  if (s.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end != s.c_str() + s.size()) return false;
  *out = v;
  return true;
}

// Runs every case of one group: a value case must reproduce the model's texts (numbers within the case tolerance when it has one), a refusal case must
// throw std::invalid_argument and nothing else.
inline void CheckGroup(const char* row, const std::vector<Case>& cases, Runner run, int group) {
  int seen = 0;
  for (const Case& c : cases) {
    if (c.group != group) continue;
    ++seen;
    if (c.refuse) {
      bool refused = false, other = false;
      try {
        run(c);
      } catch (const std::invalid_argument&) {
        refused = true;
      } catch (...) {
        other = true;
      }
      const std::string name = famh::Where(row, c.label, other ? "refused with an exception of another kind" : "invalid input refused");
      d8test::Check(refused && !other, name.c_str());
      continue;
    }
    Texts got;
    std::string bad;
    try {
      got = run(c);
    } catch (const std::exception& e) {
      bad = std::string(": threw ") + e.what();
    }
    if (bad.empty() && got.size() != c.want.size()) bad = ": result has " + std::to_string(got.size()) + " texts, want " + std::to_string(c.want.size());
    for (std::size_t i = 0; bad.empty() && i < got.size(); ++i) {
      double a = 0, b = 0;
      bool same = got[i] == c.want[i];
      if (!same && c.tol > 0 && AsNumber(got[i], &a) && AsNumber(c.want[i], &b)) same = std::fabs(a - b) <= c.tol * std::fmax(1.0, std::fabs(b));
      if (!same) bad = ": text " + std::to_string(i) + " is '" + got[i] + "', want '" + c.want[i] + "'";
    }
    const std::string name = famh::Where(row, c.label, "matches the model") + bad;
    d8test::Check(bad.empty(), name.c_str());
  }
  const std::string name = std::string(row) + " group " + std::to_string(group) + " has cases";
  d8test::Check(seen > 0, name.c_str());
}

}  // namespace fam_dxfspec
