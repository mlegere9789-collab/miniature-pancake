#include "dino8/kernel/sq17_bim_classify.h"

namespace dino8::kernel::sq17 {

std::vector<int> FindByClassification(const std::vector<IfcElementSpec>& elements, std::optional<bool> load_bearing, std::optional<bool> exterior) {
  std::vector<int> out;
  for (size_t i = 0; i < elements.size(); ++i) {
    const IfcElementSpec& e = elements[i];
    if (load_bearing && (!e.load_bearing || *e.load_bearing != *load_bearing)) continue;
    if (exterior && (!e.exterior || *e.exterior != *exterior)) continue;
    out.push_back(static_cast<int>(i));
  }
  return out;
}

}  // namespace dino8::kernel::sq17
