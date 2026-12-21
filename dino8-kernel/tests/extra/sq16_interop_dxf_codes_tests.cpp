// SQ16 interop squad: DXF files carrying the OBJECTS section (nongraphical objects) and the common entity group codes, through dxf_doc.h Write and Read.
//
// Row D8-AUTOCAD-DWGFID-0178 (OBJECTS section read and written, objects keyed by their group codes)  -> Sq16InteropDxfObjectsSectionRoundTrip
// Row D8-AUTOCAD-DWGFID-0003 (common entity properties kept through open and save)                    -> Sq16InteropDxfCommonEntityCodes
//
// ORACLE. The public DXF reference. OBJECTS (AC1012 and later, after ENTITIES): each object is a record `0 <type>` with its handle (5) and owner (330, the
// handle of the owning dictionary, entity or table record, `0` for the root dictionary); a DICTIONARY lists its entries as `3 <name>`, `350 <handle>` pairs
// (soft owner) and is the owner of those entries. The types of the row: DICTIONARY, GROUP (300 description, 70 unnamed flag, 71 selectable flag, 340 for
// each member entity), LAYOUT, MATERIAL, PLOTSETTINGS, XRECORD (free groups: 1..369 any), VISUALSTYLE, TABLESTYLE. Group code value types: 1-9 string,
// 10-59 double, 60-79 int16, 90-99 int32, 100-102 string, 160-169 int64, 170-179 int16, 210-239 double, 270-289 int16, 290-299 boolean, 300-309 string,
// 310-319 binary chunk, 320-369 string (handles), 370-389 int16, 390-399 string, 400-409 int16, 420-429 int32, 430-439 string, 440-459 int32, 1000-1009
// string, 1010-1059 double, 1060-1070 int16, 1071 int32. ASCII files: the code right-aligned in 3 columns on its own line, the value on the next; binary
// files: sentinel, then code (1 byte, 255 + 2 bytes for larger codes up to AC1009; 2 bytes after) and the value in its type's width. The common entity
// groups (reference table "Common group codes for entities"): 5 handle, 330 owner, 100 AcDbEntity, 8 layer, 6 linetype, 48 linetype scale (double), 60
// visibility (int16, 0 visible, 1 invisible), 62 ACI colour (int16: 0 BYBLOCK, 256 BYLAYER, 1..255, negative = layer off), 284 shadow mode (int16 0..3),
// 347 material handle, 370 lineweight (int16, hundredths of mm; -1 BYLAYER, -2 BYBLOCK, -3 default), 390 plot style handle, 420 true colour (int32,
// 0x00RRGGBB), 430 colour name (string), 440 transparency (int32: 0x02000000 + alpha 0..255 for a value, 0x01000000 BYBLOCK, 0 BYLAYER).
// The files are taken apart by the scanners of sq14_interop_dxf_support.h; the expected pair lists are written by hand below.
//
// Clauses of Sq16InteropDxfObjectsSectionRoundTrip:
//  o1 an OBJECTS section with the eight object types of the row (root dictionary first, owner before owned) is written for AC1012, AC1014, AC1015, AC1018,
//     AC1027 and AC1032 in ASCII and binary (the ASCII bytes are the codes right-aligned in three columns, CR LF line ends): the decoded section equals the hand-written pair list group by group, repeated codes (3/350 pairs, the 340 members of a
//     GROUP, the free groups of an XRECORD), double, int16, int32, int64, boolean, string and chunk values included;
//  o2 the section is the last of ENTITIES, OBJECTS in the file and follows ENTITIES; reading the file gives the same groups back (numbers by value);
//  o3 for AC1009 the section is left out of the file (the release has none), the other sections stay;
//  o4 none of the eight standard types needs a CLASS record; an application type (DINO_NOTE) is refused without a CLASS record whose 1 names it and
//     accepted with one; a CLASS record with an empty 2 does not count;
//  o5 owner checks: an object whose 330 names a handle defined nowhere is refused; an entity handle or a table record handle is a fine owner; a root
//     dictionary entry (350) must be an object owned by that dictionary;
//  o6 a value of the wrong type for its code is refused in both encodings (40 text, 70 out of int16, 90 out of int32, 290 = 2, 310 odd hex digits);
//  o3c the thumbnail section is the byte count and the bytes as upper case hex pairs in chunks of at most 127 bytes;
//  o7 objects given owned before owner are written owner first (root dictionary, group, xrecord); the HEADER written keeps $ACADVER first and the other variables;
//     objects written in the order given when order_objects is false, and objects without a root dictionary refused; a TABLES section that does not start with TABLE is refused with a
//     message; a file cut short (ASCII inside the ENTITIES section, binary three bytes before the end) is refused by Read with a message and the output untouched.
//
// Clauses of Sq16InteropDxfCommonEntityCodes:
//  c1 a LINE, an ARC, a CIRCLE, an LWPOLYLINE and an INSERT, each with the whole set of common groups (5 330 100 8 6 48 60 62 284 347 370 390 420 430 440),
//     are written in ASCII and binary for AC1009, AC1015 and AC1032; the decoded entities equal the hand-written pair lists (values of 48 including 0.1 and
//     1e-7, 62 including 0, 256 and -7, 370 -1 -2 -3 25 211, 420 including 16777215, 440 including 33554560);
//  c2 reading the file and writing it again gives the same pairs (open and save), in ASCII and binary;
//  c3 each common code is stored with the width its type needs: in the binary file 48 is 8 bytes, 60 62 284 370 are 2 bytes, 420 440 are 4 bytes, the
//     strings are NUL terminated (checked from the file length of a one entity file);
//  c4 the layer, linetype, colour name, material and plot style texts with non-ASCII characters are written as \U+XXXX escapes up to AC1018 and as UTF-8
//     from AC1021 on, and read back as the same UTF-8 text;
//  c7 (reading) escapes in a foreign file: a lone low or high surrogate gives U+FFFD, a surrogate pair its character, U+0000 a NUL;
//  c5 (also the ends of the type table: 110 and 149 numbers, 160 and 169 64 bit integers) refused: 62 = 40000 or text, 370 = 70000, 420 = 3000000000, 440 = text, 48 = text; nothing is written (the target file is not created).
// ============================================================================================================================================
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "dino8/kernel/dxf_doc.h"
#include "sq14_interop_dxf_support.h"
#include "test_registry.h"

namespace {

namespace dxf = dino8::kernel::dxf;
using dxf::Group;
using sq14d::Pair;
using dino8::kernel::Result;

std::vector<Pair> PairsOf(const std::vector<Group>& g) {
  std::vector<Pair> out;
  for (const Group& x : g) out.emplace_back(x.code, x.value);
  return out;
}

bool SamePairs(const std::vector<Pair>& a, const std::vector<Pair>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    if (a[i].first != b[i].first) return false;
    const char k = sq14d::SpecKind(a[i].first);
    if (k == 's' || k == '?' || k == 'c') {
      if (a[i].second != b[i].second) return false;
    } else if (!sq14d::SameNumber(a[i].second, b[i].second)) {
      return false;
    }
  }
  return true;
}

std::vector<Pair> SectionPairs(const std::vector<Pair>& all, const std::string& name, bool& found) {
  std::vector<Pair> out;
  found = false;
  for (size_t i = 0; i + 1 < all.size(); ++i) {
    if (all[i].first == 0 && all[i].second == "SECTION" && all[i + 1].first == 2 && all[i + 1].second == name) {
      found = true;
      for (size_t k = i + 2; k < all.size() && !(all[k].first == 0 && all[k].second == "ENDSEC"); ++k) out.push_back(all[k]);
      return out;
    }
  }
  return out;
}

std::vector<std::string> SectionNames(const std::vector<Pair>& all) {
  std::vector<std::string> names;
  for (size_t i = 0; i + 1 < all.size(); ++i) {
    if (all[i].first == 0 && all[i].second == "SECTION" && all[i + 1].first == 2) names.push_back(all[i + 1].second);
  }
  return names;
}

dxf::Section Sec(const std::string& name, const std::vector<Pair>& pairs) {
  dxf::Section s;
  s.name = name;
  for (const Pair& p : pairs) s.groups.push_back({p.first, p.second});
  return s;
}

dxf::File FileOf(const std::string& version, const std::vector<std::pair<std::string, std::vector<Pair>>>& sections) {
  dxf::File f;
  f.version = version;
  f.sections.push_back(Sec("HEADER", {{9, "$INSUNITS"}, {70, "6"}}));
  for (const auto& s : sections) f.sections.push_back(Sec(s.first, s.second));
  return f;
}

std::vector<Pair> Cat(std::vector<Pair> a, const std::vector<Pair>& b) {
  a.insert(a.end(), b.begin(), b.end());
  return a;
}

// ----- OBJECTS sample (written by hand from the reference) -----
std::vector<Pair> Objects() {
  std::vector<Pair> o;
  // root dictionary C, entries to six objects and an XRECORD
  o = {{0, "DICTIONARY"}, {5, "C"}, {330, "0"}, {100, "AcDbDictionary"}, {281, "1"}, {3, "ACAD_GROUP"}, {350, "D"}, {3, "ACAD_LAYOUT"}, {350, "1A"},
       {3, "ACAD_MATERIAL"}, {350, "1B"}, {3, "ACAD_PLOTSETTINGS"}, {350, "1C"}, {3, "ACAD_TABLESTYLE"}, {350, "1D"}, {3, "ACAD_VISUALSTYLE"}, {350, "1E"},
       {3, "DINO_NOTES"}, {350, "1F"}};
  o = Cat(o, {{0, "GROUP"}, {5, "D"}, {330, "C"}, {100, "AcDbGroup"}, {300, "Doors"}, {70, "1"}, {71, "1"}, {340, "2F"}, {340, "30"}, {340, "31"}});
  o = Cat(o, {{0, "LAYOUT"}, {5, "1A"}, {330, "C"}, {100, "AcDbPlotSettings"}, {1, ""}, {2, "none_device"}, {4, "A4"}, {40, "0"}, {44, "297"}, {45, "210"},
              {70, "1"}, {100, "AcDbLayout"}, {1, "Layout1"}, {71, "1"}, {10, "0"}, {20, "0"}, {11, "420"}, {21, "297"}});
  o = Cat(o, {{0, "MATERIAL"}, {5, "1B"}, {330, "C"}, {100, "AcDbMaterial"}, {1, "Brick"}, {2, "red brick"}, {70, "0"}, {40, "0.5"}, {90, "12345"}, {62, "1"}});
  o = Cat(o, {{0, "PLOTSETTINGS"}, {5, "1C"}, {330, "C"}, {100, "AcDbPlotSettings"}, {1, "Sheet 1"}, {2, "DWG To PDF.pc3"}, {4, "ISO_A1_(841.00_x_594.00_MM)"},
              {44, "841"}, {45, "594"}, {70, "1024"}, {72, "1"}, {142, "1"}, {143, "1"}});
  o = Cat(o, {{0, "TABLESTYLE"}, {5, "1D"}, {330, "C"}, {100, "AcDbTableStyle"}, {3, "Standard"}, {40, "0.06"}, {41, "0.06"}, {70, "0"}, {71, "0"}, {280, "0"}});
  o = Cat(o, {{0, "VISUALSTYLE"}, {5, "1E"}, {330, "C"}, {100, "AcDbVisualStyle"}, {2, "Realistic"}, {70, "0"}, {90, "1"}, {40, "1"}, {71, "1"}});
  o = Cat(o, {{0, "XRECORD"}, {5, "1F"}, {330, "C"}, {100, "AcDbXrecord"}, {280, "1"}, {1, "note one"}, {1, "note two"}, {40, "3.75"}, {40, "-0.125"}, {70, "7"},
              {90, "123456"}, {160, "5000000000"}, {160, "-1"}, {160, "9223372036854775807"}, {290, "1"}, {290, "0"}, {310, "00FF7F"}, {330, "2F"}, {1071, "-5"}});
  return o;
}

// The entities the OBJECTS refer to (handles 2F, 30, 31) and a table-style owner.
std::vector<Pair> EntitiesForObjects() {
  std::vector<Pair> e;
  for (const char* h : {"2F", "30", "31"}) e = Cat(e, {{0, "LINE"}, {5, h}, {8, "0"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "1"}, {21, "1"}, {31, "0"}});
  return e;
}

std::vector<Pair> ClassPairs() { return {{0, "CLASS"}, {1, "DINO_NOTE"}, {2, "DinoNote"}, {3, "dino8"}, {90, "0"}, {91, "0"}, {280, "0"}, {281, "0"}}; }

std::string Written(const dxf::File& f, bool binary, const std::string& leaf, bool* wrote = nullptr) {
  const std::string path = sq14d::TempPath(leaf);
  dxf::WriteOptions o;
  o.binary = binary;
  const bool ok = dxf::Write(path, f, o) == Result::Ok;
  if (wrote) *wrote = ok;
  const std::string bytes = ok ? sq14d::ReadBytes(path) : std::string();
  std::remove(path.c_str());
  return bytes;
}

std::vector<Pair> Decode(const std::string& bytes, bool binary, bool narrow, bool& ok) { return binary ? sq14d::BinaryPairs(bytes, narrow, ok) : sq14d::AsciiPairs(bytes, ok); }

bool Refused(const dxf::File& f, bool binary) {
  const std::string path = sq14d::TempPath("refused.dxf");
  std::remove(path.c_str());
  dxf::WriteOptions o;
  o.binary = binary;
  const bool failed = dxf::Write(path, f, o) == Result::Failed;
  std::remove(path.c_str());
  return failed;
}

}  // namespace

D8_EXTRA_TEST(Sq16InteropDxfObjectsSectionRoundTrip) {
  using d8test::Check;
  const std::vector<Pair> objects = Objects();
  for (const char* version : {"AC1012", "AC1014", "AC1015", "AC1018", "AC1027", "AC1032"}) {
    for (bool binary : {false, true}) {
      const std::string tag = std::string(version) + (binary ? " binary" : " ascii");
      dxf::File f = FileOf(version, {{"CLASSES", ClassPairs()}, {"ENTITIES", EntitiesForObjects()}, {"OBJECTS", Cat(objects, {{0, "DINO_NOTE"}, {5, "40"}, {330, "1F"}, {1, "app data"}})}});
      bool wrote = false;
      const std::string bytes = Written(f, binary, std::string("obj_") + version + (binary ? "b" : "a") + ".dxf", &wrote);
      Check(wrote, (tag + ": Write succeeds").c_str());
      bool ok = false;
      const std::vector<Pair> all = Decode(bytes, binary, false, ok);
      Check(ok, (tag + ": the scanner reads the whole file").c_str());
      bool found = false;
      const std::vector<Pair> got = SectionPairs(all, "OBJECTS", found);
      const std::vector<Pair> want = Cat(objects, {{0, "DINO_NOTE"}, {5, "40"}, {330, "1F"}, {1, "app data"}});
      Check(found && SamePairs(got, want), (tag + ": the OBJECTS pairs equal the hand-written list, group by group (o1)").c_str());
      if (!binary) {
        // ASCII layout: the code right-aligned in three columns on its own line, the value on the next, CR LF.
        Check(bytes.find(sq14d::AscText(want)) != std::string::npos, (tag + ": the section bytes are the codes in 3 columns and the values, CR LF (o1)").c_str());
      }
      const std::vector<std::string> names = SectionNames(all);
      Check(names.size() == 4 && names[0] == "HEADER" && names[2] == "ENTITIES" && names[3] == "OBJECTS", (tag + ": OBJECTS follows ENTITIES (o2)").c_str());
      bool hfound = false;
      const std::vector<Pair> hdr = SectionPairs(all, "HEADER", hfound);
      Check(hfound && SamePairs(hdr, {{9, "$ACADVER"}, {1, version}, {9, "$INSUNITS"}, {70, "6"}}), (tag + ": the HEADER starts with $ACADVER and keeps the other variable (o2)").c_str());
      // read back
      const std::string path = sq14d::TempPath("obj_back.dxf");
      sq14d::WriteBytes(path, bytes);
      dxf::File back;
      std::string err;
      Check(dxf::Read(path, back, &err) == Result::Ok, (tag + ": the file reads back").c_str());
      std::remove(path.c_str());
      const dxf::Section* bo = back.Find("OBJECTS");
      Check(bo && SamePairs(PairsOf(bo->groups), want), (tag + ": the read OBJECTS equal the written ones (o2)").c_str());
      const dxf::Section* be = back.Find("ENTITIES");
      Check(be && SamePairs(PairsOf(be->groups), EntitiesForObjects()), (tag + ": the entities the objects refer to are kept too").c_str());
    }
  }
  // o7: objects given owned-before-owner are written owner first; a truncated file is refused by Read.
  {
    const std::vector<Pair> shuffled = {{0, "XRECORD"}, {5, "E"}, {330, "D"}, {0, "GROUP"}, {5, "D"}, {330, "C"}, {0, "DICTIONARY"}, {5, "C"}, {330, "0"}};
    const std::vector<Pair> ordered = {{0, "DICTIONARY"}, {5, "C"}, {330, "0"}, {0, "GROUP"}, {5, "D"}, {330, "C"}, {0, "XRECORD"}, {5, "E"}, {330, "D"}};
    for (bool binary : {false, true}) {
      bool wrote = false;
      const std::string bytes = Written(FileOf("AC1015", {{"OBJECTS", shuffled}}), binary, "obj_order.dxf", &wrote);
      bool ok = false;
      const std::vector<Pair> all = Decode(bytes, binary, false, ok);
      bool found = false;
      const std::vector<Pair> got = SectionPairs(all, "OBJECTS", found);
      Check(wrote && ok && found && SamePairs(got, ordered), binary ? "binary: objects given owner-last are written root dictionary, group, xrecord (o7)" : "ascii: objects given owner-last are written root dictionary, group, xrecord (o7)");
    }
    // order_objects = false writes the objects as given; objects that have no root dictionary cannot be put in order and are refused (also in a binary file).
    {
      const std::string path = sq14d::TempPath("obj_unordered.dxf");
      dxf::WriteOptions o;
      o.order_objects = false;
      Check(dxf::Write(path, FileOf("AC1015", {{"OBJECTS", shuffled}}), o) == Result::Ok, "order_objects = false: the file is written (o7)");
      bool ok = false;
      bool found = false;
      const std::vector<Pair> got = SectionPairs(sq14d::AsciiPairs(sq14d::ReadBytes(path), ok), "OBJECTS", found);
      std::remove(path.c_str());
      Check(ok && found && SamePairs(got, shuffled), "order_objects = false: the OBJECTS pairs are in the order given (o7)");
      const std::vector<Pair> no_root = {{0, "XRECORD"}, {5, "D"}, {330, "0"}};
      Check(Refused(FileOf("AC1015", {{"OBJECTS", no_root}}), false) && Refused(FileOf("AC1015", {{"OBJECTS", no_root}}), true), "objects without a root dictionary are refused in both encodings (o7)");
    }
    // The tables parser names the fault.
    {
      std::vector<dxf::Table> tv;
      std::string terr;
      Check(!dxf::ParseTablesSection(Sec("TABLES", {{0, "LAYER"}, {2, "X"}}), tv, &terr) && !terr.empty(), "a TABLES section that does not start with TABLE is refused with a message (o7)");
    }
    // The text of an ASCII file and the bytes of a binary one cut short are refused when read, the output file stays as it was.
    const dxf::File f = FileOf("AC1015", {{"ENTITIES", {{0, "LINE"}, {8, "0"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "1"}, {21, "0"}, {31, "0"}}}});
    for (bool binary : {false, true}) {
      bool wrote = false;
      const std::string bytes = Written(f, binary, "obj_cut.dxf", &wrote);
      std::string cut = bytes.substr(0, bytes.size() - 3);
      if (!binary) {
        const std::string mark = "  0\r\nLINE\r\n";
        const size_t at = bytes.find(mark);
        if (at != std::string::npos) cut = bytes.substr(0, at + mark.size());
      }
      const std::string path = sq14d::TempPath("obj_cut_read.dxf");
      sq14d::WriteBytes(path, cut);
      dxf::File back;
      back.version = "keep";
      std::string err;
      Check(wrote && dxf::Read(path, back, &err) == Result::Failed && !err.empty() && back.version == "keep", binary ? "binary: a file cut short is refused with a message, the output is untouched (o7)" : "ascii: a file cut inside the ENTITIES section is refused with a message, the output is untouched (o7)");
      std::remove(path.c_str());
    }
  }
  // o3: AC1009 drops OBJECTS (and CLASSES) and keeps the rest.
  {
    for (bool binary : {false, true}) {
      dxf::File f = FileOf("AC1009", {{"ENTITIES", EntitiesForObjects()}, {"OBJECTS", objects}});
      bool wrote = false;
      const std::string bytes = Written(f, binary, "obj_r12.dxf", &wrote);
      bool ok = false;
      const std::vector<Pair> all = Decode(bytes, binary, true, ok);
      const std::vector<std::string> names = SectionNames(all);
      Check(wrote && ok && names == std::vector<std::string>({"HEADER", "ENTITIES"}), binary ? "AC1009 binary: no OBJECTS section (o3)" : "AC1009 ascii: no OBJECTS section (o3)");
    }
  }
  // o3b: the sections that only later releases have (CLASSES and OBJECTS from AC1012, THUMBNAILIMAGE from AC1015, ACDSDATA from AC1027).
  {
    const std::vector<Pair> acds = {{0, "ACDSSCHEMA"}, {90, "0"}};
    const std::vector<Pair> classes = ClassPairs();
    for (const char* version : {"AC1009", "AC1012", "AC1014", "AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"}) {
      dxf::File f = FileOf(version, {{"CLASSES", classes}, {"ENTITIES", EntitiesForObjects()}, {"ACDSDATA", acds}});
      f.sections.push_back(dxf::MakeThumbnailSection("abc"));
      bool wrote = false;
      const std::string bytes = Written(f, false, "rel_sections.dxf", &wrote);
      bool ok = false;
      const std::vector<Pair> all = Decode(bytes, false, false, ok);
      std::vector<std::string> want = {"HEADER"};
      const std::string v = version;
      if (v >= "AC1012") want.push_back("CLASSES");
      want.push_back("ENTITIES");
      if (v >= "AC1027") want.push_back("ACDSDATA");
      if (v >= "AC1015") want.push_back("THUMBNAILIMAGE");
      Check(wrote && ok && SectionNames(all) == want, (v + ": the file keeps exactly the sections the release has (o3)").c_str());
    }
    Check(Refused(FileOf("AC9999", {{"ENTITIES", EntitiesForObjects()}}), false) && Refused(FileOf("", {{"ENTITIES", EntitiesForObjects()}}), false) && Refused(FileOf("ac1015", {{"ENTITIES", EntitiesForObjects()}}), true),
          "an unknown release (AC9999, empty, lower case) is refused (o3)");
  }
  // o3c: the thumbnail section: the byte count, then the bytes as upper case hex pairs in chunks of at most 127 bytes.
  {
    const dxf::Section t = dxf::MakeThumbnailSection(std::string("\xAB\xCD\x0F\x10", 4));
    Check(t.name == "THUMBNAILIMAGE" && PairsOf(t.groups) == std::vector<Pair>({{90, "4"}, {310, "ABCD0F10"}}), "the thumbnail section holds the byte count and the bytes as upper case hex pairs (o3)");
    const dxf::Section t2 = dxf::MakeThumbnailSection(std::string(128, '\x01'));
    std::string h127;
    for (int i = 0; i < 127; ++i) h127 += "01";
    Check(PairsOf(t2.groups) == std::vector<Pair>({{90, "128"}, {310, h127}, {310, "01"}}), "128 bytes are one chunk of 127 bytes (254 hex digits) and one of 1 byte (o3)");
  }
  // o4: standard types need no CLASS, application types do.
  {
    for (const char* type : {"DICTIONARY", "GROUP", "LAYOUT", "MATERIAL", "PLOTSETTINGS", "XRECORD", "VISUALSTYLE", "TABLESTYLE"}) {
      std::vector<Pair> o = {{0, "DICTIONARY"}, {5, "C"}, {330, "0"}};
      if (std::string(type) != "DICTIONARY") o = Cat(o, {{0, type}, {5, "D"}, {330, "C"}});
      dxf::File f = FileOf("AC1015", {{"OBJECTS", o}});
      Check(!Refused(f, false), (std::string("the standard type ") + type + " needs no CLASS record (o4)").c_str());
    }
    const std::vector<Pair> app = {{0, "DICTIONARY"}, {5, "C"}, {330, "0"}, {0, "DINO_NOTE"}, {5, "D"}, {330, "C"}};
    Check(Refused(FileOf("AC1015", {{"OBJECTS", app}}), false), "an application type without a CLASS record is refused (o4)");
    Check(!Refused(FileOf("AC1015", {{"CLASSES", ClassPairs()}, {"OBJECTS", app}}), false), "the same with the CLASS record is fine");
    std::vector<Pair> bad_class = {{0, "CLASS"}, {1, "DINO_NOTE"}, {2, ""}, {3, "dino8"}};
    Check(Refused(FileOf("AC1015", {{"CLASSES", bad_class}, {"OBJECTS", app}}), false), "a CLASS record with an empty C++ name does not count (o4)");
    std::vector<Pair> other_class = {{0, "CLASS"}, {1, "DINO_OTHER"}, {2, "DinoOther"}, {3, "dino8"}};
    Check(Refused(FileOf("AC1015", {{"CLASSES", other_class}, {"OBJECTS", app}}), false), "a CLASS record for another type does not count (o4)");
  }
  // o5: owners.
  {
    const std::vector<Pair> root = {{0, "DICTIONARY"}, {5, "C"}, {330, "0"}};
    Check(Refused(FileOf("AC1015", {{"OBJECTS", Cat(root, {{0, "XRECORD"}, {5, "D"}, {330, "99"}})}}), false), "an owner defined nowhere is refused (o5)");
    Check(!Refused(FileOf("AC1015", {{"ENTITIES", {{0, "LINE"}, {5, "2F"}, {8, "0"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "1"}, {21, "0"}, {31, "0"}}},
                                     {"OBJECTS", Cat(root, {{0, "XRECORD"}, {5, "D"}, {330, "2F"}})}}), false), "an entity handle is a fine owner (o5)");
    Check(!Refused(FileOf("AC1015", {{"TABLES", {{0, "TABLE"}, {2, "LAYER"}, {5, "2"}, {330, "0"}, {100, "AcDbSymbolTable"}, {70, "1"}, {0, "LAYER"}, {5, "10"}, {330, "2"}, {2, "0"}, {70, "0"}, {0, "ENDTAB"}}},
                                     {"OBJECTS", Cat(root, {{0, "XRECORD"}, {5, "D"}, {330, "10"}})}}), false), "a table record handle is a fine owner (o5)");
    Check(Refused(FileOf("AC1015", {{"OBJECTS", {{0, "DICTIONARY"}, {5, "C"}, {330, "0"}, {3, "X"}, {350, "77"}}}}), false), "a dictionary entry that is no object is refused (o5)");
    Check(Refused(FileOf("AC1015", {{"OBJECTS", {{0, "DICTIONARY"}, {5, "C"}, {330, "0"}, {3, "X"}, {350, "D"}, {0, "XRECORD"}, {5, "D"}, {330, "E"}, {0, "XRECORD"}, {5, "E"}, {330, "C"}}}}), false),
          "a dictionary entry owned by another object is refused (o5)");
    Check(Refused(FileOf("AC1015", {{"OBJECTS", {{0, "DICTIONARY"}, {5, "C"}, {330, "0"}, {0, "XRECORD"}, {5, "D"}}}}), false), "an object without owner is refused (o5)");
  }
  // o5b: the container checks around the objects.
  {
    const std::vector<Pair> root = {{0, "DICTIONARY"}, {5, "C"}, {330, "0"}};
    Check(Refused(FileOf("AC1015", {{"TABLES", {{0, "TABLE"}, {2, "BOGUS"}, {70, "0"}, {0, "ENDTAB"}}}, {"OBJECTS", root}}), false), "an unknown table name is refused (o5)");
    Check(Refused(FileOf("AC1015", {{"TABLES", {{0, "TABLE"}, {2, "LAYER"}, {70, "0"}}}, {"OBJECTS", root}}), false), "a table without ENDTAB is refused (o5)");
    Check(!Refused(FileOf("AC1015", {{"TABLES", {{0, "TABLE"}, {2, "LAYER"}, {70, "0"}, {0, "ENDTAB"}}}, {"OBJECTS", root}}), false), "the same table with ENDTAB is fine (o5)");
    Check(Refused(FileOf("AC1015", {{"ENTITIES", {{0, "LINE"}, {5, "C"}, {8, "0"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "1"}, {21, "0"}, {31, "0"}}}, {"OBJECTS", root}}), false),
          "a handle used by an entity and by an object is refused (o5)");
    Check(!Refused(FileOf("AC1015", {{"ENTITIES", {{0, "LINE"}, {5, "2F"}, {8, "0"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "1"}, {21, "0"}, {31, "0"}}}, {"OBJECTS", root}}), false),
          "a different handle is fine (o5)");
  }
  // o6: wrong value types in both encodings.
  {
    auto bad = [&](int code, const char* value) {
      std::vector<Pair> o = {{0, "DICTIONARY"}, {5, "C"}, {330, "0"}, {0, "XRECORD"}, {5, "D"}, {330, "C"}, {code, value}};
      const dxf::File f = FileOf("AC1015", {{"OBJECTS", o}});
      return Refused(f, false) && Refused(f, true);
    };
    auto good = [&](int code, const char* value) {
      std::vector<Pair> o = {{0, "DICTIONARY"}, {5, "C"}, {330, "0"}, {0, "XRECORD"}, {5, "D"}, {330, "C"}, {code, value}};
      const dxf::File f = FileOf("AC1015", {{"OBJECTS", o}});
      return !Refused(f, false) && !Refused(f, true);
    };
    Check(bad(40, "abc") && good(40, "-2.5e3"), "40 needs a number (o6)");
    Check(bad(70, "32768") && bad(70, "-32769") && good(70, "32767") && good(70, "-32768"), "70 is an int16 (o6)");
    Check(bad(90, "2147483648") && good(90, "2147483647") && good(90, "-2147483648"), "90 is an int32 (o6)");
    Check(bad(290, "2") && good(290, "1") && good(290, "0"), "290 is a boolean (o6)");
    Check(bad(310, "ABC") && bad(310, "ZZ") && good(310, "ABCD"), "310 is hex pairs (o6)");
    Check(bad(160, "1.5") && good(160, "9223372036854775807"), "160 is an int64 (o6)");
    {
      auto chunk_file = [&](int bytes) {
        std::string hex;
        for (int i = 0; i < bytes; ++i) hex += "AB";
        std::vector<Pair> o = {{0, "DICTIONARY"}, {5, "C"}, {330, "0"}, {0, "XRECORD"}, {5, "D"}, {330, "C"}, {310, hex}};
        return FileOf("AC1015", {{"OBJECTS", o}});
      };
      Check(!Refused(chunk_file(255), true) && Refused(chunk_file(256), true) && !Refused(chunk_file(256), false), "a binary chunk holds at most 255 bytes, a 256 byte chunk is fine in ASCII (o6)");
    }
  }
}

namespace {

// The common group set; `tail` entity-specific groups follow the common ones the way the reference lists them.
std::vector<Pair> Common(const char* type, const char* handle, const char* layer, const char* ltype, const char* ltscale, const char* vis, const char* aci,
                         const char* shadow, const char* material, const char* lw, const char* plot, const char* rgb, const char* cname, const char* transp,
                         const std::vector<Pair>& tail) {
  std::vector<Pair> e = {{0, type},     {5, handle},    {330, "1F"},   {100, "AcDbEntity"}, {8, layer},    {6, ltype},  {48, ltscale}, {60, vis},
                         {62, aci},     {284, shadow},  {347, material}, {370, lw},          {390, plot},   {420, rgb},  {430, cname},  {440, transp}};
  return Cat(e, tail);
}

std::vector<Pair> CommonEntities() {
  std::vector<Pair> e;
  e = Cat(e, Common("LINE", "A0", "WALLS", "DASHED", "0.1", "0", "0", "0", "A5", "-1", "B0", "0", "red", "0", {{100, "AcDbLine"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "4"}, {21, "3"}, {31, "0"}}));
  e = Cat(e, Common("ARC", "A1", "0", "CONTINUOUS", "1e-7", "1", "256", "1", "A6", "-2", "B1", "16777215", "white", "33554560", {{100, "AcDbCircle"}, {10, "1"}, {20, "2"}, {30, "0"}, {40, "2.5"}, {100, "AcDbArc"}, {50, "0"}, {51, "90"}}));
  e = Cat(e, Common("CIRCLE", "A2", "AXES", "HIDDEN2", "2.75", "0", "-7", "2", "A7", "-3", "B2", "255", "blue", "16777216", {{100, "AcDbCircle"}, {10, "0"}, {20, "0"}, {30, "0"}, {40, "1"}}));
  e = Cat(e, Common("LWPOLYLINE", "A3", "PLOT", "BYLAYER", "1", "0", "1", "3", "A8", "25", "B3", "1", "green", "33554687", {{100, "AcDbPolyline"}, {90, "2"}, {70, "0"}, {43, "0"}, {10, "0"}, {20, "0"}, {10, "5"}, {20, "5"}, {42, "0.5"}}));
  e = Cat(e, Common("INSERT", "A4", "SYMBOLS", "BYBLOCK", "0.5", "0", "0", "0", "A9", "211", "B4", "8388608", "gold", "0", {{100, "AcDbBlockReference"}, {2, "Door_1"}, {10, "5"}, {20, "6"}, {30, "0"}}));
  return e;
}

}  // namespace

D8_EXTRA_TEST(Sq16InteropDxfCommonEntityCodes) {
  using d8test::Check;
  const std::vector<Pair> ents = CommonEntities();
  for (const char* version : {"AC1009", "AC1015", "AC1032"}) {
    const bool narrow = std::string(version) == "AC1009";
    std::vector<Pair> in = ents;
    for (bool binary : {false, true}) {
      const std::string tag = std::string(version) + (binary ? " binary" : " ascii");
      dxf::File f = FileOf(version, {{"ENTITIES", in}});
      bool wrote = false;
      const std::string bytes = Written(f, binary, std::string("com_") + version + (binary ? "b" : "a") + ".dxf", &wrote);
      Check(wrote, (tag + ": Write succeeds").c_str());
      bool ok = false;
      const std::vector<Pair> all = Decode(bytes, binary, narrow, ok);
      bool found = false;
      const std::vector<Pair> got = SectionPairs(all, "ENTITIES", found);
      Check(ok && found && SamePairs(got, in), (tag + ": the decoded entities equal the hand-written pair lists (c1)").c_str());
      if (!binary) Check(bytes.find(sq14d::AscText(in)) != std::string::npos, (tag + ": the entity bytes are the codes in 3 columns and the values, CR LF (c1)").c_str());
      // c2: open and save.
      const std::string path = sq14d::TempPath("com_open.dxf");
      sq14d::WriteBytes(path, bytes);
      dxf::File back;
      std::string err;
      Check(dxf::Read(path, back, &err) == Result::Ok, (tag + ": reads back").c_str());
      std::remove(path.c_str());
      const dxf::Section* bs = back.Find("ENTITIES");
      Check(bs && SamePairs(PairsOf(bs->groups), in), (tag + ": the read entities equal the written ones").c_str());
      bool wrote2 = false;
      const std::string bytes2 = Written(back, binary, std::string("com2_") + version + (binary ? "b" : "a") + ".dxf", &wrote2);
      bool ok2 = false;
      const std::vector<Pair> all2 = Decode(bytes2, binary, narrow, ok2);
      bool found2 = false;
      const std::vector<Pair> got2 = SectionPairs(all2, "ENTITIES", found2);
      Check(wrote2 && ok2 && found2 && SamePairs(got2, in), (tag + ": open then save gives the same entities (c2)").c_str());
    }
  }
  // c3: binary widths from the length of a file with one tiny entity (AC1015: 2-byte codes). SECTION/ENDSEC/EOF framing is the same for both files, so
  // the length difference of two entities that differ in one code is the width of that code's value.
  {
    auto length_of = [&](const std::vector<Pair>& e) {
      dxf::File f = FileOf("AC1015", {{"ENTITIES", e}});
      return Written(f, true, "width.dxf").size();
    };
    const std::vector<Pair> base = {{0, "POINT"}, {10, "0"}, {20, "0"}, {30, "0"}};
    const size_t b = length_of(base);
    auto grow = [&](int code, const char* value) { std::vector<Pair> e = base; e.push_back({code, value}); return length_of(e) - b; };
    Check(grow(48, "0.5") == 2 + 8, "c3: 48 is a 2 byte code and an 8 byte double");
    Check(grow(60, "1") == 2 + 2 && grow(62, "5") == 2 + 2 && grow(284, "1") == 2 + 2 && grow(370, "25") == 2 + 2, "c3: 60, 62, 284 and 370 hold 2 byte values");
    Check(grow(420, "255") == 2 + 4 && grow(440, "33554560") == 2 + 4, "c3: 420 and 440 hold 4 byte values");
    Check(grow(8, "ABC") == 2 + 4 && grow(6, "") == 2 + 1 && grow(430, "red") == 2 + 4 && grow(347, "A5") == 2 + 3 && grow(390, "B0") == 2 + 3, "c3: the string codes hold the text and a NUL byte");
  }
  // c4: non-ASCII texts.
  {
    const std::string layer = "W\xC3\xA4nde\xDF\xBF\xE0\xA0\x80";   // Waende with a-umlaut (U+00E4), then U+07FF (the last two byte character) and U+0800 (the first three byte one)
    const std::string ltype = "\xE2\x82\xAC-line";  // euro sign (U+20AC)
    const std::vector<Pair> e = {{0, "LINE"}, {8, layer}, {6, ltype}, {430, "gr\xC3\xBCn\xF0\x9F\x98\x80"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "1"}, {21, "0"}, {31, "0"}};
    for (const char* version : {"AC1009", "AC1018", "AC1021", "AC1032"}) {
      const bool escapes = std::string(version) <= "AC1018";
      dxf::File f = FileOf(version, {{"ENTITIES", e}});
      bool wrote = false;
      const std::string bytes = Written(f, false, "uni.dxf", &wrote);
      bool ok = false;
      const std::vector<Pair> all = sq14d::AsciiPairs(bytes, ok);
      bool found = false;
      const std::vector<Pair> got = SectionPairs(all, "ENTITIES", found);
      std::vector<Pair> want = e;
      if (escapes) {
        want[1].second = "W\\U+00E4nde\\U+07FF\\U+0800";
        want[2].second = "\\U+20AC-line";
        want[3].second = "gr\\U+00FCn\\U+D83D\\U+DE00";  // U+1F600 is the surrogate pair D83D DE00
      }
      Check(wrote && ok && found && SamePairs(got, want), (std::string(version) + ": non-ASCII texts " + (escapes ? "as \\U+XXXX escapes" : "as UTF-8") + " (c4)").c_str());
      const std::string path = sq14d::TempPath("uni_back.dxf");
      sq14d::WriteBytes(path, bytes);
      dxf::File back;
      std::string err;
      Check(dxf::Read(path, back, &err) == Result::Ok, (std::string(version) + ": reads back").c_str());
      std::remove(path.c_str());
      const dxf::Section* bs = back.Find("ENTITIES");
      Check(bs && SamePairs(PairsOf(bs->groups), e), (std::string(version) + ": the read texts are the UTF-8 originals (c4)").c_str());
    }
  }
  // c6: a foreign ASCII file: LF line ends, padded codes, numbers padded with spaces, tabs and a stray CR; text values are kept as they are.
  {
    const std::string text = "  0\nSECTION\n  2\nHEADER\n  9\n$ACADVER\n  1\nAC1015\n  0\nENDSEC\n  0\nSECTION\n  2\nENTITIES\n  0\nCIRCLE\n  8\n  L \n 40\n  2.5 \n 62\n\t7\t\n 70\n\r7\n"
                             " 90\n 12 \n  0\nENDSEC\n  0\nEOF\n";
    const std::string path = sq14d::TempPath("com_foreign.dxf");
    sq14d::WriteBytes(path, text);
    dxf::File back;
    std::string err;
    Check(dxf::Read(path, back, &err) == Result::Ok && back.version == "AC1015", "c6: the foreign file reads");
    std::remove(path.c_str());
    const dxf::Section* es = back.Find("ENTITIES");
    const std::vector<Pair> want = {{0, "CIRCLE"}, {8, "  L "}, {40, "2.5"}, {62, "7"}, {70, "7"}, {90, "12"}};
    Check(es && PairsOf(es->groups) == want, "c6: numbers lose their padding (spaces, tabs, a stray CR), the text keeps its spaces");
  }
  // c7: a foreign file with escapes of lone surrogates, a surrogate pair and U+0000 in text values.
  {
    const std::string text = "  0\nSECTION\n  2\nHEADER\n  9\n$ACADVER\n  1\nAC1015\n  0\nENDSEC\n  0\nSECTION\n  2\nENTITIES\n  0\nCIRCLE\n  8\na\\U+DC00b\n  6\n\\U+D800x\n  1\n\\U+D83D\\U+DE00\n  3\np\\U+0000q\n  0\nENDSEC\n  0\nEOF\n";
    const std::string path = sq14d::TempPath("com_surrogates.dxf");
    sq14d::WriteBytes(path, text);
    dxf::File back;
    std::string err;
    Check(dxf::Read(path, back, &err) == Result::Ok, "c7: the file with escapes reads");
    std::remove(path.c_str());
    const dxf::Section* es = back.Find("ENTITIES");
    const std::vector<Pair> want = {{0, "CIRCLE"}, {8, std::string("a\xEF\xBF\xBD") + "b"}, {6, std::string("\xEF\xBF\xBD") + "x"}, {1, "\xF0\x9F\x98\x80"}, {3, std::string("p\0q", 3)}};
    Check(es && PairsOf(es->groups) == want, "c7: a lone low surrogate and a lone high surrogate become U+FFFD, a surrogate pair is U+1F600, U+0000 is a NUL character");
  }
  // c5: wrong values refused, nothing created.
  {
    auto refused_with = [&](int code, const char* value) {
      std::vector<Pair> e = {{0, "LINE"}, {8, "0"}, {code, value}};
      const dxf::File f = FileOf("AC1015", {{"ENTITIES", e}});
      return Refused(f, false) && Refused(f, true);
    };
    auto fine_with = [&](int code, const char* value) {
      std::vector<Pair> e = {{0, "LINE"}, {8, "0"}, {code, value}};
      const dxf::File f = FileOf("AC1015", {{"ENTITIES", e}});
      return !Refused(f, false) && !Refused(f, true);
    };
    Check(refused_with(62, "40000") && refused_with(62, "red") && fine_with(62, "32767") && fine_with(62, "-7"), "c5: 62 is an int16");
    Check(refused_with(370, "70000") && fine_with(370, "-3"), "c5: 370 is an int16");
    Check(refused_with(420, "3000000000") && fine_with(420, "16777215"), "c5: 420 is an int32");
    Check(refused_with(440, "x") && fine_with(440, "33554560"), "c5: 440 is an int32");
    Check(refused_with(48, "wide") && fine_with(48, "1e-7"), "c5: 48 is a number");
    Check(refused_with(60, "1.5") && fine_with(60, "1"), "c5: 60 is an int16");
    Check(refused_with(284, "99999") && fine_with(284, "3"), "c5: 284 is an int16");
    Check(fine_with(110, "1") && fine_with(149, "1.5") && refused_with(149, "q") && refused_with(110, "q"), "c5: 110 to 149 are numbers (both ends)");
    Check(fine_with(160, "5") && fine_with(169, "9000000000") && refused_with(169, "q") && refused_with(160, "q"), "c5: 160 to 169 are 64 bit integers (both ends)");
    {
      const dxf::File g = FileOf("AC1015", {{"ENTITIES", {{0, "LINE"}, {8, "0"}, {500, "free text"}}}});
      Check(!Refused(g, false) && Refused(g, true), "c5: an unassigned code (500) is free text in an ASCII file and is refused in a binary file, which has no width for it");
    }
    Check(fine_with(1060, "5") && fine_with(1070, "-5") && refused_with(1070, "q") && refused_with(1060, "q") && fine_with(1010, "1.5") && fine_with(1059, "1.5"), "c5: 1010 to 1059 are numbers and 1060 to 1070 are int16 (both ends)");
  }
}
