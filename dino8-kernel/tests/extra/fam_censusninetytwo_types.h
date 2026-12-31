// Case types of the census92 family (formula functions and the instance outline model). Namespace fam_censusninetytwo only; the generated tables in
// data/fam_censusninetytwo_data.h use these types.
#pragma once

#include <vector>

namespace fam_censusninetytwo {

// An argument or a result: t text, n number, i plus infinity, m minus infinity, a not a number, '-' nothing.
struct Arg {
  char t;
  double n;
  const char* s;
};

struct FCase {
  const char* fn;
  std::vector<Arg> args;
  bool ok;
  Arg res;
};

struct FormulaRow {
  const char* row;
  const char* fn;
  std::vector<FCase> values, arity, types, domain, spell, edge;
};

// One command of a script: the reply wanted (exact text for a success, the leading "<command>: " for a refusal), the model text afterwards and the two list depths.
struct OStep {
  const char* cmd;
  bool ok;
  const char* msg;
  const char* dump;
  int undo;
  int redo;
};

struct OScript {
  const char* label;
  std::vector<OStep> steps;
};

struct OutlineRow {
  const char* row;
  std::vector<OScript> eff, ref, und;
};

}  // namespace fam_censusninetytwo
