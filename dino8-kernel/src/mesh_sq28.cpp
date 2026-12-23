#include "dino8/kernel/mesh_sq28.h"

namespace dino8::kernel {

Mesh ExtrudeRepeat(const Mesh& mesh, const std::vector<int>& faces, double step, int count) {
  if (count < 0) throw std::invalid_argument("dino8::kernel::ExtrudeRepeat: count must be >= 0");
  if (!std::isfinite(step)) throw std::invalid_argument("dino8::kernel::ExtrudeRepeat: step must be finite");
  const int face_count = mesh.FaceCount();
  for (int f : faces)
    if (f < 0 || f >= face_count) throw std::invalid_argument("dino8::kernel::ExtrudeRepeat: face index out of range");
  Mesh result = mesh;
  for (int i = 0; i < count; ++i) result = ExtrudeFaceRegion(result, faces, step);
  return result;
}

}  // namespace dino8::kernel
