#pragma once

// Scene document model with the object, collection and modifier operators of Dino 8's Blender-style editor (header only,
// namespace dino8::kernel::blenderscene_ops). The document holds objects (name, kind, selected flag, the collections they are
// linked to, a modifier stack), the collections, the active object, the active collection and the mode (object or edit).
// Scene::Run applies one named operator: it either refuses (false, a message that names the operator, the document unchanged)
// or applies it; a change that alters the document is one undo step, and Undo and Redo walk those steps. Save writes the
// document as text and Load reads such text back (counting the lines it could not apply). The operator names, object kinds,
// default names and which modifier types go with which object kinds are Dino 8's own table; nothing here claims to be the
// result of another program.

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::blenderscene_ops {

constexpr char kRootName[] = "Scene Collection";

// ------------------------------------------------------------------------------------------------------------ tables
struct CreateOp {
  const char* op;
  const char* kind;
  const char* base;  // the first name given to an object made by the operator
};

inline const std::vector<CreateOp>& CreateOps() {
  static const std::vector<CreateOp> t = {
      {"object.armature_add", "armature", "Armature"},
      {"object.camera_add", "camera", "Camera"},
      {"object.curves_empty_hair_add", "curves", "Curves"},
      {"object.curves_random_add", "curves", "Curves"},
      {"object.empty_add", "empty", "Empty"},
      {"object.grease_pencil_add", "grease_pencil", "Grease Pencil"},
      {"object.light_add", "light", "Light"},
      {"object.lightprobe_add", "light_probe", "Light Probe"},
      {"object.metaball_add", "metaball", "Metaball"},
      {"object.pointcloud_random_add", "point_cloud", "Point Cloud"},
      {"object.speaker_add", "speaker", "Speaker"},
      {"object.text_add", "text", "Text"},
      {"object.volume_add", "volume", "Volume"},
      {"object.lattice_add", "lattice", "Lattice"},
      {"mesh.primitive_cube_add", "mesh", "Mesh"},
      {"curve.primitive_bezier_curve_add", "curve", "Curve"},
      {"surface.primitive_nurbs_surface_add", "surface", "Surface"},
  };
  return t;
}

struct ModType {
  const char* id;
  const char* label;  // the first name given to a modifier of the type
  const char* kinds;  // the object kinds that accept it, comma separated
};

inline const std::vector<ModType>& ModTypes() {
  static const std::vector<ModType> t = {
      {"bevel", "Bevel", "mesh,curve,surface,text"},
      {"collision", "Collision", "mesh"},
      {"corrective_smooth", "Corrective Smooth", "mesh"},
      {"data_transfer", "Data Transfer", "mesh"},
      {"dynamic_paint", "Dynamic Paint", "mesh"},
      {"explode", "Explode", "mesh"},
      {"fluid", "Fluid", "mesh"},
      {"instance", "Instance", "grease_pencil"},
      {"gp_color", "Grease Pencil Color", "grease_pencil"},
      {"gp_dash", "Grease Pencil Dash", "grease_pencil"},
      {"gp_envelope", "Grease Pencil Envelope", "grease_pencil"},
      {"gp_lattice", "Grease Pencil Lattice", "grease_pencil"},
      {"length", "Length", "grease_pencil"},
      {"line_art", "Line Art", "grease_pencil"},
      {"gp_mirror", "Grease Pencil Mirror", "grease_pencil"},
      {"multiply", "Multiply", "grease_pencil"},
      {"gp_noise", "Grease Pencil Noise", "grease_pencil"},
      {"gp_offset", "Grease Pencil Offset", "grease_pencil"},
      {"gp_opacity", "Grease Pencil Opacity", "grease_pencil"},
      {"outline", "Outline", "grease_pencil"},
      {"simplify", "Simplify", "mesh,grease_pencil"},
      {"gp_texture", "Grease Pencil Texture", "grease_pencil"},
      {"gp_thickness", "Grease Pencil Thickness", "grease_pencil"},
      {"gp_time", "Grease Pencil Time", "grease_pencil"},
      {"gp_tint", "Grease Pencil Tint", "grease_pencil"},
      {"weight_angle", "Weight Modifier Angle", "grease_pencil"},
      {"weight_proximity", "Weight Modifier Proximity", "grease_pencil"},
      {"laplacian_deform", "Laplacian Deform", "mesh"},
      {"cache", "Cache", "mesh,curves"},
      {"mesh_deform", "MeshDeform", "mesh"},
      {"mesh_to_volume", "Mesh to Volume", "mesh"},
      {"nodes", "Nodes", "mesh,curve,curves,point_cloud,volume,grease_pencil"},
      {"ocean", "Ocean", "mesh"},
      {"particle_instance", "ParticleInstance", "mesh"},
      {"particle_system", "ParticleSystem", "mesh"},
      {"soft_body", "Soft Body", "mesh,curve,lattice"},
      {"surface_deform", "SurfaceDeform", "mesh"},
      {"surface", "Surface", "mesh"},
      {"volume_displace", "Volume Displace", "volume"},
      {"volume_to_mesh", "Volume to Mesh", "volume"},
  };
  return t;
}

inline const char* EditKinds() { return "mesh,curve,surface,lattice,metaball,text,armature,curves,grease_pencil"; }

// ------------------------------------------------------------------------------------------------------------ text helpers
inline std::vector<std::string> Split(const std::string& s, char sep) {
  std::vector<std::string> out(1);
  for (char c : s) {
    if (c == sep) out.emplace_back();
    else out.back().push_back(c);
  }
  return out;
}

inline std::vector<std::string> ListOf(const std::string& s) {
  if (s.empty()) return {};
  return Split(s, ';');
}

inline bool InCsv(const char* csv, const std::string& item) {
  for (const std::string& w : Split(csv, ','))
    if (w == item) return true;
  return false;
}

inline bool Has(const std::vector<std::string>& v, const std::string& x) { return std::find(v.begin(), v.end(), x) != v.end(); }

// base, or base.001, base.002 ... : the first of these that is not taken
inline std::string UniqueName(const std::string& base, const std::vector<std::string>& taken) {
  if (!Has(taken, base)) return base;
  for (int n = 1;; ++n) {
    std::string cand = base + ".";
    if (n < 100) cand += '0';
    if (n < 10) cand += '0';
    cand += std::to_string(n);
    if (!Has(taken, cand)) return cand;
  }
}

inline bool GoodName(const std::string& n) {
  if (n.empty() || n.front() == ' ' || n.back() == ' ') return false;
  for (char c : n)
    if (static_cast<unsigned char>(c) < 0x20 || c == '|' || c == ';' || c == ':') return false;
  return true;
}

inline bool ParseIndex(const std::string& s, size_t& out) {
  if (s.empty() || s.size() > 6) return false;
  size_t v = 0;
  for (char c : s) {
    if (c < '0' || c > '9') return false;
    v = v * 10 + static_cast<size_t>(c - '0');
  }
  out = v;
  return true;
}

// ------------------------------------------------------------------------------------------------------------ the document
struct Modifier {
  std::string type, name;
  bool enabled = true;
  bool operator==(const Modifier& o) const { return type == o.type && name == o.name && enabled == o.enabled; }
};

struct Object {
  std::string name, kind;
  bool selected = false;
  std::vector<std::string> collections;
  std::vector<Modifier> mods;
  bool operator==(const Object& o) const {
    return name == o.name && kind == o.kind && selected == o.selected && collections == o.collections && mods == o.mods;
  }
};

struct State {
  std::vector<Object> objects;
  std::vector<std::string> collections;  // the collections besides the root, in creation order
  std::string active_object;             // empty when none
  std::string active_collection = kRootName;
  std::string mode = "object";
  bool operator==(const State& o) const {
    return objects == o.objects && collections == o.collections && active_object == o.active_object &&
           active_collection == o.active_collection && mode == o.mode;
  }
};

inline Object* Find(State& s, const std::string& name) {
  for (Object& o : s.objects)
    if (o.name == name) return &o;
  return nullptr;
}

inline bool Fail(std::string& msg, const std::string& op, const std::string& what) {
  msg = op + ": " + what;
  return false;
}

inline bool KnownCollection(const State& s, const std::string& name) { return name == kRootName || Has(s.collections, name); }

inline bool Apply(State& s, const std::string& op, const std::vector<std::string>& a, std::string& msg) {
  for (const CreateOp& c : CreateOps()) {
    if (op != c.op) continue;
    if (!a.empty()) return Fail(msg, op, "expected 0 arguments");
    if (s.mode != "object") return Fail(msg, op, "needs object mode");
    std::vector<std::string> taken;
    for (const Object& o : s.objects) taken.push_back(o.name);
    Object n;
    n.name = UniqueName(c.base, taken);
    n.kind = c.kind;
    n.selected = true;
    n.collections = {s.active_collection};
    for (Object& o : s.objects) o.selected = false;
    s.active_object = n.name;
    s.objects.push_back(n);
    return true;
  }
  if (op == "object.delete") {
    if (!a.empty()) return Fail(msg, op, "expected 0 arguments");
    if (s.mode != "object") return Fail(msg, op, "needs object mode");
    bool any = false;
    for (const Object& o : s.objects) any = any || o.selected;
    if (!any) return Fail(msg, op, "nothing is selected");
    std::vector<Object> keep;
    for (const Object& o : s.objects)
      if (!o.selected) keep.push_back(o);
    s.objects = keep;
    if (!Find(s, s.active_object)) s.active_object.clear();
    return true;
  }
  if (op == "object.select_all") {
    if (a.size() != 1) return Fail(msg, op, "expected 1 argument");
    if (s.mode != "object") return Fail(msg, op, "needs object mode");
    const std::string& act = a[0];
    if (act != "select" && act != "deselect" && act != "invert" && act != "toggle")
      return Fail(msg, op, "the action must be select, deselect, invert or toggle");
    bool any = false;
    for (const Object& o : s.objects) any = any || o.selected;
    for (Object& o : s.objects) {
      if (act == "select") o.selected = true;
      else if (act == "deselect") o.selected = false;
      else if (act == "invert") o.selected = !o.selected;
      else o.selected = !any;
    }
    return true;
  }
  if (op == "object.select_set") {
    if (a.size() != 2) return Fail(msg, op, "expected 2 arguments");
    if (s.mode != "object") return Fail(msg, op, "needs object mode");
    Object* o = Find(s, a[0]);
    if (!o) return Fail(msg, op, "no object named " + a[0]);
    if (a[1] != "0" && a[1] != "1") return Fail(msg, op, "the state must be 0 or 1");
    o->selected = a[1] == "1";
    return true;
  }
  if (op == "object.active_set") {
    if (a.size() != 1) return Fail(msg, op, "expected 1 argument");
    if (s.mode != "object") return Fail(msg, op, "needs object mode");
    if (!Find(s, a[0])) return Fail(msg, op, "no object named " + a[0]);
    s.active_object = a[0];
    return true;
  }
  if (op == "object.mode_set") {
    if (a.size() != 1) return Fail(msg, op, "expected 1 argument");
    if (a[0] != "object" && a[0] != "edit") return Fail(msg, op, "the mode must be object or edit");
    if (a[0] == "edit") {
      Object* o = Find(s, s.active_object);
      if (!o) return Fail(msg, op, "no active object");
      if (!InCsv(EditKinds(), o->kind)) return Fail(msg, op, "the active object has no edit mode");
    }
    s.mode = a[0];
    return true;
  }
  if (op == "collection.create") {
    if (!a.empty()) return Fail(msg, op, "expected 0 arguments");
    const std::string n = UniqueName("Collection", s.collections);
    s.collections.push_back(n);
    s.active_collection = n;
    return true;
  }
  if (op == "collection.set_active") {
    if (a.size() != 1) return Fail(msg, op, "expected 1 argument");
    if (!KnownCollection(s, a[0])) return Fail(msg, op, "no collection named " + a[0]);
    s.active_collection = a[0];
    return true;
  }
  if (op == "collection.objects_add_active") {
    if (!a.empty()) return Fail(msg, op, "expected 0 arguments");
    Object* act = Find(s, s.active_object);
    if (!act) return Fail(msg, op, "no active object");
    bool any = false;
    for (const Object& o : s.objects) any = any || o.selected;
    if (!any) return Fail(msg, op, "nothing is selected");
    const std::vector<std::string> target = act->collections;
    for (Object& o : s.objects) {
      if (!o.selected) continue;
      for (const std::string& c : target)
        if (!Has(o.collections, c)) o.collections.push_back(c);
    }
    return true;
  }
  if (op == "collection.objects_remove") {
    if (a.size() != 1) return Fail(msg, op, "expected 1 argument");
    Object* act = Find(s, s.active_object);
    if (!act) return Fail(msg, op, "no active object");
    if (!KnownCollection(s, a[0])) return Fail(msg, op, "no collection named " + a[0]);
    if (!Has(act->collections, a[0])) return Fail(msg, op, "the active object is not in " + a[0]);
    act->collections.erase(std::find(act->collections.begin(), act->collections.end(), a[0]));
    return true;
  }
  if (op == "collection.objects_remove_active") {
    if (!a.empty()) return Fail(msg, op, "expected 0 arguments");
    bool any = false;
    for (const Object& o : s.objects) any = any || o.selected;
    if (!any) return Fail(msg, op, "nothing is selected");
    for (Object& o : s.objects) {
      if (!o.selected) continue;
      auto it = std::find(o.collections.begin(), o.collections.end(), s.active_collection);
      if (it != o.collections.end()) o.collections.erase(it);
    }
    return true;
  }
  if (op == "collection.objects_remove_all") {
    if (!a.empty()) return Fail(msg, op, "expected 0 arguments");
    bool any = false;
    for (const Object& o : s.objects) any = any || o.selected;
    if (!any) return Fail(msg, op, "nothing is selected");
    for (Object& o : s.objects)
      if (o.selected) o.collections.clear();
    return true;
  }
  if (op == "object.modifier_add" || op == "object.modifier_move" || op == "object.modifier_set_enabled" || op == "object.modifier_remove") {
    const size_t want = op == "object.modifier_add" || op == "object.modifier_remove" ? 1 : 2;
    if (a.size() != want) return Fail(msg, op, "expected " + std::to_string(want) + " argument(s)");
    if (s.mode != "object") return Fail(msg, op, "needs object mode");
    Object* o = Find(s, s.active_object);
    if (!o) return Fail(msg, op, "no active object");
    if (op == "object.modifier_add") {
      for (const ModType& t : ModTypes()) {
        if (a[0] != t.id) continue;
        if (!InCsv(t.kinds, o->kind)) return Fail(msg, op, std::string(t.label) + " cannot be added to a " + o->kind + " object");
        std::vector<std::string> taken;
        for (const Modifier& m : o->mods) taken.push_back(m.name);
        Modifier m;
        m.type = t.id;
        m.name = UniqueName(t.label, taken);
        o->mods.push_back(m);
        return true;
      }
      return Fail(msg, op, "no modifier type " + a[0]);
    }
    const std::string target = a[0];
    const auto found = std::find_if(o->mods.begin(), o->mods.end(), [&target](const Modifier& m) { return m.name == target; });
    if (found == o->mods.end()) return Fail(msg, op, "no modifier named " + a[0]);
    const size_t at = static_cast<size_t>(found - o->mods.begin());
    if (op == "object.modifier_remove") {
      o->mods.erase(o->mods.begin() + static_cast<std::ptrdiff_t>(at));
    } else if (op == "object.modifier_set_enabled") {
      if (a[1] != "0" && a[1] != "1") return Fail(msg, op, "the state must be 0 or 1");
      o->mods[at].enabled = a[1] == "1";
    } else {
      size_t to = 0;
      if (!ParseIndex(a[1], to)) return Fail(msg, op, "the index must be a whole number");
      if (to >= o->mods.size()) return Fail(msg, op, "the index is outside the stack");
      const Modifier m = o->mods[at];
      o->mods.erase(o->mods.begin() + static_cast<std::ptrdiff_t>(at));
      o->mods.insert(o->mods.begin() + static_cast<std::ptrdiff_t>(to), m);
    }
    return true;
  }
  return Fail(msg, op, "no such operator");
}

inline std::string Describe(const Object& o) {
  std::string t = o.name + "|" + o.kind + "|" + (o.selected ? "1" : "0") + "|";
  for (size_t i = 0; i < o.collections.size(); ++i) t += (i ? ";" : "") + o.collections[i];
  t += "|";
  for (size_t i = 0; i < o.mods.size(); ++i) t += (i ? ";" : "") + o.mods[i].type + ":" + o.mods[i].name + ":" + (o.mods[i].enabled ? "1" : "0");
  return t;
}

class Scene {
 public:
  // Applies one operator. On a refusal returns false, fills msg and leaves the document and the lists as they were.
  bool Run(const std::string& op, const std::vector<std::string>& args, std::string& msg) {
    State next = cur_;
    if (!Apply(next, op, args, msg)) return false;
    if (!(next == cur_)) {
      undo_.push_back(cur_);
      redo_.clear();
      cur_ = next;
    }
    return true;
  }
  bool Undo() {
    if (undo_.empty()) return false;
    redo_.push_back(cur_);
    cur_ = undo_.back();
    undo_.pop_back();
    return true;
  }
  bool Redo() {
    if (redo_.empty()) return false;
    undo_.push_back(cur_);
    cur_ = redo_.back();
    redo_.pop_back();
    return true;
  }
  size_t UndoDepth() const { return undo_.size(); }
  size_t RedoDepth() const { return redo_.size(); }
  const State& Doc() const { return cur_; }

  // The names of the enabled modifiers of an object in stack order (empty for an unknown object).
  std::vector<std::string> Evaluated(const std::string& name) const {
    std::vector<std::string> out;
    for (const Object& o : cur_.objects)
      if (o.name == name)
        for (const Modifier& m : o.mods)
          if (m.enabled) out.push_back(m.name);
    return out;
  }

  std::string ObjectLine(const std::string& name) const {
    for (const Object& o : cur_.objects)
      if (o.name == name) return Describe(o);
    return std::string();
  }

  std::string Save() const {
    std::string t = "scene 1\nmode " + cur_.mode + "\nactive_object " + (cur_.active_object.empty() ? "-" : cur_.active_object) +
                    "\nactive_collection " + cur_.active_collection + "\n";
    for (const std::string& c : cur_.collections) t += "collection " + c + "\n";
    for (const Object& o : cur_.objects) t += "object " + Describe(o) + "\n";
    return t;
  }

  // Replaces the document by the one in the text and empties both lists; returns how many lines could not be applied.
  int Load(const std::string& text) {
    State s;
    int bad = 0;
    std::string active_obj = "-", active_col = kRootName;
    bool have_mode = false;
    for (std::string line : Split(text, '\n')) {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      if (line.empty() || line[0] == '#') continue;
      const size_t sp = line.find(' ');
      const std::string tag = line.substr(0, sp);
      const std::string rest = sp == std::string::npos ? std::string() : line.substr(sp + 1);
      if (tag == "scene") {
        if (rest != "1") ++bad;
      } else if (tag == "mode") {
        if ((rest == "object" || rest == "edit") && !have_mode) { s.mode = rest; have_mode = true; }
        else ++bad;
      } else if (tag == "active_object") {
        active_obj = rest;
      } else if (tag == "active_collection") {
        active_col = rest;
      } else if (tag == "collection") {
        if (GoodName(rest) && !KnownCollection(s, rest)) s.collections.push_back(rest);
        else ++bad;
      } else if (tag == "object") {
        const std::vector<std::string> f = Split(rest, '|');
        bool ok = f.size() == 5 && GoodName(f[0]) && !Find(s, f[0]) && (f[2] == "0" || f[2] == "1");
        Object o;
        if (ok) {
          o.name = f[0];
          o.kind = f[1];
          o.selected = f[2] == "1";
          bool kind_ok = false;
          for (const CreateOp& c : CreateOps()) kind_ok = kind_ok || f[1] == c.kind;
          ok = kind_ok;
        }
        if (ok) {
          o.collections = ListOf(f[3]);
          for (const std::string& c : o.collections) ok = ok && KnownCollection(s, c);
        }
        if (ok) {
          for (const std::string& ms : ListOf(f[4])) {
            const std::vector<std::string> p = Split(ms, ':');
            bool known = false;
            for (const ModType& t : ModTypes()) known = known || (p.size() == 3 && p[0] == t.id);
            if (!known || !GoodName(p[1]) || (p[2] != "0" && p[2] != "1")) { ok = false; break; }
            Modifier m;
            m.type = p[0];
            m.name = p[1];
            m.enabled = p[2] == "1";
            o.mods.push_back(m);
          }
        }
        if (ok) s.objects.push_back(o);
        else ++bad;
      } else {
        ++bad;
      }
    }
    if (active_obj != "-" && Find(s, active_obj)) s.active_object = active_obj;
    else if (active_obj != "-") ++bad;
    if (KnownCollection(s, active_col)) s.active_collection = active_col;
    else ++bad;
    cur_ = s;
    undo_.clear();
    redo_.clear();
    return bad;
  }

 private:
  State cur_;
  std::vector<State> undo_, redo_;
};

}  // namespace dino8::kernel::blenderscene_ops
