#pragma once

// Outscape part ten (wave 26): tags and metadata of exported image files. PNG chunks (sRGB, gAMA, cHRM, tEXt, iTXt), the Exif colour space tag and the XMP packet of a JPEG, the
// panorama (GPano) XMP packet, and the text entries that record the camera and time settings of a render. Header-only and free of the document model, like outscape_calc.h.
// Byte vectors in, byte vectors out; the files themselves are written elsewhere.

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::outscape {

// ---- PNG chunks ----------------------------------------------------------------------------------------------------------------
// The CRC-32 of PNG (ISO 3309 / ITU-T V.42: polynomial 0xEDB88320 reflected, initial value 0xFFFFFFFF, final complement) over the chunk type and data.
inline std::uint32_t PngCrc32(const std::uint8_t* data, size_t n) {
  std::uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i) {
    crc ^= data[i];
    for (int k = 0; k < 8; ++k) crc = (crc & 1u) ? (crc >> 1) ^ 0xEDB88320u : (crc >> 1);
  }
  return ~crc;
}
inline void PutBe32(std::vector<std::uint8_t>& v, std::uint32_t x) {
  v.push_back(static_cast<std::uint8_t>(x >> 24));
  v.push_back(static_cast<std::uint8_t>(x >> 16));
  v.push_back(static_cast<std::uint8_t>(x >> 8));
  v.push_back(static_cast<std::uint8_t>(x));
}
// Inserts one chunk of the 4-letter `type` and the payload `data` into a PNG file right after its IHDR chunk (before any other chunk, so before the image data). Refused (false, the
// file untouched) when the bytes do not start with the PNG signature followed by a 13-byte IHDR chunk, or the type is not four ASCII letters.
inline bool PngInsertChunk(std::vector<std::uint8_t>& png, const char* type, const std::vector<std::uint8_t>& data) {
  static const std::uint8_t sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
  if (png.size() < 8 + 12 + 13 || std::memcmp(png.data(), sig, 8) != 0 || std::memcmp(png.data() + 12, "IHDR", 4) != 0) return false;
  if (png[8] != 0 || png[9] != 0 || png[10] != 0 || png[11] != 13) return false;
  if (std::strlen(type) != 4) return false;
  for (int i = 0; i < 4; ++i) {
    const char c = type[i];
    if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) return false;
  }
  std::vector<std::uint8_t> chunk;
  PutBe32(chunk, static_cast<std::uint32_t>(data.size()));
  chunk.insert(chunk.end(), type, type + 4);
  chunk.insert(chunk.end(), data.begin(), data.end());
  PutBe32(chunk, PngCrc32(chunk.data() + 4, chunk.size() - 4));
  png.insert(png.begin() + 8 + 12 + 13, chunk.begin(), chunk.end());  // after signature, IHDR length+type+data+crc
  return true;
}
// Marks a PNG as sRGB (IEC 61966-2-1): the sRGB chunk with a rendering intent (0 perceptual, 1 relative colorimetric, 2 saturation, 3 absolute colorimetric), the gAMA chunk 45455 (gamma
// 1 / 2.2 in units of 1e-5) and the cHRM chunk with the sRGB white point and primaries in units of 1e-5: white (31270, 32900), red (64000, 33000), green (30000, 60000), blue (15000, 6000).
// The chunks are written in the order gAMA, cHRM, sRGB right after IHDR. A rendering intent outside 0..3 is refused.
inline bool PngTagSrgb(std::vector<std::uint8_t>& png, int renderingIntent = 0) {
  if (renderingIntent < 0 || renderingIntent > 3) return false;
  std::vector<std::uint8_t> srgb = {static_cast<std::uint8_t>(renderingIntent)}, gama, chrm;
  PutBe32(gama, 45455);
  for (std::uint32_t v : {31270u, 32900u, 64000u, 33000u, 30000u, 60000u, 15000u, 6000u}) PutBe32(chrm, v);
  // The first insertion decides: a file that is refused there is refused whole and unchanged, and the next two cannot fail after it.
  return PngInsertChunk(png, "sRGB", srgb) && PngInsertChunk(png, "cHRM", chrm) && PngInsertChunk(png, "gAMA", gama);
}
// A valid keyword of a tEXt or iTXt chunk: 1 to 79 characters of code 32..126 or 161..255, without a leading, trailing or doubled space.
inline bool PngKeywordOk(const std::string& keyword) {
  if (keyword.empty() || keyword.size() > 79 || keyword.front() == ' ' || keyword.back() == ' ' || keyword.find("  ") != std::string::npos) return false;
  for (unsigned char c : keyword)
    if (!((c >= 32 && c <= 126) || c >= 161)) return false;
  return true;
}
// Adds a tEXt chunk (Latin-1 keyword, a zero byte, the text). The keyword must be valid (see PngKeywordOk) and the text must not contain a zero byte; anything else is refused. Several entries end up
// in reverse order of calls (each is inserted right after IHDR), so call them last to first.
inline bool PngAddText(std::vector<std::uint8_t>& png, const std::string& keyword, const std::string& text) {
  if (!PngKeywordOk(keyword) || text.find('\0') != std::string::npos) return false;
  std::vector<std::uint8_t> d(keyword.begin(), keyword.end());
  d.push_back(0);
  d.insert(d.end(), text.begin(), text.end());
  return PngInsertChunk(png, "tEXt", d);
}
// Adds an uncompressed iTXt chunk (UTF-8): keyword, 0, compression flag 0, compression method 0, empty language tag, 0, empty translated keyword, 0, the text. The same keyword rules as tEXt.
inline bool PngAddInternationalText(std::vector<std::uint8_t>& png, const std::string& keyword, const std::string& utf8Text) {
  if (!PngKeywordOk(keyword)) return false;
  std::vector<std::uint8_t> d(keyword.begin(), keyword.end());
  d.insert(d.end(), {0, 0, 0, 0, 0});  // keyword end, compression flag, compression method, language tag end, translated keyword end
  d.insert(d.end(), utf8Text.begin(), utf8Text.end());
  return PngInsertChunk(png, "iTXt", d);
}

// ---- JPEG segments ----------------------------------------------------------------------------------------------------------------
// Inserts an APP1 segment (marker FF E1, the 2-byte big-endian length that counts itself, then the payload) into a JPEG file after its SOI marker and after a JFIF APP0 segment when the file
// starts with one. Refused when the bytes do not start with FF D8 FF, or the payload makes the length exceed 65535.
inline bool JpegInsertApp1(std::vector<std::uint8_t>& jpeg, const std::vector<std::uint8_t>& payload) {
  if (jpeg.size() < 4 || jpeg[0] != 0xFF || jpeg[1] != 0xD8 || jpeg[2] != 0xFF || payload.size() + 2 > 65535) return false;
  size_t at = 2;
  if (jpeg[3] == 0xE0) {
    if (jpeg.size() < 6) return false;
    at = 2 + 2 + (static_cast<size_t>(jpeg[4]) << 8 | jpeg[5]);
    if (at > jpeg.size()) return false;
  }
  std::vector<std::uint8_t> seg = {0xFF, 0xE1, static_cast<std::uint8_t>((payload.size() + 2) >> 8), static_cast<std::uint8_t>((payload.size() + 2) & 255)};
  seg.insert(seg.end(), payload.begin(), payload.end());
  jpeg.insert(jpeg.begin() + static_cast<std::ptrdiff_t>(at), seg.begin(), seg.end());
  return true;
}
// Marks a JPEG as sRGB by an Exif APP1 segment: "Exif" 0 0, a big-endian TIFF header (MM, 42, first directory at 8), a first directory with one entry, the Exif directory pointer (tag 0x8769, LONG, 1,
// pointing at byte 26 of the TIFF data), and the Exif directory there with one entry, ColorSpace (tag 0xA001, SHORT, 1) with the value 1 (sRGB); both directories end with a next-directory offset of 0.
inline bool JpegTagSrgb(std::vector<std::uint8_t>& jpeg) {
  std::vector<std::uint8_t> p = {'E', 'x', 'i', 'f', 0, 0, 'M', 'M', 0, 42, 0, 0, 0, 8};
  auto be16 = [&](unsigned v) { p.push_back(static_cast<std::uint8_t>(v >> 8)); p.push_back(static_cast<std::uint8_t>(v)); };
  be16(1);                       // IFD0: one entry
  be16(0x8769); be16(4); PutBe32(p, 1); PutBe32(p, 26);   // ExifIFDPointer, LONG, count 1, value 26
  PutBe32(p, 0);                 // no next directory
  be16(1);                       // Exif IFD: one entry
  be16(0xA001); be16(3); PutBe32(p, 1); be16(1); be16(0);  // ColorSpace, SHORT, count 1, value 1 (padded to 4 bytes)
  PutBe32(p, 0);
  return JpegInsertApp1(jpeg, p);
}
// Adds an XMP packet to a JPEG: an APP1 segment whose payload is the identifier "http://ns.adobe.com/xap/1.0/" plus a zero byte, then the packet text.
inline bool JpegAddXmp(std::vector<std::uint8_t>& jpeg, const std::string& packet) {
  static const char id[] = "http://ns.adobe.com/xap/1.0/";
  std::vector<std::uint8_t> p(id, id + sizeof id);  // includes the terminating zero byte
  p.insert(p.end(), packet.begin(), packet.end());
  return JpegInsertApp1(jpeg, p);
}

// ---- Panorama XMP --------------------------------------------------------------------------------------------------------------
// The XMP packet that marks a picture as a full 360 x 180 degree equirectangular panorama (the photo-sphere properties of the Google panorama namespace, http://ns.google.com/photos/1.0/panorama/):
// ProjectionType equirectangular, UsePanoramaViewer True, FullPanoWidthPixels and FullPanoHeightPixels the picture size, CroppedAreaImageWidthPixels and CroppedAreaImageHeightPixels the same,
// CroppedAreaLeftPixels and CroppedAreaTopPixels 0. A full panorama is twice as wide as high, so any other size (and a size that is not positive) is refused with an empty string.
inline std::string PanoramaXmpPacket(int widthPx, int heightPx) {
  std::string packet;
  if (heightPx >= 1 && widthPx == 2 * heightPx) {
    char buf[1400];
    std::snprintf(buf, sizeof buf,
                  "<?xpacket begin=\"\xEF\xBB\xBF\" id=\"W5M0MpCehiHzreSzNTczkc9d\"?>\n"
                  "<x:xmpmeta xmlns:x=\"adobe:ns:meta/\">\n"
                  " <rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\">\n"
                  "  <rdf:Description rdf:about=\"\" xmlns:GPano=\"http://ns.google.com/photos/1.0/panorama/\">\n"
                  "   <GPano:UsePanoramaViewer>True</GPano:UsePanoramaViewer>\n"
                  "   <GPano:ProjectionType>equirectangular</GPano:ProjectionType>\n"
                  "   <GPano:FullPanoWidthPixels>%d</GPano:FullPanoWidthPixels>\n"
                  "   <GPano:FullPanoHeightPixels>%d</GPano:FullPanoHeightPixels>\n"
                  "   <GPano:CroppedAreaImageWidthPixels>%d</GPano:CroppedAreaImageWidthPixels>\n"
                  "   <GPano:CroppedAreaImageHeightPixels>%d</GPano:CroppedAreaImageHeightPixels>\n"
                  "   <GPano:CroppedAreaLeftPixels>0</GPano:CroppedAreaLeftPixels>\n"
                  "   <GPano:CroppedAreaTopPixels>0</GPano:CroppedAreaTopPixels>\n"
                  "  </rdf:Description>\n"
                  " </rdf:RDF>\n"
                  "</x:xmpmeta>\n"
                  "<?xpacket end=\"w\"?>",
                  widthPx, heightPx, widthPx, heightPx);
    packet = buf;
  }
  return packet;
}
// Marks a PNG as a panorama: an iTXt chunk with the keyword "XML:com.adobe.xmp" holding the packet. Refused for a size the packet refuses.
inline bool PngTagPanorama(std::vector<std::uint8_t>& png, int widthPx, int heightPx) {
  const std::string packet = PanoramaXmpPacket(widthPx, heightPx);
  return !packet.empty() && PngAddInternationalText(png, "XML:com.adobe.xmp", packet);
}
// Marks a JPEG as a panorama with the XMP segment of the packet. Refused for a size the packet refuses.
inline bool JpegTagPanorama(std::vector<std::uint8_t>& jpeg, int widthPx, int heightPx) {
  const std::string packet = PanoramaXmpPacket(widthPx, heightPx);
  return !packet.empty() && JpegAddXmp(jpeg, packet);
}

// ---- Render metadata ----------------------------------------------------------------------------------------------------------------
// The camera and time settings an exported image records, as keyword / text pairs: "Camera Position" and "Camera Target" as "x y z" (each number with up to 9 significant digits, %.9g), "Camera
// Roll" in degrees, "Focal Length" and "Sensor Width" in millimetres, "Time of Day" in hours (0..24) and "Date" as year-month-day with two-digit month and day ("YYYY-MM-DD", year at least 4 digits).
struct RenderMetadata {
  double position[3] = {0, 0, 0}, target[3] = {0, 0, 1};
  double rollDegrees = 0.0, focalMm = 50.0, sensorMm = 36.0, timeOfDayHours = 12.0;
  int year = 2000, month = 1, day = 1;
};
inline std::vector<std::pair<std::string, std::string>> RenderMetadataEntries(const RenderMetadata& m) {
  auto num = [](double v) {
    std::ostringstream os;
    os.imbue(std::locale::classic());
    os << std::setprecision(9) << v;  // the %g style with 9 significant digits
    return os.str();
  };
  char date[40];
  std::snprintf(date, sizeof date, "%04d-%02d-%02d", m.year, m.month, m.day);
  return {{"Camera Position", num(m.position[0]) + " " + num(m.position[1]) + " " + num(m.position[2])},
          {"Camera Target", num(m.target[0]) + " " + num(m.target[1]) + " " + num(m.target[2])},
          {"Camera Roll", num(m.rollDegrees)},
          {"Focal Length", num(m.focalMm)},
          {"Sensor Width", num(m.sensorMm)},
          {"Time of Day", num(m.timeOfDayHours)},
          {"Date", date}};
}
// Writes the entries into a PNG as tEXt chunks that read back in the order of the list. False when the file is refused (the file is then unchanged).
inline bool PngAddRenderMetadata(std::vector<std::uint8_t>& png, const RenderMetadata& m) {
  const auto entries = RenderMetadataEntries(m);
  // The first insertion decides: a file that is not a PNG is refused there, unchanged, and the keys and texts above are always valid.
  for (size_t k = entries.size(); k-- > 0;)
    if (!PngAddText(png, entries[k].first, entries[k].second)) return false;
  return true;
}

}  // namespace dino8::kernel::outscape
