#include "dino8/kernel/mesh_sq26.h"

#include <vector>
#include <cmath>
#include <stdexcept>
#include <string>

#include <map>
#include <tuple>

#include "dino8/kernel/mesh_sq17.h"
#include "dino8/kernel/mesh_sq24.h"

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

namespace {

constexpr double kTwoPi = 6.283185307179586476925286766559;

bool PositiveFinite(double v) { return std::isfinite(v) && v > 0.0; }

// The lattice box: vertices (i, j, k) of the grid on its surface get ids in order of first use.
FaceMesh BoxCage(const MeshPrimitiveSpec& s) {
  if (s.length_divisions < 1 || s.width_divisions < 1 || s.height_divisions < 1) throw std::invalid_argument("a box needs at least one division in every direction");
  if (!PositiveFinite(s.length) || !PositiveFinite(s.width) || !PositiveFinite(s.height)) throw std::invalid_argument("the box extents must be finite and positive");
  const int n[3] = {s.length_divisions, s.width_divisions, s.height_divisions};
  const double ext[3] = {s.length, s.width, s.height};
  FaceMesh m;
  std::map<std::tuple<int, int, int>, int> ids;
  const auto vertex = [&](int i, int j, int k) {
    const auto key = std::make_tuple(i, j, k);
    const auto it = ids.find(key);
    if (it != ids.end()) return it->second;
    m.vertices.push_back(Point3d(s.origin.x + ext[0] * i / n[0], s.origin.y + ext[1] * j / n[1], s.origin.z + ext[2] * k / n[2]));
    return ids[key] = static_cast<int>(m.vertices.size()) - 1;
  };
  // (fixed axis, its lattice value, first in-plane axis u, second v) with u x v the outward normal
  const int sides[6][4] = {{0, 1, 1, 2}, {0, 0, 2, 1}, {1, 1, 2, 0}, {1, 0, 0, 2}, {2, 1, 0, 1}, {2, 0, 1, 0}};
  for (const auto& side : sides) {
    const int fixed = side[0], u = side[2], v = side[3];
    const int at = side[1] == 1 ? n[fixed] : 0;
    for (int a = 0; a < n[u]; ++a) {
      for (int b = 0; b < n[v]; ++b) {
        int c[4][3];
        for (int q = 0; q < 4; ++q) {
          c[q][fixed] = at;
          c[q][u] = a + (q == 1 || q == 2 ? 1 : 0);
          c[q][v] = b + (q >= 2 ? 1 : 0);
        }
        m.faces.push_back({vertex(c[0][0], c[0][1], c[0][2]), vertex(c[1][0], c[1][1], c[1][2]), vertex(c[2][0], c[2][1], c[2][2]), vertex(c[3][0], c[3][1], c[3][2])});
      }
    }
  }
  return m;
}

// Cylinder (cone == false) or cone (cone == true) on the plane z = origin.z.
FaceMesh RoundCage(const MeshPrimitiveSpec& s, bool cone) {
  if (s.axis_divisions < 3 || s.height_divisions < 1 || s.base_divisions < 1) throw std::invalid_argument("a cylinder or cone needs 3 or more axis divisions and 1 or more height and base divisions");
  if (!PositiveFinite(s.radius) || !PositiveFinite(s.height)) throw std::invalid_argument("the radius and height must be finite and positive");
  const int n = s.axis_divisions, rows = s.height_divisions, rings = s.base_divisions;
  FaceMesh m;
  const auto ring_point = [&](double radius, double z, int i) { return Point3d(s.origin.x + radius * std::cos(kTwoPi * i / n), s.origin.y + radius * std::sin(kTwoPi * i / n), s.origin.z + z); };
  // side rings k = 0 .. rows (rows - 1 for a cone: the apex follows); ids k * n + i
  const int side_rings = cone ? rows : rows + 1;
  for (int k = 0; k < side_rings; ++k) {
    const double radius = cone ? s.radius * (1.0 - static_cast<double>(k) / rows) : s.radius;
    for (int i = 0; i < n; ++i) m.vertices.push_back(ring_point(radius, s.height * k / rows, i));
  }
  int apex = -1;
  if (cone) {
    m.vertices.push_back(Point3d(s.origin.x, s.origin.y, s.origin.z + s.height));
    apex = static_cast<int>(m.vertices.size()) - 1;
  }
  const auto side_id = [&](int k, int i) { return k * n + (i % n); };
  for (int k = 0; k + 1 < side_rings; ++k)
    for (int i = 0; i < n; ++i) m.faces.push_back({side_id(k, i), side_id(k, i + 1), side_id(k + 1, i + 1), side_id(k + 1, i)});
  if (cone)
    for (int i = 0; i < n; ++i) m.faces.push_back({side_id(side_rings - 1, i), side_id(side_rings - 1, i + 1), apex});
  // caps: inner rings 1 .. rings - 1 at radius radius * j / rings and the centre; ring `rings` is the side ring of that cap
  const int caps = cone ? 1 : 2;
  for (int cap = 0; cap < caps; ++cap) {
    const bool top = cap == 1;
    const double z = top ? s.height : 0.0;
    const int side_ring = top ? rows : 0;
    std::vector<int> ring_ids(static_cast<size_t>(rings + 1) * n);  // [j * n + i] for j = 1 .. rings
    for (int j = 1; j < rings; ++j) {
      for (int i = 0; i < n; ++i) {
        m.vertices.push_back(ring_point(s.radius * j / rings, z, i));
        ring_ids[static_cast<size_t>(j) * n + i] = static_cast<int>(m.vertices.size()) - 1;
      }
    }
    for (int i = 0; i < n; ++i) ring_ids[static_cast<size_t>(rings) * n + i] = side_id(side_ring, i);
    m.vertices.push_back(Point3d(s.origin.x, s.origin.y, s.origin.z + z));
    const int centre = static_cast<int>(m.vertices.size()) - 1;
    for (int i = 0; i < n; ++i) {
      const int a = ring_ids[static_cast<size_t>(1) * n + i], b = ring_ids[static_cast<size_t>(1) * n + (i + 1) % n];
      if (top) m.faces.push_back({centre, a, b});
      else m.faces.push_back({centre, b, a});
    }
    for (int j = 1; j < rings; ++j) {
      for (int i = 0; i < n; ++i) {
        const int in0 = ring_ids[static_cast<size_t>(j) * n + i], in1 = ring_ids[static_cast<size_t>(j) * n + (i + 1) % n];
        const int out0 = ring_ids[static_cast<size_t>(j + 1) * n + i], out1 = ring_ids[static_cast<size_t>(j + 1) * n + (i + 1) % n];
        if (top) m.faces.push_back({in0, out0, out1, in1});
        else m.faces.push_back({in0, in1, out1, out0});
      }
    }
  }
  return m;
}

FaceMesh SphereCage(const MeshPrimitiveSpec& s) {
  if (s.axis_divisions < 3 || s.height_divisions < 2) throw std::invalid_argument("a sphere needs 3 or more axis divisions and 2 or more height divisions");
  if (!PositiveFinite(s.radius)) throw std::invalid_argument("the radius must be finite and positive");
  const int n = s.axis_divisions, bands = s.height_divisions;
  FaceMesh m;
  m.vertices.push_back(Point3d(s.origin.x, s.origin.y, s.origin.z - s.radius));
  for (int j = 1; j < bands; ++j) {
    const double theta = kTwoPi / 2.0 * j / bands;
    for (int i = 0; i < n; ++i) {
      m.vertices.push_back(Point3d(s.origin.x + s.radius * std::sin(theta) * std::cos(kTwoPi * i / n), s.origin.y + s.radius * std::sin(theta) * std::sin(kTwoPi * i / n), s.origin.z - s.radius * std::cos(theta)));
    }
  }
  m.vertices.push_back(Point3d(s.origin.x, s.origin.y, s.origin.z + s.radius));
  const int north = static_cast<int>(m.vertices.size()) - 1;
  const auto id = [&](int j, int i) { return 1 + (j - 1) * n + (i % n); };
  for (int i = 0; i < n; ++i) m.faces.push_back({0, id(1, i + 1), id(1, i)});
  for (int j = 1; j + 1 < bands; ++j)
    for (int i = 0; i < n; ++i) m.faces.push_back({id(j, i), id(j, i + 1), id(j + 1, i + 1), id(j + 1, i)});
  for (int i = 0; i < n; ++i) m.faces.push_back({north, id(bands - 1, i), id(bands - 1, i + 1)});
  return m;
}

FaceMesh TorusCage(const MeshPrimitiveSpec& s) {
  if (s.axis_divisions < 3 || s.tube_divisions < 3) throw std::invalid_argument("a torus needs 3 or more divisions round the axis and round the tube");
  if (!PositiveFinite(s.radius) || !PositiveFinite(s.tube_radius) || !(s.tube_radius < s.radius)) throw std::invalid_argument("a torus needs a tube radius that is positive and smaller than the torus radius");
  const int n = s.axis_divisions, t = s.tube_divisions;
  FaceMesh m;
  for (int i = 0; i < n; ++i) {
    for (int j = 0; j < t; ++j) {
      const double rho = s.radius + s.tube_radius * std::cos(kTwoPi * j / t);
      m.vertices.push_back(Point3d(s.origin.x + rho * std::cos(kTwoPi * i / n), s.origin.y + rho * std::sin(kTwoPi * i / n), s.origin.z + s.tube_radius * std::sin(kTwoPi * j / t)));
    }
  }
  const auto id = [&](int i, int j) { return (i % n) * t + (j % t); };
  for (int i = 0; i < n; ++i)
    for (int j = 0; j < t; ++j) m.faces.push_back({id(i, j), id(i + 1, j), id(i + 1, j + 1), id(i, j + 1)});
  return m;
}

}  // namespace

SmoothMeshObject MakeMeshPrimitive(const MeshPrimitiveSpec& spec) {
  if (spec.smoothness < 0 || spec.smoothness > 4) throw std::invalid_argument("the smoothness level must be from 0 to 4");
  if (!std::isfinite(spec.origin.x) || !std::isfinite(spec.origin.y) || !std::isfinite(spec.origin.z)) throw std::invalid_argument("the origin must be finite");
  FaceMesh cage;
  switch (spec.kind) {
    case MeshPrimitiveKind::Box: cage = BoxCage(spec); break;
    case MeshPrimitiveKind::Cylinder: cage = RoundCage(spec, false); break;
    case MeshPrimitiveKind::Cone: cage = RoundCage(spec, true); break;
    case MeshPrimitiveKind::Sphere: cage = SphereCage(spec); break;
    case MeshPrimitiveKind::Torus: cage = TorusCage(spec); break;
  }
  SmoothMeshObject object;
  object.cage = MeshFromFaceMesh(cage);
  object.level = spec.smoothness;
  object.refined = false;
  return object;
}

}  // namespace dino8::kernel
