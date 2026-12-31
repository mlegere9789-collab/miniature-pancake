#pragma once

// Typed export / import option profiles for file-format exchange (namespace dino8::kernel::interop), written from the plain behaviour of such
// settings and not from any other program:
//  * OptionSpec / NormaliseValue: one declared option: a yes-no switch, one of a declared list, a whole number in a range, or a short text;
//  * OptionProfile: a set of options with defaults, validated assignment (a refused value changes nothing and returns a message), a rule
//    "this option may leave its default only while that option holds one of these values", text save and load, and one undo step per accepted assignment;
//  * MappingTable: validated key to value pairs (layer maps, class maps, pen maps) with the same save, load and undo behaviour;
//  * SetupList: named profiles that can be added, renamed, deleted and modified, each action one undo step.
// Saved text is one `key=value` per line.

#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::interop {

enum class OptionType { Bool, Enum, Whole, Text };

struct OptionSpec {
  std::string key;
  OptionType type = OptionType::Bool;
  std::vector<std::string> values;  // Enum: the declared values, lower case
  long long lo = 0;                 // Whole: inclusive range
  long long hi = 0;
  std::size_t max_len = 120;        // Text: longest accepted length in bytes (the shortest is 1)
  std::string prefix;               // Text: the text must start with this and have at least one more character
  std::string default_text;         // canonical text of the default value
  std::string needs_key;            // optional rule: this option may differ from its default only while the option named here holds one of needs_values
  std::vector<std::string> needs_values;
};

// True and the canonical text when `text` is a valid value of `spec`; else false and "<key>: <reason>" in *message.
//  Bool: blanks around are ignored, true/false/yes/no/on/off/1/0 in any letter case, canonical "true" or "false".
//  Enum: blanks around are ignored, one declared value in any letter case, canonical is the declared spelling.
//  Whole: blanks around are ignored, optional sign then 1 to 18 digits, inside lo..hi; canonical has no plus sign and no leading zeros.
//  Text: 1..max_len bytes, no byte below 0x20 or equal to 0x7f, starts with the prefix when there is one; stored as typed.
bool NormaliseValue(const OptionSpec& spec, const std::string& text, std::string* canonical, std::string* message);

class OptionProfile {
 public:
  explicit OptionProfile(std::vector<OptionSpec> specs);
  bool Has(const std::string& key) const;
  bool Get(const std::string& key, std::string* out) const;                    // false for an unknown key
  // Validated assignment. False with a message (state, undo and redo untouched) for an unknown key, an invalid value, or when the result would break a needs rule.
  bool Set(const std::string& key, const std::string& text, std::string* message);
  bool Undo();
  bool Redo();
  std::size_t UndoDepth() const { return undo_.size(); }
  std::size_t RedoDepth() const { return redo_.size(); }
  std::string ToText() const;                                                 // every option in declaration order, `key=value` lines
  // Replaces all values. Missing keys take their defaults. False with a message and no change for an unknown key, a repeated key, a line
  // without `=`, an invalid value or a broken needs rule. Blank lines are ignored. A successful load empties the undo and redo lists.
  bool FromText(const std::string& text, std::string* message);
  const std::map<std::string, std::string>& Values() const { return values_; }
  void Restore(const std::map<std::string, std::string>& values);              // used by SetupList; no checks, history left as it is

 private:
  bool RulesHold(const std::map<std::string, std::string>& v, std::string* message) const;
  std::vector<OptionSpec> specs_;
  std::map<std::string, std::string> values_;
  std::vector<std::map<std::string, std::string>> undo_, redo_;
};

class MappingTable {
 public:
  // Keys are validated by key_spec (the key text may not contain '=' or a line break), values by value_spec.
  MappingTable(OptionSpec key_spec, OptionSpec value_spec);
  bool Set(const std::string& key, const std::string& value, std::string* message);  // adds or replaces; false with a message, no change
  bool Remove(const std::string& key, std::string* message);                         // false with a message when the key is absent
  bool Lookup(const std::string& key, std::string* value) const;                    // the key is normalised first
  std::size_t Size() const { return entries_.size(); }
  bool Undo();
  bool Redo();
  std::size_t UndoDepth() const { return undo_.size(); }
  std::size_t RedoDepth() const { return redo_.size(); }
  std::string ToText() const;                                                        // `key=value` lines in ascending order of the canonical key text (byte order, so "10" comes before "9")
  bool FromText(const std::string& text, std::string* message);                      // replaces all entries; same refusal style as OptionProfile

 private:
  OptionSpec key_spec_, value_spec_;
  std::map<std::string, std::string> entries_;
  std::vector<std::map<std::string, std::string>> undo_, redo_;
};

class SetupList {
 public:
  explicit SetupList(std::vector<OptionSpec> specs);   // starts with one setup named "default"
  bool Add(const std::string& name, std::string* message);                                // a new setup with every option at its default
  bool Rename(const std::string& from, const std::string& to, std::string* message);
  bool Delete(const std::string& name, std::string* message);                             // the last remaining setup cannot be deleted
  bool Modify(const std::string& name, const std::string& key, const std::string& value, std::string* message);
  bool Get(const std::string& name, const std::string& key, std::string* out) const;
  std::vector<std::string> Names() const;                                                 // creation order
  bool Undo();
  bool Redo();
  std::size_t UndoDepth() const { return undo_.size(); }
  std::size_t RedoDepth() const { return redo_.size(); }

 private:
  using Snapshot = std::vector<std::pair<std::string, std::map<std::string, std::string>>>;
  Snapshot Capture() const;
  void Apply(const Snapshot& s);
  std::size_t Find(const std::string& name) const;                                       // case-insensitive; the number of setups when absent
  bool NameOk(const std::string& name, std::string* message) const;                       // 1..40 bytes, no control byte
  std::vector<OptionSpec> specs_;
  std::vector<std::pair<std::string, OptionProfile>> setups_;
  std::vector<Snapshot> undo_, redo_;
};

}  // namespace dino8::kernel::interop
