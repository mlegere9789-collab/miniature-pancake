// Shared checks of the rig mathematics family: one function per clause group, each looping over the cases of one Register row.
// Expected values are in data/fam_rigmath_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/rigmath_sq31.h"
#include "fam_harness.h"
#include "fam_rigmath_types.h"
#include "test_registry.h"

namespace fam_rigmath {

namespace rm = dino8::kernel::rigmath31;

using Nums = std::vector<double>;

inline void Append(Nums& out, const double* p, std::size_t n) { out.insert(out.end(), p, p + n); }

inline std::vector<rm::Bone> DecodeBones(const Nums& v) {
  std::vector<rm::Bone> out;
  for (std::size_t i = 0; i + 7 < v.size(); i += 8) {
    rm::Bone b;
    b.head = {{v[i], v[i + 1], v[i + 2]}};
    b.tail = {{v[i + 3], v[i + 4], v[i + 5]}};
    b.roll = v[i + 6];
    b.selected = v[i + 7] != 0.0;
    out.push_back(b);
  }
  return out;
}
inline Nums EncodeBones(const std::vector<rm::Bone>& bs) {
  Nums out;
  for (const rm::Bone& b : bs) {
    const double d[8] = {b.head[0], b.head[1], b.head[2], b.tail[0], b.tail[1], b.tail[2], b.roll, b.selected ? 1.0 : 0.0};
    Append(out, d, 8);
  }
  return out;
}
inline rm::Channels DecodeChannels(const Nums& v, std::size_t at) {
  rm::Channels c;
  c.loc = {{v.at(at), v.at(at + 1), v.at(at + 2)}};
  c.rot = {{v.at(at + 3), v.at(at + 4), v.at(at + 5), v.at(at + 6)}};
  c.scale = {{v.at(at + 7), v.at(at + 8), v.at(at + 9)}};
  return c;
}
inline void EncodeChannels(const rm::Channels& c, Nums& out) {
  Append(out, c.loc.data(), 3);
  Append(out, c.rot.data(), 4);
  Append(out, c.scale.data(), 3);
}
inline std::vector<rm::Channels> DecodePose(const Nums& v) {
  std::vector<rm::Channels> out;
  for (std::size_t i = 0; i + 9 < v.size(); i += 10) out.push_back(DecodeChannels(v, i));
  return out;
}
inline std::vector<rm::RestBone> DecodeRest(const Nums& v) {
  std::vector<rm::RestBone> out;
  for (std::size_t i = 0; i + 7 < v.size(); i += 8) {
    rm::RestBone b;
    b.head = {{v[i], v[i + 1], v[i + 2]}};
    b.tail = {{v[i + 3], v[i + 4], v[i + 5]}};
    b.roll = v[i + 6];
    b.parent = static_cast<int>(v[i + 7]);
    out.push_back(b);
  }
  return out;
}
inline std::vector<rm::KeyPoint> DecodeKeys(const Nums& v) {
  std::vector<rm::KeyPoint> out;
  for (std::size_t i = 0; i + 2 < v.size(); i += 3) out.push_back(rm::KeyPoint{v[i], v[i + 1], v[i + 2] != 0.0});
  return out;
}
inline Nums EncodeKeys(const std::vector<rm::KeyPoint>& ks) {
  Nums out;
  for (const rm::KeyPoint& k : ks) {
    const double d[3] = {k.x, k.y, k.selected ? 1.0 : 0.0};
    Append(out, d, 3);
  }
  return out;
}
inline std::vector<std::vector<rm::Span>> DecodeTracks(const Nums& v) {
  std::vector<std::vector<rm::Span>> out;
  if (v.empty()) return out;
  std::size_t p = 1;
  for (int t = 0; t < static_cast<int>(v.at(0)); ++t) {
    std::vector<rm::Span> spans;
    const int m = static_cast<int>(v.at(p++));
    for (int i = 0; i < m; ++i, p += 2) spans.push_back(rm::Span{v.at(p), v.at(p + 1)});
    out.push_back(spans);
  }
  return out;
}

// Runs the operation of a case; the numbers of its result go to `out`, the text of a naming operation to `text`.
inline void Execute(const Case& c, Nums& out, std::string& text) {
  const Nums& p = c.prm;
  auto V3 = [](const Nums& v, std::size_t at) { return rm::V3{{v.at(at), v.at(at + 1), v.at(at + 2)}}; };
  switch (c.kind) {
    case 0: {
      rm::Rotation in;
      in.mode = static_cast<int>(p.at(0));
      in.v = {{c.in.at(0), c.in.at(1), c.in.at(2), c.in.at(3)}};
      const rm::Rotation r = rm::ConvertRotation(in, static_cast<int>(p.at(1)));
      out.assign(r.v.begin(), r.v.end());
      out.push_back(static_cast<double>(r.mode));
      return;
    }
    case 1: out = {rm::CalculateRoll(V3(c.in, 0), V3(c.in, 3), V3(p, 0))}; return;
    case 2: out = EncodeBones(rm::ClearRoll(DecodeBones(c.in), p.at(0))); return;
    case 3: out = EncodeBones(rm::SubdivideBone(DecodeBones(c.in).at(0), static_cast<int>(p.at(0)))); return;
    case 4: out = EncodeBones({rm::SwitchDirection(DecodeBones(c.in).at(0))}); return;
    case 5: out = EncodeBones({rm::SymmetrizeBone(DecodeBones(c.in).at(0))}); return;
    case 6: text = rm::AutoSideName(c.name, p.at(0)); return;
    case 7: out = EncodeBones({rm::ConnectChild(DecodeBones(c.in).at(0), DecodeBones(c.aux).at(0), p.at(0) != 0.0)}); return;
    case 8: out = EncodeBones({rm::FillBetween(V3(c.in, 0), V3(c.in, 3))}); return;
    case 9: {
      std::vector<rm::PoseBone> bones;
      for (std::size_t i = 0; i + 10 < c.in.size(); i += 11) {
        rm::PoseBone b;
        b.c = DecodeChannels(c.in, i);
        b.selected = c.in.at(i + 10) != 0.0;
        bones.push_back(b);
      }
      for (const rm::PoseBone& b : rm::ClearPoseTransforms(bones)) {
        EncodeChannels(b.c, out);
        out.push_back(b.selected ? 1.0 : 0.0);
      }
      return;
    }
    case 10: EncodeChannels(rm::PoseBreakdown(DecodeChannels(c.in, 0), DecodeChannels(c.aux, 0), p.at(0)), out); return;
    case 11: EncodeChannels(rm::BlendWithRest(DecodeChannels(c.in, 0), p.at(0)), out); return;
    case 12: EncodeChannels(rm::BlendToNeighbor(DecodeChannels(c.in, 0), DecodeChannels(c.aux, 0), DecodeChannels(c.aux, 10), p.at(0)), out); return;
    case 13: EncodeChannels(rm::PushPose(DecodeChannels(c.in, 0), DecodeChannels(c.aux, 0), DecodeChannels(c.aux, 10), p.at(0), p.at(1), p.at(2), p.at(3)), out); return;
    case 14: EncodeChannels(rm::RelaxPose(DecodeChannels(c.in, 0), DecodeChannels(c.aux, 0), DecodeChannels(c.aux, 10), p.at(0), p.at(1), p.at(2), p.at(3)), out); return;
    case 15: {
      rm::M4 w;
      for (std::size_t i = 0; i < 16; ++i) w[i] = p.at(1 + i);
      EncodeChannels(rm::ApplyVisualTransform(DecodeRest(c.in), DecodePose(c.aux), static_cast<std::size_t>(p.at(0)), w), out);
      return;
    }
    case 16: out = EncodeKeys(rm::SmoothKeys(DecodeKeys(c.in), p.at(0))); return;
    case 17: out = EncodeKeys(rm::BlendKeysToNeighbor(DecodeKeys(c.in), p.at(0))); return;
    case 18: out = EncodeKeys(rm::BakeKeys(DecodeKeys(c.in), p.at(0), p.at(1), p.at(2))); return;
    case 19: {
      const rm::StripPlacement s = rm::PlaceActionStrip(DecodeTracks(c.in), p.at(0), p.at(1), p.at(2));
      out = {static_cast<double>(s.track), s.start, s.end};
      return;
    }
    case 20: {
      const rm::Span s = rm::TransitionBetween(rm::Span{c.in.at(0), c.in.at(1)}, rm::Span{c.in.at(2), c.in.at(3)});
      out = {s.start, s.end};
      return;
    }
    case 21: {
      const rm::M4 m = rm::PoseMatrix(DecodeRest(c.in), DecodePose(c.aux), static_cast<std::size_t>(p.at(0)));
      out.assign(m.begin(), m.end());
      return;
    }
    default: throw std::logic_error("unknown operation kind in the table");
  }
}

// Empty when the result matches the expectation, otherwise names the first difference.
inline std::string Differs(const Case& c, const Nums& got, const std::string& text) {
  char buf[240];
  if (c.kind == 6) {
    if (text == c.name_exp) return std::string();
    std::snprintf(buf, sizeof buf, ": got \"%s\", want \"%s\"", text.c_str(), c.name_exp);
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
      std::string text;
      Execute(c, out, text);
      diff = Differs(c, out, text);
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
      std::string text;
      Execute(c, out, text);
    } catch (const std::invalid_argument&) {
      refused = true;
    } catch (...) {
    }
    const std::string name = famh::Where(row, c.label, "refused with an invalid-argument error");
    d8test::Check(refused, name.c_str());
  }
}

}  // namespace fam_rigmath
