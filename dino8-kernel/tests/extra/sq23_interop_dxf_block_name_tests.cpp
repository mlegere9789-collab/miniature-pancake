// SQ23 interop squad: the characters of a DXF block name (dxf_doc.h IsValidBlockName). Added to row D8-AUTOCAD-DWGFID-0233 after the mechanical gate showed that
// the last character of a name was never checked by the wave-14 tests.
//
// ORACLE. The DXF reference lists the characters a symbol-table / block name must not hold: < > / \ " : ; ? * | , = and the back-quote; a name is 1 to 255
// characters; a leading "*" marks an anonymous block and is the one place where "*" is allowed.
#include <string>

#include "dino8/kernel/dxf_doc.h"
#include "test_registry.h"

D8_EXTRA_TEST(Sq23InteropDxfBlockNameCharacters) {
  using d8test::Check;
  using dino8::kernel::dxf::IsValidBlockName;
  const std::string bad = "<>/\\\":;?*|,=`";
  int refused = 0, total = 0;
  for (char c : bad) {
    const std::string s(1, c);
    for (const std::string& name : {"a" + s, s + "a", "ab" + s + "cd", "a" + s + "b"}) {
      if (c == '*' && name[0] == '*') continue;  // a leading star is allowed
      ++total;
      if (!IsValidBlockName(name)) ++refused;
    }
  }
  Check(total == 4 * 13 - 1 && refused == total, "dxf block name: each of < > / \\ \" : ; ? * | , = ` is refused at the start, in the middle and at the end of a name");
  Check(IsValidBlockName("*U12") && IsValidBlockName("*") && IsValidBlockName("*D1") && !IsValidBlockName("**") && !IsValidBlockName("a*") && !IsValidBlockName("*a*"), "dxf block name: a leading star (anonymous block) is allowed, a second or later star is not");
  Check(IsValidBlockName("A") && IsValidBlockName("door 1_(left)-#5.v2") && IsValidBlockName("\xC3\xA9t\xC3\xA9") && IsValidBlockName("a b"), "dxf block name: letters, digits, blanks, brackets, minus, number sign, dot, underscore and UTF-8 are fine");
  Check(!IsValidBlockName("") && IsValidBlockName(std::string(255, 'a')) && !IsValidBlockName(std::string(256, 'a')), "dxf block name: empty is refused, 255 characters are fine, 256 are not");
  Check(!IsValidBlockName(std::string(254, 'a') + "<") && !IsValidBlockName(std::string(255, 'a') + "<"), "dxf block name: a bad last character is refused also in a long name");
}
