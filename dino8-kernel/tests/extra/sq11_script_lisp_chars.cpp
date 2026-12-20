// SQ11 script squad, character-code and keyword-input functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary).
// One test per Parity Register row. Expected values are worked out in the comments from the Unicode and UTF-8 definitions and from the language
// definition (never from a run of the interpreter); every test has negative controls.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq11_script_harness.h"

namespace {

using namespace sq11;

// D8-AUTOCAD-LISP-0134: "(chr int) converts a character code to a one-character string, using Unicode code points 1-65536 under the Unicode LISPSYS modes
// and legacy ASCII behavior under LISPSYS 0."
// Clauses: with LISPSYS 1 and with LISPSYS 2 the code is a Unicode code point, accepted from 1 to 65536 inclusive and refused at 0 and 65537, and the
// string is that one character (UTF-8 bytes as the Unicode standard defines them); with LISPSYS 0 the ASCII codes give the ASCII character, the code
// range is 1..255 (one byte) and 256 and 0 are refused; non-integers (real, string, nil) and a wrong argument count are refused in every mode.
// Oracle (UTF-8, RFC 3629): U+0041 'A' = 41; U+007F = 7F; U+00E9 = C3 A9; U+07FF = DF BF; U+0800 = E0 A0 80; U+20AC (8364) = E2 82 AC; U+FFFF (65535) =
// EF BF BF; U+10000 (65536) = F0 90 80 80; code 1 = 01. Legacy (LISPSYS 0): 65 = "A", 97 = "a", 32 = " ", 126 = "~", 255 = the single byte FF.
D8_EXTRA_TEST(Sq11ScriptLisp0134Chr) {
  Interp in;
  SysVars sv;
  sv.Attach(in);
  const char* row = "LISP-0134 chr";
  for (long long mode : {1LL, 2LL}) {
    sv.vars["LISPSYS"] = mode;
    ExpectStr(in, row, "(chr 65)", "A");
    ExpectStr(in, row, "(chr 97)", "a");
    ExpectStr(in, row, "(chr 1)", "\x01");
    ExpectStr(in, row, "(chr 127)", "\x7F");
    ExpectStr(in, row, "(chr 233)", "\xC3\xA9");
    ExpectStr(in, row, "(chr 255)", "\xC3\xBF");
    ExpectStr(in, row, "(chr 256)", "\xC4\x80");
    ExpectStr(in, row, "(chr 2047)", "\xDF\xBF");
    ExpectStr(in, row, "(chr 2048)", "\xE0\xA0\x80");
    ExpectStr(in, row, "(chr 8364)", "\xE2\x82\xAC");
    ExpectStr(in, row, "(chr 65535)", "\xEF\xBF\xBF");
    ExpectStr(in, row, "(chr 65536)", "\xF0\x90\x80\x80");
    ExpectInt(in, row, "(strlen (chr 8364))", 1);
    ExpectError(in, row, "(chr 0)");
    ExpectError(in, row, "(chr -5)");
    ExpectError(in, row, "(chr 65537)");
    ExpectError(in, row, "(chr 100000)");
    ExpectError(in, row, "(chr 65.0)");
    ExpectError(in, row, "(chr \"A\")");
    ExpectError(in, row, "(chr nil)");
    ExpectError(in, row, "(chr)");
    ExpectError(in, row, "(chr 65 66)");
  }
  sv.vars["LISPSYS"] = 0;
  ExpectStr(in, row, "(chr 65)", "A");
  ExpectStr(in, row, "(chr 97)", "a");
  ExpectStr(in, row, "(chr 32)", " ");
  ExpectStr(in, row, "(chr 126)", "~");
  ExpectStr(in, row, "(chr 1)", "\x01");
  ExpectStr(in, row, "(chr 255)", "\xFF");
  ExpectInt(in, row, "(strlen (chr 65))", 1);
  ExpectError(in, row, "(chr 0)");
  ExpectError(in, row, "(chr 256)");
  ExpectError(in, row, "(chr 8364)");
  ExpectError(in, row, "(chr 65536)");
  ExpectError(in, row, "(chr -1)");
  ExpectError(in, row, "(chr 65.0)");
  ExpectError(in, row, "(chr \"A\")");
  ExpectError(in, row, "(chr nil)");
  ExpectError(in, row, "(chr)");
  ExpectError(in, row, "(chr 65 66)");
  // the mode is read at each call: switching with setvar changes the next answer
  Run(in, "(setvar \"LISPSYS\" 1)");
  ExpectStr(in, row, "(chr 8364)", "\xE2\x82\xAC");
  Run(in, "(setvar \"LISPSYS\" 0)");
  ExpectError(in, row, "(chr 8364)");
}

// D8-AUTOCAD-LISP-0119: "ascii returns the integer character code for a string's first character, using Unicode codes when LISPSYS is 1 or 2 and legacy
// ASCII behaviour when LISPSYS is 0."
// Clauses: the code is that of the FIRST character only (not the last, not a sum); LISPSYS 1 and 2 give the Unicode code point of a multi-byte first
// character; LISPSYS 0 gives the ASCII code for ASCII text and the first byte for a byte string; the code of chr N is N (round trip) in the Unicode
// modes across the byte-length boundaries; a non-string and a wrong argument count are refused.
// Oracle (ASCII table and UTF-8): "A" = 65, "a" = 97, "0" = 48, " " = 32, "~" = 126; "ABC" = 65 (first only); "cab" = 99; the string made of U+00E9 (C3 A9)
// has code 233 in Unicode modes; U+20AC (E2 82 AC) has 8364; U+10000 (F0 90 80 80) has 65536; "éA" starts with 233 while "Aé" starts with 65. Legacy:
// "A" = 65, "ABC" = 65, the one-byte string FF = 255.
D8_EXTRA_TEST(Sq11ScriptLisp0119Ascii) {
  Interp in;
  SysVars sv;
  sv.Attach(in);
  const char* row = "LISP-0119 ascii";
  for (long long mode : {1LL, 2LL}) {
    sv.vars["LISPSYS"] = mode;
    ExpectInt(in, row, "(ascii \"A\")", 65);
    ExpectInt(in, row, "(ascii \"a\")", 97);
    ExpectInt(in, row, "(ascii \"0\")", 48);
    ExpectInt(in, row, "(ascii \" \")", 32);
    ExpectInt(in, row, "(ascii \"~\")", 126);
    ExpectInt(in, row, "(ascii \"ABC\")", 65);
    ExpectInt(in, row, "(ascii \"cab\")", 99);
    ExpectInt(in, row, "(ascii \"\xC3\xA9\")", 233);
    ExpectInt(in, row, "(ascii \"\xC3\xA9" "A\")", 233);
    ExpectInt(in, row, "(ascii \"A\xC3\xA9\")", 65);
    ExpectInt(in, row, "(ascii \"\xE2\x82\xAC\")", 8364);
    ExpectInt(in, row, "(ascii \"\xF0\x90\x80\x80\")", 65536);
    for (long long n : {1LL, 65LL, 127LL, 128LL, 233LL, 2047LL, 2048LL, 8364LL, 65535LL, 65536LL})
      ExpectInt(in, row, "(ascii (chr " + std::to_string(n) + "))", n);
    ExpectError(in, row, "(ascii 65)");
    ExpectError(in, row, "(ascii nil)");
    ExpectError(in, row, "(ascii 'a)");
    ExpectError(in, row, "(ascii)");
    ExpectError(in, row, "(ascii \"A\" \"B\")");
  }
  sv.vars["LISPSYS"] = 0;
  ExpectInt(in, row, "(ascii \"A\")", 65);
  ExpectInt(in, row, "(ascii \"a\")", 97);
  ExpectInt(in, row, "(ascii \"ABC\")", 65);
  ExpectInt(in, row, "(ascii \"cab\")", 99);
  ExpectInt(in, row, "(ascii \"~\")", 126);
  ExpectInt(in, row, "(ascii (chr 255))", 255);
  ExpectInt(in, row, "(ascii (chr 65))", 65);
  ExpectError(in, row, "(ascii 65)");
  ExpectError(in, row, "(ascii nil)");
  ExpectError(in, row, "(ascii)");
  ExpectError(in, row, "(ascii \"A\" \"B\")");
  // the mode is read at each call
  Run(in, "(setvar \"LISPSYS\" 1)");
  ExpectInt(in, row, "(ascii \"\xE2\x82\xAC\")", 8364);
  Run(in, "(setvar \"LISPSYS\" 0)");
  ExpectInt(in, row, "(ascii \"\xE2\x82\xAC\")", 0xE2);
}

// D8-AUTOCAD-LISP-0185: "(getkword [msg]) prompts for one of the keywords registered by the preceding initget, returning the keyword string, nil on empty
// Enter (or when no keywords were set), and re-prompting on invalid input."
// Clauses: the typed keyword comes back as the registered keyword string (capitalised as registered, whatever case or abbreviation was typed: the
// leading capital letters of a keyword are its shortest abbreviation); an empty Enter gives nil; without a preceding initget the answer is nil; the
// initget applies to one call only; an invalid entry makes the call prompt again, and the next valid entry is returned (a second prompt is shown, the
// invalid entry is not returned); the message is passed to the host as the prompt, with the keyword input kind; bad arguments are refused.
// Oracle (definition of initget keywords): registered "Yes No": typed "Yes" -> "Yes", "no" -> "No", "y" -> "Yes", "N" -> "No"; registered "Line Arc Circle":
// "c" -> "Circle", "ci" -> "Circle", "arc" -> "Arc", "a" -> "Arc", "l" -> "Line"; "Yes No" given "maybe" then "No" -> "No" after two prompts; given "" -> nil.
D8_EXTRA_TEST(Sq11ScriptLisp0185Getkword) {
  Interp in;
  ScriptedInput si;
  si.Attach(in);
  const char* row = "LISP-0185 getkword";
  auto run = [&](const std::string& init, const std::vector<std::string>& typed, const std::string& call = "(getkword \"Pick: \")") {
    si.queue.assign(typed.begin(), typed.end());
    si.prompts.clear();
    si.kinds.clear();
    if (!init.empty()) Run(in, "(initget \"" + init + "\")");
    return call;
  };
  std::string c;
  c = run("Yes No", {"Yes"});
  ExpectStr(in, row, c, "Yes");
  if (si.prompts.size() == 1) { d8test::Check(si.prompts[0] == "Pick: " && si.kinds[0] == 'k', "LISP-0185: the prompt text and the keyword kind reach the host"); }
  else d8test::Check(false, "LISP-0185: exactly one prompt for a valid first entry");
  c = run("Yes No", {"no"});
  ExpectStr(in, row, c, "No");
  c = run("Yes No", {"y"});
  ExpectStr(in, row, c, "Yes");
  c = run("Yes No", {"N"});
  ExpectStr(in, row, c, "No");
  c = run("Yes No", {"YES"});
  ExpectStr(in, row, c, "Yes");
  c = run("Line Arc Circle", {"c"});
  ExpectStr(in, row, c, "Circle");
  c = run("Line Arc Circle", {"ci"});
  ExpectStr(in, row, c, "Circle");
  c = run("Line Arc Circle", {"arc"});
  ExpectStr(in, row, c, "Arc");
  c = run("Line Arc Circle", {"a"});
  ExpectStr(in, row, c, "Arc");
  c = run("Line Arc Circle", {"l"});
  ExpectStr(in, row, c, "Line");
  c = run("Line Arc Circle", {"Line"});
  ExpectStr(in, row, c, "Line");
  // empty Enter gives nil (and stops there)
  c = run("Yes No", {""});
  ExpectNil(in, row, c);
  d8test::Check(si.prompts.size() == 1, "LISP-0185: Enter ends the call after one prompt");
  // invalid entries re-prompt
  c = run("Yes No", {"maybe", "No"});
  ExpectStr(in, row, c, "No");
  d8test::Check(si.prompts.size() == 2, "LISP-0185: one invalid entry gives a second prompt");
  c = run("Yes No", {"x", "yy", "zz", "yes"});
  ExpectStr(in, row, c, "Yes");
  d8test::Check(si.prompts.size() == 4, "LISP-0185: three invalid entries give four prompts in all");
  c = run("Line Arc Circle", {"q", ""});
  ExpectNil(in, row, c);
  d8test::Check(si.prompts.size() == 2, "LISP-0185: an invalid entry then Enter gives nil after two prompts");
  // initget bit 1 refuses an empty Enter: the call prompts again and returns the next valid entry
  si.queue.assign({"", "Yes"});
  si.prompts.clear();
  Run(in, "(initget 1 \"Yes No\")");
  ExpectStr(in, row, "(getkword \"Pick: \")", "Yes");
  d8test::Check(si.prompts.size() == 2, "LISP-0185: with initget bit 1 an empty Enter prompts again");
  // no keywords registered: nil
  c = run("", {"Yes"});
  ExpectNil(in, row, c);
  // initget applies to one call: the next getkword has no keywords
  c = run("Yes No", {"Yes", "Yes"});
  ExpectStr(in, row, c, "Yes");
  ExpectNil(in, row, c);
  // no msg is allowed
  c = run("Yes No", {"No"}, "(getkword)");
  ExpectStr(in, row, c, "No");
  // refusals
  Run(in, "(initget \"Yes No\")");
  ExpectError(in, row, "(initget 1 \"Yes No\" 5)");
  Run(in, "(initget \"Yes No\")");
  ExpectError(in, row, "(getkword 5)");
  ExpectError(in, row, "(getkword \"a\" \"b\")");
  ExpectError(in, row, "(getkword nil)");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
