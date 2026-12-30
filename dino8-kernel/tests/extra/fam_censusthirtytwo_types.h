// The case record of the census32 family (Dino 8 core nodes); the tables themselves are generated into data/fam_censusthirtytwo_data.h.
#pragma once

namespace fam_censusthirtytwo {

struct Case {
  const char* key;     // the node (or lacing mode) whose Register row owns the case
  const char* clause;  // clause group c1..c5
  const char* label;
  const char* kind;    // describe, ok, okbits (ok and equal sign bits of zeros), err, len or tuples
  const char* node;    // the node evaluated (the lacing mode name for tuples)
  const char* args;    // JSON array of the inputs (the list lengths for tuples)
  const char* expect;  // JSON value, message text or declared-port text
  double tol;
  int mode;            // -1 plain call, else 0 auto, 1 shortest, 2 longest, 3 cross product
};

}  // namespace fam_censusthirtytwo
