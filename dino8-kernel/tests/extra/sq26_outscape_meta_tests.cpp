// SQ26 outscape: tags and metadata of exported image files. Functions under test: dino8/kernel/outscape_sq26_meta.h. Rows: D8-ENSCAPE-EXPORT-0017 (sRGB tag of PNG and JPEG files),
// D8-ENSCAPE-EXPORT-0015 (camera and time settings in PNG text chunks), D8-ENSCAPE-PANO-0008 (panorama XMP tags of PNG and JPEG files). Oracles: the PNG file format (RFC 2083 / ISO 15948: chunk
// layout, CRC-32 checked here with a table-driven implementation, the sRGB, gAMA, cHRM, tEXt and iTXt chunk layouts), the sRGB values of IEC 61966-2-1 (gamma 45455, white point and primaries), the
// JPEG marker structure (ITU-T T.81) and the TIFF 6.0 / Exif 2.3 directory layout read by a parser written in the test, and the XMP / GPano property names; the decoders of the application where
// they are linked in (a tagged file still decodes to the same pixels).
#include <cstdio>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/outscape_sq26_meta.h"
#include "test_registry.h"
#ifdef DINO8_TEST_HAS_IMAGEIO
#include "render/ImageIO.h"
#endif

namespace {

namespace os = dino8::kernel::outscape;
using Bytes = std::vector<std::uint8_t>;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }

// A table-driven CRC-32 (the algorithm of the PNG specification, annex D), independent of the bitwise one under test.
std::uint32_t RefCrc(const std::uint8_t* d, size_t n) {
  static std::uint32_t table[256];
  static bool made = false;
  if (!made) {
    for (std::uint32_t c = 0; c < 256; ++c) {
      std::uint32_t v = c;
      for (int k = 0; k < 8; ++k) v = (v & 1) ? 0xEDB88320u ^ (v >> 1) : v >> 1;
      table[c] = v;
    }
    made = true;
  }
  std::uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i) crc = table[(crc ^ d[i]) & 255] ^ (crc >> 8);
  return crc ^ 0xFFFFFFFFu;
}
std::uint32_t Be32(const std::uint8_t* p) { return (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) | (std::uint32_t(p[2]) << 8) | p[3]; }

struct Chunk { std::string type; Bytes data; bool crcOk = false; };
// Walks a PNG file: false when the signature is wrong or a chunk runs past the end.
bool ReadChunks(const Bytes& f, std::vector<Chunk>* out) {
  static const std::uint8_t sig[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
  out->clear();
  if (f.size() < 8 || std::memcmp(f.data(), sig, 8) != 0) return false;
  size_t at = 8;
  while (at + 12 <= f.size()) {
    const std::uint32_t len = Be32(&f[at]);
    if (at + 12 + len > f.size()) return false;
    Chunk c;
    c.type.assign(reinterpret_cast<const char*>(&f[at + 4]), 4);
    c.data.assign(f.begin() + static_cast<std::ptrdiff_t>(at + 8), f.begin() + static_cast<std::ptrdiff_t>(at + 8 + len));
    c.crcOk = RefCrc(&f[at + 4], 4 + len) == Be32(&f[at + 8 + len]);
    out->push_back(c);
    at += 12 + len;
  }
  return at == f.size();
}
void PutChunk(Bytes& f, const char* type, const Bytes& data) {
  const std::uint32_t n = static_cast<std::uint32_t>(data.size());
  for (int s = 24; s >= 0; s -= 8) f.push_back(static_cast<std::uint8_t>(n >> s));
  Bytes body(type, type + 4);
  body.insert(body.end(), data.begin(), data.end());
  f.insert(f.end(), body.begin(), body.end());
  const std::uint32_t c = RefCrc(body.data(), body.size());
  for (int s = 24; s >= 0; s -= 8) f.push_back(static_cast<std::uint8_t>(c >> s));
}
// A 2 x 1 grey PNG built by hand: IHDR, IDAT (zlib header, one stored block, Adler-32), IEND.
Bytes BasePng() {
  Bytes f = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
  Bytes ihdr = {0, 0, 0, 2, 0, 0, 0, 1, 8, 0, 0, 0, 0};
  PutChunk(f, "IHDR", ihdr);
  const Bytes raw = {0, 100, 200};  // filter 0, two grey pixels
  std::uint32_t a = 1, b = 0;
  for (std::uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
  Bytes z = {0x78, 0x01, 0x01, 3, 0, 0xFC, 0xFF};
  z.insert(z.end(), raw.begin(), raw.end());
  const std::uint32_t ad = (b << 16) | a;
  for (int s = 24; s >= 0; s -= 8) z.push_back(static_cast<std::uint8_t>(ad >> s));
  PutChunk(f, "IDAT", z);
  PutChunk(f, "IEND", {});
  return f;
}
// A JPEG skeleton: SOI, a JFIF APP0, a DQT-like segment, SOS with two entropy bytes, EOI. Only the marker structure matters to the tagging.
Bytes BaseJpeg(bool withJfif) {
  Bytes f = {0xFF, 0xD8};
  if (withJfif) f.insert(f.end(), {0xFF, 0xE0, 0, 16, 'J', 'F', 'I', 'F', 0, 1, 1, 0, 0, 1, 0, 1, 0, 0});
  f.insert(f.end(), {0xFF, 0xDB, 0, 5, 1, 2, 3, 0xFF, 0xDA, 0, 4, 9, 9, 0x12, 0x34, 0xFF, 0xD9});
  return f;
}
struct Segment { int marker; Bytes payload; };
// Walks the marker segments of a JPEG up to the scan data (SOS), returning the segments before it and the offset of the SOS marker.
bool ReadSegments(const Bytes& f, std::vector<Segment>* out, size_t* sosAt) {
  out->clear();
  if (f.size() < 4 || f[0] != 0xFF || f[1] != 0xD8) return false;
  size_t at = 2;
  while (at + 4 <= f.size() && f[at] == 0xFF) {
    const int m = f[at + 1];
    if (m == 0xDA) { *sosAt = at; return true; }
    const size_t len = (size_t(f[at + 2]) << 8) | f[at + 3];
    if (len < 2 || at + 2 + len > f.size()) return false;
    out->push_back({m, Bytes(f.begin() + static_cast<std::ptrdiff_t>(at + 4), f.begin() + static_cast<std::ptrdiff_t>(at + 2 + len))});
    at += 2 + len;
  }
  return false;
}
// Reads the value of the first entry with `tag` in the TIFF directory at `ifd` (big-endian TIFF block `t`): SHORT values from the first two bytes of the value field, LONG from all four.
bool TiffEntry(const Bytes& t, size_t ifd, unsigned tag, unsigned* type, unsigned* count, std::uint32_t* value) {
  if (ifd + 2 > t.size()) return false;
  const unsigned n = (unsigned(t[ifd]) << 8) | t[ifd + 1];
  for (unsigned i = 0; i < n; ++i) {
    const size_t e = ifd + 2 + 12 * i;
    if (e + 12 > t.size()) return false;
    if (((unsigned(t[e]) << 8) | t[e + 1]) != tag) continue;
    *type = (unsigned(t[e + 2]) << 8) | t[e + 3];
    *count = Be32(&t[e + 4]);
    *value = *type == 3 ? ((std::uint32_t(t[e + 8]) << 8) | t[e + 9]) : Be32(&t[e + 8]);
    return true;
  }
  return false;
}
// Minimal XML check: every start tag has its end tag in order (processing instructions and the XML declaration skipped), no stray angle brackets.
bool WellFormed(const std::string& s) {
  std::vector<std::string> stack;
  size_t i = 0;
  while (i < s.size()) {
    if (s[i] != '<') { ++i; continue; }
    const size_t e = s.find('>', i);
    if (e == std::string::npos) return false;
    const std::string tag = s.substr(i + 1, e - i - 1);
    i = e + 1;
    if (tag.empty() || tag[0] == '?') continue;
    if (tag[0] == '/') {
      if (stack.empty() || stack.back() != tag.substr(1)) return false;
      stack.pop_back();
    } else {
      std::string name = tag.substr(0, tag.find_first_of(" \t\n/"));
      if (tag.back() != '/') stack.push_back(name);
    }
  }
  return stack.empty();
}
std::string TagValue(const std::string& s, const std::string& name) {
  const std::string open = "<" + name + ">", close = "</" + name + ">";
  const size_t a = s.find(open);
  if (a == std::string::npos) return "\x01missing";
  const size_t b = s.find(close, a);
  if (b == std::string::npos) return "\x01unterminated";
  return s.substr(a + open.size(), b - a - open.size());
}
Bytes WithoutChunks(const Bytes& f, const std::vector<std::string>& types) {
  std::vector<Chunk> cs;
  if (!ReadChunks(f, &cs)) return {};
  Bytes out(f.begin(), f.begin() + 8);
  for (const Chunk& c : cs) {
    bool drop = false;
    for (const auto& t : types) drop = drop || c.type == t;
    if (!drop) PutChunk(out, c.type.c_str(), c.data);
  }
  return out;
}

}  // namespace

// EXPORT-0017 (sRGB tag). Clauses: the CRC-32 of "123456789" is 0xCBF43926 (check value of the standard); a tagged PNG reads IHDR, gAMA, cHRM, sRGB, IDAT, IEND, every chunk with a valid CRC; sRGB holds the
// one byte 0 (perceptual; 1, 2, 3 when asked), gAMA the value 45455, cHRM the eight values 31270 32900 64000 33000 30000 60000 15000 6000 (IEC 61966-2-1); without the three chunks the file is the original,
// byte for byte; an intent of -1 or 4, a JPEG, an empty file, a file without IHDR first and a truncated file are refused and left unchanged; a tagged JPEG with a JFIF header reads SOI, APP0, APP1, ...,
// where the APP1 payload is "Exif" 0 0 and a big-endian TIFF block (MM, 42, first directory at 8) whose first directory points through tag 0x8769 to a directory holding ColorSpace (0xA001, SHORT, count 1)
// with the value 1, and removing that segment gives the original bytes; a JPEG without APP0 gets the segment right after SOI; a PNG, an empty file and a lone SOI are refused for the JPEG tag; the TIFF block is 44 bytes with two one-entry directories ending in 0 offsets; a PNG of just signature and IHDR (33 bytes) is tagged and one of 32 bytes is refused.
D8_EXTRA_TEST(Sq26OutscapeExportedImagesCarryTheSrgbTag) {
  const std::uint8_t digits[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  Chk(RefCrc(digits, 9) == 0xCBF43926u && os::PngCrc32(digits, 9) == 0xCBF43926u, "the CRC-32 of '123456789' is the standard check value 0xCBF43926");
  Bytes png = BasePng();
  const Bytes original = png;
  std::vector<Chunk> cs;
  Chk(ReadChunks(png, &cs) && cs.size() == 3 && cs[0].type == "IHDR" && cs[1].type == "IDAT" && cs[2].type == "IEND", "the test fixture is a PNG of IHDR, IDAT, IEND");
  Chk(os::PngTagSrgb(png) && ReadChunks(png, &cs), "a PNG is tagged and still a well-formed chunk sequence");
  bool order = cs.size() == 6 && cs[0].type == "IHDR" && cs[1].type == "gAMA" && cs[2].type == "cHRM" && cs[3].type == "sRGB" && cs[4].type == "IDAT" && cs[5].type == "IEND";
  Chk(order, "the chunks read IHDR, gAMA, cHRM, sRGB, IDAT, IEND");
  bool crc = !cs.empty();
  for (const Chunk& c : cs) crc = crc && c.crcOk;
  Chk(crc, "every chunk carries a valid CRC");
  Chk(order && cs[3].data == Bytes({0}), "sRGB holds the single byte 0 (perceptual)");
  Chk(order && cs[1].data == Bytes({0, 0, 0xB1, 0x8F}), "gAMA holds 45455 (0x0000B18F)");
  Bytes chrm;
  for (std::uint32_t v : {31270u, 32900u, 64000u, 33000u, 30000u, 60000u, 15000u, 6000u}) for (int s = 24; s >= 0; s -= 8) chrm.push_back(static_cast<std::uint8_t>(v >> s));
  Chk(order && cs[2].data == chrm, "cHRM holds the sRGB white point and primaries");
  Chk(WithoutChunks(png, {"gAMA", "cHRM", "sRGB"}) == original, "removing the three chunks gives the original file byte for byte");
  for (int intent = 1; intent <= 3; ++intent) {
    Bytes p = BasePng();
    Chk(os::PngTagSrgb(p, intent) && ReadChunks(p, &cs) && cs.size() == 6 && cs[3].data == Bytes({static_cast<std::uint8_t>(intent)}), "the rendering intent " + std::to_string(intent) + " is written to the sRGB chunk");
  }
  Bytes bad = BasePng();
  Chk(!os::PngTagSrgb(bad, -1) && !os::PngTagSrgb(bad, 4) && bad == original, "a rendering intent of -1 or 4 is refused and the file is unchanged");
  Bytes minimal(original.begin(), original.begin() + 33), tooShort(original.begin(), original.begin() + 32);
  const Bytes tooShortKeep = tooShort;
  Chk(os::PngTagSrgb(minimal) && ReadChunks(minimal, &cs) && cs.size() == 4 && cs[0].type == "IHDR" && cs[1].type == "gAMA" && cs[2].type == "cHRM" && cs[3].type == "sRGB" && !os::PngTagSrgb(tooShort) && tooShort == tooShortKeep, "a file of just the signature and IHDR (33 bytes) is tagged, one byte less is refused unchanged");
  Bytes notPng = BaseJpeg(true), empty, trunc(original.begin(), original.begin() + 20), noIhdr = original;
  noIhdr[12] = 'X';
  const Bytes notPngKeep = notPng, truncKeep = trunc, noIhdrKeep = noIhdr;
  Chk(!os::PngTagSrgb(notPng) && !os::PngTagSrgb(empty) && !os::PngTagSrgb(trunc) && !os::PngTagSrgb(noIhdr) && notPng == notPngKeep && trunc == truncKeep && noIhdr == noIhdrKeep && empty.empty(), "a JPEG, an empty file, a truncated file and a file without a leading IHDR are refused and unchanged");
  Bytes jpeg = BaseJpeg(true);
  const Bytes jpegOriginal = jpeg;
  Chk(os::JpegTagSrgb(jpeg), "a JPEG with a JFIF header is tagged");
  std::vector<Segment> seg;
  size_t sos = 0;
  Chk(ReadSegments(jpeg, &seg, &sos) && seg.size() == 3 && seg[0].marker == 0xE0 && seg[1].marker == 0xE1 && seg[2].marker == 0xDB, "the segments read SOI, APP0, APP1, DQT, then the scan");
  const Bytes& ex = seg[1].payload;
  Chk(ex.size() > 14 && std::memcmp(ex.data(), "Exif\0\0", 6) == 0 && ex[6] == 'M' && ex[7] == 'M' && ex[8] == 0 && ex[9] == 42 && Be32(&ex[10]) == 8, "the APP1 payload starts 'Exif' 0 0 and a big-endian TIFF header with the first directory at 8");
  const Bytes tiff(ex.begin() + 6, ex.end());
  unsigned type = 0, count = 0;
  std::uint32_t ptr = 0, cs1 = 99;
  Chk(tiff.size() == 44 && tiff[8] == 0 && tiff[9] == 1 && Be32(&tiff[8 + 2 + 12]) == 0 && tiff[26] == 0 && tiff[27] == 1 && Be32(&tiff[26 + 2 + 12]) == 0, "the TIFF block is 44 bytes: two directories of one entry each, both ending with a next-directory offset of 0");
  const bool p1 = TiffEntry(tiff, 8, 0x8769, &type, &count, &ptr);
  Chk(p1 && type == 4 && count == 1 && ptr < tiff.size(), "the first directory holds the Exif directory pointer (tag 0x8769, LONG, 1)");
  unsigned t2 = 0, c2 = 0;
  const bool p2 = p1 && TiffEntry(tiff, ptr, 0xA001, &t2, &c2, &cs1);
  Chk(p2 && t2 == 3 && c2 == 1 && cs1 == 1, "the Exif directory holds ColorSpace (0xA001, SHORT, 1) = 1 (sRGB)");
  Bytes stripped(jpeg.begin(), jpeg.begin() + 2);
  size_t apBegin = 2 + 2 + 16;  // after SOI and the 18-byte APP0 (marker + length 16 payload)
  stripped.insert(stripped.end(), jpeg.begin() + 2, jpeg.begin() + static_cast<std::ptrdiff_t>(apBegin));
  const size_t app1Len = (size_t(jpeg[apBegin + 2]) << 8) | jpeg[apBegin + 3];
  stripped.insert(stripped.end(), jpeg.begin() + static_cast<std::ptrdiff_t>(apBegin + 2 + app1Len), jpeg.end());
  Chk(jpeg[apBegin] == 0xFF && jpeg[apBegin + 1] == 0xE1 && app1Len == ex.size() + 2 && stripped == jpegOriginal, "the APP1 length counts itself and the payload; without the segment the file is the original");
  Bytes bare = BaseJpeg(false);
  Chk(os::JpegTagSrgb(bare) && bare.size() > 6 && bare[2] == 0xFF && bare[3] == 0xE1 && ReadSegments(bare, &seg, &sos) && seg.size() == 2 && seg[0].marker == 0xE1 && seg[1].marker == 0xDB, "a JPEG without APP0 gets the APP1 segment right after SOI");
  Bytes longNotPng(60, 0), longNotJpeg(60, 0xFF);
  longNotPng[11] = 13;
  std::memcpy(&longNotPng[12], "IHDR", 4);
  longNotJpeg[0] = 0xFE;
  longNotJpeg[1] = 0xD8;
  const Bytes lnpKeep = longNotPng, lnjKeep = longNotJpeg;
  Chk(!os::PngTagSrgb(longNotPng) && longNotPng == lnpKeep && !os::JpegTagSrgb(longNotJpeg) && longNotJpeg == lnjKeep, "a long buffer with an IHDR-like head but no PNG signature, and one with an FF D8-like head but no SOI, are refused unchanged");
  Bytes p2c = BasePng(), e2, soi = {0xFF, 0xD8};
  const Bytes p2Keep = p2c;
  Chk(!os::JpegTagSrgb(p2c) && !os::JpegTagSrgb(e2) && !os::JpegTagSrgb(soi) && p2c == p2Keep && soi.size() == 2, "a PNG, an empty file and a lone SOI are refused for the JPEG tag");
#ifdef DINO8_TEST_HAS_IMAGEIO
  {
    std::vector<unsigned char> rgb = {10, 20, 30, 200, 100, 50, 0, 255, 128, 7, 8, 9}, pngBytes;
    std::string err;
    dino8::app::Image before, after;
    const bool made = dino8::app::EncodePng(2, 2, rgb, pngBytes, err);
    Bytes tagged(pngBytes.begin(), pngBytes.end());
    const bool ok = made && os::PngTagSrgb(tagged);
    const std::string path = "sq26_srgb_tag_probe.png";
    bool same = false;
    if (ok) {
      FILE* f = std::fopen(path.c_str(), "wb");
      if (f) { std::fwrite(tagged.data(), 1, tagged.size(), f); std::fclose(f); }
      dino8::app::Image img;
      std::string e2s;
      const bool loaded = dino8::app::LoadImageFile(path, img, e2s);
      std::remove(path.c_str());
      same = loaded && img.width == 2 && img.height == 2 && img.rgba.size() == 16;
      for (int i = 0; same && i < 4; ++i) same = img.rgba[i * 4] == rgb[i * 3] && img.rgba[i * 4 + 1] == rgb[i * 3 + 1] && img.rgba[i * 4 + 2] == rgb[i * 3 + 2];
    }
    Chk(same, "a PNG written by the application's encoder, tagged sRGB, still decodes to the same pixels");
  }
#endif
}

// EXPORT-0015 (render metadata). Clauses (position (1.5, -2.25, 1.6), target (0, 10, 1.6), roll 12.5, focal 35, sensor 36, time 17.25 h, date 2026-12-21): the entries are, in this order, 'Camera Position' = '1.5
// -2.25 1.6', 'Camera Target' = '0 10 1.6', 'Camera Roll' = '12.5', 'Focal Length' = '35', 'Sensor Width' = '36', 'Time of Day' = '17.25' and 'Date' = '2026-12-21'; the date is zero padded ('0987-06-05'); a number
// with more digits (0.1 + 0.2, 1/3, 12345.6789012) reads back within 1e-9 of its value; in a PNG the seven entries are tEXt chunks right after IHDR, in list order, each 'keyword 0 text' with a valid CRC, before IDAT;
// removing the tEXt chunks gives the original file; a tEXt keyword of 79 characters is accepted, an empty one, 80 characters, one with a leading or trailing or doubled space and text with a zero byte are refused
// (the file unchanged); keyword characters 32..126 and 161..255 are allowed, 127, 160, controls and zero refused; text with Latin-1 characters is stored byte for byte.
D8_EXTRA_TEST(Sq26OutscapeExportedPngCarriesCameraAndTimeSettings) {
  os::RenderMetadata m;
  m.position[0] = 1.5; m.position[1] = -2.25; m.position[2] = 1.6;
  m.target[0] = 0; m.target[1] = 10; m.target[2] = 1.6;
  m.rollDegrees = 12.5; m.focalMm = 35; m.sensorMm = 36; m.timeOfDayHours = 17.25; m.year = 2026; m.month = 12; m.day = 21;
  const auto e = os::RenderMetadataEntries(m);
  const char* keys[7] = {"Camera Position", "Camera Target", "Camera Roll", "Focal Length", "Sensor Width", "Time of Day", "Date"};
  const char* vals[7] = {"1.5 -2.25 1.6", "0 10 1.6", "12.5", "35", "36", "17.25", "2026-12-21"};
  bool same = e.size() == 7;
  for (int i = 0; same && i < 7; ++i) same = e[i].first == keys[i] && e[i].second == vals[i];
  Chk(same, "the seven entries read Camera Position, Camera Target, Camera Roll, Focal Length, Sensor Width, Time of Day, Date with their values");
  os::RenderMetadata d;
  d.year = 987; d.month = 6; d.day = 5;
  Chk(os::RenderMetadataEntries(d)[6].second == "0987-06-05", "the date is zero padded: 0987-06-05");
  os::RenderMetadata r;
  r.position[0] = 0.1 + 0.2; r.position[1] = 1.0 / 3.0; r.position[2] = 12345.6789012;
  const std::string pos = os::RenderMetadataEntries(r)[0].second;
  char* end = nullptr;
  const double a = std::strtod(pos.c_str(), &end);
  const double b = std::strtod(end, &end);
  const double c = std::strtod(end, &end);
  Chk(std::fabs(a - 0.30000000000000004) <= 1e-9 && std::fabs(b - 1.0 / 3.0) <= 1e-9 && std::fabs(c - 12345.6789012) <= 1e-9 * 12345.6789012 && *end == '\0', "numbers with many digits read back within 1e-9 relative");
  Bytes png = BasePng();
  const Bytes original = png;
  Chk(os::PngAddRenderMetadata(png, m), "the metadata is written into a PNG");
  std::vector<Chunk> cs;
  Chk(ReadChunks(png, &cs) && cs.size() == 10 && cs[0].type == "IHDR" && cs[8].type == "IDAT" && cs[9].type == "IEND", "ten chunks: IHDR, seven tEXt, IDAT, IEND");
  bool texts = cs.size() == 10;
  for (int i = 0; texts && i < 7; ++i) {
    const Chunk& ch = cs[1 + i];
    const std::string want = std::string(keys[i]) + '\0' + vals[i];
    texts = ch.type == "tEXt" && ch.crcOk && std::string(ch.data.begin(), ch.data.end()) == want;
  }
  Chk(texts, "each tEXt chunk holds 'keyword, zero byte, text' in list order with a valid CRC");
  Chk(WithoutChunks(png, {"tEXt"}) == original, "without the tEXt chunks the file is the original");
  Bytes p = BasePng();
  const std::string k79(79, 'k');
  Chk(os::PngAddText(p, k79, "x") && ReadChunks(p, &cs) && cs.size() == 4 && cs[1].data.size() == 79 + 1 + 1, "a keyword of 79 characters is accepted");
  Bytes q = BasePng();
  Chk(!os::PngAddText(q, "", "x") && !os::PngAddText(q, std::string(80, 'k'), "x") && !os::PngAddText(q, " lead", "x") && !os::PngAddText(q, "trail ", "x") && !os::PngAddText(q, "two  spaces", "x") && !os::PngAddText(q, "tab\tkey", "x") && !os::PngAddText(q, "key", std::string("a\0b", 3)) && q == original, "an empty or 80-character keyword, edge or doubled spaces, a control character and a zero byte in the text are refused");
  Chk(os::RenderMetadataEntries(r)[0].second.substr(os::RenderMetadataEntries(r)[0].second.find(' ') + 1, 11) == "0.333333333", "the digits are 9 significant: 1/3 is written 0.333333333");
  Bytes kb = BasePng();
  Chk(os::PngAddText(kb, "tilde~key", "x") && os::PngAddText(kb, "k\xA1", "x") && os::PngAddText(kb, "k\xFF", "x") && !os::PngAddText(kb, "k\xA0", "x") && !os::PngAddText(kb, "k\x7F", "x") && !os::PngAddText(kb, "k\x1F", "x") && !os::PngAddText(kb, std::string("k\0j", 3), "x"), "a keyword may use the characters 32..126 and 161..255 ('~' and a Latin-1 inverted exclamation mark are fine); 127, 160, controls and a zero byte are refused");
  Bytes l = BasePng();
  Chk(os::PngAddText(l, "Note", "caf\xE9") && ReadChunks(l, &cs) && cs[1].data == Bytes({'N', 'o', 't', 'e', 0, 'c', 'a', 'f', 0xE9}), "Latin-1 text is stored byte for byte");
  Bytes bad = BaseJpeg(true);
  const Bytes badKeep = bad;
  Chk(!os::PngAddRenderMetadata(bad, m) && bad == badKeep && !os::PngAddText(bad, "Key", "v"), "a file that is not a PNG is refused and unchanged");
}

// PANO-0008 (panorama tags). Clauses: for 8192 x 4096 the packet is well-formed XML and holds the namespace http://ns.google.com/photos/1.0/panorama/, UsePanoramaViewer True, ProjectionType equirectangular,
// FullPanoWidthPixels 8192, FullPanoHeightPixels 4096, CroppedAreaImageWidthPixels 8192, CroppedAreaImageHeightPixels 4096 and CroppedAreaLeftPixels and CroppedAreaTopPixels 0; other sizes (2 x 1, 6000 x 3000)
// carry their own numbers; a width other than twice the height (4096 x 4096, 8192 x 4095), a width below 2 and a height below 1 give an empty packet; in a JPEG the packet is an APP1 segment after
// the JFIF segment whose payload is 'http://ns.adobe.com/xap/1.0/' + 0 + the packet and whose length counts itself and the payload, removing it gives the original bytes; in a PNG the packet is an iTXt chunk
// right after IHDR with the keyword 'XML:com.adobe.xmp', two zero flag bytes, empty language and translated keyword and the packet, with a valid CRC, removing it gives the original; a size that is not 2:1 is
// refused for both file kinds with the file unchanged; a payload over 65533 bytes is refused for a JPEG.
D8_EXTRA_TEST(Sq26OutscapePanoramaFilesCarryTheStandardTags) {
  const std::string x = os::PanoramaXmpPacket(8192, 4096);
  Chk(!x.empty() && WellFormed(x), "the packet for 8192 x 4096 is well-formed XML");
  Chk(x.find("xmlns:GPano=\"http://ns.google.com/photos/1.0/panorama/\"") != std::string::npos, "the packet declares the panorama namespace http://ns.google.com/photos/1.0/panorama/");
  Chk(TagValue(x, "GPano:UsePanoramaViewer") == "True" && TagValue(x, "GPano:ProjectionType") == "equirectangular", "UsePanoramaViewer is True and ProjectionType is equirectangular");
  Chk(TagValue(x, "GPano:FullPanoWidthPixels") == "8192" && TagValue(x, "GPano:FullPanoHeightPixels") == "4096" && TagValue(x, "GPano:CroppedAreaImageWidthPixels") == "8192" && TagValue(x, "GPano:CroppedAreaImageHeightPixels") == "4096", "the full and cropped sizes are 8192 x 4096");
  Chk(TagValue(x, "GPano:CroppedAreaLeftPixels") == "0" && TagValue(x, "GPano:CroppedAreaTopPixels") == "0", "the cropped area starts at 0, 0");
  const std::string y = os::PanoramaXmpPacket(6000, 3000), z = os::PanoramaXmpPacket(2, 1);
  Chk(WellFormed(y) && TagValue(y, "GPano:FullPanoWidthPixels") == "6000" && TagValue(y, "GPano:FullPanoHeightPixels") == "3000" && WellFormed(z) && TagValue(z, "GPano:FullPanoWidthPixels") == "2" && TagValue(z, "GPano:CroppedAreaImageHeightPixels") == "1", "other 2:1 sizes carry their own numbers");
  Chk(os::PanoramaXmpPacket(4096, 4096).empty() && os::PanoramaXmpPacket(8192, 4095).empty() && os::PanoramaXmpPacket(0, 0).empty() && os::PanoramaXmpPacket(-2, -1).empty() && os::PanoramaXmpPacket(1, 1).empty() && os::PanoramaXmpPacket(8192, 0).empty(), "a width other than twice the height, and non-positive sizes, give an empty packet");
  Bytes jpeg = BaseJpeg(true);
  const Bytes jpegOriginal = jpeg;
  Chk(os::JpegTagPanorama(jpeg, 8192, 4096), "a JPEG is tagged as a panorama");
  std::vector<Segment> seg;
  size_t sos = 0;
  Chk(ReadSegments(jpeg, &seg, &sos) && seg.size() == 3 && seg[0].marker == 0xE0 && seg[1].marker == 0xE1 && seg[2].marker == 0xDB, "the XMP segment follows the JFIF segment");
  const std::string idText = std::string("http://ns.adobe.com/xap/1.0/") + '\0';
  const std::string payload(seg[1].payload.begin(), seg[1].payload.end());
  Chk(payload == idText + x, "the payload is the XMP identifier, a zero byte and the packet");
  const size_t apBegin = 20;
  Bytes stripped(jpeg.begin(), jpeg.begin() + static_cast<std::ptrdiff_t>(apBegin));
  const size_t len = (size_t(jpeg[apBegin + 2]) << 8) | jpeg[apBegin + 3];
  stripped.insert(stripped.end(), jpeg.begin() + static_cast<std::ptrdiff_t>(apBegin + 2 + len), jpeg.end());
  Chk(len == payload.size() + 2 && stripped == jpegOriginal, "the segment length counts itself and the payload and the rest of the file is the original");
  Bytes png = BasePng();
  const Bytes pngOriginal = png;
  std::vector<Chunk> cs;
  Chk(os::PngTagPanorama(png, 8192, 4096) && ReadChunks(png, &cs) && cs.size() == 4 && cs[0].type == "IHDR" && cs[1].type == "iTXt" && cs[2].type == "IDAT" && cs[3].type == "IEND", "a PNG is tagged with an iTXt chunk right after IHDR");
  const std::string it(cs[1].data.begin(), cs[1].data.end());
  const std::string head = std::string("XML:com.adobe.xmp") + std::string(5, '\0');
  Chk(cs[1].crcOk && it == head + x, "the iTXt chunk holds keyword 'XML:com.adobe.xmp', zero, flag 0, method 0, empty language, empty translated keyword and the packet, with a valid CRC");
  Chk(WithoutChunks(png, {"iTXt"}) == pngOriginal, "without the iTXt chunk the PNG is the original");
  Bytes badJ = BaseJpeg(true), badP = BasePng();
  Chk(!os::JpegTagPanorama(badJ, 4096, 4096) && badJ == jpegOriginal && !os::PngTagPanorama(badP, 4096, 4096) && badP == pngOriginal && !os::PngTagPanorama(badP, 8192, 4095) && !os::JpegTagPanorama(badJ, 0, 0), "a size that is not 2:1 is refused for both file kinds and nothing changes");
  Bytes hugeJ = BaseJpeg(true);
  Chk(!os::JpegAddXmp(hugeJ, std::string(70000, 'x')) && hugeJ == jpegOriginal && os::JpegAddXmp(hugeJ, std::string(60000, 'x')) && hugeJ.size() > 60000, "an XMP payload that does not fit the 16-bit segment length is refused, a large one that fits is accepted");
  Bytes edgeJ = BaseJpeg(true);
  const Bytes edgeKeep = edgeJ;
  const std::string edgeOk(65504, 'p'), edgeBad(65505, 'p');
  Chk(os::JpegAddXmp(edgeJ, edgeOk) && edgeJ.size() == edgeKeep.size() + 4 + 29 + 65504 && edgeJ[20] == 0xFF && edgeJ[21] == 0xE1 && edgeJ[22] == 0xFF && edgeJ[23] == 0xFF, "the largest XMP payload (length field 65535) is accepted");
  Bytes edgeJ2 = BaseJpeg(true);
  Chk(!os::JpegAddXmp(edgeJ2, edgeBad) && edgeJ2 == edgeKeep, "one byte more is refused and the file unchanged");
  Bytes itx = BasePng();
  Chk(os::PngAddInternationalText(itx, "Titel", "gr\xC3\xBC\xC3\x9F" "e") && ReadChunks(itx, &cs) && cs.size() == 4 && cs[1].type == "iTXt" && cs[1].crcOk && cs[1].data == Bytes({'T', 'i', 't', 'e', 'l', 0, 0, 0, 0, 0, 'g', 'r', 0xC3, 0xBC, 0xC3, 0x9F, 'e'}), "an iTXt chunk holds keyword, 0, flag 0, method 0, empty language and translated keyword, then the UTF-8 text byte for byte");
  Bytes it2 = BasePng();
  Chk(!os::PngAddInternationalText(it2, "", "x") && !os::PngAddInternationalText(it2, std::string(80, 'k'), "x") && !os::PngAddInternationalText(it2, " k", "x") && !os::PngAddInternationalText(it2, "k  k", "x") && !os::PngAddInternationalText(it2, "k\x7F", "x") && it2 == pngOriginal && os::PngAddInternationalText(it2, std::string(79, 'k'), "x") && os::PngAddInternationalText(it2, "tilde~", "x"), "the iTXt keyword rules are those of tEXt: empty, 80 characters, edge or doubled spaces and code 127 are refused unchanged, 79 characters and '~' are accepted");
  Bytes notJpeg = BasePng();
  Chk(!os::JpegTagPanorama(notJpeg, 8192, 4096) && notJpeg == pngOriginal && !os::PngTagPanorama(badJ, 8192, 4096), "a file of the other kind is refused");
}
