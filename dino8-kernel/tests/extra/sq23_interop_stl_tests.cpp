// SQ23 interop squad: STL export of large closed meshes (Mesh::SaveStl, Mesh::SaveStlBinary).
//
// Row D8-GH-TTTOOLBX-6818: export meshes to STL for fabrication and 3D printing; the exported volume equals the model's volume within 0.1 % and the file has no
// non-manifold edges (checked here on a mesh of 50,000 triangles; Breps and the definition component are the split row).
// -> Sq23InteropStlPrism50kVolumeManifold, Sq23InteropStlBoxQuadsAreSplit
//
// ORACLE. The model is a regular n-gon prism (n = 12,500: 12,500 quad sides, two triangle fans = 50,000 facets once the quads are split) whose volume is the
// closed form (n / 2) R^2 sin(2 pi / n) H. The files are decoded by readers written for this test from the public STL description (binary: 80 bytes, uint32
// count, 50-byte records of 12 little-endian floats and a uint16; ASCII: facet / outer loop / vertex / endloop / endfacet), the volume is summed from the
// decoded triangles as signed tetrahedra against the origin in double precision, and manifoldness is the textbook condition for a closed oriented triangle
// mesh: welding vertices by their written coordinates, every undirected edge is used by exactly two facets, once in each direction. Facet normals are compared
// with the cross product of the facet's own edges. Controls: a copy with one side quad removed has boundary edges, a copy with one facet reversed has
// edges used twice in the same direction.
//
// Clauses: s1 binary file size 84 + 50 N, count N = 50,000, attribute bytes 0, volume within 0.1 % of the closed form (and within 1e-5), no non-manifold edge,
//   normals unit and equal to the facet's cross product, outward; s2 the same for the ASCII file; s3 controls detect an open and a reversed mesh; s4 a box of 6
//   quads gives 12 facets, 24 volume, 52 surface area, vertex coordinates exactly the written float values, both formats agree facet by facet.
// ============================================================================================================================================
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Mesh;
using dino8::kernel::Result;
using V3 = std::array<double, 3>;

struct Facet {
  V3 n;
  V3 v[3];
  std::string key[3];  // vertex identity: the exact written coordinates
};

std::string Slurp(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

std::string Tmp(const char* leaf) { return "/tmp/d8_sq23_stl_" + std::to_string(static_cast<long>(getpid())) + "_" + leaf; }

bool DecodeBinary(const std::string& b, std::vector<Facet>& out, uint16_t* max_attr = nullptr) {
  out.clear();
  if (b.size() < 84) return false;
  uint32_t n;
  std::memcpy(&n, b.data() + 80, 4);
  if (b.size() != 84 + 50ull * n) return false;
  uint16_t attr_max = 0;
  for (uint32_t i = 0; i < n; ++i) {
    const char* r = b.data() + 84 + 50ull * i;
    float f[12];
    std::memcpy(f, r, 48);
    uint16_t a;
    std::memcpy(&a, r + 48, 2);
    attr_max = std::max(attr_max, a);
    Facet t;
    t.n = {f[0], f[1], f[2]};
    for (int k = 0; k < 3; ++k) {
      t.v[k] = {f[3 + 3 * k], f[4 + 3 * k], f[5 + 3 * k]};
      char key[64];
      std::snprintf(key, sizeof key, "%08x,%08x,%08x", *reinterpret_cast<const uint32_t*>(&f[3 + 3 * k]), *reinterpret_cast<const uint32_t*>(&f[4 + 3 * k]),
                    *reinterpret_cast<const uint32_t*>(&f[5 + 3 * k]));
      t.key[k] = key;
    }
    out.push_back(t);
  }
  if (max_attr) *max_attr = attr_max;
  return true;
}

bool DecodeAscii(const std::string& text, std::vector<Facet>& out) {
  out.clear();
  std::istringstream in(text);
  std::string line;
  if (!std::getline(in, line) || line.compare(0, 5, "solid") != 0) return false;
  Facet cur;
  int state = 0, nv = 0;
  bool ended = false;
  while (std::getline(in, line)) {
    std::istringstream ls(line);
    std::string w;
    if (!(ls >> w)) continue;
    if (w == "facet" && state == 0) {
      std::string normal;
      std::string nx, ny, nz;
      ls >> normal >> nx >> ny >> nz;
      if (normal != "normal") return false;
      cur.n = {std::strtof(nx.c_str(), nullptr), std::strtof(ny.c_str(), nullptr), std::strtof(nz.c_str(), nullptr)};
      state = 1;
      nv = 0;
    } else if (w == "outer" && state == 1) {
      state = 2;
    } else if (w == "vertex" && state == 2 && nv < 3) {
      std::string x, y, z;
      ls >> x >> y >> z;
      cur.v[nv] = {std::strtof(x.c_str(), nullptr), std::strtof(y.c_str(), nullptr), std::strtof(z.c_str(), nullptr)};  // the file holds float32 values written as shortest text
      cur.key[nv] = x + "," + y + "," + z;
      ++nv;
    } else if (w == "endloop" && state == 2 && nv == 3) {
      state = 3;
    } else if (w == "endfacet" && state == 3) {
      out.push_back(cur);
      state = 0;
    } else if (w == "endsolid" && state == 0) {
      ended = true;
    } else {
      return false;
    }
  }
  return ended && state == 0;
}

double SignedVolume(const std::vector<Facet>& f) {
  double v = 0;
  for (const Facet& t : f) {
    const V3 &a = t.v[0], &b = t.v[1], &c = t.v[2];
    v += (a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) + a[2] * (b[0] * c[1] - b[1] * c[0])) / 6.0;
  }
  return v;
}

double Area(const std::vector<Facet>& f) {
  double s = 0;
  for (const Facet& t : f) {
    const V3 e1 = {t.v[1][0] - t.v[0][0], t.v[1][1] - t.v[0][1], t.v[1][2] - t.v[0][2]};
    const V3 e2 = {t.v[2][0] - t.v[0][0], t.v[2][1] - t.v[0][1], t.v[2][2] - t.v[0][2]};
    const V3 c = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
    s += 0.5 * std::sqrt(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
  }
  return s;
}

struct EdgeReport {
  size_t edges = 0, used_once = 0, used_more = 0, same_direction = 0;
  bool manifold() const { return edges > 0 && used_once == 0 && used_more == 0 && same_direction == 0; }
};

EdgeReport Edges(const std::vector<Facet>& f) {
  std::map<std::string, int> ids;
  auto id = [&](const std::string& k) { return ids.emplace(k, static_cast<int>(ids.size())).first->second; };
  std::map<std::pair<int, int>, int> dir;  // directed edge -> uses
  for (const Facet& t : f)
    for (int k = 0; k < 3; ++k) ++dir[{id(t.key[k]), id(t.key[(k + 1) % 3])}];
  EdgeReport r;
  std::map<std::pair<int, int>, std::pair<int, int>> und;  // undirected -> (forward uses, backward uses)
  for (const auto& kv : dir) {
    const int a = kv.first.first, b = kv.first.second;
    auto& u = und[{std::min(a, b), std::max(a, b)}];
    (a < b ? u.first : u.second) += kv.second;
  }
  r.edges = und.size();
  for (const auto& kv : und) {
    const int total = kv.second.first + kv.second.second;
    if (total == 1) ++r.used_once;
    else if (total > 2) ++r.used_more;
    else if (kv.second.first == 2 || kv.second.second == 2) ++r.same_direction;
  }
  return r;
}

// Prism with n sides: vertices 0..n-1 bottom ring, n..2n-1 top ring, 2n bottom centre, 2n+1 top centre; quads for the sides, fans for the caps; outward winding.
Mesh Prism(int n, double radius, double height, double cx, double cy, int skip_side = -1, bool flip_one_cap_face = false) {
  Mesh m;
  ON_Mesh& raw = m.raw();
  const double two_pi = 6.283185307179586476925287;
  for (int i = 0; i < n; ++i) raw.m_V.Append(ON_3fPoint(static_cast<float>(cx + radius * std::cos(two_pi * i / n)), static_cast<float>(cy + radius * std::sin(two_pi * i / n)), 0.0f));
  for (int i = 0; i < n; ++i) raw.m_V.Append(ON_3fPoint(static_cast<float>(cx + radius * std::cos(two_pi * i / n)), static_cast<float>(cy + radius * std::sin(two_pi * i / n)), static_cast<float>(height)));
  raw.m_V.Append(ON_3fPoint(static_cast<float>(cx), static_cast<float>(cy), 0.0f));
  raw.m_V.Append(ON_3fPoint(static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(height)));
  auto face = [&](int a, int b, int c, int d) {
    ON_MeshFace f;
    f.vi[0] = a; f.vi[1] = b; f.vi[2] = c; f.vi[3] = d;
    raw.m_F.Append(f);
  };
  for (int i = 0; i < n; ++i) {
    const int j = (i + 1) % n;
    if (i != skip_side) face(i, j, n + j, n + i);                       // side, counter-clockwise seen from outside
    face(2 * n, j, i, i);                                               // bottom fan, normal -z: (centre, j, i)
    if (flip_one_cap_face && i == 0) face(2 * n + 1, n + j, n + i, n + i);  // reversed top facet
    else face(2 * n + 1, n + i, n + j, n + j);                          // top fan, normal +z
  }
  return m;
}

}  // namespace

D8_EXTRA_TEST(Sq23InteropStlPrism50kVolumeManifold) {
  using d8test::Check;
  const int n = 12500;
  const double R = 2.5, H = 4.0, cx = 1.0, cy = -2.0;
  const double exact = 0.5 * n * R * R * std::sin(2 * 3.14159265358979323846 / n) * H;  // (n / 2) R^2 sin(2 pi / n) H
  Mesh m = Prism(n, R, H, cx, cy);
  const std::string pb = Tmp("prism.stl"), pa = Tmp("prism_ascii.stl");
  Check(m.SaveStlBinary(pb) == Result::Ok && m.SaveStl(pa) == Result::Ok, "stl prism: both writers succeed on the 50,000-facet mesh");
  const std::string bin = Slurp(pb), asc = Slurp(pa);
  std::vector<Facet> fb, fa;
  uint16_t attr = 99;
  Check(DecodeBinary(bin, fb, &attr) && fb.size() == 50000 && bin.size() == 84 + 50ull * 50000 && attr == 0, "stl prism: binary file is 84 + 50 * 50,000 bytes, 50,000 facets, attribute bytes 0");
  Check(DecodeAscii(asc, fa) && fa.size() == 50000, "stl prism: the ASCII file decodes to 50,000 facets");
  for (int pass = 0; pass < 2; ++pass) {
    const std::vector<Facet>& f = pass == 0 ? fb : fa;
    const std::string tag = pass == 0 ? "binary" : "ASCII";
    const double vol = SignedVolume(f);
    Check(std::fabs(vol - exact) <= 0.001 * exact, ("stl prism: " + tag + " volume within 0.1 % of the closed form").c_str());
    Check(std::fabs(vol - exact) <= 1e-5 * exact, ("stl prism: " + tag + " volume within 1e-5 of the closed form").c_str());
    const EdgeReport e = Edges(f);
    Check(e.manifold() && e.edges == 75000, ("stl prism: " + tag + " has 75,000 edges (3 * 50,000 / 2), each used twice in opposite directions").c_str());
    // Euler characteristic of the welded mesh: V - E + F = 2 for a closed sphere-like surface.
    std::map<std::string, int> verts;
    for (const Facet& t : f)
      for (int k = 0; k < 3; ++k) verts[t.key[k]] = 0;
    Check(static_cast<long>(verts.size()) - static_cast<long>(e.edges) + static_cast<long>(f.size()) == 2, ("stl prism: " + tag + " satisfies V - E + F = 2").c_str());
    bool normals = true, outward = true;
    for (size_t i = 0; i < f.size(); i += 7) {  // every 7th facet (7142 facets of both kinds)
      const Facet& t = f[i];
      const V3 e1 = {t.v[1][0] - t.v[0][0], t.v[1][1] - t.v[0][1], t.v[1][2] - t.v[0][2]};
      const V3 e2 = {t.v[2][0] - t.v[0][0], t.v[2][1] - t.v[0][1], t.v[2][2] - t.v[0][2]};
      V3 c = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
      const double len = std::sqrt(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
      if (len == 0) { normals = false; continue; }
      for (double& x : c) x /= len;
      const double nl = std::sqrt(t.n[0] * t.n[0] + t.n[1] * t.n[1] + t.n[2] * t.n[2]);
      if (std::fabs(nl - 1) > 1e-5 || std::fabs(t.n[0] - c[0]) > 1e-4 || std::fabs(t.n[1] - c[1]) > 1e-4 || std::fabs(t.n[2] - c[2]) > 1e-4) normals = false;
      // outward: from the prism's axis point at mid height to the facet centroid
      const V3 cen = {(t.v[0][0] + t.v[1][0] + t.v[2][0]) / 3 - cx, (t.v[0][1] + t.v[1][1] + t.v[2][1]) / 3 - cy, (t.v[0][2] + t.v[1][2] + t.v[2][2]) / 3 - H / 2};
      if (t.n[0] * cen[0] + t.n[1] * cen[1] + t.n[2] * cen[2] <= 0) outward = false;
    }
    Check(normals, ("stl prism: " + tag + " facet normals are unit length and equal the cross product of the facet's edges").c_str());
    Check(outward, ("stl prism: " + tag + " facet normals point away from the inside").c_str());
  }
  // s3 controls: one side quad removed (2 facets fewer): boundary edges appear; one cap facet reversed: edges used twice in one direction.
  Mesh open = Prism(n, R, H, cx, cy, 17);
  const std::string po = Tmp("open.stl");
  std::vector<Facet> fo;
  Check(open.SaveStlBinary(po) == Result::Ok && DecodeBinary(Slurp(po), fo) && fo.size() == 49998, "stl prism: control: the mesh without one side quad exports 49,998 facets");
  const EdgeReport eo = Edges(fo);
  Check(!eo.manifold() && eo.used_once == 4, "stl prism: control: the missing quad leaves exactly 4 boundary edges");
  Mesh flipped = Prism(n, R, H, cx, cy, -1, true);
  const std::string pf = Tmp("flipped.stl");
  std::vector<Facet> ff;
  Check(flipped.SaveStlBinary(pf) == Result::Ok && DecodeBinary(Slurp(pf), ff) && ff.size() == 50000, "stl prism: control: the mesh with one reversed cap facet exports 50,000 facets");
  const EdgeReport ef = Edges(ff);
  Check(!ef.manifold() && ef.same_direction > 0, "stl prism: control: a reversed facet makes edges used twice in the same direction");
  // The volume check itself separates: a prism of 2 % smaller radius is outside 0.1 % of the closed form.
  std::vector<Facet> small;
  Mesh sm = Prism(n, R * 0.98, H, cx, cy);
  const std::string ps = Tmp("small.stl");
  Check(sm.SaveStlBinary(ps) == Result::Ok && DecodeBinary(Slurp(ps), small) && std::fabs(SignedVolume(small) - exact) > 0.001 * exact, "stl prism: control: a prism with 2 % smaller radius is outside the 0.1 % bound");
  for (const std::string& p : {pb, pa, po, pf, ps}) std::remove(p.c_str());
}

D8_EXTRA_TEST(Sq23InteropStlBoxQuadsAreSplit) {
  using d8test::Check;
  // A 2 x 3 x 4 box from 6 quads with outward winding. Volume 2 * 3 * 4 = 24, surface 2 (2*3 + 2*4 + 3*4) = 52.
  Mesh m;
  ON_Mesh& raw = m.raw();
  const float x[2] = {-1.0f, 1.0f}, y[2] = {0.5f, 3.5f}, z[2] = {10.0f, 14.0f};
  for (int k = 0; k < 2; ++k)
    for (int j = 0; j < 2; ++j)
      for (int i = 0; i < 2; ++i) raw.m_V.Append(ON_3fPoint(x[i], y[j], z[k]));  // index = i + 2 j + 4 k
  auto q = [&](int a, int b, int c, int d) {
    ON_MeshFace f;
    f.vi[0] = a; f.vi[1] = b; f.vi[2] = c; f.vi[3] = d;
    raw.m_F.Append(f);
  };
  q(0, 2, 3, 1);  // z = 10 face, normal -z
  q(4, 5, 7, 6);  // z = 14, +z
  q(0, 1, 5, 4);  // y = 0.5, -y
  q(2, 6, 7, 3);  // y = 3.5, +y
  q(0, 4, 6, 2);  // x = -1, -x
  q(1, 3, 7, 5);  // x = +1, +x
  const std::string pb = Tmp("box.stl"), pa = Tmp("box_ascii.stl");
  Check(m.SaveStlBinary(pb) == Result::Ok && m.SaveStl(pa) == Result::Ok, "stl box: both writers succeed");
  std::vector<Facet> fb, fa;
  Check(DecodeBinary(Slurp(pb), fb) && fb.size() == 12 && DecodeAscii(Slurp(pa), fa) && fa.size() == 12, "stl box: 6 quads become 12 facets in both formats");
  for (int pass = 0; pass < 2; ++pass) {
    const std::vector<Facet>& f = pass == 0 ? fb : fa;
    const std::string tag = pass == 0 ? "binary" : "ASCII";
    Check(std::fabs(SignedVolume(f) - 24.0) < 1e-4, ("stl box: " + tag + " volume 24").c_str());
    Check(std::fabs(Area(f) - 52.0) < 1e-4, ("stl box: " + tag + " surface area 52").c_str());
    Check(Edges(f).manifold() && Edges(f).edges == 18, ("stl box: " + tag + " is a closed oriented mesh with 18 edges").c_str());
  }
  // Coordinates are exactly the stored floats, nothing scaled or shifted.
  bool exact = true;
  for (const Facet& t : fb)
    for (int k = 0; k < 3; ++k) {
      if (!(t.v[k][0] == -1.0 || t.v[k][0] == 1.0) || !(t.v[k][1] == 0.5 || t.v[k][1] == 3.5) || !(t.v[k][2] == 10.0 || t.v[k][2] == 14.0)) exact = false;
    }
  Check(exact, "stl box: every vertex coordinate is exactly one of the written floats (-1 or 1, 0.5 or 3.5, 10 or 14)");
  // Both formats agree facet by facet within the printed precision.
  bool agree = fb.size() == fa.size();
  for (size_t i = 0; agree && i < fb.size(); ++i)
    for (int k = 0; k < 3; ++k)
      for (int c = 0; c < 3; ++c)
        if (std::fabs(fb[i].v[k][c] - fa[i].v[k][c]) > 1e-6) agree = false;
  Check(agree, "stl box: the ASCII and binary files list the same vertices in the same order");
  // Each of the 6 faces has its two facets with the face's outward normal: the six distinct normals are the axes.
  std::map<std::string, int> normals;
  for (const Facet& t : fb) {
    char b[64];
    std::snprintf(b, sizeof b, "%.3f,%.3f,%.3f", t.n[0], t.n[1], t.n[2]);
    ++normals[b];
  }
  Check(normals.size() == 6 && normals["0.000,0.000,-1.000"] == 2 && normals["0.000,0.000,1.000"] == 2 && normals["0.000,-1.000,0.000"] == 2 && normals["0.000,1.000,0.000"] == 2 &&
            normals["-1.000,0.000,0.000"] == 2 && normals["1.000,0.000,0.000"] == 2,
        "stl box: the facet normals are the six outward axes, two facets each");
  // An empty mesh writes a valid empty file.
  Mesh empty;
  const std::string pe = Tmp("empty.stl");
  std::vector<Facet> fe;
  Check(empty.SaveStlBinary(pe) == Result::Ok && DecodeBinary(Slurp(pe), fe) && fe.empty(), "stl box: an empty mesh writes a binary file of 84 bytes with 0 facets");
  for (const std::string& p : {pb, pa, pe}) std::remove(p.c_str());
}
