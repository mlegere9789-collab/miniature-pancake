#pragma once

// Line-layer drawing document with undo (namespace dino8::kernel::strokelayerdoc): up to 4 objects, each with up to 8 layers (frames of strokes), up to 6
// modifiers and 8 material slots, changed by one-line text commands, saved as text and loaded back. A stroke is 1 to 16 points of three whole numbers
// (absolute value at most 99999), a cyclic flag, a material slot 0..7, a selected flag, an RGB colour and a weight 0..1000. Every command either succeeds or is
// refused with a message that starts with the command name; a refused command changes nothing and records nothing. Every accepted command that changes
// the document is one undo step, except frame_goto and layer_active. Text layout and rules are written in the command list of the corresponding test
// generator; this header is the code under test and shares no code with the independent Python model used for the expected values.

#include <array>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::strokelayerdoc {

struct Reply {
  bool ok = false;
  std::string message;
};

constexpr long long kLimit = 99999;
constexpr size_t kMaxObjects = 4, kMaxLayers = 8, kMaxFrames = 8, kMaxStrokes = 8, kMaxPoints = 16, kMaxMods = 6, kMaxMasks = 7;
constexpr long long kMaxFrameNumber = 9999;

using Pt = std::array<long long, 3>;

struct Stroke {
  std::vector<Pt> pts;
  int cyc = 0, mat = 0, sel = 0;
  std::array<int, 3> col{{0, 0, 0}};
  int wgt = 1000;
};
struct Frame {
  long long f = 0;
  std::vector<Stroke> strokes;
};
struct Layer {
  std::string name;
  int hide = 0, lock = 0;
  std::vector<std::string> masks;
  std::vector<Frame> frames;
};
struct Mod {
  std::string name, type;
  std::vector<long long> p;
};
struct Object {
  std::string name;
  std::vector<Layer> layers;
  size_t act = 0;
  std::vector<Mod> mods;
  std::array<int, 8> hide{}, lock{};
};
struct State {
  std::vector<Object> objs;
  size_t act = 0;
  Pt cur{{0, 0, 0}};
};

struct Refusal {
  std::string text;
};

inline long long FloorDiv(long long a, long long b) {   // b > 0
  long long q = a / b;
  if ((a % b) != 0 && a < 0) --q;
  return q;
}
inline bool InRange(long long v) { return v >= -kLimit && v <= kLimit; }

// A whole number: optional '-', 1 to 9 digits, no leading zero, not '-0'.
inline bool ParseWhole(const std::string& t, long long& out) {
  size_t i = (!t.empty() && t[0] == '-') ? 1 : 0;
  const size_t n = t.size() - i;
  if (i > t.size() || n < 1 || n > 9) return false;
  for (size_t k = i; k < t.size(); ++k)
    if (t[k] < '0' || t[k] > '9') return false;
  if (t[i] == '0' && (n > 1 || i == 1)) return false;
  out = std::atoll(t.c_str());
  return true;
}
inline bool NameChar(char c, bool dot) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-' || (dot && c == '.');
}
inline bool GoodName(const std::string& t, size_t max, bool dot) {
  if (t.empty() || t.size() > max) return false;
  for (char c : t)
    if (!NameChar(c, dot)) return false;
  return true;
}
inline std::string Unique(const std::string& base, const std::vector<std::string>& taken) {
  auto used = [&](const std::string& s) {
    for (const std::string& t : taken)
      if (t == s) return true;
    return false;
  };
  if (!used(base)) return base;
  for (int k = 1;; ++k) {
    std::string n = std::to_string(k);
    while (n.size() < 3) n = "0" + n;
    if (!used(base + "." + n)) return base + "." + n;
  }
}

class Document {
 public:
  Reply Run(const std::string& line) {
    for (char ch : line) {
      const unsigned char b = static_cast<unsigned char>(ch);
      if (b < 0x20 || b > 0x7e) return {false, "(line): bad character"};
    }
    if (line.empty() || line[0] == ' ') return {false, "(line): empty command"};
    std::vector<std::string> w;
    size_t from = 0;
    for (;;) {
      const size_t sp = line.find(' ', from);
      if (sp == std::string::npos) {
        w.push_back(line.substr(from));
        break;
      }
      w.push_back(line.substr(from, sp - from));
      from = sp + 1;
    }
    const std::string cmd = w[0];
    for (const std::string& x : w)
      if (x.empty()) return {false, cmd + ": empty word"};
    w.erase(w.begin());
    try {
      if (!Known(cmd)) return {false, cmd + ": unknown command"};
      if (cmd == "undo" || cmd == "redo") {
        if (!w.empty()) Refuse("expects 0 arguments");
        return {true, cmd + ": " + (cmd == "undo" ? Undo() : Redo())};
      }
      std::vector<std::string> ws;
      std::vector<long long> ns;
      Parse(cmd, w, ns, ws);
      const State before = st_;
      const std::string text = Exec(cmd, ns, ws);
      if (cmd != "frame_goto" && cmd != "layer_active") {
        undo_.push_back(before);
        redo_.clear();
      }
      return {true, cmd + ": " + text};
    } catch (const Refusal& r) {
      return {false, cmd + ": " + r.text};
    }
  }

  // The text of the whole document (also the save format).
  std::string Dump() const {
    std::string o = "sketch 1 objects=" + std::to_string(st_.objs.size()) + " active=" + std::to_string(st_.act) + " cursor=" + Triple(st_.cur, ",") + "\n";
    for (size_t i = 0; i < st_.objs.size(); ++i) {
      const Object& b = st_.objs[i];
      std::string h, k;
      for (int m = 0; m < 8; ++m) {
        h += b.hide[static_cast<size_t>(m)] ? '1' : '0';
        k += b.lock[static_cast<size_t>(m)] ? '1' : '0';
      }
      o += "object " + std::to_string(i + 1) + " name=" + b.name + " layer=" + std::to_string(b.act) + " hide=" + h + " lock=" + k + "\n";
      for (size_t j = 0; j < b.mods.size(); ++j) {
        o += "modifier " + std::to_string(j + 1) + " " + b.mods[j].name + " " + b.mods[j].type;
        for (long long v : b.mods[j].p) o += " " + std::to_string(v);
        o += "\n";
      }
      for (size_t j = 0; j < b.layers.size(); ++j) {
        const Layer& l = b.layers[j];
        std::string mk;
        for (size_t q = 0; q < l.masks.size(); ++q) mk += (q ? "," : "") + l.masks[q];
        o += "layer " + std::to_string(j + 1) + " name=" + l.name + " hide=" + std::to_string(l.hide) + " lock=" + std::to_string(l.lock) + " masks=" + (mk.empty() ? "-" : mk) + "\n";
        for (const Frame& f : l.frames) {
          o += "frame " + std::to_string(f.f) + "\n";
          for (const Stroke& s : f.strokes) {
            std::string pts;
            for (size_t q = 0; q < s.pts.size(); ++q) pts += (q ? ";" : "") + Triple(s.pts[q], ",");
            o += "stroke " + std::to_string(s.mat) + " pts=" + pts + " cyc=" + std::to_string(s.cyc) + " col=" + std::to_string(s.col[0]) + "," + std::to_string(s.col[1]) + "," +
                 std::to_string(s.col[2]) + " wgt=" + std::to_string(s.wgt) + " sel=" + std::to_string(s.sel) + "\n";
          }
        }
      }
    }
    return o + "now " + std::to_string(frame_) + "\n";
  }

  // Replaces the document by the saved text; a text with a bad line is refused as a whole (document and undo lists stay).
  Reply Load(const std::string& text) {
    std::vector<std::string> lines;
    size_t from = 0;
    for (;;) {
      const size_t nl = text.find('\n', from);
      if (nl == std::string::npos) {
        lines.push_back(text.substr(from));
        break;
      }
      lines.push_back(text.substr(from, nl - from));
      from = nl + 1;
    }
    auto bad = [](size_t n) { return Reply{false, "load: line " + std::to_string(n) + ": bad line"}; };
    if (!lines.back().empty()) return bad(lines.size());
    lines.pop_back();
    if (lines.empty()) return bad(1);
    State ns;
    long long nobj = 0, act = 0;
    {
      const std::vector<std::string> t = Words(lines[0]);
      if (t.size() != 5 || t[0] != "sketch" || t[1] != "1" || !Field(t[2], "objects=", nobj) || !Field(t[3], "active=", act)) return bad(1);
      if (t[4].compare(0, 7, "cursor=") != 0) return bad(1);
      if (!Comma(t[4].substr(7), ',', 3, ns.cur) || !InRange(ns.cur[0]) || !InRange(ns.cur[1]) || !InRange(ns.cur[2])) return bad(1);
    }
    long long now = -1;
    size_t oline = 0;
    bool have_layer = false, have_frame = false;
    auto obj_ok = [&]() { return ns.objs.empty() || ns.objs.back().act <= ns.objs.back().layers.size(); };
    for (size_t n = 1; n < lines.size(); ++n) {
      const size_t no = n + 1;
      if (now >= 0) return bad(no);
      const std::vector<std::string> t = Words(lines[n]);
      if (t.empty()) return bad(no);
      if (t[0] == "now") {
        long long v = 0;
        if (t.size() != 2 || !ParseWhole(t[1], v) || v < 0 || v > kMaxFrameNumber) return bad(no);
        if (!obj_ok()) return bad(oline);
        now = v;
      } else if (t[0] == "object") {
        long long idx = 0, la = 0;
        std::string hide, lock;
        if (t.size() != 6 || !ParseWhole(t[1], idx) || t[2].compare(0, 5, "name=") != 0 || !Field(t[3], "layer=", la) || t[4].compare(0, 5, "hide=") != 0 ||
            t[5].compare(0, 5, "lock=") != 0)
          return bad(no);
        if (!obj_ok()) return bad(oline);
        const std::string nm = t[2].substr(5);
        hide = t[4].substr(5);
        lock = t[5].substr(5);
        bool dup = false;
        for (const Object& x : ns.objs) dup = dup || x.name == nm;
        if (idx != static_cast<long long>(ns.objs.size()) + 1 || ns.objs.size() >= kMaxObjects || dup || !GoodName(nm, 48, true) || la < 0 || !Bits8(hide) || !Bits8(lock)) return bad(no);
        Object b;
        b.name = nm;
        b.act = static_cast<size_t>(la);
        for (size_t m = 0; m < 8; ++m) {
          b.hide[m] = hide[m] == '1';
          b.lock[m] = lock[m] == '1';
        }
        ns.objs.push_back(b);
        oline = no;
        have_layer = have_frame = false;
      } else if (ns.objs.empty()) {
        return bad(no);
      } else if (t[0] == "modifier") {
        Object& b = ns.objs.back();
        long long idx = 0;
        if (t.size() < 4 || have_layer || !ParseWhole(t[1], idx) || idx != static_cast<long long>(b.mods.size()) + 1 || b.mods.size() >= kMaxMods || !GoodName(t[2], 48, true)) return bad(no);
        Mod m;
        m.name = t[2];
        m.type = t[3];
        for (const Mod& x : b.mods)
          if (x.name == m.name) return bad(no);
        const bool off = t[3] == "offset";
        if ((!off && t[3] != "scale") || t.size() != (off ? 7u : 5u)) return bad(no);
        for (size_t q = 4; q < t.size(); ++q) {
          long long v = 0;
          if (!ParseWhole(t[q], v) || (off ? !InRange(v) : (v < 1 || v > 1000))) return bad(no);
          m.p.push_back(v);
        }
        b.mods.push_back(m);
      } else if (t[0] == "layer") {
        Object& b = ns.objs.back();
        long long idx = 0, hd = 0, lk = 0;
        if (t.size() != 6 || !ParseWhole(t[1], idx) || t[2].compare(0, 5, "name=") != 0 || !Field(t[3], "hide=", hd) || !Field(t[4], "lock=", lk) || t[5].compare(0, 6, "masks=") != 0)
          return bad(no);
        const std::string nm = t[2].substr(5);
        if (idx != static_cast<long long>(b.layers.size()) + 1 || b.layers.size() >= kMaxLayers || !GoodName(nm, 48, true) || (hd != 0 && hd != 1) || (lk != 0 && lk != 1)) return bad(no);
        for (const Layer& x : b.layers)
          if (x.name == nm) return bad(no);
        Layer l;
        l.name = nm;
        l.hide = static_cast<int>(hd);
        l.lock = static_cast<int>(lk);
        const std::string mk = t[5].substr(6);
        if (mk != "-") {
          size_t p0 = 0;
          for (;;) {
            const size_t c = mk.find(',', p0);
            const std::string one = mk.substr(p0, c == std::string::npos ? std::string::npos : c - p0);
            if (!GoodName(one, 48, true)) return bad(no);
            for (const std::string& y : l.masks)
              if (y == one) return bad(no);
            l.masks.push_back(one);
            if (c == std::string::npos) break;
            p0 = c + 1;
          }
          if (l.masks.size() > kMaxMasks) return bad(no);
        }
        b.layers.push_back(l);
        have_layer = true;
        have_frame = false;
      } else if (!have_layer) {
        return bad(no);
      } else if (t[0] == "frame") {
        Layer& l = ns.objs.back().layers.back();
        long long v = 0;
        if (t.size() != 2 || !ParseWhole(t[1], v) || v < 0 || v > kMaxFrameNumber || l.frames.size() >= kMaxFrames || (!l.frames.empty() && l.frames.back().f >= v)) return bad(no);
        Frame f;
        f.f = v;
        l.frames.push_back(f);
        have_frame = true;
      } else if (t[0] == "stroke" && have_frame) {
        Frame& f = ns.objs.back().layers.back().frames.back();
        long long mat = 0, cyc = 0, wgt = 0, sel = 0;
        if (t.size() != 7 || f.strokes.size() >= kMaxStrokes || !ParseWhole(t[1], mat) || t[2].compare(0, 4, "pts=") != 0 || !Field(t[3], "cyc=", cyc) || t[4].compare(0, 4, "col=") != 0 ||
            !Field(t[5], "wgt=", wgt) || !Field(t[6], "sel=", sel))
          return bad(no);
        if (mat < 0 || mat > 7 || (cyc != 0 && cyc != 1) || (sel != 0 && sel != 1) || wgt < 0 || wgt > 1000) return bad(no);
        Stroke s;
        s.mat = static_cast<int>(mat);
        s.cyc = static_cast<int>(cyc);
        s.sel = static_cast<int>(sel);
        s.wgt = static_cast<int>(wgt);
        const std::string pl = t[2].substr(4);
        size_t p0 = 0;
        for (;;) {
          const size_t c = pl.find(';', p0);
          Pt p{{0, 0, 0}};
          if (!Comma(pl.substr(p0, c == std::string::npos ? std::string::npos : c - p0), ',', 3, p) || !InRange(p[0]) || !InRange(p[1]) || !InRange(p[2])) return bad(no);
          s.pts.push_back(p);
          if (c == std::string::npos) break;
          p0 = c + 1;
        }
        if (s.pts.size() > kMaxPoints) return bad(no);
        Pt col{{0, 0, 0}};
        if (!Comma(t[4].substr(4), ',', 3, col)) return bad(no);
        for (size_t q = 0; q < 3; ++q) {
          if (col[q] < 0 || col[q] > 255) return bad(no);
          s.col[q] = static_cast<int>(col[q]);
        }
        f.strokes.push_back(s);
      } else {
        return bad(no);
      }
    }
    if (now < 0) return bad(lines.size() + 1);
    if (nobj != static_cast<long long>(ns.objs.size()) || act < 0 || act > nobj) return {false, "load: line 1: count mismatch"};
    ns.act = static_cast<size_t>(act);
    st_ = ns;
    frame_ = now;
    undo_.clear();
    redo_.clear();
    return {true, "load: ok"};
  }

  size_t UndoDepth() const { return undo_.size(); }
  size_t RedoDepth() const { return redo_.size(); }

 private:
  State st_;
  long long frame_ = 0;
  std::vector<State> undo_, redo_;

  [[noreturn]] static void Refuse(const std::string& t) { throw Refusal{t}; }

  static std::string Triple(const Pt& p, const char* sep) { return std::to_string(p[0]) + sep + std::to_string(p[1]) + sep + std::to_string(p[2]); }
  static std::vector<std::string> Words(const std::string& l) {
    std::vector<std::string> o;
    size_t from = 0;
    for (;;) {
      const size_t sp = l.find(' ', from);
      o.push_back(l.substr(from, sp == std::string::npos ? std::string::npos : sp - from));
      if (sp == std::string::npos) break;
      from = sp + 1;
    }
    if (o.size() == 1 && o[0].empty()) o.clear();
    for (const std::string& x : o)
      if (x.empty()) return {};
    return o;
  }
  static bool Field(const std::string& t, const char* key, long long& v) {
    const std::string k(key);
    return t.compare(0, k.size(), k) == 0 && ParseWhole(t.substr(k.size()), v);
  }
  static bool Comma(const std::string& t, char sep, size_t n, Pt& out) {
    size_t from = 0;
    for (size_t i = 0; i < n; ++i) {
      const size_t c = t.find(sep, from);
      if ((i + 1 < n) != (c != std::string::npos)) return false;
      if (!ParseWhole(t.substr(from, c == std::string::npos ? std::string::npos : c - from), out[i])) return false;
      from = c + 1;
    }
    return true;
  }
  static bool Bits8(const std::string& t) {
    if (t.size() != 8) return false;
    for (char c : t)
      if (c != '0' && c != '1') return false;
    return true;
  }

  // ------------------------------------------------------------------------------------------------------------------ argument table
  struct Spec {
    const char* name;
    const char* kinds;   // one letter per argument: i = whole number in [lo, hi] (ranges below), e = word from a list, n = name
  };
  static const std::vector<Spec>& Table() {
    static const std::vector<Spec> t = {
        {"obj_add", "n"},           {"obj_select", "a"},        {"cursor_set", "ccc"},     {"frame_goto", "f"},        {"layer_add", "n"},
        {"layer_remove", "l"},      {"layer_duplicate", "l"},   {"layer_move", "lD"},      {"layer_active", "l"},      {"layer_isolate", "l"},
        {"layer_lock_all", "K"},    {"hide", ""},               {"reveal", ""},            {"layer_merge", "l"},       {"layer_mask_add", "ll"},
        {"layer_mask_remove", "ll"}, {"layer_duplicate_object", "a"}, {"blank_frame_add", ""}, {"frame_delete", ""},    {"frame_duplicate", "M"},
        {"frame_clean_duplicate", ""}, {"frame_clean_loose", "p"}, {"select_all", "S"},    {"delete", ""},             {"duplicate", ""},
        {"duplicate_move", "ccc"},  {"mirror", "XP"},           {"stroke_flip", ""},       {"stroke_cyclical_set", "C"}, {"stroke_join", ""},
        {"stroke_separate", ""},    {"move_to_layer", "l"},     {"snap_to_grid", "g"},     {"snap_to_cursor", ""},     {"snap_cursor_to_selected", ""},
        {"stroke_arrange", "A"},    {"stroke_merge_by_distance", "d"}, {"stroke_simplify_fixed", "s"}, {"stroke_subdivide", "u"}, {"stroke_smooth", ""},
        {"material_set", "m"},      {"material_lock_all", ""},  {"material_unlock_all", ""}, {"material_lock_unused", ""}, {"material_hide", "m"},
        {"material_reveal", ""},    {"material_isolate", "m"},  {"material_select", "m"},  {"vertex_color_set", "rrr"}, {"vertex_color_invert", ""},
        {"vertex_group_assign", "w"}, {"vertex_group_invert", ""}, {"mod_add", "*"},       {"mod_remove", "q"},        {"mod_copy", "q"},
        {"mod_up", "q"},            {"mod_down", "q"},          {"mod_apply", "q"},        {"stroke_new", "*"},        {"undo", ""},
        {"redo", ""}};
    return t;
  }
  static bool Known(const std::string& c) {
    for (const Spec& s : Table())
      if (c == s.name) return true;
    return false;
  }
  static const char* KindOf(const std::string& c) {
    for (const Spec& s : Table())
      if (c == s.name) return s.kinds;
    return "";
  }
  // range of a number kind letter
  static void Range(char k, long long& lo, long long& hi) {
    lo = 0;
    hi = 0;
    switch (k) {
      case 'a': lo = 1; hi = 4; break;
      case 'c': lo = -kLimit; hi = kLimit; break;
      case 'f': lo = 0; hi = kMaxFrameNumber; break;
      case 'l': lo = 1; hi = 8; break;
      case 'p': lo = 1; hi = 16; break;
      case 'g': lo = 1; hi = 1000; break;
      case 'd': lo = 0; hi = 1000; break;
      case 's': lo = 1; hi = 8; break;
      case 'u': lo = 1; hi = 4; break;
      case 'm': lo = 0; hi = 7; break;
      case 'r': lo = 0; hi = 255; break;
      case 'w': lo = 0; hi = 1000; break;
      case 'q': lo = 1; hi = 6; break;
      default: break;
    }
  }
  static const char* Words4(char k) {   // the word list of a word kind letter, '|' separated
    switch (k) {
      case 'D': return "up|down";
      case 'K': return "lock|unlock";
      case 'M': return "active|all";
      case 'S': return "select|deselect|invert|toggle";
      case 'X': return "x|y|z";
      case 'P': return "origin|cursor";
      case 'C': return "open|close|toggle";
      case 'A': return "top|bottom|up|down";
      default: return "";
    }
  }
  static bool InList(const std::string& w, const char* list) {
    const std::string l(list);
    size_t from = 0;
    for (;;) {
      const size_t bar = l.find('|', from);
      if (l.substr(from, bar == std::string::npos ? std::string::npos : bar - from) == w) return true;
      if (bar == std::string::npos) return false;
      from = bar + 1;
    }
  }
  static bool IsWordKind(char k) { return k == 'D' || k == 'K' || k == 'M' || k == 'S' || k == 'X' || k == 'P' || k == 'C' || k == 'A'; }

  static void ParseNum(const std::string& a, size_t k, long long lo, long long hi, std::vector<long long>& ns) {
    long long v = 0;
    if (!ParseWhole(a, v)) Refuse("argument " + std::to_string(k) + " is not a whole number");
    if (v < lo || v > hi) Refuse("argument " + std::to_string(k) + " is out of range");
    ns.push_back(v);
  }

  // Arguments are read into ns (numbers) and ws (words and names) in the order of the kind letters.
  static void Parse(const std::string& cmd, const std::vector<std::string>& w, std::vector<long long>& ns, std::vector<std::string>& ws) {
    const std::string kinds = KindOf(cmd);
    if (cmd == "mod_add") {
      if (w.empty() || (w[0] != "offset" && w[0] != "scale")) Refuse("argument 1 is not a modifier type");
      const size_t want = w[0] == "offset" ? 4 : 2;
      if (w.size() != want) Refuse("expects " + std::to_string(want) + " arguments");
      ws.push_back(w[0]);
      for (size_t k = 1; k < w.size(); ++k) ParseNum(w[k], k + 1, w[0] == "offset" ? -kLimit : 1, w[0] == "offset" ? kLimit : 1000, ns);
      return;
    }
    if (cmd == "stroke_new") {
      if (w.size() < 4 || (w.size() - 1) % 3 != 0 || (w.size() - 1) / 3 > kMaxPoints) Refuse("expects a material and 1 to 16 points of three numbers");
      for (size_t k = 0; k < w.size(); ++k) ParseNum(w[k], k + 1, k == 0 ? 0 : -kLimit, k == 0 ? 7 : kLimit, ns);
      return;
    }
    if (w.size() != kinds.size()) Refuse("expects " + std::to_string(kinds.size()) + " arguments");
    for (size_t k = 0; k < kinds.size(); ++k) {
      const char kd = kinds[k];
      if (kd == 'n') {
        if (!GoodName(w[k], 16, false)) Refuse("argument " + std::to_string(k + 1) + " is not a name");
        ws.push_back(w[k]);
      } else if (IsWordKind(kd)) {
        if (!InList(w[k], Words4(kd))) Refuse("argument " + std::to_string(k + 1) + " is not one of " + Words4(kd));
        ws.push_back(w[k]);
      } else {
        long long lo = 0, hi = 0;
        Range(kd, lo, hi);
        ParseNum(w[k], k + 1, lo, hi, ns);
      }
    }
  }

  // ------------------------------------------------------------------------------------------------------------------ undo
  std::string Undo() {
    if (undo_.empty()) Refuse("nothing to undo");
    redo_.push_back(st_);
    st_ = undo_.back();
    undo_.pop_back();
    return "undone";
  }
  std::string Redo() {
    if (redo_.empty()) Refuse("nothing to redo");
    undo_.push_back(st_);
    st_ = redo_.back();
    redo_.pop_back();
    return "redone";
  }

  // ------------------------------------------------------------------------------------------------------------------ guards
  Object& Obj() {
    if (st_.act == 0) Refuse("no active object");
    return st_.objs[st_.act - 1];
  }
  static Layer& ActiveLayer(Object& o) {
    if (o.act == 0) Refuse("no active layer");
    return o.layers[o.act - 1];
  }
  static Layer& EditLayer(Object& o) {
    Layer& l = ActiveLayer(o);
    if (l.hide) Refuse("layer is hidden");
    if (l.lock) Refuse("layer is locked");
    return l;
  }
  Frame& FrameHere(Layer& l) {
    for (Frame& f : l.frames)
      if (f.f == frame_) return f;
    Refuse("no frame here");
  }
  static void NeedLayer(const Object& o, long long i) {
    if (i > static_cast<long long>(o.layers.size())) Refuse("no such layer");
  }
  struct Ctx {
    Object* o;
    Layer* l;
    Frame* f;
    std::vector<Stroke*> sel;
  };
  Ctx Strokes(bool lockmat) {
    Ctx c;
    c.o = &Obj();
    c.l = &EditLayer(*c.o);
    c.f = &FrameHere(*c.l);
    for (Stroke& s : c.f->strokes)
      if (s.sel) c.sel.push_back(&s);
    if (c.sel.empty()) Refuse("nothing selected");
    if (lockmat)
      for (const Stroke* s : c.sel)
        if (c.o->lock[static_cast<size_t>(s->mat)]) Refuse("material is locked");
    return c;
  }
  static std::vector<Stroke*> AllStrokes(Object& o) {
    std::vector<Stroke*> v;
    for (Layer& l : o.layers)
      for (Frame& f : l.frames)
        for (Stroke& s : f.strokes) v.push_back(&s);
    return v;
  }
  static std::string Num(long long v) { return std::to_string(v); }

  // ------------------------------------------------------------------------------------------------------------------ dispatcher
  std::string Exec(const std::string& c, const std::vector<long long>& n, const std::vector<std::string>& w) {
    if (c == "obj_add") return ObjAdd(w[0]);
    if (c == "obj_select") {
      if (n[0] > static_cast<long long>(st_.objs.size())) Refuse("no such object");
      st_.act = static_cast<size_t>(n[0]);
      return "object " + Num(n[0]) + " active";
    }
    if (c == "cursor_set") {
      st_.cur = {{n[0], n[1], n[2]}};
      return "cursor " + Triple(st_.cur, ",");
    }
    if (c == "frame_goto") {
      frame_ = n[0];
      return "frame " + Num(n[0]);
    }
    if (c == "layer_add") return LayerAdd(w[0]);
    if (c == "layer_remove") return LayerRemove(n[0]);
    if (c == "layer_duplicate") return LayerDuplicate(n[0]);
    if (c == "layer_move") return LayerMove(n[0], w[0]);
    if (c == "layer_active") {
      Object& o = Obj();
      NeedLayer(o, n[0]);
      o.act = static_cast<size_t>(n[0]);
      return "layer " + Num(n[0]) + " active";
    }
    if (c == "layer_isolate") return LayerIsolate(n[0]);
    if (c == "layer_lock_all") return LayerLockAll(w[0]);
    if (c == "hide") return Hide();
    if (c == "reveal") return Reveal();
    if (c == "layer_merge") return LayerMerge(n[0]);
    if (c == "layer_mask_add" || c == "layer_mask_remove") return LayerMask(c == "layer_mask_add", n[0], n[1]);
    if (c == "layer_duplicate_object") return LayerDuplicateObject(n[0]);
    if (c == "blank_frame_add") return BlankFrameAdd();
    if (c == "frame_delete") return FrameDelete();
    if (c == "frame_duplicate") return FrameDuplicate(w[0]);
    if (c == "frame_clean_duplicate") return FrameCleanDuplicate();
    if (c == "frame_clean_loose") return FrameCleanLoose(n[0]);
    if (c == "stroke_new") return StrokeNew(n);
    if (c == "select_all") return SelectAll(w[0]);
    if (c == "delete") return Delete();
    if (c == "duplicate") return Duplicate(0, 0, 0, false);
    if (c == "duplicate_move") return Duplicate(n[0], n[1], n[2], true);
    if (c == "mirror") return Mirror(w[0], w[1]);
    if (c == "stroke_flip") return StrokeFlip();
    if (c == "stroke_cyclical_set") return CyclicalSet(w[0]);
    if (c == "stroke_join") return StrokeJoin();
    if (c == "stroke_separate") return StrokeSeparate();
    if (c == "move_to_layer") return MoveToLayer(n[0]);
    if (c == "snap_to_grid") return SnapToGrid(n[0]);
    if (c == "snap_to_cursor") return SnapToCursor();
    if (c == "snap_cursor_to_selected") return SnapCursorToSelected();
    if (c == "stroke_arrange") return Arrange(w[0]);
    if (c == "stroke_merge_by_distance") return MergeByDistance(n[0]);
    if (c == "stroke_simplify_fixed") return SimplifyFixed(n[0]);
    if (c == "stroke_subdivide") return Subdivide(n[0]);
    if (c == "stroke_smooth") return Smooth();
    if (c == "material_set") return MaterialSet(n[0]);
    if (c == "material_lock_all" || c == "material_unlock_all") return MaterialLockAll(c == "material_lock_all");
    if (c == "material_lock_unused") return MaterialLockUnused();
    if (c == "material_hide") return MaterialHide(n[0]);
    if (c == "material_reveal") return MaterialReveal();
    if (c == "material_isolate") return MaterialIsolate(n[0]);
    if (c == "material_select") return MaterialSelect(n[0]);
    if (c == "vertex_color_set" || c == "vertex_color_invert" || c == "vertex_group_assign" || c == "vertex_group_invert") return VertexEdit(c, n);
    return ModEdit(c, n, w);
  }

  // ------------------------------------------------------------------------------------------------------------------ objects and layers
  std::string ObjAdd(const std::string& name) {
    if (st_.objs.size() >= kMaxObjects) Refuse("at most 4 objects");
    for (const Object& o : st_.objs)
      if (o.name == name) Refuse("name in use");
    Object o;
    o.name = name;
    st_.objs.push_back(o);
    st_.act = st_.objs.size();
    return "object " + Num(static_cast<long long>(st_.act)) + " added";
  }
  std::string LayerAdd(const std::string& name) {
    Object& o = Obj();
    if (o.layers.size() >= kMaxLayers) Refuse("at most 8 layers");
    for (const Layer& l : o.layers)
      if (l.name == name) Refuse("name in use");
    Layer l;
    l.name = name;
    o.layers.insert(o.layers.begin() + static_cast<long>(o.act), l);
    o.act += 1;
    return "layer " + Num(static_cast<long long>(o.act)) + " added";
  }
  static void DropMask(Object& o, const std::string& gone) {
    for (Layer& l : o.layers) {
      std::vector<std::string> keep;
      for (const std::string& m : l.masks)
        if (m != gone) keep.push_back(m);
      l.masks = keep;
    }
  }
  std::string LayerRemove(long long i) {
    Object& o = Obj();
    NeedLayer(o, i);
    const std::string gone = o.layers[static_cast<size_t>(i - 1)].name;
    o.layers.erase(o.layers.begin() + (i - 1));
    DropMask(o, gone);
    const size_t ui = static_cast<size_t>(i);
    if (o.layers.empty()) {
      o.act = 0;
    } else if (ui == o.act) {
      o.act = ui > 1 ? ui - 1 : 1;
    } else if (ui < o.act) {
      o.act -= 1;
    }
    return "layer " + Num(i) + " removed";
  }
  static std::vector<std::string> LayerNames(const Object& o) {
    std::vector<std::string> v;
    for (const Layer& l : o.layers) v.push_back(l.name);
    return v;
  }
  std::string LayerDuplicate(long long i) {
    Object& o = Obj();
    NeedLayer(o, i);
    if (o.layers.size() >= kMaxLayers) Refuse("at most 8 layers");
    Layer c = o.layers[static_cast<size_t>(i - 1)];
    c.name = Unique(c.name, LayerNames(o));
    o.layers.insert(o.layers.begin() + i, c);
    o.act = static_cast<size_t>(i) + 1;
    return "layer " + Num(i) + " duplicated as " + Num(i + 1);
  }
  std::string LayerMove(long long i, const std::string& dir) {
    Object& o = Obj();
    NeedLayer(o, i);
    const bool up = dir == "up";
    if (up && i == static_cast<long long>(o.layers.size())) Refuse("already at the top");
    if (!up && i == 1) Refuse("already at the bottom");
    const size_t a = static_cast<size_t>(i), b = up ? a + 1 : a - 1;
    std::swap(o.layers[a - 1], o.layers[b - 1]);
    if (o.act == a) {
      o.act = b;
    } else if (o.act == b) {
      o.act = a;
    }
    return "layer " + Num(i) + " moved " + dir;
  }
  std::string LayerIsolate(long long i) {
    Object& o = Obj();
    NeedLayer(o, i);
    bool others = true;
    for (size_t k = 0; k < o.layers.size(); ++k)
      if (k + 1 != static_cast<size_t>(i) && !o.layers[k].hide) others = false;
    if (others && !o.layers[static_cast<size_t>(i - 1)].hide) {
      for (Layer& l : o.layers) l.hide = 0;
      return "layers shown";
    }
    for (size_t k = 0; k < o.layers.size(); ++k) o.layers[k].hide = (k + 1 == static_cast<size_t>(i)) ? 0 : 1;
    return "layer " + Num(i) + " isolated";
  }
  std::string LayerLockAll(const std::string& what) {
    Object& o = Obj();
    if (o.layers.empty()) Refuse("no layers");
    for (Layer& l : o.layers) l.lock = what == "lock" ? 1 : 0;
    return Num(static_cast<long long>(o.layers.size())) + " layers " + what + "ed";
  }
  std::string Hide() {
    Object& o = Obj();
    Layer& l = ActiveLayer(o);
    if (l.hide) Refuse("already hidden");
    l.hide = 1;
    return "layer " + Num(static_cast<long long>(o.act)) + " hidden";
  }
  std::string Reveal() {
    Object& o = Obj();
    long long n = 0;
    for (const Layer& l : o.layers) n += l.hide;
    if (n == 0) Refuse("nothing hidden");
    for (Layer& l : o.layers) l.hide = 0;
    return Num(n) + " layers shown";
  }
  std::string LayerMerge(long long i) {
    Object& o = Obj();
    NeedLayer(o, i);
    if (i == 1) Refuse("nothing below");
    Layer& up = o.layers[static_cast<size_t>(i - 1)];
    Layer& lo = o.layers[static_cast<size_t>(i - 2)];
    if (up.lock || lo.lock) Refuse("layer is locked");
    size_t frames = lo.frames.size();
    for (const Frame& f : up.frames) {
      const Frame* hit = nullptr;
      for (const Frame& g : lo.frames)
        if (g.f == f.f) hit = &g;
      if (hit != nullptr) {
        if (hit->strokes.size() + f.strokes.size() > kMaxStrokes) Refuse("at most 8 strokes");
      } else {
        if (f.strokes.size() > kMaxStrokes) Refuse("at most 8 strokes");
        if (++frames > kMaxFrames) Refuse("at most 8 frames");
      }
    }
    for (const Frame& f : up.frames) {
      Frame* hit = nullptr;
      for (Frame& g : lo.frames)
        if (g.f == f.f) hit = &g;
      if (hit != nullptr) {
        hit->strokes.insert(hit->strokes.end(), f.strokes.begin(), f.strokes.end());
      } else {
        size_t at = 0;
        while (at < lo.frames.size() && lo.frames[at].f < f.f) ++at;
        lo.frames.insert(lo.frames.begin() + static_cast<long>(at), f);
      }
    }
    const std::string gone = up.name;
    o.layers.erase(o.layers.begin() + (i - 1));
    DropMask(o, gone);
    o.act = static_cast<size_t>(i - 1);
    return "layer " + Num(i) + " merged into " + Num(i - 1);
  }
  std::string LayerMask(bool add, long long i, long long j) {
    Object& o = Obj();
    NeedLayer(o, i);
    NeedLayer(o, j);
    if (add && i == j) Refuse("a layer cannot mask itself");
    const std::string& name = o.layers[static_cast<size_t>(j - 1)].name;
    std::vector<std::string>& m = o.layers[static_cast<size_t>(i - 1)].masks;
    size_t at = m.size();
    for (size_t k = 0; k < m.size(); ++k)
      if (m[k] == name) at = k;
    if (add) {
      if (at != m.size()) Refuse("already masked");
      m.push_back(name);
      return "layer " + Num(i) + " masked by " + Num(j);
    }
    if (at == m.size()) Refuse("not masked");
    m.erase(m.begin() + static_cast<long>(at));
    return "layer " + Num(i) + " unmasked by " + Num(j);
  }
  std::string LayerDuplicateObject(long long k) {
    Object& o = Obj();
    Layer& l = ActiveLayer(o);
    if (k > static_cast<long long>(st_.objs.size())) Refuse("no such object");
    if (static_cast<size_t>(k) == st_.act) Refuse("same object");
    Object& t = st_.objs[static_cast<size_t>(k - 1)];
    if (t.layers.size() >= kMaxLayers) Refuse("at most 8 layers");
    Layer c = l;
    c.name = Unique(c.name, LayerNames(t));
    t.layers.push_back(c);
    t.act = t.layers.size();
    return "layer " + Num(static_cast<long long>(o.act)) + " copied to object " + Num(k);
  }

  // ------------------------------------------------------------------------------------------------------------------ frames
  std::string BlankFrameAdd() {
    Object& o = Obj();
    Layer& l = EditLayer(o);
    for (const Frame& f : l.frames)
      if (f.f == frame_) Refuse("frame exists");
    if (l.frames.size() >= kMaxFrames) Refuse("at most 8 frames");
    InsertFrame(l, frame_, {});
    return "frame " + Num(frame_) + " added";
  }
  static void InsertFrame(Layer& l, long long at, const std::vector<Stroke>& strokes) {
    size_t p = 0;
    while (p < l.frames.size() && l.frames[p].f < at) ++p;
    Frame f;
    f.f = at;
    f.strokes = strokes;
    l.frames.insert(l.frames.begin() + static_cast<long>(p), f);
  }
  std::string FrameDelete() {
    Object& o = Obj();
    Layer& l = EditLayer(o);
    FrameHere(l);
    for (size_t k = 0; k < l.frames.size(); ++k)
      if (l.frames[k].f == frame_) {
        l.frames.erase(l.frames.begin() + static_cast<long>(k));
        break;
      }
    return "frame " + Num(frame_) + " deleted";
  }
  bool HasFrame(const Layer& l, long long f) const {
    for (const Frame& g : l.frames)
      if (g.f == f) return true;
    return false;
  }
  std::string FrameDuplicate(const std::string& mode) {
    Object& o = Obj();
    std::vector<Layer*> targets;
    if (mode == "active") {
      Layer& l = EditLayer(o);
      FrameHere(l);
      targets.push_back(&l);
    } else {
      for (Layer& l : o.layers)
        if (!l.lock && !l.hide && HasFrame(l, frame_)) targets.push_back(&l);
      if (targets.empty()) {
        if (o.layers.empty()) Refuse("no active layer");
        Refuse("no frame here");
      }
    }
    if (frame_ + 1 > kMaxFrameNumber) Refuse("frame out of range");
    for (const Layer* l : targets) {
      if (HasFrame(*l, frame_ + 1)) Refuse("target frame exists");
      if (l->frames.size() >= kMaxFrames) Refuse("at most 8 frames");
    }
    for (Layer* l : targets) {
      std::vector<Stroke> copy;
      for (const Frame& f : l->frames)
        if (f.f == frame_) copy = f.strokes;
      InsertFrame(*l, frame_ + 1, copy);
    }
    return Num(static_cast<long long>(targets.size())) + " frames duplicated";
  }
  static bool SameFrame(const Frame& a, const Frame& b) {
    if (a.strokes.size() != b.strokes.size()) return false;
    for (size_t i = 0; i < a.strokes.size(); ++i) {
      const Stroke& x = a.strokes[i];
      const Stroke& y = b.strokes[i];
      if (x.pts != y.pts || x.cyc != y.cyc || x.mat != y.mat || x.col != y.col || x.wgt != y.wgt) return false;
    }
    return true;
  }
  std::string FrameCleanDuplicate() {
    Object& o = Obj();
    Layer& l = EditLayer(o);
    std::vector<Frame> keep;
    long long gone = 0;
    for (size_t k = 0; k < l.frames.size(); ++k) {
      if (k > 0 && SameFrame(l.frames[k], l.frames[k - 1])) {
        ++gone;
      } else {
        keep.push_back(l.frames[k]);
      }
    }
    if (gone == 0) Refuse("no duplicates");
    l.frames = keep;
    return Num(gone) + " frames removed";
  }
  std::string FrameCleanLoose(long long k) {
    Object& o = Obj();
    Layer& l = EditLayer(o);
    long long gone = 0;
    for (Frame& f : l.frames) {
      std::vector<Stroke> keep;
      for (const Stroke& s : f.strokes) {
        if (static_cast<long long>(s.pts.size()) > k) {
          keep.push_back(s);
        } else {
          ++gone;
        }
      }
      f.strokes = keep;
    }
    if (gone == 0) Refuse("no loose strokes");
    return Num(gone) + " strokes removed";
  }

  // ------------------------------------------------------------------------------------------------------------------ strokes
  std::string StrokeNew(const std::vector<long long>& n) {
    Object& o = Obj();
    Layer& l = EditLayer(o);
    Frame& f = FrameHere(l);
    if (o.lock[static_cast<size_t>(n[0])]) Refuse("material is locked");
    if (f.strokes.size() >= kMaxStrokes) Refuse("at most 8 strokes");
    Stroke s;
    s.mat = static_cast<int>(n[0]);
    for (size_t k = 1; k < n.size(); k += 3) s.pts.push_back({{n[k], n[k + 1], n[k + 2]}});
    f.strokes.push_back(s);
    return "stroke " + Num(static_cast<long long>(f.strokes.size())) + " added";
  }
  std::string SelectAll(const std::string& action) {
    Object& o = Obj();
    Layer& l = ActiveLayer(o);
    if (l.hide) Refuse("layer is hidden");
    Frame& f = FrameHere(l);
    if (f.strokes.empty()) Refuse("no strokes");
    std::string a = action;
    if (a == "toggle") {
      bool any = false;
      for (const Stroke& s : f.strokes) any = any || s.sel;
      a = any ? "deselect" : "select";
    }
    long long count = 0;
    for (Stroke& s : f.strokes) {
      const bool can = !o.hide[static_cast<size_t>(s.mat)];
      if (a == "select" && can) s.sel = 1;
      if (a == "deselect") s.sel = 0;
      if (a == "invert" && can) s.sel = 1 - s.sel;
      count += s.sel;
    }
    return Num(count) + " strokes selected";
  }
  std::string Delete() {
    Ctx c = Strokes(true);
    std::vector<Stroke> keep;
    for (const Stroke& s : c.f->strokes)
      if (!s.sel) keep.push_back(s);
    c.f->strokes = keep;
    return Num(static_cast<long long>(c.sel.size())) + " strokes deleted";
  }
  std::string Duplicate(long long dx, long long dy, long long dz, bool move) {
    Ctx c = Strokes(true);
    if (move && dx == 0 && dy == 0 && dz == 0) Refuse("zero move");
    if (c.f->strokes.size() + c.sel.size() > kMaxStrokes) Refuse("at most 8 strokes");
    std::vector<Stroke> copies;
    for (const Stroke* s : c.sel) {
      Stroke x = *s;
      for (Pt& p : x.pts) {
        p[0] += dx;
        p[1] += dy;
        p[2] += dz;
        if (!InRange(p[0]) || !InRange(p[1]) || !InRange(p[2])) Refuse("coordinate out of range");
      }
      copies.push_back(x);
    }
    const long long n = static_cast<long long>(c.sel.size());
    for (Stroke& s : c.f->strokes) s.sel = 0;
    for (const Stroke& s : copies) c.f->strokes.push_back(s);
    return Num(n) + " strokes duplicated";
  }
  std::string Mirror(const std::string& axis, const std::string& pivot) {
    Ctx c = Strokes(true);
    const size_t k = axis == "x" ? 0 : (axis == "y" ? 1 : 2);
    const long long at = pivot == "origin" ? 0 : st_.cur[k];
    for (const Stroke* s : c.sel)
      for (const Pt& p : s->pts)
        if (!InRange(2 * at - p[k])) Refuse("coordinate out of range");
    for (Stroke* s : c.sel)
      for (Pt& p : s->pts) p[k] = 2 * at - p[k];
    return Num(static_cast<long long>(c.sel.size())) + " strokes mirrored in " + axis;
  }
  std::string StrokeFlip() {
    Ctx c = Strokes(true);
    for (Stroke* s : c.sel) {
      const size_t n = s->pts.size();
      for (size_t i = 0; i < n / 2; ++i) std::swap(s->pts[i], s->pts[n - 1 - i]);
    }
    return Num(static_cast<long long>(c.sel.size())) + " strokes flipped";
  }
  std::string CyclicalSet(const std::string& mode) {
    Ctx c = Strokes(true);
    std::vector<int> want;
    long long changed = 0;
    for (const Stroke* s : c.sel) {
      int v = mode == "open" ? 0 : (mode == "close" ? 1 : 1 - s->cyc);
      if (v == 1 && s->cyc == 0 && s->pts.size() < 3) Refuse("a stroke has fewer than 3 points");
      want.push_back(v);
      if (v != s->cyc) ++changed;
    }
    if (changed == 0) Refuse("no change");
    for (size_t i = 0; i < c.sel.size(); ++i) c.sel[i]->cyc = want[i];
    return Num(changed) + " strokes changed";
  }
  std::string StrokeJoin() {
    Ctx c = Strokes(true);
    if (c.sel.size() < 2) Refuse("two strokes needed");
    std::vector<Pt> all;
    for (const Stroke* s : c.sel) all.insert(all.end(), s->pts.begin(), s->pts.end());
    if (all.size() > kMaxPoints) Refuse("too many points");
    Stroke* first = c.sel[0];
    first->pts = all;
    first->cyc = 0;
    std::vector<Stroke> keep;
    for (const Stroke& s : c.f->strokes)
      if (!s.sel || &s == first) keep.push_back(s);
    c.f->strokes = keep;
    return Num(static_cast<long long>(c.sel.size())) + " strokes joined";
  }
  std::string StrokeSeparate() {
    Ctx c = Strokes(true);
    Object& o = *c.o;
    if (o.layers.size() >= kMaxLayers) Refuse("at most 8 layers");
    Layer fresh;
    fresh.name = Unique(c.l->name, LayerNames(o));
    Frame nf;
    nf.f = frame_;
    std::vector<Stroke> keep;
    for (const Stroke& s : c.f->strokes) (s.sel ? nf.strokes : keep).push_back(s);
    const long long n = static_cast<long long>(nf.strokes.size());
    c.f->strokes = keep;
    fresh.frames.push_back(nf);
    o.layers.insert(o.layers.begin() + static_cast<long>(o.act), fresh);
    o.act += 1;
    return Num(n) + " strokes separated to layer " + Num(static_cast<long long>(o.act));
  }
  std::string MoveToLayer(long long j) {
    Ctx c = Strokes(true);
    Object& o = *c.o;
    NeedLayer(o, j);
    if (static_cast<size_t>(j) == o.act) Refuse("same layer");
    Layer& t = o.layers[static_cast<size_t>(j - 1)];
    Frame* tf = nullptr;
    for (Frame& g : t.frames)
      if (g.f == frame_) tf = &g;
    if (tf == nullptr && t.frames.size() >= kMaxFrames) Refuse("at most 8 frames");
    const size_t n = c.sel.size();
    if (n + (tf != nullptr ? tf->strokes.size() : 0) > kMaxStrokes) Refuse("at most 8 strokes");
    std::vector<Stroke> moved, keep;
    for (const Stroke& s : c.f->strokes) (s.sel ? moved : keep).push_back(s);
    c.f->strokes = keep;
    if (tf == nullptr) {
      InsertFrame(t, frame_, moved);
    } else {
      tf->strokes.insert(tf->strokes.end(), moved.begin(), moved.end());
    }
    return Num(static_cast<long long>(n)) + " strokes moved to layer " + Num(j);
  }
  std::string SnapToGrid(long long g) {
    Ctx c = Strokes(true);
    for (const Stroke* s : c.sel)
      for (const Pt& p : s->pts)
        for (long long v : p)
          if (!InRange(FloorDiv(2 * v + g, 2 * g) * g)) Refuse("coordinate out of range");
    for (Stroke* s : c.sel)
      for (Pt& p : s->pts)
        for (long long& v : p) v = FloorDiv(2 * v + g, 2 * g) * g;
    return Num(static_cast<long long>(c.sel.size())) + " strokes snapped";
  }
  std::string SnapToCursor() {
    Ctx c = Strokes(true);
    for (Stroke* s : c.sel)
      for (Pt& p : s->pts) p = st_.cur;
    return Num(static_cast<long long>(c.sel.size())) + " strokes snapped";
  }
  std::string SnapCursorToSelected() {
    Ctx c = Strokes(false);
    long long sum[3] = {0, 0, 0}, cnt = 0;
    for (const Stroke* s : c.sel)
      for (const Pt& p : s->pts) {
        for (size_t k = 0; k < 3; ++k) sum[k] += p[k];
        ++cnt;
      }
    for (size_t k = 0; k < 3; ++k) st_.cur[k] = FloorDiv(sum[k], cnt);
    return "cursor " + Triple(st_.cur, ",");
  }
  std::string Arrange(const std::string& dir) {
    Ctx c = Strokes(false);
    std::vector<Stroke>& v = c.f->strokes;
    const std::vector<Stroke> old = v;
    const long long n = static_cast<long long>(c.sel.size());
    if (dir == "top" || dir == "bottom") {
      std::vector<Stroke> a, b;
      for (const Stroke& s : old) (s.sel ? a : b).push_back(s);
      v.clear();
      const std::vector<Stroke>& first = dir == "top" ? b : a;
      const std::vector<Stroke>& second = dir == "top" ? a : b;
      v.insert(v.end(), first.begin(), first.end());
      v.insert(v.end(), second.begin(), second.end());
    } else if (dir == "up") {
      for (size_t k = v.size() - 1; k-- > 0;)
        if (v[k].sel && !v[k + 1].sel) std::swap(v[k], v[k + 1]);
    } else {
      for (size_t k = 1; k < v.size(); ++k)
        if (v[k].sel && !v[k - 1].sel) std::swap(v[k], v[k - 1]);
    }
    bool same = true;
    for (size_t k = 0; k < v.size(); ++k)
      if (!(v[k].pts == old[k].pts && v[k].mat == old[k].mat && v[k].sel == old[k].sel && v[k].col == old[k].col && v[k].wgt == old[k].wgt && v[k].cyc == old[k].cyc)) same = false;
    if (same) {
      v = old;
      Refuse("already there");
    }
    return Num(n) + " strokes moved " + dir;
  }
  std::string MergeByDistance(long long d) {
    Ctx c = Strokes(true);
    long long gone = 0;
    std::vector<std::vector<Pt>> out;
    for (const Stroke* s : c.sel) {
      std::vector<Pt> kept{s->pts[0]};
      for (size_t k = 1; k < s->pts.size(); ++k) {
        const Pt& q = kept.back();
        long long d2 = 0;
        for (size_t a = 0; a < 3; ++a) d2 += (s->pts[k][a] - q[a]) * (s->pts[k][a] - q[a]);
        if (d2 > d * d) kept.push_back(s->pts[k]);
      }
      gone += static_cast<long long>(s->pts.size() - kept.size());
      out.push_back(kept);
    }
    if (gone == 0) Refuse("no points merged");
    for (size_t i = 0; i < c.sel.size(); ++i) c.sel[i]->pts = out[i];
    return Num(gone) + " points merged";
  }
  std::string SimplifyFixed(long long n) {
    Ctx c = Strokes(true);
    long long gone = 0;
    std::vector<std::vector<Pt>> out;
    for (const Stroke* s : c.sel) {
      std::vector<Pt> kept;
      for (size_t k = 0; k < s->pts.size(); ++k)
        if (static_cast<long long>(k) % (n + 1) == 0 || k + 1 == s->pts.size()) kept.push_back(s->pts[k]);
      gone += static_cast<long long>(s->pts.size() - kept.size());
      out.push_back(kept);
    }
    if (gone == 0) Refuse("no points removed");
    for (size_t i = 0; i < c.sel.size(); ++i) c.sel[i]->pts = out[i];
    return Num(gone) + " points removed";
  }
  std::string Subdivide(long long n) {
    Ctx c = Strokes(true);
    long long added = 0;
    std::vector<std::vector<Pt>> out;
    for (const Stroke* s : c.sel) {
      const size_t cnt = s->pts.size();
      const size_t segs = (s->cyc && cnt >= 2) ? cnt : cnt - 1;
      if (cnt + segs * static_cast<size_t>(n) > kMaxPoints) Refuse("too many points");
      std::vector<Pt> q;
      for (size_t k = 0; k < cnt; ++k) {
        q.push_back(s->pts[k]);
        if (k < segs) {
          const Pt& a = s->pts[k];
          const Pt& b = s->pts[(k + 1) % cnt];
          for (long long t = 1; t <= n; ++t) q.push_back({{a[0] + FloorDiv((b[0] - a[0]) * t, n + 1), a[1] + FloorDiv((b[1] - a[1]) * t, n + 1), a[2] + FloorDiv((b[2] - a[2]) * t, n + 1)}});
        }
      }
      added += static_cast<long long>(q.size() - cnt);
      out.push_back(q);
    }
    if (added == 0) Refuse("no segments");
    for (size_t i = 0; i < c.sel.size(); ++i) c.sel[i]->pts = out[i];
    return Num(added) + " points added";
  }
  std::string Smooth() {
    Ctx c = Strokes(true);
    long long changed = 0;
    std::vector<std::vector<Pt>> out;
    for (const Stroke* s : c.sel) {
      const size_t n = s->pts.size();
      std::vector<Pt> q = s->pts;
      if (n >= 3) {
        const size_t from = s->cyc ? 0 : 1, to = s->cyc ? n : n - 1;
        for (size_t k = from; k < to; ++k) {
          const Pt& a = s->pts[(k + n - 1) % n];
          const Pt& b = s->pts[k];
          const Pt& d = s->pts[(k + 1) % n];
          for (size_t i = 0; i < 3; ++i) q[k][i] = FloorDiv(a[i] + 2 * b[i] + d[i], 4);
        }
      }
      if (q != s->pts) ++changed;
      out.push_back(q);
    }
    if (changed == 0) Refuse("no change");
    for (size_t i = 0; i < c.sel.size(); ++i) c.sel[i]->pts = out[i];
    return Num(changed) + " strokes smoothed";
  }
  std::string MaterialSet(long long m) {
    Ctx c = Strokes(true);
    if (c.o->lock[static_cast<size_t>(m)]) Refuse("material is locked");
    for (Stroke* s : c.sel) s->mat = static_cast<int>(m);
    return Num(static_cast<long long>(c.sel.size())) + " strokes set to material " + Num(m);
  }
  std::string VertexEdit(const std::string& cmd, const std::vector<long long>& n) {
    Ctx c = Strokes(true);
    for (Stroke* s : c.sel) {
      if (cmd == "vertex_color_set") {
        for (size_t k = 0; k < 3; ++k) s->col[k] = static_cast<int>(n[k]);
      } else if (cmd == "vertex_color_invert") {
        for (size_t k = 0; k < 3; ++k) s->col[k] = 255 - s->col[k];
      } else if (cmd == "vertex_group_assign") {
        s->wgt = static_cast<int>(n[0]);
      } else {
        s->wgt = 1000 - s->wgt;
      }
    }
    const std::string cnt = Num(static_cast<long long>(c.sel.size()));
    if (cmd == "vertex_color_set") return cnt + " strokes coloured";
    if (cmd == "vertex_group_assign") return cnt + " strokes weighted";
    return cnt + " strokes inverted";
  }

  // ------------------------------------------------------------------------------------------------------------------ materials
  std::string MaterialLockAll(bool lock) {
    Object& o = Obj();
    bool all = true;
    for (int v : o.lock) all = all && (v == (lock ? 1 : 0));
    if (all) Refuse("no change");
    for (int& v : o.lock) v = lock ? 1 : 0;
    return std::string("8 materials ") + (lock ? "locked" : "unlocked");
  }
  std::string MaterialLockUnused() {
    Object& o = Obj();
    std::array<bool, 8> used{};
    for (const Stroke* s : AllStrokes(o)) used[static_cast<size_t>(s->mat)] = true;
    long long n = 0;
    for (size_t m = 0; m < 8; ++m)
      if (!used[m] && !o.lock[m]) {
        o.lock[m] = 1;
        ++n;
      }
    if (n == 0) Refuse("no change");
    return Num(n) + " materials locked";
  }
  static void Unselect(Object& o) {
    for (Stroke* s : AllStrokes(o))
      if (o.hide[static_cast<size_t>(s->mat)]) s->sel = 0;
  }
  std::string MaterialHide(long long m) {
    Object& o = Obj();
    if (o.hide[static_cast<size_t>(m)]) Refuse("already hidden");
    o.hide[static_cast<size_t>(m)] = 1;
    Unselect(o);
    return "material " + Num(m) + " hidden";
  }
  std::string MaterialReveal() {
    Object& o = Obj();
    long long n = 0;
    for (int v : o.hide) n += v;
    if (n == 0) Refuse("nothing hidden");
    o.hide.fill(0);
    return Num(n) + " materials shown";
  }
  std::string MaterialIsolate(long long m) {
    Object& o = Obj();
    bool others = true;
    for (size_t k = 0; k < 8; ++k)
      if (k != static_cast<size_t>(m) && !o.hide[k]) others = false;
    if (others && !o.hide[static_cast<size_t>(m)]) {
      o.hide.fill(0);
      return "materials shown";
    }
    for (size_t k = 0; k < 8; ++k) o.hide[k] = k == static_cast<size_t>(m) ? 0 : 1;
    Unselect(o);
    return "material " + Num(m) + " isolated";
  }
  std::string MaterialSelect(long long m) {
    Object& o = Obj();
    Layer& l = ActiveLayer(o);
    if (l.hide) Refuse("layer is hidden");
    Frame& f = FrameHere(l);
    if (o.hide[static_cast<size_t>(m)]) Refuse("material is hidden");
    long long n = 0;
    for (Stroke& s : f.strokes)
      if (s.mat == m) {
        s.sel = 1;
        ++n;
      }
    if (n == 0) Refuse("no strokes use it");
    return Num(n) + " strokes selected";
  }

  // ------------------------------------------------------------------------------------------------------------------ modifiers
  std::string ModEdit(const std::string& cmd, const std::vector<long long>& n, const std::vector<std::string>& w) {
    Object& o = Obj();
    if (cmd == "mod_add") {
      if (o.mods.size() >= kMaxMods) Refuse("at most 6 modifiers");
      Mod m;
      m.type = w[0];
      m.p = n;
      std::vector<std::string> names;
      for (const Mod& x : o.mods) names.push_back(x.name);
      m.name = Unique(m.type, names);
      o.mods.push_back(m);
      return "modifier " + Num(static_cast<long long>(o.mods.size())) + " added";
    }
    const long long i = n[0];
    if (i > static_cast<long long>(o.mods.size())) Refuse("no such modifier");
    const size_t at = static_cast<size_t>(i - 1);
    if (cmd == "mod_remove") {
      o.mods.erase(o.mods.begin() + static_cast<long>(at));
      return "modifier " + Num(i) + " removed";
    }
    if (cmd == "mod_copy") {
      if (o.mods.size() >= kMaxMods) Refuse("at most 6 modifiers");
      Mod m = o.mods[at];
      std::vector<std::string> names;
      for (const Mod& x : o.mods) names.push_back(x.name);
      m.name = Unique(m.type, names);
      o.mods.insert(o.mods.begin() + i, m);
      return "modifier " + Num(i) + " copied";
    }
    if (cmd == "mod_up") {
      if (i == 1) Refuse("already first");
      std::swap(o.mods[at], o.mods[at - 1]);
      return "modifier " + Num(i) + " moved up";
    }
    if (cmd == "mod_down") {
      if (at + 1 == o.mods.size()) Refuse("already last");
      std::swap(o.mods[at], o.mods[at + 1]);
      return "modifier " + Num(i) + " moved down";
    }
    // mod_apply
    const Mod m = o.mods[at];
    const std::vector<Stroke*> all = AllStrokes(o);
    long long points = 0;
    for (const Stroke* s : all)
      for (const Pt& p : s->pts)
        for (size_t k = 0; k < 3; ++k) {
          const long long v = m.type == "offset" ? p[k] + m.p[k] : FloorDiv(p[k] * m.p[0], 100);
          if (!InRange(v)) Refuse("coordinate out of range");
        }
    for (Stroke* s : all)
      for (Pt& p : s->pts) {
        for (size_t k = 0; k < 3; ++k) p[k] = m.type == "offset" ? p[k] + m.p[k] : FloorDiv(p[k] * m.p[0], 100);
        ++points;
      }
    o.mods.erase(o.mods.begin() + static_cast<long>(at));
    return "modifier " + Num(i) + " applied to " + Num(points) + " points";
  }
};

}  // namespace dino8::kernel::strokelayerdoc
