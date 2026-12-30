// Case types of the census24 family (Grasshopper maths, set, domain and rotation components). Namespace fam_censustwentyfour only.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace fam_censustwentyfour {

using Items = std::vector<std::string>;
using Numbers = std::vector<double>;

struct BinCase {
  const char* label;
  const char* clause;
  Numbers a;
  Numbers b;
  bool refuse;
  Numbers want;
  double tol;
};
struct UnCase {
  const char* label;
  const char* clause;
  double x;
  bool refuse;
  double want;
  double tol;
};
struct MajCase {
  const char* label;
  const char* clause;
  bool a;
  bool b;
  bool c;
  bool want;
};
struct ClampCase {
  const char* label;
  const char* clause;
  double x;
  double lo;
  double hi;
  bool refuse;
  double want;
};
struct ExtCase {
  const char* label;
  const char* clause;
  Numbers v;
  bool refuse;
  double lo;
  double hi;
};
struct WavCase {
  const char* label;
  const char* clause;
  Numbers v;
  Numbers w;
  bool refuse;
  double want;
  double tol;
};
struct CplxCase {
  const char* label;
  const char* clause;
  double re;
  double im;
  bool refuse;
  double arg;
  double mod;
  double tol;
};
struct TriCase {
  const char* label;
  const char* clause;
  double a;
  double b;
  double c;
  bool refuse;
  double ra;
  double rb;
  double rc;
  double tol;
};
struct Cell {
  double u0;
  double u1;
  double v0;
  double v1;
};
struct DomCase {
  const char* label;
  const char* clause;
  Cell d;
  int nu;
  int nv;
  bool refuse;
  long count;  // expected number of cells
  std::vector<Cell> cells;  // all expected cells, empty when only the count is pinned
  double tol;
};
struct FindDomCase {
  const char* label;
  const char* clause;
  std::vector<std::pair<double, double>> list;
  double x;
  bool refuse;
  int want;
};
struct PairCase {
  const char* label;
  const char* clause;
  Items a;
  Items b;
  Items want;
  bool want_flag;
};
struct SimCase {
  const char* label;
  const char* clause;
  Numbers list;
  double target;
  bool refuse;
  int index;
  double value;
};
struct SortCase {
  const char* label;
  const char* clause;
  Items in;
  Items want;
};
struct StreamCase {
  const char* label;
  const char* clause;
  std::vector<Items> streams;
  int gate;
  bool refuse;
  Items want;
};
struct Vec {
  double x;
  double y;
  double z;
};
struct RotCase {
  const char* label;
  const char* clause;
  Vec p;
  Vec c;
  Vec from;
  Vec to;
  bool refuse;
  Vec want;
  double tol;
};

}  // namespace fam_censustwentyfour
