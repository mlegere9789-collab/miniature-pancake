#include "dino8/kernel/ux_journal.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace dino8::kernel::ux {

namespace {

namespace fs = std::filesystem;

std::string Hex8(std::uint32_t v) {
  char buf[16];
  std::snprintf(buf, sizeof buf, "%08x", static_cast<unsigned>(v));
  return buf;
}

bool ReadAll(const std::string& path, std::string& out) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  std::ostringstream ss;
  ss << in.rdbuf();
  out = ss.str();
  return true;
}

bool WriteAll(const std::string& path, const std::string& text) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  if (!out) return false;
  out.write(text.data(), static_cast<std::streamsize>(text.size()));
  out.flush();
  return static_cast<bool>(out);
}

std::string Version(const std::string& path, int k) { return path + ".v" + std::to_string(k); }

bool ReadChecked(const std::string& path, std::string& content) {
  std::string text;
  return ReadAll(path, text) && CheckFooter(text, content);
}

}  // namespace

std::uint32_t Crc32(const std::string& data) {
  static const std::array<std::uint32_t, 256> table = [] {
    std::array<std::uint32_t, 256> t{};
    std::uint32_t i = 0;
    for (std::uint32_t& entry : t) {
      std::uint32_t c = i++;
      for (int k = 0; k < 8; ++k) c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
      entry = c;
    }
    return t;
  }();
  std::uint32_t c = 0xFFFFFFFFu;
  for (unsigned char b : data) c = table[(c ^ b) & 0xFFu] ^ (c >> 8);
  return c ^ 0xFFFFFFFFu;
}

std::string WithFooter(const std::string& content) {
  return content + "#dino8-save length=" + std::to_string(content.size()) + " crc32=" + Hex8(Crc32(content)) + "\n";
}

bool CheckFooter(const std::string& text, std::string& content) {
  const std::string head = "#dino8-save length=";
  const size_t start = text.rfind(head);
  if (start == std::string::npos || text.back() != '\n') return false;
  const std::string footer = text.substr(start, text.size() - 1 - start);
  if (footer.find('\n') != std::string::npos) return false;
  const size_t sp = footer.find(" crc32=", head.size());
  if (sp == std::string::npos) return false;
  const std::string len_text = footer.substr(head.size(), sp - head.size());
  const std::string crc_text = footer.substr(sp + 7);
  if (len_text.empty() || len_text.size() > 15 || crc_text.size() != 8) return false;
  for (char c : len_text) if (c < '0' || c > '9') return false;
  const std::string body = text.substr(0, start);
  if (std::stoull(len_text) != body.size()) return false;
  if (crc_text != Hex8(Crc32(body))) return false;
  content = body;
  return true;
}

bool SafeSave(const std::string& path, const std::string& content, int keep, SaveCrash crash, std::size_t crash_bytes) {
  if (keep < 0 || keep > kMaxKeep) return false;
  const std::string tmp = path + ".tmp";
  const std::string full = WithFooter(content);
  if (crash == SaveCrash::MidTempWrite) {
    WriteAll(tmp, full.substr(0, crash_bytes == static_cast<std::size_t>(-1) ? full.size() / 2 : std::min(crash_bytes, full.size())));
    return false;
  }
  if (!WriteAll(tmp, full)) return false;
  if (crash == SaveCrash::AfterTempWrite) return false;
  std::error_code ec;
  std::string current;
  if (keep > 0 && fs::exists(path, ec) && ReadChecked(path, current)) {
    for (int k = keep; k >= 2; --k) {
      if (fs::exists(Version(path, k - 1), ec)) fs::rename(Version(path, k - 1), Version(path, k), ec);
      if (ec) return false;
    }
    if (!WriteAll(Version(path, 1), WithFooter(current))) return false;
  }
  if (crash == SaveCrash::AfterRotate) return false;
  fs::rename(tmp, path, ec);
  if (ec) {
    fs::remove(tmp, ec);
    return false;
  }
  return true;
}

Recovered RecoverFile(const std::string& path) {
  Recovered r;
  std::error_code ec;
  fs::remove(path + ".tmp", ec);
  if (ReadChecked(path, r.content)) {
    r.found = true;
    r.source = "file";
    return r;
  }
  for (int k = 1; k <= kMaxKeep; ++k) {
    if (ReadChecked(Version(path, k), r.content)) {
      r.found = true;
      r.source = "v" + std::to_string(k);
      return r;
    }
  }
  return {};
}

// ---------------------------------------------------------------------------------------------------------------------------------
bool EditJournal::Begin(const std::string& saved_content) { return WriteAll(path_, "H " + Hex8(Crc32(saved_content)) + "\n"); }

bool EditJournal::Append(const std::string& payload) {
  std::ofstream out(path_, std::ios::binary | std::ios::app);
  if (!out) return false;
  out << "E " << payload.size() << " " << Hex8(Crc32(payload)) << "\n";
  out.write(payload.data(), static_cast<std::streamsize>(payload.size()));
  out << "\n";
  out.flush();
  return static_cast<bool>(out);
}

void EditJournal::End() {
  std::error_code ec;
  fs::remove(path_, ec);
}

EditJournal::Contents EditJournal::Read() const {
  Contents c;
  std::string text;
  if (!ReadAll(path_, text)) return c;
  c.exists = true;
  // Header: "H xxxxxxxx\n".
  if (text.size() < 11 || text.compare(0, 2, "H ") != 0 || text[10] != '\n') return c;
  char* end = nullptr;
  const std::string hx = text.substr(2, 8);
  const unsigned long v = std::strtoul(hx.c_str(), &end, 16);
  if (*end != '\0') return c;
  c.header_ok = true;
  c.base_crc = static_cast<std::uint32_t>(v);
  size_t pos = 11;
  while (pos < text.size()) {
    const size_t nl = text.find('\n', pos);
    if (nl == std::string::npos || text.compare(pos, 2, "E ") != 0) { c.damaged_tail = true; break; }
    std::istringstream head(text.substr(pos + 2, nl - pos - 2));
    std::string len_text, crc_text;
    head >> len_text >> crc_text;
    if (len_text.empty() || len_text.size() > 12 || crc_text.size() != 8) { c.damaged_tail = true; break; }
    bool digits = true;
    for (char ch : len_text) digits = digits && ch >= '0' && ch <= '9';
    if (!digits) { c.damaged_tail = true; break; }
    const size_t len = static_cast<size_t>(std::stoull(len_text));
    if (nl + 1 + len + 1 > text.size() || text[nl + 1 + len] != '\n') { c.damaged_tail = true; break; }
    const std::string payload = text.substr(nl + 1, len);
    if (Hex8(Crc32(payload)) != crc_text) { c.damaged_tail = true; break; }
    c.entries.push_back(payload);
    pos = nl + 1 + len + 1;
  }
  return c;
}

SessionRecovery RecoverSession(const std::string& doc_path, const std::string& journal_path) {
  SessionRecovery s;
  const Recovered r = RecoverFile(doc_path);
  s.found = r.found;
  s.base = r.content;
  s.source = r.source;
  const EditJournal::Contents j = EditJournal(journal_path).Read();
  if (!j.exists || !j.header_ok) return s;
  if (!r.found || j.base_crc != Crc32(r.content)) {
    s.journal_stale = true;
    return s;
  }
  s.edits = j.entries;
  s.offer = !s.edits.empty();
  return s;
}

}  // namespace dino8::kernel::ux
