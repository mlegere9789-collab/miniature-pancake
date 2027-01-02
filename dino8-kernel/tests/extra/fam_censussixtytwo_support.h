// Shared checks of the census62 family. Expected values are in data/fam_censussixtytwo_data.h (written by the Python oracle); nothing here
// computes an expectation from the code under test.
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/blenderscene_ops.h"
#include "data/fam_censussixtytwo_data.h"
#include "fam_censussixtytwo_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censussixtytwo {

namespace bs = dino8::kernel::blenderscene_ops;

inline void Ck(bool ok, const char* row, const std::string& label, const std::string& what) { d8test::Check(ok, famh::Where(row, label.c_str(), what.c_str()).c_str()); }

// FNV-1a, 64 bit, of the bytes (the published constants), as 16 lower-case hexadecimal digits
inline std::string Fnv(const std::string& s) {
  std::uint64_t h = 14695981039346656037ULL;
  for (char c : s) {
    h ^= static_cast<unsigned char>(c);
    h *= 1099511628211ULL;
  }
  char b[20];
  std::snprintf(b, sizeof b, "%016llx", static_cast<unsigned long long>(h));
  return b;
}

// the fields of one generated text, split at the control character 037
inline std::vector<std::string> Fields(const char* text) {
  std::vector<std::string> out(1);
  for (const char* p = text; *p; ++p) {
    if (*p == '\037') out.emplace_back();
    else out.back().push_back(*p);
  }
  return out;
}

struct RowInfo {
  std::string cls, key;
};

inline RowInfo RowFor(const char* row) {
  for (const char* r : k_rows) {
    const std::vector<std::string> f = Fields(r);
    if (f[0] == row) return {f[1], f[2]};
  }
  d8test::Check(false, (std::string(row) + " has a row case").c_str());
  return {};
}

inline std::string Join(const std::vector<std::string>& v) {
  std::string out;
  for (size_t i = 0; i < v.size(); ++i) out += (i ? "," : "") + v[i];
  return out;
}

inline void CheckDeclared(const char* row) {
  const RowInfo c = RowFor(row);
  const auto& ops = bs::CreateOps();
  Ck(ops.size() == k_create.size(), row, "create", "the table holds exactly the declared creating operators, " + std::to_string(k_create.size()) + ", got " + std::to_string(ops.size()));
  for (size_t i = 0; i < ops.size() && i < k_create.size(); ++i) {
    const std::string l = std::string("create ") + k_create[i].op;
    Ck(std::string(ops[i].op) == k_create[i].op, row, l, std::string("operator name ") + k_create[i].op + ", got " + ops[i].op);
    Ck(std::string(ops[i].kind) == k_create[i].kind, row, l, std::string("kind ") + k_create[i].kind + ", got " + ops[i].kind);
    Ck(std::string(ops[i].base) == k_create[i].base, row, l, std::string("base name ") + k_create[i].base + ", got " + ops[i].base);
  }
  const auto& mods = bs::ModTypes();
  Ck(mods.size() == k_mods.size(), row, "modifiers", "the table holds exactly the declared modifier types, " + std::to_string(k_mods.size()) + ", got " + std::to_string(mods.size()));
  for (size_t i = 0; i < mods.size() && i < k_mods.size(); ++i) {
    const std::string l = std::string("modifier ") + k_mods[i].id;
    Ck(std::string(mods[i].id) == k_mods[i].id, row, l, std::string("type id ") + k_mods[i].id + ", got " + mods[i].id);
    Ck(std::string(mods[i].label) == k_mods[i].label, row, l, std::string("label ") + k_mods[i].label + ", got " + mods[i].label);
    Ck(std::string(mods[i].kinds) == k_mods[i].kinds, row, l, std::string("kinds ") + k_mods[i].kinds + ", got " + mods[i].kinds);
  }
  Ck(std::string(bs::EditKinds()) == k_edit_kinds, row, "edit kinds", std::string("edit-mode kinds ") + k_edit_kinds + ", got " + bs::EditKinds());
  bool found = false;
  if (c.cls == "create") {
    for (const bs::CreateOp& o : ops) found = found || std::string(o.op) == c.key;
  } else if (c.key.empty() ? false : c.cls == "modifier") {
    for (const bs::ModType& m : mods) found = found || std::string(m.id) == c.key;
  } else {
    bs::Scene s;
    std::string msg;
    s.Run(c.key, {"x", "y", "z"}, msg);
    found = msg.rfind(c.key + ": expected", 0) == 0;  // a known operator answers a wrong argument count, an unknown one says no such operator
  }
  Ck(found, row, c.key, "the row's operator or modifier type is declared");
}

// One step of a scenario. cmd: R run an operator (op, args), U undo, Y redo, L load the text in op, N new scene, Q the saved line of the object
// named op, E the enabled modifier names of the object named op. ok is the result wanted (for L it is always true and bad is the count of lines
// not applied); msg the refusal message wanted; save the 64 bit FNV-1a hash (16 hex digits) of the saved text wanted after the step (for Q the
// line, for E the comma joined names); the two depths are the undo and redo list sizes wanted.
inline void RunStep(bs::Scene& scene, const char* row, const std::string& label, const std::vector<std::string>& f) {
  const std::string& cmd = f[3];
  std::vector<std::string> args;
  if (!f[5].empty()) {
    args.emplace_back();
    for (char c : f[5]) {
      if (c == '\036') args.emplace_back();
      else args.back().push_back(c);
    }
  }
  const bool want_ok = f[6] == "1";
  const std::string& op = f[4];
  std::string msg;
  bool ok = true;
  if (cmd == "R") {
    ok = scene.Run(op, args, msg);
  } else if (cmd == "U") {
    ok = scene.Undo();
  } else if (cmd == "Y") {
    ok = scene.Redo();
  } else if (cmd == "L") {
    const int bad = scene.Load(op);
    Ck(bad == std::atoi(f[11].c_str()), row, label, "lines not applied " + f[11] + ", got " + std::to_string(bad));
  } else if (cmd == "N") {
    scene = bs::Scene();
  } else if (cmd == "Q") {
    Ck(scene.ObjectLine(op) == f[8], row, label, "object line " + f[8] + ", got " + scene.ObjectLine(op));
    return;
  } else if (cmd == "E") {
    Ck(Join(scene.Evaluated(op)) == f[8], row, label, "evaluated stack " + f[8] + ", got " + Join(scene.Evaluated(op)));
    return;
  }
  Ck(ok == want_ok, row, label, std::string("result ") + (want_ok ? "true" : "false"));
  if (cmd == "R") Ck(msg == f[7], row, label, "message '" + f[7] + "', got '" + msg + "'");
  const bool same = Fnv(scene.Save()) == f[8];
  if (!same) std::fprintf(stderr, "saved text at %s:\n%s", label.c_str(), scene.Save().c_str());
  Ck(same, row, label, "saved text hash " + f[8] + ", got " + Fnv(scene.Save()));
  Ck(scene.UndoDepth() == static_cast<size_t>(std::atoi(f[9].c_str())), row, label, "undo depth " + f[9] + ", got " + std::to_string(scene.UndoDepth()));
  Ck(scene.RedoDepth() == static_cast<size_t>(std::atoi(f[10].c_str())), row, label, "redo depth " + f[10] + ", got " + std::to_string(scene.RedoDepth()));
}

// Runs every scenario of the clause in the order of the table; a scenario starts when its name changes.
inline void CheckClause(const char* row, const char* clause) {
  bs::Scene scene;
  std::string current;
  int n = 0, count = 0;
  for (const char* t : k_steps) {
    const std::vector<std::string> f = Fields(t);
    if (f[0] != row || f[1] != clause) continue;
    ++count;
    if (f[2] != current) {
      current = f[2];
      scene = bs::Scene();
      n = 0;
    }
    RunStep(scene, row, std::string(clause) + " " + f[2] + " step " + std::to_string(n++) + " " + f[3] + (f[3] == "R" ? " " + f[4] : std::string()), f);
  }
  Ck(count > 0, row, clause, "the row has steps for the clause");
}

}  // namespace fam_censussixtytwo
