#pragma once

// SQ19 drafting: hyperlinks of drawing objects (header only, namespace dino8::kernel::cad2d::sq19).
// An object can carry hyperlinks that point to a file or a URL. The target is stored as typed: a full path or URL stays as it is, a relative one is kept relative and is
// resolved when the link is followed, against the base path in HYPERLINKBASE (or, when that is empty, the folder of the drawing). Resolution is the reference resolution of
// RFC 3986 section 5.2 (remove dot segments, merge paths), which also handles file paths such as "C:/projects/site/" and "../docs/spec.pdf"; a backslash is read as a slash.

#include <cctype>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sysvars.h"

namespace dino8::kernel::cad2d::sq19 {

namespace detail {
struct UriParts {
  bool has_scheme = false, has_authority = false, has_query = false, has_fragment = false;
  std::string scheme, authority, path, query, fragment;
};
inline UriParts SplitUri(const std::string& s) {
  UriParts u;
  size_t i = 0;
  const size_t colon = s.find(':');
  if (colon != std::string::npos && colon > 0 && s.find_first_of("/?#") > colon) {
    bool ok = std::isalpha(static_cast<unsigned char>(s[0])) != 0;
    for (size_t k = 1; k < colon && ok; ++k) ok = std::isalnum(static_cast<unsigned char>(s[k])) || s[k] == '+' || s[k] == '-' || s[k] == '.';
    if (ok) { u.has_scheme = true; u.scheme = s.substr(0, colon); i = colon + 1; }
  }
  if (s.compare(i, 2, "//") == 0) {
    u.has_authority = true;
    const size_t end = s.find_first_of("/?#", i + 2);
    u.authority = s.substr(i + 2, end == std::string::npos ? std::string::npos : end - i - 2);
    i = end == std::string::npos ? s.size() : end;
  }
  const size_t pe = s.find_first_of("?#", i);
  u.path = s.substr(i, pe == std::string::npos ? std::string::npos : pe - i);
  i = pe == std::string::npos ? s.size() : pe;
  if (i < s.size() && s[i] == '?') {
    u.has_query = true;
    const size_t fe = s.find('#', i);
    u.query = s.substr(i + 1, fe == std::string::npos ? std::string::npos : fe - i - 1);
    i = fe == std::string::npos ? s.size() : fe;
  }
  if (i < s.size() && s[i] == '#') { u.has_fragment = true; u.fragment = s.substr(i + 1); }
  return u;
}
inline std::string RemoveDotSegments(std::string in) {
  std::string out;
  while (!in.empty()) {
    if (in.compare(0, 3, "../") == 0) in.erase(0, 3);
    else if (in.compare(0, 2, "./") == 0) in.erase(0, 2);
    else if (in.compare(0, 3, "/./") == 0) in.erase(0, 2);
    else if (in == "/.") in = "/";
    else if (in.compare(0, 4, "/../") == 0 || in == "/..") {
      in = in == "/.." ? "/" : in.substr(3);
      const size_t sl = out.rfind('/');
      out.erase(sl == std::string::npos ? 0 : sl);
    } else if (in == "." || in == "..") in.clear();
    else {
      const size_t nx = in.find('/', in[0] == '/' ? 1 : 0);
      out += in.substr(0, nx);
      in.erase(0, nx == std::string::npos ? std::string::npos : nx);
    }
  }
  return out;
}
inline std::string Recompose(const UriParts& u) {
  std::string r;
  if (u.has_scheme) r += u.scheme + ":";
  if (u.has_authority) r += "//" + u.authority;
  r += u.path;
  if (u.has_query) r += "?" + u.query;
  if (u.has_fragment) r += "#" + u.fragment;
  return r;
}
}  // namespace detail

// RFC 3986 section 5.2.2 (strict): the reference `ref` resolved against `base`.
inline std::string ResolveReference(const std::string& base, const std::string& ref) {
  using namespace detail;
  const UriParts b = SplitUri(base), r = SplitUri(ref);
  UriParts t;
  if (r.has_scheme) {
    t = r;
    t.path = RemoveDotSegments(r.path);
  } else {
    if (r.has_authority) {
      t = r;
      t.path = RemoveDotSegments(r.path);
    } else {
      if (r.path.empty()) {
        t.path = b.path;
        if (r.has_query) { t.has_query = true; t.query = r.query; }
        else { t.has_query = b.has_query; t.query = b.query; }
      } else {
        if (r.path[0] == '/') t.path = RemoveDotSegments(r.path);
        else {
          std::string merged;
          if (b.has_authority && b.path.empty()) merged = "/" + r.path;
          else {
            const size_t sl = b.path.rfind('/');
            merged = (sl == std::string::npos ? std::string() : b.path.substr(0, sl + 1)) + r.path;
          }
          t.path = RemoveDotSegments(merged);
        }
        t.has_query = r.has_query;
        t.query = r.query;
      }
      t.has_authority = b.has_authority;
      t.authority = b.authority;
    }
    t.has_scheme = b.has_scheme;
    t.scheme = b.scheme;
  }
  t.has_fragment = r.has_fragment;
  t.fragment = r.fragment;
  return Recompose(t);
}

struct Hyperlink {
  std::string target;       // as typed: a full path, a relative path or a URL
  std::string description;  // the text shown for it
};

// The hyperlinks of the objects of a drawing, by object id.
class HyperlinkTable {
 public:
  // Attaches a link to an object; an empty target is refused. An object may carry several links. Backslashes of a path are stored as slashes.
  bool Attach(int object, const std::string& target, const std::string& description = "") {
    if (target.empty()) return false;
    std::string t = target;
    for (char& c : t)
      if (c == '\\') c = '/';
    links_[object].push_back({t, description});
    return true;
  }
  const std::vector<Hyperlink>& Links(int object) const {
    static const std::vector<Hyperlink> none;
    const auto it = links_.find(object);
    return it == links_.end() ? none : it->second;
  }
  // Removes every link of an object; false when it had none.
  bool Remove(int object) { return links_.erase(object) > 0; }

 private:
  std::map<int, std::vector<Hyperlink>> links_;
};

// What following a link opens: a target with a scheme (a URL, or a drive such as "D:") or starting with a slash is a full path and is used as it is; any other target is relative
// and is resolved against HYPERLINKBASE of the drawing, taken as a folder, or against `drawing_folder` when HYPERLINKBASE is empty.
inline std::string FollowHyperlink(const sv::Store& s, const Hyperlink& link, const std::string& drawing_folder) {
  std::string base = s.Str("HYPERLINKBASE");
  if (base.empty()) base = drawing_folder;
  for (char& c : base)
    if (c == '\\') c = '/';
  if (!base.empty() && base.back() != '/') base += "/";
  return ResolveReference(base, link.target);
}

}  // namespace dino8::kernel::cad2d::sq19
