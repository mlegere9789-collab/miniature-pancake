#pragma once

// Typed asset, material, camera, view and output option settings (header only, namespace dino8::kernel::vantageoptionsettings). It reuses
// the setting kinds, the builders and the text checker of model_settings_table.h (Spec, Mk*, Canonical) and adds its own registry of
// asset, material, camera, saved view, lens, video and image output options, a Model with Set / Undo / Redo / Save / Load / ResetKey, and
// a few small closed-form helpers those options drive (shutter exposure time, focal length presets, asset placement frame, level of detail
// blend, triplanar weights and similar). Model::Set takes the text a person types, checks it against the setting's declared rules, stores
// the canonical spelling and refuses anything else with a message naming the setting; each change that alters a value is journaled so Undo
// and Redo walk it back and forth; Save writes one "key=value" line per setting in key order; Load reads such text back and counts the
// lines it could not apply.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::vantageoptionsettings {

namespace ms = dino8::kernel::modelsettings;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      ms::MkReal("view.fov_degrees", 60, 1, 170, false),
      ms::MkText("view.name", "View", 64, false),
      ms::MkReal("view.ortho_scale", 100, 0, 100000, true),
      ms::MkSwitch("view.follow_host_camera", true),
      ms::MkSwitch("view.layer_override", false),
      ms::MkReal("view.fog_density", 0, 0, 1, false),
      ms::MkReal("view.time_of_day", 12, 0, 24, false),
      ms::MkReal("view.transition_seconds", 2, 0.1, 60, false),
      ms::MkChoice("view.startup_source", {"host_camera", "first_view"}, "host_camera"),
      ms::MkSwitch("camera.motion_blur", false),
      ms::MkReal("camera.eye_height", 1.6, 0.1, 10, false),
      ms::MkChoice("camera.lens_preset", {"wide", "normal", "telephoto"}, "normal"),
      ms::MkReal("camera.dof_f_number", 4, 0.7, 64, false),
      ms::MkReal("camera.roll_degrees", 0, -180, 180, false),
      ms::MkWhole("video.quality", 75, 1, 100),
      ms::MkSwitch("video.panoramic", false),
      ms::MkReal("video.preview_fraction", 0.25, 0.05, 1, false),
      ms::MkReal("video.shutter_angle", 180, 0, 360, false),
      ms::MkWhole("output.width", 1920, 16, 16384),
      ms::MkSwitch("output.all_views", false),
      ms::MkSwitch("output.id_unique_colours", true),
      ms::MkChoice("output.alpha_mode", {"straight", "premultiplied"}, "straight"),
      ms::MkSwitch("output.report", true),
      ms::MkText("asset.search_text", "", 64, true),
      ms::MkSwitch("asset.align_to_normal", true),
      ms::MkReal("asset.scale", 1, 0.001, 1000, false),
      ms::MkChoice("asset.display", {"proxy", "full"}, "proxy"),
      ms::MkText("asset.library_id", "unset", 64, false),
      ms::MkSwitch("asset.snap_to_ground", false),
      ms::MkWhole("asset.variant", 0, 0, 63),
      ms::MkSwitch("asset.motion_loop", true),
      ms::MkWhole("asset.growth_stage", 1, 1, 8),
      ms::MkReal("asset.lod_fade_width", 2, 0, 1000, false),
      ms::MkReal("asset.import_scale", 1, 0.0001, 10000, false),
      ms::MkReal("asset.person_height", 1.7, 1, 2.5, false),
      ms::MkSwitch("asset.hidden_in_view", false),
      ms::MkReal("material.roughness", 0.5, 0, 1, false),
      ms::MkChoice("material.projection", {"uv", "box", "triplanar"}, "uv"),
      ms::MkReal("material.emission_luminance", 0, 0, 100000, false),
      ms::MkChoice("material.emission_source", {"colour", "texture"}, "colour"),
      ms::MkReal("material.metallic", 0, 0, 1, false),
      ms::MkChoice("material.preset", {"none", "wood", "stone", "metal", "fabric"}, "none"),
      ms::MkWhole("lens.glare_rays", 6, 2, 32),
      ms::MkSwitch("lens.skip_in_panorama", true),
  };
}

inline const std::vector<ms::Spec>& Registry() {
  static const std::vector<ms::Spec> r = BuildRegistry();
  return r;
}

inline const ms::Spec* FindSpec(const std::string& key) {
  for (const ms::Spec& s : Registry())
    if (s.key == key) return &s;
  return nullptr;
}

class Model {
 public:
  Model() { Reset(); }

  bool Has(const std::string& key) const { return values_.count(key) != 0; }
  std::string Get(const std::string& key) const {
    auto it = values_.find(key);
    return it == values_.end() ? std::string() : it->second;
  }
  double Number(const std::string& key) const { return std::strtod(Get(key).c_str(), nullptr); }

  // Sets one setting from typed text. Returns false and fills msg when the text is refused (nothing changes).
  bool Set(const std::string& key, const std::string& text, std::string& msg) {
    const ms::Spec* sp = FindSpec(key);
    if (!sp) { msg = key + ": no such setting"; return false; }
    std::string canon;
    if (!ms::Canonical(*sp, text, canon, msg)) return false;
    std::string& cur = values_[key];
    if (canon == cur) return true;  // unchanged: accepted, nothing to undo
    journal_.resize(cursor_);
    journal_.push_back({key, cur, canon});
    cursor_ = journal_.size();
    cur = canon;
    return true;
  }

  // Puts one setting back to its declared default as an ordinary journaled change; false for a key that is not declared.
  bool ResetKey(const std::string& key) {
    const ms::Spec* sp = FindSpec(key);
    if (!sp) return false;
    std::string msg;
    return Set(key, sp->def, msg);
  }

  bool Undo() {
    if (cursor_ == 0) return false;
    --cursor_;
    values_[journal_[cursor_].key] = journal_[cursor_].before;
    return true;
  }
  bool Redo() {
    if (cursor_ >= journal_.size()) return false;
    values_[journal_[cursor_].key] = journal_[cursor_].after;
    ++cursor_;
    return true;
  }
  size_t UndoDepth() const { return cursor_; }
  size_t RedoDepth() const { return journal_.size() - cursor_; }

  // One "key=value" line per setting, in key order.
  std::string Save() const {
    std::string out;
    for (const auto& kv : values_) out += kv.first + "=" + kv.second + "\n";
    return out;
  }

  // Resets every setting to its default, clears the journal, then applies the lines of text; returns how many lines were not applied.
  int Load(const std::string& text) {
    Reset();
    int bad = 0;
    size_t pos = 0;
    while (pos < text.size()) {
      size_t nl = text.find('\n', pos);
      if (nl == std::string::npos) nl = text.size();
      std::string line = text.substr(pos, nl - pos);
      pos = nl + 1;
      if (!line.empty() && line.back() == '\r') line.pop_back();
      const std::string t = ms::TrimBlanks(line);
      if (t.empty() || t[0] == '#') continue;
      const size_t eq = t.find('=');
      if (eq == std::string::npos) { ++bad; continue; }
      const ms::Spec* sp = FindSpec(ms::TrimBlanks(t.substr(0, eq)));
      std::string canon, msg;
      if (!sp || !ms::Canonical(*sp, t.substr(eq + 1), canon, msg)) { ++bad; continue; }
      values_[sp->key] = canon;
    }
    return bad;
  }

 private:
  struct Change {
    std::string key, before, after;
  };
  void Reset() {
    for (const ms::Spec& s : Registry()) values_[s.key] = s.def;
    journal_.clear();
    cursor_ = 0;
  }
  std::map<std::string, std::string> values_;
  std::vector<Change> journal_;
  size_t cursor_ = 0;
};

// ---------------------------------------------------------------------------------------------------------------- closed-form helpers

// Seconds the shutter stays open for one frame: the fraction angle/360 of the frame time 1/fps.
inline double ShutterSeconds(double angle_deg, double fps) { return angle_deg / (360.0 * fps); }

// Focal length in millimetres of a lens preset on a 36 mm wide sensor (0 for a word that is not a preset).
inline double FocalMm(const std::string& preset) {
  if (preset == "wide") return 18.0;
  if (preset == "normal") return 35.0;
  if (preset == "telephoto") return 85.0;
  return 0.0;
}

// Horizontal field of view in degrees of a pinhole camera: twice the arctangent of half the sensor width over the focal length.
inline double FovDegrees(double focal_mm, double sensor_mm) {
  const double pi = 3.14159265358979323846;
  return 2.0 * std::atan(sensor_mm / (2.0 * focal_mm)) * 180.0 / pi;
}

// Whether motion blur is drawn: switched on, a clip (not a still), and something moves (the camera or an asset).
inline bool MotionBlurActive(bool enabled, bool clip, bool camera_moves, bool assets_move) { return enabled && clip && (camera_moves || assets_move); }

// A flat identifier colour (24 bits) for the object with this index: the index plus one times an odd constant, modulo 2^24. Because the
// constant is odd, the map is one to one and never gives black for indices below 2^24 - 1 (16777215); from that index on the colours wrap
// (index 2^24 - 1 and index 2^32 - 1 give black, index i + 2^24 repeats the colour of index i).
inline uint32_t IdColour(uint32_t index) { return static_cast<uint32_t>((static_cast<uint64_t>(index) + 1u) * 2654435761ull) & 0xFFFFFFu; }

inline double Premultiply(double channel, double alpha) { return channel * alpha; }
inline double Unpremultiply(double channel, double alpha) { return alpha > 0.0 ? channel / alpha : 0.0; }

// The frame of an asset set on a surface: origin at the hit point, up axis (third column) along the normal, reached from the world up axis
// by the smallest rotation; for a normal exactly against the world up axis, where no rotation is the smallest, the chosen one is the half
// turn about the x axis. False for a normal of zero length. axes holds origin(3), x axis(3), y axis(3), up axis(3).
inline bool PlaceFrame(double px, double py, double pz, double nx, double ny, double nz, std::array<double, 12>& frame) {
  const double len = std::sqrt(nx * nx + ny * ny + nz * nz);
  if (!(len > 0.0)) return false;
  nx /= len;
  ny /= len;
  nz /= len;
  frame[0] = px;
  frame[1] = py;
  frame[2] = pz;
  const double s2 = nx * nx + ny * ny;
  if (s2 == 0.0) {  // exactly along the world up axis (identity) or against it (a half turn about the x axis)
    const double up = nz > 0.0 ? 1.0 : -1.0;
    frame[3] = 1.0;
    frame[4] = 0.0;
    frame[5] = 0.0;
    frame[6] = 0.0;
    frame[7] = up;
    frame[8] = 0.0;
    frame[9] = 0.0;
    frame[10] = 0.0;
    frame[11] = up;
    return true;
  }
  const double k = (1.0 - nz) / s2;  // 1 / (1 + nz) for a unit normal, stable for normals close to straight down
  frame[3] = 1.0 - k * nx * nx;
  frame[4] = -k * nx * ny;
  frame[5] = -nx;
  frame[6] = -k * nx * ny;
  frame[7] = 1.0 - k * ny * ny;
  frame[8] = -ny;
  frame[9] = nx;
  frame[10] = ny;
  frame[11] = nz;
  return true;
}

// The shift that puts the lowest point of an asset onto the ground height.
inline double SnapOffset(double lowest_z, double ground_z) { return ground_z - lowest_z; }

// Weight (0 to 1) of the detailed representation at a distance: 0 up to half a fade width before the switch distance, 1 from half a fade width
// after it, a smooth step between; a fade width of zero or less is a hard switch at the distance.
inline double LodBlend(double distance, double switch_distance, double fade_width) {
  if (!(fade_width > 0.0)) return distance < switch_distance ? 0.0 : 1.0;
  double t = (distance - (switch_distance - fade_width / 2.0)) / fade_width;
  if (t < 0.0) t = 0.0;
  if (t > 1.0) t = 1.0;
  return t * t * (3.0 - 2.0 * t);
}

// Mesh exchange format of a file name by its last extension (letter case ignored): "obj", "fbx" or "gltf" (also .glb); empty when it is
// none of them or the name has nothing before the dot.
inline std::string MeshFormatOf(const std::string& name) {
  const size_t dot = name.rfind('.');
  if (dot == std::string::npos || dot == 0) return std::string();
  const std::string ext = ms::Lower(name.substr(dot + 1));
  if (ext == "obj") return "obj";
  if (ext == "fbx") return "fbx";
  if (ext == "gltf" || ext == "glb") return "gltf";
  return std::string();
}

struct AssetEntry {
  std::string name;
  std::string category;
};

// Indices of the library entries whose category equals the wanted one (empty = any) and whose name contains the query (empty = any), letter
// case ignored, in library order.
inline std::vector<size_t> FilterAssets(const std::vector<AssetEntry>& lib, const std::string& query, const std::string& category) {
  std::vector<size_t> out;
  const std::string q = ms::Lower(query), c = ms::Lower(category);
  for (size_t i = 0; i < lib.size(); ++i) {
    if (!c.empty() && ms::Lower(lib[i].category) != c) continue;
    if (!q.empty() && ms::Lower(lib[i].name).find(q) == std::string::npos) continue;
    out.push_back(i);
  }
  return out;
}

// The representation used: the full asset when rendering, otherwise the one the display setting names ("proxy" or "full").
inline std::string DetailUsed(const std::string& display, bool rendering) { return rendering ? std::string("full") : display; }

// Whether a lens effect is drawn in an output of this kind ("still", "clip" or "panorama"): vignette, flare and glare are skipped in
// panoramas; any other combination, including an unknown name, is not drawn.
inline bool LensEffectActive(const std::string& kind, const std::string& effect) {
  if (kind != "still" && kind != "clip" && kind != "panorama") return false;
  if (effect == "vignette" || effect == "flare" || effect == "glare") return kind != "panorama";
  return effect == "bloom";
}

// Share of each projection direction when a texture is projected along the three axes: |component|^sharpness over the sum; false when the
// sum is zero or the sharpness is not above zero (a sharpness of zero would weigh every direction alike and a negative one has no meaning).
inline bool TriplanarWeights(double nx, double ny, double nz, double sharpness, std::array<double, 3>& w) {
  if (!(sharpness > 0.0)) return false;
  w[0] = std::pow(std::fabs(nx), sharpness);
  w[1] = std::pow(std::fabs(ny), sharpness);
  w[2] = std::pow(std::fabs(nz), sharpness);
  const double sum = w[0] + w[1] + w[2];
  if (!(sum > 0.0)) return false;
  for (double& x : w) x /= sum;
  return true;
}

// Position inside a looping motion of the given length for a time of zero or more.
inline double LoopPhase(double t, double length) {
  if (!(length > 0.0)) return 0.0;
  return t - length * std::floor(t / length);
}

}  // namespace dino8::kernel::vantageoptionsettings
