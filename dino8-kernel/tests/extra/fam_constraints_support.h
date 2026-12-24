// Shared checks of the constraints family: one function per clause, each looping over the cases of one Register row.
// Expected values are in data/fam_constraints_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstdio>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/constraints_sq29.h"
#include "fam_constraints_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace famcn {

namespace cn = dino8::kernel::cons29;

inline cn::Vec3 V3(const std::vector<double>& v, std::size_t at) { return cn::Vec3{v[at], v[at + 1], v[at + 2]}; }
inline cn::Pose ToPose(const std::vector<double>& v) {
  cn::Pose p;
  p.loc = V3(v, 0);
  p.euler = V3(v, 3);
  p.scale = V3(v, 6);
  return p;
}
inline cn::Mat4 ToMat(const std::vector<double>& v) {
  cn::Mat4 m;
  for (int i = 0; i < 16; ++i) m.m[i] = v[static_cast<std::size_t>(i)];
  return m;
}

// Decodes the option numbers of a case in the order the generator writes them.
inline cn::Solved Run(const Case& c) {
  const cn::Pose owner = ToPose(c.owner);
  const cn::Pose target = ToPose(c.target);
  cn::Gate g;
  g.influence = c.influence;
  g.enabled = c.enabled != 0;
  const std::vector<double>& p = c.prm;
  auto b = [&p](std::size_t i) { return p[i] != 0.0; };
  switch (c.kind) {
    case 0: {
      cn::CopyLocationOptions o;
      for (std::size_t i = 0; i < 3; ++i) {
        o.use[i] = b(i);
        o.invert[i] = b(3 + i);
      }
      o.offset = b(6);
      return cn::CopyLocation(owner, target, o, g);
    }
    case 1: {
      cn::CopyRotationOptions o;
      for (std::size_t i = 0; i < 3; ++i) {
        o.use[i] = b(i);
        o.invert[i] = b(3 + i);
      }
      o.mode = static_cast<int>(p[6]);
      return cn::CopyRotation(owner, target, o, g);
    }
    case 2: {
      cn::CopyScaleOptions o;
      for (std::size_t i = 0; i < 3; ++i) o.use[i] = b(i);
      o.power = p[3];
      o.multiply = b(4);
      return cn::CopyScale(owner, target, o, g);
    }
    case 3:
      return cn::CopyTransforms(owner, target, g);
    case 4:
    case 5:
    case 6: {
      cn::Limits l;
      for (std::size_t i = 0; i < 3; ++i) {
        l.use_min[i] = b(i);
        l.use_max[i] = b(3 + i);
      }
      l.lo = V3(p, 6);
      l.hi = V3(p, 9);
      return c.kind == 4 ? cn::LimitLocation(owner, l, g) : (c.kind == 5 ? cn::LimitRotation(owner, l, g) : cn::LimitScale(owner, l, g));
    }
    case 7: {
      cn::LimitDistanceOptions o;
      o.distance = p[0];
      o.mode = static_cast<int>(p[1]);
      return cn::LimitDistance(owner, target, o, g);
    }
    case 8: {
      cn::TrackToOptions o;
      o.track = static_cast<int>(p[0]);
      o.up = static_cast<int>(p[1]);
      return cn::TrackTo(owner, target, o, g);
    }
    case 9:
      return cn::DampedTrack(owner, target, static_cast<int>(p[0]), g);
    case 10: {
      cn::LockedTrackOptions o;
      o.track = static_cast<int>(p[0]);
      o.lock = static_cast<int>(p[1]);
      return cn::LockedTrack(owner, target, o, g);
    }
    case 11: {
      cn::FloorOptions o;
      o.axis = static_cast<int>(p[0]);
      o.offset = p[1];
      return cn::Floor(owner, target, o, g);
    }
    case 12: {
      cn::StretchToOptions o;
      o.rest_length = p[0];
      o.volume = static_cast<int>(p[1]);
      return cn::StretchTo(owner, target, o, g);
    }
    case 13: {
      cn::MaintainVolumeOptions o;
      o.free_axis = static_cast<int>(p[0]);
      o.volume = p[1];
      return cn::MaintainVolume(owner, o, g);
    }
    case 14:
      return cn::ChildOf(owner, ToMat(c.tmat), ToMat(c.inv), g);
    case 15: {
      cn::TransformationOptions o;
      o.source = static_cast<int>(p[0]);
      o.dest = static_cast<int>(p[1]);
      o.mode = static_cast<int>(p[2]);
      for (std::size_t i = 0; i < 3; ++i) {
        o.map[i] = b(3 + i);
        o.from_axis[i] = static_cast<int>(p[6 + i]);
        o.from_lo[i] = p[9 + i];
        o.from_hi[i] = p[12 + i];
        o.to_lo[i] = p[15 + i];
        o.to_hi[i] = p[18 + i];
      }
      return cn::Transformation(owner, target, o, g);
    }
    case 16: {
      cn::ClampToOptions o;
      o.axis = static_cast<int>(p[0]);
      o.cyclic = b(1);
      std::vector<cn::Vec3> poly;
      for (std::size_t i = 0; i + 2 < c.poly.size(); i += 3) poly.push_back(V3(c.poly, i));
      return cn::ClampTo(owner, poly, o, g);
    }
    default:
      throw std::logic_error("unknown constraint kind in the table");
  }
}

// Empty when the solved pose matches the expected 15 numbers within the case's tolerance, otherwise names the first component that does not.
inline std::string Differs(const cn::Solved& s, const Case& c) {
  const double got[15] = {s.loc.x,    s.loc.y,    s.loc.z,    s.rot.m[0], s.rot.m[1], s.rot.m[2], s.rot.m[3], s.rot.m[4],
                          s.rot.m[5], s.rot.m[6], s.rot.m[7], s.rot.m[8], s.scale.x,  s.scale.y,  s.scale.z};
  static const char* const names[15] = {"loc.x", "loc.y", "loc.z", "rot[0]", "rot[1]", "rot[2]", "rot[3]", "rot[4]", "rot[5]", "rot[6]", "rot[7]", "rot[8]", "scale.x", "scale.y", "scale.z"};
  for (std::size_t i = 0; i < 15; ++i) {
    if (!(std::fabs(got[i] - c.exp[i]) <= c.tol)) {
      char buf[160];
      std::snprintf(buf, sizeof buf, ": %s got %.17g, want %.17g, tolerance %g", names[i], got[i], c.exp[i], c.tol);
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
      diff = Differs(Run(c), c);
    } catch (const std::exception& e) {
      diff = std::string(": threw ") + e.what();
    }
    const std::string name = famh::Where(row, c.label, what) + diff;
    d8test::Check(diff.empty(), name.c_str());
  }
}

inline void CheckFull(const char* row, const std::vector<Case>& cases) { CheckGroup(row, cases, 1, "result pose at influence 1"); }
inline void CheckPartial(const char* row, const std::vector<Case>& cases) { CheckGroup(row, cases, 2, "blended result pose"); }
inline void CheckOff(const char* row, const std::vector<Case>& cases) { CheckGroup(row, cases, 3, "unconstrained pose"); }

inline void CheckRefused(const char* row, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    if (c.group != 4) continue;
    bool refused = false;
    try {
      Run(c);
    } catch (const std::invalid_argument&) {
      refused = true;
    } catch (...) {
    }
    const std::string name = famh::Where(row, c.label, "refused with an invalid-argument error");
    d8test::Check(refused, name.c_str());
  }
}

// Set-inverse cases: the matrix equals the expected inverse (16 numbers) or the call is refused.
inline void CheckSetInverse(const char* row, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    if (c.group != 5) continue;
    std::string diff;
    bool refused = false;
    try {
      const cn::Mat4 m = cn::SetInverse(ToMat(c.tmat));
      for (std::size_t i = 0; i < 16 && diff.empty(); ++i) {
        if (!(std::fabs(m.m[i] - c.exp[i]) <= c.tol)) {
          char buf[120];
          std::snprintf(buf, sizeof buf, ": element %zu got %.17g, want %.17g, tolerance %g", i, m.m[i], c.exp[i], c.tol);
          diff = buf;
        }
      }
    } catch (const std::invalid_argument&) {
      refused = true;
    } catch (...) {
      diff = ": threw another exception";
    }
    const bool ok = c.throws != 0 ? refused : (!refused && diff.empty());
    const std::string name = famh::Where(row, c.label, "matrix inverse") + (ok ? "" : (refused ? ": refused" : diff));
    d8test::Check(ok, name.c_str());
  }
}

}  // namespace famcn
