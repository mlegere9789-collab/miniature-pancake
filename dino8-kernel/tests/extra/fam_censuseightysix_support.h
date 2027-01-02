// Shared checks of the census86 family: a small interpreter that runs the scenarios of data/fam_censuseightysix_data.h (written by the Python
// oracle) against the models of plot_layout_model_censuseightysix.h. Nothing here computes an expectation from the code under test.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/plot_layout_model_censuseightysix.h"
#include "data/fam_censuseightysix_data.h"
#include "fam_censuseightysix_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censuseightysix {

namespace pl = dino8::kernel::plotlayoutcensuseightysix;

struct World {
  pl::ViewportLayerStore vl;
  pl::LayoutList ly;
  pl::PaperViewportSet pv;
};

struct Outcome {
  bool ok = true;
  std::string text;  // the result text when ok, the message when refused
};

inline std::string Join(const std::vector<std::string>& v) {
  std::string out;
  for (size_t i = 0; i < v.size(); ++i) out += (i ? "," : "") + v[i];
  return out;
}

inline std::string Depth(size_t u, size_t r) { return std::to_string(u) + "," + std::to_string(r); }

inline double Num(const char* s) { return std::strtod(s, nullptr); }

// Runs one operation. An operation that gives a value puts it in text; one that only acts leaves text empty.
inline Outcome Exec(World& w, const Step& s) {
  Outcome o;
  std::string msg;
  const std::string op = s.op;
  const std::string a = s.a, b = s.b, c = s.c, d = s.d;
  auto done = [&](bool ok) { o.ok = ok; if (!ok) o.text = msg; return o; };
  // viewport layer overrides
  if (op == "vl.addlayer") return done(w.vl.AddLayer(a, msg));
  if (op == "vl.addvp") return done(w.vl.AddViewport(a, msg));
  if (op == "vl.rmvp") return done(w.vl.RemoveViewport(a, msg));
  if (op == "vl.set") return done(w.vl.Set(a, b, c, d, msg));
  if (op == "vl.clear") return done(w.vl.Clear(a, b, c, msg));
  if (op == "vl.get") { const bool ok = w.vl.Effective(a, b, c, o.text, msg); return done(ok); }
  if (op == "vl.has") { bool h = false; const bool ok = w.vl.HasOverride(a, b, c, h, msg); o.text = h ? "true" : "false"; return done(ok); }
  if (op == "vl.opacity") { double v = 0; const bool ok = w.vl.Opacity(a, b, v, msg); o.text = pl::G10(v); return done(ok); }
  if (op == "vl.layers") { o.text = Join(w.vl.LayerNames()); return o; }
  if (op == "vl.vps") { std::vector<std::string> v; for (int n : w.vl.ViewportNumbers()) v.push_back(std::to_string(n)); o.text = Join(v); return o; }
  if (op == "vl.save") { o.text = w.vl.Save(); return o; }
  if (op == "vl.load") { o.text = std::to_string(w.vl.Load(a)); return o; }
  if (op == "vl.reload") { o.text = std::to_string(w.vl.Load(w.vl.Save())); return o; }
  if (op == "vl.undo") return done(w.vl.Undo());
  if (op == "vl.redo") return done(w.vl.Redo());
  if (op == "vl.depth") { o.text = Depth(w.vl.UndoDepth(), w.vl.RedoDepth()); return o; }
  // layout list
  if (op == "ly.add") return done(w.ly.Add(a, msg));
  if (op == "ly.rename") return done(w.ly.Rename(a, b, msg));
  if (op == "ly.remove") return done(w.ly.Remove(a, msg));
  if (op == "ly.move") return done(w.ly.Move(a, b, msg));
  if (op == "ly.current") { const bool ok = a.empty() ? true : w.ly.SetCurrent(a, msg); if (a.empty()) o.text = w.ly.Current(); return done(ok); }
  if (op == "ly.names") { o.text = Join(w.ly.Names()); return o; }
  if (op == "ly.count") { o.text = std::to_string(w.ly.Count()); return o; }
  if (op == "ly.save") { o.text = w.ly.Save(); return o; }
  if (op == "ly.load") { o.text = std::to_string(w.ly.Load(a)); return o; }
  if (op == "ly.reload") { o.text = std::to_string(w.ly.Load(w.ly.Save())); return o; }
  if (op == "ly.undo") return done(w.ly.Undo());
  if (op == "ly.redo") return done(w.ly.Redo());
  if (op == "ly.depth") { o.text = Depth(w.ly.UndoDepth(), w.ly.RedoDepth()); return o; }
  // viewports on the sheet
  if (op == "pv.add") { int id = 0; const bool ok = w.pv.Add(a, b, c, d, id, msg); if (ok) o.text = std::to_string(id); return done(ok); }
  if (op == "pv.remove") return done(w.pv.Remove(a, msg));
  if (op == "pv.scale") return done(w.pv.SetScale(a, b, msg));
  if (op == "pv.view") return done(w.pv.SetView(a, b, c, msg));
  if (op == "pv.lock") return done(w.pv.SetLocked(a, b == "1", msg));
  if (op == "pv.tosheet") {
    double px = 0, py = 0;
    const bool ok = w.pv.ToSheet(a, Num(b.c_str()), Num(c.c_str()), px, py, msg);
    if (ok) o.text = pl::G10(px) + "," + pl::G10(py);
    return done(ok);
  }
  if (op == "pv.contains") {
    bool in = false;
    const bool ok = w.pv.Contains(a, Num(b.c_str()), Num(c.c_str()), in, msg);
    o.text = in ? "true" : "false";
    return done(ok);
  }
  if (op == "pv.ids") { std::vector<std::string> v; for (int n : w.pv.Ids()) v.push_back(std::to_string(n)); o.text = Join(v); return o; }
  if (op == "pv.info") {  // scale, locked and the sheet geometry of one viewport, read back from the saved text of that viewport
    pl::PaperViewport v;
    const bool ok = w.pv.Get(a, v, msg);
    if (ok) o.text = v.cx + "," + v.cy + "," + v.w + "," + v.h + "," + v.scale + "," + v.mx + "," + v.my + "," + (v.locked ? "1" : "0");
    return done(ok);
  }
  if (op == "pv.save") { o.text = w.pv.Save(); return o; }
  if (op == "pv.load") { o.text = std::to_string(w.pv.Load(a)); return o; }
  if (op == "pv.reload") { o.text = std::to_string(w.pv.Load(w.pv.Save())); return o; }
  if (op == "pv.undo") return done(w.pv.Undo());
  if (op == "pv.redo") return done(w.pv.Redo());
  if (op == "pv.depth") { o.text = Depth(w.pv.UndoDepth(), w.pv.RedoDepth()); return o; }
  o.ok = false;
  o.text = "unknown operation " + op;
  return o;
}

inline void RunScenario(const Scenario& sc) {
  World w;
  int n = 0;
  for (const Step& s : sc.steps) {
    const std::string label = std::string(sc.clause) + " " + sc.label + " step " + std::to_string(n++) + " " + s.op;
    const Outcome o = Exec(w, s);
    const std::string want = s.want;
    std::string got = o.ok ? "OK" : "ERR=" + o.text;
    bool good = false;
    if (want == "NO") {
      good = !o.ok;
    } else if (want.rfind("ERR=", 0) == 0) {
      good = !o.ok && o.text.find(want.substr(4)) != std::string::npos;
    } else if (want == "OK") {
      good = o.ok;
    } else if (want.rfind("OK=", 0) == 0) {
      good = o.ok && o.text == want.substr(3);
      if (o.ok) got = "OK=" + o.text;
    }
    d8test::Check(good, famh::Where(sc.row, label.c_str(), ("wanted " + want + ", got " + got).c_str()).c_str());
  }
}

// Runs every scenario of one clause of one row; a clause without a scenario is a failure.
inline void CheckClause(const char* row, const char* clause) {
  int n = 0;
  for (const Scenario& sc : k_scenarios) {
    if (std::string(sc.row) == row && std::string(sc.clause) == clause) {
      RunScenario(sc);
      ++n;
    }
  }
  d8test::Check(n > 0, famh::Where(row, clause, "the clause has scenarios").c_str());
}

}  // namespace fam_censuseightysix
