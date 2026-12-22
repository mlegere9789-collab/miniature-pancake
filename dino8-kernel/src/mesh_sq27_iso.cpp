#include "dino8/kernel/mesh_sq27_iso.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>

namespace dino8::kernel {

namespace {

constexpr double kMaxNodes = 64.0e6;

void CheckGrid(const ScalarGrid& g) {
  if (g.nx < 2 || g.ny < 2 || g.nz < 2) throw std::invalid_argument("a grid needs at least 2 nodes along every axis");
  if (!(g.spacing > 0.0) || !std::isfinite(g.spacing)) throw std::invalid_argument("the grid spacing must be finite and positive");
  if (!std::isfinite(g.origin.x) || !std::isfinite(g.origin.y) || !std::isfinite(g.origin.z)) throw std::invalid_argument("the grid origin must be finite");
  const double total = static_cast<double>(g.nx) * static_cast<double>(g.ny) * static_cast<double>(g.nz);
  if (static_cast<double>(g.values.size()) != total) throw std::invalid_argument("the number of values does not match the grid size");
  for (const double v : g.values) {
    if (!std::isfinite(v)) throw std::invalid_argument("a grid value is not finite");
  }
}

// Determinant of the integer vectors u, v, w (columns).
int Det3(const int u[3], const int v[3], const int w[3]) {
  return u[0] * (v[1] * w[2] - v[2] * w[1]) - u[1] * (v[0] * w[2] - v[2] * w[0]) + u[2] * (v[0] * w[1] - v[1] * w[0]);
}

}  // namespace

ScalarGrid SampleGrid(const std::function<double(const Point3d&)>& field, const Point3d& origin, double spacing, int nx, int ny, int nz) {
  ScalarGrid g;
  g.origin = origin;
  g.spacing = spacing;
  g.nx = nx;
  g.ny = ny;
  g.nz = nz;
  const double total = static_cast<double>(nx) * static_cast<double>(ny) * static_cast<double>(nz);
  if (total > kMaxNodes) throw std::invalid_argument("the grid has too many nodes");
  for (int k = 0; k < nz; ++k) {
    for (int j = 0; j < ny; ++j) {
      for (int i = 0; i < nx; ++i) g.values.push_back(field(g.PointAt(i, j, k)));
    }
  }
  CheckGrid(g);
  return g;
}

FaceMesh ExtractIsoSurface(const ScalarGrid& grid, double iso) {
  CheckGrid(grid);
  if (!std::isfinite(iso)) throw std::invalid_argument("the iso value must be finite");
  FaceMesh mesh;
  std::map<std::pair<long long, long long>, int> vertex_of;
  const auto node_id = [&grid](int i, int j, int k) {
    return static_cast<long long>(i) + static_cast<long long>(grid.nx) * (static_cast<long long>(j) + static_cast<long long>(grid.ny) * static_cast<long long>(k));
  };
  // The six tetrahedra of a cube: the corner bits are x = 1, y = 2, z = 4 and every tetrahedron is the path from corner 0 to corner 7 that adds the axes in one order.
  static const int kAxisOrders[6][2] = {{1, 2}, {1, 4}, {2, 1}, {2, 4}, {4, 1}, {4, 2}};
  for (int k = 0; k + 1 < grid.nz; ++k) {
    for (int j = 0; j + 1 < grid.ny; ++j) {
      for (int i = 0; i + 1 < grid.nx; ++i) {
        for (const auto& order : kAxisOrders) {
          int bits[4] = {0, order[0], order[0] | order[1], 7};
          int ci[4], cj[4], ck[4];
          double val[4];
          Point3d pos[4];
          long long id[4];
          int inside_count = 0;
          bool inside[4];
          for (int c = 0; c < 4; ++c) {
            ci[c] = i + (bits[c] & 1 ? 1 : 0);
            cj[c] = j + (bits[c] & 2 ? 1 : 0);
            ck[c] = k + (bits[c] & 4 ? 1 : 0);
            val[c] = grid.At(ci[c], cj[c], ck[c]);
            pos[c] = grid.PointAt(ci[c], cj[c], ck[c]);
            id[c] = node_id(ci[c], cj[c], ck[c]);
            inside[c] = val[c] > iso;
            if (inside[c]) inside_count += 1;
          }
          if (inside_count == 0 || inside_count == 4) continue;
          // The surface vertex on the edge between the inside corner a and the outside corner b.
          const auto edge_vertex = [&](int a, int b) {
            const double t = (val[a] - iso) / (val[a] - val[b]);
            std::pair<long long, long long> key;
            if (val[b] == iso) key = std::make_pair(id[b], id[b]);
            else key = std::make_pair(std::min(id[a], id[b]), std::max(id[a], id[b]));
            const auto it = vertex_of.find(key);
            if (it != vertex_of.end()) return it->second;
            const int vid = static_cast<int>(mesh.vertices.size());
            mesh.vertices.push_back(Point3d(pos[a].x + t * (pos[b].x - pos[a].x), pos[a].y + t * (pos[b].y - pos[a].y), pos[a].z + t * (pos[b].z - pos[a].z)));
            vertex_of[key] = vid;
            return vid;
          };
          int in[4], out[4];
          int ni = 0, no = 0;
          for (int c = 0; c < 4; ++c) {
            if (inside[c]) in[ni++] = c;
            else out[no++] = c;
          }
          std::vector<int> ring;  // the cut polygon, 3 or 4 vertices
          if (ni == 1) {
            for (int q = 0; q < 3; ++q) ring.push_back(edge_vertex(in[0], out[q]));
          } else if (ni == 3) {
            for (int q = 0; q < 3; ++q) ring.push_back(edge_vertex(in[q], out[0]));
          } else {
            ring.push_back(edge_vertex(in[0], out[0]));
            ring.push_back(edge_vertex(in[0], out[1]));
            ring.push_back(edge_vertex(in[1], out[1]));
            ring.push_back(edge_vertex(in[1], out[0]));
          }
          // Orientation from the lattice alone (integer corner offsets), so that nearly degenerate cuts are wound like all the others: the cut polygon's normal must point away from
          // the inside corners. For one inside corner a with outside corners d0, d1, d2 the ring (a d0, a d1, a d2) faces away from a when det(d0 - a, d1 - a, d2 - a) is positive;
          // for three inside corners the ring (i0 d, i1 d, i2 d) faces away from them when det(i0 - d, i1 - d, i2 - d) is negative; for two inside corners a, b and outside corners c, d
          // the ring (a c, a d, b d, b c) faces away from them when det(d - c, b - a, a - c) is negative.
          const auto offset = [&](int x, int y, int axis_x[3]) {
            axis_x[0] = ci[x] - ci[y];
            axis_x[1] = cj[x] - cj[y];
            axis_x[2] = ck[x] - ck[y];
          };
          int u[3], v[3], w[3];
          bool keep;
          if (ni == 1) {
            offset(out[0], in[0], u);
            offset(out[1], in[0], v);
            offset(out[2], in[0], w);
            keep = Det3(u, v, w) > 0;
          } else if (ni == 3) {
            offset(in[0], out[0], u);
            offset(in[1], out[0], v);
            offset(in[2], out[0], w);
            keep = Det3(u, v, w) < 0;
          } else {
            offset(out[1], out[0], u);
            offset(in[1], in[0], v);
            offset(in[0], out[0], w);
            keep = Det3(u, v, w) < 0;
          }
          if (!keep) std::reverse(ring.begin(), ring.end());
          const size_t m = ring.size();
          for (size_t q = 1; q + 1 < m; ++q) {
            const int a = ring[0], b = ring[q], c = ring[q + 1];
            if (a == b || b == c || a == c) continue;
            mesh.faces.push_back(std::vector<int>{a, b, c});
          }
        }
      }
    }
  }
  return mesh;
}

ScalarGrid SmoothGrid(const ScalarGrid& grid, int iterations) {
  CheckGrid(grid);
  if (iterations < 0) throw std::invalid_argument("iterations must not be negative");
  ScalarGrid cur = grid;
  ScalarGrid next = grid;
  for (int it = 0; it < iterations; ++it) {
    for (int k = 0; k < cur.nz; ++k) {
      for (int j = 0; j < cur.ny; ++j) {
        for (int i = 0; i < cur.nx; ++i) {
          double sum = 0.0;
          for (int dk = -1; dk <= 1; ++dk) {
            for (int dj = -1; dj <= 1; ++dj) {
              for (int di = -1; di <= 1; ++di) {
                const int ii = std::min(std::max(i + di, 0), cur.nx - 1);
                const int jj = std::min(std::max(j + dj, 0), cur.ny - 1);
                const int kk = std::min(std::max(k + dk, 0), cur.nz - 1);
                sum += cur.At(ii, jj, kk);
              }
            }
          }
          next.values[static_cast<size_t>(i) + static_cast<size_t>(cur.nx) * (static_cast<size_t>(j) + static_cast<size_t>(cur.ny) * static_cast<size_t>(k))] = sum / 27.0;
        }
      }
    }
    cur.values = next.values;
  }
  return cur;
}

double MetaballField(const std::vector<MetaCharge>& charges, const Point3d& p) {
  double sum = 0.0;
  for (const MetaCharge& c : charges) {
    const double dx = p.x - c.center.x;
    const double dy = p.y - c.center.y;
    const double dz = p.z - c.center.z;
    const double q = (dx * dx + dy * dy + dz * dz) / (c.radius * c.radius);
    const double w = std::max(0.0, 1.0 - q);
    sum += c.strength * w * w * w;
  }
  return sum;
}

FaceMesh MetaballMesh(const std::vector<MetaCharge>& charges, double iso, double cell) {
  if (charges.empty()) throw std::invalid_argument("at least one charge is needed");
  if (!(iso > 0.0) || !std::isfinite(iso)) throw std::invalid_argument("the iso value must be finite and positive");
  if (!(cell > 0.0) || !std::isfinite(cell)) throw std::invalid_argument("the cell size must be finite and positive");
  bool any_positive = false;
  double lo[3] = {0, 0, 0};
  double hi[3] = {0, 0, 0};
  for (const MetaCharge& c : charges) {
    if (!(c.radius > 0.0) || !std::isfinite(c.radius)) throw std::invalid_argument("a charge radius must be finite and positive");
    if (!std::isfinite(c.strength)) throw std::invalid_argument("a charge strength must be finite");
    if (!std::isfinite(c.center.x) || !std::isfinite(c.center.y) || !std::isfinite(c.center.z)) throw std::invalid_argument("a charge centre must be finite");
    if (!(c.strength > 0.0)) continue;
    const double cc[3] = {c.center.x, c.center.y, c.center.z};
    for (int a = 0; a < 3; ++a) {
      if (!any_positive || cc[a] - c.radius < lo[a]) lo[a] = cc[a] - c.radius;
      if (!any_positive || cc[a] + c.radius > hi[a]) hi[a] = cc[a] + c.radius;
    }
    any_positive = true;
  }
  if (!any_positive) throw std::invalid_argument("at least one charge needs a positive strength");
  int n[3];
  for (int a = 0; a < 3; ++a) {
    const double cells = std::ceil((hi[a] - lo[a]) / cell);
    if (!(cells < 100000.0)) throw std::invalid_argument("the lattice is too large");
    n[a] = static_cast<int>(cells) + 1;
  }
  const Point3d origin(lo[0], lo[1], lo[2]);
  const ScalarGrid grid = SampleGrid([&charges](const Point3d& p) { return MetaballField(charges, p); }, origin, cell, n[0], n[1], n[2]);
  return ExtractIsoSurface(grid, iso);
}

}  // namespace dino8::kernel
