// Shared checks of the census107 family: one function per clause group of one Register row. Expected values are in
// data/fam_censusonehundredseven_data.h (written by the Python model); nothing here computes an expectation from the code under test.
#pragma once

#include <string>

#include "dino8/kernel/stroke_layer_doc_census107.h"
#include "data/fam_censusonehundredseven_data.h"
#include "fam_censusonehundredseven_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusonehundredseven {

namespace sl = dino8::kernel::strokelayerdoc;

inline void Ck(bool ok, const char* row, const std::string& label, const std::string& what) { d8test::Check(ok, famh::Where(row, label.c_str(), what.c_str()).c_str()); }

inline const DocRow& DocRowFor(const char* row) {
  for (const DocRow& r : k_doc_rows)
    if (std::string(r.row) == row) return r;
  d8test::Check(false, (std::string(row) + " has document cases").c_str());
  return k_doc_rows.front();
}

inline sl::Reply Play(sl::Document& doc, const DocStep& s, const std::string& line) { return s.kind == 1 ? doc.Load(line) : doc.Run(line); }

// clause 1: accepted command calls and the document text after them; clause 2: refused command calls; clause 3: depths and the undo and redo round trip;
// clause 4: load steps (accepted and refused).
inline void CheckDoc(const char* row, int clause) {
  const DocRow& r = DocRowFor(row);
  int ci = 0;
  for (const DocCase& c : r.cases) {
    sl::Document doc;
    int si = 0;
    for (const DocStep& s : c) {
      const std::string line(s.cmd, static_cast<size_t>(s.len));
      const std::string label = "case " + std::to_string(ci) + " step " + std::to_string(si) + " (" + std::to_string(line.size()) + " bytes) '" + line.substr(0, 60) + "'";
      const std::string before = doc.Dump();
      const sl::Reply rep = Play(doc, s, line);
      const bool mine = (clause == 4) == (s.kind == 1);
      if (mine && clause != 3 && s.ok) {
        Ck(rep.ok, row, label, "is accepted");
        Ck(rep.message == s.msg, row, label, "answers the model's message");
        Ck(doc.Dump() == k_texts[static_cast<size_t>(s.dump)], row, label, "leaves the document text the model gives");
      }
      if (mine && clause != 3 && !s.ok) {
        Ck(!rep.ok, row, label, "is refused");
        Ck(rep.message == s.msg, row, label, "is refused with the model's message");
        Ck(doc.Dump() == before && before == k_texts[static_cast<size_t>(s.prev)], row, label, "leaves the document text as it was");
        Ck(doc.UndoDepth() == static_cast<size_t>(s.prev_undo) && doc.RedoDepth() == static_cast<size_t>(s.prev_redo), row, label, "leaves both depths as they were");
      }
      if (clause == 3) {
        Ck(doc.UndoDepth() == static_cast<size_t>(s.undo), row, label, "undo depth equals the model's");
        Ck(doc.RedoDepth() == static_cast<size_t>(s.redo), row, label, "redo depth equals the model's");
        if (!s.ok) {
          Ck(doc.UndoDepth() == static_cast<size_t>(s.prev_undo) && doc.RedoDepth() == static_cast<size_t>(s.prev_redo), row, label, "a refusal leaves both depths as they were");
        } else if (s.rec) {
          sl::Document probe = doc;
          Ck(probe.Run("undo").ok && probe.Dump() == k_texts[static_cast<size_t>(s.prev)], row, label, "one undo restores the document text from before the call");
          Ck(probe.UndoDepth() == static_cast<size_t>(s.prev_undo) && probe.RedoDepth() == 1, row, label, "one undo moves the step to the redo list");
          Ck(probe.Run("redo").ok && probe.Dump() == k_texts[static_cast<size_t>(s.dump)], row, label, "one redo restores the document text from after the call");
        } else if (s.kind == 0 && line != "undo" && line != "redo") {
          Ck(doc.UndoDepth() == static_cast<size_t>(s.prev_undo) && doc.RedoDepth() == static_cast<size_t>(s.prev_redo), row, label, "a call that is not an undo step leaves both depths as they were");
        }
      }
      ++si;
    }
    ++ci;
  }
}

// clause 5: the 256 byte values after and before the command name, on an empty document; every line is refused and nothing changes.
inline void CheckBytes(const char* row) {
  const ByteRow* br = nullptr;
  for (const ByteRow& b : k_byte_rows)
    if (std::string(b.row) == row) br = &b;
  if (br == nullptr) {
    d8test::Check(false, (std::string(row) + " has a byte table").c_str());
    return;
  }
  const std::string cmd = br->cmd;
  sl::Document doc;
  const std::string empty = doc.Dump();
  for (int b = 0; b < 256; ++b) {
    for (int side = 0; side < 2; ++side) {
      const std::string line = side == 0 ? cmd + static_cast<char>(b) : static_cast<char>(b) + cmd;
      const int code = side == 0 ? br->suf[static_cast<size_t>(b)] : br->pre[static_cast<size_t>(b)];
      const std::string label = std::string(side == 0 ? "after" : "before") + " byte " + std::to_string(b);
      const sl::Reply rep = doc.Run(line);
      std::string want;
      if (code == 0) want = "(line): bad character";
      if (code == 1) want = "(line): empty command";
      if (code == 2) want = cmd + ": empty word";
      if (code == 3) want = line + ": unknown command";
      Ck(!rep.ok, row, label, "is refused");
      Ck(rep.message == want, row, label, "is refused with the model's message");
      Ck(doc.Dump() == empty && doc.UndoDepth() == 0 && doc.RedoDepth() == 0, row, label, "changes nothing");
    }
  }
}

}  // namespace fam_censusonehundredseven
