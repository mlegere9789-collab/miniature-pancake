#pragma once

#include <map>
#include <string>
#include <vector>

namespace dino8::kernel {

// Element checkouts in a shared (workshared) model: who holds which element, and the release of checkouts that nobody needs any more, so that teammates are never
// blocked by stale ownership.
//
// An element is held by at most one user. A holder has either not touched the element (unmodified) or has changed it (modified, set by MarkModified).
//   Borrow       the element is free, or already held by the same user (nothing changes); held by another user it is refused and the message names the holder.
//   MarkModified only the holder may mark a held element modified.
//   Close        ends a user's session: every unmodified checkout of that user is released at once, without asking; the modified ones are not touched and are returned
//                as `pending` (sorted by element name): they need an answer from the user (see Resolve).
//   Sync         synchronises a user's work with the central model: every unmodified checkout of that user is released at once; for the modified ones `keep` decides:
//                keep = false releases them too (their changes are in the central model now), keep = true keeps them checked out, no longer modified (their changes are
//                in the central model). `released` lists what was released (sorted); `pending` is always empty.
//   Resolve      the answer to the prompt of Close for the user's still held, modified elements: release = true releases all of them, false keeps all of them.
// Other users' checkouts are never touched by Close, Sync or Resolve.
class CheckoutLedger {
 public:
  bool Borrow(const std::string& element, const std::string& user, std::string* error = nullptr);
  bool MarkModified(const std::string& element, const std::string& user, std::string* error = nullptr);

  struct Outcome {
    std::vector<std::string> released;
    std::vector<std::string> pending;
  };
  Outcome Close(const std::string& user);
  Outcome Sync(const std::string& user, bool keep);
  std::vector<std::string> Resolve(const std::string& user, bool release);  // returns what was released

  std::string Owner(const std::string& element) const;        // empty when free
  bool IsModified(const std::string& element) const;
  std::vector<std::string> HeldBy(const std::string& user) const;  // sorted
  size_t HeldCount() const { return held_.size(); }

 private:
  struct Hold {
    std::string user;
    bool modified = false;
  };
  std::map<std::string, Hold> held_;
};

}  // namespace dino8::kernel
