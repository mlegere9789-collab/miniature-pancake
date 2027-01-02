// SQ12 interop squad: a small XML element-tree parser for decoding what the exporters wrote (AMF, COLLADA, X3D). Written for the tests from the XML 1.0
// grammar; it shares nothing with the kernel's readers. Handles the prolog, comments, CDATA, attributes in either quote style, entities &lt; &gt; &amp;
// &quot; &apos; in text and values, self-closing tags, and returns false for a mismatched or unterminated tag.
#pragma once

#include <cctype>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace sq12x {

struct Node {
  std::string name;
  std::map<std::string, std::string> attrs;
  std::vector<Node> kids;
  std::string text;  // character data directly inside (concatenated, not trimmed)

  const Node* Child(const std::string& n, size_t index = 0) const {
    size_t seen = 0;
    for (const Node& k : kids)
      if (k.name == n && seen++ == index) return &k;
    return nullptr;
  }
  size_t Count(const std::string& n) const {
    size_t c = 0;
    for (const Node& k : kids) c += k.name == n ? 1 : 0;
    return c;
  }
  std::string Attr(const std::string& n) const {
    const auto it = attrs.find(n);
    return it == attrs.end() ? std::string() : it->second;
  }
  bool HasAttr(const std::string& n) const { return attrs.count(n) != 0; }
};

inline std::string Unescape(const std::string& s) {
  std::string o;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '&') {
      const size_t e = s.find(';', i);
      if (e != std::string::npos) {
        const std::string ent = s.substr(i + 1, e - i - 1);
        if (ent == "lt") { o += '<'; i = e; continue; }
        if (ent == "gt") { o += '>'; i = e; continue; }
        if (ent == "amp") { o += '&'; i = e; continue; }
        if (ent == "quot") { o += '"'; i = e; continue; }
        if (ent == "apos") { o += '\''; i = e; continue; }
      }
    }
    o += s[i];
  }
  return o;
}

inline std::string Trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return s.substr(a, b - a);
}

namespace detail {
inline bool SkipMisc(const std::string& s, size_t& i) {
  while (i < s.size()) {
    if (std::isspace(static_cast<unsigned char>(s[i]))) { ++i; continue; }
    if (s.compare(i, 4, "<!--") == 0) {
      const size_t e = s.find("-->", i + 4);
      if (e == std::string::npos) return false;
      i = e + 3;
      continue;
    }
    if (s.compare(i, 2, "<?") == 0) {
      const size_t e = s.find("?>", i + 2);
      if (e == std::string::npos) return false;
      i = e + 2;
      continue;
    }
    if (s.compare(i, 9, "<!DOCTYPE") == 0) {
      const size_t e = s.find('>', i);
      if (e == std::string::npos) return false;
      i = e + 1;
      continue;
    }
    break;
  }
  return true;
}

inline bool ParseElement(const std::string& s, size_t& i, Node& n, int depth) {
  if (depth > 200 || i >= s.size() || s[i] != '<') return false;
  ++i;
  size_t b = i;
  while (i < s.size() && !std::isspace(static_cast<unsigned char>(s[i])) && s[i] != '>' && s[i] != '/') ++i;
  if (i == b) return false;
  n.name = s.substr(b, i - b);
  for (;;) {
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    if (i >= s.size()) return false;
    if (s[i] == '/') {
      if (i + 1 < s.size() && s[i + 1] == '>') { i += 2; return true; }
      return false;
    }
    if (s[i] == '>') { ++i; break; }
    b = i;
    while (i < s.size() && s[i] != '=' && !std::isspace(static_cast<unsigned char>(s[i])) && s[i] != '>' && s[i] != '/') ++i;
    const std::string an = s.substr(b, i - b);
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    if (an.empty() || i >= s.size() || s[i] != '=') return false;
    ++i;
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    if (i >= s.size() || (s[i] != '"' && s[i] != '\'')) return false;
    const char q = s[i++];
    const size_t e = s.find(q, i);
    if (e == std::string::npos) return false;
    n.attrs[an] = Unescape(s.substr(i, e - i));
    i = e + 1;
  }
  for (;;) {
    if (i >= s.size()) return false;
    if (s[i] != '<') {
      const size_t e = s.find('<', i);
      if (e == std::string::npos) return false;
      n.text += Unescape(s.substr(i, e - i));
      i = e;
      continue;
    }
    if (s.compare(i, 4, "<!--") == 0) {
      const size_t e = s.find("-->", i + 4);
      if (e == std::string::npos) return false;
      i = e + 3;
      continue;
    }
    if (s.compare(i, 9, "<![CDATA[") == 0) {
      const size_t e = s.find("]]>", i + 9);
      if (e == std::string::npos) return false;
      n.text += s.substr(i + 9, e - i - 9);
      i = e + 3;
      continue;
    }
    if (s.compare(i, 2, "</") == 0) {
      const size_t e = s.find('>', i);
      if (e == std::string::npos) return false;
      if (Trim(s.substr(i + 2, e - i - 2)) != n.name) return false;
      i = e + 1;
      return true;
    }
    Node k;
    if (!ParseElement(s, i, k, depth + 1)) return false;
    n.kids.push_back(std::move(k));
  }
}
}  // namespace detail

// Parses a whole document into `root`; false unless exactly one root element and nothing but whitespace/comments around it.
inline bool Parse(const std::string& s, Node& root) {
  size_t i = 0;
  if (s.compare(0, 3, "\xEF\xBB\xBF") == 0) i = 3;
  if (!detail::SkipMisc(s, i)) return false;
  if (!detail::ParseElement(s, i, root, 0)) return false;
  if (!detail::SkipMisc(s, i)) return false;
  return i == s.size();
}

// The numbers of a whitespace separated list; false when a token is not a number.
inline bool Numbers(const std::string& text, std::vector<double>& out) {
  out.clear();
  size_t i = 0;
  while (i < text.size()) {
    while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) ++i;
    if (i >= text.size()) break;
    char* end = nullptr;
    const double v = std::strtod(text.c_str() + i, &end);
    if (end == text.c_str() + i) return false;
    if (end < text.c_str() + text.size() && !std::isspace(static_cast<unsigned char>(*end))) return false;
    out.push_back(v);
    i = static_cast<size_t>(end - text.c_str());
  }
  return true;
}

}  // namespace sq12x
