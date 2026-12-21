#pragma once

#include <map>
#include <string>
#include <vector>

namespace dino8::kernel {

// A file naming standard made of ordered attributes (fields) joined by a separator, as the UK national annex to ISO 19650-2 does it:
//   Project - Originator - Volume - Level - Type - Role - Number     e.g.  PRJ-ABC-ZZ-01-DR-A-0001.dwg
// Each field has a key, a length range, the character classes it may use (upper case letters, lower case letters, digits) and optionally the list of codes
// it may take (exact match). A file name is the fields in order, the separator between them, then the extension (everything from the last '.', kept as it is).
struct NameField {
  std::string key;
  size_t min_len = 1, max_len = 8;
  bool upper = true, lower = false, digits = true;
  std::vector<std::string> codes;  // when not empty the value must be one of these
};

struct NamingStandard {
  std::vector<NameField> fields;
  char separator = '-';
};

// project 2-6, originator 3-6, volume 2, level 2, type 2, role 1-2 (upper case letters and digits; role letters only), number 4 digits.
NamingStandard Iso19650Standard();

bool ValidateStandard(const NamingStandard& standard, std::string* error = nullptr);
bool ValidateFieldValue(const NameField& field, const std::string& value, std::string* error = nullptr);

// The name from one value per field key (extra keys are ignored, a missing or invalid value fails); `extension` is "" or one dot and a name (no further dot, no slash).
bool BuildName(const NamingStandard& standard, const std::map<std::string, std::string>& values, const std::string& extension, std::string& out, std::string* error = nullptr);
// The inverse: fails unless the name has exactly the fields, each valid.
bool ParseName(const NamingStandard& standard, const std::string& file_name, std::map<std::string, std::string>& values, std::string& extension, std::string* error = nullptr);

struct RenameEntry {
  std::string from, to;  // paths
};
struct FolderReport {
  std::vector<RenameEntry> renamed;
  std::vector<std::string> kept;  // files whose name already follows the standard
  std::string error;
};

// Applies the standard to the regular files of `folder` (and of its subfolders when `recursive`): a file whose name already follows the standard is kept (and its
// number is not used again); every other file gets the fixed values of `common` and the next free number of the field `counter_key` (zero padded to the field's
// minimum length, counting from `first`), in the order of the old names, keeping its extension. A number is free when no file of that folder already has the
// resulting name. Numbers count per folder. With `dry_run` nothing is renamed. Fails (renaming nothing further) when the standard or the common values are not valid,
// the counter field is not all digits, a number outgrows the field, or a rename fails.
bool ApplyNamingToFolder(const NamingStandard& standard, const std::string& folder, const std::map<std::string, std::string>& common, const std::string& counter_key, long first, bool recursive,
                         bool dry_run, FolderReport& report);

}  // namespace dino8::kernel
