#include "dino8/kernel/link_paths.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <system_error>

namespace dino8::kernel {
namespace {

std::string Slashes(const std::string& p) {
  std::string s = p;
  std::replace(s.begin(), s.end(), '\\', '/');
  return s;
}

std::vector<std::string> Split(const std::string& s) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : s) {
    if (c == '/') {
      if (!cur.empty()) out.push_back(cur);
      cur.clear();
    } else {
      cur += c;
    }
  }
  if (!cur.empty()) out.push_back(cur);
  return out;
}

// Splits `s` (already with "/" separators) into its root and the remaining text. Root is "" for a relative path.
void SplitRoot(const std::string& s, std::string& root, std::string& rest) {
  rest = s;
  // (operator[] of a std::string reads '\0' at size(), so a short text simply does not match)
  if (std::isalpha(static_cast<unsigned char>(s[0])) && s[1] == ':' && s[2] == '/') {
    root = std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])))) + ":";
    rest = s.substr(2);
    return;
  }
  if (s.size() >= 3 && s[0] == '/' && s[1] == '/' && s[2] != '/') {
    const std::vector<std::string> parts = Split(s);
    if (parts.size() >= 2) {
      root = "//" + parts[0] + "/" + parts[1];
      std::string r;
      for (size_t i = 2; i < parts.size(); ++i) r += "/" + parts[i];
      rest = r;
      return;
    }
  }
  if (!s.empty() && s[0] == '/') {
    root = "/";
    rest = s;
  }
}

std::string Join(const std::string& root, const std::vector<std::string>& parts) {
  std::string body;
  for (size_t i = 0; i < parts.size(); ++i) body += (i ? "/" : "") + parts[i];
  if (root.empty()) return body.empty() ? "." : body;
  if (root == "/") return "/" + body;
  return root + (body.empty() ? "" : "/" + body);
}

struct Parsed {
  std::string root;
  std::vector<std::string> parts;  // normalised
};

Parsed Parse(const std::string& path) {
  Parsed p;
  std::string rest;
  SplitRoot(Slashes(path), p.root, rest);
  for (const std::string& c : Split(rest)) {
    if (c == ".") continue;
    if (c == "..") {
      if (!p.parts.empty() && p.parts.back() != "..") {
        p.parts.pop_back();
      } else if (p.root.empty()) {
        p.parts.push_back("..");
      }
      continue;
    }
    p.parts.push_back(c);
  }
  return p;
}

}  // namespace

std::string NormalizeLinkPath(const std::string& path) {
  const Parsed p = Parse(path);
  return Join(p.root, p.parts);
}

bool IsAbsoluteLinkPath(const std::string& path) {
  std::string root, rest;
  SplitRoot(Slashes(path), root, rest);
  return !root.empty();
}

bool MakeLinkRelative(const std::string& host_file, const std::string& target, std::string& out, std::string* error) {
  auto fail = [&](const std::string& m) {
    if (error) *error = m;
    return false;
  };
  if (!IsAbsoluteLinkPath(host_file)) return fail("the host file path is not absolute");
  if (!IsAbsoluteLinkPath(target)) return fail("the target path is not absolute");
  Parsed h = Parse(host_file);
  const Parsed t = Parse(target);
  if (h.root != t.root) return fail("the host file and the target are on different roots");
  if (!h.parts.empty()) h.parts.pop_back();  // the folder of the host file
  size_t common = 0;
  while (common < h.parts.size() && common < t.parts.size() && h.parts[common] == t.parts[common]) ++common;
  std::vector<std::string> rel;
  for (size_t i = common; i < h.parts.size(); ++i) rel.push_back("..");
  for (size_t i = common; i < t.parts.size(); ++i) rel.push_back(t.parts[i]);
  out = Join("", rel);
  return true;
}

std::string ResolveLinkPath(const std::string& host_file, const std::string& relative, std::string* error) {
  if (IsAbsoluteLinkPath(relative)) return NormalizeLinkPath(relative);
  if (!IsAbsoluteLinkPath(host_file)) {
    if (error) *error = "the host file path is not absolute";
    return "";
  }
  Parsed h = Parse(host_file);
  if (!h.parts.empty()) h.parts.pop_back();
  std::string base = Join(h.root, h.parts);
  if (base.empty() || base.back() != '/') base += "/";
  return NormalizeLinkPath(base + relative);
}

bool ToBlendRelative(const std::string& host_file, const std::string& target, std::string& out, std::string* error) {
  std::string rel;
  if (!MakeLinkRelative(host_file, target, rel, error)) return false;
  out = "//" + rel;
  return true;
}

std::string FromBlendRelative(const std::string& host_file, const std::string& text, std::string* error) {
  if (text.size() >= 3 && text[0] == '/' && text[1] == '/' && text[2] != '/') {
    return ResolveLinkPath(host_file, text.substr(2), error);
  }
  return NormalizeLinkPath(text);
}

LinkRepair RepairLinkPath(const std::string& host_file, const std::string& relative, const std::string& search_root, int max_depth) {
  namespace fs = std::filesystem;
  LinkRepair r;
  r.relative = relative;
  std::error_code ec;
  const std::string current = ResolveLinkPath(host_file, relative);
  if (!current.empty() && fs::exists(current, ec)) {
    r.status = LinkStatus::Found;
    return r;
  }
  std::vector<std::string> wanted;  // the link's parts without "." and ".."
  for (const std::string& c : Parse(relative).parts)
    if (c != "..") wanted.push_back(c);
  if (wanted.empty()) return r;
  if (search_root.empty()) return r;
  const std::string leaf = wanted.back();
  if (max_depth <= 0) return r;
  struct Hit {
    std::string path;
    int score;
  };
  std::vector<Hit> hits;
  const std::string root = NormalizeLinkPath(search_root);
  fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
  for (; !ec && it != end; it.increment(ec)) {
    if (it.depth() + 1 >= max_depth) it.disable_recursion_pending();
    if (it->path().filename().string() != leaf) continue;
    const std::vector<std::string> have = Parse(it->path().generic_string()).parts;
    const auto cut = std::mismatch(wanted.rbegin(), wanted.rend(), have.rbegin(), have.rend());
    hits.push_back({NormalizeLinkPath(it->path().generic_string()), static_cast<int>(cut.first - wanted.rbegin())});
  }
  if (hits.empty()) return r;
  const int best = std::max_element(hits.begin(), hits.end(), [](const Hit& x, const Hit& y) { return x.score < y.score; })->score;
  std::vector<std::string> top;
  for (const Hit& h : hits)
    if (h.score == best) top.push_back(h.path);
  std::sort(top.begin(), top.end());
  r.candidates = top;
  if (top.size() > 1) {
    r.status = LinkStatus::Ambiguous;
    return r;
  }
  std::string rel;
  if (!MakeLinkRelative(host_file, top[0], rel)) {
    r.status = LinkStatus::Missing;
    return r;
  }
  r.status = LinkStatus::Moved;
  r.relative = rel;
  return r;
}

std::vector<LinkRepair> RepairLinkPaths(const std::string& host_file, const std::vector<std::string>& relatives, const std::string& search_root, int max_depth) {
  std::vector<LinkRepair> out;
  for (const std::string& r : relatives) out.push_back(RepairLinkPath(host_file, r, search_root, max_depth));
  return out;
}

}  // namespace dino8::kernel
