#include "dino8/kernel/checkout_ledger.h"

namespace dino8::kernel {

bool CheckoutLedger::Borrow(const std::string& element, const std::string& user, std::string* error) {
  if (element.empty() || user.empty()) {
    if (error) *error = "the element and the user must not be empty";
    return false;
  }
  const auto it = held_.find(element);
  if (it == held_.end()) {
    held_[element].user = user;
    return true;
  }
  if (it->second.user == user) return true;
  if (error) *error = "\"" + element + "\" is checked out by " + it->second.user;
  return false;
}

bool CheckoutLedger::MarkModified(const std::string& element, const std::string& user, std::string* error) {
  const auto it = held_.find(element);
  if (it == held_.end() || it->second.user != user) {
    if (error) *error = "\"" + element + "\" is not checked out by " + user;
    return false;
  }
  it->second.modified = true;
  return true;
}

CheckoutLedger::Outcome CheckoutLedger::Close(const std::string& user) {
  Outcome out;
  for (auto it = held_.begin(); it != held_.end();) {
    if (it->second.user != user) {
      ++it;
    } else if (!it->second.modified) {
      out.released.push_back(it->first);
      it = held_.erase(it);
    } else {
      out.pending.push_back(it->first);
      ++it;
    }
  }
  return out;
}

CheckoutLedger::Outcome CheckoutLedger::Sync(const std::string& user, bool keep) {
  Outcome out;
  for (auto it = held_.begin(); it != held_.end();) {
    if (it->second.user != user) {
      ++it;
    } else if (!it->second.modified || !keep) {
      out.released.push_back(it->first);
      it = held_.erase(it);
    } else {
      it->second.modified = false;
      ++it;
    }
  }
  return out;
}

std::vector<std::string> CheckoutLedger::Resolve(const std::string& user, bool release) {
  std::vector<std::string> released;
  for (auto it = held_.begin(); it != held_.end();) {
    if (it->second.user == user && it->second.modified && release) {
      released.push_back(it->first);
      it = held_.erase(it);
    } else {
      ++it;
    }
  }
  return released;
}

std::string CheckoutLedger::Owner(const std::string& element) const {
  const auto it = held_.find(element);
  return it == held_.end() ? std::string() : it->second.user;
}

bool CheckoutLedger::IsModified(const std::string& element) const {
  const auto it = held_.find(element);
  return it != held_.end() && it->second.modified;
}

std::vector<std::string> CheckoutLedger::HeldBy(const std::string& user) const {
  std::vector<std::string> v;
  for (const auto& kv : held_)
    if (kv.second.user == user) v.push_back(kv.first);
  return v;
}

}  // namespace dino8::kernel
