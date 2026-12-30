// Shared checks of the enscape family: one runner per Register row (unpacking one table case into a call of the code under test and flattening the result into numbers)
// and one comparison of the result with the oracle's. Expected values are in data/fam_enscape_data.h (Python oracle); nothing here computes an expectation from the code
// under test.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq29.h"
#include "fam_enscape_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_enscape {

namespace os = dino8::kernel::outscape;
using Runner = std::vector<double> (*)(const Case&);
using Vec = std::vector<double>;

inline os::Pt3 P3(const Vec& v, std::size_t at) { return {v.at(at), v.at(at + 1), v.at(at + 2)}; }
inline std::vector<os::Rgb3> Colours(const Vec& v) {
  std::vector<os::Rgb3> r;
  for (std::size_t i = 0; i + 2 < v.size(); i += 3) r.push_back({v[i], v[i + 1], v[i + 2]});
  return r;
}
inline void Put(Vec* out, const os::Rgb3& c) {
  out->push_back(c.r);
  out->push_back(c.g);
  out->push_back(c.b);
}
inline Vec Flat(const std::vector<os::Rgb3>& v) {
  Vec r;
  for (const os::Rgb3& c : v) Put(&r, c);
  return r;
}
inline os::ModelUnit UnitOf(double index) {
  static const os::ModelUnit units[8] = {os::ModelUnit::Millimetre, os::ModelUnit::Centimetre, os::ModelUnit::Metre, os::ModelUnit::Kilometre,
                                         os::ModelUnit::Inch,       os::ModelUnit::Foot,       os::ModelUnit::Yard,  os::ModelUnit::Mile};
  return units[static_cast<int>(index)];
}
inline int IndexOfUnit(os::ModelUnit u) {
  for (int i = 0; i < 8; ++i)
    if (UnitOf(i) == u) return i;
  return -1;
}

// ---- decal pass (rows 0601, 0610, 0617) ------------------------------------------------------------------------------------
inline Vec RunDecal(const Case& c) {
  os::DecalFrame f;
  f.centre = P3(c.a, 0);
  f.right = P3(c.a, 3);
  f.up = P3(c.a, 6);
  f.dir = P3(c.a, 9);
  f.width = c.a.at(12);
  f.height = c.a.at(13);
  f.depth = c.a.at(14);
  os::DecalImage img;
  img.width = static_cast<int>(c.b.at(0));
  img.height = static_cast<int>(c.b.at(1));
  for (std::size_t i = 2; i + 3 < c.b.size(); i += 4) {
    img.colour.push_back({c.b[i], c.b[i + 1], c.b[i + 2]});
    img.alpha.push_back(c.b[i + 3]);
  }
  if (c.p.size() > 3 && c.p[3] > 0.0 && !img.alpha.empty()) img.alpha.resize(img.alpha.size() - static_cast<std::size_t>(c.p[3]));
  if (c.p.size() > 4 && c.p[4] > 0.0 && !img.colour.empty()) img.colour.resize(img.colour.size() - static_cast<std::size_t>(c.p[4]));
  // a negative count makes the plane longer than width x height by that many entries
  if (c.p.size() > 3 && c.p[3] < 0.0 && !img.alpha.empty()) img.alpha.resize(img.alpha.size() + static_cast<std::size_t>(-c.p[3]), 0.5);
  if (c.p.size() > 4 && c.p[4] < 0.0 && !img.colour.empty()) img.colour.resize(img.colour.size() + static_cast<std::size_t>(-c.p[4]), os::Rgb3{0.5, 0.5, 0.5});
  std::vector<os::DecalPixel> buf;
  for (std::size_t i = 0; i + 6 < c.d.size(); i += 7) {
    os::DecalPixel px;
    px.position = P3(c.d, i);
    px.normal = P3(c.d, i + 3);
    px.covered = c.d[i + 6] != 0.0;
    buf.push_back(px);
  }
  os::DecalPassSettings s;
  s.opacity = c.p.at(0);
  s.filter = c.p.at(1) != 0.0 ? os::DecalFilter::Bilinear : os::DecalFilter::Nearest;
  s.fadeCos = c.p.at(2);
  return Flat(os::DecalPass(Colours(c.c), buf, f, img, s));
}
inline Vec Run0601(const Case& c) { return RunDecal(c); }
inline Vec Run0610(const Case& c) { return RunDecal(c); }
inline Vec Run0617(const Case& c) { return RunDecal(c); }

inline Vec Run0611(const Case& c) {
  const os::DecalSize s = os::DecalSizeFromTypedLengths(static_cast<int>(c.p.at(0)), static_cast<int>(c.p.at(1)), c.p.at(2), c.p.at(3), UnitOf(c.p.at(4)));
  return {s.width, s.height};
}

// ---- host units (row 0603) ---------------------------------------------------------------------------------------------------
inline Vec Run0603(const Case& c) {
  if (c.group == 1) {
    os::ModelUnit u = os::ModelUnit::Metre;
    const bool ok = os::ParseModelUnitName(c.s, &u);
    return {ok ? 1.0 : 0.0, ok ? static_cast<double>(IndexOfUnit(u)) : -1.0};
  }
  const os::ModelUnit unit = UnitOf(c.p.at(0));
  os::HostMaterialLengths m;
  m.tileWidth = c.a.at(0);
  m.tileHeight = c.a.at(1);
  m.offsetU = c.a.at(2);
  m.offsetV = c.a.at(3);
  m.bevelRadius = c.a.at(4);
  m.reliefHeight = c.a.at(5);
  m.rotationDeg = c.a.at(6);
  os::HostSoundSource s;
  s.position = P3(c.b, 0);
  s.nearDistance = c.b.at(3);
  s.farDistance = c.b.at(4);
  s.levelDb = c.b.at(5);
  const os::HostMaterialLengths mm = os::HostToMetres(m, unit);
  const os::HostSoundSource sm = os::HostToMetres(s, unit);
  return {mm.tileWidth, mm.tileHeight, mm.offsetU, mm.offsetV, mm.bevelRadius, mm.reliefHeight, mm.rotationDeg, sm.position.x, sm.position.y, sm.position.z, sm.nearDistance, sm.farDistance, sm.levelDb};
}

// ---- photometric (rows 0606, 0607) --------------------------------------------------------------------------------------------
inline os::IesProfile ProfileOf(const Case& c) {
  os::IesProfile p;
  p.ok = c.p.at(0) != 0.0;
  p.unitsType = static_cast<int>(c.p.at(1));
  p.width = c.p.at(2);
  p.length = c.p.at(3);
  p.height = c.p.at(4);
  p.photometricType = 1;
  p.vAngles = c.a;
  p.hAngles = c.b;
  p.candela = c.c;
  return p;
}
inline Vec Run0606(const Case& c) {
  const os::IesProfile p = ProfileOf(c);
  const os::OpeningMetres m = os::IesOpeningMetres(p);
  Vec out{m.width, m.length, m.height, os::IesOpeningArea(p)};
  for (std::size_t i = 0; i + 1 < c.d.size(); i += 2) out.push_back(os::IesOpeningLuminance(p, c.d[i], c.d[i + 1]));
  return out;
}
inline Vec Run0607(const Case& c) {
  const os::IesProfile p = ProfileOf(c);
  const os::LampPose pose = os::LampPoseFromYawPitchRoll(c.p.at(5), c.p.at(6), c.p.at(7));
  Vec out;
  for (std::size_t i = 0; i + 2 < c.d.size(); i += 3) out.push_back(os::IesCandelaTowardWorld(p, pose, P3(c.d, i)));
  return out;
}

// ---- haze, shaft, metering ------------------------------------------------------------------------------------------------------
inline Vec Run0608(const Case& c) {
  os::HazeSettings s;
  s.enabled = c.p.at(0) != 0.0;
  s.visibilityMetres = c.p.at(1);
  s.density = c.p.at(2);
  s.air = {c.p.at(3), c.p.at(4), c.p.at(5)};
  return Flat(os::ApplyDepthHaze(Colours(c.a), c.b, s));
}
inline Vec Run0620(const Case& c) {
  const Vec& p = c.p;
  os::FogMedium fog;
  fog.sigmaS = p.at(0);
  fog.sigmaT = p.at(1);
  fog.g = p.at(2);
  os::SlitWall w;
  w.point = P3(p, 3);
  w.wallNormal = P3(p, 6);
  w.slitCentre = P3(p, 9);
  w.slitAxis = P3(p, 12);
  w.halfWidth = p.at(15);
  return {os::MarchShaftRadiance(fog, w, P3(p, 16), p.at(19), P3(p, 20), P3(p, 23), p.at(26), static_cast<int>(p.at(27)), p.at(28))};
}
inline Vec Run1804(const Case& c) {
  if (c.group == 1 || c.group == 2)
    return Flat(os::LampLitFloorFrame(static_cast<int>(c.p.at(0)), static_cast<int>(c.p.at(1)), c.p.at(2), c.p.at(3), c.p.at(4), c.p.at(5)));
  if (c.group == 3) {
    const os::MeteredFrame m = c.p.at(0) == -12345.0 ? os::AutoExposeFrame(Colours(c.a)) : os::AutoExposeFrame(Colours(c.a), c.p.at(0));
    Vec out{m.logAverage, m.scale};
    for (const os::Rgb3& px : m.exposed) Put(&out, px);
    return out;
  }
  // night and daylit frames: the mean display value Reinhard(luminance) of each metered frame, and the two scales
  const os::MeteredFrame n = os::AutoExposeFrame(os::LampLitFloorFrame(5, 4, 0.5, c.p.at(0), 2.5, 0.5));
  const os::MeteredFrame d = os::AutoExposeFrame(os::LampLitFloorFrame(5, 4, 0.5, c.p.at(1), 2.5, 0.5));
  auto mean = [](const os::MeteredFrame& m) {
    double t = 0.0;
    for (const os::Rgb3& px : m.exposed) t += os::ToneReinhard(os::Rec709Luminance(px));
    return t / static_cast<double>(m.exposed.size());
  };
  return {mean(n), mean(d), n.scale, d.scale, mean(d) - mean(n), n.scale > d.scale ? 1.0 : 0.0};
}

// ---- textures and shading --------------------------------------------------------------------------------------------------------
inline Vec Run1807(const Case& c) {
  os::TexTransform t;
  t.rotationDeg = c.p.at(4);
  t.flipU = c.p.at(5) != 0.0;
  t.flipV = c.p.at(6) != 0.0;
  const os::TextureWrap wrap = c.p.at(7) == 0.0 ? os::TextureWrap::Repeat : (c.p.at(7) == 1.0 ? os::TextureWrap::Clamp : os::TextureWrap::Mirror);
  return os::RenderTextureOnQuad(c.a, static_cast<int>(c.p.at(0)), static_cast<int>(c.p.at(1)), static_cast<int>(c.p.at(2)), static_cast<int>(c.p.at(3)), t, wrap,
                                 c.p.at(8) != 0.0 ? os::TextureFilter::Bilinear : os::TextureFilter::Nearest);
}
inline Vec Run1808(const Case& c) {
  std::vector<int> codes;
  for (double v : c.a) codes.push_back(static_cast<int>(v));
  const int w = static_cast<int>(c.p.at(0)), h = static_cast<int>(c.p.at(1));
  if (c.group == 2) return os::HeightTextureDiffuse(codes, w, h, c.p.at(2), c.p.at(3), P3(c.p, 4));
  Vec out;
  for (const os::BumpVec& n : os::HeightTextureNormals(codes, w, h, c.p.at(2), c.p.at(3))) {
    out.push_back(n.x);
    out.push_back(n.y);
    out.push_back(n.z);
  }
  return out;
}
inline Vec Run1809(const Case& c) {
  std::vector<os::SceneTriangle> tris;
  for (std::size_t i = 0; i + 8 < c.a.size(); i += 9) tris.push_back({P3(c.a, i), P3(c.a, i + 3), P3(c.a, i + 6)});
  os::CameraPose cam;
  cam.position = P3(c.p, 9);
  cam.forward = P3(c.p, 12);
  cam.right = P3(c.p, 15);
  cam.up = P3(c.p, 18);
  const os::TwoSidedFrame f = os::RenderTwoSidedFrame(tris, cam, c.p.at(0), static_cast<int>(c.p.at(1)), static_cast<int>(c.p.at(2)), P3(c.p, 3), c.p.at(6), c.p.at(7), c.p.at(8) != 0.0);
  Vec out = f.depth;
  out.insert(out.end(), f.radiance.begin(), f.radiance.end());
  return out;
}

// ---- clip planes and depth buffer (row 2601) -----------------------------------------------------------------------------------------
inline Vec Run2601(const Case& c) {
  if (c.group == 4) return {os::DepthBufferValue(c.p.at(0), c.p.at(1), c.p.at(2)), os::DepthBufferDistance(os::DepthBufferValue(c.p.at(0), c.p.at(1), c.p.at(2)), c.p.at(1), c.p.at(2))};
  if (c.group == 5) return {os::DepthBufferDistance(c.p.at(0), c.p.at(1), c.p.at(2))};
  std::vector<os::SceneBox> boxes;
  for (std::size_t i = 0; i + 5 < c.a.size(); i += 6) {
    os::SceneBox b;
    for (std::size_t k = 0; k < 3; ++k) {
      b.lo.at(k) = c.a[i + k];
      b.hi.at(k) = c.a[i + 3 + k];
    }
    boxes.push_back(b);
  }
  const double pos[3] = {c.p.at(0), c.p.at(1), c.p.at(2)}, dir[3] = {c.p.at(3), c.p.at(4), c.p.at(5)};
  const os::ClipPlanes planes = c.p.at(6) == -12345.0 ? os::ClipPlanesForScene(boxes, pos, dir) : os::ClipPlanesForScene(boxes, pos, dir, c.p.at(6));
  if (c.group != 3) return {planes.ok ? 1.0 : 0.0, planes.nearDist, planes.farDist};
  // every corner of the box that holds the usable boxes: its depth value between the planes
  Vec out;
  if (!planes.ok) return out;
  double lo[3] = {kInf, kInf, kInf}, hi[3] = {-kInf, -kInf, -kInf};
  for (const os::SceneBox& b : boxes) {
    bool usable = true;
    for (std::size_t k = 0; k < 3; ++k)
      if (!std::isfinite(b.lo.at(k)) || !std::isfinite(b.hi.at(k)) || b.lo.at(k) > b.hi.at(k)) usable = false;
    if (!usable) continue;
    for (std::size_t k = 0; k < 3; ++k) {
      lo[k] = std::min(lo[k], b.lo.at(k));
      hi[k] = std::max(hi[k], b.hi.at(k));
    }
  }
  const double len = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
  for (int ix = 0; ix < 2; ++ix)
    for (int iy = 0; iy < 2; ++iy)
      for (int iz = 0; iz < 2; ++iz) {
        const double q[3] = {ix ? hi[0] : lo[0], iy ? hi[1] : lo[1], iz ? hi[2] : lo[2]};
        const double z = ((q[0] - pos[0]) * dir[0] + (q[1] - pos[1]) * dir[1] + (q[2] - pos[2]) * dir[2]) / len;
        out.push_back(os::DepthBufferValue(z, planes.nearDist, planes.farDist));
      }
  return out;
}

// ---- file tags (row 2603) ------------------------------------------------------------------------------------------------------------------
inline Vec Run2603(const Case& c) {
  std::vector<std::uint8_t> bytes;
  const std::size_t pad = c.p.size() > 3 ? static_cast<std::size_t>(c.p[3]) : 0;
  bytes.reserve(c.a.size() + pad + c.b.size());
  for (double v : c.a) bytes.push_back(static_cast<std::uint8_t>(v));
  bytes.resize(bytes.size() + pad, 0);
  for (double v : c.b) bytes.push_back(static_cast<std::uint8_t>(v));
  const bool useDefault = c.p.at(1) == -12345.0;
  const bool ok = c.p.at(0) == 0.0 ? os::ExrTagSrgbChromaticities(bytes)
                                   : (useDefault ? os::TgaTagGamma(bytes) : os::TgaTagGamma(bytes, static_cast<int>(c.p.at(1)), static_cast<int>(c.p.at(2))));
  if (c.group == 5) {
    // large files: the flag, the size and the sum of (index + 1) x byte over all bytes
    double weighted = 0.0;
    for (std::size_t i = 0; i < bytes.size(); ++i)
      if (bytes[i] != 0) weighted += static_cast<double>(i + 1) * bytes[i];
    return {ok ? 1.0 : 0.0, static_cast<double>(bytes.size()), weighted};
  }
  Vec out{ok ? 1.0 : 0.0};
  for (std::uint8_t b : bytes) out.push_back(b);
  return out;
}

// ---- output path (row 1803) -------------------------------------------------------------------------------------------------------------------
inline Vec Run1803(const Case& c) {
  os::OutputPathSettings s;
  s.grade.exposureScale = c.p.at(2);
  s.grade.saturation = c.p.at(3);
  s.lens.vignette = c.p.at(4);
  s.grade.kelvin = c.p.at(6);
  s.grade.tint = c.p.at(7);
  const os::OutputPathFrame f = os::RenderOutputPath(Colours(c.a), static_cast<int>(c.p.at(0)), static_cast<int>(c.p.at(1)), s, c.p.at(5) != 0.0);
  Vec out = Flat(f.linear);
  for (int code : f.codes) out.push_back(code);
  return out;
}

inline void CheckGroup(const char* row, const std::vector<Case>& cases, Runner run, int group) {
  int seen = 0;
  for (const Case& c : cases) {
    if (c.group != group) continue;
    ++seen;
    Vec got;
    std::string error;
    try {
      got = run(c);
    } catch (const std::exception& e) {
      error = std::string(": threw ") + e.what();
    }
    std::string bad = error;
    if (error.empty() && got.size() != c.want.size()) bad = ": result has " + std::to_string(got.size()) + " numbers, want " + std::to_string(c.want.size());
    for (std::size_t i = 0; error.empty() && bad.empty() && i < got.size(); ++i) {
      const bool same = (std::isnan(got[i]) && std::isnan(c.want[i])) || got[i] == c.want[i] || std::fabs(got[i] - c.want[i]) <= c.tol;
      if (!same) {
        char buf[200];
        std::snprintf(buf, sizeof buf, ": number %zu is %.17g, want %.17g, tolerance %g", i, got[i], c.want[i], c.tol);
        bad = buf;
      }
    }
    const std::string name = famh::Where(row, c.label, "matches the oracle") + bad;
    d8test::Check(bad.empty(), name.c_str());
  }
  const std::string name = std::string(row) + " group " + std::to_string(group) + " has cases";
  d8test::Check(seen > 0, name.c_str());
}

}  // namespace fam_enscape
