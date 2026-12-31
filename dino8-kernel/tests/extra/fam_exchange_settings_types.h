// Row types of the census40 family (typed export and import option profiles, mapping tables, named setup lists).
// Namespace fam_exchange_settings only; the generated tables in data/fam_exchange_settings_data.h use these types.
#pragma once

namespace fam_exchange_settings {

enum SpecKind { kBool, kEnum, kWhole, kText };

// One declared option: key, type, enum values joined by '|', whole range, text limits, default and the optional needs rule (values joined by '|').
struct SpecRow {
  const char* key;
  SpecKind type;
  const char* values;
  long long lo;
  long long hi;
  int max_len;
  const char* prefix;
  const char* default_text;
  const char* needs_key;
  const char* needs_values;
};

struct ProfileDef {
  const char* name;
  const SpecRow* rows;
  int count;
};

struct MapDef {
  const char* name;
  SpecRow key;
  SpecRow value;
};

// One scripted operation and its expected outcome (all expectations come from the Python reference model).
struct Step {
  const char* clause;
  char op;           // S set, G get, T text, F load, U undo, Y redo, R new object, X remove, L lookup, A add, N rename, D delete, M modify
  const char* a;
  const char* b;
  const char* c;
  bool ok;
  const char* msg;   // expected message of a refusal
  const char* want;  // expected value (nullptr: not checked)
  const char* text;  // expected saved text (profile, map) or setup names joined by '|' (nullptr: not checked)
  int undo;          // expected undo depth (-1: not checked)
  int redo;
};

// A run of steps of one clause of one Register row on a fresh object of the given kind (0 option profile, 1 mapping table, 2 setup list).
struct Script {
  const char* row;
  const char* clause;
  int kind;
  int profile;
  int map;
  int first;
  int count;
};

}  // namespace fam_exchange_settings
