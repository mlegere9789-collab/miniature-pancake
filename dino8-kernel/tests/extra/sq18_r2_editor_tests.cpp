// SQ18 squad r2: repair tests for node-editor operations on the Flow graph (Duplicate Nodes).  Each test builds a real graph, runs the operation through the Graph
// API the editor uses and checks the result against numbers worked out in the comment above it.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-NODE-0062 Duplicate Nodes: the copies are moved by the offset (dx, dy) along x and y respectively.
// Oracle: nodes S at (10, 20) and P at (200, 50); duplicating {S, P} with the offset dx = 7, dy = 3 puts the copies at S' = (17, 23) and P' = (207, 53) (the sources stay).
// An offset with dx != dy tells the axes apart: dx = 0, dy = 40 gives (10, 60) and (200, 90); dx = -5, dy = 0 gives (5, 20) and (195, 50).
D8_EXTRA_TEST(Sq18R2DuplicateNodesOffsetsFollowTheAxes) {
  const struct { float dx, dy; } offs[] = {{7, 3}, {0, 40}, {-5, 0}};
  for (const auto& o : offs) {
    Graph g;
    Node* s = g.Add("Number Slider", 10, 20);
    Node* p = g.Add("Addition", 200, 50);
    Chk(s && p, "the palette has Number Slider and Addition");
    if (!s || !p) return;
    std::vector<NodeId> made;
    std::string err;
    Chk(g.DuplicateNodes({s->id, p->id}, o.dx, o.dy, &made, err) && made.size() == 2, "Duplicate Nodes makes two copies: " + err);
    if (made.size() != 2) continue;
    const Node* s2 = g.Find(made[0]);
    const Node* p2 = g.Find(made[1]);
    Chk(s2 && p2 && Near(s2->x, 10 + o.dx, 1e-6) && Near(s2->y, 20 + o.dy, 1e-6) && Near(p2->x, 200 + o.dx, 1e-6) && Near(p2->y, 50 + o.dy, 1e-6),
        "the copies sit at the sources plus (" + std::to_string(o.dx) + ", " + std::to_string(o.dy) + ")");
    Chk(Near(s->x, 10, 1e-6) && Near(s->y, 20, 1e-6) && Near(p->x, 200, 1e-6) && Near(p->y, 50, 1e-6), "the sources stay where they were");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
