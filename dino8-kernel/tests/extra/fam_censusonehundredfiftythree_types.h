// Case types of the census153 family. Namespace fam_censusonehundredfiftythree only.
#pragma once

#include <string>
#include <vector>

namespace fam_censusonehundredfiftythree {

// One numeric case: the input numbers, the expected message (empty when the call must work) and the expected result numbers.
// tol >= 0 is an absolute tolerance (0 = exact); tol < 0 is a relative one, |got - want| <= |tol| * |want|.
struct Case {
  const char* label;
  const char* clause;
  std::vector<double> in;
  const char* err;
  std::vector<double> want;
  double tol;
};

// One text case: two texts and two numbers (the ones a function does not take stay unused), the expected message, the expected text and number.
struct TextCase {
  const char* label;
  const char* clause;
  std::string a;
  std::string b;
  double n1;
  double n2;
  const char* err;
  std::string want_text;
  double want_num;
};

}  // namespace fam_censusonehundredfiftythree
