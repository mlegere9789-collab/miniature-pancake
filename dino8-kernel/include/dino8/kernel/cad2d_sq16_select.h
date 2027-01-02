#pragma once

// SQ16 drafting: building a selection set from objects by type and property filter (header only, namespace dino8::kernel::cad2d::sq16).
// The filter names an object type (or any) and, optionally, one property with an operator (equals, not equal, greater than, less than, wildcard match) and a value. It is applied to the whole drawing or
// to the current selection; the matches are included in the new set or, the other way round, excluded from it (the new set is then everything else that was looked at); the new set replaces the current
// selection or is appended to it.
// Reading used: text is compared without regard to case (names of layers and types are not case sensitive); numbers are equal when they differ by at most 1e-9; an object without the named property
// does not match; the result is in drawing order.

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_text.h"

namespace dino8::kernel::cad2d::sq16 {

struct PropValue {
  bool text = false;
  double n = 0;
  std::string s;
  static PropValue Num(double v) { PropValue p; p.n = v; return p; }
  static PropValue Text(const std::string& v) { PropValue p; p.text = true; p.s = v; return p; }
};
struct QObject {
  int id = 0;
  std::string type;                      // "CIRCLE", "LINE", "TEXT", ...
  std::map<std::string, PropValue> props;  // property names in upper case
};
enum class QOp { All, Equals, NotEqual, Greater, Less, Wildcard };
struct QFilter {
  std::string type;   // empty: any type
  std::string prop;   // the property (any case); ignored for QOp::All
  QOp op = QOp::All;
  PropValue value;
};
struct QOptions {
  bool apply_to_selection = false;  // look at the current selection only, not the whole drawing
  bool exclude = false;             // the new set holds what does NOT match
  bool append = false;              // keep the current selection and add the new set to it
};

namespace qdetail {
inline std::string Up(std::string s) {
  for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}
inline bool Matches(const QObject& o, const QFilter& f) {
  if (!f.type.empty() && Up(f.type) != Up(o.type)) return false;
  if (f.op == QOp::All) return true;
  const auto it = o.props.find(Up(f.prop));
  if (it == o.props.end()) return false;
  const PropValue& p = it->second;
  if (p.text != f.value.text) return false;
  switch (f.op) {
    case QOp::Equals: return p.text ? Up(p.s) == Up(f.value.s) : std::fabs(p.n - f.value.n) <= 1e-9;
    case QOp::NotEqual: return p.text ? Up(p.s) != Up(f.value.s) : std::fabs(p.n - f.value.n) > 1e-9;
    case QOp::Greater: return p.n > f.value.n;
    case QOp::Less: return p.n < f.value.n;
    case QOp::Wildcard: return WildMatch(p.s, f.value.s);
    default: return false;
  }
}
}  // namespace qdetail

// The new selection (ids in drawing order). Refused, `out` left alone, when Greater or Less is given a text value or Wildcard a number.
inline bool QuickSelect(const std::vector<QObject>& drawing, const std::vector<int>& current, const QFilter& f, const QOptions& opt, std::vector<int>& out) {
  if ((f.op == QOp::Greater || f.op == QOp::Less) && f.value.text) return false;
  if (f.op == QOp::Wildcard && !f.value.text) return false;
  const std::set<int> cur(current.begin(), current.end());
  std::vector<int> result;
  for (const QObject& o : drawing) {
    const bool looked_at = !opt.apply_to_selection || cur.count(o.id) > 0;
    const bool in_new = looked_at && (qdetail::Matches(o, f) != opt.exclude);
    if (in_new || (opt.append && cur.count(o.id) > 0)) result.push_back(o.id);
  }
  out = result;
  return true;
}

}  // namespace dino8::kernel::cad2d::sq16
