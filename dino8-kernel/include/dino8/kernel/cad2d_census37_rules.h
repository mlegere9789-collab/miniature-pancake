#pragma once

// Census37 drafting settings: the value rules of the three kinds of text setting that the census37 block of the system-variable table holds
// (header only, namespace dino8::kernel::cad2d::censusthirtyseven). Each rule has the shape the registry wants: it gets the text typed by
// the user and either refuses it (returns false) or writes the canonical stored text to `out` and returns true.
//  * LinetypeName: a linetype name of 1 to 31 characters, each a letter, a digit, an underscore, a dollar sign or a hyphen; stored in upper case.
//  * GradientColor: a true colour "red,green,blue" with three whole numbers of 0 to 255 (blanks and tabs around a part are allowed, a sign is not);
//    stored as the three numbers in decimal without leading zeros, separated by commas.
//  * WorkspaceName: a name of 1 to 63 printable characters (space to tilde) without a comma or a semicolon and without a blank at either end; stored as typed.

#include <string>

namespace dino8::kernel::cad2d::censusthirtyseven {

inline bool LinetypeName(const std::string& in, std::string& out) {
  if (in.empty() || in.size() > 31) return false;
  std::string up;
  for (const char c : in) {
    if (c >= 'a' && c <= 'z') up.push_back(static_cast<char>(c - 'a' + 'A'));
    else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '$' || c == '-') up.push_back(c);
    else return false;
  }
  out = up;
  return true;
}

inline bool GradientColor(const std::string& in, std::string& out) {
  std::string result;
  size_t pos = 0;
  for (int part = 0; part < 3; ++part) {
    size_t end = in.find(',', pos);
    if (part < 2 && end == std::string::npos) return false;
    if (part == 2 && end != std::string::npos) return false;
    if (end == std::string::npos) end = in.size();
    size_t a = pos, b = end;
    while (a < b && (in[a] == ' ' || in[a] == '\t')) ++a;
    while (b > a && (in[b - 1] == ' ' || in[b - 1] == '\t')) --b;
    if (a == b) return false;
    int v = 0;
    for (size_t i = a; i < b; ++i) {
      if (in[i] < '0' || in[i] > '9') return false;
      v = v * 10 + (in[i] - '0');
      if (v > 255) return false;
    }
    if (part > 0) result += ",";
    result += std::to_string(v);
    pos = end + 1;
  }
  out = result;
  return true;
}

inline bool WorkspaceName(const std::string& in, std::string& out) {
  if (in.empty() || in.size() > 63) return false;
  if (in.front() == ' ' || in.back() == ' ') return false;
  for (const char c : in)
    if (c < ' ' || c > '~' || c == ',' || c == ';') return false;
  out = in;
  return true;
}

}  // namespace dino8::kernel::cad2d::censusthirtyseven
