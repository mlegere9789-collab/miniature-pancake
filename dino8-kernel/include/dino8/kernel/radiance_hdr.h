#pragma once

#include <string>
#include <vector>

#include "dino8/kernel/types.h"

namespace dino8::kernel {

// Radiance picture files (.hdr, RGBE): high dynamic range images in the shared-exponent format of Greg Ward ("Real Pixels", Graphics Gems II, 1991).
//
// File: the first line is `#?RADIANCE` (the program line; `#?RGBE` is read too), then header lines (comments starting with `#`, `FORMAT=32-bit_rle_rgbe`,
// other `NAME=value` lines such as EXPOSURE), an empty line, the resolution line `-Y <height> +X <width>` (rows top to bottom, pixels left to right;
// the only orientation written and read), then the pixels.
// Pixel (r, g, b): m = max(r, g, b); m below 1e-32 gives the four bytes 0 0 0 0; else m = f * 2^e with 0.5 <= f < 1 and the bytes are
// floor(r * 256 f / m), floor(g * 256 f / m), floor(b * 256 f / m) and e + 128. Reading: exponent byte 0 gives (0, 0, 0), else each channel byte times
// 2^(E - 136). Negative components are written as 0; a component that is not finite, or 2^127 and above (the exponent byte would overflow), is refused.
// Scanlines of width 8 to 32767 are written run-length encoded: the four bytes 2 2 <width high byte> <width low byte>, then the four channels one after
// the other (red, green, blue, exponent), each as packets: a count byte above 128 followed by one byte repeated (count - 128) times (runs of 4 to 127
// equal bytes), or a count byte 1 to 128 followed by that many literal bytes. Other widths are written as plain four-byte pixels. Reading accepts both
// forms (a scanline is run-length encoded when it starts with 2 2 and the next byte is below 128); the old run-length form (1 1 1 <count>) is refused.
struct HdrImage {
  int width = 0;
  int height = 0;
  std::vector<float> rgb;  // 3 floats per pixel, rows top to bottom, width * height * 3 values
};

// The four bytes of one pixel and back.
void FloatToRgbe(float r, float g, float b, unsigned char out[4]);
void RgbeToFloat(const unsigned char in[4], float out[3]);

// Reading with options (DecodeRadianceHdr above is DecodeRadianceHdrEx with the default options and no report).
//   any_orientation: the resolution line may be any of the eight forms "<s>Y <n> <s>X <m>" and "<s>X <m> <s>Y <n>" (s is + or -; the axis listed first
//     changes slowest, i.e. one stored scanline runs along the second axis). "-Y" lists the rows from the top and "+Y" from the bottom; "+X" lists the
//     pixels of a row from the left and "-X" from the right; an X-first form stores columns (scanline k is column k, running down for "-Y" and up for "+Y").
//     The image is always delivered top row first, left to right (width = the X extent, height = the Y extent). Run-length scanlines have the length of the
//     stored scanline. Axes named twice, a missing axis, a count that is not a positive decimal integer, a fifth token or a sign missing are refused.
//   apply_exposure: every `EXPOSURE=v` header line is a factor that was applied to the stored values; the pixel values are divided by the product of all of
//     them (floats, divided in double). A value that is not a positive finite number, text after the number or an empty value is refused when this is on.
// The report gives the product of the EXPOSURE lines (1 when there are none or when one is invalid: exposure_valid is then false) and the orientation read.
struct HdrReadOptions {
  bool any_orientation = false;
  bool apply_exposure = false;
};
struct HdrReadReport {
  double exposure = 1.0;
  bool exposure_valid = true;
  bool y_major = true;
  bool y_decreasing = true;
  bool x_decreasing = false;
};
bool DecodeRadianceHdrEx(const std::string& bytes, HdrImage& out, const HdrReadOptions& options, HdrReadReport* report = nullptr, std::string* error = nullptr);

bool EncodeRadianceHdr(const HdrImage& image, std::string& out, std::string* error = nullptr);
bool DecodeRadianceHdr(const std::string& bytes, HdrImage& out, std::string* error = nullptr);
Result SaveRadianceHdr(const std::string& path, const HdrImage& image, std::string* error = nullptr);
Result LoadRadianceHdr(const std::string& path, HdrImage& out, std::string* error = nullptr);

}  // namespace dino8::kernel
