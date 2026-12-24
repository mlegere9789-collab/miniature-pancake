// SQ17 mesh squad: sculpt masks from the boundary and from the cavity. Fixtures are grids whose distances and curvature are known in closed form.
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq17.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq10;

template <typename F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

// n x n quads, spacing h, centred on the origin, z = k (x^2 + y^2); vertex id = j * (n + 1) + i
Mesh Dish(int n, double h, double k) {
  Mesh m;
  for (int j = 0; j <= n; ++j)
    for (int i = 0; i <= n; ++i) {
      const double x = (i - n / 2.0) * h, y = (j - n / 2.0) * h;
      m.raw().m_V.Append(ON_3fPoint(float(x), float(y), float(k * (x * x + y * y))));
    }
  for (int j = 0; j < n; ++j)
    for (int i = 0; i < n; ++i) AddQuad(m, j * (n + 1) + i, j * (n + 1) + i + 1, (j + 1) * (n + 1) + i + 1, (j + 1) * (n + 1) + i);
  return m;
}

// triangle fan: vertex 0 at (0, 0, zc), vertices 1..6 on the unit circle at z = zr (60 degrees apart), faces k = (0, k + 1, k % 6 + 2) for k = 0..5
Mesh Fan(double zc, double zr) {
  Mesh m;
  m.raw().m_V.Append(ON_3fPoint(0.0f, 0.0f, float(zc)));
  for (int k = 0; k < 6; ++k) m.raw().m_V.Append(ON_3fPoint(float(std::cos(k * ON_PI / 3)), float(std::sin(k * ON_PI / 3)), float(zr)));
  for (int k = 0; k < 6; ++k) AddTri(m, 0, k + 1, (k + 1) % 6 + 1);
  return m;
}

bool Is(float got, double want) { return std::abs(double(got) - want) < 1e-6; }

}  // namespace

// Clause list for Mask from Boundary: (1) in mesh mode the boundary is every edge used by exactly one face: its vertices get 1; (2) steps = 0 masks the
// boundary alone; with steps s a vertex d edges from the boundary gets 1 - d / (s + 1) for d <= s and 0 beyond; (3) distances count edges, not straight
// line length; (4) a closed mesh has no boundary and gets an all-zero mask; (5) in face set mode the boundary is every edge between faces of different set
// ids (the open border of the mesh does not count), with the same falloff; (6) one set on the whole mesh gives zeros; (7) the mask has one value per vertex,
// also for vertices no face uses (0); (8) steps below 0, and a face set list of the wrong size in face set mode, are refused (the list is ignored in mesh mode).
// Hand values on the 4 x 4 quad sheet (5 x 5 vertices, id = 5 j + i): the boundary distance of vertex (i, j) is min(i, j, 4 - i, 4 - j), so 16 vertices are at 0,
// 8 at 1 and the centre (12) at 2: steps 1 gives 1 / 0.5 / 0; steps 2 gives 1 / 2/3 / 1/3.
D8_EXTRA_TEST(Sq17MaskFromBoundaryFallsOffByEdgeSteps) {
  const Mesh sheet = FlatSheet(4, 1.0);
  const auto ring = [](int v) { return std::min(std::min(v % 5, v / 5), std::min(4 - v % 5, 4 - v / 5)); };
  {
    const auto m = MaskFromBoundary(sheet, BoundaryMode::Mesh, {}, 0);
    bool ok = m.size() == 25;
    for (int v = 0; v < 25 && ok; ++v) ok = Is(m[size_t(v)], ring(v) == 0 ? 1.0 : 0.0);
    d8test::Check(ok, "steps 0: the 16 border vertices are 1, the 9 inner ones 0");
  }
  {
    const auto m = MaskFromBoundary(sheet, BoundaryMode::Mesh, {}, 1);
    bool ok = true;
    for (int v = 0; v < 25; ++v) ok = ok && Is(m[size_t(v)], ring(v) == 0 ? 1.0 : ring(v) == 1 ? 0.5 : 0.0);
    d8test::Check(ok && Is(m[12], 0.0), "steps 1: border 1, next ring 0.5, the centre 0");
  }
  {
    const auto m = MaskFromBoundary(sheet, BoundaryMode::Mesh, {}, 2);
    bool ok = true;
    for (int v = 0; v < 25; ++v) ok = ok && Is(m[size_t(v)], ring(v) == 0 ? 1.0 : ring(v) == 1 ? 2.0 / 3 : 1.0 / 3);
    d8test::Check(ok && Is(m[12], 1.0 / 3), "steps 2: border 1, next ring 2/3, the centre 1/3");
    const auto far = MaskFromBoundary(sheet, BoundaryMode::Mesh, {}, 9);
    d8test::Check(Is(far[0], 1.0) && Is(far[6], 0.9) && Is(far[12], 0.8), "steps 9: border 1, ring 1 is 0.9, the centre (2 edges away) 0.8");
  }
  {
    // a sheet stretched 10 times along x has the same edge steps: distances count edges, not lengths
    Mesh wide = FlatSheet(4, 1.0);
    for (int v = 0; v < 25; ++v) wide.raw().m_V[v].x *= 10.0f;
    const auto m = MaskFromBoundary(wide, BoundaryMode::Mesh, {}, 1);
    d8test::Check(Is(m[6], 0.5) && Is(m[12], 0.0) && Is(m[0], 1.0), "a sheet stretched along x gives the same edge based mask");
  }
  {
    const Mesh cube = QuadBox(0, 0, 0, 1, 1, 1);
    const auto m = MaskFromBoundary(cube, BoundaryMode::Mesh, {}, 3);
    bool zero = m.size() == 8;
    for (const float f : m) zero = zero && f == 0.0f;
    d8test::Check(zero, "a closed box has no boundary: every mask value is 0, even with 3 steps");
  }
  {
    // face sets: the left two face columns are set 1, the right two set 2; faces are numbered 4 j + i for i, j < 4
    std::vector<int> sets(16);
    for (int f = 0; f < 16; ++f) sets[size_t(f)] = (f % 4 < 2) ? 1 : 2;
    const auto a = MaskFromBoundary(sheet, BoundaryMode::FaceSets, sets, 0);
    bool ok = a.size() == 25;
    for (int v = 0; v < 25; ++v) ok = ok && Is(a[size_t(v)], v % 5 == 2 ? 1.0 : 0.0);
    d8test::Check(ok, "face sets, steps 0: only the five vertices on the line between the two sets are 1 (the open border is not a set boundary)");
    const auto b = MaskFromBoundary(sheet, BoundaryMode::FaceSets, sets, 2);
    bool ok2 = true;
    for (int v = 0; v < 25; ++v) ok2 = ok2 && Is(b[size_t(v)], v % 5 == 2 ? 1.0 : (v % 5 == 1 || v % 5 == 3) ? 2.0 / 3 : 1.0 / 3);
    d8test::Check(ok2, "face sets, steps 2: 1 on the line, 2/3 one edge away, 1/3 two edges away");
    const std::vector<int> one(16, 7);
    const auto z = MaskFromBoundary(sheet, BoundaryMode::FaceSets, one, 2);
    bool zero = true;
    for (const float f : z) zero = zero && f == 0.0f;
    d8test::Check(zero, "one face set over the whole mesh: no boundary, all 0");
    // a single odd face: face 5 (i = 1, j = 1) in set 9: its four corners 6, 7, 11, 12 are the boundary vertices, plus nothing else
    std::vector<int> odd(16, 1);
    odd[5] = 9;
    const auto o = MaskFromBoundary(sheet, BoundaryMode::FaceSets, odd, 0);
    bool ok3 = true;
    for (int v = 0; v < 25; ++v) ok3 = ok3 && Is(o[size_t(v)], (v == 6 || v == 7 || v == 11 || v == 12) ? 1.0 : 0.0);
    d8test::Check(ok3, "one face in its own set: its 4 corners are the boundary");
  }
  {
    Mesh extra = FlatSheet(1, 1.0);
    extra.raw().m_V.Append(ON_3fPoint(7, 7, 7));
    const auto m = MaskFromBoundary(extra, BoundaryMode::Mesh, {}, 5);
    d8test::Check(m.size() == 5 && Is(m[0], 1.0) && Is(m[4], 0.0), "a vertex no face uses is in the mask and gets 0 (not connected to any boundary)");
  }
  {
    // a triangle fan: the six rim vertices are the boundary (rim edges are used once, spokes twice); the centre is one edge in
    const Mesh fan = Fan(0, 0);
    const auto a = MaskFromBoundary(fan, BoundaryMode::Mesh, {}, 0);
    d8test::Check(a.size() == 7 && Is(a[0], 0.0) && Is(a[1], 1.0) && Is(a[2], 1.0) && Is(a[3], 1.0) && Is(a[4], 1.0) && Is(a[5], 1.0) && Is(a[6], 1.0), "triangle fan, steps 0: the six rim vertices are 1 and the centre 0");
    const auto b = MaskFromBoundary(fan, BoundaryMode::Mesh, {}, 1);
    const auto c = MaskFromBoundary(fan, BoundaryMode::Mesh, {}, 2);
    d8test::Check(Is(b[0], 0.5) && Is(b[3], 1.0) && Is(c[0], 2.0 / 3) && Is(c[6], 1.0), "triangle fan: the centre is 0.5 with steps 1 and 2/3 with steps 2");
    // face sets: faces 0..2 in set 1, faces 3..5 in set 2: the spokes 0-1 and 0-4 separate them, so vertices 0, 1 and 4 are the boundary
    const std::vector<int> sets = {1, 1, 1, 2, 2, 2};
    const auto d = MaskFromBoundary(fan, BoundaryMode::FaceSets, sets, 0);
    d8test::Check(Is(d[0], 1.0) && Is(d[1], 1.0) && Is(d[4], 1.0) && Is(d[2], 0.0) && Is(d[3], 0.0) && Is(d[5], 0.0) && Is(d[6], 0.0), "triangle fan in two face sets: vertices 0, 1 and 4 (the ends of the two separating spokes) are 1, the others 0");
    const auto e = MaskFromBoundary(fan, BoundaryMode::FaceSets, sets, 1);
    d8test::Check(Is(e[2], 0.5) && Is(e[3], 0.5) && Is(e[5], 0.5) && Is(e[6], 0.5) && Is(e[0], 1.0), "with steps 1 the four other rim vertices are one edge away: 0.5");
  }
  const std::vector<int> bad(3, 0);
  d8test::Check(Throws([&] { MaskFromBoundary(sheet, BoundaryMode::Mesh, {}, -1); }) && Throws([&] { MaskFromBoundary(sheet, BoundaryMode::FaceSets, bad, 1); }) && Throws([&] { MaskFromBoundary(sheet, BoundaryMode::FaceSets, {}, 1); }) &&
                    Throws([&] { MaskFromBoundary(sheet, BoundaryMode::FaceSets, std::vector<int>(17, 0), 1); }) && !Throws([&] { MaskFromBoundary(sheet, BoundaryMode::FaceSets, std::vector<int>(16, 0), 1); }),
                "steps -1, and 3, 0 or 17 face set ids for 16 faces in face set mode, are refused (16 is accepted)");
  d8test::Check(!Throws([&] { MaskFromBoundary(sheet, BoundaryMode::Mesh, bad, 1); }), "the face set list is ignored in mesh mode");
}

// Clause list for Mask from Cavity: (1) a flat sheet has no cavity: all 0; (2) a dent (neighbours above the vertex along its normal) is masked, a bump or crest is
// not; (3) the value is gain times c = n . (mean of the neighbours - vertex) clamped to [0, 1]: at the centre of z = k (x^2 + y^2) on a grid of spacing h it is k h^2
// (0.125 for k = 0.5, h = 0.5), so gain 2 gives 0.25, gain 4 gives 0.5, gain 8 and 16 give 1 (clamped); (4) every other vertex follows the same rule with its own normal
// (checked against a separate computation with the diagonal cross products of the quads around the vertex); (5) the mask has one value per vertex and an unused vertex
// gets 0; (6) a gain that is zero, negative or not finite is refused.
D8_EXTRA_TEST(Sq17MaskFromCavityMarksDentsNotBumps) {
  const Mesh dish = Dish(4, 0.5, 0.5);
  const Mesh bump = Dish(4, 0.5, -0.5);
  const Mesh flat = FlatSheet(4, 0.5);
  {
    const auto m = MaskFromCavity(flat, 3.0);
    bool zero = m.size() == 25;
    for (const float f : m) zero = zero && f == 0.0f;
    d8test::Check(zero, "a flat sheet: no cavity anywhere");
  }
  d8test::Check(Is(MaskFromCavity(dish, 2.0)[12], 0.25) && Is(MaskFromCavity(dish, 4.0)[12], 0.5) && Is(MaskFromCavity(dish, 8.0)[12], 1.0) && Is(MaskFromCavity(dish, 16.0)[12], 1.0),
                "dish z = 0.5 (x^2 + y^2), spacing 0.5: the centre has c = 0.125, so gain 2 gives 0.25, 4 gives 0.5, 8 and 16 give 1");
  // separate reference: the normal at a vertex is the sum over the quads around it of the cross product of the two diagonals (p2 - p0) x (p3 - p1)
  const auto reference = [](const Mesh& m, int n, double gain, int v) {
    const ON_Mesh& raw = m.raw();
    ON_3dVector normal(0, 0, 0);
    ON_3dVector sum(0, 0, 0);
    int count = 0;
    const int vi = v % (n + 1), vj = v / (n + 1);
    for (int dj = -1; dj <= 0; ++dj)
      for (int di = -1; di <= 0; ++di) {
        const int i = vi + di, j = vj + dj;
        if (i < 0 || j < 0 || i >= n || j >= n) continue;
        const ON_3dPoint p0(raw.m_V[j * (n + 1) + i]), p1(raw.m_V[j * (n + 1) + i + 1]), p2(raw.m_V[(j + 1) * (n + 1) + i + 1]), p3(raw.m_V[(j + 1) * (n + 1) + i]);
        normal += ON_CrossProduct(p2 - p0, p3 - p1);
      }
    for (const int d : {-1, 1}) {
      if (vi + d >= 0 && vi + d <= n) {
        sum += ON_3dPoint(raw.m_V[vj * (n + 1) + vi + d]) - ON_3dPoint(raw.m_V[v]);
        ++count;
      }
      if (vj + d >= 0 && vj + d <= n) {
        sum += ON_3dPoint(raw.m_V[(vj + d) * (n + 1) + vi]) - ON_3dPoint(raw.m_V[v]);
        ++count;
      }
    }
    const double len = normal.Length();
    const double c = (normal.x * sum.x + normal.y * sum.y + normal.z * sum.z) / (len * count);
    return std::min(1.0, std::max(0.0, gain * c));
  };
  {
    const auto m = MaskFromCavity(dish, 2.0);
    bool ok = m.size() == 25;
    double inner_max = 0.0;
    for (int v = 0; v < 25 && ok; ++v) ok = Is(m[size_t(v)], reference(dish, 4, 2.0, v));
    d8test::Check(ok, "dish, gain 2: all 25 values equal the separate reference computation");
    // an off-centre interior vertex (x = 0.5, y = 0): neighbours' mean offset is (0, 0, 0.125); its normal tilts, so c = 0.125 n_z < 0.125
    d8test::Check(m[13] > 0.1 && m[13] < 0.2495 && m[12] > m[13], "the vertex next to the centre has a smaller value than the centre (its normal is tilted)");
    inner_max = m[12];
    d8test::Check(inner_max > 0.249, "the centre is the largest");
  }
  {
    const auto m = MaskFromCavity(bump, 4.0);
    bool ok = true;
    for (int v = 0; v < 25; ++v) ok = ok && Is(m[size_t(v)], reference(bump, 4, 4.0, v));
    d8test::Check(ok && Is(m[12], 0.0) && Is(m[13], 0.0), "bump z = -0.5 (x^2 + y^2): the crest and its neighbours are not masked, and every value equals the reference");
  }
  {
    Mesh extra = Dish(2, 0.5, 0.5);
    extra.raw().m_V.Append(ON_3fPoint(9, 9, 9));
    const auto m = MaskFromCavity(extra, 4.0);
    d8test::Check(m.size() == 10 && Is(m[9], 0.0) && Is(m[4], 0.5), "a vertex no face uses gets 0; the 2 x 2 dish centre with gain 4 is 0.5");
  }
  {
    // a dent made of triangles: centre at z = 0, the rim at z = 0.5: the six neighbours are 0.5 above the centre and the normal there is +z, so c = 0.5
    const Mesh dent = Fan(0.0, 0.5), peak = Fan(0.5, 0.0);
    d8test::Check(Is(MaskFromCavity(dent, 1.0)[0], 0.5) && Is(MaskFromCavity(dent, 4.0)[0], 1.0) && Is(MaskFromCavity(dent, 0.5)[0], 0.25), "a triangle fan dent: the centre has c = 0.5, so gain 1 gives 0.5, 0.5 gives 0.25 and 4 gives 1");
    d8test::Check(Is(MaskFromCavity(peak, 1.0)[0], 0.0), "the same fan upside down (a peak): the centre is not masked");
    // the dent with its centre as the last vertex (index 6) and the rim first: the last vertex is masked too
    Mesh last;
    for (int k = 0; k < 6; ++k) last.raw().m_V.Append(ON_3fPoint(float(std::cos(k * ON_PI / 3)), float(std::sin(k * ON_PI / 3)), 0.5f));
    last.raw().m_V.Append(ON_3fPoint(0, 0, 0));
    for (int k = 0; k < 6; ++k) AddTri(last, 6, k, (k + 1) % 6);
    d8test::Check(MaskFromCavity(last, 1.0).size() == 7 && Is(MaskFromCavity(last, 1.0)[6], 0.5), "the centre as the last vertex (index 6) is masked: 0.5");
  }
  d8test::Check(Throws([&] { MaskFromCavity(dish, 0.0); }) && Throws([&] { MaskFromCavity(dish, -1.0); }) && Throws([&] { MaskFromCavity(dish, std::nan("")); }) && Throws([&] { MaskFromCavity(dish, INFINITY); }),
                "a gain of 0, -1, NaN or infinity is refused");
}
