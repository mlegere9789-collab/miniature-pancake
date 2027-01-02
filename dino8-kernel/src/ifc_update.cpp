#include "dino8/kernel/ifc_update.h"

#include <charconv>
#include "dino8/kernel/shortest_text.h"
#include <cmath>
#include <cstdlib>
#include <set>

namespace dino8::kernel {
namespace {

struct Ent {
  std::string name;  // upper case
  std::vector<std::string> args;
};

std::vector<std::string> SplitTop(const std::string& s) {
  std::vector<std::string> out;
  std::string cur;
  int depth = 0;
  bool in_str = false;
  for (size_t i = 0; i < s.size(); ++i) {
    const char c = s[i];
    if (in_str) {
      cur += c;
      if (c == '\'') {
        if (i + 1 < s.size() && s[i + 1] == '\'') {
          cur += '\'';
          ++i;
        } else {
          in_str = false;
        }
      }
      continue;
    }
    if (c == '\'') {
      in_str = true;
      cur += c;
      continue;
    }
    if (c == '(') ++depth;
    if (c == ')') --depth;
    if (c == ',' && depth == 0) {
      out.push_back(cur);
      cur.clear();
      continue;
    }
    cur += c;
  }
  out.push_back(cur);
  return out;
}

std::string Trim(const std::string& s) {
  const size_t a = s.find_first_not_of(" \t\r\n");
  if (a == std::string::npos) return "";
  const size_t b = s.find_last_not_of(" \t\r\n");
  return s.substr(a, b - a + 1);
}

std::string Upper(std::string s) {
  for (char& c : s)
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  return s;
}

void AppendUtf8(std::string& out, unsigned cp) {
  if (cp < 0x80) {
    out += static_cast<char>(cp);
  } else if (cp < 0x800) {
    out += static_cast<char>(0xC0 | (cp >> 6));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  } else if (cp < 0x10000) {
    out += static_cast<char>(0xE0 | (cp >> 12));
    out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  } else {
    out += static_cast<char>(0xF0 | (cp >> 18));
    out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
    out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  }
}

bool IsQuoted(const std::string& a) { return a.size() >= 2 && a.front() == '\'' && a.back() == '\''; }

int RefOf(const std::string& a) {
  const std::string t = Trim(a);
  if (t.size() < 2 || t[0] != '#') return -1;
  for (size_t i = 1; i < t.size(); ++i)
    if (t[i] < '0' || t[i] > '9') return -1;
  return std::atoi(t.c_str() + 1);
}

std::vector<int> RefList(const std::string& a) {
  std::vector<int> out;
  const std::string t = Trim(a);
  if (t.size() < 2 || t.front() != '(' || t.back() != ')') return out;
  const std::string inner = Trim(t.substr(1, t.size() - 2));
  if (inner.empty()) return out;
  for (const std::string& p : SplitTop(inner)) out.push_back(RefOf(p));
  return out;
}

bool ParseStep(const std::string& text, std::map<int, Ent>& ents, std::string* error) {
  auto fail = [&](const std::string& m) {
    if (error) *error = m;
    return false;
  };
  const std::string kData = "DATA;";
  const size_t data = text.find(kData);
  if (text.compare(0, 13, "ISO-10303-21;") != 0 || data == std::string::npos) return fail("not an ISO 10303-21 file with a DATA section");
  size_t pos = data + kData.size();
  std::string stmt;
  bool in_str = false, done = false;
  for (; pos < text.size(); ++pos) {
    const char c = text[pos];
    if (in_str) {
      stmt += c;
      if (c == '\'') {
        if (pos + 1 < text.size() && text[pos + 1] == '\'') {
          stmt += '\'';
          ++pos;
        } else {
          in_str = false;
        }
      }
      continue;
    }
    if (c == '\'') {
      in_str = true;
      stmt += c;
      continue;
    }
    if (c != ';') {
      stmt += c;
      continue;
    }
    const std::string t = Trim(stmt);
    stmt.clear();
    if (t == "ENDSEC") {
      done = true;
      break;
    }
    if (t.empty()) continue;
    const size_t eq = t.find('=');
    const size_t lp = t.find('(');
    if (t[0] != '#' || eq == std::string::npos || lp == std::string::npos || lp < eq || t.back() != ')') return fail("a line of the DATA section is not an entity: " + t.substr(0, 40));
    const std::string idtext = Trim(t.substr(1, eq - 1));
    for (char ch : idtext)
      if (ch < '0' || ch > '9') return fail("a bad entity number: " + t.substr(0, 40));
    Ent e;
    e.name = Upper(Trim(t.substr(eq + 1, lp - eq - 1)));
    e.args = SplitTop(t.substr(lp + 1, t.size() - lp - 2));
    for (std::string& a : e.args) a = Trim(a);
    ents[std::atoi(idtext.c_str())] = e;
  }
  if (!done) return fail("the DATA section has no ENDSEC");
  return true;
}

// The canonical text of a typed value such as IFCLABEL('x') or IFCREAL(2.5).
std::string ValueText(const std::string& v) {
  const std::string t = Trim(v);
  if (t == "$" || t.empty()) return "";
  const size_t lp = t.find('(');
  if (lp == std::string::npos || t.back() != ')') return t;
  const std::string type = Upper(t.substr(0, lp));
  const std::string inner = Trim(t.substr(lp + 1, t.size() - lp - 2));
  if (type == "IFCLABEL" || type == "IFCTEXT" || type == "IFCIDENTIFIER" || type == "IFCDESCRIPTIVEMEASURE") return IfcDecodeStepString(inner);
  if (type == "IFCBOOLEAN" || type == "IFCLOGICAL") return inner == ".T." ? "true" : (inner == ".F." ? "false" : "unknown");
  if (type == "IFCINTEGER") return std::to_string(std::atoll(inner.c_str()));
  char* end = nullptr;
  const double d = std::strtod(inner.c_str(), &end);
  if (end == inner.c_str()) return inner;
  return IfcShortestReal(d);
}

}  // namespace

std::string IfcDecodeStepString(const std::string& literal) {
  std::string s = literal;
  if (IsQuoted(s)) s = s.substr(1, s.size() - 2);
  std::string out;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '\'' && i + 1 < s.size() && s[i + 1] == '\'') {
      out += '\'';
      ++i;
    } else if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == '\\') {
      out += '\\';
      ++i;
    } else if (s.compare(i, 4, "\\X2\\") == 0) {
      size_t j = i + 4;
      std::vector<unsigned> units;
      while (j + 4 <= s.size() && s.compare(j, 4, "\\X0\\") != 0) {
        units.push_back(static_cast<unsigned>(std::strtoul(s.substr(j, 4).c_str(), nullptr, 16)));
        j += 4;
      }
      for (size_t k = 0; k < units.size(); ++k) {
        unsigned cp = units[k];
        if (cp >= 0xD800 && cp < 0xDC00 && k + 1 < units.size()) {
          cp = 0x10000 + ((cp - 0xD800) << 10) + (units[k + 1] - 0xDC00);
          ++k;
        }
        AppendUtf8(out, cp);
      }
      i = j + 3;  // past "\X0\"
    } else {
      out += s[i];
    }
  }
  return out;
}

std::string IfcShortestReal(double v) {
  return ShortestFloatingText(v);  // floating-point std::to_chars is missing from older macOS standard libraries
}

bool UpdateFromIfc(std::vector<UpdElement>& project, const std::string& ifc_text, IfcUpdateReport* report, std::string* error) {
  auto fail = [&](const std::string& m) {
    if (error) *error = m;
    return false;
  };
  std::map<int, Ent> ents;
  if (!ParseStep(ifc_text, ents, error)) return false;
  struct FileEl {
    std::string name;
    bool has_name;
    std::map<std::string, std::string> props;
    std::vector<IfcClassRef> classes;
  };
  std::map<std::string, FileEl> by_guid;
  std::map<int, std::string> guid_of;
  for (const auto& kv : ents) {
    const Ent& e = kv.second;
    if (e.args.empty() || !IsQuoted(e.args[0])) continue;
    if (e.name.compare(0, 6, "IFCREL") == 0 || e.name == "IFCPROPERTYSET" || e.name == "IFCELEMENTQUANTITY") continue;
    const std::string g = IfcDecodeStepString(e.args[0]);
    if (g.size() != 22) continue;
    FileEl f;
    f.has_name = e.args.size() > 2 && IsQuoted(e.args[2]);
    f.name = f.has_name ? IfcDecodeStepString(e.args[2]) : "";
    by_guid[g] = f;
    guid_of[kv.first] = g;
  }
  for (const auto& kv : ents) {
    const Ent& e = kv.second;
    if ((e.name == "IFCRELDEFINESBYPROPERTIES" || e.name == "IFCRELASSOCIATESCLASSIFICATION") && e.args.size() < 6) return fail("a relationship has fewer than six attributes");
    if (e.name == "IFCRELDEFINESBYPROPERTIES") {
      const auto def = ents.find(RefOf(e.args[5]));
      if (def == ents.end()) return fail("an IfcRelDefinesByProperties points at nothing");
      if (def->second.name != "IFCPROPERTYSET" || def->second.args.size() < 5) continue;
      const std::string set_name = IfcDecodeStepString(def->second.args[2]);
      std::map<std::string, std::string> props;
      for (int pid : RefList(def->second.args[4])) {
        const auto p = ents.find(pid);
        if (p == ents.end()) return fail("an IfcPropertySet lists a property that is not in the file");
        if (p->second.name != "IFCPROPERTYSINGLEVALUE") continue;
        if (p->second.args.size() < 3) return fail("an IfcPropertySingleValue has fewer than three attributes");
        props[set_name + "/" + IfcDecodeStepString(p->second.args[0])] = ValueText(p->second.args[2]);
      }
      for (int oid : RefList(e.args[4])) {
        const auto g = guid_of.find(oid);
        if (g == guid_of.end()) continue;
        for (const auto& pp : props) by_guid[g->second].props[pp.first] = pp.second;
      }
    } else if (e.name == "IFCRELASSOCIATESCLASSIFICATION") {
      const auto ref = ents.find(RefOf(e.args[5]));
      if (ref == ents.end()) return fail("an IfcRelAssociatesClassification points at nothing");
      if (ref->second.name != "IFCCLASSIFICATIONREFERENCE" || ref->second.args.size() < 4) continue;
      IfcClassRef c;
      c.identification = IfcDecodeStepString(ref->second.args[1]);
      c.name = IfcDecodeStepString(ref->second.args[2]);
      const int sys = RefOf(ref->second.args[3]);
      if (sys >= 0) {
        const auto cl = ents.find(sys);
        if (cl == ents.end()) return fail("an IfcClassificationReference points at nothing");
        if (cl->second.args.size() > 3) c.system = IfcDecodeStepString(cl->second.args[3]);
      }
      for (int oid : RefList(e.args[4])) {
        const auto g = guid_of.find(oid);
        if (g != guid_of.end()) by_guid[g->second].classes.push_back(c);
      }
    }
  }
  IfcUpdateReport rep;
  std::map<std::string, size_t> in_project;
  for (size_t i = 0; i < project.size(); ++i) in_project.emplace(project[i].global_id, i);
  std::vector<UpdElement> work = project;
  std::set<std::string> seen;
  for (const auto& kv : by_guid) {
    const auto it = in_project.find(kv.first);
    if (it == in_project.end()) {
      ++rep.not_in_project;
      continue;
    }
    seen.insert(kv.first);
    ++rep.matched;
    UpdElement& el = work[it->second];
    if (el.locked) {
      ++rep.locked_skipped;
      continue;
    }
    bool changed = false;
    if (kv.second.has_name && el.name != kv.second.name) {
      el.name = kv.second.name;
      ++rep.changed_names;
      changed = true;
    }
    for (const auto& p : kv.second.props) {
      const auto cur = el.properties.find(p.first);
      if (cur != el.properties.end() && cur->second == p.second) continue;
      el.properties[p.first] = p.second;
      ++rep.changed_properties;
      changed = true;
    }
    for (const IfcClassRef& c : kv.second.classes) {
      bool placed = false, same = false;
      for (IfcClassRef& have : el.classifications) {
        if (have.system != c.system) continue;
        placed = true;
        same = have.identification == c.identification && have.name == c.name;
        if (!same) have = c;
        break;
      }
      if (!placed) el.classifications.push_back(c);
      if (!placed || !same) {
        ++rep.changed_classifications;
        changed = true;
      }
    }
    if (changed) ++rep.updated;
  }
  for (const UpdElement& e : project)
    if (!seen.count(e.global_id)) ++rep.not_in_file;
  project = std::move(work);
  if (report) *report = rep;
  return true;
}

}  // namespace dino8::kernel
