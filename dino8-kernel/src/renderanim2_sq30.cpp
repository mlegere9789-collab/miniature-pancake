#include "dino8/kernel/renderanim2_sq30.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace dino8 {
namespace kernel {
namespace renderanim2 {

namespace {

void Refuse(const char* what) { throw std::invalid_argument(what); }

int ToInt(double v) {
  if (!(std::fabs(v) < 1.0e9)) Refuse("frame out of range");
  return static_cast<int>(v);
}

void CheckStrip(const Strip& s) {
  if (!(s.scale > 0.0) || !(s.repeat > 0.0) || !(s.action_end > s.action_start) || !std::isfinite(s.start) || !std::isfinite(s.scale) || !std::isfinite(s.repeat) ||
      !std::isfinite(s.action_start) || !std::isfinite(s.action_end))
    Refuse("invalid strip");
}

}  // namespace

int FrameOffset(int current, int delta) {
  const long long r = static_cast<long long>(current) + static_cast<long long>(delta);
  if (r > 1000000000LL || r < -1000000000LL) Refuse("frame out of range");
  return static_cast<int>(r);
}

int JumpTimeByDelta(int current, double seconds, int fps, double fps_base) {
  if (fps <= 0 || !(fps_base > 0.0) || !std::isfinite(seconds) || !std::isfinite(fps_base)) Refuse("invalid time base");
  const double frames = std::round(seconds * fps / fps_base);
  return FrameOffset(current, ToInt(frames));
}

int JumpToEndpoint(int start, int end, const PreviewRange& preview, bool to_end) {
  const int lo = preview.on ? preview.start : start;
  const int hi = preview.on ? preview.end : end;
  if (lo > hi) Refuse("empty range");
  return to_end ? hi : lo;
}

StepResult AnimationStep(int current, int start, int end, int step, bool loop) {
  if (step == 0 || start > end) Refuse("invalid step or range");
  const int next = FrameOffset(current, step);
  if (step > 0 && next > end) return loop ? StepResult{start, true} : StepResult{end, false};
  if (step < 0 && next < start) return loop ? StepResult{end, true} : StepResult{start, false};
  return StepResult{next, true};
}

SubFrame ChangeFrame(double frame, bool subframes) {
  if (!std::isfinite(frame)) Refuse("frame is not finite");
  if (subframes) {
    const double fl = std::floor(frame);
    return SubFrame{ToInt(fl), frame - fl};
  }
  return SubFrame{ToInt(std::floor(frame + 0.5)), 0.0};
}

FrameRange SetEndFrame(const FrameRange& r) {
  FrameRange out = r;
  out.end = r.current;
  if (out.start > out.end) out.start = out.end;
  return out;
}

FrameRange SetStartFrame(const FrameRange& r) {
  FrameRange out = r;
  out.start = r.current;
  if (out.end < out.start) out.end = out.start;
  return out;
}

PreviewRange SetPreviewRange(int a, int b) { return PreviewRange{std::min(a, b), std::max(a, b), true}; }

PreviewRange ClearPreviewRange(int scene_start, int scene_end) {
  if (scene_start > scene_end) Refuse("empty range");
  return PreviewRange{scene_start, scene_end, false};
}

double JumpToKeyframe(double current, const std::vector<double>& frames, bool forward) {
  double best = current;
  bool found = false;
  for (double f : frames) {
    if (forward ? f > current : f < current) {
      if (!found || (forward ? f < best : f > best)) best = f;
      found = true;
    }
  }
  return best;
}

int JumpToMarker(int current, const std::vector<int>& frames, bool forward) {
  int best = current;
  bool found = false;
  for (int f : frames) {
    if (forward ? f > current : f < current) {
      if (!found || (forward ? f < best : f > best)) best = f;
      found = true;
    }
  }
  return best;
}

int JumpToSelectedMean(const std::vector<double>& selected_frames) {
  if (selected_frames.empty()) Refuse("no selected frames");
  double sum = 0.0;
  for (double f : selected_frames) sum += f;
  return ToInt(std::round(sum / static_cast<double>(selected_frames.size())));
}

std::vector<Marker> SelectMarkersAround(const std::vector<Marker>& markers, int current, bool after, bool extend) {
  std::vector<Marker> out = markers;
  for (Marker& m : out) {
    const bool inside = after ? m.frame > current : m.frame < current;
    m.selected = extend ? (m.selected || inside) : inside;
  }
  return out;
}

std::vector<Marker> MoveSelectedMarkers(const std::vector<Marker>& markers, int delta) {
  std::vector<Marker> out = markers;
  for (Marker& m : out)
    if (m.selected) m.frame = FrameOffset(m.frame, delta);
  return out;
}

std::vector<Marker> DuplicateSelectedMarkers(const std::vector<Marker>& markers) {
  std::vector<Marker> out = markers;
  for (Marker& m : out) m.selected = false;
  for (const Marker& m : markers)
    if (m.selected) out.push_back(Marker{m.frame, true});
  return out;
}

std::vector<Key> SetSelectedInterpolation(const std::vector<Key>& keys, int mode) {
  if (mode < 0 || mode > 12) Refuse("interpolation mode");
  std::vector<Key> out = keys;
  for (Key& k : out)
    if (k.selected) k.interpolation = mode;
  return out;
}

std::vector<Key> SetSelectedEasing(const std::vector<Key>& keys, int mode) {
  if (mode < 0 || mode > 3) Refuse("easing mode");
  std::vector<Key> out = keys;
  for (Key& k : out)
    if (k.selected) k.easing = mode;
  return out;
}

std::vector<Key> SetSelectedType(const std::vector<Key>& keys, int type) {
  if (type < 0 || type > 5) Refuse("key type");
  std::vector<Key> out = keys;
  for (Key& k : out)
    if (k.selected) k.type = type;
  return out;
}

std::vector<Key> MirrorSelectedKeys(const std::vector<Key>& keys, int mode, double pivot) {
  if ((mode != 0 && mode != 1) || !std::isfinite(pivot)) Refuse("mirror mode");
  std::vector<Key> out = keys;
  for (Key& k : out) {
    if (!k.selected) continue;
    if (mode == 0)
      k.frame = 2.0 * pivot - k.frame;
    else
      k.value = 2.0 * pivot - k.value;
  }
  std::stable_sort(out.begin(), out.end(), [](const Key& a, const Key& b) { return a.frame < b.frame; });
  return out;
}

std::vector<Key> DeleteSelectedKeys(const std::vector<Key>& keys) {
  std::vector<Key> out;
  for (const Key& k : keys)
    if (!k.selected) out.push_back(k);
  return out;
}

std::vector<Key> DuplicateSelectedKeys(const std::vector<Key>& keys) {
  std::vector<Key> out;
  for (const Key& k : keys) {
    Key orig = k;
    orig.selected = false;
    out.push_back(k.selected ? orig : k);
    if (k.selected) {
      Key copy = k;
      copy.selected = true;
      out.push_back(copy);
    }
  }
  return out;
}

PreviewRange PreviewRangeFromKeys(const std::vector<Key>& keys) {
  bool any = false;
  double lo = 0.0, hi = 0.0;
  for (const Key& k : keys) {
    if (!k.selected) continue;
    if (!any || k.frame < lo) lo = k.frame;
    if (!any || k.frame > hi) hi = k.frame;
    any = true;
  }
  if (!any) Refuse("no selected key");
  return PreviewRange{ToInt(std::floor(lo)), ToInt(std::ceil(hi)), true};
}

double StripEnd(const Strip& s) {
  CheckStrip(s);
  return s.start + (s.action_end - s.action_start) * s.scale * s.repeat;
}

Strip SyncActionLength(const Strip& s, double action_start, double action_end) {
  Strip out = s;
  out.action_start = action_start;
  out.action_end = action_end;
  out.end = StripEnd(out);
  return out;
}

Strip ApplyScale(const Strip& s) {
  CheckStrip(s);
  Strip out = s;
  out.action_end = s.action_start + (s.action_end - s.action_start) * s.scale;
  out.scale = 1.0;
  out.end = StripEnd(out);
  return out;
}

Strip ClearScale(const Strip& s) {
  CheckStrip(s);
  Strip out = s;
  out.scale = 1.0;
  out.end = StripEnd(out);
  return out;
}

std::vector<Strip> SnapStrips(const std::vector<Strip>& strips) {
  std::vector<Strip> out = strips;
  for (Strip& s : out) {
    if (!s.selected) continue;
    const double d = std::floor(s.start + 0.5) - s.start;
    s.start += d;
    s.end += d;
  }
  return out;
}

std::vector<Strip> SplitStrip(const Strip& s, double frame) {
  CheckStrip(s);
  if (s.repeat != 1.0 || !(frame > s.start) || !(frame < s.end)) Refuse("cannot split here");
  const double cut = s.action_start + (frame - s.start) / s.scale;
  Strip first = s, second = s;
  first.end = frame;
  first.action_end = cut;
  first.selected = true;
  second.start = frame;
  second.action_start = cut;
  second.selected = true;
  return {first, second};
}

std::vector<Strip> SwapStrips(const Strip& first, const Strip& second) {
  if (!(first.end <= second.start) || !(first.start < first.end) || !(second.start < second.end)) Refuse("strips must be ordered and disjoint");
  const double gap = second.start - first.end;
  const double len_a = first.end - first.start;
  const double len_b = second.end - second.start;
  Strip a = first, b = second;
  b.start = first.start;
  b.end = first.start + len_b;
  a.start = b.end + gap;
  a.end = a.start + len_a;
  return {b, a};
}

PreviewRange PreviewRangeFromStrips(const std::vector<Strip>& strips) {
  bool any = false;
  double lo = 0.0, hi = 0.0;
  for (const Strip& s : strips) {
    if (!s.selected) continue;
    if (!any || s.start < lo) lo = s.start;
    if (!any || s.end > hi) hi = s.end;
    any = true;
  }
  if (!any) Refuse("no selected strip");
  return PreviewRange{ToInt(std::floor(lo)), ToInt(std::ceil(hi)), true};
}

Dimensions SwapDimensions(const Dimensions& d) {
  if (d.x <= 0 || d.y <= 0 || !(d.aspect_x > 0.0) || !(d.aspect_y > 0.0)) Refuse("invalid output size");
  return Dimensions{d.y, d.x, d.aspect_y, d.aspect_x};
}

}  // namespace renderanim2
}  // namespace kernel
}  // namespace dino8
