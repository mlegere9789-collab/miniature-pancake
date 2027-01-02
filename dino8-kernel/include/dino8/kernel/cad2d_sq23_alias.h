#pragma once

// SQ23 drafting: a further twenty-five command aliases for the drafting command set (header only, namespace dino8::kernel::cad2d::sq23).
// AliasTable (cad2d_sq11_text.h) reads the plain "ALIAS, *COMMAND" layout of a program-parameters file. ShippedPgpText() and FullShippedPgpText()
// keep their earlier content (core six + nineteen drafting + twenty editing aliases); AllShippedPgpText() adds the aliases below to them.

#include <string>

#include "dino8/kernel/cad2d_sq11_text.h"

namespace dino8::kernel::cad2d::sq23 {

inline const char* LeaderPlotAliasPgpText() {
  return "; more command aliases of Dino 8 (leaders, dimensions, properties, construction and edit commands)\n"
         "3P,  *3DPOLY\n"
         "BR,  *BREAK\n"
         "CP,  *COPY\n"
         "DAN, *DIMANGULAR\n"
         "DBA, *DIMBASELINE\n"
         "DCO, *DIMCONTINUE\n"
         "DOR, *DIMORDINATE\n"
         "H,   *HATCH\n"
         "I,   *INSERT\n"
         "LE,  *QLEADER\n"
         "ML,  *MLINE\n"
         "MLD, *MLEADER\n"
         "MT,  *MTEXT\n"
         "O,   *OFFSET\n"
         "POL, *POLYGON\n"
         "PR,  *PROPERTIES\n"
         "PRCLOSE, *PROPERTIESCLOSE\n"
         "RE,  *REGEN\n"
         "SC,  *SCALE\n"
         "SE,  *DSETTINGS\n"
         "SHA, *SHADEMODE\n"
         "SL,  *SLICE\n"
         "SPL, *SPLINE\n"
         "UC,  *UCSMAN\n"
         "XL,  *XLINE\n";
}
// Every alias Dino 8 ships: the core, drafting and editing lists followed by this one.
inline std::string AllShippedPgpText() { return sq11::FullShippedPgpText() + LeaderPlotAliasPgpText(); }

}  // namespace dino8::kernel::cad2d::sq23
