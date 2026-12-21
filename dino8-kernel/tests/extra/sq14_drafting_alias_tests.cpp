// SQ14 drafting: the command aliases Dino 8 ships for dimensioning, editing, view and utility commands (cad2d_sq11_text.h, ShippedPgpText).
// Oracle: the alias/command pair written in each Register statement ("the command alias DLI as a shortcut for DIMLINEAR"), the plain
// "ALIAS, *COMMAND" layout of a program-parameters file, and the rules of the table (any case, an unknown word stays itself in upper case).
// Each test checks one pair against a table of every pair written down below, so a wrong command, a swapped pair or a missing pair is caught.
#include <cctype>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq11_text.h"
#include "test_registry.h"

namespace {
using dino8::kernel::cad2d::sq11::AliasTable;
using dino8::kernel::cad2d::sq11::ShippedPgpText;
using dino8::kernel::cad2d::sq11::DefaultPgpText;

struct Pair {
  const char* alias;
  const char* command;
};
// Written from the statements of the nineteen rows, in the order of the rows' ids.
const Pair kPairs[] = {{"DLI", "DIMLINEAR"},   {"IAD", "IMAGEADJUST"}, {"DCE", "DIMCENTER"}, {"DED", "DIMEDIT"}, {"REA", "REGENALL"}, {"WE", "WEDGE"},   {"OS", "OSNAP"},
                       {"LEN", "LENGTHEN"},    {"PL", "PLINE"},        {"FI", "FILTER"},     {"LS", "LIST"},     {"EX", "EXTEND"},    {"AL", "ALIGN"},   {"T", "MTEXT"},
                       {"AP", "APPLOAD"},      {"TI", "TILEMODE"},     {"DOV", "DIMOVERRIDE"}, {"TOR", "TORUS"}, {"XB", "XBIND"}};

std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}
std::string Mixed(const std::string& s) {  // first letter lower case, the rest as given
  std::string r = s;
  r[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(r[0])));
  return r;
}

void CheckPair(const Pair& p) {
  const std::string al = p.alias, cmd = p.command;
  const std::string who = al + " -> " + cmd;
  AliasTable t;
  d8test::Check(t.Load(ShippedPgpText()) == 0, (who + ": the shipped text loads without a bad line").c_str());
  d8test::Check(t.Has(al) && t.Has(Lower(al)), (who + ": the alias is in the table, any case").c_str());
  d8test::Check(t.Resolve(al) == cmd && t.Resolve(Lower(al)) == cmd && t.Resolve(Mixed(al)) == cmd, (who + ": the alias stands for the command in upper, lower and mixed case").c_str());
  d8test::Check(t.Resolve(cmd) == cmd && t.Resolve(Lower(cmd)) == cmd, (who + ": the command typed in full stays the command").c_str());
  // Negative controls: words next to the alias are not aliases and stay themselves in upper case.
  d8test::Check(t.Resolve(al + "X") == al + "X" && t.Resolve("X" + al) == "X" + al && t.Resolve(al + "1") == al + "1", (who + ": a longer word that merely contains the alias is not expanded").c_str());
  d8test::Check(!t.Has(al + "X") && !t.Has("X" + al), (who + ": neighbours are not defined").c_str());
  // No other pair of the table collapses onto this command or alias.
  for (const Pair& q : kPairs) {
    if (std::string(q.alias) == al) continue;
    d8test::Check(t.Resolve(q.alias) == std::string(q.command) && t.Resolve(q.alias) != cmd, (who + ": the other alias " + q.alias + " keeps its own command").c_str());
  }
  // The core aliases are still there, so the drafting list adds to the core list.
  d8test::Check(t.Resolve("L") == "LINE" && t.Resolve("A") == "ARC" && t.Resolve("UN") == "UNITS" && t.Size() == 6 + sizeof(kPairs) / sizeof(kPairs[0]), (who + ": the core six and these nineteen, no more").c_str());
  // The file text has exactly this line.
  const std::string saved = t.Save();
  d8test::Check(("\n" + saved).find("\n" + al + ", *" + cmd + "\n") != std::string::npos, (who + ": the saved file has the line 'ALIAS, *COMMAND'").c_str());
  AliasTable back;
  d8test::Check(back.Load(saved) == 0 && back.Resolve(al) == cmd && back.Save() == saved, (who + ": the saved file reads back to the same table").c_str());
  // The alias editor and a user file override it, and removing it returns the word itself.
  AliasTable u;
  u.Load(ShippedPgpText());
  d8test::Check(u.Set(Lower(al), "USERCMD") && u.Resolve(al) == "USERCMD" && u.Size() == t.Size(), (who + ": the editor replaces the command").c_str());
  AliasTable f;
  f.Load(ShippedPgpText());
  d8test::Check(f.Load(al + ", *FROMFILE\n") == 0 && f.Resolve(al) == "FROMFILE", (who + ": a later line of a user file wins").c_str());
  // A user file may space and comment its lines; lines that are not valid are counted and define nothing.
  AliasTable g;
  g.Load(ShippedPgpText());
  const size_t n = g.Size();
  d8test::Check(g.Load("  " + Lower(al) + " ,  * fromfile  ; a comment, with *stars\n\n   \n; only a comment\n") == 0 && g.Resolve(al) == "FROMFILE" && g.Size() == n, (who + ": spaces and comments in a user line are read").c_str());
  d8test::Check(g.Load("junk without comma\nXX, NOSTAR\n, *EMPTYALIAS\nYY, *\nA B, *SPACED\nZZ, *TWO WORDS\n") == 6 && g.Size() == n && g.Resolve(al) == "FROMFILE" && !g.Has("XX") && !g.Has("YY") && !g.Has("ZZ"),
                (who + ": six invalid lines are counted and define nothing").c_str());
  d8test::Check(!g.Set("", cmd) && !g.Set(al, "") && !g.Set(al + ",", cmd) && !g.Set(al + ";", cmd) && !g.Set(al + " x", cmd) && !g.Set(al, "A B") && !g.Set(al, "*" + cmd) && !g.Set(al, cmd + ";") && g.Resolve(al) == "FROMFILE" && g.Size() == n,
                (who + ": the editor refuses an empty, spaced, comma, semicolon or star name and changes nothing").c_str());
  d8test::Check(!g.Remove("NOSUCHALIAS") && g.Size() == n, (who + ": removing an alias that is not there changes nothing").c_str());
  AliasTable e;
  e.Load(ShippedPgpText());
  d8test::Check(e.Load("; no line break at the end\n" + al + ", *LASTLINE") == 0 && e.Resolve(al) == "LASTLINE", (who + ": a last line without a line break is read").c_str());
  AliasTable r;
  r.Load(ShippedPgpText());
  d8test::Check(r.Remove(al) && !r.Has(al) && r.Resolve(al) == al && r.Resolve(cmd) == cmd && !r.Remove(al), (who + ": removed, the word is itself again").c_str());
  // The core list alone does not know this alias.
  AliasTable core;
  core.Load(DefaultPgpText());
  d8test::Check(!core.Has(al) && core.Resolve(al) == al, (who + ": the core list alone does not define it").c_str());
}

#define SQ14_ALIAS_TEST(Name, Index) \
  D8_EXTRA_TEST(Name) { CheckPair(kPairs[Index]); }

// D8-AUTOCAD-CENSUS-0033 DLI -> DIMLINEAR
SQ14_ALIAS_TEST(Sq14AliasDli, 0)
// D8-AUTOCAD-CENSUS-0053 IAD -> IMAGEADJUST
SQ14_ALIAS_TEST(Sq14AliasIad, 1)
// D8-AUTOCAD-CENSUS-0027 DCE -> DIMCENTER
SQ14_ALIAS_TEST(Sq14AliasDce, 2)
// D8-AUTOCAD-CENSUS-0030 DED -> DIMEDIT
SQ14_ALIAS_TEST(Sq14AliasDed, 3)
// D8-AUTOCAD-CENSUS-0095 REA -> REGENALL
SQ14_ALIAS_TEST(Sq14AliasRea, 4)
// D8-AUTOCAD-CENSUS-0125 WE -> WEDGE
SQ14_ALIAS_TEST(Sq14AliasWe, 5)
// D8-AUTOCAD-CENSUS-0079 OS -> OSNAP
SQ14_ALIAS_TEST(Sq14AliasOs, 6)
// D8-AUTOCAD-CENSUS-0063 LEN -> LENGTHEN
SQ14_ALIAS_TEST(Sq14AliasLen, 7)
// D8-AUTOCAD-CENSUS-0084 PL -> PLINE
SQ14_ALIAS_TEST(Sq14AliasPl, 8)
// D8-AUTOCAD-CENSUS-0046 FI -> FILTER
SQ14_ALIAS_TEST(Sq14AliasFi, 9)
// D8-AUTOCAD-CENSUS-0064 LS -> LIST
SQ14_ALIAS_TEST(Sq14AliasLs, 10)
// D8-AUTOCAD-CENSUS-0043 EX -> EXTEND
SQ14_ALIAS_TEST(Sq14AliasEx, 11)
// D8-AUTOCAD-CENSUS-0012 AL -> ALIGN
SQ14_ALIAS_TEST(Sq14AliasAl, 12)
// D8-AUTOCAD-CENSUS-0113 T -> MTEXT
SQ14_ALIAS_TEST(Sq14AliasT, 13)
// D8-AUTOCAD-CENSUS-0137 AP -> APPLOAD
SQ14_ALIAS_TEST(Sq14AliasAp, 14)
// D8-AUTOCAD-CENSUS-0115 TI -> TILEMODE
SQ14_ALIAS_TEST(Sq14AliasTi, 15)
// D8-AUTOCAD-CENSUS-0036 DOV -> DIMOVERRIDE
SQ14_ALIAS_TEST(Sq14AliasDov, 16)
// D8-AUTOCAD-CENSUS-0117 TOR -> TORUS
SQ14_ALIAS_TEST(Sq14AliasTor, 17)
// D8-AUTOCAD-CENSUS-0127 XB -> XBIND
SQ14_ALIAS_TEST(Sq14AliasXb, 18)

}  // namespace
