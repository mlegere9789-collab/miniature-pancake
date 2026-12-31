#pragma once

// Further command aliases of the 2D drafting kernel and a journaled alias editor (header only, namespace dino8::kernel::cad2d::censushundredfour).
// FurtherAliasPgpText() lists thirty more "ALIAS, *COMMAND" lines in the layout AliasTable (cad2d_sq11_text.h) reads; AllShippedPgpText() puts them
// after every earlier shipped list. AliasEditor holds one alias table as a document state: Rebind defines or changes an alias, Remove deletes one,
// every change that alters the table is journaled so Undo and Redo walk it back and forth, Save writes the table as PGP text and Load replaces the
// table by the aliases of a text and counts the lines it cannot apply. An alias and a command are each one word of 1 to 31 letters, digits, '_' or
// '-' (no padding of any kind); both are kept in capitals.

#include <cstddef>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq11_text.h"
#include "dino8/kernel/cad2d_sq23_alias.h"

namespace dino8::kernel::cad2d::censushundredfour {

inline const char* FurtherAliasPgpText() {
  return "; thirty further command aliases of Dino 8 (view, utility, solid and external-reference commands)\n"
         "3A,   *3DARRAY\n"
         "3DO,  *3DORBIT\n"
         "3F,   *3DFACE\n"
         "LI,   *LIST\n"
         "MV,   *MVIEW\n"
         "OP,   *OPTIONS\n"
         "P,    *PAN\n"
         "PA,   *PASTESPEC\n"
         "PARAM, *BPARAMETER\n"
         "PE,   *PEDIT\n"
         "PO,   *POINT\n"
         "PRE,  *PREVIEW\n"
         "PU,   *PURGE\n"
         "R,    *REDRAW\n"
         "RA,   *REDRAWALL\n"
         "REC,  *RECTANG\n"
         "REN,  *RENAME\n"
         "REV,  *REVOLVE\n"
         "SEC,  *SECTION\n"
         "SN,   *SNAP\n"
         "SO,   *SOLID\n"
         "SP,   *SPELL\n"
         "SPE,  *SPLINEDIT\n"
         "TOL,  *TOLERANCE\n"
         "TR,   *TRIM\n"
         "UNI,  *UNION\n"
         "V,    *VIEW\n"
         "VP,   *DDVPOINT\n"
         "XA,   *XATTACH\n"
         "XC,   *XCLIP\n";
}
// Every alias Dino 8 ships: all earlier lists followed by this one.
inline std::string AllShippedPgpText() { return sq23::AllShippedPgpText() + FurtherAliasPgpText(); }

// True for a word the editor takes as an alias or a command: 1 to 31 characters, each a letter, a digit, '_' or '-'.
inline bool ValidWord(const std::string& s) {
  if (s.empty() || s.size() > 31) return false;
  for (const char c : s) {
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    if (!ok) return false;
  }
  return true;
}

class AliasEditor {
 public:
  AliasEditor() { Reset(); }
  // Defines or changes an alias. Refused, with a message that names the alias, when the alias or the command is not a valid word; the table
  // and the lists stay as they were. A change that leaves the table as it is is accepted and adds no entry.
  bool Rebind(const std::string& alias, const std::string& command, std::string& msg) {
    if (!ValidWord(alias)) { msg = "alias " + alias + ": not a valid alias word"; return false; }
    if (!ValidWord(command)) { msg = "alias " + alias + ": not a valid command word"; return false; }
    const std::string cmd = sq11::AliasUp(command);
    Change c{sq11::AliasUp(alias), table_.Has(alias), table_.Resolve(alias), true, cmd};
    if (c.had_before && c.before == cmd) return true;
    Journal(c);
    table_.Set(alias, command);
    return true;
  }
  // Deletes an alias. False, with a message naming it, when there is no such alias (nothing changes).
  bool Remove(const std::string& alias, std::string& msg) {
    if (!table_.Has(alias)) { msg = "alias " + alias + ": no such alias"; return false; }
    Journal({sq11::AliasUp(alias), true, table_.Resolve(alias), false, std::string()});
    table_.Remove(alias);
    return true;
  }
  bool Undo() {
    if (cursor_ == 0) return false;
    --cursor_;
    Put(journal_[cursor_].alias, journal_[cursor_].had_before, journal_[cursor_].before);
    return true;
  }
  bool Redo() {
    if (cursor_ >= journal_.size()) return false;
    Put(journal_[cursor_].alias, journal_[cursor_].has_after, journal_[cursor_].after);
    ++cursor_;
    return true;
  }
  size_t UndoDepth() const { return cursor_; }
  size_t RedoDepth() const { return journal_.size() - cursor_; }
  // The command a typed word stands for (any letter case), or the word itself in capitals when it is not an alias.
  std::string Resolve(const std::string& word) const { return table_.Resolve(word); }
  bool Has(const std::string& alias) const { return table_.Has(alias); }
  size_t Count() const { return table_.Size(); }
  // One "ALIAS, *COMMAND" line per alias in alphabetical order.
  std::string Save() const { return table_.Save(); }
  // Replaces the table by the aliases of the text and empties both lists. A line is "ALIAS, *COMMAND" with blanks around the parts; text after ';'
  // is a comment and empty lines are skipped; a later line for an alias replaces an earlier one. Returns the number of lines that were neither
  // empty nor applicable (no comma, no '*' before the command, an invalid alias or command word).
  int Load(const std::string& text) {
    table_ = sq11::AliasTable();
    journal_.clear();
    cursor_ = 0;
    return Apply(text);
  }
  // The table as shipped (every earlier list and the further list), empty lists.
  void Reset() {
    table_ = sq11::AliasTable();
    journal_.clear();
    cursor_ = 0;
    Apply(AllShippedPgpText());
  }

 private:
  struct Change {
    std::string alias;
    bool had_before;
    std::string before;
    bool has_after;
    std::string after;
  };
  void Journal(const Change& c) {
    journal_.resize(cursor_);
    journal_.push_back(c);
    cursor_ = journal_.size();
  }
  void Put(const std::string& alias, bool present, const std::string& command) {
    if (present) table_.Set(alias, command);
    else table_.Remove(alias);
  }
  int Apply(const std::string& text) {
    int bad = 0;
    size_t pos = 0;
    while (pos <= text.size()) {
      size_t nl = text.find('\n', pos);
      if (nl == std::string::npos) nl = text.size();
      std::string line = text.substr(pos, nl - pos);
      pos = nl + 1;
      const size_t semi = line.find(';');
      if (semi != std::string::npos) line.erase(semi);
      line = sq11::AliasTrim(line);
      if (line.empty()) continue;
      const size_t comma = line.find(',');
      if (comma == std::string::npos) { ++bad; continue; }
      const std::string alias = sq11::AliasTrim(line.substr(0, comma));
      std::string cmd = sq11::AliasTrim(line.substr(comma + 1));
      if (cmd.empty() || cmd[0] != '*') { ++bad; continue; }
      cmd = sq11::AliasTrim(cmd.substr(1));
      if (!ValidWord(alias) || !ValidWord(cmd)) { ++bad; continue; }
      table_.Set(alias, cmd);
    }
    return bad;
  }
  sq11::AliasTable table_;
  std::vector<Change> journal_;
  size_t cursor_ = 0;
};

}  // namespace dino8::kernel::cad2d::censushundredfour
