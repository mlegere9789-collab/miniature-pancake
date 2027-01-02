// SQ14 interop squad: the DXF document layer (dxf_doc.h): value types by group code, the ASCII and binary encodings across the releases R12 to 2018,
// and the text encoding of string values.
//
// Row D8-AUTOCAD-DWGFID-0024 (ASCII and binary DXF, R12 to 2018, the seven sections, value types by group code range)
//   -> Sq14InteropDxfGroupCodeValueTypes, Sq14InteropDxfAsciiAcrossReleases, Sq14InteropDxfBinaryAcrossReleases, Sq14InteropDxfReadsBuiltFiles
// Row D8-AUTOCAD-DWGFID-0028 (string encoding by release, both forms read)
//   -> Sq14InteropDxfTextEscapesByRelease, Sq14InteropDxfTextReadsBothForms
//
// ORACLE. The public DXF reference: (1) the file is a flat list of (group code, value) pairs; ASCII has the code and the value on alternate lines,
// binary starts with the 22-byte sentinel "AutoCAD Binary DXF", CR, LF, SUB, NUL and then code / value pairs, the code one byte (255 then an int16
// for larger codes) up to release 12 and an int16 after, int16 / int32 / int64 / IEEE double little endian, a boolean one byte, a string NUL
// terminated, a binary chunk one length byte and the bytes; (2) a file is "0 SECTION / 2 name ... 0 ENDSEC" blocks and ends with "0 EOF"; the
// $ACADVER variable of the HEADER names the release (AC1009 R12, AC1012 R13, AC1014 R14, AC1015 2000, AC1018 2004, AC1021 2007, AC1024 2010,
// AC1027 2013, AC1032 2018); CLASSES and OBJECTS exist from R13, THUMBNAILIMAGE from 2000; (3) the value type of a group code is given by its
// range (table in sq14_interop_dxf_support.h written from the reference); (4) text: 2007 and later files hold UTF-8, earlier ones ASCII with the
// control-information-code escape \U+XXXX (four hex digits of the UTF-16 unit). The expected bytes below are assembled by hand from those rules,
// the file scanners in the support header never call the kernel's reader, and the reader is fed files assembled in this file.
//
// Clauses (w = write, r = read, t = type):
//  t1 every code from -5 to 1075 has the type the reference table gives, edges included; undefined ranges have none;
//  t2 a value that does not fit its type (non-numeric, out of range int16 / int32 / int64, boolean other than 0 or 1, odd or non-hex chunk) is
//     refused on reading and on writing, a fitting extreme is accepted; a code outside 0..1071 is refused;
//  w1 ASCII: HEADER first with $ACADVER = the release, sections in the order given, only those the release has (CLASSES, OBJECTS from AC1012;
//     THUMBNAILIMAGE from AC1015; ACDSDATA from AC1027), each closed by ENDSEC, ending with EOF; the group pairs are the ones given; one $ACADVER;
//  w2 binary: sentinel, code width 1 byte (R12) or 2 bytes, each value type at its width, 255 escape for codes of 255 and more, byte-exact files for R12 and 2000;
//  w3 invalid input refused: unknown release, duplicate or empty section names, newline in a string, an undefined code in binary;
//  r1 reading gives back what was written in every release, in both encodings (numbers by value, binary doubles in shortest form);
//  r2 foreign files: LF or CRLF, padded codes and values, no HEADER (R12), $ACADVER read, empty string values, leading spaces of strings kept, comment
//     group 999 kept, unknown sections kept, text after EOF ignored, a missing last newline;
//  r3 refusals: no EOF, an unclosed section, a group other than 0 between sections, a section with no name, an odd line count, an empty or missing file,
//     every truncation of a binary file, a boolean byte of 2 in binary, a chunk longer than the file, a binary value of an undefined code;
//  s1 text of AC1021 and later is UTF-8, of AC1018 and earlier ASCII with \U+XXXX per character above 127 (a character above U+FFFF as two escapes,
//     a backslash that precedes U+ as \U+005C, a plain backslash and control letters like \P unchanged), exact in all nine releases and both encodings;
//  s2 reading decodes the escapes in every release (upper and lower case hex), pairs of surrogate escapes, a lone surrogate is U+FFFD, an incomplete escape
//     stays text, raw UTF-8 bytes in an old release are kept.
// ============================================================================================================================================
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "dino8/kernel/dxf_doc.h"
#include "sq14_interop_dxf_support.h"
#include "test_registry.h"

namespace {

namespace dxf = dino8::kernel::dxf;
using dino8::kernel::Result;
using sq14d::AscText;
using sq14d::AsciiPairs;
using sq14d::BinaryPairs;
using sq14d::Pair;
using sq14d::SameGroups;
using sq14d::SameNumber;
using sq14d::SpecKind;
using sq14d::TempPath;

const char* const kVersions[] = {"AC1009", "AC1012", "AC1014", "AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"};

bool Ok(Result r) { return r == Result::Ok; }

char KindLetter(dxf::ValueKind k) {
  switch (k) {
    case dxf::ValueKind::String: return 's';
    case dxf::ValueKind::Double: return 'd';
    case dxf::ValueKind::Int16: return 'h';
    case dxf::ValueKind::Int32: return 'i';
    case dxf::ValueKind::Int64: return 'l';
    case dxf::ValueKind::Bool: return 'b';
    case dxf::ValueKind::Chunk: return 'c';
    default: return '?';
  }
}

// A file with an ENTITIES section holding the given groups in one record of type LINE.
dxf::File OneEntity(const std::string& version, const std::vector<dxf::Group>& groups) {
  dxf::File f;
  f.version = version;
  dxf::Section e;
  e.name = "ENTITIES";
  e.groups.push_back({0, "LINE"});
  for (const dxf::Group& g : groups) e.groups.push_back(g);
  f.sections.push_back(e);
  return f;
}

// Pair lists of the sample document, section by section (also the expectation of the scanner).
std::vector<Pair> HeaderPairs() { return {{9, "$INSUNITS"}, {70, "4"}, {9, "$EXTMIN"}, {10, "-1.5"}, {20, "0"}, {30, "2.25"}}; }
std::vector<Pair> ClassesPairs() {
  return {{0, "CLASS"}, {1, "DINO_NOTE"}, {2, "DinoNote"}, {3, "dino8"}, {90, "0"}, {91, "3"}, {280, "0"}, {281, "1"}};
}
std::vector<Pair> TablesPairs() {
  return {{0, "TABLE"}, {2, "LAYER"}, {70, "1"}, {0, "LAYER"}, {2, "0"}, {70, "0"}, {62, "7"}, {6, "CONTINUOUS"}, {0, "ENDTAB"}};
}
std::vector<Pair> BlocksPairs() {
  return {{0, "BLOCK"}, {8, "0"}, {2, "*MODEL_SPACE"}, {70, "0"}, {10, "0"}, {20, "0"}, {30, "0"}, {3, "*MODEL_SPACE"}, {1, ""}, {0, "ENDBLK"}, {8, "0"}};
}
std::vector<Pair> EntitiesPairs() {
  return {{0, "LINE"}, {5, "2F"}, {8, "0"}, {10, "0.5"}, {20, "0.25"}, {30, "0"}, {11, "3"}, {21, "4"}, {31, "0"}, {370, "-1"}};
}
std::vector<Pair> ObjectsPairs() {
  return {{0, "DICTIONARY"}, {5, "C"},  {330, "0"},  {100, "AcDbDictionary"}, {281, "1"}, {3, "ACAD_GROUP"}, {350, "D"},
          {0, "DICTIONARY"}, {5, "D"},  {330, "C"},  {100, "AcDbDictionary"},
          {0, "XRECORD"},    {5, "E"},  {330, "2F"}, {100, "AcDbXrecord"}, {280, "1"}, {40, "3.75"}, {90, "123456"}, {160, "5000000000"},
          {290, "1"},        {300, "hello"}, {310, "00FF7F"}, {1071, "-5"}};
}
std::string ThumbBytes() {
  std::string s;
  for (int i = 0; i < 300; ++i) s.push_back(static_cast<char>((i * 7 + 3) & 0xFF));
  return s;
}

dxf::Section SectionOf(const std::string& name, const std::vector<Pair>& pairs) {
  dxf::Section s;
  s.name = name;
  for (const Pair& p : pairs) s.groups.push_back({p.first, p.second});
  return s;
}

dxf::File SampleFile(const std::string& version) {
  dxf::File f;
  f.version = version;
  f.sections.push_back(SectionOf("HEADER", HeaderPairs()));
  f.sections.push_back(SectionOf("CLASSES", ClassesPairs()));
  f.sections.push_back(SectionOf("TABLES", TablesPairs()));
  f.sections.push_back(SectionOf("BLOCKS", BlocksPairs()));
  f.sections.push_back(SectionOf("ENTITIES", EntitiesPairs()));
  f.sections.push_back(SectionOf("OBJECTS", ObjectsPairs()));
  f.sections.push_back(dxf::MakeThumbnailSection(ThumbBytes()));
  return f;
}

std::vector<std::string> ExpectedSections(const std::string& v) {
  std::vector<std::string> names = {"HEADER"};
  if (v >= "AC1012") names.push_back("CLASSES");
  names.push_back("TABLES");
  names.push_back("BLOCKS");
  names.push_back("ENTITIES");
  if (v >= "AC1012") names.push_back("OBJECTS");
  if (v >= "AC1015") names.push_back("THUMBNAILIMAGE");
  return names;
}

// Splits a decoded pair list into (section name, pairs inside).
std::vector<std::pair<std::string, std::vector<Pair>>> SectionsOf(const std::vector<Pair>& pairs, bool& wellFormed) {
  std::vector<std::pair<std::string, std::vector<Pair>>> out;
  wellFormed = true;
  size_t i = 0;
  while (i < pairs.size()) {
    if (pairs[i].first == 0 && pairs[i].second == "EOF") {
      if (i + 1 != pairs.size()) wellFormed = false;
      return out;
    }
    if (i + 1 >= pairs.size() || pairs[i] != Pair(0, "SECTION") || pairs[i + 1].first != 2) {
      wellFormed = false;
      return out;
    }
    std::vector<Pair> body;
    const std::string name = pairs[i + 1].second;
    i += 2;
    while (i < pairs.size() && !(pairs[i].first == 0 && pairs[i].second == "ENDSEC")) body.push_back(pairs[i++]);
    if (i >= pairs.size()) {
      wellFormed = false;
      return out;
    }
    ++i;
    out.emplace_back(name, body);
  }
  wellFormed = false;  // no EOF
  return out;
}

bool PairsEqualNumeric(const std::vector<Pair>& a, const std::vector<Pair>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    if (a[i].first != b[i].first) return false;
    const char k = SpecKind(a[i].first);
    if (k == 's' || k == '?' || k == 'c') {
      if (a[i].second != b[i].second) return false;
    } else if (!SameNumber(a[i].second, b[i].second)) {
      return false;
    }
  }
  return true;
}

std::vector<Pair> ToPairs(const std::vector<dxf::Group>& g) {
  std::vector<Pair> p;
  for (const dxf::Group& x : g) p.emplace_back(x.code, x.value);
  return p;
}

std::string Put(uint64_t v, int n) {
  std::string s;
  for (int i = 0; i < n; ++i) s.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
  return s;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
D8_EXTRA_TEST(Sq14InteropDxfGroupCodeValueTypes) {
  // t1: every code against the table, then the edges by name.
  int mismatches = 0;
  for (int code = -5; code <= 1075; ++code) {
    if (KindLetter(dxf::KindOfGroupCode(code)) != SpecKind(code)) ++mismatches;
  }
  d8test::Check(mismatches == 0, "group code types: all codes from -5 to 1075 have the type of the reference table");
  struct Edge { int code; char kind; };
  const Edge edges[] = {{9, 's'},   {10, 'd'},  {59, 'd'},  {60, 'h'},  {79, 'h'},   {80, '?'},   {89, '?'},   {90, 'i'},   {99, 'i'},
                        {100, 's'}, {101, 's'}, {102, 's'}, {103, '?'}, {104, '?'},  {105, 's'},  {106, '?'},  {109, '?'},  {110, 'd'},
                        {149, 'd'}, {150, '?'}, {159, '?'}, {160, 'l'}, {169, 'l'},  {170, 'h'},  {179, 'h'},  {180, '?'},  {209, '?'},
                        {210, 'd'}, {239, 'd'}, {240, '?'}, {269, '?'}, {270, 'h'},  {289, 'h'},  {290, 'b'},  {299, 'b'},  {300, 's'},
                        {309, 's'}, {310, 'c'}, {319, 'c'}, {320, 's'}, {369, 's'},  {370, 'h'},  {389, 'h'},  {390, 's'},  {399, 's'},
                        {400, 'h'}, {409, 'h'}, {410, 's'}, {419, 's'}, {420, 'i'},  {429, 'i'},  {430, 's'},  {439, 's'},  {440, 'i'},
                        {459, 'i'}, {460, 'd'}, {469, 'd'}, {470, 's'}, {481, 's'},  {482, '?'},  {998, '?'},  {999, 's'},  {1000, 's'},
                        {1009, 's'}, {1010, 'd'}, {1059, 'd'}, {1060, 'h'}, {1070, 'h'}, {1071, 'i'}, {1072, '?'}};
  int edgeBad = 0;
  for (const Edge& e : edges) {
    if (KindLetter(dxf::KindOfGroupCode(e.code)) != e.kind) ++edgeBad;
  }
  d8test::Check(edgeBad == 0, "group code types: the first and last code of every range and the codes just outside have the named type");

  // t2: values against types, read from files and written.
  struct Case { int code; const char* value; bool fits; };
  const Case cases[] = {{10, "abc", false},   {40, "1.5x", false},  {40, "nan", false},   {40, "inf", false},  {40, "", false},       {40, " 1.5 ", true},
                        {40, "1e-5", true},   {40, "-0.25", true},  {70, "32767", true},  {70, "-32768", true}, {70, "32768", false},  {70, "-32769", false},
                        {70, "1.5", false},   {70, "", false},      {90, "2147483647", true}, {90, "-2147483648", true}, {90, "2147483648", false},
                        {90, "-2147483649", false}, {160, "9223372036854775807", true}, {160, "-9223372036854775808", true},
                        {160, "9223372036854775808", false}, {290, "0", true}, {290, "1", true}, {290, "2", false}, {290, "-1", false},
                        {310, "00ff", true},  {310, "ABC", false},  {310, "GG", false},   {310, "", true},     {1071, "-5", true},    {1071, "2147483648", false},
                        {1060, "40000", false}, {1010, "x", false}, {1000, "any text", true}, {1, "", true}, {80, "free text", true}};
  int wrongRead = 0, wrongWrite = 0;
  for (const Case& c : cases) {
    const std::string asc = AscText({{0, "SECTION"}, {2, "ENTITIES"}, {0, "LINE"}, {c.code, c.value}, {0, "ENDSEC"}, {0, "EOF"}});
    const std::string path = TempPath("types_in.dxf");
    sq14d::WriteBytes(path, asc);
    dxf::File got;
    const bool readOk = Ok(dxf::Read(path, got));
    if (readOk != c.fits) ++wrongRead;
    if (readOk && c.fits) {
      const dxf::Section* e = got.Find("ENTITIES");
      std::string trimmed = c.value;
      while (!trimmed.empty() && trimmed.front() == ' ') trimmed.erase(trimmed.begin());
      while (!trimmed.empty() && trimmed.back() == ' ') trimmed.pop_back();
      const char k = SpecKind(c.code);
      const bool textual = (k == 's' || k == '?');
      if (!e || e->groups.size() != 2 || e->groups[1].value != (textual ? std::string(c.value) : trimmed)) ++wrongRead;
    }
    const bool writeOk = Ok(dxf::Write(TempPath("types_out.dxf"), OneEntity("AC1015", {{c.code, c.value}})));
    if (writeOk != c.fits) ++wrongWrite;
    const bool binOk = Ok(dxf::Write(TempPath("types_out.dxf"), OneEntity("AC1015", {{c.code, c.value}}), {true, true}));
    if (binOk != (c.fits && c.code != 80)) ++wrongWrite;
  }
  d8test::Check(wrongRead == 0, "group code types: ASCII reading accepts the extremes of each type, trims numbers, and refuses non-numeric, overflowing and malformed values");
  d8test::Check(wrongWrite == 0, "group code types: writing (ASCII and binary) accepts and refuses exactly the same values; an undefined code is ASCII only");

  const int badCodes[] = {-1, 1072, 2000};
  int badCodeAccepted = 0;
  for (int code : badCodes) {
    if (Ok(dxf::Write(TempPath("types_out.dxf"), OneEntity("AC1015", {{code, "1"}})))) ++badCodeAccepted;
    sq14d::WriteBytes(TempPath("types_in.dxf"), AscText({{0, "SECTION"}, {2, "ENTITIES"}, {0, "LINE"}, {code, "1"}, {0, "ENDSEC"}, {0, "EOF"}}));
    dxf::File g;
    if (Ok(dxf::Read(TempPath("types_in.dxf"), g))) ++badCodeAccepted;
  }
  sq14d::WriteBytes(TempPath("types_in.dxf"), std::string("  0\r\nSECTION\r\n  2\r\nENTITIES\r\n  0\r\nLINE\r\n 1x\r\n1\r\n  0\r\nENDSEC\r\n  0\r\nEOF\r\n"));
  dxf::File g;
  d8test::Check(badCodeAccepted == 0 && !Ok(dxf::Read(TempPath("types_in.dxf"), g)), "group code types: a code below 0, above 1071 or not an integer is refused on reading and on writing");
}

// ---------------------------------------------------------------------------------------------------------------------------------------
D8_EXTRA_TEST(Sq14InteropDxfAsciiAcrossReleases) {
  int badRelease = 0, badSections = 0, badPairs = 0, badReadBack = 0, badVersionVar = 0;
  for (const char* v : kVersions) {
    const std::string path = TempPath(std::string("ascii_") + v + ".dxf");
    if (!Ok(dxf::Write(path, SampleFile(v)))) {
      ++badRelease;
      continue;
    }
    const std::string bytes = sq14d::ReadBytes(path);
    bool ok = false;
    const std::vector<Pair> pairs = AsciiPairs(bytes, ok);
    bool formed = false;
    const auto sections = SectionsOf(pairs, formed);
    if (!ok || !formed) {
      ++badSections;
      continue;
    }
    std::vector<std::string> names;
    for (const auto& s : sections) names.push_back(s.first);
    if (names != ExpectedSections(v)) ++badSections;
    // HEADER: $ACADVER first, once, then the given variables.
    std::vector<Pair> wantHeader = {{9, "$ACADVER"}, {1, v}};
    for (const Pair& p : HeaderPairs()) wantHeader.push_back(p);
    if (sections.empty() || sections[0].second != wantHeader) ++badPairs;
    int acadver = 0;
    for (const Pair& p : pairs) acadver += (p.first == 9 && p.second == "$ACADVER") ? 1 : 0;
    if (acadver != 1) ++badVersionVar;
    for (const auto& s : sections) {
      std::vector<Pair> want;
      if (s.first == "CLASSES") want = ClassesPairs();
      else if (s.first == "TABLES") want = TablesPairs();
      else if (s.first == "BLOCKS") want = BlocksPairs();
      else if (s.first == "ENTITIES") want = EntitiesPairs();
      else if (s.first == "OBJECTS") want = ObjectsPairs();
      else if (s.first == "THUMBNAILIMAGE") want = ToPairs(dxf::MakeThumbnailSection(ThumbBytes()).groups);
      else continue;
      if (!PairsEqualNumeric(s.second, want)) ++badPairs;
    }
    dxf::File back;
    if (!Ok(dxf::Read(path, back)) || back.version != v) {
      ++badReadBack;
      continue;
    }
    const dxf::File in = SampleFile(v);
    for (const dxf::Section& s : back.sections) {
      if (s.name == "HEADER") {
        std::vector<Pair> hp = {{9, "$ACADVER"}, {1, v}};
        for (const Pair& p : HeaderPairs()) hp.push_back(p);
        if (!PairsEqualNumeric(ToPairs(s.groups), hp)) ++badReadBack;
        continue;
      }
      const dxf::Section* orig = in.Find(s.name);
      if (!orig || !SameGroups(s.groups, orig->groups)) ++badReadBack;
    }
    if (back.sections.size() != ExpectedSections(v).size()) ++badReadBack;
  }
  d8test::Check(badRelease == 0, "ASCII DXF: a document with every section is written in all nine releases");
  d8test::Check(badSections == 0, "ASCII DXF: HEADER first, then only the sections the release has (CLASSES and OBJECTS from R13, THUMBNAILIMAGE from 2000), in the given order, closed by ENDSEC, ending with EOF");
  d8test::Check(badPairs == 0 && badVersionVar == 0, "ASCII DXF: the group pairs of every section are the given ones and $ACADVER names the release exactly once");
  d8test::Check(badReadBack == 0, "ASCII DXF: reading the file back gives the release and the groups of every written section");

  // Release boundaries for the optional sections and a replaced $ACADVER.
  auto has = [](const std::string& v, const std::string& section) {
    dxf::File f;
    f.version = v;
    f.sections.push_back(SectionOf(section, {}));
    const std::string path = TempPath("ascii_bound.dxf");
    if (!Ok(dxf::Write(path, f))) return false;
    bool ok = false;
    bool formed = false;
    const auto secs = SectionsOf(AsciiPairs(sq14d::ReadBytes(path), ok), formed);
    for (const auto& s : secs) {
      if (s.first == section) return true;
    }
    return false;
  };
  d8test::Check(!has("AC1009", "CLASSES") && has("AC1012", "CLASSES") && !has("AC1009", "OBJECTS") && has("AC1012", "OBJECTS"), "ASCII DXF: CLASSES and OBJECTS are dropped for R12 and written from R13");
  d8test::Check(!has("AC1014", "THUMBNAILIMAGE") && has("AC1015", "THUMBNAILIMAGE") && !has("AC1024", "ACDSDATA") && has("AC1027", "ACDSDATA") && has("AC1009", "TABLES") && has("AC1009", "MYSECTION"), "ASCII DXF: THUMBNAILIMAGE from 2000, ACDSDATA from 2013, other sections in every release");
  dxf::File withVar;
  withVar.version = "AC1027";
  withVar.sections.push_back(SectionOf("HEADER", {{9, "$ACADVER"}, {1, "AC1009"}, {9, "$DIMSCALE"}, {40, "2"}}));
  const std::string wp = TempPath("ascii_var.dxf");
  bool ok2 = false;
  const bool wrote = Ok(dxf::Write(wp, withVar));
  const std::vector<Pair> hp = AsciiPairs(sq14d::ReadBytes(wp), ok2);
  const std::vector<Pair> wantHp = {{0, "SECTION"}, {2, "HEADER"}, {9, "$ACADVER"}, {1, "AC1027"}, {9, "$DIMSCALE"}, {40, "2"}, {0, "ENDSEC"}, {0, "EOF"}};
  d8test::Check(wrote && ok2 && hp == wantHp, "ASCII DXF: a $ACADVER inside the given header is replaced by the release of the file, other variables kept");
  dxf::File noHeader;
  noHeader.version = "AC1018";
  const std::string np = TempPath("ascii_noheader.dxf");
  bool ok3 = false;
  const bool wrote3 = Ok(dxf::Write(np, noHeader));
  const std::vector<Pair> hp3 = AsciiPairs(sq14d::ReadBytes(np), ok3);
  d8test::Check(wrote3 && ok3 && hp3 == std::vector<Pair>({{0, "SECTION"}, {2, "HEADER"}, {9, "$ACADVER"}, {1, "AC1018"}, {0, "ENDSEC"}, {0, "EOF"}}), "ASCII DXF: a document without sections gets the HEADER with its release and EOF");

  // w3: refusals.
  dxf::File bad = SampleFile("AC1015");
  bad.version = "AC1006";
  dxf::File dup = SampleFile("AC1015");
  dup.sections.push_back(SectionOf("TABLES", {}));
  dxf::File unnamed = SampleFile("AC1015");
  unnamed.sections.push_back(SectionOf("", {}));
  dxf::File empty = SampleFile("AC1015");
  empty.version = "";
  d8test::Check(!Ok(dxf::Write(TempPath("w3.dxf"), bad)) && !Ok(dxf::Write(TempPath("w3.dxf"), empty)) && !Ok(dxf::Write(TempPath("w3.dxf"), dup)) && !Ok(dxf::Write(TempPath("w3.dxf"), unnamed)),
                "ASCII DXF: an unknown or empty release, a repeated section and an unnamed section are refused");
  dxf::File nl = OneEntity("AC1015", {{1, "two\nlines"}});
  dxf::File cr = OneEntity("AC1015", {{1, "a\rb"}});
  d8test::Check(!Ok(dxf::Write(TempPath("w3.dxf"), nl)) && !Ok(dxf::Write(TempPath("w3.dxf"), cr)) && Ok(dxf::Write(TempPath("w3.dxf"), OneEntity("AC1015", {{1, "one line"}}))),
                "ASCII DXF: a string with a line break is refused, a plain one written");
  d8test::Check(!Ok(dxf::Write("/nonexistent_dir_sq14/x.dxf", SampleFile("AC1015"))), "ASCII DXF: an unwritable path fails");
}

// ---------------------------------------------------------------------------------------------------------------------------------------
D8_EXTRA_TEST(Sq14InteropDxfBinaryAcrossReleases) {
  int badScan = 0, badSections = 0, badAgainstAscii = 0, badBack = 0;
  for (const char* v : kVersions) {
    const std::string ap = TempPath(std::string("bin_a_") + v + ".dxf");
    const std::string bp = TempPath(std::string("bin_b_") + v + ".dxf");
    dxf::WriteOptions bo;
    bo.binary = true;
    if (!Ok(dxf::Write(ap, SampleFile(v))) || !Ok(dxf::Write(bp, SampleFile(v), bo))) {
      ++badScan;
      continue;
    }
    const std::string bytes = sq14d::ReadBytes(bp);
    const bool narrow = std::string(v) == "AC1009";
    bool bok = false, aok = false;
    const std::vector<Pair> bp2 = BinaryPairs(bytes, narrow, bok);
    const std::vector<Pair> ap2 = AsciiPairs(sq14d::ReadBytes(ap), aok);
    if (!bok || !aok) {
      ++badScan;
      continue;
    }
    if (!PairsEqualNumeric(bp2, ap2)) ++badAgainstAscii;
    bool formed = false;
    const auto secs = SectionsOf(bp2, formed);
    std::vector<std::string> names;
    for (const auto& s : secs) names.push_back(s.first);
    if (!formed || names != ExpectedSections(v)) ++badSections;
    // The group 0 "SECTION" that follows the sentinel: 00 'S' (one byte codes) or 00 00 'S' (two byte codes).
    const std::string head = bytes.substr(22, 3);
    if (narrow ? head != std::string("\0S", 2) + "E" : head != std::string("\0\0S", 3)) ++badScan;
    dxf::File back;
    if (!Ok(dxf::Read(bp, back)) || back.version != v) {
      ++badBack;
      continue;
    }
    const dxf::File in = SampleFile(v);
    for (const dxf::Section& s : back.sections) {
      if (s.name == "HEADER") continue;
      const dxf::Section* orig = in.Find(s.name);
      if (!orig || !SameGroups(s.groups, orig->groups)) ++badBack;
    }
  }
  d8test::Check(badScan == 0, "binary DXF: every release writes the sentinel and a stream the scanner decodes, one byte codes for R12 and two byte codes after");
  d8test::Check(badSections == 0 && badAgainstAscii == 0, "binary DXF: the decoded pairs equal the ASCII pairs (numbers by value) and the sections are the ones the release has");
  d8test::Check(badBack == 0, "binary DXF: reading the file back gives the release and the groups of every section");

  // w2: byte-exact files. One entity with one group of each width, built by hand from the width rules.
  const std::vector<dxf::Group> groups = {{70, "7"}, {10, "1.5"}, {90, "-2"}, {160, "-3"}, {290, "1"}, {310, "02ABCD"}, {1000, "x"}};
  auto expected = [&](bool narrow, const std::string& ver) {
    auto code = [&](int c) { return narrow ? (c < 255 ? Put(static_cast<uint64_t>(c), 1) : Put(255, 1) + Put(static_cast<uint64_t>(c), 2)) : Put(static_cast<uint64_t>(c), 2); };
    auto str = [&](int c, const std::string& s) { return code(c) + s + std::string(1, '\0'); };
    std::string e(std::string("AutoCAD Binary DXF\r\n\x1a\0", 22));
    e += str(0, "SECTION") + str(2, "HEADER") + str(9, "$ACADVER") + str(1, ver) + str(0, "ENDSEC");
    e += str(0, "SECTION") + str(2, "ENTITIES") + str(0, "LINE");
    e += code(70) + Put(7, 2);
    e += code(10) + std::string("\0\0\0\0\0\0\xF8\x3F", 8);          // 1.5 = 0x3FF8000000000000
    e += code(90) + std::string("\xFE\xFF\xFF\xFF", 4);              // -2
    e += code(160) + std::string("\xFD\xFF\xFF\xFF\xFF\xFF\xFF\xFF", 8);  // -3
    e += code(290) + std::string("\x01", 1);
    e += code(310) + std::string("\x03\x02\xAB\xCD", 4);
    e += str(1000, "x");
    e += str(0, "ENDSEC") + str(0, "EOF");
    return e;
  };
  dxf::WriteOptions bo;
  bo.binary = true;
  const std::string p12 = TempPath("bin_exact12.dxf");
  const std::string p00 = TempPath("bin_exact00.dxf");
  const bool w12 = Ok(dxf::Write(p12, OneEntity("AC1009", groups), bo));
  const bool w00 = Ok(dxf::Write(p00, OneEntity("AC1015", groups), bo));
  d8test::Check(w12 && sq14d::ReadBytes(p12) == expected(true, "AC1009"), "binary DXF: R12 file is byte for byte the hand assembled one (1 byte codes, 255 + int16 for code 1000, int16 / double / int32 / int64 / boolean / chunk / string widths)");
  d8test::Check(w00 && sq14d::ReadBytes(p00) == expected(false, "AC1015"), "binary DXF: 2000 file is byte for byte the hand assembled one (2 byte codes)");
  // The hand assembled files read back.
  dxf::File r12, r00;
  const bool rd12 = Ok(dxf::Read(p12, r12)), rd00 = Ok(dxf::Read(p00, r00));
  const std::vector<dxf::Group> want = {{0, "LINE"}, {70, "7"}, {10, "1.5"}, {90, "-2"}, {160, "-3"}, {290, "1"}, {310, "02ABCD"}, {1000, "x"}};
  d8test::Check(rd12 && rd00 && r12.version == "AC1009" && r00.version == "AC1015" && r12.Find("ENTITIES") && r00.Find("ENTITIES") && SameGroups(r12.Find("ENTITIES")->groups, want) &&
                    SameGroups(r00.Find("ENTITIES")->groups, want),
                "binary DXF: the byte exact files are read back to the groups they were built from, release included");

  // w3 / r3: a code of 255 and more in the wide form, doubles of both signs and extremes.
  const std::vector<dxf::Group> wide = {{1000, "y"}, {10, "-2.5"}, {20, "1e300"}, {30, "-0"}, {1059, "5e-324"}};
  const std::string pw = TempPath("bin_wide.dxf");
  dxf::File backWide;
  d8test::Check(Ok(dxf::Write(pw, OneEntity("AC1027", wide), bo)) && Ok(dxf::Read(pw, backWide)) && backWide.Find("ENTITIES") &&
                    SameGroups(backWide.Find("ENTITIES")->groups, [&] { std::vector<dxf::Group> g = {{0, "LINE"}}; g.insert(g.end(), wide.begin(), wide.end()); return g; }()),
                "binary DXF: doubles of both signs, large and subnormal values and code 1000 survive a round trip");

  // r3: every truncation of a binary file fails.
  const std::string full = sq14d::ReadBytes(p00);
  int truncOk = 0;
  for (size_t cut = 0; cut < full.size(); ++cut) {
    const std::string tp = TempPath("bin_trunc.dxf");
    sq14d::WriteBytes(tp, full.substr(0, cut));
    dxf::File t;
    if (Ok(dxf::Read(tp, t))) ++truncOk;
  }
  d8test::Check(truncOk == 0, "binary DXF: every proper prefix of a binary file is refused");
  // A boolean byte of 2, a chunk longer than the file and an undefined code are refused.
  auto hand = [&](bool narrow, const std::string& entityBytes) {
    auto code = [&](int c) { return narrow ? Put(static_cast<uint64_t>(c), 1) : Put(static_cast<uint64_t>(c), 2); };
    auto str = [&](int c, const std::string& s) { return code(c) + s + std::string(1, '\0'); };
    std::string e(std::string("AutoCAD Binary DXF\r\n\x1a\0", 22));
    e += str(0, "SECTION") + str(2, "ENTITIES") + str(0, "LINE") + entityBytes + str(0, "ENDSEC") + str(0, "EOF");
    return e;
  };
  struct HandCase { const char* what; std::string bytes; bool ok; };
  auto codeW = [&](int c) { return Put(static_cast<uint64_t>(c), 2); };
  const HandCase handCases[] = {
      {"good boolean", hand(false, codeW(290) + std::string("\x01", 1)), true},
      {"boolean 2", hand(false, codeW(290) + std::string("\x02", 1)), false},
      {"chunk length beyond the file", hand(false, codeW(310) + std::string("\xC8\x01\x02", 3)), false},
      {"undefined code 80", hand(false, codeW(80) + std::string("\x01\x00", 2)), false},
      {"good narrow int16", hand(true, Put(70, 1) + Put(5, 2)), true},
      {"narrow undefined code 80", hand(true, Put(80, 1) + Put(5, 2)), false}};
  int handBad = 0;
  for (const HandCase& hc : handCases) {
    const std::string hpath = TempPath("bin_hand.dxf");
    sq14d::WriteBytes(hpath, hc.bytes);
    dxf::File t;
    if (Ok(dxf::Read(hpath, t)) != hc.ok) ++handBad;
  }
  d8test::Check(handBad == 0, "binary DXF: a boolean byte of 2, a chunk beyond the end of the file and a value of an undefined group code are refused, the neighbouring good ones read");
  // A NaN double is refused.
  const std::string nanBytes = hand(false, codeW(10) + std::string("\0\0\0\0\0\0\xF8\x7F", 8));
  sq14d::WriteBytes(TempPath("bin_nan.dxf"), nanBytes);
  dxf::File nanFile;
  d8test::Check(!Ok(dxf::Read(TempPath("bin_nan.dxf"), nanFile)), "binary DXF: a non-finite double is refused");
}

// ---------------------------------------------------------------------------------------------------------------------------------------
D8_EXTRA_TEST(Sq14InteropDxfThumbnailSection) {
  // THUMBNAILIMAGE: group 90 = number of bytes, then group 310 chunks of at most 127 bytes (254 hex digits each), upper case hex.
  auto bytesOf = [](size_t n) {
    std::string s;
    for (size_t i = 0; i < n; ++i) s.push_back(static_cast<char>((i * 31 + 7) & 0xFF));
    return s;
  };
  int bad = 0;
  for (size_t n : {size_t(0), size_t(1), size_t(2), size_t(126), size_t(127), size_t(128), size_t(253), size_t(254), size_t(255), size_t(256), size_t(381), size_t(382), size_t(1000)}) {
    const std::string data = bytesOf(n);
    const dxf::Section s = dxf::MakeThumbnailSection(data);
    const size_t chunks = (n + 126) / 127;
    if (s.name != "THUMBNAILIMAGE" || s.groups.size() != 1 + chunks || s.groups[0].code != 90 || s.groups[0].value != std::to_string(n)) ++bad;
    std::string joined;
    for (size_t k = 1; k < s.groups.size(); ++k) {
      const dxf::Group& g = s.groups[k];
      const size_t expectBytes = k < chunks ? 127 : n - 127 * (chunks - 1);
      if (g.code != 310 || g.value.size() != 2 * expectBytes) ++bad;
      joined += g.value;
    }
    static const char* hex = "0123456789ABCDEF";
    std::string want;
    for (char ch : data) {
      want.push_back(hex[(static_cast<unsigned char>(ch) >> 4) & 15]);
      want.push_back(hex[static_cast<unsigned char>(ch) & 15]);
    }
    if (joined != want) ++bad;
    std::string back;
    if (!dxf::ThumbnailBytes(s, back) || back != data) ++bad;
  }
  d8test::Check(bad == 0, "thumbnail: sizes around the chunk limit (0, 1, 126 ... 255, 256, 381, 382, 1000 bytes) give a size group, chunks of at most 127 bytes in upper case hex, and read back exactly");
  struct Bad { const char* what; std::vector<dxf::Group> g; };
  const Bad bads[] = {
      {"size too small", {{90, "1"}, {310, "0102"}}},
      {"size too large", {{90, "3"}, {310, "0102"}}},
      {"no size group", {{310, "0102"}}},
      {"size not a number", {{90, "x"}, {310, "0102"}}},
      {"negative size", {{90, "-1"}}},
      {"wrong chunk code", {{90, "2"}, {311, "0102"}}},
      {"chunk with odd digits", {{90, "1"}, {310, "012"}}},
      {"chunk not hex", {{90, "1"}, {310, "ZZ"}}},
      {"chunk of 128 bytes", {{90, "128"}, {310, std::string(256, 'A')}}},
      {"empty section but a size", {}}};
  int accepted = 0;
  for (const Bad& b : bads) {
    dxf::Section s;
    s.name = "THUMBNAILIMAGE";
    s.groups = b.g;
    std::string out;
    if (dxf::ThumbnailBytes(s, out)) ++accepted;
  }
  dxf::Section ok1;
  ok1.groups = {{90, "2"}, {310, "0aff"}};
  dxf::Section ok2;
  ok2.groups = {{90, "128"}, {310, std::string(254, 'a')}, {310, "ff"}};
  dxf::Section ok3;
  ok3.groups = {{90, "0"}};
  std::string o1, o2, o3;
  d8test::Check(accepted == 0 && dxf::ThumbnailBytes(ok1, o1) && o1 == std::string("\x0a\xff", 2) && dxf::ThumbnailBytes(ok2, o2) && o2.size() == 128 && dxf::ThumbnailBytes(ok3, o3) && o3.empty(),
                "thumbnail: a wrong size, a missing size, a foreign chunk code, odd or non hex digits and a chunk over 127 bytes are refused; lower case hex, a zero size and a chunk of 127 bytes plus one are read");
  // The section survives a file in a release that has it, and a binary file.
  for (bool binary : {false, true}) {
    dxf::File f;
    f.version = "AC1018";
    f.sections.push_back(dxf::MakeThumbnailSection(bytesOf(300)));
    dxf::WriteOptions wo;
    wo.binary = binary;
    dxf::File back;
    std::string data;
    d8test::Check(Ok(dxf::Write(TempPath("thumb.dxf"), f, wo)) && Ok(dxf::Read(TempPath("thumb.dxf"), back)) && back.Find("THUMBNAILIMAGE") && dxf::ThumbnailBytes(*back.Find("THUMBNAILIMAGE"), data) && data == bytesOf(300),
                  binary ? "thumbnail: 300 bytes survive a binary 2004 file (chunk groups as binary chunks)" : "thumbnail: 300 bytes survive an ASCII 2004 file");
  }
}

D8_EXTRA_TEST(Sq14InteropDxfReadsBuiltFiles) {
  auto readStr = [&](const std::string& bytes, dxf::File& f, std::string* err = nullptr) {
    const std::string p = TempPath("built.dxf");
    sq14d::WriteBytes(p, bytes);
    return Ok(dxf::Read(p, f, err));
  };
  // r2: LF endings, padded codes and numbers, empty string, leading spaces, comment, unknown section, text after EOF.
  const std::string lf =
      "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1021\n9\n$DIMSCALE\n40\n  2.5  \n0\nENDSEC\n"
      "  0\nSECTION\n  2\nMYSECTION\n999\ncomment text\n  1\n\n  3\n  indented\n 70\n  12 \n0\nENDSEC\n"
      "0\nSECTION\n2\nENTITIES\n0\nLINE\n8\n0\n0\nENDSEC\n0\nEOF\nthis is not read\n";
  dxf::File a;
  const bool okA = readStr(lf, a);
  d8test::Check(okA && a.version == "AC1021" && a.sections.size() == 3 && a.sections[1].name == "MYSECTION", "built DXF: LF endings, padded codes, the $ACADVER release and an unknown section are read; text after EOF is ignored");
  if (okA && a.sections.size() == 3) {
    const std::vector<dxf::Group>& g = a.sections[1].groups;
    d8test::Check(g.size() == 4 && g[0].code == 999 && g[0].value == "comment text" && g[1].code == 1 && g[1].value.empty() && g[2].code == 3 && g[2].value == "  indented" && g[3].code == 70 && g[3].value == "12",
                  "built DXF: the 999 comment is kept, an empty string value is empty, leading spaces of a string are kept, an int value is trimmed");
    d8test::Check(a.sections[0].groups.size() == 4 && a.sections[0].groups[3].value == "2.5", "built DXF: a padded double in the HEADER is trimmed");
  }
  // CRLF and no HEADER: release 12; no trailing newline after EOF.
  dxf::File b;
  const bool okB = readStr("  0\r\nSECTION\r\n  2\r\nENTITIES\r\n  0\r\nLINE\r\n 10\r\n1.5\r\n  0\r\nENDSEC\r\n  0\r\nEOF", b);
  d8test::Check(okB && b.version == "AC1009" && b.sections.size() == 1 && b.sections[0].groups.size() == 2, "built DXF: CRLF endings, no HEADER (release 12) and a missing final newline are read");
  // A $ACADVER that is not followed by group 1 is not a version.
  dxf::File c;
  const bool okC = readStr("0\nSECTION\n2\nHEADER\n9\n$ACADVER\n3\nAC1027\n0\nENDSEC\n0\nEOF\n", c);
  d8test::Check(okC && c.version == "AC1009", "built DXF: only $ACADVER followed by group 1 names the release");
  // Two $ACADVER variables: the first one names the release.
  dxf::File two;
  d8test::Check(readStr("0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1021\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n0\nEOF\n", two) && two.version == "AC1021", "built DXF: with two $ACADVER variables the first names the release");
  // A HEADER whose $ACADVER comes after another variable.
  dxf::File d;
  const bool okD = readStr("0\nSECTION\n2\nHEADER\n9\n$INSUNITS\n70\n4\n9\n$ACADVER\n1\nAC1032\n0\nENDSEC\n0\nEOF\n", d);
  d8test::Check(okD && d.version == "AC1032", "built DXF: $ACADVER is found anywhere in the HEADER");
  // r3 refusals.
  struct Bad { const char* what; std::string text; };
  const Bad bads[] = {
      {"no EOF", "0\nSECTION\n2\nENTITIES\n0\nENDSEC\n"},
      {"unclosed section", "0\nSECTION\n2\nENTITIES\n0\nLINE\n"},
      {"foreign top level group", "0\nSECTION\n2\nENTITIES\n0\nENDSEC\n0\nLINE\n0\nEOF\n"},
      {"top level group other than 0", "8\n0\n0\nEOF\n"},
      {"section without a name", "0\nSECTION\n0\nENDSEC\n0\nEOF\n"},
      {"section with an empty name", "0\nSECTION\n2\n\n0\nENDSEC\n0\nEOF\n"},
      {"odd number of lines", "0\nSECTION\n2\nENTITIES\n0\nENDSEC\n0\n"},
      {"empty file", ""},
      {"only EOF code", "0\n"},
      {"value missing", "0\nSECTION\n2\nENTITIES\n70\n"}};
  int badAccepted = 0;
  for (const Bad& bd : bads) {
    dxf::File f;
    if (readStr(bd.text, f)) ++badAccepted;
  }
  dxf::File nofile;
  std::string err;
  const bool missing = Ok(dxf::Read("/nonexistent_dir_sq14/none.dxf", nofile, &err));
  d8test::Check(badAccepted == 0 && !missing && !err.empty(), "built DXF: a missing EOF, an unclosed section, a stray top level group, a nameless section, an odd line count, an empty and a missing file are refused with a message");
  // The EOF alone is a valid empty file; the last line without a newline is accepted, a cut inside EOF is not.
  dxf::File e;
  const bool onlyEof = readStr("0\nEOF\n", e) && e.sections.empty() && e.version == "AC1009";
  dxf::File f2;
  d8test::Check(onlyEof && readStr("0\nEOF", f2) && !readStr("0\nEO", f2), "built DXF: a file of EOF alone is empty R12, EOF without a newline is read, a cut EOF is not");
  // r3: every cut of an ASCII file that removes real content fails.
  const std::string full = sq14d::ReadBytes([&] {
    dxf::Write(TempPath("cut.dxf"), OneEntity("AC1015", {{10, "1.5"}, {1, "x"}}));
    return TempPath("cut.dxf");
  }());
  int cutOk = 0;
  for (size_t cut = 0; cut + 2 < full.size(); ++cut) {
    dxf::File t;
    if (readStr(full.substr(0, cut), t)) ++cutOk;
  }
  dxf::File whole, almost;
  d8test::Check(cutOk == 0 && readStr(full, whole) && readStr(full.substr(0, full.size() - 2), almost), "built DXF: every cut of an ASCII file before its last line break is refused, the file and the file without its last CRLF read");
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// Text. Code points are written as UTF-8 byte strings.
const std::string kDegree = "\xC2\xB0";            // U+00B0
const std::string kOmega = "\xCE\xA9";             // U+03A9
const std::string kCjk = "\xE4\xB8\xAD";           // U+4E2D
const std::string kEmoji = "\xF0\x9F\x98\x80";     // U+1F600
const std::string kEuro = "\xE2\x82\xAC";          // U+20AC

// The text values of the file `path`, group 1 of the ENTITIES record, as the scanner sees the bytes (before any decoding).
std::string RawValueOf(const std::string& path, int code, bool binary, bool narrow) {
  const std::string bytes = sq14d::ReadBytes(path);
  bool ok = false;
  const std::vector<Pair> pairs = binary ? BinaryPairs(bytes, narrow, ok) : AsciiPairs(bytes, ok);
  if (!ok) return "<bad scan>";
  std::string found = "<missing>";
  for (const Pair& p : pairs) {
    if (p.first == code) found = p.second;  // the last one: the HEADER's own group 1 comes first
  }
  return found;
}

D8_EXTRA_TEST(Sq14InteropDxfTextEscapesByRelease) {
  // Derivation: U+00B0 -> \U+00B0, U+03A9 -> \U+03A9, U+4E2D -> \U+4E2D, U+20AC -> \U+20AC. U+1F600 - 0x10000 = 0xF600, high = 0xD800 + (0xF600 >> 10 = 0x3D) =
  // 0xD83D, low = 0xDC00 + (0xF600 & 0x3FF = 0x200) = 0xDE00.
  struct Case { std::string text; std::string old_form; std::string new_form; };
  const Case cases[] = {
      {"plain ASCII text 123", "plain ASCII text 123"},
      {kDegree, "\\U+00B0"},
      {"A" + kDegree + "B", "A\\U+00B0B"},
      {kOmega, "\\U+03A9"},
      {kCjk, "\\U+4E2D"},
      {kEuro + "5", "\\U+20AC5"},
      {kEmoji, "\\U+D83D\\U+DE00"},
      {"\\P new paragraph", "\\P new paragraph"},
      {"back\\slash", "back\\slash"},
      {"\\U+0041", "\\U+005CU+0041", "\\U+005CU+0041"},
      {"\\U+12", "\\U+005CU+12", "\\U+005CU+12"},
      {"tail\\", "tail\\"},
      {"\x7F", "\x7F"},
      {"\xC2\x80", "\\U+0080"}};
  int badOld = 0, badNew = 0, badRoundTrip = 0;
  for (const char* v : kVersions) {
    const bool old = std::string(v) <= "AC1018";
    for (const Case& c : cases) {
      for (bool binary : {false, true}) {
        const std::string path = TempPath("text_rel.dxf");
        dxf::WriteOptions wo;
        wo.binary = binary;
        if (!Ok(dxf::Write(path, OneEntity(v, {{1, c.text}}), wo))) {
          ++badRoundTrip;
          continue;
        }
        const std::string raw = RawValueOf(path, 1, binary, std::string(v) == "AC1009");
        if (old) {
          if (raw != c.old_form) ++badOld;
        } else if (raw != (c.new_form.empty() ? c.text : c.new_form)) {
          ++badNew;
        }
        dxf::File back;
        if (!Ok(dxf::Read(path, back)) || !back.Find("ENTITIES") || back.Find("ENTITIES")->groups.size() != 2 || back.Find("ENTITIES")->groups[1].value != c.text) ++badRoundTrip;
      }
    }
  }
  d8test::Check(badOld == 0, "DXF text: AC1018 and earlier files hold plain ASCII with \\U+XXXX escapes (surrogate pairs above U+FFFF, \\U+005C before U+), in ASCII and binary");
  d8test::Check(badNew == 0, "DXF text: AC1021 and later files hold the UTF-8 text unchanged, in ASCII and binary");
  d8test::Check(badRoundTrip == 0, "DXF text: every text reads back exactly in all nine releases and both encodings");
  // The escapes are plain ASCII: no byte above 127 in an old release file.
  bool allAscii = true;
  {
    const std::string path = TempPath("text_ascii.dxf");
    dxf::Write(path, OneEntity("AC1018", {{1, kDegree + kOmega + kCjk + kEmoji}}));
    for (char ch : sq14d::ReadBytes(path)) {
      if (static_cast<unsigned char>(ch) > 127) allAscii = false;
    }
    dxf::Write(path, OneEntity("AC1021", {{1, kDegree}}));
    bool hasHigh = false;
    for (char ch : sq14d::ReadBytes(path)) {
      if (static_cast<unsigned char>(ch) > 127) hasHigh = true;
    }
    d8test::Check(allAscii && hasHigh, "DXF text: a 2004 file has no byte above 127, a 2007 file does");
  }
  // Direct functions.
  d8test::Check(dxf::EncodeText(kDegree, "AC1015") == "\\U+00B0" && dxf::EncodeText(kDegree, "AC1021") == kDegree && dxf::EncodeText(kDegree, "AC1018") == "\\U+00B0" &&
                    dxf::EncodeText(kDegree, "AC1024") == kDegree && dxf::EncodeText("", "AC1015").empty(),
                "DXF text: EncodeText switches at AC1021");
  // Malformed UTF-8 in the document text becomes U+FFFD in an old release: a lone continuation byte, an overlong form, a truncated sequence, a surrogate.
  const std::string lone = "a\x80z";
  const std::string overlong = "\xC0\x80";
  const std::string truncated = "x\xE4\xB8";
  const std::string surrogate = "\xED\xA0\x80";
  d8test::Check(dxf::EncodeText(lone, "AC1015") == "a\\U+FFFDz" && dxf::EncodeText(overlong, "AC1015") == "\\U+FFFD\\U+FFFD" && dxf::EncodeText(truncated, "AC1015") == "x\\U+FFFD\\U+FFFD" &&
                    dxf::EncodeText(surrogate, "AC1015") == "\\U+FFFD\\U+FFFD\\U+FFFD",
                "DXF text: bytes that are not UTF-8 become U+FFFD in an old release");
  // The 2-byte lead C2 and 3-byte lead E0 forms at their limits: U+0080, U+07FF, U+0800, U+FFFF, U+10000, U+10FFFF.
  d8test::Check(dxf::EncodeText("\xDF\xBF", "AC1015") == "\\U+07FF" && dxf::EncodeText("\xE0\xA0\x80", "AC1015") == "\\U+0800" && dxf::EncodeText("\xEF\xBF\xBF", "AC1015") == "\\U+FFFF" &&
                    dxf::EncodeText("\xF0\x90\x80\x80", "AC1015") == "\\U+D800\\U+DC00" && dxf::EncodeText("\xF4\x8F\xBF\xBF", "AC1015") == "\\U+DBFF\\U+DFFF",
                "DXF text: the limits of the 2, 3 and 4 byte forms encode to the right units");
}

D8_EXTRA_TEST(Sq14InteropDxfTextReadsBothForms) {
  // s2: DecodeText on assembled text.
  d8test::Check(dxf::DecodeText("\\U+00B0") == kDegree && dxf::DecodeText("\\U+00b0") == kDegree && dxf::DecodeText("a\\U+03A9z") == "a" + kOmega + "z", "DXF text: escapes decode, in upper and lower case hex, inside text");
  d8test::Check(dxf::DecodeText("\\U+D83D\\U+DE00") == kEmoji && dxf::DecodeText("\\U+d83d\\u+DE00") == std::string("\xEF\xBF\xBD") + "\\u+DE00", "DXF text: a surrogate pair decodes to one character (a lower-case u is not an escape)");
  d8test::Check(dxf::DecodeText("\\U+D83D") == "\xEF\xBF\xBD" && dxf::DecodeText("\\U+DE00") == "\xEF\xBF\xBD" && dxf::DecodeText("\\U+D83Dx") == "\xEF\xBF\xBDx" && dxf::DecodeText("\\U+DE00\\U+D83D") == "\xEF\xBF\xBD\xEF\xBF\xBD",
                "DXF text: a lone surrogate escape is U+FFFD");
  d8test::Check(dxf::DecodeText("\\U+00B") == "\\U+00B" && dxf::DecodeText("\\U+00BG") == "\\U+00BG" && dxf::DecodeText("\\U+") == "\\U+" && dxf::DecodeText("\\U") == "\\U" && dxf::DecodeText("\\") == "\\" && dxf::DecodeText("\\P1") == "\\P1",
                "DXF text: an incomplete or non-hex escape and other backslash codes stay text");
  d8test::Check(dxf::DecodeText("\\U+005CU+0041") == "\\U+0041" && dxf::DecodeText("\\U+0041") == "A" && dxf::DecodeText("\\U+0000") == std::string(1, '\0') && dxf::DecodeText("\\U+007F") == "\x7F" && dxf::DecodeText("\\U+0080") == "\xC2\x80" &&
                    dxf::DecodeText("\\U+07FF") == "\xDF\xBF" && dxf::DecodeText("\\U+0800") == "\xE0\xA0\x80" && dxf::DecodeText("\\U+FFFF") == "\xEF\xBF\xBF" && dxf::DecodeText("\\U+DBFF\\U+DFFF") == "\xF4\x8F\xBF\xBF",
                "DXF text: the limits of the 1, 2, 3 and 4 byte forms decode");
  // Files assembled here: an old release with escapes and raw UTF-8, a new release with escapes.
  const std::string p = TempPath("text_in.dxf");
  const std::string old = AscText({{0, "SECTION"}, {2, "HEADER"}, {9, "$ACADVER"}, {1, "AC1015"}, {0, "ENDSEC"}, {0, "SECTION"}, {2, "ENTITIES"}, {0, "TEXT"}, {1, "T=25\\U+00B0C"}, {3, "raw " + kEuro},
                                  {7, "\\U+0394\\U+D83D\\U+DE00"}, {0, "ENDSEC"}, {0, "EOF"}});
  sq14d::WriteBytes(p, old);
  dxf::File f;
  const bool okOld = Ok(dxf::Read(p, f)) && f.Find("ENTITIES") && f.Find("ENTITIES")->groups.size() == 4;
  d8test::Check(okOld && f.Find("ENTITIES")->groups[1].value == "T=25" + kDegree + "C" && f.Find("ENTITIES")->groups[2].value == "raw " + kEuro &&
                    f.Find("ENTITIES")->groups[3].value == "\xCE\x94" + kEmoji,
                "DXF text: a 2000 file's escapes are decoded and its raw UTF-8 bytes kept");
  const std::string neu = AscText({{0, "SECTION"}, {2, "HEADER"}, {9, "$ACADVER"}, {1, "AC1032"}, {0, "ENDSEC"}, {0, "SECTION"}, {2, "ENTITIES"}, {0, "TEXT"}, {1, "5\\U+00B0 " + kDegree}, {0, "ENDSEC"}, {0, "EOF"}});
  sq14d::WriteBytes(p, neu);
  dxf::File g;
  d8test::Check(Ok(dxf::Read(p, g)) && g.Find("ENTITIES") && g.Find("ENTITIES")->groups.size() == 2 && g.Find("ENTITIES")->groups[1].value == "5" + kDegree + " " + kDegree,
                "DXF text: a 2018 file may still carry escapes, they are decoded next to its UTF-8");
  // Escapes in a binary file of an old release are decoded as well.
  dxf::WriteOptions bo;
  bo.binary = true;
  const std::string bp = TempPath("text_bin.dxf");
  dxf::File h;
  d8test::Check(Ok(dxf::Write(bp, OneEntity("AC1015", {{1, kOmega}}), bo)) && RawValueOf(bp, 1, true, false) == "\\U+03A9" && Ok(dxf::Read(bp, h)) && h.Find("ENTITIES")->groups[1].value == kOmega,
                "DXF text: a binary 2000 file holds the escape and reads it back");
  // Numbers and escapes: an escape in a numeric group is not decoded and fails the number check.
  sq14d::WriteBytes(p, AscText({{0, "SECTION"}, {2, "ENTITIES"}, {0, "LINE"}, {10, "\\U+0031"}, {0, "ENDSEC"}, {0, "EOF"}}));
  dxf::File n;
  d8test::Check(!Ok(dxf::Read(p, n)), "DXF text: an escape in a numeric group is not a number");
}

}  // namespace
