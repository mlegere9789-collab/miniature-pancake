#pragma once

#include <string>
#include <vector>

#include "dino8/kernel/dxf_doc.h"

namespace dino8::kernel::dxf {

// Handles of a DXF document and the next-handle seed ($HANDSEED), after the public DXF reference.
//
// A handle is group code 5 of a record (code 105 in a DIMSTYLE table entry, where code 5 is a block name), written as hexadecimal text of 1 to 16 digits;
// the value 0 is not a handle. Handles are compared by value (so "1f" and "1F" are the same handle). They are found in the records of the TABLES, BLOCKS,
// ENTITIES and OBJECTS sections (the table itself, its entries, BLOCK and ENDBLK records, entities, objects). The seed is the value group of "9 $HANDSEED" in the
// HEADER section (group code 5, hexadecimal); it is the next handle to hand out, so it has to be greater than every handle in the file.
struct HandleScan {
  struct Entry {
    std::string section;
    std::string record_type;
    std::string text;           // as written in the file
    unsigned long long value = 0;
  };
  std::vector<Entry> handles;   // file order
  std::vector<std::string> invalid;     // texts that are not a handle (empty, non-hexadecimal, 0, more than 16 digits)
  std::vector<std::string> duplicates;  // texts of later records whose value was already taken (each repeated record is listed)
  unsigned long long max_handle = 0;
  bool has_seed = false;        // a $HANDSEED with a value group of code 5 is present
  bool seed_valid = false;      // ... and it is a handle value
  unsigned long long seed = 0;
};

bool ParseHandle(const std::string& text, unsigned long long& value);  // false for empty, non-hexadecimal, zero or more than 16 digits
std::string FormatHandle(unsigned long long value);                    // upper-case hexadecimal without leading zeros ("1F", "A3"); value 0 gives "0"

HandleScan ScanHandles(const File& file);

// Whole-file rule: every handle valid, no handle twice, and, when the file has any handle, a $HANDSEED that is a valid handle value greater than every handle.
// A file without any handle needs no seed. On failure the message names the first problem (the handle text for an invalid or repeated one).
bool CheckHandles(const File& file, std::string* error = nullptr);

// Gives a new handle to every record of the ENTITIES section and of the BLOCKS section (BLOCK, entities and ENDBLK) that has none: the handles are the
// values seed, seed + 1, ... in file order (sections in file order, records in order) where the starting value is the larger of the existing seed (when it is
// valid) and one more than the greatest handle in the file (1 for a file without handles). The group "5 <HANDLE>" is inserted directly after the record's
// type group, in the form FormatHandle gives. Handles that already exist are never changed. Afterwards $HANDSEED is the value after the last one used (or the
// starting value when none was needed), written with FormatHandle: it is created at the end of HEADER when missing, and the HEADER section is created when the
// file has none. The release must be AC1012 or later (earlier releases have no handles). Fails, leaving the file unchanged, for an earlier release, for an
// invalid or repeated handle, and when the handle values would exceed 16 hexadecimal digits. `assigned` receives the number of handles given.
bool AssignMissingHandles(File& file, int* assigned = nullptr, std::string* error = nullptr);

}  // namespace dino8::kernel::dxf
