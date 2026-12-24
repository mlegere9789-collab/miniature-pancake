// Tiny dependency-free image codecs for textures and render output:
// reads PPM (P3/P6), BMP (24/32-bit uncompressed), PNG (8/16-bit,
// non-interlaced, via a small zlib inflate), Radiance HDR/RGBE
// (8-bit-per-channel-with-shared-exponent, true unclamped radiance) and
// OpenEXR (single-part scanline, uncompressed, HALF/FLOAT R/G/B[/A] only -
// see LoadImageExr); writes BMP, PPM, PNG, HDR and EXR.
#pragma once

#include <string>
#include <vector>

#include "util/Inflate.h"

namespace dino8::app {

struct Image {
  int width = 0, height = 0;
  std::vector<unsigned char> rgba;  // top-down rows, 4 bytes per pixel
  bool Valid() const { return width > 0 && height > 0 && rgba.size() == static_cast<size_t>(width) * height * 4; }
};

// A true HDR image: linear radiance per channel, not clamped to [0,1] the
// way `Image` above is. Loaded from / saved to Radiance's .hdr (RGBE) file
// format (used for environment/IBL panoramas — see LoadImageHdr).
struct ImageHdr {
  int width = 0, height = 0;
  std::vector<float> rgb;  // top-down rows, 3 floats per pixel, linear
  bool Valid() const { return width > 0 && height > 0 && rgb.size() == static_cast<size_t>(width) * height * 3; }
};

// Loads a .ppm / .pgm / .bmp / .png / .hdr file. Returns false and sets
// `error` on failure (unknown format, unsupported variant, corrupt data).
// A loaded .hdr is tone-mapped (Reinhard + gamma 2.2) into `out.rgba`, so
// every existing 8-bit consumer (thumbnails, GUI previews, the texture
// atlases) keeps working unchanged; a consumer that wants the real,
// unclamped radiance values (environment lighting) should call
// LoadImageHdr directly instead.
bool LoadImageFile(const std::string& path, Image& out, std::string& error);

// Loads a Radiance .hdr (RGBE) file: the classic "#?RADIANCE" flat-ASCII
// header followed by either flat or new-style per-scanline RLE-compressed
// scanlines of 4-byte (R,G,B,E) shared-exponent pixels. Supports both
// encodings (a real-world .hdr, e.g. one downloaded from an HDRI site, is
// virtually always new-style RLE; SaveImageHdr below writes the simpler
// flat encoding). Only the standard top-down, left-to-right orientation
// ("-Y H +X W") is supported.
bool LoadImageHdr(const std::string& path, ImageHdr& out, std::string& error);

// Writes a linear-radiance RGB buffer (top-down rows, 3 floats per pixel,
// any non-negative range — not clamped to [0,1]) as a flat-encoded
// Radiance .hdr file.
bool SaveImageHdr(const std::string& path, int width, int height, const std::vector<float>& rgb, std::string& error);

// Loads an OpenEXR (.exr) file: the 4-byte magic/version, a sequence of
// name/type/size/value header attributes (only `channels`/`compression`/
// `dataWindow`/`lineOrder` are actually read; the rest are skipped by their
// own declared size), the scanline offset table, then the scanline chunks
// themselves. Deliberately narrow, the same honestly-scoped way
// LoadImageHdr only supports top-down orientation: single-part (no
// multi-part container), scanline (not tiled), non-deep, `NO_COMPRESSION`
// only (every *compressed* EXR variant - ZIP/PIZ/PXR24/B44/DWA - needs a
// real decompressor this file deliberately doesn't carry), and the channel
// list must contain plain `R`/`G`/`B` channels (any `A` or anything else is
// ignored) in `HALF` or `FLOAT` (not `UINT`) with no subsampling - the
// shape every real-world HDRI/IBL panorama in this format actually is.
// Rejects anything outside that scope with a clear `error` rather than
// silently misreading it.
bool LoadImageExr(const std::string& path, ImageHdr& out, std::string& error);

// Writes a linear-radiance RGB buffer (top-down rows, 3 floats per pixel,
// any non-negative range) as a single-part scanline, uncompressed,
// FLOAT-channel EXR file - the same "write the simplest valid encoding"
// convention SaveImageHdr already follows for its own flat (non-RLE)
// output, round-trippable by LoadImageExr above.
bool SaveImageExr(const std::string& path, int width, int height, const std::vector<float>& rgb, std::string& error);

// Writes an RGB buffer (top-down rows, 3 bytes per pixel) as a 24-bit BMP
// or binary PPM depending on the extension (.ppm -> PPM, anything else BMP).
bool SaveImageRGB(const std::string& path, int width, int height, const std::vector<unsigned char>& rgb,
                  std::string& error);

// Inflates a zlib stream (RFC 1950/1951). Exposed for tests; used by PNG.
// `max_output` bounds the decompressed size exactly like
// util::InflateRaw's own parameter of the same name (defaulting to
// util::kDefaultMaxInflateOutput) - LoadPng() passes the image's own
// declared, pre-decompression raw-scanline size here rather than letting
// a tiny-dimensioned file's IDAT stream decompress far past what its own
// width/height could ever need (see util/Inflate.h's doc comment on why
// the generic default alone isn't enough once a caller knows its own
// expected size).
bool ZlibInflate(const unsigned char* data, size_t size, std::vector<unsigned char>& out, std::string& error,
                  size_t max_output = dino8::util::kDefaultMaxInflateOutput);

// Encodes an RGB buffer (top-down rows, 3 bytes per pixel) as an in-memory
// 8-bit truecolor PNG (RFC 2083): IHDR/IDAT/IEND chunks, filter type None
// per scanline, and a real (if uncompressed - "stored" deflate blocks, RFC
// 1951 section 3.2.4) zlib stream, so the bytes this produces are a fully
// spec-conformant PNG any decoder (including LoadImageFile above) can read
// back byte-for-byte, just not a maximally compressed one. Used by the
// clipboard-image commands (ViewCaptureToClipboard, ScreenCaptureToClipboard,
// CopyRenderWindowToClipboard) to hand the OS clipboard a real image/png
// payload without a third-party PNG library.
bool EncodePng(int width, int height, const std::vector<unsigned char>& rgb, std::vector<unsigned char>& out,
                std::string& error);

// Encodes an RGBA buffer (top-down rows, 4 bytes per pixel: straight, not premultiplied, colour and alpha) as an in-memory 8-bit PNG with alpha (colour type 6),
// the same stored-deflate encoding and chunk layout as EncodePng.
bool EncodePngRgba(int width, int height, const std::vector<unsigned char>& rgba, std::vector<unsigned char>& out,
                   std::string& error);

// Encodes an RGB buffer (top-down rows, 3 bytes per pixel) as an in-memory
// 24-bit BMP (the same bytes SaveImageRGB would write to a .bmp file).
// Used alongside EncodePng to offer the OS clipboard an image/bmp target
// too, for whichever paste target the requesting app prefers.
bool EncodeBmp(int width, int height, const std::vector<unsigned char>& rgb, std::vector<unsigned char>& out,
                std::string& error);

// Truevision TGA (version 2.0 layout). EncodeTga writes an RGB buffer (top-down rows, 3 bytes per pixel) as an uncompressed true-colour file: the 18-byte
// header (no image id, no colour map, image type 2, origin 0 0, width and height as 16-bit little endian, 24 bits per pixel, image descriptor 0x20 = rows
// stored top to bottom, no alpha bits), then the pixels as b g r, then the 26-byte footer (extension and developer area offsets 0 and the signature
// "TRUEVISION-XFILE." + NUL). A width or height of 0 or above 65535, or a buffer shorter than width * height * 3, is refused.
bool EncodeTga(int width, int height, const std::vector<unsigned char>& rgb, std::vector<unsigned char>& out, std::string& error);
// Reads a TGA file from memory / disk into top-down RGBA: image types 2 (true colour: 16 bit A1R5G5B5, 24 and 32 bit b g r [a]) and 3 (gray, 8 bit), and their
// run-length coded types 10 and 11, an image id and a colour map before the pixels are skipped, the origin bits of the image descriptor are honoured (bit 5 set =
// top row first, clear = bottom row first; bit 4 set = right to left). 32-bit pixels take their alpha from the fourth byte when the descriptor says 8 alpha bits,
// else they are opaque; 16-bit pixels take bit 15 as alpha when the descriptor says 1 alpha bit. Colour-mapped types (1, 9), other types, other depths, a
// width or height of 0, truncated pixel data and a run-length packet that runs past the last pixel are refused with a message.
bool DecodeTga(const std::vector<unsigned char>& data, Image& out, std::string& error);
bool LoadImageTga(const std::string& path, Image& out, std::string& error);

// TIFF 6.0 baseline. EncodeTiff writes an RGB buffer (top-down rows, 3 bytes per pixel) as a little-endian, uncompressed, 8-bit RGB file with one strip: the header
// "II" 42 and the offset 8 of the one image file directory, whose 12 entries (ImageWidth, ImageLength, BitsPerSample 8 8 8, Compression 1, PhotometricInterpretation 2,
// StripOffsets, SamplesPerPixel 3, RowsPerStrip = height, StripByteCounts, XResolution 72/1, YResolution 72/1, ResolutionUnit 2 = inch) are sorted by tag, then the
// BitsPerSample array, the two rationals and the pixels (starting at byte 180). A width or height of 0 or a buffer shorter than width * height * 3 is refused.
bool EncodeTiff(int width, int height, const std::vector<unsigned char>& rgb, std::vector<unsigned char>& out, std::string& error);
// Reads a TIFF from memory / disk into top-down RGBA: either byte order ("II" or "MM", version 42), the first image file directory only, 8 bits per sample, gray
// (PhotometricInterpretation 0 = white is zero, 1 = black is zero; one sample), RGB (2; 3 samples, or 4 where the fourth is alpha), chunky planar configuration,
// no predictor, orientation 1 (top left), compression 1 (none) or 32773 (PackBits), any number of strips (RowsPerStrip, StripOffsets, StripByteCounts as SHORT or
// LONG, inline or by offset). Anything else (tiles, LZW or other compressions, planar data, palettes, 16-bit or floating samples, BigTIFF, other orientations), an
// offset or strip that lies outside the file and data that is too short are refused with a message.
bool DecodeTiff(const std::vector<unsigned char>& data, Image& out, std::string& error);
bool LoadImageTiff(const std::string& path, Image& out, std::string& error);

// JPEG (ITU-T T.81 baseline sequential DCT, JFIF 1.01, 8 bit, three components Y Cb Cr without chroma subsampling). EncodeJpeg writes an RGB buffer (top-down rows, 3
// bytes per pixel): colour conversion by the JFIF equations, a floating point 8 x 8 forward DCT, quantisation with the Annex K.1 and K.2 tables scaled by `quality` (1 =
// smallest file, 100 = finest; a value outside 1..100 is clamped) by the usual rule: scale = 5000 / q below 50, 200 - 2 q from 50, entry = clamp((base * scale + 50) / 100,
// 1, 255), and the Annex K.3 to K.6 Huffman tables. Sizes that are not a multiple of 8 repeat the last row and column into the last blocks. A width or height of 0 or above
// 65535, or a buffer shorter than width * height * 3, is refused.
bool EncodeJpeg(int width, int height, const std::vector<unsigned char>& rgb, int quality, std::vector<unsigned char>& out, std::string& error);

// The image file formats of the render export.
enum class ImageFileFormat { Png, Jpeg, Tga, Exr };
// Saves a render as PNG, JPEG, TGA or OpenEXR. `linearRgb` holds width * height * 3 floats (top-down rows) of display-referred scene-linear Rec.709 RGB. The 8-bit
// formats store the sRGB encoding (IEC 61966-2-1) of each channel clamped to [0, 1], rounded to the nearest of 255 codes (NaN counts as 0); EXR stores the linear
// values as 32-bit floats, unclamped above (a value may exceed 1) and with a negative value stored as 0 (as SaveImageExr does). `jpegQuality` (1..100) is used by JPEG only. Written like SaveImageExr: a failure leaves an existing file intact.
bool SaveImageAs(const std::string& path, ImageFileFormat format, int width, int height, const std::vector<float>& linearRgb, int jpegQuality, std::string& error);
// The 8-bit sRGB code of a scene-linear channel value (the conversion SaveImageAs applies).
int LinearToSrgbCode(float linear);
// Saves a render with an alpha channel as an 8-bit PNG with alpha (colour type 6). `linearRgb` is width * height * 3 floats of display-referred scene-linear colour and `coverage`
// width * height floats, 0 where the background shows and 1 where geometry covers the pixel. The colour is straight, never multiplied by the alpha: the sRGB code of each channel
// exactly as SaveImageAs writes it, also where the alpha is below 1 or 0. The alpha is round(coverage x 255), a coverage below 0 or not a number giving 0 and one above 1 giving 255.
// Written like SaveImageAs: a failure leaves an existing file intact.
bool SaveImagePngWithAlpha(const std::string& path, int width, int height, const std::vector<float>& linearRgb, const std::vector<float>& coverage, std::string& error);

}  // namespace dino8::app
