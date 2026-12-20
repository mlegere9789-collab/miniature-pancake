#pragma once

// SQ12 drafting, the current text style (header only, namespace dino8::kernel::cad2d::sq12): new text takes the style named by TEXTSTYLE.
// The styles themselves (font, line spacing, justification, colour, overrides per text) are the TextStyleLibrary of cad2d_ann.h.
// Written from the stated behaviour of the feature; no vendor code or text.

#include <string>

#include "dino8/kernel/cad2d_ann.h"
#include "dino8/kernel/cad2d_sysvars.h"

namespace dino8::kernel::cad2d::sq12 {

// Makes a style the current one for new text. Refused (TEXTSTYLE unchanged) for a name the library does not have.
inline bool SetCurrentTextStyle(sv::Store& s, const TextStyleLibrary& lib, const std::string& name) {
  if (!lib.Has(name)) return false;
  return s.SetText("TEXTSTYLE", name) == sv::Res::Ok;
}
// A new text object of the given use: it uses the current style, or STANDARD when the current style no longer exists, and has no overrides.
inline StyledText NewText(const sv::Store& s, const TextStyleLibrary& lib, TextUse use) {
  StyledText t;
  t.use = use;
  const std::string cur = s.Str("TEXTSTYLE");
  t.style = lib.Has(cur) ? cur : "STANDARD";
  return t;
}

}  // namespace dino8::kernel::cad2d::sq12
