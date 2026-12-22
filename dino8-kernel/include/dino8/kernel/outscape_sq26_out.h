#pragma once

// Outscape part eleven (wave 26): image size choice, the batch plan of file names for all saved views, the export report, and texture sampling with wrap modes. Header-only and free of the
// document model, like outscape_calc.h.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace dino8::kernel::outscape {

// ---- Image size --------------------------------------------------------------------------------------------------------------------
struct ImageSize { int width = 0, height = 0; };
struct SizePreset { const char* name; int width, height; };
constexpr int kMaxImageSide = 16384;
// The preset list: HD 1280 x 720 (SMPTE 296M), Full HD 1920 x 1080 (ITU-R BT.709), QHD 2560 x 1440, UHD 4K 3840 x 2160 and UHD 8K 7680 x 4320 (ITU-R BT.2020), DCI 2K 2048 x 1080 and DCI 4K 4096 x 2160
// (Digital Cinema Initiatives), Square 1080 x 1080.
inline const std::vector<SizePreset>& ImageSizePresets() {
  static const std::vector<SizePreset> p = {{"HD", 1280, 720},        {"Full HD", 1920, 1080},   {"QHD", 2560, 1440},       {"UHD 4K", 3840, 2160},
                                            {"UHD 8K", 7680, 4320},   {"DCI 2K", 2048, 1080},    {"DCI 4K", 4096, 2160},    {"Square", 1080, 1080}};
  return p;
}
// A preset by name, compared without regard to letter case; false (and *out untouched) for an unknown name.
inline bool FindImageSizePreset(const std::string& name, ImageSize* out) {
  auto lower = [](std::string s) { for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
  const std::string want = lower(name);
  for (const SizePreset& p : ImageSizePresets())
    if (lower(p.name) == want) {
      out->width = p.width;
      out->height = p.height;
      return true;
    }
  return false;
}
// A typed size "W x H": two whole numbers written with digits only, separated by x, X, the multiplication sign (UTF-8) or *, with blanks allowed at both ends and around the separator. Each number
// must be 1 to 16384. Anything else (a sign, a decimal point, a missing number, 0, a number above the limit, text after the height, no separator) is refused and *out is left alone.
inline bool ParseImageSize(const std::string& text, ImageSize* out) {
  size_t i = 0;
  auto skipBlanks = [&]() { while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) ++i; };
  auto number = [&](int* v) {
    if (i >= text.size() || !std::isdigit(static_cast<unsigned char>(text[i]))) return false;
    long long n = 0;
    while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) {
      n = n * 10 + (text[i] - '0');
      if (n > kMaxImageSide) return false;
      ++i;
    }
    if (n < 1) return false;
    *v = static_cast<int>(n);
    return true;
  };
  int w = 0, h = 0;
  skipBlanks();
  if (!number(&w)) return false;
  skipBlanks();
  if (i < text.size() && (text[i] == 'x' || text[i] == 'X' || text[i] == '*')) ++i;
  else if (i + 1 < text.size() && static_cast<unsigned char>(text[i]) == 0xC3 && static_cast<unsigned char>(text[i + 1]) == 0x97) i += 2;
  else return false;
  skipBlanks();
  if (!number(&h)) return false;
  skipBlanks();
  if (i != text.size()) return false;
  out->width = w;
  out->height = h;
  return true;
}

// ---- Batch plan of file names -------------------------------------------------------------------------------------------------------
// The file name stem for a view name: the characters \ / : * ? " < > | and every character below 32 become '_', blanks at both ends and dots at the end are dropped, a name that is then empty
// becomes "view", and a name that a common file system reserves for a device (CON, PRN, AUX, NUL, COM1 to COM9, LPT1 to LPT9, in any letter case, alone) gets an '_' appended.
inline std::string SafeFileStem(const std::string& name) {
  std::string s = name;
  for (char& c : s) {
    const unsigned char u = static_cast<unsigned char>(c);
    if (u < 32 || c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') c = '_';
  }
  size_t a = 0, b = s.size();
  while (a < b && s[a] == ' ') ++a;
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '.')) --b;
  s = s.substr(a, b - a);
  if (s.empty()) return "view";
  std::string up;
  for (char c : s) up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  const bool reserved = up == "CON" || up == "PRN" || up == "AUX" || up == "NUL" || (up.size() == 4 && (up.compare(0, 3, "COM") == 0 || up.compare(0, 3, "LPT") == 0) && up[3] >= '1' && up[3] <= '9');
  return reserved ? s + "_" : s;
}
// The plan for rendering all saved views in one run: one file name per view, in the order of the views, each the safe stem of the view name plus `extension` (given with its dot). A name that
// equals an earlier one in the plan or a name in `existingFiles` (compared without regard to letter case, as common file systems do) gets the suffix _2, _3, ... on its stem, the first free one.
inline std::vector<std::string> BatchExportPlan(const std::vector<std::string>& viewNames, const std::string& extension, const std::vector<std::string>& existingFiles) {
  auto lower = [](std::string s) { for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
  std::vector<std::string> taken;
  for (const std::string& e : existingFiles) taken.push_back(lower(e));
  auto isTaken = [&](const std::string& f) { return std::find(taken.begin(), taken.end(), lower(f)) != taken.end(); };
  std::vector<std::string> plan;
  for (const std::string& v : viewNames) {
    const std::string stem = SafeFileStem(v);
    std::string file = stem + extension;
    for (int n = 2; isTaken(file); ++n) file = stem + "_" + std::to_string(n) + extension;
    taken.push_back(lower(file));
    plan.push_back(file);
  }
  return plan;
}

// ---- Export report -----------------------------------------------------------------------------------------------------------------
// A byte count for people: below 1024 as "N B", else the value in the largest binary unit that keeps it at 1 or more (KiB, MiB, GiB, TiB; IEC 80000-13) with one decimal ("1.5 KiB"); a value that would round to 1024.0 moves up to the next unit (1048575 bytes is "1.0 MiB"). A negative count is 0.
inline std::string FormatByteSize(long long bytes) {
  if (bytes < 1024) return std::to_string(std::max(bytes, 0LL)) + " B";
  static const char* units[] = {"KiB", "MiB", "GiB", "TiB"};
  double v = static_cast<double>(bytes) / 1024.0;
  int u = 0;
  while (std::floor(v * 10.0 + 0.5) / 10.0 >= 1024.0 && u < 3) {
    v /= 1024.0;
    ++u;
  }
  char buf[48];
  std::snprintf(buf, sizeof buf, "%.1f %s", v, units[u]);
  return buf;
}
struct ReportFile { std::string name; long long bytes = 0; int width = 0, height = 0; std::string format; };
// The short report after an export: "No files exported" for an empty list, else the first line "Exported N file(s), total S" (N files, S the byte sizes added up, written as above; "1 file" for one)
// and then one line per file in order: name, two blanks, "W x H", two blanks, the format, two blanks, the size; lines are separated by a line feed, with none at the end.
inline std::string ExportReport(const std::vector<ReportFile>& files) {
  if (files.empty()) return "No files exported";
  long long total = 0;
  for (const ReportFile& f : files) total += std::max(f.bytes, 0LL);
  std::string out = "Exported " + std::to_string(files.size()) + (files.size() == 1 ? " file" : " files") + ", total " + FormatByteSize(total);
  for (const ReportFile& f : files)
    out += "\n" + f.name + "  " + std::to_string(f.width) + " x " + std::to_string(f.height) + "  " + f.format + "  " + FormatByteSize(f.bytes);
  return out;
}

// ---- Texture sampling with wrap modes --------------------------------------------------------------------------------------------------
// A single-channel texture of width x height texels (top-down rows) read at texture coordinates (u, v) with u and v running 0..1 across the whole image, texel (i, j) having its centre at ((i + 1/2) / width,
// (j + 1/2) / height); the value is the bilinear mix of the four texels around the point. Outside 0..1 the texture continues by the wrap mode: Repeat (the image tiles, so a seamless image shows no seam at the
// edge), Clamp (the edge texels repeat) or Mirror (the image is reflected at every edge, with the period 2). A texture of the wrong size gives 0.
enum class TextureWrap { Repeat, Clamp, Mirror };
inline double SampleTextureBilinear(const std::vector<double>& texels, int width, int height, double u, double v, TextureWrap wrap) {
  if (width < 1 || height < 1 || texels.size() != static_cast<size_t>(width) * static_cast<size_t>(height)) return 0.0;
  auto index = [&](long long i, int n) -> int {
    if (wrap == TextureWrap::Clamp) return static_cast<int>(std::min<long long>(std::max<long long>(i, 0), n - 1));
    if (wrap == TextureWrap::Repeat) return static_cast<int>(((i % n) + n) % n);
    const long long period = 2LL * n;
    const long long m = ((i % period) + period) % period;
    return static_cast<int>(m < n ? m : period - 1 - m);
  };
  const double fx = u * width - 0.5, fy = v * height - 0.5;
  const double ix = std::floor(fx), iy = std::floor(fy);
  const double ax = fx - ix, ay = fy - iy;
  const long long x0 = static_cast<long long>(ix), y0 = static_cast<long long>(iy);
  auto t = [&](long long x, long long y) { return texels[static_cast<size_t>(index(y, height)) * width + static_cast<size_t>(index(x, width))]; };
  return (t(x0, y0) * (1 - ax) + t(x0 + 1, y0) * ax) * (1 - ay) + (t(x0, y0 + 1) * (1 - ax) + t(x0 + 1, y0 + 1) * ax) * ay;
}

}  // namespace dino8::kernel::outscape
