// Geometry-node models (census 17): scene time, edge paths to curves, duplicating elements, attribute-name operations (remove, rename), named
// attribute read and store, curve and smooth-shading fields, and comma-separated-text import. Pure data in, pure data out, so a table can drive
// every function. Each function states its model in the comment above it; invalid input is refused with std::invalid_argument.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace dino8::kernel::geonodes_census17 {

struct SceneClock {
  double frame = 0;
  double seconds = 0;
};
struct Duplicated {
  std::vector<int> source;  // per output element, the number of the input element it copies
  std::vector<int> copy;    // per output element, which copy of its source it is (0, 1, ...)
};
struct NamedAttribute {
  bool exists = false;
  std::vector<double> values;
};
struct NamedAttributeTable {
  std::vector<std::string> names;
  std::vector<std::vector<double>> columns;  // one column per name, every column as long as the element count
};
struct CsvTable {
  std::vector<std::string> header;
  std::vector<std::vector<std::string>> rows;
};

SceneClock SceneTimeAt(double frame, double fps, double fps_base);

std::vector<std::vector<int>> EdgePathsToCurves(const std::vector<int>& next_vertex, const std::vector<char>& start);
Duplicated DuplicateElements(const std::vector<char>& selection, const std::vector<int>& amount);

std::vector<std::string> RemoveNamedAttributes(const std::vector<std::string>& names, const std::string& pattern);
std::vector<std::string> RenameAttribute(const std::vector<std::string>& names, const std::string& from, const std::string& to);
NamedAttribute NamedAttributeField(const NamedAttributeTable& table, const std::string& name, std::size_t count, double fallback);
std::vector<double> StoreNamedAttribute(const NamedAttributeTable& table, const std::string& name, const std::vector<char>& selection, const std::vector<double>& value);

std::vector<double> CurveTiltField(bool present, const std::vector<double>& stored, std::size_t count);
std::vector<double> NurbsWeightField(bool present, const std::vector<double>& stored, std::size_t count);
std::vector<int> NurbsOrderField(bool present, const std::vector<int>& stored, std::size_t count);
std::vector<int> SplineResolutionField(bool present, const std::vector<int>& stored, std::size_t count);
std::vector<double> SetCurveTilt(bool present, const std::vector<double>& stored, const std::vector<char>& selection, const std::vector<double>& value);
std::vector<double> SetNurbsWeight(bool present, const std::vector<double>& stored, const std::vector<char>& selection, const std::vector<double>& value);

std::vector<char> SmoothField(bool present, const std::vector<char>& sharp, std::size_t count);
std::vector<char> SetShadeSmooth(bool present, const std::vector<char>& sharp, const std::vector<char>& selection, const std::vector<char>& smooth);

CsvTable ImportCsv(const std::string& text, char delimiter);

}  // namespace dino8::kernel::geonodes_census17
