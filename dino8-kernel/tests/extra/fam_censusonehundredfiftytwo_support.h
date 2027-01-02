// Shared checks of the census152 family: one function per clause group of one Register row. Expected values are in
// data/fam_censusonehundredfiftytwo_data.h (written by the Python model); nothing here computes an expectation from the code under test.
#pragma once

#include <string>

#include "dino8/kernel/draft_session_commands.h"
#include "data/fam_censusonehundredfiftytwo_data.h"
#include "fam_censusonehundredfiftytwo_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusonehundredfiftytwo {

namespace ge = dino8::kernel::draftsession;

inline void Ck(bool ok, const char* row, const std::string& label, const std::string& what) { d8test::Check(ok, famh::Where(row, label.c_str(), what.c_str()).c_str()); }

inline const DocRow& DocRowFor(const char* row) {
  for (const DocRow& r : k_doc_rows)
    if (std::string(r.row) == row) return r;
  d8test::Check(false, (std::string(row) + " has document cases").c_str());
  return k_doc_rows.front();
}

// clause 1: accepted calls and the document text after them; clause 2: refusals; clause 3: depths and the undo and redo round trip.
inline void CheckDoc(const char* row, int clause) {
  const DocRow& r = DocRowFor(row);
  int ci = 0;
  for (const DocCase& c : r.cases) {
    ge::Session doc;
    int si = 0;
    for (const DocStep& s : c) {
      const std::string line(s.cmd, static_cast<size_t>(s.len));
      const std::string label = "case " + std::to_string(ci) + " step " + std::to_string(si) + " (" + std::to_string(line.size()) + " bytes) '" + line + "'";
      const std::string before = doc.Dump();
      const ge::Reply rep = doc.Run(line);
      if (clause == 1 && s.ok) {
        Ck(rep.ok, row, label, "is accepted");
        Ck(rep.message == std::string(s.msg, static_cast<size_t>(s.mlen)), row, label, "answers the model's message");
        Ck(doc.Dump() == k_texts[static_cast<size_t>(s.dump)], row, label, "leaves the document text the model gives");
      }
      if (clause == 2 && !s.ok) {
        Ck(!rep.ok, row, label, "is refused");
        Ck(rep.message == std::string(s.msg, static_cast<size_t>(s.mlen)), row, label, "is refused with the model's message");
        Ck(doc.Dump() == before && before == k_texts[static_cast<size_t>(s.prev)], row, label, "leaves the document text as it was");
      }
      if (clause == 3) {
        Ck(doc.UndoDepth() == static_cast<size_t>(s.undo), row, label, "undo depth equals the model's");
        Ck(doc.RedoDepth() == static_cast<size_t>(s.redo), row, label, "redo depth equals the model's");
        if (!s.ok) {
          Ck(doc.UndoDepth() == static_cast<size_t>(s.prev_undo) && doc.RedoDepth() == static_cast<size_t>(s.prev_redo), row, label, "a refusal leaves both depths as they were");
        } else if (s.rec) {
          ge::Session probe = doc;
          Ck(probe.Run("undo").ok && probe.Dump() == k_texts[static_cast<size_t>(s.uprev)], row, label, "one undo restores the document text from before the call");
          Ck(probe.UndoDepth() == static_cast<size_t>(s.prev_undo) && probe.RedoDepth() == 1, row, label, "one undo moves the step to the redo list");
          Ck(probe.Run("redo").ok && probe.Dump() == k_texts[static_cast<size_t>(s.dump)], row, label, "one redo restores the document text from after the call");
        } else if (s.ok && !s.rec) {
          Ck(doc.UndoDepth() == static_cast<size_t>(s.prev_undo) || line == "u" || line == "undo" || line == "redo", row, label, "a call that is not an undo step leaves the undo depth as it was");
        }
      }
      ++si;
    }
    ++ci;
  }
}

}  // namespace fam_censusonehundredfiftytwo
