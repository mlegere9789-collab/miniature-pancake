#include "dino8/kernel/shortest_text.h"
#include "dino8/kernel/analysis_export.h"

#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <fstream>

namespace dino8::kernel {

namespace {

bool Fail(std::string* error, const std::string& message) {
  if (error) *error = message;
  return false;
}

template <typename T>
std::string Shortest(T v) {
  if constexpr (std::is_floating_point_v<T>) {
    return dino8::kernel::ShortestFloatingText<T>(v);
  } else {
    char buf[64];
    const auto r = std::to_chars(buf, buf + sizeof(buf), v);
    return std::string(buf, r.ptr);
  }
}

std::string CsvField(const std::string& f) {
  if (f.find_first_of(",\"\r\n") == std::string::npos) return f;
  std::string q = "\"";
  for (char c : f) {
    if (c == '"') q += "\"\"";
    else q.push_back(c);
  }
  return q + "\"";
}

void Le(std::string& out, uint64_t v, int bytes) {
  for (int i = 0; i < bytes; ++i) out.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
}

void LeDouble(std::string& out, double d) {
  uint64_t u;
  std::memcpy(&u, &d, 8);
  Le(out, u, 8);
}

struct Entry {
  uint16_t tag, type;
  uint32_t count;
  uint32_t value;  // inline value or offset
};

}  // namespace

bool ValidateAnalysisGrid(const AnalysisGrid& g, std::string* error) {
  if (g.columns < 1 || g.rows < 1) return Fail(error, "grid has no cells");
  const uint64_t cells = static_cast<uint64_t>(g.columns) * static_cast<uint64_t>(g.rows);
  if (cells > 500000000ull) return Fail(error, "grid too large");
  if (g.values.size() != cells) return Fail(error, "number of values differs from columns * rows");
  if (!std::isfinite(g.origin_x) || !std::isfinite(g.origin_y)) return Fail(error, "origin is not finite");
  if (!std::isfinite(g.cell_width) || !std::isfinite(g.cell_height) || !(g.cell_width > 0) || !(g.cell_height > 0)) return Fail(error, "cell size must be positive");
  for (float v : g.values) {
    if (std::isinf(v)) return Fail(error, "a value is infinite");
  }
  return true;
}

bool WriteCsv(const std::vector<std::string>& header, const std::vector<std::vector<std::string>>& rows, std::string& out, std::string* error) {
  std::string text;
  auto record = [&](const std::vector<std::string>& r) {
    for (size_t i = 0; i < r.size(); ++i) {
      if (r[i].find('\0') != std::string::npos) return false;
      if (i != 0) text.push_back(',');
      text += CsvField(r[i]);
    }
    text += "\r\n";
    return true;
  };
  if (header.empty()) return Fail(error, "no columns");
  if (!record(header)) return Fail(error, "field with a NUL byte");
  for (const auto& r : rows) {
    if (r.size() != header.size()) return Fail(error, "row of another width than the header");
    if (!record(r)) return Fail(error, "field with a NUL byte");
  }
  out = std::move(text);
  return true;
}

bool AnalysisGridToCsv(const AnalysisGrid& g, std::string& out, std::string* error) {
  if (!ValidateAnalysisGrid(g, error)) return false;
  std::vector<std::vector<std::string>> rows;
  for (int r = 0; r < g.rows; ++r) {
    for (int c = 0; c < g.columns; ++c) {
      const float v = g.values[static_cast<size_t>(r) * static_cast<size_t>(g.columns) + static_cast<size_t>(c)];
      if (std::isnan(v)) continue;
      rows.push_back({Shortest(g.origin_x + (c + 0.5) * g.cell_width), Shortest(g.origin_y - (r + 0.5) * g.cell_height), Shortest(v)});
    }
  }
  return WriteCsv({"x", "y", g.name}, rows, out, error);
}

bool SaveAnalysisGeoTiff(const std::string& path, const AnalysisGrid& g, std::string* error) {
  if (!ValidateAnalysisGrid(g, error)) return false;
  if (g.epsg < 1 || g.epsg > 32766) return Fail(error, "EPSG code out of range");
  const uint64_t pixelBytes = static_cast<uint64_t>(g.columns) * static_cast<uint64_t>(g.rows) * 4;
  if (pixelBytes > 0x70000000ull) return Fail(error, "raster too large for a classic TIFF");
  std::string out;
  out += "II";
  Le(out, 42, 2);
  Le(out, 0, 4);  // IFD offset, patched below
  // Pixel data (one strip) directly after the header.
  const uint32_t stripOffset = 8;
  bool anyNoData = false;
  for (float v : g.values) {
    uint32_t u;
    std::memcpy(&u, &v, 4);
    if (std::isnan(v)) {
      u = 0x7FC00000u;
      anyNoData = true;
    }
    Le(out, u, 4);
  }
  const uint32_t scaleAt = static_cast<uint32_t>(out.size());
  LeDouble(out, g.cell_width);
  LeDouble(out, g.cell_height);
  LeDouble(out, 0.0);
  const uint32_t tieAt = static_cast<uint32_t>(out.size());
  for (double d : {0.0, 0.0, 0.0, g.origin_x, g.origin_y, 0.0}) LeDouble(out, d);
  const uint32_t keysAt = static_cast<uint32_t>(out.size());
  const uint16_t keys[16] = {1, 1, 0, 3, 1024, 0, 1, static_cast<uint16_t>(g.geographic ? 2 : 1), 1025, 0, 1, 1, static_cast<uint16_t>(g.geographic ? 2048 : 3072), 0, 1, static_cast<uint16_t>(g.epsg)};
  for (uint16_t k : keys) Le(out, k, 2);
  std::vector<Entry> e = {
      {256, 4, 1, static_cast<uint32_t>(g.columns)}, {257, 4, 1, static_cast<uint32_t>(g.rows)}, {258, 3, 1, 32}, {259, 3, 1, 1}, {262, 3, 1, 1}, {273, 4, 1, stripOffset},
      {277, 3, 1, 1}, {278, 4, 1, static_cast<uint32_t>(g.rows)}, {279, 4, 1, static_cast<uint32_t>(pixelBytes)}, {339, 3, 1, 3}, {33550, 12, 3, scaleAt}, {33922, 12, 6, tieAt}, {34735, 3, 16, keysAt}};
  // "nan" and its NUL are 4 bytes: stored in the value field itself, in file order.
  if (anyNoData) e.push_back({42113, 2, 4, static_cast<uint32_t>('n') | (static_cast<uint32_t>('a') << 8) | (static_cast<uint32_t>('n') << 16)});
  const uint32_t ifdAt = static_cast<uint32_t>(out.size());
  Le(out, e.size(), 2);
  for (const Entry& x : e) {
    Le(out, x.tag, 2);
    Le(out, x.type, 2);
    Le(out, x.count, 4);
    Le(out, x.value, 4);
  }
  Le(out, 0, 4);  // no further IFD
  for (int i = 0; i < 4; ++i) out[4 + static_cast<size_t>(i)] = static_cast<char>((ifdAt >> (8 * i)) & 0xFF);
  std::ofstream f(path, std::ios::binary);
  if (!f) return Fail(error, "cannot write " + path);
  f.write(out.data(), static_cast<std::streamsize>(out.size()));
  return f ? true : Fail(error, "write failed");
}

}  // namespace dino8::kernel
