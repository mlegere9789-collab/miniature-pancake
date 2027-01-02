#pragma once

// Outscape image export: the output file name, the safe-write decision, the PNG colour-space and metadata chunks, the offered frame rates and video
// sizes, and the tiling of an image too large to render in one piece. Header-only and free of the document model, like outscape_calc.h.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::outscape {

// ---- Output file name ---------------------------------------------------------------------------------------------------
enum class ImageFormat { Png, Jpeg, Tga, Exr };
inline const char* ImageFormatExtension(ImageFormat f) {
  switch (f) {
    case ImageFormat::Png: return "png";
    case ImageFormat::Jpeg: return "jpg";
    case ImageFormat::Tga: return "tga";
    case ImageFormat::Exr: return "exr";
  }
  return "png";
}
struct ExportTime { int year = 1970, month = 1, day = 1, hour = 0, minute = 0, second = 0; };
// The name of an exported file: the view name with every character outside letters, digits, '.', '-' and '_' (bytes of non-ASCII letters are kept) replaced by an
// underscore and leading dots removed (an empty result is "view"), then '_', the time stamp YYYYMMDD-HHMMSS (zero padded), and the extension of the format:
// "Living Room" at 2026-12-21 14:05:09 as PNG is "Living_Room_20261221-140509.png". Another second or another view gives another name.
inline std::string ExportFileName(const std::string& viewName, const ExportTime& t, ImageFormat format) {
  std::string base;
  for (unsigned char c : viewName) {
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_' || c >= 0x80;
    base.push_back(ok ? static_cast<char>(c) : '_');
  }
  size_t lead = 0;
  while (lead < base.size() && base[lead] == '.') ++lead;
  base = base.substr(lead);
  if (base.empty()) base = "view";
  char stamp[32];
  std::snprintf(stamp, sizeof stamp, "%04d%02d%02d-%02d%02d%02d", t.year, t.month, t.day, t.hour, t.minute, t.second);
  return base + "_" + stamp + "." + ImageFormatExtension(format);
}
// What to do when the export writes `path`: write at once when nothing is there, otherwise ask the user; never replace an existing file on its own.
enum class ExportAction { Write, AskBeforeOverwrite };
inline ExportAction PlanExportWrite(bool targetExists) { return targetExists ? ExportAction::AskBeforeOverwrite : ExportAction::Write; }
// The name to use when the user declines to overwrite: the name with "-2", "-3", ... put before the extension until `exists` says the name is free.
inline std::string FirstFreeExportName(const std::string& name, const std::function<bool(const std::string&)>& exists) {
  if (!exists(name)) return name;
  const size_t dot = name.rfind('.');
  const std::string stem = dot == std::string::npos ? name : name.substr(0, dot), ext = dot == std::string::npos ? "" : name.substr(dot);
  for (int n = 2; n < 100000; ++n) {
    const std::string candidate = stem + "-" + std::to_string(n) + ext;
    if (!exists(candidate)) return candidate;
  }
  return name;
}

// ---- PNG colour space and metadata ----------------------------------------------------------------------------------------
// CRC-32 of the PNG specification (polynomial 0xEDB88320, initial and final xor 0xFFFFFFFF) over the chunk type and data.
inline uint32_t PngCrc32(const uint8_t* data, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i) {
    c ^= data[i];
    for (int k = 0; k < 8; ++k) c = (c & 1u) ? (c >> 1) ^ 0xEDB88320u : c >> 1;
  }
  return c ^ 0xFFFFFFFFu;
}
struct PngMetadata {
  bool srgb = true;                                        // tag the image as sRGB (sRGB chunk with perceptual intent, plus the gAMA and cHRM values of the sRGB specification)
  std::vector<std::pair<std::string, std::string>> text;  // tEXt chunks: keyword (1 to 79 Latin-1 characters) and text
};
inline void PngAppendChunk(std::vector<uint8_t>* out, const char type[4], const std::vector<uint8_t>& body) {
  auto be32 = [&](uint32_t v) { for (int s = 24; s >= 0; s -= 8) out->push_back(static_cast<uint8_t>(v >> s)); };
  be32(static_cast<uint32_t>(body.size()));
  std::vector<uint8_t> crcIn(type, type + 4);
  crcIn.insert(crcIn.end(), body.begin(), body.end());
  out->insert(out->end(), crcIn.begin(), crcIn.end());
  be32(PngCrc32(crcIn.data(), crcIn.size()));
}
// The PNG with the colour-space and text chunks added right after its IHDR chunk, so they come before any palette and image data as the specification
// requires: sRGB (one byte, rendering intent 0 = perceptual), gAMA 45455 (gamma 0.45455), cHRM with the sRGB primaries and D65 white point (white 31270 32900, red
// 64000 33000, green 30000 60000, blue 15000 6000), then the tEXt chunks in the order given. The rest of the file is copied unchanged. Refused with a message
// when the bytes are not a PNG whose first chunk is IHDR, when the image already carries an sRGB or iCCP chunk (a PNG must not hold both a profile and the sRGB tag),
// or when a keyword is empty, longer than 79 characters, has a leading or trailing space or holds a zero byte, or a text holds a zero byte.
inline bool PngAddMetadata(const std::vector<uint8_t>& png, const PngMetadata& meta, std::vector<uint8_t>* out, std::string* error) {
  auto fail = [&](const char* why) { if (error) *error = why; return false; };
  static const uint8_t kSig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
  if (png.size() < 8 + 12 + 13 || !std::equal(kSig, kSig + 8, png.begin())) return fail("not a PNG file");
  auto rd32 = [&](size_t at) { return (static_cast<uint32_t>(png[at]) << 24) | (static_cast<uint32_t>(png[at + 1]) << 16) | (static_cast<uint32_t>(png[at + 2]) << 8) | png[at + 3]; };
  if (rd32(8) != 13 || png[12] != 'I' || png[13] != 'H' || png[14] != 'D' || png[15] != 'R') return fail("the first chunk is not IHDR");
  for (size_t at = 8; at + 12 <= png.size();) {
    const uint32_t len = rd32(at);
    if (png[at + 4] == 's' && png[at + 5] == 'R' && png[at + 6] == 'G' && png[at + 7] == 'B') return fail("the image already carries an sRGB chunk");
    if (png[at + 4] == 'i' && png[at + 5] == 'C' && png[at + 6] == 'C' && png[at + 7] == 'P') return fail("the image already carries an ICC profile");
    at += 12 + static_cast<size_t>(len);
  }
  for (const auto& kv : meta.text) {
    const std::string& k = kv.first;
    if (k.empty() || k.size() > 79 || k.front() == ' ' || k.back() == ' ' || k.find('\0') != std::string::npos) return fail("bad tEXt keyword");
    if (kv.second.find('\0') != std::string::npos) return fail("a tEXt text must not hold a zero byte");
  }
  std::vector<uint8_t> res(png.begin(), png.begin() + 8 + 12 + 13);
  if (meta.srgb) {
    PngAppendChunk(&res, "sRGB", {0});
    auto be = [](std::initializer_list<uint32_t> v) { std::vector<uint8_t> b; for (uint32_t x : v) for (int s = 24; s >= 0; s -= 8) b.push_back(static_cast<uint8_t>(x >> s)); return b; };
    PngAppendChunk(&res, "gAMA", be({45455}));
    PngAppendChunk(&res, "cHRM", be({31270, 32900, 64000, 33000, 30000, 60000, 15000, 6000}));
  }
  for (const auto& kv : meta.text) {
    std::vector<uint8_t> body(kv.first.begin(), kv.first.end());
    body.push_back(0);
    body.insert(body.end(), kv.second.begin(), kv.second.end());
    PngAppendChunk(&res, "tEXt", body);
  }
  res.insert(res.end(), png.begin() + 8 + 12 + 13, png.end());
  *out = res;
  return true;
}
struct ExportCameraInfo {
  double positionX = 0, positionY = 0, positionZ = 0, targetX = 0, targetY = 0, targetZ = 0, fieldOfViewDeg = 60.0;
};
// Day of the week (0 = Sunday) of a date in the Gregorian calendar.
inline int WeekdayOfDate(int year, int month, int day) {
  static const int t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  const int y = month < 3 ? year - 1 : year;
  return (y + y / 4 - y / 100 + y / 400 + t[month - 1] + day) % 7;
}
// The text chunks an exported image carries: "Creation Time" in the RFC 1123 layout the PNG specification recommends ("Mon, 21 Dec 2026 14:05:09 +0000": the
// time stamp is read as universal time), "Dino8 Time" as ISO 8601 (2026-12-21T14:05:09), and the camera as "Dino8 Camera Position" and "Dino8 Camera Target"
// ("x y z" with up to nine significant digits) and "Dino8 Camera Field Of View" (degrees).
inline std::vector<std::pair<std::string, std::string>> ExportTextChunks(const ExportCameraInfo& c, const ExportTime& t) {
  static const char* const kDay[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  static const char* const kMon[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  char b[160];
  std::vector<std::pair<std::string, std::string>> r;
  const int m = t.month >= 1 && t.month <= 12 ? t.month : 1;
  std::snprintf(b, sizeof b, "%s, %02d %s %04d %02d:%02d:%02d +0000", kDay[WeekdayOfDate(t.year, m, t.day)], t.day, kMon[m - 1], t.year, t.hour, t.minute, t.second);
  r.emplace_back("Creation Time", b);
  std::snprintf(b, sizeof b, "%04d-%02d-%02dT%02d:%02d:%02d", t.year, t.month, t.day, t.hour, t.minute, t.second);
  r.emplace_back("Dino8 Time", b);
  std::snprintf(b, sizeof b, "%.9g %.9g %.9g", c.positionX, c.positionY, c.positionZ);
  r.emplace_back("Dino8 Camera Position", b);
  std::snprintf(b, sizeof b, "%.9g %.9g %.9g", c.targetX, c.targetY, c.targetZ);
  r.emplace_back("Dino8 Camera Target", b);
  std::snprintf(b, sizeof b, "%.9g", c.fieldOfViewDeg);
  r.emplace_back("Dino8 Camera Field Of View", b);
  return r;
}

// ---- Offered video settings ---------------------------------------------------------------------------------------------------
inline const std::vector<double>& OfferedFrameRates() {
  static const std::vector<double> r = {24.0, 25.0, 30.0, 60.0};
  return r;
}
inline bool IsOfferedFrameRate(double fps) {
  for (double r : OfferedFrameRates())
    if (fps == r) return true;
  return false;
}
struct VideoSize { int width = 0, height = 0; };
inline const std::vector<VideoSize>& OfferedVideoSizes() {
  static const std::vector<VideoSize> s = {{1280, 720}, {1920, 1080}, {3840, 2160}};
  return s;
}
inline bool IsOfferedVideoSize(int width, int height) {
  for (const VideoSize& s : OfferedVideoSizes())
    if (s.width == width && s.height == height) return true;
  return false;
}

// ---- Tiled rendering ---------------------------------------------------------------------------------------------------------
struct ImageTile { int x0 = 0, y0 = 0, w = 0, h = 0; };
// The tiles of a width x height image when one tile may hold at most `maxTilePixels` pixels: squares of side floor(sqrt(max)) from the top-left corner, in
// row-major order, the last column and row cut short at the image edge, so every pixel lies in exactly one tile and no tile is larger than the limit. An image that fits is
// one tile; a size below 1 x 1 or a limit below 1 gives no tiles.
inline std::vector<ImageTile> PlanTiles(int width, int height, long long maxTilePixels) {
  std::vector<ImageTile> t;
  if (width < 1 || height < 1 || maxTilePixels < 1) return t;
  long long side = 1;
  while ((side + 1) * (side + 1) <= maxTilePixels) ++side;
  for (long long y = 0; y < height; y += side)
    for (long long x = 0; x < width; x += side)
      t.push_back({static_cast<int>(x), static_cast<int>(y), static_cast<int>(std::min<long long>(side, width - x)), static_cast<int>(std::min<long long>(side, height - y))});
  return t;
}
// Renders the image tile by tile and stitches it: for each tile the callback is asked for the pixels of the tile grown by `apron` pixels on every side (kept inside the
// image; the callback gets x0, y0, w, h of that region and returns w x h values row-major), and the part that belongs to the tile is copied to its place. An apron at
// least as wide as the reach of the effect being rendered (a blur of radius r needs r) makes the stitched image equal the image rendered in one piece.
inline std::vector<double> RenderTiled(int width, int height, long long maxTilePixels, int apron,
                                       const std::function<std::vector<double>(int, int, int, int)>& renderRegion) {
  std::vector<double> out(width > 0 && height > 0 ? static_cast<size_t>(width) * height : 0, 0.0);
  const int a = apron < 0 ? 0 : apron;
  for (const ImageTile& t : PlanTiles(width, height, maxTilePixels)) {
    const int rx0 = std::max(0, t.x0 - a), ry0 = std::max(0, t.y0 - a), rx1 = std::min(width, t.x0 + t.w + a), ry1 = std::min(height, t.y0 + t.h + a);
    const std::vector<double> region = renderRegion(rx0, ry0, rx1 - rx0, ry1 - ry0);
    for (int y = 0; y < t.h; ++y)
      for (int x = 0; x < t.w; ++x) out[static_cast<size_t>(t.y0 + y) * width + t.x0 + x] = region[static_cast<size_t>(t.y0 - ry0 + y) * (rx1 - rx0) + (t.x0 - rx0 + x)];
  }
  return out;
}

}  // namespace dino8::kernel::outscape
