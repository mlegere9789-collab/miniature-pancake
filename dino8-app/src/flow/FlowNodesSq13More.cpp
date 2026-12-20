// Register-row nodes (squad "flow", thirteenth wave), second file: the constant Color node and Hash Value. Every behaviour has a headless
// oracle in dino8-kernel/tests/extra/sq13_flow_more_tests.cpp (published FNV-1a test vectors, exact copies of typed values).
#include <cstdint>
#include <string>

#include "flow/FlowBlenderCommon.h"
#include "flow/FlowGraph.h"

namespace dino8::flow {

namespace {

PortDef In(std::string name, Kind k, Access acc = Access::Item, Value def = Value::Null(), bool optional = false) {
  PortDef p; p.name = name; p.nick = name; p.kind = k; p.access = acc; p.def = std::move(def); p.optional = optional; return p;
}
PortDef Out(std::string name, Kind k) { PortDef p; p.name = name; p.nick = name; p.kind = k; return p; }

// The 32-bit FNV-1a hash (offset basis 2166136261, prime 16777619; xor the byte, then multiply) of a byte string.
std::uint32_t Fnv1a32(const std::string& bytes) {
  std::uint32_t h = 2166136261u;
  for (unsigned char b : bytes) { h ^= b; h *= 16777619u; }
  return h;
}

}  // namespace

void RegisterSq13MoreNodes() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Color"; d.nick = "Color"; d.category = bl::kCat; d.subcategory = "Input";
    d.description = "A constant colour: the colour typed into the node (red, green, blue and alpha as fractions, kept exactly, also above 1) is passed on unchanged. With nothing typed it is opaque mid grey, 0.5, 0.5, 0.5, alpha 1.";
    d.inputs = {In("Color", Kind::Colour, Access::Item, Value::ColourV(Colour{0.5f, 0.5f, 0.5f, 1.f}))};
    d.outputs = {Out("Color", Kind::Colour)};
    d.eval = [](EvalContext& c) {
      Colour col{0.5f, 0.5f, 0.5f, 1.f};
      c.In(0).AsColour(col);
      c.Out(0, Value::ColourV(col));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Hash Value"; d.nick = "Hash"; d.category = bl::kCat; d.subcategory = "Utilities";
    d.description = "A hash of a value: the 32-bit FNV-1a hash (offset basis 2166136261, prime 16777619) of the UTF-8 bytes of the value's text form (a number is hashed as the text it prints as, 12345 as 12345). "
                    "Hash is a whole number from 0 to 4294967295; equal values always give the same hash.";
    d.inputs = {In("Value", Kind::Any, Access::Item, Value::Text(""))};
    d.outputs = {Out("Hash", Kind::Integer)};
    d.eval = [](EvalContext& c) { c.Out(0, Value::Integer(static_cast<long long>(Fnv1a32(c.In(0).AsText())))); };
    r.Add(d);
  }
}

}  // namespace dino8::flow
