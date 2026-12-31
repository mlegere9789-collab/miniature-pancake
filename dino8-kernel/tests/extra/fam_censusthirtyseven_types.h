// Data types of the census37 family (settings of the 2D drafting registry); see tools/xo/family_harness/gen_censusthirtyseven.py.
#pragma once

#include <vector>

namespace fam_censusthirtyseven {

// group: "c2" accepted-value cases, "c3" refused-value cases. via: 0 setting by text, 1 setting by number, 2 the application's own update.
// result: 0 accepted, 1 unknown, 2 read-only, 3 wrong type, 4 out of range. after: the value text after the attempt.
struct SetCase {
  const char* group;
  int via;
  const char* input;
  int result;
  const char* after;
};

// kind: 0 whole number, 1 real, 2 text. ro: read-only. saved: written to the drawing text. defaults are in the text form of the value ("%.17g" for numbers).
// seed: a valid value other than the default and its canonical text. save_line: the line of the drawing text after the seed was stored ("" when the setting is not saved).
// reload_fresh: the value a fresh store shows after loading that text. reload_kept: the value of a store holding the seed after loading an empty drawing text.
struct VarSpec {
  const char* row;
  const char* name;
  int kind;
  int ro;
  int saved;
  const char* default_imperial;
  const char* default_metric;
  const char* seed;
  const char* seed_after;
  const char* save_line;
  const char* reload_fresh;
  const char* reload_kept;
  std::vector<SetCase> sets;
};

}  // namespace fam_censusthirtyseven
