#pragma once

// Small closed-form list, matrix, time and corner-fillet functions behind ten Grasshopper census rows (matrix rows, list smoothing, repeated neighbours, member
// replacement, majority, subset test, gate routing, tree splitting by a path mask, time from fractional parts, fillet by tangent distance).
// Items are compared by their text content (case counts). Every function returns false and leaves its result untouched when the input cannot give a defined answer; none throws.
#include <cstddef>
#include <string>
#include <vector>

namespace dino8::kernel::gh_censusfourteen {

using Items = std::vector<std::string>;
using Matrix = std::vector<std::vector<double>>;

// Exchange rows i and j (counted from 0) of a matrix; the same index twice leaves it as it is.
bool SwapRows(Matrix& m, int i, int j);

// Each output number is the plain mean of the input numbers from `radius` places before to `radius` places after it; near the ends only the places that exist are used.
bool BlurNumbers(const std::vector<double>& v, int radius, std::vector<double>& out);

// Drop every item equal to the item just before it. With `closed` the list is a ring: a last item equal to the first is dropped as well (the first stays).
Items DeleteConsecutive(const Items& in, bool closed);

// Put repl[k] at place idx[k], in order, so a place named twice ends with the later item. Both lists must be the same length and every place must exist.
bool ReplaceMembers(Items& list, const std::vector<int>& idx, const Items& repl);

// The item that occurs most often; on a tie the one that appears first in the list. An empty list has none.
bool SetMajority(const Items& in, std::string& out);

// True when every item of a is also an item of b (an empty a is always inside).
bool IsSubSet(const Items& a, const Items& b);

// `outputs` lists exist; the whole input goes to list number `gate`, every other list is empty.
bool StreamGate(const Items& data, int gate, int outputs, std::vector<Items>& out);

// A tree branch is its path (list of whole numbers) and the items on it.
struct Branch {
  std::vector<int> path;
  Items items;
};

// A mask is a list of whole numbers; the value -1 stands for any number at that place. A branch matches when its path has the same length as the mask and agrees at every place that is not -1.
// matched and rest keep the order of the input branches.
void SplitTree(const std::vector<Branch>& tree, const std::vector<int>& mask, std::vector<Branch>& matched, std::vector<Branch>& rest);

struct Clock {
  long days = 0;
  int hour = 0;
  int minute = 0;
  double second = 0;
};

// Hours, minutes and seconds may each be fractional or larger than their usual range; the total in seconds is split into whole days, hours below 24, minutes below 60 and seconds below 60.
// A negative or non-finite total has no answer.
bool SmoothTime(double hours, double minutes, double seconds, Clock& out);

struct P2 {
  double x = 0;
  double y = 0;
};

struct Fillet {
  P2 t1;      // tangent point on the edge towards a
  P2 t2;      // tangent point on the edge towards c
  P2 centre;
  double radius = 0;
};

// Round the corner at b between the edges b-a and b-c with an arc that touches both edges at distance d from b. The edges must have length, must not be on one line,
// and d must be above 0 and at most the shorter edge.
bool FilletByDistance(P2 a, P2 b, P2 c, double d, Fillet& out);

}  // namespace dino8::kernel::gh_censusfourteen
