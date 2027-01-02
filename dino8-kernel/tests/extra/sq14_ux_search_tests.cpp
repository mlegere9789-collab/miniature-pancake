// SQ14 ux squad: event subscriptions of reference nodes, toolbox search, column layout of panels (ux_search.h, ux_tools.h).
//
// Oracles: the notified nodes for each event and the ranked search results are worked out by hand in the comments; the filters are also compared with a
// plain predicate written in this file over 400 pseudo-random events; the columns of a panel are compared with a brute-force search for the largest
// number of columns that fit.
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/ux_search.h"
#include "dino8/kernel/ux_tools.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using Ints = std::vector<int>;
using Strings = std::vector<std::string>;

DocumentEvent Ev(EventKind k, int id, const char* layer, const char* type) {
  DocumentEvent e;
  e.kind = k;
  e.object_id = id;
  e.layer = layer;
  e.type = type;
  return e;
}

EventFilter Filter(std::set<EventKind> kinds, std::set<int> ids, std::set<std::string> layers, std::set<std::string> types) {
  EventFilter f;
  f.kinds = std::move(kinds);
  f.object_ids = std::move(ids);
  f.layers = std::move(layers);
  f.types = std::move(types);
  return f;
}

// D8-GH-PAIN-0011: reference nodes hear only the events that match their filter.
D8_EXTRA_TEST(Sq14UxReferenceNodesSubscribeByFilter) {
  EventHub hub;
  using K = EventKind;
  // Node 1: modifications of object 7. Node 2: anything on layer Walls. Node 3: curves that are modified or deleted. Node 4: no filter at all.
  // Node 5: objects 7 and 9.
  d8test::Check(hub.Subscribe(1, Filter({K::Modified}, {7}, {}, {})) && hub.Subscribe(2, Filter({}, {}, {"Walls"}, {})) && hub.Subscribe(3, Filter({K::Modified, K::Deleted}, {}, {}, {"Curve"})) && hub.Subscribe(4, Filter({}, {}, {}, {})) && hub.Subscribe(5, Filter({}, {7, 9}, {}, {})) && hub.Count() == 5, "setup: five nodes with five filters");
  // e1 Modified 7 Walls Curve: all five (node 1 kind and id, 2 layer, 3 kind and type, 4 everything, 5 id).
  d8test::Check(hub.Publish(Ev(K::Modified, 7, "Walls", "Curve")) == Ints({1, 2, 3, 4, 5}), "modifying curve 7 on Walls reaches all five nodes");
  // e2 Hide object 8 on Furniture (a Block): only the unfiltered node 4.
  d8test::Check(hub.Publish(Ev(K::VisibilityChanged, 8, "Furniture", "Block")) == Ints({4}), "hiding block 8 on Furniture reaches only the node without a filter");
  // e3 Modified 7 Furniture Block: node 1 (kind and id), 4, 5 (id); not 2 (layer) and not 3 (type).
  d8test::Check(hub.Publish(Ev(K::Modified, 7, "Furniture", "Block")) == Ints({1, 4, 5}), "modifying block 7 on Furniture reaches nodes 1, 4 and 5");
  // e4 Deleted 9 Walls Curve: node 2 (layer), 3 (deleted curve), 4, 5 (id 9); not 1 (kind Modified only).
  d8test::Check(hub.Publish(Ev(K::Deleted, 9, "Walls", "Curve")) == Ints({2, 3, 4, 5}), "deleting curve 9 on Walls reaches nodes 2, 3, 4 and 5");
  // e5 Created 100 Other Mesh: only node 4.
  d8test::Check(hub.Publish(Ev(K::Created, 100, "Other", "Mesh")) == Ints({4}), "creating mesh 100 on Other reaches only node 4");
  // Counts: node 1 heard e1 and e3 (2), node 2 e1 and e4 (2), node 3 e1 and e4 (2), node 4 all five, node 5 e1, e3, e4 (3): 14 in all, 5 events published.
  d8test::Check(hub.Recomputes(1) == 2 && hub.Recomputes(2) == 2 && hub.Recomputes(3) == 2 && hub.Recomputes(4) == 5 && hub.Recomputes(5) == 3 && hub.TotalRecomputes() == 14 && hub.EventsPublished() == 5 && hub.Recomputes(99) == 0, "recomputes per node 2, 2, 2, 5, 3 (14 in all) after 5 events; an unknown node has 0");
  // An unrelated edit costs nothing for the nodes with a filter: node 4 is the only one that recomputes.
  const long long before = hub.TotalRecomputes();
  hub.Publish(Ev(K::Selected, 55, "Misc", "Light"));
  d8test::Check(hub.TotalRecomputes() == before + 1 && hub.Recomputes(1) == 2 && hub.Recomputes(2) == 2 && hub.Recomputes(3) == 2 && hub.Recomputes(5) == 3, "selecting a light on Misc adds one recompute (node 4 only)");
  // Unsubscribe, replace a filter, order.
  d8test::Check(hub.Unsubscribe(4) && !hub.Unsubscribe(4) && !hub.IsSubscribed(4) && hub.IsSubscribed(3) && hub.Count() == 4 && hub.Recomputes(4) == 0, "node 4 stops listening (once); the other four stay");
  const long long t = hub.TotalRecomputes();
  d8test::Check(hub.Publish(Ev(K::VisibilityChanged, 8, "Furniture", "Block")).empty() && hub.TotalRecomputes() == t, "after that the same hide event reaches nobody and costs no recompute");
  d8test::Check(hub.Subscribe(1, Filter({}, {8}, {}, {})) && hub.Count() == 4 && hub.Publish(Ev(K::VisibilityChanged, 8, "Furniture", "Block")) == Ints({1}) && hub.Recomputes(1) == 3, "giving node 1 a new filter (object 8) replaces the old one without a second subscription; it keeps its place and its count, and now hears the hide of object 8");
  d8test::Check(hub.Publish(Ev(K::Modified, 7, "Furniture", "Block")) == Ints({5}), "node 1 no longer hears object 7 (the old filter is gone); node 5 does");
  d8test::Check(!hub.Subscribe(-1, Filter({}, {}, {}, {})) && hub.Count() == 4 && hub.Subscribe(0, Filter({K::Created}, {}, {}, {})) && hub.Publish(Ev(K::Created, 1, "", "")) == Ints({0}), "a negative node id is refused; node 0 is a node like any other");
  // Order of the answer is the order of first subscription.
  EventHub order;
  order.Subscribe(30, EventFilter{});
  order.Subscribe(10, EventFilter{});
  order.Subscribe(20, EventFilter{});
  order.Subscribe(30, EventFilter{});
  d8test::Check(order.Publish(Ev(K::Modified, 1, "", "")) == Ints({30, 10, 20}), "nodes are told in the order they first subscribed: 30, 10, 20");
  // Layers and types compare exactly (letter case included).
  EventHub exact;
  exact.Subscribe(1, Filter({}, {}, {"Walls"}, {}));
  exact.Subscribe(2, Filter({}, {}, {}, {"Curve"}));
  d8test::Check(exact.Publish(Ev(K::Modified, 1, "walls", "curve")).empty() && exact.Publish(Ev(K::Modified, 1, "Walls", "Curve")) == Ints({1, 2}), "layer and type names are compared exactly: walls is not Walls");
  // 2000 reference nodes, each listening to its own object: an edit of one object wakes one node; an object nobody references wakes none.
  EventHub big;
  for (int n = 0; n < 2000; ++n) big.Subscribe(n, Filter({}, {n}, {}, {}));
  d8test::Check(big.Publish(Ev(K::Modified, 1234, "L", "T")) == Ints({1234}) && big.TotalRecomputes() == 1 && big.Publish(Ev(K::Modified, 5000, "L", "T")).empty() && big.Publish(Ev(K::VisibilityChanged, -1, "L", "T")).empty() && big.TotalRecomputes() == 1 && big.EventsPublished() == 3, "2000 nodes each listening to one object: editing object 1234 wakes exactly node 1234; objects 5000 and -1 wake nobody");
  // Random filters and events against a plain predicate written here.
  std::uint32_t s = 99;
  auto next = [&s](int n) { s = s * 1664525u + 1013904223u; return static_cast<int>((s >> 8) % static_cast<std::uint32_t>(n)); };
  const char* layers[3] = {"A", "B", "C"};
  const char* types[3] = {"X", "Y", "Z"};
  EventHub rnd;
  struct F { std::set<int> kinds, ids; std::set<std::string> ls, ts; };
  std::vector<F> fs;
  for (int n = 0; n < 30; ++n) {
    F f;
    for (int k = 0; k < 5; ++k) if (next(4) == 0) f.kinds.insert(k);
    for (int k = 0; k < 6; ++k) if (next(6) == 0) f.ids.insert(k);
    for (int k = 0; k < 3; ++k) if (next(5) == 0) f.ls.insert(layers[k]);
    for (int k = 0; k < 3; ++k) if (next(5) == 0) f.ts.insert(types[k]);
    EventFilter ef;
    for (int k : f.kinds) ef.kinds.insert(static_cast<EventKind>(k));
    ef.object_ids = f.ids;
    ef.layers = f.ls;
    ef.types = f.ts;
    rnd.Subscribe(n, ef);
    fs.push_back(f);
  }
  bool same = true;
  size_t woken = 0;
  for (int i = 0; i < 400 && same; ++i) {
    const int kind = next(5), id = next(6), l = next(3), ty = next(3);
    Ints expect;
    for (int n = 0; n < 30; ++n) {
      const F& f = fs[static_cast<size_t>(n)];
      const bool ok = (f.kinds.empty() || f.kinds.count(kind)) && (f.ids.empty() || f.ids.count(id)) && (f.ls.empty() || f.ls.count(layers[l])) && (f.ts.empty() || f.ts.count(types[ty]));
      if (ok) expect.push_back(n);
    }
    woken += expect.size();
    if (rnd.Publish(Ev(static_cast<EventKind>(kind), id, layers[l], types[ty])) != expect) same = false;
  }
  d8test::Check(same && rnd.TotalRecomputes() == static_cast<long long>(woken) && woken > 100 && woken < 400 * 30, "400 random events against 30 random filters wake exactly the nodes a plain predicate says, in all");
}

ToolSearch Toolbox() {
  ToolSearch t;
  auto add = [&t](const char* name, Strings syn, Strings ph, const char* desc, const char* tab, const char* panel) { return t.Add(ToolEntry{name, syn, ph, desc, tab, panel}); };
  add("Loft", {"skin", "surface through curves"}, {"make a surface from curves"}, "Builds a surface through section curves", "Surface", "Freeform");
  add("Extrude", {"pull", "push"}, {"turn a curve into a solid"}, "Sweeps a curve along a straight vector", "Surface", "Primitive");
  add("Offset Curve", {"parallel curve"}, {"copy a curve at a distance"}, "Makes a curve parallel to another curve", "Curve", "Util");
  add("Curve Length", {"measure curve"}, {"how long is a curve"}, "Measures the length of a curve", "Curve", "Analysis");
  add("Circle", {"round"}, {"draw a round shape"}, "A closed curve at a constant distance from a centre", "Curve", "Primitive");
  add("Pipe", {"tube"}, {}, "Hollow bar", "Solid", "Primitive");
  add("Cylinder", {"tube"}, {}, "Round bar", "Solid", "Primitive");
  add("Circle Arc", {}, {}, "An arc of a ring", "Curve", "Primitive");
  add("Arc Circle", {}, {}, "A ring arc", "Curve", "Primitive");
  return t;
}

Strings Names(const std::vector<ToolHit>& v) {
  Strings n;
  for (const auto& h : v) n.push_back(h.name);
  return n;
}

// D8-GH-PAIN-0022: search by name, synonym, task phrase and description, with the place in the toolbox.
D8_EXTRA_TEST(Sq14UxToolboxSearchFieldsAndLocation) {
  const ToolSearch t = Toolbox();
  d8test::Check(t.Count() == 9, "setup: nine tools in the toolbox");
  // A name.
  auto r = t.Search("loft");
  d8test::Check(r.size() == 1 && r[0].name == "Loft" && r[0].field == 0 && r[0].location == "Surface > Freeform", "the name loft finds Loft (name match) and shows Surface > Freeform");
  // "curve": names first (a name that starts with it before one that merely has it), then a synonym, then a task phrase, then a description.
  r = t.Search("curve");
  d8test::Check(Names(r) == Strings({"Curve Length", "Offset Curve", "Loft", "Extrude", "Circle"}) && r[0].field == 0 && r[1].field == 0 && r[2].field == 1 && r[3].field == 2 && r[4].field == 3, "curve: Curve Length (starts with it), Offset Curve (name), Loft (synonym surface through curves), Extrude (phrase turn a curve into a solid), Circle (description)");
  d8test::Check(r[0].location == "Curve > Analysis" && r[1].location == "Curve > Util" && r[2].location == "Surface > Freeform" && r[3].location == "Surface > Primitive" && r[4].location == "Curve > Primitive", "every result shows its place: Curve > Analysis, Curve > Util, Surface > Freeform, Surface > Primitive, Curve > Primitive");
  // A task phrase: every word must occur.
  r = t.Search("make a surface");
  d8test::Check(Names(r) == Strings({"Loft"}) && r[0].field == 2, "the task words make a surface find Loft by its phrase");
  r = t.Search("how long");
  d8test::Check(Names(r) == Strings({"Curve Length"}) && r[0].field == 2, "how long finds Curve Length by its phrase how long is a curve");
  d8test::Check(Names(t.Search("make a solid")).empty(), "make a solid finds nothing: no single phrase has all three words");
  // Synonyms, letter case, blanks.
  r = t.Search("  PULL ");
  d8test::Check(Names(r) == Strings({"Extrude"}) && r[0].field == 1, "PULL with blanks around finds Extrude by its synonym");
  r = t.Search("round");
  d8test::Check(Names(r) == Strings({"Circle", "Cylinder"}) && r[0].field == 1 && r[1].field == 3, "round finds Circle by the synonym (the phrase draw a round shape is a worse field) and then Cylinder by its description Round bar");
  r = t.Search("parallel");
  d8test::Check(Names(r) == Strings({"Offset Curve"}) && r[0].field == 1, "parallel finds Offset Curve by the synonym parallel curve (the description is a worse field)");
  // Descriptions.
  r = t.Search("distance");
  d8test::Check(Names(r) == Strings({"Offset Curve", "Circle"}) && r[0].field == 2 && r[1].field == 3, "distance finds Offset Curve by a phrase and then Circle by its description");
  // Name order: exact, starts with, contains.
  d8test::Check(Names(t.Search("circle")) == Strings({"Circle", "Circle Arc", "Arc Circle"}), "circle: the exact name first, then the name that starts with it, then the one that contains it");
  d8test::Check(Names(t.Search("arc")) == Strings({"Arc Circle", "Circle Arc"}), "arc: starts with before contains");
  // Several words in any order.
  d8test::Check(Names(t.Search("curve length")) == Strings({"Curve Length"}) && Names(t.Search("length curve")) == Strings({"Curve Length"}), "curve length and length curve both find Curve Length");
  // Ties by name.
  d8test::Check(Names(t.Search("tube")) == Strings({"Cylinder", "Pipe"}), "two tools with the synonym tube are listed by name: Cylinder, Pipe (Pipe was added first)");
  // Limit, empty, nothing.
  d8test::Check(Names(t.Search("curve", 2)) == Strings({"Curve Length", "Offset Curve"}) && Names(t.Search("curve", 1)) == Strings({"Curve Length"}) && t.Search("curve", 100).size() == 5 && t.Search("curve", 0).size() == 5, "a limit of 1 keeps the first, 2 keeps the first two; 100 or 0 keep all five");
  d8test::Check(t.Search("").empty() && t.Search("   ").empty() && t.Search("zzz").empty(), "an empty or blank query and an unknown word give no result");
  // Adding.
  ToolSearch u;
  d8test::Check(!u.Add(ToolEntry{"", {}, {}, "", "", ""}) && !u.Add(ToolEntry{"  ", {}, {}, "", "", ""}) && u.Add(ToolEntry{" Move ", {}, {}, "", "Edit", "Transform"}) && !u.Add(ToolEntry{"move", {}, {}, "", "", ""}) && u.Count() == 1 && u.Search("move")[0].name == "Move", "an empty name and a repeat in another letter case are refused; the name is trimmed");
  d8test::Check(u.Search("MOVE")[0].location == "Edit > Transform", "the location is tab > panel");
}

// D8-BLENDER-PAIN-0080: one column layout that fits narrow panels.
D8_EXTRA_TEST(Sq14UxPanelColumnsFitNarrowPanels) {
  // Minimum column 280, gap 8, padding 8 on each side.
  auto w = [](int panel) { return LayoutColumns(panel, 280, 8, 8); };
  // 320 px: space 304: one column of 304 (no horizontal scrolling).
  d8test::Check(w(320).widths == Ints({304}) && !w(320).too_narrow, "a 320 px panel has one column of 304 px");
  d8test::Check(w(296).widths == Ints({280}) && !w(296).too_narrow && w(295).widths == Ints({279}) && w(295).too_narrow, "296 px is just wide enough for one column of 280; 295 px gets one column of 279 and is flagged too narrow");
  d8test::Check(w(583).widths == Ints({567}) && w(584).widths == Ints({280, 280}), "two columns need 2 x 280 + 8 = 568 px of space: 583 px (space 567) is one column of 567, 584 px two columns of 280");
  d8test::Check(w(600).widths == Ints({288, 288}) && w(601).widths == Ints({289, 288}), "600 px: two columns of 288; 601 px: the spare pixel goes to the first column");
  d8test::Check(w(900).widths == Ints({290, 289, 289}) && w(1000).widths == Ints({323, 323, 322}) && w(1160).widths == Ints({280, 280, 280, 280}), "900 px: 290, 289, 289; 1000 px: 323, 323, 322; 1160 px: four columns of exactly 280");
  d8test::Check(LayoutColumns(100, 30, 0, 0).widths == Ints({34, 33, 33}), "100 px, minimum 30, no gap or padding: 34, 33, 33");
  // Every width from 100 to 2400 px: the column count is the largest that fits (a brute-force search), the widths and gaps fill the space exactly, differ by at most one pixel, wider ones first.
  bool ok = true;
  for (int panel = 100; panel <= 2400 && ok; ++panel) {
    const ColumnLayoutResult r = w(panel);
    const int space = panel - 16;
    int n = 1;
    while ((n + 1) * 280 + n * 8 <= space) ++n;
    int sum = 0;
    for (int x : r.widths) sum += x;
    bool even = true;
    for (size_t i = 1; i < r.widths.size(); ++i) if (r.widths[i] > r.widths[i - 1] || r.widths[0] - r.widths[i] > 1) even = false;
    const bool narrow = space < 280;
    if (static_cast<int>(r.widths.size()) != n || sum + 8 * (n - 1) != space || !even || r.too_narrow != narrow) ok = false;
    if (!narrow) for (int x : r.widths) if (x < 280) ok = false;
  }
  d8test::Check(ok, "for every panel width from 100 to 2400 px the column count is the largest that fits, the columns and gaps fill the space exactly, widths differ by at most 1 px (wider first), no column is below 280 unless the panel is too narrow");
  d8test::Check(LayoutColumns(1, 280, 8, 0).widths == Ints({1}) && LayoutColumns(1, 280, 8, 0).too_narrow && LayoutColumns(2, 1, 0, 0).widths == Ints({1, 1}), "a 1 px panel with no padding gets one column of 1 px (too narrow); 2 px with minimum 1 and no gap gets two columns of 1 px");
  // Invalid input.
  d8test::Check(LayoutColumns(0, 280, 8, 8).widths.empty() && LayoutColumns(-5, 280, 8, 8).widths.empty() && LayoutColumns(320, 0, 8, 8).widths.empty() && LayoutColumns(320, -1, 8, 8).widths.empty() && LayoutColumns(320, 280, -1, 8).widths.empty() && LayoutColumns(320, 280, 8, -1).widths.empty() && LayoutColumns(16, 280, 8, 8).widths.empty() && LayoutColumns(10, 280, 8, 8).widths.empty() && !LayoutColumns(17, 280, 8, 8).widths.empty(), "a panel width or minimum of 0 or less, a negative gap or padding, or a panel with no room inside its padding (16 px with padding 8) gives no columns; 17 px gives one");
}

}  // namespace
