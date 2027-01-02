// SQ14 script squad, the typed-input functions getint and getreal of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary).
// One test per Parity Register row. The host answers from a queue of typed replies (one reply per request) and records the prompts it was asked with; the lines
// the runtime prints are captured. Expected values come from the definitions of a 16-bit integer, of a real number and of a typed reply (empty reply = Enter),
// never from a run of the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

#include "sq11_script_harness.h"

namespace {

using namespace sq12;

struct Typed {
  Interp in;
  sq11::ScriptedInput input;
  std::vector<std::string> lines;
  Typed() {
    input.Attach(in);
    in.host.print = [this](const std::string& s) { lines.push_back(s); };
  }
  int Count(const std::string& part) const {
    int n = 0;
    for (const std::string& l : lines) if (l.find(part) != std::string::npos) ++n;
    return n;
  }
};

// D8-AUTOCAD-LISP-0184: "(getint [msg]), prompting for an integer in the range -32768 to 32767, rejecting non-integer entry with a Requires an integer value
// message and re-prompt, and returning nil on empty Enter."
// Clauses: the prompt text is shown and the request is for an integer; a typed integer comes back as an INTEGER (15 as the integer 15, 0 and negatives too);
// the limits -32768 and 32767 are accepted and 32768 and -32769 are rejected with the message and the next reply is used; a real (15.0, 5.5, 1e3), text, an
// expression, a hexadecimal spelling and a number followed by text are rejected with the message once each, then the next reply is used (the queue shows both
// replies were consumed); an empty reply (Enter) answers nil and uses just that reply; nothing queued answers nil without blocking; a cancelled entry stops
// with the error "Function cancelled"; (getint) works without a prompt; a non-string prompt and two arguments are refused.
// Oracle: 16-bit two's complement range; the replies are written by the test.
D8_EXTRA_TEST(Sq14ScriptLisp0184Getint) {
  Typed t;
  const char* row = "LISP-0184 getint";
  t.input.queue = {"15"};
  ExpectInt(t.in, row, "(getint \"Count: \")", 15);
  d8test::Check(t.input.prompts.size() == 1 && t.input.prompts[0] == "Count: " && t.input.kinds[0] == 'i', "LISP-0184: the host was asked for an integer with the prompt Count: ");
  d8test::Check(t.Count("Count: ") == 1, "LISP-0184: the prompt text is shown");
  d8test::Check(t.input.queue.empty(), "LISP-0184: one reply was used");
  for (const char* s : {"0", "-7", "1", "32767", "-32768"}) {
    t.input.queue = {s};
    const long long want = std::atoll(s);
    ExpectInt(t.in, row, "(getint)", want);
  }
  // out of the 16-bit range: rejected, the next reply is used
  t.lines.clear();
  t.input.queue = {"32768", "5"};
  ExpectInt(t.in, row, "(getint \"n: \")", 5);
  d8test::Check(t.Count("Requires an integer value") == 1 && t.input.queue.empty(), "LISP-0184: 32768 is refused with the message, then 5 is taken");
  t.lines.clear();
  t.input.queue = {"-32769", "-5"};
  ExpectInt(t.in, row, "(getint \"n: \")", -5);
  d8test::Check(t.Count("Requires an integer value") == 1 && t.input.queue.empty(), "LISP-0184: -32769 is refused, then -5 is taken");
  t.lines.clear();
  t.input.queue = {"99999999999999999999", "6"};
  ExpectInt(t.in, row, "(getint \"n: \")", 6);
  d8test::Check(t.Count("Requires an integer value") == 1, "LISP-0184: a number beyond 64 bits is refused too");
  // not integers
  for (const char* bad : {"15.0", "5.5", "1e3", "abc", "(+ 1 1)", "0x10", "7x", "1 2", "--3", "."}) {
    t.lines.clear();
    t.input.queue = {bad, "15"};
    const Outcome o = Run(t.in, "(getint \"Whole: \")");
    Report(!o.threw && o.v.t == Value::T::Int && o.v.i == 15, row, std::string("(getint) after the reply ") + bad, "integer 15", Show(o));
    d8test::Check(t.Count("Requires an integer value") == 1 && t.input.queue.empty(), (std::string("LISP-0184: the reply ") + bad + " is refused once with the message").c_str());
  }
  // two refusals in a row
  t.lines.clear();
  t.input.queue = {"x", "2.5", "8"};
  ExpectInt(t.in, row, "(getint)", 8);
  d8test::Check(t.Count("Requires an integer value") == 2, "LISP-0184: two bad replies, two messages");
  // Enter
  t.lines.clear();
  t.input.queue = {"", "9"};
  ExpectNil(t.in, row, "(getint \"Nothing: \")");
  d8test::Check(t.input.queue.size() == 1 && t.Count("Requires") == 0, "LISP-0184: an empty reply answers nil and leaves the next reply queued");
  t.input.queue.clear();
  // nothing queued
  ExpectNil(t.in, row, "(getint \"Empty queue: \")");
  d8test::Check(t.Count("Empty queue: ") == 1, "LISP-0184: the prompt is still shown");
  // cancel
  t.input.queue = {"cancel", "4"};
  ExpectErrorHas(t.in, row, "(getint \"c: \")", "Function cancelled");
  d8test::Check(t.input.queue.size() == 1, "LISP-0184: cancel stops after its own reply");
  t.input.queue.clear();
  // initget restrictions apply to the next request only: no null (1), no zero (2), no negative (4), keywords
  t.lines.clear();
  t.input.queue = {"", "9"};
  Run(t.in, "(initget 1)");
  ExpectInt(t.in, row, "(getint)", 9);
  d8test::Check(t.Count("Requires a value") == 1, "LISP-0184: initget 1 refuses the empty reply once and takes the next");
  t.input.queue = {"", "9"};
  Run(t.in, "(initget 2)");
  ExpectNil(t.in, row, "(getint)");
  d8test::Check(t.input.queue.size() == 1, "LISP-0184: with initget 2 the empty reply is still accepted (nil)");
  t.input.queue.clear();
  t.lines.clear();
  t.input.queue = {"0", "5"};
  Run(t.in, "(initget 2)");
  ExpectInt(t.in, row, "(getint)", 5);
  d8test::Check(t.Count("Value must be nonzero") == 1, "LISP-0184: initget 2 refuses 0 with the message");
  t.input.queue = {"0"};
  ExpectInt(t.in, row, "(getint)", 0);   // the restriction was for the previous request only
  t.lines.clear();
  t.input.queue = {"-3", "0"};
  Run(t.in, "(initget 4)");
  ExpectInt(t.in, row, "(getint)", 0);
  d8test::Check(t.Count("Value must be positive") == 1, "LISP-0184: initget 4 refuses -3 and accepts 0");
  t.input.queue = {"-4"};
  ExpectInt(t.in, row, "(getint)", -4);   // the restriction is gone
  t.input.queue = {"yes"};
  Run(t.in, "(initget 1 \"Yes No\")");
  ExpectStr(t.in, row, "(getint)", "Yes");   // a keyword is an answer
  t.lines.clear();
  t.input.queue = {"yes", "3"};
  ExpectInt(t.in, row, "(getint)", 3);   // the keywords belonged to the previous request only
  d8test::Check(t.Count("Requires an integer value") == 1, "LISP-0184: after the request the keywords are gone, yes is refused");
  // argument checks
  ExpectError(t.in, row, "(getint 5)");
  ExpectError(t.in, row, "(getint nil)");
  ExpectError(t.in, row, "(getint \"a\" \"b\")");
  // the result is usable as an integer
  t.input.queue = {"20"};
  ExpectInt(t.in, row, "(+ 1 (getint \"n: \"))", 21);
}

// D8-AUTOCAD-LISP-0189 (narrowed: the cancelled entry, which this runtime ends with the error "Function cancelled", is the separate row D8-AUTOCAD-SPLIT-7606):
// "(getreal [msg]) pauses for user entry of a number and returns it as a real, or nil when the entry is empty, and does not accept an AutoLISP expression as the
// reply."
// Clauses: the prompt text is shown and the request is for a real; an integer reply (2) comes back as the REAL 2.0, a decimal (2.5, -3.25, .5, 5.) as that
// real, an exponent form (1e2, 2.5E-1) as its value, and 0 as the real 0.0; an AutoLISP expression, text, a number followed by text, a hexadecimal spelling,
// infinity and not-a-number are rejected with the message and the next reply is used; an empty reply answers nil using just that reply; nothing queued
// answers nil without blocking; a non-string prompt and two arguments are refused.
// Oracle: decimal number syntax; the replies and expected values are written by the test.
D8_EXTRA_TEST(Sq14ScriptLisp0189Getreal) {
  Typed t;
  const char* row = "LISP-0189 getreal";
  t.input.queue = {"2"};
  ExpectReal(t.in, row, "(getreal \"Scale factor: \")", 2.0, 0);
  d8test::Check(t.input.prompts.size() == 1 && t.input.prompts[0] == "Scale factor: " && t.input.kinds[0] == 'r', "LISP-0189: the host was asked for a real with the prompt");
  d8test::Check(t.Count("Scale factor: ") == 1, "LISP-0189: the prompt text is shown");
  struct Case { const char* reply; double want; };
  for (const Case& c : {Case{"2.5", 2.5}, Case{"-3.25", -3.25}, Case{".5", 0.5}, Case{"5.", 5.0}, Case{"1e2", 100.0}, Case{"2.5E-1", 0.25}, Case{"0", 0.0},
                        Case{"-7", -7.0}, Case{"123456789", 123456789.0}, Case{"0.001", 0.001}}) {
    t.input.queue = {c.reply};
    const Outcome o = Run(t.in, "(getreal)");
    Report(!o.threw && o.v.t == Value::T::Real && std::fabs(o.v.r - c.want) <= 1e-12 * std::max(1.0, std::fabs(c.want)), row, std::string("(getreal) after the reply ") + c.reply,
           "real " + std::to_string(c.want), Show(o));
  }
  // rejected replies
  for (const char* bad : {"(+ 1 1)", "abc", "2.5x", "x2", "0x10", "inf", "nan", "1,5", "--2", "2 3", "e5", "+", "."}) {
    t.lines.clear();
    t.input.queue = {bad, "4.5"};
    const Outcome o = Run(t.in, "(getreal \"Real: \")");
    Report(!o.threw && o.v.t == Value::T::Real && o.v.r == 4.5, row, std::string("(getreal) after the reply ") + bad, "real 4.5", Show(o));
    d8test::Check(t.Count("Requires numeric value") == 1 && t.input.queue.empty(), (std::string("LISP-0189: the reply ") + bad + " is refused once with the message").c_str());
  }
  // Enter
  t.lines.clear();
  t.input.queue = {"", "3"};
  ExpectNil(t.in, row, "(getreal \"Nothing: \")");
  d8test::Check(t.input.queue.size() == 1 && t.Count("Requires") == 0, "LISP-0189: an empty reply answers nil and leaves the next reply queued");
  t.input.queue.clear();
  ExpectNil(t.in, row, "(getreal \"Empty queue: \")");
  d8test::Check(t.Count("Empty queue: ") == 1, "LISP-0189: the prompt is shown even with nothing queued");
  // initget restrictions: no null (1), no zero (2), no negative (4)
  t.lines.clear();
  t.input.queue = {"", "1.5"};
  Run(t.in, "(initget 1)");
  ExpectReal(t.in, row, "(getreal)", 1.5, 0);
  d8test::Check(t.Count("Requires a value") == 1, "LISP-0189: initget 1 refuses the empty reply once");
  t.input.queue = {"", "1.5"};
  Run(t.in, "(initget 2)");
  ExpectNil(t.in, row, "(getreal)");
  t.input.queue.clear();
  t.lines.clear();
  t.input.queue = {"0", "2.5"};
  Run(t.in, "(initget 2)");
  ExpectReal(t.in, row, "(getreal)", 2.5, 0);
  d8test::Check(t.Count("Value must be nonzero") == 1, "LISP-0189: initget 2 refuses 0");
  t.lines.clear();
  t.input.queue = {"-0.5", "0"};
  Run(t.in, "(initget 4)");
  ExpectReal(t.in, row, "(getreal)", 0.0, 0);
  d8test::Check(t.Count("Value must be positive") == 1, "LISP-0189: initget 4 refuses -0.5 and accepts 0");
  t.input.queue = {"-0.5"};
  ExpectReal(t.in, row, "(getreal)", -0.5, 0);   // the restriction was for the previous request only
  // the result is a real number
  t.input.queue = {"2"};
  ExpectReal(t.in, row, "(* 1.5 (getreal))", 3.0, 0);
  ExpectError(t.in, row, "(getreal 5)");
  ExpectError(t.in, row, "(getreal nil)");
  ExpectError(t.in, row, "(getreal \"a\" \"b\")");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
