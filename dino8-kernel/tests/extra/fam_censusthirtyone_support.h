// Shared checks of the censusthirtyone family (lane census31: editor operator rows): one function per kind of clause, each looping over the cases of one Register
// row's clause.  Expected documents are in data/fam_censusthirtyone_data.h (written by the Python oracle in tools/xo/family_harness/gen_censusthirtyone.py); nothing
// here computes an expectation from the code under test.  A case with an empty `want` expects the call to be refused with the message `msg`.
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/editor_operators.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusthirtyone {

namespace eo = dino8::kernel::editoroperators;

struct Arg {
  const char* key;
  const char* value;
};
struct Case {
  const char* label;
  const char* op;
  std::vector<Arg> args;
  const char* in;    // document before, in the saved text format
  const char* want;  // document after; empty when the call must be refused
  const char* msg;   // refusal message; empty when the call must succeed
};
struct RoundTrip {
  const char* label;
  const char* good;
  const char* bad;
  const char* msg;
};

inline eo::Call CallOf(const Case& c) {
  eo::Call call;
  call.id = c.op;
  for (const Arg& a : c.args) call.args[a.key] = a.value;
  return call;
}

inline eo::Document Parse(const char* row, const char* label, const char* text) {
  eo::Document d;
  const eo::Status st = eo::Load(text, &d);
  d8test::Check(st.ok, famh::Where(row, label, ("the table document loads: " + st.message).c_str()).c_str());
  return d;
}

// c1: the operator is in the table exactly once and acts on its collection; an unknown id is refused without a change.
inline void RunRegistered(const char* row, const char* clause, const char* op, const char* collection) {
  int n = 0;
  for (const eo::OperatorSpec& s : eo::Operators())
    if (std::string(s.id) == op) ++n;
  d8test::Check(n == 1, famh::Where(row, op, (std::string(clause) + " the operator id is in the table exactly once").c_str()).c_str());
  const eo::OperatorSpec* spec = eo::FindOperator(op);
  d8test::Check(spec != nullptr, famh::Where(row, op, (std::string(clause) + " the operator is found").c_str()).c_str());
  if (spec) famh::CheckBytes(row, op, (std::string(clause) + " the collection it acts on").c_str(), spec->collection, collection);
  eo::Session s{eo::Document{}};
  const eo::Status st = s.Run({std::string(op) + "_missing", {}});
  famh::CheckBytes(row, op, (std::string(clause) + " an unknown id is refused").c_str(), st.ok ? "accepted" : st.message, std::string("unknown operator ") + op + "_missing");
  d8test::Check(s.UndoSteps() == 0, famh::Where(row, op, (std::string(clause) + " the refusal leaves no undo step").c_str()).c_str());
}

// c2: every table case succeeds and gives exactly the expected document.
inline void RunEffect(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    eo::Session s(Parse(row, c.label, c.in));
    const eo::Status st = s.Run(CallOf(c));
    d8test::Check(st.ok, famh::Where(row, c.label, (std::string(clause) + " the call succeeds: " + st.message).c_str()).c_str());
    famh::CheckBytes(row, c.label, (std::string(clause) + " resulting document").c_str(), eo::Save(s.Doc()), c.want);
    d8test::Check(s.UndoSteps() == 1, famh::Where(row, c.label, (std::string(clause) + " one call is one undo step").c_str()).c_str());
  }
}

// c3: every refused case gives the exact message, leaves the document as it was and records no undo step.
inline void RunRefused(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    eo::Session s(Parse(row, c.label, c.in));
    const eo::Status st = s.Run(CallOf(c));
    d8test::Check(!st.ok, famh::Where(row, c.label, (std::string(clause) + " the call is refused").c_str()).c_str());
    famh::CheckBytes(row, c.label, (std::string(clause) + " refusal message").c_str(), st.message, c.msg);
    famh::CheckBytes(row, c.label, (std::string(clause) + " document unchanged").c_str(), eo::Save(s.Doc()), c.in);
    d8test::Check(s.UndoSteps() == 0, famh::Where(row, c.label, (std::string(clause) + " no undo step recorded").c_str()).c_str());
    d8test::Check(!s.Undo(), famh::Where(row, c.label, (std::string(clause) + " nothing to undo").c_str()).c_str());
  }
}

// c4: undo restores the document, a second undo is refused, redo re-applies, and a new call after an undo clears the redo step.
inline void RunUndoRedo(const char* row, const char* clause, const std::vector<Case>& cases) {
  for (const Case& c : cases) {
    eo::Session s(Parse(row, c.label, c.in));
    d8test::Check(!s.Redo(), famh::Where(row, c.label, (std::string(clause) + " nothing to redo at the start").c_str()).c_str());
    d8test::Check(s.Run(CallOf(c)).ok, famh::Where(row, c.label, (std::string(clause) + " the call succeeds").c_str()).c_str());
    d8test::Check(s.Undo(), famh::Where(row, c.label, (std::string(clause) + " undo is available").c_str()).c_str());
    famh::CheckBytes(row, c.label, (std::string(clause) + " document after undo").c_str(), eo::Save(s.Doc()), c.in);
    d8test::Check(!s.Undo(), famh::Where(row, c.label, (std::string(clause) + " a second undo is refused").c_str()).c_str());
    d8test::Check(s.Redo(), famh::Where(row, c.label, (std::string(clause) + " redo is available").c_str()).c_str());
    famh::CheckBytes(row, c.label, (std::string(clause) + " document after redo").c_str(), eo::Save(s.Doc()), c.want);
    d8test::Check(!s.Redo(), famh::Where(row, c.label, (std::string(clause) + " a second redo is refused").c_str()).c_str());
    d8test::Check(s.UndoSteps() == 1, famh::Where(row, c.label, (std::string(clause) + " redo restores the undo step").c_str()).c_str());
    d8test::Check(s.Undo() && s.Run(CallOf(c)).ok && !s.Redo(), famh::Where(row, c.label, (std::string(clause) + " a new call after an undo clears the redo step").c_str()).c_str());
    famh::CheckBytes(row, c.label, (std::string(clause) + " document after the repeated call").c_str(), eo::Save(s.Doc()), c.want);
  }
}

// c5: a document written by Save loads and saves back unchanged; the damaged text is refused with the exact message.
inline void RunRoundTrip(const char* row, const char* clause, const RoundTrip& r) {
  eo::Document d;
  const eo::Status ok = eo::Load(r.good, &d);
  d8test::Check(ok.ok, famh::Where(row, r.label, (std::string(clause) + " the document loads").c_str()).c_str());
  famh::CheckBytes(row, r.label, (std::string(clause) + " save after load").c_str(), eo::Save(d), r.good);
  eo::Document untouched;
  untouched.settings["marker"] = "kept";
  eo::Document target = untouched;
  const eo::Status bad = eo::Load(r.bad, &target);
  d8test::Check(!bad.ok, famh::Where(row, r.label, (std::string(clause) + " the damaged text is refused").c_str()).c_str());
  famh::CheckBytes(row, r.label, (std::string(clause) + " refusal message").c_str(), bad.message, r.msg);
  d8test::Check(target.settings == untouched.settings && target.collections.empty(), famh::Where(row, r.label, (std::string(clause) + " a refused load leaves the target alone").c_str()).c_str());
}

}  // namespace fam_censusthirtyone
