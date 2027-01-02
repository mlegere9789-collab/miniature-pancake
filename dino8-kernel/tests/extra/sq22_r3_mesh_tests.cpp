// SQ22 r3 test repair for mesh rows on QC hold (see parity/qc/w22_r3_gate): extra assertions with independent oracles.
//
// D8-RHINO-REQ-0030 ProportionalMove, connected-only distances. A strip of four unit quads whose faces are listed starting at a different corner than the usual counter-clockwise
// walk from the lower left: face f = (a_f, b_f, b_{f+1}, a_{f+1}) with a_k = (k, 1, 0) and b_k = (k, 0, 0). The only edges are the sides of the quads (rungs a_k b_k of length 1 and rails of length 1),
// the quad diagonal is not an edge, so the distance along the edges from b_0 is  d(b_k) = k  and  d(a_k) = k + 1  (one step up the rung plus k along the rail).
// A face listed with the corner count of its vertex array (4) must give exactly its four sides; reading a fifth entry would join a corner of this face with a corner of the next one
// (here a_{f+1} with b_f: the diagonal of length sqrt 2, so d(a_1) would drop from 2 to sqrt 2).
// Linear falloff with radius 100 and offset (0,0,10): the vertex v moves up by 10 (1 - d / 100).
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq21.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
}

D8_EXTRA_TEST(Sq22R3ProportionalMoveConnectedOnlyIgnoresTheQuadDiagonalWhateverCornerComesFirst) {
  using namespace sq10;
  const int n = 4;
  Mesh m;
  for (int k = 0; k <= n; ++k) m.raw().m_V.Append(ON_3fPoint(float(k), 0.0f, 0.0f));  // b_k = id k
  for (int k = 0; k <= n; ++k) m.raw().m_V.Append(ON_3fPoint(float(k), 1.0f, 0.0f));  // a_k = id n + 1 + k
  const auto b = [](int k) { return k; };
  const auto a = [n](int k) { return n + 1 + k; };
  for (int f = 0; f < n; ++f) AddQuad(m, a(f), b(f), b(f + 1), a(f + 1));
  const Mesh moved = ProportionalMove(m, {b(0)}, Vector3d(0, 0, 10), 100.0, Falloff::Linear, true);
  bool all = true;
  for (int k = 0; k <= n; ++k) {
    const double want_b = 10.0 * (1.0 - double(k) / 100.0), want_a = 10.0 * (1.0 - double(k + 1) / 100.0);
    const bool okb = Near(moved.raw().m_V[b(k)].z, want_b, 1e-5), oka = Near(moved.raw().m_V[a(k)].z, want_a, 1e-5);
    d8test::Check(okb, W("quad strip, bottom corner %.0f rises by 10 (1 - k / 100) along the rail", k));
    d8test::Check(oka, W("quad strip, top corner %.0f rises by 10 (1 - (k + 1) / 100): up the rung and along the rail, not across the quad", k));
    all = all && okb && oka;
  }
  d8test::Check(all, "the quad strip follows the edge distances everywhere");
  // x and y never move
  bool still = true;
  for (int v = 0; v < m.raw().m_V.Count(); ++v) still = still && moved.raw().m_V[v].x == m.raw().m_V[v].x && moved.raw().m_V[v].y == m.raw().m_V[v].y;
  d8test::Check(still, "only z changes under an offset along z");
}

// D8-RHINO-REQ-0030 refusals do not depend on the selection: a radius that is zero, negative, not a number or infinite is refused even when nothing is selected (so no vertex is ever weighed
// and only the argument check can refuse it); a finite positive radius with an empty selection is a no-op that returns the same vertices.
D8_EXTRA_TEST(Sq22R3ProportionalMoveRefusesABadRadiusEvenWithNothingSelected) {
  using namespace sq10;
  Mesh m;
  for (int k = 0; k < 4; ++k) m.raw().m_V.Append(ON_3fPoint(float(k), 0.0f, 0.0f));
  AddTri(m, 0, 1, 2);
  AddTri(m, 1, 2, 3);
  const double bad[] = {0.0, -1.0, std::nan(""), INFINITY, -INFINITY};
  for (const bool connected : {false, true}) {
    for (const double radius : bad) {
      bool refused = false;
      try {
        (void)ProportionalMove(m, {}, Vector3d(0, 0, 1), radius, Falloff::Linear, connected);
      } catch (const std::invalid_argument&) {
        refused = true;
      }
      d8test::Check(refused, W("empty selection, radius %g, connected-only %.0f: refused", radius, connected ? 1.0 : 0.0));
    }
    const Mesh same = ProportionalMove(m, {}, Vector3d(0, 0, 1), 2.0, Falloff::Linear, connected);
    bool unchanged = same.raw().m_V.Count() == m.raw().m_V.Count();
    for (int v = 0; unchanged && v < m.raw().m_V.Count(); ++v) unchanged = same.raw().m_V[v].z == m.raw().m_V[v].z && same.raw().m_V[v].x == m.raw().m_V[v].x;
    d8test::Check(unchanged, "a finite positive radius with nothing selected moves nothing");
  }
}
