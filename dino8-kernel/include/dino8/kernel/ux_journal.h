#pragma once

// Crash-safe saving (namespace dino8::kernel::ux): checked files, an atomic save that keeps a rolling set of earlier versions, an edit journal that
// is written as the user works, and the recovery that runs at the next start.
//
// A saved file is its content followed, right after its last byte, by one footer line "#dino8-save length=<n> crc32=<8 lower case hex digits>\n" describing the content before it
// (n bytes, CRC-32 as in IEEE 802.3 / zip). A file without a footer that matches is damaged. Earlier versions are the files "<path>.v1" (the version
// saved just before the current one) up to "<path>.v<keep>".

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::ux {

// CRC-32 of the bytes (polynomial 0xEDB88320 reflected, start and final xor 0xFFFFFFFF); the check value of "123456789" is 0xCBF43926.
std::uint32_t Crc32(const std::string& data);

std::string WithFooter(const std::string& content);
// True and the content when the text ends in a footer that matches the bytes before it exactly (length and CRC).
bool CheckFooter(const std::string& file_text, std::string& content);

// Where a simulated crash stops SafeSave, for tests of what a power loss leaves behind: while the temporary file is half written; after it is complete;
// after the earlier versions were shifted but before the new file replaced the old one.
enum class SaveCrash { None, MidTempWrite, AfterTempWrite, AfterRotate };

constexpr int kMaxKeep = 20;
// Saves `content` to `path` so that the file is always either its old version or the new one, never a mixture:
//  1. the footer text goes to "<path>.tmp" and is flushed;
//  2. if `path` holds a version that checks out, v(keep - 1) .. v1 move up one place (the oldest, v<keep>, is replaced) and the current file is copied
//     to v1 (a damaged current file is not kept as a version: the versions stay as they are);
//  3. "<path>.tmp" is renamed over `path`.
// `keep` is 0 (no versions) to 20. False for any failure, a keep outside 0..20, or when a simulated crash stopped the save (files are left as they were at
// that point).
// For MidTempWrite, `crash_bytes` is how many bytes of the new file reach the disk before the power goes (default: half of them).
bool SafeSave(const std::string& path, const std::string& content, int keep, SaveCrash crash = SaveCrash::None,
              std::size_t crash_bytes = static_cast<std::size_t>(-1));

struct Recovered {
  bool found = false;
  std::string content;
  std::string source;        // "file" or "v<k>"
};
// The newest version that checks out: the file itself, else v1, v2, ... up to v20. A leftover "<path>.tmp" is removed (it was never committed).
Recovered RecoverFile(const std::string& path);

// ---------------------------------------------------------------------------------------------------------------------------------
// The journal of the edits since the last save: "<path>" holds a header record "H <crc of the saved document>\n" and then one record per edit
// "E <length> <crc32 of the payload>\n<payload>\n". Every Append is flushed before it returns.
class EditJournal {
 public:
  explicit EditJournal(std::string path) : path_(std::move(path)) {}
  // Starts a journal for the saved document with this content (any old journal is replaced).
  bool Begin(const std::string& saved_content);
  bool Append(const std::string& payload);
  // A clean close: the journal is deleted.
  void End();
  struct Contents {
    bool exists = false;
    bool header_ok = false;
    std::uint32_t base_crc = 0;
    std::vector<std::string> entries;   // the records up to the first damaged one
    bool damaged_tail = false;          // a record was cut off or does not check out: it and everything after it are ignored
  };
  Contents Read() const;

 private:
  std::string path_;
};

struct SessionRecovery {
  bool found = false;                 // a saved document (or version) was found
  std::string base;                   // its content
  std::string source;                 // "file" or "v<k>"
  std::vector<std::string> edits;     // journal entries to replay on the base, oldest first
  bool offer = false;                 // there is something to recover: at least one journalled edit that belongs to this base
  bool journal_stale = false;         // a journal exists but was started for another document state: its edits are not applied
};
// At the next start: the newest good document and the journalled edits made after it. The edits count only if the journal's header names exactly the
// content of the document found (CRC of the content); then `offer` is true when there is at least one.
SessionRecovery RecoverSession(const std::string& doc_path, const std::string& journal_path);

}  // namespace dino8::kernel::ux
