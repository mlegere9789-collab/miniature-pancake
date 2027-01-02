#include "dino8/kernel/radiance_hdr.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

namespace dino8::kernel {

namespace {

bool Fail(std::string* error, const std::string& message) {
  if (error) *error = message;
  return false;
}

void EncodeChannelRle(std::string& out, const unsigned char* bytes, int count) {
  int i = 0;
  while (i < count) {
    // The next run of equal bytes starting at or after i.
    int run_start = i, run_len = 0;
    while (run_start < count) {
      run_len = 1;
      while (run_start + run_len < count && run_len < 127 && bytes[run_start + run_len] == bytes[run_start]) ++run_len;
      if (run_len >= 4) break;
      ++run_start;
    }
    if (run_start >= count) run_start = count;
    // Literal bytes before the run (at most 128 per packet).
    while (i < run_start) {
      const int n = std::min(128, run_start - i);
      out.push_back(static_cast<char>(n));
      out.append(reinterpret_cast<const char*>(bytes + i), static_cast<size_t>(n));
      i += n;
    }
    if (run_start < count) {
      out.push_back(static_cast<char>(128 + run_len));
      out.push_back(static_cast<char>(bytes[run_start]));
      i = run_start + run_len;
    }
  }
}

}  // namespace

void FloatToRgbe(float r, float g, float b, unsigned char out[4]) {
  r = r > 0 ? r : 0;
  g = g > 0 ? g : 0;
  b = b > 0 ? b : 0;
  const float m = std::max(r, std::max(g, b));
  if (m < 1e-32f) {
    out[0] = out[1] = out[2] = out[3] = 0;
    return;
  }
  int e = 0;
  const double f = std::frexp(static_cast<double>(m), &e);
  const double scale = f * 256.0 / static_cast<double>(m);
  out[0] = static_cast<unsigned char>(static_cast<double>(r) * scale);
  out[1] = static_cast<unsigned char>(static_cast<double>(g) * scale);
  out[2] = static_cast<unsigned char>(static_cast<double>(b) * scale);
  out[3] = static_cast<unsigned char>(e + 128);
}

void RgbeToFloat(const unsigned char in[4], float out[3]) {
  if (in[3] == 0) {
    out[0] = out[1] = out[2] = 0;
    return;
  }
  const double f = std::ldexp(1.0, static_cast<int>(in[3]) - (128 + 8));
  out[0] = static_cast<float>(in[0] * f);
  out[1] = static_cast<float>(in[1] * f);
  out[2] = static_cast<float>(in[2] * f);
}

bool EncodeRadianceHdr(const HdrImage& image, std::string& out, std::string* error) {
  if (image.width <= 0 || image.height <= 0) return Fail(error, "the image has no pixels");
  const size_t n = static_cast<size_t>(image.width) * static_cast<size_t>(image.height) * 3;
  if (image.rgb.size() != n) return Fail(error, "the pixel buffer does not match width x height x 3");
  for (float v : image.rgb) {
    if (!std::isfinite(v)) return Fail(error, "a pixel component is not finite");
    if (v >= 1.7014118e38f) return Fail(error, "a pixel component is too large for the exponent byte (2^127 and above)");
  }
  std::string s = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n";
  s += "-Y " + std::to_string(image.height) + " +X " + std::to_string(image.width) + "\n";
  const int w = image.width;
  std::vector<unsigned char> line(static_cast<size_t>(w) * 4);
  std::vector<unsigned char> channel(static_cast<size_t>(w));
  for (int y = 0; y < image.height; ++y) {
    for (int x = 0; x < w; ++x) {
      const float* p = &image.rgb[(static_cast<size_t>(y) * w + x) * 3];
      FloatToRgbe(p[0], p[1], p[2], &line[static_cast<size_t>(x) * 4]);
    }
    if (w < 8 || w > 32767) {
      s.append(reinterpret_cast<const char*>(line.data()), line.size());
      continue;
    }
    s.push_back(2);
    s.push_back(2);
    s.push_back(static_cast<char>(w >> 8));
    s.push_back(static_cast<char>(w & 255));
    for (int c = 0; c < 4; ++c) {
      for (int x = 0; x < w; ++x) channel[static_cast<size_t>(x)] = line[static_cast<size_t>(x) * 4 + c];
      EncodeChannelRle(s, channel.data(), w);
    }
  }
  out = std::move(s);
  return true;
}

bool DecodeRadianceHdrEx(const std::string& bytes, HdrImage& out, const HdrReadOptions& options, HdrReadReport* report, std::string* error) {
  size_t pos = 0;
  auto next_line = [&](std::string& line) {
    if (pos >= bytes.size()) return false;
    const size_t e = bytes.find('\n', pos);
    if (e == std::string::npos) return false;
    line = bytes.substr(pos, e - pos);
    pos = e + 1;
    return true;
  };
  std::string line;
  if (!next_line(line) || (line != "#?RADIANCE" && line != "#?RGBE")) return Fail(error, "not a Radiance picture (no #?RADIANCE line)");
  bool blank = false;
  double exposure = 1.0;
  bool exposure_bad = false;
  while (next_line(line)) {
    if (line.empty()) {
      blank = true;
      break;
    }
    if (line.compare(0, 7, "FORMAT=") == 0 && line != "FORMAT=32-bit_rle_rgbe") return Fail(error, "unsupported pixel format " + line.substr(7));
    if (line.compare(0, 9, "EXPOSURE=") == 0) {
      const std::string text = line.substr(9);
      char* end = nullptr;
      const double v = std::strtod(text.c_str(), &end);
      while (end && (*end == ' ' || *end == '\t')) ++end;
      if (text.empty() || end == text.c_str() || *end != '\0' || !std::isfinite(v) || v <= 0.0) {
        exposure_bad = true;
      } else {
        exposure *= v;
      }
    }
  }
  if (!blank) return Fail(error, "the header has no empty line");
  if (!next_line(line)) return Fail(error, "no resolution line");
  int h = 0, w = 0;
  bool y_major = true, y_decr = true, x_decr = false;  // the standard orientation -Y h +X w
  if (!options.any_orientation) {
    char tail = 0;
    if (std::sscanf(line.c_str(), "-Y %d +X %d%c", &h, &w, &tail) != 2 || h <= 0 || w <= 0) return Fail(error, "unsupported or bad resolution line '" + line + "'");
  } else {
    // "<sign><axis> <n> <sign><axis> <m>": the first axis changes slowest; "-Y" lists the rows from the top, "+X" the pixels of a row from the left.
    std::vector<std::string> tok;
    std::string cur;
    for (char c : line) {
      if (c == ' ') {
        if (!cur.empty()) tok.push_back(cur);
        cur.clear();
      } else {
        cur += c;
      }
    }
    if (!cur.empty()) tok.push_back(cur);
    auto axis_ok = [](const std::string& t) { return t.size() == 2 && (t[0] == '+' || t[0] == '-') && (t[1] == 'X' || t[1] == 'Y'); };
    auto count_of = [](const std::string& t, int& n) {
      if (t.empty() || t.size() > 9) return false;
      for (char c : t)
        if (c < '0' || c > '9') return false;
      n = std::atoi(t.c_str());
      return n > 0;
    };
    int n1 = 0, n2 = 0;
    if (tok.size() != 4 || !axis_ok(tok[0]) || !axis_ok(tok[2]) || tok[0][1] == tok[2][1] || !count_of(tok[1], n1) || !count_of(tok[3], n2))
      return Fail(error, "unsupported or bad resolution line '" + line + "'");
    y_major = tok[0][1] == 'Y';
    const std::string& ya = y_major ? tok[0] : tok[2];
    const std::string& xa = y_major ? tok[2] : tok[0];
    y_decr = ya[0] == '-';
    x_decr = xa[0] == '-';
    h = y_major ? n1 : n2;
    w = y_major ? n2 : n1;
  }
  if (static_cast<long long>(w) * h > 200000000LL) return Fail(error, "the image is too large");
  const int scan_len = y_major ? w : h;     // pixels in one stored scanline
  const int scan_count = y_major ? h : w;   // stored scanlines
  HdrImage img;
  img.width = w;
  img.height = h;
  img.rgb.assign(static_cast<size_t>(w) * static_cast<size_t>(h) * 3, 0.0f);
  std::vector<unsigned char> line_bytes(static_cast<size_t>(scan_len) * 4);
  auto avail = [&](size_t n) { return pos + n <= bytes.size(); };
  auto at = [&](size_t i) { return static_cast<unsigned char>(bytes[i]); };
  for (int y = 0; y < scan_count; ++y) {
    if (!avail(4)) return Fail(error, "the pixel data is truncated");
    const bool rle = scan_len >= 8 && scan_len <= 32767 && at(pos) == 2 && at(pos + 1) == 2 && at(pos + 2) < 128;
    if (!rle && scan_len >= 8 && scan_len <= 32767 && at(pos) == 1 && at(pos + 1) == 1 && at(pos + 2) == 1) return Fail(error, "the old run-length form is not supported");
    if (rle) {
      if (((static_cast<int>(at(pos + 2)) << 8) | at(pos + 3)) != scan_len) return Fail(error, "a scanline length differs from the image width");
      pos += 4;
      for (int c = 0; c < 4; ++c) {
        int x = 0;
        while (x < scan_len) {
          if (!avail(1)) return Fail(error, "the pixel data is truncated");
          int count = at(pos++);
          if (count > 128) {
            count -= 128;
            if (x + count > scan_len) return Fail(error, "a run goes beyond the scanline");
            if (!avail(1)) return Fail(error, "the pixel data is truncated");
            const unsigned char v = at(pos++);
            for (int k = 0; k < count; ++k) line_bytes[static_cast<size_t>(x++) * 4 + c] = v;
          } else {
            if (count == 0 || x + count > scan_len) return Fail(error, "a literal packet is empty or goes beyond the scanline");
            if (!avail(static_cast<size_t>(count))) return Fail(error, "the pixel data is truncated");
            for (int k = 0; k < count; ++k) line_bytes[static_cast<size_t>(x++) * 4 + c] = at(pos++);
          }
        }
      }
    } else {
      if (!avail(line_bytes.size())) return Fail(error, "the pixel data is truncated");
      for (size_t k = 0; k < line_bytes.size(); ++k) line_bytes[k] = at(pos + k);
      pos += line_bytes.size();
    }
    for (int j = 0; j < scan_len; ++j) {
      int col = 0, row = 0;
      if (y_major) {
        row = y_decr ? y : h - 1 - y;
        col = x_decr ? w - 1 - j : j;
      } else {
        col = x_decr ? w - 1 - y : y;
        row = y_decr ? j : h - 1 - j;
      }
      float* px = &img.rgb[(static_cast<size_t>(row) * w + col) * 3];
      RgbeToFloat(&line_bytes[static_cast<size_t>(j) * 4], px);
      if (options.apply_exposure) {
        px[0] = static_cast<float>(px[0] / exposure);
        px[1] = static_cast<float>(px[1] / exposure);
        px[2] = static_cast<float>(px[2] / exposure);
      }
    }
  }
  if (options.apply_exposure && exposure_bad) return Fail(error, "the EXPOSURE line is not a positive finite number");
  if (report) {
    report->exposure = exposure_bad ? 1.0 : exposure;
    report->exposure_valid = !exposure_bad;
    report->y_major = y_major;
    report->y_decreasing = y_decr;
    report->x_decreasing = x_decr;
  }
  out = std::move(img);
  return true;
}

bool DecodeRadianceHdr(const std::string& bytes, HdrImage& out, std::string* error) {
  return DecodeRadianceHdrEx(bytes, out, HdrReadOptions(), nullptr, error);
}


Result SaveRadianceHdr(const std::string& path, const HdrImage& image, std::string* error) {
  std::string bytes;
  if (!EncodeRadianceHdr(image, bytes, error)) return Result::Failed;
  std::ofstream f(path, std::ios::binary);
  if (!f) {
    Fail(error, "cannot open " + path);
    return Result::Failed;
  }
  f.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  f.flush();
  if (!f) {
    Fail(error, "write failed");
    return Result::Failed;
  }
  return Result::Ok;
}

Result LoadRadianceHdr(const std::string& path, HdrImage& out, std::string* error) {
  std::ifstream f(path, std::ios::binary);
  if (!f) {
    Fail(error, "cannot open " + path);
    return Result::Failed;
  }
  const std::string bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  return DecodeRadianceHdr(bytes, out, error) ? Result::Ok : Result::Failed;
}

}  // namespace dino8::kernel
