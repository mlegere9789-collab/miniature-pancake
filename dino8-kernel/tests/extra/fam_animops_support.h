// Shared checks of the animation operations family: one function per clause group, each looping over the cases of one Register row.
// Expected values are in data/fam_animops_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/animops_sq29.h"
#include "fam_animops_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_animops {

namespace ao = dino8::kernel::animops29;

using Nums = std::vector<double>;

inline ao::Key DecodeKey(const Nums& v, std::size_t& p) {
  ao::Key k;
  k.x = v.at(p);
  k.y = v.at(p + 1);
  k.lx = v.at(p + 2);
  k.ly = v.at(p + 3);
  k.rx = v.at(p + 4);
  k.ry = v.at(p + 5);
  k.interp = static_cast<int>(v.at(p + 6));
  k.easing = static_cast<int>(v.at(p + 7));
  k.left_type = static_cast<int>(v.at(p + 8));
  k.right_type = static_cast<int>(v.at(p + 9));
  k.selected = v.at(p + 10) != 0.0;
  p += 11;
  return k;
}
inline void EncodeKey(const ao::Key& k, Nums& out) {
  const double d[11] = {k.x, k.y, k.lx, k.ly, k.rx, k.ry, static_cast<double>(k.interp), static_cast<double>(k.easing), static_cast<double>(k.left_type), static_cast<double>(k.right_type), k.selected ? 1.0 : 0.0};
  out.insert(out.end(), d, d + 11);
}
inline ao::Curve DecodeCurve(const Nums& v, std::size_t& p) {
  ao::Curve c;
  c.selected = v.at(p) != 0.0;
  c.extrapolation = static_cast<int>(v.at(p + 1));
  const std::size_t n = static_cast<std::size_t>(v.at(p + 2));
  p += 3;
  for (std::size_t i = 0; i < n; ++i) c.keys.push_back(DecodeKey(v, p));
  return c;
}
inline void EncodeCurve(const ao::Curve& c, Nums& out) {
  out.push_back(c.selected ? 1.0 : 0.0);
  out.push_back(static_cast<double>(c.extrapolation));
  out.push_back(static_cast<double>(c.keys.size()));
  for (const ao::Key& k : c.keys) EncodeKey(k, out);
}
inline std::vector<ao::Curve> DecodeCurves(const Nums& v) {
  std::vector<ao::Curve> out;
  std::size_t p = 1;
  const std::size_t n = static_cast<std::size_t>(v.at(0));
  for (std::size_t i = 0; i < n; ++i) out.push_back(DecodeCurve(v, p));
  return out;
}
inline Nums EncodeCurves(const std::vector<ao::Curve>& cs) {
  Nums out{static_cast<double>(cs.size())};
  for (const ao::Curve& c : cs) EncodeCurve(c, out);
  return out;
}
inline std::vector<ao::Key> DecodeKeys(const Nums& v) {
  std::vector<ao::Key> out;
  std::size_t p = 1;
  const std::size_t n = static_cast<std::size_t>(v.at(0));
  for (std::size_t i = 0; i < n; ++i) out.push_back(DecodeKey(v, p));
  return out;
}

inline std::vector<ao::PoseBone> DecodeBones(const Nums& v) {
  std::vector<ao::PoseBone> out;
  const std::size_t n = static_cast<std::size_t>(v.at(0));
  for (std::size_t i = 0; i < n; ++i) {
    const double* d = &v.at(1 + 46 * i);
    ao::PoseBone b;
    b.parent = static_cast<int>(d[0]);
    for (std::size_t j = 0; j < 16; ++j) b.rest[j] = d[1 + j];
    for (std::size_t j = 0; j < 3; ++j) b.loc[j] = d[17 + j];
    for (std::size_t j = 0; j < 4; ++j) b.quat[j] = d[20 + j];
    for (std::size_t j = 0; j < 3; ++j) b.euler[j] = d[24 + j];
    for (std::size_t j = 0; j < 4; ++j) b.axis_angle[j] = d[27 + j];
    b.rotation_mode = static_cast<int>(d[31]);
    for (std::size_t j = 0; j < 3; ++j) b.scale[j] = d[32 + j];
    b.selected = d[35] != 0.0;
    for (std::size_t j = 0; j < 3; ++j) b.lock_loc[j] = d[36 + j] != 0.0;
    for (std::size_t j = 0; j < 4; ++j) b.lock_rot[j] = d[39 + j] != 0.0;
    for (std::size_t j = 0; j < 3; ++j) b.lock_scale[j] = d[43 + j] != 0.0;
    out.push_back(b);
  }
  return out;
}
inline Nums EncodeBones(const std::vector<ao::PoseBone>& bs) {
  Nums out{static_cast<double>(bs.size())};
  for (const ao::PoseBone& b : bs) {
    out.push_back(b.parent);
    out.insert(out.end(), b.rest.begin(), b.rest.end());
    out.insert(out.end(), b.loc.begin(), b.loc.end());
    out.insert(out.end(), b.quat.begin(), b.quat.end());
    out.insert(out.end(), b.euler.begin(), b.euler.end());
    out.insert(out.end(), b.axis_angle.begin(), b.axis_angle.end());
    out.push_back(b.rotation_mode);
    out.insert(out.end(), b.scale.begin(), b.scale.end());
    out.push_back(b.selected ? 1.0 : 0.0);
    for (bool l : b.lock_loc) out.push_back(l ? 1.0 : 0.0);
    for (bool l : b.lock_rot) out.push_back(l ? 1.0 : 0.0);
    for (bool l : b.lock_scale) out.push_back(l ? 1.0 : 0.0);
  }
  return out;
}

inline std::vector<ao::Channel> DecodeChannels(const Nums& v) {
  std::vector<ao::Channel> out;
  const std::size_t n = static_cast<std::size_t>(v.at(0));
  for (std::size_t i = 0; i < n; ++i) {
    ao::Channel c;
    c.id = static_cast<int>(v.at(1 + 4 * i));
    c.kind = static_cast<int>(v.at(2 + 4 * i));
    c.group = static_cast<int>(v.at(3 + 4 * i));
    c.selected = v.at(4 + 4 * i) != 0.0;
    out.push_back(c);
  }
  return out;
}
inline Nums EncodeChannels(const std::vector<ao::Channel>& cs) {
  Nums out{static_cast<double>(cs.size())};
  for (const ao::Channel& c : cs) {
    out.push_back(c.id);
    out.push_back(c.kind);
    out.push_back(c.group);
    out.push_back(c.selected ? 1.0 : 0.0);
  }
  return out;
}

inline Nums Frames(const Nums& prm, std::size_t from, const ao::Curve& c) {
  Nums out;
  for (std::size_t i = from; i < prm.size(); ++i) out.push_back(ao::EvaluateCurve(c, prm[i]));
  return out;
}

// Runs the operation of a case; numbers go to `out`, names to `names`.
inline void Execute(const Case& c, Nums& out, std::vector<std::string>& names) {
  const Nums& p = c.prm;
  auto I = [&p](std::size_t i) { return static_cast<int>(p.at(i)); };
  auto curve = [&c]() {
    std::size_t at = 0;
    return DecodeCurve(c.in, at);
  };
  switch (c.kind) {
    case 0: out = Frames(p, 0, curve()); return;
    case 1: EncodeCurve(ao::SetInterpolation(curve(), I(0)), out); return;
    case 2: out = Frames(p, 1, ao::SetInterpolation(curve(), I(0))); return;
    case 3: EncodeCurve(ao::SetEasing(curve(), I(0)), out); return;
    case 4: out = Frames(p, 1, ao::SetEasing(curve(), I(0))); return;
    case 5:
      for (std::size_t i = 2; i < p.size(); ++i) out.push_back(ao::Ease(I(0), I(1), p[i]));
      return;
    case 6: out = EncodeCurves(ao::SetExtrapolation(DecodeCurves(c.in), I(0))); return;
    case 7: EncodeCurve(ao::SetHandleType(curve(), I(0), I(1)), out); return;
    case 8: EncodeCurve(ao::CleanKeys(curve(), p.at(0)), out); return;
    case 9: EncodeCurve(ao::DecimateKeys(curve(), p.at(0)), out); return;
    case 10: EncodeCurve(ao::GaussianSmooth(curve(), p.at(0), I(1)), out); return;
    case 11: out = ao::KeysToSamples(curve(), I(0), I(1)); return;
    case 12: EncodeCurve(ao::SamplesToKeys(static_cast<int>(c.in.at(0)), Nums(c.in.begin() + 1, c.in.end())), out); return;
    case 13: EncodeCurve(ao::EqualizeHandles(curve(), I(0), p.at(1)), out); return;
    case 14: EncodeCurve(ao::MirrorKeys(curve(), I(0), p.at(1)), out); return;
    case 15: EncodeCurve(ao::TimeOffsetKeys(curve(), p.at(0)), out); return;
    case 16: EncodeCurve(ao::PushPullKeys(curve(), p.at(0)), out); return;
    case 17: EncodeCurve(ao::ScaleKeysAboutAverage(curve(), p.at(0)), out); return;
    case 18: EncodeCurve(ao::ScaleKeysFromNeighbor(curve(), p.at(0), I(1)), out); return;
    case 19: EncodeCurve(ao::BreakdownKeys(curve(), p.at(0)), out); return;
    case 20: EncodeCurve(ao::BlendKeysToDefault(curve(), p.at(0), p.at(1)), out); return;
    case 21: out = EncodeCurves(ao::DeleteSelectedKeys(DecodeCurves(c.in))); return;
    case 22: out = EncodeCurves(ao::InsertKeysAtFrame(DecodeCurves(c.in), p.at(0))); return;
    case 23: {
      const std::vector<ao::Key> keys = ao::CopySelectedKeys(curve());
      out.push_back(static_cast<double>(keys.size()));
      for (const ao::Key& k : keys) EncodeKey(k, out);
      return;
    }
    case 24: EncodeCurve(ao::PasteKeys(curve(), DecodeKeys(c.aux), p.at(0), I(1), I(2)), out); return;
    case 25: EncodeCurve(ao::EulerDiscontinuityFilter(curve()), out); return;
    case 26: out = EncodeBones(ao::ClearPoseLocation(DecodeBones(c.in))); return;
    case 27: out = EncodeBones(ao::ClearPoseRotation(DecodeBones(c.in))); return;
    case 28: out = EncodeBones(ao::ClearPoseScale(DecodeBones(c.in))); return;
    case 29: out = EncodeBones(ao::FlipQuaternions(DecodeBones(c.in))); return;
    case 30: out = EncodeBones(ao::ApplyPoseAsRest(DecodeBones(c.in))); return;
    case 31: names.push_back(ao::FlipName(c.strs.at(0))); return;
    case 32: out = EncodeChannels(ao::MoveChannels(DecodeChannels(c.in), I(0))); return;
    case 33: out = EncodeChannels(ao::DeleteChannels(DecodeChannels(c.in))); return;
    default: throw std::logic_error("unknown operation kind in the table");
  }
}

// Empty when the result matches the expectation, otherwise names the first difference.
inline std::string Differs(const Case& c, const Nums& got, const std::vector<std::string>& names) {
  char buf[200];
  if (names != c.expstrs) {
    std::snprintf(buf, sizeof buf, ": got name \"%s\", want \"%s\"", names.empty() ? "" : names[0].c_str(), c.expstrs.empty() ? "" : c.expstrs[0].c_str());
    return buf;
  }
  if (got.size() != c.exp.size()) {
    std::snprintf(buf, sizeof buf, ": %zu numbers returned, want %zu", got.size(), c.exp.size());
    return buf;
  }
  for (std::size_t i = 0; i < got.size(); ++i) {
    if (!(std::fabs(got[i] - c.exp[i]) <= c.tol)) {
      std::snprintf(buf, sizeof buf, ": number %zu got %.17g, want %.17g, tolerance %g", i, got[i], c.exp[i], c.tol);
      return buf;
    }
  }
  return std::string();
}

inline void CheckGroup(const char* row, const std::vector<Case>& cases, int group, const char* what) {
  for (const Case& c : cases) {
    if (c.group != group) continue;
    std::string diff;
    try {
      Nums out;
      std::vector<std::string> names;
      Execute(c, out, names);
      diff = Differs(c, out, names);
    } catch (const std::exception& e) {
      diff = std::string(": threw ") + e.what();
    }
    const std::string name = famh::Where(row, c.label, what) + diff;
    d8test::Check(diff.empty(), name.c_str());
  }
}

inline void CheckMain(const char* row, const std::vector<Case>& cases) { CheckGroup(row, cases, 1, "result equals the closed form"); }
inline void CheckEdge(const char* row, const std::vector<Case>& cases) { CheckGroup(row, cases, 2, "edge case result equals the closed form"); }

inline void CheckRefused(const char* row, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    if (c.group != 4) continue;
    bool refused = false;
    try {
      Nums out;
      std::vector<std::string> names;
      Execute(c, out, names);
    } catch (const std::invalid_argument&) {
      refused = true;
    } catch (...) {
    }
    const std::string name = famh::Where(row, c.label, "refused with an invalid-argument error");
    d8test::Check(refused, name.c_str());
  }
}

}  // namespace fam_animops
