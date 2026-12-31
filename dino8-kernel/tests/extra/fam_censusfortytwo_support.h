// Shared checks of the censusfortytwo family (lane census42: 60 census rows, each one typed setting of the second table of the Dino 8 settings model): one function per kind of table,
// each looping over the cases of one Register row's clause. Expected values are in data/fam_censusfortytwo_data.h (Python oracle in
// tools/xo/family_harness/gen_censusfortytwo.py); nothing here computes an expectation from the code under test except the plain text replacement of one line
// of the default settings text.
#pragma once

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "data/fam_censusfortytwo_defaults.h"
#include "dino8/kernel/census42_models.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusfortytwo {

namespace k = dino8::kernel::censusfortytwo;

struct DescCase {
  const char* label;
  const char* key;
  const char* want;
};
struct AcceptCase {
  const char* label;
  const char* key;
  const char* input;
  const char* want;
};
struct RefuseCase {
  const char* label;
  const char* key;
  const char* input;
  const char* msg;
  const char* preset;
  const char* preset_canon;
};
struct TripCase {
  const char* label;
  const char* key;
  std::vector<std::string> inputs;
  const char* final_value;
  const char* nkey;
  const char* nin;
  const char* ncanon;
};
struct LoadCase {
  const char* label;
  const char* key;
  const char* text;
  const char* preset_canon;
  int mode;  // 0: the load is refused with `want` as the message; 1: the load succeeds and the setting has the value `want`
  const char* want;
  const char* nkey;  // mode 1: a second setting that is set before the load and must be back at its default after it
  const char* nin;
};
struct Op {
  int kind;  // 0 set, 1 undo, 2 redo, 3 reset to the default
  const char* text;
};
struct Step {
  bool ok;
  const char* value;
};
struct UndoCase {
  const char* label;
  const char* key;
  std::vector<Op> ops;
  std::vector<Step> steps;
};
struct FnCase {
  const char* label;
  double a;
  double b;
  double c;
  double want;
  double tol;
};

// the default settings text with the line of `key` carrying `value`
inline std::string WithValue(std::string text, const std::string& key, const std::string& value) {
  const std::string head = key + "=";
  std::size_t pos = 0;
  for (;;) {
    pos = text.find(head, pos);
    if (pos == std::string::npos) return text;
    if (pos == 0 || text[pos - 1] == '\n') break;
    pos += 1;
  }
  const std::size_t end = text.find('\n', pos);
  return text.replace(pos, end - pos, head + value);
}

inline std::string Base() { return DefaultSaveText(); }

inline void Eq(const char* row, const char* label, const std::string& what, const std::string& got, const std::string& want) {
  famh::CheckBytes(row, label, what.c_str(), got, want);
}

inline const k::Spec* SpecOf(const char* row, const char* label, const std::string& key) {
  for (const k::Spec& s : k::Table())
    if (key == s.key) return &s;
  d8test::Check(false, famh::Where(row, label, "the setting is declared").c_str());
  return nullptr;
}

inline void RunDescribe(const char* row, const char* clause, const std::vector<DescCase>& cases) {
  const std::string c = clause;
  for (const DescCase& c1 : cases) {
    const k::Spec* s = SpecOf(row, c1.label, c1.key);
    if (s) Eq(row, c1.label, c + " declaration", k::Describe(*s), c1.want);
  }
}

inline void RunAccept(const char* row, const char* clause, const std::vector<AcceptCase>& cases) {
  const std::string c = clause;
  for (const AcceptCase& a : cases) {
    k::Store st;
    std::string msg;
    d8test::Check(st.Set(a.key, a.input, &msg), famh::Where(row, a.label, (c + " the value is accepted").c_str()).c_str());
    Eq(row, a.label, c + " canonical value", st.Get(a.key), a.want);
    Eq(row, a.label, c + " saved text (other settings keep their defaults)", st.Save(), WithValue(Base(), a.key, a.want));
    const k::Spec* s = SpecOf(row, a.label, a.key);
    if (s) {
      const k::Outcome o = k::Canonicalise(*s, a.input);
      d8test::Check(o.ok, famh::Where(row, a.label, (c + " canonicalise accepts").c_str()).c_str());
      Eq(row, a.label, c + " canonicalise text", o.text, a.want);
    }
  }
}

inline void RunRefuse(const char* row, const char* clause, const std::vector<RefuseCase>& cases) {
  const std::string c = clause;
  for (const RefuseCase& r : cases) {
    k::Store st;
    std::string msg;
    d8test::Check(!st.Set(r.key, r.input, &msg), famh::Where(row, r.label, (c + " the value is refused").c_str()).c_str());
    Eq(row, r.label, c + " message", msg, r.msg);
    Eq(row, r.label, c + " saved text unchanged", st.Save(), Base());
    // a refusal after an accepted change keeps that change, and is no undo step
    k::Store st2;
    d8test::Check(st2.Set(r.key, r.preset, nullptr), famh::Where(row, r.label, (c + " the preset is accepted").c_str()).c_str());
    std::string msg2;
    d8test::Check(!st2.Set(r.key, r.input, &msg2), famh::Where(row, r.label, (c + " the value is refused again").c_str()).c_str());
    Eq(row, r.label, c + " held value kept", st2.Get(r.key), r.preset_canon);
    Eq(row, r.label, c + " saved text kept", st2.Save(), WithValue(Base(), r.key, r.preset_canon));
    d8test::Check(st2.Undo(), famh::Where(row, r.label, (c + " the preset is the only step").c_str()).c_str());
    d8test::Check(!st2.Undo(), famh::Where(row, r.label, (c + " the refusal made no step").c_str()).c_str());
    // a name that is not declared
    std::string msg3;
    d8test::Check(!st2.Set("NOSUCH", r.input, &msg3), famh::Where(row, r.label, (c + " an undeclared name is refused").c_str()).c_str());
    Eq(row, r.label, c + " undeclared name message", msg3, "unknown setting 'NOSUCH'");
    d8test::Check(!st2.Reset("NOSUCH"), famh::Where(row, r.label, (c + " reset of an undeclared name is refused").c_str()).c_str());
    Eq(row, r.label, c + " undeclared name has no value", st2.Get("NOSUCH"), "");
  }
}

inline void RunTrip(const char* row, const char* clause, const std::vector<TripCase>& cases) {
  const std::string c = clause;
  for (const TripCase& t : cases) {
    k::Store st;
    for (const std::string& in : t.inputs) d8test::Check(st.Set(t.key, in, nullptr), famh::Where(row, t.label, (c + " change accepted").c_str()).c_str());
    d8test::Check(st.Set(t.nkey, t.nin, nullptr), famh::Where(row, t.label, (c + " change of the other setting accepted").c_str()).c_str());
    const std::string want = WithValue(WithValue(Base(), t.key, t.final_value), t.nkey, t.ncanon);
    const std::string saved = st.Save();
    Eq(row, t.label, c + " saved text", saved, want);
    k::Store fresh;
    std::string msg;
    d8test::Check(fresh.Load(saved, &msg), famh::Where(row, t.label, (c + " the saved text loads").c_str()).c_str());
    Eq(row, t.label, c + " value after load", fresh.Get(t.key), t.final_value);
    Eq(row, t.label, c + " other value after load", fresh.Get(t.nkey), t.ncanon);
    Eq(row, t.label, c + " saved text after load", fresh.Save(), want);
    d8test::Check(!fresh.Undo(), famh::Where(row, t.label, (c + " a load leaves no undo step").c_str()).c_str());
  }
}

inline void RunLoad(const char* row, const char* clause, const std::vector<LoadCase>& cases) {
  const std::string c = clause;
  for (const LoadCase& l : cases) {
    k::Store st;
    d8test::Check(st.Set(l.key, l.preset_canon, nullptr), famh::Where(row, l.label, (c + " the preset is accepted").c_str()).c_str());
    std::string before = WithValue(Base(), l.key, l.preset_canon);
    std::string nbefore = before;
    if (l.mode == 1) {
      const k::Spec* ns = SpecOf(row, l.label, l.nkey);
      d8test::Check(st.Set(l.nkey, l.nin, nullptr), famh::Where(row, l.label, (c + " the other preset is accepted").c_str()).c_str());
      nbefore = WithValue(before, l.nkey, st.Get(l.nkey));
      (void)ns;
    }
    if (l.mode == 1) {
      // a second store with a pending redo step: the load drops it
      k::Store sb;
      d8test::Check(sb.Set(l.key, l.preset_canon, nullptr), famh::Where(row, l.label, (c + " the preset is accepted (store 2)").c_str()).c_str());
      d8test::Check(sb.Set(l.nkey, l.nin, nullptr), famh::Where(row, l.label, (c + " the other preset is accepted (store 2)").c_str()).c_str());
      d8test::Check(sb.Undo(), famh::Where(row, l.label, (c + " one step undone").c_str()).c_str());
      std::string m2;
      d8test::Check(sb.Load(l.text, &m2), famh::Where(row, l.label, (c + " the load is accepted (store 2)").c_str()).c_str());
      d8test::Check(!sb.Redo(), famh::Where(row, l.label, (c + " a load drops the redo steps").c_str()).c_str());
      Eq(row, l.label, c + " saved text after load (store 2)", sb.Save(), WithValue(Base(), l.key, l.want));
    }
    std::string msg;
    const bool ok = st.Load(l.text, &msg);
    if (l.mode == 0) {
      d8test::Check(!ok, famh::Where(row, l.label, (c + " the load is refused").c_str()).c_str());
      Eq(row, l.label, c + " message", msg, l.want);
      Eq(row, l.label, c + " store unchanged", st.Save(), before);
      d8test::Check(st.Undo(), famh::Where(row, l.label, (c + " undo steps kept by a refused load").c_str()).c_str());
    } else {
      d8test::Check(ok, famh::Where(row, l.label, (c + " the load is accepted").c_str()).c_str());
      Eq(row, l.label, c + " loaded value", st.Get(l.key), l.want);
      Eq(row, l.label, c + " saved text (every other setting at its default)", st.Save(), WithValue(Base(), l.key, l.want));
      d8test::Check(!st.Undo(), famh::Where(row, l.label, (c + " a load drops the undo steps").c_str()).c_str());
      d8test::Check(!st.Redo(), famh::Where(row, l.label, (c + " a load leaves no redo step").c_str()).c_str());
    }
  }
}

inline void RunUndo(const char* row, const char* clause, const std::vector<UndoCase>& cases) {
  const std::string c = clause;
  for (const UndoCase& u : cases) {
    k::Store st;
    d8test::Check(u.ops.size() == u.steps.size(), famh::Where(row, u.label, "table is consistent").c_str());
    for (std::size_t i = 0; i < u.ops.size() && i < u.steps.size(); ++i) {
      bool ok = false;
      switch (u.ops[i].kind) {
        case 0: ok = st.Set(u.key, u.ops[i].text, nullptr); break;
        case 1: ok = st.Undo(); break;
        case 2: ok = st.Redo(); break;
        default: ok = st.Reset(u.key); break;
      }
      const std::string what = c + " step " + std::to_string(i);
      d8test::Check(ok == u.steps[i].ok, famh::Where(row, u.label, (what + " result").c_str()).c_str());
      Eq(row, u.label, what + " value", st.Get(u.key), u.steps[i].value);
    }
  }
}

inline void RunTurn(const char* row, const char* clause, const std::vector<FnCase>& cases) {
  for (const FnCase& r : cases) famh::CheckNumber(row, r.label, std::string(clause) + " turn in degrees", k::TurnDegrees(r.a, r.b, r.c != 0.0), r.want, r.tol);
}
inline void RunOpacity(const char* row, const char* clause, const std::vector<FnCase>& cases) {
  for (const FnCase& r : cases) famh::CheckNumber(row, r.label, std::string(clause) + " opacity", k::OpacityOf(r.a), r.want, r.tol);
}
inline void RunWrap(const char* row, const char* clause, const std::vector<FnCase>& cases) {
  for (const FnCase& r : cases) famh::CheckNumber(row, r.label, std::string(clause) + " wrapped coordinate", k::WrappedCoordinate(r.a, r.b), r.want, r.tol);
}
inline void RunDamp(const char* row, const char* clause, const std::vector<FnCase>& cases) {
  for (const FnCase& r : cases) famh::CheckNumber(row, r.label, std::string(clause) + " damped speed", k::DampedSpeed(r.a, r.b, r.c), r.want, r.tol);
}
inline void RunExplode(const char* row, const char* clause, const std::vector<FnCase>& cases) {
  for (const FnCase& r : cases) famh::CheckNumber(row, r.label, std::string(clause) + " exploded coordinate", k::ExplodedCoordinate(r.a, r.b, r.c), r.want, r.tol);
}
inline void RunSnap(const char* row, const char* clause, const std::vector<FnCase>& cases) {
  for (const FnCase& r : cases)
    d8test::Check(k::Snaps(r.a, r.b) == (r.want != 0.0), famh::Where(row, r.label, (std::string(clause) + " snapping decision").c_str()).c_str());
}

}  // namespace fam_censusfortytwo
