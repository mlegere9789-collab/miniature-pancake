#pragma once

#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/ifc_writer.h"

namespace dino8::kernel {

// Updating the elements of a project from an IFC file (STEP text) by GlobalId: the name, property values and classification references of an element come from
// the file; everything else about the element (its geometry, colour, layer ...) is none of the file's business and is never read or changed.
//
// The file is read as ISO 10303-21 text (entities may run over several lines). An element of the file is any entity whose first attribute is a quoted
// 22-character GlobalId, other than relationships (names starting IFCREL), IFCPROPERTYSET and IFCELEMENTQUANTITY; its name is its third attribute (IfcRoot.Name,
// "" when unset). Property values are read from IfcPropertySingleValue entities reached through IfcRelDefinesByProperties -> IfcPropertySet; the key of a property
// is "<set name>/<property name>".
//   IfcLabel, IfcText, IfcIdentifier and IfcDescriptiveMeasure values give their text (STEP escapes decoded: '' is a quote, \\ a backslash, \X2\hhhh..\X0\ UTF-16
//   units), IfcBoolean gives "true" / "false", IfcInteger its decimal digits, IfcReal and the other measure types its shortest text that reads back as the
//   same double (std::to_chars: the shorter of the fixed and the scientific form, fixed on a tie: "0.25", "2" for 2.0, "1e-05", "1e+05"), an unset value ($) gives "", a measure whose text is not a number gives that text as it is. Quantities (IfcElementQuantity) are not properties and are not read.
// Classification references come from IfcRelAssociatesClassification -> IfcClassificationReference (identification = attribute 2, name = attribute 3, the
// classification system name = the Name (attribute 4) of the IfcClassification it refers to; a reference without a classification has the system "").
struct UpdElement {
  std::string global_id;
  std::string name;
  std::map<std::string, std::string> properties;  // "<set>/<property>" -> text (numbers as in the list above)
  std::vector<IfcClassRef> classifications;
  bool locked = false;                            // a locked element is never updated
  std::map<std::string, std::string> other;       // geometry, colour, layer ...: never read or changed by the update
};

struct IfcUpdateReport {
  int matched = 0;               // elements of the file found in the project (by GlobalId, exact text)
  int updated = 0;               // matched, unlocked elements where something changed
  int locked_skipped = 0;        // matched elements that are locked (never changed, even where the file differs)
  int changed_names = 0;
  int changed_properties = 0;    // properties set to another value or added
  int changed_classifications = 0;  // references replaced or added
  int not_in_project = 0;        // elements of the file that the project does not have (they are not added)
  int not_in_file = 0;           // project elements the file does not mention (they are kept, never deleted)
};

// Applies the file to the project. A matched unlocked element: its name becomes the file's name when the file gives a name (not $) and it differs; each property
// of the file is set (replaced or added) when its text differs, properties the file does not mention stay; each classification reference of the file replaces the
// project's reference of the same system (same system name, compared exactly) or is added when there is none (when the project has several references of that system the first one is replaced), references of other systems stay. Fails (project
// untouched, message) when the text is not a STEP file with a DATA section, a line is not an entity, or a reference points at nothing.
bool UpdateFromIfc(std::vector<UpdElement>& project, const std::string& ifc_text, IfcUpdateReport* report = nullptr, std::string* error = nullptr);

// The text a STEP string literal (with its quotes) stands for, and the shortest text of a double that reads back as itself (see above); exposed because both are
// part of the contract above.
std::string IfcDecodeStepString(const std::string& literal);
std::string IfcShortestReal(double v);

}  // namespace dino8::kernel
