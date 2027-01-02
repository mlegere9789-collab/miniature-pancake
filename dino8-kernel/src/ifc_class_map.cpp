#include "dino8/kernel/ifc_class_map.h"

#include <cctype>

namespace dino8::kernel {
namespace {

std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::string Trim(const std::string& s) {
  const size_t a = s.find_first_not_of(" \t\r");
  if (a == std::string::npos) return "";
  const size_t b = s.find_last_not_of(" \t\r");
  return s.substr(a, b - a + 1);
}

bool Alnum(const std::string& s) {
  for (char c : s)
    if (!std::isalnum(static_cast<unsigned char>(c))) return false;
  return !s.empty();
}

struct Sub {
  const char* sub;
  const char* super;
};
const Sub kSubtypes[] = {{"ifcwallstandardcase", "IfcWall"},     {"ifcwallelementedcase", "IfcWall"}, {"ifcslabstandardcase", "IfcSlab"},
                         {"ifcslabelementedcase", "IfcSlab"},    {"ifccolumnstandardcase", "IfcColumn"}, {"ifcbeamstandardcase", "IfcBeam"},
                         {"ifcmemberstandardcase", "IfcMember"}, {"ifcplatestandardcase", "IfcPlate"}, {"ifcdoorstandardcase", "IfcDoor"},
                         {"ifcwindowstandardcase", "IfcWindow"}, {"ifcopeningstandardcase", "IfcOpeningElement"}};

}  // namespace

std::string IfcSupertypeOf(const std::string& ifc_class) {
  const std::string l = Lower(ifc_class);
  for (const Sub& s : kSubtypes)
    if (l == s.sub) return s.super;
  return "";
}

bool ParseIfcClassMap(const std::string& text, IfcClassMap& out, std::string* error) {
  IfcClassMap m;
  size_t pos = 0;
  int line_no = 0;
  bool have_default = false;
  auto fail = [&](const std::string& why) {
    if (error) *error = "line " + std::to_string(line_no) + ": " + why;
    return false;
  };
  while (pos <= text.size()) {
    size_t e = text.find('\n', pos);
    if (e == std::string::npos) e = text.size();
    const std::string raw = text.substr(pos, e - pos);
    pos = e + 1;
    ++line_no;
    const std::string t = Trim(raw);
    if (t.empty() || t[0] == '#') continue;
    const size_t tab = raw.find('\t');
    if (tab == std::string::npos) return fail("no tab between the class and the category");
    const std::string key = Trim(raw.substr(0, tab));
    const std::string cat = Trim(raw.substr(tab + 1));
    if (key.empty()) return fail("the class is empty");
    if (cat.empty()) return fail("the category is empty");
    if (Lower(key) == "default") {
      if (have_default) return fail("the default category is set twice");
      have_default = true;
      m.fallback = cat;
      continue;
    }
    const size_t dot = key.find('.');
    const std::string cls = dot == std::string::npos ? key : key.substr(0, dot);
    if (!Alnum(cls)) return fail("'" + cls + "' is not a class name");
    if (dot != std::string::npos && !Alnum(key.substr(dot + 1))) return fail("the predefined type after the dot is empty or has other characters than letters and digits");
    const std::string k = Lower(key);
    if (m.entries.count(k)) return fail("the key " + key + " appears twice");
    m.entries[k] = cat;
  }
  out = std::move(m);
  return true;
}

std::string IfcCategoryFor(const IfcClassMap& map, const std::string& ifc_class, const std::string& predefined_type, bool* mapped) {
  if (mapped) *mapped = true;
  const std::string cls = Lower(ifc_class), type = Lower(predefined_type);
  std::vector<std::string> classes = {cls};
  const std::string super = IfcSupertypeOf(ifc_class);
  if (!super.empty()) classes.push_back(Lower(super));
  for (const std::string& c : classes) {
    if (!type.empty()) {
      const auto it = map.entries.find(c + "." + type);
      if (it != map.entries.end()) return it->second;
    }
    const auto it = map.entries.find(c);
    if (it != map.entries.end()) return it->second;
  }
  if (mapped) *mapped = false;
  return map.fallback;
}

}  // namespace dino8::kernel
