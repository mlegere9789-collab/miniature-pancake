#pragma once

// Census 35 drafting: thirty more command aliases (header only, namespace dino8::kernel::cad2d::censusthirtyfivealias).
// The text uses the plain "ALIAS, *COMMAND" layout that AliasTable (cad2d_sq11_text.h) reads. EveryShippedPgpText() is the whole shipped
// alias list: everything of sq23::AllShippedPgpText() followed by the aliases below.

#include <string>

#include "dino8/kernel/cad2d_sq23_alias.h"

namespace dino8::kernel::cad2d::censusthirtyfivealias {

inline const char* ModifyAliasPgpText() {
  return "; thirty more command aliases of Dino 8 (array, attribute, boundary, copy, dimension, text and modify commands)\n"
         "AR, *ARRAY\n"
         "ATT, *ATTDEF\n"
         "ATE, *ATTEDIT\n"
         "BO, *BOUNDARY\n"
         "CH, *PROPERTIES\n"
         "CO, *COPY\n"
         "DAL, *DIMALIGNED\n"
         "DI, *DIST\n"
         "DIV, *DIVIDE\n"
         "DO, *DONUT\n"
         "DR, *DRAWORDER\n"
         "DRA, *DIMRADIUS\n"
         "DT, *TEXT\n"
         "EL, *ELLIPSE\n"
         "EXT, *EXTRUDE\n"
         "GR, *DDGRIPS\n"
         "HE, *HATCHEDIT\n"
         "HI, *HIDE\n"
         "IAT, *IMAGEATTACH\n"
         "ICL, *IMAGECLIP\n"
         "IM, *IMAGE\n"
         "INF, *INTERFERE\n"
         "IO, *INSERTOBJ\n"
         "LA, *LAYER\n"
         "LT, *LINETYPE\n"
         "LW, *LWEIGHT\n"
         "MA, *MATCHPROP\n"
         "ME, *MEASURE\n"
         "MI, *MIRROR\n"
         "MO, *PROPERTIES\n";
}
// Every alias Dino 8 ships.
inline std::string EveryShippedPgpText() { return sq23::AllShippedPgpText() + ModifyAliasPgpText(); }

}  // namespace dino8::kernel::cad2d::censusthirtyfivealias
