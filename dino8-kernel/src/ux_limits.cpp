#include "dino8/kernel/ux_limits.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>

namespace dino8::kernel::ux {

const std::vector<int>& TextureSizeLimit::Choices() {
  static const std::vector<int> c = {0, 128, 256, 512, 1024, 2048, 4096, 8192, 16384};
  return c;
}

bool TextureSizeLimit::SetLimit(int px) {
  for (int c : Choices()) {
    if (c == px) { limit_ = px; return true; }
  }
  return false;
}

int TextureSizeLimit::Halvings(int width, int height) const {
  if (width < 1 || height < 1 || limit_ == 0) return 0;
  int k = 0;
  while (std::max(width, height) > limit_) {
    width = std::max(1, width / 2);
    height = std::max(1, height / 2);
    ++k;
  }
  return k;
}

std::pair<int, int> TextureSizeLimit::Capped(int width, int height) const {
  if (width < 1 || height < 1) return {0, 0};
  const int k = Halvings(width, height);
  for (int i = 0; i < k; ++i) {
    width = std::max(1, width / 2);
    height = std::max(1, height / 2);
  }
  return {width, height};
}

std::string TextureSizeLimit::ToText() const { return "texture_limit=" + std::to_string(limit_) + "\n"; }

bool TextureSizeLimit::FromText(const std::string& text, TextureSizeLimit& out) {
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    const size_t eq = line.find('=');
    if (eq == std::string::npos || line.substr(0, eq) != "texture_limit") continue;
    const std::string v = line.substr(eq + 1);
    if (v.empty() || v.size() > 6) return false;
    for (char ch : v) if (ch < '0' || ch > '9') return false;
    TextureSizeLimit t;
    if (!t.SetLimit(std::atoi(v.c_str()))) return false;
    out = t;
    return true;
  }
  return false;
}

std::uint64_t FrameBytes(int width, int height, int channels, int bytes_per_channel) {
  if (width < 1 || height < 1 || channels < 1 || bytes_per_channel < 1) return 0;
  return static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(height) * static_cast<std::uint64_t>(channels) * static_cast<std::uint64_t>(bytes_per_channel);
}

std::uint64_t FramesThatFit(std::uint64_t limit_bytes, std::uint64_t frame_bytes) { return frame_bytes == 0 ? 0 : limit_bytes / frame_bytes; }

// ---------------------------------------------------------------------------------------------------------------------------------
std::uint64_t FrameCache::Usage() const {
  std::uint64_t u = 0;
  for (const auto& e : entries_) u += e.second;
  return u;
}

void FrameCache::Trim() {
  std::uint64_t u = Usage();
  while (u > limit_ && !entries_.empty()) {
    u -= entries_.front().second;
    entries_.erase(entries_.begin());
  }
}

FrameCache::PutResult FrameCache::Put(int frame, std::uint64_t bytes) {
  if (bytes > limit_) return PutResult::TooLarge;
  PutResult r = PutResult::Stored;
  for (auto it = entries_.begin(); it != entries_.end(); ++it) {
    if (it->first == frame) { entries_.erase(it); r = PutResult::Replaced; break; }
  }
  entries_.push_back({frame, bytes});
  Trim();
  return r;
}

bool FrameCache::Get(int frame) {
  for (auto it = entries_.begin(); it != entries_.end(); ++it) {
    if (it->first == frame) {
      const auto e = *it;
      entries_.erase(it);
      entries_.push_back(e);
      return true;
    }
  }
  return false;
}

bool FrameCache::Contains(int frame) const {
  for (const auto& e : entries_) if (e.first == frame) return true;
  return false;
}

bool FrameCache::Evict(int frame) {
  for (auto it = entries_.begin(); it != entries_.end(); ++it) {
    if (it->first == frame) { entries_.erase(it); return true; }
  }
  return false;
}

void FrameCache::Clear() { entries_.clear(); }

void FrameCache::SetLimit(std::uint64_t limit_bytes) {
  limit_ = limit_bytes;
  Trim();
}

std::vector<int> FrameCache::FramesOldestFirst() const {
  std::vector<int> v;
  for (const auto& e : entries_) v.push_back(e.first);
  return v;
}

}  // namespace dino8::kernel::ux
