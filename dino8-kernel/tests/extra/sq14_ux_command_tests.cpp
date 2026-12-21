// SQ14 ux squad: the command line (ux_command.h): Enter repeats the last command, the last echoed string, and the alias file.
//
// Oracles: sequences of keystrokes with the result worked out by hand next to each check (what a person pressing Enter would expect to see), and for
// the alias file a text written here whose parse result is counted by hand.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "dino8/kernel/ux_command.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;

std::string TempPath(const char* leaf) { return (std::filesystem::temp_directory_path() / (std::string("d8_sq14_") + leaf)).string(); }

AliasTable Aliases() {
  AliasTable t;
  t.Define("L", "Line");
  t.Define("c", "Circle");
  return t;
}

// D8-RHINO-CENSUS-0119: Enter on an empty command line repeats the last command.
D8_EXTRA_TEST(Sq14UxEnterRepeatsLastCommand) {
  CommandLine cl;
  // Nothing has run yet: Enter on an empty line returns nothing.
  d8test::Check(cl.Enter("").empty() && cl.Enter("   ").empty() && cl.LastCommand().empty(), "before any command, Enter on an empty or blank line runs nothing");
  d8test::Check(cl.Enter("Line") == "Line" && cl.LastCommand() == "Line" && cl.LastPrompt() == "Command: Line", "typing Line and Enter runs Line, which becomes the last command (and the line echoes Command: Line)");
  d8test::Check(cl.Enter("") == "Line" && cl.Enter("") == "Line" && cl.Enter("  \t ") == "Line" && cl.LastCommand() == "Line", "Enter on an empty line, again, and on a blank line each repeat Line, which stays the last command");
  d8test::Check(cl.Enter("Circle") == "Circle" && cl.Enter("") == "Circle" && cl.LastCommand() == "Circle", "a new command replaces it: Circle, then Enter repeats Circle");
  d8test::Check(cl.Enter("  Move 1 2 ") == "Move" && cl.LastCommand() == "Move" && cl.Enter("") == "Move", "blanks around the text are ignored and only the first word is the command: Move 1 2 runs Move");
  // Running command: Enter does not repeat or start anything.
  cl.SetRunning(true);
  d8test::Check(cl.Running() && cl.Enter("").empty() && cl.Enter("Rotate").empty() && cl.LastCommand() == "Move", "while a command is running, Enter returns nothing and the last command is untouched, even for typed text");
  cl.SetRunning(false);
  d8test::Check(!cl.Running() && cl.Enter("") == "Move" && cl.Enter("Rotate") == "Rotate", "when it has ended Enter works again: it repeats Move, and Rotate runs");
  // Aliases: the command, not the alias, is the last command.
  const AliasTable al = Aliases();
  CommandLine with(&al);
  d8test::Check(with.Enter("l") == "Line" && with.LastCommand() == "Line" && with.Enter("") == "Line" && with.Enter("C") == "Circle" && with.Enter("") == "Circle" && with.Enter("arc") == "arc" && with.Enter("") == "arc", "with aliases L = Line and c = Circle: l runs Line, Enter repeats Line, C runs Circle, an unknown word arc runs itself; Enter repeats each");
  // Control: another command line has its own last command.
  CommandLine other;
  d8test::Check(other.Enter("").empty() && other.LastCommand().empty(), "a second command line does not share the last command");
}

// D8-AUTOCAD-CENSUS-0413: the last string echoed to the command line.
D8_EXTRA_TEST(Sq14UxLastEchoedString) {
  CommandLine cl;
  d8test::Check(cl.LastPrompt().empty(), "before the first echo the last prompt is empty");
  cl.Echo("Specify first point:");
  d8test::Check(cl.LastPrompt() == "Specify first point:", "an echoed prompt is the last prompt, exactly as written");
  cl.Echo("Specify next point or [Undo]: ");
  d8test::Check(cl.LastPrompt() == "Specify next point or [Undo]: ", "the next echo replaces it, blanks at the end kept");
  cl.Echo("");
  d8test::Check(cl.LastPrompt().empty(), "echoing the empty string makes the last prompt empty");
  cl.Echo("two\nlines");
  d8test::Check(cl.LastPrompt() == "two\nlines", "a line break inside the string is kept");
  // Typed commands are echoed after the prompt "Command: ".
  d8test::Check(std::string(CommandLine::kPrompt) == "Command: ", "the command prompt is Command: ");
  cl.Enter("Line");
  d8test::Check(cl.LastPrompt() == "Command: Line", "typing Line echoes Command: Line");
  cl.Enter("  circle  ");
  d8test::Check(cl.LastPrompt() == "Command: circle", "the typed text is trimmed in the echo and keeps its letter case");
  cl.Enter("");
  d8test::Check(cl.LastPrompt() == "Command: circle", "Enter on an empty line repeats the last command and echoes it the same way");
  cl.Echo("Specify center point:");
  cl.Enter("");
  d8test::Check(cl.LastPrompt() == "Command: circle", "a repeat after a prompt echoes the repeated command again");
  // While running, Enter changes nothing.
  cl.Echo("Select objects:");
  cl.SetRunning(true);
  cl.Enter("");
  cl.Enter("Move");
  d8test::Check(cl.LastPrompt() == "Select objects:", "while a command is running Enter echoes nothing");
  cl.SetRunning(false);
  // Nothing to repeat: echo untouched.
  CommandLine fresh;
  fresh.Echo("hello");
  fresh.Enter("");
  d8test::Check(fresh.LastPrompt() == "hello", "Enter with nothing to repeat leaves the last echo alone");
  // Alias: the echo shows the command, not the alias.
  const AliasTable al = Aliases();
  CommandLine with(&al);
  with.Enter("L");
  d8test::Check(with.LastPrompt() == "Command: Line", "an alias is echoed as the command it stands for");
}

// D8-AUTOCAD-CENSUS-1324: the alias file that defines command shortcuts.
D8_EXTRA_TEST(Sq14UxCommandAliasFile) {
  const std::string text =
      "; comment line\n"
      "# another comment\n"
      "\n"
      "L = Line\n"
      "c=Circle\n"
      "  Rect   =   Rectangle  \n"
      "bad line without equals\n"
      "x = two words\n"
      "= Nothing\n"
      "y =\n"
      "a b = Line\n"
      "z;q = Line\n"
      "l = Polyline\n"
      "k=Kill\r\n";
  // Lines (1-based): 4 L, 5 c, 6 Rect, 7 bad, 8 bad, 9 bad, 10 bad, 11 bad, 12 bad, 13 l replaces L, 14 k (CR before LF is blank space).
  AliasTable t;
  const AliasTable::Report r = t.Load(text);
  d8test::Check(r.defined == 4 && r.replaced == 1 && r.bad_lines == std::vector<int>({7, 8, 9, 10, 11, 12}), "the text defines L, c, Rect and k (4), replaces l (1) and has bad lines 7 to 12 (no equals sign, two words, empty alias, empty command, blank in the alias, ; in the alias)");
  d8test::Check(t.Size() == 4 && t.Resolve("l") == "Polyline" && t.Resolve("L") == "Polyline" && t.Resolve("C") == "Circle" && t.Resolve("rect") == "Rectangle" && t.Resolve("k") == "Kill", "aliases read in any letter case; the later line for l wins; commands keep their spelling");
  d8test::Check(t.Resolve("unknown") == "unknown" && t.Resolve("LINE") == "LINE" && t.Resolve("") == "" && !t.IsAlias("unknown") && t.IsAlias("RECT") && !t.IsAlias("x"), "a word that is not an alias resolves to itself; bad lines define nothing");
  d8test::Check(t.ToText() == "c = Circle\nk = Kill\nl = Polyline\nrect = Rectangle\n", "the text lists the aliases in lower case, sorted, one 'alias = command' line each");
  // Round trip.
  AliasTable back;
  const AliasTable::Report r2 = back.Load(t.ToText());
  d8test::Check(r2.defined == 4 && r2.replaced == 0 && r2.bad_lines.empty() && back.ToText() == t.ToText() && back.Resolve("RECT") == "Rectangle", "the written text loads back to the same table without a bad line");
  // Define / Remove.
  AliasTable d;
  d8test::Check(d.Define("  cp ", " Copy ") && d.Resolve("CP") == "Copy" && d.Size() == 1 && d.Define("CP", "CopyClip") && d.Size() == 1 && d.Resolve("cp") == "CopyClip", "Define trims blanks; defining the same alias again changes its command");
  d8test::Check(!d.Define("", "Copy") && !d.Define("cp", "") && !d.Define("a b", "Copy") && !d.Define("cp", "Co py") && !d.Define("a=b", "Copy") && !d.Define("a;b", "Copy") && !d.Define("a#b", "Copy") && d.Size() == 1 && d.Resolve("cp") == "CopyClip", "an empty alias or command, a blank inside either, = ; # in the alias are refused and change nothing");
  d8test::Check(d.Remove("CP") && !d.Remove("cp") && d.Size() == 0 && d.ToText().empty() && d.Resolve("cp") == "cp", "Remove takes an alias away (any letter case), once");
  // Remove among several aliases: the first, a middle one, the last; names between and beyond are not there.
  AliasTable many;
  for (const char* a : {"m", "a", "k", "c", "x"}) many.Define(a, std::string("Cmd_") + a);
  d8test::Check(many.ToText() == "a = Cmd_a\nc = Cmd_c\nk = Cmd_k\nm = Cmd_m\nx = Cmd_x\n" && !many.Remove("b") && !many.Remove("zz") && !many.Remove("") && many.Remove("K") && many.Remove("a") && many.Remove("x") && many.ToText() == "c = Cmd_c\nm = Cmd_m\n" && many.Size() == 2 && many.Resolve("m") == "Cmd_m" && many.Resolve("k") == "k" && many.Define("b", "Cmd_b") && many.ToText() == "b = Cmd_b\nc = Cmd_c\nm = Cmd_m\n", "with five aliases defined out of order the text is sorted; Remove finds the first, a middle and the last one (any letter case), says no for b, zz and the empty alias, and a new alias goes to its sorted place");
  // Files.
  const std::string path = TempPath("aliases.txt");
  std::remove(path.c_str());
  AliasTable none;
  AliasTable::Report keep;
  keep.defined = 99;
  d8test::Check(!none.LoadFile(path, keep) && keep.defined == 99 && none.Size() == 0, "reading a file that does not exist fails and leaves the report alone");
  d8test::Check(t.SaveFile(path), "the table is saved to a file");
  std::string content;
  { std::ifstream f(path, std::ios::binary); std::stringstream ss; ss << f.rdbuf(); content = ss.str(); }
  d8test::Check(content == "c = Circle\nk = Kill\nl = Polyline\nrect = Rectangle\n", "the file holds exactly the text");
  AliasTable fromfile;
  AliasTable::Report fr;
  d8test::Check(fromfile.LoadFile(path, fr) && fr.defined == 4 && fr.bad_lines.empty() && fromfile.Resolve("C") == "Circle" && fromfile.ToText() == t.ToText(), "the file loads into an equal table");
  AliasTable small;
  small.Define("q", "Quit");
  d8test::Check(small.SaveFile(path), "saving again");
  { std::ifstream f(path, std::ios::binary); std::stringstream ss; ss << f.rdbuf(); content = ss.str(); }
  d8test::Check(content == "q = Quit\n", "saving replaces the old file content completely");
  d8test::Check(!small.SaveFile((std::filesystem::temp_directory_path() / "d8_sq14_no_such_dir" / "x.txt").string()), "saving into a folder that does not exist fails");
  std::remove(path.c_str());
}

}  // namespace
