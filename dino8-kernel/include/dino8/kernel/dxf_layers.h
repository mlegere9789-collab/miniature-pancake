#pragma once

#include <string>
#include <vector>

#include "dino8/kernel/dxf_doc.h"

namespace dino8::kernel::dxf {

// Removing chosen layers from a DXF document, for a CAD file that was imported and is cleaned up before use.
//
// Layer names are compared without regard to the case of ASCII letters (as in the DXF reference). A record's layer is its group code 8; a record without one is
// on layer "0". What is removed for each chosen layer:
//   * its entry in the LAYER table (the entry count, group 70 of the table, follows);
//   * every entity record of the ENTITIES section on it, and every entity record of a block definition (between BLOCK and ENDBLK) on it;
//   * a POLYLINE, or an INSERT whose group 66 is not 0 (attributes follow), goes with all the VERTEX / ATTRIB records after it and its SEQEND. Only the layer of
//     the first record decides: the vertices of a polyline that stays are never removed, whatever layer they name;
//   * the BLOCK and ENDBLK records of a definition stay (they are structure, not entities); when their layer is a removed one it becomes "0".
// Nothing else is touched (order and content of the remaining records, other sections, the header). Layers "0" and "Defpoints" cannot be removed; neither can the
// current layer ($CLAYER in HEADER); a name that is not in the LAYER table, an empty list and a document without a LAYER table are refused. The call is all or
// nothing: on refusal the document is unchanged and `error` says why (naming the layer).
struct DeleteLayersReport {
  int layers_removed = 0;           // distinct layers
  int entities_removed = 0;         // entities of ENTITIES (a polyline with its vertices counts once)
  int block_entities_removed = 0;   // entities inside block definitions
};
bool DeleteLayers(File& file, const std::vector<std::string>& layers, DeleteLayersReport* report = nullptr, std::string* error = nullptr);

}  // namespace dino8::kernel::dxf
