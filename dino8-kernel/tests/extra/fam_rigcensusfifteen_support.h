// Shared checks of the census15 family (rigging solvers): one function per implementation, each looping over the cases of one clause group of one
// Register row. Expected values are in data/fam_rigcensusfifteen_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/rigmath_sq31.h"
#include "dino8/kernel/rigsolve_fifteen.h"
#include "dino8/kernel/vertex_weights.h"
#include "fam_harness.h"
#include "fam_rigcensusfifteen_types.h"
#include "test_registry.h"

namespace fam_rigcensusfifteen {

namespace rs = dino8::kernel::rigsolvefifteen;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

inline bool Near(double got, double want, double tol) { return std::isfinite(got) && std::fabs(got - want) <= tol; }

inline std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}

inline void Compare(const char* row, const Case& c, const std::vector<double>& got) {
  Ck(got.size() == c.want.size(), row, c.label, "result size " + std::to_string(got.size()) + " want " + std::to_string(c.want.size()));
  for (std::size_t i = 0; i < got.size() && i < c.want.size(); ++i)
    Ck(Near(got[i], c.want[i], c.tol), row, c.label, "value " + std::to_string(i) + " got " + Num(got[i]) + " want " + Num(c.want[i]));
}

// Runs `fn(case)` (returning the flat result) for every case of the clause; a refusal case must throw std::invalid_argument and nothing else.
template <typename Fn>
inline int Run(const char* row, const std::vector<Case>& cases, const char* clause, Fn fn) {
  int n = 0;
  for (const Case& c : cases) {
    if (std::string(c.clause) != clause) continue;
    ++n;
    if (c.refuse) {
      bool threw = false;
      try {
        fn(c);
      } catch (const std::invalid_argument&) {
        threw = true;
      } catch (...) {
      }
      Ck(threw, row, c.label, "refused with an invalid-argument error");
      continue;
    }
    std::vector<double> got;
    try {
      got = fn(c);
    } catch (...) {
      Ck(false, row, c.label, "unexpected exception");
      continue;
    }
    Compare(row, c, got);
  }
  Ck(n > 0, row, clause, "the clause group has cases");
  return n;
}

inline rs::V3 V(const std::vector<double>& in, std::size_t at) { return rs::V3{{in.at(at), in.at(at + 1), in.at(at + 2)}}; }

// Ik: in = root(3) l1 l2 target(3) pole(3) angle; want = mid(3) end(3) reached.
inline int CheckIk(const char* row, const std::vector<Case>& cases, const char* clause) {
  return Run(row, cases, clause, [](const Case& c) {
    const rs::IkResult r = rs::SolveTwoBoneIk(V(c.in, 0), c.in.at(3), c.in.at(4), V(c.in, 5), V(c.in, 8), c.in.at(11));
    return std::vector<double>{r.mid[0], r.mid[1], r.mid[2], r.end[0], r.end[1], r.end[2], r.reached ? 1.0 : 0.0};
  });
}

// IkChain: in = tip length parents...; want = the indices.
inline int CheckChainIndices(const char* row, const std::vector<Case>& cases, const char* clause) {
  return Run(row, cases, clause, [](const Case& c) {
    std::vector<int> parents;
    for (std::size_t i = 2; i < c.in.size(); ++i) parents.push_back(static_cast<int>(c.in[i]));
    const std::vector<int> r = rs::IkChain(parents, static_cast<int>(c.in.at(0)), static_cast<int>(c.in.at(1)));
    return std::vector<double>(r.begin(), r.end());
  });
}

// EvaluateChain: in = per bone 12 numbers (parent, offset(3), length, quat(4), scale, inherit rotation, inherit scale); want = per bone head(3) tail(3) x axis(3) scale.
inline int CheckChain(const char* row, const std::vector<Case>& cases, const char* clause) {
  return Run(row, cases, clause, [](const Case& c) {
    std::vector<rs::ChainBone> bones;
    for (std::size_t i = 0; i + 12 <= c.in.size(); i += 12) {
      rs::ChainBone b;
      b.parent = static_cast<int>(c.in[i]);
      b.offset = V(c.in, i + 1);
      b.length = c.in[i + 4];
      b.rot = rs::Quat{{c.in[i + 5], c.in[i + 6], c.in[i + 7], c.in[i + 8]}};
      b.scale = c.in[i + 9];
      b.inherit_rotation = c.in[i + 10] != 0.0;
      b.inherit_scale = c.in[i + 11] != 0.0;
      bones.push_back(b);
    }
    std::vector<double> flat;
    for (const rs::ChainWorld& w : rs::EvaluateChain(bones)) {
      for (double v : w.head) flat.push_back(v);
      for (double v : w.tail) flat.push_back(v);
      for (double v : w.x_axis) flat.push_back(v);
      flat.push_back(w.scale);
    }
    return flat;
  });
}

// BendyBonePoints: in = head(3) tail(3) handle_out(3) handle_in(3) ease_out ease_in segments; want = the points flattened.
inline int CheckBendy(const char* row, const std::vector<Case>& cases, const char* clause) {
  return Run(row, cases, clause, [](const Case& c) {
    const std::vector<rs::V3> pts = rs::BendyBonePoints(V(c.in, 0), V(c.in, 3), V(c.in, 6), V(c.in, 9), c.in.at(12), c.in.at(13), static_cast<int>(c.in.at(14)));
    std::vector<double> flat;
    for (const rs::V3& p : pts) flat.insert(flat.end(), p.begin(), p.end());
    return flat;
  });
}

inline rs::Envelope Env(const std::vector<double>& in) {
  rs::Envelope e;
  e.head = V(in, 0);
  e.tail = V(in, 3);
  e.head_radius = in.at(6);
  e.tail_radius = in.at(7);
  e.falloff = in.at(8);
  return e;
}

// EnvelopeWeight: in = head(3) tail(3) head radius, tail radius, falloff, point(3); want = the weight.
inline int CheckEnvelope(const char* row, const std::vector<Case>& cases, const char* clause) {
  return Run(row, cases, clause, [](const Case& c) { return std::vector<double>{rs::EnvelopeWeight(Env(c.in), V(c.in, 9))}; });
}

// ScaleEnvelopeRadii (kind 0) or ScaleEnvelopeFalloff (kind 1): in = head(3) tail(3) head radius, tail radius, falloff, factor; want = head radius, tail radius, falloff.
inline int CheckEnvelopeScale(const char* row, const std::vector<Case>& cases, const char* clause, int kind) {
  return Run(row, cases, clause, [kind](const Case& c) {
    const rs::Envelope in = Env(c.in);
    const rs::Envelope e = kind == 0 ? rs::ScaleEnvelopeRadii(in, c.in.at(9)) : rs::ScaleEnvelopeFalloff(in, c.in.at(9));
    return std::vector<double>{e.head_radius, e.tail_radius, e.falloff, e.head[0], e.head[1], e.head[2], e.tail[0], e.tail[1], e.tail[2]};
  });
}

// SkinPoint: in = point(3) bone count, then per bone matrix(12) deform weight; want = the moved point.
inline int CheckSkin(const char* row, const std::vector<Case>& cases, const char* clause) {
  return Run(row, cases, clause, [](const Case& c) {
    const std::size_t n = static_cast<std::size_t>(c.in.at(3));
    std::vector<rs::SkinBone> bones;
    std::vector<double> weights;
    for (std::size_t i = 0; i < n; ++i) {
      const std::size_t at = 4 + 14 * i;
      rs::SkinBone b;
      for (std::size_t k = 0; k < 12; ++k) b.matrix[k] = c.in.at(at + k);
      b.deform = c.in.at(at + 12) != 0.0;
      bones.push_back(b);
      weights.push_back(c.in.at(at + 13));
    }
    if (c.refuse && c.in.size() > 4 + 14 * n) weights.pop_back();  // a case that lists one weight too few
    const rs::V3 p = rs::SkinPoint(V(c.in, 0), bones, weights);
    return std::vector<double>{p[0], p[1], p[2]};
  });
}

// MaskedVertices: in = group count, vertex count, selected group count, selected groups..., then per vertex one weight per group (-1 = not a member); want = the vertices.
inline int CheckMask(const char* row, const std::vector<Case>& cases, const char* clause) {
  return Run(row, cases, clause, [](const Case& c) {
    const int groups = static_cast<int>(c.in.at(0)), verts = static_cast<int>(c.in.at(1)), nsel = static_cast<int>(c.in.at(2));
    dino8::kernel::VertexGroupSet set(verts);
    for (int g = 0; g < groups; ++g) dino8::kernel::AddVertexGroup(set, "g" + std::to_string(g));
    std::vector<int> sel;
    for (int i = 0; i < nsel; ++i) sel.push_back(static_cast<int>(c.in.at(static_cast<std::size_t>(3 + i))));
    std::size_t at = static_cast<std::size_t>(3 + nsel);
    for (int v = 0; v < verts; ++v) {
      for (int g = 0; g < groups; ++g, ++at) {
        if (c.in.at(at) >= 0.0) dino8::kernel::AssignToGroup(set, g, {v}, static_cast<float>(c.in.at(at)));
      }
    }
    const std::vector<int> r = rs::MaskedVertices(set, sel);
    return std::vector<double>(r.begin(), r.end());
  });
}

// AssignToGroup then Weight: in = previous weight (or -1 for none), new weight; want = the stored weight (a float), 1 when the vertex is a member, 1 when the other vertex, a vertex number -1 and a vertex number past the last are members (all 0).
inline int CheckAssignWeight(const char* row, const std::vector<Case>& cases, const char* clause) {
  return Run(row, cases, clause, [](const Case& c) {
    dino8::kernel::VertexGroupSet set(2);
    dino8::kernel::AddVertexGroup(set, "g");
    if (c.in.at(0) >= 0.0) dino8::kernel::AssignToGroup(set, 0, {0}, static_cast<float>(c.in.at(0)));
    dino8::kernel::AssignToGroup(set, 0, {0}, static_cast<float>(c.in.at(1)));
    float w = -5.0f, other = -5.0f;
    const bool member = set.Weight(0, 0, w);
    const bool other_member = set.Weight(1, 0, other);
    const bool below = set.Weight(-1, 0, other);
    const bool past = set.Weight(2, 0, other);
    return std::vector<double>{static_cast<double>(w), member ? 1.0 : 0.0, other_member ? 1.0 : 0.0, below ? 1.0 : 0.0, past ? 1.0 : 0.0};
  });
}

// PushPose with the rest pose as both neighbours: in = location(3) quaternion(4) scale(3) factor; want = location(3) quaternion(4) scale(3).
inline int CheckPushRest(const char* row, const std::vector<Case>& cases, const char* clause) {
  return Run(row, cases, clause, [](const Case& c) {
    namespace rm = dino8::kernel::rigmath31;
    rm::Channels cur;
    cur.loc = rm::V3{{c.in.at(0), c.in.at(1), c.in.at(2)}};
    cur.rot = rm::Quat{{c.in.at(3), c.in.at(4), c.in.at(5), c.in.at(6)}};
    cur.scale = rm::V3{{c.in.at(7), c.in.at(8), c.in.at(9)}};
    const rm::Channels rest;
    const rm::Channels r = rm::PushPose(cur, rest, rest, 0.0, 1.0, 2.0, c.in.at(10));
    return std::vector<double>{r.loc[0], r.loc[1], r.loc[2], r.rot[0], r.rot[1], r.rot[2], r.rot[3], r.scale[0], r.scale[1], r.scale[2]};
  });
}

// CalculateRoll: in = head(3) tail(3) target(3); want = the roll.
inline int CheckCalcRoll(const char* row, const std::vector<Case>& cases, const char* clause) {
  return Run(row, cases, clause, [](const Case& c) {
    namespace rm = dino8::kernel::rigmath31;
    const rm::V3 h{{c.in.at(0), c.in.at(1), c.in.at(2)}}, tl{{c.in.at(3), c.in.at(4), c.in.at(5)}}, tg{{c.in.at(6), c.in.at(7), c.in.at(8)}};
    return std::vector<double>{rm::CalculateRoll(h, tl, tg)};
  });
}

// BlendWithRest: in = location(3) quaternion(4) scale(3) factor; want = location(3) quaternion(4) scale(3).
inline int CheckBlendRest(const char* row, const std::vector<Case>& cases, const char* clause) {
  return Run(row, cases, clause, [](const Case& c) {
    namespace rm = dino8::kernel::rigmath31;
    rm::Channels cur;
    cur.loc = rm::V3{{c.in.at(0), c.in.at(1), c.in.at(2)}};
    cur.rot = rm::Quat{{c.in.at(3), c.in.at(4), c.in.at(5), c.in.at(6)}};
    cur.scale = rm::V3{{c.in.at(7), c.in.at(8), c.in.at(9)}};
    const rm::Channels r = rm::BlendWithRest(cur, c.in.at(10));
    return std::vector<double>{r.loc[0], r.loc[1], r.loc[2], r.rot[0], r.rot[1], r.rot[2], r.rot[3], r.scale[0], r.scale[1], r.scale[2]};
  });
}

}  // namespace fam_rigcensusfifteen
