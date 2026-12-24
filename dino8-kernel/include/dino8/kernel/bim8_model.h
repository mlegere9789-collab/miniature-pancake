// Building-model data and rules (header only, namespace dino8::kernel::bim8): electrical circuits with per-phase and demand load, structural load
// cases / groups / combinations with an XML exchange, and area schemes with their area plans. Written from circuit arithmetic (VA per phase, demand
// factor, I = S / V), the action classification of the Eurocode load standards and plain polygon geometry; nothing here is taken from a vendor binary or
// help text. The XML layout is Dino 8's own.
#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/bim8_units.h"

namespace dino8 {
namespace kernel {
namespace bim8 {

// ===================================================================================================================================
// Electrical: panels, circuits, devices, demand factors per load classification.
// ===================================================================================================================================
struct ElecPanel { std::string name; double voltage = 0.0; std::string phases; };  // phases: letters from "ABC", e.g. "ABC"
struct ElecDevice { std::string name; double load_va = 0.0; std::string load_class; };

class ElectricalProject {
 public:
  // A demand factor is a fraction 0..1 of the connected load.
  bool SetDemandFactor(const std::string& load_class, double factor) {
    if (load_class.empty() || !(factor >= 0.0 && factor <= 1.0)) return false;
    factors_[load_class] = factor;
    return true;
  }
  // A load classification without a factor demands its full load.
  double DemandFactor(const std::string& load_class) const {
    auto it = factors_.find(load_class);
    return it == factors_.end() ? 1.0 : it->second;
  }
  bool AddPanel(const ElecPanel& p) {
    if (p.name.empty() || panels_.count(p.name) || !(p.voltage > 0.0) || !ValidPhases(p.phases)) return false;
    panels_[p.name] = p;
    return true;
  }
  // A circuit is fed by a panel and uses some of that panel's phases; the wiring type is a non-empty label.
  bool AddCircuit(const std::string& name, const std::string& panel, const std::string& phases, const std::string& wiring) {
    auto p = panels_.find(panel);
    if (name.empty() || circuits_.count(name) || p == panels_.end() || wiring.empty() || !ValidPhases(phases)) return false;
    for (char c : phases)
      if (p->second.phases.find(c) == std::string::npos) return false;
    circuits_[name] = Circuit{panel, phases, wiring, {}};
    return true;
  }
  bool AddDevice(const ElecDevice& d) {
    if (d.name.empty() || devices_.count(d.name) || !(d.load_va >= 0.0) || !std::isfinite(d.load_va)) return false;
    devices_[d.name] = d;
    return true;
  }
  // Puts a device on a circuit; a device sits on one circuit, so assigning it again moves it.
  bool Assign(const std::string& device, const std::string& circuit) {
    if (!devices_.count(device) || !circuits_.count(circuit)) return false;
    for (auto& c : circuits_) c.second.devices.erase(device);
    circuits_[circuit].devices.insert(device);
    return true;
  }
  double CircuitLoad(const std::string& circuit) const {
    double s = 0.0;
    for (const std::string& d : circuits_.at(circuit).devices) s += devices_.at(d).load_va;
    return s;
  }
  double CircuitDemand(const std::string& circuit) const {
    double s = 0.0;
    for (const std::string& d : circuits_.at(circuit).devices) s += devices_.at(d).load_va * DemandFactor(devices_.at(d).load_class);
    return s;
  }
  // The load of a circuit is shared equally by the phases it uses.
  std::map<char, double> PhaseLoad(const std::string& circuit) const { return Spread(circuits_.at(circuit), CircuitLoad(circuit)); }
  std::map<char, double> PhaseDemand(const std::string& circuit) const { return Spread(circuits_.at(circuit), CircuitDemand(circuit)); }
  // Per-phase totals over all circuits fed by a panel.
  std::map<char, double> PanelPhaseLoad(const std::string& panel, bool demand) const {
    std::map<char, double> out;
    for (char c : panels_.at(panel).phases) out[c] = 0.0;
    for (const auto& c : circuits_) {
      if (c.second.panel != panel) continue;
      for (const auto& kv : demand ? PhaseDemand(c.first) : PhaseLoad(c.first)) out[kv.first] += kv.second;
    }
    return out;
  }
  // Current in amperes of one phase of a panel: apparent power of the phase over the panel voltage.
  double PhaseCurrent(const std::string& panel, char phase, bool demand) const {
    const auto m = PanelPhaseLoad(panel, demand);
    auto it = m.find(phase);
    return it == m.end() ? 0.0 : it->second / panels_.at(panel).voltage;
  }

 private:
  struct Circuit { std::string panel, phases, wiring; std::set<std::string> devices; };
  static bool ValidPhases(const std::string& s) {
    if (s.empty()) return false;
    std::set<char> seen;
    for (char c : s)
      if ((c != 'A' && c != 'B' && c != 'C') || !seen.insert(c).second) return false;
    return true;
  }
  static std::map<char, double> Spread(const Circuit& c, double total) {
    std::map<char, double> out;
    for (char p : c.phases) out[p] = total / static_cast<double>(c.phases.size());
    return out;
  }
  std::map<std::string, double> factors_;
  std::map<std::string, ElecPanel> panels_;
  std::map<std::string, Circuit> circuits_;
  std::map<std::string, ElecDevice> devices_;
};

// ===================================================================================================================================
// Structural load cases in load groups, load combinations, XML exchange.
// ===================================================================================================================================
struct LoadCase { std::string name, action, load, duration; };
struct LoadGroup { std::string name, type, relation; std::vector<LoadCase> cases; };
struct LoadFactor { std::string case_name; double factor = 1.0; };
struct LoadCombination { std::string name; std::vector<LoadFactor> factors; };

inline bool OneOf(const std::string& v, std::initializer_list<const char*> list) {
  for (const char* s : list)
    if (v == s) return true;
  return false;
}

class LoadManager {
 public:
  // Group types follow the action classes of EN 1990; relations say how the cases of a group combine.
  bool AddGroup(const std::string& name, const std::string& type, const std::string& relation) {
    if (name.empty() || FindGroup(name) || !OneOf(type, {"permanent", "variable", "accidental"}) || !OneOf(relation, {"standard", "exclusive", "together"})) return false;
    groups_.push_back(LoadGroup{name, type, relation, {}});
    return true;
  }
  // Case names are unique over the whole project. Action types (EN 1990), load types (EN 1991 parts) and duration classes (EN 1995) are fixed lists.
  bool AddCase(const std::string& group, const LoadCase& c) {
    LoadGroup* g = FindGroup(group);
    if (!g || c.name.empty() || HasCase(c.name) || !OneOf(c.action, {"permanent", "variable", "accidental", "seismic"}) ||
        !OneOf(c.load, {"selfweight", "imposed", "snow", "wind", "thermal", "other"}) || !OneOf(c.duration, {"permanent", "long", "medium", "short", "instantaneous"}))
      return false;
    g->cases.push_back(c);
    return true;
  }
  // A combination lists cases with factors: names are unique, every case must exist and appear once; an empty combination is refused.
  bool AddCombination(const LoadCombination& c) {
    if (c.name.empty() || c.factors.empty() || HasCombination(c.name)) return false;
    std::set<std::string> seen;
    for (const LoadFactor& f : c.factors)
      if (!HasCase(f.case_name) || !std::isfinite(f.factor) || !seen.insert(f.case_name).second) return false;
    combos_.push_back(c);
    return true;
  }
  const std::vector<LoadGroup>& Groups() const { return groups_; }
  const std::vector<LoadCombination>& Combinations() const { return combos_; }

  // XML text of everything, groups first, then combinations; numbers use the shortest text that reads back exactly (up to 17 digits).
  std::string ExportXml() const {
    std::string x = "<loads>\n";
    for (const LoadGroup& g : groups_) {
      x += "  <group name=\"" + Esc(g.name) + "\" type=\"" + g.type + "\" relation=\"" + g.relation + "\">\n";
      for (const LoadCase& c : g.cases) x += "    <case name=\"" + Esc(c.name) + "\" action=\"" + c.action + "\" load=\"" + c.load + "\" duration=\"" + c.duration + "\"/>\n";
      x += "  </group>\n";
    }
    for (const LoadCombination& c : combos_) {
      x += "  <combination name=\"" + Esc(c.name) + "\">\n";
      for (const LoadFactor& f : c.factors) x += "    <factor case=\"" + Esc(f.case_name) + "\" value=\"" + Num(f.factor) + "\"/>\n";
      x += "  </combination>\n";
    }
    return x + "</loads>\n";
  }
  // Replaces the content by the XML text; on any error nothing changes and false is returned.
  bool ImportXml(const std::string& xml) {
    LoadManager fresh;
    if (!fresh.Parse(xml)) return false;
    *this = fresh;
    return true;
  }

 private:
  LoadGroup* FindGroup(const std::string& n) {
    const auto it = std::find_if(groups_.begin(), groups_.end(), [&](const LoadGroup& g) { return g.name == n; });
    return it == groups_.end() ? nullptr : &*it;
  }
  bool HasCase(const std::string& n) const {
    for (const LoadGroup& g : groups_)
      for (const LoadCase& c : g.cases)
        if (c.name == n) return true;
    return false;
  }
  bool HasCombination(const std::string& n) const {
    for (const LoadCombination& c : combos_)
      if (c.name == n) return true;
    return false;
  }
  static std::string Esc(const std::string& s) {
    std::string o;
    for (char c : s) {
      const char* ref = c == '&' ? "&amp;" : c == '<' ? "&lt;" : c == '>' ? "&gt;" : c == '"' ? "&quot;" : nullptr;
      if (ref) o += ref;
      else o += c;
    }
    return o;
  }
  static bool Unesc(const std::string& s, std::string& out) {
    out.clear();
    for (size_t i = 0; i < s.size(); ++i) {
      if (s[i] != '&') { out += s[i]; continue; }
      const size_t semi = s.find(';', i);
      if (semi == std::string::npos) return false;
      const std::string e = s.substr(i + 1, semi - i - 1);
      if (e == "amp") out += '&';
      else if (e == "lt") out += '<';
      else if (e == "gt") out += '>';
      else if (e == "quot") out += '"';
      else return false;
      i = semi;
    }
    return true;
  }
  static std::string Num(double v) {
    char b[64];
    for (int p = 1; p <= 17; ++p) {
      std::snprintf(b, sizeof b, "%.*g", p, v);
      if (std::strtod(b, nullptr) == v) break;
    }
    return b;
  }
  struct Tag { std::string name; std::map<std::string, std::string> attr; bool closing = false, selfclose = false; };
  // Reads one tag at pos (after blanks); false at the end of the text or on bad syntax.
  static bool NextTag(const std::string& s, size_t& pos, Tag& t, bool& bad) {
    bad = false;
    while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\n' || s[pos] == '\r' || s[pos] == '\t')) ++pos;
    if (pos >= s.size()) return false;
    if (s[pos] != '<') { bad = true; return false; }
    ++pos;
    t = Tag();
    if (pos < s.size() && s[pos] == '/') { t.closing = true; ++pos; }
    while (pos < s.size() && (std::isalnum(static_cast<unsigned char>(s[pos])) || s[pos] == '_')) t.name += s[pos++];
    if (t.name.empty()) { bad = true; return false; }
    for (;;) {
      while (pos < s.size() && s[pos] == ' ') ++pos;
      if (pos >= s.size()) { bad = true; return false; }
      if (s[pos] == '/') { if (pos + 1 < s.size() && s[pos + 1] == '>') { t.selfclose = true; pos += 2; return true; } bad = true; return false; }
      if (s[pos] == '>') { ++pos; return true; }
      std::string an;
      while (pos < s.size() && (std::isalnum(static_cast<unsigned char>(s[pos])) || s[pos] == '_')) an += s[pos++];
      if (an.empty() || pos + 1 >= s.size() || s[pos] != '=' || s[pos + 1] != '"') { bad = true; return false; }
      pos += 2;
      const size_t q = s.find('"', pos);
      if (q == std::string::npos) { bad = true; return false; }
      std::string v;
      if (!Unesc(s.substr(pos, q - pos), v) || t.attr.count(an)) { bad = true; return false; }
      t.attr[an] = v;
      pos = q + 1;
    }
  }
  bool Parse(const std::string& s) {
    size_t pos = 0;
    Tag t;
    bool bad = false;
    if (!NextTag(s, pos, t, bad) || t.name != "loads" || t.closing || t.selfclose) return false;
    LoadGroup* g = nullptr;
    LoadCombination* c = nullptr;
    for (;;) {
      if (!NextTag(s, pos, t, bad)) return false;  // the closing tag of loads must come
      if (t.closing) {
        if (t.name == "loads") break;
        if (t.name == "group" && g) { g = nullptr; continue; }
        if (t.name == "combination" && c) { c = nullptr; continue; }
        return false;
      }
      if (t.name == "group" && !g && !c) {
        if (!t.attr.count("name") || !t.attr.count("type") || !t.attr.count("relation") || !AddGroup(t.attr["name"], t.attr["type"], t.attr["relation"])) return false;
        if (t.selfclose) continue;
        g = &groups_.back();
      } else if (t.name == "case" && g && t.selfclose) {
        LoadCase lc{t.attr["name"], t.attr["action"], t.attr["load"], t.attr["duration"]};
        if (!AddCase(g->name, lc)) return false;
      } else if (t.name == "combination" && !g && !c) {
        if (!t.attr.count("name") || t.selfclose) return false;
        combos_.push_back(LoadCombination{t.attr["name"], {}});
        c = &combos_.back();
      } else if (t.name == "factor" && c && t.selfclose) {
        if (!t.attr.count("case") || !t.attr.count("value")) return false;
        double v = 0.0;
        if (!StrToNum(t.attr["value"], v)) return false;
        c->factors.push_back(LoadFactor{t.attr["case"], v});
      } else {
        return false;
      }
    }
    if (g || c) return false;
    while (NextTag(s, pos, t, bad)) return false;  // nothing may follow
    if (bad) return false;
    // validate the combinations the way AddCombination does
    std::vector<LoadCombination> parsed = combos_;
    combos_.clear();
    for (const LoadCombination& pc : parsed)
      if (!AddCombination(pc)) return false;
    return true;
  }
  std::vector<LoadGroup> groups_;
  std::vector<LoadCombination> combos_;
};

// ===================================================================================================================================
// Area schemes and area plans.
// ===================================================================================================================================
struct Pt { double x = 0, y = 0; };
struct AreaElement { std::string name; std::vector<Pt> boundary; };

inline double PolygonAreaAbs(const std::vector<Pt>& p) {
  double a = 0.0;
  for (size_t i = 0; i < p.size(); ++i) {
    const Pt& u = p[i];
    const Pt& v = p[(i + 1) % p.size()];
    a += u.x * v.y - v.x * u.y;
  }
  return std::fabs(a) / 2.0;
}

class AreaModel {
 public:
  AreaModel() { schemes_["Gross Building"] = true; schemes_["Rentable"] = false; }  // name -> locked
  bool HasScheme(const std::string& n) const { return schemes_.count(n) > 0; }
  bool Locked(const std::string& n) const { auto it = schemes_.find(n); return it != schemes_.end() && it->second; }
  size_t SchemeCount() const { return schemes_.size(); }
  bool AddScheme(const std::string& n) {
    if (n.empty() || schemes_.count(n)) return false;
    schemes_[n] = false;
    return true;
  }
  // The built-in Gross Building scheme cannot be renamed or removed; the others can. Plans follow a renamed scheme.
  bool RenameScheme(const std::string& from, const std::string& to) {
    auto it = schemes_.find(from);
    if (it == schemes_.end() || it->second || to.empty() || schemes_.count(to)) return false;
    schemes_[to] = false;
    schemes_.erase(from);
    std::map<std::pair<std::string, std::string>, std::vector<AreaElement>> moved;
    for (auto& p : plans_) moved[{p.first.first == from ? to : p.first.first, p.first.second}] = p.second;
    plans_ = moved;
    return true;
  }
  bool RemoveScheme(const std::string& n) {
    auto it = schemes_.find(n);
    if (it == schemes_.end() || it->second) return false;
    schemes_.erase(it);
    for (auto p = plans_.begin(); p != plans_.end();) p = p->first.first == n ? plans_.erase(p) : std::next(p);
    return true;
  }
  // One area plan per scheme and level; it starts empty.
  bool AddAreaPlan(const std::string& scheme, const std::string& level) {
    if (!schemes_.count(scheme) || level.empty() || plans_.count({scheme, level})) return false;
    plans_[{scheme, level}] = {};
    return true;
  }
  bool HasPlan(const std::string& scheme, const std::string& level) const { return plans_.count({scheme, level}) > 0; }
  size_t PlanCount() const { return plans_.size(); }
  // An area is drawn in a plan from a closed boundary of at least 3 points; its value is the area enclosed by the boundary.
  bool AddArea(const std::string& scheme, const std::string& level, const AreaElement& a) {
    auto it = plans_.find({scheme, level});
    if (it == plans_.end() || a.boundary.size() < 3 || !(PolygonAreaAbs(a.boundary) > 0.0)) return false;
    it->second.push_back(a);
    return true;
  }
  bool EditBoundary(const std::string& scheme, const std::string& level, size_t index, const std::vector<Pt>& boundary) {
    auto it = plans_.find({scheme, level});
    if (it == plans_.end() || index >= it->second.size() || boundary.size() < 3 || !(PolygonAreaAbs(boundary) > 0.0)) return false;
    it->second[index].boundary = boundary;
    return true;
  }
  size_t AreaCount(const std::string& scheme, const std::string& level) const { auto it = plans_.find({scheme, level}); return it == plans_.end() ? 0 : it->second.size(); }
  double LevelTotal(const std::string& scheme, const std::string& level) const {
    auto it = plans_.find({scheme, level});
    double s = 0.0;
    if (it != plans_.end()) for (const AreaElement& a : it->second) s += PolygonAreaAbs(a.boundary);
    return s;
  }
  // The schedule of a scheme: one total per level, levels in name order, then the scheme total. Other schemes do not enter.
  std::vector<std::pair<std::string, double>> Schedule(const std::string& scheme) const {
    std::vector<std::pair<std::string, double>> rows;
    double total = 0.0;
    for (const auto& p : plans_) {
      if (p.first.first != scheme) continue;
      const double t = LevelTotal(scheme, p.first.second);
      rows.push_back({p.first.second, t});
      total += t;
    }
    if (!rows.empty()) rows.push_back({"Total", total});
    return rows;
  }
  // The tag of an area: its name, a new line and its area in the given units.
  std::string Tag(const std::string& scheme, const std::string& level, size_t index, const UnitSettings& units) const {
    auto it = plans_.find({scheme, level});
    if (it == plans_.end() || index >= it->second.size()) return std::string();
    const AreaElement& a = it->second[index];
    return a.name + "\n" + units.Show(Quantity::Area, PolygonAreaAbs(a.boundary));
  }

 private:
  std::map<std::string, bool> schemes_;
  std::map<std::pair<std::string, std::string>, std::vector<AreaElement>> plans_;
};

}  // namespace bim8
}  // namespace kernel
}  // namespace dino8
