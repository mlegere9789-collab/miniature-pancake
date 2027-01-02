#pragma once

#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/struct_calc.h"

namespace dino8::kernel {

// A library of named cross sections kept as a table file (CSV, RFC 4180, see csv_table.h) that people can open and edit, and that is read back as the
// library again.
//
// The table: the header record is exactly
//   name,area,ybar,depth,width,ix,iy,zx_top,zx_bottom,zx,zy,rx,ry,plastic_zx,j
// then one record per section in the order given, with the name and the 14 numbers of SectionProps in that order (the `valid` flag is not stored: every row of
// a table is a valid section). Numbers are written as the shortest decimal text that reads back as the same double, with "." as the decimal point, so reading the
// table back gives exactly the same values.
struct LibrarySection {
  std::string name;
  SectionProps props;
};

// Fails (text untouched, message names the section, 0 based) for an empty or duplicate name, a name with a line break, a section with valid == false, or a number
// that is not finite.
bool SectionsToCsv(const std::vector<LibrarySection>& sections, std::string& out, std::string* error = nullptr);

// Reads a table written by SectionsToCsv (or edited by hand: any order of rows, a byte order mark, CR LF or LF line ends, extra blanks inside numbers are not
// allowed). Fails (sections untouched, message with the row number) for a header that differs from the one above (names, order, count), a malformed record, a
// row with another number of fields, an empty or duplicate name, a number that is not a finite decimal number, a negative area, depth, width, ix or iy.
bool SectionsFromCsv(const std::string& text, std::vector<LibrarySection>& sections, std::string* error = nullptr);

// The library a program looks sections up in. Load replaces the whole content when the text is a valid table and changes nothing otherwise, so an edited file
// can be loaded again while the program runs and the new values are what Find returns at once.
class SectionLibrary {
 public:
  bool Load(const std::string& csv_text, std::string* error = nullptr);
  const SectionProps* Find(const std::string& name) const;  // exact, case-sensitive; nullptr when absent
  size_t Size() const { return sections_.size(); }
  std::vector<std::string> Names() const;                   // in table order

 private:
  std::vector<LibrarySection> sections_;
  std::map<std::string, size_t> index_;
};

}  // namespace dino8::kernel
