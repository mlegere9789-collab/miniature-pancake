// SQ23 interop squad: element checkouts and their release (checkout_ledger.h).
//
// Row D8-REVIT-PAIN-0005: every unmodified checkout is released automatically on close or sync, with a prompt for the rest, so that teammates are never blocked by
// stale ownership; measured: after closing 100 sessions that made no edits no element stays checked out, and after a sync with a keep-nothing choice none remains.
// -> Sq23InteropCheckoutCloseReleasesUnmodified, Sq23InteropCheckoutPromptForModified, Sq23InteropCheckoutSync, Sq23InteropCheckoutRules, Sq23InteropCheckoutAgainstReferenceModel
//
// ORACLE. Set semantics worked out by hand for each case (which elements a user holds, which of them are modified, so which are released and which are returned
// for the prompt), and a reference model written in the test as three plain parallel vectors with linear search, driven by 3,000 random operations; the ledger
// is compared with it after every operation through its queries.
//
// Clauses: c1 100 sessions with no edits: Close releases exactly the user's elements (sorted), nothing is returned for a prompt, no element is held at the end, a
//   teammate refused before the close can borrow after it, other users' checkouts are untouched; c2 modified elements are not released by Close, are returned sorted as
//   pending, stay held and block others; Resolve(keep) releases nothing, Resolve(release) releases exactly the modified ones, of that user only; Close of a user who holds
//   nothing, and of an unknown user, returns nothing; s1 Sync(keep = false) releases everything of that user (keep-nothing: none remains), Sync(keep = true) releases the
//   unmodified and keeps the modified ones as unmodified, a second such Sync releases them, pending is empty, other users untouched; r1 borrow by another user is refused naming the
//   holder, by the same user is accepted without changing anything (a modified element stays modified), empty names are refused, MarkModified by a non-holder or on a free
//   element is refused, marking twice is fine; m1 random operations agree with the reference model.
// ============================================================================================================================================
#include <algorithm>
#include <string>
#include <vector>

#include "dino8/kernel/checkout_ledger.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using V = std::vector<std::string>;

std::string E(int i) {
  char b[16];
  std::snprintf(b, sizeof b, "elem%03d", i);
  return b;
}

unsigned Lcg(unsigned& s) { s = s * 1664525u + 1013904223u; return s >> 8; }

}  // namespace

D8_EXTRA_TEST(Sq23InteropCheckoutCloseReleasesUnmodified) {
  using d8test::Check;
  CheckoutLedger l;
  // 100 users, each holding 10 elements (user u: elements 10u .. 10u+9), none modified.
  bool borrowed = true;
  for (int u = 0; u < 100; ++u)
    for (int k = 0; k < 10; ++k)
      if (!l.Borrow(E(10 * u + k), "user" + std::to_string(u))) borrowed = false;
  Check(borrowed && l.HeldCount() == 1000, "checkout close: 100 users hold 1,000 elements");
  std::string err;
  Check(!l.Borrow(E(0), "teammate", &err) && err.find("user0") != std::string::npos, "checkout close: a teammate is refused an element of an open session, the message names the holder");
  bool exact = true, none_pending = true, others_untouched = true;
  for (int u = 0; u < 100; ++u) {
    const auto out = l.Close("user" + std::to_string(u));
    V want;
    for (int k = 0; k < 10; ++k) want.push_back(E(10 * u + k));
    if (out.released != want) exact = false;
    if (!out.pending.empty()) none_pending = false;
    if (l.HeldCount() != static_cast<size_t>(1000 - 10 * (u + 1))) others_untouched = false;
    if (u + 1 < 100 && l.HeldBy("user" + std::to_string(u + 1)).size() != 10) others_untouched = false;
  }
  Check(exact, "checkout close: each close releases exactly that user's 10 elements, sorted");
  Check(none_pending, "checkout close: no prompt is needed when nothing was modified");
  Check(others_untouched, "checkout close: each close leaves every other user's checkouts as they were (1,000 down to 0 in steps of 10)");
  Check(l.HeldCount() == 0, "checkout close: after closing 100 sessions without edits no element stays checked out");
  Check(l.Borrow(E(0), "teammate") && l.Owner(E(0)) == "teammate", "checkout close: the teammate can now borrow the element");
}

D8_EXTRA_TEST(Sq23InteropCheckoutPromptForModified) {
  using d8test::Check;
  CheckoutLedger l;
  for (const char* e : {"wall", "door", "slab", "roof", "stair", "beam"}) l.Borrow(e, "ann");
  l.Borrow("other1", "bob");
  l.Borrow("other2", "bob");
  l.MarkModified("slab", "ann");
  l.MarkModified("door", "ann");
  l.MarkModified("other1", "bob");
  Check(l.IsModified("slab") && l.IsModified("door") && !l.IsModified("wall") && l.IsModified("other1"), "checkout prompt: modified marks are set where asked");
  auto out = l.Close("ann");
  Check(out.released == (V{"beam", "roof", "stair", "wall"}), "checkout prompt: the 4 unmodified elements are released, sorted");
  Check(out.pending == (V{"door", "slab"}), "checkout prompt: the 2 modified elements are returned for the prompt, sorted");
  Check(l.HeldBy("ann") == (V{"door", "slab"}) && l.HeldBy("bob") == (V{"other1", "other2"}) && l.HeldCount() == 4, "checkout prompt: the modified ones stay held, bob's two are untouched");
  std::string err;
  Check(!l.Borrow("door", "bob", &err) && err.find("ann") != std::string::npos && l.Borrow("wall", "bob"), "checkout prompt: a held modified element blocks others, a released one does not");
  // Resolve with keep: nothing released.
  Check(l.Resolve("ann", false).empty() && l.HeldBy("ann") == (V{"door", "slab"}) && l.IsModified("door"), "checkout prompt: answering keep releases nothing and the elements stay modified");
  // Resolve with release: exactly ann's modified elements, bob's modified element stays.
  Check(l.Resolve("ann", true) == (V{"door", "slab"}) && l.HeldBy("ann").empty(), "checkout prompt: answering release frees exactly the modified elements, sorted");
  Check(l.Owner("other1") == "bob" && l.IsModified("other1") && l.Owner("door").empty() && l.Borrow("door", "bob"), "checkout prompt: bob's checkouts are untouched and a freed element can be borrowed");
  // Close of a user with nothing, or unknown.
  out = l.Close("ann");
  Check(out.released.empty() && out.pending.empty(), "checkout prompt: closing a user who holds nothing returns nothing");
  out = l.Close("nobody");
  Check(out.released.empty() && out.pending.empty() && l.HeldCount() == 4, "checkout prompt: closing an unknown user changes nothing");
  // Close is a no-op on the modified ones when called again, and a Resolve of a user with only unmodified ones releases nothing.
  l.Borrow("x", "cy");
  Check(l.Resolve("cy", true).empty() && l.Owner("x") == "cy", "checkout prompt: answering release for a user with no modified element releases nothing (Close does that for unmodified ones)");
}

D8_EXTRA_TEST(Sq23InteropCheckoutSync) {
  using d8test::Check;
  auto fill = [](CheckoutLedger& l) {
    for (const char* e : {"e1", "e2", "e3", "e4", "e5"}) l.Borrow(e, "ann");
    l.Borrow("b1", "bob");
    l.MarkModified("e2", "ann");
    l.MarkModified("e4", "ann");
    l.MarkModified("b1", "bob");
  };
  CheckoutLedger a;
  fill(a);
  auto out = a.Sync("ann", false);
  Check(out.released == (V{"e1", "e2", "e3", "e4", "e5"}) && out.pending.empty() && a.HeldBy("ann").empty(), "checkout sync: a sync that keeps nothing releases all 5, modified included; no prompt");
  Check(a.HeldCount() == 1 && a.Owner("b1") == "bob" && a.IsModified("b1"), "checkout sync: bob's modified checkout is untouched by ann's sync");
  CheckoutLedger b;
  fill(b);
  out = b.Sync("ann", true);
  Check(out.released == (V{"e1", "e3", "e5"}) && out.pending.empty(), "checkout sync: a sync that keeps modified elements releases the 3 unmodified ones");
  Check(b.HeldBy("ann") == (V{"e2", "e4"}) && !b.IsModified("e2") && !b.IsModified("e4"), "checkout sync: the 2 kept elements are still held and no longer modified (their changes are in the central model)");
  Check(b.IsModified("b1") && b.Owner("b1") == "bob", "checkout sync: bob's modified checkout keeps its mark");
  out = b.Sync("ann", true);
  Check(out.released == (V{"e2", "e4"}) && b.HeldBy("ann").empty(), "checkout sync: the next sync releases them, as they are unmodified now");
  out = b.Sync("ann", true);
  Check(out.released.empty() && out.pending.empty(), "checkout sync: syncing a user with nothing held returns nothing");
  // A sync after new edits keeps only what was edited since.
  CheckoutLedger c;
  c.Borrow("p", "ann"); c.Borrow("q", "ann"); c.MarkModified("p", "ann");
  out = c.Sync("ann", true);
  Check(out.released == V{"q"} && c.HeldBy("ann") == V{"p"} && !c.IsModified("p"), "checkout sync: of p (edited) and q (not) only q is released by the first sync");
  c.Borrow("r", "ann");
  c.MarkModified("r", "ann");
  out = c.Sync("ann", true);
  Check(out.released == V{"p"} && c.HeldBy("ann") == V{"r"} && !c.IsModified("r"), "checkout sync: at the next sync only the element edited since (r) stays held, p is released");
}

D8_EXTRA_TEST(Sq23InteropCheckoutRules) {
  using d8test::Check;
  CheckoutLedger l;
  std::string err;
  Check(l.Borrow("wall", "ann", &err) && l.Owner("wall") == "ann" && l.HeldCount() == 1, "checkout rules: a free element is borrowed");
  Check(l.Borrow("wall", "ann", &err) && l.HeldCount() == 1, "checkout rules: borrowing again by the same user is accepted and changes nothing");
  l.MarkModified("wall", "ann");
  Check(l.Borrow("wall", "ann") && l.IsModified("wall"), "checkout rules: borrowing again does not clear the modified mark");
  Check(!l.Borrow("wall", "bob", &err) && err == "\"wall\" is checked out by ann" && l.Owner("wall") == "ann", "checkout rules: another user is refused with the holder's name");
  err.clear();
  Check(!l.Borrow("", "ann", &err) && err == "the element and the user must not be empty" && l.HeldCount() == 1, "checkout rules: an empty element is refused with a message");
  err.clear();
  Check(!l.Borrow("x", "", &err) && err == "the element and the user must not be empty" && l.HeldCount() == 1 && l.Owner("x").empty(), "checkout rules: an empty user is refused with a message");
  Check(!l.Borrow("", "") && !l.Borrow("", "ann") && !l.Borrow("x", "") && l.HeldCount() == 1, "checkout rules: refusing without an error pointer works too");
  Check(!l.MarkModified("wall", "bob", &err) && err == "\"wall\" is not checked out by bob", "checkout rules: only the holder marks an element modified");
  Check(!l.MarkModified("ghost", "ann", &err) && err == "\"ghost\" is not checked out by ann" && l.HeldCount() == 1, "checkout rules: a free element cannot be marked");
  Check(l.MarkModified("wall", "ann") && l.IsModified("wall"), "checkout rules: marking twice is fine");
  Check(!l.IsModified("ghost") && l.Owner("ghost").empty() && l.HeldBy("bob").empty(), "checkout rules: queries on a free element or an unknown user are empty");
  Check(l.Borrow("a", "ann") && l.Borrow("c", "ann") && l.Borrow("b", "ann") && l.HeldBy("ann") == (V{"a", "b", "c", "wall"}), "checkout rules: HeldBy lists sorted");
}

D8_EXTRA_TEST(Sq23InteropCheckoutAgainstReferenceModel) {
  using d8test::Check;
  // Reference: parallel vectors, linear search.
  std::vector<std::string> el, who;
  std::vector<bool> mod;
  auto find = [&](const std::string& e) -> int {
    for (size_t i = 0; i < el.size(); ++i)
      if (el[i] == e) return static_cast<int>(i);
    return -1;
  };
  auto erase = [&](size_t i) { el.erase(el.begin() + static_cast<long>(i)); who.erase(who.begin() + static_cast<long>(i)); mod.erase(mod.begin() + static_cast<long>(i)); };
  CheckoutLedger l;
  unsigned s = 2024;
  const char* users[5] = {"u0", "u1", "u2", "u3", "u4"};
  int op_agree = 0, state_agree = 0, ops = 3000;
  for (int t = 0; t < ops; ++t) {
    const std::string e = E(static_cast<int>(Lcg(s) % 40));
    const std::string u = users[Lcg(s) % 5];
    const unsigned op = Lcg(s) % 10;
    bool ok_lib = true, ok_ref = true;
    V rel_lib, rel_ref;
    if (op <= 3) {  // borrow
      ok_lib = l.Borrow(e, u);
      const int i = find(e);
      if (i < 0) { el.push_back(e); who.push_back(u); mod.push_back(false); ok_ref = true; }
      else ok_ref = (who[static_cast<size_t>(i)] == u);
    } else if (op <= 5) {  // mark
      ok_lib = l.MarkModified(e, u);
      const int i = find(e);
      ok_ref = i >= 0 && who[static_cast<size_t>(i)] == u;
      if (ok_ref) mod[static_cast<size_t>(i)] = true;
    } else if (op == 6) {  // close
      const auto o = l.Close(u);
      rel_lib = o.released;
      V pend_ref;
      for (size_t i = 0; i < el.size();)
        if (who[i] == u && !mod[i]) { rel_ref.push_back(el[i]); erase(i); }
        else { if (who[i] == u) pend_ref.push_back(el[i]); ++i; }
      std::sort(rel_ref.begin(), rel_ref.end());
      std::sort(pend_ref.begin(), pend_ref.end());
      if (o.pending != pend_ref) ok_ref = false;
    } else if (op == 7 || op == 8) {  // sync
      const bool keep = op == 7;
      const auto o = l.Sync(u, keep);
      rel_lib = o.released;
      for (size_t i = 0; i < el.size();)
        if (who[i] == u && (!mod[i] || !keep)) { rel_ref.push_back(el[i]); erase(i); }
        else { if (who[i] == u) mod[i] = false; ++i; }
      std::sort(rel_ref.begin(), rel_ref.end());
      if (!o.pending.empty()) ok_ref = false;
    } else {  // resolve
      const bool release = (Lcg(s) % 2) == 0;
      rel_lib = l.Resolve(u, release);
      for (size_t i = 0; i < el.size();)
        if (who[i] == u && mod[i] && release) { rel_ref.push_back(el[i]); erase(i); }
        else ++i;
      std::sort(rel_ref.begin(), rel_ref.end());
    }
    if (ok_lib == ok_ref && rel_lib == rel_ref) ++op_agree;
    // state
    bool same = l.HeldCount() == el.size();
    for (size_t i = 0; same && i < el.size(); ++i)
      if (l.Owner(el[i]) != who[i] || l.IsModified(el[i]) != static_cast<bool>(mod[i])) same = false;
    for (const char* uu : users) {
      V want;
      for (size_t i = 0; i < el.size(); ++i)
        if (who[i] == uu) want.push_back(el[i]);
      std::sort(want.begin(), want.end());
      if (l.HeldBy(uu) != want) same = false;
    }
    if (same) ++state_agree;
  }
  Check(op_agree == ops, "checkout model: the result of each of 3,000 random operations equals the reference model's");
  Check(state_agree == ops, "checkout model: owners, modified marks and per-user lists equal the reference model's after every operation");
}
