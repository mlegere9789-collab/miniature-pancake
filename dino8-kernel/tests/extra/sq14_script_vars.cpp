// SQ14 script squad, the system-variable functions getvar and setvar of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this
// binary). One test per Parity Register row. The host holds a small table of variables of every native type (integer, real, string, point) and applies its own
// type, range and read-only rules; the rows are narrowed to what the runtime does with the host's answers (see each row). Expected values are worked out from
// the definitions of the AutoLISP data types, never from a run of the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

#include <map>

namespace {

using namespace sq12;
using dino8::lisp::DxfItem;

DxfItem MkInt(long long v) { DxfItem d; d.k = DxfItem::K::Int; d.i = v; d.x = static_cast<double>(v); return d; }
DxfItem MkReal(double v) { DxfItem d; d.k = DxfItem::K::Real; d.x = v; return d; }
DxfItem MkStr(const std::string& s) { DxfItem d; d.k = DxfItem::K::Str; d.s = s; return d; }
DxfItem MkPt(double x, double y, double z) { DxfItem d; d.k = DxfItem::K::Point; d.x = x; d.y = y; d.z = z; return d; }

struct VarHost {
  Interp in;
  std::map<std::string, DxfItem> vars;
  std::vector<std::string> asked;            // the names the host was asked for, as given to it
  std::string last_set_name;
  DxfItem last_set_value;
  int sets = 0;
  VarHost() {
    vars["FILLETRAD"] = MkReal(0.25);
    vars["ORTHOMODE"] = MkInt(1);
    vars["ZEROINT"] = MkInt(0);
    vars["ZEROREAL"] = MkReal(0.0);
    vars["CLAYER"] = MkStr("Walls");
    vars["EXTMAX"] = MkPt(10, 20, 30);
    vars["USERI1"] = MkInt(7);
    vars["DWGNAME"] = MkStr("plan.dwg");   // read-only for the host
    in.host.getvar = [this](const std::string& name, DxfItem& out) {
      asked.push_back(name);
      auto it = vars.find(name);
      if (it == vars.end()) return false;
      out = it->second;
      return true;
    };
    in.host.setvar = [this](const std::string& name, const DxfItem& v) -> std::string {
      auto it = vars.find(name);
      if (it == vars.end()) return "unknown system variable";
      if (name == "DWGNAME") return "the variable is read-only";
      if (name == "ORTHOMODE" && (v.k != DxfItem::K::Int || v.i < 0 || v.i > 1)) return "ORTHOMODE needs 0 or 1";
      ++sets;
      last_set_name = name;
      last_set_value = v;
      it->second = v;
      return "";
    };
  }
};

// D8-AUTOCAD-LISP-0191: "(getvar name) returns the current value of the named system variable with its native type (integer, real, string or point list),
// and nil when no system variable has that name."
// Clauses: an integer variable comes back as an INTEGER (also 0), a real one as a REAL (also 0.0), a string one as a string, a point one as a list of three
// reals; the name may be a string in any case or a quoted symbol, and reaches the host in upper case; an unknown name, the empty name and a name that only
// differs by an extra letter give nil; the value is read at the time of the call (a change made by the host shows up); a host without variables answers nil;
// a number, nil or list as the name, no argument and two arguments are refused.
// Oracle: the AutoLISP data-type definitions; the values are chosen by the test.
D8_EXTRA_TEST(Sq14ScriptLisp0191Getvar) {
  VarHost h;
  Interp& in = h.in;
  const char* row = "LISP-0191 getvar";
  ExpectReal(in, row, "(getvar \"FILLETRAD\")", 0.25, 0);
  ExpectInt(in, row, "(getvar \"ORTHOMODE\")", 1);
  ExpectInt(in, row, "(getvar \"ZEROINT\")", 0);
  ExpectReal(in, row, "(getvar \"ZEROREAL\")", 0.0, 0);
  ExpectStr(in, row, "(getvar \"CLAYER\")", "Walls");
  ExpectPrinted(in, row, "(getvar \"EXTMAX\")", "(10.0 20.0 30.0)");
  ExpectReal(in, row, "(car (getvar \"EXTMAX\"))", 10.0, 0);
  ExpectReal(in, row, "(caddr (getvar \"EXTMAX\"))", 30.0, 0);
  // the name: any case, a quoted symbol; the host sees upper case
  h.asked.clear();
  ExpectReal(in, row, "(getvar \"filletrad\")", 0.25, 0);
  ExpectReal(in, row, "(getvar \"FilletRad\")", 0.25, 0);
  ExpectReal(in, row, "(getvar 'filletrad)", 0.25, 0);
  ExpectInt(in, row, "(getvar 'ORTHOMODE)", 1);
  d8test::Check(h.asked.size() == 4 && h.asked[0] == "FILLETRAD" && h.asked[1] == "FILLETRAD" && h.asked[2] == "FILLETRAD" && h.asked[3] == "ORTHOMODE",
                "LISP-0191: the host is asked with the upper-case name");
  // unknown names
  ExpectNil(in, row, "(getvar \"NOSUCHVAR\")");
  ExpectNil(in, row, "(getvar \"\")");
  ExpectNil(in, row, "(getvar \"FILLETRADX\")");
  ExpectNil(in, row, "(getvar \"FILLETRA\")");
  ExpectNil(in, row, "(getvar 'nosuchvar)");
  // read at call time
  h.vars["FILLETRAD"] = MkReal(1.5);
  ExpectReal(in, row, "(getvar \"FILLETRAD\")", 1.5, 0);
  h.vars["ORTHOMODE"] = MkInt(0);
  ExpectInt(in, row, "(getvar \"ORTHOMODE\")", 0);
  // usable in arithmetic: the integer stays an integer
  ExpectInt(in, row, "(+ (getvar \"USERI1\") 3)", 10);
  // refused arguments
  ExpectError(in, row, "(getvar 5)");
  ExpectError(in, row, "(getvar nil)");
  ExpectError(in, row, "(getvar '(\"FILLETRAD\"))");
  ExpectError(in, row, "(getvar)");
  ExpectError(in, row, "(getvar \"FILLETRAD\" \"x\")");
  // a host without variables
  Interp bare;
  ExpectNil(bare, row, "(getvar \"FILLETRAD\")");
}

// D8-AUTOCAD-LISP-0273 (narrowed to what the runtime does with the host's rules; the enforcement of integer ranges and read-only variables is the host's job and
// the separate row D8-AUTOCAD-SPLIT-7609): "setvar passes the name and a value of any native type to the host's variable store and returns the value set; a
// refusal by the host (unknown, read-only or out-of-range variable) stops the program with an error that names the variable and gives the host's reason."
// Clauses: the value comes back exactly as given, with its type (integer stays integer, real stays real, a string and a point list likewise); the host
// receives the upper-case name and the value as an integer / real / string / point of the right kind (a two-number list as a point with Z 0); the host's stored
// value is the new one when the call succeeds and unchanged when it refuses; a refusal is an error whose text has the upper-case name and the host's reason;
// a quoted symbol is accepted as the name; nil, a list that is no point and a string-list mix as the value, a number as the name, a wrong count, and a host
// with no variable store are refused.
// Oracle: the AutoLISP data-type definitions; values chosen by the test.
D8_EXTRA_TEST(Sq14ScriptLisp0273Setvar) {
  VarHost h;
  Interp& in = h.in;
  const char* row = "LISP-0273 setvar";
  ExpectReal(in, row, "(setvar \"FILLETRAD\" 0.75)", 0.75, 0);
  d8test::Check(h.sets == 1 && h.last_set_name == "FILLETRAD" && h.last_set_value.k == DxfItem::K::Real && h.last_set_value.x == 0.75, "LISP-0273: the host got the real 0.75 under FILLETRAD");
  ExpectReal(in, row, "(getvar \"FILLETRAD\")", 0.75, 0);
  ExpectInt(in, row, "(setvar \"orthomode\" 0)", 0);
  d8test::Check(h.last_set_name == "ORTHOMODE" && h.last_set_value.k == DxfItem::K::Int && h.last_set_value.i == 0, "LISP-0273: the host got the integer 0 under the upper-case name");
  ExpectInt(in, row, "(getvar \"ORTHOMODE\")", 0);
  ExpectInt(in, row, "(setvar 'USERI1 -42)", -42);
  d8test::Check(h.last_set_value.k == DxfItem::K::Int && h.last_set_value.i == -42, "LISP-0273: a symbol name, integer -42");
  ExpectStr(in, row, "(setvar \"CLAYER\" \"Doors\")", "Doors");
  d8test::Check(h.last_set_value.k == DxfItem::K::Str && h.last_set_value.s == "Doors", "LISP-0273: the host got the string Doors");
  ExpectPrinted(in, row, "(setvar \"EXTMAX\" '(1.5 2.5 3.5))", "(1.5 2.5 3.5)");
  d8test::Check(h.last_set_value.k == DxfItem::K::Point && h.last_set_value.x == 1.5 && h.last_set_value.y == 2.5 && h.last_set_value.z == 3.5, "LISP-0273: the host got the point (1.5 2.5 3.5)");
  ExpectPrinted(in, row, "(getvar \"EXTMAX\")", "(1.5 2.5 3.5)");
  ExpectPrinted(in, row, "(setvar \"EXTMAX\" '(4 5))", "(4 5)");
  d8test::Check(h.last_set_value.k == DxfItem::K::Point && h.last_set_value.x == 4 && h.last_set_value.y == 5 && h.last_set_value.z == 0, "LISP-0273: a two-number list is a point with Z 0");
  ExpectPrinted(in, row, "(getvar \"EXTMAX\")", "(4.0 5.0 0.0)");
  // the value returned keeps its type: an integer given for a real variable is returned as the integer
  ExpectInt(in, row, "(setvar \"FILLETRAD\" 2)", 2);
  // refusals: the host's store is unchanged and the error names the variable and the reason
  const int before = h.sets;
  ExpectErrorHas(in, row, "(setvar \"DWGNAME\" \"x.dwg\")", "setvar DWGNAME");
  ExpectErrorHas(in, row, "(setvar \"DWGNAME\" \"x.dwg\")", "read-only");
  ExpectErrorHas(in, row, "(setvar \"ORTHOMODE\" 7)", "ORTHOMODE needs 0 or 1");
  ExpectErrorHas(in, row, "(setvar 'nosuchvar 1)", "setvar NOSUCHVAR");
  ExpectErrorHas(in, row, "(setvar \"nosuchvar\" 1)", "unknown system variable");
  d8test::Check(h.sets == before, "LISP-0273: refused calls stored nothing");
  ExpectStr(in, row, "(getvar \"DWGNAME\")", "plan.dwg");
  ExpectInt(in, row, "(getvar \"ORTHOMODE\")", 0);
  // refused arguments
  ExpectError(in, row, "(setvar \"FILLETRAD\" nil)");
  ExpectError(in, row, "(setvar \"FILLETRAD\" '(1))");
  ExpectError(in, row, "(setvar \"FILLETRAD\" '(1 \"a\"))");
  ExpectError(in, row, "(setvar \"FILLETRAD\" '(1 2 3 4))");
  ExpectError(in, row, "(setvar 5 1)");
  ExpectError(in, row, "(setvar nil 1)");
  ExpectError(in, row, "(setvar \"FILLETRAD\")");
  ExpectError(in, row, "(setvar)");
  ExpectError(in, row, "(setvar \"FILLETRAD\" 1 2)");
  Interp bare;
  ExpectError(bare, row, "(setvar \"FILLETRAD\" 1)");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
