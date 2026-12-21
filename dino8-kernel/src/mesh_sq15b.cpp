#include "dino8/kernel/mesh_sq15b.h"

#include <cmath>
#include <stdexcept>
#include <algorithm>
#include <map>
#include <string>

namespace dino8::kernel {

std::vector<Vector3d> PointNormalsToTarget(const Mesh& mesh, const std::vector<int>& vertices, const Point3d& target, bool invert, bool align) {
  if (!std::isfinite(target.x) || !std::isfinite(target.y) || !std::isfinite(target.z)) throw std::invalid_argument("dino8::kernel::PointNormalsToTarget: the target must be finite");
  const ON_Mesh& raw = mesh.raw();
  std::vector<Point3d> pts;
  for (const int v : vertices) {
    if (v < 0 || v >= raw.m_V.Count()) throw std::invalid_argument("dino8::kernel::PointNormalsToTarget: vertex index out of range");
    pts.push_back(Point3d(raw.m_V[v]));
  }
  std::vector<Vector3d> out;
  if (pts.empty()) return out;
  const auto direction = [&](const Point3d& from) {
    Vector3d d = invert ? from - target : target - from;
    if (!d.Unitize()) d = Vector3d(0, 0, 0);
    return d;
  };
  if (align) {
    Vector3d sum(0, 0, 0);
    for (const Point3d& p : pts) sum += p - Point3d::Origin;
    sum /= static_cast<double>(pts.size());
    const Vector3d d = direction(Point3d::Origin + sum);
    out.assign(pts.size(), d);
    return out;
  }
  for (const Point3d& p : pts) out.push_back(direction(p));
  return out;
}

std::vector<int> LinkedFacesDelimited(const Mesh& mesh, int seed, const LinkedDelimit& delimit, const std::set<MeshEdgeKey>& seams, const std::set<MeshEdgeKey>& sharp,
                                      const std::vector<int>& materials) {
  const ON_Mesh& raw = mesh.raw();
  const int nf = raw.m_F.Count();
  if (seed < 0 || seed >= nf) throw std::invalid_argument("dino8::kernel::LinkedFacesDelimited: the seed face is out of range");
  if (delimit.material && static_cast<int>(materials.size()) != nf) throw std::invalid_argument("dino8::kernel::LinkedFacesDelimited: one material per face is needed");
  std::map<MeshEdgeKey, std::vector<int>> faces_of;
  for (int f = 0; f < nf; ++f) {
    const ON_MeshFace& face = raw.m_F[f];
    const int k = face.IsQuad() ? 4 : 3;
    for (int i = 0; i < k; ++i) {
      const int a = face.vi[i], b = face.vi[(i + 1) % k];
      faces_of[{std::min(a, b), std::max(a, b)}].push_back(f);
    }
  }
  std::vector<char> seen(static_cast<size_t>(nf), 0);
  std::vector<int> stack{seed};
  seen[static_cast<size_t>(seed)] = 1;
  while (!stack.empty()) {
    const int f = stack.back();
    stack.pop_back();
    const ON_MeshFace& face = raw.m_F[f];
    const int k = face.IsQuad() ? 4 : 3;
    for (int i = 0; i < k; ++i) {
      const int a = face.vi[i], b = face.vi[(i + 1) % k];
      const MeshEdgeKey edge{std::min(a, b), std::max(a, b)};
      if (delimit.seam && seams.count(edge)) continue;
      if (delimit.sharp && sharp.count(edge)) continue;
      for (const int g : faces_of[edge]) {
        if (seen[static_cast<size_t>(g)]) continue;
        if (delimit.material && materials[static_cast<size_t>(g)] != materials[static_cast<size_t>(f)]) continue;
        seen[static_cast<size_t>(g)] = 1;
        stack.push_back(g);
      }
    }
  }
  std::vector<int> out;
  for (int f = 0; f < nf; ++f)
    if (seen[static_cast<size_t>(f)]) out.push_back(f);
  return out;
}

std::vector<std::vector<Point2d>> SphereProjectCornerUVs(const Mesh& mesh, const Point3d& center) {
  if (!std::isfinite(center.x) || !std::isfinite(center.y) || !std::isfinite(center.z)) throw std::invalid_argument("dino8::kernel::SphereProjectCornerUVs: the centre must be finite");
  const ON_Mesh& raw = mesh.raw();
  const double two_pi = 2.0 * ON_PI;
  std::vector<std::vector<Point2d>> out;
  for (int f = 0; f < raw.m_F.Count(); ++f) {
    const ON_MeshFace& face = raw.m_F[f];
    const int k = face.IsQuad() ? 4 : 3;
    std::vector<double> u(static_cast<size_t>(k)), v(static_cast<size_t>(k));
    std::vector<bool> pole(static_cast<size_t>(k), false);
    for (int i = 0; i < k; ++i) {
      const double dx = raw.m_V[face.vi[i]].x - center.x, dy = raw.m_V[face.vi[i]].y - center.y, dz = raw.m_V[face.vi[i]].z - center.z;
      const double h = std::hypot(dx, dy);
      v[static_cast<size_t>(i)] = std::atan2(dz, h) / ON_PI + 0.5;
      if (h < 1e-12) {
        pole[static_cast<size_t>(i)] = true;
        u[static_cast<size_t>(i)] = 0.5;
      } else {
        // longitude in (-pi, pi]: the -x axis (dy = 0, dx < 0) is +pi, so u is 1 there
        const double lon = (dy == 0.0 && dx < 0.0) ? ON_PI : std::atan2(dy, dx);
        u[static_cast<size_t>(i)] = lon / two_pi + 0.5;
      }
    }
    double lo = 2.0, hi = -1.0;
    for (int i = 0; i < k; ++i) {
      if (pole[static_cast<size_t>(i)]) continue;
      lo = std::min(lo, u[static_cast<size_t>(i)]);
      hi = std::max(hi, u[static_cast<size_t>(i)]);
    }
    if (hi - lo > 0.5)
      for (int i = 0; i < k; ++i)
        if (!pole[static_cast<size_t>(i)] && u[static_cast<size_t>(i)] < 0.5) u[static_cast<size_t>(i)] += 1.0;
    double sum = 0.0;
    int n = 0;
    for (int i = 0; i < k; ++i)
      if (!pole[static_cast<size_t>(i)]) {
        sum += u[static_cast<size_t>(i)];
        ++n;
      }
    const double mean = n > 0 ? sum / n : 0.5;
    std::vector<Point2d> corners;
    for (int i = 0; i < k; ++i) corners.push_back(Point2d(pole[static_cast<size_t>(i)] ? mean : u[static_cast<size_t>(i)], v[static_cast<size_t>(i)]));
    out.push_back(corners);
  }
  return out;
}

}  // namespace dino8::kernel
