// SQ19 drafting: the properties an object inside a block shows (include/dino8/kernel/cad2d_ann.h Xlist, cad2d_geom.h ExplodeBlock). Every expected value is worked out on paper in the
// comment above the test from the rules the row states; none is read back from the code under test.
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_ann.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;

c2::Props P(const char* layer, int color, const char* lt, int lw) {
  c2::Props p;
  p.layer = layer;
  p.color = color;
  p.linetype = lt;
  p.lineweight = lw;
  return p;
}

// D8-AUTOCAD-BLOCK-0022: "Objects on layer 0 with ByLayer properties take the layer and layer-derived properties of the insertion, ByBlock objects take the block reference's own properties, and objects on
// other layers with explicit properties keep them."
// Layers: 0 (colour 7, CONTINUOUS, 0.25 mm), WALLS (1, DASHED, 0.50 mm), DOORS (3, HIDDEN, 0.70 mm). A block reference on WALLS with everything ByLayer holds objects, which show:
//  a) layer 0, everything ByLayer: layer WALLS (the insertion's), colour 1, DASHED, 50 (the properties of the layer they now are on, not of layer 0);
//  b) layer 0, everything ByBlock, with the reference given colour 5, PHANTOM and 100: layer WALLS, 5, PHANTOM, 100;
//  c) layer 0, everything ByBlock, the reference ByLayer: the reference's own properties, which are those of WALLS: 1, DASHED, 50;
//  d) layer DOORS, ByLayer: stays on DOORS with DOORS' 3, HIDDEN, 70 (not the insertion's);
//  e) layer DOORS with explicit 2, CENTER, 35: keeps all four;
//  f) layer DOORS, everything ByBlock, reference ByLayer on WALLS: on DOORS, with the reference's 1, DASHED, 50;
//  g) layer 0 with an explicit colour 6, the rest ByLayer: layer WALLS, colour 6, linetype DASHED (WALLS'), weight 50;
//  h) the same object in a reference on layer 0 (nothing to take): layer 0, colour 7 (layer 0's), CONTINUOUS, 25;
//  k) the weight DEFAULT is 0.25 mm, not the 0.50 mm of WALLS; the report names the object kind and the innermost reference;
//  j) not in any block, everything ByBlock: nothing to take, so layer 0, colour 7, CONTINUOUS, 25; a missing layer is named in the refusal;
//  i) nested: an inner reference on layer 0, ByLayer, inside the WALLS reference, holding an object on layer 0 ByLayer: WALLS, 1, DASHED, 50; and an inner reference with explicit colour 4 holding a
//     ByBlock object: layer WALLS (the inner reference is on 0), colour 4, linetype DASHED (inner reference ByLayer on WALLS), weight 50.
// Exploding the reference gives the same layer, and the explicit and by-block values: (a) layer WALLS and colour still ByLayer; (b) layer WALLS, colour 5, PHANTOM, 100; (e) layer DOORS, colour 2.
D8_EXTRA_TEST(Sq19BlockObjectPropertiesFromTheInsertion) {
  const std::map<std::string, c2::LayerDef> layers = {{"0", {7, "CONTINUOUS", 25}}, {"WALLS", {1, "DASHED", 50}}, {"DOORS", {3, "HIDDEN", 70}}};
  const int ByLayer = c2::kColorByLayer, ByBlock = c2::kColorByBlock;
  const int LwL = c2::kLwByLayer, LwB = c2::kLwByBlock;
  const c2::XInsertLevel ins{"B", P("WALLS", ByLayer, "BYLAYER", LwL)};
  auto show = [&](const std::vector<c2::XInsertLevel>& chain, const c2::Props& own, std::string& layer, int& color, std::string& lt, int& lw) {
    const c2::XlistReport r = c2::Xlist(chain, "LINE", own, layers);
    layer = r.layer;
    color = r.color;
    lt = r.linetype;
    lw = r.lineweight;
    return r.ok;
  };
  std::string layer, lt;
  int color = 0, lw = 0;
  d8test::Check(show({ins}, P("0", ByLayer, "BYLAYER", LwL), layer, color, lt, lw) && layer == "WALLS" && color == 1 && lt == "DASHED" && lw == 50, "a) layer 0 ByLayer: WALLS, 1, DASHED, 50");
  const c2::XInsertLevel ins5{"B", P("WALLS", 5, "PHANTOM", 100)};
  d8test::Check(show({ins5}, P("0", ByBlock, "BYBLOCK", LwB), layer, color, lt, lw) && layer == "WALLS" && color == 5 && lt == "PHANTOM" && lw == 100, "b) ByBlock with explicit reference values: WALLS, 5, PHANTOM, 100");
  d8test::Check(show({ins}, P("0", ByBlock, "BYBLOCK", LwB), layer, color, lt, lw) && layer == "WALLS" && color == 1 && lt == "DASHED" && lw == 50, "c) ByBlock, reference ByLayer: 1, DASHED, 50");
  d8test::Check(show({ins}, P("DOORS", ByLayer, "BYLAYER", LwL), layer, color, lt, lw) && layer == "DOORS" && color == 3 && lt == "HIDDEN" && lw == 70, "d) layer DOORS ByLayer: DOORS, 3, HIDDEN, 70");
  d8test::Check(show({ins}, P("DOORS", 2, "CENTER", 35), layer, color, lt, lw) && layer == "DOORS" && color == 2 && lt == "CENTER" && lw == 35, "e) explicit values on DOORS are kept: 2, CENTER, 35");
  d8test::Check(show({ins}, P("DOORS", ByBlock, "BYBLOCK", LwB), layer, color, lt, lw) && layer == "DOORS" && color == 1 && lt == "DASHED" && lw == 50, "f) ByBlock on DOORS: stays on DOORS, the reference's 1, DASHED, 50");
  d8test::Check(show({ins}, P("0", 6, "BYLAYER", LwL), layer, color, lt, lw) && layer == "WALLS" && color == 6 && lt == "DASHED" && lw == 50, "g) layer 0 with colour 6: WALLS, 6, DASHED, 50");
  const c2::XInsertLevel ins0{"B", P("0", ByLayer, "BYLAYER", LwL)};
  d8test::Check(show({ins0}, P("0", ByLayer, "BYLAYER", LwL), layer, color, lt, lw) && layer == "0" && color == 7 && lt == "CONTINUOUS" && lw == 25, "h) reference on layer 0: layer 0, 7, CONTINUOUS, 25");
  const c2::XInsertLevel inner{"C", P("0", ByLayer, "BYLAYER", LwL)};
  d8test::Check(show({ins, inner}, P("0", ByLayer, "BYLAYER", LwL), layer, color, lt, lw) && layer == "WALLS" && color == 1 && lt == "DASHED" && lw == 50, "i) nested, layer 0 ByLayer: WALLS, 1, DASHED, 50");
  const c2::XInsertLevel inner4{"C", P("0", 4, "BYLAYER", LwL)};
  d8test::Check(show({ins, inner4}, P("0", ByBlock, "BYBLOCK", LwB), layer, color, lt, lw) && layer == "WALLS" && color == 4 && lt == "DASHED" && lw == 50, "i) nested, ByBlock under an inner reference with colour 4: WALLS, 4, DASHED, 50");
  d8test::Check(!show({ins}, P("NOPE", ByLayer, "BYLAYER", LwL), layer, color, lt, lw), "an object on a layer the drawing does not have is refused");
  {
    const c2::XlistReport bad = c2::Xlist({ins}, "LINE", P("NOPE", ByLayer, "BYLAYER", LwL), layers);
    const c2::XlistReport badins = c2::Xlist({c2::XInsertLevel{"B", P("GHOST", ByLayer, "BYLAYER", LwL)}}, "LINE", P("0", ByLayer, "BYLAYER", LwL), layers);
    d8test::Check(!bad.ok && bad.error.find("NOPE") != std::string::npos && !badins.ok && badins.error.find("GHOST") != std::string::npos, "the refusals name the missing layer, of the object (NOPE) and of a reference (GHOST)");
  }
  // Outside any block there is nothing to take: by-block properties show colour 7, CONTINUOUS and 0.25 mm; layer 0 stays layer 0.
  d8test::Check(show({}, P("0", ByBlock, "BYBLOCK", LwB), layer, color, lt, lw) && layer == "0" && color == 7 && lt == "CONTINUOUS" && lw == 25, "j) not in a block, everything ByBlock: layer 0, 7, CONTINUOUS, 25");
  // The report names the kind of object and the reference that holds it (the innermost one); the default weight is 0.25 mm whatever the layer says (WALLS has 0.50 mm).
  {
    const c2::XlistReport r1 = c2::Xlist({ins}, "ARC", P("0", ByLayer, "BYLAYER", LwL), layers);
    const c2::XlistReport r2 = c2::Xlist({ins, inner}, "CIRCLE", P("0", ByLayer, "BYLAYER", LwL), layers);
    const c2::XlistReport r3 = c2::Xlist({}, "LINE", P("0", ByLayer, "BYLAYER", LwL), layers);
    d8test::Check(r1.ok && r1.type == "ARC" && r1.block == "B" && r2.ok && r2.type == "CIRCLE" && r2.block == "C" && r3.ok && r3.type == "LINE" && r3.block.empty(), "the report has the object kind and the innermost reference (B, C, none)");
    const c2::XlistReport d = c2::Xlist({ins}, "LINE", P("0", ByLayer, "BYLAYER", c2::kLwDefault), layers);
    d8test::Check(d.ok && d.layer == "WALLS" && d.lineweight == 25, "the default weight is 25 whatever the layer says");
  }
  // Exploding the reference.
  c2::BlockRef br;
  br.props = P("WALLS", ByLayer, "BYLAYER", LwL);
  c2::Ent a, b, e;
  a.props = P("0", ByLayer, "BYLAYER", LwL);
  b.props = P("0", ByBlock, "BYBLOCK", LwB);
  e.props = P("DOORS", 2, "CENTER", 35);
  br.content = {a, b, e};
  std::vector<c2::Ent> out = c2::ExplodeBlock(br);
  d8test::Check(out.size() == 3 && out[0].props.layer == "WALLS" && out[0].props.color == ByLayer && out[2].props.layer == "DOORS" && out[2].props.color == 2 && out[2].props.linetype == "CENTER" && out[2].props.lineweight == 35,
                "exploded: (a) on WALLS, still ByLayer; (e) kept on DOORS with 2, CENTER, 35");
  br.props = P("WALLS", 5, "PHANTOM", 100);
  out = c2::ExplodeBlock(br);
  d8test::Check(out.size() == 3 && out[1].props.layer == "WALLS" && out[1].props.color == 5 && out[1].props.linetype == "PHANTOM" && out[1].props.lineweight == 100 && out[2].props.color == 2,
                "exploded with the reference's own values: (b) WALLS, 5, PHANTOM, 100; (e) still 2");
}

}  // namespace
