#pragma once

// Selection and channel-state operations of the animation editors as small closed-form functions (the "census27 model"). Every function is a pure
// function of its arguments: it takes the data and returns the changed data. Anything outside a documented range or a non-finite number throws
// std::invalid_argument.
//
// Conventions of the model.
//  * Keys and curves are those of animops_sq29.h; only Key::selected is read or written here.
//  * A selection mode says how the hit keys combine with the selection before: 0 set (hit keys selected, every other key deselected),
//    1 extend (hit keys selected, others unchanged), 2 subtract (hit keys deselected, others unchanged).
//  * A key's point in space 0 (graph editor) is (frame, value); in space 1 (dope sheet) it is (frame, index of its curve in the list).
//  * Select-all actions: 0 select all, 1 deselect all, 2 invert, 3 toggle (deselect all when any key is selected, else select all).
//  * A channel has an id, a kind (0 curve channel, 1 group), the id of its group (-1 for none), a name and the flags selected, expanded, visible,
//    locked and muted. Channel settings: 0 locked, 1 muted, 2 visible.

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/animops_sq29.h"

namespace dino8::kernel::census27 {

using animops29::Curve;
using animops29::Key;

namespace detail {

inline void Need(bool ok) {
  if (!ok) throw std::invalid_argument("census27: invalid argument");
}

// mode must already have been checked to lie in 0 to 2.
inline bool Combine(bool before, bool hit, int mode) {
  if (mode == 0) return hit;
  if (mode == 1) return before || hit;
  return before && !hit;
}

inline double KeyY(const Key& key, std::size_t curve_index, int space) { return space == 0 ? key.y : static_cast<double>(curve_index); }

template <class Pred>
std::vector<Curve> Apply(const std::vector<Curve>& curves, int mode, Pred hit) {
  Need(mode >= 0 && mode <= 2);
  std::vector<Curve> out = curves;
  for (std::size_t c = 0; c < out.size(); ++c)
    for (std::size_t k = 0; k < out[c].keys.size(); ++k) out[c].keys[k].selected = Combine(curves[c].keys[k].selected, hit(c, k), mode);
  return out;
}

}  // namespace detail

// ---- key selection
inline std::vector<Curve> SelectAllKeys(const std::vector<Curve>& curves, int action) {
  detail::Need(action >= 0 && action <= 3);
  bool any = false;
  for (const Curve& c : curves)
    for (const Key& k : c.keys) any = any || k.selected;
  std::vector<Curve> out = curves;
  for (Curve& c : out)
    for (Key& k : c.keys) {
      if (action == 0) k.selected = true;
      else if (action == 1) k.selected = false;
      else if (action == 2) k.selected = !k.selected;
      else k.selected = !any;
    }
  return out;
}

// Keys whose point lies in the closed rectangle [x0, x1] x [y0, y1] (x0 <= x1, y0 <= y1).
inline std::vector<Curve> BoxSelectKeys(const std::vector<Curve>& curves, int space, double x0, double x1, double y0, double y1, int mode) {
  detail::Need(space == 0 || space == 1);
  detail::Need(std::isfinite(x0) && std::isfinite(x1) && std::isfinite(y0) && std::isfinite(y1) && x0 <= x1 && y0 <= y1);
  return detail::Apply(curves, mode, [&](std::size_t c, std::size_t k) {
    const Key& key = curves[c].keys[k];
    const double y = detail::KeyY(key, c, space);
    return key.x >= x0 && key.x <= x1 && y >= y0 && y <= y1;
  });
}

// Keys whose point is at a distance of at most the radius from the centre.
inline std::vector<Curve> CircleSelectKeys(const std::vector<Curve>& curves, int space, double cx, double cy, double radius, int mode) {
  detail::Need(space == 0 || space == 1);
  detail::Need(std::isfinite(cx) && std::isfinite(cy) && std::isfinite(radius) && radius >= 0.0);
  return detail::Apply(curves, mode, [&](std::size_t c, std::size_t k) {
    const Key& key = curves[c].keys[k];
    const double dx = key.x - cx, dy = detail::KeyY(key, c, space) - cy;
    return dx * dx + dy * dy <= radius * radius;
  });
}

// Keys inside a polygon (xy = x0, y0, x1, y1, ...; at least 3 points). A polygon edge counts for a point (px, py) when exactly one of its ends has a
// y greater than py and the edge crosses the horizontal line through the point to the right of px; a point is inside when an odd number of edges count.
inline std::vector<Curve> LassoSelectKeys(const std::vector<Curve>& curves, int space, const std::vector<double>& xy, int mode) {
  detail::Need(space == 0 || space == 1);
  detail::Need(xy.size() % 2 == 0 && xy.size() / 2 >= 3);
  for (double v : xy) detail::Need(std::isfinite(v));
  const std::size_t n = xy.size() / 2;
  return detail::Apply(curves, mode, [&](std::size_t c, std::size_t k) {
    const Key& key = curves[c].keys[k];
    const double px = key.x, py = detail::KeyY(key, c, space);
    bool inside = false;
    for (std::size_t i = 0, j = n - 1; i < n; j = i++) {
      const double ax = xy[2 * j], ay = xy[2 * j + 1], bx = xy[2 * i], by = xy[2 * i + 1];
      if ((ay > py) != (by > py) && px < (bx - ax) * (py - ay) / (by - ay) + ax) inside = !inside;
    }
    return inside;
  });
}

// side 0: keys with a frame before the given frame, side 1: keys with a frame after it (a key exactly on the frame is not hit).
inline std::vector<Curve> SelectLeftRight(const std::vector<Curve>& curves, double frame, int side, int mode) {
  detail::Need(std::isfinite(frame) && (side == 0 || side == 1));
  return detail::Apply(curves, mode, [&](std::size_t c, std::size_t k) {
    const double x = curves[c].keys[k].x;
    return side == 0 ? x < frame : x > frame;
  });
}

// mode 0: every key on the frame of any selected key is selected (selected keys stay selected); mode 1: the keys exactly on the given frame are
// selected and every other key is deselected.
inline std::vector<Curve> SelectColumn(const std::vector<Curve>& curves, int column_mode, double frame) {
  detail::Need(std::isfinite(frame) && (column_mode == 0 || column_mode == 1));
  std::vector<Curve> out = curves;
  for (std::size_t c = 0; c < out.size(); ++c)
    for (std::size_t k = 0; k < out[c].keys.size(); ++k) {
      bool hit = false;
      if (column_mode == 1) hit = out[c].keys[k].x == frame;
      else
        for (const Curve& d : curves)
          for (const Key& o : d.keys) hit = hit || (o.selected && o.x == out[c].keys[k].x);
      out[c].keys[k].selected = column_mode == 1 ? hit : (curves[c].keys[k].selected || hit);
    }
  return out;
}

// A key is selected afterwards when it or a neighbour in its curve (the previous or the next key) was selected.
inline std::vector<Curve> SelectMoreKeys(const std::vector<Curve>& curves) {
  std::vector<Curve> out = curves;
  for (std::size_t c = 0; c < out.size(); ++c) {
    const std::vector<Key>& in = curves[c].keys;
    for (std::size_t k = 0; k < in.size(); ++k)
      out[c].keys[k].selected = in[k].selected || (k > 0 && in[k - 1].selected) || (k + 1 < in.size() && in[k + 1].selected);
  }
  return out;
}

// A selected key stays selected only when every neighbour it has in its curve is selected; unselected keys stay unselected.
inline std::vector<Curve> SelectLessKeys(const std::vector<Curve>& curves) {
  std::vector<Curve> out = curves;
  for (std::size_t c = 0; c < out.size(); ++c) {
    const std::vector<Key>& in = curves[c].keys;
    for (std::size_t k = 0; k < in.size(); ++k)
      out[c].keys[k].selected = in[k].selected && (k == 0 || in[k - 1].selected) && (k + 1 >= in.size() || in[k + 1].selected);
  }
  return out;
}

// Every key of a curve that has at least one selected key becomes selected.
inline std::vector<Curve> SelectLinkedKeys(const std::vector<Curve>& curves) {
  std::vector<Curve> out = curves;
  for (Curve& c : out) {
    bool any = false;
    for (const Key& k : c.keys) any = any || k.selected;
    if (any)
      for (Key& k : c.keys) k.selected = true;
  }
  return out;
}

// ---- channels
struct Chan {
  int id = 0;
  int kind = 0;
  int group = -1;
  std::string name;
  bool selected = false, expanded = false, visible = true, locked = false, muted = false;
};

inline std::vector<Chan> SelectAllChans(const std::vector<Chan>& chans, int action) {
  detail::Need(action >= 0 && action <= 3);
  bool any = false;
  for (const Chan& c : chans) any = any || c.selected;
  std::vector<Chan> out = chans;
  for (Chan& c : out) {
    if (action == 0) c.selected = true;
    else if (action == 1) c.selected = false;
    else if (action == 2) c.selected = !c.selected;
    else c.selected = !any;
  }
  return out;
}

// Channels whose list index lies in [first, last] (0 <= first <= last < size).
inline std::vector<Chan> BoxSelectChans(const std::vector<Chan>& chans, int first, int last, int mode) {
  detail::Need(first >= 0 && first <= last && static_cast<std::size_t>(last) < chans.size());
  detail::Need(mode >= 0 && mode <= 2);
  std::vector<Chan> out = chans;
  int index = 0;
  for (Chan& c : out) {
    c.selected = detail::Combine(c.selected, index >= first && index <= last, mode);
    ++index;
  }
  return out;
}

// Sets the expanded flag of group channels: scope 0 the selected groups, 1 every group. Curve channels are left alone.
inline std::vector<Chan> ExpandChans(const std::vector<Chan>& chans, bool expand, int scope) {
  detail::Need(scope == 0 || scope == 1);
  std::vector<Chan> out = chans;
  for (Chan& c : out)
    if (c.kind == 1 && (scope == 1 || c.selected)) c.expanded = expand;
  return out;
}

// Sets (mode 1), clears (mode 0) or flips (mode 2, each channel on its own flag) a setting of the selected channels.
inline std::vector<Chan> SetChanSetting(const std::vector<Chan>& chans, int setting, int mode) {
  detail::Need(setting >= 0 && setting <= 2 && mode >= 0 && mode <= 2);
  std::vector<Chan> out = chans;
  for (Chan& c : out) {
    if (!c.selected) continue;
    bool& flag = setting == 0 ? c.locked : (setting == 1 ? c.muted : c.visible);
    flag = mode == 2 ? !flag : mode == 1;
  }
  return out;
}

// Hides the selected channels (or, with unselected true, the unselected ones); a hidden channel is also deselected.
inline std::vector<Chan> HideChans(const std::vector<Chan>& chans, bool unselected) {
  std::vector<Chan> out = chans;
  for (Chan& c : out)
    if (c.selected != unselected) {
      c.visible = false;
      c.selected = false;
    }
  return out;
}

// Makes every channel visible; with select true the channels that were hidden become selected, the others keep their selection.
inline std::vector<Chan> RevealChans(const std::vector<Chan>& chans, bool select) {
  std::vector<Chan> out = chans;
  for (Chan& c : out) {
    if (!c.visible && select) c.selected = true;
    c.visible = true;
  }
  return out;
}

// The channel with the given id gets the name; refused for an unknown id, an empty name or one longer than 63 bytes.
inline std::vector<Chan> RenameChan(const std::vector<Chan>& chans, int id, const std::string& name) {
  detail::Need(!name.empty() && name.size() <= 63);
  std::vector<Chan> out = chans;
  bool found = false;
  for (Chan& c : out)
    if (c.id == id) {
      c.name = name;
      found = true;
    }
  detail::Need(found);
  return out;
}

// The selected curve channels move together, in their order, behind a new group channel (id new_id, the given name, expanded, not selected) that
// takes the place of the first selected curve channel and becomes their group; the other channels keep their relative order. Refused when no curve
// channel is selected, when new_id is already used by a channel, or for an empty name.
inline std::vector<Chan> GroupChans(const std::vector<Chan>& chans, int new_id, const std::string& name) {
  detail::Need(!name.empty());
  std::vector<Chan> picked, out;
  std::size_t at = chans.size();
  for (std::size_t i = 0; i < chans.size(); ++i) {
    detail::Need(chans[i].id != new_id);
    if (chans[i].kind == 0 && chans[i].selected) {
      if (at == chans.size()) at = out.size();
      picked.push_back(chans[i]);
    } else {
      out.push_back(chans[i]);
    }
  }
  detail::Need(!picked.empty());
  Chan g;
  g.id = new_id;
  g.kind = 1;
  g.name = name;
  g.expanded = true;
  for (Chan& p : picked) p.group = new_id;
  out.insert(out.begin() + static_cast<std::ptrdiff_t>(at), picked.begin(), picked.end());
  out.insert(out.begin() + static_cast<std::ptrdiff_t>(at), g);
  return out;
}

// The selected curve channels leave their group (group -1); nothing else changes.
inline std::vector<Chan> UngroupChans(const std::vector<Chan>& chans) {
  std::vector<Chan> out = chans;
  for (Chan& c : out)
    if (c.kind == 0 && c.selected) c.group = -1;
  return out;
}

}  // namespace dino8::kernel::census27
