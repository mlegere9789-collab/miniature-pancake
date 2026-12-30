// Case types of the census35 family (command aliases and system variables of the drafting kernel).
// Namespace fam_censusthirtyfive only; the generated tables in data/fam_censusthirtyfive_data.h use these types.
#pragma once

#include <string>
#include <vector>

namespace fam_censusthirtyfive {

// One alias row: the alias, its command, a differently cased spelling, two words that are not aliases and the alias file line with noise.
struct AliasCase {
  const char* row;
  const char* alias;
  const char* command;
  const char* mixed;
  const char* unknown_a;
  const char* unknown_b;
  const char* noisy_line;
  int rank;  // position of the alias among the thirty new ones in alphabetical order
};

// A definition offered to the alias editor and whether it is accepted.
struct SetCase {
  const char* alias;
  const char* command;
  bool ok;
};

// A piece of alias file text, the number of lines the reader reports as malformed and, when probe is not empty, what the probe resolves to.
struct FileCase {
  const char* text;
  int bad;
  const char* probe;
  const char* resolves_to;
};

// A text offered to a variable and the result status wanted (Ok, BadType, OutOfRange, ReadOnly); when Ok the stored value and its drawing-text line.
struct Offer {
  const char* text;
  const char* res;
  double number;
  const char* stext;
  const char* line;
};

struct NumberOffer {
  double value;
  const char* res;
};

struct VarCase {
  const char* row;
  const char* name;
  char type;  // 'i' integer, 'r' real, 't' text
  double def_number;
  const char* def_text;
  bool saved;
  bool readonly;
  std::vector<Offer> accept;
  std::vector<Offer> reject;
  std::vector<NumberOffer> numbers;
  int alt;  // index into accept of a value that differs from the default (-1 when none)
};

}  // namespace fam_censusthirtyfive
