#include "dino8/kernel/file_naming.h"

#include <algorithm>
#include <filesystem>
#include <set>

namespace dino8::kernel {

namespace {

bool Fail(std::string* error, const std::string& message) {
  if (error) *error = message;
  return false;
}

bool CharAllowed(const NameField& f, char c) {
  if (c >= 'A' && c <= 'Z') return f.upper;
  if (c >= 'a' && c <= 'z') return f.lower;
  if (c >= '0' && c <= '9') return f.digits;
  return false;
}

std::string Padded(long n, size_t width) {
  std::string s = std::to_string(n);
  if (s.size() < width) s.insert(0, width - s.size(), '0');
  return s;
}

}  // namespace

NamingStandard Iso19650Standard() {
  NamingStandard s;
  NameField project{"project", 2, 6, true, false, true, {}};
  NameField originator{"originator", 3, 6, true, false, true, {}};
  NameField volume{"volume", 2, 2, true, false, true, {}};
  NameField level{"level", 2, 2, true, false, true, {}};
  NameField type{"type", 2, 2, true, false, true, {}};
  NameField role{"role", 1, 2, true, false, false, {}};
  NameField number{"number", 4, 4, false, false, true, {}};
  s.fields = {project, originator, volume, level, type, role, number};
  return s;
}

bool ValidateStandard(const NamingStandard& s, std::string* error) {
  if (s.fields.empty()) return Fail(error, "a standard needs at least one field");
  if (s.separator == '.' || s.separator == '/' || s.separator == '\\' || s.separator == '\0' || static_cast<unsigned char>(s.separator) < 0x20) return Fail(error, "separator cannot be used in a file name");
  std::set<std::string> keys;
  for (const NameField& f : s.fields) {
    if (f.key.empty() || !keys.insert(f.key).second) return Fail(error, "field keys must be non-empty and unique");
    if (f.min_len < 1 || f.max_len < f.min_len) return Fail(error, "field " + f.key + ": length range is empty");
    if (!f.upper && !f.lower && !f.digits) return Fail(error, "field " + f.key + " allows no characters");
    for (const std::string& c : f.codes) {
      if (!ValidateFieldValue(NameField{f.key, f.min_len, f.max_len, f.upper, f.lower, f.digits, {}}, c)) return Fail(error, "field " + f.key + ": code " + c + " does not fit the field");
    }
  }
  return true;
}

bool ValidateFieldValue(const NameField& f, const std::string& v, std::string* error) {
  if (v.size() < f.min_len || v.size() > f.max_len) return Fail(error, f.key + ": length " + std::to_string(v.size()) + " is outside " + std::to_string(f.min_len) + ".." + std::to_string(f.max_len));
  for (char c : v) {
    if (!CharAllowed(f, c)) return Fail(error, f.key + ": character '" + std::string(1, c) + "' is not allowed");
  }
  if (!f.codes.empty() && std::find(f.codes.begin(), f.codes.end(), v) == f.codes.end()) return Fail(error, f.key + ": " + v + " is not one of the codes");
  return true;
}

bool BuildName(const NamingStandard& s, const std::map<std::string, std::string>& values, const std::string& extension, std::string& out, std::string* error) {
  if (!ValidateStandard(s, error)) return false;
  if (!extension.empty() && (extension[0] != '.' || extension.find_first_of("/\\") != std::string::npos || extension.find('.', 1) != std::string::npos)) return Fail(error, "the extension must be one dot and a name without dots or slashes");
  std::string name;
  for (size_t i = 0; i < s.fields.size(); ++i) {
    const auto it = values.find(s.fields[i].key);
    if (it == values.end()) return Fail(error, "no value for " + s.fields[i].key);
    if (!ValidateFieldValue(s.fields[i], it->second, error)) return false;
    if (i != 0) name.push_back(s.separator);
    name += it->second;
  }
  out = name + extension;
  return true;
}

bool ParseName(const NamingStandard& s, const std::string& file_name, std::map<std::string, std::string>& values, std::string& extension, std::string* error) {
  if (!ValidateStandard(s, error)) return false;
  const size_t dot = file_name.rfind('.');
  const std::string stem = dot == std::string::npos ? file_name : file_name.substr(0, dot);
  const std::string ext = dot == std::string::npos ? std::string() : file_name.substr(dot);
  std::vector<std::string> parts;
  std::string cur;
  for (char c : stem) {
    if (c == s.separator) {
      parts.push_back(cur);
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  parts.push_back(cur);
  if (parts.size() != s.fields.size()) return Fail(error, "the name has " + std::to_string(parts.size()) + " parts, the standard has " + std::to_string(s.fields.size()));
  std::map<std::string, std::string> v;
  for (size_t i = 0; i < parts.size(); ++i) {
    if (!ValidateFieldValue(s.fields[i], parts[i], error)) return false;
    v[s.fields[i].key] = parts[i];
  }
  values = std::move(v);
  extension = ext;
  return true;
}

bool ApplyNamingToFolder(const NamingStandard& s, const std::string& folder, const std::map<std::string, std::string>& common, const std::string& counter_key, long first, bool recursive, bool dry_run, FolderReport& report) {
  namespace fs = std::filesystem;
  report = FolderReport();
  if (!ValidateStandard(s, &report.error)) return false;
  const NameField* counter = nullptr;
  for (const NameField& f : s.fields) {
    if (f.key == counter_key) counter = &f;
  }
  if (!counter || counter->upper || counter->lower || !counter->digits || !counter->codes.empty()) {
    report.error = "the counter field must exist and take digits only";
    return false;
  }
  if (first < 0) {
    report.error = "the first number must not be negative";
    return false;
  }
  std::map<std::string, std::string> values = common;
  for (const NameField& f : s.fields) {
    if (f.key == counter_key) continue;
    const auto it = values.find(f.key);
    if (it == values.end()) {
      report.error = "no value for " + f.key;
      return false;
    }
    if (!ValidateFieldValue(f, it->second, &report.error)) return false;
  }
  std::error_code ec;
  if (!fs::is_directory(folder, ec)) {
    report.error = "not a folder: " + folder;
    return false;
  }
  std::vector<fs::path> dirs = {fs::path(folder)};
  if (recursive) {
    for (fs::recursive_directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
      if (it->is_directory(ec)) dirs.push_back(it->path());
    }
  }
  std::sort(dirs.begin(), dirs.end());
  for (const fs::path& dir : dirs) {
    std::vector<std::string> names;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
      if (it->is_regular_file(ec)) names.push_back(it->path().filename().string());
    }
    std::sort(names.begin(), names.end());
    std::set<std::string> present(names.begin(), names.end());
    std::vector<std::string> todo;
    for (const std::string& n : names) {
      std::map<std::string, std::string> v;
      std::string ext;
      if (ParseName(s, n, v, ext)) report.kept.push_back((dir / n).string());
      else todo.push_back(n);
    }
    long next = first;
    for (const std::string& n : todo) {
      const size_t dot = n.rfind('.');
      const std::string ext = dot == std::string::npos ? std::string() : n.substr(dot);
      std::string target;
      for (;;) {
        values[counter_key] = Padded(next, counter->min_len);
        if (!ValidateFieldValue(*counter, values[counter_key], nullptr)) {
          report.error = "the number " + std::to_string(next) + " does not fit the field " + counter_key;
          return false;
        }
        if (!BuildName(s, values, ext, target, &report.error)) return false;
        ++next;
        if (present.count(target) == 0) break;
      }
      present.insert(target);
      if (!dry_run) {
        fs::rename(dir / n, dir / target, ec);
        if (ec) {
          report.error = "cannot rename " + (dir / n).string() + ": " + ec.message();
          return false;
        }
      }
      report.renamed.push_back({(dir / n).string(), (dir / target).string()});
    }
  }
  return true;
}

}  // namespace dino8::kernel
