// Squad "flow", wave 11: text and number utility nodes (String Length, String to Value, Float to Integer, Format String).
// One test per Register row. Each builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text,
// reloads and solves again; expected values are hand-worked tables written below (counted characters, decimal arithmetic,
// the definitions of floor / ceiling / truncate). Nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
// Each component documents itself: the palette entry carries a description of what it does and which corners it settles.
bool Documented(const std::string& type) {
  const NodeDef* d = Palette(type);
  return d && d->description.size() > 60;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0432 String Length: count characters.
// Oracle: counting the characters of each string by hand (a character is one Unicode code point; UTF-8 bytes noted for the negative control):
//   "hello" 5; "" 0; "a b  c" 6 (the two spaces between b and c count); "na" + i-diaeresis + "ve" 5 (6 bytes); three CJK characters 3 (9 bytes);
//   an emoji followed by x 2 (5 bytes); tab + newline 2; a single 4-byte character 1; "12345678901234567890" 20.
D8_EXTRA_TEST(Sq11FlowStringLengthCountsCharacters) {
  Chk(InPalette("String Length", "Blender Geometry", "Text"), "String Length is in the palette under Blender Geometry > Text");
  Chk(Documented("String Length"), "String Length carries a description in the palette");
  struct Row { std::string s; long long chars; size_t bytes; };
  const std::vector<Row> rows = {
      {"hello", 5, 5},
      {"", 0, 0},
      {"a b  c", 6, 6},
      {std::string("na") + "\xC3\xAF" + "ve", 5, 6},
      {std::string("\xE6\x97\xA5") + "\xE6\x9C\xAC" + "\xE8\xAA\x9E", 3, 9},
      {std::string("\xF0\x9F\x98\x80") + "x", 2, 5},
      {"\t\n", 2, 2},
      {std::string("\xF0\x9F\x98\x80"), 1, 4},
      {"12345678901234567890", 20, 20},
  };
  Rig r("String Length");
  Chk(r.node != nullptr, "String Length can be added to a graph");
  if (!r.node) return;
  std::vector<Value> items;
  for (const Row& w : rows) items.push_back(T(w.s));
  r.FeedList(0, items);
  BothWays(r, "String Length list", [&](Rig& x, const std::string& w) {
    const std::vector<Value> out = x.Items(0);
    Chk(out.size() == rows.size(), w + ": one length per string (got " + std::to_string(out.size()) + ")");
    for (size_t i = 0; i < rows.size() && i < out.size(); ++i) {
      Chk(out[i].kind == Kind::Integer && out[i].num == static_cast<double>(rows[i].chars),
          w + ": string #" + std::to_string(i) + " has " + std::to_string(rows[i].chars) + " characters (got " + std::to_string(static_cast<long long>(out[i].num)) + ")");
    }
  });
  // negative control: the length is not the byte count for the multi-byte strings
  Chk(rows[3].chars != static_cast<long long>(rows[3].bytes) && rows[4].chars != static_cast<long long>(rows[4].bytes) && rows[5].chars != static_cast<long long>(rows[5].bytes),
      "negative control: characters differ from bytes for the accented, CJK and emoji strings");
  // typed text survives the .dflow save (raw UTF-8 in the file)
  Rig t("String Length");
  t.Set(0, T(rows[3].s));
  BothWays(t, "String Length typed", [&](Rig& x, const std::string& w) {
    Chk(x.Items(0).size() == 1 && x.Num(0) == 5, w + ": the typed string with an accented letter has 5 characters");
  });
  // the default input is the empty string: length 0
  Rig d("String Length");
  d.Solve();
  Chk(d.Items(0).size() == 1 && d.Num(0) == 0, "with nothing typed the length is 0");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0434 String to Value: parse a number.
// Oracle: decimal reading of the longest number prefix (sign, digits, fraction, exponent), worked by hand:
//   "12.5abc" -> 12.5 (4 chars); "-3" -> -3 (2); "+7" -> 7 (2); "1e3x" -> 1000 (3); "1E-2" -> 0.01 (4); "abc" -> 0 (0); "" -> 0 (0);
//   ".5" -> 0.5 (2); "5." -> 5 (2); "1e" -> 1 (1, the e has no digits); "1e+" -> 1 (1); "-" -> 0 (0); "." -> 0 (0); "-.5e1" -> -5 (5); "1.5.2" -> 1.5 (3);
//   " 5" -> 0 (0, a leading space is not part of a number); "0x10" -> 0 (1); "inf" -> 0 (0); "nan" -> 0 (0); "00012" -> 12 (5); "3,5" -> 3 (1); "1e2e3" -> 100 (3);
//   "-0" -> 0 (2); "2.50" -> 2.5 (4); "7-3" -> 7 (1); "1e+3x" -> 1000 (4); "2E+1" -> 20 (4); "1e9x" -> 1e9 (3); "1.9x" -> 1.9 (3); ".9" -> 0.9 (2); "9.99e9" -> 9990000000 (6) (the digit 9 counts in every position).
D8_EXTRA_TEST(Sq11FlowStringToValueParsesTheNumberPrefix) {
  Chk(InPalette("String to Value", "Blender Geometry", "Text"), "String to Value is in the palette under Blender Geometry > Text");
  Chk(Documented("String to Value"), "String to Value carries a description in the palette");
  struct Row { const char* s; double v; long long len; };
  const std::vector<Row> rows = {
      {"12.5abc", 12.5, 4}, {"-3", -3, 2}, {"+7", 7, 2}, {"1e3x", 1000, 3}, {"1E-2", 0.01, 4}, {"abc", 0, 0}, {"", 0, 0}, {".5", 0.5, 2}, {"5.", 5, 2},
      {"1e", 1, 1}, {"1e+", 1, 1}, {"-", 0, 0}, {".", 0, 0}, {"-.5e1", -5, 5}, {"1.5.2", 1.5, 3}, {" 5", 0, 0}, {"0x10", 0, 1}, {"inf", 0, 0},
      {"nan", 0, 0}, {"00012", 12, 5}, {"3,5", 3, 1}, {"1e2e3", 100, 3}, {"-0", 0, 2}, {"2.50", 2.5, 4}, {"7-3", 7, 1},
      {"1e+3x", 1000, 4}, {"2E+1", 20, 4}, {"1e9x", 1e9, 3}, {"1.9x", 1.9, 3}, {".9", 0.9, 2}, {"9.99e9", 9.99e9, 6},
  };
  Rig r("String to Value");
  Chk(r.node != nullptr, "String to Value can be added to a graph");
  if (!r.node) return;
  std::vector<Value> items;
  for (const Row& w : rows) items.push_back(T(w.s));
  r.FeedList(0, items);
  BothWays(r, "String to Value list", [&](Rig& x, const std::string& w) {
    const std::vector<Value> vals = x.Items(0), lens = x.Items(1);
    Chk(vals.size() == rows.size() && lens.size() == rows.size(), w + ": one Value and one Length per string");
    for (size_t i = 0; i < rows.size() && i < vals.size() && i < lens.size(); ++i) {
      Chk(vals[i].kind == Kind::Number && Near(vals[i].num, rows[i].v, 1e-15),
          w + ": \"" + rows[i].s + "\" has the value " + std::to_string(rows[i].v) + " (got " + std::to_string(vals[i].num) + ")");
      Chk(lens[i].kind == Kind::Integer && lens[i].num == static_cast<double>(rows[i].len),
          w + ": \"" + rows[i].s + "\" uses " + std::to_string(rows[i].len) + " characters (got " + std::to_string(static_cast<long long>(lens[i].num)) + ")");
    }
  });
  // negative control: a string with no number in front of it has length 0 although it is not empty, and "12.5abc" does not parse as 125 or 12.
  Chk(rows[5].len == 0 && rows[0].v != 12 && rows[0].v != 125, "negative control: the table separates the fraction from the integer part");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0395 Float to Integer: round a number to an integer, four modes.
// Oracle: the definitions. floor(x) = largest integer <= x; ceiling(x) = smallest integer >= x; truncate(x) = integer part toward zero; round(x) = nearest
// integer with exact halves away from zero. Hand-worked table (Mode 0 Round, 1 Floor, 2 Ceiling, 3 Truncate):
//      x           R    F    C    T
//      2.5         3    2    3    2
//     -2.5        -3   -3   -2   -2
//      1.2         1    1    2    1
//     -1.2        -1   -2   -1   -1
//      7.9999      8    7    8    7
//     -0.4         0   -1    0    0
//      3           3    3    3    3
//      0.49999     0    0    1    0
//     -0.5        -1   -1    0    0
//      1e15 + 0.5  1e15+1  1e15  1e15+1  1e15   (0.5 is exactly representable at 1e15)
// Refusals: a Mode outside 0..3, NaN, infinity, and a result beyond 2^53 = 9007199254740992 (that value itself is allowed).
D8_EXTRA_TEST(Sq11FlowFloatToIntegerFourModes) {
  Chk(InPalette("Float to Integer", "Blender Geometry", "Utilities"), "Float to Integer is in the palette under Blender Geometry > Utilities");
  Chk(Documented("Float to Integer"), "Float to Integer carries a description in the palette");
  const double big = 1e15;
  const std::vector<double> xs = {2.5, -2.5, 1.2, -1.2, 7.9999, -0.4, 3.0, 0.49999, -0.5, big + 0.5};
  const std::vector<std::vector<double>> want = {
      {3, -3, 1, -1, 8, 0, 3, 0, -1, big + 1},   // round
      {2, -3, 1, -2, 7, -1, 3, 0, -1, big},      // floor
      {3, -2, 2, -1, 8, 0, 3, 1, 0, big + 1},    // ceiling
      {2, -2, 1, -1, 7, 0, 3, 0, 0, big},       // truncate
  };
  const char* names[] = {"Round", "Floor", "Ceiling", "Truncate"};
  for (int mode = 0; mode < 4; ++mode) {
    Rig r("Float to Integer");
    Chk(r.node != nullptr, "Float to Integer can be added to a graph");
    if (!r.node) return;
    r.FeedNums(0, xs);
    r.Set(1, I(mode));
    BothWays(r, std::string("Float to Integer ") + names[mode], [&](Rig& x, const std::string& w) {
      const std::vector<Value> out = x.Items(0);
      Chk(out.size() == xs.size(), w + ": one integer per number");
      bool kinds = true;
      for (const Value& v : out) kinds = kinds && v.kind == Kind::Integer;
      Chk(kinds, w + ": the results are Integers");
      Chk(SameNums(x.Numbers(0), want[static_cast<size_t>(mode)], 0.0), w + ": column " + Join(want[static_cast<size_t>(mode)]) + " got " + Join(x.Numbers(0)));
    });
  }
  {  // nothing typed: the default Float is 0 and the default Mode Round give 0
    Rig r("Float to Integer");
    r.Solve();
    Chk(r.node->error.empty() && r.Items(0).size() == 1 && r.Num(0) == 0, "with nothing typed the result is the integer 0");
  }
  {  // a Float that is not a number counts as 0
    Rig r("Float to Integer");
    r.Set(0, T("not a number"));
    r.Solve();
    Chk(r.node->error.empty() && r.Items(0).size() == 1 && r.Num(0) == 0, "a text as Float gives the integer 0");
  }
  {  // default Mode is Round
    Rig r("Float to Integer");
    r.FeedNums(0, {2.5, -2.5, 0.4});
    r.Solve();
    Chk(SameNums(r.Numbers(0), {3, -3, 0}, 0.0), "the default mode is Round (half away from zero): 2.5 -> 3, -2.5 -> -3, 0.4 -> 0, got " + Join(r.Numbers(0)));
  }
  // negative control: -2.5 differs between the modes (round -3 vs ceiling -2), so no mode is a copy of another
  Chk(want[0][1] != want[2][1] && want[1][1] != want[3][1], "negative control: round and ceiling differ at -2.5, floor and truncate differ at -2.5");
  {  // refusals
    struct Bad { double x; int mode; const char* why; };
    const Bad bads[] = {{1.5, 4, "Mode 4"}, {1.5, -1, "Mode -1"}, {std::nan(""), 0, "NaN"}, {INFINITY, 1, "infinity"}, {-INFINITY, 3, "minus infinity"},
                        {9007199254740994.0, 0, "2^53 + 2"}, {-9007199254740994.0, 2, "-(2^53 + 2)"}};
    for (const Bad& b : bads) {
      Rig q("Float to Integer");
      q.Set(0, N(b.x));
      q.Set(1, I(b.mode));
      q.Solve();
      Chk(!q.node->error.empty() && q.Out(0).ItemCount() == 0, std::string("Float to Integer flags ") + b.why + " and gives nothing");
    }
    Rig edge("Float to Integer");
    edge.Set(0, N(9007199254740992.0));
    edge.Solve();
    Chk(edge.node->error.empty() && edge.Num(0) == 9007199254740992.0, "2^53 itself is accepted");
    Rig edge2("Float to Integer");
    edge2.Set(0, N(-9007199254740992.0));
    edge2.Set(1, I(1));
    edge2.Solve();
    Chk(edge2.node->error.empty() && edge2.Num(0) == -9007199254740992.0, "-(2^53) itself is accepted");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0435 Format String: text template with fields.
// Oracle: the template language is written out in the node's statement and each case below is worked by hand character by character:
//   "{0}+{1}" with [3, 4.5] -> "3+4.5"; "{1} {0} {1}" with ["a","b"] -> "b a b"; "{{{0}}}" with [7 (integer)] -> "{7}"; "no fields" -> "no fields"; "" -> "";
//   "x={0}" with 0.1 -> "x=0.1", with 1/3 -> "x=0.333333333333333" (15 significant digits), with 1e20 -> "x=1e+20", with -2.0 -> "x=-2", integer 5 -> "x=5", true -> "x=true", false -> "x=false";
//   "{0}{0}" with integer 12 -> "1212"; "{10}" with the eleven values 0..10 -> "10"; "{0}" with the text "{1}" -> "{1}" (a value is not expanded again);
//   "a}}b{{c" -> "a}b{c"; a template that does not use all values is fine: "{1}" with [1, 2, 3] -> "2".
// Refusals (flagged, no output): "{2}" with two values, "{}", "{a}", "{0" (no closing brace), "}", "a}b", "{", "{0}" with no values, "{-1}", "{ 0}", and a field of more than six digits ("{0000001}" would otherwise be item 1); a field of exactly six digits is fine ("{000001}" with [1, 2] -> "2").
D8_EXTRA_TEST(Sq11FlowFormatStringFillsTheFields) {
  Chk(InPalette("Format String", "Blender Geometry", "Text"), "Format String is in the palette under Blender Geometry > Text");
  Chk(Documented("Format String"), "Format String carries a description in the palette");
  struct Case { std::string fmt; std::vector<Value> vals; std::string want; };
  std::vector<Value> eleven;
  for (int i = 0; i <= 10; ++i) eleven.push_back(I(i));
  const std::vector<Case> cases = {
      {"{0}+{1}", {N(3), N(4.5)}, "3+4.5"},
      {"{1} {0} {1}", {T("a"), T("b")}, "b a b"},
      {"{{{0}}}", {I(7)}, "{7}"},
      {"no fields", {}, "no fields"},
      {"", {}, ""},
      {"x={0}", {N(0.1)}, "x=0.1"},
      {"x={0}", {N(1.0 / 3.0)}, "x=0.333333333333333"},
      {"x={0}", {N(1e20)}, "x=1e+20"},
      {"x={0}", {N(-2.0)}, "x=-2"},
      {"x={0}", {I(5)}, "x=5"},
      {"x={0}", {B(true)}, "x=true"},
      {"x={0}", {B(false)}, "x=false"},
      {"{0}{0}", {I(12)}, "1212"},
      {"{10}", eleven, "10"},
      {"{0}", {T("{1}")}, "{1}"},
      {"a}}b{{c", {}, "a}b{c"},
      {"{1}", {I(1), I(2), I(3)}, "2"},
      {"[{0}] and [{1}]", {T("left"), T("")}, "[left] and []"},
      {"{000001}", {I(1), I(2)}, "2"},
  };
  for (const Case& cs : cases) {
    Rig r("Format String");
    Chk(r.node != nullptr, "Format String can be added to a graph");
    if (!r.node) return;
    r.Set(0, T(cs.fmt));
    if (!cs.vals.empty()) r.FeedList(1, cs.vals);
    BothWays(r, "Format String \"" + cs.fmt + "\"", [&](Rig& x, const std::string& w) {
      Chk(x.node->error.empty() && x.Texts(0).size() == 1 && x.Texts(0)[0] == cs.want,
          w + ": gives \"" + cs.want + "\" (got \"" + (x.Texts(0).empty() ? std::string("<nothing>") : x.Texts(0)[0]) + "\")");
    });
  }
  struct Bad { std::string fmt; std::vector<Value> vals; };
  const std::vector<Bad> bads = {{"{2}", {I(1), I(2)}}, {"{}", {I(1)}}, {"{a}", {I(1)}}, {"{0", {I(1)}}, {"}", {I(1)}}, {"a}b", {I(1)}}, {"{", {I(1)}},
                                 {"{0}", {}}, {"{-1}", {I(1)}}, {"{ 0}", {I(1)}}, {"{0000001}", {I(1), I(2)}}};
  for (const Bad& b : bads) {
    Rig q("Format String");
    q.Set(0, T(b.fmt));
    if (!b.vals.empty()) q.FeedList(1, b.vals);
    q.Solve();
    Chk(!q.node->error.empty() && q.Out(0).ItemCount() == 0, "Format String flags the template \"" + b.fmt + "\" and gives no output");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0085 Text Distance: edit distance between texts.
// Oracle: the Levenshtein distance (unit cost insert, delete, substitute) worked out by hand with the classic dynamic-programming table for each pair:
//   kitten/sitting 3 (k->s, e->i, insert g); flaw/lawn 2 (delete f, insert n); sunday/saturday 3 (insert a, insert t, n->r); intention/execution 5; ""/abc 3; abc/"" 3; ""/"" 0;
//   same/same 0; a/b 1; ab/ba 2 (a swap is two edits); in code points: na-i-diaeresis-ve / naive 1 and three CJK characters / the first two 1 and / the first two plus a different third 1
//   (a byte-wise count would give 2 and 3); a lead byte shared by two different characters (U+65E5 / U+672C) and characters whose code points differ by exactly the bits a lead byte holds (U+00EF / U+10EF, U+65E5 / U+265E5) each 1;
//   a cut-off sequence ("a" followed by E6 97) counts byte by byte: against "a" it is 2, E6 97 against the empty text 2, one stray continuation byte 1. Case Sensitive (the default) true: ABC/abc 3 and Hello/hELLO 5; false: both 0; the fold is for ASCII letters only: E-acute/e-acute stays 1 when false.
//   Limit: 20000 characters against "" gives 20000, 20001 characters are refused with no output. Lists of texts match item by item: [kitten flaw] against [sitting lawn] -> [3 2].
D8_EXTRA_TEST(Sq11FlowTextDistanceLevenshtein) {
  Chk(InPalette("Text Distance", "Sets", "Text"), "Text Distance is in the palette under Sets > Text");
  Chk(Documented("Text Distance"), "Text Distance carries a description in the palette");
  struct Row { std::string a, b; bool cs; long long want; };
  const std::string nai = std::string("na") + "\xC3\xAF" + "ve";
  const std::string cjk3 = std::string("\xE6\x97\xA5") + "\xE6\x9C\xAC" + "\xE8\xAA\x9E", cjk2 = std::string("\xE6\x97\xA5") + "\xE6\x9C\xAC", cjk3b = std::string("\xE6\x97\xA5") + "\xE6\x9C\xAC" + "\xE4\xBA\xBA";
  const std::string eacute = "\xC3\x89", eacute_lower = "\xC3\xA9";
  // different characters that start with the same lead byte, or whose code points would collide if a lead byte kept stray bits: U+65E5 / U+672C (E6 97 A5 / E6 9C AC);
  // i-diaeresis U+00EF (C3 AF) / U+10EF (E1 83 AF, a Georgian letter); U+65E5 (E6 97 A5) / U+265E5 (F0 A6 97 A5, a CJK extension B ideograph): each pair is one substitution.
  const std::string u8a = "\xE6\x97\xA5", u8b = "\xE6\x9C\xAC", iuml = "\xC3\xAF", georgian = "\xE1\x83\xAF", cjk_a = "\xE6\x97\xA5", cjk_ext_b = "\xF0\xA6\x97\xA5";
  const std::vector<Row> rows = {
      {"kitten", "sitting", true, 3}, {"flaw", "lawn", true, 2}, {"sunday", "saturday", true, 3}, {"intention", "execution", true, 5}, {"", "abc", true, 3}, {"abc", "", true, 3},
      {"", "", true, 0}, {"same", "same", true, 0}, {"a", "b", true, 1}, {"ab", "ba", true, 2}, {nai, "naive", true, 1}, {cjk3, cjk2, true, 1}, {cjk3, cjk3b, true, 1},
      {u8a, u8b, true, 1}, {iuml + "a", "ia", true, 1}, {iuml, georgian, true, 1}, {cjk_a, cjk_ext_b, true, 1}, {"a\xE6\x97", "a", true, 2}, {"\xE6\x97", "", true, 2}, {"\x97", "", true, 1},
      {"ABC", "abc", true, 3}, {"Hello", "hELLO", true, 5}, {"ABC", "abc", false, 0}, {"Hello", "hELLO", false, 0}, {eacute, eacute_lower, false, 1},
  };
  for (const Row& w : rows) {
    Rig r("Text Distance");
    Chk(r.node != nullptr, "Text Distance can be added to a graph");
    if (!r.node) return;
    r.Set(0, T(w.a)); r.Set(1, T(w.b)); r.Set(2, B(w.cs));
    BothWays(r, "Text Distance \"" + w.a + "\" / \"" + w.b + "\" case sensitive " + (w.cs ? "on" : "off"), [&](Rig& x, const std::string& ww) {
      Chk(x.node->error.empty() && x.Items(0).size() == 1 && x.Items(0)[0].kind == Kind::Integer && x.Num(0) == static_cast<double>(w.want), ww + ": " + std::to_string(w.want) + " (got " + std::to_string(x.Num(0)) + ")");
    });
  }
  {  // symmetric, and the default Case Sensitive is on
    Rig a("Text Distance"), b("Text Distance");
    a.Set(0, T("kitten")); a.Set(1, T("sitting"));
    b.Set(0, T("sitting")); b.Set(1, T("kitten"));
    a.Solve(); b.Solve();
    Chk(a.Num(0) == 3 && b.Num(0) == 3, "the distance is symmetric (kitten/sitting and sitting/kitten are both 3)");
    Rig c("Text Distance");
    c.Set(0, T("ABC")); c.Set(1, T("abc"));
    c.Solve();
    Chk(c.Num(0) == 3, "the default is case sensitive: ABC/abc is 3");
  }
  {  // lists match item by item
    Rig r("Text Distance");
    r.FeedList(0, {T("kitten"), T("flaw")});
    r.FeedList(1, {T("sitting"), T("lawn")});
    r.Solve();
    Chk(SameNums(r.Numbers(0), {3, 2}, 0.0), "[kitten flaw] against [sitting lawn] gives [3 2], got " + Join(r.Numbers(0)));
  }
  {  // the 20000-character limit
    Rig ok("Text Distance");
    ok.Set(0, T(std::string(20000, 'a'))); ok.Set(1, T(""));
    ok.Solve();
    Chk(ok.node->error.empty() && ok.Num(0) == 20000, "20000 characters against the empty text give 20000");
    Rig big("Text Distance");
    big.Set(0, T(std::string(20001, 'a'))); big.Set(1, T(""));
    big.Solve();
    Chk(!big.node->error.empty() && big.Out(0).ItemCount() == 0, "20001 characters are refused with no output");
    Rig big2("Text Distance");
    big2.Set(0, T("")); big2.Set(1, T(std::string(20001, 'b')));
    big2.Solve();
    Chk(!big2.node->error.empty() && big2.Out(0).ItemCount() == 0, "20001 characters in B are refused with no output");
    Rig ok2("Text Distance");
    ok2.Set(0, T("")); ok2.Set(1, T(std::string(20000, 'b')));
    ok2.Solve();
    Chk(ok2.node->error.empty() && ok2.Num(0) == 20000, "20000 characters in B against the empty text give 20000");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
