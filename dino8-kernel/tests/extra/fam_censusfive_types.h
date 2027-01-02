// Case types of the census5 family (filter-rule operators, phase status and phase filters, decimal dimension text).
// Namespace fam_censusfive only; the generated tables in data/fam_censusfive_data.h use these types.
#pragma once

#include <string>
#include <vector>

namespace fam_censusfive {

// one value of a parameter or an operand: kind 0 absent, 1 number, 2 text
struct FilterValue {
  int kind;
  double number;
  const char* text;
};

struct FilterCase {
  const char* label;
  const char* clause;
  const char* op;  // the name of a dino8::kernel::bimdoc::Op value, see fam_censusfive_support.h
  FilterValue field;
  FilterValue operand;
  bool expect;
};

struct PhaseStatusCase {
  const char* created;
  const char* demolished;  // empty: never demolished
  const char* view;
  const char* status;  // New, Existing, Demolished, Temporary, or "-" for no status
};

struct PhaseElementCase {
  const char* id;
  const char* created;
  const char* demolished;
};

struct PhaseKeepCase {
  const char* view;
  const char* preset;
  std::vector<const char*> allowed;  // the statuses the preset keeps
  std::vector<const char*> ids;      // the ids kept, in input order
  std::vector<const char*> statuses;  // the status of each kept id
};

// the fields of a dimension text style, in the order of dino8::kernel::bim8::DimTextStyle
struct DimStyleFields {
  int dimlunit;
  int dimdec;
  double dimrnd;
  double dimlfac;
  int dimzin;
  int dimfrac;
  const char* prefix;
  const char* suffix;
  int dimaunit;
  int dimadec;
  bool dimalt;
  int dimaltu;
  int dimaltd;
  double dimaltf;
  double dimaltrnd;
  int dimaltz;
  const char* altprefix;
  const char* altsuffix;
  bool alt_below;
};

struct DimCase {
  const char* label;
  const char* clause;
  DimStyleFields style;
  double measured;
  const char* primary;
  const char* alternate;
  const char* full;
};

struct ValidCase {
  const char* label;
  const char* clause;
  const char* field;  // the style field set to `value` in an otherwise valid style
  double value;
  bool valid;
};

}  // namespace fam_censusfive
