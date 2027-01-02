#pragma once

// Outscape animation maths: keyframed scalar channels with constant / linear / smooth interpolation, a timeline of
// camera, object and material tracks with a text save/load format, a camera rig (separate position, look-at target and
// roll tracks, with automatic banking into turns) and the frame list of a fly-through. Header-only and free of the
// document model, like outscape_calc.h, so the app timeline, the exporter and the tests share one definition.
//
// Conventions: world space is right-handed with +z up (the CAD convention); times are seconds; angles are radians unless
// the name ends in Deg. Camera roll is positive when the camera's right side drops (the up vector leans toward the right),
// which is the lean of a vehicle in a right-hand turn.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

namespace dino8::kernel::outscape {

// ---- Scalar channels ------------------------------------------------------------------------------------------------
// How the segment that STARTS at a key is interpolated toward the next key: Constant holds the key value until the next
// key, Linear is a straight line, Smooth is a cubic Hermite segment whose end tangents are the finite-difference slopes
// (v[i+1] - v[i-1]) / (t[i+1] - t[i-1]) of the neighbouring keys (one-sided at the first and last key), so the curve is
// continuous in value and in slope (C1) through every key.
enum class KeyInterp { Constant, Linear, Smooth };

struct Keyframe {
  double time = 0.0;
  double value = 0.0;
  KeyInterp interp = KeyInterp::Linear;
};

struct Channel {
  std::vector<Keyframe> keys;  // strictly increasing in time
};

// Inserts a key; a key already at exactly the same time is replaced (a channel never holds two keys at one time).
inline void InsertKey(Channel& ch, double time, double value, KeyInterp interp = KeyInterp::Linear) {
  auto it = std::lower_bound(ch.keys.begin(), ch.keys.end(), time,
                             [](const Keyframe& k, double t) { return k.time < t; });
  if (it != ch.keys.end() && it->time == time) {
    it->value = value;
    it->interp = interp;
    return;
  }
  Keyframe k;
  k.time = time;
  k.value = value;
  k.interp = interp;
  ch.keys.insert(it, k);
}

// Editing keys. RemoveKey deletes key `index` (false when there is no such key). SetKeyValue changes the value of key `index` (the "move" of a key up or down).
// MoveKeyTime changes the time of key `index`: the key keeps its value and mode, the channel stays sorted, and a key already at the new time is replaced by it.
// Each returns false and changes nothing for an index past the end; the input of MoveKeyTime must be finite.
inline bool RemoveKey(Channel& ch, size_t index) {
  if (index >= ch.keys.size()) return false;
  ch.keys.erase(ch.keys.begin() + static_cast<std::ptrdiff_t>(index));
  return true;
}
inline bool SetKeyValue(Channel& ch, size_t index, double value) {
  if (index >= ch.keys.size()) return false;
  ch.keys[index].value = value;
  return true;
}
inline bool MoveKeyTime(Channel& ch, size_t index, double newTime) {
  if (index >= ch.keys.size() || !std::isfinite(newTime)) return false;
  const Keyframe k = ch.keys[index];
  ch.keys.erase(ch.keys.begin() + static_cast<std::ptrdiff_t>(index));
  InsertKey(ch, newTime, k.value, k.interp);
  return true;
}

inline double KeyTangent(const Channel& ch, size_t i) {
  const size_t n = ch.keys.size();
  const size_t a = i == 0 ? 0 : i - 1;
  const size_t b = i + 1 >= n ? n - 1 : i + 1;
  if (a == b) return 0.0;
  return (ch.keys[b].value - ch.keys[a].value) / (ch.keys[b].time - ch.keys[a].time);
}

// Value of a channel at `time`: an empty channel is 0, before the first key the first value is held, after the last key
// the last value is held.
inline double EvaluateChannel(const Channel& ch, double time) {
  const auto& k = ch.keys;
  if (k.empty()) return 0.0;
  if (time <= k.front().time) return k.front().value;
  if (time >= k.back().time) return k.back().value;
  size_t hi = 1;
  while (k[hi].time < time) ++hi;
  const size_t lo = hi - 1;
  if (k[hi].time == time) return k[hi].value;
  const double dt = k[hi].time - k[lo].time;
  const double u = (time - k[lo].time) / dt;
  switch (k[lo].interp) {
    case KeyInterp::Constant: return k[lo].value;
    case KeyInterp::Linear: return k[lo].value * (1.0 - u) + k[hi].value * u;
    case KeyInterp::Smooth: {
      const double m0 = KeyTangent(ch, lo) * dt, m1 = KeyTangent(ch, hi) * dt;
      const double u2 = u * u, u3 = u2 * u;
      return (2 * u3 - 3 * u2 + 1) * k[lo].value + (u3 - 2 * u2 + u) * m0 + (-2 * u3 + 3 * u2) * k[hi].value +
             (u3 - u2) * m1;
    }
  }
  return 0.0;
}

// Slope d value / d time of the channel (the derivative of the interpolant on the segment containing `time`; at a key
// the segment that starts there is used, and at the last key the one that ends there). 0 outside the key range and for a
// Constant segment.
inline double EvaluateChannelSlope(const Channel& ch, double time) {
  const auto& k = ch.keys;
  if (k.size() < 2 || time < k.front().time || time > k.back().time) return 0.0;
  size_t hi = 1;
  while (hi + 1 < k.size() && k[hi].time <= time) ++hi;
  const size_t lo = hi - 1;
  const double dt = k[hi].time - k[lo].time;
  const double u = (time - k[lo].time) / dt;
  switch (k[lo].interp) {
    case KeyInterp::Constant: return 0.0;
    case KeyInterp::Linear: return (k[hi].value - k[lo].value) / dt;
    case KeyInterp::Smooth: {
      const double m0 = KeyTangent(ch, lo) * dt, m1 = KeyTangent(ch, hi) * dt;
      const double u2 = u * u;
      const double d = (6 * u2 - 6 * u) * k[lo].value + (3 * u2 - 4 * u + 1) * m0 + (-6 * u2 + 6 * u) * k[hi].value +
                       (3 * u2 - 2 * u) * m1;
      return d / dt;
    }
  }
  return 0.0;
}

// ---- Snapping selected keys (graph editor and dope sheet) ---------------------------------------------------------------
// What the selected keys' times are moved to. All modes leave the values and the interpolation modes unchanged.
enum class SnapMode { CurrentFrame, NearestFrame, NearestSecond };

// Returns a new channel in which every selected key (selected[i] true for keys[i]) has its time moved: CurrentFrame puts
// it at `currentTime`, NearestFrame at the nearest multiple of 1/fps (halves round up), NearestSecond at the nearest
// whole second (halves round up). Unselected keys are copied unchanged. When a moved key lands on the time of another
// key, a selected key replaces an unselected one at that time, and of two selected keys the one that was later in the
// channel wins. The input channel is not modified, so keeping it is the undo step. `selected` shorter than the channel
// means the missing entries are unselected.
inline Channel SnapKeys(const Channel& in, const std::vector<bool>& selected, SnapMode mode, double fps, double currentTime) {
  Channel out;
  std::vector<bool> outSelected;
  for (size_t i = 0; i < in.keys.size(); ++i) {
    Keyframe k = in.keys[i];
    const bool sel = i < selected.size() && selected[i];
    if (sel) {
      switch (mode) {
        case SnapMode::CurrentFrame: k.time = currentTime; break;
        case SnapMode::NearestFrame: k.time = std::floor(k.time * fps + 0.5) / fps; break;
        case SnapMode::NearestSecond: k.time = std::floor(k.time + 0.5); break;
      }
    }
    auto it = std::lower_bound(out.keys.begin(), out.keys.end(), k.time,
                               [](const Keyframe& a, double t) { return a.time < t; });
    const size_t pos = static_cast<size_t>(it - out.keys.begin());
    if (it != out.keys.end() && it->time == k.time) {
      if (sel) {  // a selected key replaces what is there; an unselected key never displaces a selected one
        *it = k;
        outSelected[pos] = true;
      }
      continue;
    }
    out.keys.insert(it, k);
    outSelected.insert(outSelected.begin() + static_cast<std::ptrdiff_t>(pos), sel);
  }
  return out;
}

// ---- Timeline of tracks ------------------------------------------------------------------------------------------------
enum class TrackOwner { Camera, Object, Material };

struct Track {
  TrackOwner owner = TrackOwner::Camera;
  std::string target;    // name of the camera, object or material
  std::string property;  // channel name, for example "position.x" or "roughness"
  Channel channel;
};

struct Timeline {
  double fps = 24.0;
  double durationSeconds = 0.0;
  std::vector<Track> tracks;
};

inline const char* TrackOwnerName(TrackOwner o) {
  switch (o) {
    case TrackOwner::Camera: return "camera";
    case TrackOwner::Object: return "object";
    case TrackOwner::Material: return "material";
  }
  return "camera";
}
inline const char* KeyInterpName(KeyInterp i) {
  switch (i) {
    case KeyInterp::Constant: return "constant";
    case KeyInterp::Linear: return "linear";
    case KeyInterp::Smooth: return "smooth";
  }
  return "linear";
}

// Name tokens are written with %XX escapes for every byte that is not a letter, digit or one of "._-", so a name holding
// spaces, newlines or percent signs survives the line-based file; an empty name is written as "%".
inline std::string EscapeToken(const std::string& s) {
  if (s.empty()) return "%";
  std::string o;
  for (unsigned char c : s) {
    if (std::isalnum(c) || c == '.' || c == '_' || c == '-') {
      o += static_cast<char>(c);
    } else {
      char buf[4];
      std::snprintf(buf, sizeof buf, "%%%02X", c);
      o += buf;
    }
  }
  return o;
}
inline bool UnescapeToken(const std::string& s, std::string* out) {
  out->clear();
  if (s == "%") return true;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] != '%') {
      *out += s[i];
      continue;
    }
    if (i + 2 >= s.size()) return false;
    const std::string hex = s.substr(i + 1, 2);
    if (hex.size() != 2 || !std::isxdigit(static_cast<unsigned char>(hex[0])) || !std::isxdigit(static_cast<unsigned char>(hex[1])))
      return false;
    *out += static_cast<char>(std::strtol(hex.c_str(), nullptr, 16));
    i += 2;
  }
  return true;
}

// Text form of a timeline (all numbers with 17 significant digits so every double reads back exactly):
//   dino8-timeline 1
//   fps <fps>
//   duration <seconds>
//   track <camera|object|material> <target> <property> <key count>
//   key <time> <value> <constant|linear|smooth>        (one line per key, in time order, after its track line)
inline std::string SerializeTimeline(const Timeline& tl) {
  std::ostringstream o;
  char buf[160];
  o << "dino8-timeline 1\n";
  std::snprintf(buf, sizeof buf, "fps %.17g\n", tl.fps);
  o << buf;
  std::snprintf(buf, sizeof buf, "duration %.17g\n", tl.durationSeconds);
  o << buf;
  for (const Track& t : tl.tracks) {
    o << "track " << TrackOwnerName(t.owner) << ' ' << EscapeToken(t.target) << ' ' << EscapeToken(t.property) << ' '
      << t.channel.keys.size() << '\n';
    for (const Keyframe& k : t.channel.keys) {
      std::snprintf(buf, sizeof buf, "key %.17g %.17g %s\n", k.time, k.value, KeyInterpName(k.interp));
      o << buf;
    }
  }
  return o.str();
}

// Reads the text form back. Returns false and sets *error for a wrong header, a missing or malformed line, a key count
// that does not match the lines that follow, or keys that are not strictly increasing in time.
inline bool ParseTimeline(const std::string& text, Timeline* out, std::string* error) {
  auto fail = [&](const std::string& why) {
    if (error) *error = why;
    return false;
  };
  std::istringstream in(text);
  std::string line;
  Timeline tl;
  if (!std::getline(in, line) || line != "dino8-timeline 1") return fail("bad header");
  if (!std::getline(in, line)) return fail("missing fps");
  {
    std::istringstream l(line);
    std::string tag;
    if (!(l >> tag >> tl.fps) || tag != "fps") return fail("bad fps line");
  }
  if (!std::getline(in, line)) return fail("missing duration");
  {
    std::istringstream l(line);
    std::string tag;
    if (!(l >> tag >> tl.durationSeconds) || tag != "duration") return fail("bad duration line");
  }
  while (std::getline(in, line)) {
    if (line.empty()) continue;
    std::istringstream l(line);
    std::string tag, owner, target, prop;
    size_t count = 0;
    if (!(l >> tag >> owner >> target >> prop >> count) || tag != "track") return fail("bad track line");
    Track t;
    if (owner == "camera") t.owner = TrackOwner::Camera;
    else if (owner == "object") t.owner = TrackOwner::Object;
    else if (owner == "material") t.owner = TrackOwner::Material;
    else return fail("unknown track owner");
    if (!UnescapeToken(target, &t.target) || !UnescapeToken(prop, &t.property)) return fail("bad name escape");
    for (size_t i = 0; i < count; ++i) {
      if (!std::getline(in, line)) return fail("missing key line");
      std::istringstream kl(line);
      std::string ktag, interp;
      Keyframe k;
      if (!(kl >> ktag >> k.time >> k.value >> interp) || ktag != "key") return fail("bad key line");
      if (interp == "constant") k.interp = KeyInterp::Constant;
      else if (interp == "linear") k.interp = KeyInterp::Linear;
      else if (interp == "smooth") k.interp = KeyInterp::Smooth;
      else return fail("unknown interpolation");
      if (!t.channel.keys.empty() && !(k.time > t.channel.keys.back().time)) return fail("keys not increasing");
      t.channel.keys.push_back(k);
    }
    tl.tracks.push_back(std::move(t));
  }
  *out = std::move(tl);
  return true;
}

// ---- Frames of an animation ---------------------------------------------------------------------------------------------
// A clip of `durationSeconds` at `fps` frames per second has round(duration * fps) frames; frame i shows the instant
// i / fps, so the first frame is at time 0 and the last frame is one frame interval short of the duration. Negative or
// non-finite inputs give 0 frames.
inline int FrameCount(double durationSeconds, double fps) {
  if (!(durationSeconds > 0.0) || !(fps > 0.0) || !std::isfinite(durationSeconds) || !std::isfinite(fps)) return 0;
  return static_cast<int>(std::floor(durationSeconds * fps + 0.5));
}
inline double FrameTime(int frame, double fps) { return frame / fps; }

// Name of the file of one frame of an image sequence: <stem>_<frame number zero-padded to `digits`>.<extension>, frame
// numbers counted from `firstNumber` (the extension is given without the dot). A frame number wider than `digits` is
// written in full, never truncated.
inline std::string FrameFileName(const std::string& stem, int frameIndex, int firstNumber, int digits, const std::string& extension) {
  char num[32];
  std::snprintf(num, sizeof num, "%0*d", digits < 1 ? 1 : digits, firstNumber + frameIndex);
  return stem + "_" + num + "." + extension;
}

// Export of a timeline as a table, one row per frame of the clip: "frame,time,<columns>" where each column is named
// <owner>/<escaped target>/<escaped property> (escaped with EscapeToken, so a name never holds a comma) and holds the track's
// channel value at the frame time, 17 significant digits. Rows run from frame 0 to FrameCount(duration, fps) - 1.
inline std::string ExportTimelineCsv(const Timeline& tl) {
  std::ostringstream o;
  o << "frame,time";
  for (const Track& t : tl.tracks) o << ',' << TrackOwnerName(t.owner) << '/' << EscapeToken(t.target) << '/' << EscapeToken(t.property);
  o << '\n';
  const int n = FrameCount(tl.durationSeconds, tl.fps);
  char buf[64];
  for (int f = 0; f < n; ++f) {
    const double time = FrameTime(f, tl.fps);
    std::snprintf(buf, sizeof buf, "%d,%.17g", f, time);
    o << buf;
    for (const Track& t : tl.tracks) {
      std::snprintf(buf, sizeof buf, ",%.17g", EvaluateChannel(t.channel, time));
      o << buf;
    }
    o << '\n';
  }
  return o.str();
}

// ---- Camera rig: position, look-at target and roll as separate tracks -----------------------------------------------------
struct Pt3 { double x = 0.0, y = 0.0, z = 0.0; };
inline Pt3 operator+(const Pt3& a, const Pt3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Pt3 operator-(const Pt3& a, const Pt3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Pt3 operator*(const Pt3& a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline double Dot(const Pt3& a, const Pt3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Pt3 Cross(const Pt3& a, const Pt3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double Norm(const Pt3& a) { return std::sqrt(Dot(a, a)); }
inline Pt3 Unit(const Pt3& a) {
  const double n = Norm(a);
  return n > 0.0 ? a * (1.0 / n) : Pt3{};
}

constexpr double kStandardGravity = 9.80665;  // m/s^2 (CGPM 1901)

struct CameraPose {
  Pt3 position, forward, right, up;  // orthonormal: right x forward = up (right-handed with forward as the viewing direction)
};

// The camera frame that looks from `position` at `target` with the horizon level: forward is toward the target, right is
// forward x +z normalised (so it is horizontal) and up is right x forward (it leans toward +z). `rollRad` then turns the frame about the forward axis: the up vector leans toward the right by
// rollRad (positive roll = right side down). When the target is straight above or below the camera (forward parallel to
// +z, no unique horizon) right is taken as +x. When target equals position, forward is the zero vector and the frame is
// returned with forward = (0,0,0) and the level right and up of a camera looking along +y.
inline CameraPose LookAtFrame(const Pt3& position, const Pt3& target, double rollRad) {
  CameraPose p;
  p.position = position;
  Pt3 f = Unit(target - position);
  Pt3 r = Cross(f, Pt3{0, 0, 1});
  if (Norm(f) == 0.0) {
    r = Pt3{1, 0, 0};
    f = Pt3{};
    p.forward = f;
    Pt3 u0{0, 0, 1};
    p.right = r;
    p.up = u0;
    return p;
  }
  if (Norm(r) < 1e-12) r = Pt3{1, 0, 0};
  r = Unit(r);
  const Pt3 u0 = Cross(r, f);  // leans toward +z for a horizontal forward: (r x f) with r = f x z gives +z
  const double c = std::cos(rollRad), s = std::sin(rollRad);
  p.forward = f;
  p.up = u0 * c + r * s;
  p.right = r * c - u0 * s;
  return p;
}

// Automatic banking: the roll that lets a camera lean into a turn like a vehicle in a coordinated turn, tan(roll) = a / g
// with a the sideways (horizontal, perpendicular to travel) acceleration of the path at the travel speed `speed`
// (units per second, in the same length unit as g, metres by default). `path(u)` is any parametrisation of the camera path;
// its first and second derivatives with respect to u are taken by central differences of step `h`. a = speed^2 * kappa
// where kappa N = (P'' - (P''.T)T) / |P'|^2 is the curvature vector (T the unit tangent). The roll is positive for a right
// turn (the centre of curvature to the right of travel), negative for a left turn, zero on a straight line, multiplied by
// `strength` before the arctangent's result is limited to +-maxBankRad.
inline double AutoBankRoll(const std::function<Pt3(double)>& path, double u, double speed, double h = 1e-4,
                           double strength = 1.0, double maxBankRad = 1.0471975511965976 /* 60 degrees */,
                           double gravity = kStandardGravity) {
  const Pt3 p0 = path(u - h), p1 = path(u), p2 = path(u + h);
  const Pt3 d1 = (p2 - p0) * (1.0 / (2.0 * h));
  const Pt3 d2 = (p2 - p1 * 2.0 + p0) * (1.0 / (h * h));
  const double sp = Norm(d1);
  if (!(sp > 0.0)) return 0.0;
  const Pt3 t = d1 * (1.0 / sp);
  const Pt3 curvature = (d2 - t * Dot(d2, t)) * (1.0 / (sp * sp));  // kappa N
  Pt3 right = Cross(t, Pt3{0, 0, 1});
  if (Norm(right) < 1e-12) return 0.0;  // vertical travel has no horizon to bank against
  right = Unit(right);
  const double lateral = speed * speed * Dot(curvature, right);  // positive when the centre of curvature is on the right
  double roll = std::atan(strength * lateral / gravity);
  if (roll > maxBankRad) roll = maxBankRad;
  if (roll < -maxBankRad) roll = -maxBankRad;
  return roll;
}

// A camera animated by separate tracks: the position (three channels), the look-at target (three channels) and a manual
// roll channel. Changing a key in one track never changes what the others evaluate to. With autoBank the roll used for the
// pose is the manual roll plus the automatic bank of the position track at the travel speed `bankSpeed`.
struct CameraRig {
  Channel position[3];
  Channel target[3];
  Channel roll;
  Channel fovDeg;          // horizontal field of view in degrees (a track of its own)
  Channel exposureEv100;   // exposure value at ISO 100
  Channel timeOfDayHours;  // local clock time of the sun, decimal hours (may run past 24 in a clip that crosses midnight)
  bool autoBank = false;
  double bankSpeed = 10.0;
  double bankStrength = 1.0;
  double maxBankRad = 1.0471975511965976;
};

inline Pt3 RigPosition(const CameraRig& r, double t) {
  return {EvaluateChannel(r.position[0], t), EvaluateChannel(r.position[1], t), EvaluateChannel(r.position[2], t)};
}
inline Pt3 RigTarget(const CameraRig& r, double t) {
  return {EvaluateChannel(r.target[0], t), EvaluateChannel(r.target[1], t), EvaluateChannel(r.target[2], t)};
}
inline double RigRoll(const CameraRig& r, double t) {
  double roll = EvaluateChannel(r.roll, t);
  if (r.autoBank) {
    const double h = 1e-3;
    roll += AutoBankRoll([&](double u) { return RigPosition(r, u); }, t, r.bankSpeed, h, r.bankStrength, r.maxBankRad);
  }
  return roll;
}
inline CameraPose RigPose(const CameraRig& r, double t) { return LookAtFrame(RigPosition(r, t), RigTarget(r, t), RigRoll(r, t)); }

// The per-key shot values interpolated between keys by their own tracks.
struct ShotValues { double fovDeg = 0.0, exposureEv100 = 0.0, timeOfDayHours = 0.0; };
inline ShotValues RigShot(const CameraRig& r, double t) {
  return {EvaluateChannel(r.fovDeg, t), EvaluateChannel(r.exposureEv100, t), EvaluateChannel(r.timeOfDayHours, t)};
}

// ---- Fly-through path: key positions with times, optionally smoothed, at constant speed or eased -------------------------------
// The smoothstep curve 3u^2 - 2u^3 on u clamped to [0, 1]: zero slope at both ends.
inline double Smoothstep01(double u) {
  if (u < 0.0) u = 0.0;
  if (u > 1.0) u = 1.0;
  return u * u * (3.0 - 2.0 * u);
}

struct FlyPath {
  std::vector<Pt3> keys;      // key camera positions, in travel order
  std::vector<double> times;  // key times in seconds, strictly increasing, one per key
  bool smooth = false;        // a C1 curve through every key instead of straight segments between them
  bool constantSpeed = false; // the same distance every second over the whole path, whatever the key spacing or key times
  bool easeInOut = false;     // progress along the path follows the smoothstep curve (slow start and end)
};

// Per-axis channels of the keys, over the key index (byTime false: g = i is key i) or over the key times (byTime true).
struct FlyChannels { Channel c[3]; };
inline FlyChannels MakeFlyChannels(const FlyPath& p, bool byTime) {
  FlyChannels f;
  const KeyInterp mode = p.smooth ? KeyInterp::Smooth : KeyInterp::Linear;
  for (size_t i = 0; i < p.keys.size(); ++i) {
    const double at = byTime ? p.times[i] : static_cast<double>(i);
    InsertKey(f.c[0], at, p.keys[i].x, mode);
    InsertKey(f.c[1], at, p.keys[i].y, mode);
    InsertKey(f.c[2], at, p.keys[i].z, mode);
  }
  return f;
}
inline Pt3 FlyChannelsAt(const FlyChannels& f, double at) {
  return {EvaluateChannel(f.c[0], at), EvaluateChannel(f.c[1], at), EvaluateChannel(f.c[2], at)};
}

// The curve of the keys parametrised by key index g in [0, n-1] (g = i is key i): straight segments, or Smooth channels.
inline Pt3 FlyCurvePoint(const FlyPath& p, double g) {
  if (p.keys.empty()) return {};
  if (p.keys.size() == 1) return p.keys[0];
  return FlyChannelsAt(MakeFlyChannels(p, false), g);
}

// Length of the curve by chords of `stepsPerSegment` steps per key segment (1 is exact for straight segments).
inline double FlyPathLength(const FlyPath& p, int stepsPerSegment = 256) {
  if (p.keys.size() < 2) return 0.0;
  const FlyChannels f = MakeFlyChannels(p, false);
  const int steps = std::max(1, stepsPerSegment) * static_cast<int>(p.keys.size() - 1);
  double len = 0.0;
  Pt3 prev = FlyChannelsAt(f, 0.0);
  for (int i = 1; i <= steps; ++i) {
    const Pt3 cur = FlyChannelsAt(f, static_cast<double>(i) * (p.keys.size() - 1) / steps);
    len += Norm(cur - prev);
    prev = cur;
  }
  return len;
}

// Camera position at `time` seconds. Before the first key time the first key is held, after the last the last. Easing maps the
// progress (time - t0) / (t_last - t0) through Smoothstep01. Without constant speed the position follows the key times (a Smooth or
// Linear channel per axis over time). With constant speed the camera covers the curve at the same distance per second:
// the distance travelled is progress * length, whatever the key times and the spacing of the keys.
inline Pt3 FlyPathPoint(const FlyPath& p, double time) {
  const size_t n = p.keys.size();
  if (n == 0) return {};
  if (n == 1 || p.times.size() != n) return p.keys[0];
  const double t0 = p.times.front(), span = p.times.back() - p.times.front();
  if (!(span > 0.0)) return p.keys[0];
  double progress = (time - t0) / span;
  progress = progress < 0.0 ? 0.0 : (progress > 1.0 ? 1.0 : progress);
  if (p.easeInOut) progress = Smoothstep01(progress);
  if (!p.constantSpeed) return FlyChannelsAt(MakeFlyChannels(p, true), t0 + progress * span);
  // constant speed: the point at arc length progress * L, found by walking the chords of the curve
  const int per = p.smooth ? 256 : 1;
  const int steps = per * static_cast<int>(n - 1);
  const FlyChannels f = MakeFlyChannels(p, false);
  const double want = progress * FlyPathLength(p, per);
  double len = 0.0;
  Pt3 prev = FlyChannelsAt(f, 0.0);
  for (int i = 1; i <= steps; ++i) {
    const Pt3 cur = FlyChannelsAt(f, static_cast<double>(i) * (n - 1) / steps);
    const double d = Norm(cur - prev);
    if (len + d >= want) {
      const double u = d > 0.0 ? (want - len) / d : 0.0;
      return prev + (cur - prev) * u;
    }
    len += d;
    prev = cur;
  }
  return prev;
}

// The times of the frames of a clip that covers only part of a path: [clipStart, clipEnd) clamped to [pathStart, pathEnd]; a clip
// that is empty after clamping (or with a non-positive frame rate) has no frames. Frame i is at clipStart + i / fps.
inline std::vector<double> ClipFrameTimes(double pathStart, double pathEnd, double clipStart, double clipEnd, double fps) {
  std::vector<double> out;
  const double a = std::max(pathStart, clipStart), b = std::min(pathEnd, clipEnd);
  const int n = FrameCount(b - a, fps);
  for (int i = 0; i < n; ++i) out.push_back(a + FrameTime(i, fps));
  return out;
}

}  // namespace dino8::kernel::outscape
