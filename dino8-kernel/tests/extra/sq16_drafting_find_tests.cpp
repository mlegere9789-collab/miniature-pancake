// SQ16 drafting: text search with the bit-coded rules of FINDMATCH (include/dino8/kernel/cad2d_sq16_find.h, cad2d_sysvars.h). Every expected hit is counted out by hand in the comment
// above the test; none is read back from the code under test.
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/cad2d_sq16_find.h"
#include "test_registry.h"

namespace {
namespace sv = dino8::kernel::cad2d::sv;
using namespace dino8::kernel::cad2d::sq16;
using Hits = std::vector<std::pair<size_t, size_t>>;

bool Is(const std::string& text, const std::string& query, int rules, const Hits& want) {
  Hits h{{99, 99}};
  return FindWithRules(text, query, rules, h) && h == want;
}

// D8-AUTOCAD-WEB-0022 (narrowed): "FINDMATCH reads or sets the bit-coded FIND matching rules (diacritics=1, wildcards=2, whole words=4, match case=8, half/full width=16), including the wildcard syntax #, @, ., *, ?,
// [ ] and the escape, with 0 meaning all off." (The leading ~ of a wildcard pattern and the half-width katakana forms are not covered.)
// The variable: a whole number 0 to 31, 0 at the start (32, -1, 2.5 and text refused, the value kept). Texts counted by hand (byte offsets from 0):
// T1 = "Front Door and Front Doormat, front door." has F at 0, the first Door ending at 9, the second "Front Door" from 15 to 24 followed by "mat," and the third "front door" from 30 to 39, a full stop at 40.
// Query "Front Door": rules 0 (all off, so case does not matter): (0,10) (15,10) (30,10); 8 (match case): (0,10) (15,10); 4 (whole words): (0,10) (30,10) (the second is followed by "mat"); 12: (0,10); 31: (0,10).
// The wildcard rules, with rules 2: "F*r" on T1: from the F at 0 as long as possible to the last r at 39: (0,40). "D??r": the three Door words (6,4) (21,4) (36,4) and also "d Fr" at 13: (6,4) (13,4) (21,4) (36,4); with 10 (case matters, so the lower-case d of "d Fr" and of the last door do not start a hit): (6,4) (21,4).
// T2 = "x1 y22 z" (x 0, digit 1 at 1, blank 2, y 3, digits 4 and 5, blank 6, z 7): "#" (1,1) (4,1) (5,1); "##" (4,2); "@#" (0,2) (3,2); "." (2,1) (6,1); "[xz]" (0,1) (7,1); "[~xz1]" the five characters
// 2 to 6 one by one; "[a-y]" (0,1) (3,1) (not z); an unclosed "[x" no hits. T3 = "a*b ab a?b": rules 2: "a`*b" (0,3); "a`?b" (7,3); "a*b" (0,10) (a wildcard from the first a to the last b); rules 0: "a*b" (0,3) and
// "a?b" (7,3) (every character stands for itself) and "ab" (4,2) (not (0,3)). Rules 0 with "~x" finds a literal ~x: in "a~x" (1,2); rules 2 with "~x" finds nothing.
// Diacritics, T4 = "café CAFÉ cafe" (c 0, a 1, f 2, é bytes 3 and 4, blank 5, C 6, A 7, F 8, É bytes 9 and 10, blank 11, c 12 to e 15): query "cafe" with rules 0: (0,5) (6,5) (12,4); with 1: (12,4); with 9: (12,4); query
// "café" with 0: (0,5) (6,5) (12,4); with 1: (0,5) (6,5); with 9: (0,5). T5 = "cafe" + e + U+0301 (a decomposed é, bytes 3 to 5): "cafe" with 0: (0,6) (the mark belongs to the letter); with 1: (0,4).
// Width, T6 = full-width "Ｆｒｏｎｔ" (5 characters of 3 bytes, 0 to 14), blank 15, "front" (16 to 20): "front" with 0: (0,15) (16,5); with 16: (16,5); the full-width query with 16: (0,15); with 0: (0,15) (16,5). T7 = "front"
// + U+3000 (3 bytes) + "door" (0 to 11): "front door" with 0: (0,12); with 16: none.
// Whole words, T8 = "indoor door dooré door_ door" (in 0 to 1, door 2 to 5 ...: second word 7 to 10, "dooré" 12 to 17, "door_" 19 to 23, last 25 to 28): "door" with 0: (2,4) (7,4) (12,4) (19,4) (25,4); with 4: (7,4) (25,4).
// Others: "aaaa" with "aa" gives (0,2) (2,2) and "aaa" gives (0,2); an empty query finds nothing; a query "[ab" found literally with rules 0 in "x[ab" at (1,3); invalid UTF-8 is refused. Through the store: FINDMATCH 4 on T1 gives
// (0,10) (30,10) (a hit in 'Doormat' is not reported); 0 gives the three; 8 gives two.
D8_EXTRA_TEST(Sq16FindMatchRules) {
  sv::Store s(false);
  d8test::Check(s.Num("FINDMATCH") == 0, "FINDMATCH is 0 at the start");
  const std::string t1 = "Front Door and Front Doormat, front door.";
  d8test::Check(Is(t1, "Front Door", 0, {{0, 10}, {15, 10}, {30, 10}}) && Is(t1, "Front Door", 8, {{0, 10}, {15, 10}}) && Is(t1, "Front Door", 4, {{0, 10}, {30, 10}}) && Is(t1, "Front Door", 12, {{0, 10}}) &&
                    Is(t1, "Front Door", 31, {{0, 10}}),
                "T1 with no wildcard: all off finds three; match case two; whole words two; both one");
  d8test::Check(Is(t1, "F*r", 2, {{0, 40}}) && Is(t1, "D??r", 2, {{6, 4}, {13, 4}, {21, 4}, {36, 4}}) && Is(t1, "D??r", 10, {{6, 4}, {21, 4}}), "wildcards on T1: F*r (0,40); D??r four (the d of and before Fr too), with case two");
  const std::string t2 = "x1 y22 z";
  d8test::Check(Is(t2, "#", 2, {{1, 1}, {4, 1}, {5, 1}}) && Is(t2, "##", 2, {{4, 2}}) && Is(t2, "@#", 2, {{0, 2}, {3, 2}}) && Is(t2, ".", 2, {{2, 1}, {6, 1}}) && Is(t2, "[xz]", 2, {{0, 1}, {7, 1}}) &&
                    Is(t2, "[~xz1]", 2, {{2, 1}, {3, 1}, {4, 1}, {5, 1}, {6, 1}}) && Is(t2, "[a-y]", 2, {{0, 1}, {3, 1}}) && Is(t2, "[x", 2, {}),
                "digit, letter, non-alphanumeric, sets, ranges, negated sets and an unclosed set on T2");
  d8test::Check(Is(t2, "#", 0, {}) && Is(t2, "@", 0, {}) && Is(t2, "[xz]", 0, {}) && Is(t2, "1", 0, {{1, 1}}), "without the wildcard rule # @ and [ ] are plain characters and find nothing here");
  const std::string t3 = "a*b ab a?b";
  d8test::Check(Is(t3, "a`*b", 2, {{0, 3}}) && Is(t3, "a`?b", 2, {{7, 3}}) && Is(t3, "a*b", 2, {{0, 10}}) && Is(t3, "a*b", 0, {{0, 3}}) && Is(t3, "a?b", 0, {{7, 3}}) && Is(t3, "ab", 0, {{4, 2}}), "the escape and the literal reading");
  d8test::Check(Is("a~x", "~x", 0, {{1, 2}}) && Is("a~x", "~x", 2, {}) && Is("x[ab", "[ab", 0, {{1, 3}}) && Is("x[ab", "[ab", 2, {}), "a ~ and an unclosed [ are literal without wildcards; with them nothing");
  const std::string t4 = "caf\xC3\xA9 CAF\xC3\x89 cafe";
  d8test::Check(Is(t4, "cafe", 0, {{0, 5}, {6, 5}, {12, 4}}) && Is(t4, "cafe", 1, {{12, 4}}) && Is(t4, "cafe", 9, {{12, 4}}), "diacritics: cafe finds all three when ignored, only the plain one when they matter");
  d8test::Check(Is(t4, "caf\xC3\xA9", 0, {{0, 5}, {6, 5}, {12, 4}}) && Is(t4, "caf\xC3\xA9", 1, {{0, 5}, {6, 5}}) && Is(t4, "caf\xC3\xA9", 9, {{0, 5}}), "café finds all three when ignored, the two with accent, and with case only the lower one");
  // Every letter of the Latin-1 supplement (U+00C0 to U+00FF), against the base letter of its canonical decomposition, written from the chart one row of 16 at a time ('-' for a character with no decomposition).
  const char* base_of[4] = {"AAAAAA-CEEEEIIII", "-NOOOOO--UUUUY--", "aaaaaa-ceeeeiiii", "-nooooo--uuuuy-y"};
  bool table_ok = true;
  for (int cp = 0xC0; cp <= 0xFF; ++cp) {
    const std::string ch = {static_cast<char>(0xC3), static_cast<char>(0x80 + (cp - 0xC0))};
    const char b = base_of[(cp - 0xC0) / 16][(cp - 0xC0) % 16];
    if (b != '-') {
      table_ok = table_ok && Is(ch, std::string(1, b), 0, {{0, 2}}) && Is(ch, std::string(1, b), 1, {}) && Is("x" + ch, std::string(1, b), 0, {{1, 2}});
    } else {
      for (char l = 'a'; l <= 'z'; ++l) table_ok = table_ok && Is(ch, std::string(1, l), 0, {});
    }
  }
  d8test::Check(table_ok, "all 64 Latin-1 supplement characters: an accented letter equals its base letter unless accents matter; the others (AE, ETH, multiply, O with stroke, THORN, sharp s and the rest) equal no letter");
  d8test::Check(Is("fa\xC3\xA7" "ade FA\xC3\x87" "ADE", "facade", 0, {{0, 7}, {8, 7}}) && Is("fa\xC3\xA7" "ade", "facade", 1, {}) && Is("\xC3\x89", "\xC3\xA9", 1, {{0, 2}}) && Is("\xC3\x89", "\xC3\xA9", 9, {}) && Is("\xC3\x97", "\xC3\xB7", 0, {}),
                "a cedilla, capital and small accented letters with the case rule, multiply is not divide");
  const std::string t5 = "cafe\xCC\x81";
  d8test::Check(Is(t5, "cafe", 0, {{0, 6}}) && Is(t5, "cafe", 1, {{0, 4}}), "a combining accent belongs to its letter when accents are ignored");
  const std::string t6 = "\xEF\xBC\xA6\xEF\xBD\x92\xEF\xBD\x8F\xEF\xBD\x8E\xEF\xBD\x94 front";
  const std::string fw = "\xEF\xBC\xA6\xEF\xBD\x92\xEF\xBD\x8F\xEF\xBD\x8E\xEF\xBD\x94";
  d8test::Check(Is(t6, "front", 0, {{0, 15}, {16, 5}}) && Is(t6, "front", 16, {{16, 5}}) && Is(t6, fw, 16, {{0, 15}}) && Is(t6, fw, 0, {{0, 15}, {16, 5}}) && Is(t6, fw, 24, {{0, 15}}), "full-width letters equal the plain ones unless the width rule is on");
  const std::string t7 = "front\xE3\x80\x80" "door";
  d8test::Check(Is(t7, "front door", 0, {{0, 12}}) && Is(t7, "front door", 16, {}), "the ideographic space equals a blank unless the width rule is on");
  d8test::Check(Is("indoor door door\xC3\xA9 door_ door", "door", 0, {{2, 4}, {7, 4}, {12, 4}, {19, 4}, {25, 4}}) && Is("indoor door door\xC3\xA9 door_ door", "door", 4, {{7, 4}, {25, 4}}),
                "whole words: inside indoor, before an accented letter and before an underscore do not count");
  d8test::Check(Is("aaaa", "aa", 0, {{0, 2}, {2, 2}}) && Is("aaa", "aa", 0, {{0, 2}}) && Is("abc", "", 0, {}) && Is("", "a", 0, {}), "hits do not overlap; an empty query or text finds nothing");
  Hits h{{1, 1}};
  d8test::Check(!FindWithRules("a\xFF", "a", 0, h) && h.empty() && !FindWithRules("a", "\xC3", 0, h), "text or query that is not UTF-8 is refused");
  d8test::Check(s.SetNumber("FINDMATCH", 4) == sv::Res::Ok && FindWithStore(s, t1, "Front Door", h) && h == Hits({{0, 10}, {30, 10}}), "through the variable: FINDMATCH 4, 'Front Doormat' is not reported");
  d8test::Check(s.SetNumber("FINDMATCH", 0) == sv::Res::Ok && FindWithStore(s, t1, "Front Door", h) && h.size() == 3 && s.SetNumber("FINDMATCH", 8) == sv::Res::Ok && FindWithStore(s, t1, "Front Door", h) && h.size() == 2, "FINDMATCH 0: three; 8: two");
  d8test::Check(s.SetNumber("FINDMATCH", 31) == sv::Res::Ok && s.SetNumber("FINDMATCH", 32) == sv::Res::OutOfRange && s.SetNumber("FINDMATCH", -1) == sv::Res::OutOfRange && s.SetText("FINDMATCH", "2.5") == sv::Res::BadType &&
                    s.SetText("FINDMATCH", "case") == sv::Res::BadType && s.Num("FINDMATCH") == 31,
                "31 is accepted; 32, -1, 2.5 and text are refused and the value stays");
}

}  // namespace
