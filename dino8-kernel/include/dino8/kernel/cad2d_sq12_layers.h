#pragma once

// SQ12 drafting, layers of reference drawings (header only, namespace dino8::kernel::cad2d::sq12): the properties of the layers that come from
// an attached reference drawing can be overridden in the host drawing (visibility, colour, linetype, lineweight, plot style). VISRETAIN decides
// whether the overrides are kept in the host drawing and survive a reload of the reference (1) or are dropped so that every property comes
// from the reference again (0); the description of a layer is always kept.
// Written from the stated behaviour of the feature; no vendor code or text.

#include <map>
#include <optional>
#include <string>

#include "dino8/kernel/cad2d_sysvars.h"

namespace dino8::kernel::cad2d::sq12 {

struct LayerProps {
  bool visible = true;
  std::string color = "7", linetype = "CONTINUOUS", plotstyle = "Normal", description;
  int lineweight = -3;
};
struct LayerOverride {
  std::optional<bool> visible;
  std::optional<std::string> color, linetype, plotstyle;
  std::optional<int> lineweight;
  bool Any() const { return visible || color || linetype || plotstyle || lineweight; }
};
class XrefLayers {
 public:
  // Attaches a reference drawing with its layers; nothing is overridden.
  void Attach(const std::map<std::string, LayerProps>& source) {
    source_ = source;
    overrides_.clear();
    descriptions_.clear();
  }
  // Overrides properties of a layer of the reference: every property that is set in `o` replaces an earlier override of that property.
  // Refused for a layer that the reference does not have.
  bool SetOverride(const std::string& layer, const LayerOverride& o) {
    if (!source_.count(layer)) return false;
    LayerOverride& t = overrides_[layer];
    if (o.visible) t.visible = o.visible;
    if (o.color) t.color = o.color;
    if (o.linetype) t.linetype = o.linetype;
    if (o.plotstyle) t.plotstyle = o.plotstyle;
    if (o.lineweight) t.lineweight = o.lineweight;
    return true;
  }
  bool SetDescription(const std::string& layer, const std::string& text) {
    if (!source_.count(layer)) return false;
    descriptions_[layer] = text;
    return true;
  }
  // The properties as the host shows them: the reference's value unless the host overrides it; the description set in the host wins.
  bool Effective(const std::string& layer, LayerProps& out) const {
    const auto it = source_.find(layer);
    if (it == source_.end()) return false;
    out = it->second;
    const auto ov = overrides_.find(layer);
    if (ov != overrides_.end()) {
      if (ov->second.visible) out.visible = *ov->second.visible;
      if (ov->second.color) out.color = *ov->second.color;
      if (ov->second.linetype) out.linetype = *ov->second.linetype;
      if (ov->second.plotstyle) out.plotstyle = *ov->second.plotstyle;
      if (ov->second.lineweight) out.lineweight = *ov->second.lineweight;
    }
    const auto d = descriptions_.find(layer);
    if (d != descriptions_.end()) out.description = d->second;
    return true;
  }
  // The reference drawing changed on disk and is loaded again. With VISRETAIN 1 the overrides of the layers that are still there stay; with 0
  // all overrides are dropped. Overrides and descriptions of layers that are gone from the reference are dropped in either case.
  void Reload(const std::map<std::string, LayerProps>& source, const sv::Store& s) {
    source_ = source;
    const bool keep = s.Num("VISRETAIN") == 1;
    for (auto it = overrides_.begin(); it != overrides_.end();) {
      if (!keep || !source_.count(it->first)) it = overrides_.erase(it);
      else ++it;
    }
    for (auto it = descriptions_.begin(); it != descriptions_.end();) {
      if (!source_.count(it->first)) it = descriptions_.erase(it);
      else ++it;
    }
  }
  // What the host drawing stores about the overrides: all of them with VISRETAIN 1, none with 0.
  std::map<std::string, LayerOverride> HostRecord(const sv::Store& s) const {
    if (s.Num("VISRETAIN") == 1) return overrides_;
    return {};
  }
  void RestoreHost(const std::map<std::string, LayerOverride>& rec) {
    overrides_.clear();
    for (const auto& kv : rec)
      if (source_.count(kv.first) && kv.second.Any()) overrides_[kv.first] = kv.second;
  }

  // The descriptions are stored whatever VISRETAIN is.
  std::map<std::string, std::string> HostDescriptions() const { return descriptions_; }
  void RestoreDescriptions(const std::map<std::string, std::string>& d) {
    descriptions_.clear();
    for (const auto& kv : d)
      if (source_.count(kv.first)) descriptions_[kv.first] = kv.second;
  }

 private:
  std::map<std::string, LayerProps> source_;
  std::map<std::string, LayerOverride> overrides_;
  std::map<std::string, std::string> descriptions_;
};

}  // namespace dino8::kernel::cad2d::sq12
