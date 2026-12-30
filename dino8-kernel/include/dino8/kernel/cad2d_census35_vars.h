#pragma once

// Census 35 drafting: twenty-eight more system variables for the registry of cad2d_sysvars.h (header only, namespace
// dino8::kernel::cad2d::sv::censusthirtyfivevars). Each has a type, a default, an inclusive range, a read-only flag and a
// drawing-saved flag. cad2d_sysvars.h appends Defs() to its table, so the Store set/get/save/reload rules apply unchanged.

#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sysvars.h"

namespace dino8::kernel::cad2d::sv::censusthirtyfivevars {

// A name for a style: surrounding blanks are removed; an empty name is refused.
inline bool StyleName(const std::string& in, std::string& out) {
  out = Trim(in);
  return !out.empty();
}

inline std::vector<Def> Defs() {
  return {
      // switches stored in the drawing
      MkInt("ATTDIA", 1).Min(0).Max(1).Saved(),
      MkInt("ATTMULTI", 1).Min(0).Max(1).Saved(),
      MkInt("BLIPMODE", 0).Min(0).Max(1).Saved(),
      MkInt("CAMERADISPLAY", 0).Min(0).Max(1).Saved(),
      MkInt("COMPASS", 0).Min(0).Max(1).Saved(),
      MkInt("DEFAULTLIGHTING", 1).Min(0).Max(1).Saved(),
      MkInt("QTEXTMODE", 0).Min(0).Max(1).Saved(),
      // counts and sizes stored in the drawing
      MkInt("GRIDMAJOR", 4).Min(1).Max(100).Saved(),
      MkInt("HALOGAP", 1).Min(0).Max(100).Saved(),
      MkReal("CAMERAHEIGHT", 0).Min(0).Saved(),
      MkReal("LENSLENGTH", 50).Min(1).Max(1000).Saved(),
      MkText("CMLSTYLE", "STANDARD").TextRule(StyleName).Saved(),
      // session switches and settings
      MkInt("ATTREQ", 1).Min(0).Max(1),
      MkInt("CALCINPUT", 1).Min(0).Max(1),
      MkInt("GRIPTIPS", 1).Min(0).Max(1),
      MkInt("HPDOUBLE", 0).Min(0).Max(1),
      MkInt("IMAGEHLT", 0).Min(0).Max(1),
      MkInt("MENUBAR", 0).Min(0).Max(1),
      MkInt("EXPERT", 0).Min(0).Max(5),
      MkInt("MTEXTTOOLBAR", 2).Min(0).Max(2),
      MkInt("OLEHIDE", 0).Min(0).Max(3),
      MkInt("CURSORSIZE", 10).Min(1).Max(100),
      MkInt("GRIPSIZE", 6).Min(1).Max(255),
      MkInt("RASTERDPI", 300).Min(100).Max(32767),
      MkReal("CIRCLERAD", 0).Min(0),
      MkReal("DONUTID", 0.5).Min(0),
      MkReal("DONUTOD", 1).MinExcl(0),
      // read-only
      MkText("PRODUCT", "Dino 8").Ro(),
  };
}

// Appends this registry part to the base table.
inline std::vector<Def> Append(std::vector<Def> base) {
  const std::vector<Def> more = Defs();
  base.insert(base.end(), more.begin(), more.end());
  return base;
}

}  // namespace dino8::kernel::cad2d::sv::censusthirtyfivevars
