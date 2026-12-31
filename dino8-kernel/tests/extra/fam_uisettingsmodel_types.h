// Data type of the UI settings family (the kernel's own settings, keymap, workspace and properties-editor model);
// see tools/xo/family_harness/gen_uisettings.py.
#pragma once

#include <string>
#include <vector>

namespace fam_uisettingsmodel {

// group: 1 main case, 2 edge case, 3 refusal, 4 undo and redo. script: one command per line; expected: the oracle transcript.
struct Case {
  const char* label;
  int group;
  const char* script;
  const char* expected;
};

}  // namespace fam_uisettingsmodel
