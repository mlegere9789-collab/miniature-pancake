#include "dino8/kernel/las14.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>

namespace dino8::kernel {
namespace {

constexpr size_t kHeader14 = 375;

void PutU16(std::vector<unsigned char>& b, size_t at, uint16_t v) {
  b[at] = static_cast<unsigned char>(v & 0xFF);
  b[at + 1] = static_cast<unsigned char>(v >> 8);
}
void PutU32(std::vector<unsigned char>& b, size_t at, uint32_t v) {
  for (int i = 0; i < 4; ++i) b[at + static_cast<size_t>(i)] = static_cast<unsigned char>((v >> (8 * i)) & 0xFF);
}
void PutU64(std::vector<unsigned char>& b, size_t at, uint64_t v) {
  for (int i = 0; i < 8; ++i) b[at + static_cast<size_t>(i)] = static_cast<unsigned char>((v >> (8 * i)) & 0xFF);
}
void PutF64(std::vector<unsigned char>& b, size_t at, double v) {
  uint64_t u;
  std::memcpy(&u, &v, 8);
  PutU64(b, at, u);
}
uint16_t GetU16(const std::vector<unsigned char>& b, size_t at) { return static_cast<uint16_t>(b[at] | (b[at + 1] << 8)); }
uint32_t GetU32(const std::vector<unsigned char>& b, size_t at) {
  uint32_t v = 0;
  for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(b[at + static_cast<size_t>(i)]) << (8 * i);
  return v;
}
uint64_t GetU64(const std::vector<unsigned char>& b, size_t at) {
  uint64_t v = 0;
  for (int i = 0; i < 8; ++i) v |= static_cast<uint64_t>(b[at + static_cast<size_t>(i)]) << (8 * i);
  return v;
}
double GetF64(const std::vector<unsigned char>& b, size_t at) {
  const uint64_t u = GetU64(b, at);
  double v;
  std::memcpy(&v, &u, 8);
  return v;
}

void Fail(std::string* error, const std::string& m) {
  if (error) *error = m;
}

// Text in a fixed-width, zero-padded header field.
void PutText(std::vector<unsigned char>& b, size_t at, const std::string& text, size_t width) {
  for (size_t i = 0; i < text.size() && i < width; ++i) b[at + i] = static_cast<unsigned char>(text[i]);
}

size_t FormatLength(int fmt) {
  switch (fmt) {
    case 6: return 30;
    case 7: return 36;
    case 8: return 38;
    default: return 0;
  }
}

}  // namespace

Result SaveLas14(const PointCloud& cloud, const std::string& path, const Las14WriteOptions& options, std::string* error) {
  auto fail = [&](const std::string& m) {
    Fail(error, m);
    return Result::Failed;
  };
  const int n = cloud.PointCount();
  if (n <= 0) return fail("the cloud is empty");
  if (!std::isfinite(options.scale) || !(options.scale > 0.0)) return fail("the scale must be finite and positive");
  const LasChannels empty;
  const LasChannels& ch = options.channels ? *options.channels : empty;
  const size_t count = static_cast<size_t>(n);
  if ((!ch.intensity.empty() && ch.intensity.size() != count) || (!ch.classification.empty() && ch.classification.size() != count) ||
      (!ch.gps_time.empty() && ch.gps_time.size() != count) || (!ch.return_number.empty() && ch.return_number.size() != count) ||
      (!ch.number_of_returns.empty() && ch.number_of_returns.size() != count)) return fail("a channel does not have one value per point");
  for (unsigned char r : ch.return_number)
    if (r < 1 || r > 15) return fail("a return number is outside 1 to 15");
  for (unsigned char r : ch.number_of_returns)
    if (r < 1 || r > 15) return fail("a number of returns is outside 1 to 15");
  double lo[3] = {1e300, 1e300, 1e300}, hi[3] = {-1e300, -1e300, -1e300};
  for (int i = 0; i < n; ++i) {
    const Point3d p = cloud.PointAt(i);
    const double c[3] = {p.x, p.y, p.z};
    for (int k = 0; k < 3; ++k) {
      if (!std::isfinite(c[k])) return fail("a coordinate is not finite");
      lo[k] = std::min(lo[k], c[k]);
      hi[k] = std::max(hi[k], c[k]);
    }
  }
  for (int k = 0; k < 3; ++k)
    if ((hi[k] - lo[k]) / options.scale > 2147483647.0) return fail("the coordinate range does not fit 32 bits at this scale");
  const bool colors = options.write_colors && cloud.HasColors();
  const int fmt = colors ? 7 : 6;
  const size_t rec = FormatLength(fmt);
  std::vector<unsigned char> b(kHeader14 + count * rec, 0);
  PutText(b, 0, "LASF", 4);
  PutU16(b, 6, 0x0011);
  b[24] = 1;
  b[25] = 4;
  PutText(b, 26, "Dino 8 kernel", 32);
  PutText(b, 58, "Dino 8 LAS 1.4 writer", 32);
  PutU16(b, 90, 1);
  PutU16(b, 92, 2026);
  PutU16(b, 94, static_cast<uint16_t>(kHeader14));
  PutU32(b, 96, static_cast<uint32_t>(kHeader14));
  b[104] = static_cast<unsigned char>(fmt);
  PutU16(b, 105, static_cast<uint16_t>(rec));
  for (int k = 0; k < 3; ++k) {
    PutF64(b, 131 + 8 * static_cast<size_t>(k), options.scale);
    PutF64(b, 155 + 8 * static_cast<size_t>(k), lo[k]);
  }
  PutU64(b, 247, count);
  double smin[3] = {1e300, 1e300, 1e300}, smax[3] = {-1e300, -1e300, -1e300};
  uint64_t by_return[15] = {0};
  for (size_t i = 0; i < count; ++i) {
    const Point3d p = cloud.PointAt(static_cast<int>(i));
    const double c[3] = {p.x, p.y, p.z};
    unsigned char* r = &b[kHeader14 + i * rec];
    for (int k = 0; k < 3; ++k) {
      const double q = std::round((c[k] - lo[k]) / options.scale);
      const uint32_t u = static_cast<uint32_t>(static_cast<int32_t>(q));
      for (int j = 0; j < 4; ++j) r[4 * k + j] = static_cast<unsigned char>((u >> (8 * j)) & 0xFF);
      const double stored = q * options.scale + lo[k];
      smin[k] = std::min(smin[k], stored);
      smax[k] = std::max(smax[k], stored);
    }
    const uint16_t inten = ch.intensity.empty() ? 0 : ch.intensity[i];
    r[12] = static_cast<unsigned char>(inten & 0xFF);
    r[13] = static_cast<unsigned char>(inten >> 8);
    const unsigned rn = ch.return_number.empty() ? 1u : ch.return_number[i];
    const unsigned nr = ch.number_of_returns.empty() ? 1u : ch.number_of_returns[i];
    r[14] = static_cast<unsigned char>((rn & 15u) | ((nr & 15u) << 4));
    r[16] = ch.classification.empty() ? 0 : ch.classification[i];
    const double gps = ch.gps_time.empty() ? 0.0 : ch.gps_time[i];
    uint64_t gu;
    std::memcpy(&gu, &gps, 8);
    for (int j = 0; j < 8; ++j) r[22 + j] = static_cast<unsigned char>((gu >> (8 * j)) & 0xFF);
    if (colors) {
      const ON_Color col = cloud.ColorAt(static_cast<int>(i));
      const uint16_t rgb[3] = {static_cast<uint16_t>(col.Red() * 257), static_cast<uint16_t>(col.Green() * 257), static_cast<uint16_t>(col.Blue() * 257)};
      for (int k = 0; k < 3; ++k) {
        r[30 + 2 * k] = static_cast<unsigned char>(rgb[k] & 0xFF);
        r[31 + 2 * k] = static_cast<unsigned char>(rgb[k] >> 8);
      }
    }
    ++by_return[rn - 1];
  }
  PutF64(b, 179, smax[0]);
  PutF64(b, 187, smin[0]);
  PutF64(b, 195, smax[1]);
  PutF64(b, 203, smin[1]);
  PutF64(b, 211, smax[2]);
  PutF64(b, 219, smin[2]);
  for (int k = 0; k < 15; ++k) PutU64(b, 255 + 8 * static_cast<size_t>(k), by_return[k]);
  std::ofstream f(path, std::ios::binary);
  if (!f) return fail("the file cannot be opened for writing");
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
  if (!f) return fail("the file cannot be written");
  return Result::Ok;
}

Result LoadLas14(const std::string& path, PointCloud& out_cloud, LasChannels* channels, Las14Report* report, std::string* error) {
  auto fail = [&](const std::string& m) {
    Fail(error, m);
    return Result::Failed;
  };
  std::ifstream f(path, std::ios::binary);
  if (!f) return fail("the file cannot be opened");
  const std::vector<unsigned char> b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  if (b.size() < kHeader14) return fail("the file is shorter than a LAS 1.4 header");
  if (std::memcmp(b.data(), "LASF", 4) != 0) return fail("the signature is not LASF");
  if (b[24] != 1 || b[25] != 4) return fail("the version is not 1.4");
  if (GetU16(b, 94) < kHeader14) return fail("the header size is below 375");
  if (b[104] & 0x80) return fail("compressed point data is not supported");
  const int fmt = b[104];
  const size_t min_rec = FormatLength(fmt);
  if (min_rec == 0) return fail("the point data format is not 6, 7 or 8");
  const size_t rec = GetU16(b, 105);
  if (rec < min_rec) return fail("the record length is shorter than the format's");
  double scale[3], offset[3];
  for (int k = 0; k < 3; ++k) {
    scale[k] = GetF64(b, 131 + 8 * static_cast<size_t>(k));
    offset[k] = GetF64(b, 155 + 8 * static_cast<size_t>(k));
    if (!std::isfinite(scale[k]) || !(scale[k] > 0.0)) return fail("a scale is zero, negative or not finite");
    if (!std::isfinite(offset[k])) return fail("an offset is not finite");
  }
  const uint64_t count = GetU64(b, 247);
  if (count > 2147483647ull) return fail("the point count is above 2^31 - 1");
  const uint64_t start = GetU32(b, 96);
  if (start < GetU16(b, 94) || start > b.size()) return fail("the offset to the point data is outside the file");
  if ((b.size() - start) / rec < count) return fail("the file is shorter than its point count");
  PointCloud cloud;
  LasChannels ch;
  std::vector<ON_Color> colors;
  const bool has_rgb = fmt >= 7;
  for (uint64_t i = 0; i < count; ++i) {
    const size_t at = static_cast<size_t>(start + i * rec);
    double c[3];
    for (int k = 0; k < 3; ++k) {
      const int32_t q = static_cast<int32_t>(GetU32(b, at + 4 * static_cast<size_t>(k)));
      c[k] = q * scale[k] + offset[k];
    }
    cloud.AppendPoint(Point3d(c[0], c[1], c[2]));
    ch.intensity.push_back(GetU16(b, at + 12));
    ch.return_number.push_back(static_cast<unsigned char>(b[at + 14] & 15));
    ch.number_of_returns.push_back(static_cast<unsigned char>(b[at + 14] >> 4));
    ch.classification.push_back(b[at + 16]);
    ch.gps_time.push_back(GetF64(b, at + 22));
    if (has_rgb) {
      int v[3];
      for (int k = 0; k < 3; ++k) v[k] = (GetU16(b, at + 30 + 2 * static_cast<size_t>(k)) + 128) / 257;
      colors.push_back(ON_Color(std::min(v[0], 255), std::min(v[1], 255), std::min(v[2], 255)));
    }
  }
  if (has_rgb && !colors.empty()) cloud.SetColors(colors);
  if (report) {
    report->point_format = fmt;
    for (int k = 0; k < 3; ++k) {
      report->scale[k] = scale[k];
      report->offset[k] = offset[k];
    }
    report->point_count = count;
    report->global_encoding = GetU16(b, 6);
    report->has_colors = has_rgb;
    report->has_nir = fmt == 8;
  }
  if (channels) *channels = ch;
  out_cloud = std::move(cloud);
  return Result::Ok;
}

}  // namespace dino8::kernel
