#pragma once

// Resource-limit settings as pure logic (namespace dino8::kernel::ux):
//  * TextureSizeLimit: a cap on the size viewport textures are held at;
//  * FrameCache: a memory-limited cache of rendered frames with least-recently-used eviction.

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::ux {

// ---------------------------------------------------------------------------------------------------------------------------------
class TextureSizeLimit {
 public:
  // The offered caps in pixels of the longer side: 0 means no cap, then 128, 256, ... 16384 (powers of two). Default: no cap.
  static const std::vector<int>& Choices();
  bool SetLimit(int px);                 // one of Choices(); anything else refused (false, unchanged)
  int Limit() const { return limit_; }
  // The size a width x height texture is held at: both sides halved (each rounded down, never below 1 pixel) as many times as it takes for the
  // longer side to be at most the cap. A texture already within the cap, or any texture with no cap, keeps its size. Sizes below 1 give {0, 0}.
  std::pair<int, int> Capped(int width, int height) const;
  int Halvings(int width, int height) const;   // how many times the sides were halved
  std::string ToText() const;            // "texture_limit=1024"
  static bool FromText(const std::string& text, TextureSizeLimit& out);   // false (out unchanged) if missing or not one of the choices

 private:
  int limit_ = 0;
};

// Bytes of a decoded frame: width x height x channels x bytes per channel (0 if any is not positive).
std::uint64_t FrameBytes(int width, int height, int channels, int bytes_per_channel);
// How many frames of `frame_bytes` fit in `limit_bytes` (0 for a frame size of 0).
std::uint64_t FramesThatFit(std::uint64_t limit_bytes, std::uint64_t frame_bytes);

// ---------------------------------------------------------------------------------------------------------------------------------
class FrameCache {
 public:
  enum class PutResult { Stored, Replaced, TooLarge };
  explicit FrameCache(std::uint64_t limit_bytes) : limit_(limit_bytes) {}
  // Caches a frame of `bytes`: it becomes the most recently used entry; a cached entry of the same frame is replaced (Replaced). The least
  // recently used entries are dropped until the total fits the limit. A frame bigger than the whole limit is refused (TooLarge) and nothing changes.
  PutResult Put(int frame, std::uint64_t bytes);
  bool Get(int frame);                   // true if cached; the entry becomes the most recently used
  bool Contains(int frame) const;        // does not change the order
  bool Evict(int frame);                 // drops one entry; false if it is not cached
  void Clear();
  // Changing the limit applies at once: the least recently used entries are dropped until the total fits.
  void SetLimit(std::uint64_t limit_bytes);
  std::uint64_t Limit() const { return limit_; }
  std::uint64_t Usage() const;           // bytes of all cached frames; never above Limit()
  size_t Count() const { return entries_.size(); }
  std::vector<int> FramesOldestFirst() const;   // least recently used first

 private:
  void Trim();
  std::vector<std::pair<int, std::uint64_t>> entries_;   // least recently used first
  std::uint64_t limit_;
};

}  // namespace dino8::kernel::ux
