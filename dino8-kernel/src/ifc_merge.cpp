#include "dino8/kernel/ifc_merge.h"

#include <set>

#include "dino8/kernel/ifc_writer.h"

namespace dino8::kernel {

bool MergeIfcElements(std::vector<IfcMergeElement>& project, const std::vector<IfcMergeElement>& imported, const std::string& seed, IfcMergeReport* report, std::string* error) {
  std::set<std::string> taken;
  for (const IfcMergeElement& e : project) taken.insert(e.global_id);
  for (const IfcMergeElement& e : imported) taken.insert(e.global_id);
  IfcMergeReport local;
  std::set<std::string> originals;
  std::vector<IfcMergeElement> added;
  for (size_t i = 0; i < imported.size(); ++i) {
    const std::string& original = imported[i].global_id;
    if (!IfcGuidIsValid(original)) local.notes.push_back("element " + std::to_string(i) + ": original id \"" + original + "\" is not a valid IFC GlobalId, kept as External IFC ID");
    if (!originals.insert(original).second) local.notes.push_back("element " + std::to_string(i) + ": original id \"" + original + "\" occurs more than once in the file");
    std::string candidate;
    int k = 0;
    for (;; ++k) {
      if (k > 1000) {
        if (error) *error = "no free GlobalId found for element " + std::to_string(i);
        return false;
      }
      candidate = IfcGuid(seed + "/" + std::to_string(i) + "/" + original + "/" + std::to_string(k));
      if (IfcGuidIsValid(candidate) && taken.count(candidate) == 0) break;
      ++local.retried;
    }
    taken.insert(candidate);
    IfcMergeElement e;
    e.global_id = candidate;
    e.external_id = original;
    e.name = imported[i].name;
    added.push_back(std::move(e));
    ++local.imported;
  }
  project.insert(project.end(), added.begin(), added.end());
  if (report) *report = local;
  return true;
}

}  // namespace dino8::kernel
