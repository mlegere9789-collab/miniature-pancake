// Case types of the census107 family (line-layer drawing document). Namespace fam_censusonehundredseven only; the generated tables in
// data/fam_censusonehundredseven_data.h use these types.
#pragma once

#include <array>
#include <vector>

namespace fam_censusonehundredseven {

// One scripted call: the text (and its length, a line may hold a NUL byte), the kind (0 = command line, 1 = load of saved text), whether it is accepted, the
// message wanted, the index of the expected document text after it and before it, the undo and redo depths after it and before it, and whether it is an undo step.
struct DocStep {
  const char* cmd;
  int len;
  int kind;
  bool ok;
  const char* msg;
  int dump;
  int prev;
  int undo;
  int redo;
  int prev_undo;
  int prev_redo;
  bool rec;
};
using DocCase = std::vector<DocStep>;
struct DocRow {
  const char* row;
  std::vector<DocCase> cases;
};
// One edit of a saved text: replace len bytes at off of base text number base by repl (rlen bytes); whether the edited text loads, the message wanted, and the
// index of the document text expected after an accepted load (-1 for a refused one).
struct LoadEdit {
  int base;
  int off;
  int len;
  const char* repl;
  int rlen;
  bool ok;
  const char* msg;
  int dump;
};
// The answer wanted for each of the 256 byte values put after (suf) and before (pre) the command name: 0 bad character, 1 empty command, 2 empty word,
// 3 unknown command.
struct ByteRow {
  const char* row;
  const char* cmd;
  std::array<unsigned char, 256> suf;
  std::array<unsigned char, 256> pre;
};

}  // namespace fam_censusonehundredseven
