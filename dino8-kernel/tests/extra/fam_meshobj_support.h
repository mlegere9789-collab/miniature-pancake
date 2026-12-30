// Shared checks of the meshobj family: one function per clause kind, each looping over the cases of one Register row.
// Expected values are in data/fam_meshobj_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <exception>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/meshobj_sq32.h"
#include "dino8/kernel/objops_sq29.h"
#include "fam_harness.h"
#include "fam_meshobj_types.h"
#include "test_registry.h"

namespace fam_meshobj {

namespace mo = dino8::kernel::meshobj;

struct Result {
  std::vector<int> i;
  std::vector<double> d;
};

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) {
  const std::string msg = famh::Where(row, label, what.c_str());
  d8test::Check(ok, msg.c_str());
}

inline std::vector<char> Flags(const std::vector<int>& v) {
  std::vector<char> out;
  for (int x : v) out.push_back(x != 0 ? 1 : 0);
  return out;
}

inline void PutFlags(const std::vector<char>& f, std::vector<int>* out) {
  for (char x : f) out->push_back(static_cast<int>(x));
}

inline mo::Stack MakeStack(const Case& k) {
  mo::Stack s;
  s.ids = k.a;
  s.active = k.n0;
  return s;
}

inline void PutStack(const mo::Stack& s, Result* r) {
  r->i.push_back(s.active);
  r->i.insert(r->i.end(), s.ids.begin(), s.ids.end());
}

inline mo::SlotAssign MakeSlots(const Case& k) {
  mo::SlotAssign s;
  s.slots = MakeStack(k);
  s.face_slot = k.b;
  return s;
}

inline void PutSlots(const mo::SlotAssign& s, Result* r) {
  r->i.push_back(s.slots.active);
  r->i.push_back(static_cast<int>(s.slots.ids.size()));
  r->i.insert(r->i.end(), s.slots.ids.begin(), s.slots.ids.end());
  r->i.insert(r->i.end(), s.face_slot.begin(), s.face_slot.end());
}

inline mo::Curves MakeCurves(const Case& k) {
  mo::Curves c;
  c.counts = k.a;
  c.cyclic = Flags(k.b);
  c.selected = Flags(k.c);
  for (std::size_t i = 0; i + 2 < k.d.size(); i += 3) c.pos.push_back(mo::P3{k.d[i], k.d[i + 1], k.d[i + 2]});
  c.tilt = k.e;
  return c;
}

inline void PutCurves(const mo::Curves& c, Result* r) {
  r->i.push_back(static_cast<int>(c.counts.size()));
  r->i.insert(r->i.end(), c.counts.begin(), c.counts.end());
  PutFlags(c.cyclic, &r->i);
  PutFlags(c.selected, &r->i);
  for (const mo::P3& p : c.pos) {
    r->d.push_back(p.x);
    r->d.push_back(p.y);
    r->d.push_back(p.z);
  }
  r->d.insert(r->d.end(), c.tilt.begin(), c.tilt.end());
}

// A curve set for the point-selection ops: counts a, cyclic b, zero positions and tilts.
inline mo::Curves MakePointCurves(const Case& k) {
  mo::Curves c;
  c.counts = k.a;
  c.cyclic = Flags(k.b);
  c.selected.assign(k.a.size(), 0);
  std::size_t total = 0;
  for (int n : k.a) total += static_cast<std::size_t>(n > 0 ? n : 0);
  c.pos.assign(total, mo::P3());
  c.tilt.assign(total, 0.0);
  return c;
}

inline mo::Soup MakeSoup(const Case& k) {
  mo::Soup s;
  for (std::size_t i = 0; i + 2 < k.d.size(); i += 3) s.v.push_back(mo::P3{k.d[i], k.d[i + 1], k.d[i + 2]});
  s.f = k.faces;
  return s;
}

inline void PutVerts(const std::vector<mo::P3>& v, Result* r) {
  for (const mo::P3& p : v) {
    r->d.push_back(p.x);
    r->d.push_back(p.y);
    r->d.push_back(p.z);
  }
}

inline void PutSoup(const mo::Soup& s, Result* r) {
  r->i.push_back(static_cast<int>(s.v.size()));
  r->i.push_back(static_cast<int>(s.f.size()));
  for (const std::vector<int>& face : s.f) {
    r->i.push_back(static_cast<int>(face.size()));
    r->i.insert(r->i.end(), face.begin(), face.end());
  }
  PutVerts(s.v, r);
}

// What each op reads (Case fields) and returns (ints, doubles):
//  0 StackAdd(a ids, n0 active, id n1)    1 StackRemove(index n1)   2 StackMove(index n1, step n2)   3 StackMoveToIndex(n1, target n2)
//  4 StackClear   5 StackSetActive(n1)                       -> [active, ids...]
//  6 SlotAdd(a ids, n0 active, b face slots, id n1)  7 SlotRemove(n1)  8 SlotMove(n1, n2)  9 SlotRemoveAll   -> [active, n, ids..., faces...]
// 10 CurvesToggleCyclic(a counts, b cyclic, c selected, d xyz, e tilt)  11 Delete  12 Duplicate  13 Reverse  14 Subdivide(cuts n1)  15 ClearTilt
// 16 Separate (first then second)  17 AddCircle(n1 points, radius x)   -> [curves, counts, cyclic, selected], doubles [xyz..., tilt...]
// 18 PointsSelectEnds(a counts, b cyclic, c point flags, first n1, last n2)  19 PointsSelectMore  20 PointsSelectLess   -> flags
// 21 SoupDelete(d xyz, faces, kind n1 0 vertices 1 edges 2 faces, items a)   -> [nv, nf, (len, corners)...], doubles xyz
// 22 SoupExtrudeVertices(a vertices) -> [nv, k, new vertices..., edge pairs...], doubles xyz
// 23 SelectionFlush(from n1, to n2, flags a; 0 vertex 1 edge 2 face)   -> flags        24 MarkEdges(a seam, b sharp, c selected, kind n1 0 seam 1 sharp, clear n2) -> [seam, sharp]
// 25 EdgeList(d xyz, faces) -> pairs   26 HideElements(a hidden, b selected, unselected n1) -> [hidden, selected]   27 RevealElements(a, b, select n1)
inline Result Run(const Case& k) {
  Result r;
  switch (k.op) {
    case 0: PutStack(mo::StackAdd(MakeStack(k), k.n1), &r); break;
    case 1: PutStack(mo::StackRemove(MakeStack(k), k.n1), &r); break;
    case 2: PutStack(mo::StackMove(MakeStack(k), k.n1, k.n2), &r); break;
    case 3: PutStack(mo::StackMoveToIndex(MakeStack(k), k.n1, k.n2), &r); break;
    case 4: PutStack(mo::StackClear(MakeStack(k)), &r); break;
    case 5: PutStack(mo::StackSetActive(MakeStack(k), k.n1), &r); break;
    case 6: PutSlots(mo::SlotAdd(MakeSlots(k), k.n1), &r); break;
    case 7: PutSlots(mo::SlotRemove(MakeSlots(k), k.n1), &r); break;
    case 8: PutSlots(mo::SlotMove(MakeSlots(k), k.n1, k.n2), &r); break;
    case 9: PutSlots(mo::SlotRemoveAll(MakeSlots(k)), &r); break;
    case 10: PutCurves(mo::CurvesToggleCyclic(MakeCurves(k)), &r); break;
    case 11: PutCurves(mo::CurvesDelete(MakeCurves(k)), &r); break;
    case 12: PutCurves(mo::CurvesDuplicate(MakeCurves(k)), &r); break;
    case 13: PutCurves(mo::CurvesReverse(MakeCurves(k)), &r); break;
    case 14: PutCurves(mo::CurvesSubdivide(MakeCurves(k), k.n1), &r); break;
    case 15: PutCurves(mo::CurvesClearTilt(MakeCurves(k)), &r); break;
    case 16: {
      const std::pair<mo::Curves, mo::Curves> parts = mo::CurvesSeparate(MakeCurves(k));
      PutCurves(parts.first, &r);
      PutCurves(parts.second, &r);
      break;
    }
    case 17: PutCurves(mo::CurvesAddCircle(k.n1, k.x), &r); break;
    case 18: PutFlags(mo::PointsSelectEnds(MakePointCurves(k), Flags(k.c), k.n1, k.n2), &r.i); break;
    case 19: PutFlags(mo::PointsSelectMore(MakePointCurves(k), Flags(k.c)), &r.i); break;
    case 20: PutFlags(mo::PointsSelectLess(MakePointCurves(k), Flags(k.c)), &r.i); break;
    case 21: PutSoup(mo::SoupDelete(MakeSoup(k), static_cast<mo::DeleteKind>(k.n1), k.a), &r); break;
    case 22: {
      const mo::ExtrudedVertices x = mo::SoupExtrudeVertices(MakeSoup(k), k.a);
      r.i.push_back(static_cast<int>(x.v.size()));
      r.i.push_back(static_cast<int>(x.new_vertices.size()));
      r.i.insert(r.i.end(), x.new_vertices.begin(), x.new_vertices.end());
      for (const std::pair<int, int>& e : x.new_edges) {
        r.i.push_back(e.first);
        r.i.push_back(e.second);
      }
      PutVerts(x.v, &r);
      break;
    }
    case 23:
      PutFlags(mo::SelectionFlush(MakeSoup(k), static_cast<mo::SelectMode>(k.n1), static_cast<mo::SelectMode>(k.n2), Flags(k.a)), &r.i);
      break;
    case 24: {
      mo::EdgeMarks m;
      m.seam = Flags(k.a);
      m.sharp = Flags(k.b);
      const mo::EdgeMarks out = mo::MarkEdges(m, Flags(k.c), static_cast<mo::MarkKind>(k.n1), k.n2 != 0);
      PutFlags(out.seam, &r.i);
      PutFlags(out.sharp, &r.i);
      break;
    }
    case 25:
      for (const std::pair<int, int>& e : mo::EdgeList(MakeSoup(k))) {
        r.i.push_back(e.first);
        r.i.push_back(e.second);
      }
      break;
    case 26: {
      const dino8::kernel::VisibilityState s = dino8::kernel::HideElements(dino8::kernel::ElementFlags(k.a.begin(), k.a.end()),
                                                                           dino8::kernel::ElementFlags(k.b.begin(), k.b.end()), k.n1 != 0);
      for (bool h : s.hidden) r.i.push_back(h ? 1 : 0);
      for (bool h : s.selected) r.i.push_back(h ? 1 : 0);
      break;
    }
    case 27: {
      const dino8::kernel::VisibilityState s = dino8::kernel::RevealElements(dino8::kernel::ElementFlags(k.a.begin(), k.a.end()),
                                                                             dino8::kernel::ElementFlags(k.b.begin(), k.b.end()), k.n1 != 0);
      for (bool h : s.hidden) r.i.push_back(h ? 1 : 0);
      for (bool h : s.selected) r.i.push_back(h ? 1 : 0);
      break;
    }
    default: throw std::logic_error("unknown op");
  }
  return r;
}

inline std::string Show(const std::vector<int>& v) {
  std::string out;
  for (int x : v) out += std::to_string(x) + ",";
  return "[" + out + "]";
}

// Every case of clause group `g` returns exactly the expected integers and the expected numbers within the case tolerance
// (and the group is not empty).
inline void CheckGroup(const char* row, const std::vector<Case>& cases, int g) {
  int seen = 0;
  for (const Case& k : cases) {
    if (k.grp != g || k.throws) continue;
    ++seen;
    try {
      const Result got = Run(k);
      Ck(got.i == k.expi, row, k.label, "got " + Show(got.i) + " expected " + Show(k.expi));
      bool numbers_ok = got.d.size() == k.expd.size();
      for (std::size_t i = 0; numbers_ok && i < got.d.size(); ++i) numbers_ok = std::fabs(got.d[i] - k.expd[i]) <= k.tol;
      Ck(numbers_ok, row, k.label, "numbers differ from the expected ones by more than the case tolerance");
    } catch (const std::exception& e) {
      Ck(false, row, k.label, std::string("the operation threw: ") + e.what());
    }
  }
  Ck(seen > 0, row, "group", "clause group " + std::to_string(g) + " has cases");
}

// Every case marked as refused throws std::invalid_argument (and no other exception type).
inline void CheckRefusals(const char* row, const std::vector<Case>& cases) {
  int seen = 0;
  for (const Case& k : cases) {
    if (!k.throws) continue;
    ++seen;
    bool refused = false;
    try {
      Run(k);
    } catch (const std::invalid_argument&) {
      refused = true;
    } catch (...) {
    }
    Ck(refused, row, k.label, "refused with an invalid-argument error");
  }
  Ck(seen > 0, row, "refusals", "the row has refusal cases");
}

}  // namespace fam_meshobj
