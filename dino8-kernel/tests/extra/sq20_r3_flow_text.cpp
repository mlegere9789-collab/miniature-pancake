// SQ20 r3 test repair for row D8-GH-SETS-0040 (Concatenate: text built from a format with {0}, {1}, {2} placeholders).
//
// Gaps the mutation gate found: the earlier test only checked that a bad format is flagged (not which message), never put a brace pair at the very end of a format, never used
// a placeholder number of two or more digits, and never printed a whole number of 1e15 or more. Oracles worked by hand:
//  * Numbers print with the C "%.15g" rule unless they are whole and below 1e15 (then all their digits, no decimals): 123456789012345 and 999999999999999 stay whole (15 digits),
//    -5 is "-5", 2.5 is "2.5"; 1e15 has 16 digits, so "%.15g" switches to the exponent form "1e+15" (the exponent 15 is not below the precision 15), 1e16 is "1e+16", and
//    123456789012345678 is 1.23456789012345678 rounded to 15 digits: "1.23456789012346e+17".
//  * Doubled braces are literal wherever they stand: "}}" is "}", "{{" is "{", "a}}" is "a}", "{{{0}}}" with A = 5 is "{" + "5" + "}" = "{5}".
//  * A placeholder is the digits between the braces read as a decimal number: {12} names input 12, which does not exist (there are A, B and C), and the message says "{12}";
//    {999}, {1000} and {9999} are read in full (up to four digits) and so are named; with five digits or more the number is no longer read, so {10000} and {99999999999} are "not a placeholder" (the digit
//    count is capped so that a huge number cannot overflow).
//  * {0x} has text between the number and the closing brace: not a placeholder; "x}" has a closing brace with no opening one; "{0" and "{" never close.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <string>
#include <vector>

#include "sq6_nodes_support.h"

D8_EXTRA_TEST(Sq20R3ConcatenatePrintsBigNumbersEndBracesAndNamesWhatIsWrong) {
  using namespace sq6n;
  auto text_of = [&](const std::string& fmt, const Value& a, std::string& error) {
    Rig r("Concatenate");
    r.Set(0, T(fmt));
    r.Set(1, a);
    r.Solve();
    error = r.node->error;
    const std::vector<std::string> t = r.Texts(0);
    return t.size() == 1 ? t[0] : std::string("<") + std::to_string(t.size()) + " items>";
  };
  struct Num {
    double v;
    const char* shown;
  };
  const Num nums[] = {{123456789012345.0, "123456789012345"}, {999999999999999.0, "999999999999999"}, {1e15, "1e+15"}, {1e16, "1e+16"}, {123456789012345678.0, "1.23456789012346e+17"},
                      {-5.0, "-5"}, {2.5, "2.5"}, {-1e16, "-1e+16"}};
  for (const Num& n : nums) {
    std::string err;
    const std::string got = text_of("{0}", N(n.v), err);
    Chk(err.empty() && got == n.shown, std::string("the number prints as '") + n.shown + "' (got '" + got + "', error '" + err + "')");
  }
  struct Ok {
    const char* fmt;
    const char* want;
  };
  const Ok oks[] = {{"}}", "}"}, {"{{", "{"}, {"a}}", "a}"}, {"a{{", "a{"}, {"{{{0}}}", "{5}"}, {"}}{{", "}{"}, {"{{}}", "{}"}};
  for (const Ok& o : oks) {
    std::string err;
    const std::string got = text_of(o.fmt, N(5), err);
    Chk(err.empty() && got == o.want, std::string("the format '") + o.fmt + "' gives '" + o.want + "' (got '" + got + "', error '" + err + "')");
  }
  const NodeDef* def = Palette("Concatenate");
  Chk(def && def->inputs.size() == 4 && def->inputs[0].name == "Format" && !def->inputs[0].optional && def->inputs[1].name == "A" && def->inputs[1].optional && def->inputs[2].name == "B" &&
          def->inputs[2].optional && def->inputs[3].name == "C" && def->inputs[3].optional,
      "Concatenate: the Format input is required, A, B and C are optional");
  struct Bad {
    const char* fmt;
    const char* message;
  };
  const Bad bads[] = {{"{12}", "The format uses {12} but that input has no value"},
                      {"{1000}", "The format uses {1000} but that input has no value"},
                      {"{999}", "The format uses {999} but that input has no value"},
                      {"{9999}", "The format uses {9999} but that input has no value"},
                      {"{10000}", "The format has a '{' that is not a placeholder like {0}"},
                      {"{99999999999}", "The format has a '{' that is not a placeholder like {0}"},
                      {"{0x}", "The format has a '{' that is not a placeholder like {0}"},
                      {"{0", "The format has a '{' that is not a placeholder like {0}"},
                      {"{", "The format has a '{' that is not a placeholder like {0}"},
                      {"x}", "The format has a '}' with no matching '{'"}};
  for (const Bad& b : bads) {
    Rig r("Concatenate");
    r.Set(0, T(b.fmt));
    r.Set(1, N(5));
    r.Solve();
    Chk(r.node->error.find(b.message) != std::string::npos && r.Out(0).ItemCount() == 0, std::string("the format '") + b.fmt + "' is flagged with '" + b.message + "' (got '" + r.node->error + "')");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
