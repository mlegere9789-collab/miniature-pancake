// SQ9 outscape: keyframe animation tests for the Register rows D8-RHINO-PAIN-0107 (keyframe timeline with camera, object and
// material tracks), D8-ARCHICAD-VIZ-0011 (fly-through with key cameras, in-between frames and an image sequence) and the
// Snap Keys rows D8-BLENDER-GRAPH-0061 / D8-BLENDER-ACTION-0031. Functions under test: dino8/kernel/outscape_anim.h.
// Every expected number is a closed form worked out in the comments (Hermite basis values, quadratic reproduction, rounding of
// halves, the arithmetic of frame counts); the save format is checked by a reader written in this file from the format
// description in the header, and the image files by a PPM reader written here from the Netpbm P6 description.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_anim.h"
#include "test_registry.h"

#ifdef DINO8_TEST_HAS_IMAGEIO
#include "render/ImageIO.h"
#endif

namespace {

namespace os = dino8::kernel::outscape;
namespace fs = std::filesystem;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }

os::Channel MakeChannel(std::initializer_list<os::Keyframe> keys) {
  os::Channel c;
  for (const os::Keyframe& k : keys) os::InsertKey(c, k.time, k.value, k.interp);
  return c;
}

// Small deterministic generator (64-bit LCG, Knuth MMIX constants) so the 100 trials are reproducible.
struct Rng {
  uint64_t s;
  explicit Rng(uint64_t seed) : s(seed) {}
  uint64_t Next() {
    s = s * 6364136223846793005ULL + 1442695040888963407ULL;
    return s >> 11;
  }
  double Unit() { return static_cast<double>(Next()) / 9007199254740992.0; }  // [0, 1)
  int Int(int n) { return static_cast<int>(Next() % static_cast<uint64_t>(n)); }
};

}  // namespace

// Channel interpolation. Clauses: empty channel is 0; a single key is held everywhere; first value held before the first key
// and last value after the last; every mode returns the key value exactly at a key time; Linear is the straight line; Constant
// holds the start key until the next key; Smooth is the cubic Hermite segment with finite-difference end tangents (reproduces a
// quadratic exactly between interior keys of uniform spacing, one-sided tangent at the ends); the slope is continuous through
// keys (C1) and equals the finite-difference tangent; the interpolation mode of a key governs the segment that starts there;
// inserting at an existing time replaces the key and the channel stays sorted.
D8_EXTRA_TEST(Sq9OutscapeChannelInterpolationClosedForms) {
  using os::KeyInterp;
  Chk(Near(os::EvaluateChannel(os::Channel{}, 3.0), 0.0, 0.0), "an empty channel evaluates to 0");
  {
    const os::Channel one = MakeChannel({{2.0, 7.5, KeyInterp::Smooth}});
    Chk(os::EvaluateChannel(one, -10) == 7.5 && os::EvaluateChannel(one, 2.0) == 7.5 && os::EvaluateChannel(one, 99) == 7.5,
        "a single key holds its value at every time");
  }
  // Linear: (1, 2) -> (5, 10): slope 2. t=0 holds 2 (before the first key); t=3 -> 6; t=4.5 -> 9; t=9 holds 10.
  const os::Channel lin = MakeChannel({{1.0, 2.0, KeyInterp::Linear}, {5.0, 10.0, KeyInterp::Linear}});
  Chk(os::EvaluateChannel(lin, 0.0) == 2.0 && os::EvaluateChannel(lin, 9.0) == 10.0, "before the first key the first value is held, after the last key the last");
  Chk(Near(os::EvaluateChannel(lin, 3.0), 6.0, 1e-15) && Near(os::EvaluateChannel(lin, 4.5), 9.0, 1e-15), "linear: 6 at t=3 and 9 at t=4.5");
  Chk(os::EvaluateChannel(lin, 1.0) == 2.0 && os::EvaluateChannel(lin, 5.0) == 10.0, "linear: the key values are returned exactly at the key times");
  Chk(Near(os::EvaluateChannelSlope(lin, 3.0), 2.0, 1e-15), "linear slope is 2");
  // Constant: the start key's value holds up to (not including) the next key time.
  const os::Channel con = MakeChannel({{0.0, 2.0, KeyInterp::Constant}, {4.0, 10.0, KeyInterp::Constant}, {6.0, -1.0, KeyInterp::Constant}});
  Chk(os::EvaluateChannel(con, 0.0) == 2.0 && os::EvaluateChannel(con, 3.999) == 2.0 && os::EvaluateChannel(con, 4.0) == 10.0 &&
          os::EvaluateChannel(con, 5.5) == 10.0 && os::EvaluateChannel(con, 6.0) == -1.0,
      "constant: holds 2 until t=4, then 10 until t=6, then -1");
  Chk(os::EvaluateChannelSlope(con, 2.0) == 0.0, "a constant segment has slope 0");
  // The mode of a key governs the segment that starts at it: (0,0,Linear) (2,2,Constant) (4,10): t=1 -> 1 (line), t=3 -> 2 (held).
  const os::Channel mixed = MakeChannel({{0.0, 0.0, KeyInterp::Linear}, {2.0, 2.0, KeyInterp::Constant}, {4.0, 10.0, KeyInterp::Linear}});
  Chk(Near(os::EvaluateChannel(mixed, 1.0), 1.0, 1e-15) && os::EvaluateChannel(mixed, 3.0) == 2.0, "mixed modes: line then hold (1 at t=1, 2 at t=3)");
  // Smooth on x(t) = t^2 sampled at t = 0..4 (values 0,1,4,9,16). Finite-difference tangents at interior keys: (v[i+1]-v[i-1])/2 =
  // t_{i+1} + t_{i-1} over 2 = 2 t_i = the exact slope of t^2, so the Hermite segment reproduces t^2 exactly on [1,2] and [2,3].
  os::Channel sq;
  for (int i = 0; i <= 4; ++i) os::InsertKey(sq, i, static_cast<double>(i * i), KeyInterp::Smooth);
  Chk(Near(os::EvaluateChannel(sq, 1.5), 2.25, 1e-12) && Near(os::EvaluateChannel(sq, 2.25), 5.0625, 1e-12) && Near(os::EvaluateChannel(sq, 2.9), 8.41, 1e-12),
      "smooth reproduces t^2 exactly on interior segments (2.25, 5.0625, 8.41)");
  // End segment [0,1]: tangent at key 0 is one-sided (v1-v0)/(t1-t0) = 1 and at key 1 it is 2. Hermite at u = 0.5:
  // h00 = 0.5, h10 = 0.125, h01 = 0.5, h11 = -0.125 -> 0.5*0 + 0.125*1 + 0.5*1 - 0.125*2 = 0.375 (not the t^2 value 0.25).
  Chk(Near(os::EvaluateChannel(sq, 0.5), 0.375, 1e-12), "smooth first segment uses the one-sided end tangent: 0.375 at t=0.5");
  // Last segment [3,4]: tangent at 3 is 6, at 4 one-sided 7. u=0.5: 0.5*9 + 0.125*6 + 0.5*16 - 0.125*7 = 4.5 + 0.75 + 8 - 0.875 = 12.375.
  Chk(Near(os::EvaluateChannel(sq, 3.5), 12.375, 1e-12), "smooth last segment uses the one-sided end tangent: 12.375 at t=3.5");
  for (int i = 0; i <= 4; ++i) Chk(os::EvaluateChannel(sq, i) == static_cast<double>(i * i), "smooth returns each key value exactly at its key time");
  // C1 through the keys, on non-uniform keys (0,0) (1,1) (3,5) (4,2): tangents are (v[i+1]-v[i-1])/(t[i+1]-t[i-1]):
  // key1: (5-0)/(3-0) = 5/3; key2: (2-1)/(4-1) = 1/3. The slope just left and just right of the key and a numeric derivative agree with them.
  const os::Channel nu = MakeChannel({{0, 0, KeyInterp::Smooth}, {1, 1, KeyInterp::Smooth}, {3, 5, KeyInterp::Smooth}, {4, 2, KeyInterp::Smooth}});
  const double want1 = 5.0 / 3.0, want2 = 1.0 / 3.0;
  const double eps = 1e-6;
  const double l1 = (os::EvaluateChannel(nu, 1.0) - os::EvaluateChannel(nu, 1.0 - eps)) / eps;
  const double r1 = (os::EvaluateChannel(nu, 1.0 + eps) - os::EvaluateChannel(nu, 1.0)) / eps;
  Chk(Near(l1, want1, 1e-4) && Near(r1, want1, 1e-4), "smooth is C1 at key 1: both one-sided slopes equal 5/3");
  const double l2 = (os::EvaluateChannel(nu, 3.0) - os::EvaluateChannel(nu, 3.0 - eps)) / eps;
  const double r2 = (os::EvaluateChannel(nu, 3.0 + eps) - os::EvaluateChannel(nu, 3.0)) / eps;
  Chk(Near(l2, want2, 1e-4) && Near(r2, want2, 1e-4), "smooth is C1 at key 3: both one-sided slopes equal 1/3");
  Chk(Near(os::EvaluateChannelSlope(nu, 1.0), want1, 1e-12) && Near(os::EvaluateChannelSlope(nu, 3.0), want2, 1e-12), "the analytic slope at the keys equals the finite-difference tangents");
  Chk(Near(os::EvaluateChannelSlope(nu, 2.0), (os::EvaluateChannel(nu, 2.0 + 1e-6) - os::EvaluateChannel(nu, 2.0 - 1e-6)) / 2e-6, 1e-6), "the analytic slope inside a segment matches a central difference");
  Chk(os::EvaluateChannelSlope(nu, -1.0) == 0.0 && os::EvaluateChannelSlope(nu, 5.0) == 0.0, "the slope outside the key range is 0");
  // At the first key the slope is the one-sided end tangent (v1 - v0) / (t1 - t0) = 1.
  Chk(Near(os::EvaluateChannelSlope(nu, 0.0), 1.0, 1e-12), "the slope at the first key is the one-sided end tangent 1");
  Chk(Near(os::EvaluateChannelSlope(nu, 4.0), (os::EvaluateChannel(nu, 4.0) - os::EvaluateChannel(nu, 4.0 - 1e-6)) / 1e-6, 1e-4), "the slope at the last key is the slope of the segment that ends there");
  // A channel with one key or none has no slope anywhere.
  {
    const os::Channel one = MakeChannel({{2.0, 7.5, KeyInterp::Smooth}});
    Chk(os::EvaluateChannelSlope(one, 2.0) == 0.0 && os::EvaluateChannelSlope(one, 3.0) == 0.0 && os::EvaluateChannelSlope(os::Channel{}, 1.0) == 0.0, "the slope of a one-key or empty channel is 0");
  }
  // InsertKey keeps keys sorted and replaces a key at the same time.
  os::Channel c;
  os::InsertKey(c, 5.0, 1.0);
  os::InsertKey(c, 1.0, 2.0);
  os::InsertKey(c, 3.0, 3.0);
  os::InsertKey(c, 3.0, 9.0, KeyInterp::Smooth);
  Chk(c.keys.size() == 3 && c.keys[0].time == 1.0 && c.keys[1].time == 3.0 && c.keys[2].time == 5.0, "keys stay sorted and a key at an existing time replaces it (3 keys)");
  Chk(c.keys[1].value == 9.0 && c.keys[1].interp == KeyInterp::Smooth, "the replacing key brings its value and its mode");
}

namespace {

struct Spec {
  os::TrackOwner owner;
  std::string target, property;
};

// Names with the characters the escape exists for: spaces, percent signs, slashes, commas, a quote, a newline and a non-ASCII byte pair.
const std::vector<Spec>& NameBank() {
  static const std::vector<Spec> bank = {
      {os::TrackOwner::Camera, "Camera 1", "position.x"},     {os::TrackOwner::Camera, "Camera 1", "position.y"},
      {os::TrackOwner::Camera, "Camera 1", "position.z"},     {os::TrackOwner::Camera, "Camera 1", "target.x"},
      {os::TrackOwner::Camera, "Camera 1", "roll"},           {os::TrackOwner::Object, "Chair, 100% oak", "location.x"},
      {os::TrackOwner::Object, "Chair, 100% oak", "rotation.z"}, {os::TrackOwner::Object, "a/b\"c", "scale"},
      {os::TrackOwner::Object, "line\nbreak", "visible"},     {os::TrackOwner::Material, "Wood %20 matte", "roughness"},
      {os::TrackOwner::Material, "Wood %20 matte", "base.r"}, {os::TrackOwner::Material, "caf\xC3\xA9", "emission"},
      {os::TrackOwner::Material, "", "opacity"},
  };
  return bank;
}

bool SameBits(double a, double b) { return std::memcmp(&a, &b, sizeof a) == 0; }

os::Timeline RandomTimeline(Rng& rng, int totalKeys, bool linearOnly) {
  static const double kFps[] = {24.0, 25.0, 30.0, 60.0, 29.97};
  os::Timeline tl;
  tl.fps = kFps[rng.Int(5)];
  tl.durationSeconds = 60.0;
  const auto& bank = NameBank();
  const int nTracks = 5 + rng.Int(6);
  std::vector<int> pick;
  while (static_cast<int>(pick.size()) < nTracks) {
    const int p = rng.Int(static_cast<int>(bank.size()));
    if (std::find(pick.begin(), pick.end(), p) == pick.end()) pick.push_back(p);
  }
  for (int p : pick) {
    os::Track t;
    t.owner = bank[p].owner;
    t.target = bank[p].target;
    t.property = bank[p].property;
    tl.tracks.push_back(t);
  }
  // Spread exactly totalKeys keys over the tracks (at least one per track), times distinct inside a track.
  std::vector<int> count(tl.tracks.size(), 1);
  for (int i = static_cast<int>(tl.tracks.size()); i < totalKeys; ++i) ++count[rng.Int(static_cast<int>(tl.tracks.size()))];
  for (size_t ti = 0; ti < tl.tracks.size(); ++ti) {
    std::set<double> times;
    while (static_cast<int>(times.size()) < count[ti]) times.insert(rng.Unit() * 60.0);
    for (double tm : times) {
      const double mag = std::pow(10.0, rng.Unit() * 20.0 - 10.0);  // 1e-10 .. 1e10
      double v = (rng.Unit() - 0.5) * mag;
      if (rng.Int(17) == 0) v = -0.0;
      const int pickMode = linearOnly ? 1 + rng.Int(2) * 0 : rng.Int(3);
      const os::KeyInterp mode = pickMode == 0 ? os::KeyInterp::Constant : (pickMode == 1 ? os::KeyInterp::Linear : os::KeyInterp::Smooth);
      tl.tracks[ti].channel.keys.push_back({tm, v, mode});
    }
  }
  return tl;
}

// Splits text into lines.
std::vector<std::string> Lines(const std::string& t) {
  std::vector<std::string> out;
  std::string cur;
  for (char ch : t) {
    if (ch == '\n') {
      out.push_back(cur);
      cur.clear();
    } else {
      cur += ch;
    }
  }
  if (!cur.empty()) out.push_back(cur);
  return out;
}

}  // namespace

// Timeline save, reload and export. Clauses (row D8-RHINO-PAIN-0107, "a 60-second animation with 100 keyframes saves, reloads
// and exports with 0 lost keyframes in 100 trials"): camera, object and material tracks; each trial holds exactly 100 keys over
// 60 seconds; the saved text has the documented line structure (checked by a reader written here); reloading gives every
// track name, owner, key time, key value and mode back bit for bit, so 0 keys are lost; the export has one row per frame and
// one column per track with the channel value; malformed files are refused and leave the target untouched.
D8_EXTRA_TEST(Sq9OutscapeTimelineSavesReloadsAndExportsHundredKeysInHundredTrials) {
  int lostTrials = 0, keysTotal = 0;
  bool structureOk = true, bitsOk = true, namesOk = true, exportOk = true, linesOk = true;
  for (int trial = 0; trial < 100; ++trial) {
    Rng rng(0x5eed0000ULL + static_cast<uint64_t>(trial));
    const os::Timeline tl = RandomTimeline(rng, 100, false);
    size_t keys = 0;
    for (const os::Track& t : tl.tracks) keys += t.channel.keys.size();
    if (keys != 100) linesOk = false;
    keysTotal += static_cast<int>(keys);
    const std::string text = os::SerializeTimeline(tl);

    // Independent reader of the documented text form.
    {
      const std::vector<std::string> ln = Lines(text);
      size_t trackLines = 0, keyLines = 0;
      if (ln.size() < 3 || ln[0] != "dino8-timeline 1" || ln[1].rfind("fps ", 0) != 0 || ln[2].rfind("duration ", 0) != 0) structureOk = false;
      if (ln.size() >= 3 && std::strtod(ln[1].c_str() + 4, nullptr) != tl.fps) structureOk = false;
      if (ln.size() >= 3 && std::strtod(ln[2].c_str() + 9, nullptr) != 60.0) structureOk = false;
      for (size_t i = 3; i < ln.size(); ++i) {
        if (ln[i].rfind("track ", 0) == 0) ++trackLines;
        else if (ln[i].rfind("key ", 0) == 0) ++keyLines;
        else structureOk = false;
      }
      if (trackLines != tl.tracks.size() || keyLines != 100) structureOk = false;
      if (text.find('\n', 0) == std::string::npos || text.back() != '\n') structureOk = false;
    }

    os::Timeline back;
    std::string err;
    const bool parsed = os::ParseTimeline(text, &back, &err);
    bool lost = !parsed;
    if (parsed) {
      if (back.tracks.size() != tl.tracks.size() || !SameBits(back.fps, tl.fps) || !SameBits(back.durationSeconds, tl.durationSeconds)) lost = true;
      for (size_t i = 0; parsed && i < tl.tracks.size() && i < back.tracks.size(); ++i) {
        const os::Track& a = tl.tracks[i];
        const os::Track& b = back.tracks[i];
        if (a.owner != b.owner || a.target != b.target || a.property != b.property) namesOk = false;
        if (a.channel.keys.size() != b.channel.keys.size()) {
          lost = true;
          continue;
        }
        for (size_t k = 0; k < a.channel.keys.size(); ++k) {
          const os::Keyframe& ka = a.channel.keys[k];
          const os::Keyframe& kb = b.channel.keys[k];
          if (!SameBits(ka.time, kb.time) || !SameBits(ka.value, kb.value) || ka.interp != kb.interp) bitsOk = false;
        }
      }
    }
    if (lost) ++lostTrials;
  }
  Chk(keysTotal == 10000 && linesOk, "every trial holds exactly 100 keys (10000 keys in 100 trials)");
  Chk(lostTrials == 0, "0 lost keyframes in 100 trials: every saved timeline reloads with all its tracks and keys");
  Chk(structureOk, "the saved text has the header, fps, duration, one track line per track and one key line per key");
  Chk(bitsOk, "every key time, value (including -0.0 and extreme magnitudes) and mode reloads bit for bit");
  Chk(namesOk, "owners and names (spaces, percent signs, commas, slashes, quotes, newlines, UTF-8, empty) survive the escape");

  // Export: linear and constant keys only so the expected value is a hand-written lerp / hold, independent of EvaluateChannel.
  for (int trial = 0; trial < 5; ++trial) {
    Rng rng(0xe5900000ULL + static_cast<uint64_t>(trial));
    os::Timeline tl = RandomTimeline(rng, 100, true);
    for (os::Track& t : tl.tracks)
      for (os::Keyframe& k : t.channel.keys) k.value = std::floor(k.value) / 8.0;  // modest exact binary fractions
    const std::string csv = os::ExportTimelineCsv(tl);
    const std::vector<std::string> ln = Lines(csv);
    const int frames = static_cast<int>(std::floor(60.0 * tl.fps + 0.5));
    if (static_cast<int>(ln.size()) != frames + 1) exportOk = false;
    if (ln.empty() || ln[0].rfind("frame,time,", 0) != 0) {
      exportOk = false;
      continue;
    }
    // header: one column per track, in track order, "<owner>/<target>/<property>" with %-escapes
    size_t commas = 0;
    for (char ch : ln[0]) commas += ch == ',';
    if (commas != tl.tracks.size() + 1) exportOk = false;
    for (int f = 0; f < frames && f + 1 < static_cast<int>(ln.size()); f += 37) {
      std::vector<std::string> cell;
      std::string cur;
      for (char ch : ln[f + 1]) {
        if (ch == ',') { cell.push_back(cur); cur.clear(); } else cur += ch;
      }
      cell.push_back(cur);
      if (cell.size() != tl.tracks.size() + 2 || std::atoi(cell[0].c_str()) != f) { exportOk = false; continue; }
      const double time = f / tl.fps;
      if (!Near(std::strtod(cell[1].c_str(), nullptr), time, 1e-12)) exportOk = false;
      for (size_t ti = 0; ti < tl.tracks.size(); ++ti) {
        const auto& ks = tl.tracks[ti].channel.keys;
        double want;
        if (time <= ks.front().time) want = ks.front().value;
        else if (time >= ks.back().time) want = ks.back().value;
        else {
          size_t hi = 1;
          while (ks[hi].time < time) ++hi;
          const os::Keyframe& a = ks[hi - 1];
          const os::Keyframe& b = ks[hi];
          if (b.time == time) want = b.value;
          else if (a.interp == os::KeyInterp::Constant) want = a.value;
          else want = a.value + (b.value - a.value) * ((time - a.time) / (b.time - a.time));
        }
        if (!Near(std::strtod(cell[ti + 2].c_str(), nullptr), want, 1e-9 * std::max(1.0, std::fabs(want)))) exportOk = false;
      }
    }
  }
  Chk(exportOk, "the export has one row per frame, one column per track, and the expected hand-computed values");

  // Name escaping: every byte except letters, digits and ". _ -" becomes %XX (upper-case hex); an empty name is "%"; the reverse accepts both hex cases and refuses a
  // truncated or non-hex escape.
  {
    Chk(os::EscapeToken("a_b-c.d e%") == "a_b-c.d%20e%25" && os::EscapeToken("") == "%" && os::EscapeToken("caf\xC3\xA9") == "caf%C3%A9" && os::EscapeToken("x/y,z") == "x%2Fy%2Cz",
        "escaping keeps letters, digits and . _ - and writes every other byte as %XX: a_b-c.d%20e%25, caf%C3%A9, x%2Fy%2Cz, empty -> %");
    std::string back;
    Chk(os::UnescapeToken("a_b-c.d%20e%25", &back) && back == "a_b-c.d e%" && os::UnescapeToken("%", &back) && back.empty() && os::UnescapeToken("x%2fy%2Cz", &back) && back == "x/y,z",
        "unescaping reverses it, accepts lower-case hex and reads a lone % as the empty name");
    Chk(!os::UnescapeToken("ab%2", &back) && !os::UnescapeToken("ab%", &back + 0) && !os::UnescapeToken("a%G1b", &back) && !os::UnescapeToken("a%1Gb", &back), "a truncated or non-hex escape is refused");
  }
  // Slow clips export one row per frame too: 10 s at 0.5 fps is 5 rows (frames at 0, 2, 4, 6, 8 s); 3 s at 1 fps is 3 rows.
  {
    os::Timeline slow;
    slow.fps = 0.5;
    slow.durationSeconds = 10.0;
    os::Track t;
    t.owner = os::TrackOwner::Material;
    t.target = "m";
    t.property = "p";
    os::InsertKey(t.channel, 0.0, 0.0);
    os::InsertKey(t.channel, 10.0, 10.0);
    slow.tracks.push_back(t);
    const std::vector<std::string> ln = Lines(os::ExportTimelineCsv(slow));
    Chk(ln.size() == 6 && ln[0] == "frame,time,material/m/p" && ln[1].rfind("0,0,0", 0) == 0 && ln[3].rfind("2,4,4", 0) == 0 && ln[5].rfind("4,8,8", 0) == 0, "10 s at 0.5 fps exports 5 rows: frame 2 at 4 s has the value 4, frame 4 at 8 s the value 8");
    slow.fps = 1.0;
    slow.durationSeconds = 3.0;
    Chk(Lines(os::ExportTimelineCsv(slow)).size() == 4, "3 s at 1 fps exports 3 rows");
  }
  // Refusals leave the target untouched.
  {
    os::Timeline sentinel;
    sentinel.fps = 12345.0;
    const std::string good = "dino8-timeline 1\nfps 24\nduration 10\ntrack camera cam position.x 2\nkey 0 1 linear\nkey 5 2 smooth\n";
    os::Timeline ok;
    std::string err;
    Chk(os::ParseTimeline(good, &ok, &err) && ok.tracks.size() == 1 && ok.tracks[0].channel.keys.size() == 2 && ok.fps == 24.0 && ok.durationSeconds == 10.0,
        "a hand-written minimal file loads (1 track, 2 keys)");
    Chk(ok.tracks[0].channel.keys[1].value == 2.0 && ok.tracks[0].channel.keys[1].time == 5.0 && ok.tracks[0].channel.keys[1].interp == os::KeyInterp::Smooth,
        "the hand-written file's second key is (5, 2, smooth)");
    const char* bad[] = {
        "dino8-timeline 2\nfps 24\nduration 10\n",
        "dino8-timeline 1\n",
        "dino8-timeline 1\nfps 24\n",
        "dino8-timeline 1\nfps x\nduration 10\n",
        "dino8-timeline 1\nrate 24\nduration 10\n",
        "dino8-timeline 1\nfps 24\nlength 10\n",
        "dino8-timeline 1\nfps 24\nduration 10\ntrack camera cam position.x 3\nkey 0 1 linear\nkey 5 2 smooth\n",
        "dino8-timeline 1\nfps 24\nduration 10\ntrack camera cam position.x 2\nkey 5 1 linear\nkey 5 2 smooth\n",
        "dino8-timeline 1\nfps 24\nduration 10\ntrack camera cam position.x 2\nkey 5 1 linear\nkey 4 2 smooth\n",
        "dino8-timeline 1\nfps 24\nduration 10\ntrack light cam position.x 0\n",
        "dino8-timeline 1\nfps 24\nduration 10\ntrack camera cam position.x 1\nkey 5 1 spline\n",
        "dino8-timeline 1\nfps 24\nduration 10\nsegment camera cam position.x 0\n",
        "dino8-timeline 1\nfps 24\nduration 10\ntrack camera c%ZZm position.x 0\n",
        "dino8-timeline 1\nfps 24\nduration 10\ntrack camera cam%4 position.x 0\n",
        "",
    };
    int refused = 0;
    for (const char* b : bad) {
      os::Timeline s = sentinel;
      std::string e;
      if (!os::ParseTimeline(b, &s, &e) && s.fps == 12345.0 && !e.empty()) ++refused;
    }
    Chk(refused == 15, "15 malformed files (header, missing lines, bad number, wrong fps or duration tag, key count, equal or decreasing times, line tag, owner, mode, escapes, empty) are all refused with a message and leave the target untouched");
  }
}

// Fly-through. Clauses (row D8-ARCHICAD-VIZ-0011 as narrowed): a clip of N frames at fps has round(duration * fps) frames and
// frame i is at i / fps; placed cameras at key frames are passed through exactly; the in-between frames follow a path that is C1
// at every key; an N-frame animation written as an image sequence gives exactly N files named stem_<number>.ext with frame
// numbers counted from the first number and zero padded, each holding the pixels of its own frame.
D8_EXTRA_TEST(Sq9OutscapeFlyThroughFramesPassThroughKeyCamerasAndWriteTheSequence) {
  // Frame counts: 2.5 s at 24 fps is 60 frames; 1 s at 30 fps is 30; 10 s at 29.97 fps is 299.7 -> 300; 0.5 s at 25 fps is 12.5 -> 13 (halves up);
  // zero, negative or non-finite inputs have no frames.
  Chk(os::FrameCount(2.5, 24.0) == 60 && os::FrameCount(1.0, 30.0) == 30 && os::FrameCount(10.0, 29.97) == 300 && os::FrameCount(0.5, 25.0) == 13,
      "frame counts: 60, 30, 300, 13");
  Chk(os::FrameCount(0.0, 24.0) == 0 && os::FrameCount(-1.0, 24.0) == 0 && os::FrameCount(5.0, 0.0) == 0 && os::FrameCount(5.0, -24.0) == 0 &&
          os::FrameCount(std::nan(""), 24.0) == 0 && os::FrameCount(5.0, std::nan("")) == 0 && os::FrameCount(INFINITY, 24.0) == 0,
      "no frames for zero, negative or non-finite duration or fps");
  Chk(Near(os::FrameTime(0, 24.0), 0.0, 0.0) && Near(os::FrameTime(30, 24.0), 1.25, 1e-15) && Near(os::FrameTime(59, 24.0), 59.0 / 24.0, 1e-15),
      "frame times: 0, 1.25 s for frame 30 at 24 fps, 59/24 s for the last frame");
  Chk(os::FrameFileName("fly", 0, 1, 4, "ppm") == "fly_0001.ppm" && os::FrameFileName("fly", 59, 1, 4, "ppm") == "fly_0060.ppm" &&
          os::FrameFileName("fly", 9998, 1, 4, "png") == "fly_9999.png" && os::FrameFileName("fly", 9999, 1, 4, "png") == "fly_10000.png" &&
          os::FrameFileName("a b", 7, 0, 3, "exr") == "a b_007.exr" && os::FrameFileName("x", 3, 100, 1, "bmp") == "x_103.bmp" && os::FrameFileName("x", 3, 0, 0, "bmp") == "x_3.bmp",
      "file names: zero padded to the width, wider numbers never truncated, first number honoured, width below 1 means 1");

  // Five placed cameras on a 60-frame clip at 24 fps: key frames 0, 15, 30, 45, 59 (times n/24). Positions (x, y, z):
  const int keyFrames[5] = {0, 15, 30, 45, 59};
  const double kx[5] = {0, 8, 20, 22, 30}, ky[5] = {0, 5, 5, 15, 20}, kz[5] = {1.6, 1.6, 3.0, 3.0, 1.6};
  os::CameraRig rig;
  for (int i = 0; i < 5; ++i) {
    const double t = keyFrames[i] / 24.0;
    os::InsertKey(rig.position[0], t, kx[i], os::KeyInterp::Smooth);
    os::InsertKey(rig.position[1], t, ky[i], os::KeyInterp::Smooth);
    os::InsertKey(rig.position[2], t, kz[i], os::KeyInterp::Smooth);
    os::InsertKey(rig.target[0], t, kx[i] + 1.0, os::KeyInterp::Smooth);
    os::InsertKey(rig.target[1], t, ky[i] + 10.0, os::KeyInterp::Smooth);
    os::InsertKey(rig.target[2], t, 1.6, os::KeyInterp::Smooth);
  }
  bool exactAtKeys = true;
  for (int i = 0; i < 5; ++i) {
    const os::Pt3 p = os::RigPosition(rig, keyFrames[i] / 24.0);
    const os::Pt3 g = os::RigTarget(rig, keyFrames[i] / 24.0);
    if (p.x != kx[i] || p.y != ky[i] || p.z != kz[i] || g.x != kx[i] + 1.0 || g.y != ky[i] + 10.0 || g.z != 1.6) exactAtKeys = false;
  }
  Chk(exactAtKeys, "the five placed cameras are passed through exactly at their key frames");
  // In-between frames: 14 between the first two keys (frames 1..14), all different from the keys and between them for this monotone x track.
  int inBetween = 0;
  bool inside = true;
  for (int f = 1; f < 15; ++f) {
    ++inBetween;
    const double x = os::RigPosition(rig, f / 24.0).x;
    if (!(x > 0.0 && x < 8.0)) inside = false;
  }
  Chk(inBetween == 14 && inside, "14 in-between frames between the key frames 0 and 15 lie strictly between the two placed positions in x");
  // C1 at each interior key frame: x slope left and right of the key equals the finite-difference tangent of the neighbouring keys,
  // (x[i+1] - x[i-1]) / (t[i+1] - t[i-1]) (derived here from the key table, not read from the rig).
  bool c1 = true;
  for (int i = 1; i <= 3; ++i) {
    const double ta = keyFrames[i - 1] / 24.0, tb = keyFrames[i + 1] / 24.0, t = keyFrames[i] / 24.0;
    const double wantX = (kx[i + 1] - kx[i - 1]) / (tb - ta);
    const double wantY = (ky[i + 1] - ky[i - 1]) / (tb - ta);
    const double e = 1e-6;
    const os::Pt3 lm = os::RigPosition(rig, t - e), c0 = os::RigPosition(rig, t), rp = os::RigPosition(rig, t + e);
    if (!Near((c0.x - lm.x) / e, wantX, 1e-3) || !Near((rp.x - c0.x) / e, wantX, 1e-3)) c1 = false;
    if (!Near((c0.y - lm.y) / e, wantY, 1e-3) || !Near((rp.y - c0.y) / e, wantY, 1e-3)) c1 = false;
  }
  Chk(c1, "the camera path is C1 at the three interior key cameras (slopes match the neighbour finite differences)");
  // Hand-worked in-between value of the first segment: x keys 0 (t=0) and 8 (t=15/24); end tangent (8 - 0)/(15/24) = 12.8 (one-sided), tangent at key 1 (20 - 0)/(30/24) = 16.
  // Hermite at u = 0.5 over dt = 0.625: 0.5 * 0 + 0.125 * dt * 12.8 + 0.5 * 8 - 0.125 * dt * 16 = 1 + 4 - 1.25 = 3.75.
  Chk(Near(os::RigPosition(rig, 7.5 / 24.0).x, 3.75, 1e-12), "the in-between frame halfway through the first segment has x = 3.75 (Hermite with the one-sided start tangent)");
  // Contrast: the Linear mode has a corner at the same keys, so the C1 check above is meaningful.
  {
    os::Channel lx;
    for (int i = 0; i < 5; ++i) os::InsertKey(lx, keyFrames[i] / 24.0, kx[i], os::KeyInterp::Linear);
    const double t = keyFrames[1] / 24.0, e = 1e-6;
    const double left = (os::EvaluateChannel(lx, t) - os::EvaluateChannel(lx, t - e)) / e;
    const double right = (os::EvaluateChannel(lx, t + e) - os::EvaluateChannel(lx, t)) / e;
    Chk(Near(left, 12.8, 1e-3) && Near(right, 19.2, 1e-3), "negative control: linear interpolation has a corner at key 1, slopes 8/(15/24) = 12.8 and 12/(15/24) = 19.2");
    Chk(Near(os::EvaluateChannel(lx, 7.5 / 24.0), 4.0, 1e-12), "and goes straight through the middle of the first segment (x = 4)");
  }

#ifdef DINO8_TEST_HAS_IMAGEIO
  // Image sequence: 60 frames, each a 4 x 2 PPM whose first pixel encodes the frame index.
  const fs::path dir = fs::temp_directory_path() / "dino8_sq9_flythrough_seq";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  const int frames = os::FrameCount(2.5, 24.0);
  bool wroteAll = true;
  for (int f = 0; f < frames; ++f) {
    std::vector<unsigned char> rgb(4 * 2 * 3, static_cast<unsigned char>(200));
    rgb[0] = static_cast<unsigned char>(f);
    rgb[1] = static_cast<unsigned char>((f * 3) % 256);
    rgb[2] = static_cast<unsigned char>(255 - f);
    std::string err;
    const std::string path = (dir / os::FrameFileName("fly", f, 1, 4, "ppm")).string();
    if (!dino8::app::SaveImageRGB(path, 4, 2, rgb, err)) wroteAll = false;
  }
  Chk(wroteAll, "all 60 frames were written");
  std::set<std::string> names;
  for (const auto& e : fs::directory_iterator(dir)) names.insert(e.path().filename().string());
  std::set<std::string> want;
  for (int n = 1; n <= 60; ++n) {
    char b[32];
    std::snprintf(b, sizeof b, "fly_%04d.ppm", n);
    want.insert(b);
  }
  Chk(names == want, "the folder holds exactly fly_0001.ppm .. fly_0060.ppm: 60 frames, no extras");
  bool pixelsOk = true;
  for (int f = 0; f < frames && pixelsOk; ++f) {
    char b[32];
    std::snprintf(b, sizeof b, "fly_%04d.ppm", f + 1);
    FILE* fp = std::fopen((dir / b).string().c_str(), "rb");
    if (!fp) { pixelsOk = false; break; }
    std::vector<unsigned char> d;
    unsigned char buf[256];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, fp)) > 0) d.insert(d.end(), buf, buf + n);
    std::fclose(fp);
    // Netpbm P6: "P6" whitespace width whitespace height whitespace maxval single-whitespace raster
    size_t p = 0;
    auto token = [&]() {
      while (p < d.size() && (d[p] == ' ' || d[p] == '\n' || d[p] == '\t' || d[p] == '\r')) ++p;
      std::string t;
      while (p < d.size() && !(d[p] == ' ' || d[p] == '\n' || d[p] == '\t' || d[p] == '\r')) t += static_cast<char>(d[p++]);
      return t;
    };
    const std::string magic = token(), w = token(), h = token(), mx = token();
    ++p;  // the single whitespace after maxval
    if (magic != "P6" || w != "4" || h != "2" || mx != "255" || d.size() != p + 24) { pixelsOk = false; break; }
    if (d[p] != static_cast<unsigned char>(f) || d[p + 1] != static_cast<unsigned char>((f * 3) % 256) || d[p + 2] != static_cast<unsigned char>(255 - f) || d[p + 3] != 200 || d[p + 23] != 200) pixelsOk = false;
  }
  Chk(pixelsOk, "each file is a valid 4x2 P6 image holding the pixel of its own frame");
  fs::remove_all(dir, ec);
#endif
}

// Snap Keys on selected keys (graph editor: value channel; dope sheet: one or several channels of an action). Clauses: the three
// modes move the selected keys' times to the current frame, the nearest whole frame, or the nearest whole second (halves round
// up); only selected keys move; values and interpolation modes never change; a snapped key landing on another key's time
// replaces an unselected key and the later of two selected keys wins; the input channel is not modified (it is the undo state);
// an empty selection changes nothing; a short selection list means the rest are unselected.
D8_EXTRA_TEST(Sq9OutscapeSnapKeysMovesOnlySelectedKeysToFramesOrSeconds) {
  using os::KeyInterp;
  using os::SnapMode;
  // fps 24: frame length 1/24 = 0.0416667 s. Keys: t = 0.30 (7.2 frames -> frame 7 = 0.291667), 1.49 (35.76 -> 36 = 1.5),
  // 2.51 (60.24 -> 60 = 2.5), 3.9 (93.6 -> 94 = 3.916667); values 1.5, 2.25, 3.75, 4.125 with modes lin, smooth, const, lin.
  const os::Channel in = MakeChannel({{0.30, 1.5, KeyInterp::Linear}, {1.49, 2.25, KeyInterp::Smooth}, {2.51, 3.75, KeyInterp::Constant}, {3.9, 4.125, KeyInterp::Linear}});
  const os::Channel backup = in;
  {
    const os::Channel out = os::SnapKeys(in, {true, false, true, true}, SnapMode::NearestFrame, 24.0, 0.0);
    Chk(out.keys.size() == 4, "nearest frame: still 4 keys");
    Chk(Near(out.keys[0].time, 7.0 / 24.0, 1e-15), "nearest frame: key 0.30 -> frame 7 = 7/24 s");
    Chk(out.keys[1].time == 1.49, "nearest frame: the unselected key keeps 1.49");
    Chk(Near(out.keys[2].time, 2.5, 1e-15), "nearest frame: key 2.51 -> frame 60 = 2.5 s");
    Chk(Near(out.keys[3].time, 94.0 / 24.0, 1e-15), "nearest frame: key 3.9 -> frame 94 = 94/24 s");
    Chk(out.keys[0].value == 1.5 && out.keys[1].value == 2.25 && out.keys[2].value == 3.75 && out.keys[3].value == 4.125, "snapping never changes a value");
    Chk(out.keys[0].interp == KeyInterp::Linear && out.keys[1].interp == KeyInterp::Smooth && out.keys[2].interp == KeyInterp::Constant && out.keys[3].interp == KeyInterp::Linear,
        "snapping never changes an interpolation mode");
  }
  {
    // Nearest second: 0.30 -> 0, 1.49 -> 1, 2.51 -> 3, 3.9 -> 4; halves round up: 0.5 -> 1, 2.5 -> 3, 1.5 -> 2.
    const os::Channel out = os::SnapKeys(in, {true, true, true, true}, SnapMode::NearestSecond, 24.0, 0.0);
    Chk(out.keys[0].time == 0.0 && out.keys[1].time == 1.0 && out.keys[2].time == 3.0 && out.keys[3].time == 4.0, "nearest second: 0.30 -> 0, 1.49 -> 1, 2.51 -> 3, 3.9 -> 4");
    const os::Channel halves = MakeChannel({{0.5, 1}, {1.5, 2}, {2.5, 3}});
    const os::Channel h = os::SnapKeys(halves, {true, true, true}, SnapMode::NearestSecond, 24.0, 0.0);
    Chk(h.keys.size() == 3 && h.keys[0].time == 1.0 && h.keys[1].time == 2.0 && h.keys[2].time == 3.0, "halves of a second round up: 0.5 -> 1, 1.5 -> 2, 2.5 -> 3");
    // The frame rate does not matter for whole seconds.
    const os::Channel h60 = os::SnapKeys(in, {true, true, true, true}, SnapMode::NearestSecond, 60.0, 0.0);
    Chk(h60.keys[2].time == 3.0 && h60.keys[0].time == 0.0, "nearest second does not depend on the frame rate");
  }
  {
    // Negative times round the same way (halves up): -2.5 -> -2, -1.5 -> -1, 3.2 -> 3; at fps 4 -0.125 -> 0 (half up) and -0.375 -> -0.25.
    const os::Channel neg = MakeChannel({{-2.5, 1}, {-1.5, 2}, {3.2, 3}});
    const os::Channel out = os::SnapKeys(neg, {true, true, true}, SnapMode::NearestSecond, 24.0, 0.0);
    Chk(out.keys.size() == 3 && out.keys[0].time == -2.0 && out.keys[1].time == -1.0 && out.keys[2].time == 3.0, "negative times snap to whole seconds with halves up: -2.5 -> -2, -1.5 -> -1");
    const os::Channel negf = MakeChannel({{-0.375, 1}, {-0.125, 2}});
    const os::Channel o2 = os::SnapKeys(negf, {true, true}, SnapMode::NearestFrame, 4.0, 0.0);
    Chk(o2.keys.size() == 2 && o2.keys[0].time == -0.25 && o2.keys[1].time == 0.0, "negative times snap to frames with halves up: -0.375 -> -0.25, -0.125 -> 0");
  }
  {
    // Halves of a frame at fps 4 (frame length 0.25): 0.125 -> 0.25 (frame 0.5 rounds up to 1); 0.375 -> 0.5; 0.625 -> 0.75.
    const os::Channel half = MakeChannel({{0.125, 1}, {0.375, 2}, {0.625, 3}});
    const os::Channel out = os::SnapKeys(half, {true, true, true}, SnapMode::NearestFrame, 4.0, 0.0);
    Chk(out.keys[0].time == 0.25 && out.keys[1].time == 0.5 && out.keys[2].time == 0.75, "halves of a frame round up (fps 4: 0.125 -> 0.25, 0.375 -> 0.5, 0.625 -> 0.75)");
  }
  {
    // Current frame: every selected key goes to the same time; the later selected key in the channel wins, with its value.
    const os::Channel out = os::SnapKeys(in, {false, true, true, false}, SnapMode::CurrentFrame, 24.0, 2.0);
    Chk(out.keys.size() == 3, "two selected keys moved to the current frame leave one key there (3 keys)");
    Chk(out.keys[0].time == 0.30 && out.keys[1].time == 2.0 && out.keys[2].time == 3.9, "current frame: keys at 0.30, 2.0 and 3.9");
    Chk(out.keys[1].value == 3.75 && out.keys[1].interp == KeyInterp::Constant, "the later selected key (value 3.75, constant) wins at the current frame");
  }
  {
    // A selected key landing on an unselected key replaces it, whether that key comes earlier or later in the channel.
    const os::Channel c = MakeChannel({{1.0, 10}, {1.9, 20}, {2.0, 30}, {3.0, 40}});
    const os::Channel a = os::SnapKeys(c, {false, true, false, false}, SnapMode::NearestSecond, 24.0, 0.0);  // 1.9 -> 2.0 lands on the later unselected key at 2.0
    Chk(a.keys.size() == 3 && a.keys[1].time == 2.0 && a.keys[1].value == 20 && a.keys[0].value == 10 && a.keys[2].value == 40, "a selected key landing on a later unselected key replaces it (value 20 at t=2)");
    const os::Channel b = os::SnapKeys(c, {false, true, false, false}, SnapMode::CurrentFrame, 24.0, 3.0);  // 1.9 -> 3.0 lands on the later unselected key at 3.0
    Chk(b.keys.size() == 3 && b.keys[2].time == 3.0 && b.keys[2].value == 20, "an unselected key later in the channel does not displace the selected key moved onto it");
    const os::Channel e = os::SnapKeys(c, {false, true, false, false}, SnapMode::CurrentFrame, 24.0, 1.0);  // 1.9 -> 1.0 lands on the earlier unselected key at 1.0
    Chk(e.keys.size() == 3 && e.keys[0].time == 1.0 && e.keys[0].value == 20 && e.keys[1].value == 30 && e.keys[2].value == 40, "a selected key landing on an earlier unselected key replaces it (value 20 at t=1)");
  }
  {
    // Nothing selected, empty list and short list.
    const os::Channel none = os::SnapKeys(in, {false, false, false, false}, SnapMode::NearestFrame, 24.0, 0.0);
    bool same = none.keys.size() == in.keys.size();
    for (size_t i = 0; same && i < in.keys.size(); ++i) same = none.keys[i].time == in.keys[i].time && none.keys[i].value == in.keys[i].value;
    Chk(same, "an empty selection changes nothing");
    const os::Channel sparse = os::SnapKeys(in, {true}, SnapMode::NearestSecond, 24.0, 0.0);
    Chk(sparse.keys[0].time == 0.0 && sparse.keys[1].time == 1.49 && sparse.keys[3].time == 3.9, "a selection list shorter than the channel leaves the rest unselected");
    const os::Channel emptyIn = os::SnapKeys(os::Channel{}, {}, SnapMode::NearestFrame, 24.0, 0.0);
    Chk(emptyIn.keys.empty(), "snapping an empty channel gives an empty channel");
  }
  // Undo: the input is untouched, so restoring it is one step.
  bool untouched = backup.keys.size() == in.keys.size();
  for (size_t i = 0; untouched && i < in.keys.size(); ++i) untouched = backup.keys[i].time == in.keys[i].time && backup.keys[i].value == in.keys[i].value && backup.keys[i].interp == in.keys[i].interp;
  Chk(untouched, "the original channel is not modified by snapping (keeping it is the undo state)");
  // Dope sheet: an action of three channels snapped together by the same selection rule per channel keeps each channel's own result.
  {
    const os::Channel c1 = MakeChannel({{0.4, 1}, {1.6, 2}});
    const os::Channel c2 = MakeChannel({{0.6, 5}, {2.4, 6}});
    const os::Channel s1 = os::SnapKeys(c1, {true, true}, SnapMode::NearestSecond, 24.0, 0.0);
    const os::Channel s2 = os::SnapKeys(c2, {true, false}, SnapMode::NearestSecond, 24.0, 0.0);
    Chk(s1.keys[0].time == 0.0 && s1.keys[1].time == 2.0 && s2.keys[0].time == 1.0 && s2.keys[1].time == 2.4, "per-channel snapping in an action: (0.4,1.6) -> (0,2), (0.6 selected, 2.4 not) -> (1, 2.4)");
  }
}
