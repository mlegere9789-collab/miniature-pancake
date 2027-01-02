// Register-row nodes (squad "flow", wave 21): Box 2Pt, Populate 3D, Area Moments, Volume Moments, Integer Math and Replace String. Every behaviour has a headless
// oracle in dino8-kernel/tests/extra/sq21_flow_*.cpp (a closed form, a textbook formula or a separate re-derivation written in the test), never read back from this
// file. Where a description leaves a corner open, the choice made is stated in the node's description.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "dino8/kernel/brep.h"
#include "flow/FlowBlenderCommon.h"
#include "flow/FlowGraph.h"
#include "geom/BrepMesher.h"

namespace dino8::flow {

namespace {

PortDef In(std::string name, Kind k, Access acc = Access::Item, Value def = Value::Null(), bool optional = false) {
  PortDef p; p.name = name; p.nick = name; p.kind = k; p.access = acc; p.def = std::move(def); p.optional = optional; return p;
}
PortDef Out(std::string name, Kind k) { PortDef p; p.name = name; p.nick = name; p.kind = k; return p; }

// The closed mesh a Brep or Mesh value stands for (a Brep is tessellated to a chord tolerance of 0.02).
kernel::Mesh SolidMesh(const Value& v) {
  if (v.mesh) return *v.mesh;
  if (v.brep) {
    app::BrepMeshOptions opt;
    opt.chord_tolerance = 0.02;
    return app::MeshBrepClosed(v.brep->raw(), opt);
  }
  return kernel::Mesh();
}

// ---- Integer Math ------------------------------------------------------------------------------------------------------------------------
constexpr long long kExact = 9007199254740992LL;  // 2^53: every whole number up to here is held exactly by a double

bool WholeIn(const Value& v, long long& out) {
  double x = 0;
  if (!v.AsNumber(x) || !std::isfinite(x) || x != std::floor(x) || std::fabs(x) > static_cast<double>(kExact)) return false;
  out = static_cast<long long>(x);
  return true;
}

long long FloorDiv(long long a, long long b) {
  long long q = a / b;
  if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
  return q;
}

}  // namespace

void RegisterSq21FlowNodes() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Box 2Pt"; d.nick = "Box2Pt"; d.category = "Surface"; d.subcategory = "Primitive";
    d.description = "A closed solid box with its edges parallel to the world axes, from two opposite corner points given in either order: it spans the smaller to the larger X, Y and Z of the two points, "
                    "so swapping the corners, or mirroring one point across the other, gives the same box. The box has six planar faces and shares its edges and vertices (a valid solid). "
                    "A box thinner than 1e-6 in some direction (the two points share an X, Y or Z, or come closer than 1e-6 in one), a corner that is not a point and a coordinate that is not a finite number are flagged and give no box.";
    d.inputs = {In("Corner A", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("Corner B", Kind::Point, Access::Item, Value::Point(Point3d(10, 10, 10)))};
    d.outputs = {Out("Box", Kind::Brep)};
    d.eval = [](EvalContext& c) {
      Point3d a, b;
      if (!c.In(0).AsPoint(a) || !c.In(1).AsPoint(b)) { c.Fail("Both corners must be points"); return; }
      if (!std::isfinite(a.x) || !std::isfinite(a.y) || !std::isfinite(a.z) || !std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(b.z)) { c.Fail("The corners must be finite points"); return; }
      const double x0 = std::min(a.x, b.x), x1 = std::max(a.x, b.x), y0 = std::min(a.y, b.y), y1 = std::max(a.y, b.y), z0 = std::min(a.z, b.z), z1 = std::max(a.z, b.z);
      if (!(x1 - x0 >= 1e-6) || !(y1 - y0 >= 1e-6) || !(z1 - z0 >= 1e-6)) { c.Fail("The corners must differ by at least 1e-6 in each of X, Y and Z to make a box with thickness"); return; }
      try {
        c.Out(0, Value::BrepV(kernel::Brep::BoxWelded(x0, y0, z0, x1, y1, z1)));
      } catch (const std::exception& e) {
        c.Fail(std::string("Box 2Pt could not build the box: ") + e.what());
      }
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Populate 3D"; d.nick = "Pop3D"; d.category = "Vector"; d.subcategory = "Grid";
    d.description = "Random points in a box, uniformly spread, the same points for the same Seed: point k takes three numbers from the 64-bit Mersenne Twister (std::mt19937_64) started with Seed, "
                    "for x, y and z in that order, each as (the top 53 bits of the draw) / 2^53 in [0, 1) and placed at Min + that fraction x (Max - Min). Every point lies inside [Min, Max) of its axis "
                    "(a reversed range gives the same box from the other end). Count points, 0 to 100000, anything else is flagged; Seed is a whole number from 0.";
    d.inputs = {In("X Min", Kind::Number, Access::Item, Value::Number(0)), In("X Max", Kind::Number, Access::Item, Value::Number(10)), In("Y Min", Kind::Number, Access::Item, Value::Number(0)),
                In("Y Max", Kind::Number, Access::Item, Value::Number(10)), In("Z Min", Kind::Number, Access::Item, Value::Number(0)), In("Z Max", Kind::Number, Access::Item, Value::Number(10)),
                In("Count", Kind::Integer, Access::Item, Value::Integer(100)), In("Seed", Kind::Integer, Access::Item, Value::Integer(1))};
    d.outputs = {Out("Points", Kind::Point)};
    d.eval = [](EvalContext& c) {
      const double x0 = c.Num(0), x1 = c.Num(1), y0 = c.Num(2), y1 = c.Num(3), z0 = c.Num(4), z1 = c.Num(5);
      const double cnt = c.Num(6, 100), seed = c.Num(7, 1);
      if (!std::isfinite(x0) || !std::isfinite(x1) || !std::isfinite(y0) || !std::isfinite(y1) || !std::isfinite(z0) || !std::isfinite(z1)) { c.Fail("The box bounds must be finite numbers"); return; }
      if (!(cnt >= 0 && cnt <= 100000) || cnt != std::floor(cnt)) { c.Fail("Count must be a whole number from 0 to 100000"); return; }
      if (!(seed >= 0 && seed <= 9e15) || seed != std::floor(seed)) { c.Fail("Seed must be a whole number from 0"); return; }
      std::mt19937_64 rng(static_cast<unsigned long long>(seed));
      std::vector<Value> pts;
      for (long long k = 0; k < static_cast<long long>(cnt); ++k) {
        const double fx = static_cast<double>(rng() >> 11) / 9007199254740992.0;
        const double fy = static_cast<double>(rng() >> 11) / 9007199254740992.0;
        const double fz = static_cast<double>(rng() >> 11) / 9007199254740992.0;
        pts.push_back(Value::Point(Point3d(x0 + fx * (x1 - x0), y0 + fy * (y1 - y0), z0 + fz * (z1 - z0))));
      }
      c.OutList(0, pts);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Area Moments"; d.nick = "AreaMom"; d.category = "Curve"; d.subcategory = "Analysis";
    d.description = "The area and second moments of the flat region a closed planar curve bounds (unit density). Area is the enclosed area (the same for either direction round the curve), Centroid the point the area balances on. "
                    "The moments are taken about axes through the centroid, in the plane of the curve: Polar Moment is the integral of r squared dA about the axis through the centroid at right angles to the plane (the sum of the two "
                    "moments below), Min Moment and Max Moment are the smallest and largest moments of area about any axis through the centroid in the plane (the principal moments), so none of them depends on how the curve is turned in space. "
                    "A curve that is open, not flat, or has no area is flagged and gives no output.";
    d.inputs = {In("Curve", Kind::Curve)};
    d.outputs = {Out("Area", Kind::Number), Out("Centroid", Kind::Point), Out("Polar Moment", Kind::Number), Out("Min Moment", Kind::Number), Out("Max Moment", Kind::Number)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).curve) { c.Fail("Area Moments needs a curve"); return; }
      kernel::NurbsCurve::RegionProperties rp;
      try {
        if (c.In(0).curve->PlanarRegionProperties(rp, 1e-9) != kernel::Result::Ok) { c.Fail("The curve must be closed and flat"); return; }
      } catch (const std::exception& e) {
        c.Fail(std::string("Area Moments could not measure the curve: ") + e.what());
        return;
      }
      const double area = std::fabs(rp.area);
      if (!(area > 1e-12)) { c.Fail("The curve bounds no area"); return; }
      const double half = (rp.ixx + rp.iyy) / 2.0, diff = (rp.ixx - rp.iyy) / 2.0;
      const double rad = std::sqrt(diff * diff + rp.ixy * rp.ixy);
      c.Out(0, Value::Number(area));
      c.Out(1, Value::Point(rp.centroid));
      c.Out(2, Value::Number(rp.ixx + rp.iyy));
      c.Out(3, Value::Number(half - rad));
      c.Out(4, Value::Number(half + rad));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Volume Moments"; d.nick = "VolMom"; d.category = "Surface"; d.subcategory = "Analysis";
    d.description = "The volume and second moments of a closed solid (unit density). Volume is positive whichever way the faces point, Centroid is the balance point. Inertia lists, about axes through the centroid parallel to the world axes, "
                    "Ixx, Iyy, Izz (each the integral of the squared distance from that axis) and then the products Ixy, Iyz, Ixz (each the integral of the two coordinates, measured from the centroid, multiplied: not negated). "
                    "Principal lists the three principal moments from smallest to largest, and Gyration the three radii of gyration sqrt(moment / volume) in the same order. "
                    "A mesh or brep that is not a closed solid, or has no volume, is flagged and gives no output.";
    d.inputs = {In("Geometry", Kind::Any)};
    d.outputs = {Out("Volume", Kind::Number), Out("Centroid", Kind::Point), Out("Inertia", Kind::Number), Out("Principal", Kind::Number), Out("Gyration", Kind::Number)};
    d.eval = [](EvalContext& c) {
      kernel::Mesh m = SolidMesh(c.In(0));
      if (m.FaceCount() == 0 || !m.IsClosedManifold()) { c.Fail("Volume Moments needs a closed solid"); return; }
      if (m.Volume() < 0) m = m.FlipNormals();
      kernel::MassProperties mp;
      try {
        mp = m.VolumeMassProperties();
      } catch (const std::exception& e) {
        c.Fail(std::string("The solid has no volume: ") + e.what());
        return;
      }
      c.Out(0, Value::Number(mp.volume));
      c.Out(1, Value::Point(mp.centroid));
      c.OutList(2, {Value::Number(mp.ixx), Value::Number(mp.iyy), Value::Number(mp.izz), Value::Number(mp.ixy), Value::Number(mp.iyz), Value::Number(mp.ixz)});
      c.OutList(3, {Value::Number(mp.principal_moments[0]), Value::Number(mp.principal_moments[1]), Value::Number(mp.principal_moments[2])});
      c.OutList(4, {Value::Number(mp.radii_of_gyration[0]), Value::Number(mp.radii_of_gyration[1]), Value::Number(mp.radii_of_gyration[2])});
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Plane Origin Normal X"; d.nick = "PlONX"; d.category = "Vector"; d.subcategory = "Plane";
    d.description = "A plane from an origin, a normal and an X axis. The plane's normal is the unit vector of Normal. The plane's X axis is the unit vector of X Axis once its part along the normal has been removed, "
                    "so an X Axis that is not at right angles to the normal is turned into the plane (a slanted X Axis (1,0,1) over the normal (0,0,1) gives X (1,0,0)). The Y axis is the normal crossed with X, "
                    "so that X crossed with Y is the normal. A zero Normal, a zero X Axis (no longer than 1e-12), an X Axis that lies along the normal (the part of its direction across the normal is no more than 1e-9, either way round) and an input of the wrong kind have no plane and are flagged.";
    d.inputs = {In("Origin", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("Normal", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 1))),
                In("X Axis", Kind::Vector, Access::Item, Value::Vector(Vector3d(1, 0, 0)))};
    d.outputs = {Out("Plane", Kind::Plane)};
    d.eval = [](EvalContext& c) {
      Point3d o;
      Vector3d n, x;
      if (!c.In(0).AsPoint(o) || !c.In(1).AsVector(n) || !c.In(2).AsVector(x)) { c.Fail("Origin must be a point and Normal and X Axis vectors"); return; }
      if (!(n.Length() > 1e-12)) { c.Fail("The normal must not be the zero vector"); return; }
      if (!(x.Length() > 1e-12)) { c.Fail("The X axis must not be the zero vector"); return; }
      n.Unitize();
      x.Unitize();
      x = x - n * ON_DotProduct(x, n);
      if (!(x.Length() > 1e-9)) { c.Fail("The X axis lies along the normal, so it gives no direction in the plane"); return; }
      x.Unitize();
      Plane pl;
      pl.origin = o;
      pl.x = x;
      pl.y = ON_CrossProduct(n, x);
      c.Out(0, Value::PlaneV(pl));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Integer Math"; d.nick = "IntMath"; d.category = bl::kCat; d.subcategory = "Utilities";
    d.description = "Whole-number arithmetic, exact. Operation 0 Add (A + B), 1 Subtract (A - B), 2 Multiply (A x B), 3 Floor Divide (A / B rounded down, so -7 / 2 is -4), 4 Floored Modulo (A - B x floor(A / B), takes the sign of B), "
                    "5 Truncated Modulo (the remainder of A / B cut toward zero, takes the sign of A), 6 Power (A to the power B, B at least 0, 0 to the power 0 is 1), 7 Minimum, 8 Maximum, 9 Absolute (|A|), 10 Negate (-A), "
                    "11 Sign (-1, 0 or 1), 12 Greatest Common Divisor (never negative, gcd(0, 0) = 0), 13 Multiply Add (A x B + C). Operations that need fewer inputs ignore the rest. "
                    "An operand that is not a whole number, a whole number beyond 2^53, a division or modulo by 0, a negative power, a result beyond 2^53 or an Operation outside 0 to 13 is flagged and gives no output.";
    d.inputs = {In("Operation", Kind::Integer, Access::Item, Value::Integer(0)), In("A", Kind::Integer, Access::Item, Value::Integer(0)), In("B", Kind::Integer, Access::Item, Value::Integer(0)),
                In("C", Kind::Integer, Access::Item, Value::Integer(0))};
    d.outputs = {Out("Result", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      long long op = 0, a = 0, b = 0, k = 0;
      if (!WholeIn(c.In(0), op) || op < 0 || op > 13) { c.Fail("Operation must be a whole number from 0 to 13"); return; }
      if (!WholeIn(c.In(1), a) || !WholeIn(c.In(2), b) || !WholeIn(c.In(3), k)) { c.Fail("The operands must be whole numbers no larger than 2^53"); return; }
      // |a|, |b|, |k| <= 2^53, so sums fit in 64 bits; a product is checked against 2^53 before it is formed (no 128-bit type: MSVC has none).
      auto mul_fits = [](long long x, long long y) { const long long ax = x < 0 ? -x : x, ay = y < 0 ? -y : y; return ax == 0 || ay <= static_cast<long long>(kExact) / ax; };
      long long res = 0;
      switch (op) {
        case 0: res = a + b; break;
        case 1: res = a - b; break;
        case 2: if (!mul_fits(a, b)) { c.Fail("The result is beyond 2^53"); return; } res = a * b; break;
        case 3: case 4: case 5:
          if (b == 0) { c.Fail("Division by zero"); return; }
          if (op == 3) res = FloorDiv(a, b);
          else if (op == 4) res = a - b * FloorDiv(a, b);
          else res = a % b;
          break;
        case 6: {
          if (b < 0) { c.Fail("The exponent must be 0 or more"); return; }
          if (b == 0) res = 1;
          else if (a == 0 || a == 1) res = a;
          else if (a == -1) res = (b % 2 == 0) ? 1 : -1;
          else {
            res = 1;
            for (long long i = 0; i < b; ++i) {
              if (!mul_fits(res, a)) { c.Fail("The result is beyond 2^53"); return; }
              res *= a;
            }
          }
          break;
        }
        case 7: res = std::min(a, b); break;
        case 8: res = std::max(a, b); break;
        case 9: res = a < 0 ? -a : a; break;
        case 10: res = -a; break;
        case 11: res = a > 0 ? 1 : (a < 0 ? -1 : 0); break;
        case 12: {
          long long x = a < 0 ? -a : a, y = b < 0 ? -b : b;
          while (y != 0) { const long long t = x % y; x = y; y = t; }
          res = x;
          break;
        }
        default: if (!mul_fits(a, b)) { c.Fail("The result is beyond 2^53"); return; } res = a * b + k; break;
      }
      if (res > static_cast<long long>(kExact) || res < -static_cast<long long>(kExact)) { c.Fail("The result is beyond 2^53"); return; }
      c.Out(0, Value::Integer(res));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Replace String"; d.nick = "Replace"; d.category = bl::kCat; d.subcategory = "Utilities";
    d.description = "Finds text in a string and puts other text in its place. Every occurrence of Find, taken from left to right without overlapping (replacing aa in aaa gives one replacement and leaves the last a), is replaced by Replace; "
                    "the replaced text is not searched again. The search is case sensitive and works on the bytes of the UTF-8 text, so accented letters and symbols are matched whole. "
                    "An empty Find changes nothing; an empty Replace deletes the occurrences. A value that is not text is flagged and gives no output.";
    d.inputs = {In("String", Kind::Text, Access::Item, Value::Text("")), In("Find", Kind::Text, Access::Item, Value::Text("")), In("Replace", Kind::Text, Access::Item, Value::Text(""))};
    d.outputs = {Out("String", Kind::Text)};
    d.eval = [](EvalContext& c) {
      if (c.In(0).kind != Kind::Text || c.In(1).kind != Kind::Text || c.In(2).kind != Kind::Text) { c.Fail("Replace String needs text"); return; }
      const std::string& s = c.In(0).text;
      const std::string& find = c.In(1).text;
      const std::string& rep = c.In(2).text;
      if (find.empty()) { c.Out(0, Value::Text(s)); return; }
      std::string out;
      size_t from = 0;
      for (;;) {
        const size_t at = s.find(find, from);
        if (at == std::string::npos) break;
        out.append(s, from, at - from);
        out += rep;
        from = at + find.size();
      }
      out.append(s, from, std::string::npos);
      c.Out(0, Value::Text(out));
    };
    r.Add(d);
  }
}

}  // namespace dino8::flow
