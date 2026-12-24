// SQ25 repair squad r3: the CRC-32 and the footer that guard a saved file (ux_journal.h).
//
// Row: D8-SKETCHUP-CENSUS-0258 (keep previous versions when saving; a damaged file is never kept as a backup or accepted on recovery).
//
// ORACLE. CRC-32 as standardised for ZIP, PNG and Ethernet (reflected polynomial 0xEDB88320, initial value and final xor 0xFFFFFFFF), computed here bit by bit
// and checked against the published check values: "" -> 00000000, "a" -> E8B7BE43, "abc" -> 352441C2, "123456789" -> CBF43926; one 0xFF byte -> FF000000
// (the first table index used is 0). A file is its content followed by the line `#dino8-save length=<decimal byte count> crc32=<8 lower-case hex digits>`; the
// footer is accepted only when the count and the CRC both fit the content before it.
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "dino8/kernel/ux_journal.h"
#include "dino8/kernel/ux_settings.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;

std::uint32_t RefCrc(const std::string& s) {
  std::uint32_t c = 0xFFFFFFFFu;
  for (unsigned char b : s) {
    c ^= b;
    for (int k = 0; k < 8; ++k) c = (c & 1u) ? (c >> 1) ^ 0xEDB88320u : (c >> 1);
  }
  return c ^ 0xFFFFFFFFu;
}

std::string Hex(std::uint32_t v) {
  const char* digits = "0123456789abcdef";
  std::string s(8, '0');
  for (int i = 7; i >= 0; --i) {
    s[static_cast<size_t>(i)] = digits[v & 15u];
    v >>= 4;
  }
  return s;
}

std::string Footer(const std::string& body, const std::string& len, const std::string& crc) { return body + "#dino8-save length=" + len + " crc32=" + crc + "\n"; }

}  // namespace

D8_EXTRA_TEST(Sq25R3UxJournalCrcMatchesTheStandardAndTheFooterIsChecked) {
  d8test::Check(RefCrc("") == 0 && RefCrc("a") == 0xE8B7BE43u && RefCrc("abc") == 0x352441C2u && RefCrc("123456789") == 0xCBF43926u && RefCrc(std::string("\xff", 1)) == 0xFF000000u,
                "setup: the bitwise reference gives the published CRC-32 check values");
  d8test::Check(Crc32("") == 0 && Crc32("a") == 0xE8B7BE43u && Crc32("abc") == 0x352441C2u && Crc32("123456789") == 0xCBF43926u && Crc32(std::string("\xff", 1)) == 0xFF000000u,
                "Crc32 gives the published check values, including the single 0xFF byte");
  bool every_byte = true, pairs = true;
  for (int b = 0; b < 256; ++b) {
    const std::string one(1, static_cast<char>(b));
    every_byte = every_byte && Crc32(one) == RefCrc(one);
    pairs = pairs && Crc32(one + static_cast<char>(255 - b) + "z") == RefCrc(one + static_cast<char>(255 - b) + "z");
  }
  d8test::Check(every_byte && pairs, "Crc32 of every single byte, and of 256 three-byte strings, equals the bitwise reference");
  std::string longer;
  for (int i = 0; i < 1000; ++i) longer.push_back(static_cast<char>((i * 37 + 11) & 0xFF));
  d8test::Check(Crc32(longer) == RefCrc(longer), "Crc32 of a 1000-byte pattern equals the bitwise reference");

  const std::string body = "abc";
  const std::string good = Footer(body, "3", Hex(RefCrc(body)));
  d8test::Check(WithFooter(body) == good, "WithFooter writes the length and the lower-case CRC of the content");
  std::string out = "untouched";
  d8test::Check(CheckFooter(good, out) && out == body, "a footer that fits its content is accepted and the content is returned");
  d8test::Check(CheckFooter(WithFooter(""), out) && out.empty(), "the empty content has a footer too");
  const std::string with_text = std::string("line one\nline two\n") + std::string("\0\xff", 2);
  d8test::Check(CheckFooter(WithFooter(with_text), out) && out == with_text, "content with line breaks and binary bytes survives");

  struct Bad {
    const char* what;
    std::string text;
  };
  const std::string crc = Hex(RefCrc(body));
  const Bad bad[] = {{"no footer at all", body},
                     {"an empty file", ""},
                     {"no line break after the footer", "abc#dino8-save length=3 crc32=" + crc},
                     {"no crc part", "abc#dino8-save length=3\n"},
                     {"no crc part with other text", "abc#dino8-save length=3 xrc32=" + crc + "\n"},
                     {"a line break inside the footer", "abc#dino8-save length=3\n crc32=" + crc + "\n"},
                     {"an empty length", Footer(body, "", crc)},
                     {"a length with a letter", Footer(body, "3x", crc)},
                     {"a negative length", Footer(body, "-3", crc)},
                     {"a length with 16 digits (value and CRC right)", Footer(body, "0000000000000003", crc)},
                     {"a length that is too small", Footer(body, "2", crc)},
                     {"a length that is too large", Footer(body, "4", crc)},
                     {"a CRC of 7 digits", Footer(body, "3", crc.substr(1))},
                     {"a CRC of 9 digits", Footer(body, "3", "0" + crc)},
                     {"a CRC that is wrong in the last digit", Footer(body, "3", crc.substr(0, 7) + (crc[7] == '0' ? "1" : "0"))},
                     {"a CRC that is wrong in the first digit", Footer(body, "3", (crc[0] == '0' ? "1" : "0") + crc.substr(1))},
                     {"the CRC of other content", Footer(body, "3", Hex(RefCrc("abd")))}};
  for (const Bad& b : bad) {
    std::string keep = "kept";
    d8test::Check(!CheckFooter(b.text, keep) && keep == "kept", (std::string("refused, content untouched: ") + b.what).c_str());
  }
  // The footer is the LAST one: an earlier footer-looking line inside the content is part of the content.
  const std::string inner = "x#dino8-save length=9 crc32=00000000\ny";
  d8test::Check(CheckFooter(WithFooter(inner), out) && out == inner, "a footer-like line inside the content belongs to the content");
}

namespace {

std::string TempFile(const std::string& leaf) { return (std::filesystem::temp_directory_path() / ("d8_sq25_" + leaf)).string(); }

std::string Slurp(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

void Clean(const std::string& path) {
  std::error_code ec;
  for (const char* sfx : {"", ".tmp", ".v1", ".v2"}) std::filesystem::remove_all(path + sfx, ec);
}

}  // namespace

D8_EXTRA_TEST(Sq25R3UxJournalSimulatedCrashesAndBlockedTargetsStopTheSave) {
  namespace fs = std::filesystem;
  const std::string path = TempFile("crash.d8");
  Clean(path);
  d8test::Check(SafeSave(path, "one", 1) && Slurp(path) == WithFooter("one"), "a plain save writes the file with its footer");
  // A crash after the temporary file is complete: the save reports failure, the file is as it was, the complete new text waits in .tmp.
  d8test::Check(!SafeSave(path, "two", 1, SaveCrash::AfterTempWrite) && Slurp(path) == WithFooter("one") && Slurp(path + ".tmp") == WithFooter("two") && !fs::exists(path + ".v1"),
                "a crash after the temporary write fails, leaves the file alone, makes no backup yet and leaves the full new text in .tmp");
  // A crash after the earlier versions were shifted: the backup exists, the file is still the old one, .tmp holds the new text.
  d8test::Check(!SafeSave(path, "three", 1, SaveCrash::AfterRotate) && Slurp(path) == WithFooter("one") && Slurp(path + ".v1") == WithFooter("one") && Slurp(path + ".tmp") == WithFooter("three"),
                "a crash after the rotation fails, keeps the old file, has made the backup of it and leaves the new text in .tmp");
  // A crash in the middle of the temporary write: only the first bytes (half by default, or as many as asked) are there.
  const std::string full = WithFooter("four");
  d8test::Check(!SafeSave(path, "four", 1, SaveCrash::MidTempWrite) && Slurp(path + ".tmp") == full.substr(0, full.size() / 2) && Slurp(path) == WithFooter("one"),
                "a crash in the middle of the temporary write fails and leaves half of the new text");
  d8test::Check(!SafeSave(path, "four", 1, SaveCrash::MidTempWrite, 5) && Slurp(path + ".tmp") == full.substr(0, 5), "an asked-for byte count of 5 leaves exactly 5 bytes");
  d8test::Check(!SafeSave(path, "four", 1, SaveCrash::MidTempWrite, 1000) && Slurp(path + ".tmp") == full, "a byte count past the end leaves the whole text");
  d8test::Check(SafeSave(path, "five", 1) && Slurp(path) == WithFooter("five") && Slurp(path + ".v1") == WithFooter("one") && !fs::exists(path + ".tmp"), "the next ordinary save completes: the file is the new text, .v1 the one before, no .tmp");
  Clean(path);
  // A backup that cannot be written (a folder is where .v1 goes): the save fails before the new text replaces anything.
  d8test::Check(SafeSave(path, "old", 1) && Slurp(path) == WithFooter("old"), "setup: a file to be backed up");
  fs::create_directories(path + ".v1");
  d8test::Check(!SafeSave(path, "new", 1) && Slurp(path) == WithFooter("old") && fs::is_directory(path + ".v1"), "when .v1 cannot be written the save fails and the file is still the old text");
  Clean(path);
  // A target that cannot be replaced (a folder of that name): the save fails and removes its temporary file.
  fs::create_directories(path);
  d8test::Check(!SafeSave(path, "x", 0) && fs::is_directory(path) && !fs::exists(path + ".tmp"), "saving onto a folder fails, leaves the folder and no .tmp");
  Clean(path);
}

D8_EXTRA_TEST(Sq25R3UxUiScaleSetPercentReportsAcceptance) {
  UiScale u;
  d8test::Check(u.Percent() == 100 && u.SetPercent(75) && u.Percent() == 75 && u.SetPercent(300) && u.Percent() == 300 && u.SetPercent(150) && u.Percent() == 150, "75, 300 and 150 are accepted and become the scale");
  d8test::Check(!u.SetPercent(74) && !u.SetPercent(301) && !u.SetPercent(0) && !u.SetPercent(-100) && u.Percent() == 150, "74, 301, 0 and a negative number are refused and the scale stays 150");
}
