// SQ22 r3 test repair for the node-graph rows D8-BLENDER-NODE-0059 (Delete with Reconnect) and D8-BLENDER-NODE-0130 (Mute a link).
//
// NODE-0059. Which wire is joined past a deleted node D? By the row: the wire that ran through D is joined past it. D's output feeds a target input; the wire that carried that kind of data into D is the one to join.
//  (a) Move has the inputs Geometry (kind Any) and Motion (kind Vector) and the output Geometry (kind Any). The point P feeds Geometry, the vector V feeds Motion, wired in that order, and Move feeds the Vector Length node Q.
//      The data that runs through Move is the geometry, so deleting Move must join P (not V) to Q. (A point may feed a vector input, so a wrong choice would also be wired up, and Q would then read V.)
//      Q's value: P = (3,4,0) read as a vector has length 5; V = (1,2,2) has length 3.
//  (b) Concatenate has the inputs Format (Text), A, B, C (all kind Any) and the output Result (Text): none of its wired inputs has the kind of its output, so the join falls back to the first wire whose source can feed the
//      target: A is fed by a point (a point cannot feed a number input), B by a number slider (3), the target is Square (a number input). Deleting Concatenate joins the slider to Square (3^2 = 9),
//      although the point wire came first.
//  (c) With only the slider wired to B the same join is made (9).
//
// NODE-0130. Muting a link is an edit of the document: the graph is marked modified and its revision counter goes up; a refused mute (no link, already muted) changes neither.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

Node* AddNode22(Graph& g, const char* type, float x, float y) {
  Node* n = g.Add(type, x, y);
  Chk(n != nullptr, std::string("the palette has ") + type);
  return n;
}
double Result22(const Graph& g, NodeId id, int port = 0) {
  const Node* n = g.Find(id);
  if (!n || n->outputs.size() <= static_cast<size_t>(port)) return std::nan("");
  const Value* v = n->outputs[static_cast<size_t>(port)].data.First();
  double x = 0;
  return v && v->AsNumber(x) ? x : std::nan("");
}
}  // namespace

D8_EXTRA_TEST(Sq22R3DeleteReconnectJoinsTheWireOfTheKindThatLeavesTheNode) {
  for (int order = 0; order < 2; ++order) {  // order 0: the geometry wire is made first, order 1: the motion wire is made first
    Graph g;
    Node* p = AddNode22(g, "Construct Point", 0, 0);
    p->inputs[0].user_value = N(3); p->inputs[0].has_user_value = true;
    p->inputs[1].user_value = N(4); p->inputs[1].has_user_value = true;
    Node* v = AddNode22(g, "Vector XYZ", 0, 100);
    v->inputs[0].user_value = N(1); v->inputs[0].has_user_value = true;
    v->inputs[1].user_value = N(2); v->inputs[1].has_user_value = true;
    v->inputs[2].user_value = N(2); v->inputs[2].has_user_value = true;
    Node* m = AddNode22(g, "Move", 150, 0);
    Node* q = AddNode22(g, "Vector Length", 300, 0);
    bool wired = true;
    if (order == 0) wired = g.Connect(p->id, 0, m->id, 0) && g.Connect(v->id, 0, m->id, 1);
    else wired = g.Connect(v->id, 0, m->id, 1) && g.Connect(p->id, 0, m->id, 0);
    wired = wired && g.Connect(m->id, 0, q->id, 0);
    Chk(wired, order == 0 ? "P -> Move.Geometry, then V -> Move.Motion, Move -> Q are wired" : "V -> Move.Motion, then P -> Move.Geometry, Move -> Q are wired");
    const NodeId pid = p->id, vid = v->id, mid = m->id, qid = q->id;
    std::string err;
    Chk(g.DeleteReconnect(mid, err), "Delete with Reconnect succeeds: " + err);
    const Wire* w = g.WireInto(qid, 0);
    Chk(w && w->from == pid && w->from_port == 0, "Q is fed by P, the geometry that ran through Move");
    Chk(g.Wires().size() == 1, "only the joined wire remains (the motion wire went with Move)");
    g.Solve(nullptr);
    Chk(Near(Result22(g, qid), 5.0, 1e-12), "Q reads the point (3,4,0): length 5 (not V with length 3)");
    Chk(g.Find(vid) != nullptr && g.Find(pid) != nullptr, "the two sources are still there");
  }
  for (int variant = 0; variant < 2; ++variant) {
    Graph g;
    Node* pt = AddNode22(g, "Construct Point", 0, 0);
    Node* sl = AddNode22(g, "Number Slider", 0, 100);
    sl->slider_value = 3;
    Node* cc = AddNode22(g, "Concatenate", 150, 0);
    Node* sq = AddNode22(g, "Square", 300, 0);
    bool wired = true;
    if (variant == 0) wired = g.Connect(pt->id, 0, cc->id, 1);
    wired = wired && g.Connect(sl->id, 0, cc->id, 2) && g.Connect(cc->id, 0, sq->id, 0);
    Chk(wired, variant == 0 ? "point -> A, slider -> B, Concatenate -> Square are wired" : "slider -> B, Concatenate -> Square are wired");
    const NodeId slid = sl->id, sqid = sq->id, ccid = cc->id;
    std::string err;
    Chk(g.DeleteReconnect(ccid, err), "Delete with Reconnect succeeds on Concatenate: " + err);
    const Wire* w = g.WireInto(sqid, 0);
    Chk(w && w->from == slid && w->from_port == 0, "Square is fed by the slider (the wire that can feed a number input), not left open and not fed by the point");
    g.Solve(nullptr);
    Chk(Near(Result22(g, sqid), 9.0, 1e-12), "Square of the slider 3 is 9");
    Chk(g.Undo() && g.Find(ccid) != nullptr, "one undo step brings Concatenate back");
  }
}

D8_EXTRA_TEST(Sq22R3MuteLinkMarksTheGraphModifiedOnlyWhenItChangesSomething) {
  Graph g;
  Node* s = AddNode22(g, "Number Slider", 0, 0);
  s->slider_value = 3.5;
  Node* p = AddNode22(g, "Addition", 200, 0);
  Chk(g.Connect(s->id, 0, p->id, 0), "S -> P.A is linked");
  const NodeId pid = p->id;
  g.ClearModified();
  const std::uint64_t r0 = g.Revision();
  std::string err;
  Chk(!g.SetLinkMuted(pid, 1, true, err) && !g.Modified() && g.Revision() == r0, "a mute of an input with no link is refused and leaves the graph unmodified");
  Chk(!g.SetLinkMuted(pid, 0, false, err) && !g.Modified() && g.Revision() == r0, "unmuting an active link is refused and leaves the graph unmodified");
  Chk(g.SetLinkMuted(pid, 0, true, err), "muting the link succeeds");
  Chk(g.Modified() && g.Revision() > r0, "muting marks the graph modified and advances its revision");
  g.ClearModified();
  const std::uint64_t r1 = g.Revision();
  Chk(!g.SetLinkMuted(pid, 0, true, err) && !g.Modified() && g.Revision() == r1, "muting a muted link is refused and leaves the graph unmodified");
  Chk(g.SetLinkMuted(pid, 0, false, err) && g.Modified() && g.Revision() > r1, "unmuting marks the graph modified again");
}


// Undo and redo around the editor operations of the node-graph rows (NODE-0059, NODE-0124, NODE-0130): "one undo step restores the document".
// Fixture: slider A (id 1), Negate D (id 2), Addition B (id 3) with A -> B.A. Deleting D leaves the ids 1 and 3 (a gap). Then muting A -> B:
//  - one undo step brings back exactly the document before the mute: the same saved text, the nodes still numbered 1 and 3 (no renumbering: the wire is still A(1) -> B(3)) and the link active;
//  - one redo step brings back the muted document (saved text equal to the one after the mute); a second redo has nothing to redo;
//  - after an undo, a NEW edit (the mute again) drops the redo steps: nothing is left to redo;
//  - undo with nothing to undo (a fresh graph, or all steps taken back) is refused and changes nothing; redo with nothing to redo likewise.
D8_EXTRA_TEST(Sq22R3UndoAndRedoKeepIdsAndDropRedoStepsOnANewEdit) {
  Graph e;
  Chk(!e.Undo() && !e.Redo() && !e.CanUndo() && !e.CanRedo(), "a fresh graph has nothing to undo and nothing to redo");
  Graph g;
  Node* a = AddNode22(g, "Number Slider", 0, 0);
  a->slider_value = 3.5;
  Node* d = AddNode22(g, "Negate", 100, 0);
  Node* b = AddNode22(g, "Addition", 200, 0);
  const NodeId aid = a->id, did = d->id, bid = b->id;
  Chk(aid == 1 && did == 2 && bid == 3, "the nodes are numbered 1, 2, 3");
  Chk(g.Connect(aid, 0, bid, 0), "A -> B.A is linked");
  std::string err;
  Chk(g.DeleteReconnect(did, err) && g.Find(did) == nullptr, "Negate is deleted: the ids 1 and 3 remain");
  const std::string before_mute = g.ToJson();
  Chk(g.SetLinkMuted(bid, 0, true, err), "the link is muted");
  const std::string after_mute = g.ToJson();
  Chk(after_mute != before_mute, "the mute changes the saved text");
  Chk(g.CanUndo() && !g.CanRedo(), "an undo step is there, no redo step yet");
  Chk(g.Undo(), "one undo step");
  Chk(g.ToJson() == before_mute, "undo brings back exactly the document before the mute");
  Chk(g.Find(aid) != nullptr && g.Find(bid) != nullptr && g.Find(did) == nullptr && g.Find(2) == nullptr, "the nodes keep their numbers 1 and 3 (nothing is renumbered)");
  const Wire* w = g.WireInto(bid, 0);
  Chk(w && w->from == aid && !w->muted, "the link A -> B.A is active again");
  Chk(g.CanRedo(), "one redo step is there");
  Chk(g.Redo(), "one redo step");
  Chk(g.ToJson() == after_mute, "redo brings back the muted document");
  Chk(!g.CanRedo() && !g.Redo(), "a second redo has nothing to redo");
  Chk(g.Undo() && g.ToJson() == before_mute && g.CanRedo(), "undo again: the document before the mute, a redo step available");
  Chk(g.SetLinkMuted(bid, 0, true, err), "a new edit (the mute again)");
  Chk(!g.CanRedo() && !g.Redo(), "a new edit drops the redo steps");
  Chk(g.ToJson() == after_mute, "the document is the muted one");
  // all undo steps taken back: the next undo is refused and changes nothing
  while (g.CanUndo()) Chk(g.Undo(), "an undo step");
  const std::string first = g.ToJson();
  Chk(!g.Undo() && g.ToJson() == first, "undo with nothing to undo is refused and changes nothing");
}

// The undo history keeps the last 100 steps. 105 edits of one link (toggle k, k = 1..105, mutes it when k is odd and unmutes it when k is even; each is one undo step) leave exactly 100 steps:
// 100 undo steps are possible and the 101st is refused; the document then reached is the one after toggle 5 (muted, k odd), and 100 redo steps lead back to the one after toggle 105 (muted).
// A history of 99 or 101 steps, or one that forgets the NEWEST step instead of the oldest, would give another count or another document.
D8_EXTRA_TEST(Sq22R3UndoHistoryKeepsTheLastHundredSteps) {
  Graph g;
  Node* a = AddNode22(g, "Number Slider", 0, 0);
  Node* b = AddNode22(g, "Addition", 200, 0);
  const NodeId aid = a->id, bid = b->id;
  Chk(g.Connect(aid, 0, bid, 0), "A -> B.A is linked");
  std::string err;
  bool all = true;
  for (int k = 1; k <= 105; ++k) all = all && g.SetLinkMuted(bid, 0, k % 2 == 1, err);
  Chk(all, "105 toggles are all accepted");
  const std::string last = g.ToJson();
  int undone = 0;
  while (g.Undo()) {
    ++undone;
    if (undone > 200) break;
  }
  Chk(undone == 100, "exactly 100 undo steps are kept after 105 edits (got " + std::to_string(undone) + ")");
  const Wire* w = g.WireInto(bid, 0);
  Chk(w && w->muted, "the oldest kept document is the one after toggle 5: the link is muted");
  int redone = 0;
  while (g.Redo()) {
    ++redone;
    if (redone > 200) break;
  }
  Chk(redone == 100, "100 redo steps lead back (got " + std::to_string(redone) + ")");
  Chk(g.ToJson() == last, "after the last redo the document is the one after toggle 105");
  // the newest step is the one that is kept: after one more edit (toggle 106 unmutes), a single undo brings back the muted document
  Chk(g.SetLinkMuted(bid, 0, false, err) && g.Undo(), "toggle 106 and one undo step");
  w = g.WireInto(bid, 0);
  Chk(w && w->muted && g.ToJson() == last, "one undo step restores the document before toggle 106");
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
