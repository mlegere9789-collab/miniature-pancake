#include "dino8/kernel/dxf_xref.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>

namespace dino8::kernel::dxf {

namespace {

std::vector<std::string> SplitSegments(const std::string& s) {
  std::vector<std::string> parts;
  std::string cur;
  for (char c : s) {
    if (c == '/') {
      parts.push_back(cur);
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  parts.push_back(cur);
  return parts;
}

// Root text ("" for a relative path, "/" or "X:/" for an absolute one) and the normalised segments.
bool Decompose(const std::string& path, std::string& root, std::vector<std::string>& segs) {
  if (path.empty()) return false;
  std::string s = path;
  for (char& c : s) {
    if (c == '\\') c = '/';
  }
  std::string rest = s;
  std::string found_root;
  if (s.find(':') == 1 && std::isalpha(static_cast<unsigned char>(s[0]))) {
    if (s.substr(2, 1) != "/") return false;
    found_root = std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])))) + ":/";
    rest = s.substr(s.find('/'));
  } else if (s[0] == '/') {
    found_root = "/";
  }
  std::vector<std::string> found_segs;
  for (const std::string& part : SplitSegments(rest)) {
    if (part.empty() || part == ".") continue;
    if (part == "..") {
      if (!found_segs.empty() && found_segs.back() != "..") {
        found_segs.pop_back();
      } else if (!found_root.empty()) {
        return false;
      } else {
        found_segs.push_back("..");
      }
    } else {
      found_segs.push_back(part);
    }
  }
  root = found_root;
  segs = found_segs;
  return true;
}

std::string Join(const std::string& root, const std::vector<std::string>& segs) {
  std::string out = root;
  for (size_t i = 0; i < segs.size(); ++i) {
    if (i > 0) out += "/";
    out += segs[i];
  }
  if (out.empty()) out = ".";
  return out;
}

std::string Lower(const std::string& s) {
  std::string r = s;
  for (char& c : r) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return r;
}

}  // namespace

bool NormalizePath(const std::string& path, std::string& out) {
  std::string root;
  std::vector<std::string> segs;
  if (!Decompose(path, root, segs)) return false;
  out = Join(root, segs);
  return true;
}

bool SavedPathFor(const std::string& host_dir, const std::string& target, PathKind kind, std::string& out) {
  std::string host_root, target_root;
  std::vector<std::string> host_segs, target_segs;
  if (!Decompose(host_dir, host_root, host_segs) || !Decompose(target, target_root, target_segs)) return false;
  if (host_root.empty() || target_root.empty() || target_segs.empty()) return false;
  if (kind == PathKind::Full) {
    out = Join(target_root, target_segs);
    return true;
  }
  if (kind == PathKind::NoPath) {
    out = target_segs.back();
    return true;
  }
  if (host_root != target_root) return false;
  const std::string file = target_segs.back();
  target_segs.pop_back();
  size_t common = 0;
  while (common < host_segs.size() && common < target_segs.size() && host_segs.at(common) == target_segs.at(common)) ++common;
  std::vector<std::string> parts;
  if (common == host_segs.size()) parts.push_back(".");
  for (size_t i = common; i < host_segs.size(); ++i) parts.push_back("..");
  for (size_t i = common; i < target_segs.size(); ++i) parts.push_back(target_segs[i]);
  parts.push_back(file);
  std::string text;
  for (size_t i = 0; i < parts.size(); ++i) {
    if (i > 0) text += "/";
    text += parts[i];
  }
  out = text;
  return true;
}

bool ResolveReference(const std::string& host_dir, const std::string& saved, const std::vector<std::string>& project_dirs,
                      const std::vector<std::string>& support_dirs, const std::string& start_in, const std::vector<std::string>& existing, std::string& found) {
  found.clear();
  std::string host_root, saved_root;
  std::vector<std::string> host_segs, saved_segs;
  if (!Decompose(host_dir, host_root, host_segs) || host_root.empty()) return false;
  if (!Decompose(saved, saved_root, saved_segs) || saved_segs.empty() || saved_segs.back() == "..") return false;
  const std::string file = saved_segs.back();
  std::set<std::string> have;
  for (const std::string& e : existing) {
    std::string n;
    if (NormalizePath(e, n)) have.insert(n);
  }
  std::vector<std::string> candidates;
  std::string c;
  if (!saved_root.empty()) {
    candidates.push_back(Join(saved_root, saved_segs));
  } else {
    if (!NormalizePath(host_dir + "/" + saved, c)) return false;
    candidates.push_back(c);
  }
  std::vector<std::string> dirs;
  dirs.push_back(host_dir);
  dirs.insert(dirs.end(), project_dirs.begin(), project_dirs.end());
  dirs.insert(dirs.end(), support_dirs.begin(), support_dirs.end());
  if (!start_in.empty()) dirs.push_back(start_in);
  for (const std::string& d : dirs) {
    if (!NormalizePath(d + "/" + file, c)) return false;
    candidates.push_back(c);
  }
  for (const std::string& cand : candidates) {
    if (have.count(cand)) {
      found = cand;
      return true;
    }
  }
  return true;
}

bool MakeDependentName(const std::string& xref, const std::string& name, std::string& out) {
  if (xref.empty() || name.empty() || xref.find('|') != std::string::npos || name.find('|') != std::string::npos) return false;
  out = xref + "|" + name;
  return true;
}

bool SplitDependentName(const std::string& full, std::string& xref, std::string& name) {
  const size_t bar = full.find('|');
  if (bar == std::string::npos || bar == 0 || bar + 1 >= full.size()) return false;
  if (full.find('|', bar + 1) != std::string::npos) return false;
  xref = full.substr(0, bar);
  name = full.substr(bar + 1);
  return true;
}

bool BindSymbols(const std::vector<std::string>& dependents, const std::vector<std::string>& existing, BindMode mode, std::vector<std::string>& out) {
  std::set<std::string> taken;
  for (const std::string& e : existing) taken.insert(Lower(e));
  std::vector<std::string> result;
  for (const std::string& dep : dependents) {
    std::string xref, name;
    if (!SplitDependentName(dep, xref, name)) return false;
    if (mode == BindMode::Insert) {
      result.push_back(name);
      continue;
    }
    for (int n = 0;; ++n) {
      const std::string cand = xref + "$" + std::to_string(n) + "$" + name;
      if (taken.insert(Lower(cand)).second) {
        result.push_back(cand);
        break;
      }
    }
  }
  out = result;
  return true;
}

namespace {

void Visit(const std::vector<XrefEdge>& edges, const std::string& node, int depth, std::vector<std::string>& chain, std::vector<XrefUse>& out,
           std::vector<std::string>* dropped) {
  for (const XrefEdge& e : edges) {
    if (e.host != node) continue;
    if (depth >= 1 && e.overlay) continue;
    if (std::find(chain.begin(), chain.end(), e.ref) != chain.end()) {
      if (dropped) dropped->push_back(e.host + ">" + e.ref);
      continue;
    }
    out.push_back({depth + 1, e.ref, e.overlay});
    chain.push_back(e.ref);
    Visit(edges, e.ref, depth + 1, chain, out, dropped);
    chain.pop_back();
  }
}

}  // namespace

void LoadReferenceTree(const std::vector<XrefEdge>& edges, const std::string& root, std::vector<XrefUse>& out, std::vector<std::string>* dropped) {
  out.clear();
  if (dropped) dropped->clear();
  std::vector<std::string> chain = {root};
  Visit(edges, root, 0, chain, out, dropped);
}

bool WouldCloseChain(const std::vector<XrefEdge>& edges, const std::string& host, const std::string& ref) {
  if (host == ref) return true;
  std::set<std::string> seen = {ref};
  std::vector<std::string> todo = {ref};
  while (!todo.empty()) {
    const std::string cur = todo.back();
    todo.pop_back();
    for (const XrefEdge& e : edges) {
      if (e.host != cur) continue;
      if (e.ref == host) return true;
      if (seen.insert(e.ref).second) todo.push_back(e.ref);
    }
  }
  return false;
}

bool AdjustMedia(MediaKind kind, int selected, const AdjustValues& current, const AdjustValues& requested, AdjustValues& out) {
  if (selected < 1 || kind == MediaKind::BitonalRaster) return false;
  const bool raster = kind == MediaKind::Raster;
  auto given = [](int v) { return v >= 0 && v <= 100; };
  auto valid = [](int v) { return v >= -1 && v <= 100; };
  if (!valid(requested.brightness) || !valid(requested.contrast) || !valid(requested.fade)) return false;
  if (requested.monochrome < -1 || requested.monochrome > 1) return false;
  if (raster ? requested.monochrome != -1 : requested.brightness != -1) return false;
  AdjustValues r;
  if (selected == 1) {
    if (!given(current.contrast) || !given(current.fade)) return false;
    if (raster ? !given(current.brightness) : (current.monochrome < 0 || current.monochrome > 1)) return false;
    r.contrast = requested.contrast >= 0 ? requested.contrast : current.contrast;
    r.fade = requested.fade >= 0 ? requested.fade : current.fade;
    if (raster) {
      r.brightness = requested.brightness >= 0 ? requested.brightness : current.brightness;
    } else {
      r.monochrome = requested.monochrome >= 0 ? requested.monochrome : current.monochrome;
    }
  } else if (raster) {
    r.brightness = requested.brightness >= 0 ? requested.brightness : 50;
    r.contrast = requested.contrast >= 0 ? requested.contrast : 50;
    r.fade = requested.fade == -1 ? 0 : requested.fade;
  } else {
    if (requested.fade < 0 || requested.monochrome < 0) return false;
    r.contrast = requested.contrast >= 0 ? requested.contrast : 75;
    r.fade = requested.fade;
    r.monochrome = requested.monochrome;
  }
  out = r;
  return true;
}

bool FadeBlend(double channel, double background, int fade, double& out) {
  if (fade < 0 || fade > 100 || channel < 0.0 || channel > 255.0 || background < 0.0 || background > 255.0) return false;
  out = channel + (background - channel) * fade / 100.0;
  return true;
}

bool FadeBlendPlotted(double channel, int fade, double& out) { return FadeBlend(channel, 255.0, fade, out); }

bool DimFromSetting(int setting, DimState& out) {
  if (setting < -90 || setting > 90) return false;
  out.enabled = setting > 0;
  out.amount = std::abs(setting);
  out.fraction = out.enabled ? setting / 100.0 : 0.0;
  return true;
}

int SettingFromDim(const DimState& state) { return state.enabled ? state.amount : -state.amount; }

}  // namespace dino8::kernel::dxf
