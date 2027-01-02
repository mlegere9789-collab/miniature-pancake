#pragma once

#include <string>
#include <vector>

#include "dino8/kernel/types.h"

namespace dino8::kernel::dxf {

// A DXF document layer: the (group code, value) pair stream of the public DXF reference, in its ASCII and binary encodings, with the
// section structure, the value type of each group code range, the release-dependent text encoding, the symbol tables and the OBJECTS
// ownership rules. It is deliberately independent of any geometry type: entities, blocks and objects are lists of groups, and the
// semantic helpers below only look at the groups that carry structure (0 type, 2 name, 5 / 105 handle, 330 owner, 350 / 360 owned).
//
// Releases: the $ACADVER values AC1009 (R12), AC1012 (R13), AC1014 (R14), AC1015 (2000), AC1018 (2004), AC1021 (2007), AC1024 (2010),
// AC1027 (2013) and AC1032 (2018). They compare as strings (fixed width). A section a release does not have is dropped on writing:
// CLASSES and OBJECTS need AC1012 or later, THUMBNAILIMAGE AC1015 or later, ACDSDATA AC1027 or later.
//
// Value types by group code (reference table; ranges not listed are "undefined" and are read as text without a type check, written
// as text in ASCII, refused in binary where the width of the value is unknown): 0-9 string; 10-59 double; 60-79 int16; 90-99 int32;
// 100-102 and 105 string; 110-149 double; 160-169 int64; 170-179 int16; 210-239 double; 270-289 int16; 290-299 boolean; 300-309
// string; 310-319 binary chunk (hex text in ASCII, one length byte and the bytes in binary); 320-369 string (handles); 370-389 int16;
// 390-399 string; 400-409 int16; 410-419 string; 420-429 int32; 430-439 string; 440-459 int32; 460-469 double; 470-481 string; 999
// string; 1000-1009 string; 1010-1059 double; 1060-1070 int16; 1071 int32. Negative codes and codes above 1071 are refused.
//
// Text encoding of string values: releases from AC1021 on carry UTF-8 (only a backslash that precedes U+ is written as \U+005C, so that the text reads
// back exactly); AC1018 and earlier carry plain ASCII in which each character
// beyond U+007F is written as the escape \U+XXXX (four upper-case hex digits of the UTF-16 unit, so a character above U+FFFF is a
// surrogate pair of two escapes) and a backslash that would otherwise start an escape (backslash followed by "U+") is written as
// \U+005C in both forms. Reading decodes the escapes for every release and takes any other bytes as UTF-8 already. Values in the document are UTF-8.
//
// Not covered here (open row D8-AUTOCAD-SPLIT-7801): the \M+nXXXX multibyte escapes and code page ($DWGCODEPAGE) conversion, the %%
// control codes, handle assignment, and the geometry of entities.
enum class ValueKind { Undefined, String, Double, Int16, Int32, Int64, Bool, Chunk };

ValueKind KindOfGroupCode(int code);

struct Group {
  int code = 0;
  std::string value;  // text form; numbers in decimal (ASCII) form; a Chunk as upper-case hex pairs; a String as UTF-8
};

inline bool operator==(const Group& a, const Group& b) { return a.code == b.code && a.value == b.value; }
inline bool operator!=(const Group& a, const Group& b) { return !(a == b); }

struct Section {
  std::string name;
  std::vector<Group> groups;  // everything between "0 SECTION / 2 name" and "0 ENDSEC"; HEADER holds "9 $NAME" then its value groups
};

struct File {
  std::string version = "AC1015";
  std::vector<Section> sections;
  const Section* Find(const std::string& name) const;
  Section* Find(const std::string& name);
};

struct WriteOptions {
  bool binary = false;
  bool order_objects = true;  // reorder OBJECTS so that every owner precedes its objects (OrderObjects); false writes them as given
};

bool IsKnownVersion(const std::string& version);
bool SectionExistsIn(const std::string& section, const std::string& version);

// Text of string values for a release (see above).
std::string EncodeText(const std::string& utf8, const std::string& version);
std::string DecodeText(const std::string& text);

// Writes `file` after checking it (CheckFile). The HEADER section is always written first and starts with the $ACADVER of file.version.
Result Write(const std::string& path, const File& file, const WriteOptions& options = {});
// Reads an ASCII or binary file (recognised by the binary sentinel); the version comes from $ACADVER (AC1009 when there is none).
Result Read(const std::string& path, File& out_file, std::string* error = nullptr);

// ---- structure helpers -----------------------------------------------------------------------------------------------------------
using Record = std::vector<Group>;  // a record starts with its code-0 group
std::vector<Record> SplitRecords(const std::vector<Group>& groups);  // cut before every code 0; groups before the first 0 form no record
std::vector<Group> JoinRecords(const std::vector<Record>& records);

// The THUMBNAILIMAGE section: 90 = byte count, then 310 chunks of at most 127 bytes.
Section MakeThumbnailSection(const std::string& bytes);
bool ThumbnailBytes(const Section& section, std::string& out);

// ---- symbol tables ---------------------------------------------------------------------------------------------------------------
struct Table {
  std::string name;              // APPID, BLOCK_RECORD, DIMSTYLE, LAYER, LTYPE, STYLE, UCS, VIEW or VPORT
  std::vector<Group> header;     // groups between "2 name" and the entries, without the 70 count (handle, owner, subclass marker ...)
  std::vector<Record> entries;   // each starts with "0 <name>"
};
bool IsTableName(const std::string& name);
// "0 TABLE, 2 name, header groups, 70 <number of entries>, entries, 0 ENDTAB" per table, in the order given. Fails for an unknown table
// name, an entry whose type is not the table's name, or a 70 group inside the header.
bool BuildTablesSection(const std::vector<Table>& tables, Section& out, std::string* error = nullptr);
// The inverse. Fails for an unknown table, a missing or wrong 70 count, an entry of another type or a table without ENDTAB.
bool ParseTablesSection(const Section& section, std::vector<Table>& out, std::string* error = nullptr);

// ---- BLOCKS ----------------------------------------------------------------------------------------------------------------------
// The BLOCKS section holds one definition per block: a BLOCK record, the entities of the block, an ENDBLK record. The records follow the public
// DXF reference.
//   AC1009 (R12):  0 BLOCK, 8 layer, 2 name, 70 flags, 10 20 30 base point, 3 name, [1 xref path] ... entities ... 0 ENDBLK, 8 layer
//   AC1012 and later: 0 BLOCK, 5 handle, 330 owner (the block's BLOCK_RECORD handle), 100 AcDbEntity, 8 layer, 100 AcDbBlockBegin, 2 name, 70 flags,
//                  10 20 30 base point, 3 name, [1 xref path] ... entities ... 0 ENDBLK, 5 handle, 330 owner, 100 AcDbEntity, 8 layer, 100 AcDbBlockEnd
// Flags (70): 1 anonymous, 2 has attribute definitions, 4 external reference, 8 external reference overlay, 16 externally dependent, 32 resolved
// external reference, 64 referenced external reference; a value outside 0..127 is refused. A block name is 1 to 255 characters, none of the characters
// < > / \ " : ; ? * | , = ` , except that a name may start with * (the special and anonymous blocks, such as *Model_Space), and two names that differ
// only in the case of ASCII letters are the same name.
struct BlockDef {
  std::string name;
  std::string layer = "0";
  int flags = 0;
  double base_x = 0, base_y = 0, base_z = 0;
  std::string xref_path;          // group 1; written only when it is not empty; needs flag 4 or 8, and flag 4 or 8 needs a path
  std::string handle;             // BLOCK handle (5), owner (330) and ENDBLK handle (5): required from AC1012 on, not written in AC1009
  std::string owner;
  std::string end_handle;
  std::vector<std::vector<Group>> entities;  // each record starts with its code-0 group; never BLOCK, ENDBLK, SECTION, ENDSEC or EOF
};
bool IsValidBlockName(const std::string& name);
// One BLOCK ... ENDBLK pair per definition, in the order given, for the release `version`. Fails for an unknown release, an invalid or repeated name,
// flags out of range or inconsistent with the xref path, a missing handle or owner (AC1012 and later), or a malformed entity record.
bool BuildBlocksSection(const std::vector<BlockDef>& blocks, const std::string& version, Section& out, std::string* error = nullptr);
// The inverse; accepts both layouts (the handle groups are read when present). Fails for a group before the first record, a record that is neither BLOCK nor
// ENDBLK outside a block, a BLOCK inside a block, a block without ENDBLK or an ENDBLK without BLOCK, a BLOCK without name or with two 2 groups, a group 3
// that differs from the name, an invalid or repeated name, a bad flags value, an ENDBLK whose owner differs from the BLOCK's, and the xref rule above.
bool ParseBlocksSection(const Section& section, std::vector<BlockDef>& out, std::string* error = nullptr);

// ---- OBJECTS ownership -----------------------------------------------------------------------------------------------------------
// Objects are records with a handle (5) and an owner handle (330). The root is the one DICTIONARY whose owner is "0" (the named object
// dictionary). OrderObjects returns the objects in a stable heap order: the root first and every object after the object that owns it
// (an owner outside OBJECTS, such as an entity or a table entry, places no constraint). Fails for no root, two roots, a missing or
// duplicate handle, or an ownership cycle.
bool OrderObjects(const std::vector<Record>& objects, std::vector<Record>& ordered, std::string* error = nullptr);
bool IsObjectHeapOrdered(const std::vector<Record>& objects, std::string* error = nullptr);
// Whole-file checks used by Write: a BLOCKS section parses (ParseBlocksSection); unique handles; every owner (330) of an OBJECTS record is "0" or a handle defined in the file; the
// objects a DICTIONARY lists (350 and 360 groups) are owned by it (their 330 is the dictionary's handle); every object or entity type
// that is not a standard one is declared by a CLASS record (1 = record name, 2 = C++ class name, both non-empty) in CLASSES.
bool CheckFile(const File& file, std::string* error = nullptr);
bool IsStandardObjectType(const std::string& type);

}  // namespace dino8::kernel::dxf
