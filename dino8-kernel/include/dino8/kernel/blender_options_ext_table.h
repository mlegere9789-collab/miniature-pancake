#pragma once
// Typed scene settings table (header only, namespace dino8::kernel::blenderoptionsext): the light, camera, world, scene and output
// (animation) settings that Dino 8 declares for a scene document. It reuses the setting kinds and the text checker of
// model_settings_table.h (Spec, Canonical, the Mk builders): a setting has a key, a kind, a default and the values it accepts.
// SceneModel::Set takes the text a person types, checks it against the declared rules, stores the canonical spelling and refuses
// anything else with a message naming the setting; every change that alters a value is journaled for Undo and Redo; Save writes one
// "key=value" line per setting in key order and Load reads such text back, counting the lines it could not apply.
// FieldOfViewDegrees is the one derived value: the angle a flat sensor of the given width subtends at the focal length.

#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::blenderoptionsext {

namespace mst = dino8::kernel::modelsettings;

inline std::vector<mst::Spec> BuildSceneRegistry() {
  return {
      // lights
      mst::MkChoice("light.type", {"point", "sun", "spot", "area"}, "point"),
      mst::MkReal("light.power", 1000, 0, 1000000000, false),
      mst::MkReal("light.radius", 0.1, 0, 1000000, false),
      mst::MkSwitch("light.soft_falloff", true),
      mst::MkReal("light.volume_factor", 1, 0, 1000000, false),
      mst::MkReal("light.spot_size", 45, 0, 180, true),
      mst::MkChoice("light.area_shape", {"square", "rectangle", "disk", "ellipse"}, "square"),
      mst::MkReal("light.area_size", 1, 0, 1000000, true),
      mst::MkReal("light.sun_strength", 1, 0, 1000000, false),
      mst::MkReal("light.sun_angle", 0.5, 0, 180, false),
      mst::MkSwitch("light.shadow", true),
      mst::MkSwitch("light.multiple_importance", true),
      mst::MkSwitch("light.is_portal", false),
      // cameras
      mst::MkChoice("camera.lens_type", {"perspective", "orthographic", "panoramic"}, "perspective"),
      mst::MkReal("camera.focal_length", 50, 0, 5000, true),
      mst::MkReal("camera.sensor_width", 36, 0, 1000, true),
      mst::MkReal("camera.shift_x", 0, -10, 10, false),
      mst::MkReal("camera.clip_end", 1000, 0, 1000000, true),
      mst::MkSwitch("camera.depth_of_field", false),
      mst::MkText("camera.focus_object", "", 64, true),
      mst::MkReal("camera.focus_distance", 10, 0, 1000000, false),
      mst::MkReal("camera.aperture_ratio", 1, 0, 100, true),
      mst::MkChoice("camera.panorama_type", {"equirectangular", "fisheye", "mirror_ball"}, "equirectangular"),
      mst::MkReal("camera.fisheye_lens", 10.5, 0, 5000, true),
      mst::MkSwitch("camera.stereoscopy", false),
      mst::MkReal("camera.interocular_distance", 0.065, 0, 100, false),
      mst::MkSwitch("camera.show_limits", false),
      mst::MkSwitch("camera.show_mist", false),
      mst::MkSwitch("camera.show_sensor", false),
      // world
      mst::MkSwitch("world.use_surface_shader", true),
      mst::MkSwitch("world.use_volume_shader", false),
      mst::MkColour("world.viewport_colour", "#050505"),
      mst::MkSwitch("world.ambient_occlusion", false),
      mst::MkSwitch("world.sun_light", false),
      mst::MkReal("world.sun_angle", 0.5, 0, 180, false),
      mst::MkSwitch("world.sun_shadow", true),
      mst::MkChoice("world.probe_resolution", {"128", "256", "512", "1024", "2048"}, "1024"),
      mst::MkChoice("world.importance_sampling", {"off", "automatic", "on"}, "automatic"),
      mst::MkWhole("world.map_resolution", 1024, 64, 4096),
      mst::MkSwitch("world.caustics_light", false),
      mst::MkWhole("world.ray_visibility", 31, 0, 31),
      // scene
      mst::MkText("scene.camera", "Camera", 64, false),
      mst::MkText("scene.background_scene", "", 64, true),
      mst::MkText("scene.active_clip", "", 64, true),
      mst::MkSwitch("scene.separate_units", false),
      mst::MkText("scene.active_keying_set", "", 64, true),
      mst::MkReal("scene.audio_doppler_speed", 343.3, 0, 1000000, true),
      mst::MkReal("scene.audio_doppler_factor", 1, 0, 100, false),
      mst::MkSwitch("scene.rigid_body_world", false),
      // output (animation)
      mst::MkWhole("output.time_stretch_new", 100, 1, 1000000),
      mst::MkChoice("output.container", {"mpeg4", "matroska", "webm", "ogg", "avi"}, "mpeg4"),
      mst::MkChoice("output.video_codec", {"h264", "vp9", "av1", "prores", "none"}, "h264"),
      mst::MkChoice("output.audio_codec", {"none", "aac", "opus", "flac", "pcm"}, "none"),
      mst::MkChoice("output.audio_channels", {"mono", "stereo", "surround4", "surround51", "surround71"}, "stereo"),
      mst::MkSwitch("output.metadata_lens", false),
      mst::MkSwitch("output.metadata_marker", false),
      mst::MkSwitch("output.metadata_filename", false),
      mst::MkSwitch("output.post_sequencer", false),
  };
}

inline const std::vector<mst::Spec>& SceneRegistry() {
  static const std::vector<mst::Spec> r = BuildSceneRegistry();
  return r;
}

inline const mst::Spec* FindSceneSpec(const std::string& key) {
  for (const mst::Spec& s : SceneRegistry())
    if (s.key == key) return &s;
  return nullptr;
}

// The angle in degrees that a sensor of the given width subtends at the given focal length: 2 atan(width / (2 focal)).
// Zero for a focal length or width that is not positive.
inline double FieldOfViewDegrees(double sensor_width, double focal_length) {
  if (!(sensor_width > 0) || !(focal_length > 0)) return 0.0;
  const double kPi = 3.14159265358979323846;
  return 2.0 * std::atan(sensor_width / (2.0 * focal_length)) * 180.0 / kPi;
}

class SceneModel {
 public:
  SceneModel() { Reset(); }

  bool Has(const std::string& key) const { return values_.count(key) != 0; }
  std::string Get(const std::string& key) const {
    auto it = values_.find(key);
    return it == values_.end() ? std::string() : it->second;
  }
  double Number(const std::string& key) const { return std::strtod(Get(key).c_str(), nullptr); }

  // The field of view of the camera settings now held: camera.sensor_width seen at camera.focal_length.
  double CameraFieldOfView() const { return FieldOfViewDegrees(Number("camera.sensor_width"), Number("camera.focal_length")); }

  // Sets one setting from typed text. Returns false and fills msg when the text is refused (nothing changes).
  bool Set(const std::string& key, const std::string& text, std::string& msg) {
    const mst::Spec* sp = FindSceneSpec(key);
    if (!sp) { msg = key + ": no such setting"; return false; }
    std::string canon;
    if (!mst::Canonical(*sp, text, canon, msg)) return false;
    std::string& cur = values_[key];
    if (canon == cur) return true;  // unchanged: accepted, nothing to undo
    journal_.resize(cursor_);
    journal_.push_back({key, cur, canon});
    cursor_ = journal_.size();
    cur = canon;
    return true;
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
      const std::string t = mst::TrimBlanks(line);
      if (t.empty() || t[0] == '#') continue;
      const size_t eq = t.find('=');
      if (eq == std::string::npos) { ++bad; continue; }
      const mst::Spec* sp = FindSceneSpec(mst::TrimBlanks(t.substr(0, eq)));
      std::string canon, msg;
      if (!sp || !mst::Canonical(*sp, t.substr(eq + 1), canon, msg)) { ++bad; continue; }
      values_[sp->key] = canon;
    }
    return bad;
  }

 private:
  struct Change {
    std::string key, before, after;
  };
  void Reset() {
    for (const mst::Spec& s : SceneRegistry()) values_[s.key] = s.def;
    journal_.clear();
    cursor_ = 0;
  }
  std::map<std::string, std::string> values_;
  std::vector<Change> journal_;
  size_t cursor_ = 0;
};

}  // namespace dino8::kernel::blenderoptionsext
