#include "dino8/kernel/ux_command.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace dino8::kernel::ux {

namespace {

std::string Trim(const std::string& s) {
  size_t b = 0, e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

bool OneWord(const std::string& s) {
  if (s.empty()) return false;
  for (char c : s) if (std::isspace(static_cast<unsigned char>(c))) return false;
  return true;
}

}  // namespace

bool AliasTable::Define(const std::string& alias_in, const std::string& command_in) {
  const std::string alias = Trim(alias_in), command = Trim(command_in);
  if (!OneWord(alias) || !OneWord(command) || alias.find_first_of("=;#") != std::string::npos) return false;
  const std::string key = Lower(alias);
  auto it = std::lower_bound(entries_.begin(), entries_.end(), key, [](const auto& e, const std::string& k) { return e.first < k; });
  if (it != entries_.end() && it->first == key) it->second = command;
  else entries_.insert(it, {key, command});
  return true;
}

bool AliasTable::Remove(const std::string& alias) {
  const std::string key = Lower(Trim(alias));
  auto it = std::lower_bound(entries_.begin(), entries_.end(), key, [](const auto& e, const std::string& k) { return e.first < k; });
  if (it == entries_.end() || it->first != key) return false;
  entries_.erase(it);
  return true;
}

bool AliasTable::IsAlias(const std::string& word) const {
  const std::string key = Lower(word);
  return std::any_of(entries_.begin(), entries_.end(), [&](const auto& e) { return e.first == key; });
}

std::string AliasTable::Resolve(const std::string& word) const {
  const std::string key = Lower(word);
  for (const auto& e : entries_) if (e.first == key) return e.second;
  return word;
}

AliasTable::Report AliasTable::Load(const std::string& text) {
  Report rep;
  std::istringstream in(text);
  std::string line;
  int n = 0;
  while (std::getline(in, line)) {
    ++n;
    const std::string t = Trim(line);
    if (t.empty() || t[0] == ';' || t[0] == '#') continue;
    const size_t eq = t.find('=');
    if (eq == std::string::npos) { rep.bad_lines.push_back(n); continue; }
    const std::string alias = Trim(t.substr(0, eq)), command = Trim(t.substr(eq + 1));
    const bool existed = IsAlias(alias);
    if (!Define(alias, command)) { rep.bad_lines.push_back(n); continue; }
    if (existed) ++rep.replaced; else ++rep.defined;
  }
  return rep;
}

bool AliasTable::LoadFile(const std::string& path, Report& report) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  std::stringstream ss;
  ss << f.rdbuf();
  report = Load(ss.str());
  return true;
}

std::string AliasTable::ToText() const {
  std::string out;
  for (const auto& e : entries_) out += e.first + " = " + e.second + "\n";
  return out;
}

bool AliasTable::SaveFile(const std::string& path) const {
  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  if (!f) return false;
  f << ToText();
  return static_cast<bool>(f);
}

std::string CommandLine::Enter(const std::string& typed) {
  if (running_) return {};
  const std::string t = Trim(typed);
  std::string command;
  if (t.empty()) {
    if (last_command_.empty()) return {};
    command = last_command_;
  } else {
    const auto word_end = std::find_if(t.begin(), t.end(), [](char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; });
    const std::string word(t.begin(), word_end);
    command = aliases_ ? aliases_->Resolve(word) : word;
    last_command_ = command;
  }
  last_echo_ = std::string(kPrompt) + command;
  return command;
}

}  // namespace dino8::kernel::ux
