// The declared shapes of the data-model registry: kinds, property specs, type specs and collection specs (data only).
#pragma once

#include <string>
#include <vector>

namespace dino8::kernel::datamodel_census30 {

enum class Kind { Bool, Int, Float, Enum, Text };

struct PropSpec {
  std::string name;
  Kind kind;
  double lo;
  double hi;
  std::string def;    // canonical default text
  std::string items;  // comma separated items of an enum
  int max_len;        // longest text value
};

struct TypeSpec {
  std::string name;
  std::string base;  // empty for a root
  bool is_id;        // a datablock type
  bool abstract;     // cannot be created in a bank
  std::vector<PropSpec> props;
};

struct ManagerSpec {
  std::string name;
  std::string element;
};

}  // namespace dino8::kernel::datamodel_census30
