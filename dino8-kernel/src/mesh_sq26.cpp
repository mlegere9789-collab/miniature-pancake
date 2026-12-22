#include "dino8/kernel/mesh_sq26.h"

#include <cmath>
#include <stdexcept>
#include <string>

#include "dino8/kernel/mesh_sq17.h"

namespace dino8::kernel {

Mesh DeleteLooseGeometry(const Mesh& mesh, const DeleteLooseOptions& options, DeleteLooseReport* report) {
  const ON_Mesh& src = mesh.raw();
  const int nv = src.m_V.Count();
  const int nf = src.m_F.Count();
  for (int f = 0; f < nf; ++f) {
    const int corners = src.m_F[f].IsQuad() ? 4 : 3;
    for (int k = 0; k < corners; ++k) {
      if (src.m_F[f].vi[k] < 0 || src.m_F[f].vi[k] >= nv) throw std::invalid_argument("a face refers to a vertex that does not exist");
    }
  }
  std::vector<bool> drop_face(static_cast<size_t>(nf), false);
  std::vector<bool> drop_vertex(static_cast<size_t>(nv), false);
  if (options.faces) {
    const LooseSelection loose = SelectLoose(mesh, {}, {}, false);
    for (const int f : loose.faces) drop_face[static_cast<size_t>(f)] = true;
  }
  if (options.vertices) {
    std::vector<bool> used(static_cast<size_t>(nv), false);
    for (int f = 0; f < nf; ++f) {
      if (drop_face[static_cast<size_t>(f)]) continue;
      const int corners = src.m_F[f].IsQuad() ? 4 : 3;
      for (int k = 0; k < corners; ++k) used[static_cast<size_t>(src.m_F[f].vi[k])] = true;
    }
    for (int v = 0; v < nv; ++v) drop_vertex[static_cast<size_t>(v)] = !used[static_cast<size_t>(v)];
  }
  DeleteLooseReport rep;
  rep.vertex_map.assign(static_cast<size_t>(nv), -1);
  rep.face_map.assign(static_cast<size_t>(nf), -1);
  Mesh out;
  std::vector<int> kept_vertices, kept_faces;
  for (int v = 0; v < nv; ++v) {
    if (drop_vertex[static_cast<size_t>(v)]) {
      ++rep.vertices_removed;
      continue;
    }
    rep.vertex_map[static_cast<size_t>(v)] = out.raw().m_V.Count();
    out.raw().m_V.Append(src.m_V[v]);
    kept_vertices.push_back(v);
  }
  for (int f = 0; f < nf; ++f) {
    if (drop_face[static_cast<size_t>(f)]) {
      ++rep.faces_removed;
      continue;
    }
    ON_MeshFace face = src.m_F[f];
    const int corners = face.IsQuad() ? 4 : 3;
    for (int k = 0; k < corners; ++k) {
      const int id = rep.vertex_map[static_cast<size_t>(face.vi[k])];
      if (id < 0) throw std::invalid_argument("a kept face uses a removed vertex");
      face.vi[k] = id;
    }
    if (corners == 3) face.vi[3] = face.vi[2];
    rep.face_map[static_cast<size_t>(f)] = out.raw().m_F.Count();
    out.raw().m_F.Append(face);
    kept_faces.push_back(f);
  }
  if (mesh.HasTextureCoordinates()) {
    std::vector<Point2d> uvs;
    for (const int v : kept_vertices) uvs.push_back(mesh.TextureCoordinateAt(v));
    out.SetTextureCoordinates(uvs);
  }
  if (mesh.HasVertexColors()) {
    std::vector<Color> colors;
    for (const int v : kept_vertices) colors.push_back(mesh.VertexColorAt(v));
    out.SetVertexColors(colors);
    if (mesh.HasVertexAlpha()) {
      std::vector<unsigned char> alpha;
      for (const int v : kept_vertices) alpha.push_back(mesh.VertexAlphaAt(v));
      out.SetVertexAlpha(alpha);
    }
  }
  if (mesh.HasFaceGroupNames()) {
    std::vector<std::string> names;
    for (const int f : kept_faces) names.push_back(mesh.FaceGroupNameAt(f));
    out.SetFaceGroupNames(names);
  }
  if (mesh.HasFaceMaterialNames()) {
    std::vector<std::string> names;
    for (const int f : kept_faces) names.push_back(mesh.FaceMaterialNameAt(f));
    out.SetFaceMaterialNames(names);
  }
  if (mesh.HasFaceMaterialColors()) {
    std::vector<Color> colors;
    for (const int f : kept_faces) colors.push_back(mesh.FaceMaterialColorAt(f));
    out.SetFaceMaterialColors(colors);
  }
  if (report != nullptr) *report = rep;
  return out;
}

Mesh MakeTorusSolid(const Point3d& center, const Vector3d& axis, double torus_size, bool torus_is_diameter, double tube_size, bool tube_is_diameter, int major_segments, int minor_segments) {
  if (!std::isfinite(torus_size) || !std::isfinite(tube_size)) throw std::invalid_argument("the torus and tube sizes must be finite");
  if (!std::isfinite(center.x) || !std::isfinite(center.y) || !std::isfinite(center.z)) throw std::invalid_argument("the centre must be finite");
  if (!(axis.Length() > 0.0) || !std::isfinite(axis.Length())) throw std::invalid_argument("the axis must not be zero");
  if (major_segments < 3 || minor_segments < 3) throw std::invalid_argument("both segment counts must be at least 3");
  const double ring = torus_is_diameter ? torus_size / 2.0 : torus_size;
  const double tube = tube_is_diameter ? tube_size / 2.0 : tube_size;
  if (ring == 0.0) throw std::invalid_argument("the torus radius must not be zero");
  if (!(tube > 0.0)) throw std::invalid_argument("the tube radius must be positive");
  if (ring > 0.0) {
    if (!(ring > tube)) throw std::invalid_argument("a ring torus needs a torus radius larger than the tube radius");
    return Mesh::Torus(center, axis, ring, tube, major_segments, minor_segments);
  }
  const double c = -ring;
  if (!(tube > c)) throw std::invalid_argument("a football needs a tube radius larger than the size of the negative torus radius");
  const double half_length = std::sqrt(tube * tube - c * c);
  const double psi0 = std::acos(c / tube);
  std::vector<Point2d> profile;
  for (int i = 0; i <= minor_segments; ++i) {
    const double psi = -psi0 + 2.0 * psi0 * static_cast<double>(i) / static_cast<double>(minor_segments);
    double radius = tube * std::cos(psi) - c;
    double height = tube * std::sin(psi);
    if (i == 0 || i == minor_segments) {
      radius = 0.0;
      height = (i == 0) ? -half_length : half_length;
    }
    profile.push_back(Point2d(radius, height));
  }
  return Mesh::RevolveProfile(profile, center, axis, major_segments);
}

}  // namespace dino8::kernel
