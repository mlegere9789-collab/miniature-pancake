#pragma once

#include <string>
#include <vector>

namespace dino8::kernel {

// Merging the elements of an IFC file into the running project. The project's own elements are never changed. Every imported element is appended with a
// NEW IFC GlobalId (so that the same file can be merged again and so that two files that share ids cannot overwrite one another), and the GlobalId it had in
// its file is kept as its "External IFC ID" (`external_id`), exactly as it was written there (also when it is not a valid GlobalId; the report says so).
//
// The new id of the i-th imported element (counting from 0) is the first valid candidate of the sequence IfcGuid(seed + "/" + i + "/" + original + "/" + k),
// k = 0, 1, 2 ..., that no element of the project, no original id of this import and no id given earlier in this merge already has; so a merge with the same
// seed and the same input always gives the same ids, and a merge into a project that holds the earlier result gives other ids.
struct IfcMergeElement {
  std::string global_id;    // GlobalId in the project
  std::string external_id;  // GlobalId in the file it was imported from; empty for an element that was not imported
  std::string name;
};

struct IfcMergeReport {
  int imported = 0;
  int retried = 0;                     // candidates dropped because the id was taken
  std::vector<std::string> notes;      // one line per original id that is not a valid GlobalId, and per original that occurs twice
};

bool MergeIfcElements(std::vector<IfcMergeElement>& project, const std::vector<IfcMergeElement>& imported, const std::string& seed, IfcMergeReport* report = nullptr, std::string* error = nullptr);

}  // namespace dino8::kernel
