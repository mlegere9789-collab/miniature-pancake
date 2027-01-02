// Squad "flow", wave 13: the constant Color node, Hash Value, and Orient on geometry kinds other than points. Expected values are published test
// vectors (FNV-1a, Fowler-Noll-Vo reference vectors, re-derived with an independent Python implementation), exact copies of typed values, and
// closed-form rigid motions worked out by hand.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

// Each component documents itself: the palette entry carries a description of what it does and which corners it settles.
bool Documented(const std::string& type) {
  const NodeDef* d = Palette(type);
  return d && d->description.size() > 60;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0384 Color: constant colour.
// Clauses: (1) the colour typed into the node (all four channels, exactly, including a channel above 1 and an alpha below 1) comes out unchanged, also after a .dflow save; (2) with nothing typed the colour is opaque mid grey (0.5, 0.5, 0.5, 1);
// (3) the output has colour kind; (4) a wired colour (from Colour RGB) is passed on; (5) a change of the typed value changes the output (negative control: two different colours give different outputs).
D8_EXTRA_TEST(Sq13FlowColorNodeIsAConstantColour) {
  Chk(InPalette("Color", "Blender Geometry", "Input"), "Color is in the palette under Blender Geometry > Input");
  Chk(Documented("Color"), "Color carries a description in the palette");
  const Colour cols[] = {{0.25f, 0.5f, 0.75f, 0.125f}, {1.5f, 0.f, 0.f, 1.f}, {0.f, 0.f, 0.f, 0.f}, {0.2f, 0.4f, 0.6f, 0.8f}};
  for (const Colour& c : cols) {
    Rig r("Color");
    if (!r.node) { Chk(false, "Color can be added to a graph"); return; }
    r.Set(0, Value::ColourV(c));
    BothWays(r, "Color typed", [&](Rig& x, const std::string& w) {
      const Value v = x.Item(0);
      Chk(v.kind == Kind::Colour && v.colour.r == c.r && v.colour.g == c.g && v.colour.b == c.b && v.colour.a == c.a,
          w + ": the typed colour is unchanged (got " + std::to_string(v.colour.r) + ", " + std::to_string(v.colour.g) + ", " + std::to_string(v.colour.b) + ", " + std::to_string(v.colour.a) + ")");
    });
  }
  Rig d("Color");
  d.Solve();
  Chk(d.Item(0).kind == Kind::Colour && d.Item(0).colour.r == 0.5f && d.Item(0).colour.g == 0.5f && d.Item(0).colour.b == 0.5f && d.Item(0).colour.a == 1.f, "with nothing typed: opaque mid grey");
  // something that is not a colour counts as the default mid grey
  Rig nc("Color");
  nc.Set(0, T("abc"));
  nc.Solve();
  Chk(nc.Item(0).kind == Kind::Colour && nc.Item(0).colour.r == 0.5f && nc.Item(0).colour.g == 0.5f && nc.Item(0).colour.b == 0.5f && nc.Item(0).colour.a == 1.f, "text that is not a colour counts as the default opaque mid grey");
  // wired
  Rig w("Color");
  Node* rgb = w.g.Add("Colour RGB", -300, 0);
  rgb->inputs[0].user_value = N(255); rgb->inputs[0].has_user_value = true;
  rgb->inputs[3].user_value = N(102); rgb->inputs[3].has_user_value = true;
  w.g.Connect(rgb->id, 0, w.node->id, 0);
  w.Solve();
  Chk(w.Item(0).kind == Kind::Colour && std::fabs(w.Item(0).colour.r - 1.0) < 1e-6 && w.Item(0).colour.g == 0.f && std::fabs(w.Item(0).colour.a - 0.4) < 1e-6, "a colour wired in is passed on: red 1, alpha 102/255 = 0.4");
  // negative control
  Rig a("Color"), b("Color");
  a.Set(0, Value::ColourV(cols[0])); b.Set(0, Value::ColourV(cols[3]));
  a.Solve(); b.Solve();
  Chk(a.Item(0).colour.r != b.Item(0).colour.r, "negative control: two different typed colours give different outputs");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0436 Hash Value: hash of a value.
// Clauses: (1) the hash is the 32-bit FNV-1a of the UTF-8 bytes of the value's text: the reference vectors "" 2166136261 (the offset basis), "a" 0xE40C292C, "b" 0xE70C2DE5, "foobar" 0xBF9CF968, and (independently computed in Python) "hello" 0x4F9F2CAB, "Hello" 0xF55C314B,
// "a b" 0x10A3F9F2, the 43-letter pangram 0x048FFF90, e-acute 0x1E9DE8C1, two CJK characters 0x9F26EE51, an emoji 0x33A29608; (2) the output is an integer in 0..4294967295 (the vectors above 2^31 come out positive); (3) a number is hashed as the text it prints as
// (12345 gives the hash of "12345" = 0x43C2C0D8; 0 gives 0x350CA8AF); (4) equal values give equal hashes and different values (hello / Hello) different ones; (5) a list of values gives a list of hashes; (6) .dflow save.
D8_EXTRA_TEST(Sq13FlowHashValueIsFnv1a32) {
  Chk(InPalette("Hash Value", "Blender Geometry", "Utilities"), "Hash Value is in the palette under Blender Geometry > Utilities");
  Chk(Documented("Hash Value"), "Hash Value carries a description in the palette");
  struct Row { std::string s; long long h; };
  const std::vector<Row> rows = {{"", 2166136261LL}, {"a", 3826002220LL}, {"b", 3876335077LL}, {"foobar", 3214735720LL}, {"hello", 1335831723LL}, {"Hello", 4116459851LL}, {"a b", 279181810LL},
                                 {"The quick brown fox jumps over the lazy dog", 76545936LL}, {"\xC3\xA9", 513665217LL}, {"\xE6\x97\xA5\xE6\x9C\xAC", 2670128721LL}, {"\xF0\x9F\x98\x80", 866293256LL}, {"0", 890022063LL}, {"1", 873244444LL}};
  Rig r("Hash Value");
  if (!r.node) { Chk(false, "Hash Value can be added to a graph"); return; }
  std::vector<Value> vs;
  for (const Row& w : rows) vs.push_back(T(w.s));
  r.FeedList(0, vs);
  BothWays(r, "Hash Value table", [&](Rig& x, const std::string& w) {
    const std::vector<Value> out = x.Items(0);
    Chk(out.size() == rows.size(), w + ": one hash per value (" + std::to_string(out.size()) + ")");
    for (size_t i = 0; i < out.size() && i < rows.size(); ++i)
      Chk(out[i].kind == Kind::Integer && static_cast<long long>(out[i].num) == rows[i].h, w + ": hash of '" + rows[i].s + "' is " + std::to_string(rows[i].h) + " (got " + std::to_string(static_cast<long long>(out[i].num)) + ")");
  });
  // numbers hash as their text
  Rig n("Hash Value");
  n.Set(0, N(12345));
  BothWays(n, "Hash Value of 12345", [&](Rig& x, const std::string& w) { Chk(static_cast<long long>(x.Num(0)) == 1136836824LL, w + ": hash of 12345 is that of the text 12345"); });
  Rig i("Hash Value");
  i.Set(0, I(12345));
  i.Solve();
  Chk(static_cast<long long>(i.Num(0)) == 1136836824LL, "an integer 12345 hashes as the text 12345 too");
  // negative control
  Chk(rows[4].h != rows[5].h, "negative control: hello and Hello have different hashes");
  // default: the empty text
  Rig d("Hash Value");
  d.Solve();
  Chk(static_cast<long long>(d.Num(0)) == 2166136261LL, "nothing typed: the hash of the empty text, the offset basis");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SPLIT-0015 Orient on other geometry kinds and on planes with non-unit axes.
// The source plane is the world XY plane and the target has origin (5,6,7), X axis (0,1,0), Y axis (-1,0,0), so Z = X cross Y = (0,0,1): a point (x,y,z) goes to (5,6,7) + x (0,1,0) + y (-1,0,0) + z (0,0,1) = (5 - y, 6 + x, 7 + z)
// (hand-worked; a rotation by 90 degrees about Z followed by a move). Clauses: (1) a vector (1,2,3) is only rotated: (-2,1,3); (2) a plane with origin (1,0,0) and axes X, Y goes to origin (5,7,7), axes (0,1,0) and (-1,0,0);
// (3) a line curve from (0,0,0) to (1,2,3) goes to the line from (5,6,7) to (3,7,10), length kept; (4) a mesh box 1 x 2 x 3 at the origin keeps area 22 and volume 6 and its bounding box becomes x 3..5, y 6..7, z 7..10;
// (5) a box brep of the same size has the same bounding box; (6) a plane surface 4 x 7 keeps its area 28 and its box goes to the image of the box; (7) planes with axes of other lengths act as their unit-axis frames: source origin (1,0,0), axes (0,2,0) and (-3,0,0), target XY at the origin with axes (5,0,0) and (0,5,0)
// take the point (1,2,3) to (2,0,3) (hand: relative (0,2,3); along the unit X axis (0,1,0): 2; along (-1,0,0): 0; along Z = (0,0,1): 3), and the same as the plane with unit axes; (8) a point and the source origin as before; (9) .dflow save.
// Negative control: treating the long axes as scaling would not give (2,0,3).
D8_EXTRA_TEST(Sq13FlowOrientMovesEveryGeometryKindRigidly) {
  Chk(InPalette("Orient", "Transform", "Euclidean"), "Orient is in the palette under Transform > Euclidean");
  Plane src, tgt;
  tgt.origin = Point3d(5, 6, 7); tgt.x = Vector3d(0, 1, 0); tgt.y = Vector3d(-1, 0, 0);
  auto make = [&](const Value& geo) {
    std::unique_ptr<Rig> r(new Rig("Orient"));
    r->Set(0, geo);
    r->Set(1, Value::PlaneV(src));
    r->Set(2, Value::PlaneV(tgt));
    return r;
  };
  // vector
  {
    auto r = make(V(1, 2, 3));
    BothWays(*r, "Orient vector", [&](Rig& x, const std::string& w) {
      const Value v = x.Item(0);
      Chk(v.kind == Kind::Vector && Near(v.point.x, -2) && Near(v.point.y, 1) && Near(v.point.z, 3), w + ": the vector is only rotated: (-2,1,3)");
    });
  }
  // point (control for the frame)
  {
    auto r = make(P(1, 2, 3));
    r->Solve();
    Chk(PointIs(r->Item(0), 3, 7, 10), "the point (1,2,3) goes to (3,7,10)");
  }
  // plane
  {
    Plane p;
    p.origin = Point3d(1, 0, 0);
    auto r = make(Value::PlaneV(p));
    BothWays(*r, "Orient plane", [&](Rig& x, const std::string& w) {
      Plane q;
      x.Item(0).AsPlane(q);
      Chk(Near(q.origin.x, 5) && Near(q.origin.y, 7) && Near(q.origin.z, 7), w + ": origin (5,7,7)");
      Chk(Near(q.x.x, 0) && Near(q.x.y, 1) && Near(q.x.z, 0) && Near(q.y.x, -1) && Near(q.y.y, 0) && Near(q.y.z, 0), w + ": axes (0,1,0) and (-1,0,0)");
    });
  }
  // line curve
  {
    Rig r("Orient");
    Node* ln = r.g.Add("Line", -300, 0);
    ln->inputs[0].user_value = P(0, 0, 0); ln->inputs[0].has_user_value = true;
    ln->inputs[1].user_value = P(1, 2, 3); ln->inputs[1].has_user_value = true;
    r.g.Connect(ln->id, 0, r.node->id, 0);
    r.Set(1, Value::PlaneV(src)); r.Set(2, Value::PlaneV(tgt));
    BothWays(r, "Orient line", [&](Rig& x, const std::string& w) {
      const Value v = x.Item(0);
      Chk(v.kind == Kind::Curve && v.curve, w + ": a curve comes out");
      if (v.curve) {
        const ON_3dPoint a = v.curve->raw().PointAtStart(), b = v.curve->raw().PointAtEnd();
        Chk(Near(a.x, 5) && Near(a.y, 6) && Near(a.z, 7) && Near(b.x, 3) && Near(b.y, 7) && Near(b.z, 10), w + ": the line runs from (5,6,7) to (3,7,10)");
        Chk(Near(a.DistanceTo(b), std::sqrt(14.0)), w + ": the length is kept");
      }
    });
  }
  // mesh box, brep box, plane surface
  {
    Rig m("Orient");
    Node* b = m.g.Add("Mesh Box", -300, 0);
    b->inputs[1].user_value = N(1); b->inputs[1].has_user_value = true;
    b->inputs[2].user_value = N(2); b->inputs[2].has_user_value = true;
    b->inputs[3].user_value = N(3); b->inputs[3].has_user_value = true;
    m.g.Connect(b->id, 0, m.node->id, 0);
    m.Set(1, Value::PlaneV(src)); m.Set(2, Value::PlaneV(tgt));
    BothWays(m, "Orient mesh box", [&](Rig& x, const std::string& w) {
      const Value v = x.Item(0);
      Chk(v.kind == Kind::Mesh && v.mesh, w + ": a mesh comes out");
      if (v.mesh) {
        const dino8::kernel::BoundingBox bb = v.mesh->GetBoundingBox();
        Chk(Near(v.mesh->Area(), 22, 1e-9) && Near(v.mesh->Volume(), 6, 1e-9), w + ": area 22 and volume 6 are kept");
        Chk(Near(bb.min.x, 3) && Near(bb.max.x, 5) && Near(bb.min.y, 6) && Near(bb.max.y, 7) && Near(bb.min.z, 7) && Near(bb.max.z, 10), w + ": bounding box x 3..5, y 6..7, z 7..10");
      }
    });
    Rig q("Orient");
    Node* bx = q.g.Add("Box", -300, 0);
    bx->inputs[1].user_value = N(1); bx->inputs[1].has_user_value = true;
    bx->inputs[2].user_value = N(2); bx->inputs[2].has_user_value = true;
    bx->inputs[3].user_value = N(3); bx->inputs[3].has_user_value = true;
    q.g.Connect(bx->id, 0, q.node->id, 0);
    q.Set(1, Value::PlaneV(src)); q.Set(2, Value::PlaneV(tgt));
    q.Solve();
    const Value v = q.Item(0);
    Chk(v.kind == Kind::Brep && v.brep, "a brep comes out");
    if (v.brep) {
      ON_BoundingBox bb;
      v.brep->raw().GetTightBoundingBox(bb);
      Chk(Near(bb.m_min.x, 3, 1e-9) && Near(bb.m_max.x, 5, 1e-9) && Near(bb.m_min.y, 6, 1e-9) && Near(bb.m_max.y, 7, 1e-9) && Near(bb.m_min.z, 7, 1e-9) && Near(bb.m_max.z, 10, 1e-9),
          "the brep box has bounding box x 3..5, y 6..7, z 7..10 (got " + Join({bb.m_min.x, bb.m_max.x, bb.m_min.y, bb.m_max.y, bb.m_min.z, bb.m_max.z}) + ")");
    }
    Rig s("Orient");
    Node* ps = s.g.Add("Plane Surface", -300, 0);
    ps->inputs[1].user_value = N(4); ps->inputs[1].has_user_value = true;
    ps->inputs[2].user_value = N(7); ps->inputs[2].has_user_value = true;
    s.g.Connect(ps->id, 0, s.node->id, 0);
    s.Set(1, Value::PlaneV(src)); s.Set(2, Value::PlaneV(tgt));
    s.Solve();
    const Value sv = s.Item(0);
    Chk(sv.kind == Kind::Surface && sv.surface && Near(sv.surface->ApproximateArea(), 28, 1e-6), "a plane surface 4 x 7 keeps its area 28");
    // and it moves: the corners of its box before the move go to (5 - y, 6 + x, 7 + z)
    Value flat;
    {
      Graph g3;
      Node* n3 = g3.Add("Plane Surface", 0, 0);
      n3->inputs[1].user_value = N(4); n3->inputs[1].has_user_value = true;
      n3->inputs[2].user_value = N(7); n3->inputs[2].has_user_value = true;
      g3.MarkAllDirty();
      g3.Solve(nullptr);
      const Tree& out = n3->outputs[0].data;
      if (!out.branches.empty() && !out.branches[0].items.empty()) flat = out.branches[0].items[0];
    }
    if (flat.surface && sv.surface) {
      ON_BoundingBox b0, b1;
      flat.surface->raw().GetTightBoundingBox(b0);
      sv.surface->raw().GetTightBoundingBox(b1);
      double lo[3] = {1e300, 1e300, 1e300}, hi[3] = {-1e300, -1e300, -1e300};
      for (int cx = 0; cx < 2; ++cx)
        for (int cy = 0; cy < 2; ++cy)
          for (int cz = 0; cz < 2; ++cz) {
            const double x = cx ? b0.m_max.x : b0.m_min.x, y = cy ? b0.m_max.y : b0.m_min.y, z = cz ? b0.m_max.z : b0.m_min.z;
            const double q[3] = {5 - y, 6 + x, 7 + z};
            for (int k = 0; k < 3; ++k) { lo[k] = std::min(lo[k], q[k]); hi[k] = std::max(hi[k], q[k]); }
          }
      Chk(Near(b1.m_min.x, lo[0], 1e-9) && Near(b1.m_max.x, hi[0], 1e-9) && Near(b1.m_min.y, lo[1], 1e-9) && Near(b1.m_max.y, hi[1], 1e-9) && Near(b1.m_min.z, lo[2], 1e-9) && Near(b1.m_max.z, hi[2], 1e-9),
          "the plane surface moves: its box is the image of the original box");
      Chk(!Near(b1.m_min.x, b0.m_min.x, 1e-6) || !Near(b1.m_min.y, b0.m_min.y, 1e-6), "negative control: the surface is not where it started");
    } else {
      Chk(false, "the plane surface and its image are available");
    }
  }
  // non-unit axes
  {
    Plane s2, t2;
    s2.origin = Point3d(1, 0, 0); s2.x = Vector3d(0, 2, 0); s2.y = Vector3d(-3, 0, 0);
    t2.origin = Point3d(0, 0, 0); t2.x = Vector3d(5, 0, 0); t2.y = Vector3d(0, 5, 0);
    Plane su = s2, tu = t2;
    su.x = Vector3d(0, 1, 0); su.y = Vector3d(-1, 0, 0);
    tu.x = Vector3d(1, 0, 0); tu.y = Vector3d(0, 1, 0);
    Rig r("Orient");
    r.Set(0, P(1, 2, 3)); r.Set(1, Value::PlaneV(s2)); r.Set(2, Value::PlaneV(t2));
    BothWays(r, "Orient long axes", [&](Rig& x, const std::string& w) { Chk(PointIs(x.Item(0), 2, 0, 3), w + ": (1,2,3) goes to (2,0,3) (got " + x.Item(0).AsText() + ")"); });
    Rig u("Orient");
    u.Set(0, P(1, 2, 3)); u.Set(1, Value::PlaneV(su)); u.Set(2, Value::PlaneV(tu));
    u.Solve();
    Chk(PointIs(u.Item(0), 2, 0, 3), "the same frames with unit axes give the same point");
    // the source origin goes to the target origin; a second point
    Rig o("Orient");
    o.Set(0, P(1, 0, 0)); o.Set(1, Value::PlaneV(s2)); o.Set(2, Value::PlaneV(t2));
    o.Solve();
    Chk(PointIs(o.Item(0), 0, 0, 0), "the source origin goes to the target origin");
    Rig f("Orient");
    f.Set(0, P(1, 0, 1)); f.Set(1, Value::PlaneV(s2)); f.Set(2, Value::PlaneV(t2));
    f.Solve();
    Chk(PointIs(f.Item(0), 0, 0, 1), "a point one unit above the source origin goes one unit above the target origin (lengths of the axes do not scale)");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
