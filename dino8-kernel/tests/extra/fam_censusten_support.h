// Shared checks of the census10 family: one function per component shape, each looping over the cases of one clause group of one Register row.
// Expected values are in data/fam_censusten_data.h (Python oracle); nothing here computes an expectation from the code under test.
// Every case runs on a real Flow graph solved headlessly, and again on the graph saved to .dflow text and reloaded.
#pragma once

#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "fam_censusten_types.h"
#include "fam_harness.h"
#include "sq6_nodes_support.h"
#include "test_registry.h"

namespace fam_censusten {

namespace fl = dino8::flow;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

inline int Count(const char* row, const char* group, int n) {
  Ck(n > 0, row, group, "the clause group has cases");
  return n;
}

inline bool Close(double got, double want, double tol) { return std::fabs(got - want) <= tol; }

inline std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}

// Checks one number output; a refusal means an error text on the node and no output item.
inline void CheckNumberOut(const char* row, const std::string& label, sq6n::Rig& r, int port, bool refuse, double want, double tol) {
  const bool errored = !r.node->error.empty();
  if (refuse) {
    Ck(errored, row, label.c_str(), "the node reports an error");
    Ck(r.Items(port).empty(), row, label.c_str(), "a refused input gives no output");
    return;
  }
  Ck(!errored, row, label.c_str(), "the node reports no error");
  Ck(r.Items(port).size() == 1, row, label.c_str(), "exactly one number comes out");
  const double got = r.Num(port);
  Ck(Close(got, want, tol), row, label.c_str(), "got " + Num(got) + ", want " + Num(want) + ", tolerance " + Num(tol));
}

inline void CheckScalar(const char* row, const char* node, const std::vector<ScalarCase>& cases, const char* group) {
  int n = 0;
  for (const ScalarCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    sq6n::Rig r(node);
    Ck(r.node != nullptr, row, c.label, "the component can be added to a graph");
    if (!r.node) continue;
    if (c.nin < 0) r.Set(0, fl::Value::Null());
    for (int i = 0; i < c.nin; ++i) r.Set(i, ((c.int_mask >> i) & 1u) ? sq6n::I(static_cast<long long>(c.in[i])) : sq6n::N(c.in[i]));
    sq6n::BothWays(r, c.label, [&](sq6n::Rig& x, const std::string& w) { CheckNumberOut(row, w, x, 0, c.refuse, c.want, c.tol); });
  }
  Count(row, group, n);
}

inline void CheckSeries(const char* row, const char* node, const std::vector<SeriesCase>& cases, const char* group) {
  int n = 0;
  for (const SeriesCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    sq6n::Rig r(node);
    Ck(r.node != nullptr, row, c.label, "the component can be added to a graph");
    if (!r.node) continue;
    r.Set(0, sq6n::N(c.start));
    r.Set(1, sq6n::N(c.step));
    r.Set(2, sq6n::I(c.count));
    sq6n::BothWays(r, c.label, [&](sq6n::Rig& x, const std::string& w) {
      const std::vector<double> got = x.Numbers(0);
      Ck(static_cast<int>(got.size()) == c.want_count, row, w.c_str(), "item count " + std::to_string(got.size()) + ", want " + std::to_string(c.want_count));
      if (c.compact) {
        if (!got.empty() && c.want.size() == 2) {
          Ck(Close(got.front(), c.want[0], c.tol), row, w.c_str(), "first item got " + Num(got.front()) + ", want " + Num(c.want[0]));
          Ck(Close(got.back(), c.want[1], c.tol), row, w.c_str(), "last item got " + Num(got.back()) + ", want " + Num(c.want[1]));
        }
        return;
      }
      for (size_t i = 0; i < got.size() && i < c.want.size(); ++i) Ck(Close(got[i], c.want[i], c.tol), row, w.c_str(), "item " + std::to_string(i) + " got " + Num(got[i]) + ", want " + Num(c.want[i]));
    });
  }
  Count(row, group, n);
}

// Series count handling: items are 0, 1, 2, ... so the last item must be want_count - 1.
inline void CheckCount(const char* row, const char* node, const std::vector<CountCase>& cases, const char* group) {
  int n = 0;
  for (const CountCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    sq6n::Rig r(node);
    Ck(r.node != nullptr, row, c.label, "the component can be added to a graph");
    if (!r.node) continue;
    r.Set(0, sq6n::N(0.0));
    r.Set(1, sq6n::N(1.0));
    r.Set(2, c.kind == 1 ? fl::Value::Null() : sq6n::N(c.count));
    sq6n::BothWays(r, c.label, [&](sq6n::Rig& x, const std::string& w) {
      const std::vector<double> got = x.Numbers(0);
      Ck(static_cast<int>(got.size()) == c.want_count, row, w.c_str(), "item count " + std::to_string(got.size()) + ", want " + std::to_string(c.want_count));
      if (c.want_count > 0 && !got.empty()) Ck(got.back() == static_cast<double>(c.want_count - 1), row, w.c_str(), "last item got " + Num(got.back()) + ", want " + std::to_string(c.want_count - 1));
    });
  }
  Count(row, group, n);
}

// The engine calls the components hand their results and read their inputs through, tested directly on an evaluation context
// (the expected values are plain constants: positions, counts, decimal roundings).
inline void CheckContext(const char* row, const char* group) {
  sq6n::Rig r("Absolute");
  Ck(r.node != nullptr, row, group, "the component can be added to a graph");
  if (!r.node) return;
  const std::string g = group;
  fl::EvalContext ctx(r.g, *r.node, nullptr);
  if (g == "c5") {  // Out
    ctx.path = {2, 1};
    ctx.Out(0, sq6n::N(5.0));
    ctx.Out(1, sq6n::N(6.0));
    ctx.Out(3, sq6n::N(7.0));
    ctx.Out(1, sq6n::N(8.0));
    Ck(ctx.outputs.size() == 4, row, group, "four output ports exist after results to ports 0, 1, 3 and 1");
    if (ctx.outputs.size() != 4) return;
    Ck(ctx.outputs[0].size() == 1 && ctx.outputs[1].size() == 2 && ctx.outputs[2].empty() && ctx.outputs[3].size() == 1, row, group, "the results sit on the ports they were given for and the port in between is empty");
    double v = 0;
    Ck(ctx.outputs[1].size() == 2 && ctx.outputs[1][0].second.AsNumber(v) && v == 6.0 && ctx.outputs[1][1].second.AsNumber(v) && v == 8.0, row, group, "the results of one port keep the order of the calls");
    Ck(ctx.outputs[3].size() == 1 && ctx.outputs[3][0].second.AsNumber(v) && v == 7.0 && ctx.outputs[3][0].first == std::vector<int>({2, 1}), row, group, "each result carries the branch path of the call");
    Ck(ctx.output_is_list.empty(), row, group, "a single result does not mark its port as a list output");
  } else if (g == "c8") {  // OutList
    ctx.path = {4};
    ctx.OutList(0, {sq6n::N(1.0), sq6n::N(2.0), sq6n::N(3.0)});
    ctx.OutList(1, {});
    ctx.OutList(3, {sq6n::N(9.0)});
    Ck(ctx.outputs.size() == 4 && ctx.output_is_list.size() == 4, row, group, "four output ports and four list marks exist after lists to ports 0, 1 and 3");
    if (ctx.outputs.size() != 4 || ctx.output_is_list.size() != 4) return;
    Ck(ctx.output_is_list[0] && ctx.output_is_list[1] && !ctx.output_is_list[2] && ctx.output_is_list[3], row, group, "the ports given a list are marked, the one in between is not");
    Ck(ctx.outputs[0].size() == 3 && ctx.outputs[1].empty() && ctx.outputs[2].empty() && ctx.outputs[3].size() == 1, row, group, "every item of a list lands on its port and the port in between is empty");
    double a = 0, b = 0, c = 0;
    Ck(ctx.outputs[0].size() == 3 && ctx.outputs[0][0].second.AsNumber(a) && ctx.outputs[0][1].second.AsNumber(b) && ctx.outputs[0][2].second.AsNumber(c) && a == 1.0 && b == 2.0 && c == 3.0, row, group, "the items of a list keep their order");
    Ck(ctx.outputs[0].size() == 3 && ctx.outputs[0][0].first == std::vector<int>({4}), row, group, "each item carries the branch path of the call");
  } else if (g == "c9") {  // Int
    ctx.items = {sq6n::N(2.5), sq6n::N(-2.5), sq6n::N(2.4), sq6n::N(1e300), sq6n::N(-1e300), sq6n::N(HUGE_VAL), fl::Value::Null(), sq6n::N(std::nan("")), sq6n::N(3e9), sq6n::I(7), sq6n::T("abc"), sq6n::N(99.0)};
    ctx.items.pop_back();  // the input at index 11 (== the number of inputs) is now missing; its old storage still holds 99
    Ck(ctx.Int(0) == 3 && ctx.Int(1) == -3 && ctx.Int(2) == 2, row, group, "a number is rounded to the nearest whole number, halves away from zero");
    Ck(ctx.Int(3) == 2147483647 && ctx.Int(8) == 2147483647 && ctx.Int(4) == (-2147483647 - 1), row, group, "a number beyond the int range is limited to its end");
    Ck(ctx.Int(5, 7) == 7 && ctx.Int(5) == 0 && ctx.Int(7, 5) == 5, row, group, "an infinite or not-a-number input reads as the fallback (0 unless given)");
    Ck(ctx.Int(6, 7) == 7 && ctx.Int(6) == 0 && ctx.Int(10, 4) == 4 && ctx.Int(20, 4) == 4 && ctx.Int(10) == 0 && ctx.Int(11, 4) == 4 && ctx.Int(11) == 0, row, group, "an input holding no value, a text and a missing input (also the one right after the last input) read as the fallback");
    Ck(ctx.Int(9) == 7 && ctx.Int(9, 3) == 7, row, group, "a whole number reads as itself, whatever the fallback");
  } else if (g == "c7") {  // Bool
    ctx.items = {sq6n::B(true), sq6n::B(false), fl::Value::Null(), sq6n::B(true)};
    ctx.items.pop_back();  // the input at index 3 (== the number of inputs) is now missing; its old storage still holds true
    Ck(ctx.Bool(0) && ctx.Bool(0, false) && ctx.Bool(0, true), row, group, "true reads as true, whatever the fallback");
    Ck(!ctx.Bool(1) && !ctx.Bool(1, true) && !ctx.Bool(1, false), row, group, "false reads as false, whatever the fallback");
    Ck(!ctx.Bool(2) && ctx.Bool(2, true) && !ctx.Bool(2, false) && !ctx.Bool(7) && ctx.Bool(7, true) && !ctx.Bool(3) && ctx.Bool(3, true) && !ctx.Bool(3, false), row, group, "an input holding no value and a missing input (also the one right after the last input) read as the fallback (false unless given)");
  }
}

inline void CheckSum(const char* row, const char* node, const std::vector<SumCase>& cases, const char* group) {
  int n = 0;
  for (const SumCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    sq6n::Rig r(node);
    Ck(r.node != nullptr, row, c.label, "the component can be added to a graph");
    if (!r.node) continue;
    r.FeedNums(0, c.items);
    sq6n::BothWays(r, c.label, [&](sq6n::Rig& x, const std::string& w) {
      CheckNumberOut(row, w + " sum", x, 0, false, c.sum, c.tol);
      const std::vector<double> got = x.Numbers(1);
      Ck(got.size() == c.partial.size(), row, w.c_str(), "running sums: count " + std::to_string(got.size()) + ", want " + std::to_string(c.partial.size()));
      for (size_t i = 0; i < got.size() && i < c.partial.size(); ++i) Ck(Close(got[i], c.partial[i], c.tol), row, w.c_str(), "running sum " + std::to_string(i) + " got " + Num(got[i]) + ", want " + Num(c.partial[i]));
    });
  }
  Count(row, group, n);
}

inline fl::Value ToValue(const V3& v) { return sq6n::V(v.x, v.y, v.z); }

inline bool VecNear(const fl::Value& got, const V3& want, double tol, std::string& what) {
  dino8::kernel::Vector3d v;
  if (!got.AsVector(v)) {
    what = "the output is not a vector";
    return false;
  }
  what = "got (" + Num(v.x) + ", " + Num(v.y) + ", " + Num(v.z) + "), want (" + Num(want.x) + ", " + Num(want.y) + ", " + Num(want.z) + "), tolerance " + Num(tol);
  return Close(v.x, want.x, tol) && Close(v.y, want.y, tol) && Close(v.z, want.z, tol);
}

// Vector components: output 0 is the vector (Cross Product, Unit Vector, Vector Reverse, Vector Addition) or the number (Dot Product);
// Cross Product also gives its length in output 1.
inline void CheckVec(const char* row, const char* node, const std::vector<VecCase>& cases, const char* group) {
  int n = 0;
  for (const VecCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    sq6n::Rig r(node);
    Ck(r.node != nullptr, row, c.label, "the component can be added to a graph");
    if (!r.node) continue;
    if (c.nin < 0) r.Set(0, fl::Value::Null());
    if (c.nin > 0) r.Set(0, ToValue(c.a));
    if (c.nin > 1) r.Set(1, ToValue(c.b));
    if (c.unit >= 0) r.Set(2, sq6n::B(c.unit == 1));
    sq6n::BothWays(r, c.label, [&](sq6n::Rig& x, const std::string& w) {
      if (c.refuse) {
        Ck(!x.node->error.empty(), row, w.c_str(), "the node reports an error");
        Ck(x.Items(0).empty(), row, w.c_str(), "a refused input gives no output");
        return;
      }
      Ck(x.node->error.empty(), row, w.c_str(), "the node reports no error");
      if (c.has_vec) {
        Ck(x.Items(0).size() == 1, row, w.c_str(), "exactly one vector comes out");
        std::string what;
        Ck(VecNear(x.Item(0), c.want_vec, c.tol, what), row, w.c_str(), what);
      }
      if (c.has_num) {
        const int port = c.has_vec ? 1 : 0;
        CheckNumberOut(row, w + " number", x, port, false, c.want_num, c.tol);
      }
    });
  }
  Count(row, group, n);
}

inline void CheckPoint(const char* row, const char* node, const std::vector<PointCase>& cases, const char* group) {
  int n = 0;
  for (const PointCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    sq6n::Rig r(node);
    Ck(r.node != nullptr, row, c.label, "the component can be added to a graph");
    if (!r.node) continue;
    const double in[3] = {c.in.x, c.in.y, c.in.z};
    for (int i = 0; i < c.nset; ++i) r.Set(i, sq6n::N(in[i]));
    sq6n::BothWays(r, c.label, [&](sq6n::Rig& x, const std::string& w) {
      dino8::kernel::Point3d p;
      Ck(x.Items(0).size() == 1 && x.Item(0).AsPoint(p), row, w.c_str(), "exactly one point comes out");
      if (x.Items(0).size() != 1 || !x.Item(0).AsPoint(p)) return;
      Ck(p.x == c.want.x && p.y == c.want.y && p.z == c.want.z, row, w.c_str(), "got (" + Num(p.x) + ", " + Num(p.y) + ", " + Num(p.z) + "), want (" + Num(c.want.x) + ", " + Num(c.want.y) + ", " + Num(c.want.z) + ")");
    });
  }
  Count(row, group, n);
}

// Deconstruct Point: output `port` (0 x, 1 y, 2 z) of the point p.
inline void CheckSplit(const char* row, const char* node, int port, const std::vector<SplitCase>& cases, const char* group) {
  int n = 0;
  for (const SplitCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    sq6n::Rig r(node);
    Ck(r.node != nullptr, row, c.label, "the component can be added to a graph");
    if (!r.node) continue;
    if (c.none) r.Set(0, fl::Value::Null());
    else r.Set(0, sq6n::P(c.p.x, c.p.y, c.p.z));
    const double want = c.none ? 0.0 : (port == 0 ? c.p.x : (port == 1 ? c.p.y : c.p.z));
    sq6n::BothWays(r, c.label, [&](sq6n::Rig& x, const std::string& w) { CheckNumberOut(row, w, x, port, false, want, 0.0); });
  }
  Count(row, group, n);
}

}  // namespace fam_censusten

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
