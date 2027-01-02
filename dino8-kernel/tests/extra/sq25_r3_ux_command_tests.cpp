// SQ25 repair squad r3: the alias table behind the command line (ux_command.h) and the way Enter reads a typed line.
//
// Rows: D8-RHINO-CENSUS-0119 (Enter repeats the last command), D8-AUTOCAD-CENSUS-0413 (the last echoed string).
//
// ORACLE. An alias is one word (no blank, none of = ; #) naming one command word; keys compare without regard to case and the table keeps them in
// ascending order of the lower-case key, one entry per key (defining a key again replaces the command); blanks around either name are not part of it.
// Enter reads the first blank-separated word of the trimmed line, a blank being any space, tab or line break. Expected texts are written out by hand.
#include <string>

#include "dino8/kernel/ux_command.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::ux;
}

D8_EXTRA_TEST(Sq25R3UxCommandAliasTableDefinesTrimsOrdersAndRemoves) {
  AliasTable t;
  d8test::Check(t.ToText().empty() && !t.IsAlias("l") && t.Resolve("Line") == "Line", "an empty table has no entries and leaves words alone");
  d8test::Check(t.Define(" l\t", "\tLine  "), "blanks around the alias and the command are ignored");
  d8test::Check(t.IsAlias("l") && t.IsAlias("L") && t.Resolve("L") == "Line" && t.Resolve("l") == "Line", "l is an alias of Line whatever its case");
  d8test::Check(t.Define("c", "Circle") && t.Define("A", "Arc") && t.Define("zz", "Zoom"), "three more aliases are defined");
  d8test::Check(t.ToText() == "a = Arc\nc = Circle\nl = Line\nzz = Zoom\n", "the table lists its entries by lower-case key, whatever the order they were defined in");
  d8test::Check(t.Define("L", "Polyline") && t.Resolve("l") == "Polyline" && t.ToText() == "a = Arc\nc = Circle\nl = Polyline\nzz = Zoom\n", "defining an alias again (other case) replaces its command and adds no second entry");
  d8test::Check(t.Define("zz", "Zoom") && t.Define("a", "Arc") && t.ToText() == "a = Arc\nc = Circle\nl = Polyline\nzz = Zoom\n", "defining the first and the last key again changes nothing");
  const std::string before = t.ToText();
  const char* bad[][2] = {{"", "x"}, {"   ", "x"}, {"a", ""}, {"a", "  \t"}, {"a b", "x"}, {"a\tb", "x"}, {"a", "x y"}, {"a", "x\ny"}, {"x=y", "c"}, {"x;y", "c"}, {"x#y", "c"}, {"=", "c"}, {";", "c"}, {"#", "c"}};
  bool refused = true;
  for (const auto& b : bad) refused = refused && !t.Define(b[0], b[1]);
  d8test::Check(refused, "an empty alias or command, a blank inside a name and the characters = ; # in an alias are refused");
  d8test::Check(t.ToText() == before, "a refused definition changes nothing");
  d8test::Check(t.Resolve("Foo") == "Foo" && t.Resolve("foo") == "foo" && !t.IsAlias("foo") && !t.IsAlias("") && !t.IsAlias("ll"), "a word that is no alias is returned as typed");
  d8test::Check(t.Remove(" C ") && !t.IsAlias("c") && t.Resolve("c") == "c" && t.ToText() == "a = Arc\nl = Polyline\nzz = Zoom\n", "an alias is removed whatever the case and blanks it is named with");
  d8test::Check(!t.Remove("c") && !t.Remove("zzz") && !t.Remove("") && !t.Remove("b") && t.ToText() == "a = Arc\nl = Polyline\nzz = Zoom\n", "removing a name that is not there is refused and changes nothing");
  d8test::Check(t.Remove("a") && t.Remove("ZZ") && t.ToText() == "l = Polyline\n" && t.Remove("l") && t.ToText().empty(), "the first and the last key can be removed, and the last entry leaves an empty table");
}

D8_EXTRA_TEST(Sq25R3UxCommandEnterReadsTheFirstWordOfTheTrimmedLine) {
  AliasTable al;
  al.Define("l", "Line");
  CommandLine cl(&al);
  d8test::Check(cl.Enter("\t  hello world \t") == "hello" && cl.LastCommand() == "hello" && cl.LastPrompt() == "Command: hello", "blanks before and after the line go, the first word is the command");
  d8test::Check(cl.Enter("one\ttwo") == "one" && cl.Enter("one\nlast") == "one" && cl.Enter("x") == "x", "a tab or a line break ends the first word; a one-letter word is a word");
  d8test::Check(cl.Enter("  L  extra words  ") == "Line" && cl.LastCommand() == "Line" && cl.LastPrompt() == "Command: Line", "an alias in the first word is replaced by its command");
  d8test::Check(cl.Enter("\n \t") == "Line" && cl.Enter("") == "Line", "a line of line breaks and blanks repeats the last command");
  d8test::Check(cl.Enter("l2") == "l2" && cl.Enter("ll") == "ll" && cl.Enter("Lx") == "Lx", "a word that merely starts with an alias is no alias");
  cl.SetRunning(true);
  d8test::Check(cl.Enter("x").empty() && cl.Enter("").empty() && cl.LastCommand() == "Lx", "while a command runs Enter gives nothing and keeps the last command");
}
