// SQ20 r3 test repair for row D8-GH-SURFACE-0069 (Rebuild Surface: refit a surface with point counts and degrees).
//
// Gaps the mutation gate found: the old test always gave all four numbers, so the stand-ins used when a port holds something that is not a number (4 and 4 control points,
// degrees 3 and 3) were never read, and the limits (200 control points, degree 11 per direction) were never probed. Oracles:
//  * The source is the bilinear patch z = x + y over [0,1]^2, which every clamped non-rational net of degree 1 or more can represent exactly (a degree-elevated plane), so every
//    rebuild below reports a deviation of 0 up to rounding (1e-9) and passes through (u, v, u + v).
//  * Counts 6 x 5 and degrees 2 x 2 are the numbers asked for; replacing exactly one of the four by text gives that one the stand-in: U Count text -> 4 x 5 degree 2 x 2,
//    V Count text -> 6 x 4, U Degree text -> degree 3 x 2 (6 > 3, 5 > 2), V Degree text -> degree 2 x 3 (5 > 3, 6 > 2). All four texts together -> 4 x 4 of degree 3 x 3.
//  * Nothing wired but the surface: the port defaults 4 x 4 points of degree 3 x 3. Degree 1 is a degree (2 points suffice for it): 3 x 3 of degree 1 x 1, 4 x 5 of degree 1 x 2, 2 x 4 of degree 1 x 3.
//  * Limits: 201 control points in U or V, degree 12 in U or V, are refused with the message naming the limit of 200 control points and degree 11; 100 control points (with degree
//    3) and degree 11 (with 12 control points) are not (the cap of 200 is the largest count the node accepts; the least-squares fit itself reports a singular system from about 130 points on,
//    so the acceptance side is probed at 100).
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

dino8::kernel::NurbsSurface Plane01() {
  ON_NurbsSurface ns(3, false, 2, 2, 2, 2);
  ns.MakeClampedUniformKnotVector(0, 1.0);
  ns.MakeClampedUniformKnotVector(1, 1.0);
  ns.SetCV(0, 0, ON_3dPoint(0, 0, 0));
  ns.SetCV(1, 0, ON_3dPoint(1, 0, 1));
  ns.SetCV(0, 1, ON_3dPoint(0, 1, 1));
  ns.SetCV(1, 1, ON_3dPoint(1, 1, 2));
  dino8::kernel::NurbsSurface s;
  s.raw() = ns;
  return s;
}

}  // namespace

D8_EXTRA_TEST(Sq20R3RebuildSurfaceReadsTheStandInsAndKeepsItsLimits) {
  using namespace sq6n;
  auto build = [&](const Value& uc, const Value& vc, const Value& ud, const Value& vd) {
    std::unique_ptr<Rig> r(new Rig("Rebuild Surface"));
    r->Feed(0, L({Value::Surface(Plane01())}));
    r->Set(1, uc);
    r->Set(2, vc);
    r->Set(3, ud);
    r->Set(4, vd);
    r->Solve();
    return r;
  };
  struct Case {
    Value uc, vc, ud, vd;
    int cu, cv, du, dv;
    const char* what;
  };
  const Case cases[] = {{T("many"), I(5), I(2), I(2), 4, 5, 2, 2, "U Count text"},
                        {I(6), T("many"), I(2), I(2), 6, 4, 2, 2, "V Count text"},
                        {I(6), I(5), T("cubic"), I(2), 6, 5, 3, 2, "U Degree text"},
                        {I(6), I(5), I(2), T("cubic"), 6, 5, 2, 3, "V Degree text"},
                        {T("a"), T("b"), T("c"), T("d"), 4, 4, 3, 3, "all four texts"},
                        {I(6), I(5), I(2), I(2), 6, 5, 2, 2, "all four numbers"},
                        {I(3), I(3), I(1), I(1), 3, 3, 1, 1, "degree 1 in both directions"},
                        {I(4), I(5), I(1), I(2), 4, 5, 1, 2, "degree 1 in U and 2 in V"},
                        {I(2), I(4), I(1), I(3), 2, 4, 1, 3, "the smallest count for degree 1 (2 points)"}};
  for (const Case& cs : cases) {
    auto r = build(cs.uc, cs.vc, cs.ud, cs.vd);
    const std::vector<Value> s = r->Items(0);
    Chk(r->node->error.empty() && s.size() == 1 && s[0].surface, std::string("Rebuild Surface with ") + cs.what + " gives a surface (error '" + r->node->error + "')");
    if (s.size() != 1 || !s[0].surface) continue;
    Chk(s[0].surface->CVCountU() == cs.cu && s[0].surface->CVCountV() == cs.cv && s[0].surface->DegreeU() == cs.du && s[0].surface->DegreeV() == cs.dv,
        std::string(cs.what) + ": " + std::to_string(cs.cu) + " x " + std::to_string(cs.cv) + " points of degree " + std::to_string(cs.du) + " x " + std::to_string(cs.dv) + " (got " +
            std::to_string(s[0].surface->CVCountU()) + " x " + std::to_string(s[0].surface->CVCountV()) + " of degree " + std::to_string(s[0].surface->DegreeU()) + " x " +
            std::to_string(s[0].surface->DegreeV()) + ")");
    bool on_plane = true;
    for (int i = 0; i <= 4; ++i)
      for (int j = 0; j <= 4; ++j) {
        const double u = i / 4.0, v = j / 4.0;
        const ON_3dPoint p = s[0].surface->raw().PointAt(u, v);
        if (!(Near(p.x, u, 1e-9) && Near(p.y, v, 1e-9) && Near(p.z, u + v, 1e-9))) on_plane = false;
      }
    Chk(on_plane && r->Num(1) < 1e-9, std::string(cs.what) + ": the rebuilt patch is still z = x + y and the deviation is about 0 (reported " + std::to_string(r->Num(1)) + ")");
  }
  {
    // Nothing wired but the surface: every number is its port default, 4 x 4 control points of degree 3 x 3.
    Rig r("Rebuild Surface");
    r.Feed(0, L({Value::Surface(Plane01())}));
    r.Solve();
    const std::vector<Value> s = r.Items(0);
    Chk(r.node->error.empty() && s.size() == 1 && s[0].surface && s[0].surface->CVCountU() == 4 && s[0].surface->CVCountV() == 4 && s[0].surface->DegreeU() == 3 && s[0].surface->DegreeV() == 3,
        "Rebuild Surface with the four numbers left alone gives 4 x 4 control points of degree 3 x 3 (error '" + r.node->error + "')");
    const NodeDef* def = Palette("Rebuild Surface");
    Chk(def && def->inputs.size() == 5 && def->inputs[1].def.num == 4 && def->inputs[2].def.num == 4 && def->inputs[3].def.num == 3 && def->inputs[4].def.num == 3,
        "the port defaults are U Count 4, V Count 4, U Degree 3, V Degree 3");
  }
  struct Limit {
    int uc, vc, ud, vd;
    bool refused;
    const char* what;
  };
  const Limit limits[] = {{201, 4, 3, 3, true, "201 control points in U"}, {4, 201, 3, 3, true, "201 control points in V"}, {13, 4, 12, 3, true, "degree 12 in U"},
                          {4, 13, 3, 12, true, "degree 12 in V"},          {100, 4, 3, 3, false, "100 control points in U"}, {4, 100, 3, 3, false, "100 control points in V"},
                          {12, 4, 11, 3, false, "degree 11 in U"},         {4, 12, 3, 11, false, "degree 11 in V"}};
  for (const Limit& lm : limits) {
    auto r = build(I(lm.uc), I(lm.vc), I(lm.ud), I(lm.vd));
    if (lm.refused) {
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0 && r->node->error.find("limited to 200 control points and degree 11") != std::string::npos,
          std::string(lm.what) + " is refused with the limit named (got '" + r->node->error + "')");
    } else {
      const std::vector<Value> s = r->Items(0);
      Chk(r->node->error.empty() && s.size() == 1 && s[0].surface && s[0].surface->CVCountU() == lm.uc && s[0].surface->CVCountV() == lm.vc && s[0].surface->DegreeU() == lm.ud &&
              s[0].surface->DegreeV() == lm.vd,
          std::string(lm.what) + " is allowed and gives the net asked for (error '" + r->node->error + "')");
    }
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
