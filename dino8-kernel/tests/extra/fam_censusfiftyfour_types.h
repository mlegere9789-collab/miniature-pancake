// Case types of the census54 family (document commands and transformation scripts). Namespace fam_censusfiftyfour only; the generated tables in
// data/fam_censusfiftyfour_data.h use these types.
#pragma once

#include <string>
#include <vector>

namespace fam_censusfiftyfour {

// One scripted call of the document model: the command line, whether it is accepted, the message wanted (the refusal, or the model's answer to an accepted call), the index
// of the expected document text after it and before it, the undo and redo depths after it and before it, and whether it is an undo step.
struct DocStep {
  const char* cmd;
  bool ok;
  const char* msg;
  int dump;
  int prev;
  int uprev;   // the text expected after one undo of this call: the text before it, with the clipboard of the text after it
  int undo;
  int redo;
  int prev_undo;
  int prev_redo;
  bool rec;
};
using DocCase = std::vector<DocStep>;
struct DocRow {
  const char* row;
  std::vector<DocCase> cases;
};

// One line of a transformation script: accepted or not, the message wanted, and the number of active steps after it.
struct GdlStep {
  const char* cmd;
  bool ok;
  const char* msg;
  int count;
};
struct Probe {
  double x, y, z;
};
struct GdlCase {
  std::vector<GdlStep> steps;
  std::vector<Probe> images;   // the images of the three probe points (0 0 0), (1 2 3), (-4.5 0.25 7) after the script
};
struct GdlRow {
  const char* row;
  std::vector<GdlCase> cases;
};

}  // namespace fam_censusfiftyfour
