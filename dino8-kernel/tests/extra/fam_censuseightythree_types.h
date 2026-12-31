// Case types of the census83 family (canvas document commands and typed option objects).
// Namespace fam_censuseightythree only; the generated tables in data/fam_censuseightythree_data.h use these types.
#pragma once

#include <vector>

namespace fam_censuseightythree {

// One scripted run: mode 0 runs the lines on a Doc, mode 1 on an OptionSet. results has one word per line; dump is the expected text of the whole
// state afterwards (Python oracle). tag is effect (accepted forms), reject (refused forms), or undo (history walks).
struct Case {
  const char* row;
  const char* tag;
  int mode;
  std::vector<const char*> lines;
  std::vector<const char*> results;
  const char* dump;
};

// Setup lines, then Load of text: the oracle's count of bad lines and the dump of the state afterwards.
struct LoadCase {
  const char* row;
  int mode;
  std::vector<const char*> setup;
  const char* text;
  int bad;
  std::vector<const char*> after;
  std::vector<const char*> after_results;
  const char* dump;
};

}  // namespace fam_censuseightythree
