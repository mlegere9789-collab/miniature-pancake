// Case types of the census14 family (Grasshopper list, matrix, time and fillet components). Namespace fam_censusfourteen only.
#pragma once

#include <string>
#include <vector>

namespace fam_censusfourteen {

using Items = std::vector<std::string>;

struct MatCase {
  const char* label;
  const char* clause;
  std::vector<std::vector<double>> m;
  int i;
  int j;
  bool refuse;
  std::vector<std::vector<double>> want;
};
struct BlurCase {
  const char* label;
  const char* clause;
  std::vector<double> v;
  int radius;
  bool refuse;
  std::vector<double> want;
  double tol;
};
struct DelCase {
  const char* label;
  const char* clause;
  Items in;
  bool closed;
  Items want;
};
struct ReplCase {
  const char* label;
  const char* clause;
  Items in;
  std::vector<int> idx;
  Items repl;
  bool refuse;
  Items want;
};
struct MajCase {
  const char* label;
  const char* clause;
  Items in;
  bool refuse;
  const char* want;
};
struct SubCase {
  const char* label;
  const char* clause;
  Items a;
  Items b;
  bool want;
};
struct GateCase {
  const char* label;
  const char* clause;
  Items data;
  int gate;
  int outputs;
  bool refuse;
  std::vector<Items> want;
};
struct BranchData {
  std::vector<int> path;
  Items items;
};
struct SplitCase {
  const char* label;
  const char* clause;
  std::vector<BranchData> tree;
  std::vector<int> mask;
  std::vector<int> want_matched;  // positions in the input tree, in order
  std::vector<int> want_rest;
};
struct TimeCase {
  const char* label;
  const char* clause;
  double h;
  double m;
  double s;
  bool refuse;
  long days;
  int hour;
  int minute;
  double second;
  double tol;
};
struct FilletCase {
  const char* label;
  const char* clause;
  double a[2];
  double b[2];
  double c[2];
  double d;
  bool refuse;
  double t1[2];
  double t2[2];
  double centre[2];
  double radius;
  double tol;
};

}  // namespace fam_censusfourteen
