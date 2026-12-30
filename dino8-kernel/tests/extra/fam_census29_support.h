// Shared checks of the CENSUS29 rows (one function per clause), reading the oracle table data/fam_census29_data.h.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

#include "data/fam_census29_data.h"
#include "dino8/kernel/blender_props29.h"
#include "test_registry.h"

namespace fam_censustwentynine {
namespace bp = dino8::kernel::blenderprops29;

inline void Report(const RowCase& r, const std::string& label, bool ok, const std::string& why = std::string()) {
  const std::string what = std::string(r.id) + " " + r.name + ": " + label + (ok ? "" : " - " + why);
  d8test::Check(ok, what.c_str());
}
inline bool Has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
inline std::string Shown(const std::string& s) {
  std::string out = "[";
  for (char c : s) {
    char b[8];
    if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) >= 0x7f) std::snprintf(b, sizeof b, "\\x%02x", static_cast<unsigned>(static_cast<unsigned char>(c)));
    else std::snprintf(b, sizeof b, "%c", c);
    out += b;
  }
  return out + "]";
}

// Clause 1: the property is declared with its default, and setting the default records nothing.
inline void CheckDefault(const RowCase& r) {
  bp::Registry reg;
  Report(r, "declared", reg.Has(r.name), "not declared");
  Report(r, "same position in the table", bp::Spec()[static_cast<std::size_t>(r.spec)].name == r.name, "table order differs");
  Report(r, "default value", reg.Get(r.name) == r.def, "got " + Shown(reg.Get(r.name)) + " want " + Shown(r.def));
  const bp::SetResult res = reg.Set(r.name, r.def);
  Report(r, "the default is accepted", res.ok, res.message);
  Report(r, "setting the default is not an undo step", reg.UndoDepth() == 0, "depth " + std::to_string(reg.UndoDepth()));
  bool threw = false;
  try {
    reg.Get(r.name + "_x");
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  Report(r, "an undeclared name is unknown", threw && !reg.Has(r.name + "_x"), "no refusal");
}

// Runs every probe in order on one registry; the check receives the probe, the result and the registry after it.
template <class Fn>
inline void RunProbes(const RowCase& r, Fn&& fn) {
  bp::Registry reg;
  for (const Probe& p : r.probes) {
    const std::string before = reg.Get(r.name);
    const std::size_t depth0 = reg.UndoDepth();
    const bp::SetResult res = reg.Set(r.name, p.text);
    fn(p, res, reg, before, depth0);
  }
}

// Clause 2: every accepted probe is accepted, stored in its normalised form and adds one undo step exactly when it changes the value.
inline void CheckAccepted(const RowCase& r) {
  int accepted = 0;
  RunProbes(r, [&](const Probe& p, const bp::SetResult& res, const bp::Registry& reg, const std::string& before, std::size_t depth0) {
    if (!p.ok) return;
    ++accepted;
    const std::string lab = "accept " + Shown(p.text);
    Report(r, lab, res.ok && res.message.empty(), res.message);
    Report(r, lab + " stored as", reg.Get(r.name) == p.after, "got " + Shown(reg.Get(r.name)) + " want " + Shown(p.after));
    Report(r, lab + " steps", static_cast<int>(reg.UndoDepth()) == p.depth && reg.UndoDepth() == depth0 + (before == p.after ? 0 : 1), "depth " + std::to_string(reg.UndoDepth()));
  });
  Report(r, "at least two accepted probes", accepted >= 2, "only " + std::to_string(accepted));
}

// Clause 3: every refused probe is refused with a message that names the property and the reason; the value and the history are unchanged.
inline void CheckRefused(const RowCase& r) {
  int refused = 0;
  RunProbes(r, [&](const Probe& p, const bp::SetResult& res, const bp::Registry& reg, const std::string& before, std::size_t depth0) {
    if (p.ok) return;
    ++refused;
    const std::string lab = "refuse " + Shown(p.text);
    Report(r, lab, !res.ok, "accepted");
    Report(r, lab + " names the property", Has(res.message, r.name), res.message);
    Report(r, lab + " names the reason", Has(res.message, p.keyword), res.message + " lacks " + p.keyword);
    Report(r, lab + " leaves the value", reg.Get(r.name) == before && reg.Get(r.name) == p.after, "changed to " + Shown(reg.Get(r.name)));
    Report(r, lab + " leaves the history", reg.UndoDepth() == depth0 && static_cast<int>(reg.UndoDepth()) == p.depth && reg.RedoDepth() == 0, "history changed");
  });
  bp::Registry reg;
  const bp::SetResult res = reg.Set(r.name + "_x", r.def);
  Report(r, "an undeclared name is refused", !res.ok && Has(res.message, "unknown property"), res.message);
}

inline std::vector<std::string> Lines(const std::string& text) {
  std::vector<std::string> out;
  std::size_t pos = 0;
  while (pos < text.size()) {
    std::size_t e = text.find('\n', pos);
    if (e == std::string::npos) e = text.size();
    out.push_back(text.substr(pos, e - pos));
    pos = e + 1;
  }
  return out;
}
inline std::string Join(const std::vector<std::string>& lines) {
  std::string out;
  for (const std::string& l : lines) out += l + "\n";
  return out;
}

// Clause 4: one undo step per changing set; undo restores the earlier value, redo applies it again, a set to the same value records nothing, a new change ends the redo chain.
inline void CheckUndoRedo(const RowCase& r) {
  bp::Registry reg;
  for (const Probe& p : r.probes) reg.Set(r.name, p.text);
  const std::size_t steps = r.history.size() - 1;
  Report(r, "one step per change", reg.UndoDepth() == steps && reg.RedoDepth() == 0, "depth " + std::to_string(reg.UndoDepth()) + " want " + std::to_string(steps));
  Report(r, "the last accepted value is held", reg.Get(r.name) == r.history.back(), reg.Get(r.name));
  reg.Set(r.name, r.history.back());
  Report(r, "setting the held value records nothing", reg.UndoDepth() == steps, "depth " + std::to_string(reg.UndoDepth()));
  for (std::size_t k = steps; k > 0; --k) {
    const bool ok = reg.Undo();
    Report(r, "undo " + std::to_string(k), ok && reg.Get(r.name) == r.history[k - 1] && reg.UndoDepth() == k - 1 && reg.RedoDepth() == steps - k + 1, "value " + Shown(reg.Get(r.name)));
  }
  Report(r, "nothing left to undo", !reg.Undo() && reg.Get(r.name) == r.def, "undo went on");
  for (std::size_t k = 1; k <= steps; ++k) {
    const bool ok = reg.Redo();
    Report(r, "redo " + std::to_string(k), ok && reg.Get(r.name) == r.history[k] && reg.UndoDepth() == k && reg.RedoDepth() == steps - k, "value " + Shown(reg.Get(r.name)));
  }
  Report(r, "nothing left to redo", !reg.Redo() && reg.Get(r.name) == r.history.back(), "redo went on");
  reg.Undo();
  const bool again = reg.Set(r.name, r.history.back()).ok;
  Report(r, "a new change ends the redo chain", again && reg.RedoDepth() == 0 && !reg.Redo() && reg.UndoDepth() == steps && reg.Get(r.name) == r.history.back(), "redo chain kept");
  reg.Undo();
  std::vector<std::string> expect = Lines(kDefaultText);
  expect[static_cast<std::size_t>(r.spec)] = r.name + "=" + r.history[steps - 1];
  Report(r, "an undo moves this property only", reg.Get(r.name) == r.history[steps - 1] && reg.ToText() == Join(expect), "other values moved");
}

// Clause 5: the whole registry is saved as one name=value line per property; the text loads back to the same values; a text with a bad line is refused as a whole and leaves the registry
// as it was; a property that the text does not name gets its default.
inline void CheckSaveLoad(const RowCase& r) {
  const std::vector<std::string> defLines = Lines(kDefaultText);
  Report(r, "default text", bp::Registry().ToText() == kDefaultText, "the saved defaults differ from the oracle text");
  bp::Registry reg;
  for (const Probe& p : r.probes) reg.Set(r.name, p.text);
  std::vector<std::string> want = defLines;
  want[static_cast<std::size_t>(r.spec)] = r.savedLine;
  const std::string saved = reg.ToText();
  Report(r, "saved text", saved == Join(want), "a saved line differs from the oracle");
  bp::Registry back;
  const bp::SetResult res = bp::Registry::FromText(saved, back);
  Report(r, "reload", res.ok && back.ToText() == saved && back.Get(r.name) == r.history.back() && back.UndoDepth() == 0 && back.RedoDepth() == 0, res.message);
  for (const LoadCase& c : r.loads) {
    std::vector<std::string> doc = defLines;
    if (c.mode == 0) doc[static_cast<std::size_t>(r.spec)] = c.line;
    if (c.mode == 1) doc.erase(doc.begin() + r.spec);
    if (c.mode == 2 || c.mode == 6) doc.push_back(c.line);
    if (c.mode == 3 || c.mode == 4) {
      if (c.mode == 4) doc[static_cast<std::size_t>(r.spec)] = c.line;
      doc.insert(doc.begin(), "");
    }
    if (c.mode == 5) doc[static_cast<std::size_t>(r.spec)] = c.line;
    bp::Registry x;
    for (const Probe& p : r.probes) x.Set(r.name, p.text);
    const std::string before = x.ToText();
    const std::size_t depth = x.UndoDepth();
    std::string docText = Join(doc);
    if (c.mode == 5 || c.mode == 6) docText.pop_back();
    const bp::SetResult lr = bp::Registry::FromText(docText, x);
    const std::string lab = "load mode " + std::to_string(c.mode) + " " + Shown(c.line);
    if (c.ok) {
      Report(r, lab, lr.ok && x.Get(r.name) == c.value && x.UndoDepth() == 0 && x.RedoDepth() == 0, lr.message);
      std::vector<std::string> expect = defLines;
      expect[static_cast<std::size_t>(r.spec)] = r.name + "=" + c.value;
      Report(r, lab + " other values", x.ToText() == Join(expect), "other properties are not at their defaults");
    } else {
      Report(r, lab + " refused", !lr.ok, "accepted");
      Report(r, lab + " names the line", lr.message.rfind("line " + std::to_string(c.number) + ": ", 0) == 0, lr.message);
      Report(r, lab + " names the reason", Has(lr.message, c.keyword), lr.message + " lacks " + c.keyword);
      Report(r, lab + " leaves the registry", x.ToText() == before && x.UndoDepth() == depth, "registry changed");
    }
  }
}

inline bool Near(double got, double want, double tol) {
  if (std::isnan(got) || std::isinf(got)) return false;
  return std::fabs(got - want) <= tol * std::max(1.0, std::fabs(want));
}
inline std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}

// Clause 6 (unit rows): the unit choices of the property are exactly the units of the quantity, converting between any two follows the closed form, and an unknown unit is refused.
inline void CheckConversions(const RowCase& r) {
  const std::string q = r.quantity;
  const bp::PropSpec& sp = bp::Spec()[static_cast<std::size_t>(r.spec)];
  int units = 0;
  for (const bp::UnitDef& u : bp::Units())
    if (q == u.quantity) {
      ++units;
      bool listed = false;
      for (const std::string& c : sp.choices) listed = listed || c == u.unit;
      Report(r, std::string("unit ") + u.unit + " is a choice", listed, "missing");
    }
  Report(r, "same number of units as choices", static_cast<std::size_t>(units) == sp.choices.size(), std::to_string(units));
  for (const ConvCase& c : r.conv) {
    const double got = bp::ConvertUnit(q, c.from, c.to, c.value);
    Report(r, std::string(c.from) + " to " + c.to + " of " + Num(c.value), Near(got, c.want, 1e-12), "got " + Num(got) + " want " + Num(c.want));
  }
  const std::string first = sp.choices[0];
  for (int k = 0; k < 2; ++k) {
    bool threw = false;
    try {
      bp::ConvertUnit(q, k == 0 ? "bogus" : first, k == 0 ? first : "bogus", 1.0);
    } catch (const std::invalid_argument&) {
      threw = true;
    }
    Report(r, k == 0 ? "unknown source unit refused" : "unknown target unit refused", threw, "no refusal");
  }
  bool threw = false;
  try {
    bp::ConvertUnit("no_quantity", first, first, 1.0);
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  Report(r, "unknown quantity refused", threw, "no refusal");
}

// Clause 6 (unit scale row): the length in metres of a stored value is value x scale x the factor of the length unit.
inline void CheckScale(const RowCase& r) {
  for (const ScaleCase& c : r.scale) {
    const double got = bp::LengthInMetres(c.value, c.scale, c.unit);
    Report(r, std::string(c.unit) + " of " + Num(c.value) + " at scale " + Num(c.scale), Near(got, c.want, 1e-12), "got " + Num(got) + " want " + Num(c.want));
  }
  bool threw = false;
  try {
    bp::LengthInMetres(1.0, 1.0, "bogus");
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  Report(r, "unknown unit refused", threw, "no refusal");
}

}  // namespace fam_censustwentynine
