// SQ15 outscape: export tests for the Register rows D8-ENSCAPE-EXPORT-0003 (file naming from view name and time stamp), -0019 (never overwrite without
// asking), -0015 (camera and time in the image metadata, PNG), -0017 (sRGB tag, PNG), D8-ENSCAPE-VIDEO-0008 (frame rates), -0009 (video sizes) and
// D8-ENSCAPE-QUALITY-0023 (tiles stitched without seams). Functions under test: dino8/kernel/outscape_export.h.
// Oracles: the PNG specification (chunk layout, CRC-32 with the table-driven form written in this test, the sRGB, gAMA, cHRM and tEXt chunks and the values of
// section 11.3.3.5 for an sRGB image, the CRC-32 check value 0xCBF43926 of "123456789" and the IEND chunk CRC 0xAE426082), a PNG parser written in this test that
// reads the chunks of the bytes the function returns, calendar weekdays known independently, names worked by hand, and the whole-image render of an analytic image.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_export.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
std::string S(double v) { char b[64]; std::snprintf(b, sizeof b, "%g", v); return b; }

// CRC-32 (PNG annex D), table driven.
uint32_t RefCrc(const std::vector<uint8_t>& d) {
  static uint32_t table[256];
  static bool init = false;
  if (!init) {
    for (uint32_t n = 0; n < 256; ++n) {
      uint32_t c = n;
      for (int k = 0; k < 8; ++k) c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
      table[n] = c;
    }
    init = true;
  }
  uint32_t c = 0xFFFFFFFFu;
  for (uint8_t b : d) c = table[(c ^ b) & 0xFFu] ^ (c >> 8);
  return c ^ 0xFFFFFFFFu;
}
void Put32(std::vector<uint8_t>& v, uint32_t x) { for (int s = 24; s >= 0; s -= 8) v.push_back(static_cast<uint8_t>(x >> s)); }
void Chunk(std::vector<uint8_t>& png, const std::string& type, const std::vector<uint8_t>& body) {
  Put32(png, static_cast<uint32_t>(body.size()));
  std::vector<uint8_t> in(type.begin(), type.end());
  in.insert(in.end(), body.begin(), body.end());
  png.insert(png.end(), in.begin(), in.end());
  Put32(png, RefCrc(in));
}
// A 1 x 1 RGB PNG written by hand: IHDR, one IDAT with a stored-block zlib stream holding the scanline (filter 0, r g b), IEND.
std::vector<uint8_t> TinyPng(uint8_t r, uint8_t g, uint8_t b) {
  std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
  std::vector<uint8_t> ihdr;
  Put32(ihdr, 1); Put32(ihdr, 1);
  ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});
  Chunk(png, "IHDR", ihdr);
  const uint32_t a = 1 + 0 + r + g + b;  // Adler-32 sums of the bytes 0, r, g, b
  uint32_t s1 = 1, s2 = 0;
  for (uint8_t x : {uint8_t{0}, r, g, b}) { s1 = (s1 + x) % 65521; s2 = (s2 + s1) % 65521; }
  (void)a;
  std::vector<uint8_t> z = {0x78, 0x01, 0x01, 0x04, 0x00, 0xFB, 0xFF, 0, r, g, b};
  Put32(z, (s2 << 16) | s1);
  Chunk(png, "IDAT", z);
  Chunk(png, "IEND", {});
  return png;
}
struct ParsedChunk { std::string type; std::vector<uint8_t> data; bool crcOk; };
// Reads the chunks of a PNG; false when the signature is wrong or a chunk runs past the end.
bool ParsePng(const std::vector<uint8_t>& png, std::vector<ParsedChunk>* out) {
  static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
  if (png.size() < 8 || !std::equal(sig, sig + 8, png.begin())) return false;
  size_t at = 8;
  while (at + 12 <= png.size()) {
    const uint32_t len = (uint32_t(png[at]) << 24) | (uint32_t(png[at + 1]) << 16) | (uint32_t(png[at + 2]) << 8) | png[at + 3];
    if (at + 12 + len > png.size()) return false;
    ParsedChunk c;
    c.type.assign(png.begin() + at + 4, png.begin() + at + 8);
    c.data.assign(png.begin() + at + 8, png.begin() + at + 8 + len);
    std::vector<uint8_t> in(png.begin() + at + 4, png.begin() + at + 8 + len);
    const size_t p = at + 8 + len;
    const uint32_t stored = (uint32_t(png[p]) << 24) | (uint32_t(png[p + 1]) << 16) | (uint32_t(png[p + 2]) << 8) | png[p + 3];
    c.crcOk = stored == RefCrc(in);
    out->push_back(c);
    at += 12 + len;
  }
  return at == png.size();
}
uint32_t Be32(const std::vector<uint8_t>& d, size_t at) { return (uint32_t(d[at]) << 24) | (uint32_t(d[at + 1]) << 16) | (uint32_t(d[at + 2]) << 8) | d[at + 3]; }


// The ways the PNG tagging refuses or walks a file; shared by the two PNG tests (the tagging code is the same). Uses no colour-space chunk of its own.
void CheckPngRefusals(const std::vector<uint8_t>& in) {
  os::PngMetadata meta;
  meta.srgb = false;
  meta.text = {{"Title", "x"}};
  std::vector<uint8_t> again;
  std::string err;
  err.clear();
  Chk(!os::PngAddMetadata(std::vector<uint8_t>{1, 2, 3}, meta, &again, &err) && err == "not a PNG file", "bytes that are not a PNG are refused with a message");
  err.clear();
  Chk(!os::PngAddMetadata(std::vector<uint8_t>(in.begin(), in.begin() + 20), meta, &again, &err) && err == "not a PNG file", "a truncated header is refused");
  std::vector<uint8_t> wrongFirst(in);
  wrongFirst[12] = 'X';
  err.clear();
  Chk(!os::PngAddMetadata(wrongFirst, meta, &again, &err) && err.find("IHDR") != std::string::npos, "a PNG whose first chunk is not IHDR is refused");
  std::vector<uint8_t> wrongLen(in);
  wrongLen[11] = 12;
  err.clear();
  Chk(!os::PngAddMetadata(wrongLen, meta, &again, &err) && err.find("IHDR") != std::string::npos, "an IHDR of the wrong length is refused");
  // a zero-length sRGB chunk as the very last chunk (12 bytes) is found too
  std::vector<uint8_t> tail(in.begin(), in.end() - 12);
  Chunk(tail, "sRGB", {});
  err.clear();
  Chk(!os::PngAddMetadata(tail, meta, &again, &err) && err.find("sRGB") != std::string::npos, "a final empty sRGB chunk is found");
  std::vector<uint8_t> tailP(in.begin(), in.end() - 12);
  Chunk(tailP, "iCCP", {});
  err.clear();
  Chk(!os::PngAddMetadata(tailP, meta, &again, &err) && err.find("ICC") != std::string::npos, "a final empty iCCP chunk is found");
  // other chunks, also with a name that ends like sRGB or iCCP, and long ones (length bytes beyond the lowest), are walked over and kept
  std::vector<uint8_t> rich(in.begin(), in.begin() + 33);
  Chunk(rich, "teXB", {1, 2, 3});
  Chunk(rich, "teXP", {4});
  Chunk(rich, "sRGX", {});
  Chunk(rich, "iCCX", {});
  Chunk(rich, "prvT", std::vector<uint8_t>(65797, 7));
  Chunk(rich, "prvU", std::vector<uint8_t>(300, 9));
  rich.insert(rich.end(), in.begin() + 33, in.end());
  std::vector<uint8_t> richOut;
  Chk(os::PngAddMetadata(rich, meta, &richOut, &err), "an image with other chunks of any length and similar names is accepted");
  std::vector<ParsedChunk> rc;
  Chk(ParsePng(richOut, &rc) && rc.size() == 10 && rc[1].type == "tEXt" && rc[2].type == "teXB" && rc[6].data.size() == 65797 && rc[7].data.size() == 300, "and they are kept in place after the new chunks");
}
}  // namespace

// EXPORT-0003. Clauses: the name is the view name, an underscore, the time stamp YYYYMMDD-HHMMSS and the extension of the format: "Living Room" at
// 2026-12-21 14:05:09 as PNG is "Living_Room_20261221-140509.png"; JPEG gives .jpg, TGA .tga, EXR .exr; the stamp is zero padded (2026-01-02 03:04:05 is
// 20260102-030405); characters outside letters, digits, '.', '-' and '_' become '_' (a/b\c:d*e?f"g<h>i|j gives a_b_c_d_e_f_g_h_i_j, so no path separators
// reach the name), leading dots are dropped ("..hidden" gives hidden), an empty or only-dots name gives "view", and the bytes of a non-ASCII name are kept;
// the same view a second later and another view at the same second give other names (so earlier files are not overwritten by later ones).
D8_EXTRA_TEST(Sq15OutscapeExportNameCarriesViewNameAndTimeStamp) {
  const os::ExportTime t{2026, 12, 21, 14, 5, 9};
  Chk(os::ExportFileName("Living Room", t, os::ImageFormat::Png) == "Living_Room_20261221-140509.png", "Living Room as PNG");
  Chk(os::ExportFileName("Living Room", t, os::ImageFormat::Jpeg) == "Living_Room_20261221-140509.jpg", "JPEG extension");
  Chk(os::ExportFileName("Living Room", t, os::ImageFormat::Tga) == "Living_Room_20261221-140509.tga", "TGA extension");
  Chk(os::ExportFileName("Living Room", t, os::ImageFormat::Exr) == "Living_Room_20261221-140509.exr", "EXR extension");
  Chk(os::ExportFileName("A", os::ExportTime{2026, 1, 2, 3, 4, 5}, os::ImageFormat::Png) == "A_20260102-030405.png", "the stamp is zero padded");
  Chk(os::ExportFileName("A", os::ExportTime{1999, 12, 31, 23, 59, 59}, os::ImageFormat::Png) == "A_19991231-235959.png", "the last second of a year");
  Chk(os::ExportFileName("a/b\\c:d*e?f\"g<h>i|j", t, os::ImageFormat::Png) == "a_b_c_d_e_f_g_h_i_j_20261221-140509.png", "characters not allowed in a file name become underscores");
  Chk(os::ExportFileName("AZaz09", t, os::ImageFormat::Png) == "AZaz09_20261221-140509.png", "the letters and digits at the ends of their ranges are kept");
  Chk(os::ExportFileName("@[`{/:", t, os::ImageFormat::Png) == "______20261221-140509.png" || os::ExportFileName("@[`{/:", t, os::ImageFormat::Png) == "______" "_20261221-140509.png", "the characters just outside the ranges are replaced");
  Chk(os::ExportFileName("v1.2-final_x", t, os::ImageFormat::Png) == "v1.2-final_x_20261221-140509.png", "dot, hyphen and underscore are kept");
  Chk(os::ExportFileName("..hidden", t, os::ImageFormat::Png) == "hidden_20261221-140509.png", "leading dots are dropped");
  Chk(os::ExportFileName("", t, os::ImageFormat::Png) == "view_20261221-140509.png" && os::ExportFileName("...", t, os::ImageFormat::Png) == "view_20261221-140509.png", "an empty name gives view");
  Chk(os::ExportFileName("K\xC3\xBC" "che", t, os::ImageFormat::Png) == "K\xC3\xBC" "che_20261221-140509.png", "the bytes of a non-ASCII name are kept");
  std::set<std::string> names;
  for (int s = 0; s < 60; ++s) names.insert(os::ExportFileName("Living Room", os::ExportTime{2026, 12, 21, 14, 5, s}, os::ImageFormat::Png));
  Chk(names.size() == 60, "sixty seconds give sixty different names");
  Chk(os::ExportFileName("Kitchen", t, os::ImageFormat::Png) != os::ExportFileName("Living Room", t, os::ImageFormat::Png), "another view gives another name");
  Chk(os::ExportFileName("Living Room", os::ExportTime{2026, 12, 21, 14, 6, 9}, os::ImageFormat::Png) != os::ExportFileName("Living Room", t, os::ImageFormat::Png), "another minute gives another name");
  Chk(os::ExportFileName("Living Room", os::ExportTime{2026, 12, 21, 15, 5, 9}, os::ImageFormat::Png) != os::ExportFileName("Living Room", t, os::ImageFormat::Png), "another hour gives another name");
  Chk(os::ExportFileName("Living Room", os::ExportTime{2026, 12, 22, 14, 5, 9}, os::ImageFormat::Png) != os::ExportFileName("Living Room", t, os::ImageFormat::Png), "another day gives another name");
  Chk(os::ExportFileName("Living Room", os::ExportTime{2026, 11, 21, 14, 5, 9}, os::ImageFormat::Png) != os::ExportFileName("Living Room", t, os::ImageFormat::Png), "another month gives another name");
  Chk(os::ExportFileName("Living Room", os::ExportTime{2025, 12, 21, 14, 5, 9}, os::ImageFormat::Png) != os::ExportFileName("Living Room", t, os::ImageFormat::Png), "another year gives another name");
}

// EXPORT-0019. Clauses: when the target does not exist the export writes at once; when it exists the plan is to ask first and never to write over it on its own;
// when the user declines the first free name is used: a name that is free stays, a.png taken gives a-2.png, a.png and a-2.png taken give a-3.png, a name without
// an extension gets the number appended (a gives a-2), and only the last dot starts the extension (v1.2.png gives v1.2-2.png); a name that is taken is never returned.
D8_EXTRA_TEST(Sq15OutscapeExportNeverOverwritesWithoutAsking) {
  Chk(os::PlanExportWrite(false) == os::ExportAction::Write, "nothing there: write");
  Chk(os::PlanExportWrite(true) == os::ExportAction::AskBeforeOverwrite, "a file is there: ask first");
  Chk(os::PlanExportWrite(true) != os::ExportAction::Write, "never a plain write over an existing file");
  std::set<std::string> taken;
  auto exists = [&](const std::string& n) { return taken.count(n) > 0; };
  Chk(os::FirstFreeExportName("a.png", exists) == "a.png", "a free name stays");
  taken = {"a.png"};
  Chk(os::FirstFreeExportName("a.png", exists) == "a-2.png", "a.png taken gives a-2.png");
  taken = {"a.png", "a-2.png"};
  Chk(os::FirstFreeExportName("a.png", exists) == "a-3.png", "a.png and a-2.png taken give a-3.png");
  taken = {"a.png", "a-2.png", "a-3.png", "a-4.png", "a-5.png"};
  Chk(os::FirstFreeExportName("a.png", exists) == "a-6.png", "five taken give a-6.png");
  taken = {"a"};
  Chk(os::FirstFreeExportName("a", exists) == "a-2", "no extension: the number is appended");
  taken = {"v1.2.png"};
  Chk(os::FirstFreeExportName("v1.2.png", exists) == "v1.2-2.png", "only the last dot starts the extension");
  taken = {"a.png", "a-3.png"};
  Chk(os::FirstFreeExportName("a.png", exists) == "a-2.png", "the first free number is used");
  taken = {"b.png"};
  const std::string r = os::FirstFreeExportName("b.png", exists);
  Chk(!exists(r), "a name that is taken is never returned");
  int calls = 0;
  const std::string giveUp = os::FirstFreeExportName("c.png", [&](const std::string&) { ++calls; return true; });
  Chk(giveUp == "c.png" && calls == 99999, "when every name up to -99999 is taken it gives up after 99999 questions and returns the name asked for");
  calls = 0;
  const std::string late = os::FirstFreeExportName("d.png", [&](const std::string& n) { ++calls; return n != "d-99999.png"; });
  Chk(late == "d-99999.png" && calls == 99999, "the highest number it tries is 99999");
}

// EXPORT-0017. Clauses: PNG CRC-32 of "123456789" is 0xCBF43926 and of "IEND" 0xAE426082; the exported PNG parses with every chunk CRC valid; the chunks come in the
// order IHDR, sRGB, gAMA, cHRM, IDAT, IEND (the colour-space chunks before the image data); the sRGB chunk is one byte of value 0 (perceptual rendering intent), gAMA
// is 45455, cHRM holds 31270 32900 64000 33000 30000 60000 15000 6000 (the sRGB white point and primaries of the PNG specification); the IHDR and IDAT of the input are
// unchanged byte for byte; with the sRGB tag switched off none of the three chunks is written; an image that already has an sRGB or an iCCP chunk is refused (a file
// must not carry two colour-space declarations) and so are bytes that are not a PNG, a truncated header and a PNG whose first chunk is not IHDR.
D8_EXTRA_TEST(Sq15OutscapeExportedPngCarriesTheSrgbTag) {
  const std::string nine = "123456789";
  Chk(os::PngCrc32(reinterpret_cast<const uint8_t*>(nine.data()), nine.size()) == 0xCBF43926u, "CRC-32 check value");
  const uint8_t iend[4] = {'I', 'E', 'N', 'D'};
  Chk(os::PngCrc32(iend, 4) == 0xAE426082u, "CRC-32 of IEND");
  const std::vector<uint8_t> in = TinyPng(200, 100, 50);
  std::vector<ParsedChunk> before;
  Chk(ParsePng(in, &before) && before.size() == 3, "the fixture parses");
  std::vector<uint8_t> out;
  std::string err;
  os::PngMetadata meta;
  Chk(os::PngAddMetadata(in, meta, &out, &err), "the PNG is accepted");
  std::vector<ParsedChunk> c;
  Chk(ParsePng(out, &c), "the result parses as a PNG");
  bool crc = true;
  for (const ParsedChunk& k : c) crc = crc && k.crcOk;
  Chk(crc, "every chunk CRC is valid");
  std::string order;
  for (const ParsedChunk& k : c) order += k.type + " ";
  Chk(order == "IHDR sRGB gAMA cHRM IDAT IEND ", "chunk order is IHDR sRGB gAMA cHRM IDAT IEND, got " + order);
  if (c.size() == 6) {
    Chk(c[1].data.size() == 1 && c[1].data[0] == 0, "sRGB: one byte, perceptual intent");
    Chk(c[2].data.size() == 4 && Be32(c[2].data, 0) == 45455u, "gAMA is 45455");
    const uint32_t chrm[8] = {31270, 32900, 64000, 33000, 30000, 60000, 15000, 6000};
    bool ok = c[3].data.size() == 32;
    for (int i = 0; ok && i < 8; ++i) ok = Be32(c[3].data, 4 * i) == chrm[i];
    Chk(ok, "cHRM holds the sRGB white point and primaries");
    Chk(c[0].data == before[0].data && c[4].data == before[1].data && c[5].data == before[2].data, "IHDR and IDAT are unchanged");
  }
  Chk(out.size() == in.size() + 13 + 16 + 44, "the file grew by exactly the three chunks");
  os::PngMetadata off;
  off.srgb = false;
  std::vector<uint8_t> out2;
  Chk(os::PngAddMetadata(in, off, &out2, &err) && out2 == in, "with the tag off and no text the file is returned unchanged");
  std::vector<uint8_t> again;
  Chk(!os::PngAddMetadata(out, meta, &again, &err) && err.find("sRGB") != std::string::npos, "an image that already carries an sRGB chunk is refused");
  std::vector<uint8_t> withIccp = in;
  {
    std::vector<uint8_t> tmp(in.begin(), in.begin() + 33);
    Chunk(tmp, "iCCP", {'x', 0, 0, 0x78, 0x01});
    tmp.insert(tmp.end(), in.begin() + 33, in.end());
    withIccp = tmp;
  }
  Chk(!os::PngAddMetadata(withIccp, meta, &again, &err) && err.find("ICC") != std::string::npos, "an image with an ICC profile is refused");
  CheckPngRefusals(in);
  for (size_t at : {size_t{0}, size_t{1}, size_t{4}, size_t{7}}) {
    std::vector<uint8_t> broken = in;  // one wrong byte in the eight byte signature, the rest a valid PNG
    broken[at] ^= 0x20;
    Chk(!os::PngAddMetadata(broken, meta, &again, &err) && err.find("not a PNG") != std::string::npos, "a wrong signature byte at " + S(static_cast<double>(at)) + " is refused");
  }
}

// EXPORT-0015. Clauses: the text chunks are tEXt chunks (keyword, a zero byte, text) placed before the image data, with valid CRCs, in the order given, after the colour
// space chunks; ExportTextChunks gives "Creation Time" in RFC 1123 form ("Mon, 21 Dec 2026 14:05:09 +0000"; the weekday is right for 2026-12-21 Monday, 2000-01-01
// Saturday, 2024-02-29 Thursday, 2100-03-01 Monday), "Dino8 Time" as 2026-12-21T14:05:09, the camera position "1.5 -2 3.25", the target "0 0 1.2" and the field of
// view "62.5"; the text read back from the PNG by the parser of this test equals what was put in; keywords of 1 to 79 characters are accepted (79 yes, 80 no, empty no),
// a keyword with a leading or trailing space or a zero byte and a text with a zero byte are refused; with no text no tEXt chunk appears.
D8_EXTRA_TEST(Sq15OutscapeExportedPngCarriesCameraAndTimeText) {
  Chk(os::WeekdayOfDate(2026, 12, 21) == 1 && os::WeekdayOfDate(2000, 1, 1) == 6 && os::WeekdayOfDate(2024, 2, 29) == 4 && os::WeekdayOfDate(2100, 3, 1) == 1 && os::WeekdayOfDate(1999, 12, 31) == 5, "weekdays");
  os::ExportCameraInfo cam;
  cam.positionX = 1.5; cam.positionY = -2.0; cam.positionZ = 3.25; cam.targetX = 0; cam.targetY = 0; cam.targetZ = 1.2; cam.fieldOfViewDeg = 62.5;
  const std::vector<std::pair<std::string, std::string>> text = os::ExportTextChunks(cam, os::ExportTime{2026, 12, 21, 14, 5, 9});
  auto find = [&](const std::string& k) {
    for (const auto& kv : text)
      if (kv.first == k) return kv.second;
    return std::string("<missing>");
  };
  Chk(find("Creation Time") == "Mon, 21 Dec 2026 14:05:09 +0000", "Creation Time is RFC 1123");
  Chk(find("Dino8 Time") == "2026-12-21T14:05:09", "Dino8 Time is ISO 8601");
  Chk(find("Dino8 Camera Position") == "1.5 -2 3.25", "camera position");
  Chk(find("Dino8 Camera Target") == "0 0 1.2", "camera target");
  Chk(find("Dino8 Camera Field Of View") == "62.5", "camera field of view");
  Chk(os::ExportTextChunks(cam, os::ExportTime{2000, 1, 1, 0, 0, 0})[0].second == "Sat, 01 Jan 2000 00:00:00 +0000", "Creation Time on 2000-01-01");
  {
    // the weekday of the 15th of every month of 2026 from the calendar (Sunday = 0): Thu Sun Sun Wed Fri Mon Wed Sat Tue Thu Sun Tue
    const int wd[12] = {4, 0, 0, 3, 5, 1, 3, 6, 2, 4, 0, 2};
    for (int mo = 1; mo <= 12; ++mo) Chk(os::WeekdayOfDate(2026, mo, 15) == wd[mo - 1], "weekday of 2026-" + S(static_cast<double>(mo)) + "-15");
    os::ExportCameraInfo wide;
    wide.positionX = 1234.56789;
    wide.positionY = -0.000123456789;
    wide.targetZ = 98765.4321;
    const auto t9 = os::ExportTextChunks(wide, os::ExportTime{2026, 4, 15, 1, 2, 3});
    Chk(t9[2].second == "1234.56789 -0.000123456789 0" && t9[3].second == "0 0 98765.4321" && t9[0].second == "Wed, 15 Apr 2026 01:02:03 +0000", "nine significant digits are kept in the camera position and target");
  }
  Chk(os::ExportTextChunks(cam, os::ExportTime{2024, 2, 29, 23, 59, 59})[0].second == "Thu, 29 Feb 2024 23:59:59 +0000", "Creation Time on a leap day");
  const std::vector<uint8_t> in = TinyPng(1, 2, 3);
  os::PngMetadata meta;
  meta.srgb = false;
  meta.text = text;
  std::vector<uint8_t> out;
  std::string err;
  Chk(os::PngAddMetadata(in, meta, &out, &err), "the PNG with text is accepted");
  std::vector<ParsedChunk> c;
  Chk(ParsePng(out, &c), "the result parses");
  std::vector<std::pair<std::string, std::string>> back;
  std::string order;
  bool crc = true;
  for (const ParsedChunk& k : c) {
    order += k.type + " ";
    crc = crc && k.crcOk;
    if (k.type == "tEXt") {
      const auto z = std::find(k.data.begin(), k.data.end(), uint8_t{0});
      back.emplace_back(std::string(k.data.begin(), z), std::string(z + 1, k.data.end()));
    }
  }
  Chk(crc, "every chunk CRC is valid");
  Chk(order == "IHDR tEXt tEXt tEXt tEXt tEXt IDAT IEND ", "order is the header, the five text chunks in order, then the image data, got " + order);
  Chk(back == text, "the text read back equals the text written, in order");
  {
    os::PngMetadata both;  // the colour-space tag and the text together: the text comes after sRGB, gAMA and cHRM and before the image data
    both.srgb = true;
    both.text = {{"Title", "x"}, {"Author", "y"}};
    std::vector<uint8_t> o3;
    std::vector<ParsedChunk> c3;
    std::string order3;
    Chk(os::PngAddMetadata(in, both, &o3, &err) && ParsePng(o3, &c3), "the PNG with the colour space tag and text is accepted");
    for (const ParsedChunk& k : c3) order3 += k.type + " ";
    Chk(order3 == "IHDR sRGB gAMA cHRM tEXt tEXt IDAT IEND ", "the text follows the colour space chunks, got " + order3);
  }
  os::PngMetadata only;
  only.srgb = false;
  only.text = {{"Title", "x"}};
  std::vector<uint8_t> o2;
  Chk(os::PngAddMetadata(in, only, &o2, &err), "text without the sRGB tag");
  std::vector<ParsedChunk> c2;
  ParsePng(o2, &c2);
  Chk(c2.size() == 4 && c2[1].type == "tEXt" && c2[2].type == "IDAT", "only the text chunk is added");
  const std::vector<std::pair<std::string, std::string>> oddMonth = os::ExportTextChunks(cam, os::ExportTime{2026, 13, 5, 1, 2, 3});
  const std::vector<std::pair<std::string, std::string>> zeroMonth = os::ExportTextChunks(cam, os::ExportTime{2026, 0, 5, 1, 2, 3});
  Chk(oddMonth[0].second == "Mon, 05 Jan 2026 01:02:03 +0000" && zeroMonth[0].second == "Mon, 05 Jan 2026 01:02:03 +0000", "a month outside 1..12 is written as January");
  CheckPngRefusals(in);
  os::PngMetadata none;
  none.srgb = false;
  Chk(os::PngAddMetadata(in, none, &o2, &err) && o2 == in, "with no text and no tag nothing is added");
  auto tryKey = [&](const std::string& k, const std::string& v) {
    os::PngMetadata m;
    m.srgb = false;
    m.text = {{k, v}};
    std::vector<uint8_t> o;
    return os::PngAddMetadata(in, m, &o, &err);
  };
  Chk(tryKey(std::string(79, 'k'), "v"), "a 79 character keyword is accepted");
  Chk(!tryKey(std::string(80, 'k'), "v"), "an 80 character keyword is refused");
  Chk(!tryKey("", "v"), "an empty keyword is refused");
  Chk(!tryKey(" lead", "v") && !tryKey("trail ", "v"), "a keyword with a leading or trailing space is refused");
  Chk(!tryKey(std::string("a\0b", 3), "v"), "a keyword with a zero byte is refused");
  Chk(!tryKey("ok", std::string("a\0b", 3)), "a text with a zero byte is refused");
  Chk(tryKey("two words", ""), "an inner space and an empty text are fine");
}

// VIDEO-0008 and VIDEO-0009. Clauses: the offered frame rates are exactly 24, 25, 30 and 60 (in that order); other rates (23.976, 29.97, 48, 50, 120, 0, -30, NaN) are not
// offered; the offered video sizes are exactly 1280 x 720, 1920 x 1080 and 3840 x 2160; a swapped size (1080 x 1920), 1920 x 1081, 2560 x 1440 and 0 x 0 are not offered.
D8_EXTRA_TEST(Sq15OutscapeVideoFrameRatesAreTheOfferedSet) {
  const std::vector<double>& r = os::OfferedFrameRates();
  Chk(r.size() == 4 && r[0] == 24.0 && r[1] == 25.0 && r[2] == 30.0 && r[3] == 60.0, "the offered rates are 24, 25, 30 and 60");
  for (double f : {24.0, 25.0, 30.0, 60.0}) Chk(os::IsOfferedFrameRate(f), S(f) + " per second is offered");
  for (double f : {23.976, 29.97, 48.0, 50.0, 120.0, 0.0, -30.0, 24.5, 61.0}) Chk(!os::IsOfferedFrameRate(f), S(f) + " per second is not offered");
  Chk(!os::IsOfferedFrameRate(std::nan("")), "an unknown rate is not offered");
}
D8_EXTRA_TEST(Sq15OutscapeVideoSizesAreTheOfferedPresets) {
  const std::vector<os::VideoSize>& s = os::OfferedVideoSizes();
  Chk(s.size() == 3 && s[0].width == 1280 && s[0].height == 720 && s[1].width == 1920 && s[1].height == 1080 && s[2].width == 3840 && s[2].height == 2160, "the offered sizes are 1280x720, 1920x1080 and 3840x2160");
  Chk(os::IsOfferedVideoSize(1280, 720) && os::IsOfferedVideoSize(1920, 1080) && os::IsOfferedVideoSize(3840, 2160), "each preset is offered");
  Chk(!os::IsOfferedVideoSize(1080, 1920) && !os::IsOfferedVideoSize(1920, 1081) && !os::IsOfferedVideoSize(2560, 1440) && !os::IsOfferedVideoSize(0, 0) && !os::IsOfferedVideoSize(720, 1280) && !os::IsOfferedVideoSize(1920, 720), "other sizes are not offered");
}

namespace {
// The analytic source image and an effect with reach 2: a 5 x 5 box mean (clamped at the edges of the region it is given).
double Source(int x, int y) { return std::sin(0.7 * x) + 0.5 * std::cos(0.3 * y) + 0.01 * x * y; }
std::vector<double> RenderBlurred(int rx, int ry, int w, int h) {
  std::vector<double> base(static_cast<size_t>(w) * h), out(base.size());
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) base[static_cast<size_t>(y) * w + x] = Source(rx + x, ry + y);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      double s = 0;
      for (int dy = -2; dy <= 2; ++dy)
        for (int dx = -2; dx <= 2; ++dx) s += base[static_cast<size_t>(std::min(std::max(y + dy, 0), h - 1)) * w + std::min(std::max(x + dx, 0), w - 1)];
      out[static_cast<size_t>(y) * w + x] = s / 25.0;
    }
  return out;
}
}  // namespace

// QUALITY-0023. Clauses: the tile plan of a 10 x 7 image with at most 16 pixels per tile is the six tiles (0,0,4,4) (4,0,4,4) (8,0,2,4) (0,4,4,3) (4,4,4,3) (8,4,2,3);
// every pixel lies in exactly one tile and no tile exceeds the limit (checked for 14 sizes and limits); an image that fits is one tile; a limit of 15 gives squares of 3;
// a size or limit below 1 gives no tiles; rendering in tiles with an apron at least as wide as the reach of the effect (2 pixels of a 5 x 5 box mean) gives exactly the image
// rendered in one piece, on a 23 x 17 image cut at 16, 25 and 64 pixels per tile; with an apron of 0 or 1 the seams show (some pixel differs by more than 1e-3); a wider
// apron also matches; the corner pixels (image edges) equal the whole render.
D8_EXTRA_TEST(Sq15OutscapeTiledRenderStitchesWithoutSeams) {
  const std::vector<os::ImageTile> t = os::PlanTiles(10, 7, 16);
  const int want[6][4] = {{0, 0, 4, 4}, {4, 0, 4, 4}, {8, 0, 2, 4}, {0, 4, 4, 3}, {4, 4, 4, 3}, {8, 4, 2, 3}};
  Chk(t.size() == 6, "six tiles for 10 x 7 at 16 pixels");
  for (size_t i = 0; i < t.size() && i < 6; ++i) Chk(t[i].x0 == want[i][0] && t[i].y0 == want[i][1] && t[i].w == want[i][2] && t[i].h == want[i][3], "tile " + S(static_cast<double>(i)));
  const int sizes[][3] = {{10, 7, 16}, {1, 1, 1}, {37, 5, 9}, {5, 37, 10}, {64, 64, 4096}, {64, 64, 1000}, {100, 3, 50}, {7, 100, 2}, {23, 17, 25}, {23, 17, 64}, {23, 17, 16}, {1000, 1, 999}, {3, 3, 8}, {2, 2, 3}};
  for (const auto& sz : sizes) {
    std::vector<int> cover(static_cast<size_t>(sz[0]) * sz[1], 0);
    bool within = true;
    for (const os::ImageTile& k : os::PlanTiles(sz[0], sz[1], sz[2])) {
      within = within && static_cast<long long>(k.w) * k.h <= sz[2] && k.w >= 1 && k.h >= 1 && k.x0 >= 0 && k.y0 >= 0 && k.x0 + k.w <= sz[0] && k.y0 + k.h <= sz[1];
      for (int y = 0; y < k.h; ++y)
        for (int x = 0; x < k.w; ++x) ++cover[static_cast<size_t>(k.y0 + y) * sz[0] + k.x0 + x];
    }
    Chk(within, "tiles stay inside the image and the limit for " + S(sz[0]) + " x " + S(sz[1]) + " at " + S(sz[2]));
    Chk(std::all_of(cover.begin(), cover.end(), [](int c) { return c == 1; }), "every pixel is in exactly one tile for " + S(sz[0]) + " x " + S(sz[1]) + " at " + S(sz[2]));
  }
  const std::vector<os::ImageTile> one = os::PlanTiles(4, 4, 16), one2 = os::PlanTiles(5, 1, 100);
  Chk(one.size() == 1 && one[0].x0 == 0 && one[0].y0 == 0 && one[0].w == 4 && one[0].h == 4, "an image that fits is one tile");
  Chk(one2.size() == 1 && one2[0].w == 5 && one2[0].h == 1, "a thin image that fits is one tile");
  const std::vector<os::ImageTile> g = os::PlanTiles(7, 7, 15);
  Chk(g.size() == 9 && g[0].w == 3 && g[0].h == 3 && g[2].w == 1, "a limit of 15 gives squares of 3");
  Chk(os::PlanTiles(0, 5, 16).empty() && os::PlanTiles(5, 0, 16).empty() && os::PlanTiles(5, 5, 0).empty() && os::PlanTiles(-3, 5, 16).empty(), "a size or limit below 1 gives no tiles");
  const int W = 23, H = 17;
  const std::vector<double> whole = RenderBlurred(0, 0, W, H);
  for (long long limit : {16LL, 25LL, 64LL}) {
    for (int apron : {2, 3, 5}) {
      const std::vector<double> tiled = os::RenderTiled(W, H, limit, apron, RenderBlurred);
      double worst = 0;
      for (size_t i = 0; i < whole.size(); ++i) worst = std::max(worst, std::fabs(tiled[i] - whole[i]));
      Chk(tiled.size() == whole.size() && worst < 1e-12, "tiles of " + S(static_cast<double>(limit)) + " pixels with apron " + S(apron) + " equal the whole render (worst " + S(worst) + ")");
    }
    for (int apron : {0, 1}) {
      const std::vector<double> tiled = os::RenderTiled(W, H, limit, apron, RenderBlurred);
      double worst = 0;
      for (size_t i = 0; i < whole.size(); ++i) worst = std::max(worst, std::fabs(tiled[i] - whole[i]));
      Chk(worst > 1e-3, "tiles of " + S(static_cast<double>(limit)) + " pixels with apron " + S(apron) + " show seams (worst " + S(worst) + ")");
    }
  }
  const std::vector<double> neg = os::RenderTiled(W, H, 16, -3, RenderBlurred), zero = os::RenderTiled(W, H, 16, 0, RenderBlurred);
  Chk(neg == zero, "a negative apron counts as 0");
  const std::vector<double> tiled = os::RenderTiled(W, H, 16, 2, RenderBlurred);
  Chk(Near(tiled[0], whole[0], 1e-12) && Near(tiled[W - 1], whole[W - 1], 1e-12) && Near(tiled[(H - 1) * W], whole[(H - 1) * W], 1e-12) && Near(tiled[H * W - 1], whole[H * W - 1], 1e-12), "the corners match the whole render");
  Chk(os::RenderTiled(0, 5, 16, 2, RenderBlurred).empty(), "an empty image renders nothing");
}
