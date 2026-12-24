// Data types of the bim4 geometry residual family (batch splitbim). The tables themselves are GENERATED into data/fam_bimgeom_data.h by
// tools/xo/family_harness/gen_bim_geom.py; the checks that read them are in fam_bimgeom_support.h.
#pragma once

#include <vector>

namespace fambg {

struct Pt {
  double x, y;
};
struct Edge {
  int sloped;
  double slope;
};
struct RoofCase {
  const char* label;
  std::vector<Pt> fp;
  std::vector<Edge> e;
  int nfacets;
  std::vector<double> facet_plan;  // plan area of the facet on each edge (0: no facet)
  double volume, surface, ridge, rel_tol;
};
struct RoofRefusal {
  const char* label;
  std::vector<Pt> fp;
  std::vector<Edge> e;
  double overhang;
};
struct RoofOverhang {
  const char* label;
  std::vector<Pt> fp;
  std::vector<Edge> e;
  std::vector<double> ov;  // overhang per edge
  double volume, ridge, outline, rel_tol;
};
struct WallCase {
  const char* label;
  std::vector<Pt> fp;
  std::vector<Edge> e;
  double eave, base;
  Pt a, b;
  double area, tol;
};
struct OpenCase {
  const char* label;
  double slope, t;       // slope of the host plane, normal thickness
  double plan, face;     // area of the sketch seen in plan, area of the sketch on the face
  double perp_vol, perp_shift, vert_vol, tol;
};
struct CeilCase {
  const char* label;
  std::vector<Pt> outer;
  std::vector<std::vector<Pt>> holes;
  double slope, area, tol;
};
struct Seg {
  Pt a, b;
};
struct FaceExp {
  double gross, net;
  int holes;
};
struct RoomCase {
  const char* label;
  std::vector<Seg> segs;
  std::vector<FaceExp> faces;
  double total, tol;
};
struct StackCase {
  double fin, core, fout;
  double d[4];  // distance from the centre line to the room boundary: finish face, centre, core face, core centre
  double tol;
};
struct RoomOffCase {
  const char* label;
  double st[4][3];  // fin, core, fout of the walls S, E, N, W of a 10 x 6 plan
  int opt;
  double area, tol;
};
struct OffCase {
  const char* label;
  std::vector<Pt> poly;
  std::vector<double> dist;
  int ok;
  double area;
  std::vector<Pt> verts;
  double tol;
};

}  // namespace fambg
