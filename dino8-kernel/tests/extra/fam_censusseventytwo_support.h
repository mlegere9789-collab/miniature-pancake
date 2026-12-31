// Shared checks of the census72 family. Each clause of each Register row runs the cases the generator filed under that row and clause; the
// expected values are in data/fam_censusseventytwo_data.h (written by the Python models). Nothing here computes an expectation from the code under test.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/censusseventytwo_bimdoc.h"
#include "dino8/kernel/censusseventytwo_schedule.h"
#include "data/fam_censusseventytwo_data.h"
#include "fam_censusseventytwo_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusseventytwo {

namespace k = dino8::kernel::censusseventytwo;

inline std::string Short(const std::string& s) {
  std::string out;
  for (char ch : s.substr(0, 60)) out += (static_cast<unsigned char>(ch) < 0x20 || static_cast<unsigned char>(ch) >= 0x7f) ? '?' : ch;
  return out + (s.size() > 60 ? "..." : "");
}

inline void Ck(bool ok, const std::string& row, const std::string& label, const std::string& what) {
  d8test::Check(ok, famh::Where(row.c_str(), label.c_str(), what.c_str()).c_str());
}

inline bool Has(const std::string& hay, const std::string& needle) { return hay.find(needle) != std::string::npos; }

inline void CkText(const std::string& row, const std::string& label, const std::string& what, const std::string& got, const std::string& want) {
  Ck(got == want, row, label, what + ": got '" + Short(got) + "', want '" + Short(want) + "'");
}

inline void CkRefusal(const std::string& row, const std::string& label, bool ok, const std::string& msg, const Step& s) {
  Ck(ok == s.ok, row, label, std::string("reports ") + (s.ok ? "true" : "false"));
  if (!s.ok) Ck(Has(msg, s.msg), row, label, "the message holds '" + s.msg + "', got '" + Short(msg) + "'");
}

inline double Num(const std::string& s) { return std::strtod(s.c_str(), nullptr); }

inline std::string Depths(size_t u, size_t r) { return "undo=" + std::to_string(u) + " redo=" + std::to_string(r); }

// ------------------------------------------------------------------------------------------------------------------ stories
inline std::string StoryState(const k::StoryTable& t) { return t.Describe() + Depths(t.UndoDepth(), t.RedoDepth()) + "\n"; }

inline int RunStoryCase(const ScriptCase& c) {
  k::StoryTable t;
  int n = 0;
  for (const Step& s : c.steps) {
    const std::string label = c.label + " step " + std::to_string(n++) + " " + s.cmd;
    std::string msg;
    bool ok = true;
    std::string out;
    switch (s.cmd) {
      case 'S': {
        std::vector<k::Story> in;
        for (size_t i = 0; i + 1 < s.a.size(); i += 2) in.push_back({s.a[i], Num(s.a[i + 1])});
        ok = t.Set(in, msg);
        out = StoryState(t);
        break;
      }
      case 'N': ok = t.GoNext(msg); out = StoryState(t); break;
      case 'P': ok = t.GoPrev(msg); out = StoryState(t); break;
      case 'L': ok = t.Select(s.a[0], msg); out = StoryState(t); break;
      case 'U': ok = t.Undo(); out = StoryState(t); break;
      case 'R': ok = t.Redo(); out = StoryState(t); break;
      case 'V': out = t.Save(); break;
      case 'D': {
        const int bad = t.Load(s.a[0]);
        ok = bad == 0;
        out = std::to_string(bad) + "\n" + StoryState(t);
        break;
      }
      default: out = StoryState(t); break;
    }
    CkRefusal(c.row, label, ok, msg, s);
    CkText(c.row, label, "state", out, s.out);
  }
  return 1;
}

// ------------------------------------------------------------------------------------------------------------------ attributes
inline int RunAttrCase(const ScriptCase& c) {
  k::AttributeStore st;
  int n = 0;
  for (const Step& s : c.steps) {
    const std::string label = c.label + " step " + std::to_string(n++) + " " + s.cmd;
    std::string msg;
    bool ok = true;
    std::string out;
    switch (s.cmd) {
      case 'C': {
        std::vector<std::pair<std::string, std::string>> fields;
        std::vector<k::Skin> skins;
        size_t i = 2;
        for (; i + 1 < s.a.size() && s.a[i] != "--"; i += 2) fields.push_back({s.a[i], s.a[i + 1]});
        for (i += 1; i + 1 < s.a.size(); i += 2) skins.push_back({s.a[i], s.a[i + 1]});
        size_t idx = 0;
        ok = st.Create(s.a[0], s.a[1], fields, skins, idx, msg);
        if (ok) out = std::to_string(idx);
        break;
      }
      case 'F': ok = st.SetField(s.a[0], s.a[1], s.a[2], s.a[3], msg); break;
      case 'G': ok = st.Describe(s.a[0], static_cast<size_t>(std::atoll(s.a[1].c_str())), out, msg); break;
      case 'T':
        ok = st.List(s.a[0], out, msg);
        if (ok) {  // a second call into the same string must give the same text (the list replaces what was there)
          std::string again = out;
          st.List(s.a[0], again, msg);
          CkText(c.row, label, "second list", again, s.out);
        }
        break;
      case 'N': out = std::to_string(st.Count(s.a[0])); break;
      case 'V': out = st.Save(); break;
      case 'D': {
        const int bad = st.Load(s.a[0]);
        ok = bad == 0;
        out = std::to_string(bad);
        break;
      }
      case 'U': ok = st.Undo(); out = Depths(st.UndoDepth(), st.RedoDepth()); break;
      case 'R': ok = st.Redo(); out = Depths(st.UndoDepth(), st.RedoDepth()); break;
      default: out = Depths(st.UndoDepth(), st.RedoDepth()); break;
    }
    CkRefusal(c.row, label, ok, msg, s);
    CkText(c.row, label, "result", out, s.out);
  }
  return 1;
}

// ------------------------------------------------------------------------------------------------------------------ properties
inline int RunPropCase(const ScriptCase& c) {
  k::PropertyStore ps;
  int n = 0;
  for (const Step& s : c.steps) {
    const std::string label = c.label + " step " + std::to_string(n++) + " " + s.cmd;
    std::string msg, out;
    bool ok = true;
    switch (s.cmd) {
      case 'D': ok = ps.Define(s.a[0], s.a[1] == "multi", std::vector<std::string>(s.a.begin() + 2, s.a.end()), msg); break;
      case 'S': ok = ps.SetValue(s.a[0], s.a[1], s.a[2], msg); break;
      case 'G': ok = ps.GetValue(s.a[0], s.a[1], out, msg); break;
      default: ok = ps.Describe(s.a[0], out, msg); break;
    }
    CkRefusal(c.row, label, ok, msg, s);
    CkText(c.row, label, "result", out, s.out);
  }
  return 1;
}

// ------------------------------------------------------------------------------------------------------------------ level constraints
inline k::StoryTable Levels() {
  k::StoryTable t;
  std::string msg;
  t.Set({{"Ground", 0.0}, {"First", 3.0}, {"Second", 6.5}, {"Roof", 10.0}, {"Basement", -3.0}}, msg);
  return t;
}

inline int RunCalcCase(const CalcCase& c) {
  const k::StoryTable t = Levels();
  const double sentinel = -777.5;
  double out = sentinel;
  std::vector<double> many{sentinel};
  std::string msg;
  bool ok = false;
  const std::vector<std::string>& a = c.args;
  if (c.op == "offset") ok = k::OffsetElevation(t, a[0], Num(a[1]), out, msg);
  else if (c.op == "wallh") ok = k::WallHeightBetween(t, a[0], Num(a[1]), a[2], Num(a[3]), out, msg);
  else if (c.op == "wallu") ok = k::WallTopUnconnected(t, a[0], Num(a[1]), Num(a[2]), out, msg);
  else if (c.op == "sill") ok = k::SillElevation(t, a[0], Num(a[1]), Num(a[2]), Num(a[3]), out, msg);
  else if (c.op == "paste") ok = k::PasteAligned(t, a[0], Num(a[1]), std::vector<std::string>(a.begin() + 2, a.end()), many, msg);
  else if (c.op == "plan") ok = k::PlanCutElevation(t, a[0], Num(a[1]), out, msg);
  else ok = k::SpaceVolume(t, Num(a[0]), a[1], Num(a[2]), a[3], Num(a[4]), out, msg);
  Ck(ok == c.ok, c.row, c.label, std::string("reports ") + (c.ok ? "true" : "false") + ", message '" + Short(msg) + "'");
  std::string got;
  if (c.op == "paste") {
    for (size_t i = 0; i < many.size(); ++i) got += (i ? "," : "") + k::ms::RealText(many[i]);
  } else {
    got = k::ms::RealText(out);
  }
  if (c.ok) {
    CkText(c.row, c.label, "result", got, c.out);
  } else {
    Ck(Has(msg, c.msg), c.row, c.label, "the message holds '" + c.msg + "', got '" + Short(msg) + "'");
    Ck(c.op == "paste" ? (many.size() == 1 && many[0] == sentinel) : out == sentinel, c.row, c.label, "the result is untouched by a refusal");
  }
  return 1;
}

// ------------------------------------------------------------------------------------------------------------------ schedules
inline std::vector<std::string> Items(const std::string& s, char sep) {
  std::vector<std::string> out;
  if (s.empty()) return out;
  size_t from = 0;
  while (true) {
    const size_t at = s.find(sep, from);
    if (at == std::string::npos) { out.push_back(s.substr(from)); break; }
    out.push_back(s.substr(from, at - from));
    from = at + 1;
  }
  return out;
}

inline k::Polygon Poly(const std::string& s) {
  k::Polygon p;
  for (const std::string& pt : Items(s, ',')) {
    const std::vector<std::string> xy = Items(pt, ' ');
    p.push_back({Num(xy[0]), Num(xy[1])});
  }
  return p;
}

inline std::string Dump(const k::Table& t) {
  std::string out = t.name + "\nH";
  for (const std::string& h : t.head) out += "|" + h;
  out += "\n";
  for (const auto& r : t.rows) {
    out += "R";
    for (const std::string& c : r) out += "|" + c;
    out += "\n";
  }
  for (const auto& r : t.totals) {
    out += "T";
    for (const std::string& c : r) out += "|" + c;
    out += "\n";
  }
  return out;
}

inline int RunSchedCase(const SchedCase& c) {
  k::Table t;
  t.name = "untouched";
  std::string msg;
  bool ok = false;
  if (c.kind == "wall") {
    std::vector<k::WallIn> in;
    for (const auto& e : c.els) {
      k::WallIn w;
      w.id = e[0]; w.length = Num(e[1]); w.height = Num(e[2]); w.thickness = Num(e[3]);
      for (const std::string& o : Items(e[4], ',')) w.openings.push_back(Num(o));
      in.push_back(w);
    }
    ok = k::WallSchedule(in, t, msg);
  } else if (c.kind == "open") {
    std::vector<k::OpeningIn> in;
    for (const auto& e : c.els) {
      k::OpeningIn o;
      o.id = e[0]; o.type = e[1]; o.width = Num(e[2]); o.height = Num(e[3]); o.count = std::atoi(e[4].c_str());
      in.push_back(o);
    }
    ok = k::OpeningSchedule(in, t, msg);
  } else if (c.kind == "zone" || c.kind == "slab") {
    std::vector<k::AreaIn> in;
    for (const auto& e : c.els) {
      k::AreaIn z;
      z.id = e[0]; z.outline = Poly(e[1]); z.depth = Num(e[2]);
      in.push_back(z);
    }
    ok = k::PolygonSchedule(in, c.kind == "slab", t, msg);
  } else if (c.kind == "col") {
    std::vector<k::ColumnIn> in;
    for (const auto& e : c.els) {
      k::ColumnIn col;
      col.id = e[0]; col.shape = e[1]; col.a = Num(e[2]); col.b = Num(e[3]); col.height = Num(e[4]);
      in.push_back(col);
    }
    ok = k::ColumnSchedule(in, t, msg);
  } else {
    std::vector<k::BeamIn> in;
    for (const auto& e : c.els) {
      k::BeamIn b;
      const std::vector<std::string> p = Items(e[1], ',');
      b.id = e[0]; b.x1 = Num(p[0]); b.y1 = Num(p[1]); b.z1 = Num(p[2]); b.x2 = Num(p[3]); b.y2 = Num(p[4]); b.z2 = Num(p[5]);
      b.width = Num(e[2]); b.depth = Num(e[3]);
      in.push_back(b);
    }
    ok = k::BeamSchedule(in, t, msg);
  }
  Ck(ok == c.ok, c.row, c.label, std::string("reports ") + (c.ok ? "true" : "false") + ", message '" + Short(msg) + "'");
  if (c.ok) {
    CkText(c.row, c.label, "table", Dump(t), c.out);
  } else {
    Ck(Has(msg, c.msg), c.row, c.label, "the message holds '" + c.msg + "', got '" + Short(msg) + "'");
    Ck(t.name == "untouched" && t.rows.empty() && t.head.empty(), c.row, c.label, "no table results from a refusal");
  }
  return 1;
}

inline int RunTableCase(const TableCase& c) {
  k::Table t;
  t.name = c.name;
  t.head = c.head;
  t.rows = c.rows;
  t.totals = c.totals;
  const std::string got = c.fmt == "csv" ? k::ToCsv(t) : c.fmt == "xml" ? k::ToXml(t) : k::ToHtml(t);
  CkText(c.row, c.label, c.fmt + " text", got, c.expect);
  return 1;
}

inline int RunImportCase(const ImportCase& c) {
  k::Table t;
  t.name = "untouched";
  std::string msg;
  const bool ok = k::ImportCsv(c.text, t, msg);
  Ck(ok == c.ok, c.row, c.label, std::string("reports ") + (c.ok ? "true" : "false") + ", message '" + Short(msg) + "'");
  if (c.ok) {
    CkText(c.row, c.label, "table", Dump(t), c.out);
  } else {
    Ck(Has(msg, c.msg) || Has(msg, "csv"), c.row, c.label, "the message names the csv problem, got '" + Short(msg) + "'");
    Ck(t.name == "untouched" && t.head.empty(), c.row, c.label, "no table results from a refusal");
  }
  return 1;
}

// ------------------------------------------------------------------------------------------------------------------ driver
// Runs every case filed under the row and clause; a clause with no case is itself a failure.
inline void RunClause(const char* row_c, const char* clause_c) {
  const std::string row = row_c, clause = clause_c;
  int ran = 0;
  for (const ScriptCase& c : Stories()) if (c.row == row && c.clause == clause) ran += RunStoryCase(c);
  for (const ScriptCase& c : Attributes()) if (c.row == row && c.clause == clause) ran += RunAttrCase(c);
  for (const ScriptCase& c : Properties()) if (c.row == row && c.clause == clause) ran += RunPropCase(c);
  for (const CalcCase& c : Calcs()) if (c.row == row && c.clause == clause) ran += RunCalcCase(c);
  for (const SchedCase& c : Schedules()) if (c.row == row && c.clause == clause) ran += RunSchedCase(c);
  for (const TableCase& c : Tables()) if (c.row == row && c.clause == clause) ran += RunTableCase(c);
  for (const ImportCase& c : Imports()) if (c.row == row && c.clause == clause) ran += RunImportCase(c);
  Ck(ran > 0, row, clause, "the clause has at least one case");
}

}  // namespace fam_censusseventytwo
