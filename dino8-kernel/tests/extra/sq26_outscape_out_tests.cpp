// SQ26 outscape: image size choice, batch plan of file names, export report and texture wrap sampling. Functions under test: dino8/kernel/outscape_sq26_out.h. Rows: D8-ENSCAPE-QUALITY-0003 (image
// size from presets or typed pixels), D8-ENSCAPE-EXPORT-0004 (all saved views in one run), D8-ENSCAPE-EXPORT-0020 (report after an export), D8-ENSCAPE-MATERIAL-0016 (no seam in tiled textures).
// Oracles: the pixel sizes of the broadcast and cinema standards (SMPTE 296M, ITU-R BT.709 and BT.2020, DCI) with the exact 16:9 ratio of the first five; hand-written names and byte counts;
// the naming rules of common file systems (reserved device names, forbidden characters); the analytic sine and ramp for the seam test; hand-worked bilinear mixes.
#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq26_out.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
bool Parses(const std::string& s, int w, int h) {
  os::ImageSize z{7, 7};
  return os::ParseImageSize(s, &z) && z.width == w && z.height == h;
}
bool Refused(const std::string& s) {
  os::ImageSize z{7, 9};
  return !os::ParseImageSize(s, &z) && z.width == 7 && z.height == 9;
}
const double kPi = 3.14159265358979323846;

}  // namespace

// QUALITY-0003 (image size). Clauses: the presets are HD 1280 x 720, Full HD 1920 x 1080, QHD 2560 x 1440, UHD 4K 3840 x 2160, UHD 8K 7680 x 4320, DCI 2K 2048 x 1080, DCI 4K 4096 x 2160, Square 1080 x 1080 (8
// of them), the first five are exactly 16:9 (width x 9 = height x 16); a preset is found by name without regard to letter case ('full hd', 'UHD 4K'); an unknown name ('4K') is refused and the output untouched;
// typed sizes '1920x1080', '1920 x 1080', ' 1920X1080 ', '1920*1080', '1920<multiplication sign>1080', tabs around the separator, '1x1', '16384x16384' and '0800x600' (800 x 600) are accepted;
// '', '1920', '1920x', 'x1080', '0x1080', '1920x0', '16385x100', '100x16385', a sign, a decimal point, trailing text ('px'), 'by' as separator, a doubled separator, a comma and a number too large for 64 bits
// are refused with the output untouched; width and height are not interchangeable ('1920x1080' is not 1080 x 1920).
D8_EXTRA_TEST(Sq26OutscapeImageSizeComesFromPresetsOrTypedPixels) {
  const auto& pr = os::ImageSizePresets();
  Chk(pr.size() == 8, "there are 8 presets");
  const struct { const char* name; int w, h; } want[] = {{"HD", 1280, 720}, {"Full HD", 1920, 1080}, {"QHD", 2560, 1440}, {"UHD 4K", 3840, 2160}, {"UHD 8K", 7680, 4320}, {"DCI 2K", 2048, 1080}, {"DCI 4K", 4096, 2160}, {"Square", 1080, 1080}};
  bool all = true;
  for (const auto& w : want) {
    os::ImageSize z;
    all = all && os::FindImageSizePreset(w.name, &z) && z.width == w.w && z.height == w.h;
  }
  Chk(all, "every preset has the standard pixel size");
  bool ratio = true;
  for (int i = 0; i < 5; ++i) ratio = ratio && pr[i].width * 9 == pr[i].height * 16;
  Chk(ratio, "HD, Full HD, QHD, UHD 4K and UHD 8K are exactly 16:9");
  bool inRange = true;
  for (const auto& p : pr) inRange = inRange && p.width >= 1 && p.height >= 1 && p.width <= 16384 && p.height <= 16384;
  Chk(inRange, "every preset lies within the size limit");
  os::ImageSize z{3, 4};
  Chk(os::FindImageSizePreset("full hd", &z) && z.width == 1920 && z.height == 1080 && os::FindImageSizePreset("UHD 4K", &z) && z.width == 3840 && os::FindImageSizePreset("uhd 8k", &z) && z.width == 7680, "names are found without regard to letter case");
  os::ImageSize keep{3, 4};
  Chk(!os::FindImageSizePreset("4K", &keep) && !os::FindImageSizePreset("", &keep) && !os::FindImageSizePreset("Full  HD", &keep) && !os::FindImageSizePreset("Full HD ", &keep) && keep.width == 3 && keep.height == 4, "an unknown name is refused and the output is untouched");
  Chk(Parses("1920x1080", 1920, 1080) && Parses("1920 x 1080", 1920, 1080) && Parses(" 1920X1080 ", 1920, 1080) && Parses("1920*1080", 1920, 1080) && Parses("1920\xC3\x97" "1080", 1920, 1080) && Parses("\t1920\t x \t1080\t", 1920, 1080), "typed sizes with x, X, * or the multiplication sign and blanks are accepted");
  Chk(Parses("1x1", 1, 1) && Parses("16384x16384", 16384, 16384) && Parses("0800x600", 800, 600) && Parses("16384x1", 16384, 1), "the limits 1 and 16384 and leading zeros are accepted");
  const char* bad[] = {"", "   ", "1920", "1920x", "x1080", "0x1080", "1920x0", "00x00", "16385x100", "100x16385", "-1920x1080", "1920x-1080", "+1920x1080", "19.2x1080", "1920x1080.5", "1920 x 1080 px", "1920 by 1080", "1920xx1080", "1920,1080", "99999999999999999999x1", "1920 1080", "1920\xC3x1080", "1920x1080x3"};
  bool refused = true;
  std::string first;
  for (const char* b : bad)
    if (!Refused(b)) { refused = false; if (first.empty()) first = b; }
  Chk(refused, "empty, incomplete, zero, oversized, signed, decimal, trailing-text and other malformed sizes are refused and the output untouched" + (first.empty() ? std::string() : " [" + first + "]"));
  os::ImageSize a, b;
  Chk(os::ParseImageSize("1920x1080", &a) && os::ParseImageSize("1080x1920", &b) && a.width == b.height && a.height == b.width && a.width != b.width, "negative control: 1920x1080 and 1080x1920 differ");
}

// EXPORT-0004 (batch plan). Clauses: three views give three names in view order ('Living room.png', 'Kitchen.png', 'Entrance.png'); the characters \ / : * ? " < > | and control characters become '_' ('Plan: level 1/2'
// -> 'Plan_ level 1_2', all nine forbidden characters -> 'a_b_c_d_e_f_g_h_i', a tab -> '_'); blanks at both ends and dots at the end are dropped ('  Hall  ' -> 'Hall', 'Hall...' -> 'Hall'); an empty name, a name of
// blanks and dots only become 'view'; the device names con, PRN, Aux, NUL, COM1, lpt9 get '_' ('con_'), while COM0, COM10, Console and 'con.x' are left alone; non-ASCII text is kept ('Kueche' with umlaut); repeated
// names, compared without regard to case, get _2, _3, ... on their stem (A, A, a, A -> A.png, A_2.png, a_3.png, A_4.png); a suffix that collides with a later name is bumped again (A, A, A_2 -> A.png, A_2.png,
// A_2_2.png); existing files count as taken, case-insensitively (existing 'Kitchen.png' and 'LIVING ROOM.PNG' -> 'Living room_2.png', 'Kitchen_2.png', 'Entrance.png'); an empty list gives an empty plan; an empty
// extension works; a stress list of 40 mixed names gives 40 distinct names (compared in lower case).
D8_EXTRA_TEST(Sq26OutscapeBatchExportPlansOneFilePerView) {
  using V = std::vector<std::string>;
  const V plain = os::BatchExportPlan({"Living room", "Kitchen", "Entrance"}, ".png", {});
  Chk(plain == V({"Living room.png", "Kitchen.png", "Entrance.png"}), "three views give three file names in view order");
  Chk(os::SafeFileStem("Plan: level 1/2") == "Plan_ level 1_2" && os::SafeFileStem("a\\b/c:d*e?f\"g<h>i|j") == "a_b_c_d_e_f_g_h_i_j" && os::SafeFileStem("x\ty\nz") == "x_y_z", "forbidden and control characters become underscores");
  Chk(os::SafeFileStem("a\x1f" "b") == "a_b" && os::SafeFileStem("x!y") == "x!y" && os::SafeFileStem("a\x7f" "b") == "a\x7f" "b" && os::SafeFileStem("Living room") == "Living room", "the unit separator (31) becomes an underscore while '!' (33), space and DEL stay");
  Chk(os::SafeFileStem(" x") == "x" && os::SafeFileStem("x ") == "x" && os::SafeFileStem(" ") == "view" && os::SafeFileStem(".") == "view" && os::SafeFileStem(" . ") == "view" && os::SafeFileStem("...x") == "...x" && os::SafeFileStem("a. .") == "a", "one blank, one dot, edges and a run of leading dots are handled");
  Chk(os::SafeFileStem("  Hall  ") == "Hall" && os::SafeFileStem("Hall...") == "Hall" && os::SafeFileStem("Ha ll. .") == "Ha ll" && os::SafeFileStem(". hidden") == ". hidden" && os::SafeFileStem(" .x") == ".x", "blanks at both ends and dots at the end are dropped (a leading dot stays)");
  Chk(os::SafeFileStem("") == "view" && os::SafeFileStem("   ") == "view" && os::SafeFileStem("...") == "view" && os::SafeFileStem(". .") == "view", "an empty name or one of blanks and dots only becomes 'view'");
  Chk(os::SafeFileStem("con") == "con_" && os::SafeFileStem("PRN") == "PRN_" && os::SafeFileStem("Aux") == "Aux_" && os::SafeFileStem("NUL") == "NUL_" && os::SafeFileStem("COM1") == "COM1_" && os::SafeFileStem("lpt9") == "lpt9_" && os::SafeFileStem("com5") == "com5_", "reserved device names get an underscore");
  Chk(os::SafeFileStem("COM0") == "COM0" && os::SafeFileStem("COM10") == "COM10" && os::SafeFileStem("Console") == "Console" && os::SafeFileStem("con.x") == "con.x" && os::SafeFileStem("LPT") == "LPT" && os::SafeFileStem("CO") == "CO", "near misses are left alone");
  Chk(os::SafeFileStem("K\xC3\xBC" "che") == "K\xC3\xBC" "che", "non-ASCII text is kept");
  Chk(os::BatchExportPlan({"A", "A", "a", "A"}, ".png", {}) == V({"A.png", "A_2.png", "a_3.png", "A_4.png"}), "repeated names, compared without regard to case, get _2, _3, _4");
  Chk(os::BatchExportPlan({"A", "A", "A_2"}, ".png", {}) == V({"A.png", "A_2.png", "A_2_2.png"}), "a suffix that collides with a later name is bumped again");
  Chk(os::BatchExportPlan({"Living room", "Kitchen", "Entrance"}, ".png", {"Kitchen.png", "LIVING ROOM.PNG"}) == V({"Living room_2.png", "Kitchen_2.png", "Entrance.png"}), "existing files count as taken, without regard to case");
  Chk(os::BatchExportPlan({}, ".png", {"a.png"}).empty() && os::BatchExportPlan({"x", "x"}, "", {}) == V({"x", "x_2"}), "an empty list gives an empty plan; an empty extension works");
  Chk(os::BatchExportPlan({"A"}, ".png", {"a.png", "A_2.png", "a_3.png"}) == V({"A_4.png"}), "existing files are skipped past until a free name is found");
  Chk(os::BatchExportPlan({"A"}, ".png", {"a.jpg"}) == V({"A.png"}), "a file with another extension does not block the name");
  V names;
  for (int i = 0; i < 40; ++i) names.push_back(std::string(i % 3 == 0 ? "View" : (i % 3 == 1 ? "VIEW" : "view")) + (i % 5 == 0 ? " 1" : ""));
  const V plan = os::BatchExportPlan(names, ".jpg", {"view.jpg"});
  std::set<std::string> lower;
  for (std::string f : plan) {
    for (char& c : f) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    lower.insert(f);
  }
  Chk(plan.size() == 40 && lower.size() == 40 && lower.count("view.jpg") == 0 && plan[0] == "View 1.jpg", "a stress list of 40 names gives 40 distinct names in lower case, the existing view.jpg avoided");
}

// EXPORT-0020 (report). Clauses: byte counts read '0 B', '1023 B', '1.0 KiB' (1024), '1.5 KiB' (1536), '1.0 MiB' (1048576), '3.2 MiB' (3355443), '1.0 GiB', '1.0 TiB', '5120.0 TiB' (5 PiB: the largest unit is TiB), a negative
// count is '0 B', and 1048575 bytes reads '1.0 MiB' (it would round to 1024.0 KiB); an empty list reports 'No files exported'; one file of 1536 bytes reports 'Exported 1 file, total 1.5 KiB' then 'shot.png  1920 x 1080
// PNG  1.5 KiB' (name, two blanks, size, two blanks, format, two blanks, size of the file); two files of 1536 and 2048 bytes report 'Exported 2 files, total 3.5 KiB' and one line each in order; the lines are
// separated by a line feed and none ends the text; a negative file size adds 0 to the total and shows '0 B'.
D8_EXTRA_TEST(Sq26OutscapeExportReportListsFilesSizesAndSettings) {
  Chk(os::FormatByteSize(0) == "0 B" && os::FormatByteSize(1) == "1 B" && os::FormatByteSize(1023) == "1023 B" && os::FormatByteSize(-5) == "0 B", "below 1024 the size reads in bytes (negative counts as 0)");
  Chk(os::FormatByteSize(1024) == "1.0 KiB" && os::FormatByteSize(1536) == "1.5 KiB" && os::FormatByteSize(1048576) == "1.0 MiB" && os::FormatByteSize(3355443) == "3.2 MiB", "1024, 1536, 1048576 and 3355443 bytes read 1.0 KiB, 1.5 KiB, 1.0 MiB, 3.2 MiB");
  Chk(os::FormatByteSize(1073741824LL) == "1.0 GiB" && os::FormatByteSize(1099511627776LL) == "1.0 TiB" && os::FormatByteSize(5LL * 1024 * 1024 * 1024 * 1024 * 1024) == "5120.0 TiB", "GiB and TiB, and TiB as the largest unit");
  Chk(os::FormatByteSize(1048575) == "1.0 MiB" && os::FormatByteSize(1048524) == "1023.9 KiB" && os::FormatByteSize(1023LL * 1024 * 1024) == "1023.0 MiB" && os::FormatByteSize(1073741823LL) == "1.0 GiB", "a value that would round to 1024.0 moves to the next unit");
  Chk(os::ExportReport({}) == "No files exported", "an empty list reports that no files were exported");
  os::ReportFile a{"shot.png", 1536, 1920, 1080, "PNG"}, b{"shot2.jpg", 2048, 800, 600, "JPEG"};
  Chk(os::ExportReport({a}) == "Exported 1 file, total 1.5 KiB\nshot.png  1920 x 1080  PNG  1.5 KiB", "one file: 'Exported 1 file, total 1.5 KiB' and its line");
  Chk(os::ExportReport({a, b}) == "Exported 2 files, total 3.5 KiB\nshot.png  1920 x 1080  PNG  1.5 KiB\nshot2.jpg  800 x 600  JPEG  2.0 KiB", "two files: the total 3.5 KiB and one line each in order");
  Chk(os::ExportReport({b, a}) == "Exported 2 files, total 3.5 KiB\nshot2.jpg  800 x 600  JPEG  2.0 KiB\nshot.png  1920 x 1080  PNG  1.5 KiB", "the lines follow the order of the list");
  os::ReportFile n{"bad.exr", -512, 4, 2, "EXR"};
  Chk(os::ExportReport({a, n}) == "Exported 2 files, total 1.5 KiB\nshot.png  1920 x 1080  PNG  1.5 KiB\nbad.exr  4 x 2  EXR  0 B", "a negative file size adds 0 to the total and shows 0 B");
  const std::string r = os::ExportReport({a, b});
  Chk(r.back() != '\n' && std::count(r.begin(), r.end(), '\n') == 2, "the lines are separated by a line feed and none ends the text");
}

// MATERIAL-0016 (no seam). Clauses (4 x 1 texels 0, 1, 2, 3): a texel centre (u = 0.125) reads its value, u = 0.25 reads 0.5; at the seam u = 0 and u = 1 Repeat reads 1.5 (the mean of the last and the first texel), Clamp reads
// 0 at u = 0 and 3 at u = 1, Mirror reads 0 and 3; Repeat is periodic with period 1 in both directions (f(u + 1) = f(u), f(u - 2) = f(u), f(u + 3) = f(u)); Mirror reflects at the edges: f(1 + d) = f(1 - d),
// f(-d) = f(d) and has the period 2; Clamp keeps the edge value beyond (f(1.7) = 3, f(-3) = 0); a 2 x 2 texture 0, 1 / 2, 4 reads 1.75 at the centre, and its vertical seam under Repeat reads the mean of the two rows
// (v = 0, u = 0.25: (0 + 2) / 2 = 1); for a seamless image (64 texels of one sine period) the values just left and right of the seam differ by less than 0.01 and follow sin(2 pi u) within 0.002, while a ramp image
// jumps by more than 0.9 between u = 0.98 and u = 0.02 (negative control); a texture of the wrong size reads 0.
D8_EXTRA_TEST(Sq26OutscapeTiledTexturesShowNoSeamForSeamlessImages) {
  using W = os::TextureWrap;
  const std::vector<double> row = {0, 1, 2, 3};
  auto S = [&](double u, W w) { return os::SampleTextureBilinear(row, 4, 1, u, 0.5, w); };
  Chk(Near(S(0.125, W::Repeat), 0.0, 1e-12) && Near(S(0.375, W::Repeat), 1.0, 1e-12) && Near(S(0.875, W::Repeat), 3.0, 1e-12) && Near(S(0.25, W::Repeat), 0.5, 1e-12), "texel centres read their values and the midpoint between the first two reads 0.5");
  Chk(Near(S(0.0, W::Repeat), 1.5, 1e-12) && Near(S(1.0, W::Repeat), 1.5, 1e-12), "Repeat reads 1.5 at the seam (the mean of the last and the first texel)");
  Chk(Near(S(0.0, W::Clamp), 0.0, 1e-12) && Near(S(1.0, W::Clamp), 3.0, 1e-12), "Clamp reads 0 at u = 0 and 3 at u = 1");
  Chk(Near(S(0.0, W::Mirror), 0.0, 1e-12) && Near(S(1.0, W::Mirror), 3.0, 1e-12), "Mirror reads 0 at u = 0 and 3 at u = 1");
  bool periodic = true, mirror = true, clamp = true;
  for (int k = 0; k < 30; ++k) {
    const double u = 0.0713 * k - 0.4;
    periodic = periodic && Near(S(u + 1, W::Repeat), S(u, W::Repeat), 1e-9) && Near(S(u - 2, W::Repeat), S(u, W::Repeat), 1e-9) && Near(S(u + 3, W::Repeat), S(u, W::Repeat), 1e-9);
    const double d = 0.0211 * k;
    mirror = mirror && Near(S(1 + d, W::Mirror), S(1 - d, W::Mirror), 1e-9) && Near(S(-d, W::Mirror), S(d, W::Mirror), 1e-9) && Near(S(u + 2, W::Mirror), S(u, W::Mirror), 1e-9);
    clamp = clamp && Near(S(1.0 + d, W::Clamp), 3.0, 1e-12) && Near(S(-d, W::Clamp), 0.0, 1e-12) ? clamp : false;
  }
  Chk(periodic, "Repeat has the period 1 (also across several periods and negative coordinates)");
  Chk(mirror, "Mirror reflects at the edges and has the period 2");
  Chk(Near(S(1.7, W::Clamp), 3.0, 1e-12) && Near(S(-3.0, W::Clamp), 0.0, 1e-12), "Clamp keeps the edge value beyond the image");
  const std::vector<double> quad = {0, 1, 2, 4};
  Chk(Near(os::SampleTextureBilinear(quad, 2, 2, 0.5, 0.5, W::Repeat), 1.75, 1e-12) && Near(os::SampleTextureBilinear(quad, 2, 2, 0.25, 0.25, W::Repeat), 0.0, 1e-12) && Near(os::SampleTextureBilinear(quad, 2, 2, 0.75, 0.75, W::Repeat), 4.0, 1e-12), "a 2 x 2 texture reads 1.75 at the centre and its texel values at the texel centres");
  Chk(Near(os::SampleTextureBilinear(quad, 2, 2, 0.25, 0.0, W::Repeat), 1.0, 1e-12) && Near(os::SampleTextureBilinear(quad, 2, 2, 0.25, 0.0, W::Clamp), 0.0, 1e-12) && Near(os::SampleTextureBilinear(quad, 2, 2, 0.25, 1.0, W::Repeat), 1.0, 1e-12), "the vertical seam under Repeat reads the mean of the two rows (1), under Clamp the edge row (0)");
  std::vector<double> sine, ramp;
  for (int i = 0; i < 64; ++i) {
    sine.push_back(std::sin(2 * kPi * (i + 0.5) / 64));
    ramp.push_back(i / 63.0);
  }
  const double d = 1e-4;
  const double l = os::SampleTextureBilinear(sine, 64, 1, 1.0 - d, 0.5, W::Repeat), r = os::SampleTextureBilinear(sine, 64, 1, d, 0.5, W::Repeat);
  Chk(std::fabs(l - r) < 0.01 && Near(l, std::sin(2 * kPi * (1.0 - d)), 0.002) && Near(r, std::sin(2 * kPi * d), 0.002), "a seamless image shows no seam: the values left and right of it are close and follow the sine");
  const double rl = os::SampleTextureBilinear(ramp, 64, 1, 0.98, 0.5, W::Repeat), rr = os::SampleTextureBilinear(ramp, 64, 1, 0.02, 0.5, W::Repeat);
  Chk(rl - rr > 0.9, "negative control: a ramp image jumps by more than 0.9 between u = 0.98 and u = 0.02 across the seam");
  Chk(os::SampleTextureBilinear({}, 0, 3, 0.5, 0.5, W::Repeat) == 0.0 && os::SampleTextureBilinear({}, 3, 0, 0.5, 0.5, W::Mirror) == 0.0 && os::SampleTextureBilinear({}, 0, 0, 0.5, 0.5, W::Clamp) == 0.0, "an empty texture of zero width or height reads 0 (the sizes match 0 but are not positive)");
  Chk(os::SampleTextureBilinear(row, 4, 2, 0.5, 0.5, W::Repeat) == 0.0 && os::SampleTextureBilinear(row, 0, 1, 0.5, 0.5, W::Repeat) == 0.0 && os::SampleTextureBilinear(row, 4, 0, 0.5, 0.5, W::Clamp) == 0.0, "a texture of the wrong size reads 0");
}
