// Data types of the rhinogeom family (kernel geometry rows of the Rhino lane). The tables are GENERATED into data/fam_rhinogeom_data.h by
// tools/xo/family_harness/gen_rhinogeom.py; the checks that read them are in fam_rhinogeom_tests.cpp.
#pragma once

#include <vector>

namespace fam_rhinogeom {

struct V3 {
  double x, y, z;
};
struct P2d {
  double x, y;
};
struct DpCase {
  const char* label;
  std::vector<P2d> pts;
  double tol;
  std::vector<int> kept;       // indices kept when the first of equal worst distances is taken (the rule)
  std::vector<int> kept_last;  // what taking the last of them would keep (differs on the tie cases)
};
struct HypFrame {
  V3 center, transverse, conjugate;
  double a, b;
};
struct HypBuildCase {
  const char* label;
  int kind;  // 0 foci and a point, 1 vertices and a focus, 2 coefficients
  V3 in1, in2, in3, hint;
  double coeff_a, coeff_b;
  bool ok;
  HypFrame expect;
};
struct Sample {
  double t;
  V3 p;
};
struct HypArcCase {
  const char* label;
  HypFrame frame;
  int branch;
  double r;
  bool ok;
  std::vector<V3> cps;
  std::vector<double> ws;
  std::vector<Sample> samples;
  V3 f1, f2;
};
struct MeetCase {
  const char* label;
  V3 a0, a1, b0, b1;
  double tol;
  bool ok;
  V3 point, na0, na1, nb0, nb1;
  int moved_a, moved_b;
};
struct GrevilleCase {
  const char* label;
  int degree;
  std::vector<V3> cps;
  std::vector<double> ws, knots;
  bool ok;
  std::vector<double> g;
  std::vector<V3> pts;
};
struct ProjectCase {
  const char* label;
  int degree;
  std::vector<V3> cps;
  std::vector<double> ws, knots;
  V3 origin, normal;
  std::vector<V3> projected;
  std::vector<Sample> samples;
};
struct ChainSeg {
  V3 a, b;
};
struct ChainCase {
  const char* label;
  std::vector<ChainSeg> segs;
  double tol;
  std::vector<std::vector<int>> chains;
};
struct LengthCase {
  const char* label;
  int degree;
  std::vector<V3> cps;
  std::vector<double> ws;
  bool ok;
  double value;
};
struct PolygonCase {
  const char* label;
  std::vector<V3> pts;
  double tol;
  bool ok;
  double area;
  V3 centroid;
};
struct MeshVolumeCase {
  const char* label;
  std::vector<V3> verts;
  std::vector<std::vector<int>> faces;
  double volume;
};

}  // namespace fam_rhinogeom
