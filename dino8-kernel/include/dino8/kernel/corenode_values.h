// Dino 8 core-node value model: the six kinds of value the pure scripting nodes (list, math, text) read and write.
// Header only, pure C++17, no dependencies. Everything lives in the namespace dino8::kernel::corenodes.
#pragma once

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace dino8 {
namespace kernel {
namespace corenodes {

enum class Kind { Null, Bool, Number, String, List, Dictionary };

// One value. A dictionary keeps its keys in insertion order in `keys`, with the matching entries in `items`.
struct Value {
  Kind kind = Kind::Null;
  bool flag = false;
  double number = 0.0;
  std::string text;
  std::vector<Value> items;
  std::vector<std::string> keys;
};

inline Value MakeNull() { return Value(); }

inline Value MakeBool(bool b) {
  Value v;
  v.kind = Kind::Bool;
  v.flag = b;
  return v;
}

inline Value MakeNumber(double d) {
  Value v;
  v.kind = Kind::Number;
  v.number = d;
  return v;
}

inline Value MakeString(std::string s) {
  Value v;
  v.kind = Kind::String;
  v.text = std::move(s);
  return v;
}

inline Value MakeList(std::vector<Value> items) {
  Value v;
  v.kind = Kind::List;
  v.items = std::move(items);
  return v;
}

inline Value MakeDictionary(std::vector<std::string> keys, std::vector<Value> items) {
  Value v;
  v.kind = Kind::Dictionary;
  v.keys = std::move(keys);
  v.items = std::move(items);
  return v;
}

inline const char* KindName(Kind k) {
  switch (k) {
    case Kind::Null: return "null";
    case Kind::Bool: return "bool";
    case Kind::Number: return "number";
    case Kind::String: return "string";
    case Kind::List: return "list";
    case Kind::Dictionary: return "dictionary";
  }
  return "null";
}

// Structural equality: same kind, same content, lists and dictionaries item by item in order, numbers by ==.
inline bool DeepEqual(const Value& a, const Value& b) {
  if (a.kind != b.kind) return false;
  switch (a.kind) {
    case Kind::Null: return true;
    case Kind::Bool: return a.flag == b.flag;
    case Kind::Number: return a.number == b.number;
    case Kind::String: return a.text == b.text;
    case Kind::List:
    case Kind::Dictionary:
      if (a.items.size() != b.items.size() || a.keys != b.keys) return false;
      for (std::size_t i = 0; i < a.items.size(); ++i)
        if (!DeepEqual(a.items[i], b.items[i])) return false;
      return true;
  }
  return false;
}

}  // namespace corenodes
}  // namespace kernel
}  // namespace dino8
