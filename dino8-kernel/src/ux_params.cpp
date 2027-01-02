#include "dino8/kernel/ux_params.h"

#include <algorithm>
#include <cctype>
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

std::string OneLine(std::string s) {
  for (char& c : s) if (c == '\n' || c == '\r') c = ' ';
  return s;
}

}  // namespace

ParameterLayout::ParameterLayout() { groups_.push_back(kDefaultGroup); }

int ParameterLayout::FindParam(const std::string& name) const {
  const std::string k = Lower(Trim(name));
  for (size_t i = 0; i < params_.size(); ++i) if (Lower(params_[i].name) == k) return static_cast<int>(i);
  return -1;
}

int ParameterLayout::FindGroup(const std::string& name) const {
  const std::string k = Lower(Trim(name));
  for (size_t i = 0; i < groups_.size(); ++i) if (Lower(groups_[i]) == k) return static_cast<int>(i);
  return -1;
}

bool ParameterLayout::AddGroup(const std::string& name) {
  const std::string n = OneLine(Trim(name));
  if (n.empty() || n.find('|') != std::string::npos || FindGroup(n) >= 0) return false;
  groups_.push_back(n);
  return true;
}

bool ParameterLayout::MoveGroup(const std::string& name, int index) {
  const int g = FindGroup(name);
  if (g < 0 || index < 0 || index >= static_cast<int>(groups_.size())) return false;
  const std::string n = groups_[g];
  groups_.erase(groups_.begin() + g);
  groups_.insert(groups_.begin() + index, n);
  return true;
}

bool ParameterLayout::RemoveGroup(const std::string& name) {
  const int g = FindGroup(name);
  if (g < 0 || Lower(groups_[g]) == Lower(kDefaultGroup)) return false;
  const std::string gone = groups_[g];
  // Parameters of the removed group go behind the ones already in the default group: move them to the end of the list, keeping their order.
  std::vector<Param> keep, moved;
  for (const Param& p : params_) (p.group == gone ? moved : keep).push_back(p);
  for (Param& p : moved) p.group = kDefaultGroup;
  keep.insert(keep.end(), moved.begin(), moved.end());
  params_ = keep;
  groups_.erase(groups_.begin() + g);
  return true;
}

std::vector<std::string> ParameterLayout::Groups() const { return groups_; }

bool ParameterLayout::AddParameter(const std::string& name, const std::string& group) {
  const std::string n = OneLine(Trim(name));
  const int g = FindGroup(group);
  if (n.empty() || n.find('|') != std::string::npos || g < 0 || FindParam(n) >= 0) return false;
  Param p;
  p.name = n;
  p.group = groups_[g];
  params_.push_back(p);
  return true;
}

bool ParameterLayout::SetGroup(const std::string& name, const std::string& group) {
  const int i = FindParam(name), g = FindGroup(group);
  if (i < 0 || g < 0) return false;
  Param p = params_[i];
  p.group = groups_[g];
  params_.erase(params_.begin() + i);
  params_.push_back(p);
  return true;
}

bool ParameterLayout::SetHidden(const std::string& name, bool hidden) {
  const int i = FindParam(name);
  if (i < 0) return false;
  params_[i].hidden = hidden;
  return true;
}

bool ParameterLayout::SetPinned(const std::string& name, bool pinned) {
  const int i = FindParam(name);
  if (i < 0) return false;
  params_[i].pinned = pinned;
  return true;
}

bool ParameterLayout::SetHelp(const std::string& name, const std::string& text) {
  const int i = FindParam(name);
  if (i < 0) return false;
  params_[i].help = OneLine(text);
  return true;
}

std::string ParameterLayout::Help(const std::string& name) const {
  const int i = FindParam(name);
  return i < 0 ? std::string() : params_[i].help;
}

bool ParameterLayout::MoveParameter(const std::string& name, int index) {
  const int i = FindParam(name);
  if (i < 0) return false;
  const std::string g = params_[i].group;
  std::vector<int> slots;   // positions in params_ of this group's parameters, in order
  for (size_t k = 0; k < params_.size(); ++k) if (params_[k].group == g) slots.push_back(static_cast<int>(k));
  if (index < 0 || index >= static_cast<int>(slots.size())) return false;
  std::vector<Param> mine;
  for (int s : slots) mine.push_back(params_[s]);
  const auto at = std::find_if(mine.begin(), mine.end(), [&](const Param& p) { return Lower(p.name) == Lower(Trim(name)); });
  const Param moving = *at;
  mine.erase(at);
  mine.insert(mine.begin() + index, moving);
  for (size_t k = 0; k < slots.size(); ++k) params_[slots[k]] = mine[k];
  return true;
}

bool ParameterLayout::SortGroup(const std::string& group, bool ascending) {
  const int g = FindGroup(group);
  if (g < 0) return false;
  std::vector<int> slots;
  for (size_t k = 0; k < params_.size(); ++k) if (params_[k].group == groups_[g]) slots.push_back(static_cast<int>(k));
  std::vector<Param> mine;
  for (int s : slots) mine.push_back(params_[s]);
  std::stable_sort(mine.begin(), mine.end(), [&](const Param& a, const Param& b) {
    return ascending ? Lower(a.name) < Lower(b.name) : Lower(a.name) > Lower(b.name);
  });
  for (size_t k = 0; k < slots.size(); ++k) params_[slots[k]] = mine[k];
  return true;
}

std::vector<ParameterLayout::Row> ParameterLayout::Display(bool show_hidden, const std::vector<std::string>* only) const {
  std::vector<Row> out;
  for (const std::string& g : groups_) {
    for (int pass = 0; pass < 2; ++pass) {   // pass 0: pinned, pass 1: the rest
      for (const Param& p : params_) {
        if (p.group != g || p.pinned != (pass == 0)) continue;
        if (p.hidden && !show_hidden) continue;
        if (only) {
          bool listed = false;
          for (const std::string& o : *only) if (Lower(Trim(o)) == Lower(p.name)) listed = true;
          if (!listed) continue;
        }
        out.push_back({g, p.name, p.pinned, p.help});
      }
    }
  }
  return out;
}

std::string ParameterLayout::ToText() const {
  std::string out;
  for (const std::string& g : groups_) out += "group=" + g + "\n";
  for (const std::string& g : groups_) {
    for (const Param& p : params_) {
      if (p.group != g) continue;
      out += "param=" + p.name + "|" + p.group + "|" + (p.hidden ? "1" : "0") + "|" + (p.pinned ? "1" : "0") + "|" + p.help + "\n";
    }
  }
  return out;
}

bool ParameterLayout::FromText(const std::string& text, ParameterLayout& out) {
  ParameterLayout r;
  r.groups_.clear();
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty()) continue;
    if (line.rfind("group=", 0) == 0) {
      const std::string n = line.substr(6);
      if (Trim(n).empty() || n != Trim(n) || n.find('|') != std::string::npos || r.FindGroup(n) >= 0) return false;
      r.groups_.push_back(n);
    } else if (line.rfind("param=", 0) == 0) {
      std::vector<std::string> f;
      size_t pos = 6;
      for (int i = 0; i < 4; ++i) {
        const size_t bar = line.find('|', pos);
        if (bar == std::string::npos) return false;
        f.push_back(line.substr(pos, bar - pos));
        pos = bar + 1;
      }
      f.push_back(line.substr(pos));
      if ((f[2] != "0" && f[2] != "1") || (f[3] != "0" && f[3] != "1")) return false;
      const int g = r.FindGroup(f[1]);
      if (f[0].empty() || f[0] != Trim(f[0]) || g < 0 || r.FindParam(f[0]) >= 0) return false;
      Param p;
      p.name = f[0];
      p.group = r.groups_[g];
      p.hidden = f[2] == "1";
      p.pinned = f[3] == "1";
      p.help = f[4];
      r.params_.push_back(p);
    } else {
      return false;
    }
  }
  if (r.FindGroup(kDefaultGroup) < 0) return false;
  out = r;
  return true;
}

}  // namespace dino8::kernel::ux
