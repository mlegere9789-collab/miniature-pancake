#pragma once

// Collaboration and project-session models of Dino 8 (header only, namespace dino8::kernel::collabsession).
//
//  Worksharing   a central model with worksets, element ownership, edit requests, synchronisation history, backups, local copies,
//                detaching, open options, reminders and a display of ownership colours.
//  EditSession   proposals over a shared base scene: selection, attribute edits, move with snapping, rotation, copy and paste, delete,
//                vertex editing, undo and redo, typed dimensions and a calibrated measure tool.
//  ProjectStore  hubs, projects, sites with a recoverable bin, a recent list, sheets with versions and issued sets, issues with attachments
//                and a model browser tree.
//
// Every operation returns true and a result text, or false and a message that names what was refused; a refused operation changes nothing.
// The vocabulary (names, words, ranges) is this program's own definition.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <map>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace dino8::kernel::collabsession {

// ---- shared text helpers ----

// Joins texts and whole numbers into one string (used for results and messages).
inline std::string Str(const std::string& s) { return s; }
inline std::string Str(const char* s) { return s; }
template <class T, class = typename std::enable_if<std::is_integral<T>::value>::type>
std::string Str(T v) {
  return std::to_string(v);
}
template <class... A>
std::string Cat(const A&... a) {
  std::string r;
  (void)std::initializer_list<int>{(r += Str(a), 0)...};
  return r;
}

inline std::string TrimBlanks(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) --b;
  return s.substr(a, b - a);
}

// A name: trimmed, 1 to 64 bytes, no control byte and none of the separators | ; , : =
inline bool CleanName(const std::string& raw, std::string& out) {
  const std::string t = TrimBlanks(raw);
  if (t.empty() || t.size() > 64) return false;
  for (char c : t) {
    const unsigned char u = static_cast<unsigned char>(c);
    if (u < 0x20 || u == 0x7f || c == '|' || c == ';' || c == ',' || c == ':' || c == '=') return false;
  }
  out = t;
  return true;
}

inline bool CleanPath(const std::string& raw, std::string& out) {
  const std::string t = TrimBlanks(raw);
  if (t.empty() || t.size() > 200) return false;
  for (char c : t) {
    const unsigned char u = static_cast<unsigned char>(c);
    if (u < 0x20 || u == 0x7f || c == '|') return false;
  }
  out = t;
  return true;
}

inline std::string Lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

inline std::string Join(const std::vector<std::string>& v, const char* sep) {
  std::string out;
  for (size_t i = 0; i < v.size(); ++i) out += (i ? sep : "") + v[i];
  return out;
}

// A whole number: 1 to 9 decimal digits, nothing else.
inline bool ParseWhole(const std::string& s, int& out) {
  if (s.empty() || s.size() > 9) return false;
  int v = 0;
  for (char c : s) {
    if (c < '0' || c > '9') return false;
    v = v * 10 + (c - '0');
  }
  out = v;
  return true;
}

// A decimal number: optional minus, digits, optional point and digits; at most 20 bytes; no exponent.
inline bool ParseReal(const std::string& s, double& out) {
  if (s.empty() || s.size() > 20) return false;
  size_t i = 0;
  if (s[0] == '-') ++i;
  size_t digits = 0, frac = 0;
  while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i, ++digits;
  if (i < s.size() && s[i] == '.') {
    ++i;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i, ++frac;
    if (frac == 0) return false;
  }
  if (digits == 0 || i != s.size()) return false;
  out = std::strtod(s.c_str(), nullptr);
  return true;
}

// A number as text: six decimals with trailing zeros dropped, never "-0".
inline std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.6f", v);
  std::string s = b;
  while (s.back() == '0') s.pop_back();
  if (s.back() == '.') s.pop_back();
  if (s == "-0") s = "0";
  return s;
}

inline bool ValidHex(const std::string& s, std::string& canon) {
  if (s.size() != 7 || s[0] != '#') return false;
  canon = "#";
  for (size_t i = 1; i < 7; ++i) {
    const char c = s[i];
    if (c >= '0' && c <= '9') canon += c;
    else if (c >= 'a' && c <= 'f') canon += c;
    else if (c >= 'A' && c <= 'F') canon += static_cast<char>(c - 'A' + 'a');
    else return false;
  }
  return true;
}

// ---- Worksharing ----

class Worksharing {
 public:
  struct Elem {
    std::string workset;
    std::string owner;
    int value = 0;
    int rev = 1;
  };
  struct Req {
    int element;
    std::string who;
  };
  struct Hist {
    int rev;
    std::string user, comment;
    int changes;
  };
  struct Local {
    std::string user;
    int base = 1;
    std::map<int, int> pending;
  };

  bool On() const { return mode_ != 0; }

  // mode "cloud" or "network"; a cloud path starts with "cloud:", a network path does not.
  bool Enable(const std::string& mode, const std::string& rawpath, std::string& out) {
    if (mode_ != 0) return Fail(out, "collaboration is already on");
    int m = 0;
    if (mode == "cloud") m = 1;
    else if (mode == "network") m = 2;
    else return Fail(out, Cat("mode must be cloud or network, got '", mode, "'"));
    std::string p;
    if (!CleanPath(rawpath, p)) return Fail(out, "path is not valid");
    const bool cloudish = p.compare(0, 6, "cloud:") == 0;
    if (m == 1 && !cloudish) return Fail(out, "a cloud path starts with cloud:");
    if (m == 2 && cloudish) return Fail(out, "a network path does not start with cloud:");
    Reset(m, p);
    out = "on";
    return true;
  }

  // Makes the current content a new central file at the path; revision 1, history of one line, no owners, requests or local copies.
  bool SaveAsCentral(const std::string& rawpath, std::string& out) {
    std::string p;
    if (!CleanPath(rawpath, p)) return Fail(out, "path is not valid");
    if (mode_ != 0 && p == path_) return Fail(out, "path is already the central path");
    const int m = mode_ == 0 ? 2 : mode_;
    std::map<int, Elem> keep = elems_;
    std::vector<std::string> ws = worksets_;
    size_t act = active_;
    Reset(m, p);
    if (!ws.empty()) {
      worksets_ = ws;
      active_ = act;
    }
    elems_ = keep;
    for (auto& kv : elems_) {
      kv.second.owner.clear();
      kv.second.rev = 1;
    }
    hist_.push_back({1, "", "saved as central", 0});
    snaps_[1] = Values();
    out = "central";
    return true;
  }

  std::string Central() const { return mode_ == 0 ? "off" : Cat(mode_ == 1 ? "cloud" : "network", "|", path_); }

  bool AddWorkset(const std::string& raw, std::string& out) {
    if (!Need(out)) return false;
    std::string n;
    if (!CleanName(raw, n)) return Fail(out, "workset name is not valid");
    if (FindWorkset(n) >= 0) return Fail(out, Cat("workset '", n, "' exists"));
    worksets_.push_back(n);
    out = n;
    return true;
  }
  bool SetActive(const std::string& raw, std::string& out) {
    if (!Need(out)) return false;
    const int i = FindWorkset(TrimBlanks(raw));
    if (i < 0) return Fail(out, Cat("workset '", raw, "' is unknown"));
    active_ = static_cast<size_t>(i);
    out = worksets_[active_];
    return true;
  }
  std::string Worksets() const { return Join(worksets_, ","); }
  std::string Active() const { return worksets_.empty() ? "" : worksets_[active_]; }

  void SetGray(bool on) { gray_ = on; }
  bool Grayed(int id) const {
    auto it = elems_.find(id);
    return gray_ && it != elems_.end() && it->second.workset != Active();
  }

  bool AddElement(int id, const std::string& ws, std::string& out) {
    if (!Need(out)) return false;
    if (id <= 0) return Fail(out, "element number must be above zero");
    if (elems_.count(id)) return Fail(out, Cat("element ", std::to_string(id), " exists"));
    std::string w = ws == "-" ? Active() : TrimBlanks(ws);
    if (FindWorkset(w) < 0) return Fail(out, Cat("workset '", w, "' is unknown"));
    Elem e;
    e.workset = w;
    e.rev = revision_;
    elems_[id] = e;
    out = w;
    return true;
  }
  bool ElementWorkset(int id, std::string& out) const {
    auto it = elems_.find(id);
    if (it == elems_.end()) return Fail(out, Cat("element ", std::to_string(id), " is unknown"));
    out = it->second.workset;
    return true;
  }

  bool CreateLocal(const std::string& raw, std::string& out) {
    if (!Need(out)) return false;
    std::string u;
    if (!CleanName(raw, u)) return Fail(out, "user name is not valid");
    if (FindLocal(u) >= 0) return Fail(out, Cat("user '", u, "' has a local copy"));
    Local l;
    l.user = u;
    l.base = revision_;
    locals_.push_back(l);
    out = std::to_string(revision_);
    return true;
  }
  std::string Locals() const {
    std::vector<std::string> v;
    for (const Local& l : locals_) v.push_back(l.user);
    return Join(v, ",");
  }
  bool Base(const std::string& u, std::string& out) const {
    const int i = FindLocal(u);
    if (i < 0) return Fail(out, Cat("user '", u, "' has no local copy"));
    out = std::to_string(locals_[i].base);
    return true;
  }

  bool MakeEditable(const std::string& u, int id, std::string& out) {
    if (!Need(out)) return false;
    const int li = FindLocal(u);
    if (li < 0) return Fail(out, Cat("user '", u, "' has no local copy"));
    auto it = elems_.find(id);
    if (it == elems_.end()) return Fail(out, Cat("element ", std::to_string(id), " is unknown"));
    Elem& e = it->second;
    if (!e.owner.empty() && e.owner != u) return Fail(out, Cat("element ", std::to_string(id), " is owned by ", e.owner));
    if (e.rev > locals_[li].base) return Fail(out, Cat("element ", std::to_string(id), " changed in the central model, synchronise first"));
    e.owner = u;
    out = u;
    return true;
  }
  std::string Owner(int id) const {
    auto it = elems_.find(id);
    return it == elems_.end() || it->second.owner.empty() ? "none" : it->second.owner;
  }
  std::string Owned(const std::string& u) const {
    std::vector<std::string> v;
    for (const auto& kv : elems_)
      if (kv.second.owner == u) v.push_back(std::to_string(kv.first));
    return Join(v, ",");
  }

  bool Edit(const std::string& u, int id, int value, std::string& out) {
    if (!Need(out)) return false;
    const int li = FindLocal(u);
    if (li < 0) return Fail(out, Cat("user '", u, "' has no local copy"));
    auto it = elems_.find(id);
    if (it == elems_.end()) return Fail(out, Cat("element ", std::to_string(id), " is unknown"));
    if (it->second.owner != u) return Fail(out, Cat("element ", std::to_string(id), " is not editable by ", u));
    locals_[li].pending[id] = value;
    out = std::to_string(value);
    return true;
  }
  bool LocalValue(const std::string& u, int id, std::string& out) const {
    const int li = FindLocal(u);
    if (li < 0) return Fail(out, Cat("user '", u, "' has no local copy"));
    auto it = elems_.find(id);
    if (it == elems_.end()) return Fail(out, Cat("element ", std::to_string(id), " is unknown"));
    auto p = locals_[li].pending.find(id);
    out = std::to_string(p != locals_[li].pending.end() ? p->second : it->second.value);
    return true;
  }
  bool CentralValue(int id, std::string& out) const {
    auto it = elems_.find(id);
    if (it == elems_.end()) return Fail(out, Cat("element ", std::to_string(id), " is unknown"));
    out = std::to_string(it->second.value);
    return true;
  }

  bool Relinquish(const std::string& u, int id, std::string& out) {
    if (!Need(out)) return false;
    const int li = FindLocal(u);
    if (li < 0) return Fail(out, Cat("user '", u, "' has no local copy"));
    auto it = elems_.find(id);
    if (it == elems_.end()) return Fail(out, Cat("element ", std::to_string(id), " is unknown"));
    if (it->second.owner != u) return Fail(out, Cat("element ", std::to_string(id), " is not owned by ", u));
    if (locals_[li].pending.count(id)) return Fail(out, Cat("element ", std::to_string(id), " has changes to synchronise first"));
    it->second.owner.clear();
    out = "released";
    return true;
  }
  // Releases every owned element of the user that has no unsynchronised change; returns how many.
  bool RelinquishAllMine(const std::string& u, std::string& out) {
    if (!Need(out)) return false;
    const int li = FindLocal(u);
    if (li < 0) return Fail(out, Cat("user '", u, "' has no local copy"));
    int n = 0;
    for (auto& kv : elems_)
      if (kv.second.owner == u && !locals_[li].pending.count(kv.first)) {
        kv.second.owner.clear();
        ++n;
      }
    out = std::to_string(n);
    return true;
  }

  bool PlaceRequest(const std::string& u, int id, std::string& out) {
    if (!Need(out)) return false;
    if (FindLocal(u) < 0) return Fail(out, Cat("user '", u, "' has no local copy"));
    auto it = elems_.find(id);
    if (it == elems_.end()) return Fail(out, Cat("element ", std::to_string(id), " is unknown"));
    if (it->second.owner.empty()) return Fail(out, Cat("element ", std::to_string(id), " is not owned, make it editable instead"));
    if (it->second.owner == u) return Fail(out, Cat("element ", std::to_string(id), " is already yours"));
    for (const Req& r : reqs_)
      if (r.element == id && r.who == u) return Fail(out, "request already placed");
    reqs_.push_back({id, u});
    out = it->second.owner;
    return true;
  }
  std::string Requests(const std::string& owner) const {
    std::vector<std::string> v;
    for (const Req& r : reqs_) {
      auto it = elems_.find(r.element);
      if (it != elems_.end() && it->second.owner == owner) v.push_back(Cat(r.element, ":", r.who));
    }
    return Join(v, ",");
  }
  bool Grant(const std::string& owner, int id, const std::string& who, std::string& out) {
    if (!Need(out)) return false;
    const int ri = FindReq(owner, id, who, out);
    if (ri < 0) return false;
    const int li = FindLocal(owner);
    if (li >= 0 && locals_[li].pending.count(id)) return Fail(out, Cat("element ", std::to_string(id), " has changes to synchronise first"));
    elems_[id].owner = who;
    reqs_.erase(reqs_.begin() + ri);
    out = who;
    return true;
  }
  bool Deny(const std::string& owner, int id, const std::string& who, std::string& out) {
    if (!Need(out)) return false;
    const int ri = FindReq(owner, id, who, out);
    if (ri < 0) return false;
    reqs_.erase(reqs_.begin() + ri);
    out = "denied";
    return true;
  }

  // Synchronise: the user's changes go to the central model as one revision; with relinquish the user lets go of all owned elements.
  bool SyncWith(const std::string& u, const std::string& comment, bool relinquish, std::string& out) {
    if (!Sync(u, comment, relinquish, out)) return false;
    sync_comment_ = comment;
    sync_relinquish_ = relinquish;
    return true;
  }
  bool SyncNow(const std::string& u, std::string& out) { return Sync(u, sync_comment_, sync_relinquish_, out); }
  bool SetSyncSettings(const std::string& comment, bool relinquish, std::string& out) {
    if (!Need(out)) return false;
    if (!CleanComment(comment)) return Fail(out, "comment is not valid");
    sync_comment_ = comment;
    sync_relinquish_ = relinquish;
    out = "set";
    return true;
  }
  int Revision() const { return revision_; }
  std::string History() const {
    std::vector<std::string> v;
    for (const Hist& h : hist_) v.push_back(Cat(h.rev, ":", h.user, ":", h.changes, ":", h.comment));
    return Join(v, ";");
  }
  bool RestoreBackup(int rev, std::string& out) {
    if (!Need(out)) return false;
    auto it = snaps_.find(rev);
    if (rev >= revision_ || it == snaps_.end()) return Fail(out, Cat("backup ", std::to_string(rev), " is not available"));
    for (auto& kv : elems_) {
      auto s = it->second.find(kv.first);
      kv.second.value = s == it->second.end() ? 0 : s->second;
      kv.second.rev = revision_ + 1;
    }
    ++revision_;
    hist_.push_back({revision_, "", Cat("restored ", rev), 0});
    snaps_[revision_] = Values();
    out = std::to_string(revision_);
    return true;
  }

  // Detach: a stand-alone copy; with preserve the worksets stay, otherwise all elements move to one workset.
  bool Detach(const std::string& u, const std::string& how, Worksharing& result, std::string& out) const {
    if (!Need(out)) return false;
    if (FindLocal(u) < 0) return Fail(out, Cat("user '", u, "' has no local copy"));
    if (how != "preserve" && how != "discard") return Fail(out, "detach option must be preserve or discard");
    Worksharing w;
    w.mode_ = 0;
    w.revision_ = 1;
    w.worksets_ = how == "preserve" ? worksets_ : std::vector<std::string>{"Workset1"};
    w.active_ = how == "preserve" ? active_ : 0;
    for (const auto& kv : elems_) {
      Elem e = kv.second;
      e.owner.clear();
      e.rev = 1;
      const auto p = locals_[FindLocal(u)].pending.find(kv.first);
      if (p != locals_[FindLocal(u)].pending.end()) e.value = p->second;
      if (how == "discard") e.workset = "Workset1";
      w.elems_[kv.first] = e;
    }
    result = w;
    out = "detached";
    return true;
  }
  // The detached model is stand-alone: not on, but it keeps its worksets and elements.
  std::string Describe() const {
    std::vector<std::string> v;
    for (const auto& kv : elems_) v.push_back(Cat(kv.first, "=", kv.second.workset, "/", kv.second.value));
    return Cat(Worksets(), "|", Join(v, ","));
  }

  // Opening: option specify (with names), last, editable, closed or newlocal (with a user name).
  bool Open(const std::string& option, const std::string& arg, std::string& out) {
    if (!Need(out)) return false;
    std::set<std::string> next;
    if (option == "specify") {
      std::string cur;
      for (size_t i = 0; i <= arg.size(); ++i) {
        if (i == arg.size() || arg[i] == ',') {
          const std::string n = TrimBlanks(cur);
          if (FindWorkset(n) < 0) return Fail(out, Cat("workset '", n, "' is unknown"));
          next.insert(n);
          cur.clear();
        } else {
          cur += arg[i];
        }
      }
    } else if (option == "last") {
      if (!has_last_) return Fail(out, "no previous session");
      next = last_;
    } else if (option == "editable") {
      next.insert(worksets_.begin(), worksets_.end());
    } else if (option == "closed") {
    } else if (option == "newlocal") {
      std::string r;
      if (!CreateLocal(arg, r)) return Fail(out, r);
      next.insert(worksets_.begin(), worksets_.end());
    } else {
      return Fail(out, Cat("open option '", option, "' is unknown"));
    }
    open_ = next;
    out = OpenList();
    return true;
  }
  std::string OpenList() const {
    std::vector<std::string> v;
    for (const std::string& w : worksets_)
      if (open_.count(w)) v.push_back(w);
    return Join(v, ",");
  }
  void CloseFile() {
    last_ = open_;
    has_last_ = true;
    open_.clear();
  }

  // Reminders, in minutes; zero is off.
  bool SetSaveReminder(int minutes, std::string& out) {
    static const int ok[] = {0, 15, 30, 60, 120};
    for (int m : ok)
      if (m == minutes) {
        save_min_ = minutes;
        out = std::to_string(minutes);
        return true;
      }
    return Fail(out, "save reminder must be 0, 15, 30, 60 or 120 minutes");
  }
  bool SetSyncReminder(int minutes, std::string& out) {
    static const int ok[] = {0, 30, 60, 120, 240};
    for (int m : ok)
      if (m == minutes) {
        sync_min_ = minutes;
        out = std::to_string(minutes);
        return true;
      }
    return Fail(out, "synchronise reminder must be 0, 30, 60, 120 or 240 minutes");
  }
  bool SaveDue(int elapsed) const { return save_min_ > 0 && elapsed >= save_min_; }
  bool SyncDue(int elapsed) const { return sync_min_ > 0 && elapsed >= sync_min_; }

  // Display of ownership: mode off, owners, checkout or worksets; checkout colours are settings.
  bool SetDisplay(const std::string& mode, std::string& out) {
    if (mode != "off" && mode != "owners" && mode != "checkout" && mode != "worksets") return Fail(out, "display mode must be off, owners, checkout or worksets");
    display_ = mode;
    out = mode;
    return true;
  }
  bool SetColour(const std::string& slot, const std::string& hex, std::string& out) {
    if (slot != "free" && slot != "mine" && slot != "others") return Fail(out, "colour slot must be free, mine or others");
    std::string c;
    if (!ValidHex(hex, c)) return Fail(out, "colour must be # and six hex digits");
    colours_[slot] = c;
    out = c;
    return true;
  }
  bool ElementColour(int id, const std::string& viewer, std::string& out) const {
    auto it = elems_.find(id);
    if (it == elems_.end()) return Fail(out, Cat("element ", std::to_string(id), " is unknown"));
    static const char* pal[] = {"#2a6f97", "#c8553d", "#5a9a3c", "#8e5ea2", "#d4a017", "#3aa6a0"};
    const Elem& e = it->second;
    if (display_ == "off") {
      out = "none";
    } else if (display_ == "owners") {
      const int li = FindLocal(e.owner);
      out = e.owner.empty() || li < 0 ? colours_.at("free") : pal[li % 6];
    } else if (display_ == "checkout") {
      if (FindLocal(viewer) < 0) return Fail(out, Cat("user '", viewer, "' has no local copy"));
      out = e.owner.empty() ? colours_.at("free") : (e.owner == viewer ? colours_.at("mine") : colours_.at("others"));
    } else {
      out = pal[FindWorkset(e.workset) % 6];
    }
    return true;
  }

 private:
  static bool Fail(std::string& out, const std::string& m) {
    out = m;
    return false;
  }
  bool Need(std::string& out) const {
    if (mode_ == 0) return Fail(out, "collaboration is off");
    return true;
  }
  static bool CleanComment(const std::string& c) {
    if (c.size() > 200) return false;
    for (char ch : c) {
      const unsigned char u = static_cast<unsigned char>(ch);
      if (u < 0x20 || u == 0x7f || ch == '|' || ch == ';' || ch == ':') return false;
    }
    return true;
  }
  void Reset(int m, const std::string& p) {
    mode_ = m;
    path_ = p;
    revision_ = 1;
    worksets_ = {"Workset1"};
    active_ = 0;
    elems_.clear();
    reqs_.clear();
    hist_.clear();
    snaps_.clear();
    snaps_[1] = {};
    locals_.clear();
    open_.clear();
    last_.clear();
    has_last_ = false;
  }
  std::map<int, int> Values() const {
    std::map<int, int> v;
    for (const auto& kv : elems_) v[kv.first] = kv.second.value;
    return v;
  }
  int FindWorkset(const std::string& n) const {
    for (size_t i = 0; i < worksets_.size(); ++i)
      if (Lower(worksets_[i]) == Lower(n)) return static_cast<int>(i);
    return -1;
  }
  int FindLocal(const std::string& u) const {
    for (size_t i = 0; i < locals_.size(); ++i)
      if (locals_[i].user == u) return static_cast<int>(i);
    return -1;
  }
  int FindReq(const std::string& owner, int id, const std::string& who, std::string& out) const {
    auto it = elems_.find(id);
    if (it == elems_.end()) {
      Fail(out, Cat("element ", std::to_string(id), " is unknown"));
      return -1;
    }
    if (it->second.owner != owner) {
      Fail(out, Cat("element ", std::to_string(id), " is not owned by ", owner));
      return -1;
    }
    for (size_t i = 0; i < reqs_.size(); ++i)
      if (reqs_[i].element == id && reqs_[i].who == who) return static_cast<int>(i);
    Fail(out, "no such request");
    return -1;
  }
  bool Sync(const std::string& u, const std::string& comment, bool relinquish, std::string& out) {
    if (!Need(out)) return false;
    const int li = FindLocal(u);
    if (li < 0) return Fail(out, Cat("user '", u, "' has no local copy"));
    if (!CleanComment(comment)) return Fail(out, "comment is not valid");
    Local& l = locals_[li];
    const int changes = static_cast<int>(l.pending.size());
    if (changes > 0) {
      ++revision_;
      for (const auto& kv : l.pending) {
        elems_[kv.first].value = kv.second;
        elems_[kv.first].rev = revision_;
      }
      hist_.push_back({revision_, u, comment, changes});
      snaps_[revision_] = Values();
      l.pending.clear();
    }
    if (relinquish)
      for (auto& kv : elems_)
        if (kv.second.owner == u) kv.second.owner.clear();
    l.base = revision_;
    out = Cat(revision_, "/", changes);
    return true;
  }

  int mode_ = 0;
  std::string path_;
  int revision_ = 1;
  std::vector<std::string> worksets_;
  size_t active_ = 0;
  bool gray_ = false;
  std::map<int, Elem> elems_;
  std::vector<Req> reqs_;
  std::vector<Hist> hist_;
  std::map<int, std::map<int, int>> snaps_;
  std::vector<Local> locals_;
  std::set<std::string> open_, last_;
  bool has_last_ = false;
  std::string sync_comment_;
  bool sync_relinquish_ = false;
  int save_min_ = 30, sync_min_ = 60;
  std::string display_ = "off";
  std::map<std::string, std::string> colours_ = {{"free", "#bdbdbd"}, {"mine", "#2e9d4f"}, {"others", "#d1453b"}};
};

// ---- EditSession ----

class EditSession {
 public:
  struct Pt {
    double x, y;
  };
  struct Elem {
    int id = 0;
    std::string name, func = "housing";
    int floors = 1;
    std::vector<Pt> poly;
  };
  struct Prop {
    std::string name;
    std::vector<Elem> elems;
    std::vector<int> demolished;
  };
  struct State {
    std::vector<Prop> props;
    std::vector<Elem> base;
    int next_id = 1;
  };

  EditSession() { st_.props.push_back({"Proposal 1", {}, {}}); }

  bool AddBox(const std::string& rawname, const std::string& sx, const std::string& sy, const std::string& sw, const std::string& sd, const std::string& sf, std::string& out) {
    Elem e;
    if (!MakeBox(rawname, sx, sy, sw, sd, sf, e, out)) return false;
    Push();
    e.id = st_.next_id++;
    Cur().elems.push_back(e);
    out = std::to_string(e.id);
    return true;
  }
  bool AddBase(const std::string& rawname, const std::string& sx, const std::string& sy, const std::string& sw, const std::string& sd, const std::string& sf, std::string& out) {
    Elem e;
    if (!MakeBox(rawname, sx, sy, sw, sd, sf, e, out)) return false;
    Push();
    e.id = st_.next_id++;
    st_.base.push_back(e);
    out = std::to_string(e.id);
    return true;
  }

  bool AddProposal(const std::string& raw, std::string& out) {
    std::string n;
    if (!CleanName(raw, n)) return Fail(out, "proposal name is not valid");
    for (const Prop& p : st_.props)
      if (Lower(p.name) == Lower(n)) return Fail(out, Cat("proposal '", n, "' exists"));
    Push();
    st_.props.push_back({n, {}, {}});
    out = std::to_string(st_.props.size());
    return true;
  }
  bool Use(int n, std::string& out) {
    if (n < 1 || n > static_cast<int>(st_.props.size())) return Fail(out, Cat("proposal ", std::to_string(n), " does not exist"));
    cur_ = static_cast<size_t>(n - 1);
    sel_.clear();
    out = st_.props[cur_].name;
    return true;
  }

  bool Select(int id, std::string& out) {
    if (!Find(id)) return Fail(out, Cat("element ", std::to_string(id), " is not in the proposal"));
    sel_ = {id};
    out = Selected();
    return true;
  }
  bool Toggle(int id, std::string& out) {
    if (!Find(id)) return Fail(out, Cat("element ", std::to_string(id), " is not in the proposal"));
    auto it = std::find(sel_.begin(), sel_.end(), id);
    if (it == sel_.end()) sel_.push_back(id);
    else sel_.erase(it);
    out = Selected();
    return true;
  }
  void ClearSelection() { sel_.clear(); }
  std::string Selected() const {
    std::vector<std::string> v;
    for (int id : sel_) v.push_back(std::to_string(id));
    return Join(v, ",");
  }

  bool SetAttr(const std::string& attr, const std::string& value, std::string& out) {
    if (sel_.empty()) return Fail(out, "nothing is selected");
    std::string name;
    int floors = 0;
    static const char* funcs[] = {"housing", "office", "retail", "civic", "industry"};
    bool known = false;
    if (attr == "name") {
      if (!CleanName(value, name)) return Fail(out, "name is not valid");
    } else if (attr == "function") {
      for (const char* f : funcs) known = known || value == f;
      if (!known) return Fail(out, "function must be housing, office, retail, civic or industry");
    } else if (attr == "floors") {
      if (!ParseWhole(value, floors) || floors < 1 || floors > 200) return Fail(out, "floors must be a whole number from 1 to 200");
    } else {
      return Fail(out, Cat("attribute '", attr, "' is unknown"));
    }
    Push();
    for (int id : sel_) {
      Elem* e = FindMut(id);
      if (attr == "name") e->name = name;
      else if (attr == "function") e->func = value;
      else e->floors = floors;
    }
    out = std::to_string(sel_.size());
    return true;
  }

  bool Move(const std::string& sdx, const std::string& sdy, std::string& out) {
    double dx, dy;
    if (sel_.empty()) return Fail(out, "nothing is selected");
    if (!ParseReal(sdx, dx) || !ParseReal(sdy, dy)) return Fail(out, "distances must be decimal numbers");
    return Translate(dx, dy, out);
  }
  bool MoveSnap(const std::string& sdx, const std::string& sdy, const std::string& sg, std::string& out) {
    double dx, dy, g;
    if (sel_.empty()) return Fail(out, "nothing is selected");
    if (!ParseReal(sdx, dx) || !ParseReal(sdy, dy) || !ParseReal(sg, g)) return Fail(out, "distances and grid must be decimal numbers");
    if (g <= 0) return Fail(out, "grid must be above zero");
    return Translate(std::floor(dx / g + 0.5) * g, std::floor(dy / g + 0.5) * g, out);
  }
  bool Rotate(const std::string& sa, std::string& out) {
    double a;
    if (sel_.empty()) return Fail(out, "nothing is selected");
    if (!ParseReal(sa, a)) return Fail(out, "angle must be a decimal number");
    double px = 0, py = 0;
    size_t n = 0;
    for (int id : sel_)
      for (const Pt& p : FindMut(id)->poly) px += p.x, py += p.y, ++n;
    px /= static_cast<double>(n);
    py /= static_cast<double>(n);
    const double r = a * 3.14159265358979323846 / 180.0, c = std::cos(r), s = std::sin(r);
    Push();
    for (int id : sel_)
      for (Pt& p : FindMut(id)->poly) {
        const double x = p.x - px, y = p.y - py;
        p.x = px + x * c - y * s;
        p.y = py + x * s + y * c;
      }
    out = std::to_string(sel_.size());
    return true;
  }
  bool MoveVertex(int id, int idx, const std::string& sx, const std::string& sy, std::string& out) {
    Elem* e = FindMut(id);
    double x, y;
    if (!e) return Fail(out, Cat("element ", std::to_string(id), " is not in the proposal"));
    if (idx < 0 || idx >= static_cast<int>(e->poly.size())) return Fail(out, Cat("vertex ", std::to_string(idx), " does not exist"));
    if (!ParseReal(sx, x) || !ParseReal(sy, y)) return Fail(out, "coordinates must be decimal numbers");
    Push();
    e->poly[idx] = {x, y};
    out = Cat(Num(x), " ", Num(y));
    return true;
  }

  bool Copy(std::string& out) {
    if (sel_.empty()) return Fail(out, "nothing is selected");
    clip_.clear();
    for (const Elem& e : Cur().elems)
      if (std::find(sel_.begin(), sel_.end(), e.id) != sel_.end()) clip_.push_back(e);
    out = std::to_string(clip_.size());
    return true;
  }
  bool Paste(int n, std::string& out) {
    if (clip_.empty()) return Fail(out, "nothing was copied");
    if (n < 1 || n > static_cast<int>(st_.props.size())) return Fail(out, Cat("proposal ", std::to_string(n), " does not exist"));
    Push();
    std::vector<int> ids;
    for (Elem e : clip_) {
      e.id = st_.next_id++;
      ids.push_back(e.id);
      st_.props[n - 1].elems.push_back(e);
    }
    if (static_cast<size_t>(n - 1) == cur_) sel_ = ids;
    std::vector<std::string> v;
    for (int id : ids) v.push_back(std::to_string(id));
    out = Join(v, ",");
    return true;
  }
  bool Delete(std::string& out) {
    if (sel_.empty()) return Fail(out, "nothing is selected");
    Push();
    auto& el = Cur().elems;
    for (int id : sel_)
      for (size_t i = 0; i < el.size(); ++i)
        if (el[i].id == id) {
          el.erase(el.begin() + i);
          break;
        }
    out = std::to_string(sel_.size());
    sel_.clear();
    return true;
  }
  bool Demolish(int id, std::string& out) {
    bool isbase = false;
    for (const Elem& e : st_.base) isbase = isbase || e.id == id;
    if (!isbase) return Fail(out, Cat("item ", std::to_string(id), " is not in the base scene"));
    auto& d = Cur().demolished;
    if (std::find(d.begin(), d.end(), id) != d.end()) return Fail(out, Cat("item ", std::to_string(id), " is already removed here"));
    Push();
    Cur().demolished.push_back(id);
    out = "removed";
    return true;
  }
  std::string Visible() const {
    std::vector<std::string> v;
    for (const Elem& e : st_.base)
      if (std::find(Cur().demolished.begin(), Cur().demolished.end(), e.id) == Cur().demolished.end()) v.push_back(std::to_string(e.id));
    for (const Elem& e : Cur().elems) v.push_back(std::to_string(e.id));
    return Join(v, ",");
  }
  // count|gross floor area over the base items still present and the proposal's own elements
  std::string Total() const {
    int n = 0;
    double gross = 0;
    for (const Elem& e : st_.base)
      if (std::find(Cur().demolished.begin(), Cur().demolished.end(), e.id) == Cur().demolished.end()) ++n, gross += Area(e) * e.floors;
    for (const Elem& e : Cur().elems) ++n, gross += Area(e) * e.floors;
    return Cat(n, "|", Num(gross));
  }
  bool Get(int id, const std::string& attr, std::string& out) const {
    const Elem* e = nullptr;
    for (const Elem& b : st_.base)
      if (b.id == id) e = &b;
    for (const Elem& b : Cur().elems)
      if (b.id == id) e = &b;
    if (!e) return Fail(out, Cat("element ", std::to_string(id), " is not in the scene"));
    if (attr == "name") out = e->name;
    else if (attr == "function") out = e->func;
    else if (attr == "floors") out = std::to_string(e->floors);
    else if (attr == "area") out = Num(Area(*e));
    else if (attr == "gross") out = Num(Area(*e) * e->floors);
    else if (attr == "poly") {
      std::vector<std::string> v;
      for (const Pt& p : e->poly) v.push_back(Cat(Num(p.x), " ", Num(p.y)));
      out = Join(v, ";");
    } else {
      return Fail(out, Cat("attribute '", attr, "' is unknown"));
    }
    return true;
  }

  bool Undo(std::string& out) {
    if (undo_.empty()) return Fail(out, "nothing to undo");
    redo_.push_back(st_);
    st_ = undo_.back();
    undo_.pop_back();
    Settle();
    out = "ok";
    return true;
  }
  bool Redo(std::string& out) {
    if (redo_.empty()) return Fail(out, "nothing to redo");
    undo_.push_back(st_);
    st_ = redo_.back();
    redo_.pop_back();
    Settle();
    out = "ok";
    return true;
  }
  std::string Depth() const { return Cat(undo_.size(), "|", redo_.size()); }

  // Typed dimension: a decimal number with the unit m, cm or mm (metres when no unit); above zero; result in metres.
  static bool Dimension(const std::string& text, std::string& out) {
    std::string t = text;
    double scale = 1;
    auto ends = [&](const char* u) { const std::string s = u; return t.size() > s.size() && t.compare(t.size() - s.size(), s.size(), s) == 0; };
    if (ends("cm")) t.resize(t.size() - 2), scale = 0.01;
    else if (ends("mm")) t.resize(t.size() - 2), scale = 0.001;
    else if (ends("m")) t.resize(t.size() - 1);
    double v;
    if (!ParseReal(t, v)) return Fail(out, Cat("'", text, "' is not a length"));
    if (!(v > 0)) return Fail(out, "a length must be above zero");
    out = Num(v * scale);
    return true;
  }
  static bool Polar(const std::string& sx, const std::string& sy, const std::string& sl, const std::string& sa, std::string& out) {
    double x, y, l, a;
    if (!ParseReal(sx, x) || !ParseReal(sy, y) || !ParseReal(sl, l) || !ParseReal(sa, a)) return Fail(out, "values must be decimal numbers");
    if (l < 0) return Fail(out, "length must not be negative");
    const double r = a * 3.14159265358979323846 / 180.0;
    out = Cat(Num(x + l * std::cos(r)), " ", Num(y + l * std::sin(r)));
    return true;
  }

  // Measure tool.
  bool Calibrate(const std::string& sk, const std::string& sp, std::string& out) {
    double k, p;
    if (!ParseReal(sk, k) || !ParseReal(sp, p)) return Fail(out, "values must be decimal numbers");
    if (!(k > 0) || !(p > 0)) return Fail(out, "both lengths must be above zero");
    scale_ = k / p;
    out = Num(scale_);
    return true;
  }
  std::string Scale() const { return Num(scale_); }
  bool Dist(const std::string& a, const std::string& b, const std::string& c, const std::string& d, std::string& out) const {
    double x1, y1, x2, y2;
    if (!ParseReal(a, x1) || !ParseReal(b, y1) || !ParseReal(c, x2) || !ParseReal(d, y2)) return Fail(out, "values must be decimal numbers");
    out = Num(std::sqrt((x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1)) * scale_);
    return true;
  }
  // points "x y;x y;x y"
  bool PolyArea(const std::string& text, std::string& out) const {
    std::vector<Pt> pts;
    if (!ParsePoints(text, pts) || pts.size() < 3) return Fail(out, "an area needs at least three points as 'x y;x y;x y'");
    Elem e;
    e.poly = pts;
    out = Num(Area(e) * scale_ * scale_);
    return true;
  }
  bool Angle(const std::string& text, std::string& out) const {
    std::vector<Pt> pts;
    if (!ParsePoints(text, pts) || pts.size() != 3) return Fail(out, "an angle needs three points as 'x y;x y;x y'");
    const double ax = pts[0].x - pts[1].x, ay = pts[0].y - pts[1].y, cx = pts[2].x - pts[1].x, cy = pts[2].y - pts[1].y;
    if ((ax == 0 && ay == 0) || (cx == 0 && cy == 0)) return Fail(out, "an arm of the angle has no length");
    const double cross = ax * cy - ay * cx, dot = ax * cx + ay * cy;
    out = Num(std::fabs(std::atan2(cross, dot)) * 180.0 / 3.14159265358979323846);
    return true;
  }

 private:
  static bool Fail(std::string& out, const std::string& m) {
    out = m;
    return false;
  }
  static double Area(const Elem& e) {
    double s = 0;
    for (size_t i = 0; i < e.poly.size(); ++i) {
      const Pt& a = e.poly[i];
      const Pt& b = e.poly[(i + 1) % e.poly.size()];
      s += a.x * b.y - b.x * a.y;
    }
    return std::fabs(s) / 2;
  }
  static bool ParsePoints(const std::string& text, std::vector<Pt>& pts) {
    std::string cur;
    for (size_t i = 0; i <= text.size(); ++i) {
      if (i == text.size() || text[i] == ';') {
        const size_t sp = cur.find(' ');
        double x, y;
        if (sp == std::string::npos || !ParseReal(cur.substr(0, sp), x) || !ParseReal(cur.substr(sp + 1), y)) return false;
        pts.push_back({x, y});
        cur.clear();
      } else {
        cur += text[i];
      }
    }
    return true;
  }
  bool MakeBox(const std::string& rawname, const std::string& sx, const std::string& sy, const std::string& sw, const std::string& sd, const std::string& sf, Elem& e, std::string& out) const {
    double x, y, w, d;
    int f;
    if (!CleanName(rawname, e.name)) return Fail(out, "name is not valid");
    if (!ParseReal(sx, x) || !ParseReal(sy, y) || !ParseReal(sw, w) || !ParseReal(sd, d)) return Fail(out, "position and size must be decimal numbers");
    if (!(w > 0) || !(d > 0)) return Fail(out, "width and depth must be above zero");
    if (!ParseWhole(sf, f) || f < 1 || f > 200) return Fail(out, "floors must be a whole number from 1 to 200");
    e.floors = f;
    e.poly = {{x, y}, {x + w, y}, {x + w, y + d}, {x, y + d}};
    return true;
  }
  Prop& Cur() { return st_.props[cur_]; }
  const Prop& Cur() const { return st_.props[cur_]; }
  const Elem* Find(int id) const {
    for (const Elem& e : Cur().elems)
      if (e.id == id) return &e;
    return nullptr;
  }
  Elem* FindMut(int id) {
    for (Elem& e : Cur().elems)
      if (e.id == id) return &e;
    return nullptr;
  }
  void Push() {
    undo_.push_back(st_);
    redo_.clear();
  }
  bool Translate(double dx, double dy, std::string& out) {
    Push();
    for (int id : sel_)
      for (Pt& p : FindMut(id)->poly) p.x += dx, p.y += dy;
    out = std::to_string(sel_.size());
    return true;
  }
  void Settle() {
    if (cur_ >= st_.props.size()) cur_ = st_.props.size() - 1;
    std::vector<int> keep;
    for (int id : sel_)
      if (Find(id)) keep.push_back(id);
    sel_ = keep;
  }

  State st_;
  size_t cur_ = 0;
  std::vector<int> sel_;
  std::vector<Elem> clip_;
  std::vector<State> undo_, redo_;
  double scale_ = 1;
};

// ---- ProjectStore ----

class ProjectStore {
 public:
  static constexpr long long kRecoverySeconds = 2592000;  // 30 days
  static constexpr size_t kRecentMax = 5;

  bool AddHub(const std::string& raw, std::string& out) {
    std::string n;
    if (!CleanName(raw, n)) return Fail(out, "hub name is not valid");
    for (const std::string& h : hubs_)
      if (Lower(h) == Lower(n)) return Fail(out, Cat("hub '", n, "' exists"));
    hubs_.push_back(n);
    out = n;
    return true;
  }
  // template "-" for none; else one of blank, residential, mixed_use, campus
  bool CreateProject(const std::string& hub, const std::string& rawname, const std::string& tmpl, std::string& out) {
    int hi = -1;
    for (size_t i = 0; i < hubs_.size(); ++i)
      if (hubs_[i] == hub) hi = static_cast<int>(i);
    if (hi < 0) return Fail(out, Cat("hub '", hub, "' is unknown"));
    std::string n;
    if (!CleanName(rawname, n)) return Fail(out, "project name is not valid");
    if (tmpl != "-" && tmpl != "blank" && tmpl != "residential" && tmpl != "mixed_use" && tmpl != "campus") return Fail(out, Cat("template '", tmpl, "' is unknown"));
    for (const Project& p : projects_)
      if (p.hub == hub && Lower(p.name) == Lower(n)) return Fail(out, Cat("project '", n, "' exists in the hub"));
    Project p;
    p.id = ++next_project_;
    p.hub = hub;
    p.name = n;
    p.tmpl = tmpl == "-" ? "" : tmpl;
    projects_.push_back(p);
    Touch(p.id);
    out = Cat("p", p.id);
    return true;
  }
  bool OpenProject(const std::string& ref, std::string& out) {
    int id;
    if (!ParseRef(ref, 'p', id) || !HasProject(id)) return Fail(out, Cat("project '", ref, "' is unknown"));
    Touch(id);
    out = ref;
    return true;
  }
  std::string Recent() const {
    std::vector<std::string> v;
    for (int id : recent_) v.push_back(Cat("p", id));
    return Join(v, ",");
  }
  std::string Current() const {
    int n = 0;
    if (!recent_.empty())
      for (const Site& s : sites_)
        if (s.project == recent_[0] && !s.deleted) ++n;
    return Cat(recent_.empty() ? std::string("none") : Cat("p", recent_[0]), "|", cur_site_ ? Cat("s", cur_site_) : std::string("none"), "|", n);
  }
  std::string ProjectInfo(const std::string& ref) const {
    int id = 0;
    if (!ParseRef(ref, 'p', id) || !HasProject(id)) return "unknown";
    for (const Project& p : projects_)
      if (p.id == id) return Cat(p.hub, "/", p.name, "/", p.tmpl.empty() ? "none" : p.tmpl);
    return "unknown";
  }

  bool AddSite(const std::string& pref, const std::string& rawname, const std::string& rawloc, const std::string& st, std::string& out) {
    int pid;
    if (!ParseRef(pref, 'p', pid) || !HasProject(pid)) return Fail(out, Cat("project '", pref, "' is unknown"));
    return NewSite(pid, rawname, rawloc, st, out);
  }
  bool QuickSite(const std::string& rawname, const std::string& rawloc, const std::string& st, std::string& out) {
    if (recent_.empty()) return Fail(out, "no project has been opened");
    return NewSite(recent_[0], rawname, rawloc, st, out);
  }
  // newest edit first, then name
  std::string ListSites(const std::string& pref) const {
    int pid;
    if (!ParseRef(pref, 'p', pid)) return "";
    std::vector<const Site*> v;
    for (const Site& s : sites_)
      if (s.project == pid && !s.deleted) v.push_back(&s);
    std::sort(v.begin(), v.end(), [](const Site* a, const Site* b) { return a->edit != b->edit ? a->edit > b->edit : a->name < b->name; });
    std::vector<std::string> o;
    for (const Site* s : v) o.push_back(Cat("s", s->id, ":", s->name, ":", s->loc, ":", s->edit));
    return Join(o, ";");
  }
  bool OpenSite(const std::string& ref, std::string& out) {
    Site* s = LiveSite(ref);
    if (!s) return Fail(out, Cat("site '", ref, "' is unknown"));
    cur_site_ = s->id;
    Touch(s->project);
    out = ref;
    return true;
  }
  bool EditSite(const std::string& ref, const std::string& st, std::string& out) {
    Site* s = LiveSite(ref);
    long long t;
    if (!s) return Fail(out, Cat("site '", ref, "' is unknown"));
    if (!ParseTime(st, t)) return Fail(out, "time must be a whole number of seconds");
    if (t < s->edit) return Fail(out, "time is before the last edit");
    s->edit = t;
    out = std::to_string(t);
    return true;
  }
  bool AddSiteProposal(const std::string& ref, const std::string& raw, std::string& out) {
    Site* s = LiveSite(ref);
    std::string n;
    if (!s) return Fail(out, Cat("site '", ref, "' is unknown"));
    if (!CleanName(raw, n)) return Fail(out, "proposal name is not valid");
    for (const std::string& p : s->proposals)
      if (Lower(p) == Lower(n)) return Fail(out, Cat("proposal '", n, "' exists"));
    s->proposals.push_back(n);
    out = std::to_string(s->proposals.size());
    return true;
  }
  bool Proposals(const std::string& ref, std::string& out) const {
    int id;
    if (ParseRef(ref, 's', id))
      for (const Site& s : sites_)
        if (s.id == id && !s.deleted) {
          out = Join(s.proposals, ",");
          return true;
        }
    return Fail(out, Cat("site '", ref, "' is unknown"));
  }
  bool DeleteSite(const std::string& ref, const std::string& confirm, const std::string& st, std::string& out) {
    Site* s = LiveSite(ref);
    long long t;
    if (!s) return Fail(out, Cat("site '", ref, "' is unknown"));
    if (confirm != "yes") return Fail(out, "deleting a site needs confirmation");
    if (!ParseTime(st, t)) return Fail(out, "time must be a whole number of seconds");
    if (t < s->edit) return Fail(out, "time is before the last edit");
    s->deleted = true;
    s->deleted_at = t;
    if (cur_site_ == s->id) cur_site_ = 0;
    out = "deleted";
    return true;
  }
  std::string Bin(const std::string& st) const {
    long long t;
    if (!ParseTime(st, t)) return "";
    std::vector<const Site*> v;
    for (const Site& s : sites_)
      if (s.deleted && t - s.deleted_at <= kRecoverySeconds) v.push_back(&s);
    std::sort(v.begin(), v.end(), [](const Site* a, const Site* b) { return a->deleted_at != b->deleted_at ? a->deleted_at < b->deleted_at : a->id < b->id; });
    std::vector<std::string> o;
    for (const Site* s : v) o.push_back(Cat("s", s->id));
    return Join(o, ",");
  }
  bool Recover(const std::string& ref, const std::string& st, std::string& out) {
    int id;
    long long t;
    if (!ParseRef(ref, 's', id)) return Fail(out, Cat("site '", ref, "' is not in the bin"));
    for (Site& s : sites_) {
      if (s.id != id || !s.deleted) continue;
      if (!ParseTime(st, t)) return Fail(out, "time must be a whole number of seconds");
      if (t < s.deleted_at) return Fail(out, "time is before the deletion");
      if (t - s.deleted_at > kRecoverySeconds) return Fail(out, "the recovery period has passed");
      for (const Site& o : sites_)
        if (!o.deleted && o.project == s.project && Lower(o.name) == Lower(s.name)) return Fail(out, Cat("a site named '", s.name, "' exists"));
      s.deleted = false;
      out = ref;
      return true;
    }
    return Fail(out, Cat("site '", ref, "' is not in the bin"));
  }

  // sheets
  bool Publish(const std::string& rawnum, const std::string& rawtitle, std::string& out) {
    std::string num, title;
    if (!CleanName(rawnum, num) || !CleanName(rawtitle, title)) return Fail(out, "sheet number and title must be valid names");
    Sheet& s = sheets_[num];
    s.titles.push_back(title);
    out = std::to_string(s.titles.size());
    return true;
  }
  std::string Sheets() const {
    std::vector<std::string> v;
    for (const auto& kv : sheets_) v.push_back(Cat(kv.first, ":", kv.second.titles.back(), ":v", kv.second.titles.size()));
    return Join(v, ";");
  }
  bool SheetVersion(const std::string& num, const std::string& sn, std::string& out) const {
    int n;
    auto it = sheets_.find(num);
    if (it == sheets_.end()) return Fail(out, Cat("sheet '", num, "' is unknown"));
    if (!ParseWhole(sn, n) || n < 1 || n > static_cast<int>(it->second.titles.size())) return Fail(out, Cat("version ", sn, " does not exist"));
    out = it->second.titles[n - 1];
    return true;
  }
  bool IssueSet(const std::string& raw, std::string& out) {
    std::string n;
    if (!CleanName(raw, n)) return Fail(out, "set name is not valid");
    if (sets_.count(n)) return Fail(out, Cat("set '", n, "' exists"));
    if (sheets_.empty()) return Fail(out, "there are no sheets to issue");
    std::vector<std::string> v;
    for (const auto& kv : sheets_) v.push_back(Cat(kv.first, ":v", kv.second.titles.size()));
    sets_[n] = Join(v, ",");
    out = sets_[n];
    return true;
  }
  bool SetContents(const std::string& n, std::string& out) const {
    auto it = sets_.find(n);
    if (it == sets_.end()) return Fail(out, Cat("set '", n, "' is unknown"));
    out = it->second;
    return true;
  }

  // issues: kind element (a = element number), view (a = view name), pinsheet (a = sheet number, b, c = x, y), pinmodel (a, b, c = x, y, z)
  bool CreateIssue(const std::string& rawtitle, const std::string& kind, const std::string& a, const std::string& b, const std::string& c, std::string& out) {
    std::string title, where;
    if (!CleanName(rawtitle, title)) return Fail(out, "issue title is not valid");
    double x, y, z;
    int n;
    if (kind == "element") {
      if (!ParseWhole(a, n) || n < 1) return Fail(out, "element number must be above zero");
      where = Cat("element:", n);
    } else if (kind == "view") {
      std::string vn;
      if (!CleanName(a, vn)) return Fail(out, "view name is not valid");
      where = Cat("view:", vn);
    } else if (kind == "pinsheet") {
      if (!sheets_.count(a)) return Fail(out, Cat("sheet '", a, "' is unknown"));
      if (!ParseReal(b, x) || !ParseReal(c, y)) return Fail(out, "position must be decimal numbers");
      where = Cat("sheet:", a, ":", Num(x), ":", Num(y));
    } else if (kind == "pinmodel") {
      if (!ParseReal(a, x) || !ParseReal(b, y) || !ParseReal(c, z)) return Fail(out, "position must be decimal numbers");
      where = Cat("model:", Num(x), ":", Num(y), ":", Num(z));
    } else {
      return Fail(out, Cat("issue kind '", kind, "' is unknown"));
    }
    Issue i;
    i.title = title;
    i.where = where;
    i.log.push_back("created");
    issues_.push_back(i);
    out = Cat("i", issues_.size());
    return true;
  }
  bool Reopen(const std::string& ref, std::string& out) const {
    const Issue* i = FindIssue(ref);
    if (!i) return Fail(out, Cat("issue '", ref, "' is unknown"));
    out = i->where;
    return true;
  }
  bool Attach(const std::string& ref, const std::string& rawname, const std::string& ssize, std::string& out) {
    Issue* i = const_cast<Issue*>(FindIssue(ref));
    std::string n;
    int size;
    if (!i) return Fail(out, Cat("issue '", ref, "' is unknown"));
    if (!CleanName(rawname, n)) return Fail(out, "attachment name is not valid");
    if (!ParseWhole(ssize, size) || size < 1 || size > 52428800) return Fail(out, "size must be 1 to 52428800 bytes");
    i->atts.push_back(Cat(n, ":", size));
    i->log.push_back(Cat("attach:", n));
    out = std::to_string(i->atts.size());
    return true;
  }
  bool Attachments(const std::string& ref, std::string& out) const {
    const Issue* i = FindIssue(ref);
    if (!i) return Fail(out, Cat("issue '", ref, "' is unknown"));
    out = Join(i->atts, ";");
    return true;
  }
  bool IssueLog(const std::string& ref, std::string& out) const {
    const Issue* i = FindIssue(ref);
    if (!i) return Fail(out, Cat("issue '", ref, "' is unknown"));
    out = Cat(i->title, "|", Join(i->log, ","));
    return true;
  }

  // model browser tree
  bool AddNode(int id, int parent, const std::string& rawname, std::string& out) {
    std::string n;
    if (id < 1) return Fail(out, "node number must be above zero");
    if (nodes_.count(id)) return Fail(out, Cat("node ", std::to_string(id), " exists"));
    if (parent != 0 && !nodes_.count(parent)) return Fail(out, Cat("parent ", std::to_string(parent), " is unknown"));
    if (!CleanName(rawname, n)) return Fail(out, "node name is not valid");
    nodes_[id] = {parent, n};
    out = std::to_string(id);
    return true;
  }
  std::string Tree() const {
    std::vector<std::string> v;
    Walk(0, 0, v, false);
    return Join(v, ",");
  }
  bool Isolate(int id, std::string& out) {
    if (!nodes_.count(id)) return Fail(out, Cat("node ", std::to_string(id), " is unknown"));
    isolated_ = id;
    out = Shown();
    return true;
  }
  void Unisolate() { isolated_ = 0; }
  std::string Shown() const {
    std::vector<std::string> v;
    Walk(isolated_, 0, v, true);
    return Join(v, ",");
  }

 private:
  struct Project {
    int id = 0;
    std::string hub, name, tmpl;
  };
  struct Site {
    int id = 0, project = 0;
    std::string name, loc;
    long long edit = 0, deleted_at = 0;
    bool deleted = false;
    std::vector<std::string> proposals;
  };
  struct Sheet {
    std::vector<std::string> titles;
  };
  struct Issue {
    std::string title, where;
    std::vector<std::string> atts, log;
  };
  struct Node {
    int parent;
    std::string name;
  };

  static bool Fail(std::string& out, const std::string& m) {
    out = m;
    return false;
  }
  static bool ParseRef(const std::string& s, char prefix, int& id) {
    if (s.size() < 2 || s[0] != prefix) return false;
    return ParseWhole(s.substr(1), id) && id > 0;
  }
  static bool ParseTime(const std::string& s, long long& t) {
    if (s.empty() || s.size() > 12) return false;
    long long v = 0;
    for (char c : s) {
      if (c < '0' || c > '9') return false;
      v = v * 10 + (c - '0');
    }
    t = v;
    return true;
  }
  bool HasProject(int id) const {
    for (const Project& p : projects_)
      if (p.id == id) return true;
    return false;
  }
  void Touch(int id) {
    recent_.erase(std::remove(recent_.begin(), recent_.end(), id), recent_.end());
    recent_.insert(recent_.begin(), id);
    if (recent_.size() > kRecentMax) recent_.pop_back();
  }
  Site* LiveSite(const std::string& ref) {
    int id;
    if (!ParseRef(ref, 's', id)) return nullptr;
    for (Site& s : sites_)
      if (s.id == id && !s.deleted) return &s;
    return nullptr;
  }
  bool NewSite(int pid, const std::string& rawname, const std::string& rawloc, const std::string& st, std::string& out) {
    std::string n, loc;
    long long t;
    if (!CleanName(rawname, n)) return Fail(out, "site name is not valid");
    if (!CleanName(rawloc, loc)) return Fail(out, "site location is not valid");
    if (!ParseTime(st, t)) return Fail(out, "time must be a whole number of seconds");
    for (const Site& s : sites_)
      if (s.project == pid && !s.deleted && Lower(s.name) == Lower(n)) return Fail(out, Cat("site '", n, "' exists in the project"));
    Site s;
    s.id = ++next_site_;
    s.project = pid;
    s.name = n;
    s.loc = loc;
    s.edit = t;
    sites_.push_back(s);
    out = Cat("s", s.id);
    return true;
  }
  const Issue* FindIssue(const std::string& ref) const {
    int id;
    if (!ParseRef(ref, 'i', id) || id > static_cast<int>(issues_.size())) return nullptr;
    return &issues_[id - 1];
  }
  void Walk(int node, int depth, std::vector<std::string>& v, bool plain) const {
    if (node != 0) v.push_back(plain ? std::to_string(node) : Cat(node, ":", depth));
    for (const auto& kv : nodes_)
      if (kv.second.parent == node) Walk(kv.first, depth + 1, v, plain);
  }

  std::vector<std::string> hubs_;
  std::vector<Project> projects_;
  std::vector<Site> sites_;
  std::vector<int> recent_;
  std::map<std::string, Sheet> sheets_;
  std::map<std::string, std::string> sets_;
  std::vector<Issue> issues_;
  std::map<int, Node> nodes_;
  int next_project_ = 0, next_site_ = 0, cur_site_ = 0, isolated_ = 0;
};

}  // namespace dino8::kernel::collabsession
