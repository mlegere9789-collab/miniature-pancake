// SQ14 script squad, the selection-set functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary): ssadd, ssdel,
// sslength and ssmemb. One test per Parity Register row. The host knows four drawing entities (names 10, 11, 12, 13); every other number is "no such entity".
// Expected values are worked out from the definitions of a selection set (an ordered set of entity names without repeats), never from a run of the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

namespace {

using namespace sq12;

// An interpreter whose host holds the entities 10..13 (ssget "X" returns them in that order).
struct SetsHost {
  Interp in;
  SetsHost() {
    in.host.ent_get = [](long long id, std::vector<dino8::lisp::DxfItem>& out) {
      if (id < 10 || id > 13) return false;
      out.clear();
      return true;
    };
    in.host.all_entities = []() { return std::vector<long long>{10, 11, 12, 13}; };
  }
};

// D8-AUTOCAD-LISP-0279: "ssadd, which creates an empty selection set when called without arguments, makes a new set from one entity name, or adds an entity to
// an existing set (modifying it in place) and returns the set or nil on failure."
// Clauses: (ssadd) gives an empty set (type PICKSET, length 0); (ssadd e) gives a new set holding just e, and a second call gives a different set (changing one
// does not change the other); (ssadd e ss) appends e to ss in place and returns that same set (a second variable bound to ss sees the change); the members keep
// the order of insertion; adding a member again leaves the set as it was; a name that is no entity (not in the database, or a negative number as a symbol-table
// record has) gives nil and leaves the set as it was; a non-integer name, a second argument that is not a selection set (a plain list, a number, nil) and
// three arguments are refused.
// Oracle: set definition; the entity names are 10, 11, 12 (known to the host) and 99 (unknown).
D8_EXTRA_TEST(Sq14ScriptLisp0279Ssadd) {
  SetsHost h;
  Interp& in = h.in;
  const char* row = "LISP-0279 ssadd";
  Run(in, "(setq ss (ssadd))");
  ExpectPrinted(in, row, "(type ss)", "PICKSET");
  ExpectInt(in, row, "(sslength ss)", 0);
  ExpectPrinted(in, row, "(type (ssadd 10))", "PICKSET");
  Run(in, "(setq a (ssadd 10))");
  Run(in, "(setq b (ssadd 10))");
  ExpectInt(in, row, "(sslength a)", 1);
  ExpectInt(in, row, "(ssname a 0)", 10);
  Run(in, "(ssadd 11 a)");
  ExpectInt(in, row, "(sslength a)", 2);
  ExpectInt(in, row, "(sslength b)", 1);   // a new set each time
  // in place, order of insertion, same set returned
  Run(in, "(ssadd 12 ss)");
  Run(in, "(ssadd 11 ss)");
  Run(in, "(setq alias ss)");
  Run(in, "(ssadd 10 ss)");
  ExpectInt(in, row, "(sslength ss)", 3);
  ExpectInt(in, row, "(sslength alias)", 3);   // the alias is the same object: modified in place
  ExpectInt(in, row, "(ssname ss 0)", 12);
  ExpectInt(in, row, "(ssname ss 1)", 11);
  ExpectInt(in, row, "(ssname ss 2)", 10);
  ExpectInt(in, row, "(sslength (ssadd 13 ss))", 4);   // the returned value is the set itself, now with 4 members
  ExpectInt(in, row, "(ssname ss 3)", 13);
  ExpectPrinted(in, row, "(type (ssadd 12 ss))", "PICKSET");
  // a repeated member
  ExpectInt(in, row, "(sslength (ssadd 12 ss))", 4);
  ExpectInt(in, row, "(sslength ss)", 4);
  ExpectInt(in, row, "(ssname ss 0)", 12);
  // not an entity
  ExpectNil(in, row, "(ssadd 99 ss)");
  ExpectInt(in, row, "(sslength ss)", 4);
  ExpectNil(in, row, "(ssadd 99)");
  ExpectNil(in, row, "(ssadd -5)");
  ExpectNil(in, row, "(ssadd -5 ss)");
  ExpectNil(in, row, "(ssadd 9)");     // just below the known range
  ExpectNil(in, row, "(ssadd 14)");    // just above it
  ExpectInt(in, row, "(sslength ss)", 4);
  // refused arguments
  ExpectError(in, row, "(ssadd \"10\")");
  ExpectError(in, row, "(ssadd 1.5)");
  ExpectError(in, row, "(ssadd 'e)");
  ExpectErrorHas(in, row, "(ssadd 10 '(11))", "(11)");   // the refusal shows the offending second argument, not the first
  ExpectErrorHas(in, row, "(ssadd 10 '(11))", "in ssadd");
  ExpectError(in, row, "(ssadd 10 5)");
  ExpectError(in, row, "(ssadd 10 nil)");
  ExpectError(in, row, "(ssadd 10 ss ss)");
  ExpectInt(in, row, "(sslength ss)", 4);
  // the first-call forms work without a host that knows entities
  Interp bare;
  ExpectInt(bare, row, "(sslength (ssadd 7))", 1);
  ExpectInt(bare, row, "(sslength (ssadd 7 (ssadd 8)))", 2);
  ExpectInt(bare, row, "(sslength (ssadd 0))", 1);   // 0 is a usable name, only negative numbers are symbol-table records
  ExpectNil(bare, row, "(ssadd -1)");
  ExpectNil(bare, row, "(ssadd -1 (ssadd 8))");
  // the set returned by ssadd is the set itself, not a copy
  Run(in, "(setq t2 (ssadd 10))");
  Run(in, "(setq r2 (ssadd 11 t2))");
  Run(in, "(ssdel 10 r2)");
  ExpectInt(in, row, "(sslength t2)", 1);
  ExpectInt(in, row, "(ssname t2 0)", 11);
}

// D8-AUTOCAD-LISP-0280: "ssdel, which removes an entity from a selection set in place and returns the set, or nil if the entity was not a member."
// Clauses: removing the first, a middle or the last member leaves the others in their order; the returned value is the same set object (an alias sees the
// change); a second removal of the same name gives nil and changes nothing; a name that was never in the set gives nil; the empty set gives nil; removing
// the last member leaves an empty set that is still a selection set (type PICKSET, length 0) and that can be filled again; a non-integer name, a second
// argument that is not a selection set and wrong argument counts are refused.
// Oracle: set definition; the sets are built from the names 10, 11, 12, 13 by the test.
D8_EXTRA_TEST(Sq14ScriptLisp0280Ssdel) {
  SetsHost h;
  Interp& in = h.in;
  const char* row = "LISP-0280 ssdel";
  Run(in, "(setq ss (ssadd 10 (ssadd 11 (ssadd 12 (ssadd 13)))))");   // members 13 12 11 10 in that order
  ExpectInt(in, row, "(sslength ss)", 4);
  Run(in, "(setq alias ss)");
  ExpectInt(in, row, "(sslength (ssdel 12 ss))", 3);   // a middle member
  ExpectInt(in, row, "(sslength alias)", 3);
  ExpectInt(in, row, "(ssname ss 0)", 13);
  ExpectInt(in, row, "(ssname ss 1)", 11);
  ExpectInt(in, row, "(ssname ss 2)", 10);
  ExpectNil(in, row, "(ssname ss 3)");
  ExpectNil(in, row, "(ssdel 12 ss)");   // gone already
  ExpectInt(in, row, "(sslength ss)", 3);
  ExpectInt(in, row, "(sslength (ssdel 13 ss))", 2);   // the first
  ExpectInt(in, row, "(ssname ss 0)", 11);
  ExpectInt(in, row, "(sslength (ssdel 10 ss))", 1);   // the last
  ExpectInt(in, row, "(ssname ss 0)", 11);
  ExpectNil(in, row, "(ssdel 99 ss)");   // never in it
  ExpectNil(in, row, "(ssdel 10 ss)");
  ExpectInt(in, row, "(sslength ss)", 1);
  ExpectPrinted(in, row, "(type (ssdel 11 ss))", "PICKSET");   // the empty set is returned, not nil
  ExpectInt(in, row, "(sslength ss)", 0);
  ExpectNil(in, row, "(ssdel 11 ss)");   // nothing left to remove
  ExpectInt(in, row, "(sslength (ssadd 12 ss))", 1);   // and the emptied set can be filled again
  ExpectInt(in, row, "(ssname ss 0)", 12);
  // the set returned by ssdel is the set itself, not a copy
  Run(in, "(setq t1 (ssadd 10 (ssadd 11)))");   // members 11 10
  Run(in, "(setq r (ssdel 11 t1))");
  Run(in, "(ssadd 12 r)");
  ExpectInt(in, row, "(sslength t1)", 2);
  ExpectInt(in, row, "(ssname t1 0)", 10);
  ExpectInt(in, row, "(ssname t1 1)", 12);
  // the other set is untouched
  Run(in, "(setq other (ssadd 12))");
  Run(in, "(ssdel 12 ss)");
  ExpectInt(in, row, "(sslength other)", 1);
  // refused arguments
  ExpectError(in, row, "(ssdel \"12\" other)");
  ExpectError(in, row, "(ssdel 1.5 other)");
  ExpectErrorHas(in, row, "(ssdel 12 '(12))", "(12)");   // the refusal shows the offending second argument
  ExpectErrorHas(in, row, "(ssdel 12 '(12))", "in ssdel");
  ExpectError(in, row, "(ssdel 12 12)");
  ExpectError(in, row, "(ssdel 12 nil)");
  ExpectError(in, row, "(ssdel 12)");
  ExpectError(in, row, "(ssdel)");
  ExpectError(in, row, "(ssdel 12 other other)");
  ExpectInt(in, row, "(sslength other)", 1);
}

// D8-AUTOCAD-LISP-0282: "sslength, which returns the number of entities in a selection set as an integer."
// Clauses: the empty set gives 0; the count follows ssadd (1, 2, 3) and ssdel (back down) and does not count a repeated member twice; a set from (ssget "X")
// counts the host's four entities; the result is an integer; nil (no selection) counts as 0; a plain list, a number and a string are refused, as are no
// argument and two arguments.
// Oracle: counting the members the test put in (names 10..13); (ssget "X") holds the host's four entities.
D8_EXTRA_TEST(Sq14ScriptLisp0282Sslength) {
  SetsHost h;
  Interp& in = h.in;
  const char* row = "LISP-0282 sslength";
  Run(in, "(setq ss (ssadd))");
  ExpectInt(in, row, "(sslength ss)", 0);
  Run(in, "(ssadd 10 ss)");
  ExpectInt(in, row, "(sslength ss)", 1);
  Run(in, "(ssadd 11 ss)");
  ExpectInt(in, row, "(sslength ss)", 2);
  Run(in, "(ssadd 12 ss)");
  ExpectInt(in, row, "(sslength ss)", 3);
  Run(in, "(ssadd 12 ss)");
  ExpectInt(in, row, "(sslength ss)", 3);   // a repeated member is not counted twice
  Run(in, "(ssdel 10 ss)");
  ExpectInt(in, row, "(sslength ss)", 2);
  Run(in, "(ssdel 11 ss)");
  Run(in, "(ssdel 12 ss)");
  ExpectInt(in, row, "(sslength ss)", 0);
  ExpectInt(in, row, "(sslength (ssget \"X\"))", 4);
  ExpectInt(in, row, "(sslength (ssadd 13))", 1);
  ExpectInt(in, row, "(sslength nil)", 0);   // ssget answers nil when nothing is selected
  ExpectErrorHas(in, row, "(sslength '(1 2 3))", "(1 2 3)");   // the refusal shows the offending value
  ExpectErrorHas(in, row, "(sslength '(1 2 3))", "in sslength");
  ExpectErrorHas(in, row, "(sslength 5)", "lselsetp");
  ExpectErrorHas(in, row, "(sslength \"abc\")", "\"abc\"");   // a string is shown with its quotes
  ExpectError(in, row, "(sslength)");
  ExpectError(in, row, "(sslength ss ss)");
}

// D8-AUTOCAD-LISP-0283: "ssmemb, which tests membership of an entity in a selection set, returning the entity name if present and nil otherwise."
// Clauses: a member gives its own name (the integer); a non-member gives nil; the empty set and nil give nil; after ssdel the removed name is no longer a
// member and the others still are; after ssadd the new name is a member; a set from (ssget "X") holds all four host entities; a non-integer name, a plain
// list as the set, a number as the set and wrong argument counts are refused.
// Oracle: set definition; members chosen by the test.
D8_EXTRA_TEST(Sq14ScriptLisp0283Ssmemb) {
  SetsHost h;
  Interp& in = h.in;
  const char* row = "LISP-0283 ssmemb";
  Run(in, "(setq ss (ssadd 11 (ssadd 12)))");
  ExpectInt(in, row, "(ssmemb 12 ss)", 12);
  ExpectInt(in, row, "(ssmemb 11 ss)", 11);
  ExpectNil(in, row, "(ssmemb 10 ss)");
  ExpectNil(in, row, "(ssmemb 13 ss)");
  ExpectNil(in, row, "(ssmemb 99 ss)");
  ExpectNil(in, row, "(ssmemb 0 ss)");
  Run(in, "(ssadd 13 ss)");
  ExpectInt(in, row, "(ssmemb 13 ss)", 13);
  Run(in, "(ssdel 12 ss)");
  ExpectNil(in, row, "(ssmemb 12 ss)");
  ExpectInt(in, row, "(ssmemb 11 ss)", 11);
  ExpectNil(in, row, "(ssmemb 11 (ssadd))");
  ExpectNil(in, row, "(ssmemb 11 nil)");
  for (int e = 10; e <= 13; ++e) ExpectInt(in, row, "(ssmemb " + std::to_string(e) + " (ssget \"X\"))", e);
  ExpectNil(in, row, "(ssmemb 14 (ssget \"X\"))");
  ExpectError(in, row, "(ssmemb \"11\" ss)");
  ExpectError(in, row, "(ssmemb 1.5 ss)");
  ExpectErrorHas(in, row, "(ssmemb 11 '(11 12))", "(11 12)");
  ExpectErrorHas(in, row, "(ssmemb 11 '(11 12))", "in ssmemb");
  ExpectError(in, row, "(ssmemb 11 11)");
  ExpectError(in, row, "(ssmemb 11)");
  ExpectError(in, row, "(ssmemb)");
  ExpectError(in, row, "(ssmemb 11 ss ss)");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
