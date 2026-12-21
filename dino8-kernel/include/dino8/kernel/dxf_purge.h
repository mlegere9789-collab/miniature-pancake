#pragma once

#include <string>
#include <vector>

#include "dino8/kernel/dxf_doc.h"

namespace dino8::kernel::dxf {

// PURGE for a DXF document: removes the definitions that nothing uses, so that a file that had objects erased no longer carries their layers, block
// definitions, linetypes and text styles. Erasing an entity alone never removes a definition; only PurgeUnreferenced does.
//
// A definition is in use when
//   * layer:     an entity in ENTITIES or in a kept block (group 8), the layer group of a kept block's BLOCK record, or the layer of an entity of a
//                kept block names it; the HEADER variable $CLAYER names it; it is "0" or "DEFPOINTS";
//   * linetype:  an entity or a kept layer table entry (group 6) names it; $CELTYPE names it; it is BYLAYER, BYBLOCK or CONTINUOUS;
//   * text style: an entity (group 7) names it; $TEXTSTYLE names it; it is STANDARD;
//   * block:     an INSERT (or a DIMENSION, group 2 on both) names it from ENTITIES or from a kept block it can be reached from; blocks whose name starts with *
//                (*Model_Space, *Paper_Space, anonymous blocks) are always kept and their entities count as users;
//   * any table entry, or block (by its BLOCK handle or its BLOCK_RECORD handle, the owner 330), whose handle is named by a 330, 340, 350 or 360 group of an
//                OBJECTS record is in use.
// Names compare without regard to the case of ASCII letters. A block that nothing reaches goes first (with its BLOCK_RECORD table entry), and the layers,
// linetypes and styles that only it used are then purged in the same call (the passes repeat until nothing more goes). Entries are removed in file order; the
// entries that stay and everything else in the file keep their order and content (the BLOCK ... ENDBLK groups of a block that stays are copied as they are),
// the 70 counts of the tables are rewritten.
struct PurgeReport {
  std::vector<std::string> layers, linetypes, styles, blocks;  // names removed, in file order
  size_t Total() const { return layers.size() + linetypes.size() + styles.size() + blocks.size(); }
};

// False (file untouched, `error` says why) when the TABLES or BLOCKS section of the file does not parse.
bool PurgeUnreferenced(File& file, PurgeReport& report, std::string* error = nullptr);

}  // namespace dino8::kernel::dxf
