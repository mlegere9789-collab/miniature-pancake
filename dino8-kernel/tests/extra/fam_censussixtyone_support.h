// Shared checks of the census61 family: a script interpreter for the element document and a comparison of the whole document with the text the
// Python model wrote. Nothing here computes an expectation from the code under test. Namespace fam_censussixtyone only.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/element_edit_census61.h"
#include "data/fam_censussixtyone_data.h"
#include "fam_censussixtyone_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censussixtyone {

namespace ee = dino8::kernel::elementedit;

inline std::vector<std::string> SplitOn(const std::string& s, char sep) {
  std::vector<std::string> out;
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

inline std::string Tok(const std::string& t) {
  if (t == "@empty") return "";
  if (t == "@ctl") return std::string("a\x01") + "b";
  if (t == "@long41") return std::string(41, 'x');
  if (t == "@long40") return std::string(40, 'y');
  std::string r = t;
  for (char& c : r)
    if (c == '~') c = ' ';
  return r;
}

inline std::vector<int> IdsOf(const std::string& t) {
  std::vector<int> out;
  if (t == "none") return out;
  for (const std::string& p : SplitOn(t, ',')) out.push_back(std::atoi(p.c_str()));
  return out;
}

inline double Dbl(const std::string& t) { return std::strtod(t.c_str(), nullptr); }

inline ee::V3 VecOf(const std::string& t) {
  std::vector<std::string> p = SplitOn(t, ',');
  return {Dbl(p[0]), Dbl(p[1]), Dbl(p[2])};
}

// Runs one script line (without the + or - and the expected text); returns whether the command succeeded and the refusal message.
inline bool Exec(ee::Doc& d, const std::string& body, std::string& msg, std::vector<int>& made) {
  std::vector<std::string> a = SplitOn(body, ' ');
  const std::string& op = a[0];
  int gid = 0;
  msg.clear();
  made.clear();
  if (op == "create") {
    std::vector<std::string> args;
    for (size_t i = 2; i < a.size(); ++i) args.push_back(Tok(a[i]));
    int id = d.Create(a[1], args, msg);
    if (id != 0) made.push_back(id);
    return id != 0;
  }
  if (op == "move") return d.Move(IdsOf(a[1]), VecOf(a[2]), a[3] == "1", msg);
  if (op == "copy") return d.Copy(IdsOf(a[1]), VecOf(a[2]), std::atoi(a[3].c_str()), a[4] == "1", made, msg);
  if (op == "rotate") return d.Rotate(IdsOf(a[1]), VecOf(a[2]), VecOf(a[3]), Dbl(a[4]), a[5] == "1", made, msg);
  if (op == "mirror") return d.Mirror(IdsOf(a[1]), VecOf(a[2]), VecOf(a[3]), a[4] == "1", made, msg);
  if (op == "scale") return d.Scale(IdsOf(a[1]), VecOf(a[2]), Dbl(a[3]), msg);
  if (op == "scalepick") return d.ScaleByPicks(IdsOf(a[1]), VecOf(a[2]), VecOf(a[3]), VecOf(a[4]), msg);
  if (op == "frame") return d.ChangeFrame(IdsOf(a[1]), VecOf(a[2]), VecOf(a[3]), VecOf(a[4]), VecOf(a[5]), VecOf(a[6]), VecOf(a[7]), msg);
  if (op == "align") return d.Align(IdsOf(a[1]), std::atoi(a[2].c_str()), Dbl(a[3]), msg);
  if (op == "offset") return d.Offset(std::atoi(a[1].c_str()), Dbl(a[2]), a[3] == "1", made, msg);
  if (op == "offsetpick") return d.OffsetPicked(std::atoi(a[1].c_str()), VecOf(a[2]), a[3] == "1", made, msg);
  if (op == "array") return d.Array(IdsOf(a[1]), std::atoi(a[2].c_str()), VecOf(a[3]), a[4] == "1", a[5] == "1", made, msg);
  if (op == "delete") return d.Delete(IdsOf(a[1]), msg);
  if (op == "pin") return d.SetPinned(IdsOf(a[1]), true, msg);
  if (op == "unpin") return d.SetPinned(IdsOf(a[1]), false, msg);
  if (op == "group") return d.Group(IdsOf(a[1]), Tok(a[2]), gid, msg);
  if (op == "displace") return d.Displace(IdsOf(a[1]), VecOf(a[2]), msg);
  if (op == "clip") return d.CopyToClipboard(IdsOf(a[1]), msg);
  if (op == "paste") return d.PasteSamePlace(made, msg);
  if (op == "pastepick") return d.PastePicked(VecOf(a[1]), made, msg);
  if (op == "truenorth") return d.RotateTrueNorth(Dbl(a[1]), msg);
  if (op == "projnorth") return d.RotateProjectNorth(Dbl(a[1]), msg);
  if (op == "relocate") return d.RelocateProject(VecOf(a[1]), msg);
  if (op == "basepoint") return d.SetBasePoint(VecOf(a[1]), msg);
  if (op == "pinbase") return d.PinBasePoint(a[1] == "1");
  if (op == "undo") return d.Undo();
  if (op == "redo") return d.Redo();
  if (op == "reload") return d.Load(d.Save(), msg);
  msg = "unknown script op " + op;
  return false;
}

inline bool Near(double a, double b) { return std::fabs(a - b) <= 1e-9 * std::max(1.0, std::max(std::fabs(a), std::fabs(b))); }
inline bool NearV(const ee::V3& a, const ee::V3& b) { return Near(a.x, b.x) && Near(a.y, b.y) && Near(a.z, b.z); }

inline ee::V3 TriOf(const std::string& t) {
  std::vector<std::string> p = SplitOn(t, ',');
  return {Dbl(p[0]), Dbl(p[1]), Dbl(p[2])};
}

// Compares the whole document with the model's text; returns the list of differences (empty when equal).
inline std::string Diff(const ee::Doc& d, const std::string& want, const std::vector<int>& made, bool ok) {
  std::string bad;
  std::vector<std::string> lines = SplitOn(want, '\n');
  size_t nel = 0;
  for (const std::string& ln : lines) {
    if (ln.empty()) continue;
    std::vector<std::string> f = SplitOn(ln, '|');
    if (f[0] == "P") {
      const ee::Project& p = d.Cur().proj;
      if (!Near(p.true_north, Dbl(f[1]))) bad += " true_north";
      if (!Near(p.project_north, Dbl(f[2]))) bad += " project_north";
      if (!NearV(p.base, TriOf(f[3]))) bad += " base";
      if (p.base_pinned != (f[4] == "1")) bad += " base_pinned";
      if (d.UndoDepth() != static_cast<size_t>(std::atoi(f[5].c_str()))) bad += " undo_depth";
      if (d.RedoDepth() != static_cast<size_t>(std::atoi(f[6].c_str()))) bad += " redo_depth";
      if (d.Cur().next_id != std::atoi(f[7].c_str())) bad += " next_id";
      if (d.Cur().next_group != std::atoi(f[8].c_str())) bad += " next_group";
    } else if (f[0] == "R") {
      std::vector<std::string> ids = f[1].empty() ? std::vector<std::string>() : SplitOn(f[1], ',');
      if (!ok || ids.size() != made.size()) {
        bad += " returned_ids";
      } else {
        for (size_t i = 0; i < ids.size(); ++i)
          if (made[i] != std::atoi(ids[i].c_str())) bad += " returned_id" + std::to_string(i);
      }
    } else if (f[0] == "C") {
      if (d.ClipboardSize() != static_cast<size_t>(std::atoi(f[1].c_str()))) bad += " clipboard";
    } else if (f[0] == "G") {
      size_t ng = 0;
      if (!f[1].empty()) {
        for (const std::string& g : SplitOn(f[1], ',')) {
          std::vector<std::string> kv = SplitOn(g, '=');
          ++ng;
          if (d.GroupName(std::atoi(kv[0].c_str())) != kv[1]) bad += " group_name";
        }
      }
      if (d.Cur().groups.size() != ng) bad += " group_count";
    } else if (f[0] == "E") {
      ++nel;
      int id = std::atoi(f[1].c_str());
      const ee::Element* e = d.Find(id);
      if (!e) {
        bad += " missing_element_" + f[1];
        continue;
      }
      std::string w = " e" + f[1] + ".";
      if (e->kind != f[2]) bad += w + "kind";
      if (e->pinned != (f[3] == "1")) bad += w + "pinned";
      if (e->group != std::atoi(f[4].c_str())) bad += w + "group";
      ee::V3 disp = TriOf(f[5]);
      if (!NearV(e->disp, disp)) bad += w + "disp";
      if (!Near(e->m, Dbl(f[6]))) bad += w + "measure";
      std::vector<std::string> vals = f[7].empty() ? std::vector<std::string>() : SplitOn(f[7], ',');
      if (e->vals.size() != vals.size()) {
        bad += w + "vals_count";
      } else {
        for (size_t i = 0; i < vals.size(); ++i)
          if (!Near(e->vals[i], Dbl(vals[i]))) bad += w + "val" + std::to_string(i);
      }
      std::vector<std::string> pts = f[8].empty() ? std::vector<std::string>() : SplitOn(f[8], ';');
      if (e->pts.size() != pts.size()) {
        bad += w + "pts_count";
      } else {
        for (size_t i = 0; i < pts.size(); ++i) {
          ee::V3 wp = TriOf(pts[i]);
          if (!NearV(e->pts[i], wp)) bad += w + "pt" + std::to_string(i);
          if (!NearV(d.DisplayPoint(id, i), {wp.x + disp.x, wp.y + disp.y, wp.z + disp.z})) bad += w + "display" + std::to_string(i);
        }
      }
      std::vector<std::string> refs = f[9].empty() ? std::vector<std::string>() : SplitOn(f[9], ',');
      if (e->refs.size() != refs.size()) {
        bad += w + "refs_count";
      } else {
        for (size_t i = 0; i < refs.size(); ++i)
          if (e->refs[i] != std::atoi(refs[i].c_str())) bad += w + "ref" + std::to_string(i);
      }
      if (e->name != f[10]) bad += w + "name";
    }
  }
  if (d.Count() != nel) bad += " element_count";
  return bad;
}

inline void RunCase(const Case& c, int index) {
  ee::Doc d;
  int n = 0;
  for (const Step& s : c.steps) {
    std::string line = s.line;
    bool want_ok = line[0] == '+';
    std::string sub;
    std::string body = line.substr(1);
    if (!want_ok) {
      size_t bar = body.find('|');
      sub = body.substr(0, bar);
      body = body.substr(bar + 1);
    }
    std::string msg;
    std::vector<int> made;
    bool ok = Exec(d, body, msg, made);
    std::string bad;
    if (ok != want_ok) bad += want_ok ? " refused" : " accepted";
    if (!want_ok && !ok && !sub.empty() && msg.find(sub) == std::string::npos) bad += " message_lacks_" + sub;
    bad += Diff(d, s.want, made, ok);
    std::string label = std::string("case ") + std::to_string(index) + " step " + std::to_string(n) + " " + line.substr(0, 60);
    std::string what = label + (bad.empty() ? "" : " -> " + bad + " [" + msg + "]");
    d8test::Check(bad.empty(), famh::Where(c.row, c.clause, what.c_str()).c_str());
    ++n;
  }
}

inline void RunClause(const char* row, const char* clause) {
  int found = 0;
  for (const Case& c : k_cases) {
    if (std::string(c.row) == row && std::string(c.clause) == clause) {
      RunCase(c, found);
      ++found;
    }
  }
  d8test::Check(found > 0, famh::Where(row, clause, "has at least one case").c_str());
}

// ---- load faults: the text is made by the document's own Save after the row's first script, then damaged one rule at a time ----
inline std::string ReplaceFirst(std::string s, const std::string& from, const std::string& to) {
  size_t p = s.find(from);
  if (p != std::string::npos) s.replace(p, from.size(), to);
  return s;
}

// Replaces blank-separated token number k (counted from 0) of the line that starts at pos.
inline std::string SetToken(const std::string& text, size_t pos, size_t k, const std::string& value) {
  size_t end = text.find('\n', pos);
  if (end == std::string::npos) end = text.size();
  std::vector<std::string> t = SplitOn(text.substr(pos, end - pos), ' ');
  t[k] = value;
  std::string line;
  for (size_t i = 0; i < t.size(); ++i) line += (i ? " " : "") + t[i];
  return text.substr(0, pos) + line + text.substr(end);
}

inline size_t TokenIndex(const std::string& text, size_t pos, const char* word) {
  size_t end = text.find('\n', pos);
  std::vector<std::string> t = SplitOn(text.substr(pos, end - pos), ' ');
  for (size_t i = 0; i < t.size(); ++i)
    if (t[i] == word) return i;
  return 0;
}

// Removes the whole line that starts with the given prefix.
inline std::string EraseLine(const std::string& text, const std::string& prefix) {
  size_t p = text.find(prefix);
  size_t end = text.find('\n', p);
  return text.substr(0, p) + text.substr(end + 1);
}

inline void Build(ee::Doc& d, const Case& c) {
  for (const Step& s : c.steps) {
    std::string msg;
    std::vector<int> made;
    Exec(d, std::string(s.line).substr(1), msg, made);
  }
}

inline void CheckLoadFaults(const char* row) {
  const Case* first = nullptr;
  for (const Case& c : k_cases) {
    if (std::string(c.row) == row && std::string(c.clause) == "c1") {
      first = &c;
      break;
    }
  }
  d8test::Check(first != nullptr, famh::Where(row, "c5", "has a first script").c_str());
  if (!first) return;
  ee::Doc d;
  Build(d, *first);
  const std::string good = d.Save();
  const size_t last = good.rfind("\nelement ") + 1;
  struct Fault {
    const char* what;
    std::string text;
    const char* sub;
  };
  std::vector<Fault> faults;
  faults.push_back({"wrong header", ReplaceFirst(good, "dino8-elementdoc 1", "dino8-elementdoc 2"), "line 1"});
  faults.push_back({"empty text", "", "line 1"});
  faults.push_back({"misspelt next_id", ReplaceFirst(good, "next_id ", "next_idx "), "unknown line"});
  faults.push_back({"no next_id line", EraseLine(good, "next_id "), "missing"});
  faults.push_back({"no next_group line", EraseLine(good, "next_group "), "missing"});
  faults.push_back({"no project line", EraseLine(good, "project "), "missing"});
  faults.push_back({"bad disp y", SetToken(good, last, 6, "x"), "line"});
  faults.push_back({"bad disp z", SetToken(good, last, 7, "x"), "line"});
  faults.push_back({"vals count too big", SetToken(good, last, TokenIndex(good, last, "vals") + 1, "100001"), "line"});
  faults.push_back({"vals count negative", SetToken(good, last, TokenIndex(good, last, "vals") + 1, "-1"), "line"});
  faults.push_back({"pts tag broken", SetToken(good, last, TokenIndex(good, last, "pts"), "pxs"), "line"});
  faults.push_back({"refs tag broken", SetToken(good, last, TokenIndex(good, last, "refs"), "rxs"), "line"});
  faults.push_back({"group id equal to counter", ReplaceFirst(good, "\nelement ", "\ngroup " + std::to_string(d.Cur().next_group) + " g\nelement "), "next_group"});
  faults.push_back({"id not below next_id", SetToken(good, good.find("next_id"), 1, "1"), "next_id"});
  faults.push_back({"repeated id", good + good.substr(last), "repeated"});
  faults.push_back({"unknown kind", SetToken(good, last, 2, "zzz"), "unknown kind"});
  faults.push_back({"bad pinned flag", SetToken(good, last, 3, "2"), "line"});
  faults.push_back({"missing group", SetToken(good, last, 4, "7"), "missing group"});
  faults.push_back({"id zero", SetToken(good, last, 1, "0"), "line"});
  faults.push_back({"bad disp", SetToken(good, last, 5, "x"), "line"});
  faults.push_back({"bad measure", SetToken(good, last, 8, "x"), "line"});
  faults.push_back({"more vals", SetToken(good, last, TokenIndex(good, last, "vals") + 1, "9"), "line"});
  faults.push_back({"more pts", SetToken(good, last, TokenIndex(good, last, "pts") + 1, "9"), "line"});
  faults.push_back({"missing ref", SetToken(good, last, TokenIndex(good, last, "refs") + 1, "1"), "line"});
  faults.push_back({"no name word", ReplaceFirst(good, " name ", " nome "), "line"});
  faults.push_back({"unknown line", good + "bogus 1\n", "unknown line"});
  faults.push_back({"bad counter", SetToken(good, good.find("next_group"), 1, "0"), "line"});
  faults.push_back({"bad project number", SetToken(good, good.find("project"), 1, "x"), "line"});
  faults.push_back({"bad project flag", SetToken(good, good.find("project"), 6, "2"), "line"});
  faults.push_back({"group line without name", good + "group 1\n", "line"});
  faults.push_back({"group id not below counter", ReplaceFirst(good, "\nelement ", "\ngroup 50 g\nelement "), "next_group"});
  for (const Fault& f : faults) {
    ee::Doc probe;
    Build(probe, *first);
    const std::string before = probe.Save();
    const size_t undo = probe.UndoDepth();
    std::string msg;
    bool ok = probe.Load(f.text, msg);
    bool same = probe.Save() == before && probe.UndoDepth() == undo;
    bool named = std::string(f.sub).empty() || msg.find(f.sub) != std::string::npos;
    std::string what = std::string(f.what) + (ok ? " accepted" : "") + (same ? "" : " changed the document") + (named ? "" : " message_lacks_" + std::string(f.sub) + " [" + msg + "]");
    d8test::Check(!ok && same && named, famh::Where(row, "c5", what.c_str()).c_str());
  }
  // blank lines between the lines of good text are ignored, and a load clears the undo and redo lists
  std::string spaced;
  for (char ch : good) {
    spaced.push_back(ch);
    if (ch == '\n') spaced += "\n";
  }
  ee::Doc fresh;
  std::string msg;
  bool ok = fresh.Load(spaced + "\n\n", msg);
  ee::Doc bare;
  bool bare_ok = bare.Load(good.substr(0, good.size() - 1), msg);
  d8test::Check(bare_ok && bare.Save() == good, famh::Where(row, "c5", "good text without the final line break loads").c_str());
  d8test::Check(ok && fresh.Save() == good && fresh.UndoDepth() == 0 && fresh.RedoDepth() == 0, famh::Where(row, "c5", "good text with blank lines loads").c_str());
}

}  // namespace fam_censussixtyone
