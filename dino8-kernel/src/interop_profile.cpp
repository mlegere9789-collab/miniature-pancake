#include "dino8/kernel/interop_profile.h"

#include <algorithm>
#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::interop {

namespace {

std::string Trim(const std::string& s) {
  const std::size_t a = s.find_first_not_of(" \t");
  if (a == std::string::npos) return "";
  return s.substr(a, s.find_last_not_of(" \t") - a + 1);
}

std::string Lower(const std::string& s) {
  std::string r = s;
  for (char& c : r)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return r;
}

std::string Join(const std::vector<std::string>& v) {
  std::string r;
  for (std::size_t i = 0; i < v.size(); ++i) {
    if (i > 0) r += ", ";
    r += v[i];
  }
  return r;
}

bool Fail(std::string* message, const std::string& text) {
  if (message != nullptr) *message = text;
  return false;
}

bool HasControl(const std::string& s) {
  for (char c : s) {
    const unsigned char u = static_cast<unsigned char>(c);
    if (u < 0x20 || u == 0x7f) return true;
  }
  return false;
}

std::vector<std::string> SplitLines(const std::string& text) {
  std::vector<std::string> lines;
  std::size_t start = 0;
  for (;;) {
    const std::size_t nl = text.find('\n', start);
    if (nl == std::string::npos) {
      lines.push_back(text.substr(start));
      break;
    }
    lines.push_back(text.substr(start, nl - start));
    start = nl + 1;
  }
  return lines;
}

}  // namespace

bool NormaliseValue(const OptionSpec& spec, const std::string& text, std::string* canonical, std::string* message) {
  const std::string head = spec.key + ": ";
  std::string out;
  switch (spec.type) {
    case OptionType::Bool: {
      const std::string t = Lower(Trim(text));
      if (t == "true" || t == "yes" || t == "on" || t == "1") {
        out = "true";
      } else if (t == "false" || t == "no" || t == "off" || t == "0") {
        out = "false";
      } else {
        return Fail(message, head + "not a yes-no value");
      }
      break;
    }
    case OptionType::Enum: {
      const std::string t = Lower(Trim(text));
      const auto it = std::find(spec.values.begin(), spec.values.end(), t);
      if (it == spec.values.end()) return Fail(message, head + "not one of " + Join(spec.values));
      out = *it;
      break;
    }
    case OptionType::Whole: {
      const std::string t = Trim(text);
      std::size_t i = 0;
      bool neg = false;
      if (!t.empty() && (t[0] == '+' || t[0] == '-')) {
        neg = t[0] == '-';
        ++i;
      }
      const std::size_t digits = t.size() - i;
      if (digits < 1 || digits > 18) return Fail(message, head + "not a whole number");
      long long mag = 0;
      for (; i < t.size(); ++i) {
        if (t[i] < '0' || t[i] > '9') return Fail(message, head + "not a whole number");
        mag = mag * 10 + (t[i] - '0');
      }
      const long long v = neg ? -mag : mag;
      if (v < spec.lo || v > spec.hi) return Fail(message, head + "out of range " + std::to_string(spec.lo) + ".." + std::to_string(spec.hi));
      out = std::to_string(v);
      break;
    }
    case OptionType::Text: {
      if (text.empty()) return Fail(message, head + "empty");
      if (text.size() > spec.max_len) return Fail(message, head + "longer than " + std::to_string(spec.max_len));
      if (HasControl(text)) return Fail(message, head + "contains a control character");
      if (!spec.prefix.empty() && (text.size() <= spec.prefix.size() || text.compare(0, spec.prefix.size(), spec.prefix) != 0))
        return Fail(message, head + "must start with " + spec.prefix + " and continue");
      out = text;
      break;
    }
  }
  if (canonical != nullptr) *canonical = out;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------
OptionProfile::OptionProfile(std::vector<OptionSpec> specs) : specs_(std::move(specs)) {
  for (const OptionSpec& s : specs_) values_[s.key] = s.default_text;
}

bool OptionProfile::Has(const std::string& key) const { return values_.count(key) != 0; }

bool OptionProfile::Get(const std::string& key, std::string* out) const {
  const auto it = values_.find(key);
  if (it == values_.end()) return false;
  if (out != nullptr) *out = it->second;
  return true;
}

bool OptionProfile::RulesHold(const std::map<std::string, std::string>& v, std::string* message) const {
  for (const OptionSpec& s : specs_) {
    if (s.needs_key.empty()) continue;
    if (v.at(s.key) == s.default_text) continue;
    const auto it = v.find(s.needs_key);
    const bool ok = it != v.end() && std::find(s.needs_values.begin(), s.needs_values.end(), it->second) != s.needs_values.end();
    if (!ok) return Fail(message, s.key + ": needs " + s.needs_key + " to be one of " + Join(s.needs_values));
  }
  return true;
}

bool OptionProfile::Set(const std::string& key, const std::string& text, std::string* message) {
  const OptionSpec* spec = nullptr;
  for (const OptionSpec& s : specs_) {
    if (s.key == key) spec = &s;
  }
  if (spec == nullptr) return Fail(message, key + ": unknown option");
  std::string canon;
  if (!NormaliseValue(*spec, text, &canon, message)) return false;
  std::map<std::string, std::string> next = values_;
  next[key] = canon;
  if (!RulesHold(next, message)) return false;
  if (next == values_) return true;
  undo_.push_back(values_);
  redo_.clear();
  values_ = next;
  return true;
}

bool OptionProfile::Undo() {
  if (undo_.empty()) return false;
  redo_.push_back(values_);
  values_ = undo_.back();
  undo_.pop_back();
  return true;
}

bool OptionProfile::Redo() {
  if (redo_.empty()) return false;
  undo_.push_back(values_);
  values_ = redo_.back();
  redo_.pop_back();
  return true;
}

std::string OptionProfile::ToText() const {
  std::string r;
  for (const OptionSpec& s : specs_) r += s.key + "=" + values_.at(s.key) + "\n";
  return r;
}

bool OptionProfile::FromText(const std::string& text, std::string* message) {
  std::map<std::string, std::string> next;
  for (const OptionSpec& s : specs_) next[s.key] = s.default_text;
  std::vector<std::string> seen;
  const std::vector<std::string> lines = SplitLines(text);
  for (std::size_t n = 0; n < lines.size(); ++n) {
    const std::string& line = lines[n];
    if (line.empty()) continue;
    const std::size_t eq = line.find('=');
    if (eq == std::string::npos) return Fail(message, "line " + std::to_string(n + 1) + ": no '='");
    const std::string key = line.substr(0, eq);
    const OptionSpec* spec = nullptr;
    for (const OptionSpec& s : specs_) {
      if (s.key == key) spec = &s;
    }
    if (spec == nullptr) return Fail(message, key + ": unknown option");
    if (std::find(seen.begin(), seen.end(), key) != seen.end()) return Fail(message, key + ": repeated");
    seen.push_back(key);
    std::string canon;
    if (!NormaliseValue(*spec, line.substr(eq + 1), &canon, message)) return false;
    next[key] = canon;
  }
  if (!RulesHold(next, message)) return false;
  values_ = next;
  undo_.clear();
  redo_.clear();
  return true;
}

void OptionProfile::Restore(const std::map<std::string, std::string>& values) {
  values_ = values;
}

// ---------------------------------------------------------------------------------------------------------------------------------
MappingTable::MappingTable(OptionSpec key_spec, OptionSpec value_spec) : key_spec_(std::move(key_spec)), value_spec_(std::move(value_spec)) {}

bool MappingTable::Set(const std::string& key, const std::string& value, std::string* message) {
  std::string k, v;
  if (!NormaliseValue(key_spec_, key, &k, message)) return false;
  if (k.find('=') != std::string::npos) return Fail(message, key_spec_.key + ": contains '='");
  if (!NormaliseValue(value_spec_, value, &v, message)) return false;
  const auto it = entries_.find(k);
  if (it != entries_.end() && it->second == v) return true;
  undo_.push_back(entries_);
  redo_.clear();
  entries_[k] = v;
  return true;
}

bool MappingTable::Remove(const std::string& key, std::string* message) {
  std::string k;
  if (!NormaliseValue(key_spec_, key, &k, message)) return false;
  const auto it = entries_.find(k);
  if (it == entries_.end()) return Fail(message, key_spec_.key + ": no such entry");
  undo_.push_back(entries_);
  redo_.clear();
  entries_.erase(it);
  return true;
}

bool MappingTable::Lookup(const std::string& key, std::string* value) const {
  std::string k;
  if (!NormaliseValue(key_spec_, key, &k, nullptr)) return false;
  const auto it = entries_.find(k);
  if (it == entries_.end()) return false;
  if (value != nullptr) *value = it->second;
  return true;
}

bool MappingTable::Undo() {
  if (undo_.empty()) return false;
  redo_.push_back(entries_);
  entries_ = undo_.back();
  undo_.pop_back();
  return true;
}

bool MappingTable::Redo() {
  if (redo_.empty()) return false;
  undo_.push_back(entries_);
  entries_ = redo_.back();
  redo_.pop_back();
  return true;
}

std::string MappingTable::ToText() const {
  std::string r;
  for (const auto& kv : entries_) r += kv.first + "=" + kv.second + "\n";
  return r;
}

bool MappingTable::FromText(const std::string& text, std::string* message) {
  std::map<std::string, std::string> next;
  const std::vector<std::string> lines = SplitLines(text);
  for (std::size_t n = 0; n < lines.size(); ++n) {
    const std::string& line = lines[n];
    if (line.empty()) continue;
    const std::size_t eq = line.find('=');
    if (eq == std::string::npos) return Fail(message, "line " + std::to_string(n + 1) + ": no '='");
    std::string k, v;
    if (!NormaliseValue(key_spec_, line.substr(0, eq), &k, message)) return false;
    if (!NormaliseValue(value_spec_, line.substr(eq + 1), &v, message)) return false;
    if (next.count(k) != 0) return Fail(message, key_spec_.key + ": repeated");
    next[k] = v;
  }
  entries_ = next;
  undo_.clear();
  redo_.clear();
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------
SetupList::SetupList(std::vector<OptionSpec> specs) : specs_(std::move(specs)) { setups_.emplace_back("default", OptionProfile(specs_)); }

SetupList::Snapshot SetupList::Capture() const {
  Snapshot s;
  for (const auto& e : setups_) s.emplace_back(e.first, e.second.Values());
  return s;
}

void SetupList::Apply(const Snapshot& s) {
  setups_.clear();
  for (const auto& e : s) {
    OptionProfile p(specs_);
    p.Restore(e.second);
    setups_.emplace_back(e.first, p);
  }
}

std::size_t SetupList::Find(const std::string& name) const {
  const std::string want = Lower(name);
  for (std::size_t i = 0; i < setups_.size(); ++i) {
    if (Lower(setups_[i].first) == want) return i;
  }
  return setups_.size();
}

bool SetupList::NameOk(const std::string& name, std::string* message) const {
  if (name.empty()) return Fail(message, "name: empty");
  if (name.size() > 40) return Fail(message, "name: longer than 40");
  if (HasControl(name)) return Fail(message, "name: contains a control character");
  return true;
}

bool SetupList::Add(const std::string& name, std::string* message) {
  if (!NameOk(name, message)) return false;
  if (Find(name) != setups_.size()) return Fail(message, "name: already exists");
  undo_.push_back(Capture());
  redo_.clear();
  setups_.emplace_back(name, OptionProfile(specs_));
  return true;
}

bool SetupList::Rename(const std::string& from, const std::string& to, std::string* message) {
  const std::size_t at = Find(from);
  if (at == setups_.size()) return Fail(message, "name: no such setup");
  if (!NameOk(to, message)) return false;
  const std::size_t other = Find(to);
  if (other != setups_.size() && other != at) return Fail(message, "name: already exists");
  if (setups_[at].first == to) return true;
  undo_.push_back(Capture());
  redo_.clear();
  setups_[at].first = to;
  return true;
}

bool SetupList::Delete(const std::string& name, std::string* message) {
  const std::size_t at = Find(name);
  if (at == setups_.size()) return Fail(message, "name: no such setup");
  if (setups_.size() == 1) return Fail(message, "name: the last setup cannot be deleted");
  undo_.push_back(Capture());
  redo_.clear();
  setups_.erase(setups_.begin() + static_cast<std::ptrdiff_t>(at));
  return true;
}

bool SetupList::Modify(const std::string& name, const std::string& key, const std::string& value, std::string* message) {
  const std::size_t at = Find(name);
  if (at == setups_.size()) return Fail(message, "name: no such setup");
  const Snapshot before = Capture();
  if (!setups_[at].second.Set(key, value, message)) return false;
  if (Capture() == before) return true;
  undo_.push_back(before);
  redo_.clear();
  return true;
}

bool SetupList::Get(const std::string& name, const std::string& key, std::string* out) const {
  const std::size_t at = Find(name);
  if (at == setups_.size()) return false;
  return setups_[at].second.Get(key, out);
}

std::vector<std::string> SetupList::Names() const {
  std::vector<std::string> r;
  for (const auto& e : setups_) r.push_back(e.first);
  return r;
}

bool SetupList::Undo() {
  if (undo_.empty()) return false;
  redo_.push_back(Capture());
  Apply(undo_.back());
  undo_.pop_back();
  return true;
}

bool SetupList::Redo() {
  if (redo_.empty()) return false;
  undo_.push_back(Capture());
  Apply(redo_.back());
  redo_.pop_back();
  return true;
}

}  // namespace dino8::kernel::interop
