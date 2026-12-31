// Shared checks of the census54 family: one function per clause group of one Register row. Expected values are in
// data/fam_censusfiftyfour_data.h (written by the Python model); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <string>

#include "dino8/kernel/document_commands.h"
#include "dino8/kernel/transform_stack.h"
#include "data/fam_censusfiftyfour_data.h"
#include "fam_censusfiftyfour_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusfiftyfour {

namespace dc = dino8::kernel::doccmd;
namespace xs = dino8::kernel::xformstack;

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
    dc::Document doc;
    int si = 0;
    for (const DocStep& s : c) {
      const std::string label = "case " + std::to_string(ci) + " step " + std::to_string(si) + " '" + s.cmd + "'";
      const std::string before = doc.Dump();
      const dc::Reply rep = doc.Run(s.cmd);
      if (clause == 1 && s.ok) {
        Ck(rep.ok, row, label, "is accepted");
        Ck(rep.message == s.msg, row, label, "answers the model's message");
        Ck(doc.Dump() == k_texts[static_cast<size_t>(s.dump)], row, label, "leaves the document text the model gives");
      }
      if (clause == 2 && !s.ok) {
        Ck(!rep.ok, row, label, "is refused");
        Ck(rep.message == s.msg, row, label, "is refused with the model's message");
        Ck(doc.Dump() == before && before == k_texts[static_cast<size_t>(s.prev)], row, label, "leaves the document text as it was");
      }
      if (clause == 3) {
        Ck(doc.UndoDepth() == static_cast<size_t>(s.undo), row, label, "undo depth equals the model's");
        Ck(doc.RedoDepth() == static_cast<size_t>(s.redo), row, label, "redo depth equals the model's");
        if (!s.ok) {
          Ck(doc.UndoDepth() == static_cast<size_t>(s.prev_undo) && doc.RedoDepth() == static_cast<size_t>(s.prev_redo), row, label, "a refusal leaves both depths as they were");
        } else if (s.rec) {
          dc::Document probe = doc;
          Ck(probe.Run("undo").ok && probe.Dump() == k_texts[static_cast<size_t>(s.uprev)], row, label, "one undo restores the text from before the call (the clipboard is kept)");
          Ck(probe.UndoDepth() == static_cast<size_t>(s.prev_undo) && probe.RedoDepth() == 1, row, label, "one undo moves the step to the redo list");
          Ck(probe.Run("redo").ok && probe.Dump() == k_texts[static_cast<size_t>(s.dump)], row, label, "one redo restores the text from after the call");
        }
      }
      ++si;
    }
    ++ci;
  }
}

inline const GdlRow& GdlRowFor(const char* row) {
  for (const GdlRow& r : k_gdl_rows)
    if (std::string(r.row) == row) return r;
  d8test::Check(false, (std::string(row) + " has script cases").c_str());
  return k_gdl_rows.front();
}

inline bool Near(double got, double want) { return std::fabs(got - want) <= 1e-9 * (1.0 + std::fabs(want)); }

inline void CheckGdl(const char* row, int clause) {
  const GdlRow& r = GdlRowFor(row);
  int ci = 0;
  for (const GdlCase& c : r.cases) {
    xs::TransformStack st;
    int si = 0;
    for (const GdlStep& s : c.steps) {
      const std::string label = "case " + std::to_string(ci) + " line " + std::to_string(si) + " '" + s.cmd + "'";
      const size_t n_before = st.Count();
      const xs::Reply rep = st.Run(s.cmd);
      if (clause == 1) Ck(rep.ok == s.ok, row, label, "accepted exactly when the model accepts it");
      if (clause == 2 && !s.ok) {
        Ck(rep.message == s.msg, row, label, "is refused with the model's message");
        Ck(st.Count() == n_before, row, label, "leaves the step count as it was");
      }
      if (clause == 2 && s.ok && std::string(s.cmd).compare(0, 3, "ntr") == 0) Ck(rep.message == s.msg, row, label, "answers the model's count");
      if (clause == 3) Ck(st.Count() == static_cast<size_t>(s.count), row, label, "active step count equals the model's");
      ++si;
    }
    if (clause == 1) {
      const double in[3][3] = {{0.0, 0.0, 0.0}, {1.0, 2.0, 3.0}, {-4.5, 0.25, 7.0}};
      for (int i = 0; i < 3; ++i) {
        double out[3];
        st.Apply(in[i], out);
        const Probe& w = c.images[static_cast<size_t>(i)];
        const std::string label = "case " + std::to_string(ci) + " probe " + std::to_string(i);
        Ck(Near(out[0], w.x), row, label, "x of the image equals the model's");
        Ck(Near(out[1], w.y), row, label, "y of the image equals the model's");
        Ck(Near(out[2], w.z), row, label, "z of the image equals the model's");
      }
    }
    ++ci;
  }
}

}  // namespace fam_censusfiftyfour
