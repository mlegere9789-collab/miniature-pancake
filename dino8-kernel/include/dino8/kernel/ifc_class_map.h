#pragma once

#include <map>
#include <string>
#include <vector>

namespace dino8::kernel {

// The mapping table that decides in which category an element read from an IFC file lands: one entry per line, text form
//     <IFC class>[.<predefined type>] <TAB> <category>
// The class is an IFC entity name (compared without regard to case), the optional predefined type is an enumeration item of that class (compared without
// regard to case); the category is the rest of the line after the tab, with blanks at both ends removed, and has at least one character. Lines that are empty
// or whose first non-blank character is '#' are ignored. A table needs every key (class, or class and type) at most once, compared without regard to case.
//
// Lookup for an element of class C with predefined type T (T may be empty), first hit wins:
//   1. the entry "C.T" (when T is not empty);  2. the entry "C";
//   3. when C is one of the IFC4 special-case subtypes (IfcWallStandardCase, IfcWallElementedCase, IfcSlabStandardCase, IfcSlabElementedCase,
//      IfcColumnStandardCase, IfcBeamStandardCase, IfcMemberStandardCase, IfcPlateStandardCase, IfcDoorStandardCase, IfcWindowStandardCase,
//      IfcOpeningStandardCase) the same two steps for its supertype (IfcWall, IfcSlab, IfcColumn, IfcBeam, IfcMember, IfcPlate, IfcDoor, IfcWindow,
//      IfcOpeningElement);
//   4. the fallback category of the table (`fallback`, "Generic Models" unless the table text sets it with the entry "default<TAB>category"
//      -- the key "default" is not a class name) and `mapped` is false.
struct IfcClassMap {
  std::map<std::string, std::string> entries;  // lower-case key ("ifcwall" or "ifcwall.partitioning") -> category
  std::string fallback = "Generic Models";
};

// False (map untouched, `error` names the line, 1 based) for a line without a tab, an empty class or category, a predefined type that is empty after a dot,
// a class name with characters other than letters and digits, and a key that appears twice.
bool ParseIfcClassMap(const std::string& text, IfcClassMap& out, std::string* error = nullptr);

std::string IfcCategoryFor(const IfcClassMap& map, const std::string& ifc_class, const std::string& predefined_type = "", bool* mapped = nullptr);

// The supertype named above for a special-case subtype ("IfcWallStandardCase" -> "IfcWall"), compared without regard to case; "" for any other class.
std::string IfcSupertypeOf(const std::string& ifc_class);

}  // namespace dino8::kernel
