// Shared runner and checker of the node-editor state family. A script (flat numbers: opcode, then the arguments of that opcode) is executed on a
// fresh dino8::kernel::nodeeditor_census20::EditorSession; every operator's return value and every snapshot dump are appended to the result, which
// is compared with the oracle's numbers. Nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/nodeeditor_census20.h"
#include "fam_harness.h"
#include "fam_nodeeditorstate_types.h"

namespace fam_nodeeditorstate {

namespace ne = dino8::kernel::nodeeditor_census20;
using Vec = std::vector<double>;

inline int AsInt(double v) { return static_cast<int>(v); }

inline void Dump(const ne::EditorDoc& d, Vec& out) {
  out.push_back(d.active);
  out.push_back(d.next_id);
  out.push_back(static_cast<double>(d.nodes.size()));
  for (const ne::EditorNode& n : d.nodes) {
    out.push_back(n.id);
    out.push_back(n.type);
    out.push_back(n.x);
    out.push_back(n.y);
    for (bool b : {n.selected, n.muted, n.collapsed, n.preview, n.options, n.hide_sockets}) out.push_back(b ? 1.0 : 0.0);
    out.push_back(n.partner);
    out.push_back(static_cast<double>(n.items.size()));
    out.push_back(n.active_item);
    out.push_back(n.next_serial);
    for (int it : n.items) out.push_back(it);
  }
  out.push_back(static_cast<double>(d.links.size()));
  for (const ne::EditorLink& l : d.links) {
    out.push_back(l.from_node);
    out.push_back(l.from_socket);
    out.push_back(l.to_node);
    out.push_back(l.to_socket);
  }
}

// Executes one script; returns the flattened result. std::invalid_argument from the code under test propagates.
inline Vec RunScript(const Vec& ops) {
  ne::EditorSession s;
  Vec out;
  std::size_t i = 0;
  auto arg = [&](std::size_t k) { return ops.at(i + 1 + k); };
  while (i < ops.size()) {
    const int code = AsInt(ops[i]);
    std::size_t used = 1;
    switch (code) {
      case 1: out.push_back(s.AddNode(AsInt(arg(0)), arg(1), arg(2))); used = 4; break;
      case 2: out.push_back(s.AddZone(AsInt(arg(0)), arg(1), arg(2))); used = 4; break;
      case 3: out.push_back(s.AddLink(AsInt(arg(0)), AsInt(arg(1)), AsInt(arg(2)), AsInt(arg(3))) ? 1.0 : 0.0); used = 5; break;
      case 4: out.push_back(s.DeleteSelected() ? 1.0 : 0.0); break;
      case 5: out.push_back(s.DuplicateSelected(arg(0), arg(1))); used = 3; break;
      case 6: out.push_back(s.ToggleFlag(static_cast<ne::NodeFlag>(AsInt(arg(0)))) ? 1.0 : 0.0); used = 2; break;
      case 7: out.push_back(s.Select(AsInt(arg(0)), static_cast<ne::SelectMode>(AsInt(arg(1)))) ? 1.0 : 0.0); used = 3; break;
      case 8: out.push_back(s.SelectAll(static_cast<ne::SelectAllAction>(AsInt(arg(0)))) ? 1.0 : 0.0); used = 2; break;
      case 9: out.push_back(s.AddItem(AsInt(arg(0)), AsInt(arg(1))) ? 1.0 : 0.0); used = 3; break;
      case 10: out.push_back(s.MoveItem(AsInt(arg(0)), AsInt(arg(1)), AsInt(arg(2)), AsInt(arg(3))) ? 1.0 : 0.0); used = 5; break;
      case 11: out.push_back(s.RemoveItem(AsInt(arg(0)), AsInt(arg(1)), AsInt(arg(2))) ? 1.0 : 0.0); used = 4; break;
      case 12: out.push_back(s.Undo() ? 1.0 : 0.0); break;
      case 13: Dump(s.Doc(), out); break;
      case 14: out.push_back(static_cast<double>(s.UndoDepth())); break;
      default: throw std::logic_error("unknown opcode in a table");
    }
    i += used;
  }
  return out;
}

inline void CheckGroup(const char* row, const std::vector<Case>& cases, int group) {
  int seen = 0;
  for (const Case& c : cases) {
    if (c.group != group) continue;
    ++seen;
    if (c.refuse) {
      bool refused = false, other = false;
      try {
        RunScript(c.ops);
      } catch (const std::invalid_argument&) {
        refused = true;
      } catch (...) {
        other = true;
      }
      const std::string name = famh::Where(row, c.label, other ? "refused with an exception of another kind" : "invalid input refused");
      d8test::Check(refused && !other, name.c_str());
      continue;
    }
    Vec got;
    std::string bad;
    try {
      got = RunScript(c.ops);
    } catch (const std::exception& e) {
      bad = std::string(": threw ") + e.what();
    }
    if (bad.empty() && got.size() != c.want.size()) bad = ": result has " + std::to_string(got.size()) + " numbers, want " + std::to_string(c.want.size());
    for (std::size_t i = 0; bad.empty() && i < got.size(); ++i) {
      if (got[i] != c.want[i]) {
        char buf[200];
        std::snprintf(buf, sizeof buf, ": number %zu is %.17g, want %.17g", i, got[i], c.want[i]);
        bad = buf;
      }
    }
    const std::string name = famh::Where(row, c.label, "matches the oracle") + bad;
    d8test::Check(bad.empty(), name.c_str());
  }
  const std::string name = std::string(row) + " group " + std::to_string(group) + " has cases";
  d8test::Check(seen > 0, name.c_str());
}

}  // namespace fam_nodeeditorstate
