#pragma once

// The command line as pure logic (namespace dino8::kernel::ux):
//  * AliasTable: short names for commands, read from a text file of `alias = command` lines;
//  * CommandLine: what pressing Enter does (run what was typed, or repeat the last command when nothing was typed) and what the line last echoed.

#include <string>
#include <vector>

namespace dino8::kernel::ux {

// Aliases are matched without regard to letter case (ASCII); the command keeps the spelling it was written with. Blanks around alias and command are
// removed. An alias and a command must each be one word with no blank inside; an alias cannot contain '=' or ';' or '#'.
class AliasTable {
 public:
  struct Report {
    int defined = 0;                   // lines that defined an alias that did not exist before
    int replaced = 0;                  // lines that gave a new command to an alias already defined (the later line wins)
    std::vector<int> bad_lines;        // 1-based numbers of lines that are not blank, not a comment (';' or '#' first) and not `alias = command`
  };
  // Reads the lines of `text` (blank lines and comment lines skipped). Good lines load even if others are bad.
  Report Load(const std::string& text);
  // Reads the file at `path`; false (nothing changes, `report` untouched) if it cannot be read.
  bool LoadFile(const std::string& path, Report& report);
  // Defines one alias; false (unchanged) if the alias or command is empty, has a blank in it, or the alias contains '=', ';' or '#'.
  bool Define(const std::string& alias, const std::string& command);
  bool Remove(const std::string& alias);               // false if it is not defined
  // The command an alias stands for (alias in any letter case); `word` itself if no alias of that name is defined.
  std::string Resolve(const std::string& word) const;
  bool IsAlias(const std::string& word) const;
  size_t Size() const { return entries_.size(); }
  // One "alias = command" line per alias, aliases in lower case, sorted by alias; ends with a newline (empty text for no aliases). Load reads it back.
  std::string ToText() const;
  // Writes ToText() to `path`, replacing the file; false if it cannot be written.
  bool SaveFile(const std::string& path) const;

 private:
  std::vector<std::pair<std::string, std::string>> entries_;   // lower case alias, command; sorted by alias
};

// Enter in the command line. The line keeps the last command run and the last string it echoed.
class CommandLine {
 public:
  static constexpr const char* kPrompt = "Command: ";
  explicit CommandLine(const AliasTable* aliases = nullptr) : aliases_(aliases) {}
  // Enter pressed with `typed` in the line while no command is running. The text is trimmed of blanks at both ends. Text that is left is a command word
  // (the first word; the rest is ignored): an alias is replaced by its command, the command is the new last command, the line echoes kPrompt followed
  // by the command (not the alias) and the command is returned for the caller to run. Nothing left (empty or only blanks) repeats the last command:
  // it is returned and echoed the same way and stays the last command; before any command has been run nothing is returned (empty text, nothing echoed).
  std::string Enter(const std::string& typed);
  // While a command is running (SetRunning(true)) Enter does not repeat or start a command: it returns empty text and changes nothing, so the running
  // command can take it (its own prompts are echoed with Echo).
  void SetRunning(bool on) { running_ = on; }
  bool Running() const { return running_; }
  // A string the program writes to the line (a prompt of the running command, a message): it becomes the last echoed string.
  void Echo(const std::string& text) { last_echo_ = text; }
  // The last string echoed, exactly as written; empty before the first echo.
  const std::string& LastPrompt() const { return last_echo_; }
  const std::string& LastCommand() const { return last_command_; }
 private:
  const AliasTable* aliases_;
  std::string last_command_, last_echo_;
  bool running_ = false;
};

}  // namespace dino8::kernel::ux
