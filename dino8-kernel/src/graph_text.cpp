#include "dino8/kernel/graph_text.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <queue>

#include "dino8/kernel/edit_lock.h"

namespace dino8::kernel {
namespace {

std::string Escape(const std::string& s) {
  std::string o;
  for (unsigned char c : s) {
    switch (c) {
      case '\\': o += "\\\\"; break;
      case '"': o += "\\\""; break;
      case '\n': o += "\\n"; break;
      case '\r': o += "\\r"; break;
      case '\t': o += "\\t"; break;
      default:
        if (c < 0x20 || c == 0x7f) {
          char b[8];
          std::snprintf(b, sizeof b, "\\x%02x", c);
          o += b;
        } else {
          o += static_cast<char>(c);
        }
    }
  }
  return o;
}

std::string Q(const std::string& s) { return "\"" + Escape(s) + "\""; }

std::string WireText(const GraphDocWire& w) { return Escape(w.from) + "." + std::to_string(w.from_port) + " -> " + Escape(w.to) + "." + std::to_string(w.to_port); }

int HexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

// Reads a quoted string at `p` of `line`; false on a malformed one.
bool ReadQuoted(const std::string& line, size_t& p, std::string& out) {
  if (p >= line.size() || line[p] != '"') return false;
  ++p;
  std::string s;
  while (p < line.size()) {
    const char c = line[p++];
    if (c == '"') {
      out = std::move(s);
      return true;
    }
    if (c != '\\') {
      s += c;
      continue;
    }
    if (p >= line.size()) return false;
    const char e = line[p++];
    switch (e) {
      case '\\': s += '\\'; break;
      case '"': s += '"'; break;
      case 'n': s += '\n'; break;
      case 'r': s += '\r'; break;
      case 't': s += '\t'; break;
      case 'x': {
        if (p + 2 > line.size()) return false;
        const int h = HexVal(line[p]), l = HexVal(line[p + 1]);
        if (h < 0 || l < 0) return false;
        s += static_cast<char>(h * 16 + l);
        p += 2;
        break;
      }
      default: return false;
    }
  }
  return false;
}

bool ReadInt(const std::string& line, size_t& p, int& out) {
  const size_t b = p;
  long long v = 0;
  while (p < line.size() && line[p] >= '0' && line[p] <= '9') {
    v = v * 10 + (line[p] - '0');
    if (v > 1000000) return false;
    ++p;
  }
  if (p == b) return false;
  if (p - b > 1 && line[b] == '0') return false;  // no leading zeros
  out = static_cast<int>(v);
  return true;
}

void SkipBlank(const std::string& line, size_t& p) {
  while (p < line.size() && line[p] == ' ') ++p;
}

bool HasCycle(const GraphDoc& d) {
  std::map<std::string, int> indeg;
  std::map<std::string, std::vector<std::string>> out;
  for (const auto& n : d.nodes) indeg[n.first] = 0;
  for (const GraphDocWire& w : d.wires) {
    if (!d.nodes.count(w.from) || !d.nodes.count(w.to)) continue;
    out[w.from].push_back(w.to);
    ++indeg[w.to];
  }
  std::queue<std::string> q;
  for (const auto& kv : indeg)
    if (kv.second == 0) q.push(kv.first);
  size_t seen = 0;
  while (!q.empty()) {
    const std::string n = q.front();
    q.pop();
    ++seen;
    for (const std::string& m : out[n])
      if (--indeg[m] == 0) q.push(m);
  }
  return seen != d.nodes.size();
}

// Records of a document for the merge.
Records ToRecords(const GraphDoc& d) {
  Records r;
  for (const auto& n : d.nodes) {
    r["n\x1f" + n.first] = n.second.type;
    for (const auto& p : n.second.props) r["p\x1f" + n.first + "\x1f" + p.first] = p.second;
  }
  for (const GraphDocWire& w : d.wires) r["w\x1f" + w.from + "\x1f" + std::to_string(w.from_port) + "\x1f" + w.to + "\x1f" + std::to_string(w.to_port)] = "1";
  return r;
}

std::vector<std::string> SplitKey(const std::string& key) {
  std::vector<std::string> parts;
  size_t p = 0;
  for (;;) {
    const size_t q = key.find('\x1f', p);
    parts.push_back(key.substr(p, q == std::string::npos ? std::string::npos : q - p));
    if (q == std::string::npos) break;
    p = q + 1;
  }
  return parts;
}

std::string KeyText(const std::string& key) {
  const std::vector<std::string> k = SplitKey(key);
  if (k[0] == "n") return "node " + Escape(k[1]);
  if (k[0] == "p") return "prop " + Escape(k[1]) + "." + Escape(k[2]);
  return "wire " + Escape(k[1]) + "." + k[2] + " -> " + Escape(k[3]) + "." + k[4];
}

}  // namespace

bool ValidateGraphDoc(const GraphDoc& doc, std::string* error) {
  auto fail = [&](const std::string& m) {
    if (error) *error = m;
    return false;
  };
  for (const auto& n : doc.nodes) {
    if (n.first.empty()) return fail("a node has an empty id");
    if (n.first.find_first_of(std::string("\0\x1f", 2)) != std::string::npos) return fail("the id \"" + Escape(n.first) + "\" has a NUL byte or the byte 0x1f");
    if (n.second.type.empty()) return fail("node \"" + Escape(n.first) + "\" has an empty type");
    for (const auto& p : n.second.props)
      if (p.first.empty() || p.first.find('\x1f') != std::string::npos) return fail("node \"" + Escape(n.first) + "\" has a property whose key is empty or has the byte 0x1f");
  }
  std::set<std::pair<std::string, int>> inputs;
  for (const GraphDocWire& w : doc.wires) {
    if (w.from_port < 0 || w.to_port < 0 || w.from_port > 1000000 || w.to_port > 1000000) return fail("wire " + WireText(w) + " has a port outside 0 to 1,000,000");
    if (!doc.nodes.count(w.from) || !doc.nodes.count(w.to)) return fail("wire " + WireText(w) + " has an end that is not a node");
    if (w.from == w.to) return fail("wire " + WireText(w) + " joins a node to itself");
    if (!inputs.insert({w.to, w.to_port}).second) return fail("two wires go into " + Escape(w.to) + "." + std::to_string(w.to_port));
  }
  if (HasCycle(doc)) return fail("the wires form a cycle");
  return true;
}

bool GraphDocToText(const GraphDoc& doc, std::string& out, std::string* error) {
  if (!ValidateGraphDoc(doc, error)) return false;
  std::string t = "dino8-graph 1\n";
  for (const auto& n : doc.nodes) {
    t += "node " + Q(n.first) + " " + Q(n.second.type) + "\n";
    for (const auto& p : n.second.props) t += "prop " + Q(n.first) + " " + Q(p.first) + " " + Q(p.second) + "\n";
  }
  for (const GraphDocWire& w : doc.wires) t += "wire " + Q(w.from) + " " + std::to_string(w.from_port) + " " + Q(w.to) + " " + std::to_string(w.to_port) + "\n";
  out = std::move(t);
  return true;
}

bool GraphDocFromText(const std::string& text, GraphDoc& doc, std::string* error) {
  size_t line_no = 0;
  auto fail = [&](const std::string& m) {
    if (error) *error = "line " + std::to_string(line_no) + ": " + m;
    return false;
  };
  GraphDoc d;
  size_t pos = 0;
  bool header = false;
  while (pos < text.size()) {
    size_t e = text.find('\n', pos);
    if (e == std::string::npos) return (line_no = line_no + 1, fail("the last line has no line end"));
    ++line_no;
    const std::string line = text.substr(pos, e - pos);
    pos = e + 1;
    if (!header) {
      if (line != "dino8-graph 1") return fail("the first line must be \"dino8-graph 1\"");
      header = true;
      continue;
    }
    size_t p = line.find(' ');
    const std::string kind = line.substr(0, p);
    if (p == std::string::npos) return fail("a line with the word \"" + kind + "\" and nothing after it");
    ++p;
    if (kind == "node") {
      std::string id, type;
      if (!ReadQuoted(line, p, id)) return fail("node: the id is not a quoted text");
      SkipBlank(line, p);
      if (!ReadQuoted(line, p, type)) return fail("node: the type is not a quoted text");
      if (p != line.size()) return fail("node: text after the type");
      if (d.nodes.count(id)) return fail("the node \"" + Escape(id) + "\" is declared twice");
      d.nodes[id].type = type;
    } else if (kind == "prop") {
      std::string id, key, value;
      if (!ReadQuoted(line, p, id)) return fail("prop: the id is not a quoted text");
      SkipBlank(line, p);
      if (!ReadQuoted(line, p, key)) return fail("prop: the key is not a quoted text");
      SkipBlank(line, p);
      if (!ReadQuoted(line, p, value)) return fail("prop: the value is not a quoted text");
      if (p != line.size()) return fail("prop: text after the value");
      const auto it = d.nodes.find(id);
      if (it == d.nodes.end()) return fail("prop: the node \"" + Escape(id) + "\" is not declared before its property");
      if (!it->second.props.emplace(key, value).second) return fail("the property \"" + Escape(key) + "\" of \"" + Escape(id) + "\" occurs twice");
    } else if (kind == "wire") {
      GraphDocWire w;
      if (!ReadQuoted(line, p, w.from)) return fail("wire: the from node is not a quoted text");
      SkipBlank(line, p);
      if (!ReadInt(line, p, w.from_port)) return fail("wire: the from port is not a whole number");
      SkipBlank(line, p);
      if (!ReadQuoted(line, p, w.to)) return fail("wire: the to node is not a quoted text");
      SkipBlank(line, p);
      if (!ReadInt(line, p, w.to_port)) return fail("wire: the to port is not a whole number");
      if (p != line.size()) return fail("wire: text after the to port");
      if (!d.wires.insert(w).second) return fail("the wire " + WireText(w) + " occurs twice");
    } else {
      return fail("unknown line kind \"" + kind + "\"");
    }
  }
  if (!header) return (line_no = 1, fail("the text is empty"));
  std::string err;
  if (!ValidateGraphDoc(d, &err)) return (line_no = line_no, fail(err));
  doc = std::move(d);
  return true;
}

std::vector<std::string> DiffGraphDocs(const GraphDoc& a, const GraphDoc& b) {
  std::vector<std::string> out;
  // nodes and their properties, in order of id
  std::set<std::string> ids;
  for (const auto& n : a.nodes) ids.insert(n.first);
  for (const auto& n : b.nodes) ids.insert(n.first);
  for (const std::string& id : ids) {
    const auto ia = a.nodes.find(id), ib = b.nodes.find(id);
    if (ib == b.nodes.end()) {
      out.push_back("- node " + Escape(id) + " " + Escape(ia->second.type));
      continue;
    }
    if (ia == a.nodes.end()) {
      out.push_back("+ node " + Escape(id) + " " + Escape(ib->second.type) + " (" + std::to_string(ib->second.props.size()) + " properties)");
      continue;
    }
    if (ia->second.type != ib->second.type) out.push_back("~ type " + Escape(id) + ": " + Escape(ia->second.type) + " -> " + Escape(ib->second.type));
    std::set<std::string> keys;
    for (const auto& p : ia->second.props) keys.insert(p.first);
    for (const auto& p : ib->second.props) keys.insert(p.first);
    for (const std::string& k : keys) {
      const auto pa = ia->second.props.find(k), pb = ib->second.props.find(k);
      const std::string name = Escape(id) + "." + Escape(k);
      if (pa == ia->second.props.end()) out.push_back("+ prop " + name + " = " + Escape(pb->second));
      else if (pb == ib->second.props.end()) out.push_back("- prop " + name + " = " + Escape(pa->second));
      else if (pa->second != pb->second) out.push_back("~ prop " + name + ": " + Escape(pa->second) + " -> " + Escape(pb->second));
    }
  }
  std::set<GraphDocWire> wires;
  wires.insert(a.wires.begin(), a.wires.end());
  wires.insert(b.wires.begin(), b.wires.end());
  for (const GraphDocWire& w : wires) {
    const bool ina = a.wires.count(w) != 0, inb = b.wires.count(w) != 0;
    if (ina && !inb) out.push_back("- wire " + WireText(w));
    else if (!ina && inb) out.push_back("+ wire " + WireText(w));
  }
  return out;
}

GraphMergeResult MergeGraphDocs(const GraphDoc& base, const GraphDoc& mine, const GraphDoc& theirs) {
  GraphMergeResult res;
  const MergeResult m = ThreeWayMerge(ToRecords(base), ToRecords(mine), ToRecords(theirs));
  Records all = m.merged;
  for (const Conflict& c : m.conflicts) {
    res.conflicts.push_back(KeyText(c.key) + ": changed differently on both sides");
    if (c.in_mine) all[c.key] = c.mine;  // mine is taken
  }
  // Put the records together.
  GraphDoc d;
  std::vector<std::string> props, wires;
  for (const auto& kv : all) {
    const std::vector<std::string> k = SplitKey(kv.first);
    if (k[0] == "n") d.nodes[k[1]].type = kv.second;
    else if (k[0] == "p") props.push_back(kv.first);
    else wires.push_back(kv.first);
  }
  for (const std::string& key : props) {
    const std::vector<std::string> k = SplitKey(key);
    const auto it = d.nodes.find(k[1]);
    if (it == d.nodes.end()) res.conflicts.push_back(KeyText(key) + ": the node is not in the result");
    else it->second.props[k[2]] = all[key];
  }
  for (const std::string& key : wires) {
    const std::vector<std::string> k = SplitKey(key);
    GraphDocWire w{k[1], std::atoi(k[2].c_str()), k[3], std::atoi(k[4].c_str())};
    if (!d.nodes.count(w.from) || !d.nodes.count(w.to)) {
      res.conflicts.push_back(KeyText(key) + ": an end of the wire is not in the result");
      continue;
    }
    d.wires.insert(w);
  }
  // Conditions of a valid document that the records cannot see.
  std::set<std::pair<std::string, int>> inputs;
  for (const GraphDocWire& w : d.wires) {
    if (w.from == w.to) res.conflicts.push_back("wire " + WireText(w) + ": joins a node to itself");
    if (!inputs.insert({w.to, w.to_port}).second) res.conflicts.push_back("wire " + WireText(w) + ": a second wire goes into the same input");
  }
  if (HasCycle(d)) res.conflicts.push_back("wire " + std::string(d.wires.empty() ? "" : WireText(*d.wires.begin())) + ": the wires of the result form a cycle");
  res.merged = std::move(d);
  return res;
}

}  // namespace dino8::kernel
