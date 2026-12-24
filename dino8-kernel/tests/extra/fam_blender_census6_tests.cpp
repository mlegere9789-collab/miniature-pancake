// CENSUS6: Blender census rows of the render-anim, mesh-subd-sculpt and direct-modeling factories rewritten into measurable clauses (D8-BLENDER-CENSUS-*).
// Kernel code under test: outscape_anim.h (InsertKey, KeyTangent, EvaluateChannel, EvaluateChannelSlope), mesh_sq15.cpp (EvaluateRelativeShapeKeys, EvaluateAbsoluteShapeKeys),
// vertex_weights.cpp (NormalizeAllGroups), mesh.cpp (Mesh::InsetFace), render_math.h (MixChannel, MixColors, Length), render_nodes_sq17.h (CombineXyz, SeparateXyz),
// outscape_sq24_tex.h (CheckerColour), object_transform.h (MedianCenter, BoundsCenter) and blender_census6.h (CombineRgba, SeparateRgba, CurveValue, ApplyRgbCurves, ApplyVectorCurves,
// TranslateCoords, ScaleCoords, RotateCoordsZ, AlignShifts).
// Oracle: data/fam_blender_census6_data.h from tools/xo/family_harness/gen_blender_census6.py (exact rationals, 60-digit decimals and closed forms written in the generator), computed outside the C++.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "data/fam_blender_census6_data.h"
#include "dino8/kernel/blender_census6.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq15.h"
#include "dino8/kernel/object_transform.h"
#include "dino8/kernel/outscape_anim.h"
#include "dino8/kernel/outscape_sq24_tex.h"
#include "dino8/kernel/render_math.h"
#include "dino8/kernel/render_nodes_sq17.h"
#include "dino8/kernel/vertex_weights.h"
#include "test_registry.h"

namespace fam_blender_censussix {
namespace bc = dino8::kernel::blendercensus6;
namespace rm = dino8::kernel::rendermath;
namespace os = dino8::kernel::outscape;
namespace dk = dino8::kernel;

bool Near(double got, double want, double tol) {
  if (got == want) return true;
  if (std::isinf(got) || std::isinf(want) || std::isnan(got) || std::isnan(want)) return false;  // an infinite or undefined value must match exactly
  return std::fabs(got - want) <= tol * std::max(1.0, std::fabs(want));
}
std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}
void Report(const char* group, const std::string& label, bool ok, const std::string& why = std::string()) {
  const std::string what = std::string(group) + ": " + label + (ok ? "" : " - " + why);
  d8test::Check(ok, what.c_str());
}
os::Channel MakeChannel(const ChanCase& c) {
  os::Channel ch;
  ch.keys = std::vector<os::Keyframe>(c.keys.size());  // exact size, so that a read past the last key is visible to a sanitizer run
  for (std::size_t i = 0; i < c.keys.size(); ++i) {
    ch.keys[i].time = c.keys[i][0];
    ch.keys[i].value = c.keys[i][1];
    ch.keys[i].interp = static_cast<os::KeyInterp>(static_cast<int>(c.keys[i][2]));
  }
  return ch;
}
bool InRange(const ChanCase& c, double t) { return !c.keys.empty() && t >= c.keys.front()[0] && t <= c.keys.back()[0]; }
template <class F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}
bool SamePoint(const dk::Point3d& got, const P3& want, double tol) { return Near(got.x, want[0], tol) && Near(got.y, want[1], tol) && Near(got.z, want[2], tol); }
bool SameVec(const rm::Vec3& got, const P3& want, double tol) { return Near(got.x, want[0], tol) && Near(got.y, want[1], tol) && Near(got.z, want[2], tol); }
bool Has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }
}  // namespace fam_blender_censussix

// D8-BLENDER-CENSUS-1972 (rewritten): the value of a channel between keys in the three modes.
D8_EXTRA_TEST(BlenderCensus6KeyInterpModes) {
  using namespace fam_blender_censussix;
  for (const ChanCase& c : kChan) {
    const os::Channel ch = MakeChannel(c);
    for (const auto& q : c.queries) {
      if (!InRange(c, q[0])) continue;
      const double got = os::EvaluateChannel(ch, q[0]);
      const std::string label = std::string(c.label) + " at time " + Num(q[0]);
      // clause: D8-BLENDER-CENSUS-1972 1
      // clause: D8-BLENDER-CENSUS-1972 2
      // clause: D8-BLENDER-CENSUS-1972 3
      // clause: D8-BLENDER-CENSUS-1972 4
      Report("channel value", label, Near(got, q[1], 1e-12), "got " + Num(got) + " wanted " + Num(q[1]));
      for (const auto& k : c.keys) {
        if (k[0] != q[0]) continue;
        // clause: D8-BLENDER-CENSUS-1972 5
        Report("value at a key time", label, got == k[1], "got " + Num(got) + " key " + Num(k[1]));
      }
    }
  }
}

// D8-BLENDER-CENSUS-1993 (rewritten): a channel holds its end values outside its keys.
D8_EXTRA_TEST(BlenderCensus6KeyHoldOutside) {
  using namespace fam_blender_censussix;
  for (const ChanCase& c : kChan) {
    const os::Channel ch = MakeChannel(c);
    for (const auto& q : c.queries) {
      const std::string label = std::string(c.label) + " at time " + Num(q[0]);
      if (c.keys.empty()) {
        // clause: D8-BLENDER-CENSUS-1993 2
        Report("empty channel value", label, os::EvaluateChannel(ch, q[0]) == 0.0, "not 0");
        // clause: D8-BLENDER-CENSUS-1993 3
        Report("empty channel slope", label, os::EvaluateChannelSlope(ch, q[0]) == 0.0, "not 0");
        continue;
      }
      const double first = c.keys.front()[1], last = c.keys.back()[1];
      if (q[0] < c.keys.front()[0]) {
        // clause: D8-BLENDER-CENSUS-1993 1
        Report("value before the first key", label, os::EvaluateChannel(ch, q[0]) == first, "got " + Num(os::EvaluateChannel(ch, q[0])) + " wanted " + Num(first));
        // clause: D8-BLENDER-CENSUS-1993 3
        Report("slope before the first key", label, os::EvaluateChannelSlope(ch, q[0]) == 0.0, "slope not 0");
      }
      if (q[0] > c.keys.back()[0]) {
        // clause: D8-BLENDER-CENSUS-1993 1
        Report("value after the last key", label, os::EvaluateChannel(ch, q[0]) == last, "got " + Num(os::EvaluateChannel(ch, q[0])) + " wanted " + Num(last));
        // clause: D8-BLENDER-CENSUS-1993 3
        Report("slope after the last key", label, os::EvaluateChannelSlope(ch, q[0]) == 0.0, "slope not 0");
      }
      if (c.keys.size() == 1) {
        // clause: D8-BLENDER-CENSUS-1993 2
        Report("one-key channel value", label, os::EvaluateChannel(ch, q[0]) == first, "not the key value");
        // clause: D8-BLENDER-CENSUS-1993 3
        Report("one-key channel slope", label, os::EvaluateChannelSlope(ch, q[0]) == 0.0, "slope not 0");
      }
    }
    if (!c.keys.empty()) {
      // clause: D8-BLENDER-CENSUS-1993 4
      Report("value at the first key time", c.label, os::EvaluateChannel(ch, c.keys.front()[0]) == c.keys.front()[1], "not the first value");
      // clause: D8-BLENDER-CENSUS-1993 4
      Report("value at the last key time", c.label, os::EvaluateChannel(ch, c.keys.back()[0]) == c.keys.back()[1], "not the last value");
    }
  }
}

// D8-BLENDER-CENSUS-1995 (rewritten): the key slope rule and the slope of the channel.
D8_EXTRA_TEST(BlenderCensus6KeySmoothSlopes) {
  using namespace fam_blender_censussix;
  for (const ChanCase& c : kChan) {
    const os::Channel ch = MakeChannel(c);
    for (std::size_t i = 0; i < c.keys.size(); ++i) {
      const double got = os::KeyTangent(ch, i);
      const std::string label = std::string(c.label) + " key " + std::to_string(i);
      if (c.keys.size() == 1) {
        // clause: D8-BLENDER-CENSUS-1995 2
        Report("lone key slope", label, got == 0.0, "got " + Num(got));
      } else if (i == 0 || i + 1 == c.keys.size()) {
        // clause: D8-BLENDER-CENSUS-1995 2
        Report("end key slope", label, Near(got, c.tangents[i], 1e-12), "got " + Num(got) + " wanted " + Num(c.tangents[i]));
      } else {
        // clause: D8-BLENDER-CENSUS-1995 1
        Report("inner key slope", label, Near(got, c.tangents[i], 1e-12), "got " + Num(got) + " wanted " + Num(c.tangents[i]));
      }
    }
    for (const auto& q : c.queries) {
      if (!InRange(c, q[0]) || c.keys.size() < 2) continue;
      const double got = os::EvaluateChannelSlope(ch, q[0]);
      const std::string label = std::string(c.label) + " at time " + Num(q[0]);
      // clause: D8-BLENDER-CENSUS-1995 3
      // clause: D8-BLENDER-CENSUS-1995 4
      Report("channel slope", label, Near(got, q[2], 1e-12), "got " + Num(got) + " wanted " + Num(q[2]));
    }
  }
}

// D8-BLENDER-CENSUS-1109 (rewritten): the default mode of an inserted key and the replacement rule.
D8_EXTRA_TEST(BlenderCensus6KeyInsertDefault) {
  using namespace fam_blender_censussix;
  for (const InsertCase& c : kInsert) {
    os::Channel ch;
    for (const auto& op : c.ops) {
      if (op[2] < 0) {
        os::InsertKey(ch, op[0], op[1]);
      } else {
        os::InsertKey(ch, op[0], op[1], static_cast<os::KeyInterp>(static_cast<int>(op[2])));
      }
    }
    // clause: D8-BLENDER-CENSUS-1109 4
    Report("key count", c.label, ch.keys.size() == c.want.size(), "got " + std::to_string(ch.keys.size()) + " keys");
    for (std::size_t i = 0; i < std::min(ch.keys.size(), c.want.size()); ++i) {
      const std::string label = std::string(c.label) + " key " + std::to_string(i);
      // clause: D8-BLENDER-CENSUS-1109 3
      Report("key time", label, ch.keys[i].time == c.want[i][0], "got " + Num(ch.keys[i].time) + " wanted " + Num(c.want[i][0]));
      // clause: D8-BLENDER-CENSUS-1109 4
      Report("key value", label, ch.keys[i].value == c.want[i][1], "got " + Num(ch.keys[i].value) + " wanted " + Num(c.want[i][1]));
      // clause: D8-BLENDER-CENSUS-1109 1
      // clause: D8-BLENDER-CENSUS-1109 2
      Report("key mode", label, static_cast<int>(ch.keys[i].interp) == static_cast<int>(c.want[i][2]), "got " + std::to_string(static_cast<int>(ch.keys[i].interp)) + " wanted " + Num(c.want[i][2]));
    }
    // clause: D8-BLENDER-CENSUS-1109 5
    if (std::string(c.label).find("one step") != std::string::npos) Report("two keys one step apart", c.label, ch.keys.size() == 2, "the keys were merged");
  }
}

// D8-BLENDER-CENSUS-1866 (rewritten): absolute shape keys at an evaluation time.
D8_EXTRA_TEST(BlenderCensus6ShapeKeysAbsolute) {
  using namespace fam_blender_censussix;
  for (const AbsCase& c : kAbs) {
    std::vector<std::vector<dk::Point3d>> keys;
    for (const auto& k : c.keys) {
      std::vector<dk::Point3d> pts;
      for (const P3& p : k) pts.push_back(dk::Point3d(p[0], p[1], p[2]));
      keys.push_back(pts);
    }
    const dk::KeyInterpolation mode = c.mode == 0 ? dk::KeyInterpolation::Linear : (c.mode == 1 ? dk::KeyInterpolation::CatmullRom : dk::KeyInterpolation::BSpline);
    if (!c.ok) {
      // clause: D8-BLENDER-CENSUS-1866 5
      Report("refusal", c.label, Throws([&] { (void)dk::EvaluateAbsoluteShapeKeys(keys, c.time, mode); }), "no std::invalid_argument");
      continue;
    }
    std::vector<dk::Point3d> got;
    try {
      got = dk::EvaluateAbsoluteShapeKeys(keys, c.time, mode);
    } catch (const std::exception& e) {
      Report("evaluation", c.label, false, std::string("threw ") + e.what());
      continue;
    }
    bool same = got.size() == c.want.size();
    for (std::size_t i = 0; same && i < got.size(); ++i) same = SamePoint(got[i], c.want[i], 1e-12);
    // clause: D8-BLENDER-CENSUS-1866 1
    // clause: D8-BLENDER-CENSUS-1866 2
    // clause: D8-BLENDER-CENSUS-1866 3
    // clause: D8-BLENDER-CENSUS-1866 4
    Report("evaluation", c.label, same, "points differ from the oracle");
  }
}

namespace fam_blender_censussix {
std::vector<dk::Point3d> RelEval(const RelCase& c, bool* threw) {
  std::vector<dk::Point3d> basis;
  for (const P3& p : c.basis) basis.push_back(dk::Point3d(p[0], p[1], p[2]));
  std::vector<dk::RelativeShapeKey> keys;
  for (const RelKey& k : c.keys) {
    dk::RelativeShapeKey key;
    for (const P3& p : k.points) key.points.push_back(dk::Point3d(p[0], p[1], p[2]));
    key.value = k.value;
    key.relative_to = k.relative_to;
    key.vertex_weights = k.weights;
    key.slider_min = k.smin;
    key.slider_max = k.smax;
    key.mute = k.mute;
    keys.push_back(key);
  }
  *threw = false;
  try {
    return dk::EvaluateRelativeShapeKeys(basis, keys);
  } catch (const std::invalid_argument&) {
    *threw = true;
  }
  return {};
}
}  // namespace fam_blender_censussix

// D8-BLENDER-CENSUS-1868 (rewritten): vertex weights masking a relative shape key.
D8_EXTRA_TEST(BlenderCensus6ShapeKeyWeights) {
  using namespace fam_blender_censussix;
  for (const RelCase& c : kRel) {
    bool threw = false;
    const std::vector<dk::Point3d> got = RelEval(c, &threw);
    if (!c.ok) {
      if (Has(c.label, "weights")) {
        // clause: D8-BLENDER-CENSUS-1868 3
        Report("weight list refusal", c.label, threw, "no std::invalid_argument");
      } else {
        Report("other refusal", c.label, threw, "no std::invalid_argument");
      }
      continue;
    }
    bool same = !threw && got.size() == c.want.size();
    for (std::size_t i = 0; same && i < got.size(); ++i) same = SamePoint(got[i], c.want[i], 1e-12);
    // clause: D8-BLENDER-CENSUS-1868 1
    // clause: D8-BLENDER-CENSUS-1868 2
    // clause: D8-BLENDER-CENSUS-1868 4
    Report("evaluation", c.label, same, threw ? "refused" : "points differ from the oracle");
  }
}

// D8-BLENDER-CENSUS-1869 (rewritten): the reference of a relative shape key.
D8_EXTRA_TEST(BlenderCensus6ShapeKeyReference) {
  using namespace fam_blender_censussix;
  for (const RelCase& c : kRel) {
    bool threw = false;
    const std::vector<dk::Point3d> got = RelEval(c, &threw);
    if (!c.ok) {
      if (Has(c.label, "reference index") || Has(c.label, "bad second key")) {
        // clause: D8-BLENDER-CENSUS-1869 4
        Report("reference index refusal", c.label, threw, "no std::invalid_argument");
      }
      continue;
    }
    bool same = !threw && got.size() == c.want.size();
    for (std::size_t i = 0; same && i < got.size(); ++i) same = SamePoint(got[i], c.want[i], 1e-12);
    // clause: D8-BLENDER-CENSUS-1869 1
    // clause: D8-BLENDER-CENSUS-1869 2
    // clause: D8-BLENDER-CENSUS-1869 3
    // clause: D8-BLENDER-CENSUS-1869 4
    // clause: D8-BLENDER-CENSUS-1869 5
    Report("evaluation", c.label, same, threw ? "refused" : "points differ from the oracle");
  }
}

// D8-BLENDER-CENSUS-1872 (rewritten): locked groups in normalise-all.
D8_EXTRA_TEST(BlenderCensus6VertexGroupLock) {
  using namespace fam_blender_censussix;
  for (const LockCase& c : kLock) {
    dk::VertexGroupSet set(static_cast<int>(c.verts.size()));
    for (int g = 0; g < c.groups; ++g) dk::AddVertexGroup(set, "g" + std::to_string(g));
    for (std::size_t v = 0; v < c.verts.size(); ++v)
      for (const auto& e : c.verts[v]) set.weights[v][static_cast<int>(e[0])] = static_cast<float>(e[1]);
    if (!c.ok) {
      // clause: D8-BLENDER-CENSUS-1872 5
      Report("refusal", c.label, Throws([&] { dk::NormalizeAllGroups(set, c.locked); }), "no std::invalid_argument");
      continue;
    }
    try {
      dk::NormalizeAllGroups(set, c.locked);
    } catch (const std::exception& e) {
      Report("normalise", c.label, false, std::string("threw ") + e.what());
      continue;
    }
    bool same = true;
    std::string why;
    for (std::size_t v = 0; v < c.want.size(); ++v) {
      // clause: D8-BLENDER-CENSUS-1872 3
      if (set.weights[v].size() != c.want[v].size()) {
        same = false;
        why = "membership of vertex " + std::to_string(v) + " changed";
        continue;
      }
      for (const auto& e : c.want[v]) {
        float w = 0.0f;
        const bool in = set.Weight(static_cast<int>(v), static_cast<int>(e[0]), w);
        if (!in || !Near(static_cast<double>(w), e[1], 2e-6)) {
          same = false;
          why = "vertex " + std::to_string(v) + " group " + Num(e[0]) + " got " + Num(static_cast<double>(w)) + " wanted " + Num(e[1]);
        }
      }
    }
    // clause: D8-BLENDER-CENSUS-1872 1
    // clause: D8-BLENDER-CENSUS-1872 2
    // clause: D8-BLENDER-CENSUS-1872 4
    Report("weights", c.label, same, why);
    if (std::string(c.label).find("accepted") != std::string::npos) {
      // clause: D8-BLENDER-CENSUS-1872 5
      Report("last group index accepted", c.label, same, why);
    }
  }
}

// D8-BLENDER-CENSUS-0532 (rewritten): inset of one face.
D8_EXTRA_TEST(BlenderCensus6InsetFace) {
  using namespace fam_blender_censussix;
  for (const InsetCase& c : kInset) {
    dk::Mesh mesh;
    for (const P3& p : c.verts) mesh.raw().m_V.Append(ON_3fPoint(static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])));
    for (const auto& f : c.faces) {
      ON_MeshFace face;
      for (int k = 0; k < 4; ++k) face.vi[k] = f[static_cast<std::size_t>(k)];
      mesh.raw().m_F.Append(face);
    }
    mesh.raw().m_V.SetCapacity(mesh.raw().m_V.Count());  // exact sizes, so that a read past the end is visible to a sanitizer run
    mesh.raw().m_F.SetCapacity(mesh.raw().m_F.Count());
    mesh.raw().ComputeFaceNormals();
    mesh.raw().ComputeVertexNormals();
    const int before_v = mesh.raw().m_V.Count();
    if (!c.ok) {
      const bool threw = Throws([&] { (void)mesh.InsetFace(c.face, c.distance, c.depth); });
      if (Has(c.label, "face index")) {
        // clause: D8-BLENDER-CENSUS-0532 4
        Report("refused index", c.label, threw, "no std::invalid_argument");
      } else if (Has(c.label, "distance not") || Has(c.label, "distance 0") || Has(c.label, "negative distance") || Has(c.label, "infinite distance") || Has(c.label, "depth")) {
        // clause: D8-BLENDER-CENSUS-0532 4
        Report("refused number", c.label, threw, "no std::invalid_argument");
      } else if (Has(c.label, "concave") || Has(c.label, "reflex corner")) {
        // clause: D8-BLENDER-CENSUS-0532 6
        Report("refused concave quad", c.label, threw, "no std::invalid_argument");
      } else if (Has(c.label, "thin triangle")) {
        // clause: D8-BLENDER-CENSUS-0532 7
        Report("refused folded corner", c.label, threw, "no std::invalid_argument");
      } else {
        // clause: D8-BLENDER-CENSUS-0532 5
        Report("refused collapse", c.label, threw, "no std::invalid_argument");
      }
      continue;
    }
    dk::Mesh got;
    try {
      got = mesh.InsetFace(c.face, c.distance, c.depth);
    } catch (const std::exception& e) {
      Report("inset", c.label, false, std::string("threw ") + e.what());
      continue;
    }
    const std::size_t n = c.want_new.size();
    const ON_Mesh& r = got.raw();
    bool faces_same = r.m_F.Count() == static_cast<int>(c.want_faces.size());
    for (int i = 0; faces_same && i < r.m_F.Count(); ++i)
      for (int k = 0; k < 4; ++k) faces_same = faces_same && r.m_F[i].vi[k] == c.want_faces[static_cast<std::size_t>(i)][static_cast<std::size_t>(k)];
    // clause: D8-BLENDER-CENSUS-0532 1
    Report("vertex count", c.label, r.m_V.Count() == before_v + static_cast<int>(n), "got " + std::to_string(r.m_V.Count()));
    bool old_same = r.m_V.Count() >= before_v;
    for (int i = 0; old_same && i < before_v; ++i) old_same = r.m_V[i].x == static_cast<float>(c.verts[static_cast<std::size_t>(i)][0]) && r.m_V[i].y == static_cast<float>(c.verts[static_cast<std::size_t>(i)][1]) && r.m_V[i].z == static_cast<float>(c.verts[static_cast<std::size_t>(i)][2]);
    // clause: D8-BLENDER-CENSUS-0532 1
    Report("old vertices", c.label, old_same, "an original vertex changed");
    bool new_same = r.m_V.Count() == before_v + static_cast<int>(n);
    for (std::size_t i = 0; new_same && i < n; ++i) {
      const ON_3fPoint& q = r.m_V[before_v + static_cast<int>(i)];
      new_same = Near(q.x, c.want_new[i][0], 2e-6) && Near(q.y, c.want_new[i][1], 2e-6) && Near(q.z, c.want_new[i][2], 2e-6);
    }
    // clause: D8-BLENDER-CENSUS-0532 2
    // clause: D8-BLENDER-CENSUS-0532 3
    Report("new corners", c.label, new_same, "a corner differs from the oracle");
    if (Has(c.label, "just below") || Has(c.label, "just thick") || Has(c.label, "reflex corner far")) {
      // clause: D8-BLENDER-CENSUS-0532 5
      // clause: D8-BLENDER-CENSUS-0532 6
      // clause: D8-BLENDER-CENSUS-0532 7
      Report("accepted near a limit", c.label, new_same && faces_same, "limit case differs from the oracle");
    }
    // clause: D8-BLENDER-CENSUS-0532 1
    Report("face list", c.label, faces_same, "the face list differs");
    // clause: D8-BLENDER-CENSUS-0532 8
    Report("stored normals dropped", c.label, mesh.raw().m_FN.Count() > 0 && mesh.raw().m_N.Count() > 0 && r.m_N.Count() == 0 && r.m_FN.Count() == 0, "the result still holds normals or the input had none");
    if (c.depth == 0.0) {
      const dk::Mesh again = mesh.InsetFace(c.face, c.distance);
      bool equal = again.raw().m_V.Count() == r.m_V.Count();
      for (int i = 0; equal && i < r.m_V.Count(); ++i) equal = again.raw().m_V[i].x == r.m_V[i].x && again.raw().m_V[i].y == r.m_V[i].y && again.raw().m_V[i].z == r.m_V[i].z;
      // clause: D8-BLENDER-CENSUS-0532 3
      Report("default depth is 0", c.label, equal, "the two-argument call differs from depth 0");
    }
  }
}

// D8-BLENDER-CENSUS-0462 (rewritten): ten blend formulas of the compositor mix.
D8_EXTRA_TEST(BlenderCensus6MixCompositor) {
  using namespace fam_blender_censussix;
  for (const MixCase& c : kMix) {
    const rm::MixBlend mode = static_cast<rm::MixBlend>(c.mode);
    const rm::Rgb a{c.a[0], c.a[1], c.a[2]}, b{c.b[0], c.b[1], c.b[2]};
    const rm::Rgb got = c.clamp ? rm::MixColors(mode, c.fac, a, b, true) : rm::MixColors(mode, c.fac, a, b);
    const bool same = Near(got.r, c.want[0], 1e-12) && Near(got.g, c.want[1], 1e-12) && Near(got.b, c.want[2], 1e-12);
    const std::string why = "got " + Num(got.r) + "," + Num(got.g) + "," + Num(got.b) + " wanted " + Num(c.want[0]) + "," + Num(c.want[1]) + "," + Num(c.want[2]);
    // clause: D8-BLENDER-CENSUS-0462 1
    Report("blend", c.label, same, why);
    if (Has(c.label, "overlay at") || Has(c.label, "overlay just")) {
      // clause: D8-BLENDER-CENSUS-0462 2
      Report("overlay branch", c.label, same, why);
    }
    if (Has(c.label, "divide by 0") || Has(c.label, "only the red divisor")) {
      // clause: D8-BLENDER-CENSUS-0462 3
      Report("divide by zero", c.label, same, why);
    }
    // clause: D8-BLENDER-CENSUS-0462 4
    Report("clamp option", c.label, same, why);
  }
}

// D8-BLENDER-CENSUS-0484 (rewritten): the colour of the checker pattern.
D8_EXTRA_TEST(BlenderCensus6CheckerPattern) {
  using namespace fam_blender_censussix;
  const os::Rgb3 first{0.2, 0.4, 0.6}, second{0.8, 0.1, 0.3};
  for (const CheckCase& c : kCheck) {
    const os::Rgb3 got = os::CheckerColour(c.u, c.v, c.ru, c.rv, first, second);
    const os::Rgb3& want = c.first ? first : second;
    const bool same = got.r == want.r && got.g == want.g && got.b == want.b;
    // clause: D8-BLENDER-CENSUS-0484 1
    Report("checker colour", c.label, same, std::string("got the ") + (c.first ? "second" : "first") + " colour");
    if (Has(c.label, "edge")) {
      // clause: D8-BLENDER-CENSUS-0484 2
      Report("cell edge", c.label, same, "wrong side of the edge");
    }
    if (Has(c.label, "negative") || Has(c.label, "far") || Has(c.label, "both")) {
      // clause: D8-BLENDER-CENSUS-0484 3
      Report("negative or far", c.label, same, "pattern does not continue");
    }
    if (Has(c.label, "repeat 0") || Has(c.label, "negative repeat") || Has(c.label, "repeat -1")) {
      // clause: D8-BLENDER-CENSUS-0484 4
      Report("small counts", c.label, same, "a count below 1 was not treated as 1");
    }
  }
}

// D8-BLENDER-CENSUS-0466 and 0470 (rewritten): combining and separating the components of a vector.
D8_EXTRA_TEST(BlenderCensus6XyzCombineSeparate) {
  using namespace fam_blender_censussix;
  for (const VecCase& c : kVec) {
    const rm::Vec3 v = rm::CombineXyz(c.v[0], c.v[1], c.v[2]);
    const std::string label = Num(c.v[0]) + "," + Num(c.v[1]) + "," + Num(c.v[2]);
    // clause: D8-BLENDER-CENSUS-0466 1
    Report("combine", label, v.x == c.v[0] && v.y == c.v[1] && v.z == c.v[2], "components differ");
    double x = -1.0, y = -2.0, z = -3.0;
    rm::SeparateXyz(rm::Vec3{c.v[0], c.v[1], c.v[2]}, &x, &y, &z);
    // clause: D8-BLENDER-CENSUS-0470 1
    Report("separate", label, x == c.v[0] && y == c.v[1] && z == c.v[2], "components differ");
    double rx = 0.0, ry = 0.0, rz = 0.0;
    rm::SeparateXyz(v, &rx, &ry, &rz);
    const rm::Vec3 back = rm::CombineXyz(rx, ry, rz);
    // clause: D8-BLENDER-CENSUS-0470 1
    Report("round trip", label, back.x == c.v[0] && back.y == c.v[1] && back.z == c.v[2], "round trip differs");
  }
}

// D8-BLENDER-CENSUS-0497 and 0500 (rewritten): combining and separating the four channels of a colour.
D8_EXTRA_TEST(BlenderCensus6RgbaCombineSeparate) {
  using namespace fam_blender_censussix;
  for (const auto& c : kRgba) {
    const std::string label = Num(c[0]) + "," + Num(c[1]) + "," + Num(c[2]) + "," + Num(c[3]);
    const bc::Rgba col = bc::CombineRgba(c[0], c[1], c[2], c[3]);
    // clause: D8-BLENDER-CENSUS-0497 1
    Report("combine", label, col.r == c[0] && col.g == c[1] && col.b == c[2] && col.a == c[3], "channels differ");
    const bc::Rgba opaque = bc::CombineRgba(c[0], c[1], c[2]);
    // clause: D8-BLENDER-CENSUS-0497 1
    Report("combine without alpha", label, opaque.r == c[0] && opaque.g == c[1] && opaque.b == c[2] && opaque.a == 1.0, "alpha is not 1 or channels differ");
    double r = -9.0, g = -9.0, b = -9.0, a = -9.0;
    bc::SeparateRgba(bc::Rgba{c[0], c[1], c[2], c[3]}, &r, &g, &b, &a);
    // clause: D8-BLENDER-CENSUS-0500 1
    Report("separate", label, r == c[0] && g == c[1] && b == c[2] && a == c[3], "channels differ");
  }
}

// D8-BLENDER-CENSUS-0485 (rewritten): the distance of a point from the origin.
D8_EXTRA_TEST(BlenderCensus6TextureDistance) {
  using namespace fam_blender_censussix;
  for (const VecCase& c : kVec) {
    const double got = rm::Length(rm::Vec3{c.v[0], c.v[1], c.v[2]});
    const std::string label = Num(c.v[0]) + "," + Num(c.v[1]) + "," + Num(c.v[2]);
    // clause: D8-BLENDER-CENSUS-0485 1
    Report("distance", label, Near(got, c.length, 1e-14), "got " + Num(got) + " wanted " + Num(c.length));
  }
}

namespace fam_blender_censussix {
std::vector<bc::CurvePoint> Pts(const std::vector<std::array<double, 2>>& p) {
  std::vector<bc::CurvePoint> out;
  for (const auto& e : p) out.push_back(bc::CurvePoint{e[0], e[1]});
  return out;
}
}  // namespace fam_blender_censussix

// D8-BLENDER-CENSUS-0482 and 0464 (rewritten): piecewise-linear curves.
D8_EXTRA_TEST(BlenderCensus6CurveShape) {
  using namespace fam_blender_censussix;
  for (const CurveCase& c : kCurve) {
    const std::vector<bc::CurvePoint> pts = Pts(c.pts);
    for (const auto& q : c.queries) {
      const double got = bc::CurveValue(pts, q[0]);
      const std::string label = std::string(c.label) + " at " + Num(q[0]);
      // clause: D8-BLENDER-CENSUS-0482 3
      // clause: D8-BLENDER-CENSUS-0464 3
      Report("curve value", label, Near(got, q[1], 1e-12), "got " + Num(got) + " wanted " + Num(q[1]));
      if (Has(c.label, "steep") || Has(c.label, "three") || Has(c.label, "four") || Has(c.label, "two")) {
        // clause: D8-BLENDER-CENSUS-0482 4
        Report("straight lines", label, Near(got, q[1], 1e-12), "got " + Num(got) + " wanted " + Num(q[1]));
      }
    }
  }
  for (const BadCurve& c : kBadCurve) {
    const std::vector<bc::CurvePoint> pts = Pts(c.pts);
    // clause: D8-BLENDER-CENSUS-0482 5
    // clause: D8-BLENDER-CENSUS-0464 4
    Report("refused curve", c.label, Throws([&] { (void)bc::CurveValue(pts, 0.5); }), "no std::invalid_argument");
  }
}

// D8-BLENDER-CENSUS-0482 (rewritten): colour curves.
D8_EXTRA_TEST(BlenderCensus6RgbCurves) {
  using namespace fam_blender_censussix;
  for (const RgbCurveCase& c : kRgbCurve) {
    bc::RgbCurves curves;
    curves.combined = Pts(c.comb);
    curves.red = Pts(c.r);
    curves.green = Pts(c.g);
    curves.blue = Pts(c.b);
    const rm::Rgb got = bc::ApplyRgbCurves(curves, rm::Rgb{c.col[0], c.col[1], c.col[2]}, c.fac);
    const bool same = Near(got.r, c.want[0], 1e-12) && Near(got.g, c.want[1], 1e-12) && Near(got.b, c.want[2], 1e-12);
    const std::string why = "got " + Num(got.r) + "," + Num(got.g) + "," + Num(got.b) + " wanted " + Num(c.want[0]) + "," + Num(c.want[1]) + "," + Num(c.want[2]);
    // clause: D8-BLENDER-CENSUS-0482 1
    Report("curved colour", c.label, same, why);
    // clause: D8-BLENDER-CENSUS-0482 2
    Report("mixing factor", c.label, same, why);
  }
}

// D8-BLENDER-CENSUS-0464 (rewritten): vector curves.
D8_EXTRA_TEST(BlenderCensus6VectorCurves) {
  using namespace fam_blender_censussix;
  for (const VecCurveCase& c : kVecCurve) {
    bc::VectorCurves curves;
    curves.x = Pts(c.x);
    curves.y = Pts(c.y);
    curves.z = Pts(c.z);
    const rm::Vec3 got = bc::ApplyVectorCurves(curves, rm::Vec3{c.v[0], c.v[1], c.v[2]}, c.fac);
    const bool same = Near(got.x, c.want[0], 1e-12) && Near(got.y, c.want[1], 1e-12) && Near(got.z, c.want[2], 1e-12);
    const std::string why = "got " + Num(got.x) + "," + Num(got.y) + "," + Num(got.z) + " wanted " + Num(c.want[0]) + "," + Num(c.want[1]) + "," + Num(c.want[2]);
    // clause: D8-BLENDER-CENSUS-0464 1
    Report("curved vector", c.label, same, why);
    // clause: D8-BLENDER-CENSUS-0464 2
    Report("mixing factor", c.label, same, why);
  }
}

// D8-BLENDER-CENSUS-0503 (rewritten): offset of texture coordinates.
D8_EXTRA_TEST(BlenderCensus6CoordTranslate) {
  using namespace fam_blender_censussix;
  for (const CoordCase& c : kTranslate) {
    const rm::Vec3 got = bc::TranslateCoords(rm::Vec3{c.p[0], c.p[1], c.p[2]}, rm::Vec3{c.arg[0], c.arg[1], c.arg[2]});
    // clause: D8-BLENDER-CENSUS-0503 1
    Report("offset", Num(c.p[0]) + "," + Num(c.p[1]) + "," + Num(c.p[2]) + " + " + Num(c.arg[0]) + "," + Num(c.arg[1]) + "," + Num(c.arg[2]), SameVec(got, c.want, 1e-13), "point differs");
  }
}

// D8-BLENDER-CENSUS-0502 (rewritten): scale of texture coordinates.
D8_EXTRA_TEST(BlenderCensus6CoordScale) {
  using namespace fam_blender_censussix;
  for (const CoordCase& c : kScale) {
    const rm::Vec3 got = bc::ScaleCoords(rm::Vec3{c.p[0], c.p[1], c.p[2]}, rm::Vec3{c.arg[0], c.arg[1], c.arg[2]});
    // clause: D8-BLENDER-CENSUS-0502 1
    Report("scale", Num(c.p[0]) + "," + Num(c.p[1]) + "," + Num(c.p[2]) + " x " + Num(c.arg[0]) + "," + Num(c.arg[1]) + "," + Num(c.arg[2]), SameVec(got, c.want, 1e-13), "point differs");
  }
}

// D8-BLENDER-CENSUS-0501 (rewritten): turn of texture coordinates about Z.
D8_EXTRA_TEST(BlenderCensus6CoordRotate) {
  using namespace fam_blender_censussix;
  for (const RotCase& c : kRotate) {
    const rm::Vec3 got = bc::RotateCoordsZ(rm::Vec3{c.p[0], c.p[1], c.p[2]}, c.angle);
    // clause: D8-BLENDER-CENSUS-0501 1
    Report("turn", Num(c.p[0]) + "," + Num(c.p[1]) + "," + Num(c.p[2]) + " by " + Num(c.angle), SameVec(got, c.want, 1e-13), "point differs");
  }
}

namespace fam_blender_censussix {
std::vector<dk::Point3d> ToPoints(const std::vector<P3>& p) {
  std::vector<dk::Point3d> out(p.size());  // exact size, so that a read past the end is visible to a sanitizer run
  for (std::size_t i = 0; i < p.size(); ++i) out[i] = dk::Point3d(p[i][0], p[i][1], p[i][2]);
  return out;
}
}  // namespace fam_blender_censussix

// D8-BLENDER-CENSUS-1793 (rewritten): the median point of a point set.
D8_EXTRA_TEST(BlenderCensus6SnapMedian) {
  using namespace fam_blender_censussix;
  for (const CenterCase& c : kCenter) {
    const dk::Point3d got = dk::MedianCenter(ToPoints(c.pts));
    // clause: D8-BLENDER-CENSUS-1793 1
    // clause: D8-BLENDER-CENSUS-1793 2
    Report("median point", c.label, SamePoint(got, c.median, 1e-13), "got " + Num(got.x) + "," + Num(got.y) + "," + Num(got.z));
  }
  // clause: D8-BLENDER-CENSUS-1793 3
  Report("empty set", "median of no points", Throws([] { (void)dk::MedianCenter(std::vector<dk::Point3d>()); }), "no std::invalid_argument");
}

// D8-BLENDER-CENSUS-1792 (rewritten): the bounding-box centre of a point set.
D8_EXTRA_TEST(BlenderCensus6SnapCenter) {
  using namespace fam_blender_censussix;
  for (const CenterCase& c : kCenter) {
    const dk::Point3d got = dk::BoundsCenter(ToPoints(c.pts));
    // clause: D8-BLENDER-CENSUS-1792 1
    // clause: D8-BLENDER-CENSUS-1792 2
    Report("centre", c.label, SamePoint(got, c.bounds, 1e-13), "got " + Num(got.x) + "," + Num(got.y) + "," + Num(got.z));
  }
  // clause: D8-BLENDER-CENSUS-1792 3
  Report("empty set", "centre of no points", Throws([] { (void)dk::BoundsCenter(std::vector<dk::Point3d>()); }), "no std::invalid_argument");
}

// D8-BLENDER-CENSUS-1853 (rewritten): alignment shifts along one axis.
D8_EXTRA_TEST(BlenderCensus6AlignObjects) {
  using namespace fam_blender_censussix;
  for (const AlignCase& c : kAlign) {
    std::vector<bc::Interval> items(c.items.size());  // exact size, so that a read past the end is visible to a sanitizer run
    for (std::size_t i = 0; i < c.items.size(); ++i) items[i] = bc::Interval{c.items[i][0], c.items[i][1]};
    const bc::AlignSide side = c.side == 0 ? bc::AlignSide::Negative : (c.side == 1 ? bc::AlignSide::Center : bc::AlignSide::Positive);
    const bc::AlignTarget target = c.target == 0 ? bc::AlignTarget::Selection : (c.target == 1 ? bc::AlignTarget::Active : bc::AlignTarget::Cursor);
    if (!c.ok) {
      // clause: D8-BLENDER-CENSUS-1853 5
      Report("refusal", c.label, Throws([&] { (void)bc::AlignShifts(items, side, target, static_cast<std::size_t>(c.active), c.cursor); }), "no std::invalid_argument");
      continue;
    }
    std::vector<double> got;
    try {
      got = bc::AlignShifts(items, side, target, static_cast<std::size_t>(c.active), c.cursor);
    } catch (const std::exception& e) {
      Report("alignment", c.label, false, std::string("threw ") + e.what());
      continue;
    }
    bool same = got.size() == c.want.size();
    for (std::size_t i = 0; same && i < got.size(); ++i) same = Near(got[i], c.want[i], 1e-13);
    const std::string why = "shifts differ from the oracle";
    if (c.target == 0) {
      // clause: D8-BLENDER-CENSUS-1853 1
      Report("selection target", c.label, same, why);
    }
    if (c.target == 1) {
      // clause: D8-BLENDER-CENSUS-1853 2
      Report("active target", c.label, same, why);
      // clause: D8-BLENDER-CENSUS-1853 2
      Report("active object does not move", c.label, same && got[static_cast<std::size_t>(c.active)] == 0.0, "the active object moved");
    }
    if (c.target == 2) {
      // clause: D8-BLENDER-CENSUS-1853 3
      Report("cursor target", c.label, same, why);
    }
    if (Has(c.label, "not used")) {
      // clause: D8-BLENDER-CENSUS-1853 4
      Report("unused arguments", c.label, same, why);
    }
  }
}
