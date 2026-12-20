// SQ8 interop squad: a small ISO 10303-21 (STEP physical file) scanner for the IFC tests: entity lines `#id=NAME(args);` and top-level
// argument splitting that respects nested parentheses and single-quoted strings. Written for the tests; shares nothing with ifc_writer.cpp.
#pragma once

#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace sq8i {

struct Entity {
  int id = 0;
  std::string name;
  std::vector<std::string> args;
};

// Splits `s` at top-level commas (not inside parentheses or single-quoted strings; '' inside a string is an escaped quote).
inline std::vector<std::string> SplitArgs(const std::string& s) {
  std::vector<std::string> out;
  std::string cur;
  int depth = 0;
  bool in_str = false;
  for (size_t i = 0; i < s.size(); ++i) {
    const char c = s[i];
    if (in_str) {
      cur.push_back(c);
      if (c == '\'') {
        if (i + 1 < s.size() && s[i + 1] == '\'') { cur.push_back('\''); ++i; }
        else in_str = false;
      }
      continue;
    }
    if (c == '\'') { in_str = true; cur.push_back(c); continue; }
    if (c == '(') ++depth;
    if (c == ')') --depth;
    if (c == ',' && depth == 0) { out.push_back(cur); cur.clear(); continue; }
    cur.push_back(c);
  }
  out.push_back(cur);
  return out;
}

inline std::map<int, Entity> ParseStep(const std::string& text, bool& ok) {
  std::map<int, Entity> ents;
  ok = text.compare(0, 13, "ISO-10303-21;") == 0;
  const size_t data = text.find("\nDATA;\n");
  const size_t endsec = text.find("ENDSEC;\nEND-ISO-10303-21;");
  if (data == std::string::npos || endsec == std::string::npos || endsec < data) { ok = false; return ents; }
  size_t pos = data + 7;
  while (pos < endsec) {
    const size_t eol = text.find('\n', pos);
    const std::string line = text.substr(pos, eol - pos);
    pos = eol + 1;
    if (line.empty()) continue;
    if (line[0] != '#' || line.back() != ';') { ok = false; continue; }
    const size_t eq = line.find('=');
    const size_t lp = line.find('(', eq);
    if (eq == std::string::npos || lp == std::string::npos || line[line.size() - 2] != ')') { ok = false; continue; }
    Entity e;
    e.id = std::atoi(line.substr(1, eq - 1).c_str());
    e.name = line.substr(eq + 1, lp - eq - 1);
    e.args = SplitArgs(line.substr(lp + 1, line.size() - 2 - lp - 1));
    ents[e.id] = e;
  }
  return ents;
}

inline int RefId(const std::string& s) { return s.size() > 1 && s[0] == '#' ? std::atoi(s.c_str() + 1) : -1; }

inline std::vector<int> RefList(const std::string& s) {
  std::vector<int> out;
  if (s.size() < 2 || s.front() != '(' || s.back() != ')') return out;
  for (const std::string& a : SplitArgs(s.substr(1, s.size() - 2))) out.push_back(RefId(a));
  return out;
}

inline std::string Unquote(const std::string& s) { return s.size() >= 2 && s.front() == '\'' && s.back() == '\'' ? s.substr(1, s.size() - 2) : s; }


}  // namespace sq8i
