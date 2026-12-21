#pragma once

#include <map>
#include <string>
#include <vector>

namespace dino8::kernel {

// Several people editing one file: who holds it, what to tell the next person, how two saved versions are combined, and when a save has to wait for that.
//
// Lock file. The editor that opens `file` for editing writes `<dir>/.<name>.d8lock` (created with exclusive access, so of two editors that try at the same
// moment exactly one succeeds), four lines `user=`, `machine=`, `pid=`, `since=` (seconds since 1970-01-01 UTC). It removes the file when it closes. A lock
// whose `since` is more than `stale_after` seconds before `now` (strictly more), or one that cannot be read as four such lines, is stale: its holder is
// presumed gone and the next editor takes over (a takeover is not atomic among several editors that take over the same stale lock at the same moment; creating a free
// lock is, because the lock is written to a private file and linked to its name). Another editor's lock is never removed by Release.
struct Editor {
  std::string user;
  std::string machine;
  long long pid = 0;
  long long since = 0;
};

enum class LockState { Free, HeldByYou, HeldByOther, Stale };

struct LockStatus {
  LockState state = LockState::Free;
  Editor owner;           // the holder named in the lock file (HeldByYou, HeldByOther, and Stale when it could be read)
  bool corrupt = false;   // Stale because the file could not be read
};

std::string LockFilePath(const std::string& file);

// Looks at the lock; creates nothing.
LockStatus InspectLock(const std::string& file, const Editor& you, long long now, long long stale_after);

// Takes the lock. True with state HeldByYou (also when you already hold it, then `since` is left alone) or, after a takeover, with the stale holder in
// `owner` and state Stale; false with state HeldByOther and the holder in `owner` when somebody else holds a live lock, or with an error when the lock file
// cannot be written. `you` needs a non-empty user and machine without line breaks.
bool AcquireLock(const std::string& file, const Editor& you, long long now, long long stale_after, LockStatus* status = nullptr, std::string* error = nullptr);

enum class ReleaseResult { Released, NotHeld, NotYours };
ReleaseResult ReleaseLock(const std::string& file, const Editor& you);

// "2023-11-14T22:13:20Z" for 1700000000 (proleptic Gregorian calendar).
std::string FormatUtc(long long epoch_seconds);

enum class OpenChoice { Open, ReadOnly, Wait, Merge };
struct InUseNotice {
  bool in_use = false;
  std::string banner;                 // empty when not in use
  std::vector<OpenChoice> choices;    // {Open} when free, yours or stale; {ReadOnly, Wait, Merge} when another editor holds it
};
// The banner names the holder: "<name> is in use by <user> on <machine> since <UTC time> (<n> min)".
InUseNotice DescribeLock(const std::string& file_name, const LockStatus& status, long long now);

// Three-way merge of keyed records. Per key, with b, m, t the base, your and their value (absent = no such record):
// m == t takes m (both made the same change, or none); else m == b takes t (only they changed it); else t == b takes m (only you changed it); else conflict.
using Records = std::map<std::string, std::string>;
struct Conflict {
  std::string key;
  bool in_base = false, in_mine = false, in_theirs = false;
  std::string base, mine, theirs;
};
struct MergeResult {
  Records merged;                 // every key that was resolved and exists in the result; conflicting keys are not in it
  std::vector<Conflict> conflicts;
};
MergeResult ThreeWayMerge(const Records& base, const Records& mine, const Records& theirs);

// May the file be saved over what is on disk? Yes when you hold the exclusive lock, or when the file on disk is still the version you opened (equal
// stamps); otherwise the changes of the other editor must be merged first.
enum class SaveDecision { Save, MergeFirst };
SaveDecision DecideSave(bool you_hold_the_lock, long long stamp_when_opened, long long stamp_on_disk);

}  // namespace dino8::kernel
