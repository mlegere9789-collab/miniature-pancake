// Shared checks of the render and animation settings family: one function per clause group, each looping over the cases of one Register row.
// Expected values are in data/fam_renderanim2_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/renderanim2_sq30.h"
#include "fam_harness.h"
#include "fam_renderanim2_types.h"
#include "test_registry.h"

namespace fam_renderanim2 {

namespace ra = dino8::kernel::renderanim2;

using Nums = std::vector<double>;

inline std::vector<ra::Marker> DecodeMarkers(const Nums& v) {
  std::vector<ra::Marker> out;
  for (std::size_t i = 0; i + 1 < v.size(); i += 2) out.push_back(ra::Marker{static_cast<int>(v[i]), v[i + 1] != 0.0});
  return out;
}
inline Nums EncodeMarkers(const std::vector<ra::Marker>& ms) {
  Nums out;
  for (const ra::Marker& m : ms) {
    out.push_back(m.frame);
    out.push_back(m.selected ? 1.0 : 0.0);
  }
  return out;
}
inline std::vector<ra::Key> DecodeKeys(const Nums& v) {
  std::vector<ra::Key> out;
  for (std::size_t i = 0; i + 5 < v.size(); i += 6)
    out.push_back(ra::Key{v[i], v[i + 1], static_cast<int>(v[i + 2]), static_cast<int>(v[i + 3]), static_cast<int>(v[i + 4]), v[i + 5] != 0.0});
  return out;
}
inline Nums EncodeKeys(const std::vector<ra::Key>& ks) {
  Nums out;
  for (const ra::Key& k : ks) {
    const double d[6] = {k.frame, k.value, static_cast<double>(k.interpolation), static_cast<double>(k.easing), static_cast<double>(k.type), k.selected ? 1.0 : 0.0};
    out.insert(out.end(), d, d + 6);
  }
  return out;
}
inline std::vector<ra::Strip> DecodeStrips(const Nums& v) {
  std::vector<ra::Strip> out;
  for (std::size_t i = 0; i + 6 < v.size(); i += 7) out.push_back(ra::Strip{v[i], v[i + 1], v[i + 2], v[i + 3], v[i + 4], v[i + 5], v[i + 6] != 0.0});
  return out;
}
inline Nums EncodeStrips(const std::vector<ra::Strip>& ss) {
  Nums out;
  for (const ra::Strip& s : ss) {
    const double d[7] = {s.start, s.end, s.action_start, s.action_end, s.scale, s.repeat, s.selected ? 1.0 : 0.0};
    out.insert(out.end(), d, d + 7);
  }
  return out;
}
inline Nums EncodePreview(const ra::PreviewRange& p) { return Nums{static_cast<double>(p.start), static_cast<double>(p.end), p.on ? 1.0 : 0.0}; }

// Runs the operation of a case; the numbers of its result go to `out`.
inline void Execute(const Case& c, Nums& out) {
  const Nums& p = c.prm;
  auto I = [&p](std::size_t i) { return static_cast<int>(p.at(i)); };
  auto B = [&p](std::size_t i) { return p.at(i) != 0.0; };
  auto frames = [&c]() {
    std::vector<int> f;
    for (double d : c.in) f.push_back(static_cast<int>(d));
    return f;
  };
  switch (c.kind) {
    case 0: out = {static_cast<double>(ra::FrameOffset(I(0), I(1)))}; return;
    case 1: out = {static_cast<double>(ra::JumpTimeByDelta(I(0), p.at(1), I(2), p.at(3)))}; return;
    case 2: out = {static_cast<double>(ra::JumpToEndpoint(I(0), I(1), ra::PreviewRange{I(3), I(4), B(2)}, B(5)))}; return;
    case 3: {
      const ra::StepResult r = ra::AnimationStep(I(0), I(1), I(2), I(3), B(4));
      out = {static_cast<double>(r.frame), r.playing ? 1.0 : 0.0};
      return;
    }
    case 4: {
      const ra::SubFrame r = ra::ChangeFrame(p.at(0), B(1));
      out = {static_cast<double>(r.frame), r.sub};
      return;
    }
    case 5:
    case 6: {
      const ra::FrameRange in{I(0), I(1), I(2)};
      const ra::FrameRange r = c.kind == 5 ? ra::SetEndFrame(in) : ra::SetStartFrame(in);
      out = {static_cast<double>(r.start), static_cast<double>(r.end), static_cast<double>(r.current)};
      return;
    }
    case 7: out = EncodePreview(ra::SetPreviewRange(I(0), I(1))); return;
    case 8: out = EncodePreview(ra::ClearPreviewRange(I(0), I(1))); return;
    case 9: out = {ra::JumpToKeyframe(p.at(0), c.in, B(1))}; return;
    case 10: out = {static_cast<double>(ra::JumpToMarker(I(0), frames(), B(1)))}; return;
    case 11: out = {static_cast<double>(ra::JumpToSelectedMean(c.in))}; return;
    case 12: out = EncodeMarkers(ra::SelectMarkersAround(DecodeMarkers(c.in), I(0), B(1), B(2))); return;
    case 13: out = EncodeMarkers(ra::MoveSelectedMarkers(DecodeMarkers(c.in), I(0))); return;
    case 14: out = EncodeMarkers(ra::DuplicateSelectedMarkers(DecodeMarkers(c.in))); return;
    case 15: out = EncodeKeys(ra::SetSelectedInterpolation(DecodeKeys(c.in), I(0))); return;
    case 16: out = EncodeKeys(ra::SetSelectedEasing(DecodeKeys(c.in), I(0))); return;
    case 17: out = EncodeKeys(ra::SetSelectedType(DecodeKeys(c.in), I(0))); return;
    case 18: out = EncodeKeys(ra::MirrorSelectedKeys(DecodeKeys(c.in), I(0), p.at(1))); return;
    case 19: out = EncodeKeys(ra::DeleteSelectedKeys(DecodeKeys(c.in))); return;
    case 20: out = EncodeKeys(ra::DuplicateSelectedKeys(DecodeKeys(c.in))); return;
    case 21: out = EncodePreview(ra::PreviewRangeFromKeys(DecodeKeys(c.in))); return;
    case 22: out = EncodeStrips({ra::SyncActionLength(DecodeStrips(c.in).at(0), p.at(0), p.at(1))}); return;
    case 23: out = EncodeStrips({ra::ApplyScale(DecodeStrips(c.in).at(0))}); return;
    case 24: out = EncodeStrips({ra::ClearScale(DecodeStrips(c.in).at(0))}); return;
    case 25: out = EncodeStrips(ra::SnapStrips(DecodeStrips(c.in))); return;
    case 26: out = EncodeStrips(ra::SplitStrip(DecodeStrips(c.in).at(0), p.at(0))); return;
    case 27: out = EncodeStrips(ra::SwapStrips(DecodeStrips(c.in).at(0), DecodeStrips(c.aux).at(0))); return;
    case 28: out = EncodePreview(ra::PreviewRangeFromStrips(DecodeStrips(c.in))); return;
    case 29: {
      const ra::Dimensions d = ra::SwapDimensions(ra::Dimensions{static_cast<int>(c.in.at(0)), static_cast<int>(c.in.at(1)), c.in.at(2), c.in.at(3)});
      out = {static_cast<double>(d.x), static_cast<double>(d.y), d.aspect_x, d.aspect_y};
      return;
    }
    default: throw std::logic_error("unknown operation kind in the table");
  }
}

// Empty when the result matches the expectation, otherwise names the first difference.
inline std::string Differs(const Case& c, const Nums& got) {
  char buf[200];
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
      Execute(c, out);
      diff = Differs(c, out);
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
      Execute(c, out);
    } catch (const std::invalid_argument&) {
      refused = true;
    } catch (...) {
    }
    const std::string name = famh::Where(row, c.label, "refused with an invalid-argument error");
    d8test::Check(refused, name.c_str());
  }
}

}  // namespace fam_renderanim2
