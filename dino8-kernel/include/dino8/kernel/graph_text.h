#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

namespace dino8::kernel {

// Node graphs as a stable, deterministically ordered text, with a semantic diff and a three-way merge, so that graphs can live in ordinary version control.
//
// A graph document: nodes with a unique id (any non-empty text without a NUL byte or the byte 0x1f), a type (non-empty) and properties (key -> value, any text; keys non-empty, without the byte 0x1f, and unique
// within a node), and wires (from node, from port, to node, to port; ports are whole numbers from 0 to 1,000,000). A valid document has a node at both ends of every wire, at
// most one wire into any input (to node, to port), no wire from a node to itself and no cycle.
struct GraphDocNode {
  std::string type;
  std::map<std::string, std::string> props;
  bool operator==(const GraphDocNode& o) const { return type == o.type && props == o.props; }
};

struct GraphDocWire {
  std::string from;
  int from_port = 0;
  std::string to;
  int to_port = 0;
  bool operator<(const GraphDocWire& o) const {
    if (from != o.from) return from < o.from;
    if (from_port != o.from_port) return from_port < o.from_port;
    if (to != o.to) return to < o.to;
    return to_port < o.to_port;
  }
  bool operator==(const GraphDocWire& o) const { return from == o.from && from_port == o.from_port && to == o.to && to_port == o.to_port; }
};

struct GraphDoc {
  std::map<std::string, GraphDocNode> nodes;
  std::set<GraphDocWire> wires;
  bool operator==(const GraphDoc& o) const { return nodes == o.nodes && wires == o.wires; }
};

// False with a message for the first thing that makes a document invalid (see above).
bool ValidateGraphDoc(const GraphDoc& doc, std::string* error = nullptr);

// The text form. Lines end with "\n". Line 1 is "dino8-graph 1". Then, for each node in order of id (byte-wise): one line
//   node "<id>" "<type>"
// followed by one line per property in order of key
//   prop "<id>" "<key>" "<value>"
// and finally one line per wire in order of (from, from port, to, to port):
//   wire "<from>" <from port> "<to>" <to port>
// Text in quotes escapes the backslash as \\, the double quote as \", line feed \n, carriage return \r, tab \t and every other byte below 0x20 or equal to 0x7f as
// \xHH (two lower-case hex digits); all other bytes, UTF-8 included, are copied. The same document always gives the same bytes, and a change to one node, property or
// wire changes only the lines of that node, property or wire. Fails (out untouched) for an invalid document.
bool GraphDocToText(const GraphDoc& doc, std::string& out, std::string* error = nullptr);

// Reads the text form. Lines may come in any order as long as a node line precedes its property lines; blank lines are not allowed. Fails (doc untouched, message with
// the line number) for a wrong first line, an unknown line kind, a bad quote or escape, text after the end of a line's fields, a number that is not a whole number >= 0, a
// repeated node, property or wire, a property of a node not yet declared, or a document that is not valid.
bool GraphDocFromText(const std::string& text, GraphDoc& doc, std::string* error = nullptr);

// The semantic difference between two documents, one line per change, sorted (nodes by id, then properties by id and key, then wires), never more than the changes:
//   "+ node <id> <type>"                    a node only in b (its properties and nothing else of it are listed; the line says how many: "(<n> properties)")
//   "- node <id> <type>"                    a node only in a
//   "~ type <id>: <old> -> <new>"           a node whose type changed
//   "+ prop <id>.<key> = <value>"           a property that b has and a has not, on a node both have
//   "- prop <id>.<key> = <value>"           a property only a has, on a node both have
//   "~ prop <id>.<key>: <old> -> <new>"     a property whose value changed
//   "+ wire <from>.<port> -> <to>.<port>"   a wire only in b
//   "- wire <from>.<port> -> <to>.<port>"   a wire only in a
// Values and ids appear as the escaped text used in the file form (without quotes) .
std::vector<std::string> DiffGraphDocs(const GraphDoc& a, const GraphDoc& b);

// Three-way merge of two edited versions (`mine`, `theirs`) of `base`. Every node's existence and type, every property and every wire is one record; per record,
// with b, m, t its state in base, mine and theirs (absent counts as a state): m == t takes m; m == b takes t; t == b takes m; otherwise it is a conflict, for which
// `mine` is taken in `merged` and a conflict is listed. After the records are put together, a property of a node that is not in the result, and a wire with an end that
// is not in the result, are dropped and listed as conflicts; a second wire into one input, a wire from a node to itself and a cycle are listed as conflicts (the wires
// stay in `merged`). `conflicts` is empty exactly when `merged` is a valid document that contains every change of both sides. Each conflict is one line of text that begins
// with the record: "node <id>", "prop <id>.<key>" or "wire <from>.<port> -> <to>.<port>" (escaped as in DiffGraphDocs), then ": " and the reason.
struct GraphMergeResult {
  GraphDoc merged;
  std::vector<std::string> conflicts;
};
GraphMergeResult MergeGraphDocs(const GraphDoc& base, const GraphDoc& mine, const GraphDoc& theirs);

}  // namespace dino8::kernel
