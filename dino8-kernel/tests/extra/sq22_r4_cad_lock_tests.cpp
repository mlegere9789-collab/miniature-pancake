// SQ22 r4 repair test for the sheet set file lock of include/dino8/kernel/cad2d_text.h (row D8-AUTOCAD-SHEETSET-0012). The oracle is the file system: a lock is the file
// "<target>.lock"; it exists exactly while the lock is held; a file cannot be created in a directory that does not exist.
#include <filesystem>
#include <fstream>
#include <string>

#include "dino8/kernel/cad2d_text.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace fs = std::filesystem;
}  // namespace

// Hand sequence. Lock a (held, file exists), unlock a (not held, file gone), lock a again (works, held again), a second unlock after the release does nothing and does not remove a lock file
// that another user has taken in between (b locks after a released: a.Unlock() again must leave b's lock file alone). A lock in a directory that does not exist cannot create its file: TryLock is
// false, nothing is held, no lock shows, and a change handed to WithLock does not run.
D8_EXTRA_TEST(Sq22R4CadSheetSetLockReleaseAndUnwritableDirectory) {
  const fs::path dir = fs::temp_directory_path() / "dino8_sq22_r4_lock";
  fs::remove_all(dir);
  fs::create_directories(dir);
  const std::string dst = (dir / "set.dst").string();
  { std::ofstream(dst) << "sheet set"; }
  c2::FileLock a(dst), b(dst);
  d8test::Check(!a.held() && a.TryLock() && a.held() && fs::exists(dst + ".lock"), "lock: taken, held, lock file present");
  a.Unlock();
  d8test::Check(!a.held() && !fs::exists(dst + ".lock") && !c2::IsLocked(dst), "lock: released, not held, lock file gone");
  d8test::Check(a.TryLock() && a.held() && fs::exists(dst + ".lock"), "lock: taken again after a release");
  a.Unlock();
  d8test::Check(b.TryLock() && fs::exists(dst + ".lock"), "lock: another user takes it after the release");
  a.Unlock();  // a no longer holds anything
  d8test::Check(fs::exists(dst + ".lock") && b.held() && !a.held(), "lock: a second Unlock by the old holder leaves the new holder's lock alone");
  b.Unlock();
  const std::string nowhere = (dir / "no_such_directory" / "set.dst").string();
  c2::FileLock c(nowhere);
  d8test::Check(!c.TryLock() && !c.held() && !c2::IsLocked(nowhere) && !fs::exists(nowhere + ".lock"), "lock: no lock file can be created in a missing directory, so nothing is held");
  bool ran = false;
  d8test::Check(!c2::WithLock(nowhere, [&]() { ran = true; }) && !ran, "lock: a change is not run when the lock cannot be taken");
  fs::remove_all(dir);
}
