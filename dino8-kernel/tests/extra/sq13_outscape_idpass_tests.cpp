// SQ13 outscape: the cryptomatte-style ID pass (dino8/kernel/outscape_idpass.h).
//
// Row D8-BLENDER-CENSUS-0916 (narrowed statement): the material ID pass names a material by the 32-bit MurmurHash3 (x86,
// seed 0) of its UTF-8 name, and when the exponent field of that word is 0 or 255 the lowest exponent bit is flipped, so the
// word read as a float is always a normal number; the manifest maps each distinct name, in first-appearance order, to the
// 8 lower-case hex digits of its word; a pixel keeps the best N (id, coverage) pairs ranked by descending coverage (ties by
// ascending id bits) with empty slots (0, 0) after them, and the matte of a name is the coverage stored for its id.
//
// Oracles (none read from the code under test):
//  * MurmurHash3_x86_32 words: the third-party library mmh3 5.3.2 (a C implementation of Appleby's reference), run on the
//    UTF-8 bytes of each name with seed 0; the classic published vectors ("" seed 1 = 0x514e28b7, "test" = 0xba6bd213,
//    "Hello, world!" = 0xc0363e43, the quick brown fox = 0x2e4ff723) are among them. The exponent rule is applied by a
//    separate Python reference (struct pack / unpack) over the same words; names whose raw exponent is 0 (m5, m301) and
//    255 (m111, m426) were found by brute-force search in that script, and the empty name hashes to 0 (exponent 0).
//  * float reading: IEEE-754 binary32 constants (0x3f800000 = 1, 0xc0000000 = -2, 0x3f000000 = 0.5).
//  * the manifest text and the pixel ranks are written by hand below; weights are multiples of 1/16 so every sum is exact.
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_idpass.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;

struct HashVector {
  const char* name;
  uint32_t raw;   // MurmurHash3_x86_32 seed 0
  uint32_t word;  // after the exponent rule
};

}  // namespace

D8_EXTRA_TEST(Sq13OutscapeCryptomatteIdIsMurmur3WithTheExponentFix) {
  const HashVector vectors[] = {
      {"", 0x00000000, 0x00800000},
      {"a", 0x3c2569b2, 0x3c2569b2},
      {"ab", 0x9bbfd75f, 0x9bbfd75f},
      {"abc", 0xb3dd93fa, 0xb3dd93fa},
      {"abcd", 0x43ed676a, 0x43ed676a},
      {"abcde", 0xe89b9af6, 0xe89b9af6},
      {"abcdef", 0x6181c085, 0x6181c085},
      {"abcdefg", 0x883c9b06, 0x883c9b06},
      {"abcdefgh", 0x49ddccc4, 0x49ddccc4},
      {"abcdefghi", 0x421406f0, 0x421406f0},
      {"test", 0xba6bd213, 0xba6bd213},
      {"Hello, world!", 0xc0363e43, 0xc0363e43},
      {"The quick brown fox jumps over the lazy dog", 0x2e4ff723, 0x2e4ff723},
      {"bunny", 0x13851a76, 0x13851a76},
      {"MatWood", 0x1e7340bc, 0x1e7340bc},
      {"MatGlass", 0xbb83029c, 0xbb83029c},
      {"\x4d\xc3\xa9\x74\x61\x6c", 0x68f14288, 0x68f14288},
      {"\xe6\x9c\xa8\xe6\x9d\x90", 0xbccd585c, 0xbccd585c},
      {"m5", 0x003a0188, 0x00ba0188},
      {"m301", 0x804db440, 0x80cdb440},
      {"m111", 0x7fbdb764, 0x7f3db764},
      {"m426", 0xff818c09, 0xff018c09},
  };
  for (const HashVector& v : vectors) {
    const std::string n = v.name;
    d8test::Check(os::Murmur3X86_32(n, 0) == v.raw, ("murmur3 seed 0 of '" + n + "' equals the reference word").c_str());
    d8test::Check(os::IdBitsOfName(n) == v.word, ("id bits of '" + n + "' equal the reference word after the exponent rule").c_str());
  }
  // The seed is part of the hash (published vectors): "" seed 1 = 0x514e28b7, "" seed 0xffffffff = 0x81f16f39.
  d8test::Check(os::Murmur3X86_32("", 1) == 0x514e28b7u && os::Murmur3X86_32("", 0xffffffffu) == 0x81f16f39u,
                "murmur3 with a seed: the published empty-input vectors");
  d8test::Check(os::Murmur3X86_32("test") == 0xba6bd213u && os::Murmur3X86_32("") == 0u, "the seed defaults to 0");
  // Negative controls: a one-letter change changes the id; case matters; the id is never the empty-slot value 0.
  d8test::Check(os::IdBitsOfName("MatWood") != os::IdBitsOfName("MatWooD") && os::IdBitsOfName("a") != os::IdBitsOfName("b"),
                "different names give different ids");
  d8test::Check(os::IdBitsOfName("") != 0u, "no name maps to the empty-slot id 0");
  // The exponent rule over many names: always 1..254, always a normal float, and the float carries exactly those bits.
  int flipped = 0;
  bool allNormal = true, allBitsKept = true, allExp = true;
  for (int i = 0; i < 20000; ++i) {
    const std::string n = "Mat" + std::to_string(i);
    const uint32_t raw = os::Murmur3X86_32(n, 0), w = os::IdBitsOfName(n);
    const uint32_t e = (w >> 23) & 255u;
    if (e < 1u || e > 254u) allExp = false;
    if (!std::isnormal(os::IdFloatOfBits(w))) allNormal = false;
    const uint32_t rawExp = (raw >> 23) & 255u;
    if (rawExp == 0u || rawExp == 255u) {
      ++flipped;
      if (w != (raw ^ 0x800000u)) allBitsKept = false;
    } else if (w != raw) {
      allBitsKept = false;
    }
  }
  d8test::Check(allExp && allNormal, "20000 names: every id has an exponent of 1..254 and reads as a normal float");
  d8test::Check(allBitsKept, "ids equal the hash, except the lowest exponent bit flips when the raw exponent is 0 or 255");
  // about 2/256 of the words need the flip (here 20000 names); the exact count is not claimed, only that both paths ran
  d8test::Check(flipped > 50 && flipped < 400, "the exponent flip is exercised by a few percent of 20000 names");
  // IEEE binary32 reading of the 32 bits.
  d8test::Check(os::IdFloatOfBits(0x3f800000u) == 1.0f && os::IdFloatOfBits(0xc0000000u) == -2.0f &&
                    os::IdFloatOfBits(0x3f000000u) == 0.5f,
                "bits read as an IEEE binary32 float: 1, -2, 0.5");
  // Hex: 8 lower-case digits, zero padded.
  d8test::Check(os::IdHex(0x00ba0188u) == "00ba0188" && os::IdHex(0xbb83029cu) == "bb83029c" && os::IdHex(0u) == "00000000",
                "hex form is 8 lower-case digits, zero padded");
}

D8_EXTRA_TEST(Sq13OutscapeCryptomatteManifestListsNamesAsHexInFirstAppearanceOrder) {
  const std::vector<std::string> names = {"MatWood", "MatGlass", "q\"uo\\te", "MatWood", "\xe6\x9c\xa8\xe6\x9d\x90", "tab\there"};
  const std::string expected =
      "{\"MatWood\":\"1e7340bc\",\"MatGlass\":\"bb83029c\",\"q\\\"uo\\\\te\":\"fa73f85c\","
      "\"\xe6\x9c\xa8\xe6\x9d\x90\":\"bccd585c\",\"tab\\u0009here\":\"d6c0da96\"}";
  d8test::Check(os::IdManifest(names) == expected,
                "manifest: first-appearance order, the repeated name once, quote and backslash escaped, control as \\u0009, UTF-8 kept");
  d8test::Check(os::IdManifest({}) == "{}", "an empty material list gives an empty manifest");
  d8test::Check(os::IdManifest({"MatGlass", "MatWood"}) == "{\"MatGlass\":\"bb83029c\",\"MatWood\":\"1e7340bc\"}",
                "the order of the manifest follows the order the names are given in");
  d8test::Check(os::IdManifest({"m5"}) == "{\"m5\":\"00ba0188\"}", "a name whose raw exponent was 0 is listed with the flipped word");
}

D8_EXTRA_TEST(Sq13OutscapeCryptomattePixelRanksCoverageAndTheMatteReadsItBack) {
  const uint32_t wood = os::IdBitsOfName("MatWood"), glass = os::IdBitsOfName("MatGlass"), bunny = os::IdBitsOfName("bunny"),
                 test = os::IdBitsOfName("test");
  // 16 sub-pixel samples of weight 1/16: wood 8, bunny 4, glass 3, test 1.
  std::vector<os::IdSample> s;
  for (int i = 0; i < 8; ++i) s.push_back({wood, 1.0 / 16});
  for (int i = 0; i < 4; ++i) s.push_back({bunny, 1.0 / 16});
  for (int i = 0; i < 3; ++i) s.push_back({glass, 1.0 / 16});
  s.push_back({test, 1.0 / 16});
  const std::vector<os::IdCoverage> p3 = os::EncodeIdPixel(s, 3);
  d8test::Check(p3.size() == 3 && p3[0].id == wood && p3[0].coverage == 0.5 && p3[1].id == bunny && p3[1].coverage == 0.25 &&
                    p3[2].id == glass && p3[2].coverage == 0.1875,
                "pixel record: summed per id and ranked by descending coverage (0.5, 0.25, 0.1875)");
  d8test::Check(os::IdMatte(p3, wood) == 0.5 && os::IdMatte(p3, glass) == 0.1875, "matte of a kept id is its coverage");
  d8test::Check(os::IdMatte(p3, test) == 0.0, "an id ranked below the kept slots has no matte (its 1/16 is lost)");
  d8test::Check(os::IdMatte(p3, os::IdBitsOfName("absent")) == 0.0, "an id that is not in the pixel has matte 0");
  // The order of the samples does not matter.
  std::vector<os::IdSample> r(s.rbegin(), s.rend());
  const std::vector<os::IdCoverage> p3r = os::EncodeIdPixel(r, 3);
  bool same = p3r.size() == p3.size();
  for (size_t i = 0; same && i < p3.size(); ++i) same = p3r[i].id == p3[i].id && p3r[i].coverage == p3[i].coverage;
  d8test::Check(same, "the record does not depend on the order of the samples");
  // Enough slots keeps everything, coverages add up to 1, and unused slots are empty.
  const std::vector<os::IdCoverage> p6 = os::EncodeIdPixel(s, 6);
  d8test::Check(p6.size() == 6 && p6[3].id == test && p6[3].coverage == 0.0625 && p6[4].id == 0u && p6[4].coverage == 0.0 &&
                    p6[5].id == 0u && p6[5].coverage == 0.0,
                "six slots: all four ids kept, the last two slots are empty (0, 0)");
  d8test::Check(p6[0].coverage + p6[1].coverage + p6[2].coverage + p6[3].coverage == 1.0, "kept coverages add up to 1");
  // Ties rank by ascending id bits: bunny (0x1385...) before glass (0xbb83...), though glass was listed first.
  std::vector<os::IdSample> t;
  for (int i = 0; i < 8; ++i) t.push_back({wood, 1.0 / 16});
  for (int i = 0; i < 4; ++i) t.push_back({glass, 1.0 / 16});
  for (int i = 0; i < 4; ++i) t.push_back({bunny, 1.0 / 16});
  const std::vector<os::IdCoverage> pt = os::EncodeIdPixel(t, 3);
  d8test::Check(pt[0].id == wood && pt[1].id == bunny && pt[2].id == glass && pt[1].coverage == 0.25 && pt[2].coverage == 0.25,
                "equal coverages rank by ascending id bits");
  // A single-slot record keeps only the dominant id.
  const std::vector<os::IdCoverage> p1 = os::EncodeIdPixel(s, 1);
  d8test::Check(p1.size() == 1 && p1[0].id == wood && os::IdMatte(p1, bunny) == 0.0, "one slot keeps the dominant id only");
  // No samples: all slots empty; the empty-slot id never produces a matte.
  const std::vector<os::IdCoverage> pe = os::EncodeIdPixel({}, 2);
  d8test::Check(pe.size() == 2 && pe[0].id == 0u && pe[1].coverage == 0.0 && os::IdMatte(pe, 0u) == 0.0,
                "a pixel with no samples has empty slots and the id 0 selects nothing");
  // Samples that hit nothing carry id 0: they take a slot and coverage like any id, but id 0 never selects a matte.
  const std::vector<os::IdCoverage> pb = os::EncodeIdPixel({{0u, 0.25}, {wood, 0.75}}, 2);
  d8test::Check(pb[0].id == wood && pb[0].coverage == 0.75 && pb[1].id == 0u && pb[1].coverage == 0.25 && os::IdMatte(pb, wood) == 0.75 && os::IdMatte(pb, 0u) == 0.0,
                "background samples (id 0) are ranked like any id but selecting id 0 gives no matte");
  // Whole-pass selection: a 2 x 2 image, matte of wood = (1, 0.5, 0, 0.5625 from 9/16).
  std::vector<std::vector<os::IdSample>> px(4);
  px[0] = {{wood, 1.0}};
  px[1] = {{wood, 0.5}, {glass, 0.5}};
  px[2] = {{glass, 1.0}};
  px[3] = {{wood, 0.5625}, {bunny, 0.4375}};
  const double want[4] = {1.0, 0.5, 0.0, 0.5625};
  bool all = true;
  for (int i = 0; i < 4; ++i)
    if (os::IdMatte(os::EncodeIdPixel(px[i], 2), wood) != want[i]) all = false;
  d8test::Check(all, "matte of one material over four pixels: 1, 0.5, 0, 0.5625");
}
