// SQ19 ux squad: numbers and lists typed with a comma or a period (ux_sq19.h: ParseLocalizedNumber, ParseNumberList).
//
// Oracles, none taken from the code under test: the intended value of every string is the number its writer means in that country's convention, written here as
// a decimal literal (the compiler converts it with the same rounding as a correct reader), and every refusal message is written out in full.
#include <chrono>
#include <string>
#include <vector>

#include "dino8/kernel/ux_sq19.h"
#include "test_registry.h"

namespace {

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }

using namespace dino8::kernel::ux;

struct Ok { const char* locale; const char* text; double value; };

const char* kNb = "\xC2\xA0";          // no-break space
const char* kNnb = "\xE2\x80\xAF";     // narrow no-break space
const char* kRsq = "\xE2\x80\x99";     // right single quote

}  // namespace

// D8-SKETCHUP-UX-0136: comma and period decimals, grouping marks and list separators.
D8_EXTRA_TEST(Sq19UxNumbersTypedInSixLocalesAreRead) {
  const std::string fr_nb = std::string("1") + kNb + "234,5";
  const std::string fr_nnb = std::string("1") + kNnb + "234,5";
  const std::string ch_rsq = std::string("1") + kRsq + "234.5";
  const std::string sv = std::string("12") + kNb + "345" + kNb + "678,9";
  struct Case { std::string locale, text; double value; };
  const std::vector<Case> good = {
      // en-US: comma groups, period decimal.
      {"en-US", "1,234.5", 1234.5},
      {"en-US", "1,234,567.891", 1234567.891},
      {"en-US", "-0.5", -0.5},
      {"en-US", "+12.25", 12.25},
      {"en-US", ".5", 0.5},
      {"en-US", "5.", 5.0},
      {"en-US", "1e3", 1000.0},
      {"en-US", "1.5e-3", 0.0015},
      {"en-US", "2.5E+2", 250.0},
      {"en-US", "  42  ", 42.0},
      {"en-US", "0", 0.0},
      // de-DE: period groups, comma decimal.
      {"de-DE", "1.234,5", 1234.5},
      {"de-DE", "1.234.567,891", 1234567.891},
      {"de-DE", "0,5", 0.5},
      {"de-DE", ",5", 0.5},
      {"de-DE", "-12,25", -12.25},
      {"de-DE", "1,5e3", 1500.0},
      {"de-DE", "123.456.789", 123456789.0},
      // fr-FR: blank, no-break space or narrow no-break space groups, comma decimal.
      {"fr-FR", "1 234,5", 1234.5},
      {"fr-FR", fr_nb, 1234.5},
      {"fr-FR", fr_nnb, 1234.5},
      {"fr-FR", "12 345 678,9", 12345678.9},
      {"fr-FR", "1 000,5", 1000.5},
      // de-CH: apostrophe or right single quote groups, period decimal.
      {"de-CH", "1'234.5", 1234.5},
      {"de-CH", ch_rsq, 1234.5},
      {"de-CH", "1'234'567.5", 1234567.5},
      // en-IN: groups of two after the last three.
      {"en-IN", "12,34,567.8", 1234567.8},
      {"en-IN", "1,23,456", 123456.0},
      {"en-IN", "12.34.567", 1234567.0},
      // sv-SE: no-break space groups, comma decimal.
      {"sv-SE", sv, 12345678.9},
      // The same value typed either way, without grouping.
      {"any", "1,5", 1.5},
      {"any", "1.5", 1.5},
      {"any", "1,234", 1.234},
      {"any", "1.234", 1.234},
      {"any", "1,234,567", 1234567.0},
      {"any", "1.234.567", 1234567.0},
  };
  Chk(good.size() >= 30, "at least 30 strings are tried");
  for (const Case& c : good) {
    const NumberParse p = ParseLocalizedNumber(c.text);
    Chk(p.ok && p.value == c.value && p.message.empty(), "reads as intended: " + c.locale + " '" + c.text + "'");
  }

  struct Bad { std::string text, message; };
  const std::vector<Bad> bad = {
      {"", "Nothing to read: the text is empty."},
      {"   ", "Nothing to read: the text is empty."},
      {"abc", "'abc' is not a number: the character 'a' does not belong."},
      {"  12abc ", "'12abc' is not a number: the character 'a' does not belong."},
      {"$5", "'$5' is not a number: the character '$' does not belong."},
      {"5%", "'5%' is not a number: the character '%' does not belong."},
      {"0x10", "'0x10' is not a number: the character 'x' does not belong."},
      {"nan", "'nan' is not a number: the character 'n' does not belong."},
      {"inf", "'inf' is not a number: the character 'i' does not belong."},
      {"1-2", "'1-2' is not a number: the character '-' does not belong."},
      {"--1", "'--1' is not a number: the character '-' does not belong."},
      {"1e5.5", "'1e5.5' is not a number: the character '.' does not belong."},
      {"1e2e3", "'1e2e3' is not a number: the character 'e' does not belong."},
      {"-", "'-' is not a number: it has no digits."},
      {".", "'.' is not a number: it has no digits."},
      {"e5", "'e5' is not a number: it has no digits."},
      {"1e", "'1e' is not a number: the exponent has no digits."},
      {"1e+", "'1e+' is not a number: the exponent has no digits."},
      {"1.234,567,8", "'1.234,567,8' is not a number: it has more than one decimal mark."},
      {"1,234.567.8", "'1,234.567.8' is not a number: it has more than one decimal mark."},
      {"1,2,3", "'1,2,3' is not a number: the grouping marks are misplaced."},
      {"1.2.3", "'1.2.3' is not a number: the grouping marks are misplaced."},
      {"1,,234", "'1,,234' is not a number: the grouping marks are misplaced."},
      {"1,5,", "'1,5,' is not a number: the grouping marks are misplaced."},
      {",,5", "',,5' is not a number: the grouping marks are misplaced."},
      {"1 2 34", "'1 2 34' is not a number: the grouping marks are misplaced."},
      {"10 20", "'10 20' is not a number: the grouping marks are misplaced."},
      {"1234.567.890", "'1234.567.890' is not a number: the grouping marks are misplaced."},
      {"1 234,567.8", "'1 234,567.8' is not a number: the grouping marks are misplaced."},
      {"1.234 5", "'1.234 5' is not a number: the grouping marks are misplaced."},
      {"1.234.56", "'1.234.56' is not a number: the grouping marks are misplaced."},
      {"1 234 5", "'1 234 5' is not a number: the grouping marks are misplaced."},
      {"12,34,56", "'12,34,56' is not a number: the grouping marks are misplaced."},
      {"1,2345,678", "'1,2345,678' is not a number: the grouping marks are misplaced."},
      {"1 e5", "'1 e5' is not a number: the grouping marks are misplaced."},
      {"- 5", "'- 5' is not a number: the grouping marks are misplaced."},
      {"1e999", "'1e999' is not a number: it is too large."},
  };
  for (const Bad& b : bad) {
    const auto t0 = std::chrono::steady_clock::now();
    const NumberParse p = ParseLocalizedNumber(b.text);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    Chk(!p.ok && p.message == b.message, "refused with a plain message: '" + b.text + "'");
    Chk(ms < 100, "the refusal is ready within 100 ms: '" + b.text + "'");
  }
  // A character from outside ASCII is named whole.
  const NumberParse inf = ParseLocalizedNumber("\xE2\x88\x9E");
  Chk(!inf.ok && inf.message == "'\xE2\x88\x9E' is not a number: the character '\xE2\x88\x9E' does not belong.", "an infinity sign is named whole in the message");
  // Characters of two, three (above) and four bytes are named whole; a cut-off sequence is taken byte by byte.
  const NumberParse e_acute = ParseLocalizedNumber("5\xC3\xA9");
  Chk(!e_acute.ok && e_acute.message == "'5\xC3\xA9' is not a number: the character '\xC3\xA9' does not belong.", "a two-byte character (e acute) is named whole");
  const NumberParse smile = ParseLocalizedNumber("5\xF0\x9F\x98\x80");
  Chk(!smile.ok && smile.message == "'5\xF0\x9F\x98\x80' is not a number: the character '\xF0\x9F\x98\x80' does not belong.", "a four-byte character is named whole");
  const NumberParse cut = ParseLocalizedNumber("\xE2\x80");
  Chk(!cut.ok && cut.message == "'\xE2\x80' is not a number: the character '\xE2' does not belong.", "a cut-off three-byte sequence is named by its first byte");
  // A value that fails leaves value untouched at 0.
  Chk(!ParseLocalizedNumber("abc").ok && ParseLocalizedNumber("abc").value == 0.0, "a refused text gives value 0");
}

D8_EXTRA_TEST(Sq19UxListsTypedWithCommonSeparatorsAreRead) {
  auto ok = [](const std::string& text, const std::vector<double>& want, const std::string& what) {
    const NumberListParse r = ParseNumberList(text);
    Chk(r.ok && r.values == want && r.message.empty(), what);
  };
  auto refused = [](const std::string& text, const std::string& message, const std::string& what) {
    const NumberListParse r = ParseNumberList(text);
    Chk(!r.ok && r.values.empty() && r.message == message, what);
  };
  ok("1;2;3", {1, 2, 3}, "semicolons");
  ok("1,5; 2,5; 3", {1.5, 2.5, 3}, "semicolons with decimal commas and blanks");
  ok("1.5; 2.5", {1.5, 2.5}, "semicolons with decimal periods");
  ok("1\t2\t3", {1, 2, 3}, "tabs");
  ok("1\n2\n3", {1, 2, 3}, "line breaks");
  ok("1\r\n2", {1, 2}, "a carriage return and line break");
  ok("1;2\t3\n4", {1, 2, 3, 4}, "the three separators mixed");
  ok("1.5, 2.5, 3.5", {1.5, 2.5, 3.5}, "a comma and a blank when nothing else separates");
  ok("1, 2", {1, 2}, "1, 2 is two items");
  ok("1,2", {1.2}, "1,2 with no blank is one number with a decimal comma");
  ok("1,5", {1.5}, "a single number with a decimal comma");
  ok("1.5", {1.5}, "a single number with a decimal period");
  ok("1.234,5; 2.000,25", {1234.5, 2000.25}, "grouped numbers with decimal commas in a semicolon list");
  ok("1,234.5; 2,000.25", {1234.5, 2000.25}, "grouped numbers with decimal periods in a semicolon list");
  ok(" 7 ", {7}, "blanks around one item");
  ok("-1;+2", {-1, 2}, "signs");
  refused("1;;2", "The list has an empty item.", "an empty item between separators");
  refused("1;2;", "The list has an empty item.", "a final separator leaves an empty item");
  refused(";1", "The list has an empty item.", "a first separator leaves an empty item");
  refused(";", "The list has an empty item.", "a lone separator");
  refused("1, ", "The list has an empty item.", "a comma and a blank at the end");
  refused("1; ;3", "The list has an empty item.", "an item of blanks");
  refused("1;abc;3", "'abc' is not a number: the character 'a' does not belong.", "the first bad item is named");
  refused("1;2;3x;y", "'3x' is not a number: the character 'x' does not belong.", "the first of two bad items is named");
  refused("", "Nothing to read: the text is empty.", "empty text");
  refused("10 20", "'10 20' is not a number: the grouping marks are misplaced.", "blank separated numbers are not a list");
}
