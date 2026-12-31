// Case types of the census89 family (workspace layout model: tabs, panels, toolbars, palettes and the ribbon minimize state).
// Namespace fam_censuseightynine only; the generated tables in data/fam_censuseightynine_data.h use these types.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace fam_censuseightynine {

// Step operations of a row script.
enum Op { kVis = 0, kAdd = 1, kRem = 2, kMov = 3, kMin = 4, kCyc = 5, kReset = 6, kUndo = 7, kRedo = 8, kFill = 9, kLoad = 10, kRound = 11 };

// One scripted step with the result the oracle expects after it: ok flag, message, undo and redo depth, a count (buttons filled, lines
// refused by a load), and the text of the minimize line plus the lines of the row's item.
struct Step {
  int op;
  const char* a;
  int b;
  int c;
  bool ok;
  const char* message;
  int undo;
  int redo;
  int num;
  const char* lines;
};

// What the declared layout holds at one place: kind code (0 tab, 1 panel, 2 toolbar, 3 palette), name, parent, buttons.
struct ItemDecl {
  int kind;
  const char* name;
  const char* parent;
  std::vector<const char*> buttons;
};

// One Register row: the item it is about (index into the declared items, -1 for the ribbon minimize rows), the panels the item
// must hold in order (tabs and palettes) and the script.
struct RowDecl {
  int item;
  std::vector<const char*> children;
  const std::vector<Step>* script;
};

}  // namespace fam_censuseightynine
