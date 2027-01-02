// SQ14 interop squad: one file, several editors (edit_lock.h): the exclusive lock, the in-use banner, the three-way merge and the save decision.
//
// Row D8-AUTOCAD-PAIN-0052 (other editors of the same file detected, the lock owner named, a silent overwrite blocked by merging or by an exclusive lock)
//   -> Sq14InteropEditLockExclusive, Sq14InteropEditLockMerge
// Row D8-AUTOCAD-REQ-0019 (an in-use banner naming the other editor, with the choices read-only, wait or merge)
//   -> Sq14InteropEditLockExclusive, Sq14InteropEditLockBanner
//
// ORACLE. Exclusive creation is the operating system's O_CREAT | O_EXCL guarantee: of several creators of one name exactly one succeeds (checked here with
// two threads over many rounds, the winner judged by reading the lock file). The lock file text and the staleness rule (strictly more than the limit) are
// stated in edit_lock.h and pinned byte for byte. Calendar texts are checked against proleptic Gregorian UTC dates computed with Python's datetime for the
// same epoch seconds (the literals below: 0, 86399, 1700000000 = 2023-11-14T22:13:20Z, 951782400 = 2000-02-29, 4102444800 = 2100-01-01, -1, 253402300799 ...).
// The three-way merge is the standard diff3 rule for keyed records, judged here by a separate formulation (change sets against the base: a key changes in
// "mine" or "theirs" when its value, or its presence, differs from the base; one-sided changes win, equal two-sided changes are one change, different
// two-sided changes conflict) over all 27 present / absent / value combinations.
//
// Clauses:
//  l1 lock file at <dir>/.<name>.d8lock with the four lines; an exclusive acquire; the same editor (user, machine and pid) is "you", any difference in one of
//     them is another editor; another editor's live lock blocks, names its owner, and leaves the file untouched; re-acquire keeps the original time;
//  l2 stale: strictly more than the limit before now (the limit itself is live), a future time is live, unreadable lock files (too few or many lines, wrong
//     keys, wrong order, non numeric numbers, empty or control characters, missing final line break) are stale and corrupt; a takeover reports the stale holder
//     and writes the new lock; release removes only your own lock (also a corrupt one), says NotHeld without a lock and NotYours for another editor's;
//  l3 editors without user or machine or with line breaks are refused and nothing is created; two threads racing for the lock: exactly one wins;
//  b1 FormatUtc gives ISO 8601 UTC for the examples above, before 1970 too; the banner is "<file> is in use by <user> on <machine> since <time> (<n> min)"
//     with n whole minutes (not below 0) only when another editor holds a live lock, with choices read-only, wait, merge; otherwise no banner and the choice to open;
//  m1 the merge gives the diff3 result for all 27 base / mine / theirs cases, keeps both sides' additions, drops a record both deleted, reports a record
//     deleted by one and changed by the other, leaves conflicting keys out of the merged set and describes them (presence and values on all three sides);
//  m2 the save decision: with the lock or when the stamp on disk is the one seen at opening the file is saved, else the other changes are merged first.
// ============================================================================================================================================
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include <unistd.h>

#include "dino8/kernel/edit_lock.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
namespace fs = std::filesystem;

std::string ReadAll(const std::string& p) {
  std::ifstream in(p, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

void WriteAll(const std::string& p, const std::string& s) {
  std::ofstream out(p, std::ios::binary);
  out << s;
}

std::string Dir(const char* leaf) {
  const fs::path d = fs::temp_directory_path() / (std::string("d8_sq14l_") + std::to_string(static_cast<long>(getpid())) + "_" + leaf);
  std::error_code ec;
  fs::remove_all(d, ec);
  fs::create_directories(d);
  return d.string();
}

Editor Ed(const std::string& user, const std::string& machine, long long pid, long long since = 0) {
  Editor e;
  e.user = user;
  e.machine = machine;
  e.pid = pid;
  e.since = since;
  return e;
}

std::set<std::string> Names(const std::string& dir) {
  std::set<std::string> n;
  for (const auto& e : fs::directory_iterator(dir)) n.insert(e.path().filename().string());
  return n;
}

D8_EXTRA_TEST(Sq14InteropEditLockExclusive) {
  const std::string dir = Dir("excl");
  const std::string file = dir + "/plan.dwg";
  WriteAll(file, "drawing");
  const std::string lock = dir + "/.plan.dwg.d8lock";
  d8test::Check(LockFilePath(file) == lock && LockFilePath("plan.dwg") == ".plan.dwg.d8lock" && LockFilePath("a/b/c d.dxf") == "a/b/.c d.dxf.d8lock", "edit lock: the lock file is .<name>.d8lock next to the file");
  const Editor alice = Ed("alice", "PC-1", 4242);
  const Editor bob = Ed("bob", "PC-2", 77);
  d8test::Check(InspectLock(file, alice, 1000, 600).state == LockState::Free && !fs::exists(lock), "edit lock: a file without lock is free and inspecting creates nothing");
  LockStatus st;
  std::string err;
  d8test::Check(AcquireLock(file, alice, 1000, 600, &st, &err) && st.state == LockState::HeldByYou && st.owner.user == "alice" && st.owner.since == 1000, "edit lock: the first editor takes the lock");
  d8test::Check(ReadAll(lock) == "user=alice\nmachine=PC-1\npid=4242\nsince=1000\n", "edit lock: the lock file holds user, machine, pid and time, one per line");
  const std::string original = ReadAll(lock);
  d8test::Check(Names(dir) == std::set<std::string>({"plan.dwg", ".plan.dwg.d8lock"}), "edit lock: acquiring leaves no temporary file behind, only the lock next to the file");
  // Who is who.
  const LockStatus asBob = InspectLock(file, bob, 1100, 600);
  d8test::Check(asBob.state == LockState::HeldByOther && asBob.owner.user == "alice" && asBob.owner.machine == "PC-1" && asBob.owner.pid == 4242 && asBob.owner.since == 1000 && !asBob.corrupt, "edit lock: another editor sees the lock held by alice, with her machine, pid and time");
  d8test::Check(InspectLock(file, alice, 1100, 600).state == LockState::HeldByYou && InspectLock(file, Ed("alice", "PC-9", 4242), 1100, 600).state == LockState::HeldByOther &&
                    InspectLock(file, Ed("alice", "PC-1", 4243), 1100, 600).state == LockState::HeldByOther && InspectLock(file, Ed("alicia", "PC-1", 4242), 1100, 600).state == LockState::HeldByOther,
                "edit lock: you are the editor with the same user, machine and pid; a difference in any one makes another editor");
  // Bob is blocked and the file is untouched.
  LockStatus bst;
  std::string berr;
  d8test::Check(!AcquireLock(file, bob, 1100, 600, &bst, &berr) && bst.state == LockState::HeldByOther && bst.owner.user == "alice" && berr.find("alice") != std::string::npos && ReadAll(lock) == original,
                "edit lock: a second editor cannot take a live lock, is told who holds it, and the lock file is left as it was");
  d8test::Check(!AcquireLock(file, bob, 1100, 600) && ReadAll(lock) == original && Names(dir) == std::set<std::string>({"plan.dwg", ".plan.dwg.d8lock"}), "edit lock: the status and error pointers are optional, and a refused acquire leaves no temporary file");
  // Alice again: keeps the original time.
  LockStatus again;
  d8test::Check(AcquireLock(file, alice, 1200, 600, &again) && again.state == LockState::HeldByYou && again.owner.since == 1000 && ReadAll(lock) == original, "edit lock: taking your own lock again changes nothing, the time stays 1000");
  // Staleness boundary: limit 600, since 1000.
  d8test::Check(InspectLock(file, bob, 1600, 600).state == LockState::HeldByOther && InspectLock(file, bob, 1601, 600).state == LockState::Stale && InspectLock(file, bob, 1601, 600).owner.user == "alice" && !InspectLock(file, bob, 1601, 600).corrupt,
                "edit lock: a lock exactly at the limit is live, one second more is stale and still names its holder");
  d8test::Check(InspectLock(file, alice, 1601, 600).state == LockState::Stale && InspectLock(file, bob, 999, 600).state == LockState::HeldByOther && InspectLock(file, bob, 1000, 0).state == LockState::HeldByOther && InspectLock(file, bob, 1001, 0).state == LockState::Stale,
                "edit lock: a stale lock is stale for its own holder too, a lock from the future is live, a limit of 0 means live in the same second only");
  // Takeover.
  LockStatus take;
  d8test::Check(AcquireLock(file, bob, 1601, 600, &take) && take.state == LockState::Stale && take.owner.user == "alice" && ReadAll(lock) == "user=bob\nmachine=PC-2\npid=77\nsince=1601\n", "edit lock: a stale lock is taken over, the old holder is reported and the lock now says bob");
  d8test::Check(InspectLock(file, alice, 1700, 600).state == LockState::HeldByOther && InspectLock(file, alice, 1700, 600).owner.user == "bob" && InspectLock(file, bob, 1700, 600).state == LockState::HeldByYou, "edit lock: after the takeover alice sees bob's lock");
  // Release.
  d8test::Check(Names(dir) == std::set<std::string>({"plan.dwg", ".plan.dwg.d8lock"}), "edit lock: a takeover leaves no temporary file either");
  d8test::Check(ReleaseLock(file, alice) == ReleaseResult::NotYours && fs::exists(lock) && ReadAll(lock).find("bob") != std::string::npos, "edit lock: you cannot release another editor's lock");
  d8test::Check(ReleaseLock(file, bob) == ReleaseResult::Released && !fs::exists(lock) && ReleaseLock(file, bob) == ReleaseResult::NotHeld && ReleaseLock(dir + "/other.dwg", bob) == ReleaseResult::NotHeld, "edit lock: releasing your lock removes it; releasing again or a file never locked says NotHeld");
  d8test::Check(AcquireLock(file, alice, 5000, 600) && InspectLock(file, bob, 5000, 600).state == LockState::HeldByOther && ReleaseLock(file, alice) == ReleaseResult::Released && InspectLock(file, bob, 5000, 600).state == LockState::Free, "edit lock: after a release the file is free for the next editor");

  // l2: unreadable lock files.
  const char* const corrupt[] = {"", "garbage", "user=a\nmachine=m\npid=1\n", "user=a\nmachine=m\npid=1\nsince=5\nextra=1\n", "machine=m\nuser=a\npid=1\nsince=5\n", "user=a\nmachine=m\npid=x\nsince=5\n",
                                 "user=a\nmachine=m\npid=1\nsince=\n", "user=\nmachine=m\npid=1\nsince=5\n", "user=a\nmachine=\npid=1\nsince=5\n", "user=a\nmachine=m\npid=1\nsince=5",
                                 "user=a\r\nmachine=m\r\npid=1\r\nsince=5\r\n", "user=a\nmachine=m\npid=1\nsince=5\n\n", "user=a\nmachine=m\npid=1x\nsince=5\n", "user=a\nmachine=m\npid=1\nsince=5x\n",
                                 "user=a\nmachine=m\npid=1\nsince=5\nuser=b\n", "user=a\nmachine=m\npid=1 \nsince=5\n"};
  int notStale = 0, notCorrupt = 0, notTaken = 0;
  for (const char* c : corrupt) {
    WriteAll(lock, c);
    const LockStatus s = InspectLock(file, alice, 0, 600);
    if (s.state != LockState::Stale) ++notStale;
    if (!s.corrupt) ++notCorrupt;
    LockStatus t;
    if (!AcquireLock(file, alice, 10, 600, &t) || ReadAll(lock) != "user=alice\nmachine=PC-1\npid=4242\nsince=10\n") ++notTaken;
    ReleaseLock(file, alice);
  }
  d8test::Check(notStale == 0 && notCorrupt == 0 && notTaken == 0, "edit lock: a lock file that is not exactly four lines user=, machine=, pid=, since= with sane values is stale and corrupt, and is taken over");
  WriteAll(lock, "junk");
  d8test::Check(ReleaseLock(file, bob) == ReleaseResult::Released && !fs::exists(lock), "edit lock: a corrupt lock can be released by anybody");
  // A valid lock with a negative pid and time parses (numbers are integers).
  WriteAll(lock, "user=a b\nmachine=m=n\npid=-5\nsince=-100\n");
  const LockStatus neg = InspectLock(file, Ed("a b", "m=n", -5), -50, 600);
  d8test::Check(neg.state == LockState::HeldByYou && neg.owner.pid == -5 && neg.owner.since == -100 && neg.owner.machine == "m=n", "edit lock: spaces and equals signs inside values and negative numbers are read");
  ReleaseLock(file, Ed("a b", "m=n", -5));

  // l3: refused editors.
  std::string e1, e2, e3, e4;
  d8test::Check(!AcquireLock(file, Ed("", "PC", 1), 0, 600, nullptr, &e1) && !e1.empty() && !AcquireLock(file, Ed("u", "", 1), 0, 600, nullptr, &e2) && !e2.empty() && !AcquireLock(file, Ed("u\nv", "PC", 1), 0, 600, nullptr, &e3) &&
                    !AcquireLock(file, Ed("u", "P\rC", 1), 0, 600, nullptr, &e4) && !fs::exists(lock),
                "edit lock: an editor without user or machine, or with a line break in them, is refused with a message and no lock is made");
  d8test::Check(!AcquireLock(dir + "/no_such_dir/x.dwg", alice, 0, 600, nullptr, &e1) && !e1.empty(), "edit lock: an unwritable place is refused with a message");
  // Two threads, many rounds.
  int bothOrNone = 0, wrongOwner = 0;
  for (int round = 0; round < 300; ++round) {
    const std::string f = dir + "/race" + std::to_string(round % 5) + ".dwg";
    std::atomic<bool> go{false};
    bool a = false, b = false;
    std::thread ta([&] { while (!go.load()) {} a = AcquireLock(f, alice, 100, 600); });
    std::thread tb([&] { while (!go.load()) {} b = AcquireLock(f, bob, 100, 600); });
    go = true;
    ta.join();
    tb.join();
    if (a == b) ++bothOrNone;
    const std::string text = ReadAll(LockFilePath(f));
    if (text != (a ? "user=alice\nmachine=PC-1\npid=4242\nsince=100\n" : "user=bob\nmachine=PC-2\npid=77\nsince=100\n")) ++wrongOwner;
    fs::remove(LockFilePath(f));
  }
  int leftovers = 0;
  for (const std::string& n : Names(dir)) {
    if (n.size() > 4 && n.compare(n.size() - 4, 4, ".tmp") == 0) ++leftovers;
  }
  d8test::Check(leftovers == 0, "edit lock: the races leave no temporary files");
  d8test::Check(bothOrNone == 0 && wrongOwner == 0, "edit lock: in 300 races of two threads for one lock exactly one wins and the lock file names the winner");
}

D8_EXTRA_TEST(Sq14InteropEditLockBanner) {
  struct T { long long t; const char* text; };
  const T times[] = {{0, "1970-01-01T00:00:00Z"}, {86399, "1970-01-01T23:59:59Z"}, {86400, "1970-01-02T00:00:00Z"}, {1700000000, "2023-11-14T22:13:20Z"}, {-1, "1969-12-31T23:59:59Z"}, {-86401, "1969-12-30T23:59:59Z"},
                     {951782400, "2000-02-29T00:00:00Z"}, {951868800, "2000-03-01T00:00:00Z"}, {1078012800, "2004-02-29T00:00:00Z"}, {1234567890, "2009-02-13T23:31:30Z"}, {4102444800, "2100-01-01T00:00:00Z"},
                     {253402300799, "9999-12-31T23:59:59Z"}};
  int wrong = 0;
  for (const T& x : times) {
    if (FormatUtc(x.t) != x.text) ++wrong;
  }
  d8test::Check(wrong == 0, "banner: FormatUtc gives the UTC date and time of the examples (leap days, century years, before 1970, the last second of 9999)");
  LockStatus held;
  held.state = LockState::HeldByOther;
  held.owner = Ed("alice", "PC-1", 4242, 1700000000);
  const InUseNotice n = DescribeLock("plan.dwg", held, 1700000000 + 330);
  d8test::Check(n.in_use && n.banner == "plan.dwg is in use by alice on PC-1 since 2023-11-14T22:13:20Z (5 min)", "banner: another editor's lock gives \"plan.dwg is in use by alice on PC-1 since ... (5 min)\" after 330 seconds");
  d8test::Check(n.choices == std::vector<OpenChoice>({OpenChoice::ReadOnly, OpenChoice::Wait, OpenChoice::Merge}), "banner: the choices are read-only, wait, merge, in that order");
  d8test::Check(DescribeLock("p", held, 1700000000 + 359).banner.find("(5 min)") != std::string::npos && DescribeLock("p", held, 1700000000 + 360).banner.find("(6 min)") != std::string::npos &&
                    DescribeLock("p", held, 1700000000 + 59).banner.find("(0 min)") != std::string::npos && DescribeLock("p", held, 1700000000 - 500).banner.find("(0 min)") != std::string::npos &&
                    DescribeLock("p", held, 1700000000 + 36000).banner.find("(600 min)") != std::string::npos,
                "banner: the age is whole minutes rounded down and never below 0");
  d8test::Check(DescribeLock("my file.dxf", held, 1700000000).banner.rfind("my file.dxf is in use by alice on PC-1", 0) == 0 && DescribeLock("", held, 1700000000).banner.rfind(" is in use by alice on PC-1 since ", 0) == 0,
                "banner: the file name opens the banner, whatever it is");
  int calm = 0;
  for (LockState s : {LockState::Free, LockState::HeldByYou, LockState::Stale}) {
    LockStatus x = held;
    x.state = s;
    const InUseNotice m = DescribeLock("plan.dwg", x, 1700000000 + 330);
    if (m.in_use || !m.banner.empty() || m.choices != std::vector<OpenChoice>({OpenChoice::Open})) ++calm;
  }
  d8test::Check(calm == 0, "banner: a free file, your own lock and a stale lock show no banner and offer to open");
}

D8_EXTRA_TEST(Sq14InteropEditLockMerge) {
  // m1: all 27 combinations of (base, mine, theirs) in {absent, "x", "y"}.
  const char* const vals[3] = {nullptr, "x", "y"};
  Records base, mine, theirs;
  for (int b = 0; b < 3; ++b) {
    for (int m = 0; m < 3; ++m) {
      for (int t = 0; t < 3; ++t) {
        const std::string key = "k" + std::to_string(b) + std::to_string(m) + std::to_string(t);
        if (vals[b]) base[key] = vals[b];
        if (vals[m]) mine[key] = vals[m];
        if (vals[t]) theirs[key] = vals[t];
      }
    }
  }
  const MergeResult r = ThreeWayMerge(base, mine, theirs);
  int wrong = 0;
  size_t expectedConflicts = 0;
  for (int b = 0; b < 3; ++b) {
    for (int m = 0; m < 3; ++m) {
      for (int t = 0; t < 3; ++t) {
        const std::string key = "k" + std::to_string(b) + std::to_string(m) + std::to_string(t);
        const bool changedMine = m != b, changedTheirs = t != b;  // value or presence differs from the base
        int result;                                               // 0 absent, 1 "x", 2 "y", 3 conflict
        if (!changedMine && !changedTheirs) result = b;
        else if (changedMine && !changedTheirs) result = m;
        else if (!changedMine && changedTheirs) result = t;
        else result = (m == t) ? m : 3;
        const auto it = r.merged.find(key);
        if (result == 3) {
          ++expectedConflicts;
          if (it != r.merged.end()) ++wrong;
          bool found = false;
          for (const Conflict& c : r.conflicts) {
            if (c.key != key) continue;
            found = c.in_base == (b != 0) && c.in_mine == (m != 0) && c.in_theirs == (t != 0) && c.base == (b ? vals[b] : "") && c.mine == (m ? vals[m] : "") && c.theirs == (t ? vals[t] : "");
          }
          if (!found) ++wrong;
        } else if (result == 0) {
          if (it != r.merged.end()) ++wrong;
        } else if (it == r.merged.end() || it->second != vals[result]) {
          ++wrong;
        }
      }
    }
  }
  d8test::Check(wrong == 0 && r.conflicts.size() == expectedConflicts && expectedConflicts == 6, "merge: all 27 base / mine / theirs combinations give the diff3 result (6 conflicts: base, mine and theirs all different), conflicts are described with presence and values on all sides");
  // Scenario with names.
  const Records b2 = {{"wall-1", "h=3"}, {"wall-2", "h=3"}, {"door-1", "w=0.9"}, {"note", "old"}};
  const Records m2 = {{"wall-1", "h=3.2"}, {"wall-2", "h=3"}, {"door-1", "w=0.9"}, {"note", "mine"}, {"mine-only", "1"}};      // I raised wall-1, edited note, added mine-only, deleted nothing
  const Records t2 = {{"wall-1", "h=3"}, {"door-1", "w=1.0"}, {"note", "theirs"}, {"theirs-only", "2"}};                          // they deleted wall-2, widened door-1, edited note, added theirs-only
  const MergeResult s = ThreeWayMerge(b2, m2, t2);
  d8test::Check(s.merged == Records({{"wall-1", "h=3.2"}, {"door-1", "w=1.0"}, {"mine-only", "1"}, {"theirs-only", "2"}}) && s.conflicts.size() == 1 && s.conflicts[0].key == "note" && s.conflicts[0].base == "old" &&
                    s.conflicts[0].mine == "mine" && s.conflicts[0].theirs == "theirs",
                "merge: your height change, their door change and deletion and both additions are kept; the note edited on both sides is the one conflict");
  // Deleted by one, changed by the other.
  const MergeResult d = ThreeWayMerge({{"a", "1"}}, {}, {{"a", "2"}});
  d8test::Check(d.merged.empty() && d.conflicts.size() == 1 && d.conflicts[0].key == "a" && d.conflicts[0].in_base && !d.conflicts[0].in_mine && d.conflicts[0].in_theirs, "merge: a record deleted by you and changed by them is a conflict, not silently dropped");
  const MergeResult both = ThreeWayMerge({{"a", "1"}}, {}, {});
  d8test::Check(both.merged.empty() && both.conflicts.empty(), "merge: a record both deleted is gone without conflict");
  const MergeResult same = ThreeWayMerge({{"a", "1"}}, {{"a", "2"}}, {{"a", "2"}});
  d8test::Check(same.merged == Records({{"a", "2"}}) && same.conflicts.empty(), "merge: the same change on both sides is one change");
  const MergeResult none = ThreeWayMerge({}, {}, {});
  d8test::Check(none.merged.empty() && none.conflicts.empty(), "merge: nothing merges to nothing");
  const MergeResult addDiff = ThreeWayMerge({}, {{"n", "1"}}, {{"n", "2"}});
  const MergeResult addSame = ThreeWayMerge({}, {{"n", "1"}}, {{"n", "1"}});
  d8test::Check(addDiff.merged.empty() && addDiff.conflicts.size() == 1 && !addDiff.conflicts[0].in_base && addSame.merged == Records({{"n", "1"}}) && addSame.conflicts.empty(), "merge: the same record added twice with different values conflicts, with the same value it is one record");
  // Order of conflicts follows the key order.
  const MergeResult order = ThreeWayMerge({{"b", "0"}, {"a", "0"}, {"c", "0"}}, {{"b", "1"}, {"a", "1"}, {"c", "1"}}, {{"b", "2"}, {"a", "2"}, {"c", "2"}});
  d8test::Check(order.conflicts.size() == 3 && order.conflicts[0].key == "a" && order.conflicts[1].key == "b" && order.conflicts[2].key == "c" && order.merged.empty(), "merge: conflicts come in key order");
  // m2: save decision.
  d8test::Check(DecideSave(true, 5, 5) == SaveDecision::Save && DecideSave(true, 5, 6) == SaveDecision::Save && DecideSave(false, 5, 5) == SaveDecision::Save && DecideSave(false, 5, 6) == SaveDecision::MergeFirst &&
                    DecideSave(false, 6, 5) == SaveDecision::MergeFirst && DecideSave(false, -1, -1) == SaveDecision::Save && DecideSave(false, 0, 1000000000000LL) == SaveDecision::MergeFirst,
                "save decision: with the lock or an unchanged file on disk the file is saved, otherwise the other changes are merged first");
}

}  // namespace
