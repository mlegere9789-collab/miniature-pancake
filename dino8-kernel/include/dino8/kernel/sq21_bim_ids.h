// SQ21 bim: element IDs (header only, standard library only).
#pragma once

#include <cstdio>
#include <string>

namespace dino8 {
namespace kernel {
namespace sq21 {

// ---------------------------------------------------------------------------------------------------------------------------
// Element IDs. An ID is free text. The number inside it is the last run of digits; placing the next element takes the current ID and
// moves on to the ID with that number increased by one (zero padding kept: 009 -> 010, 99 -> 100, any length). An ID without a digit
// stays as it is. Alongside the ID every element gets a permanent unique identifier that is never reused, a duplicate of an element keeps
// the ID and gets a new unique identifier, and nothing prevents two elements from holding the same ID.
inline std::string IncrementLastNumber(const std::string& id) {
  size_t end = id.size();
  while (end > 0 && !(id[end - 1] >= '0' && id[end - 1] <= '9')) --end;
  if (end == 0) return id;  // no digit
  std::string out = id;
  size_t i = end;
  while (i > 0 && out.at(i - 1) >= '0' && out.at(i - 1) <= '9') {
    --i;
    if (out[i] == '9') out[i] = '0';
    else {
      ++out[i];
      return out;
    }
  }
  out.insert(i, "1");  // every digit was 9: the number grows by one digit
  return out;
}
struct PlacedElement {
  std::string id, uid;
};
class IdAllocator {
 public:
  bool SetNext(const std::string& id) {
    if (id.empty()) return false;
    next_ = id;
    return true;
  }
  const std::string& Next() const { return next_; }
  PlacedElement Place() {
    PlacedElement e{next_, NewUid()};
    next_ = IncrementLastNumber(next_);
    return e;
  }
  PlacedElement Duplicate(const PlacedElement& e) const { return {e.id, NewUid()}; }

 private:
  std::string NewUid() const {
    char buf[40];
    std::snprintf(buf, sizeof buf, "UID-%08llu", static_cast<unsigned long long>(++uid_counter_));
    return buf;
  }
  std::string next_ = "1";
  mutable unsigned long long uid_counter_ = 0;
};

}  // namespace sq21
}  // namespace kernel
}  // namespace dino8
