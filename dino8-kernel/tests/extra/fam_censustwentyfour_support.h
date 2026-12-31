// Shared checks of the census24 family: one function per implementation, each looping over the cases of one clause group of one Register row.
// Expected values are in data/fam_censustwentyfour_data.h (Python oracles); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/gh_censustwentyfour.h"
#include "fam_censustwentyfour_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censustwentyfour {

namespace k = dino8::kernel::gh_censustwentyfour;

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
// NaN equals NaN, infinities equal themselves, a zero must also agree in sign; a negative tolerance means a relative one: |got - want| <= |tol| * |want|
inline bool Same(double got, double want, double tol) {
  if (std::isnan(want)) return std::isnan(got);
  if (std::isnan(got)) return false;
  if (std::isinf(want) || std::isinf(got)) return got == want;
  if (want == 0 && got == 0) return std::signbit(want) == std::signbit(got);
  return tol < 0 ? std::fabs(got - want) <= -tol * std::fabs(want) : std::fabs(got - want) <= tol;
}
inline void CkNum(const char* row, const char* label, const std::string& name, double got, double want, double tol) {
  Ck(Same(got, want, tol), row, label, name + ": got " + Num(got) + ", want " + Num(want) + ", tolerance " + Num(tol));
}
inline std::string Join(const Items& v) {
  std::string s = "[";
  for (const std::string& x : v) s += "<" + x + ">";
  return s + "]";
}

inline int CheckBinary(const char* row, int op, const std::vector<BinCase>& cases, const char* group) {
  int n = 0;
  for (const BinCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    Numbers out = {-777.0};
    bool ok = false;
    if (op == 0) ok = k::Subtract(c.a, c.b, out);
    if (op == 1) ok = k::Multiply(c.a, c.b, out);
    if (op == 2) ok = k::Divide(c.a, c.b, out);
    if (op == 3) ok = k::Power(c.a, c.b, out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the operation is refused" : "the operation is accepted");
    if (c.refuse) {
      Ck(out.size() == 1 && out[0] == -777.0, row, c.label, "the result is left untouched");
      continue;
    }
    Ck(out.size() == c.want.size(), row, c.label, "one result per place of the longer list");
    for (size_t i = 0; i < out.size() && i < c.want.size(); ++i) CkNum(row, c.label, "number " + std::to_string(i), out[i], c.want[i], c.tol);
  }
  return Count(row, group, n);
}

inline int CheckNegative(const char* row, const std::vector<BinCase>& cases, const char* group) {
  int n = 0;
  for (const BinCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    Numbers out = {-777.0};
    const bool ok = k::Negative(c.a, out);
    Ck(ok, row, c.label, "accepted");
    Ck(out.size() == c.want.size(), row, c.label, "one result per input number");
    for (size_t i = 0; i < out.size() && i < c.want.size(); ++i) CkNum(row, c.label, "number " + std::to_string(i), out[i], c.want[i], c.tol);
  }
  return Count(row, group, n);
}

inline int CheckUnary(const char* row, int op, const std::vector<UnCase>& cases, const char* group) {
  int n = 0;
  for (const UnCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    double out = -777.0;
    bool ok = false;
    if (op == 0) ok = k::Sinc(c.x, out);
    if (op == 1) ok = k::ArcCosine(c.x, out);
    if (op == 2) ok = k::ArcTangent(c.x, out);
    if (op == 3) ok = k::Secant(c.x, out);
    if (op == 4) ok = k::CoTangent(c.x, out);
    if (op == 5) ok = k::Cube(c.x, out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "the input is refused" : "the input is accepted");
    if (c.refuse) {
      Ck(out == -777.0, row, c.label, "the result is left untouched");
      continue;
    }
    CkNum(row, c.label, "value", out, c.want, c.tol);
  }
  return Count(row, group, n);
}

inline int CheckMajority(const char* row, const std::vector<MajCase>& cases, const char* group) {
  int n = 0;
  for (const MajCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    Ck(k::Majority3(c.a, c.b, c.c) == c.want, row, c.label, c.want ? "the majority is true" : "the majority is false");
  }
  return Count(row, group, n);
}

inline int CheckClamp(const char* row, const std::vector<ClampCase>& cases, const char* group) {
  int n = 0;
  for (const ClampCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    double out = -777.0;
    const bool ok = k::Clamp(c.x, c.lo, c.hi, out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(out == -777.0, row, c.label, "the result is left untouched");
    else CkNum(row, c.label, "value", out, c.want, 0.0);
  }
  return Count(row, group, n);
}

inline int CheckExtremes(const char* row, const std::vector<ExtCase>& cases, const char* group) {
  int n = 0;
  for (const ExtCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    double lo = -777.0, hi = -778.0;
    const bool ok = k::Extremes(c.v, lo, hi);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) {
      Ck(lo == -777.0 && hi == -778.0, row, c.label, "the results are left untouched");
      continue;
    }
    CkNum(row, c.label, "lowest", lo, c.lo, 0.0);
    CkNum(row, c.label, "highest", hi, c.hi, 0.0);
  }
  return Count(row, group, n);
}

inline int CheckWeighted(const char* row, const std::vector<WavCase>& cases, const char* group) {
  int n = 0;
  for (const WavCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    double out = -777.0;
    const bool ok = k::WeightedAverage(c.v, c.w, out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(out == -777.0, row, c.label, "the result is left untouched");
    else CkNum(row, c.label, "mean", out, c.want, c.tol);
  }
  return Count(row, group, n);
}

inline int CheckComplex(const char* row, const std::vector<CplxCase>& cases, const char* group) {
  int n = 0;
  for (const CplxCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    double arg = -777.0, mod = -778.0;
    const bool ok = k::ComplexArgument(c.re, c.im, arg, mod);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) {
      Ck(arg == -777.0 && mod == -778.0, row, c.label, "the results are left untouched");
      continue;
    }
    CkNum(row, c.label, "argument", arg, c.arg, c.tol);
    CkNum(row, c.label, "modulus", mod, c.mod, c.tol);
  }
  return Count(row, group, n);
}

inline int CheckTriangle(const char* row, const std::vector<TriCase>& cases, const char* group) {
  int n = 0;
  for (const TriCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    double a = -777.0, b = -778.0, g = -779.0;
    const bool ok = k::TriangleAngles(c.a, c.b, c.c, a, b, g);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) {
      Ck(a == -777.0 && b == -778.0 && g == -779.0, row, c.label, "the angles are left untouched");
      continue;
    }
    CkNum(row, c.label, "angle opposite a", a, c.ra, c.tol);
    CkNum(row, c.label, "angle opposite b", b, c.rb, c.tol);
    CkNum(row, c.label, "angle opposite c", g, c.rc, c.tol);
  }
  return Count(row, group, n);
}

inline int CheckDivideDomain(const char* row, const std::vector<DomCase>& cases, const char* group) {
  int n = 0;
  for (const DomCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    std::vector<k::Domain2> out(1);
    out[0].u0 = -777.0;
    const bool ok = k::DivideDomain2({c.d.u0, c.d.u1, c.d.v0, c.d.v1}, c.nu, c.nv, out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) {
      Ck(out.size() == 1 && out[0].u0 == -777.0, row, c.label, "the result is left untouched");
      continue;
    }
    Ck(static_cast<long>(out.size()) == c.count, row, c.label, "number of cells " + std::to_string(out.size()) + ", want " + std::to_string(c.count));
    if (c.cells.empty()) continue;
    for (size_t i = 0; i < out.size() && i < c.cells.size(); ++i) {
      const std::string nm = "cell " + std::to_string(i);
      CkNum(row, c.label, nm + " u0", out[i].u0, c.cells[i].u0, c.tol);
      CkNum(row, c.label, nm + " u1", out[i].u1, c.cells[i].u1, c.tol);
      CkNum(row, c.label, nm + " v0", out[i].v0, c.cells[i].v0, c.tol);
      CkNum(row, c.label, nm + " v1", out[i].v1, c.cells[i].v1, c.tol);
    }
  }
  return Count(row, group, n);
}

inline int CheckFindDomain(const char* row, const std::vector<FindDomCase>& cases, const char* group) {
  int n = 0;
  for (const FindDomCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    std::vector<k::Interval> list;
    for (const auto& p : c.list) list.push_back({p.first, p.second});
    int idx = -777;
    const bool ok = k::FindDomain(list, c.x, idx);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(idx == -777, row, c.label, "the index is left untouched");
    else Ck(idx == c.want, row, c.label, "index " + std::to_string(idx) + ", want " + std::to_string(c.want));
  }
  return Count(row, group, n);
}

// op 0: SetDifference, op 1: Disjoint
inline int CheckPair(const char* row, int op, const std::vector<PairCase>& cases, const char* group) {
  int n = 0;
  for (const PairCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    if (op == 0) {
      const Items got = k::SetDifference(c.a, c.b);
      Ck(got == c.want, row, c.label, "got " + Join(got) + ", want " + Join(c.want));
    } else {
      Ck(k::Disjoint(c.a, c.b) == c.want_flag, row, c.label, c.want_flag ? "the lists share nothing" : "the lists share an item");
    }
  }
  return Count(row, group, n);
}

inline int CheckSimilar(const char* row, const std::vector<SimCase>& cases, const char* group) {
  int n = 0;
  for (const SimCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    int idx = -777;
    double val = -778.0;
    const bool ok = k::FindSimilar(c.list, c.target, idx, val);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) {
      Ck(idx == -777 && val == -778.0, row, c.label, "the results are left untouched");
      continue;
    }
    Ck(idx == c.index, row, c.label, "index " + std::to_string(idx) + ", want " + std::to_string(c.index));
    CkNum(row, c.label, "value", val, c.value, 0.0);
  }
  return Count(row, group, n);
}

inline int CheckSort(const char* row, const std::vector<SortCase>& cases, const char* group) {
  int n = 0;
  for (const SortCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    const Items got = k::SortText(c.in);
    Ck(got == c.want, row, c.label, "got " + Join(got) + ", want " + Join(c.want));
  }
  return Count(row, group, n);
}

inline int CheckStream(const char* row, const std::vector<StreamCase>& cases, const char* group) {
  int n = 0;
  for (const StreamCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    Items out = {"untouched"};
    const bool ok = k::StreamFilter(c.streams, c.gate, out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) Ck(out == Items{"untouched"}, row, c.label, "the result is left untouched");
    else Ck(out == c.want, row, c.label, "got " + Join(out) + ", want " + Join(c.want));
  }
  return Count(row, group, n);
}

inline int CheckRotate(const char* row, const std::vector<RotCase>& cases, const char* group) {
  int n = 0;
  for (const RotCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    k::V3 out{-777.0, -778.0, -779.0};
    const bool ok = k::RotateDirection({c.p.x, c.p.y, c.p.z}, {c.c.x, c.c.y, c.c.z}, {c.from.x, c.from.y, c.from.z}, {c.to.x, c.to.y, c.to.z}, out);
    Ck(ok == !c.refuse, row, c.label, c.refuse ? "refused" : "accepted");
    if (c.refuse) {
      Ck(out.x == -777.0 && out.y == -778.0 && out.z == -779.0, row, c.label, "the point is left untouched");
      continue;
    }
    CkNum(row, c.label, "x", out.x, c.want.x, c.tol);
    CkNum(row, c.label, "y", out.y, c.want.y, c.tol);
    CkNum(row, c.label, "z", out.z, c.want.z, c.tol);
  }
  return Count(row, group, n);
}

}  // namespace fam_censustwentyfour
