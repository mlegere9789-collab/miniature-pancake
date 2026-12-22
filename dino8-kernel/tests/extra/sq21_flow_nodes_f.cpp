// Squad "flow", wave 21, file F: Catmull-Clark subdivision of open and pinched meshes, and the counts the component reports.
// The expected meshes come from a separate Catmull-Clark routine written in this file from the published rules (face point = mean of the corners; edge point = mean of its two ends and the two
// neighbouring face points, or its midpoint when the edge has one face (boundary) or more than two; vertex of valence n with only interior edges = (Q + 2 R + (n - 3) P) / n; vertex with exactly two
// boundary edges = (6 P + A + B) / 8; any other vertex stays), and from closed forms for the counts (V' = V + E + F, E' = 2 E + corners, F' = corners). Nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
namespace bl = dino8::flow::bl;

using P3 = std::array<double, 3>;
struct PolyMesh { std::vector<P3> v; std::vector<std::vector<int>> f; };

P3 Add(const P3& a, const P3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
P3 Mul(const P3& a, double k) { return {a[0] * k, a[1] * k, a[2] * k}; }

// One Catmull-Clark step by the published rules.
PolyMesh Step(const PolyMesh& m) {
  const size_t nv = m.v.size(), nf = m.f.size();
  std::vector<P3> fp(nf);
  for (size_t i = 0; i < nf; ++i) {
    P3 s{0, 0, 0};
    for (int k : m.f[i]) s = Add(s, m.v[static_cast<size_t>(k)]);
    fp[i] = Mul(s, 1.0 / static_cast<double>(m.f[i].size()));
  }
  std::map<std::pair<int, int>, std::vector<int>> faces_of;
  for (size_t i = 0; i < nf; ++i)
    for (size_t k = 0; k < m.f[i].size(); ++k) {
      const int a = m.f[i][k], b = m.f[i][(k + 1) % m.f[i].size()];
      faces_of[{std::min(a, b), std::max(a, b)}].push_back(static_cast<int>(i));
    }
  std::map<std::pair<int, int>, int> eidx;
  std::vector<P3> ep, mid;
  for (const auto& kv : faces_of) {
    const P3 mp = Mul(Add(m.v[static_cast<size_t>(kv.first.first)], m.v[static_cast<size_t>(kv.first.second)]), 0.5);
    mid.push_back(mp);
    if (kv.second.size() == 2) ep.push_back(Mul(Add(Add(m.v[static_cast<size_t>(kv.first.first)], m.v[static_cast<size_t>(kv.first.second)]), Add(fp[static_cast<size_t>(kv.second[0])], fp[static_cast<size_t>(kv.second[1])])), 0.25));
    else ep.push_back(mp);
    eidx[kv.first] = static_cast<int>(eidx.size());
  }
  std::vector<P3> nvp = m.v;
  for (size_t i = 0; i < nv; ++i) {
    std::vector<int> fs;
    for (size_t j = 0; j < nf; ++j) if (std::find(m.f[j].begin(), m.f[j].end(), static_cast<int>(i)) != m.f[j].end()) fs.push_back(static_cast<int>(j));
    if (fs.empty()) continue;
    std::vector<std::pair<int, int>> es, bnd;
    bool simple = true;
    for (const auto& kv : faces_of) if (kv.first.first == static_cast<int>(i) || kv.first.second == static_cast<int>(i)) {
      es.push_back(kv.first);
      if (kv.second.size() == 1) bnd.push_back(kv.first);
      else if (kv.second.size() > 2) simple = false;
    }
    if (!simple) continue;
    if (bnd.empty()) {
      const double n = static_cast<double>(es.size());
      P3 q{0, 0, 0}, r{0, 0, 0};
      for (int j : fs) q = Add(q, Mul(fp[static_cast<size_t>(j)], 1.0 / static_cast<double>(fs.size())));
      for (const auto& e : es) r = Add(r, Mul(mid[static_cast<size_t>(eidx[e])], 1.0 / n));
      nvp[i] = Mul(Add(Add(q, Mul(r, 2.0)), Mul(m.v[i], n - 3.0)), 1.0 / n);
    } else if (bnd.size() == 2) {
      const int a = bnd[0].first == static_cast<int>(i) ? bnd[0].second : bnd[0].first;
      const int b = bnd[1].first == static_cast<int>(i) ? bnd[1].second : bnd[1].first;
      nvp[i] = Mul(Add(Add(Mul(m.v[i], 6.0), m.v[static_cast<size_t>(a)]), m.v[static_cast<size_t>(b)]), 1.0 / 8.0);
    }
  }
  PolyMesh out;
  out.v = nvp;
  const int e0 = static_cast<int>(out.v.size());
  out.v.insert(out.v.end(), ep.begin(), ep.end());
  const int f0 = static_cast<int>(out.v.size());
  out.v.insert(out.v.end(), fp.begin(), fp.end());
  for (size_t i = 0; i < nf; ++i) {
    const auto& ring = m.f[i];
    const size_t k = ring.size();
    for (size_t j = 0; j < k; ++j) {
      const int a = ring[j], b = ring[(j + 1) % k], z = ring[(j + k - 1) % k];
      out.f.push_back({a, e0 + eidx[{std::min(a, b), std::max(a, b)}], f0 + static_cast<int>(i), e0 + eidx[{std::min(a, z), std::max(a, z)}]});
    }
  }
  return out;
}

// A mesh value and its polygon description (float coordinates widened exactly), built from faces given as rings.
struct Built { Value value; PolyMesh poly; };
Built Make(const std::vector<P3>& pts, const std::vector<std::vector<int>>& rings) {
  bl::MB mb;
  Built b;
  for (const P3& p : pts) { mb.V(p[0], p[1], p[2]); }
  for (const P3& p : pts) b.poly.v.push_back({static_cast<double>(static_cast<float>(p[0])), static_cast<double>(static_cast<float>(p[1])), static_cast<double>(static_cast<float>(p[2]))});
  b.poly.f = rings;
  for (const auto& r : rings) {
    if (r.size() == 3) mb.Tri(r[0], r[1], r[2]);
    else if (r.size() == 4) mb.Quad(r[0], r[1], r[2], r[3]);
    else mb.Ngon(r);
  }
  b.value = Value::MeshV(mb.Build());
  return b;
}

// The rings of the faces of a mesh value (a triangle fan of an n-gon is not rebuilt: the test only reads meshes made of triangles and quads).
PolyMesh Read(const Value& v) {
  PolyMesh m;
  if (v.kind != Kind::Mesh || !v.mesh) return m;
  const ON_Mesh& r = v.mesh->raw();
  for (int i = 0; i < r.VertexCount(); ++i) m.v.push_back({static_cast<double>(r.m_V[i].x), static_cast<double>(r.m_V[i].y), static_cast<double>(r.m_V[i].z)});
  for (int i = 0; i < r.FaceCount(); ++i) {
    const ON_MeshFace& f = r.m_F[i];
    if (f.vi[2] == f.vi[3]) m.f.push_back({f.vi[0], f.vi[1], f.vi[2]});
    else m.f.push_back({f.vi[0], f.vi[1], f.vi[2], f.vi[3]});
  }
  return m;
}

// Do two quad meshes agree up to the numbering of their vertices? Every point of A matches a distinct point of B within tol, and the faces (as sets of matched points) are the same.
bool SameMesh(const PolyMesh& a, const PolyMesh& b, double tol, std::string& why) {
  if (a.v.size() != b.v.size()) { why = "vertex counts " + std::to_string(a.v.size()) + " and " + std::to_string(b.v.size()); return false; }
  if (a.f.size() != b.f.size()) { why = "face counts " + std::to_string(a.f.size()) + " and " + std::to_string(b.f.size()); return false; }
  std::vector<int> to(a.v.size(), -1);
  std::vector<bool> used(b.v.size(), false);
  for (size_t i = 0; i < a.v.size(); ++i) {
    for (size_t j = 0; j < b.v.size(); ++j) {
      if (used[j]) continue;
      if (std::fabs(a.v[i][0] - b.v[j][0]) <= tol && std::fabs(a.v[i][1] - b.v[j][1]) <= tol && std::fabs(a.v[i][2] - b.v[j][2]) <= tol) { to[i] = static_cast<int>(j); used[j] = true; break; }
    }
    if (to[i] < 0) { why = "no point of the second mesh near (" + Join({a.v[i][0], a.v[i][1], a.v[i][2]}) + ")"; return false; }
  }
  std::multiset<std::vector<int>> fa, fb;
  for (const auto& f : a.f) { std::vector<int> t; for (int k : f) t.push_back(to[static_cast<size_t>(k)]); std::sort(t.begin(), t.end()); fa.insert(t); }
  for (const auto& f : b.f) { std::vector<int> t = f; std::sort(t.begin(), t.end()); fb.insert(t); }
  if (fa != fb) { why = "the faces differ"; return false; }
  return true;
}

size_t EdgeCount(const PolyMesh& m) {
  std::set<std::pair<int, int>> e;
  for (const auto& r : m.f) for (size_t i = 0; i < r.size(); ++i) { const int a = r[i], b = r[(i + 1) % r.size()]; e.insert({std::min(a, b), std::max(a, b)}); }
  return e.size();
}

// A mesh with no faces, one with only a wire edge, and a quad with a wire edge beside it: none of them can be subdivided.
std::vector<Value> UnusableMeshes() {
  std::vector<Value> out;
  { bl::MB mb; out.push_back(Value::MeshV(mb.Build())); }
  { bl::MB mb; const int a = mb.V(0, 0, 0), b = mb.V(1, 0, 0); mb.Wire(a, b); out.push_back(Value::MeshV(mb.Build())); }
  { bl::MB mb; const int a = mb.V(0, 0, 0), b = mb.V(1, 0, 0), c = mb.V(1, 1, 0), d = mb.V(0, 1, 0), e = mb.V(3, 3, 3); mb.Quad(a, b, c, d); mb.Wire(c, e); out.push_back(Value::MeshV(mb.Build())); }
  return out;
}

struct Shape { const char* name; std::vector<P3> pts; std::vector<std::vector<int>> rings; };
std::vector<Shape> Shapes() {
  std::vector<Shape> s;
  s.push_back({"unit cube", {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}, {0, 0, 1}, {1, 0, 1}, {0, 1, 1}, {1, 1, 1}}, {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}}});
  s.push_back({"tetrahedron", {{0, 0, 0}, {4, 0, 0}, {0, 2, 0}, {0, 0, 6}}, {{0, 2, 1}, {0, 1, 3}, {1, 2, 3}, {0, 3, 2}}});
  s.push_back({"one quad", {{0, 0, 0}, {2, 0, 0}, {2, 2, 0}, {0, 2, 0}}, {{0, 1, 2, 3}}});
  s.push_back({"one triangle", {{0, 0, 0}, {4, 0, 0}, {0, 4, 0}}, {{0, 1, 2}}});
  s.push_back({"strip of two quads", {{0, 0, 0}, {1, 0, 0}, {2, 0, 0.5}, {0, 1, 0}, {1, 1, 0.25}, {2, 1, 0}}, {{0, 1, 4, 3}, {1, 2, 5, 4}}});
  s.push_back({"three quads round a corner", {{0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {2, 1, 0}, {1, 1, 0}, {0, 1, 0}, {0, 2, 0}, {1, 2, 0.5}}, {{0, 1, 4, 5}, {1, 2, 3, 4}, {5, 4, 7, 6}}});
  s.push_back({"two quads pinched at a vertex", {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {2, 1, 0}, {2, 2, 0}, {1, 2, 0}}, {{0, 1, 2, 3}, {2, 4, 5, 6}}});
  s.push_back({"three quads on one edge", {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {1, 0, 1}, {0, 0, 1}, {0.5, -1, 0.5}, {1.5, -1, 0.5}}, {{0, 1, 2, 3}, {1, 0, 5, 4}, {0, 1, 7, 6}}});
  s.push_back({"L prism", {{0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {2, 1, 0}, {1, 1, 0}, {1, 2, 0}, {0, 2, 0}, {0, 1, 0}, {0, 0, 1}, {1, 0, 1}, {2, 0, 1}, {2, 1, 1}, {1, 1, 1}, {1, 2, 1}, {0, 2, 1}, {0, 1, 1}},
              {{7, 4, 1, 0}, {4, 3, 2, 1}, {6, 5, 4, 7}, {8, 9, 12, 15}, {9, 10, 11, 12}, {15, 12, 13, 14}, {0, 1, 9, 8}, {1, 2, 10, 9}, {2, 3, 11, 10}, {3, 4, 12, 11}, {4, 5, 13, 12}, {5, 6, 14, 13}, {6, 7, 15, 14}, {7, 0, 8, 15}}});
  return s;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-SPLIT-0100 Subdivision Surface on open meshes (the part of D8-BLENDER-GEONODE-0260 its own test leaves out: boundary rules, and the save and reload of the node's settings).
// Clauses: (1) for the open meshes one quad, one triangle, a strip of two quads, three quads round a corner (one corner lifted so the surface is not flat), two quads that meet at one vertex and three quads that share one edge (a boundary vertex with other than two boundary edges, and a vertex on a non-manifold edge, stay where they are) and for levels 1 and 2 the output mesh has the same points and the same faces (up to the numbering of the points, to 1e-5, the mesh holds 32-bit coordinates) as a separate
// Catmull-Clark routine written in the test from the published rules: the point of a face is the mean of its corners, an edge on one face has its midpoint as its point, an edge between two faces the mean of its two ends and the two face points, a vertex with exactly two boundary edges moves to (6 P + A + B) / 8 (A and B the far ends of those edges), an interior vertex of valence n to (Q + 2 R + (n - 3) P) / n;
// (2) hand-worked values for the single 2 x 2 quad at level 1: nine points, the four corners at (1/4,1/4,0), (7/4,1/4,0), (7/4,7/4,0), (1/4,7/4,0) ((6 P + A + B) / 8 with A and B the neighbouring corners), the four edge midpoints (1,0,0), (2,1,0), (1,2,0), (0,1,0) and the face point (1,1,0), four quads; and for the triangle (0,0,0), (4,0,0), (0,4,0) the corner (0,0,0) goes to (6 x 0 + (4,0,0) + (0,4,0)) / 8 = (1/2,1/2,0);
// (3) the counts: open quad 4/4/1 -> 9/12/4 -> 25/40/16, triangle 3/3/1 -> 7/9/3 -> 19/30/12, strip 6/7/2 -> 15/22/8 -> (V + E + F, 2E + corners, corners again) as worked from V' = V + E + F, E' = 2 E + corners, F' = corners; the level 0 mesh is the mesh unchanged (same counts); (4) the level is limited to 0..4: the quad gives 81/144/64 at level 3 and 289/544/256 at level 4, levels 5 and 99 give level 4, a level below 0 gives level 0, and the default level is 1; (5) a mesh with no faces, a mesh with only a wire edge and a quad with a wire edge beside it are flagged with no output; (6) after .dflow save and load the node gives the same mesh and counts; within 1e-5.
D8_EXTRA_TEST(Sq21FlowSubdivisionSurfaceOpenMeshesFollowTheBoundaryRules) {
  Chk(InPalette("Subdivision Surface", "Blender Geometry", "Mesh"), "Subdivision Surface is in the palette under Blender Geometry > Mesh");
  const std::vector<Shape> shapes = Shapes();
  auto find = [&](const char* name) -> const Shape& { for (const Shape& s : shapes) if (std::string(s.name) == name) return s; return shapes[0]; };
  const char* open_names[] = {"one quad", "one triangle", "strip of two quads", "three quads round a corner", "two quads pinched at a vertex", "three quads on one edge"};
  for (const char* nm : open_names) {
    const Shape& sh = find(nm);
    const Built in = Make(sh.pts, sh.rings);
    for (int level = 1; level <= 2; ++level) {
      Rig r("Subdivision Surface");
      if (!r.node) { Chk(false, "Subdivision Surface can be added to a graph"); return; }
      r.FeedList(0, {in.value});
      r.Set(1, I(level));
      PolyMesh want = in.poly;
      for (int s = 0; s < level; ++s) want = Step(want);
      BothWays(r, std::string("Subdivision Surface ") + nm + " level " + std::to_string(level), [&](Rig& x, const std::string& what) {
        const Value out = x.Item(0);
        std::string why;
        Chk(x.node->error.empty() && out.kind == Kind::Mesh && SameMesh(Read(out), want, 1e-5, why), what + ": the mesh is the Catmull-Clark mesh of the reference (" + why + ")");
      });
    }
  }
  {
    // hand-worked: the 2 x 2 quad at level 1
    const Shape& sh = find("one quad");
    Rig r("Subdivision Surface");
    r.FeedList(0, {Make(sh.pts, sh.rings).value});
    r.Set(1, I(1));
    r.Solve();
    const PolyMesh got = Read(r.Item(0));
    PolyMesh want;
    want.v = {{0.25, 0.25, 0}, {1.75, 0.25, 0}, {1.75, 1.75, 0}, {0.25, 1.75, 0}, {1, 0, 0}, {2, 1, 0}, {1, 2, 0}, {0, 1, 0}, {1, 1, 0}};
    want.f = {{0, 4, 8, 7}, {1, 5, 8, 4}, {2, 6, 8, 5}, {3, 7, 8, 6}};
    std::string why;
    Chk(SameMesh(got, want, 1e-6, why), "the 2 x 2 quad at level 1 is the nine hand-worked points and four quads (" + why + ")");
    const Shape& tri = find("one triangle");
    Rig t("Subdivision Surface");
    t.FeedList(0, {Make(tri.pts, tri.rings).value});
    t.Set(1, I(1));
    t.Solve();
    const PolyMesh tg = Read(t.Item(0));
    bool corner = false;
    for (const auto& p : tg.v) if (std::fabs(p[0] - 0.5) < 1e-6 && std::fabs(p[1] - 0.5) < 1e-6 && std::fabs(p[2]) < 1e-6) corner = true;
    Chk(corner && tg.v.size() == 7, "the triangle's corner (0,0,0) goes to (1/2,1/2,0)");
  }
  {
    // the level is limited to 0..4: a quad (4/4/1) gives 81/144/64 at level 3 and 289/544/256 at level 4 (V + E + F, 2 E + corners, corners again), level 5 and above give level 4 and
    // a level below 0 gives level 0; no Level wired takes the default 1 (9/12/4)
    const Shape& sh = find("one quad");
    const Built in = Make(sh.pts, sh.rings);
    const long long want[6][3] = {{4, 4, 1}, {9, 12, 4}, {25, 40, 16}, {81, 144, 64}, {289, 544, 256}, {289, 544, 256}};
    const int levels[] = {-1, 0, 3, 4, 5, 99};
    const int idx[] = {0, 0, 3, 4, 5, 5};
    for (int k = 0; k < 6; ++k) {
      Rig r("Subdivision Surface");
      r.FeedList(0, {in.value});
      r.Set(1, I(levels[k]));
      r.Solve();
      const PolyMesh got = Read(r.Item(0));
      const long long* w = want[idx[k]];
      Chk(static_cast<long long>(got.v.size()) == w[0] && static_cast<long long>(EdgeCount(got)) == w[1] && static_cast<long long>(got.f.size()) == w[2], "Level " + std::to_string(levels[k]) + " on a quad gives " + std::to_string(w[0]) + "/" + std::to_string(w[1]) + "/" + std::to_string(w[2]) + " (got " + std::to_string(got.v.size()) + "/" + std::to_string(EdgeCount(got)) + "/" + std::to_string(got.f.size()) + ")");
    }
    Rig d("Subdivision Surface");
    d.FeedList(0, {in.value});
    d.Solve();
    Chk(d.Item(0).mesh && static_cast<long long>(Read(d.Item(0)).v.size()) == 9, "with no Level the default 1 gives nine points");
  }
  {
    const std::vector<Value> bad = UnusableMeshes();
    const char* what[] = {"a mesh with no faces", "a mesh with only a wire edge", "a quad with a wire edge beside it"};
    for (size_t k = 0; k < bad.size(); ++k) {
      Rig r("Subdivision Surface");
      r.FeedList(0, {bad[k]});
      r.Set(1, I(1));
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, std::string(what[k]) + " is flagged, no output");
    }
  }
  {
    struct Row { const char* name; long long v1, e1, f1, v2, e2, f2; };
    const Row rows[] = {{"one quad", 9, 12, 4, 25, 40, 16}, {"one triangle", 7, 9, 3, 19, 30, 12}, {"strip of two quads", 15, 22, 8, 45, 76, 32}};
    for (const Row& w : rows) {
      const Shape& sh = find(w.name);
      const Built in = Make(sh.pts, sh.rings);
      for (int level = 0; level <= 2; ++level) {
        Rig r("Subdivision Surface");
        r.FeedList(0, {in.value});
        r.Set(1, I(level));
        r.Solve();
        const PolyMesh got = Read(r.Item(0));
        const long long wv = level == 0 ? static_cast<long long>(in.poly.v.size()) : level == 1 ? w.v1 : w.v2;
        const long long we = level == 0 ? static_cast<long long>(EdgeCount(in.poly)) : level == 1 ? w.e1 : w.e2;
        const long long wf = level == 0 ? static_cast<long long>(in.poly.f.size()) : level == 1 ? w.f1 : w.f2;
        Chk(static_cast<long long>(got.v.size()) == wv && static_cast<long long>(EdgeCount(got)) == we && static_cast<long long>(got.f.size()) == wf, std::string(w.name) + " level " + std::to_string(level) + ": " + std::to_string(wv) + "/" + std::to_string(we) + "/" + std::to_string(wf) + " points, edges, faces (got " + std::to_string(got.v.size()) + "/" + std::to_string(EdgeCount(got)) + "/" + std::to_string(got.f.size()) + ")");
      }
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SPLIT-6105 Mesh Subdivide (the part of D8-GH-MESH-0050 its test leaves out: the report of the topology change, and the vertices the rule leaves where they are).
// Clauses: (1) ports: Mesh, Level (whole number, default 1) in; Mesh, Counts Before, Counts After out; (2) Counts Before holds the number of vertices, edges and faces of the mesh that was read and Counts After those of the mesh made, as three whole numbers each, in that order: for the cube 8, 12, 6 and 26, 48, 24 at level 1 and 98, 192, 96 at level 2; the tetrahedron 4, 6, 4 -> 14, 24, 12;
// the L-shaped prism 16, 28, 14 -> 58, 112, 56 (V + E + F, 2 E + corners = 56 + 56, corners = 14 x 4); an open quad 4, 4, 1 -> 9, 12, 4; with Level 0 the two reports are equal to each other and to the mesh's own counts; (3) the report agrees with the mesh the component outputs (the test counts the points, distinct edges and faces of the output mesh itself);
// (4) a vertex the vertex rule cannot place is not moved: the pinch point of two quads that meet only at one corner (four boundary edges) and the two ends of an edge shared by three quads stay exactly where they were, while every other point of the output equals the reference Catmull-Clark mesh (the same separate routine as above: all points and faces agree up to the numbering, 1e-5);
// (5) for all of the shapes (cube, tetrahedron, L prism, the open meshes, the pinched and three-on-an-edge meshes) at levels 1 and 2 the output equals that reference, and the level is limited to 0..4 (a quad: 289, 544, 256 at levels 4, 5 and 99, 4, 4, 1 below 0); (6) a mesh with no faces, with only a wire edge, or a quad with a wire edge beside it is flagged with no mesh and no counts; (7) after .dflow save and load the same mesh and counts come out; within 1e-5.
D8_EXTRA_TEST(Sq21FlowMeshSubdivideReportsCountsAndLeavesPinchedVerticesAlone) {
  Chk(InPalette("Mesh Subdivide", "Mesh", "Util"), "Mesh Subdivide is in the palette under Mesh > Util");
  Chk(Palette("Mesh Subdivide") && PortSignature(Palette("Mesh Subdivide")->inputs) == "Mesh:Mesh:item, Level:Integer:item" && PortSignature(Palette("Mesh Subdivide")->outputs) == "Mesh:Mesh:item, Counts Before:Integer:item, Counts After:Integer:item", "Mesh Subdivide: the ports, in order, with their kinds");
  const std::vector<Shape> shapes = Shapes();
  for (const Shape& sh : shapes) {
    const Built in = Make(sh.pts, sh.rings);
    const long long v0 = static_cast<long long>(in.poly.v.size()), e0 = static_cast<long long>(EdgeCount(in.poly)), f0 = static_cast<long long>(in.poly.f.size());
    long long corners0 = 0;
    for (const auto& r : in.poly.f) corners0 += static_cast<long long>(r.size());
    for (int level = 0; level <= 2; ++level) {
      Rig r("Mesh Subdivide");
      if (!r.node) { Chk(false, "Mesh Subdivide can be added to a graph"); return; }
      r.FeedList(0, {in.value});
      r.Set(1, I(level));
      PolyMesh want = in.poly;
      long long v = v0, e = e0, f = f0, corners = corners0;
      for (int s = 0; s < level; ++s) {
        want = Step(want);
        const long long nv = v + e + f, ne = 2 * e + corners, nf = corners;
        v = nv; e = ne; f = nf; corners = 4 * nf;
      }
      BothWays(r, std::string("Mesh Subdivide ") + sh.name + " level " + std::to_string(level), [&](Rig& x, const std::string& what) {
        const Value out = x.Item(0);
        const std::vector<double> before = x.Numbers(1), after = x.Numbers(2);
        Chk(x.node->error.empty() && SameNums(before, {static_cast<double>(v0), static_cast<double>(e0), static_cast<double>(f0)}, 0), what + ": Counts Before " + Join({static_cast<double>(v0), static_cast<double>(e0), static_cast<double>(f0)}) + " (got " + Join(before) + ")");
        Chk(SameNums(after, {static_cast<double>(v), static_cast<double>(e), static_cast<double>(f)}, 0), what + ": Counts After " + Join({static_cast<double>(v), static_cast<double>(e), static_cast<double>(f)}) + " (got " + Join(after) + ")");
        const PolyMesh got = Read(out);
        Chk(SameNums({static_cast<double>(got.v.size()), static_cast<double>(EdgeCount(got)), static_cast<double>(got.f.size())}, after, 0), what + ": Counts After are the counts of the output mesh itself");
        if (level >= 1) {
          std::string why;
          Chk(SameMesh(got, want, 1e-5, why), what + ": the mesh equals the reference Catmull-Clark mesh (" + why + ")");
        }
      });
    }
  }
  {
    // the pinch point of two quads (vertex 2 at (1,1,0)) and the ends of the edge shared by three quads (vertices 0 and 1) stay where they are
    for (const char* nm : {"two quads pinched at a vertex", "three quads on one edge"}) {
      const Shape* sh = nullptr;
      const std::vector<Shape> all = Shapes();
      for (const Shape& s : all) if (std::string(s.name) == nm) sh = &s;
      Rig r("Mesh Subdivide");
      const Built in = Make(sh->pts, sh->rings);
      r.FeedList(0, {in.value});
      r.Set(1, I(1));
      r.Solve();
      const PolyMesh got = Read(r.Item(0));
      auto has = [&](double x, double y, double z) { for (const auto& p : got.v) if (std::fabs(p[0] - x) < 1e-6 && std::fabs(p[1] - y) < 1e-6 && std::fabs(p[2] - z) < 1e-6) return true; return false; };
      if (std::string(nm) == "two quads pinched at a vertex") Chk(has(1, 1, 0), "the pinch point (1,1,0) of the two quads stays where it was");
      else Chk(has(0, 0, 0) && has(1, 0, 0), "the ends (0,0,0) and (1,0,0) of the edge shared by three quads stay where they were");
    }
    // a vertex that does move: the corner (0,0,0) of a lone quad does not stay
    Rig q("Mesh Subdivide");
    q.FeedList(0, {Make(shapes[2].pts, shapes[2].rings).value});
    q.Set(1, I(1));
    q.Solve();
    const PolyMesh got = Read(q.Item(0));
    bool still = false;
    for (const auto& p : got.v) if (std::fabs(p[0]) < 1e-6 && std::fabs(p[1]) < 1e-6) still = true;
    Chk(!still, "while the corner of a lone quad does move (to 1/4,1/4)");
  }
  {
    // levels beyond the range: the report follows the limit 0..4 (a quad 4/4/1 gives 289/544/256 at level 4 and at levels 5 and 99; a level below 0 gives level 0)
    const Built q = Make(shapes[2].pts, shapes[2].rings);
    const double want[3][3] = {{4, 4, 1}, {81, 144, 64}, {289, 544, 256}};
    const int levels[] = {-3, 3, 4, 5, 99};
    const int idx[] = {0, 1, 2, 2, 2};
    for (int k = 0; k < 5; ++k) {
      Rig r("Mesh Subdivide");
      r.FeedList(0, {q.value});
      r.Set(1, I(levels[k]));
      r.Solve();
      Chk(SameNums(r.Numbers(2), {want[idx[k]][0], want[idx[k]][1], want[idx[k]][2]}, 0), "Level " + std::to_string(levels[k]) + " on a quad reports " + Join({want[idx[k]][0], want[idx[k]][1], want[idx[k]][2]}) + " (got " + Join(r.Numbers(2)) + ")");
    }
  }
  {
    const std::vector<Value> bad = UnusableMeshes();
    const char* what[] = {"a mesh with no faces", "a mesh with only a wire edge", "a quad with a wire edge beside it"};
    for (size_t k = 0; k < bad.size(); ++k) {
      Rig r("Mesh Subdivide");
      r.FeedList(0, {bad[k]});
      r.Set(1, I(1));
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Items(1).empty() && r.Items(2).empty(), std::string(what[k]) + " is flagged, no mesh and no counts");
    }
  }
  {
    Rig d("Mesh Subdivide");
    d.FeedList(0, {Make(shapes[0].pts, shapes[0].rings).value});
    d.Solve();
    Chk(SameNums(d.Numbers(2), {26, 48, 24}, 0), "the default Level is 1: the cube gives 26, 48, 24");
    Rig n("Mesh Subdivide");
    n.Solve();
    Chk(!n.node->error.empty() && n.Out(0).ItemCount() == 0, "no mesh is flagged, no output");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
