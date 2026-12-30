// Case types of the census10 family (Dynamo-style maths, vector and point components of the Dino Flow engine).
// Namespace fam_censusten only; the generated tables in data/fam_censusten_data.h use these types.
#pragma once

#include <vector>

namespace fam_censusten {

struct V3 {
  double x;
  double y;
  double z;
};

// A component with up to three number inputs and one number output. int_mask bit i = input i is fed as an integer.
struct ScalarCase {
  const char* label;
  const char* clause;
  int nin;
  double in[3];
  unsigned int_mask;
  double want;
  double tol;
  bool refuse;  // the node reports an error and gives no output
};

struct SeriesCase {
  const char* label;
  const char* clause;
  double start;
  double step;
  int count;
  bool compact;    // compact: want holds only the first and the last item
  int want_count;  // the number of items that must come out
  std::vector<double> want;
  double tol;
};

struct SumCase {
  const char* label;
  const char* clause;
  std::vector<double> items;
  double sum;
  std::vector<double> partial;
  double tol;
};

// Vector components: nin vector inputs (a, b); unit = -1 leave the Unitize input unwired, 0 or 1 set it.
struct VecCase {
  const char* label;
  const char* clause;
  int nin;
  V3 a;
  V3 b;
  int unit;
  bool has_vec;
  V3 want_vec;
  bool has_num;
  double want_num;
  bool refuse;
  double tol;
};

// Construct Point: the first nset coordinates are given, the rest stay unwired; want is the point.
struct PointCase {
  const char* label;
  const char* clause;
  int nset;
  V3 in;
  V3 want;
};

struct SplitCase {
  const char* label;
  const char* clause;
  V3 p;
};

}  // namespace fam_censusten
