#pragma once

// Small file formats of drafting (header only, namespace dino8::kernel::cad2d):
//  * model view option sets exported to and imported from XML, and the label of the active set in the quick options bar;
//  * the CSV listing of clipping sections with their location and area.
// The XML follows XML 1.0 escaping of attribute values; the CSV follows RFC 4180.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/cad2d_expr.h"
#include "dino8/kernel/cad2d_text.h"
#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d {

// ===========================================================================================================================
// Model view option sets.
struct ModelViewOptionSet {
  std::string name;
  std::vector<std::pair<std::string, std::string>> options;  // in order
};
namespace io_detail {
inline std::string XmlEscape(const std::string& s) {
  std::string o;
  for (char c : s) {
    switch (c) {
      case '&': o += "&amp;"; break;
      case '<': o += "&lt;"; break;
      case '>': o += "&gt;"; break;
      case '"': o += "&quot;"; break;
      case '\'': o += "&apos;"; break;
      default: o += c;
    }
  }
  return o;
}
inline bool XmlUnescape(const std::string& s, std::string& out) {
  out.clear();
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] != '&') { out += s[i]; continue; }
    const size_t semi = s.find(';', i);
    if (semi == std::string::npos) return false;
    const std::string e = s.substr(i + 1, semi - i - 1);
    if (e == "amp") out += '&'; else if (e == "lt") out += '<'; else if (e == "gt") out += '>'; else if (e == "quot") out += '"'; else if (e == "apos") out += '\'';
    else return false;
    i = semi;
  }
  return true;
}
// Reads name="value" pairs of one tag; false on a malformed attribute list.
inline bool Attrs(const std::string& body, std::map<std::string, std::string>& out) {
  out.clear();
  size_t i = 0;
  while (i < body.size()) {
    while (i < body.size() && std::isspace(static_cast<unsigned char>(body[i]))) ++i;
    if (i >= body.size()) break;
    const size_t eq = body.find('=', i);
    if (eq == std::string::npos) return false;
    std::string key = body.substr(i, eq - i);
    while (!key.empty() && std::isspace(static_cast<unsigned char>(key.back()))) key.pop_back();
    if (key.empty() || eq + 1 >= body.size() || body[eq + 1] != '"') return false;
    const size_t end = body.find('"', eq + 2);
    if (end == std::string::npos) return false;
    std::string val;
    if (!XmlUnescape(body.substr(eq + 2, end - eq - 2), val)) return false;
    out[key] = val;
    i = end + 1;
  }
  return true;
}
}  // namespace io_detail

inline std::string ExportOptionSets(const std::vector<ModelViewOptionSet>& sets) {
  std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<ModelViewOptionSets>\n";
  for (const ModelViewOptionSet& set : sets) {
    s += "  <OptionSet name=\"" + io_detail::XmlEscape(set.name) + "\">\n";
    for (const auto& kv : set.options) s += "    <Option key=\"" + io_detail::XmlEscape(kv.first) + "\" value=\"" + io_detail::XmlEscape(kv.second) + "\"/>\n";
    s += "  </OptionSet>\n";
  }
  return s + "</ModelViewOptionSets>\n";
}
inline bool ImportOptionSets(const std::string& xml, std::vector<ModelViewOptionSet>& out, std::string& error) {
  out.clear();
  size_t i = 0;
  bool root_open = false, root_closed = false, in_set = false;
  while (i < xml.size()) {
    const size_t lt = xml.find('<', i);
    if (lt == std::string::npos) break;
    for (size_t k = i; k < lt; ++k) if (!std::isspace(static_cast<unsigned char>(xml[k]))) { error = "text outside a tag"; return false; }
    const size_t gt = xml.find('>', lt);
    if (gt == std::string::npos) { error = "unterminated tag"; return false; }
    std::string tag = xml.substr(lt + 1, gt - lt - 1);
    i = gt + 1;
    if (!tag.empty() && tag[0] == '?') continue;  // the XML declaration
    const bool closing = !tag.empty() && tag[0] == '/';
    const bool selfclose = !tag.empty() && tag.back() == '/';
    if (closing) tag = tag.substr(1);
    if (selfclose) tag.pop_back();
    const size_t sp = tag.find_first_of(" \t\r\n");
    const std::string name = sp == std::string::npos ? tag : tag.substr(0, sp);
    const std::string rest = sp == std::string::npos ? "" : tag.substr(sp + 1);
    std::map<std::string, std::string> at;
    if (!closing && !io_detail::Attrs(rest, at)) { error = "bad attributes in " + name; return false; }
    if (name == "ModelViewOptionSets") {
      if (closing) { if (!root_open || in_set) { error = "unbalanced ModelViewOptionSets"; return false; } root_closed = true; }
      else { if (root_open) { error = "two root elements"; return false; } root_open = true; }
    } else if (name == "OptionSet") {
      if (!root_open || root_closed) { error = "OptionSet outside the root"; return false; }
      if (closing) { if (!in_set) { error = "unbalanced OptionSet"; return false; } in_set = false; continue; }
      if (in_set || !at.count("name") || at["name"].empty()) { error = "OptionSet needs a name and cannot nest"; return false; }
      out.push_back({at["name"], {}});
      in_set = !selfclose;
    } else if (name == "Option") {
      if (!in_set || closing || !at.count("key") || !at.count("value")) { error = "Option needs a key and a value inside an OptionSet"; return false; }
      out.back().options.push_back({at["key"], at["value"]});
    } else { error = "unknown element " + name; return false; }
  }
  if (!root_open || !root_closed || in_set) { error = "the document is incomplete"; return false; }
  return true;
}

class OptionSetProject {
 public:
  const std::vector<ModelViewOptionSet>& sets() const { return sets_; }
  // Adds sets from an exported document; a name already in use gets " (2)", " (3)", ... so nothing is overwritten. Nothing is added when the document is refused.
  bool Import(const std::string& xml, std::string& error) {
    std::vector<ModelViewOptionSet> in;
    if (!ImportOptionSets(xml, in, error)) return false;
    for (ModelViewOptionSet s : in) {
      std::string n = s.name;
      for (int k = 2; Has(n); ++k) n = s.name + " (" + std::to_string(k) + ")";
      s.name = n;
      sets_.push_back(s);
    }
    return true;
  }
  void Add(const ModelViewOptionSet& s) { sets_.push_back(s); }
  bool Has(const std::string& name) const { for (const auto& s : sets_) if (s.name == name) return true; return false; }
  bool Activate(const std::string& name) {
    for (const auto& s : sets_) if (s.name == name) { active_ = name; current_ = s.options; return true; }
    return false;
  }
  bool SetCurrent(const std::string& key, const std::string& value) {
    for (auto& kv : current_) if (kv.first == key) { kv.second = value; return true; }
    return false;
  }
  // The quick options bar: the active set's name, "(modified)" after its options were changed by hand, and "Custom" when no set is active.
  std::string QuickBarLabel() const {
    if (active_.empty()) return "Custom";
    for (const auto& s : sets_) if (s.name == active_) return s.options == current_ ? active_ : active_ + " (modified)";
    return "Custom";
  }

 private:
  std::vector<ModelViewOptionSet> sets_;
  std::string active_;
  std::vector<std::pair<std::string, std::string>> current_;
};

// ===========================================================================================================================
// Clipping section listing: name, location of the clipping plane and the area of the section (the first loop is the outline, any further loops are holes, in either orientation).
struct SectionRecord {
  std::string name;
  V3 location;
  std::vector<std::vector<P2>> loops;
};
inline double LoopArea(const std::vector<P2>& p) {
  double a = 0;
  for (size_t i = 0; i < p.size(); ++i) { const P2& u = p[i]; const P2& v = p[(i + 1) % p.size()]; a += u.x * v.y - v.x * u.y; }
  return std::fabs(a) / 2.0;
}
// Area of the section; negative when there is no outline or the holes are larger than it.
inline double SectionArea(const std::vector<std::vector<P2>>& loops) {
  if (loops.empty()) return -1;
  double a = LoopArea(loops[0]);
  for (size_t i = 1; i < loops.size(); ++i) a -= LoopArea(loops[i]);
  return a;
}
inline bool SectionInfoCsv(const std::vector<SectionRecord>& sections, std::string& csv, std::string& error) {
  Grid g = {{"Section", "X", "Y", "Z", "Area"}};
  for (const SectionRecord& s : sections) {
    const double a = SectionArea(s.loops);
    if (a < 0) { error = "section " + s.name + " has no valid outline"; return false; }
    char b[4][48];
    std::snprintf(b[0], sizeof b[0], "%.3f", s.location.x + 0.0);
    std::snprintf(b[1], sizeof b[1], "%.3f", s.location.y + 0.0);
    std::snprintf(b[2], sizeof b[2], "%.3f", s.location.z + 0.0);
    std::snprintf(b[3], sizeof b[3], "%.3f", a);
    g.push_back({s.name, b[0], b[1], b[2], b[3]});
  }
  csv = WriteCsv(g);
  return true;
}

}  // namespace dino8::kernel::cad2d
