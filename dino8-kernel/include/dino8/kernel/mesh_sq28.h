#pragma once

// Wave 28 mesh-operations family: small mesh edit operators whose results are pinned by closed forms (see tests/extra/fam_meshops_tests.cpp).
// Headless logic only; nothing here changes its input.

#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"

namespace dino8::kernel {

// Extrude Repeat: the listed faces are extruded as a region (ExtrudeFaceRegion: each group of faces that touch along edges moves along its
// own area-weighted unit normal) `count` times in a row, every step by `step` along the group's normal as it is at that moment. The moved
// faces keep their indices, so the same list names the faces at every step; after `count` steps the faces stand `count * step` above their start
// and the walls of the steps stack. `count` 0 returns the mesh unchanged. Throws std::invalid_argument for a negative count, a step that is not
// finite, or a face index out of range.
Mesh ExtrudeRepeat(const Mesh& mesh, const std::vector<int>& faces, double step, int count);

}  // namespace dino8::kernel
