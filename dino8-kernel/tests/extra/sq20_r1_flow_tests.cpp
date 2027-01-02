// SQ20 repair squad r1: added assertions for rows put on QC hold by the mutation gate (flow nodes). Expectations are written from the row statements.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <string>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

bool HasText(const std::string& hay, const char* needle) { return hay.find(needle) != std::string::npos; }

// D8-GH-MESH-0008 Mesh Volume: a mesh without any face (vertices only) and a mesh of loose edges are flagged because they are not made of faces, a closed
// mesh of two back-to-back triangles because it encloses nothing; each says so (the three reasons are different), and none gives an output.
D8_EXTRA_TEST(Sq20R1MeshVolumeFlagsNoFacesAndNoVolumeWithTheirOwnReason) {
  {
    dino8::flow::bl::MB mb;   // vertices only: no faces
    mb.V(0, 0, 0); mb.V(1, 0, 0); mb.V(0, 1, 0);
    Rig r("Mesh Volume");
    r.Feed(0, L({Value::MeshV(mb.Build())}));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && HasText(r.node->error, "faces only"), "Mesh Volume: a mesh of vertices only is flagged as not made of faces, no output");
  }
  {
    dino8::flow::bl::MB mb;   // one loose edge, no faces
    const int a = mb.V(0, 0, 0), b = mb.V(1, 0, 0);
    mb.Wire(a, b);
    Rig r("Mesh Volume");
    r.Feed(0, L({Value::MeshV(mb.Build())}));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && HasText(r.node->error, "faces only"), "Mesh Volume: a mesh of one loose edge is flagged as not made of faces, no output");
  }
  {
    dino8::flow::bl::MB mb;   // closed, zero volume
    const int a = mb.V(0, 0, 0), b = mb.V(1, 0, 0), c = mb.V(0, 1, 0);
    mb.Tri(a, b, c); mb.Tri(a, c, b);
    Rig r("Mesh Volume");
    r.Feed(0, L({Value::MeshV(mb.Build())}));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && HasText(r.node->error, "no volume") && !HasText(r.node->error, "faces only"), "Mesh Volume: two back-to-back triangles are flagged as having no volume, no output");
  }
}

}  // namespace

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
