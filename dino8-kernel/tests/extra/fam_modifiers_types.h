// Data types of the modifiers family (closed-form stack-modifier models on point lists and polygon soups); see
// tools/xo/family_harness/gen_modifiers.py. One Case is one table row; which fields a test reads depends on the operation (see Run in
// fam_modifiers_support.h).
#pragma once

#include <utility>
#include <vector>

namespace fam_modifiers {

struct P3 {
  double x, y, z;
};

// chk bits: 1 = exp_pts is expected, 2 = exp_faces is expected, 4 = exp_w is expected. mask bits (against num): 1 V, 2 E, 4 F, 8 area, 16 volume,
// 32, 64, 128 lowest x, y, z and 256, 512, 1024 highest x, y, z of the used vertices (num then has 11 entries).
struct Case {
  const char* label;
  std::vector<P3> pts;
  std::vector<std::vector<int>> faces;
  std::vector<double> prm;
  std::vector<P3> aux;
  std::vector<double> w1, w2;
  std::vector<std::vector<double>> bones;  // pivot (3), axis (3), translation (3), angle
  std::vector<std::vector<std::pair<int, double>>> bw;
  int throws;
  double tol;
  int chk;
  int mask;
  std::vector<double> num;
  std::vector<P3> exp_pts;
  std::vector<std::vector<int>> exp_faces;
  std::vector<double> exp_w;
};

}  // namespace fam_modifiers
