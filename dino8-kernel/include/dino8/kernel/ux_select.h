#pragma once

// Selection filters, criteria selection and temporary hide / isolate for a list of scene objects (namespace dino8::kernel::ux).
// Headless state logic, written from the plain description of the behaviours (no vendor text): what is under a selection box, which kinds
// of object may be picked, which category or type is allowed, which objects are visible, and what the temporary-state indicator says.

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace dino8::kernel::ux {

// The first eight kinds keep their bit positions; PointCloud, SubD, ControlPoint and Polysurface were added after them.
enum class ObjectKind { Point, Curve, Surface, Solid, Mesh, Annotation, Block, Light, PointCloud, SubD, ControlPoint, Polysurface };

constexpr unsigned KindBit(ObjectKind k) { return 1u << static_cast<unsigned>(k); }
constexpr unsigned kAllKinds = (1u << 12) - 1u;

struct SceneObject {
  int id = 0;                          // assigned by SelectionModel::Add
  ObjectKind kind = ObjectKind::Curve;
  std::string category;                // e.g. "Walls"
  std::string type;                    // e.g. "Wall 200"
  double min_x = 0, min_y = 0, max_x = 0, max_y = 0;  // bounding box in the plane of the selection box
  std::optional<std::uint32_t> display_rgb;           // 0xRRGGBB colour shown for the object, if it has its own
  std::optional<std::uint32_t> diffuse_rgb;           // 0xRRGGBB diffuse colour of its material, if it has one
};

// What a criteria search matches: every set field must match (a kind mask matches any kind in it; empty strings are not set).
struct Criteria {
  unsigned kinds = kAllKinds;
  std::string category;
  std::string type;
  std::optional<std::uint32_t> display_rgb;
  std::optional<std::uint32_t> diffuse_rgb;
};

struct TemporaryIndicator {
  bool active = false;
  std::string label;                   // "Temporary Hide", "Temporary Isolate", or empty
  int hidden_count = 0;                // objects hidden by the temporary state alone
};

class SelectionModel {
 public:
  int Add(SceneObject obj);            // returns the new id (1, 2, 3, ...)
  size_t Count() const { return objects_.size(); }
  const SceneObject* Find(int id) const;

  // Picking filters. The kind filter is a mask (default: all kinds); category and type filters are empty (no restriction) by default.
  void SetKindFilter(unsigned mask) { kind_mask_ = mask; }
  unsigned KindFilter() const { return kind_mask_; }
  void SetCategoryFilter(const std::string& category) { category_filter_ = category; }
  void SetTypeFilter(const std::string& type) { type_filter_ = type; }
  bool PassesFilters(const SceneObject& o) const;

  // Adds to the selection the listed ids that are visible (or any, while hidden objects are revealed) and pass the filters. Returns the
  // number of ids newly selected. Unknown ids are ignored.
  int Pick(const std::vector<int>& ids);
  // Box selection: window mode takes objects whose box lies inside the selection box (edges included), crossing mode takes every object whose
  // box touches or overlaps it (edges included). Corners may be given in any order. Same filters and visibility as Pick. Returns the number newly selected.
  int BoxSelect(double x0, double y0, double x1, double y1, bool crossing);
  // The ids that match a criteria search (all objects, visible or not, in id order).
  std::vector<int> Match(const Criteria& c) const;
  int SelectMatching(const Criteria& c);      // adds the visible matches that pass the filters
  int SubtractMatching(const Criteria& c);    // removes every match from the selection; returns the number removed
  void Clear() { selected_.clear(); }
  const std::set<int>& Selected() const { return selected_; }

  // Visibility. The permanent state survives ResetTemporary; the temporary state is what HideObjects / IsolateObjects add.
  bool IsVisible(int id) const;
  void HidePermanently(const std::vector<int>& ids);
  void HideObjects(const std::vector<int>& ids);       // temporary hide of the visible ones among ids (and they leave the selection)
  void IsolateObjects(const std::vector<int>& ids);    // temporary: every visible object not in ids is hidden (and leaves the selection)
  void HideType(const std::string& type);
  void IsolateType(const std::string& type);
  void HideSelection();
  void IsolateSelection();
  void ResetTemporary();                               // ends the temporary state; the permanent state is exactly as before
  void ApplyTemporary();                               // makes the temporary state permanent
  void SetRevealHidden(bool on) { reveal_ = on; }      // while on, hidden objects can be picked
  bool RevealHidden() const { return reveal_; }
  int UnhideSelection();                               // unhides only the selected objects (permanent and temporary); returns how many were hidden
  TemporaryIndicator Indicator() const;

 private:
  bool InBox(const SceneObject& o, double x0, double y0, double x1, double y1, bool crossing) const;
  std::vector<SceneObject> objects_;
  std::set<int> selected_, perm_hidden_, temp_hidden_;
  enum class Mode { None, Hide, Isolate } mode_ = Mode::None;
  unsigned kind_mask_ = kAllKinds;
  std::string category_filter_, type_filter_;
  bool reveal_ = false;
};

}  // namespace dino8::kernel::ux
