#include "dino8/kernel/edit_lock.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <functional>
#include <set>
#include <thread>

namespace dino8::kernel {

namespace {

bool Fail(std::string* error, const std::string& message) {
  if (error) *error = message;
  return false;
}

bool LineSafe(const std::string& s) {
  if (s.empty()) return false;
  for (char c : s) {
    if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) return false;
  }
  return true;
}

bool SameEditor(const Editor& a, const Editor& b) { return a.user == b.user && a.machine == b.machine && a.pid == b.pid; }

std::string Content(const Editor& e) { return "user=" + e.user + "\nmachine=" + e.machine + "\npid=" + std::to_string(e.pid) + "\nsince=" + std::to_string(e.since) + "\n"; }

bool ParseInteger(const std::string& s, long long& out) {
  if (s.empty()) return false;
  char* end = nullptr;
  const long long v = std::strtoll(s.c_str(), &end, 10);
  if (end == s.c_str() || *end != '\0') return false;
  out = v;
  return true;
}

// Four lines user=, machine=, pid=, since= in this order, each once, nothing else.
bool ParseLock(const std::string& text, Editor& out) {
  std::vector<std::string> lines;
  std::string cur;
  for (char c : text) {
    if (c == '\n') {
      lines.push_back(cur);
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  if (!cur.empty() || lines.size() != 4) return false;
  const char* keys[4] = {"user=", "machine=", "pid=", "since="};
  std::string v[4];
  for (int i = 0; i < 4; ++i) {
    const std::string k = keys[i];
    if (lines[static_cast<size_t>(i)].compare(0, k.size(), k) != 0) return false;
    v[i] = lines[static_cast<size_t>(i)].substr(k.size());
  }
  Editor e;
  if (!LineSafe(v[0]) || !LineSafe(v[1]) || !ParseInteger(v[2], e.pid) || !ParseInteger(v[3], e.since)) return false;
  e.user = v[0];
  e.machine = v[1];
  out = e;
  return true;
}

bool ReadLockFile(const std::string& lock, std::string& text) {
  std::ifstream in(lock, std::ios::binary);
  if (!in) return false;
  text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return true;
}

// Writes the whole content to a private file first and then links it to the lock name: the link fails when the name exists, and the lock appears with
// its full content or not at all (a reader never sees a half written lock).
bool CreateExclusive(const std::string& lock, const std::string& content) {
  static std::atomic<unsigned> counter{0};
  const std::string tmp = lock + "." + std::to_string(reinterpret_cast<uintptr_t>(&counter) & 0xFFFFFF) + "." + std::to_string(counter.fetch_add(1)) + "." +
                          std::to_string(std::hash<std::thread::id>()(std::this_thread::get_id()) & 0xFFFFFF) + ".tmp";
  std::FILE* f = std::fopen(tmp.c_str(), "wb");
  if (!f) return false;
  const bool wrote = std::fwrite(content.data(), 1, content.size(), f) == content.size();
  const bool closed = std::fclose(f) == 0;
  std::error_code ec;
  bool ok = false;
  if (wrote && closed) {
    std::filesystem::create_hard_link(tmp, lock, ec);
    ok = !ec;
  }
  std::filesystem::remove(tmp, ec);
  return ok;
}

}  // namespace

std::string LockFilePath(const std::string& file) {
  const std::filesystem::path p(file);
  return (p.parent_path() / ("." + p.filename().string() + ".d8lock")).string();
}

LockStatus InspectLock(const std::string& file, const Editor& you, long long now, long long stale_after) {
  LockStatus s;
  std::string text;
  if (!ReadLockFile(LockFilePath(file), text)) return s;  // Free
  Editor owner;
  if (!ParseLock(text, owner)) {
    s.state = LockState::Stale;
    s.corrupt = true;
    return s;
  }
  s.owner = owner;
  if (now - owner.since > stale_after) s.state = LockState::Stale;
  else s.state = SameEditor(owner, you) ? LockState::HeldByYou : LockState::HeldByOther;
  return s;
}

bool AcquireLock(const std::string& file, const Editor& you, long long now, long long stale_after, LockStatus* status, std::string* error) {
  if (!LineSafe(you.user) || !LineSafe(you.machine)) return Fail(error, "user and machine must be non-empty single lines");
  const std::string lock = LockFilePath(file);
  Editor mine = you;
  mine.since = now;
  for (int attempt = 0; attempt < 2; ++attempt) {
    if (CreateExclusive(lock, Content(mine))) {
      if (status) {
        status->state = LockState::HeldByYou;
        status->owner = mine;
        status->corrupt = false;
      }
      return true;
    }
    // Somebody holds or held it.
    const LockStatus s = InspectLock(file, you, now, stale_after);
    if (s.state == LockState::HeldByYou) {
      if (status) *status = s;
      return true;
    }
    if (s.state == LockState::HeldByOther) {
      if (status) *status = s;
      return Fail(error, "the file is held by " + s.owner.user);
    }
    if (s.state == LockState::Free) continue;  // the lock vanished between the two looks: try again
    // Stale: take over.
    std::error_code ec;
    std::filesystem::remove(lock, ec);
    if (CreateExclusive(lock, Content(mine))) {
      if (status) {
        *status = s;
        status->state = LockState::Stale;
      }
      return true;
    }
  }
  return Fail(error, "cannot write the lock file " + lock);
}

ReleaseResult ReleaseLock(const std::string& file, const Editor& you) {
  const std::string lock = LockFilePath(file);
  std::string text;
  if (!ReadLockFile(lock, text)) return ReleaseResult::NotHeld;
  Editor owner;
  if (ParseLock(text, owner) && !SameEditor(owner, you)) return ReleaseResult::NotYours;
  std::error_code ec;
  std::filesystem::remove(lock, ec);
  return ReleaseResult::Released;
}

std::string FormatUtc(long long t) {
  long long days = t / 86400;
  long long rem = t % 86400;
  if (rem < 0) {
    rem += 86400;
    --days;
  }
  // Days since 1970-01-01 to a civil date (proleptic Gregorian, era based).
  days += 719468;
  const long long era = (days >= 0 ? days : days - 146096) / 146097;
  const long long doe = days - era * 146097;
  const long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  long long y = yoe + era * 400;
  const long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const long long mp = (5 * doy + 2) / 153;
  const long long d = doy - (153 * mp + 2) / 5 + 1;
  const long long m = mp < 10 ? mp + 3 : mp - 9;
  if (m <= 2) ++y;
  char buf[48];
  std::snprintf(buf, sizeof(buf), "%04lld-%02lld-%02lldT%02lld:%02lld:%02lldZ", y, m, d, rem / 3600, (rem % 3600) / 60, rem % 60);
  return buf;
}

InUseNotice DescribeLock(const std::string& file_name, const LockStatus& status, long long now) {
  InUseNotice n;
  if (status.state != LockState::HeldByOther) {
    n.choices = {OpenChoice::Open};
    return n;
  }
  const long long minutes = (now - status.owner.since) / 60;
  n.in_use = true;
  n.banner = file_name + " is in use by " + status.owner.user + " on " + status.owner.machine + " since " + FormatUtc(status.owner.since) + " (" + std::to_string(minutes < 0 ? 0 : minutes) + " min)";
  n.choices = {OpenChoice::ReadOnly, OpenChoice::Wait, OpenChoice::Merge};
  return n;
}

MergeResult ThreeWayMerge(const Records& base, const Records& mine, const Records& theirs) {
  MergeResult r;
  std::set<std::string> keys;
  for (const auto& kv : base) keys.insert(kv.first);
  for (const auto& kv : mine) keys.insert(kv.first);
  for (const auto& kv : theirs) keys.insert(kv.first);
  for (const std::string& k : keys) {
    const auto b = base.find(k), m = mine.find(k), t = theirs.find(k);
    const bool hb = b != base.end(), hm = m != mine.end(), ht = t != theirs.end();
    const auto same = [](bool ha, const std::string& a, bool hc, const std::string& c) { return ha == hc && (!ha || a == c); };
    const std::string vb = hb ? b->second : std::string(), vm = hm ? m->second : std::string(), vt = ht ? t->second : std::string();
    bool take = false, has = false;
    std::string value;
    if (same(hm, vm, ht, vt)) {
      has = hm;
      value = vm;
      take = true;
    } else if (same(hm, vm, hb, vb)) {
      has = ht;
      value = vt;
      take = true;
    } else if (same(ht, vt, hb, vb)) {
      has = hm;
      value = vm;
      take = true;
    }
    if (take) {
      if (has) r.merged[k] = value;
    } else {
      Conflict c;
      c.key = k;
      c.in_base = hb;
      c.in_mine = hm;
      c.in_theirs = ht;
      c.base = vb;
      c.mine = vm;
      c.theirs = vt;
      r.conflicts.push_back(c);
    }
  }
  return r;
}

SaveDecision DecideSave(bool you_hold_the_lock, long long stamp_when_opened, long long stamp_on_disk) {
  return (you_hold_the_lock || stamp_when_opened == stamp_on_disk) ? SaveDecision::Save : SaveDecision::MergeFirst;
}

}  // namespace dino8::kernel
