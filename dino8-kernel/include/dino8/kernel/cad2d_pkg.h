#pragma once

// Packaging a sheet set (header only, namespace dino8::kernel::cad2d): archiving the sheets and everything they depend on into a folder with the folder structure kept and a manifest, and the transmittal
// report that lists each sheet with its dependencies.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace dino8::kernel::cad2d {

struct ArchiveResult {
  bool ok = false;
  std::string error;
  std::vector<std::string> copied;   // relative paths, sorted
  std::vector<std::string> missing;  // relative paths of files that were listed but do not exist
};

namespace pkg_detail {
namespace fs = std::filesystem;
// A relative path that stays inside the base folder (no "..", not absolute).
inline bool SafeRelative(const std::string& rel) {
  if (rel.empty()) return false;
  const fs::path p(rel);
  if (p.is_absolute() || p.has_root_name() || p.has_root_directory()) return false;
  for (const auto& part : p) if (part == "..") return false;
  return true;
}
inline bool Inside(const fs::path& child, const fs::path& parent) {
  const fs::path c = fs::weakly_canonical(child), p = fs::weakly_canonical(parent);
  auto ci = c.begin();
  for (auto pi = p.begin(); pi != p.end(); ++pi, ++ci) if (ci == c.end() || *ci != *pi) return false;
  return true;
}
}  // namespace pkg_detail

// Archives `sheets` and their `dependencies` (fonts, referenced drawings) from `base_dir` into the new folder `dest_dir`, keeping the relative paths, and writes "archive_manifest.txt" with one "path size" line per file.
// Refused (nothing copied): a path that leaves the base folder, a destination that already holds files or lies inside the base folder, a missing base folder. A listed file that does not exist is reported as missing, the others are still archived.
inline ArchiveResult ArchiveSheetSet(const std::string& base_dir, const std::vector<std::string>& sheets, const std::map<std::string, std::vector<std::string>>& dependencies, const std::string& dest_dir) {
  namespace fs = std::filesystem;
  ArchiveResult r;
  if (!fs::is_directory(base_dir)) { r.error = "the base folder does not exist"; return r; }
  if (pkg_detail::Inside(dest_dir, base_dir)) { r.error = "the destination lies inside the sheet set folder"; return r; }
  std::error_code ec;
  if (fs::exists(dest_dir, ec) && !fs::is_empty(dest_dir, ec)) { r.error = "the destination folder is not empty"; return r; }
  std::set<std::string> files;
  for (const std::string& s : sheets) {
    if (!pkg_detail::SafeRelative(s)) { r.error = "path outside the sheet set folder: " + s; return r; }
    files.insert(s);
    const auto d = dependencies.find(s);
    if (d != dependencies.end()) for (const std::string& dep : d->second) {
      if (!pkg_detail::SafeRelative(dep)) { r.error = "path outside the sheet set folder: " + dep; return r; }
      files.insert(dep);
    }
  }
  fs::create_directories(dest_dir, ec);
  if (ec) { r.error = "cannot create the destination folder"; return r; }
  std::ostringstream manifest;
  for (const std::string& f : files) {
    const fs::path src = fs::path(base_dir) / f;
    if (!fs::is_regular_file(src, ec)) { r.missing.push_back(f); continue; }
    const fs::path dst = fs::path(dest_dir) / f;
    fs::create_directories(dst.parent_path(), ec);
    fs::copy_file(src, dst, fs::copy_options::overwrite_existing, ec);
    if (ec) { r.error = "cannot copy " + f; return r; }
    r.copied.push_back(f);
    manifest << f << " " << fs::file_size(dst, ec) << "\n";
  }
  std::ofstream m((fs::path(dest_dir) / "archive_manifest.txt").string());
  m << manifest.str();
  r.ok = r.missing.empty();
  if (!r.ok) r.error = "some files are missing";
  return r;
}

// The transmittal report: the sheets in the order given, each followed by the files it needs (once each, sorted), then the number of files in the package.
inline std::string TransmittalReport(const std::vector<std::string>& sheets, const std::map<std::string, std::vector<std::string>>& dependencies) {
  std::ostringstream o;
  std::set<std::string> all;
  o << "Transmittal\n";
  for (const std::string& s : sheets) {
    o << s << "\n";
    all.insert(s);
    const auto d = dependencies.find(s);
    if (d == dependencies.end()) continue;
    const std::set<std::string> deps(d->second.begin(), d->second.end());
    for (const std::string& dep : deps) { o << "  needs " << dep << "\n"; all.insert(dep); }
  }
  o << "Files in package: " << all.size() << "\n";
  return o.str();
}

}  // namespace dino8::kernel::cad2d
