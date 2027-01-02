// Squad "nodes", node-editor operations on the Flow graph (Blender node editor operators): Duplicate Nodes, Duplicate (and move),
// Delete with Reconnect, Link Nodes, Mute Links. One test per Register row. Each test builds a real graph, runs the operation through the
// Graph API the editor uses, solves the graph and checks the result against values worked out by hand; the saved file and one undo step are
// checked through the graph's own .dflow text (ToJson), which holds every setting that is saved with the document.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

Node* AddNode(Graph& g, const char* type, float x, float y) {
  Node* n = g.Add(type, x, y);
  Chk(n != nullptr, std::string("the palette has ") + type);
  return n;
}

double Result(const Graph& g, NodeId id, int port = 0) {
  const Node* n = g.Find(id);
  if (!n || n->outputs.size() <= static_cast<size_t>(port)) return std::nan("");
  const Value* v = n->outputs[static_cast<size_t>(port)].data.First();
  double x = 0;
  return v && v->AsNumber(x) ? x : std::nan("");
}

bool WiresValid(const Graph& g) {
  for (const Wire& w : g.Wires()) if (!g.Find(w.from) || !g.Find(w.to)) return false;
  return true;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-NODE-0062 Duplicate Nodes (bpy.ops.node.duplicate): the copy has the same values as its source, the source is unchanged,
// and one undo step removes the copy.
// Graph: slider S = 37.123456789 -> Addition P (input A flattened, B typed 4.0000001) -> Square Q. Duplicate {S, P}:
//  - 2 new nodes of the same types, the wire S'->P' between them, no wire to Q (Q is outside the copied set); the original P still feeds Q;
//  - every saved setting equals its source's (slider value and range, typed B with all digits, the Flatten modifier, enabled/preview);
//  - the sources' own saved text is byte for byte what it was; the copy solves to the same number as its source,
//    37.123456789 + 4.0000001 = 41.1234568890 (hand addition);
//  - ONE undo step returns the whole graph's saved text to what it was before; a second undo has nothing to undo.
// Negative controls: an id that is not in the graph, and an empty selection, are refused with a message and leave no undo step.
D8_EXTRA_TEST(Sq6NodesDuplicateNodesCopiesValues) {
  Graph g;
  Node* s = AddNode(g, "Number Slider", 10, 20);
  s->slider_min = 0; s->slider_max = 100; s->slider_value = 37.123456789;
  Node* p = AddNode(g, "Addition", 200, 20);
  p->inputs[1].user_value = N(4.0000001);
  p->inputs[1].has_user_value = true;
  Node* q = AddNode(g, "Square", 400, 20);
  Chk(g.Connect(s->id, 0, p->id, 0) && g.Connect(p->id, 0, q->id, 0), "the graph is wired S -> P -> Q");
  std::string err;
  Chk(g.SetPortModifier(p->id, 0, "Flatten", 1, err), "input A of P is flattened");
  Chk(g.SetPortModifier(p->id, 1, "Graft", 1, err), "input B of P is grafted");
  p->preview = false;  // H7: not the default, so a copy that resets it is caught
  g.Solve(nullptr);
  const NodeId sid = s->id, pid = p->id, qid = q->id;
  const std::vector<NodeId> sources = {sid, pid};
  s->selected = true;  // H7: the sources start selected, so keeping them selected (instead of selecting the copies) is caught
  p->selected = true;
  const std::string before_all = g.ToJson();
  const std::string before_src = g.ToJson(&sources);
  const double want = 37.123456789 + 4.0000001;
  Chk(Near(Result(g, pid), want, 1e-12), "the source graph solves P to 41.1234568890");

  Chk(!g.CanUndo(), "no undo step exists before the operation");
  std::vector<NodeId> made;
  Chk(g.DuplicateNodes(sources, 0, 0, &made, err), "Duplicate Nodes succeeds: " + err);
  Chk(made.size() == 2 && g.Nodes().size() == 5, "two new nodes exist (5 in all)");
  if (made.size() == 2) {
    Node* s2 = g.Find(made[0]);
    Node* p2 = g.Find(made[1]);
    Chk(s2 && p2 && s2->type == "Number Slider" && p2->type == "Addition", "the copies have the types of their sources, in order");
    if (s2 && p2) {
      Chk(s2->slider_value == 37.123456789 && s2->slider_min == 0 && s2->slider_max == 100, "the copied slider has the same value (all digits) and range");
      Chk(p2->inputs[1].has_user_value && p2->inputs[1].user_value.num == 4.0000001, "the copied B has the typed value 4.0000001");
      Chk(p2->inputs[0].flatten && !p2->inputs[0].graft, "the copied A keeps the Flatten modifier");
      Chk(p2->inputs[1].graft && !p2->inputs[1].flatten, "the copied B keeps the Graft modifier");
      Chk(!p2->preview && p2->enabled, "the copy of P has its preview off and stays enabled, like P");
      Chk(p2->enabled == p->enabled && p2->preview == p->preview, "enabled and preview are copied");
      const Wire* w = g.WireInto(p2->id, 0);
      Chk(w && w->from == s2->id, "the wire between the two copied nodes is copied: S' feeds P'");
      Chk(g.WireInto(q->id, 0) && g.WireInto(q->id, 0)->from == pid, "Q is still fed by the original P (no wire from the copy)");
      Chk(!g.HasOutgoing(p2->id, 0), "the copy of P feeds nothing (its target was outside the copied set)");
      Chk(s2->x == s->x && s2->y == s->y && p2->x == p->x && p2->y == p->y, "with offset (0,0) the copies sit where their sources are");
      Chk(s2->selected && p2->selected && !s->selected && !p->selected, "the copies become the selection, the sources are deselected");
    }
    g.Solve(nullptr);
    Chk(Near(Result(g, made[1]), want, 1e-12) && Near(Result(g, pid), want, 1e-12), "the copy of P solves to the same number as P");
  }
  Chk(g.ToJson(&sources) == before_src, "the source nodes' saved text is unchanged by the operation");

  Chk(g.Undo(), "one undo step is available");
  Chk(g.Nodes().size() == 3 && g.ToJson() == before_all, "one undo step removes the copies: the saved text of the graph is what it was");
  Chk(!g.CanUndo(), "that was the only undo step the operation made");
  Chk(g.Redo() && g.Nodes().size() == 5, "redo brings the copies back");

  {
    // H7 hardening. A node named twice in the selection is copied once: {S, S, P} gives two copies, not three, and still one undo step.
    Graph k;
    Node* ks = AddNode(k, "Number Slider", 0, 0);
    Node* kp = AddNode(k, "Addition", 100, 0);
    const std::string before = k.ToJson();
    std::vector<NodeId> made2;
    std::string e;
    Chk(k.DuplicateNodes({ks->id, ks->id, kp->id}, 5, 5, &made2, e) && made2.size() == 2 && k.Nodes().size() == 4, "a node listed twice is copied once: two copies, four nodes in all");
    Chk(k.Undo() && k.ToJson() == before && !k.CanUndo(), "and it is still one undo step");
  }
  Graph h;
  Node* a = AddNode(h, "Square", 0, 0);
  std::string e1, e2;
  std::vector<NodeId> none;
  Chk(!h.DuplicateNodes({a->id + 50}, 0, 0, nullptr, e1) && !e1.empty(), "an id that is not in the graph is refused with a message");
  Chk(!h.DuplicateNodes(none, 0, 0, nullptr, e2) && !e2.empty(), "an empty selection is refused with a message");
  Chk(h.Nodes().size() == 1 && !h.CanUndo(), "refused operations change nothing and leave no undo step");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-NODE-0065 Duplicate (bpy.ops.node.duplicate_move, "Duplicate" followed by moving the copy): the copy has the same values as
// its source, the source is unchanged, and one undo step removes the copy.
// A Panel with the text "He said \"hi\"\n\ttab" and a Boolean Toggle (on) at (100, 50) and (100, 120), duplicated with the move (40, -30):
//   copies at (140, 20) and (140, 90); same text and switch state; sources at their old places with the same saved text; one undo removes both.
D8_EXTRA_TEST(Sq6NodesDuplicateMoveShiftsCopy) {
  Graph g;
  Node* panel = AddNode(g, "Panel", 100, 50);
  panel->text = "He said \"hi\"\n\ttab \xC3\xA9";
  Node* toggle = AddNode(g, "Boolean Toggle", 100, 120);
  toggle->toggle = true;
  toggle->enabled = false;
  g.Solve(nullptr);
  const std::vector<NodeId> ids = {panel->id, toggle->id};
  const std::string before_all = g.ToJson();
  const std::string before_src = g.ToJson(&ids);
  std::vector<NodeId> made;
  std::string err;
  Chk(g.DuplicateNodes(ids, 40, -30, &made, err), "Duplicate with a move succeeds: " + err);
  Chk(made.size() == 2 && g.Nodes().size() == 4, "two copies were made");
  if (made.size() == 2) {
    const Node* p2 = g.Find(made[0]);
    const Node* t2 = g.Find(made[1]);
    Chk(p2 && t2 && p2->type == "Panel" && t2->type == "Boolean Toggle", "the copies have the types of their sources");
    if (p2 && t2) {
      Chk(p2->x == 140 && p2->y == 20 && t2->x == 140 && t2->y == 90, "the copies sit at (140,20) and (140,90): source position plus the move");
      Chk(p2->text == panel->text, "the copied Panel has the same text, byte for byte");
      Chk(t2->toggle && !t2->enabled, "the copied switch is on and disabled like its source");
    }
    g.Solve(nullptr);
    const Node* p2n = g.Find(made[0]);
    const Value* v = p2n ? p2n->outputs[0].data.First() : nullptr;
    Chk(v && v->kind == Kind::Text && v->text == panel->text, "the copy outputs the same text as its source");
  }
  Chk(panel->x == 100 && panel->y == 50 && toggle->x == 100 && toggle->y == 120 && g.ToJson(&ids) == before_src, "the sources did not move and their saved text is unchanged");
  Chk(g.Undo() && g.ToJson() == before_all && !g.CanUndo(), "one undo step removes both copies and leaves nothing more to undo");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-NODE-0059 Delete with Reconnect (bpy.ops.node.delete_reconnect): the node is gone, unrelated data is untouched, references to it
// are left valid (its input is joined to its output's targets), and one undo step restores it.
// Graph: slider S = 3 -> Square Q -> Addition P (A), B typed 10: P = 3^2 + 10 = 19. A second chain, slider T = 7 -> Negate N, is unrelated.
//  Delete Q with reconnect: S -> P.A directly, so P = 3 + 10 = 13 (hand sum); Q is gone; T and N and their wire are untouched (same saved text);
//  no wire refers to Q. One undo step: the saved text of the graph is exactly what it was and P = 19 again.
// Negative controls: a node with no wired input has nothing to reconnect: its targets lose the wire (P.A falls back to 0, P = 10), and no wire dangles;
//  a node whose input data does not fit its target (Vector Length: a Point in, a Number out, into Square) is not joined across: no wire into Square.
D8_EXTRA_TEST(Sq6NodesDeleteReconnectBridgesWire) {
  Graph g;
  Node* s = AddNode(g, "Number Slider", 0, 0);
  s->slider_value = 3;
  Node* q = AddNode(g, "Square", 150, 0);
  Node* p = AddNode(g, "Addition", 300, 0);
  p->inputs[1].user_value = N(10);
  p->inputs[1].has_user_value = true;
  Node* t = AddNode(g, "Number Slider", 0, 200);
  t->slider_value = 7;
  Node* n = AddNode(g, "Negate", 150, 200);
  Chk(g.Connect(s->id, 0, q->id, 0) && g.Connect(q->id, 0, p->id, 0) && g.Connect(t->id, 0, n->id, 0), "the graph is wired");
  g.Solve(nullptr);
  Chk(Near(Result(g, p->id), 19.0, 0.0) && Near(Result(g, n->id), -7.0, 0.0), "before: P = 3^2 + 10 = 19 and N = -7");
  const NodeId sid = s->id, qid = q->id, pid = p->id, tid = t->id, nid = n->id;
  const std::vector<NodeId> unrelated = {tid, nid};
  const std::string before_all = g.ToJson();
  const std::string before_unrelated = g.ToJson(&unrelated);

  std::string err;
  Chk(g.DeleteReconnect(qid, err), "Delete with Reconnect succeeds: " + err);
  Chk(g.Find(qid) == nullptr && g.Nodes().size() == 4, "the node Q is gone");
  const Wire* w = g.WireInto(pid, 0);
  Chk(w && w->from == sid && w->from_port == 0, "P's input A is now fed straight from the slider that fed Q");
  Chk(WiresValid(g), "no wire refers to a node that is gone");
  g.Solve(nullptr);
  Chk(Near(Result(g, pid), 13.0, 0.0), "after: P = 3 + 10 = 13");
  Chk(g.ToJson(&unrelated) == before_unrelated && Near(Result(g, nid), -7.0, 0.0), "the unrelated chain T -> N has the same saved text and result");
  Chk(g.Undo(), "one undo step is available");
  Chk(g.ToJson() == before_all && g.Find(qid) != nullptr && !g.CanUndo(), "one undo step restores Q and its wires exactly");
  g.Solve(nullptr);
  Chk(Near(Result(g, pid), 19.0, 0.0), "after the undo P = 19 again");

  {
    Graph h;
    Node* q2 = AddNode(h, "Square", 0, 0);
    q2->inputs[0].user_value = N(5);
    q2->inputs[0].has_user_value = true;
    Node* p2 = AddNode(h, "Addition", 150, 0);
    p2->inputs[1].user_value = N(10);
    p2->inputs[1].has_user_value = true;
    h.Connect(q2->id, 0, p2->id, 0);
    h.Solve(nullptr);
    Chk(Near(Result(h, p2->id), 35.0, 0.0), "before: P = 5^2 + 10 = 35");
    std::string e;
    const NodeId q2id = q2->id, p2id = p2->id;
    Chk(h.DeleteReconnect(q2id, e), "a node with no wired input can still be deleted");
    Chk(h.WireInto(p2id, 0) == nullptr && WiresValid(h), "its target loses the wire and no wire dangles");
    h.Solve(nullptr);
    Chk(Near(Result(h, p2id), 10.0, 0.0), "after: P.A falls back to 0, P = 10");
  }
  {
    Graph h;
    Node* c = AddNode(h, "Construct Point", 0, 0);
    Node* len = AddNode(h, "Vector Length", 150, 0);
    Node* sq = AddNode(h, "Square", 300, 0);
    Chk(h.Connect(c->id, 0, len->id, 0) && h.Connect(len->id, 0, sq->id, 0), "Point -> Vector Length -> Square is wired");
    const NodeId lid = len->id, sqid = sq->id;
    std::string e;
    Chk(h.DeleteReconnect(lid, e) && h.WireInto(sqid, 0) == nullptr && WiresValid(h), "a point cannot feed a number input: nothing is joined across, nothing dangles");
  }
  std::string e1;
  Chk(!g.CanUndo(), "no undo step is left over before the refusal");
  Chk(!g.DeleteReconnect(9999, e1) && !e1.empty(), "an id that is not in the graph is refused with a message");
  Chk(!g.CanUndo(), "a refused delete makes no undo step");
  {
    // H7 hardening. (a) Fan-out: the slider S feeds Negate N and N feeds BOTH Square A (input 0) and Addition B (input 1, with A typed 100):
    //  deleting N joins S to both targets, each at its own input: A = 4^2 = 16, B = 100 + 4 = 104 (S = 4); before: N = -4, A = 16, B = 96.
    // (b) A node with two inputs: Addition X (A fed by slider S1 = 3, B fed by slider S2 = 5) feeds Square Y: X = 8, Y = 64. Deleting X joins the FIRST
    //  input of the matching kind (S1) to Y: Y = 9. One undo step brings X back (Y = 64 again).
    Graph f;
    Node* fs = AddNode(f, "Number Slider", 0, 0);
    fs->slider_value = 4;
    Node* fn = AddNode(f, "Negate", 100, 0);
    Node* fa = AddNode(f, "Square", 200, 0);
    Node* fb = AddNode(f, "Addition", 200, 100);
    fb->inputs[0].user_value = N(100);
    fb->inputs[0].has_user_value = true;
    Chk(f.Connect(fs->id, 0, fn->id, 0) && f.Connect(fn->id, 0, fa->id, 0) && f.Connect(fn->id, 0, fb->id, 1), "S -> N -> {A, B.B} is wired");
    f.Solve(nullptr);
    Chk(Near(Result(f, fa->id), 16.0, 0.0) && Near(Result(f, fb->id), 96.0, 0.0), "before: A = (-4)^2 = 16 and B = 100 + (-4) = 96");
    const NodeId faid = fa->id, fbid = fb->id, fnid = fn->id, fsid = fs->id;
    std::string e;
    Chk(f.DeleteReconnect(fnid, e), "deleting N with reconnect succeeds");
    const Wire* wa = f.WireInto(faid, 0);
    const Wire* wb = f.WireInto(fbid, 1);
    Chk(wa && wa->from == fsid && wb && wb->from == fsid && f.WireInto(fbid, 0) == nullptr, "S is joined to input 0 of A and to input 1 of B (not to B's input 0)");
    f.Solve(nullptr);
    Chk(Near(Result(f, faid), 16.0, 0.0) && Near(Result(f, fbid), 104.0, 0.0), "after: A = 4^2 = 16 and B = 100 + 4 = 104");

    Graph w;
    Node* s1 = AddNode(w, "Number Slider", 0, 0);
    s1->slider_value = 3;
    Node* s2 = AddNode(w, "Number Slider", 0, 100);
    s2->slider_value = 5;
    Node* x = AddNode(w, "Addition", 150, 0);
    Node* y = AddNode(w, "Square", 300, 0);
    Chk(w.Connect(s1->id, 0, x->id, 0) && w.Connect(s2->id, 0, x->id, 1) && w.Connect(x->id, 0, y->id, 0), "S1, S2 -> X -> Y is wired");
    w.Solve(nullptr);
    Chk(Near(Result(w, y->id), 64.0, 0.0), "before: Y = (3 + 5)^2 = 64");
    const NodeId xid = x->id, yid = y->id, s1id = s1->id;
    const std::string wbefore = w.ToJson();
    Chk(w.DeleteReconnect(xid, e), "deleting X with reconnect succeeds");
    const Wire* wy = w.WireInto(yid, 0);
    Chk(wy && wy->from == s1id, "Y is joined to the first input of X (S1)");
    w.Solve(nullptr);
    Chk(Near(Result(w, yid), 9.0, 0.0), "after: Y = 3^2 = 9");
    Chk(w.Undo() && w.ToJson() == wbefore, "one undo step brings X and both wires back");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-NODE-0124 Link Nodes (bpy.ops.node.link): the link is made and the data arrives with its values intact; a missing or broken
// source is reported, not skipped silently; one undo step reverts the document.
// Slider S = 1234.5678901234 and Addition P with B typed 0.0000001: linking S -> P.A gives P = 1234.5678902234 (hand addition; all digits arrive).
// Replacing: linking slider T = 5 into the same input replaces the wire (P = 5.0000001); one undo step puts S's wire back.
// Refusals (each with a message, the graph's saved text unchanged and no undo step made): an unknown source node, an unknown target node,
// an output port that does not exist, an input port that does not exist, a node to itself, a Curve into a Number input (kinds do not fit),
// a link that would close a cycle (a Negate -> Square chain refuses Square -> Negate), the same link twice.
D8_EXTRA_TEST(Sq6NodesLinkNodesReportsBrokenLinks) {
  Graph g;
  Node* s = AddNode(g, "Number Slider", 0, 0);
  s->slider_value = 1234.5678901234;
  Node* t = AddNode(g, "Number Slider", 0, 100);
  t->slider_value = 5;
  Node* p = AddNode(g, "Addition", 300, 0);
  p->inputs[1].user_value = N(0.0000001);
  p->inputs[1].has_user_value = true;
  Node* line = AddNode(g, "Line", 0, 200);
  const NodeId sid = s->id, tid = t->id, pid = p->id, lid = line->id;
  const std::string empty_graph = g.ToJson();
  std::string err;
  Chk(!g.CanUndo(), "no undo step before the first link");
  Chk(g.LinkNodes(sid, 0, pid, 0, err), "S -> P.A links: " + err);
  g.Solve(nullptr);
  Chk(Near(Result(g, pid), 1234.5678901234 + 0.0000001, 1e-9), "the data arrives with all its digits: P = 1234.5678902234");
  Chk(g.Undo() && g.ToJson() == empty_graph && !g.CanUndo(), "one undo step reverts the document (no wire again, nothing more to undo)");
  Chk(g.LinkNodes(sid, 0, pid, 0, err), "S -> P.A links again");
  const std::string linked = g.ToJson();
  Chk(g.LinkNodes(tid, 0, pid, 0, err), "T -> P.A replaces the wire");
  g.Solve(nullptr);
  Chk(Near(Result(g, pid), 5.0000001, 1e-12) && g.WireInto(pid, 0) && g.WireInto(pid, 0)->from == tid, "P = 5.0000001 and A is fed by T");
  Chk(g.Undo() && g.ToJson() == linked && g.WireInto(pid, 0) && g.WireInto(pid, 0)->from == sid, "one undo step puts S's wire back");

  // each refusal names its reason: the message holds the words in `needle`
  const struct { NodeId from; int fp; NodeId to; int tp; const char* why; const char* needle; } bad[] = {
      {777, 0, pid, 0, "an unknown source node", "no source node"}, {sid, 0, 777, 0, "an unknown target node", "no target node"},
      {sid, 3, pid, 0, "an output port that does not exist", "has no output 3"}, {sid, 0, pid, 5, "an input port that does not exist", "has no input 5"},
      {pid, 0, pid, 0, "a node to itself", "itself"}, {lid, 0, pid, 1, "a Curve into a Number input", "Curve data does not fit the Number input"},
      {sid, 0, pid, 0, "the same link twice", "already linked"}};
  const std::string stable = g.ToJson();
  {
    // H7 hardening. Port numbers right at the edge: the slider has ONE output (0), so output 1 and output -1 do not exist; the Addition has TWO inputs
    // (0 and 1), so input 2 and input -1 do not exist. (The refusals leave the graph and the undo steps alone, checked below with the other refusals.)
    std::string e;
    Chk(!g.LinkNodes(sid, 1, pid, 0, e) && e.find("has no output 1") != std::string::npos, "output 1 of a one-output node is refused: " + e);
    Chk(!g.LinkNodes(sid, -1, pid, 0, e) && e.find("has no output -1") != std::string::npos, "output -1 is refused: " + e);
    Chk(!g.LinkNodes(sid, 0, pid, 2, e) && e.find("has no input 2") != std::string::npos, "input 2 of a two-input node is refused: " + e);
    Chk(!g.LinkNodes(sid, 0, pid, -1, e) && e.find("has no input -1") != std::string::npos, "input -1 is refused: " + e);
  }
  std::vector<std::string> msgs;
  for (const auto& b : bad) {
    std::string e;
    const bool ok = g.LinkNodes(b.from, b.fp, b.to, b.tp, e);
    msgs.push_back(e);
    Chk(!ok && e.find(b.needle) != std::string::npos, std::string("Link Nodes refuses ") + b.why + " and says why (\"" + b.needle + "\"): " + e);
  }
  Chk(g.ToJson() == stable && WiresValid(g), "refused links change nothing");
  Chk(g.Undo() && g.ToJson() == empty_graph && !g.CanUndo(), "and they left no undo step: one undo returns to the graph before the first successful link");
  // a cycle: P feeds Q (Square), Q must not feed S's own chain back: make S2 (Negate) -> Q2 (Square) and try Q2 -> S2
  Node* a = AddNode(g, "Negate", 500, 0);
  Node* b2 = AddNode(g, "Square", 650, 0);
  Chk(g.LinkNodes(a->id, 0, b2->id, 0, err), "Negate -> Square links");
  const std::string with_chain = g.ToJson();
  std::string cyc;
  Chk(!g.LinkNodes(b2->id, 0, a->id, 0, cyc) && cyc.find("cycle") != std::string::npos && g.ToJson() == with_chain, "closing a cycle is refused, the message says \"cycle\", and nothing changes: " + cyc);
  {
    // H7 hardening. The SAME source node on a DIFFERENT output is a new link, not "already linked": Deconstruct Point has three outputs (X, Y, Z). Point
    // (1,2,3) from Construct Point feeds Addition input A: first output X (A = 1), then output Z replaces it (A = 3) with B typed 10: 11, then 13.
    Graph d;
    Node* cp = AddNode(d, "Construct Point", 0, 0);
    cp->inputs[0].user_value = N(1); cp->inputs[0].has_user_value = true;
    cp->inputs[1].user_value = N(2); cp->inputs[1].has_user_value = true;
    cp->inputs[2].user_value = N(3); cp->inputs[2].has_user_value = true;
    Node* dp = AddNode(d, "Deconstruct Point", 100, 0);
    Node* ad = AddNode(d, "Addition", 250, 0);
    ad->inputs[1].user_value = N(10); ad->inputs[1].has_user_value = true;
    std::string e;
    Chk(d.Connect(cp->id, 0, dp->id, 0), "Construct Point feeds Deconstruct Point");
    Chk(d.LinkNodes(dp->id, 0, ad->id, 0, e), "X -> A links: " + e);
    d.Solve(nullptr);
    Chk(Near(Result(d, ad->id), 11.0, 0.0), "A = 1: the result is 11");
    const NodeId adid = ad->id, dpid = dp->id;  // (an undo rebuilds the graph: node pointers are not valid after it)
    Chk(d.LinkNodes(dpid, 2, adid, 0, e), "Z -> A is a new link, not 'already linked': " + e);
    d.Solve(nullptr);
    Chk(Near(Result(d, adid), 13.0, 0.0) && d.WireInto(adid, 0) && d.WireInto(adid, 0)->from_port == 2, "A = 3: the result is 13 and the wire comes from output 2");
    Chk(d.Undo() && d.WireInto(adid, 0) && d.WireInto(adid, 0)->from_port == 0 && d.WireInto(adid, 0)->from == dpid, "one undo step puts the X wire back");
  }
  bool all_distinct = true;
  for (size_t i = 0; i < msgs.size(); ++i) for (size_t j = i + 1; j < msgs.size(); ++j) if (msgs[i] == msgs[j]) all_distinct = false;
  Chk(all_distinct, "each kind of failure has its own message");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-NODE-0130 Mute Links (bpy.ops.node.links_mute), data behaviour: a muted link stays in the graph but carries no data, the muted
// state is saved with the document, and one undo step restores it.
// Slider S = 3.5 -> Addition P.A, B typed 4: active link P = 7.5; muted link: A falls back to its own value 0 so P = 4 (hand sums);
// the .dflow text carries the mute and a reloaded graph solves to 4 as well; unmuting gives 7.5 again; one undo step after muting restores the
// active link (saved text identical to before, P = 7.5). Muting an input that has no link, and muting a muted link, are refused with a message.
D8_EXTRA_TEST(Sq6NodesMuteLinksDataBehaviour) {
  Graph g;
  Node* s = AddNode(g, "Number Slider", 0, 0);
  s->slider_value = 3.5;
  Node* p = AddNode(g, "Addition", 200, 0);
  p->inputs[1].user_value = N(4);
  p->inputs[1].has_user_value = true;
  Chk(g.Connect(s->id, 0, p->id, 0), "S -> P.A is linked");
  const NodeId pid = p->id;
  g.Solve(nullptr);
  Chk(Near(Result(g, pid), 7.5, 0.0), "active link: P = 3.5 + 4 = 7.5");
  const std::string active = g.ToJson();
  Chk(active.find("muted") == std::string::npos, "an active link has no mute flag in the saved text");
  std::string err;
  Chk(!g.CanUndo(), "no undo step before muting");
  Chk(g.SetLinkMuted(pid, 0, true, err), "muting the link succeeds: " + err);
  g.Solve(nullptr);
  Chk(Near(Result(g, pid), 4.0, 0.0), "muted link: A falls back to 0, P = 4");
  const Wire* w = g.WireInto(pid, 0);
  Chk(w && w->muted && g.Wires().size() == 1, "the wire is still in the graph, marked muted");
  const std::string muted_text = g.ToJson();
  Chk(muted_text.find("\"muted\":true") != std::string::npos, "the saved text carries the mute");
  {
    Graph reloaded;
    std::string e;
    Chk(reloaded.FromJson(muted_text, e, false), "the saved text loads again");
    reloaded.Solve(nullptr);
    Node* rp = nullptr;
    for (auto& n : reloaded.Nodes()) if (n->type == "Addition") rp = n.get();
    Chk(rp && Near(Result(reloaded, rp->id), 4.0, 0.0), "the reloaded graph is still muted: P = 4");
    Chk(reloaded.ToJson() == muted_text, "saving the reloaded graph gives the same text");
  }
  Chk(g.SetLinkMuted(pid, 0, false, err), "unmuting succeeds");
  g.Solve(nullptr);
  Chk(Near(Result(g, pid), 7.5, 0.0), "unmuted: P = 7.5 again");
  Chk(g.Undo() && g.ToJson() == muted_text, "one undo step takes the unmute back");
  Chk(g.Undo() && g.ToJson() == active && !g.CanUndo(), "one more undo step takes the mute back: the active link and its saved text return");
  g.Solve(nullptr);
  Chk(Near(Result(g, pid), 7.5, 0.0), "after the undo steps P = 7.5");
  std::string e1, e2;
  Chk(!g.SetLinkMuted(pid, 1, true, e1) && !e1.empty(), "an input with no link cannot be muted (message given)");
  Chk(g.SetLinkMuted(pid, 0, true, e2) && !g.SetLinkMuted(pid, 0, true, e2) && !e2.empty(), "muting an already muted link is refused with a message");
  {
    // H7 hardening. Unmuting a link that is active is refused too (with a message that says so), and an unknown node is refused.
    Graph u;
    Node* us = AddNode(u, "Number Slider", 0, 0);
    Node* up = AddNode(u, "Addition", 150, 0);
    u.Connect(us->id, 0, up->id, 0);
    std::string e;
    Chk(!u.SetLinkMuted(up->id, 0, false, e) && e.find("already active") != std::string::npos && !u.CanUndo(), "unmuting an active link is refused (\"already active\") and makes no undo step: " + e);
    std::string e9;
    Chk(!u.SetLinkMuted(9999, 0, true, e9) && !e9.empty() && !u.CanUndo(), "an unknown node is refused with a message and no undo step");
    // Only the chosen input is muted: slider S1 = 3 -> A, slider S2 = 5 -> B. Mute A: 0 + 5 = 5; unmute A and mute B: 3 + 0 = 3; mute both: 0.
    Graph t;
    Node* t1 = AddNode(t, "Number Slider", 0, 0);
    t1->slider_value = 3;
    Node* t2 = AddNode(t, "Number Slider", 0, 100);
    t2->slider_value = 5;
    Node* tp = AddNode(t, "Addition", 150, 0);
    t.Connect(t1->id, 0, tp->id, 0);
    t.Connect(t2->id, 0, tp->id, 1);
    t.Solve(nullptr);
    Chk(Near(Result(t, tp->id), 8.0, 0.0), "S1 -> A and S2 -> B: 3 + 5 = 8");
    Chk(t.SetLinkMuted(tp->id, 0, true, e), "mute A");
    t.Solve(nullptr);
    Chk(Near(Result(t, tp->id), 5.0, 0.0) && t.WireInto(tp->id, 0)->muted && !t.WireInto(tp->id, 1)->muted, "muting A leaves B active: 0 + 5 = 5");
    Chk(t.SetLinkMuted(tp->id, 0, false, e) && t.SetLinkMuted(tp->id, 1, true, e), "unmute A, mute B");
    t.Solve(nullptr);
    Chk(Near(Result(t, tp->id), 3.0, 0.0) && !t.WireInto(tp->id, 0)->muted && t.WireInto(tp->id, 1)->muted, "muting B leaves A active: 3 + 0 = 3");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
