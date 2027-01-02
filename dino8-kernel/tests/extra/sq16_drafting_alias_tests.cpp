// SQ16 drafting: the twenty editing, view and block command aliases of cad2d_sq11_text.h (EditingAliasPgpText, FullShippedPgpText).
// Oracle: the alias/command pair written in each Register statement ("the command alias G as a shortcut for GROUP"), the plain "ALIAS, *COMMAND" layout of a
// program-parameters file, and the rules of the table (any case, an unknown word stays itself in upper case). The pairs are written down below from the
// statements, not read from the table; each test checks one pair against the table of all twenty, so a wrong command, a swapped pair, a missing pair or a
// duplicate target is caught.
#include <cctype>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq11_text.h"
#include "test_registry.h"

namespace {
using dino8::kernel::cad2d::sq11::AliasTable;
using dino8::kernel::cad2d::sq11::DefaultPgpText;
using dino8::kernel::cad2d::sq11::FullShippedPgpText;
using dino8::kernel::cad2d::sq11::ShippedPgpText;

struct Pair {
  const char* alias;
  const char* command;
};
// Written from the statements of the twenty rows, in the order of the rows' ids as listed in the test names below.
const Pair kPairs[] = {{"G", "GROUP"},     {"RO", "ROTATE"},  {"LTS", "LTSCALE"}, {"F", "FILLET"},  {"REG", "REGION"}, {"TB", "TABLE"},    {"B", "BLOCK"},
                       {"ED", "DDEDIT"},   {"CHA", "CHAMFER"}, {"MS", "MSPACE"},  {"D", "DIMSTYLE"}, {"DS", "DSETTINGS"}, {"Z", "ZOOM"},   {"RR", "RENDER"},
                       {"SU", "SUBTRACT"}, {"W", "WBLOCK"},    {"PS", "PSPACE"},  {"ORBIT", "3DORBIT"}, {"DDI", "DIMDIAMETER"}, {"XR", "XREF"}};
const size_t kN = sizeof(kPairs) / sizeof(kPairs[0]);
const size_t kEarlier = 6 + 19;  // the core six and the nineteen drafting aliases that were shipped before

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
  ok(t.Load(FullShippedPgpText()) == 0, "the shipped text loads without a bad line");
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
  ok(t.Resolve("L") == "LINE" && t.Resolve("A") == "ARC" && t.Resolve("UN") == "UNITS" && t.Resolve("DLI") == "DIMLINEAR" && t.Resolve("XB") == "XBIND" && t.Size() == kEarlier + kN,
     "the earlier twenty-five and these twenty, no more");
  // The file text has exactly this line.
  const std::string saved = t.Save();
  ok(("\n" + saved).find("\n" + al + ", *" + cmd + "\n") != std::string::npos, "the saved file has the line 'ALIAS, *COMMAND'");
  AliasTable back;
  ok(back.Load(saved) == 0 && back.Resolve(al) == cmd && back.Save() == saved, "the saved file reads back to the same table");
  // The alias editor and a user file override it, and removing it returns the word itself.
  AliasTable u;
  u.Load(FullShippedPgpText());
  ok(u.Set(Lower(al), "USERCMD") && u.Resolve(al) == "USERCMD" && u.Size() == t.Size(), "the editor replaces the command");
  AliasTable f;
  f.Load(FullShippedPgpText());
  ok(f.Load(al + ", *FROMFILE\n") == 0 && f.Resolve(al) == "FROMFILE", "a later line of a user file wins");
  // A user file may space and comment its lines; lines that are not valid are counted and define nothing.
  AliasTable g;
  g.Load(FullShippedPgpText());
  const size_t n = g.Size();
  ok(g.Load("  " + Lower(al) + " ,  * fromfile  ; a comment, with *stars\n\n   \n; only a comment\n") == 0 && g.Resolve(al) == "FROMFILE" && g.Size() == n, "spaces and comments in a user line are read");
  ok(g.Load("junk without comma\nXX, NOSTAR\n, *EMPTYALIAS\nYY, *\nA B, *SPACED\nZZ, *TWO WORDS\n") == 6 && g.Size() == n && g.Resolve(al) == "FROMFILE" && !g.Has("XX") && !g.Has("YY") && !g.Has("ZZ"),
     "six invalid lines are counted and define nothing, and the line after each is still read");
  ok(g.Load("bad line\n" + al + ", *AFTERBAD\n") == 1 && g.Resolve(al) == "AFTERBAD", "a valid line after an invalid one is read");
  ok(!g.Set("", cmd) && !g.Set(al, "") && !g.Set(al + ",", cmd) && !g.Set(al + ";", cmd) && !g.Set(al + " x", cmd) && !g.Set(al, "A B") && !g.Set(al, "*" + cmd) && !g.Set(al, cmd + ";") && g.Resolve(al) == "AFTERBAD" && g.Size() == n,
     "the editor refuses an empty, spaced, comma, semicolon or star name and changes nothing");
  ok(g.Set(al, cmd) && g.Resolve(al) == cmd && !g.Set("", "") && !g.Set(al, ""), "the editor accepts a good pair, and refuses when only one part is bad");
  ok(!g.Remove("NOSUCHALIAS") && g.Size() == n, "removing an alias that is not there changes nothing");
  AliasTable e;
  e.Load(FullShippedPgpText());
  ok(e.Load("; no line break at the end\n" + al + ", *LASTLINE") == 0 && e.Resolve(al) == "LASTLINE", "a last line without a line break is read");
  ok(e.Load("\t" + al + "\t,\t*\tTABBED\t\n") == 0 && e.Resolve(al) == "TABBED" && e.Load(al + ",*NOBLANK\r\n") == 0 && e.Resolve(al) == "NOBLANK", "tabs and a carriage return round a line are blanks");
  AliasTable r;
  r.Load(FullShippedPgpText());
  ok(r.Remove(al) && !r.Has(al) && r.Resolve(al) == al && r.Resolve(cmd) == cmd && !r.Remove(al) && r.Size() == kEarlier + kN - 1, "removed, the word is itself again and the others stay");
  // The earlier shipped text and the core list alone do not know this alias: the list is separate and added by FullShippedPgpText.
  AliasTable prev;
  prev.Load(ShippedPgpText());
  ok(!prev.Has(al) && prev.Resolve(al) == al && prev.Size() == kEarlier, "the earlier shipped text does not define it");
  AliasTable core;
  core.Load(DefaultPgpText());
  ok(!core.Has(al) && core.Resolve(al) == al, "the core list alone does not define it");
}

#define SQ16_ALIAS_TEST(Name, Index) \
  D8_EXTRA_TEST(Name) { CheckPair(kPairs[Index]); }

// D8-AUTOCAD-CENSUS-0047 G -> GROUP
SQ16_ALIAS_TEST(Sq16AliasG, 0)
// D8-AUTOCAD-CENSUS-0100 RO -> ROTATE
SQ16_ALIAS_TEST(Sq16AliasRo, 1)
// D8-AUTOCAD-CENSUS-0066 LTS -> LTSCALE
SQ16_ALIAS_TEST(Sq16AliasLts, 2)
// D8-AUTOCAD-CENSUS-0045 F -> FILLET
SQ16_ALIAS_TEST(Sq16AliasF, 3)
// D8-AUTOCAD-CENSUS-0097 REG -> REGION
SQ16_ALIAS_TEST(Sq16AliasReg, 4)
// D8-AUTOCAD-CENSUS-0114 TB -> TABLE
SQ16_ALIAS_TEST(Sq16AliasTb, 5)
// D8-AUTOCAD-CENSUS-0016 B -> BLOCK
SQ16_ALIAS_TEST(Sq16AliasB, 6)
// D8-AUTOCAD-CENSUS-0041 ED -> DDEDIT
SQ16_ALIAS_TEST(Sq16AliasEd, 7)
// D8-AUTOCAD-CENSUS-0020 CHA -> CHAMFER
SQ16_ALIAS_TEST(Sq16AliasCha, 8)
// D8-AUTOCAD-CENSUS-0073 MS -> MSPACE
SQ16_ALIAS_TEST(Sq16AliasMs, 9)
// D8-AUTOCAD-CENSUS-0023 D -> DIMSTYLE
SQ16_ALIAS_TEST(Sq16AliasD, 10)
// D8-AUTOCAD-CENSUS-0039 DS -> DSETTINGS
SQ16_ALIAS_TEST(Sq16AliasDs, 11)
// D8-AUTOCAD-CENSUS-0131 Z -> ZOOM
SQ16_ALIAS_TEST(Sq16AliasZ, 12)
// D8-AUTOCAD-CENSUS-0101 RR -> RENDER
SQ16_ALIAS_TEST(Sq16AliasRr, 13)
// D8-AUTOCAD-CENSUS-0112 SU -> SUBTRACT
SQ16_ALIAS_TEST(Sq16AliasSu, 14)
// D8-AUTOCAD-CENSUS-0124 W -> WBLOCK
SQ16_ALIAS_TEST(Sq16AliasW, 15)
// D8-AUTOCAD-CENSUS-0090 PS -> PSPACE
SQ16_ALIAS_TEST(Sq16AliasPs, 16)
// D8-AUTOCAD-CENSUS-0078 ORBIT -> 3DORBIT
SQ16_ALIAS_TEST(Sq16AliasOrbit, 17)
// D8-AUTOCAD-CENSUS-0029 DDI -> DIMDIAMETER
SQ16_ALIAS_TEST(Sq16AliasDdi, 18)
// D8-AUTOCAD-CENSUS-0130 XR -> XREF
SQ16_ALIAS_TEST(Sq16AliasXr, 19)

}  // namespace
