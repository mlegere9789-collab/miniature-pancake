#include "dino8/kernel/ux_search.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace dino8::kernel::ux {

namespace {

std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::string Trim(const std::string& s) {
  size_t b = 0, e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

bool HasAllWords(const std::string& text_lower, const std::vector<std::string>& words) {
  for (const std::string& w : words) if (text_lower.find(w) == std::string::npos) return false;
  return true;
}

}  // namespace

bool EventFilter::Matches(const DocumentEvent& e) const {
  if (!kinds.empty() && kinds.count(e.kind) == 0) return false;
  if (!object_ids.empty() && object_ids.count(e.object_id) == 0) return false;
  if (!layers.empty() && layers.count(e.layer) == 0) return false;
  if (!types.empty() && types.count(e.type) == 0) return false;
  return true;
}

bool EventHub::Subscribe(int node, const EventFilter& filter) {
  if (node < 0) return false;
  for (Sub& s : subs_) {
    if (s.node == node) { s.filter = filter; return true; }
  }
  subs_.push_back({node, filter, 0});
  return true;
}

bool EventHub::Unsubscribe(int node) {
  for (auto it = subs_.begin(); it != subs_.end(); ++it) {
    if (it->node == node) { subs_.erase(it); return true; }
  }
  return false;
}

bool EventHub::IsSubscribed(int node) const {
  for (const Sub& s : subs_) if (s.node == node) return true;
  return false;
}

std::vector<int> EventHub::Publish(const DocumentEvent& e) {
  ++published_;
  std::vector<int> told;
  for (Sub& s : subs_) {
    if (!s.filter.Matches(e)) continue;
    ++s.recomputes;
    ++total_;
    told.push_back(s.node);
  }
  return told;
}

long long EventHub::Recomputes(int node) const {
  for (const Sub& s : subs_) if (s.node == node) return s.recomputes;
  return 0;
}

// ---------------------------------------------------------------------------------------------------------------------------------
bool ToolSearch::Add(const ToolEntry& e) {
  const std::string name = Trim(e.name);
  if (name.empty()) return false;
  for (const ToolEntry& x : entries_) if (Lower(x.name) == Lower(name)) return false;
  ToolEntry copy = e;
  copy.name = name;
  entries_.push_back(copy);
  return true;
}

std::vector<ToolHit> ToolSearch::Search(const std::string& query, size_t limit) const {
  std::vector<ToolHit> out;
  const std::string q = Lower(Trim(query));
  if (q.empty()) return out;
  std::vector<std::string> words;
  std::istringstream in(q);
  std::string w;
  while (in >> w) words.push_back(w);
  struct Ranked { int field; int sub; std::string name_lower; size_t order; ToolHit hit; };
  std::vector<Ranked> ranked;
  for (size_t i = 0; i < entries_.size(); ++i) {
    const ToolEntry& e = entries_[i];
    int field = -1, sub = 0;
    const std::string name_lower = Lower(e.name);
    if (HasAllWords(name_lower, words)) {
      field = 0;
      sub = name_lower == q ? 0 : (name_lower.compare(0, q.size(), q) == 0 ? 1 : 2);
    }
    if (field < 0) for (const std::string& s : e.synonyms) if (HasAllWords(Lower(s), words)) { field = 1; break; }
    if (field < 0) for (const std::string& s : e.phrases) if (HasAllWords(Lower(s), words)) { field = 2; break; }
    if (field < 0 && HasAllWords(Lower(e.description), words)) field = 3;
    if (field < 0) continue;
    ranked.push_back({field, sub, name_lower, i, {e.name, e.tab + " > " + e.panel, field}});
  }
  std::stable_sort(ranked.begin(), ranked.end(), [](const Ranked& a, const Ranked& b) {
    if (a.field != b.field) return a.field < b.field;
    if (a.sub != b.sub) return a.sub < b.sub;
    if (a.name_lower != b.name_lower) return a.name_lower < b.name_lower;
    return a.order < b.order;
  });
  for (const Ranked& r : ranked) {
    if (limit > 0 && out.size() >= limit) break;
    out.push_back(r.hit);
  }
  return out;
}

}  // namespace dino8::kernel::ux
