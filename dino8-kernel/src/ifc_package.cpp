#include "dino8/kernel/ifc_package.h"

#include <cctype>
#include <fstream>
#include <iterator>
#include <vector>

#include "dino8/kernel/zip_pkg.h"

namespace dino8::kernel {

namespace {

bool Fail(std::string* error, const std::string& message) {
  if (error) *error = message;
  return false;
}

bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

bool EndsWithIfc(const std::string& name) {
  if (name.size() < 4) return false;
  const std::string tail = name.substr(name.size() - 4);
  return tail[0] == '.' && std::tolower(static_cast<unsigned char>(tail[1])) == 'i' && std::tolower(static_cast<unsigned char>(tail[2])) == 'f' && std::tolower(static_cast<unsigned char>(tail[3])) == 'c';
}

}  // namespace

bool IsStepText(const std::string& text) {
  size_t a = 0, b = text.size();
  if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) a = 3;
  while (a < b && IsSpace(text[a])) ++a;
  while (b > a && IsSpace(text[b - 1])) --b;
  static const std::string head = "ISO-10303-21;";
  static const std::string tail = "END-ISO-10303-21;";
  if (b - a < head.size() + tail.size()) return false;
  return text.compare(a, head.size(), head) == 0 && text.compare(b - tail.size(), tail.size(), tail) == 0;
}

bool WriteIfcZip(const std::string& path, const std::string& step_text, const std::string& inner_name, std::string* error) {
  if (!IsStepText(step_text)) return Fail(error, "the text is not an ISO 10303-21 file");
  if (inner_name.empty() || !EndsWithIfc(inner_name) || inner_name.find('/') != std::string::npos || !zip::IsSafePartName(inner_name)) return Fail(error, "the entry name must be a plain file name ending in .ifc");
  return zip::WriteArchive(path, {{inner_name, step_text}}, true, error);
}

bool ReadIfc(const std::string& path, std::string& step_text, IfcContainer* kind, std::string* error) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return Fail(error, "cannot open " + path);
  const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  if (bytes.empty()) return Fail(error, "the file is empty");
  if (bytes.compare(0, 4, "PK\x03\x04") == 0) {
    std::vector<zip::Part> parts;
    if (!zip::ReadArchive(path, parts, error)) return false;
    const zip::Part* found = nullptr;
    for (const zip::Part& p : parts) {
      if (!EndsWithIfc(p.name)) continue;
      if (found) return Fail(error, "the archive holds more than one .ifc file");
      found = &p;
    }
    if (!found) return Fail(error, "the archive holds no .ifc file");
    if (!IsStepText(found->data)) return Fail(error, "the .ifc file in the archive is not an ISO 10303-21 file");
    step_text = found->data;
    if (kind) *kind = IfcContainer::Zip;
    return true;
  }
  if (!IsStepText(bytes)) return Fail(error, "the file is not an ISO 10303-21 file");
  step_text = bytes;
  if (kind) *kind = IfcContainer::Step;
  return true;
}

}  // namespace dino8::kernel
