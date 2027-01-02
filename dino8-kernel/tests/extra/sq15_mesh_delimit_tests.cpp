// SQ15 mesh squad: Select Linked with seam, sharp-edge and material delimiting (D8-BLENDER-SPLIT-7202, narrowed to those three options). Fixture: a 3 x 3 sheet of unit
// quads, face id = 3 j + i for the cell (i, j), vertex id = 4 j + i for the grid point (i, j). The seam is the line x = 2 (edges 2-6, 6-10, 10-14), the sharp line is y = 1 (edges
// 4-5, 5-6, 6-7), and the material is 0 for the columns i < 2 and 1 for column 2. Hand derived: from face 0 a seam stops the walk at the column x = 2 (the 6 faces with i < 2); the
// sharp line stops it at the row y = 1 (faces 0, 1, 2); both stop it in the corner block {0, 1}; the material boundary acts like the seam (6 faces); from face 2 the same material walk
// gives column 2 only {2, 5, 8}.
#include <set>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq15b.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq10;

using V = std::vector<int>;

template <typename F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

}  // namespace

// Clause list: (1) with no delimit flag the whole connected sheet is selected whatever edges are marked; (2) the seam flag stops the walk at seam edges (6 faces), a marked seam
// without the flag does not; (3) the sharp flag likewise ({0,1,2} for the sharp line y = 1); (4) seam and sharp together stop at both lines ({0,1}); (5) the material flag stops at a
// change of material (6 faces from face 0, {2,5,8} from face 2); (6) a seam with a gap (the last edge missing) leaks around it: all 9 faces; (7) separate pieces are never joined, an edge of three faces links all three and the seed is always in the result; (8) a seed out of range and a short material list are refused, and edges that are not in the mesh are ignored.
D8_EXTRA_TEST(Sq15SelectLinkedDelimitsAtSeamsSharpEdgesAndMaterials) {
  const Mesh sheet = FlatSheet(3, 1.0);
  const std::set<MeshEdgeKey> seam = {{2, 6}, {6, 10}, {10, 14}}, sharp = {{4, 5}, {5, 6}, {6, 7}};
  const V all = {0, 1, 2, 3, 4, 5, 6, 7, 8};
  V mat(9);
  for (int j = 0; j < 3; ++j)
    for (int i = 0; i < 3; ++i) mat[static_cast<size_t>(3 * j + i)] = i < 2 ? 0 : 1;
  LinkedDelimit none, s, h, both, m;
  s.seam = true;
  h.sharp = true;
  both.seam = both.sharp = true;
  m.material = true;
  d8test::Check(LinkedFacesDelimited(sheet, 0, none, seam, sharp, mat) == all, "no delimit flag: all 9 faces even with seams, sharp edges and materials present");
  d8test::Check(LinkedFacesDelimited(sheet, 0, s, seam, sharp, mat) == V({0, 1, 3, 4, 6, 7}), "seam flag: from face 0 the 6 faces with i < 2");
  d8test::Check(LinkedFacesDelimited(sheet, 0, s, {}, sharp, mat) == all && LinkedFacesDelimited(sheet, 0, h, seam, {}, mat) == all, "negative control: the seam flag ignores sharp edges and the sharp flag ignores seams");
  d8test::Check(LinkedFacesDelimited(sheet, 0, h, seam, sharp, mat) == V({0, 1, 2}), "sharp flag: from face 0 the row j = 0, faces 0, 1, 2");
  d8test::Check(LinkedFacesDelimited(sheet, 0, both, seam, sharp, mat) == V({0, 1}), "seam and sharp flags: the corner block {0, 1}");
  d8test::Check(LinkedFacesDelimited(sheet, 4, both, seam, sharp, mat) == V({3, 4, 6, 7}), "from face 4 with both flags: the block {3, 4, 6, 7} (above the sharp line, left of the seam)");
  d8test::Check(LinkedFacesDelimited(sheet, 0, m, seam, sharp, mat) == V({0, 1, 3, 4, 6, 7}) && LinkedFacesDelimited(sheet, 2, m, seam, sharp, mat) == V({2, 5, 8}), "material flag: 6 faces from face 0, column {2, 5, 8} from face 2");
  d8test::Check(LinkedFacesDelimited(sheet, 0, s, {{2, 6}, {6, 10}}, sharp, mat) == all, "a seam with a gap (edge 10-14 missing) leaks: all 9 faces");
  {
    Mesh two = FlatSheet(1, 1.0);
    const int base = Append(two, FlatSheet(1, 1.0), 5, 0, 0);
    AddQuad(two, base, base + 1, base + 3, base + 2);
    d8test::Check(LinkedFacesDelimited(two, 0, none, {}, {}, {}) == V({0}) && LinkedFacesDelimited(two, 2, none, {}, {}, {}) == V({1, 2}) && LinkedFacesDelimited(two, 1, none, {}, {}, {}) == V({1, 2}), "separate pieces are never joined; the seed is always in the result");
  }
  {
    // three triangles on the one edge 0-1 (an edge of three faces) are all linked; delimiting that edge keeps the seed alone.
    Mesh book;
    const double q[5][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}};
    for (const auto& p : q) book.raw().m_V.Append(ON_3fPoint(float(p[0]), float(p[1]), float(p[2])));
    AddTri(book, 0, 1, 2);
    AddTri(book, 0, 3, 1);
    AddTri(book, 0, 1, 4);
    d8test::Check(LinkedFacesDelimited(book, 1, none, {}, {}, {}) == V({0, 1, 2}) && LinkedFacesDelimited(book, 1, s, {{0, 1}}, {}, {}) == V({1}) && LinkedFacesDelimited(book, 2, h, {}, {{0, 1}}, {}) == V({2}),
                  "an edge of three faces links all three; delimiting that edge (seam or sharp flag) keeps the seed alone");
    // the material flag on the same three pages with materials 0, 1, 0: from page 0 the page of material 1 is not crossed but page 2 (same material, same edge) is: {0, 2}; from page 1 alone.
    LinkedDelimit mm;
    mm.material = true;
    d8test::Check(LinkedFacesDelimited(book, 0, mm, {}, {}, V{0, 1, 0}) == V({0, 2}) && LinkedFacesDelimited(book, 1, mm, {}, {}, V{0, 1, 0}) == V({1}) && LinkedFacesDelimited(book, 2, mm, {}, {}, V{0, 0, 1}) == V({2}),
                  "three pages on one edge with materials 0, 1, 0: from page 0 the page of the other material is skipped and the third page (same material) is still reached");
  }
  d8test::Check(LinkedFacesDelimited(sheet, 8, s, {{99, 100}}, {}, {}) == all, "an edge that is not in the mesh is ignored");
  d8test::Check(Throws([&] { LinkedFacesDelimited(sheet, 9, none, {}, {}, {}); }) && Throws([&] { LinkedFacesDelimited(sheet, -1, none, {}, {}, {}); }) && Throws([&] { LinkedFacesDelimited(sheet, 0, m, {}, {}, V{0, 1}); }) &&
                    !Throws([&] { LinkedFacesDelimited(sheet, 0, none, {}, {}, V{0, 1}); }),
                "a seed out of range and a material list of the wrong size are refused; a material list is not read unless the flag is set");
}
