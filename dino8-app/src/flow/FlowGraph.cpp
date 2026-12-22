#include "flow/FlowGraph.h"

#include <cmath>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <random>
#include <set>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

#include "util/json_mini.h"

namespace dino8::flow {

// ---------------------------------------------------------------------
// EvalContext
// ---------------------------------------------------------------------
void EvalContext::Out(int i, const Value& v) {
  if (i >= static_cast<int>(outputs.size())) outputs.resize(static_cast<size_t>(i) + 1);
  outputs[static_cast<size_t>(i)].push_back({path, v});
}
void EvalContext::OutList(int i, const std::vector<Value>& vs) {
  if (i >= static_cast<int>(outputs.size())) outputs.resize(static_cast<size_t>(i) + 1);
  if (i >= static_cast<int>(output_is_list.size())) output_is_list.resize(static_cast<size_t>(i) + 1, false);
  output_is_list[static_cast<size_t>(i)] = true;
  for (const Value& v : vs) outputs[static_cast<size_t>(i)].push_back({path, v});
}

// ---------------------------------------------------------------------
// Registry
// ---------------------------------------------------------------------
Registry& Registry::Get() {
  static Registry r;
  return r;
}
void Registry::Add(NodeDef def) {
  for (NodeDef& d : defs_) if (d.name == def.name) { d = std::move(def); return; }
  defs_.push_back(std::move(def));
}
const NodeDef* Registry::Find(const std::string& name) const {
  for (const NodeDef& d : defs_) if (d.name == name) return &d;
  return nullptr;
}
std::vector<std::string> Registry::Categories() const {
  std::vector<std::string> cats;
  for (const NodeDef& d : defs_) if (std::find(cats.begin(), cats.end(), d.category) == cats.end()) cats.push_back(d.category);
  return cats;
}
void Registry::RemoveCategory(const std::string& category) {
  defs_.erase(std::remove_if(defs_.begin(), defs_.end(), [&](const NodeDef& d) { return d.category == category; }), defs_.end());
}

// ---------------------------------------------------------------------
// Graph: nodes / wires
// ---------------------------------------------------------------------
Graph::Graph() { RegisterBuiltinNodes(); }

Node* Graph::Add(const std::string& type, float x, float y) {
  const NodeDef* def = Registry::Get().Find(type);
  if (!def) return nullptr;
  auto n = std::make_unique<Node>();
  n->id = next_id_++;
  n->type = type;
  n->def = def;
  n->x = x; n->y = y;
  for (const PortDef& p : def->inputs) { Port port; port.name = p.name; port.kind = p.kind; port.user_value = p.def; n->inputs.push_back(port); }
  for (const PortDef& p : def->outputs) { Port port; port.name = p.name; port.kind = p.kind; n->outputs.push_back(port); }
  Node* raw = n.get();
  nodes_.push_back(std::move(n));
  SetModified();
  return raw;
}

Node* Graph::Find(NodeId id) { for (auto& n : nodes_) if (n->id == id) return n.get(); return nullptr; }
const Node* Graph::Find(NodeId id) const { for (const auto& n : nodes_) if (n->id == id) return n.get(); return nullptr; }

bool Graph::Remove(NodeId id) {
  DisconnectAll(id);
  const size_t before = nodes_.size();
  nodes_.erase(std::remove_if(nodes_.begin(), nodes_.end(), [&](const std::unique_ptr<Node>& n) { return n->id == id; }), nodes_.end());
  if (nodes_.size() != before) { SetModified(); return true; }
  return false;
}

bool Graph::SetPortModifier(NodeId node, int port, const std::string& modifier, int mode, std::string& error) {
  Node* n = Find(node);
  if (!n) { error = "no node #" + std::to_string(node); return false; }
  if (port < 0 || port >= static_cast<int>(n->inputs.size())) { error = n->type + " has no input " + std::to_string(port); return false; }
  std::string m;
  for (char ch : modifier) m += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  Port& p = n->inputs[static_cast<size_t>(port)];
  bool* flag = m == "reverse" ? &p.reverse : m == "flatten" ? &p.flatten : m == "graft" ? &p.graft : m == "simplify" ? &p.simplify : nullptr;
  if (!flag) { error = "unknown modifier '" + modifier + "' (Reverse, Flatten, Graft or Simplify)"; return false; }
  const bool value = mode == 2 ? !*flag : mode != 0;
  *flag = value;
  if (value && flag == &p.flatten) p.graft = false;
  if (value && flag == &p.graft) p.flatten = false;
  MarkDirty(node);
  SetModified();
  return true;
}

std::string PortModifierLetters(const Port& p) {
  std::string s;
  if (p.reverse) s += 'R';
  if (p.flatten) s += 'F';
  if (p.graft) s += 'G';
  if (p.simplify) s += 'S';
  return s;
}

const Wire* Graph::WireInto(NodeId to, int to_port) const {
  for (const Wire& w : wires_) if (w.to == to && w.to_port == to_port) return &w;
  return nullptr;
}
bool Graph::HasOutgoing(NodeId from, int port) const {
  for (const Wire& w : wires_) if (w.from == from && w.from_port == port) return true;
  return false;
}

bool Graph::WouldCycle(NodeId from, NodeId to) const {
  if (from == to) return true;
  std::vector<NodeId> stack = {to};
  std::unordered_set<NodeId> seen;
  while (!stack.empty()) {
    NodeId cur = stack.back();
    stack.pop_back();
    if (!seen.insert(cur).second) continue;
    for (const Wire& w : wires_) {
      if (w.from == cur) {
        if (w.to == from) return true;
        stack.push_back(w.to);
      }
    }
  }
  return false;
}

bool Graph::Connect(NodeId from, int from_port, NodeId to, int to_port) {
  const Node* fn = Find(from);
  Node* tn = Find(to);
  if (!fn || !tn) return false;
  if (from_port < 0 || from_port >= static_cast<int>(fn->outputs.size())) return false;
  if (to_port < 0 || to_port >= static_cast<int>(tn->inputs.size())) return false;
  if (!KindCompatible(fn->outputs[static_cast<size_t>(from_port)].kind, tn->inputs[static_cast<size_t>(to_port)].kind)) return false;
  if (WouldCycle(from, to)) return false;
  Disconnect(to, to_port);
  wires_.push_back({from, from_port, to, to_port});
  MarkDirty(to);
  SetModified();
  return true;
}

void Graph::Disconnect(NodeId to, int to_port) {
  const size_t before = wires_.size();
  wires_.erase(std::remove_if(wires_.begin(), wires_.end(), [&](const Wire& w) { return w.to == to && w.to_port == to_port; }), wires_.end());
  if (wires_.size() != before) { MarkDirty(to); SetModified(); }
}

void Graph::DisconnectAll(NodeId node) {
  const size_t before = wires_.size();
  std::vector<NodeId> downstream;
  for (const Wire& w : wires_) if (w.from == node) downstream.push_back(w.to);
  wires_.erase(std::remove_if(wires_.begin(), wires_.end(), [&](const Wire& w) { return w.from == node || w.to == node; }), wires_.end());
  if (wires_.size() != before) { for (NodeId d : downstream) MarkDirty(d); SetModified(); }
}

void Graph::Clear() { nodes_.clear(); wires_.clear(); next_id_ = 1; path.clear(); SetModified(); }

// ---------------------------------------------------------------------
// Solver
// ---------------------------------------------------------------------
void Graph::MarkDirty(NodeId id) {
  std::vector<NodeId> stack = {id};
  std::unordered_set<NodeId> seen;
  while (!stack.empty()) {
    NodeId cur = stack.back();
    stack.pop_back();
    if (!seen.insert(cur).second) continue;
    if (Node* n = Find(cur)) n->dirty = true;
    for (const Wire& w : wires_) if (w.from == cur) stack.push_back(w.to);
  }
}
void Graph::MarkAllDirty() { for (auto& n : nodes_) n->dirty = true; }
bool Graph::AnyDirty() const { for (const auto& n : nodes_) if (n->dirty) return true; return false; }

std::vector<Node*> Graph::TopologicalOrder() {
  std::unordered_map<NodeId, int> indeg;
  for (const auto& n : nodes_) indeg[n->id] = 0;
  for (const Wire& w : wires_) indeg[w.to]++;
  std::vector<NodeId> queue;
  for (const auto& n : nodes_) if (indeg[n->id] == 0) queue.push_back(n->id);
  std::vector<Node*> order;
  size_t qi = 0;
  std::unordered_set<NodeId> done;
  while (qi < queue.size()) {
    NodeId cur = queue[qi++];
    if (!done.insert(cur).second) continue;
    if (Node* n = Find(cur)) order.push_back(n);
    for (const Wire& w : wires_) {
      if (w.from == cur) {
        if (--indeg[w.to] <= 0) queue.push_back(w.to);
      }
    }
  }
  // Any remaining nodes (cycle, shouldn't happen since Connect blocks
  // cycles, but be defensive) are appended in id order.
  for (const auto& n : nodes_) if (!done.count(n->id)) order.push_back(n.get());
  return order;
}

void Graph::GatherInput(Node& n, int port, Tree& out) {
  out.Clear();
  const Wire* w = WireInto(n.id, port);
  if (w && w->muted) w = nullptr;  // Mute Links: the wire is kept but the input falls back to its own value
  if (w) {
    if (Node* src = Find(w->from)) {
      if (w->from_port < static_cast<int>(src->outputs.size())) out = src->outputs[static_cast<size_t>(w->from_port)].data;
    }
  } else if (n.inputs[static_cast<size_t>(port)].has_user_value) {
    out = Tree::Single(n.inputs[static_cast<size_t>(port)].user_value);
  } else if (!n.inputs[static_cast<size_t>(port)].user_value.IsNull()) {
    out = Tree::Single(n.inputs[static_cast<size_t>(port)].user_value);
  }
  const Port& ip = n.inputs[static_cast<size_t>(port)];
  if (ip.reverse) for (Branch& b : out.branches) std::reverse(b.items.begin(), b.items.end());
  if (ip.flatten) out = out.Flattened();
  else if (ip.graft) out = out.Grafted();
  if (ip.simplify) out = out.Simplified();
}

// Longest-list data matching: when an input has fewer items than the longest list, its LAST item is repeated.
static const Value& MatchedItem(const std::vector<Value>& src, size_t item) { return src[std::min(item, src.size() - 1)]; }

// The branch paths a component with the data matching of Access::Item inputs is evaluated over.
// KD1 (D8-GH-SPLIT-5001): these are the paths of the TREE inputs. An input that holds a single value (a typed value sits in its own branch {0}) is
// matched against every branch of a multi-branch input, exactly as the last-item repeat does for items (the longest-list rule applied to branches), so
// it must not add a path of its own: a typed number beside three grafted lists used to give the branch {0} on top of {0;0}..{0;3} (5 branches
// instead of 4). With no multi-branch input, every input's paths are kept as before; with no path at all the result is the single path {0}.
static std::vector<std::vector<int>> MatchedBranchPaths(const Node& n, const std::vector<Tree>& inputs) {
  std::vector<std::vector<int>> paths;
  auto add_path = [&](const std::vector<int>& p) { if (std::find(paths.begin(), paths.end(), p) == paths.end()) paths.push_back(p); };
  auto count = [&](size_t i, size_t& branches, size_t& items) {
    branches = items = 0;
    for (const Branch& b : inputs[i].branches) if (!b.items.empty()) { ++branches; items += b.items.size(); }
  };
  size_t most_branches = 0;
  for (size_t i = 0; i < inputs.size() && i < n.def->inputs.size(); ++i) {
    if (n.def->inputs[i].access != Access::Item) continue;
    size_t nb, ni;
    count(i, nb, ni);
    most_branches = std::max(most_branches, nb);
  }
  for (size_t i = 0; i < inputs.size() && i < n.def->inputs.size(); ++i) {
    if (n.def->inputs[i].access != Access::Item) continue;
    size_t nb, ni;
    count(i, nb, ni);
    if (nb == 1 && ni == 1 && most_branches > 1) continue;  // one value: broadcast, no path of its own
    for (const Branch& b : inputs[i].branches) if (!b.items.empty()) add_path(b.path);
  }
  if (paths.empty()) paths.push_back({0});
  return paths;
}

void RunMatched(Graph& g, Node& n, app::Document* doc, const std::vector<Tree>& inputs) {
  if (!n.def || !n.def->eval) return;
  n.error.clear();
  n.warning.clear();
  for (Port& o : n.outputs) o.data.Clear();

  std::vector<std::vector<int>> paths = MatchedBranchPaths(n, inputs);

  const size_t out_count = n.def->outputs.size();
  std::vector<std::vector<std::pair<std::vector<int>, Value>>> gathered(out_count);

  for (const std::vector<int>& branch_path : paths) {
    size_t longest = 1;
    for (size_t i = 0; i < inputs.size() && i < n.def->inputs.size(); ++i) {
      if (n.def->inputs[i].access != Access::Item) continue;
      for (const Branch& b : inputs[i].branches) if (b.path == branch_path) longest = std::max(longest, b.items.size());
    }
    for (size_t item = 0; item < longest; ++item) {
      EvalContext ectx(g, n, doc);
      ectx.path = branch_path;
      ectx.index = static_cast<int>(item);
      ectx.count = static_cast<int>(longest);
      ectx.items.resize(inputs.size());
      ectx.lists.resize(inputs.size());
      ectx.trees.resize(inputs.size());
      for (size_t i = 0; i < inputs.size() && i < n.def->inputs.size(); ++i) {
        ectx.trees[i] = &inputs[i];
        const Access acc = n.def->inputs[i].access;
        if (acc == Access::Tree) continue;
        std::vector<Value> flat = inputs[i].AllItems();
        const Branch* match = nullptr;
        for (const Branch& b : inputs[i].branches) if (b.path == branch_path) { match = &b; break; }
        const std::vector<Value>& src = match ? match->items : flat;
        if (acc == Access::List) {
          ectx.lists[i] = src;
        } else if (!src.empty()) {
          ectx.items[i] = MatchedItem(src, item);
        } else if (!flat.empty()) {
          ectx.items[i] = MatchedItem(flat, item);
        }
      }
      n.def->eval(ectx);
      if (!ectx.error.empty()) n.error = ectx.error;
      if (!ectx.warning.empty()) n.warning = ectx.warning;
      for (size_t o = 0; o < out_count && o < ectx.outputs.size(); ++o)
        for (auto& pv : ectx.outputs[o]) gathered[o].push_back(std::move(pv));
    }
  }
  for (size_t o = 0; o < out_count; ++o)
    for (auto& [path_, v] : gathered[o]) n.outputs[o].data.Add(v, path_);
}

// ---------------------------------------------------------------------
// Evolutionary solver ("Galapagos"-style)
// ---------------------------------------------------------------------
// Algorithm: a generational real-valued genetic algorithm - tournament
// selection (size 3), arithmetic (blend) crossover, uniform-random-offset
// mutation, single-individual elitism. This is a genuine, if simple,
// gradient-free evolutionary search: it does not know the objective's
// gradient or shape and explores by resampling and recombining candidate
// genomes, same family of algorithm as Grasshopper's Galapagos (which uses
// a similar generational GA). It is NOT CMA-ES or simulated annealing, and
// it does not guarantee a global optimum - like Galapagos, it is a
// best-effort search that tends to converge for smooth, low-dimensional
// objectives within its generation budget and can stagnate on hard
// (highly multimodal / discontinuous) ones. Convergence: elitism guarantees
// the best fitness seen is monotonically non-worsening across generations;
// there is no separate convergence test - it always runs the requested
// number of generations, since (as in Galapagos) "good enough" is left to
// the user to judge from the reported best fitness.
//
// Mechanics: each candidate genome is evaluated by writing it into the
// Gene Pool node this solver's Genes input is wired from, marking that
// node (and everything downstream of it) dirty, and re-running the whole
// graph solver - the ordinary dependency-driven Solve() - so whatever is
// wired into this node's own Fitness input reflects that genome. The
// solver node keeps itself un-dirtied for the duration (MarkDirty also
// marks the solver itself, since the Gene Pool feeds it) so the nested
// Solve() calls never recurse back into RunSolverNode. This makes the
// solver's cost O(population * generations) full-graph solves, which is
// fine for the small arithmetic graphs it is meant for but would be slow
// on a graph with expensive geometry nodes in the fitness path.
void RunSolverNode(Graph& g, Node& n, app::Document* doc) {
  n.error.clear();
  n.warning.clear();
  for (Port& o : n.outputs) o.data.Clear();

  const Wire* gw = g.WireInto(n.id, 0);
  Node* gp = gw ? g.Find(gw->from) : nullptr;
  if (!gp || !gp->def || gp->def->special != NodeDef::Special::GenePool) {
    n.error = "Genes must be wired directly from a Gene Pool node";
    return;
  }
  // Clamped, not just floored: gene_count can come straight from a .dflow
  // file's JSON (FromJson below), and an unbounded value here would force a
  // multi-GB allocation at RunSolverNode's vector::resize (an untrusted-file
  // count reaching an allocation size unchecked, the same bug class already
  // fixed for IGES's nseg/K/M counts).
  gp->gene_count = std::clamp(gp->gene_count, 1, 100000);
  const int len = gp->gene_count;
  const double lo = std::min(gp->slider_min, gp->slider_max);
  const double hi = std::max(gp->slider_min, gp->slider_max);

  auto scalar_num = [&](int port, double fallback) {
    Tree t;
    g.GatherPort(n.id, port, t);
    const Value* v = t.First();
    double out;
    return (v && v->AsNumber(out)) ? out : fallback;
  };
  bool minimize = true;
  { Tree t; g.GatherPort(n.id, 2, t); const Value* v = t.First(); bool b; if (v && v->AsBool(b)) minimize = b; }
  // Same reasoning as gene_count above, and the same fix: Population directly
  // sizes the std::vector<Individual> pop(...) allocation below, and
  // Population*Generations is how many full-graph re-solves the search runs -
  // an untrusted-file value must be clamped (on the double, before llround,
  // so an out-of-range magnitude like 1e300 can't hit llround's own undefined
  // behavior either) before it reaches either, not just floored.
  auto scalar_int = [&](int port, double fallback, double lo_v, double hi_v) {
    return static_cast<int>(std::llround(std::clamp(scalar_num(port, fallback), lo_v, hi_v)));
  };
  const int population = scalar_int(3, 40, 4, 10000);
  const int generations = scalar_int(4, 60, 1, 10000);
  const double mutation_rate = std::clamp(scalar_num(5, 0.15), 0.0, 1.0);
  // Same clamp-before-llround requirement as scalar_int above: Seed is read
  // via scalar_num directly (not scalar_int), so without this clamp an
  // untrusted-file value like 1e300 here would still hit std::llround's
  // undefined behavior for an out-of-range magnitude.
  const unsigned seed = static_cast<unsigned>(std::llround(std::clamp(scalar_num(6, 1), 0.0, static_cast<double>(std::numeric_limits<unsigned>::max()))));

  std::mt19937 rng(seed);
  std::uniform_real_distribution<double> uni(0.0, 1.0);
  auto random_genome = [&] {
    std::vector<double> gm(static_cast<size_t>(len));
    for (double& x : gm) x = lo + uni(rng) * (hi - lo);
    return gm;
  };

  // Writes `genome` into the Gene Pool, forces a full re-solve, and reads
  // back whatever is wired into this node's Fitness input.
  auto evaluate = [&](const std::vector<double>& genome) -> double {
    gp->gene_values = genome;
    g.MarkDirty(gp->id);
    n.dirty = false;  // MarkDirty just re-dirtied us too (Genes wires into us); undo it so the nested Solve() below cannot recurse back into RunSolverNode.
    g.Solve(doc);
    Tree t;
    g.GatherPort(n.id, 1, t);
    const Value* v = t.First();
    double f;
    if (v && v->AsNumber(f)) return f;
    return minimize ? std::numeric_limits<double>::infinity() : -std::numeric_limits<double>::infinity();
  };

  struct Individual { std::vector<double> genome; double fitness = 0; };
  auto better = [minimize](double a, double b) { return minimize ? a < b : a > b; };

  std::vector<Individual> pop(static_cast<size_t>(population));
  for (Individual& ind : pop) { ind.genome = random_genome(); ind.fitness = evaluate(ind.genome); }
  Individual best = pop[0];
  for (const Individual& ind : pop) if (better(ind.fitness, best.fitness)) best = ind;

  std::uniform_int_distribution<int> pick(0, population - 1);
  auto tournament = [&]() -> const Individual& {
    const Individual* w = &pop[static_cast<size_t>(pick(rng))];
    for (int k = 0; k < 2; ++k) {
      const Individual& c = pop[static_cast<size_t>(pick(rng))];
      if (better(c.fitness, w->fitness)) w = &c;
    }
    return *w;
  };

  int generations_run = 0;
  for (int gen = 0; gen < generations; ++gen) {
    std::vector<Individual> next;
    next.reserve(pop.size());
    next.push_back(best);  // elitism: never lose the best genome found so far
    while (next.size() < pop.size()) {
      const Individual& pa = tournament();
      const Individual& pb = tournament();
      std::vector<double> child(static_cast<size_t>(len));
      for (int i = 0; i < len; ++i) {
        const double t = uni(rng);
        double gene = pa.genome[static_cast<size_t>(i)] * t + pb.genome[static_cast<size_t>(i)] * (1.0 - t);  // arithmetic (blend) crossover
        if (uni(rng) < mutation_rate) gene += (uni(rng) * 2.0 - 1.0) * (hi - lo) * 0.1;  // random-offset mutation
        child[static_cast<size_t>(i)] = std::clamp(gene, lo, hi);
      }
      Individual ind; ind.genome = std::move(child); ind.fitness = evaluate(ind.genome);
      if (better(ind.fitness, best.fitness)) best = ind;
      next.push_back(std::move(ind));
    }
    pop = std::move(next);
    ++generations_run;
  }

  // Leave the graph at the best genome found: set the solver's own outputs
  // first, then re-solve so anything wired downstream of *this* node also
  // sees the final answer within the same Solve() pass.
  gp->gene_values = best.genome;
  {
    std::vector<Value> items;
    for (double v : best.genome) items.push_back(Value::Number(v));
    n.outputs[0].data = Tree::FromList(items);
  }
  n.outputs[1].data = Tree::Single(Value::Number(best.fitness));
  n.outputs[2].data = Tree::Single(Value::Integer(generations_run));
  n.solver_best_fitness = best.fitness;
  n.solver_generations_run = generations_run;
  g.MarkDirty(gp->id);
  n.dirty = false;
  g.Solve(doc);
  n.dirty = false;
}

// The value a Number Slider gives. Float mode: the typed value rounded to slider_decimals digits (0 to 15, half away from zero; no rounding when negative). Whole-number mode (slider_integer, or an
// even / odd setting): the nearest whole number of the wanted parity, a tie going up, within plus or minus 9e18. The limits slider_min and slider_max are stored and saved with the slider and
// are applied by the editor control as the value is dragged; the solver passes a typed value outside them through (graphs and tests set values directly). A value that is not finite has no output.
static bool SliderValue(const Node& n, Value& out, std::string& err) {
  if (!std::isfinite(n.slider_value)) { err = "The slider value must be a finite number"; return false; }
  const bool whole = n.slider_integer || n.slider_parity == 1 || n.slider_parity == 2;
  if (!whole) {
    double v = n.slider_value;
    if (n.slider_decimals >= 0 && n.slider_decimals <= 15) {
      double k = 1.0;  // 10 ^ digits, exact in a double up to 10 ^ 22
      for (int i = 0; i < n.slider_decimals; ++i) k *= 10.0;
      v = std::round(v * k) / k;
    }
    out = Value::Number(v);
    return true;
  }
  const bool any_whole = n.slider_parity == 0;
  const long long want = n.slider_parity == 2 ? 1 : 0;  // the remainder of an allowed number divided by 2
  auto allowed = [&](long long q) { return any_whole || ((q % 2) + 2) % 2 == want; };
  const double cap = 9e18;
  const double v = std::clamp(n.slider_value, -cap, cap);
  long long best;
  if (any_whole) best = static_cast<long long>(std::llround(v));
  else {
    // the nearest allowed number: of the two neighbours (spaced 2 apart) the nearer one; a tie goes up
    long long below = static_cast<long long>(std::floor(v));
    while (!allowed(below)) --below;
    const long long above = below + 2;
    best = (v - static_cast<double>(below)) < (static_cast<double>(above) - v) ? below : above;
  }
  out = Value::Integer(best);
  return true;
}

void Graph::Evaluate(Node& n, app::Document* doc) {
  if (!n.def) { n.dirty = false; return; }
  const auto t0 = std::chrono::steady_clock::now();
  n.error.clear();
  n.warning.clear();

  // Special node kinds bypass the generic evaluator plumbing.
  if (n.def->special == NodeDef::Special::Slider) {
    n.outputs[0].data.Clear();
    Value out;
    std::string err;
    if (SliderValue(n, out, err)) n.outputs[0].data = Tree::Single(out);
    else n.error = err;
    n.dirty = false;
    return;
  }
  if (n.def->special == NodeDef::Special::Toggle) {
    n.outputs[0].data = Tree::Single(Value::Boolean(n.toggle));
    n.dirty = false;
    return;
  }
  if (n.def->special == NodeDef::Special::Panel) {
    n.outputs[0].data = Tree::Single(Value::Text(n.text));
    n.dirty = false;
    return;
  }
  if (n.def->special == NodeDef::Special::Colour) {
    n.outputs[0].data = Tree::Single(Value::ColourV(n.colour));
    n.dirty = false;
    return;
  }
  if (n.def->special == NodeDef::Special::GenePool) {
    n.gene_count = std::clamp(n.gene_count, 1, 100000);
    if (n.gene_values.size() != static_cast<size_t>(n.gene_count)) n.gene_values.resize(static_cast<size_t>(n.gene_count), (n.slider_min + n.slider_max) * 0.5);
    std::vector<Value> items;
    for (double v : n.gene_values) items.push_back(Value::Number(v));
    n.outputs[0].data = Tree::FromList(items);
    n.dirty = false;
    return;
  }
  if (n.def->special == NodeDef::Special::Solver) {
    RunSolverNode(*this, n, doc);
    n.dirty = false;
    return;
  }

  std::vector<Tree> inputs(n.inputs.size());
  for (size_t i = 0; i < n.inputs.size(); ++i) GatherInput(n, static_cast<int>(i), inputs[i]);

  if (!n.def->eval) { n.dirty = false; return; }
  n.error.clear();
  n.warning.clear();
  for (Port& o : n.outputs) o.data.Clear();

  const std::vector<std::vector<int>> paths = MatchedBranchPaths(n, inputs);

  const size_t out_count = n.def->outputs.size();
  std::vector<std::vector<std::pair<std::vector<int>, Value>>> gathered(out_count);

  for (const std::vector<int>& branch_path : paths) {
    size_t longest = 1;
    for (size_t i = 0; i < inputs.size() && i < n.def->inputs.size(); ++i) {
      if (n.def->inputs[i].access != Access::Item) continue;
      for (const Branch& b : inputs[i].branches) if (b.path == branch_path) longest = std::max(longest, b.items.size());
    }
    for (size_t item = 0; item < longest; ++item) {
      EvalContext ectx(*this, n, doc);
      ectx.path = branch_path;
      ectx.index = static_cast<int>(item);
      ectx.count = static_cast<int>(longest);
      ectx.items.resize(inputs.size());
      ectx.lists.resize(inputs.size());
      ectx.trees.resize(inputs.size());
      for (size_t i = 0; i < inputs.size() && i < n.def->inputs.size(); ++i) {
        ectx.trees[i] = &inputs[i];
        const Access acc = n.def->inputs[i].access;
        if (acc == Access::Tree) continue;
        std::vector<Value> flat = inputs[i].AllItems();
        const Branch* match = nullptr;
        for (const Branch& b : inputs[i].branches) if (b.path == branch_path) { match = &b; break; }
        const std::vector<Value>& src = match ? match->items : flat;
        if (acc == Access::List) {
          ectx.lists[i] = src;
        } else if (!src.empty()) {
          ectx.items[i] = MatchedItem(src, item);
        } else if (!flat.empty()) {
          ectx.items[i] = MatchedItem(flat, item);
        }
      }
      n.def->eval(ectx);
      if (!ectx.error.empty()) n.error = ectx.error;
      if (!ectx.warning.empty()) n.warning = ectx.warning;
      for (size_t o = 0; o < out_count && o < ectx.outputs.size(); ++o)
        for (auto& pv : ectx.outputs[o]) gathered[o].push_back(std::move(pv));
    }
  }
  for (size_t o = 0; o < out_count; ++o) {
    n.outputs[o].data.Clear();
    for (auto& [path_, v] : gathered[o]) n.outputs[o].data.Add(v, path_);
  }
  const auto t1 = std::chrono::steady_clock::now();
  n.solve_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
  n.dirty = false;
}

SolveStats Graph::Solve(app::Document* doc) {
  SolveStats stats;
  if (!solver_enabled) return last_stats;
  const auto t0 = std::chrono::steady_clock::now();
  for (Node* n : TopologicalOrder()) {
    if (!n->enabled) { n->dirty = false; continue; }
    if (!n->dirty) continue;
    Evaluate(*n, doc);
    ++stats.solved_nodes;
    if (!n->error.empty()) ++stats.errors;
  }
  const auto t1 = std::chrono::steady_clock::now();
  stats.total_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
  last_stats = stats;
  return stats;
}

// ---------------------------------------------------------------------
// JSON persistence
// ---------------------------------------------------------------------
namespace {

std::string JEsc(const std::string& s) {
  std::string out;
  for (char c : s) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        // RFC 8259 section 7: every character below U+0020 inside a string must be escaped.
        if (static_cast<unsigned char>(c) < 0x20) {
          char buf[8];
          std::snprintf(buf, sizeof buf, "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(c)));
          out += buf;
        } else {
          out += c;
        }
    }
  }
  return out;
}

// A double as JSON text that reads back to the same double: the shortest of 15, 16 or 17 significant digits that does.
// (A plain stream insertion keeps 6 digits, so a typed 0.1234567891 came back as 0.123457 after Save and Open.)
// JSON has no inf or nan; they are written as 0 so the file stays readable.
std::string JNum(double x) {
  if (!std::isfinite(x)) return "0";
  char buf[40];
  for (int digits = 15; digits <= 17; ++digits) {
    std::snprintf(buf, sizeof buf, "%.*g", digits, x);
    if (std::strtod(buf, nullptr) == x) break;
  }
  return buf;
}

// A float (a node position) as JSON text that reads back to the same float: the shortest of 6 to 9 significant digits that does (the same text as a plain stream
// insertion whenever that already read back exactly, so a position like 123.5 is written as before; a plain insertion keeps 6 digits only, so 1234.5678 came back
// as 1234.57 after Save and Open).
std::string JFloat(float x) {
  if (!std::isfinite(x)) return "0";
  char buf[40];
  for (int digits = 6; digits <= 9; ++digits) {
    std::snprintf(buf, sizeof buf, "%.*g", digits, static_cast<double>(x));
    if (static_cast<float>(std::strtod(buf, nullptr)) == x) break;
  }
  return buf;
}

void WriteValue(std::ostream& os, const Value& v) {
  os << "{\"kind\":\"" << KindName(v.kind) << "\"";
  switch (v.kind) {
    case Kind::Number: case Kind::Integer: case Kind::Boolean: os << ",\"num\":" << JNum(v.num); break;
    case Kind::Text: os << ",\"text\":\"" << JEsc(v.text) << "\""; break;
    case Kind::Point: case Kind::Vector: os << ",\"x\":" << JNum(v.point.x) << ",\"y\":" << JNum(v.point.y) << ",\"z\":" << JNum(v.point.z); break;
    case Kind::Plane:
      os << ",\"ox\":" << JNum(v.plane.origin.x) << ",\"oy\":" << JNum(v.plane.origin.y) << ",\"oz\":" << JNum(v.plane.origin.z)
         << ",\"xx\":" << JNum(v.plane.x.x) << ",\"xy\":" << JNum(v.plane.x.y) << ",\"xz\":" << JNum(v.plane.x.z)
         << ",\"yx\":" << JNum(v.plane.y.x) << ",\"yy\":" << JNum(v.plane.y.y) << ",\"yz\":" << JNum(v.plane.y.z);
      break;
    case Kind::Colour: os << ",\"r\":" << JNum(v.colour.r) << ",\"g\":" << JNum(v.colour.g) << ",\"b\":" << JNum(v.colour.b) << ",\"a\":" << JNum(v.colour.a); break;
    default: break;  // geometry values are not persisted; they are re-solved on load
  }
  os << "}";
}

Value ReadValue(const json::Value& j) {
  Value v;
  v.kind = KindFromName(j["kind"].AsString("Null"));
  switch (v.kind) {
    case Kind::Number: case Kind::Integer: case Kind::Boolean: v.num = j["num"].type == json::Value::Type::Number ? j["num"].number : 0; break;
    case Kind::Text: v.text = j["text"].AsString(); break;
    case Kind::Point: case Kind::Vector: v.point = Point3d(j["x"].number, j["y"].number, j["z"].number); break;
    case Kind::Plane:
      v.plane.origin = Point3d(j["ox"].number, j["oy"].number, j["oz"].number);
      v.plane.x = Vector3d(j["xx"].number, j["xy"].number, j["xz"].number);
      v.plane.y = Vector3d(j["yx"].number, j["yy"].number, j["yz"].number);
      v.point = v.plane.origin;
      break;
    case Kind::Colour: v.colour = Colour{static_cast<float>(j["r"].number), static_cast<float>(j["g"].number), static_cast<float>(j["b"].number),
                                         j["a"].type == json::Value::Type::Number ? static_cast<float>(j["a"].number) : 1.f}; break;
    default: break;
  }
  return v;
}

}  // namespace

std::string Graph::ToJson(const std::vector<NodeId>* only) const {
  std::ostringstream os;
  os << "{\"format\":\"dflow2\",\"nodes\":[";
  bool first = true;
  for (const auto& n : nodes_) {
    if (only && std::find(only->begin(), only->end(), n->id) == only->end()) continue;
    if (!first) os << ","; first = false;
    os << "{\"id\":" << n->id << ",\"type\":\"" << JEsc(n->type) << "\",\"x\":" << JFloat(n->x) << ",\"y\":" << JFloat(n->y)
       << ",\"enabled\":" << (n->enabled ? "true" : "false") << ",\"preview\":" << (n->preview ? "true" : "false")
       << ",\"slider_min\":" << JNum(n->slider_min) << ",\"slider_max\":" << JNum(n->slider_max) << ",\"slider_value\":" << JNum(n->slider_value)
       << ",\"slider_integer\":" << (n->slider_integer ? "true" : "false")
       << ",\"slider_parity\":" << n->slider_parity << ",\"slider_decimals\":" << n->slider_decimals
       << ",\"toggle\":" << (n->toggle ? "true" : "false")
       << ",\"text\":\"" << JEsc(n->text) << "\""
       << ",\"colour\":[" << JNum(n->colour.r) << "," << JNum(n->colour.g) << "," << JNum(n->colour.b) << "," << JNum(n->colour.a) << "]"
       << ",\"gene_count\":" << n->gene_count << ",\"gene_values\":[";
    for (size_t i = 0; i < n->gene_values.size(); ++i) os << (i ? "," : "") << JNum(n->gene_values[i]);
    os << "],\"refs\":[";
    for (size_t i = 0; i < n->refs.size(); ++i) os << (i ? "," : "") << n->refs[i];
    os << "],\"inputs\":[";
    for (size_t i = 0; i < n->inputs.size(); ++i) {
      if (i) os << ",";
      os << "{\"has\":" << (n->inputs[i].has_user_value ? "true" : "false") << ",\"value\":";
      WriteValue(os, n->inputs[i].user_value);
      if (n->inputs[i].reverse) os << ",\"reverse\":true";
      if (n->inputs[i].flatten) os << ",\"flatten\":true";
      if (n->inputs[i].graft) os << ",\"graft\":true";
      if (n->inputs[i].simplify) os << ",\"simplify\":true";
      os << "}";
    }
    os << "]}";
  }
  os << "],\"wires\":[";
  bool wfirst = true;
  for (const Wire& w : wires_) {
    if (only && (std::find(only->begin(), only->end(), w.from) == only->end() || std::find(only->begin(), only->end(), w.to) == only->end())) continue;
    if (!wfirst) os << ","; wfirst = false;
    os << "{\"from\":" << w.from << ",\"fp\":" << w.from_port << ",\"to\":" << w.to << ",\"tp\":" << w.to_port << (w.muted ? ",\"muted\":true" : "") << "}";
  }
  os << "]}";
  return os.str();
}

bool Graph::FromJson(const std::string& text, std::string& error, bool merge, float dx, float dy, std::vector<NodeId>* created) {
  json::Value root;
  if (!json::Parse(text, root, error) || !root.IsObject()) { if (error.empty()) error = "invalid JSON"; return false; }
  if (!merge) Clear();
  std::unordered_map<std::uint64_t, NodeId> remap;
  const json::Value& jnodes = root["nodes"];
  for (size_t i = 0; i < jnodes.Size(); ++i) {
    const json::Value& jn = jnodes[i];
    const std::string type = jn["type"].AsString();
    Node* n = Add(type, static_cast<float>(jn["x"].number) + dx, static_cast<float>(jn["y"].number) + dy);
    if (!n) { error = "unknown node type: " + type; continue; }
    // A graph that is loaded (an undo step, a saved document) keeps its node numbers, gaps from deleted nodes included, so that an undo step restores the document
    // exactly; pasted nodes (merge) get fresh numbers. A missing, fractional, huge or already used number falls back to the next free one.
    if (!merge) {
      const double want = jn["id"].number;
      if (want >= 1.0 && want < 4.0e9 && std::floor(want) == want && !Find(static_cast<NodeId>(want))) {
        n->id = static_cast<NodeId>(want);
        next_id_ = std::max(next_id_, n->id + 1);
      }
    }
    remap[static_cast<std::uint64_t>(jn["id"].number)] = n->id;
    n->enabled = jn["enabled"].type != json::Value::Type::Bool || jn["enabled"].boolean;
    n->preview = jn["preview"].type != json::Value::Type::Bool || jn["preview"].boolean;
    if (jn["slider_min"].type == json::Value::Type::Number) n->slider_min = jn["slider_min"].number;
    if (jn["slider_max"].type == json::Value::Type::Number) n->slider_max = jn["slider_max"].number;
    if (jn["slider_value"].type == json::Value::Type::Number) n->slider_value = jn["slider_value"].number;
    n->slider_integer = jn["slider_integer"].type == json::Value::Type::Bool && jn["slider_integer"].boolean;
    if (jn["slider_parity"].type == json::Value::Type::Number) n->slider_parity = static_cast<int>(std::clamp(jn["slider_parity"].number, 0.0, 2.0));
    if (jn["slider_decimals"].type == json::Value::Type::Number) n->slider_decimals = static_cast<int>(std::clamp(jn["slider_decimals"].number, -1.0, 15.0));
    n->toggle = jn["toggle"].type == json::Value::Type::Bool && jn["toggle"].boolean;
    n->text = jn["text"].AsString();
    const json::Value& jc = jn["colour"];
    if (jc.IsArray() && jc.Size() >= 3) n->colour = Colour{static_cast<float>(jc[0].number), static_cast<float>(jc[1].number), static_cast<float>(jc[2].number), jc.Size() >= 4 ? static_cast<float>(jc[3].number) : 1.f};
    // Clamp before the double->int cast: an out-of-int-range JSON number
    // (e.g. 1e20) would otherwise be undefined behavior, not just a large
    // value; RunNode/RunSolverNode clamp gene_count again before it drives
    // any allocation.
    if (jn["gene_count"].type == json::Value::Type::Number) n->gene_count = static_cast<int>(std::clamp(jn["gene_count"].number, 1.0, 100000.0));
    const json::Value& jgenes = jn["gene_values"];
    for (size_t gv = 0; gv < jgenes.Size(); ++gv) n->gene_values.push_back(jgenes[gv].number);
    const json::Value& jrefs = jn["refs"];
    for (size_t r = 0; r < jrefs.Size(); ++r) n->refs.push_back(static_cast<std::uint64_t>(jrefs[r].number));
    const json::Value& jins = jn["inputs"];
    for (size_t p = 0; p < jins.Size() && p < n->inputs.size(); ++p) {
      const json::Value& jp = jins[p];
      n->inputs[p].reverse = jp["reverse"].type == json::Value::Type::Bool && jp["reverse"].boolean;
      n->inputs[p].flatten = jp["flatten"].type == json::Value::Type::Bool && jp["flatten"].boolean;
      n->inputs[p].graft = jp["graft"].type == json::Value::Type::Bool && jp["graft"].boolean;
      n->inputs[p].simplify = jp["simplify"].type == json::Value::Type::Bool && jp["simplify"].boolean;
      if (jp["has"].type == json::Value::Type::Bool && jp["has"].boolean) {
        n->inputs[p].has_user_value = true;
        n->inputs[p].user_value = ReadValue(jp["value"]);
      }
    }
    if (created) created->push_back(n->id);
  }
  const json::Value& jwires = root["wires"];
  for (size_t i = 0; i < jwires.Size(); ++i) {
    const json::Value& jw = jwires[i];
    auto fi = remap.find(static_cast<std::uint64_t>(jw["from"].number));
    auto ti = remap.find(static_cast<std::uint64_t>(jw["to"].number));
    if (fi == remap.end() || ti == remap.end()) continue;
    if (Connect(fi->second, static_cast<int>(jw["fp"].number), ti->second, static_cast<int>(jw["tp"].number)) &&
        jw["muted"].type == json::Value::Type::Bool && jw["muted"].boolean)
      wires_.back().muted = true;
  }
  // "dflow1" files (written before the Grasshopper transform components took radians and the Linear Array spacing from the
  // Direction vector) are migrated so that they keep doing what they did: see MigrateDflow1 above FromJson.
  if (root["format"].AsString("dflow1") == "dflow1") {
    std::vector<NodeId> ids;
    for (const auto& kv : remap) ids.push_back(kv.second);
    std::sort(ids.begin(), ids.end());
    MigrateDflow1(ids);
  }
  MarkAllDirty();
  SetModified();
  return true;
}

// Rotate, Polar Array and Arc used to take their angles in degrees (Rotate default 45, Polar Array default 360, Arc End Angle default 90) and Linear Array took
// its spacing from a Distance input (default 5) applied to the unitized Direction. They now take radians and the length of
// Direction. A "dflow1" file means the old meanings, so on load: a typed Angle is converted to radians; an Angle driven by a
// wire gets a Radians node (degrees -> radians) put in the wire; an unset Linear Array Distance becomes the old default 5
// (which, being given, still unitizes the direction). The defaults of the angles need no change (45 degrees = pi / 4, 360 = 2 pi, the Arc end 90 = pi / 2, the Arc start 0).
void Graph::MigrateDflow1(const std::vector<NodeId>& ids) {
  for (NodeId id : ids) {
    Node* n = Find(id);
    if (!n) continue;
    // The input ports that held an angle in degrees: Rotate (Angle), Polar Array (Angle), Arc (Start Angle, End Angle).
    std::vector<int> angle_ports;
    if (n->type == "Rotate") angle_ports = {1};
    else if (n->type == "Polar Array") angle_ports = {3};
    else if (n->type == "Arc") angle_ports = {2, 3};
    if (!angle_ports.empty()) {
      for (int angle_port : angle_ports) {
        if (angle_port >= static_cast<int>(n->inputs.size())) continue;
        if (const Wire* w = WireInto(id, angle_port)) {
          const Wire old = *w;
          if (Node* r = Add("Radians", n->x - 150.0f, n->y + 18.0f * static_cast<float>(angle_port))) {
            if (Connect(old.from, old.from_port, r->id, 0)) Connect(r->id, 0, id, angle_port);
            else Remove(r->id);
          }
        } else if (n->inputs[static_cast<size_t>(angle_port)].has_user_value) {
          Value& v = n->inputs[static_cast<size_t>(angle_port)].user_value;
          double deg;
          if (v.AsNumber(deg)) v = Value::Number(deg * 3.14159265358979323846 / 180.0);
        }
      }
    } else if (n->type == "Linear Array" && n->inputs.size() > 2) {
      Port& dist = n->inputs[2];
      if (!WireInto(id, 2) && !dist.has_user_value) { dist.user_value = Value::Number(5); dist.has_user_value = true; }
    }
  }
}

bool Graph::SaveFile(const std::string& file_path, std::string& error) const {
  std::ofstream out(file_path, std::ios::binary);
  if (!out) { error = "could not open " + file_path + " for writing"; return false; }
  out << ToJson();
  return true;
}

bool Graph::LoadFile(const std::string& file_path, std::string& error) {
  std::ifstream in(file_path, std::ios::binary);
  if (!in) { error = "could not open " + file_path; return false; }
  std::ostringstream ss;
  ss << in.rdbuf();
  const bool ok = FromJson(ss.str(), error, false);
  if (ok) path = file_path;
  return ok;
}

// ---------------------------------------------------------------------
// Node-editor operations (one undo step each)
// ---------------------------------------------------------------------
bool Graph::DuplicateNodes(const std::vector<NodeId>& ids, float dx, float dy, std::vector<NodeId>* created, std::string& error) {
  std::vector<NodeId> use;
  for (NodeId id : ids) {
    if (!Find(id)) { error = "Duplicate Nodes: no node #" + std::to_string(id); return false; }
    if (std::find(use.begin(), use.end(), id) == use.end()) use.push_back(id);
  }
  if (use.empty()) { error = "Duplicate Nodes: nothing is selected"; return false; }
  const std::string text = ToJson(&use);
  Snapshot();
  std::vector<NodeId> made;
  std::string err;
  if (!FromJson(text, err, true, dx, dy, &made) || made.size() != use.size()) {
    undo_.pop_back();  // the failed copy is not an undo step
    error = "Duplicate Nodes: " + (err.empty() ? std::string("the copy could not be made") : err);
    return false;
  }
  for (NodeId id : use) if (Node* n = Find(id)) n->selected = false;
  for (NodeId id : made) if (Node* n = Find(id)) n->selected = true;
  if (created) *created = made;
  return true;
}

bool Graph::DeleteReconnect(NodeId id, std::string& error) {
  Node* n = Find(id);
  if (!n) { error = "Delete with Reconnect: no node #" + std::to_string(id); return false; }
  std::vector<Wire> in_wires, out_wires;
  for (const Wire& w : wires_) {
    if (w.to == id) in_wires.push_back(w);
    if (w.from == id) out_wires.push_back(w);
  }
  struct Join { NodeId from; int from_port; NodeId to; int to_port; };
  std::vector<Join> joins;
  for (const Wire& out : out_wires) {
    const Node* target = Find(out.to);
    if (!target || out.from_port >= static_cast<int>(n->outputs.size())) continue;
    const Kind out_kind = n->outputs[static_cast<size_t>(out.from_port)].kind;
    const Kind want = target->inputs[static_cast<size_t>(out.to_port)].kind;
    const Wire* pick = nullptr;
    for (const Wire& in : in_wires) if (!pick && n->inputs[static_cast<size_t>(in.to_port)].kind == out_kind) pick = &in;
    for (size_t i = 0; !pick && i < in_wires.size(); ++i) {
      const Wire& in = in_wires[i];
      const Node* src = Find(in.from);
      if (src && KindCompatible(src->outputs[static_cast<size_t>(in.from_port)].kind, want)) pick = &in;
    }
    if (pick) joins.push_back({pick->from, pick->from_port, out.to, out.to_port});
  }
  Snapshot();
  Remove(id);
  for (const Join& j : joins) Connect(j.from, j.from_port, j.to, j.to_port);
  return true;
}

bool Graph::LinkNodes(NodeId from, int from_port, NodeId to, int to_port, std::string& error) {
  const Node* fn = Find(from);
  const Node* tn = Find(to);
  if (!fn) { error = "Link Nodes: no source node #" + std::to_string(from); return false; }
  if (!tn) { error = "Link Nodes: no target node #" + std::to_string(to); return false; }
  if (from_port < 0 || from_port >= static_cast<int>(fn->outputs.size())) { error = "Link Nodes: " + fn->type + " has no output " + std::to_string(from_port); return false; }
  if (to_port < 0 || to_port >= static_cast<int>(tn->inputs.size())) { error = "Link Nodes: " + tn->type + " has no input " + std::to_string(to_port); return false; }
  const Kind fk = fn->outputs[static_cast<size_t>(from_port)].kind, tk = tn->inputs[static_cast<size_t>(to_port)].kind;
  if (from == to) { error = "Link Nodes: a node cannot be linked to itself"; return false; }
  if (!KindCompatible(fk, tk)) { error = std::string("Link Nodes: ") + KindName(fk) + " data does not fit the " + KindName(tk) + " input of " + tn->type; return false; }
  if (WouldCycle(from, to)) { error = "Link Nodes: the link would make a cycle"; return false; }
  if (const Wire* old = WireInto(to, to_port)) {
    if (old->from == from && old->from_port == from_port) { error = "Link Nodes: these two ports are already linked"; return false; }
  }
  Snapshot();
  if (!Connect(from, from_port, to, to_port)) { undo_.pop_back(); error = "Link Nodes: the link could not be made"; return false; }
  return true;
}

bool Graph::SetLinkMuted(NodeId to, int to_port, bool muted, std::string& error) {
  const Node* tn = Find(to);
  if (!tn) { error = "Mute Links: no node #" + std::to_string(to); return false; }
  Wire* wire = nullptr;
  for (Wire& w : wires_) if (w.to == to && w.to_port == to_port) wire = &w;
  if (!wire) { error = "Mute Links: no link runs into input " + std::to_string(to_port) + " of " + tn->type; return false; }
  if (wire->muted == muted) { error = std::string("Mute Links: the link is already ") + (muted ? "muted" : "active"); return false; }
  Snapshot();
  wire->muted = muted;
  MarkDirty(to);
  SetModified();
  return true;
}

// ---------------------------------------------------------------------
// Graph undo (whole-graph JSON snapshots, matching the document's own
// simple-and-robust snapshot approach).
// ---------------------------------------------------------------------
void Graph::Snapshot() {
  undo_.push_back(ToJson());
  if (undo_.size() > 100) undo_.erase(undo_.begin());
  redo_.clear();
}
bool Graph::Undo() {
  if (undo_.empty()) return false;
  redo_.push_back(ToJson());
  const std::string snap = undo_.back();
  undo_.pop_back();
  std::string err;
  FromJson(snap, err, false);  // a load that is not a merge starts from an empty graph
  return true;
}
bool Graph::Redo() {
  if (redo_.empty()) return false;
  undo_.push_back(ToJson());
  const std::string snap = redo_.back();
  redo_.pop_back();
  std::string err;
  FromJson(snap, err, false);  // a load that is not a merge starts from an empty graph
  return true;
}

}  // namespace dino8::flow
