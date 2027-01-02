#pragma once

// Views, snaps and annotations of 2D drafting (header only, namespace dino8::kernel::cad2d):
//  * viewports that keep their own coordinate system (UCSVP) and their own view direction;
//  * the insertion-point object snap and the separate sizes of the snap target box (APERTURE) and the selection pickbox;
//  * keynotes read from an element or material or chosen from the keynote table;
//  * closing the inactive views of the drawing area; placing a perspective camera from a plan view.
// Written from the stated behaviour of each feature and plain geometry.

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_geom.h"

namespace dino8::kernel::cad2d {

// ===========================================================================================================================
// Viewports and UCSVP.
struct Viewport {
  int id = 0;
  bool ucsvp = true;  // 1: the UCS is saved with the viewport; 0: the viewport uses the UCS of whichever viewport was current
  Ucs ucs;            // the saved UCS (used when ucsvp is on)
  V3 view_dir{0, 0, -1};
};
class ViewportSet {
 public:
  int Add(bool ucsvp, V3 view_dir) {
    Viewport v;
    v.id = static_cast<int>(vps_.size()) + 1;
    v.ucsvp = ucsvp;
    v.view_dir = view_dir;
    vps_.push_back(v);
    if (vps_.size() == 1) current_ = v.id;
    return v.id;
  }
  const Ucs& CurrentUcs() const { return current_ucs_; }
  int current() const { return current_; }
  Viewport* Find(int id) { for (Viewport& v : vps_) if (v.id == id) return &v; return nullptr; }
  // Making a viewport current restores its own UCS when UCSVP is on; with UCSVP off the UCS in force stays.
  bool SetCurrent(int id) {
    Viewport* v = Find(id);
    if (!v) return false;
    current_ = id;
    if (v->ucsvp) current_ucs_ = v->ucs;
    return true;
  }
  // A UCS change applies to the current viewport: it is saved with the viewport when UCSVP is on.
  bool SetUcs(const Ucs& u) {
    if (!UcsValid(u)) return false;
    Viewport* v = Find(current_);
    if (!v) return false;
    current_ucs_ = u;
    if (v->ucsvp) v->ucs = u;
    return true;
  }
  // Turning UCSVP on saves the UCS in force with the viewport.
  bool SetUcsvp(int id, bool on) {
    Viewport* v = Find(id);
    if (!v) return false;
    if (on && !v->ucsvp && id == current_) v->ucs = current_ucs_;
    v->ucsvp = on;
    return true;
  }
  bool SetViewDirection(int id, V3 d) {
    Viewport* v = Find(id);
    if (!v || Len(d) < 1e-12) return false;
    v->view_dir = (1.0 / Len(d)) * d;
    return true;
  }

 private:
  std::vector<Viewport> vps_;
  int current_ = 0;
  Ucs current_ucs_;
};

// ===========================================================================================================================
// Object snaps. APERTURE is the half size of the snap target box in pixels (1 to 50, default 10, shown when APBOX is on); PICKBOX is the half size of the selection pickbox (0 to 50, default 3).
struct SnapSettings {
  int aperture = 10;
  bool apbox = false;
  int pickbox = 3;
};
inline bool SetAperture(SnapSettings& s, int px) { if (px < 1 || px > 50) return false; s.aperture = px; return true; }
inline bool SetPickbox(SnapSettings& s, int px) { if (px < 0 || px > 50) return false; s.pickbox = px; return true; }
inline bool SetApbox(SnapSettings& s, int v) { if (v != 0 && v != 1) return false; s.apbox = v == 1; return true; }

struct SnapObject {
  enum Kind { Block, Text, MText, Attribute, Line, Circle } kind = Block;
  V3 insertion;     // the insertion point (blocks, text, attributes)
  bool visible = true;
};
// The nearest insertion point of a block, text or attribute inside the snap box around the cursor: a square of half side `radius_px` pixels (a pixel is `units_per_px` drawing units), edges included, measured in the
// drawing plane (x and y); lines and circles have none. Of several points inside the box the one nearest to the cursor wins.
inline bool NearestInsertionSnap(const std::vector<SnapObject>& objs, V3 cursor, double radius_px, double units_per_px, V3& out) {
  const double r = radius_px * units_per_px;
  double best = 1e300;
  bool found = false;
  for (const SnapObject& o : objs) {
    if (!o.visible || o.kind == SnapObject::Line || o.kind == SnapObject::Circle) continue;
    const double dx = std::fabs(o.insertion.x - cursor.x), dy = std::fabs(o.insertion.y - cursor.y);
    if (dx > r || dy > r) continue;
    const double d = std::hypot(dx, dy);
    if (d < best) { best = d; out = o.insertion; found = true; }
  }
  return found;
}
// Whether a point at distance `d` (drawing units) lies in a box of half size `px` pixels around the cursor.
inline bool InBox(double d, int px, double units_per_px) { return d <= px * units_per_px; }

// ===========================================================================================================================
// Keynotes. The key stored on the element or material is looked up in the keynote table; when nothing is stored the user is asked to choose one from the table (the chooser returns false when cancelled).
struct KeynoteResult {
  bool ok = false;
  bool prompted = false;
  std::string key, text, error;
};
inline KeynoteResult PlaceKeynote(const std::string& stored_key, const std::map<std::string, std::string>& table, const std::function<bool(std::string&)>& choose) {
  KeynoteResult r;
  std::string key = stored_key;
  if (key.empty()) {
    r.prompted = true;
    if (!choose || !choose(key)) { r.error = "cancelled"; return r; }
  }
  const auto it = table.find(key);
  if (it == table.end()) { r.error = "the keynote " + key + " is not in the keynote table"; return r; }
  r.ok = true;
  r.key = key;
  r.text = it->second;
  return r;
}

// ===========================================================================================================================
// Drawing area: closing views. Every tile keeps only its active view; views moved outside the main window stay open.
struct OpenView {
  std::string name;
  int tile = 0;
  bool floating = false;
  bool active = false;
};
inline std::vector<OpenView> CloseInactiveViews(const std::vector<OpenView>& views) {
  std::vector<OpenView> kept;
  std::map<int, bool> tile_has_active;
  for (const OpenView& v : views) if (!v.floating && v.active) tile_has_active[v.tile] = true;
  std::map<int, bool> first_kept;
  for (const OpenView& v : views) {
    if (v.floating) { kept.push_back(v); continue; }
    if (v.active) { kept.push_back(v); continue; }
    // A tile without an active view keeps its first view.
    if (!tile_has_active[v.tile] && !first_kept[v.tile]) { kept.push_back(v); first_kept[v.tile] = true; }
  }
  return kept;
}

// ===========================================================================================================================
// Perspective camera from a plan view: the eye and the target are clicked in plan, each with a height above the level.
struct Camera {
  bool ok = false;
  V3 eye, target, direction;  // direction: unit vector from the eye to the target
  double distance = 0, heading_deg = 0, pitch_deg = 0;  // heading from the X axis in plan, pitch up from the horizontal
};
inline Camera PlaceCameraFromPlan(P2 eye_xy, P2 target_xy, double level_elevation, double eye_height, double target_height) {
  Camera c;
  const double dx = target_xy.x - eye_xy.x, dy = target_xy.y - eye_xy.y;
  if (std::hypot(dx, dy) < 1e-12) return c;  // the eye and the target are the same place in plan
  c.eye = {eye_xy.x, eye_xy.y, level_elevation + eye_height};
  c.target = {target_xy.x, target_xy.y, level_elevation + target_height};
  const V3 d = c.target - c.eye;
  c.distance = Len(d);
  c.direction = (1.0 / c.distance) * d;
  c.heading_deg = std::atan2(dy, dx) * 180.0 / kPi;
  c.pitch_deg = std::atan2(d.z, std::hypot(dx, dy)) * 180.0 / kPi;
  c.ok = true;
  return c;
}

}  // namespace dino8::kernel::cad2d
