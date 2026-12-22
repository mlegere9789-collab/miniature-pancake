// SQ23 drafting: the twenty-five command aliases of cad2d_sq23_alias.h (LeaderPlotAliasPgpText, AllShippedPgpText).
// Oracle: the alias/command pair written in each Register statement ("the command alias LE as a shortcut for QLEADER"), the plain "ALIAS, *COMMAND" layout of a
// program-parameters file, and the rules of the table (any case, an unknown word stays itself in upper case). The pairs are written down below from the statements,
// not read from the table; each test checks one pair against the table of all twenty-five, so a wrong command, a swapped pair, a missing pair, a duplicate target
// that replaces another pair, or a pair that disturbs the earlier lists is caught.
#include <cctype>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq23_alias.h"
#include "test_registry.h"

namespace {
using dino8::kernel::cad2d::sq11::AliasTable;
using dino8::kernel::cad2d::sq11::DefaultPgpText;
using dino8::kernel::cad2d::sq11::FullShippedPgpText;
using dino8::kernel::cad2d::sq11::ShippedPgpText;
using dino8::kernel::cad2d::sq23::AllShippedPgpText;

struct Pair {
  const char* alias;
  const char* command;
};
// Written from the statements of the twenty-five rows, in the order of the test names below.
const Pair kPairs[] = {
    {"LE", "QLEADER"},
    {"DAN", "DIMANGULAR"},
    {"UC", "UCSMAN"},
    {"DBA", "DIMBASELINE"},
    {"SHA", "SHADEMODE"},
    {"MT", "MTEXT"},
    {"PR", "PROPERTIES"},
    {"MLD", "MLEADER"},
    {"XL", "XLINE"},
    {"SL", "SLICE"},
    {"SC", "SCALE"},
    {"O", "OFFSET"},
    {"H", "HATCH"},
    {"SE", "DSETTINGS"},
    {"DOR", "DIMORDINATE"},
    {"ML", "MLINE"},
    {"PRCLOSE", "PROPERTIESCLOSE"},
    {"BR", "BREAK"},
    {"DCO", "DIMCONTINUE"},
    {"3P", "3DPOLY"},
    {"RE", "REGEN"},
    {"I", "INSERT"},
    {"CP", "COPY"},
    {"POL", "POLYGON"},
    {"SPL", "SPLINE"}};
const size_t kN = sizeof(kPairs) / sizeof(kPairs[0]);
const size_t kEarlier = 6 + 19 + 20;  // the core six, the nineteen drafting and the twenty editing aliases shipped before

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
  auto ok = [&](bool c, const char* what) { d8test::Check(c, (who + ": " + what).c_str()); };
  AliasTable t;
  ok(t.Load(AllShippedPgpText()) == 0, "the shipped text loads without a bad line");
  ok(t.Has(al) && t.Has(Lower(al)), "the alias is in the table, any case");
  ok(t.Resolve(al) == cmd && t.Resolve(Lower(al)) == cmd && t.Resolve(Mixed(al)) == cmd, "the alias stands for the command in upper, lower and mixed case");
  ok(t.Resolve(cmd) == cmd && t.Resolve(Lower(cmd)) == cmd, "the command typed in full stays the command");
  // Negative controls: words next to the alias are not aliases and stay themselves in upper case.
  ok(t.Resolve(al + "X") == al + "X" && t.Resolve("Q" + al) == "Q" + al && t.Resolve(al + "1") == al + "1", "a longer word that merely contains the alias is not expanded");
  ok(!t.Has(al + "X") && !t.Has("Q" + al), "neighbours are not defined");
  // Every other alias of the list keeps its own command and none collapses onto this command.
  for (const Pair& q : kPairs) {
    if (std::string(q.alias) == al) continue;
    ok(t.Resolve(q.alias) == std::string(q.command) && t.Resolve(q.alias) != cmd, (std::string("the other alias ") + q.alias + " keeps its own command").c_str());
  }
  // The earlier lists are still there: the new aliases add to them.
  ok(t.Resolve("L") == "LINE" && t.Resolve("A") == "ARC" && t.Resolve("UN") == "UNITS" && t.Resolve("DLI") == "DIMLINEAR" && t.Resolve("XB") == "XBIND" && t.Resolve("G") == "GROUP" &&
         t.Resolve("DS") == "DSETTINGS" && t.Resolve("Z") == "ZOOM" && t.Size() == kEarlier + kN,
     "the earlier forty-five and these twenty-five, no more");
  // The file text has exactly this line.
  const std::string saved = t.Save();
  ok(("\n" + saved).find("\n" + al + ", *" + cmd + "\n") != std::string::npos, "the saved file has the line 'ALIAS, *COMMAND'");
  AliasTable back;
  ok(back.Load(saved) == 0 && back.Resolve(al) == cmd && back.Save() == saved, "the saved file reads back to the same table");
  // The alias editor and a user file override it, and removing it returns the word itself.
  AliasTable u;
  u.Load(AllShippedPgpText());
  ok(u.Set(Lower(al), "USERCMD") && u.Resolve(al) == "USERCMD" && u.Size() == t.Size(), "the editor replaces the command");
  AliasTable f;
  f.Load(AllShippedPgpText());
  ok(f.Load(al + ", *FROMFILE\n") == 0 && f.Resolve(al) == "FROMFILE", "a later line of a user file wins");
  // A user file may space and comment its lines; lines that are not valid are counted and define nothing.
  AliasTable g;
  g.Load(AllShippedPgpText());
  const size_t n = g.Size();
  ok(g.Load("  " + Lower(al) + " ,  * fromfile  ; a comment, with *stars\n\n   \n; only a comment\n") == 0 && g.Resolve(al) == "FROMFILE" && g.Size() == n, "spaces and comments in a user line are read");
  ok(g.Load("junk without comma\nXX, NOSTAR\n, *EMPTYALIAS\nYY, *\nA B, *SPACED\nZZ, *TWO WORDS\n") == 6 && g.Size() == n && g.Resolve(al) == "FROMFILE" && !g.Has("XX") && !g.Has("YY") && !g.Has("ZZ"),
     "six invalid lines are counted and define nothing");
  ok(g.Load("bad line\n" + al + ", *AFTERBAD\n") == 1 && g.Resolve(al) == "AFTERBAD", "a valid line after an invalid one is read");
  ok(!g.Set("", cmd) && !g.Set(al, "") && !g.Set(al + ",", cmd) && !g.Set(al + ";", cmd) && !g.Set(al + " x", cmd) && !g.Set(al, "A B") && !g.Set(al, "*" + cmd) && !g.Set(al, cmd + ";") && g.Resolve(al) == "AFTERBAD" && g.Size() == n,
     "the editor refuses an empty, spaced, comma, semicolon or star name and changes nothing");
  ok(g.Set(al, cmd) && g.Resolve(al) == cmd && !g.Set("", "") && !g.Set(al, ""), "the editor accepts a good pair, and refuses when only one part is bad");
  ok(!g.Remove("NOSUCHALIAS") && g.Size() == n, "removing an alias that is not there changes nothing");
  AliasTable e;
  e.Load(AllShippedPgpText());
  ok(e.Load("; no line break at the end\n" + al + ", *LASTLINE") == 0 && e.Resolve(al) == "LASTLINE", "a last line without a line break is read");
  ok(e.Load("\t" + al + "\t,\t*\tTABBED\t\n") == 0 && e.Resolve(al) == "TABBED" && e.Load(al + ",*NOBLANK\r\n") == 0 && e.Resolve(al) == "NOBLANK", "tabs and a carriage return round a line are blanks");
  AliasTable r;
  r.Load(AllShippedPgpText());
  ok(r.Remove(al) && !r.Has(al) && r.Resolve(al) == al && r.Resolve(cmd) == cmd && !r.Remove(al) && r.Size() == kEarlier + kN - 1, "removed, the word is itself again and the others stay");
  // The earlier shipped texts and the core list alone do not know this alias: the list is separate and added by AllShippedPgpText.
  AliasTable prev;
  prev.Load(FullShippedPgpText());
  ok(!prev.Has(al) && prev.Resolve(al) == al && prev.Size() == kEarlier, "the earlier shipped text does not define it");
  AliasTable mid;
  mid.Load(ShippedPgpText());
  ok(!mid.Has(al) && mid.Resolve(al) == al, "the first two lists do not define it");
  AliasTable core;
  core.Load(DefaultPgpText());
  ok(!core.Has(al) && core.Resolve(al) == al, "the core list alone does not define it");
}

#define SQ23_ALIAS_TEST(Name, Index) \
  D8_EXTRA_TEST(Name) { CheckPair(kPairs[Index]); }

// D8-AUTOCAD-CENSUS-0062 LE -> QLEADER
SQ23_ALIAS_TEST(Sq23AliasLe, 0)
// D8-AUTOCAD-CENSUS-0025 DAN -> DIMANGULAR
SQ23_ALIAS_TEST(Sq23AliasDan, 1)
// D8-AUTOCAD-CENSUS-0119 UC -> UCSMAN
SQ23_ALIAS_TEST(Sq23AliasUc, 2)
// D8-AUTOCAD-CENSUS-0026 DBA -> DIMBASELINE
SQ23_ALIAS_TEST(Sq23AliasDba, 3)
// D8-AUTOCAD-CENSUS-0105 SHA -> SHADEMODE
SQ23_ALIAS_TEST(Sq23AliasSha, 4)
// D8-AUTOCAD-CENSUS-0074 MT -> MTEXT
SQ23_ALIAS_TEST(Sq23AliasMt, 5)
// D8-AUTOCAD-CENSUS-0087 PR -> PROPERTIES
SQ23_ALIAS_TEST(Sq23AliasPr, 6)
// D8-AUTOCAD-CENSUS-0136 MLD -> MLEADER
SQ23_ALIAS_TEST(Sq23AliasMld, 7)
// D8-AUTOCAD-CENSUS-0129 XL -> XLINE
SQ23_ALIAS_TEST(Sq23AliasXl, 8)
// D8-AUTOCAD-CENSUS-0106 SL -> SLICE
SQ23_ALIAS_TEST(Sq23AliasSl, 9)
// D8-AUTOCAD-CENSUS-0102 SC -> SCALE
SQ23_ALIAS_TEST(Sq23AliasSc, 10)
// D8-AUTOCAD-CENSUS-0076 O -> OFFSET
SQ23_ALIAS_TEST(Sq23AliasO, 11)
// D8-AUTOCAD-CENSUS-0049 H -> HATCH
SQ23_ALIAS_TEST(Sq23AliasH, 12)
// D8-AUTOCAD-CENSUS-0103 SE -> DSETTINGS
SQ23_ALIAS_TEST(Sq23AliasSe, 13)
// D8-AUTOCAD-CENSUS-0035 DOR -> DIMORDINATE
SQ23_ALIAS_TEST(Sq23AliasDor, 14)
// D8-AUTOCAD-CENSUS-0071 ML -> MLINE
SQ23_ALIAS_TEST(Sq23AliasMl, 15)
// D8-AUTOCAD-CENSUS-0088 PRCLOSE -> PROPERTIESCLOSE
SQ23_ALIAS_TEST(Sq23AliasPrclose, 16)
// D8-AUTOCAD-CENSUS-0018 BR -> BREAK
SQ23_ALIAS_TEST(Sq23AliasBr, 17)
// D8-AUTOCAD-CENSUS-0028 DCO -> DIMCONTINUE
SQ23_ALIAS_TEST(Sq23AliasDco, 18)
// D8-AUTOCAD-CENSUS-0135 3P -> 3DPOLY
SQ23_ALIAS_TEST(Sq23Alias3p, 19)
// D8-AUTOCAD-CENSUS-0094 RE -> REGEN
SQ23_ALIAS_TEST(Sq23AliasRe, 20)
// D8-AUTOCAD-CENSUS-0052 I -> INSERT
SQ23_ALIAS_TEST(Sq23AliasI, 21)
// D8-AUTOCAD-CENSUS-0022 CP -> COPY
SQ23_ALIAS_TEST(Sq23AliasCp, 22)
// D8-AUTOCAD-CENSUS-0086 POL -> POLYGON
SQ23_ALIAS_TEST(Sq23AliasPol, 23)
// D8-AUTOCAD-CENSUS-0110 SPL -> SPLINE
SQ23_ALIAS_TEST(Sq23AliasSpl, 24)

}  // namespace
