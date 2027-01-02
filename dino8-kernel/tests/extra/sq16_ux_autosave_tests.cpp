// SQ16 ux squad: rolling, integrity-checked autosave generations (ux_journal.h: SafeSave, RecoverFile, WithFooter, CheckFooter, Crc32).
//
// Oracles, none taken from the code under test:
//  * CRC-32 (IEEE 802.3, as in zip): a bitwise reference written in this file and the published check values ("123456789" = CBF43926, "a" = E8B7BE43,
//    "The quick brown fox jumps over the lazy dog" = 414FA339, empty = 00000000);
//  * the footer text "#dino8-save length=<n> crc32=<8 hex digits>\n" is built here byte by byte from the reference CRC;
//  * every scenario lists by hand which generation each file holds after each save and after each simulated bad write.
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "dino8/kernel/ux_journal.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
namespace fs = std::filesystem;

std::uint32_t RefCrc(const std::string& s) {
  std::uint32_t c = 0xFFFFFFFFu;
  for (unsigned char b : s) {
    c ^= b;
    for (int i = 0; i < 8; ++i) c = (c & 1u) ? (c >> 1) ^ 0xEDB88320u : (c >> 1);
  }
  return ~c;
}

std::string RefHex(std::uint32_t v) {
  const char* d = "0123456789abcdef";
  std::string s(8, '0');
  for (int i = 7; i >= 0; --i) { s[static_cast<size_t>(i)] = d[v & 15u]; v >>= 4; }
  return s;
}

std::string RefFooter(const std::string& content) { return content + "#dino8-save length=" + std::to_string(content.size()) + " crc32=" + RefHex(RefCrc(content)) + "\n"; }

std::string Slurp(const std::string& p) {
  std::ifstream in(p, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}
void Put(const std::string& p, const std::string& t) {
  std::ofstream out(p, std::ios::binary | std::ios::trunc);
  out.write(t.data(), static_cast<std::streamsize>(t.size()));
}
bool Exists(const std::string& p) { std::error_code ec; return fs::exists(p, ec); }

void Clean(const std::string& p) {
  std::error_code ec;
  fs::remove(p, ec);
  fs::remove(p + ".tmp", ec);
  for (int k = 1; k <= 22; ++k) fs::remove(p + ".v" + std::to_string(k), ec);
}

// Flips one byte in the middle of a file (a bad write).
void Corrupt(const std::string& p) {
  std::string t = Slurp(p);
  if (t.empty()) return;
  t[t.size() / 3] = static_cast<char>(t[t.size() / 3] ^ 0x20);
  Put(p, t);
}

std::string V(const std::string& p, int k) { return p + ".v" + std::to_string(k); }

}  // namespace

D8_EXTRA_TEST(Sq16UxAutosaveGenerationsSurviveABadWrite) {
  // The check value and the published CRC-32 values.
  d8test::Check(RefCrc("123456789") == 0xCBF43926u && RefCrc("a") == 0xE8B7BE43u && RefCrc("The quick brown fox jumps over the lazy dog") == 0x414FA339u && RefCrc("") == 0u, "the reference CRC-32 gives the published check values");
  d8test::Check(Crc32("123456789") == 0xCBF43926u && Crc32("a") == 0xE8B7BE43u && Crc32("The quick brown fox jumps over the lazy dog") == 0x414FA339u && Crc32("") == 0u, "Crc32 gives the same published values");
  const std::string noise = std::string("\0\x01\xff\n#dino8-save", 15) + "payload with bytes 0 to 255";
  d8test::Check(Crc32(noise) == RefCrc(noise), "and agrees with the reference on a text with a zero byte and a high byte");

  // The footer.
  d8test::Check(WithFooter("hello") == RefFooter("hello") && WithFooter("") == "#dino8-save length=0 crc32=00000000\n" && WithFooter(noise) == RefFooter(noise), "the footer is the content, then #dino8-save length=<n> crc32=<8 lower case hex digits> and a newline");
  d8test::Check(RefFooter("hello").find("crc32=3610a686\n") != std::string::npos, "for hello the reference footer carries 3610a686 (the published CRC-32 of hello is 3610A686)");
  std::string got;
  d8test::Check(CheckFooter(WithFooter("hello"), got) && got == "hello" && CheckFooter(WithFooter(""), got) && got.empty() && CheckFooter(WithFooter(noise), got) && got == noise, "a footer that matches is accepted and the content comes back, also empty or with odd bytes");
  const std::string good = RefFooter("hello world");
  std::string t1 = good;
  t1[3] = 'X';                                                       // content changed
  std::string t2 = good;
  t2[t2.size() - 3] = t2[t2.size() - 3] == '0' ? '1' : '0';         // crc digit changed
  std::string t3 = good.substr(0, good.size() - 1);                  // newline missing
  std::string t4 = good + "x";                                       // trailing text
  std::string t5 = good;
  t5.replace(t5.find("length=11"), 9, "length=12");                  // wrong length
  std::string t6 = good.substr(0, good.size() / 2);                  // cut in the middle
  const std::string keep = "unchanged";
  got = keep;
  d8test::Check(!CheckFooter(t1, got) && !CheckFooter(t2, got) && !CheckFooter(t3, got) && !CheckFooter(t4, got) && !CheckFooter(t5, got) && !CheckFooter(t6, got) && !CheckFooter("", got) && !CheckFooter("no footer\n", got) && got == keep,
                "changed content, a changed digit, a missing newline, trailing text, a wrong length, a cut file and no footer are all damaged and leave the output alone");

  // Five saves with 3 generations kept.
  const std::string P = "sq16_autosave_main.d8";
  Clean(P);
  const std::string G[6] = {"", "generation one\n", "generation two\nwith a second line\n", "generation three\n", "generation four with more text than the others\n", "generation five\n"};
  bool saved = true;
  for (int i = 1; i <= 5; ++i) saved = saved && SafeSave(P, G[i], 3);
  d8test::Check(saved, "five saves with 3 versions kept succeed");
  d8test::Check(Slurp(P) == RefFooter(G[5]) && Slurp(V(P, 1)) == RefFooter(G[4]) && Slurp(V(P, 2)) == RefFooter(G[3]) && Slurp(V(P, 3)) == RefFooter(G[2]), "the file holds generation 5, v1 generation 4, v2 generation 3, v3 generation 2, each with its footer");
  d8test::Check(!Exists(V(P, 4)) && !Exists(P + ".tmp"), "generation 1 is gone (no v4) and no temporary file is left");
  Recovered r = RecoverFile(P);
  d8test::Check(r.found && r.content == G[5] && r.source == "file", "recovery takes the file itself: generation 5");

  // A bad write of the newest file: one flipped byte, then a cut file. The next older generation is recovered.
  Corrupt(P);
  r = RecoverFile(P);
  d8test::Check(r.found && r.content == G[4] && r.source == "v1", "with the file damaged by one flipped byte, recovery takes v1: generation 4");
  Put(P, RefFooter(G[5]).substr(0, RefFooter(G[5]).size() / 2));
  r = RecoverFile(P);
  d8test::Check(r.found && r.content == G[4] && r.source == "v1", "with the file cut in half the result is the same");
  Put(P, "");
  r = RecoverFile(P);
  d8test::Check(r.found && r.content == G[4] && r.source == "v1", "an empty file counts as damaged too");
  fs::remove(P);
  r = RecoverFile(P);
  d8test::Check(r.found && r.content == G[4] && r.source == "v1", "with the file gone altogether the result is the same");
  Corrupt(V(P, 1));
  r = RecoverFile(P);
  d8test::Check(r.found && r.content == G[3] && r.source == "v2", "with v1 damaged as well recovery takes v2: generation 3");
  Corrupt(V(P, 2));
  r = RecoverFile(P);
  d8test::Check(r.found && r.content == G[2] && r.source == "v3", "with v2 damaged too it takes v3: generation 2");
  Corrupt(V(P, 3));
  r = RecoverFile(P);
  d8test::Check(!r.found && r.content.empty() && r.source.empty(), "with every generation damaged nothing is found, and no content is made up");

  // A damaged current file is not kept as a version: the versions stay as they are.
  const std::string Q = "sq16_autosave_damaged.d8";
  Clean(Q);
  SafeSave(Q, G[1], 2);
  SafeSave(Q, G[2], 2);
  SafeSave(Q, G[3], 2);   // file 3, v1 = 2, v2 = 1
  d8test::Check(Slurp(Q) == RefFooter(G[3]) && Slurp(V(Q, 1)) == RefFooter(G[2]) && Slurp(V(Q, 2)) == RefFooter(G[1]), "three saves with 2 kept: file 3, v1 = 2, v2 = 1");
  Corrupt(Q);
  d8test::Check(SafeSave(Q, G[4], 2), "saving over a damaged file works");
  d8test::Check(Slurp(Q) == RefFooter(G[4]) && Slurp(V(Q, 1)) == RefFooter(G[2]) && Slurp(V(Q, 2)) == RefFooter(G[1]), "the damaged file is not copied to v1: file 4, v1 still 2, v2 still 1");
  Clean(Q);

  // Simulated power loss at each step: the file is always the old version, never a mixture.
  const std::string C = "sq16_autosave_crash.d8";
  Clean(C);
  SafeSave(C, G[1], 2);
  SafeSave(C, G[2], 2);
  const SaveCrash crashes[3] = {SaveCrash::MidTempWrite, SaveCrash::AfterTempWrite, SaveCrash::AfterRotate};
  const char* names[3] = {"in the middle of writing the temporary file", "after the temporary file is complete", "after the older versions were shifted"};
  for (int i = 0; i < 3; ++i) {
    d8test::Check(!SafeSave(C, G[3], 2, crashes[i]), (std::string("a save stopped ") + names[i] + " reports failure").c_str());
    const Recovered rc = RecoverFile(C);
    d8test::Check(rc.found && rc.content == G[2] && rc.source == "file" && Slurp(C) == RefFooter(G[2]), (std::string("stopped ") + names[i] + ", the file is still generation 2 and is recovered as it was").c_str());
    d8test::Check(!Exists(C + ".tmp"), (std::string("stopped ") + names[i] + ", recovery removes the unfinished temporary file").c_str());
  }
  // A half-written temporary file with a chosen number of bytes: the file is still the old one whatever the count.
  bool all_old = true;
  for (size_t n : {size_t(0), size_t(1), size_t(10), RefFooter(G[3]).size() - 1}) {
    SafeSave(C, G[3], 2, SaveCrash::MidTempWrite, n);
    const Recovered rc = RecoverFile(C);
    all_old = all_old && rc.found && rc.content == G[2] && rc.source == "file";
  }
  d8test::Check(all_old, "with 0, 1, 10 or all but one byte of the new file written the old file is still the one recovered");
  d8test::Check(SafeSave(C, G[3], 2) && Slurp(C) == RefFooter(G[3]), "a normal save afterwards works: file 3");
  Clean(C);

  // The number of versions kept.
  const std::string K = "sq16_autosave_keep.d8";
  Clean(K);
  d8test::Check(SafeSave(K, G[1], 0) && SafeSave(K, G[2], 0) && Slurp(K) == RefFooter(G[2]) && !Exists(V(K, 1)), "with 0 versions kept there is only the file");
  Clean(K);
  SafeSave(K, G[1], 1);
  SafeSave(K, G[2], 1);
  SafeSave(K, G[3], 1);
  d8test::Check(Slurp(K) == RefFooter(G[3]) && Slurp(V(K, 1)) == RefFooter(G[2]) && !Exists(V(K, 2)), "with 1 version kept: file 3 and v1 = 2 only");
  Clean(K);
  SafeSave(K, G[1], 2);
  d8test::Check(!SafeSave(K, G[2], 21) && !SafeSave(K, G[2], -1) && Slurp(K) == RefFooter(G[1]) && !Exists(V(K, 1)) && !Exists(K + ".tmp"), "21 or -1 versions are refused and nothing changes");
  Clean(K);
  bool twenty = true;
  for (int i = 1; i <= 25; ++i) twenty = twenty && SafeSave(K, "generation " + std::to_string(i) + "\n", 20);
  bool chain = twenty && Slurp(K) == RefFooter("generation 25\n");
  for (int k = 1; k <= 20; ++k) chain = chain && Slurp(V(K, k)) == RefFooter("generation " + std::to_string(25 - k) + "\n");
  d8test::Check(chain && !Exists(V(K, 21)), "with 20 versions kept, 25 saves leave generation 25 in the file and 24 down to 5 in v1 to v20 (no v21)");
  Recovered rk = RecoverFile(K);
  d8test::Check(rk.found && rk.content == "generation 25\n" && rk.source == "file", "and the newest is recovered");
  for (int k = 0; k <= 19; ++k) { if (k == 0) Corrupt(K); else Corrupt(V(K, k)); }
  rk = RecoverFile(K);
  d8test::Check(rk.found && rk.content == "generation 5\n" && rk.source == "v20", "with the file and v1 to v19 damaged the 20th version (generation 5) is recovered");
  Clean(K);

  // Contents with odd bytes, a footer-like line inside, and empty content survive.
  const std::string E = "sq16_autosave_odd.d8";
  Clean(E);
  const std::string fake = "line\n#dino8-save length=3 crc32=00000000\nmore\n";
  d8test::Check(SafeSave(E, fake, 1) && Slurp(E) == RefFooter(fake), "content that holds a footer-like line is saved with its real footer after it");
  Recovered re = RecoverFile(E);
  d8test::Check(re.found && re.content == fake && re.source == "file", "and comes back whole");
  d8test::Check(SafeSave(E, noise, 1) && RecoverFile(E).content == noise && SafeSave(E, "", 1) && Slurp(E) == "#dino8-save length=0 crc32=00000000\n", "bytes 0 and 255 survive; empty content is a footer of length 0 and crc 00000000");
  re = RecoverFile(E);
  d8test::Check(re.found && re.content.empty() && re.source == "file", "an empty document is recovered as found, with no content");
  // A file whose footer names a wrong length or a wrong CRC is not trusted.
  Put(E, "abc#dino8-save length=3 crc32=00000000\n");
  re = RecoverFile(E);
  d8test::Check(re.found && re.source == "v1" && re.content == noise, "a footer with a wrong CRC makes the file damaged: recovery goes to v1 (the earlier generation)");
  Put(E, "abc" + std::string("#dino8-save length=4 crc32=") + RefHex(RefCrc("abc")) + "\n");
  re = RecoverFile(E);
  d8test::Check(re.found && re.source == "v1", "a footer with the right CRC but the wrong length is damaged too");
  Clean(E);
  Clean(P);
}
