// SQ14 script squad, the symbol-table functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary): tblnext, tblsearch and
// tblobjname. One test per Parity Register row. The host holds a LAYER table of four entries (0, Walls, Doors, Furniture) and a BLOCK table of two entries (one
// of them also called "0"), each with a negative entity name; it answers 1 = found, 0 = past the end, -1 = no such table, as the host contract says. Expected
// values are worked out from the definition of an ordered table with a read position, never from a run of the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

namespace {

using namespace sq12;
using dino8::lisp::DxfItem;

DxfItem S(int code, const std::string& v) { DxfItem d; d.code = code; d.k = DxfItem::K::Str; d.s = v; return d; }
DxfItem I(int code, long long v) { DxfItem d; d.code = code; d.k = DxfItem::K::Int; d.i = v; return d; }

struct Entry { long long id; std::string type, name; int flags; };

struct Tables {
  Interp in;
  std::vector<Entry> layers{{-101, "LAYER", "0", 0}, {-102, "LAYER", "Walls", 4}, {-103, "LAYER", "Doors", 0}, {-104, "LAYER", "Furniture", 1}};
  std::vector<Entry> blocks{{-201, "BLOCK", "0", 0}, {-202, "BLOCK", "Door Swing", 0}};
  Tables() {
    in.host.tbl_at = [this](const std::string& table, int index, std::vector<DxfItem>& out, long long& id) {
      const std::vector<Entry>* t = table == "LAYER" ? &layers : table == "BLOCK" ? &blocks : nullptr;
      if (!t) return -1;
      if (index < 0 || index >= static_cast<int>(t->size())) return 0;
      const Entry& e = (*t)[static_cast<size_t>(index)];
      out = {S(0, e.type), S(2, e.name), I(70, e.flags)};
      id = e.id;
      return 1;
    };
    in.host.ent_get = [this](long long eid, std::vector<DxfItem>& out) {
      for (const std::vector<Entry>* t : {&layers, &blocks})
        for (const Entry& e : *t)
          if (e.id == eid) { out = {I(-1, e.id), S(0, e.type), S(2, e.name), I(70, e.flags)}; return true; }
      return false;
    };
  }
};

std::string Rec(const Entry& e) { return "((0 . \"" + e.type + "\") (2 . \"" + e.name + "\") (70 . " + std::to_string(e.flags) + "))"; }

// D8-AUTOCAD-LISP-0294 (narrowed to the tables the host provides, here LAYER and BLOCK; the other seven tables are the separate row D8-AUTOCAD-SPLIT-7607):
// "tblnext iterates over the entries of a symbol table, returning each entry as a DXF-style association list and nil once the end is reached, with an optional
// rewind flag."
// Clauses: the first call gives the first entry as the list (0 . type) (2 . name) (70 . flags) with the group values of the host; each further call gives the
// next entry in table order; after the last entry the answer is nil, and stays nil on further calls; a rewind flag that is non-nil (T, 1) starts again at the
// first entry and gives it; a nil rewind flag or none continues; each table has its own read position (stepping LAYER does not move BLOCK); the table name
// is not case-sensitive; an unknown table, a non-string table, no argument and three arguments are refused.
// Oracle: the order and content of the host's entries (written in the Tables fixture above); the iteration discipline from the definition.
D8_EXTRA_TEST(Sq14ScriptLisp0294Tblnext) {
  Tables t;
  const char* row = "LISP-0294 tblnext";
  ExpectPrinted(t.in, row, "(tblnext \"LAYER\" T)", Rec(t.layers[0]));
  ExpectPrinted(t.in, row, "(tblnext \"LAYER\")", Rec(t.layers[1]));
  ExpectPrinted(t.in, row, "(tblnext \"LAYER\" nil)", Rec(t.layers[2]));
  ExpectPrinted(t.in, row, "(tblnext \"LAYER\")", Rec(t.layers[3]));
  ExpectNil(t.in, row, "(tblnext \"LAYER\")");
  ExpectNil(t.in, row, "(tblnext \"LAYER\")");
  ExpectNil(t.in, row, "(tblnext \"LAYER\" nil)");
  // rewind
  ExpectPrinted(t.in, row, "(tblnext \"LAYER\" T)", Rec(t.layers[0]));
  ExpectPrinted(t.in, row, "(tblnext \"LAYER\" 1)", Rec(t.layers[0]));   // any non-nil flag
  ExpectPrinted(t.in, row, "(tblnext \"LAYER\")", Rec(t.layers[1]));
  // another table keeps its own position
  ExpectPrinted(t.in, row, "(tblnext \"BLOCK\")", Rec(t.blocks[0]));   // never read before: starts at the first entry
  ExpectPrinted(t.in, row, "(tblnext \"LAYER\")", Rec(t.layers[2]));
  ExpectPrinted(t.in, row, "(tblnext \"BLOCK\")", Rec(t.blocks[1]));
  ExpectNil(t.in, row, "(tblnext \"BLOCK\")");
  ExpectPrinted(t.in, row, "(tblnext \"LAYER\")", Rec(t.layers[3]));
  // names are not case-sensitive and share the position
  ExpectPrinted(t.in, row, "(tblnext \"layer\" T)", Rec(t.layers[0]));
  ExpectPrinted(t.in, row, "(tblnext \"Layer\")", Rec(t.layers[1]));
  ExpectPrinted(t.in, row, "(tblnext \"LAYER\")", Rec(t.layers[2]));
  // a full loop collects every entry once
  ExpectPrinted(t.in, row, "(progn (setq acc nil e (tblnext \"LAYER\" T)) (while e (setq acc (cons (cdr (assoc 2 e)) acc) e (tblnext \"LAYER\"))) (reverse acc))",
                "(\"0\" \"Walls\" \"Doors\" \"Furniture\")");
  // refused
  ExpectError(t.in, row, "(tblnext \"NOSUCH\")");
  ExpectError(t.in, row, "(tblnext 5)");
  ExpectError(t.in, row, "(tblnext)");
  ExpectError(t.in, row, "(tblnext \"LAYER\" T T)");
  // an empty table answers nil at once
  t.layers.clear();
  ExpectNil(t.in, row, "(tblnext \"LAYER\" T)");
  // no host tables: refused
  Interp bare;
  ExpectError(bare, row, "(tblnext \"LAYER\")");
}

// D8-AUTOCAD-LISP-0296 (narrowed like 0294): "tblsearch looks up a named entry in a symbol table without case sensitivity and returns its DXF-style list or nil,
// with an optional flag that sets the tblnext counter to continue after the found entry."
// Clauses: an exact name gives the entry's list; an upper-case, lower-case or mixed spelling gives the same entry; a name that is not in the table, a name that
// is only in another table, a prefix or an extension of a real name, and the empty name give nil; the table is selected by the first argument (the name 0 in
// LAYER and in BLOCK are different entries); the flag T makes the next (tblnext table) give the entry after the found one (the last entry gives nil next); no
// flag or nil leaves the tblnext position alone (a position set before by tblnext stays); a refused or failed search does not move the position either; an
// unknown table, a non-string table or name, and wrong argument counts are refused.
// Oracle: the order and content of the host's entries; the position rule from the definition.
D8_EXTRA_TEST(Sq14ScriptLisp0296Tblsearch) {
  Tables t;
  const char* row = "LISP-0296 tblsearch";
  ExpectPrinted(t.in, row, "(tblsearch \"LAYER\" \"Walls\")", Rec(t.layers[1]));
  ExpectPrinted(t.in, row, "(tblsearch \"LAYER\" \"WALLS\")", Rec(t.layers[1]));
  ExpectPrinted(t.in, row, "(tblsearch \"LAYER\" \"walls\")", Rec(t.layers[1]));
  ExpectPrinted(t.in, row, "(tblsearch \"layer\" \"wAlLs\")", Rec(t.layers[1]));
  ExpectPrinted(t.in, row, "(tblsearch \"LAYER\" \"0\")", Rec(t.layers[0]));
  ExpectPrinted(t.in, row, "(tblsearch \"LAYER\" \"Furniture\")", Rec(t.layers[3]));
  ExpectPrinted(t.in, row, "(tblsearch \"BLOCK\" \"0\")", Rec(t.blocks[0]));
  ExpectPrinted(t.in, row, "(tblsearch \"BLOCK\" \"door swing\")", Rec(t.blocks[1]));
  ExpectNil(t.in, row, "(tblsearch \"LAYER\" \"nolayer\")");
  ExpectNil(t.in, row, "(tblsearch \"LAYER\" \"Door Swing\")");   // a block name, not a layer
  ExpectNil(t.in, row, "(tblsearch \"BLOCK\" \"Walls\")");
  ExpectNil(t.in, row, "(tblsearch \"LAYER\" \"Wall\")");
  ExpectNil(t.in, row, "(tblsearch \"LAYER\" \"Walls2\")");
  ExpectNil(t.in, row, "(tblsearch \"LAYER\" \"\")");
  // the position: no flag
  ExpectPrinted(t.in, row, "(tblnext \"LAYER\" T)", Rec(t.layers[0]));
  Run(t.in, "(tblsearch \"LAYER\" \"Doors\")");
  ExpectPrinted(t.in, row, "(tblnext \"LAYER\")", Rec(t.layers[1]));   // continues from the earlier position, not after Doors
  Run(t.in, "(tblsearch \"LAYER\" \"Doors\" nil)");
  ExpectPrinted(t.in, row, "(tblnext \"LAYER\")", Rec(t.layers[2]));
  Run(t.in, "(tblsearch \"LAYER\" \"nolayer\" T)");   // not found: no move
  ExpectPrinted(t.in, row, "(tblnext \"LAYER\")", Rec(t.layers[3]));
  // the position: flag set
  Run(t.in, "(tblsearch \"LAYER\" \"Walls\" T)");
  ExpectPrinted(t.in, row, "(tblnext \"LAYER\")", Rec(t.layers[2]));   // the entry after Walls
  ExpectPrinted(t.in, row, "(tblnext \"LAYER\")", Rec(t.layers[3]));
  Run(t.in, "(tblsearch \"LAYER\" \"furniture\" 1)");
  ExpectNil(t.in, row, "(tblnext \"LAYER\")");   // after the last entry
  Run(t.in, "(tblsearch \"LAYER\" \"0\" T)");
  ExpectPrinted(t.in, row, "(tblnext \"LAYER\")", Rec(t.layers[1]));   // after the first entry
  // other tables are not moved
  Run(t.in, "(tblnext \"BLOCK\" T)");
  Run(t.in, "(tblsearch \"LAYER\" \"Doors\" T)");
  ExpectPrinted(t.in, row, "(tblnext \"BLOCK\")", Rec(t.blocks[1]));
  // refused
  ExpectError(t.in, row, "(tblsearch \"NOSUCH\" \"0\")");
  ExpectError(t.in, row, "(tblsearch 5 \"0\")");
  ExpectError(t.in, row, "(tblsearch \"LAYER\" 5)");
  ExpectError(t.in, row, "(tblsearch \"LAYER\")");
  ExpectError(t.in, row, "(tblsearch)");
  ExpectError(t.in, row, "(tblsearch \"LAYER\" \"0\" T T)");
  Interp bare;
  ExpectError(bare, row, "(tblsearch \"LAYER\" \"0\")");
}

// D8-AUTOCAD-LISP-0295 (narrowed like 0294): "tblobjname returns the entity name of a named symbol-table entry (case-insensitive), usable with entget and entmod,
// or nil when absent."
// Clauses: an existing entry gives its entity name (an integer, the host's name for it: -101 for layer 0, -102 for Walls, -201 for the block 0); the spelling of
// the name may use any case; the table selects the entry (0 in LAYER and in BLOCK have different names); an absent name, a name from the other table, a prefix
// of a name and the empty name give nil; the answer, given to entget, gives the entry's list back (group 2 is the name), and entmod receives the same name in
// its -1 group; an unknown table, non-string arguments and wrong counts are refused.
// Oracle: the entity names written in the Tables fixture above; entget of that name returns the host's list for it.
D8_EXTRA_TEST(Sq14ScriptLisp0295Tblobjname) {
  Tables t;
  const char* row = "LISP-0295 tblobjname";
  ExpectInt(t.in, row, "(tblobjname \"LAYER\" \"0\")", -101);
  ExpectInt(t.in, row, "(tblobjname \"LAYER\" \"Walls\")", -102);
  ExpectInt(t.in, row, "(tblobjname \"LAYER\" \"WALLS\")", -102);
  ExpectInt(t.in, row, "(tblobjname \"layer\" \"walls\")", -102);
  ExpectInt(t.in, row, "(tblobjname \"LAYER\" \"Doors\")", -103);
  ExpectInt(t.in, row, "(tblobjname \"LAYER\" \"fUrNiTuRe\")", -104);
  ExpectInt(t.in, row, "(tblobjname \"BLOCK\" \"0\")", -201);
  ExpectInt(t.in, row, "(tblobjname \"BLOCK\" \"DOOR SWING\")", -202);
  ExpectNil(t.in, row, "(tblobjname \"LAYER\" \"nolayer\")");
  ExpectNil(t.in, row, "(tblobjname \"LAYER\" \"Door Swing\")");
  ExpectNil(t.in, row, "(tblobjname \"BLOCK\" \"Doors\")");
  ExpectNil(t.in, row, "(tblobjname \"LAYER\" \"Wall\")");
  ExpectNil(t.in, row, "(tblobjname \"LAYER\" \"\")");
  // usable with entget
  ExpectPrinted(t.in, row, "(cdr (assoc 2 (entget (tblobjname \"LAYER\" \"Walls\"))))", "\"Walls\"");
  ExpectPrinted(t.in, row, "(cdr (assoc 70 (entget (tblobjname \"layer\" \"walls\"))))", "4");
  ExpectPrinted(t.in, row, "(cdr (assoc -1 (entget (tblobjname \"BLOCK\" \"0\"))))", "-201");
  // and with entmod: the entity name goes into the -1 group the host receives
  long long got = 0;
  t.in.host.ent_mod = [&got](long long id, const std::vector<DxfItem>&) { got = id; return std::string(); };
  Run(t.in, "(setq ed (entget (tblobjname \"LAYER\" \"Doors\")))");
  Run(t.in, "(entmod (subst (cons 70 5) (assoc 70 ed) ed))");
  d8test::Check(got == -103, "LISP-0295: entmod received the entity name -103 of the layer Doors");
  // refused
  ExpectError(t.in, row, "(tblobjname \"NOSUCH\" \"0\")");
  ExpectError(t.in, row, "(tblobjname 5 \"0\")");
  ExpectError(t.in, row, "(tblobjname \"LAYER\" 5)");
  ExpectError(t.in, row, "(tblobjname \"LAYER\")");
  ExpectError(t.in, row, "(tblobjname)");
  ExpectError(t.in, row, "(tblobjname \"LAYER\" \"0\" T)");
  Interp bare;
  ExpectError(bare, row, "(tblobjname \"LAYER\" \"0\")");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
