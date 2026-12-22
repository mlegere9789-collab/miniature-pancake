// SQ23 interop squad: node graphs in a stable text form, with a semantic diff and a three-way merge (graph_text.h).
//
// Row D8-GH-PAIN-0028: graphs are saved in a stable, deterministically ordered text form with a built-in semantic diff and three-way merge, so that teams can use
// ordinary version control; measured: a one-node change gives a diff of under 10 lines, and in 100 trials two authors editing different regions of a 1,000-node
// graph merge cleanly at least 95 % of the time.
// -> Sq23InteropGraphTextCanonical, Sq23InteropGraphTextRefusals, Sq23InteropGraphDiff, Sq23InteropGraphMerge1000, Sq23InteropGraphMergeConflicts
//
// ORACLE. (1) The text form is written out by hand for a small graph (sorted by id, key and wire; escapes as the format states); the same graph built in six
// insertion orders must give those bytes. (2) Diffs of single edits are the lines worked out by hand; the 1,000-node trials count the lines of the diff of one edit
// made by the test (node add: the node line plus its wires; removal: the node line plus its wires; a property or type change: one line). (3) The merge of two edits
// in different halves of a 1,000-node graph is compared with the graph obtained by applying both edit lists directly to a copy of the base, with plain map and set
// operations written in the test; the conflict cases are small graphs whose outcome is worked out by hand from the rule: a record changed on one side only takes that
// change, on both sides the same takes it, on both sides differently is a conflict.
//
// Clauses: c1 hand text, insertion order does not matter, escapes (quote, backslash, LF, CR, tab, control byte, DEL, UTF-8), round trip, unsorted input read and saved
//   sorted, one changed property changes exactly one line of the text, text of a reloaded document is identical; r1 refusals with the line number (header, empty, no
//   final line end, blank line, unknown kind, bad quote / escape / number, extra text, duplicates, property before node, dangling or self wire, two wires into one input,
//   cycle) and the same checks on writing; d1 diff lines for each kind of change, sorted, empty for equal documents, mirror image when a and b swap, 100 one-node edits of
//   a 1,000-node graph each under 10 lines; m1 100 trials of two authors in different halves of a 1,000-node graph: clean, equal to the directly edited graph, equal in
//   both argument orders, valid and stable as text; m2 conflicts: same property changed differently, same change on both sides, removal against a change (existing and new
//   property), wire to a removed node, two wires into one input, cycle, a self wire in an input, same node added with different types and with the same, type change
//   with a property change, both remove the same node, identical documents.
// ============================================================================================================================================
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/graph_text.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;

GraphDoc Small() {
  GraphDoc d;
  d.nodes["b"] = {"Add", {{"y", "2"}, {"x", "1"}}};
  d.nodes["a"] = {"Slider", {{"value", "3.5"}}};
  d.nodes["c"] = {"Out", {}};
  d.wires.insert({"a", 0, "b", 0});
  d.wires.insert({"a", 0, "b", 1});
  d.wires.insert({"b", 0, "c", 0});
  return d;
}

const char* kSmallText =
    "dino8-graph 1\n"
    "node \"a\" \"Slider\"\n"
    "prop \"a\" \"value\" \"3.5\"\n"
    "node \"b\" \"Add\"\n"
    "prop \"b\" \"x\" \"1\"\n"
    "prop \"b\" \"y\" \"2\"\n"
    "node \"c\" \"Out\"\n"
    "wire \"a\" 0 \"b\" 0\n"
    "wire \"a\" 0 \"b\" 1\n"
    "wire \"b\" 0 \"c\" 0\n";

std::string Text(const GraphDoc& d) {
  std::string t = "<fail>", e;
  return GraphDocToText(d, t, &e) ? t : "<fail:" + e + ">";
}

bool Parses(const std::string& text, std::string* err = nullptr) {
  GraphDoc d;
  return GraphDocFromText(text, d, err);
}

unsigned Lcg(unsigned& s) { s = s * 1664525u + 1013904223u; return s >> 8; }

std::vector<std::string> Lines(const std::string& t) {
  std::vector<std::string> v;
  size_t p = 0;
  while (p < t.size()) {
    const size_t e = t.find('\n', p);
    v.push_back(t.substr(p, e - p));
    p = e + 1;
  }
  return v;
}

std::string Id(int i) {
  char b[16];
  std::snprintf(b, sizeof b, "n%04d", i);
  return b;
}

GraphDoc Big() {
  GraphDoc d;
  const char* types[5] = {"Add", "Mul", "Slider", "Point", "Panel"};
  for (int i = 0; i < 1000; ++i) {
    GraphDocNode n;
    n.type = types[i % 5];
    for (int k = 0; k < 4; ++k) n.props["k" + std::to_string(k)] = "v" + std::to_string(i) + "_" + std::to_string(k);
    d.nodes[Id(i)] = n;
  }
  for (int i = 0; i < 999; ++i) d.wires.insert({Id(i), 0, Id(i + 1), 0});
  for (int i = 0; i < 997; ++i) d.wires.insert({Id(i), 0, Id(i + 3), 1});
  return d;
}

// Test-side edit operations on a document (plain map / set operations).
void RemoveNode(GraphDoc& d, const std::string& id) {
  d.nodes.erase(id);
  for (auto it = d.wires.begin(); it != d.wires.end();) {
    if (it->from == id || it->to == id) it = d.wires.erase(it);
    else ++it;
  }
}

// Applies `count` random edits within ids [lo, hi) with a tag for added nodes; returns the number of diff lines the edits alone are worth when made one at a time.
void EditRegion(GraphDoc& d, unsigned& s, int lo, int hi, const std::string& tag, int count) {
  std::set<std::string> removed;
  for (int e = 0; e < count; ++e) {
    const std::string id = Id(lo + static_cast<int>(Lcg(s) % static_cast<unsigned>(hi - lo)));
    if (removed.count(id) || !d.nodes.count(id)) continue;
    const unsigned kind = Lcg(s) % 6;
    const std::string key = "k" + std::to_string(Lcg(s) % 4);
    switch (kind) {
      case 0: d.nodes[id].props[key] = "edited_" + tag + std::to_string(e); break;
      case 1: d.nodes[id].props["extra_" + tag + std::to_string(e)] = "new"; break;
      case 2: d.nodes[id].props.erase(key); break;
      case 3: d.nodes[id].type = "T_" + tag + std::to_string(e); break;
      case 4: {
        const std::string nid = "new_" + tag + std::to_string(e);
        d.nodes[nid] = {"New", {{"p", "q"}}};
        d.wires.insert({id, 0, nid, 0});
        break;
      }
      default: RemoveNode(d, id); removed.insert(id); break;
    }
  }
}

}  // namespace

D8_EXTRA_TEST(Sq23InteropGraphTextCanonical) {
  using d8test::Check;
  // c1: hand text.
  Check(Text(Small()) == kSmallText, "graph text: the small graph is the hand-sorted text (nodes by id, properties by key, wires by from, port, to, port)");
  // Insertion order does not matter: build the same graph in six orders.
  std::vector<std::string> ids = {"a", "b", "c"};
  bool same = true;
  do {
    GraphDoc d;
    for (const std::string& id : ids) {
      if (id == "a") d.nodes["a"] = {"Slider", {{"value", "3.5"}}};
      if (id == "b") { d.nodes["b"].type = "Add"; d.nodes["b"].props["y"] = "2"; d.nodes["b"].props["x"] = "1"; }
      if (id == "c") d.nodes["c"].type = "Out";
    }
    d.wires.insert({"b", 0, "c", 0});
    d.wires.insert({"a", 0, "b", 1});
    d.wires.insert({"a", 0, "b", 0});
    if (Text(d) != kSmallText) same = false;
  } while (std::next_permutation(ids.begin(), ids.end()));
  Check(same, "graph text: six insertion orders of nodes give the same bytes");
  // Wires sort numerically by port, not as text: port 2 before port 10.
  GraphDoc ports;
  ports.nodes["a"] = {"T", {}};
  ports.nodes["b"] = {"T", {}};
  ports.wires.insert({"a", 10, "b", 10});
  ports.wires.insert({"a", 2, "b", 2});
  Check(Text(ports) == "dino8-graph 1\nnode \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" 2 \"b\" 2\nwire \"a\" 10 \"b\" 10\n", "graph text: ports order as numbers (2 before 10)");
  // Ids order byte-wise: "B" < "a", "a10" < "a2".
  GraphDoc order;
  for (const char* id : {"a2", "a10", "a", "B"}) order.nodes[id] = {"T", {}};
  Check(Text(order) == "dino8-graph 1\nnode \"B\" \"T\"\nnode \"a\" \"T\"\nnode \"a10\" \"T\"\nnode \"a2\" \"T\"\n", "graph text: node ids order byte-wise");
  // Round trip.
  GraphDoc back;
  std::string err;
  Check(GraphDocFromText(kSmallText, back, &err) && back == Small(), "graph text: the hand text reads back as the small graph");
  Check(Text(back) == kSmallText, "graph text: reading and writing again gives the same bytes");
  // Escapes.
  GraphDoc esc;
  esc.nodes["id \"q\""] = {"T\\y", {{"k\n", "line1\nline2\r\ttab"}, {"ctl", std::string("a\x01" "b\x7f" "c\x1e", 6)}, {"ctl2", std::string("\x00\x08\x19\x1f", 4)}, {"utf", "caf\xC3\xA9 \xE6\x97\xA5"}, {"slash", "a\\b\"c"}}};
  const std::string et = Text(esc);
  Check(et == "dino8-graph 1\n"
              "node \"id \\\"q\\\"\" \"T\\\\y\"\n"
              "prop \"id \\\"q\\\"\" \"ctl\" \"a\\x01b\\x7fc\\x1e\"\n"
              "prop \"id \\\"q\\\"\" \"ctl2\" \"\\x00\\x08\\x19\\x1f\"\n"
              "prop \"id \\\"q\\\"\" \"k\\n\" \"line1\\nline2\\r\\ttab\"\n"
              "prop \"id \\\"q\\\"\" \"slash\" \"a\\\\b\\\"c\"\n"
              "prop \"id \\\"q\\\"\" \"utf\" \"caf\xC3\xA9 \xE6\x97\xA5\"\n",
        "graph text: quote, backslash, LF, CR, tab, control bytes and DEL are escaped, UTF-8 is copied");
  GraphDoc eback;
  Check(GraphDocFromText(et, eback, &err) && eback == esc, "graph text: the escaped text reads back to the same document");
  // Unsorted input is read and saved sorted; a property before its node is not allowed but nodes in any order are.
  const std::string unsorted =
      "dino8-graph 1\n"
      "node \"c\" \"Out\"\n"
      "node \"b\" \"Add\"\n"
      "prop \"b\" \"y\" \"2\"\n"
      "prop \"b\" \"x\" \"1\"\n"
      "node \"a\" \"Slider\"\n"
      "wire \"b\" 0 \"c\" 0\n"
      "prop \"a\" \"value\" \"3.5\"\n"
      "wire \"a\" 0 \"b\" 1\n"
      "wire \"a\" 0 \"b\" 0\n";
  GraphDoc u;
  Check(GraphDocFromText(unsorted, u, &err) && Text(u) == kSmallText, "graph text: unsorted lines are read and saved in the canonical order");
  // One changed property changes exactly one line of the text.
  GraphDoc changed = Small();
  changed.nodes["b"].props["y"] = "20";
  const auto l1 = Lines(Text(Small())), l2 = Lines(Text(changed));
  int diff_lines = 0;
  for (const auto& l : l2)
    if (std::find(l1.begin(), l1.end(), l) == l1.end()) ++diff_lines;
  Check(l1.size() == l2.size() && diff_lines == 1, "graph text: changing one property value changes exactly one line");
  GraphDoc added = Small();
  added.nodes["d"] = {"Out", {}};
  const auto l3 = Lines(Text(added));
  int new_lines = 0;
  for (const auto& l : l3)
    if (std::find(l1.begin(), l1.end(), l) == l1.end()) ++new_lines;
  Check(l3.size() == l1.size() + 1 && new_lines == 1, "graph text: adding a node adds exactly one line");
  // A 1,000-node graph: stable, a round trip, and ordered.
  const GraphDoc big = Big();
  const std::string bt = Text(big);
  GraphDoc bb;
  Check(GraphDocFromText(bt, bb, &err) && bb == big && Text(bb) == bt, "graph text: a 1,000-node graph round-trips byte for byte");
  Check(Lines(bt).size() == 1 + 1000 + 4000 + 999 + 997, "graph text: the 1,000-node graph has 1 header, 1,000 node, 4,000 property and 1,996 wire lines");
  Check(Lines(bt)[1] == "node \"n0000\" \"Add\"" && Lines(bt)[2] == "prop \"n0000\" \"k0\" \"v0_0\"", "graph text: the first node is n0000 followed by its properties");
}

D8_EXTRA_TEST(Sq23InteropGraphTextRefusals) {
  using d8test::Check;
  const std::string H = "dino8-graph 1\n";
  struct Bad { const char* what; std::string text; const char* where; };
  const std::vector<Bad> bad = {
      {"an empty text", "", "line 1"},
      {"another version", "dino8-graph 2\n", "line 1"},
      {"a missing header", "node \"a\" \"T\"\n", "line 1"},
      {"no final line end", H + "node \"a\" \"T\"", "line 2"},
      {"a blank line", H + "\nnode \"a\" \"T\"\n", "line 2"},
      {"an unknown kind", H + "edge \"a\" \"b\"\n", "line 2"},
      {"a kind without fields", H + "node\n", "line 2"},
      {"an unquoted id", H + "node a \"T\"\n", "line 2"},
      {"an unquoted type", H + "node \"a\" T\n", "line 2"},
      {"an unclosed quote", H + "node \"a \"T\"\n", "line 2"},
      {"a bad escape", H + "node \"a\" \"T\\q\"\n", "line 2"},
      {"a short hex escape", H + "node \"a\" \"T\\x4\"\n", "line 2"},
      {"a non-hex escape", H + "node \"a\" \"T\\xZZ\"\n", "line 2"},
      {"an upper-case hex escape", H + "node \"a\" \"T\\x4A\"\n", "line 2"},
      {"an escape at the end", H + "node \"a\" \"T\\\n", "line 2"},
      {"text after the type", H + "node \"a\" \"T\" extra\n", "line 2"},
      {"a node with a missing type", H + "node \"a\"\n", "line 2"},
      {"an empty type", H + "node \"a\" \"\"\n", "line 2"},
      {"an empty id", H + "node \"\" \"T\"\n", "line 2"},
      {"a repeated node", H + "node \"a\" \"T\"\nnode \"a\" \"U\"\n", "line 3"},
      {"a property before its node", H + "prop \"a\" \"k\" \"v\"\nnode \"a\" \"T\"\n", "line 2"},
      {"a repeated property", H + "node \"a\" \"T\"\nprop \"a\" \"k\" \"v\"\nprop \"a\" \"k\" \"w\"\n", "line 4"},
      {"an empty key", H + "node \"a\" \"T\"\nprop \"a\" \"\" \"v\"\n", "line 3"},
      {"text after a property", H + "node \"a\" \"T\"\nprop \"a\" \"k\" \"v\" 1\n", "line 3"},
      {"a wire to a missing node", H + "node \"a\" \"T\"\nwire \"a\" 0 \"b\" 0\n", "line 3"},
      {"a negative port", H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" -1 \"b\" 0\n", "line 4"},
      {"a port with a leading zero", H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" 01 \"b\" 0\n", "line 4"},
      {"a port with text", H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" 0 \"b\" 1x\n", "line 4"},
      {"a missing port", H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" \"b\" 0\n", "line 4"},
      {"a huge port", H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" 99999999999 \"b\" 0\n", "line 4"},
      {"a repeated wire", H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" 0 \"b\" 0\nwire \"a\" 0 \"b\" 0\n", "line 5"},
      {"a wire from a node to itself", H + "node \"a\" \"T\"\nwire \"a\" 0 \"a\" 1\n", "line 3"},
      {"two wires into one input", H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nnode \"c\" \"T\"\nwire \"a\" 0 \"c\" 0\nwire \"b\" 0 \"c\" 0\n", "line 6"},
      {"a cycle", H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" 0 \"b\" 0\nwire \"b\" 0 \"a\" 0\n", "line 5"},
      {"a leading blank", H + " node \"a\" \"T\"\n", "line 2"},
  };
  GraphDoc keep = Small();
  for (const Bad& b : bad) {
    std::string err;
    GraphDoc d = Small();
    const bool failed = !GraphDocFromText(b.text, d, &err);
    Check(failed && d == keep && err.find(b.where) != std::string::npos, (std::string("graph refusal: ") + b.what + " is refused at " + b.where + " and the document is untouched").c_str());
  }
  {
    std::string err2;
    GraphDoc d2;
    struct Msg { std::string text; const char* kw; };
    const std::vector<Msg> msgs = {
        {"", "text is empty"}, {"dino8-graph 2\n", "first line"}, {H + "node \"a\" \"T\"", "line end"}, {H + "edge \"a\"\n", "unknown line kind"}, {H + "node\n", "nothing after"},
        {H + "node \"a\" \"T\"\nnode \"a\" \"U\"\n", "declared twice"}, {H + "prop \"a\" \"k\" \"v\"\n", "not declared"}, {H + "node \"a\" \"T\"\nprop \"a\" \"k\" \"v\"\nprop \"a\" \"k\" \"w\"\n", "occurs twice"},
        {H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" 0 \"b\" 0\nwire \"a\" 0 \"b\" 0\n", "occurs twice"}, {H + "node \"a\" \"T\" x\n", "after the type"},
        {H + "node \"a\" \"T\"\nprop \"a\" \"k\" \"v\" x\n", "after the value"}, {H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" 0 \"b\" 0 x\n", "after the to port"},
        {H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" -1 \"b\" 0\n", "from port"}, {H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" 0 \"b\" x\n", "to port"},
        {H + "node a \"T\"\n", "quoted"}, {H + "node \"a\" T\n", "quoted"}};
    for (const Msg& mm : msgs) {
      std::string e3;
      GraphDoc d3;
      Check(!GraphDocFromText(mm.text, d3, &e3) && e3.find(mm.kw) != std::string::npos, (std::string("graph refusal: the message for this fault says \"") + mm.kw + "\"").c_str());
    }
    Check(!GraphDocFromText(H + "node \"a\" \"T\"\nwire \"a\" 0 \"a\" 1\n", d2, &err2) && err2.find("to itself") != std::string::npos, "graph refusal: a wire from a node to itself says so");
    Check(!GraphDocFromText(H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" 0 \"b\" 0\nwire \"b\" 0 \"a\" 0\n", d2, &err2) && err2.find("cycle") != std::string::npos, "graph refusal: a two-node loop says it is a cycle");
    Check(!GraphDocFromText(H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nnode \"c\" \"T\"\nwire \"a\" 0 \"c\" 0\nwire \"b\" 0 \"c\" 0\n", d2, &err2) && err2.find("two wires go into") != std::string::npos, "graph refusal: two wires into one input say so");
    Check(!GraphDocFromText(H + "node \"a\" \"T\"\nwire \"a\" 0 \"zz\" 0\n", d2, &err2) && err2.find("not a node") != std::string::npos, "graph refusal: a wire to a missing node says so");
  }
  // Control: the smallest valid texts.
  Check(Parses(H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" 1000000 \"b\" 1000000\n") && !Parses(H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" 1000001 \"b\" 0\n") && !Parses(H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" 0 \"b\" 1000001\n"),
        "graph refusal: ports up to 1,000,000 are read, 1,000,001 is refused");
  Check(Parses(H) && Parses(H + "node \"a\" \"T\"\n") && Parses(H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" 0 \"b\" 0\nwire \"a\" 1 \"b\" 1\n"), "graph refusal: control: the header alone, one node and two wires between two nodes are valid");
  Check(Parses(H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" 0 \"b\" 0\nwire \"a\" 0 \"b\" 1\n") && Parses(H + "node \"a\" \"T\"\nnode \"b\" \"T\"\nwire \"a\" 0 \"b\" 0\nwire \"b\" 0 \"a\" 1\n") == false,
        "graph refusal: control: a fan-out is valid, a two-node loop is a cycle");
  // Writing refuses the same invalid documents.
  std::string out = "keep", err;
  GraphDoc v;
  v.nodes[""] = {"T", {}};
  Check(!GraphDocToText(v, out, &err) && out == "keep" && !err.empty(), "graph write: an empty id is refused");
  v = Small(); v.nodes["a"].type.clear();
  Check(!GraphDocToText(v, out, &err) && out == "keep", "graph write: an empty type is refused");
  v = Small(); v.nodes["a"].props[""] = "x";
  Check(!GraphDocToText(v, out, &err) && out == "keep", "graph write: an empty property key is refused");
  v = Small(); v.nodes[std::string("x\x1f" "y")] = {"T", {}};
  Check(!GraphDocToText(v, out, &err) && out == "keep", "graph write: an id with the byte 0x1f is refused");
  v = Small(); v.nodes[std::string("x\0y", 3)] = {"T", {}};
  Check(!GraphDocToText(v, out, &err) && out == "keep", "graph write: an id with a NUL byte is refused");
  v = Small(); v.nodes["a"].props[std::string("k\x1f")] = "x";
  Check(!GraphDocToText(v, out, &err) && out == "keep", "graph write: a property key with the byte 0x1f is refused");
  v = Small(); v.wires.insert({"a", -1, "c", 3});
  Check(!GraphDocToText(v, out, &err) && out == "keep" && err.find("port") != std::string::npos, "graph write: a negative port is refused");
  v = Small(); v.wires.insert({"a", 1000001, "c", 3});
  Check(!GraphDocToText(v, out, &err) && out == "keep" && err.find("port") != std::string::npos, "graph write: a port above 1,000,000 is refused");
  v = Small(); v.wires.insert({"a", 1000000, "c", 1000000});
  Check(GraphDocToText(v, out, &err) && out.find("wire \"a\" 1000000 \"c\" 1000000\n") != std::string::npos, "graph write: a port of 1,000,000 is written");
  out = "keep";
  v = Small(); v.wires.insert({"a", 0, "zz", 0});
  Check(!GraphDocToText(v, out, &err) && out == "keep" && err.find("zz") != std::string::npos, "graph write: a wire to a missing node is refused");
  v = Small(); v.wires.insert({"b", 3, "b", 4});
  Check(!GraphDocToText(v, out, &err) && out == "keep" && err.find("to itself") != std::string::npos, "graph write: a wire from a node to itself is refused and the message says so");
  v = Small(); v.wires.insert({"c", 1, "b", 0});
  Check(!GraphDocToText(v, out, &err) && out == "keep", "graph write: a second wire into b.0 is refused");
  v = Small(); v.wires.insert({"c", 1, "a", 5});
  Check(!GraphDocToText(v, out, &err) && out == "keep" && err.find("cycle") != std::string::npos, "graph write: a cycle c -> a -> b -> c is refused");
  Check(ValidateGraphDoc(Small()) && ValidateGraphDoc(GraphDoc()), "graph write: control: the small graph and the empty graph are valid");
  Check(GraphDocToText(GraphDoc(), out) && out == "dino8-graph 1\n", "graph write: the empty graph is the header line");
}

D8_EXTRA_TEST(Sq23InteropGraphDiff) {
  using d8test::Check;
  const GraphDoc base = Small();
  using V = std::vector<std::string>;
  Check(DiffGraphDocs(base, base).empty(), "graph diff: equal documents have no difference lines");
  GraphDoc m = base;
  m.nodes["b"].props["y"] = "5";
  Check(DiffGraphDocs(base, m) == V{"~ prop b.y: 2 -> 5"}, "graph diff: a changed property is one line");
  m = base; m.nodes["b"].props["z"] = "9";
  Check(DiffGraphDocs(base, m) == V{"+ prop b.z = 9"}, "graph diff: an added property is one line");
  m = base; m.nodes["b"].props.erase("x");
  Check(DiffGraphDocs(base, m) == V{"- prop b.x = 1"}, "graph diff: a removed property is one line");
  m = base; m.nodes["b"].type = "Subtract";
  Check(DiffGraphDocs(base, m) == V{"~ type b: Add -> Subtract"}, "graph diff: a type change is one line");
  m = base; m.nodes["d"] = {"Out", {{"p", "1"}, {"q", "2"}}}; m.wires.insert({"c", 0, "d", 0});
  Check(DiffGraphDocs(base, m) == (V{"+ node d Out (2 properties)", "+ wire c.0 -> d.0"}), "graph diff: an added node is one line plus its wires, not a line per property");
  m = base; RemoveNode(m, "c");
  Check(DiffGraphDocs(base, m) == (V{"- node c Out", "- wire b.0 -> c.0"}), "graph diff: a removed node is one line plus the wires that went with it");
  m = base; m.wires.erase({"a", 0, "b", 1});
  Check(DiffGraphDocs(base, m) == V{"- wire a.0 -> b.1"}, "graph diff: a removed wire is one line");
  m = base; m.wires.insert({"a", 3, "c", 2});
  Check(DiffGraphDocs(base, m) == V{"+ wire a.3 -> c.2"}, "graph diff: an added wire is one line");
  // Sorted: nodes by id with their lines, then wires.
  m = base;
  m.nodes["a"].props["value"] = "9";
  m.nodes["b"].props["x"] = "0";
  m.nodes["b"].type = "Mul";
  m.wires.erase({"b", 0, "c", 0});
  m.wires.insert({"a", 0, "c", 0});
  Check(DiffGraphDocs(base, m) == (V{"~ prop a.value: 3.5 -> 9", "~ type b: Add -> Mul", "~ prop b.x: 1 -> 0", "+ wire a.0 -> c.0", "- wire b.0 -> c.0"}),
        "graph diff: lines are ordered by node id (type before its properties), then wires");
  // Escapes in values: a line feed shows as \n and the diff stays one line per change.
  m = base; m.nodes["a"].props["value"] = "x\ny";
  Check(DiffGraphDocs(base, m) == V{"~ prop a.value: 3.5 -> x\\ny"}, "graph diff: a line feed in a value is shown as \\n");
  // A property of a removed node is not listed separately (the node line stands for it).
  m = base; m.nodes.erase("a"); m.wires.erase({"a", 0, "b", 0}); m.wires.erase({"a", 0, "b", 1});
  Check(DiffGraphDocs(base, m) == (V{"- node a Slider", "- wire a.0 -> b.0", "- wire a.0 -> b.1"}), "graph diff: the properties of a removed node are not listed");
  // Mirror law over 200 random pairs of edits of the small graph.
  unsigned s = 77;
  bool mirror = true;
  for (int t = 0; t < 200; ++t) {
    GraphDoc a = base, b = base;
    for (GraphDoc* d : {&a, &b}) {
      GraphDoc& g = *d;
      const unsigned k = Lcg(s) % 7;
      if (k == 0) g.nodes["b"].props["y"] = std::to_string(Lcg(s) % 3);
      if (k == 1) g.nodes["a"].props["new"] = "v";
      if (k == 2) g.nodes["b"].props.erase("x");
      if (k == 3) g.nodes["c"].type = std::to_string(Lcg(s) % 3 + 1);
      if (k == 4) RemoveNode(g, "c");
      if (k == 5) { g.nodes["d"] = {"Out", {}}; g.wires.insert({"b", 1, "d", 0}); }
    }
    const V ab = DiffGraphDocs(a, b), ba = DiffGraphDocs(b, a);
    V mirrored;
    for (const std::string& l : ab) {
      std::string o = l;
      if (l[0] == '+') o[0] = '-';
      else if (l[0] == '-') o[0] = '+';
      else {  // "~ prop id.key: old -> new" or "~ type id: old -> new": swap old and new
        const size_t c = l.find(": ");
        const size_t arrow = l.rfind(" -> ");
        o = l.substr(0, c + 2) + l.substr(arrow + 4) + " -> " + l.substr(c + 2, arrow - (c + 2));
      }
      mirrored.push_back(o);
    }
    // "+ node d T (n properties)" mirrors "- node d T": the count belongs to the added side only.
    auto strip = [](std::string l) {
      const size_t c = l.rfind(" (");
      if (l.compare(0, 6, "+ node") == 0 || l.compare(0, 6, "- node") == 0) {
        if (c != std::string::npos && l.size() > 12 && l.compare(l.size() - 12, 12, " properties)") == 0) l.erase(c);
      }
      return l;
    };
    for (std::string& l : mirrored) l = strip(l);
    std::sort(mirrored.begin(), mirrored.end());
    V sorted_ba = ba;
    for (std::string& l : sorted_ba) l = strip(l);
    std::sort(sorted_ba.begin(), sorted_ba.end());
    if (mirrored != sorted_ba) mirror = false;
  }
  Check(mirror, "graph diff: swapping the two documents mirrors every line (+ and -, old and new) over 200 random pairs");
  // 100 one-node edits of a 1,000-node graph: each diff is short and has the expected number of lines.
  const GraphDoc big = Big();
  unsigned s2 = 5;
  bool under10 = true, exact = true;
  size_t longest = 0;
  for (int t = 0; t < 100; ++t) {
    GraphDoc e = big;
    const int i = 3 + static_cast<int>(Lcg(s2) % 990);
    const std::string id = Id(i);
    size_t want = 0;
    switch (t % 6) {
      case 0: e.nodes[id].props["k1"] = "changed"; want = 1; break;
      case 1: e.nodes[id].props["fresh"] = "x"; want = 1; break;
      case 2: e.nodes[id].props.erase("k2"); want = 1; break;
      case 3: e.nodes[id].type = "Other"; want = 1; break;
      case 4: e.nodes["added"] = {"Panel", {{"a", "1"}, {"b", "2"}, {"c", "3"}, {"d", "4"}}}; e.wires.insert({id, 0, "added", 0}); e.wires.insert({id, 0, "added", 1}); want = 3; break;
      default: {
        size_t wires = 0;
        for (const GraphDocWire& w : big.wires)
          if (w.from == id || w.to == id) ++wires;
        RemoveNode(e, id);
        want = 1 + wires;
      }
    }
    const V d = DiffGraphDocs(big, e);
    longest = std::max(longest, d.size());
    if (d.size() >= 10) under10 = false;
    if (d.size() != want) exact = false;
  }
  Check(under10 && longest >= 3, "graph diff: 100 one-node edits of a 1,000-node graph each give a diff of under 10 lines (the longest has at least 3)");
  Check(exact, "graph diff: each of those diffs has exactly the number of lines its edit is worth (1 for a property or type, 3 for a node with two wires, 1 + wires for a removal)");
}

D8_EXTRA_TEST(Sq23InteropGraphMerge1000) {
  using d8test::Check;
  const GraphDoc base = Big();
  int clean = 0, equal = 0, both_orders = 0, valid = 0, stable_text = 0;
  for (int t = 0; t < 100; ++t) {
    unsigned sa = 1000u + static_cast<unsigned>(t), sb = 9000u + static_cast<unsigned>(t);
    GraphDoc a = base, b = base, expected = base;
    EditRegion(a, sa, 0, 500, "A", 6);
    EditRegion(b, sb, 500, 1000, "B", 6);
    // Expected: the same two edit sequences applied to one copy (same random streams).
    unsigned ea = 1000u + static_cast<unsigned>(t), eb = 9000u + static_cast<unsigned>(t);
    EditRegion(expected, ea, 0, 500, "A", 6);
    EditRegion(expected, eb, 500, 1000, "B", 6);
    const GraphMergeResult r = MergeGraphDocs(base, a, b);
    const GraphMergeResult r2 = MergeGraphDocs(base, b, a);
    if (r.conflicts.empty()) ++clean;
    if (r.conflicts.empty() && r.merged == expected) ++equal;
    if (r.merged == r2.merged && r.conflicts.size() == r2.conflicts.size()) ++both_orders;
    if (ValidateGraphDoc(r.merged)) ++valid;
    std::string t1, t2;
    if (GraphDocToText(r.merged, t1) && GraphDocToText(expected, t2) && t1 == t2) ++stable_text;
  }
  Check(clean >= 95, "graph merge: at least 95 of 100 two-author trials merge cleanly");
  Check(clean == 100, "graph merge: in fact all 100 trials (edits in different halves) merge without a conflict");
  Check(equal == 100, "graph merge: every merged graph equals the graph with both edit lists applied directly");
  Check(both_orders == 100, "graph merge: swapping mine and theirs gives the same merged graph");
  Check(valid == 100 && stable_text == 100, "graph merge: every merged graph is valid and has the same text as the directly edited one");
  // Edits of the same side only: merging with an unchanged other side gives that side's graph.
  unsigned s = 4242;
  GraphDoc a = base;
  EditRegion(a, s, 0, 1000, "S", 20);
  GraphMergeResult r = MergeGraphDocs(base, a, base);
  Check(r.conflicts.empty() && r.merged == a, "graph merge: with theirs unchanged the result is mine");
  r = MergeGraphDocs(base, base, a);
  Check(r.conflicts.empty() && r.merged == a, "graph merge: with mine unchanged the result is theirs");
  r = MergeGraphDocs(base, a, a);
  Check(r.conflicts.empty() && r.merged == a, "graph merge: the same edits on both sides merge to that graph");
  // Control: two authors editing the same node's same property differently do conflict in the big graph.
  GraphDoc x = base, y = base;
  x.nodes[Id(500)].props["k0"] = "from x";
  y.nodes[Id(500)].props["k0"] = "from y";
  r = MergeGraphDocs(base, x, y);
  Check(r.conflicts.size() == 1 && r.conflicts[0].find("prop n0500.k0") == 0 && r.merged.nodes[Id(500)].props["k0"] == "from x", "graph merge: control: the same property edited differently is one conflict and mine is kept");
}

D8_EXTRA_TEST(Sq23InteropGraphMergeConflicts) {
  using d8test::Check;
  const GraphDoc base = Small();
  using V = std::vector<std::string>;
  auto merge = [&](const GraphDoc& mine, const GraphDoc& theirs) { return MergeGraphDocs(base, mine, theirs); };
  GraphMergeResult r = merge(base, base);
  Check(r.conflicts.empty() && r.merged == base, "graph conflicts: unchanged documents merge to the base");
  // Same property changed differently.
  GraphDoc m = base, t = base;
  m.nodes["b"].props["y"] = "mine";
  t.nodes["b"].props["y"] = "theirs";
  r = merge(m, t);
  Check(r.conflicts == V{"prop b.y: changed differently on both sides"} && r.merged.nodes["b"].props["y"] == "mine", "graph conflicts: a property changed differently is one conflict, mine is kept");
  // Same change on both sides, and a change of different properties.
  t.nodes["b"].props["y"] = "mine";
  r = merge(m, t);
  Check(r.conflicts.empty() && r.merged.nodes["b"].props["y"] == "mine", "graph conflicts: the same change on both sides is not a conflict");
  m = base; t = base;
  m.nodes["b"].props["x"] = "10";
  t.nodes["b"].props["y"] = "20";
  r = merge(m, t);
  Check(r.conflicts.empty() && r.merged.nodes["b"].props["x"] == "10" && r.merged.nodes["b"].props["y"] == "20", "graph conflicts: two different properties of one node merge");
  // Type change against property change merges.
  m = base; t = base;
  m.nodes["b"].type = "Mul";
  t.nodes["b"].props["x"] = "7";
  r = merge(m, t);
  Check(r.conflicts.empty() && r.merged.nodes["b"].type == "Mul" && r.merged.nodes["b"].props["x"] == "7", "graph conflicts: a type change and a property change merge");
  // Type changed differently.
  m = base; t = base;
  m.nodes["b"].type = "Mul";
  t.nodes["b"].type = "Div";
  r = merge(m, t);
  Check(r.conflicts == V{"node b: changed differently on both sides"} && r.merged.nodes["b"].type == "Mul", "graph conflicts: a type changed differently is one conflict on the node");
  // Removal against a change of an existing property: conflict on that property (the node goes with mine).
  m = base; RemoveNode(m, "b");
  t = base; t.nodes["b"].props["y"] = "9";
  r = merge(m, t);
  Check(r.conflicts == V{"prop b.y: changed differently on both sides"} && !r.merged.nodes.count("b") && r.merged.wires == (std::set<GraphDocWire>{}),
        "graph conflicts: a node removed on one side and a property of it changed on the other is a conflict; the removal stands");
  // Removal against a new property: the property would be left without a node.
  t = base; t.nodes["b"].props["extra"] = "1";
  r = merge(m, t);
  Check(r.conflicts == V{"prop b.extra: the node is not in the result"} && !r.merged.nodes.count("b"), "graph conflicts: a new property on a node the other side removed is dropped and reported");
  // Removal of a node against a new wire to it.
  m = base; RemoveNode(m, "c");
  t = base; t.wires.insert({"a", 1, "c", 1});
  r = merge(m, t);
  Check(r.conflicts == V{"wire a.1 -> c.1: an end of the wire is not in the result"} && !r.merged.nodes.count("c") && !r.merged.wires.count({"a", 1, "c", 1}), "graph conflicts: a new wire to a node the other side removed is dropped and reported");
  // Both remove the same node.
  m = base; RemoveNode(m, "c");
  t = base; RemoveNode(t, "c");
  r = merge(m, t);
  Check(r.conflicts.empty() && r.merged == m, "graph conflicts: removing the same node on both sides is not a conflict");
  // One side removes a node, the other leaves it alone: removed, with its wires.
  r = merge(m, base);
  Check(r.conflicts.empty() && r.merged == m, "graph conflicts: a removal against no change takes the removal");
  // Two wires into one input.
  m = base; m.nodes["d"] = {"Out", {}}; m.wires.insert({"c", 0, "d", 0});
  t = base; t.nodes["d"] = {"Out", {}}; t.wires.insert({"a", 0, "d", 0});
  r = merge(m, t);
  Check(r.conflicts.size() == 1 && r.conflicts[0].find("a second wire goes into the same input") != std::string::npos, "graph conflicts: a new wire from each side into the same input is a conflict");
  // A cycle from two single edits.
  m = base; m.wires.insert({"a", 2, "c", 1});
  t = base; t.wires.insert({"b", 1, "c", 2});
  r = merge(m, t);
  Check(r.conflicts.empty() && r.merged.wires.size() == 5, "graph conflicts: control: two new wires that do not close a loop merge");
  m = base; m.wires.insert({"c", 0, "a", 0});
  r = merge(m, base);
  Check(r.conflicts.size() == 1 && r.conflicts[0].find("cycle") != std::string::npos, "graph conflicts: a new wire c -> a that closes a -> b -> c -> a is reported as a cycle");
  m = base; t = base;
  m.nodes["d"] = {"T", {}}; m.wires.insert({"c", 0, "d", 0});
  t.nodes["d"] = {"T", {}}; t.wires.insert({"d", 0, "a", 0});
  r = merge(m, t);
  Check(r.conflicts.size() == 1 && r.conflicts[0].find("cycle") != std::string::npos, "graph conflicts: wires c -> d from one side and d -> a from the other close the loop a -> b -> c -> d -> a: reported");
  // A self wire in an input document is reported.
  m = base; m.wires.insert({"b", 5, "b", 6});
  r = merge(m, base);
  Check(r.conflicts.size() >= 1 && r.conflicts[0].find("joins a node to itself") != std::string::npos, "graph conflicts: a wire from a node to itself is reported");
  // The same node added on both sides.
  m = base; m.nodes["d"] = {"T1", {{"p", "1"}}};
  t = base; t.nodes["d"] = {"T2", {{"p", "1"}}};
  r = merge(m, t);
  Check(r.conflicts == V{"node d: changed differently on both sides"} && r.merged.nodes["d"].type == "T1", "graph conflicts: the same id added with different types is a conflict on the node");
  t.nodes["d"] = {"T1", {{"p", "1"}}};
  r = merge(m, t);
  Check(r.conflicts.empty() && r.merged.nodes["d"] == m.nodes["d"], "graph conflicts: the same node added identically on both sides merges");
  t.nodes["d"] = {"T1", {{"p", "2"}}};
  r = merge(m, t);
  Check(r.conflicts == V{"prop d.p: changed differently on both sides"}, "graph conflicts: the same id added with different property values conflicts on the property");
  // A conflict-free result is a valid document, and the conflict text names the record.
  Check(ValidateGraphDoc(merge(base, base).merged), "graph conflicts: control: the merged document of a clean merge is valid");
}
