// SQ19 interop squad: the IFC import mapping table from IFC classes to categories (ifc_class_map.h).
//
// Row D8-REVIT-IFC-0019 (map IFC classes to categories through an import mapping table) -> Sq19InteropIfcClassMapParse, Sq19InteropIfcClassMapLookup
//
// ORACLE. The table text is typed out line by line and the category each (class, predefined type) must get is written next to the call, worked from the lookup
// rule of the header (exact class and type, then class, then the same for the IFC4 supertype, then the fallback). The subtype list is the one of the IFC4
// schema (ISO 16739-1): IfcWallStandardCase and IfcWallElementedCase are subtypes of IfcWall, IfcSlabStandardCase and IfcSlabElementedCase of IfcSlab, and
// the Column, Beam, Member, Plate, Door and Window StandardCase classes of their base class; IfcOpeningStandardCase is a subtype of IfcOpeningElement.
//
// Clauses:
//  m1 parse: tab separated lines, '#' comment lines and blank lines ignored, blanks around key and category trimmed, categories with inner blanks kept, CRLF,
//     keys compared without case, a "default" line sets the fallback category; each of: no tab, empty class, empty category, a class with a dash, a type after the dot
//     that is empty, the same key twice (also in another case), two defaults is refused with its line number and leaves the map as it was;
//  m2 lookup: a mapped class gives the chosen category (mapped = true); a class and type entry wins over the class entry; a type that has no entry falls back to
//     the class entry; an unmapped class gets the fallback ("Generic Models", or the table's default) with mapped = false; class and type are compared without case;
//  m3 special-case subtypes use their supertype's entries when they have none of their own (IfcWallStandardCase -> IfcWall, IfcOpeningStandardCase ->
//     IfcOpeningElement, ... all eleven), an entry of their own wins, the type entry of the supertype is used before the class entry of the supertype;
//     IfcSupertypeOf names exactly these eleven and gives "" for IfcWall, IfcStair and an empty name.
// ============================================================================================================================================
#include <string>

#include "dino8/kernel/ifc_class_map.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;

std::string Cat(const IfcClassMap& m, const std::string& cls, const std::string& type, bool* mapped = nullptr) { return IfcCategoryFor(m, cls, type, mapped); }

const char* kTable =
    "# import mapping\n"
    "\n"
    "IfcWall\tWalls\n"
    "IfcWall.PARTITIONING\tCurtain Panels\n"
    "  IfcSlab \t Floors  \n"
    "IfcSlab.ROOF\tRoofs\n"
    "IfcColumn\tStructural Columns\n"
    "IfcOpeningElement\tOpenings\n"
    "IfcBuildingElementProxy\tGeneric Models and Mass\n"
    "IfcWallStandardCase.SHEAR\tShear Walls\n"
    "default\tMiscellaneous\n";

}  // namespace

D8_EXTRA_TEST(Sq19InteropIfcClassMapParse) {
  using d8test::Check;
  IfcClassMap m;
  std::string err;
  Check(ParseIfcClassMap(kTable, m, &err), "parse: the table is accepted");
  Check(m.entries.size() == 8 && m.fallback == "Miscellaneous", "parse: eight entries and the default Miscellaneous");
  Check(m.entries.at("ifcslab") == "Floors" && m.entries.at("ifcwall.partitioning") == "Curtain Panels" && m.entries.at("ifcbuildingelementproxy") == "Generic Models and Mass", "parse: keys in lower case, blanks trimmed, inner blanks kept");
  IfcClassMap crlf;
  Check(ParseIfcClassMap("IfcWall\tWalls\r\n\r\nIfcSlab\tFloors\r\n", crlf) && crlf.entries.size() == 2 && crlf.entries.at("ifcwall") == "Walls" && crlf.fallback == "Generic Models", "parse: CRLF, and the fallback is Generic Models without a default line");
  IfcClassMap empty;
  Check(ParseIfcClassMap("", empty) && empty.entries.empty() && empty.fallback == "Generic Models", "parse: an empty text is an empty table");
  Check(ParseIfcClassMap("# only a comment", empty) && empty.entries.empty(), "parse: a comment alone");
  Check(ParseIfcClassMap("IfcWall\tWalls", empty) && empty.entries.size() == 1, "parse: no final line end");
  Check(ParseIfcClassMap("IFCWALL\tWalls\nifcslab\tFloors\n", empty) && empty.entries.count("ifcwall") == 1 && empty.entries.count("ifcslab") == 1, "parse: any case in the class names");
  struct Bad {
    const char* text;
    const char* line;
    const char* what;
  };
  const Bad bad[] = {{"IfcWall\tWalls\nIfcSlab Floors\n", "line 2", "no tab"},
                     {"\tWalls\n", "line 1", "empty class"},
                     {"IfcWall\t\n", "line 1", "empty category"},
                     {"IfcWall\t   \n", "line 1", "blank category"},
                     {"# c\n\nIfc-Wall\tWalls\n", "line 3", "a dash in the class"},
                     {"IfcWall.\tWalls\n", "line 1", "empty type"},
                     {"IfcWall.A.B\tWalls\n", "line 1", "two dots"},
                     {"IfcWall\tWalls\nIFCWALL\tOther\n", "line 2", "the same key in another case"},
                     {"IfcWall.PARTITIONING\tA\nifcwall.partitioning\tB\n", "line 2", "the same class and type twice"},
                     {"default\tA\nDefault\tB\n", "line 2", "two defaults"},
                     {".X\tWalls\n", "line 1", "a type without a class"}};
  for (const Bad& b : bad) {
    IfcClassMap keep;
    keep.fallback = "KEEP";
    std::string e2;
    Check(!ParseIfcClassMap(b.text, keep, &e2) && e2.find(b.line) != std::string::npos && keep.fallback == "KEEP" && keep.entries.empty(), (std::string("parse refused with its line number: ") + b.what).c_str());
  }
  Check(ParseIfcClassMap("IfcWall\tWalls\nIfcWall.A\tWalls A\n", empty) && empty.entries.size() == 2, "parse: a class and the same class with a type are two keys");
}

D8_EXTRA_TEST(Sq19InteropIfcClassMapLookup) {
  using d8test::Check;
  IfcClassMap m;
  ParseIfcClassMap(kTable, m);
  bool mapped = false;
  Check(Cat(m, "IfcWall", "", &mapped) == "Walls" && mapped, "lookup: IfcWall is Walls");
  Check(Cat(m, "IfcWall", "SOLIDWALL", &mapped) == "Walls" && mapped, "lookup: a type without an entry falls back to the class entry");
  Check(Cat(m, "IfcWall", "PARTITIONING", &mapped) == "Curtain Panels" && mapped, "lookup: the class and type entry wins");
  Check(Cat(m, "ifcwall", "partitioning") == "Curtain Panels" && Cat(m, "IFCSLAB", "roof") == "Roofs", "lookup: case does not matter for class or type");
  Check(Cat(m, "IfcSlab", "FLOOR") == "Floors" && Cat(m, "IfcSlab", "") == "Floors" && Cat(m, "IfcSlab", "ROOF") == "Roofs", "lookup: slab, floor type, roof type");
  Check(Cat(m, "IfcColumn", "") == "Structural Columns", "lookup: IfcColumn");
  Check(Cat(m, "IfcRoof", "", &mapped) == "Miscellaneous" && !mapped, "lookup: an unmapped class gets the table's default and mapped is false");
  IfcClassMap plain;
  ParseIfcClassMap("IfcWall\tWalls\n", plain);
  Check(Cat(plain, "IfcDoor", "", &mapped) == "Generic Models" && !mapped, "lookup: without a default line the fallback is Generic Models");
  Check(Cat(plain, "default", "", &mapped) == "Generic Models" && !mapped, "lookup: the word default is not a class");
  Check(Cat(plain, "", "", &mapped) == "Generic Models" && !mapped, "lookup: an empty class is unmapped");
  Check(Cat(m, "IfcWall", "PARTITIONING") != Cat(m, "IfcWall", "") && Cat(m, "IfcWall", "") != Cat(m, "IfcRoof", ""), "lookup: three different answers for three different inputs (negative control)");
  // m3: subtypes
  Check(Cat(m, "IfcWallStandardCase", "", &mapped) == "Walls" && mapped, "subtype: IfcWallStandardCase takes the IfcWall entry");
  Check(Cat(m, "IfcWallStandardCase", "SHEAR") == "Shear Walls", "subtype: its own class and type entry wins");
  Check(Cat(m, "IfcWallStandardCase", "PARTITIONING") == "Curtain Panels", "subtype: the supertype's type entry is used when it has no entry of its own for that type");
  Check(Cat(m, "IfcWallElementedCase", "", &mapped) == "Walls" && mapped, "subtype: IfcWallElementedCase takes IfcWall");
  Check(Cat(m, "IfcSlabStandardCase", "ROOF") == "Roofs" && Cat(m, "IfcSlabElementedCase", "") == "Floors", "subtype: the slab cases");
  Check(Cat(m, "IfcColumnStandardCase", "") == "Structural Columns", "subtype: IfcColumnStandardCase");
  Check(Cat(m, "IfcOpeningStandardCase", "") == "Openings", "subtype: IfcOpeningStandardCase takes IfcOpeningElement");
  Check(Cat(m, "IfcBeamStandardCase", "", &mapped) == "Miscellaneous" && !mapped, "subtype: no IfcBeam entry, so unmapped");
  Check(Cat(m, "IfcWallStandardCase", "SHEAR") != Cat(m, "IfcWallStandardCase", ""), "subtype: SHEAR differs from the plain case (negative control)");
  const char* subs[11][2] = {{"IfcWallStandardCase", "IfcWall"},   {"IfcWallElementedCase", "IfcWall"}, {"IfcSlabStandardCase", "IfcSlab"},     {"IfcSlabElementedCase", "IfcSlab"},
                             {"IfcColumnStandardCase", "IfcColumn"}, {"IfcBeamStandardCase", "IfcBeam"}, {"IfcMemberStandardCase", "IfcMember"}, {"IfcPlateStandardCase", "IfcPlate"},
                             {"IfcDoorStandardCase", "IfcDoor"},   {"IfcWindowStandardCase", "IfcWindow"}, {"IfcOpeningStandardCase", "IfcOpeningElement"}};
  int ok = 0;
  for (const auto& p : subs)
    if (IfcSupertypeOf(p[0]) == p[1] && IfcSupertypeOf(std::string("x") + p[0]) == "") ++ok;
  Check(ok == 11, "supertype: all eleven special cases name their supertype");
  Check(IfcSupertypeOf("IFCWALLSTANDARDCASE") == "IfcWall" && IfcSupertypeOf("ifcdoorstandardcase") == "IfcDoor", "supertype: case does not matter");
  Check(IfcSupertypeOf("IfcWall").empty() && IfcSupertypeOf("IfcStair").empty() && IfcSupertypeOf("").empty() && IfcSupertypeOf("IfcWallStandardCase ").empty(), "supertype: other classes and the empty name have none");
  // every subtype maps through a table that lists only the supertype
  IfcClassMap sup;
  ParseIfcClassMap("IfcWall\tA\nIfcSlab\tB\nIfcColumn\tC\nIfcBeam\tD\nIfcMember\tE\nIfcPlate\tF\nIfcDoor\tG\nIfcWindow\tH\nIfcOpeningElement\tI\n", sup);
  const char* want[11] = {"A", "A", "B", "B", "C", "D", "E", "F", "G", "H", "I"};
  int good = 0;
  for (int i = 0; i < 11; ++i)
    if (Cat(sup, subs[i][0], "", &mapped) == want[i] && mapped) ++good;
  Check(good == 11, "subtype: each of the eleven special cases lands in the category of its supertype");
}
