// Shared checks of the census14 family: one function per implementation, each looping over the cases of one clause group of one Register row.
// Expected values are in data/fam_censusfourteen_data.h (Python oracles); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/gh_censusfourteen.h"
#include "fam_censusfourteen_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusfourteen {

namespace k = dino8::kernel::gh_censusfourteen;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }
inline int Count(const char* row, const char* group, int n) {
  Ck(n > 0, row, group, "the clause group has cases");
  return n;
}
inline std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}
// a negative tolerance means a relative one: |got - want| <= |tol| * |want|
inline bool Close(double got, double want, double tol) { return tol < 0 ? std::fabs(got - want) <= -tol * std::fabs(want) : std::fabs(got - want) <= tol; }
inline void CkNum(const char* row, const char* label, const char* name, double got, double want, double tol) {
  Ck(Close(got, want, tol), row, label, std::string(name) + ": got " + Num(got) + ", want " + Num(want) + ", tolerance " + Num(tol));
}
inline std::string Join(const Items& v) {
  std::string s = "[";
  for (const std::string& x : v) s += "<" + x + ">";
  return s + "]";
}

inline int CheckSwap(const char* row, const std::vector<MatCase>& cases, const char* group) {
  int n = 0;
  for (const MatCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    k::Matrix m = c.m;
    const bool ok = k::SwapRows(m, c.i, c.j);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the swap is refused" : "the swap is accepted");
    Ck(m == c.want, row, c.label, "the matrix after the call is the expected one (refused: unchanged)");
  }
  return Count(row, group, n);
}

inline int CheckBlur(const char* row, const std::vector<BlurCase>& cases, const char* group) {
  int n = 0;
  for (const BlurCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    std::vector<double> out = {-777.0};
    const bool ok = k::BlurNumbers(c.v, c.radius, out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the blur is refused" : "the blur is accepted");
    if (c.refuse) {
      Ck(out.size() == 1 && out[0] == -777.0, row, c.label, "the result is left untouched");
      continue;
    }
    Ck(out.size() == c.want.size(), row, c.label, "one output per input number");
    for (size_t i = 0; i < out.size() && i < c.want.size(); ++i) CkNum(row, c.label, ("number " + std::to_string(i)).c_str(), out[i], c.want[i], c.tol);
  }
  return Count(row, group, n);
}

inline int CheckDelete(const char* row, const std::vector<DelCase>& cases, const char* group) {
  int n = 0;
  for (const DelCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    const Items got = k::DeleteConsecutive(c.in, c.closed);
    Ck(got == c.want, row, c.label, "got " + Join(got) + ", want " + Join(c.want));
  }
  return Count(row, group, n);
}

inline int CheckReplace(const char* row, const std::vector<ReplCase>& cases, const char* group) {
  int n = 0;
  for (const ReplCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    Items list = c.in;
    const bool ok = k::ReplaceMembers(list, c.idx, c.repl);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the replacement is refused" : "the replacement is accepted");
    Ck(list == c.want, row, c.label, "got " + Join(list) + ", want " + Join(c.want));
  }
  return Count(row, group, n);
}

inline int CheckMajority(const char* row, const std::vector<MajCase>& cases, const char* group) {
  int n = 0;
  for (const MajCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    std::string out = "untouched";
    const bool ok = k::SetMajority(c.in, out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "an empty list has no majority" : "the majority is found");
    Ck(out == (c.refuse ? "untouched" : c.want), row, c.label, "got <" + out + ">, want <" + std::string(c.refuse ? "untouched" : c.want) + ">");
  }
  return Count(row, group, n);
}

inline int CheckSubSet(const char* row, const std::vector<SubCase>& cases, const char* group) {
  int n = 0;
  for (const SubCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    Ck(k::IsSubSet(c.a, c.b) == c.want, row, c.label, std::string("the answer is ") + (c.want ? "true" : "false"));
  }
  return Count(row, group, n);
}

inline int CheckGate(const char* row, const std::vector<GateCase>& cases, const char* group) {
  int n = 0;
  for (const GateCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    std::vector<Items> out = {Items{"untouched"}};
    const bool ok = k::StreamGate(c.data, c.gate, c.outputs, out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the routing is refused" : "the routing is accepted");
    if (c.refuse) {
      Ck(out.size() == 1 && out[0] == Items{"untouched"}, row, c.label, "the result is left untouched");
      continue;
    }
    Ck(out.size() == c.want.size(), row, c.label, "number of output lists");
    for (size_t i = 0; i < out.size() && i < c.want.size(); ++i) Ck(out[i] == c.want[i], row, c.label, "output list " + std::to_string(i) + " got " + Join(out[i]) + ", want " + Join(c.want[i]));
  }
  return Count(row, group, n);
}

inline int CheckSplit(const char* row, const std::vector<SplitCase>& cases, const char* group) {
  int n = 0;
  for (const SplitCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    std::vector<k::Branch> tree;
    for (const BranchData& b : c.tree) tree.push_back(k::Branch{b.path, b.items});
    std::vector<k::Branch> matched = {k::Branch{{99}, {"stale"}}}, rest = {k::Branch{{98}, {"stale"}}};  // the call must clear both
    k::SplitTree(tree, c.mask, matched, rest);
    auto same = [&](const std::vector<k::Branch>& got, const std::vector<int>& want) {
      if (got.size() != want.size()) return false;
      for (size_t i = 0; i < got.size(); ++i) {
        const BranchData& w = c.tree[static_cast<size_t>(want[i])];
        if (got[i].path != w.path || got[i].items != w.items) return false;
      }
      return true;
    };
    Ck(same(matched, c.want_matched), row, c.label, "the matched branches, with their paths and items, in input order");
    Ck(same(rest, c.want_rest), row, c.label, "the other branches, with their paths and items, in input order");
  }
  return Count(row, group, n);
}

inline int CheckTime(const char* row, const std::vector<TimeCase>& cases, const char* group) {
  int n = 0;
  for (const TimeCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    k::Clock out;
    out.days = -9;
    const bool ok = k::SmoothTime(c.h, c.m, c.s, out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the time is refused" : "the time is accepted");
    if (c.refuse) {
      Ck(out.days == -9, row, c.label, "the result is left untouched");
      continue;
    }
    Ck(out.days == c.days, row, c.label, "days: got " + std::to_string(out.days) + ", want " + std::to_string(c.days));
    Ck(out.hour == c.hour, row, c.label, "hour: got " + std::to_string(out.hour) + ", want " + std::to_string(c.hour));
    Ck(out.minute == c.minute, row, c.label, "minute: got " + std::to_string(out.minute) + ", want " + std::to_string(c.minute));
    CkNum(row, c.label, "second", out.second, c.second, c.tol);
  }
  return Count(row, group, n);
}

// part 0 tangent points, 1 radius and centre, 2 refusals
inline int CheckFillet(const char* row, const std::vector<FilletCase>& cases, const char* group, int part) {
  int n = 0;
  for (const FilletCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    k::Fillet f;
    f.radius = -5;
    const bool ok = k::FilletByDistance(k::P2{c.a[0], c.a[1]}, k::P2{c.b[0], c.b[1]}, k::P2{c.c[0], c.c[1]}, c.d, f);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the fillet is refused" : "the fillet is accepted");
    if (c.refuse) {
      Ck(f.radius == -5, row, c.label, "the result is left untouched");
      continue;
    }
    if (part == 0) {
      CkNum(row, c.label, "t1 x", f.t1.x, c.t1[0], c.tol);
      CkNum(row, c.label, "t1 y", f.t1.y, c.t1[1], c.tol);
      CkNum(row, c.label, "t2 x", f.t2.x, c.t2[0], c.tol);
      CkNum(row, c.label, "t2 y", f.t2.y, c.t2[1], c.tol);
    } else {
      CkNum(row, c.label, "radius", f.radius, c.radius, c.tol);
      CkNum(row, c.label, "centre x", f.centre.x, c.centre[0], c.tol);
      CkNum(row, c.label, "centre y", f.centre.y, c.centre[1], c.tol);
    }
  }
  return Count(row, group, n);
}

}  // namespace fam_censusfourteen
