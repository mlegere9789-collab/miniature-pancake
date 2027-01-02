// SQ11 drafting: command aliases of a program-parameters (PGP) file and the inline formatting codes of multiline text
// (include/dino8/kernel/cad2d_sq11_text.h). Expected values are written from the public DXF file-format reference for multiline text codes and
// from the plain "alias, *command" layout of the file; each case is derived in the comment above its test.
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq11_text.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::cad2d::sq11;

const std::string kNbsp = "\xC2\xA0";

MRun T(const std::string& text, const MFormat& f = MFormat()) {
  MRun r;
  r.text = text;
  r.format = f;
  return r;
}
MRun Stack(const std::string& n, char kind, const std::string& d, const MFormat& f = MFormat()) {
  MRun r;
  r.stack = true;
  r.numerator = n;
  r.denominator = d;
  r.stack_kind = kind;
  r.format = f;
  return r;
}
bool Is(const std::string& src, const std::vector<MRun>& want) {
  std::vector<MRun> got;
  return ParseMText(src, got) && got == want;
}
bool Refused(const std::string& src) {
  std::vector<MRun> got;
  return !ParseMText(src, got);
}

// D8-AUTOCAD-CMDLINE-0172: "Dino 8 must support command aliases defined in a plain-text program parameters (PGP) file, such as L for LINE, loaded from
// the first PGP found in the support paths and editable with an alias editor."
// File layout: one "ALIAS, *COMMAND" per line, spaces around the parts free, any case, ';' starts a comment, blank lines ignored; the later of two definitions of an
// alias wins. Text:  "; comment", "L, *LINE", "c,*circle   ; trailing", "  A ,  * ARC ", "bad line without comma", "X, LINE" (no star), ", *EMPTYALIAS", "Z, *", "L, *LINETYPE".
//   4 lines are bad (no comma, no star, empty alias, empty command); the table is A -> ARC, C -> CIRCLE, L -> LINETYPE (the later one). A word that is not an alias stays itself
//   in upper case; an alias is found in any case; a command typed in full stays.
// Saved text: the aliases in alphabetical order as "ALIAS, *COMMAND": "A, *ARC\nC, *CIRCLE\nL, *LINETYPE\n", reading it back gives the same table.
// The editor: Set("pl","pline") adds PL -> PLINE; refused for an alias or command that is empty or has a space, comma, semicolon or star; Remove deletes (true), and a second
// Remove is false. The support paths {"/a", "/b/", "/c"}: the first directory that has the file wins (in order), a directory ending in a slash is not doubled, none gives false.
// Dino 8's own file defines L -> LINE and loads without a bad line.
D8_EXTRA_TEST(Sq11DraftingPgpAliases) {
  AliasTable t;
  const int bad = t.Load("; comment\nL, *LINE\nc,*circle   ; trailing\n  A ,  * ARC \nbad line without comma\nX, LINE\n, *EMPTYALIAS\nZ, *\nL, *LINETYPE\n");
  d8test::Check(bad == 4, "four lines are not valid");
  d8test::Check(t.Size() == 3, "three aliases");
  d8test::Check(t.Resolve("l") == "LINETYPE" && t.Resolve("L") == "LINETYPE", "the later definition of L wins, any case");
  d8test::Check(t.Resolve("c") == "CIRCLE" && t.Resolve("a") == "ARC", "C and A");
  d8test::Check(t.Resolve("circle") == "CIRCLE" && t.Resolve("xyz") == "XYZ" && t.Resolve("LINE") == "LINE", "a word that is not an alias stays itself in upper case");
  d8test::Check(!t.Has("X") && !t.Has("Z") && !t.Has(""), "the refused lines define nothing");
  d8test::Check(t.Has("C") && t.Has("c") && t.Has("L") && t.Has("a"), "the defined aliases are found, in any case");
  // Lines of blanks and tabs are empty lines, not bad ones; an alias made of blanks is bad.
  AliasTable w;
  d8test::Check(w.Load("   \n\t \t\nL, *LINE\n \t \n") == 0 && w.Size() == 1, "blank lines with spaces and tabs are skipped");
  AliasTable w2;
  d8test::Check(w2.Load("  , *LINE\nL,  *  \n") == 2 && w2.Size() == 0, "an alias or a command made of blanks is bad");
  d8test::Check(t.Save() == "A, *ARC\nC, *CIRCLE\nL, *LINETYPE\n", "saved text, alphabetical");
  AliasTable u;
  d8test::Check(u.Load(t.Save()) == 0 && u.Save() == t.Save() && u.Size() == 3, "the saved text reads back to the same table");
  d8test::Check(t.Set("pl", "pline") && t.Resolve("PL") == "PLINE" && t.Size() == 4, "the editor adds an alias");
  d8test::Check(t.Set("pl", "polygon") && t.Resolve("pl") == "POLYGON" && t.Size() == 4, "the editor changes an alias");
  d8test::Check(!t.Set("p l", "x") && !t.Set("p", "") && !t.Set("", "x") && !t.Set("a,b", "x") && !t.Set("p", "a;b") && !t.Set("p", "*x") && !t.Set("p", "a b") && t.Size() == 4, "the editor refuses bad names");
  d8test::Check(t.Remove("PL") && !t.Has("pl") && !t.Remove("PL") && t.Size() == 3 && t.Resolve("pl") == "PL", "the editor removes an alias once");
  std::map<std::string, std::string> files{{"/b/dino8.pgp", "L, *LINE\nB, *BREAK\n"}, {"/c/dino8.pgp", "L, *LONG\n"}};
  auto read = [&](const std::string& path, std::string& text) {
    const auto it = files.find(path);
    if (it == files.end()) return false;
    text = it->second;
    return true;
  };
  std::string text = "untouched", where;
  d8test::Check(FindFirstPgp({"/a", "/b/", "/c"}, read, text, &where) && where == "/b/dino8.pgp" && text == files["/b/dino8.pgp"], "the first directory with the file wins; a trailing slash is not doubled");
  files["/a/dino8.pgp"] = "L, *LEADER\n";
  d8test::Check(FindFirstPgp({"/a", "/b/", "/c"}, read, text, &where) && where == "/a/dino8.pgp" && text == "L, *LEADER\n", "an earlier path wins");
  d8test::Check(FindFirstPgp({"/c"}, read, text, &where) && where == "/c/dino8.pgp" && text == "L, *LONG\n", "only the later path has it");
  text = "untouched";
  d8test::Check(!FindFirstPgp({"/x", "/y"}, read, text) && text == "untouched", "no file found: false, text untouched");
  d8test::Check(!FindFirstPgp({}, read, text), "no support path: false");
  AliasTable from_file;
  FindFirstPgp({"/b/", "/c"}, read, text);
  from_file.Load(text);
  d8test::Check(from_file.Resolve("L") == "LINE" && from_file.Resolve("b") == "BREAK", "an alias loaded from the first file found");
  AliasTable shipped;
  d8test::Check(shipped.Load(DefaultPgpText()) == 0 && shipped.Resolve("L") == "LINE" && shipped.Resolve("l") == "LINE", "the shipped file defines L as LINE");
  d8test::Check(std::string(PgpFileName()) == "dino8.pgp", "the file name");
}

// D8-AUTOCAD-CENSUS-0120: "Dino 8 provides the command alias UN as a shortcut for UNITS."
// The shipped alias file: UN stands for UNITS in any case, UNITS itself stays UNITS, a neighbour that is not an alias (U, UNI, UNS) stays as typed.
D8_EXTRA_TEST(Sq11DraftingAliasUn) {
  AliasTable t;
  d8test::Check(t.Load(DefaultPgpText()) == 0 && t.Size() == 6, "the shipped file has six aliases and no bad line");
  d8test::Check(t.Resolve("UN") == "UNITS" && t.Resolve("un") == "UNITS" && t.Resolve("Un") == "UNITS", "UN is UNITS");
  d8test::Check(t.Resolve("UNITS") == "UNITS" && t.Resolve("units") == "UNITS" && t.Resolve("Units") == "UNITS", "UNITS stays UNITS in any case");
  d8test::Check(t.Resolve("U") == "U" && t.Resolve("UNI") == "UNI" && t.Resolve("UNS") == "UNS", "near misses are not aliases");
  d8test::Check(t.Resolve("AA") != "UNITS" && t.Resolve("IMP") != "UNITS", "other aliases do not give UNITS");
}

// D8-AUTOCAD-CENSUS-0057: "Dino 8 provides the command alias IMP as a shortcut for IMPORT."
D8_EXTRA_TEST(Sq11DraftingAliasImp) {
  AliasTable t;
  d8test::Check(t.Load(DefaultPgpText()) == 0 && t.Size() == 6, "the shipped file has six aliases and no bad line");
  d8test::Check(t.Resolve("IMP") == "IMPORT" && t.Resolve("imp") == "IMPORT", "IMP is IMPORT");
  d8test::Check(t.Resolve("IMPORT") == "IMPORT" && t.Resolve("import") == "IMPORT" && t.Resolve("IM") == "IM" && t.Resolve("IMPO") == "IMPO", "IMPORT stays, near misses are not aliases");
  d8test::Check(t.Resolve("UN") != "IMPORT" && t.Resolve("AA") != "IMPORT", "other aliases do not give IMPORT");
}

// D8-AUTOCAD-CENSUS-0011: "Dino 8 provides the command alias AA as a shortcut for AREA."
// AA and A are different aliases (AREA and ARC).
D8_EXTRA_TEST(Sq11DraftingAliasAa) {
  AliasTable t;
  d8test::Check(t.Load(DefaultPgpText()) == 0 && t.Size() == 6, "the shipped file has six aliases and no bad line");
  d8test::Check(t.Resolve("AA") == "AREA" && t.Resolve("aa") == "AREA", "AA is AREA");
  d8test::Check(t.Resolve("A") == "ARC" && t.Resolve("AREA") == "AREA" && t.Resolve("area") == "AREA" && t.Resolve("AAA") == "AAA", "A is ARC, AREA stays, AAA is no alias");
  d8test::Check(t.Resolve("IMP") != "AREA" && t.Resolve("UN") != "AREA", "other aliases do not give AREA");
}

// D8-AUTOCAD-TEXT-0073: "Dino 8's mtext parser and writer must recognize the full inline code table (\O \L \K toggles, \~ \\ \{ \} escapes, \C color, \F SHX
// and \f TrueType font, \H height, plus width, tracking, oblique, stack and alignment codes)." (Rendering them is in the split row of this row.)
// The codes follow the public DXF reference. Expected runs (text, format) per input, then the writer.
//  "\Ofoo\o bar": "foo" overlined, " bar" plain; \L \l underline and \K \k strike-through the same way; all three on one run.
//  "a\\b\{c\}d\~e": the text a\b{c}d, a non-breaking space (U+00A0), e in one run; \P is a new paragraph: "a\Pb" = "a\nb".
//  Nothing changes -> one run: "a\o\lb" is "ab". Codes keep acting until switched off: "\C1;a\Ob" has b in colour 1 and overlined.
//  Values end at ';': \C<0 to 256>; colour index (256 = by layer), \c<0 to 16777215>; true colour, \F<name>; SHX font, \f<name>|b0|i0|c0|p0; TrueType (bold/italic 0 or 1, in any
//  order, each optional), \H<v>; height > 0, \H<v>x; a multiple, \W<v>; width factor > 0, \T<v>; tracking > 0, \Q<v>; oblique angle (zero is the plain format), \A0 \A1 \A2; alignment.
//  Stacks: \S1/2; fraction bar, \S1#2; diagonal, \S+0.1^-0.1; tolerance (no bar); the stack carries the current format.
//  Groups: "{\Oab}cd" -> "ab" overlined then "cd" plain; "x{\C1;y{\C2;z}w}v" -> x plain, y c1, z c2, w c1, v plain; "{\H3;a}b" b has no height; "{\Oab" (still open at the end) is fine; "a{b}c" is one run.
//  Refused: unknown code \Z, a trailing backslash, a code with no ';', a missing or non-numeric or out of range value (\C257; \C1.5; \C; \H0; \H-1; \W0; \T0; \A3; \c16777216;), F with options,
//  a font option other than b i c p, bold 2, a stack without / # ^, a '}' with no '{'.
D8_EXTRA_TEST(Sq11DraftingMTextCodes) {
  MFormat ov, ul, st;
  ov.overline = true;
  ul.underline = true;
  st.strike = true;
  d8test::Check(Is("plain", {T("plain")}), "plain text is one plain run");
  d8test::Check(Is("\\Ofoo\\o bar", {T("foo", ov), T(" bar")}), "\\O and \\o");
  d8test::Check(Is("a\\Lb\\lc\\Kd\\ke", {T("a"), T("b", ul), T("c"), T("d", st), T("e")}), "\\L \\l \\K \\k");
  MFormat all = ov;
  all.underline = true;
  all.strike = true;
  d8test::Check(Is("\\O\\L\\Kx", {T("x", all)}), "all three toggles on one run");
  d8test::Check(Is("a\\\\b\\{c\\}d\\~e", {T("a\\b{c}d" + kNbsp + "e")}), "escapes \\\\ \\{ \\} \\~");
  d8test::Check(Is("a\\Pb", {T("a\nb")}), "\\P is a paragraph break");
  d8test::Check(Is("a\\o\\lb", {T("ab")}), "codes that change nothing do not split a run");
  MFormat c1;
  c1.color = {1, 1};
  MFormat c1o = c1;
  c1o.overline = true;
  d8test::Check(Is("\\C1;a\\Ob", {T("a", c1), T("b", c1o)}), "formats stay in force until changed");
  MFormat tc;
  tc.color = {2, 16711680};
  d8test::Check(Is("\\c16711680;x", {T("x", tc)}), "true colour");
  tc.color = {1, 256};
  d8test::Check(Is("\\C256;x", {T("x", tc)}), "colour 256");
  tc.color = {1, 0};
  d8test::Check(Is("\\C0;x", {T("x", tc)}), "colour 0");
  tc.color = {2, 16777215};
  d8test::Check(Is("\\c16777215;x", {T("x", tc)}), "true colour white");
  MFormat shx;
  shx.font.kind = 1;
  shx.font.name = "txt";
  d8test::Check(Is("\\Ftxt;abc", {T("abc", shx)}), "SHX font");
  d8test::Check(Is("ab\\Ftxt;cd", {T("ab"), T("cd", shx)}), "text before an SHX font code keeps the old format");
  {
    MFormat tt;
    tt.font.kind = 2;
    tt.font.name = "Arial";
    d8test::Check(Is("ab\\fArial;cd", {T("ab"), T("cd", tt)}), "text before a TrueType font code keeps the old format");
  }
  // The comparison of runs sees every difference (a run of the same text with another format, another stack or another kind is not equal), and a parse replaces what the vector held.
  d8test::Check(!Is("\\Obar", {T("bar")}) && !Is("bar", {T("bar", ov)}) && !Is("\\Lbar", {T("bar", ov)}) && !Is("\\S1/2;", {Stack("1", '#', "2")}) && !Is("\\S1/2;", {Stack("1", '/', "3")}) && !Is("\\S1/2;", {Stack("2", '/', "2")}) &&
                    !Is("\\S1/2;", {T("x")}) && !Is("a", {T("a"), T("b")}),
                "runs that differ in format, stack kind, numerator, denominator or text are not equal");
  {
    std::vector<MRun> held{T("old"), T("older")};
    d8test::Check(ParseMText("new", held) && held == std::vector<MRun>{T("new")}, "a parse replaces the old runs of the vector");
    d8test::Check(!ParseMText("\\Z", held) && held.empty(), "a refused parse leaves no stale runs");
  }
  MFormat ttf;
  ttf.font.kind = 2;
  ttf.font.name = "Arial";
  ttf.font.bold = true;
  ttf.font.pitch = 34;
  d8test::Check(Is("\\fArial|b1|i0|c0|p34;xyz", {T("xyz", ttf)}), "TrueType font with all four options");
  ttf.font.italic = true;
  ttf.font.pitch = 0;
  ttf.font.bold = false;
  d8test::Check(Is("\\fArial|i1;xyz", {T("xyz", ttf)}), "TrueType font with one option");
  ttf.font.charset = 2;
  ttf.font.italic = false;
  d8test::Check(Is("\\fArial|c2;x", {T("x", ttf)}) && Is("\\fArial;x", {T("x", [] { MFormat f; f.font.kind = 2; f.font.name = "Arial"; return f; }())}), "charset, and a font with no option");
  MFormat h;
  h.height = 2.5;
  d8test::Check(Is("\\H2.5;t", {T("t", h)}), "height");
  h.height = 2;
  h.height_factor = true;
  d8test::Check(Is("\\H2x;t", {T("t", h)}) && Is("\\H2X;t", {T("t", h)}), "height as a multiple");
  MFormat w;
  w.width = 0.8;
  MFormat wt = w;
  wt.tracking = 1.2;
  MFormat wtq = wt;
  wtq.oblique = 15;
  d8test::Check(Is("\\W0.8;a\\T1.2;b\\Q15;c", {T("a", w), T("b", wt), T("c", wtq)}), "width, tracking and oblique");
  MFormat q;
  q.oblique = -15;
  d8test::Check(Is("\\Q-15;a", {T("a", q)}) && Is("\\Q0;a", {T("a")}), "a negative oblique angle; zero is the plain format");
  MFormat a1, a2;
  a1.align = 1;
  a2.align = 2;
  d8test::Check(Is("\\A1;a\\A2;b\\A0;c", {T("a", a1), T("b", a2), T("c")}), "alignment 1, 2, 0");
  d8test::Check(Is("x\\S1/2;y", {T("x"), Stack("1", '/', "2"), T("y")}), "stacked fraction");
  d8test::Check(Is("\\S1#2;", {Stack("1", '#', "2")}) && Is("\\S+0.1^-0.1;", {Stack("+0.1", '^', "-0.1")}) && Is("\\Sx/y;", {Stack("x", '/', "y")}), "diagonal and tolerance stacks");
  d8test::Check(Is("\\O\\S1/2;", {Stack("1", '/', "2", ov)}), "a stack carries the current format");
  d8test::Check(Is("{\\Oab}cd", {T("ab", ov), T("cd")}), "a group restores the format");
  MFormat c2;
  c2.color = {1, 2};
  d8test::Check(Is("x{\\C1;y{\\C2;z}w}v", {T("x"), T("y", c1), T("z", c2), T("w", c1), T("v")}), "nested groups");
  d8test::Check(Is("{\\H3;a}b", {T("a", [] { MFormat f; f.height = 3; return f; }()), T("b")}), "the height of a group ends with it");
  d8test::Check(Is("{\\Oab", {T("ab", ov)}), "a group still open at the end is closed there");
  d8test::Check(Is("a{b}c", {T("abc")}) && Is("a{\\O}b", {T("ab")}), "a group that changes nothing does not split a run");
  const char* bad[] = {"\\Zx", "a\\", "\\", "\\C1", "\\C257;x", "\\C-1;x", "\\C1.5;x", "\\C;x", "\\Cx;y", "\\c16777216;x", "\\H0;t", "\\H-1;t", "\\H2.5t", "\\H;t", "\\Hx;t", "\\W0;a", "\\W-1;a",
                       "\\T0;a", "\\Q;a", "\\Qx;a", "\\A3;a", "\\A-1;a", "\\A;a", "\\S12;", "\\S1/2", "\\S;", "\\Ftxt|c0;a", "\\F;a", "\\f;a", "\\fArial|b2;x", "\\fArial|z1;x", "\\fArial|b;x", "ab}", "{a}}"};
  for (const char* b : bad) d8test::Check(Refused(b), (std::string("refused: ") + b).c_str());
}

// The writer of the same row: runs go out as code text that reads back to the same runs. A run whose format is not the plain one is written as a group
// "{codes text}" with the codes in the order overline, underline, strike, colour, font, height, width, tracking, oblique, alignment (numbers with up to 15 digits);
// text has \ { } escaped, a newline as \P and the non-breaking space as \~; a stack as \S<n><kind><d>;.
//  [x plain, y overlined with height 2.5]            -> "x{\O\H2.5;y}"
//  [text a\b{c}<newline>d<nbsp>]                      -> "a\\b\{c\}\Pd\~"
//  every code on one run                              -> "{\O\L\K\c1193046;\fArial|b1|i0|c0|p34;\H2x;\W0.8;\T1.2;\Q15;\A1;text}"
//  colour index 7 and SHX font txt                    -> "{\C7;\Ftxt;a}"
//  [stack 1/2 plain], [stack 1#2 overlined]           -> "\S1/2;", "{\O\S1#2;}"
// Reading the written text gives the runs back, for the runs of every case of the parser test.
D8_EXTRA_TEST(Sq11DraftingMTextWriter) {
  MFormat ov, h;
  ov.overline = true;
  MFormat oh = ov;
  oh.height = 2.5;
  d8test::Check(WriteMText({T("x"), T("y", oh)}) == "x{\\O\\H2.5;y}", "plain run then a formatted one");
  d8test::Check(WriteMText({T("a\\b{c}\nd" + kNbsp)}) == "a\\\\b\\{c\\}\\Pd\\~", "escapes");
  MFormat f;
  f.overline = f.underline = f.strike = true;
  f.color = {2, 1193046};
  f.font.kind = 2;
  f.font.name = "Arial";
  f.font.bold = true;
  f.font.pitch = 34;
  f.height = 2;
  f.height_factor = true;
  f.width = 0.8;
  f.tracking = 1.2;
  f.oblique = 15;
  f.align = 1;
  d8test::Check(WriteMText({T("text", f)}) == "{\\O\\L\\K\\c1193046;\\fArial|b1|i0|c0|p34;\\H2x;\\W0.8;\\T1.2;\\Q15;\\A1;text}", "every code");
  MFormat g;
  g.color = {1, 7};
  g.font.kind = 1;
  g.font.name = "txt";
  d8test::Check(WriteMText({T("a", g)}) == "{\\C7;\\Ftxt;a}", "colour index and SHX font");
  d8test::Check(WriteMText({Stack("1", '/', "2")}) == "\\S1/2;" && WriteMText({Stack("1", '#', "2", ov)}) == "{\\O\\S1#2;}", "stacks");
  MFormat hh;
  hh.height = 2.5;
  d8test::Check(WriteMText({T("t", hh)}) == "{\\H2.5;t}", "height without the multiple mark");
  d8test::Check(WriteMText({}).empty(), "no runs, no text");
  const char* round[] = {"plain", "\\Ofoo\\o bar", "a\\Lb\\lc\\Kd\\ke", "\\O\\L\\Kx", "a\\\\b\\{c\\}d\\~e", "a\\Pb", "\\C1;a\\Ob", "\\c16711680;x", "\\C256;x", "\\Ftxt;abc", "\\fArial|b1|i0|c0|p34;xyz", "\\fArial|i1;xyz",
                         "\\H2.5;t", "\\H2x;t", "\\W0.8;a\\T1.2;b\\Q15;c", "\\Q-15;a", "\\A1;a\\A2;b\\A0;c", "x\\S1/2;y", "\\S1#2;", "\\S+0.1^-0.1;", "\\O\\S1/2;", "{\\Oab}cd", "x{\\C1;y{\\C2;z}w}v", "{\\H3;a}b", "{\\Oab"};
  for (const char* src : round) {
    std::vector<MRun> a, b;
    const bool ok = ParseMText(src, a) && ParseMText(WriteMText(a), b) && a == b && !a.empty();
    d8test::Check(ok, (std::string("round trip: ") + src).c_str());
  }
}

}  // namespace
