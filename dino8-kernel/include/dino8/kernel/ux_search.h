#pragma once

// Interface search and event routing as pure logic (namespace dino8::kernel::ux):
//  * EventHub: nodes that reference the document subscribe with a filter and are told only about the events that match it;
//  * ToolSearch: finding a tool of the toolbox by its name, a synonym, a task phrase or its description, and showing where it sits.

#include <set>
#include <string>
#include <vector>

namespace dino8::kernel::ux {

enum class EventKind { Created, Modified, Deleted, VisibilityChanged, Selected };

struct DocumentEvent {
  EventKind kind = EventKind::Modified;
  int object_id = 0;
  std::string layer;
  std::string type;
};

// A filter has four dimensions: event kinds, object ids, layers and object types. A dimension left empty puts no restriction on that dimension; a
// dimension with values is met when the event's value is one of them (layer and type compared exactly, letter case included). An event matches
// when every dimension is met; a filter with all four dimensions empty matches every event.
struct EventFilter {
  std::set<EventKind> kinds;
  std::set<int> object_ids;
  std::set<std::string> layers;
  std::set<std::string> types;
  bool Matches(const DocumentEvent& e) const;
};

class EventHub {
 public:
  // The node listens with this filter; a node that listens already gets the new filter instead of a second subscription (it keeps its place in the
  // order of the nodes and the count of its recomputes). False for a negative node id.
  bool Subscribe(int node, const EventFilter& filter);
  bool Unsubscribe(int node);                    // false if the node was not listening
  bool IsSubscribed(int node) const;
  size_t Count() const { return subs_.size(); }
  // An edit happened: the nodes whose filter matches, in the order they first subscribed. Each of them has to recompute once for this event (Recomputes
  // counts them); the others hear nothing.
  std::vector<int> Publish(const DocumentEvent& e);
  long long Recomputes(int node) const;          // events delivered to the node so far (0 for an unknown node)
  long long TotalRecomputes() const { return total_; }
  long long EventsPublished() const { return published_; }

 private:
  struct Sub { int node; EventFilter filter; long long recomputes = 0; };
  std::vector<Sub> subs_;
  long long total_ = 0, published_ = 0;
};

// ---------------------------------------------------------------------------------------------------------------------------------
struct ToolEntry {
  std::string name;
  std::vector<std::string> synonyms;
  std::vector<std::string> phrases;    // what the user wants to do, in words ("make a surface from curves")
  std::string description;
  std::string tab, panel;              // where the tool sits in the toolbox
};

struct ToolHit {
  std::string name;
  std::string location;   // "<tab> > <panel>"
  int field = 0;          // where it matched: 0 name, 1 synonym, 2 task phrase, 3 description
};

class ToolSearch {
 public:
  // False (unchanged) for an empty name (after trimming blanks) or a name already added (letter case ignored for ASCII).
  bool Add(const ToolEntry& e);
  size_t Count() const { return entries_.size(); }
  // The tools that match `query`, best first. The query is split at blanks into words, letter case ignored for ASCII; a field matches when every word occurs
  // in its text (the name; any one synonym; any one phrase; the description). A tool is listed once, with the best field that matches (name before synonym
  // before phrase before description). Order: by field; within the name field exact name first, then names that start with the query text, then the rest;
  // ties by name (letter case ignored), then by the order added. An empty or blank query gives no result. `limit` above 0 keeps the first `limit`.
  std::vector<ToolHit> Search(const std::string& query, size_t limit = 0) const;

 private:
  std::vector<ToolEntry> entries_;
};

}  // namespace dino8::kernel::ux
