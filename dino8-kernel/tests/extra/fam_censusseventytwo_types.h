// Case types of the census72 family (stories, level constraints, attribute records, properties, schedules and their exchange).
// Namespace fam_censusseventytwo only; the generated tables in data/fam_censusseventytwo_data.h use these types.
#pragma once

#include <string>
#include <vector>

namespace fam_censusseventytwo {

// One step of a script: the command letter (see the support header), its arguments, whether it reports true, the text it should give and, for a
// refusal, a fragment the message must hold.
struct Step {
  char cmd;
  std::vector<std::string> a;
  bool ok;
  std::string out;
  std::string msg;
};

struct ScriptCase {
  std::string row, clause, label;
  std::vector<Step> steps;
};

struct CalcCase {
  std::string row, clause, label, op;
  std::vector<std::string> args;
  bool ok;
  std::string out, msg;
};

struct SchedCase {
  std::string row, clause, label, kind;
  std::vector<std::vector<std::string>> els;
  bool ok;
  std::string out, msg;
};

struct TableCase {
  std::string row, clause, label, fmt, name;
  std::vector<std::string> head;
  std::vector<std::vector<std::string>> rows, totals;
  std::string expect;
};

struct ImportCase {
  std::string row, clause, label, text;
  bool ok;
  std::string out, msg;
};

}  // namespace fam_censusseventytwo
