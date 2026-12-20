// SQ12 drafting: named text styles selected as the current style for new text, style changes reaching every text that uses the style, and per-text
// overrides (D8-AUTOCAD-TEXT-0065); kernel headers cad2d_sq12_text.h and cad2d_ann.h. Expected values are written by hand from the statement.
#include <string>

#include "dino8/kernel/cad2d_sq12_text.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace s12 = dino8::kernel::cad2d::sq12;

std::string Eff(const c2::TextStyleLibrary& lib, const c2::StyledText& t, const char* prop) {
  std::string v = "?";
  if (!lib.Effective(t, prop, v)) return "!";
  return v;
}
c2::StyleDef Def(const char* font, double spacing, const char* just, int color) {
  c2::StyleDef d;
  d.font = font;
  d.line_spacing = spacing;
  d.justification = just;
  d.color = color;
  return d;
}

// D8-AUTOCAD-TEXT-0065 (narrowed): named text styles hold font, line spacing, justification and colour; one is current for new text (TEXTSTYLE,
// default Standard); changing a style changes every text that uses it; a single text can override one property; STANDARD always exists.
// Library: STANDARD (Arial, spacing 1, left, colour 7), NOTES (Courier, 1.5, center, 3), TITLE (Times, 2, right, 1).
//  Before anything is chosen new text uses Standard: Arial, 1, left, 7. After choosing NOTES (any case): new text is Courier, 1.5, center, 3.
//  Modify NOTES to (Mono, 1.25, left, 5): the two texts made earlier and the one made later all show Mono, 1.25, left, 5; a TITLE text stays Times, 2, right, 1.
//  Override the font of one text to Serif: that text shows Serif with the other three properties from NOTES; the other NOTES texts show Mono; after another
//  Modify of NOTES the override stays and the other properties follow.
//  Delete NOTES: a text that used it falls back to STANDARD (Arial); new text then uses STANDARD too, although TEXTSTYLE still names NOTES.
//  Refused: a second NOTES (any case), a style with an empty font, spacing 0 or -1, justification "top", colour 0 or 256; current style unknown (TEXTSTYLE unchanged);
//  deleting STANDARD or an unknown style; override of an unknown property or with an empty value.
D8_EXTRA_TEST(Sq12DraftingCurrentTextStyle) {
  c2::TextStyleLibrary lib;
  c2::sv::Store s(false);
  d8test::Check(s.Str("TEXTSTYLE") == "Standard" && lib.Has("STANDARD") && lib.Has("Standard"), "TEXTSTYLE starts as Standard and the library has STANDARD");
  c2::StyledText t0 = s12::NewText(s, lib, c2::TextUse::Note);
  d8test::Check(Eff(lib, t0, "font") == "Arial" && Eff(lib, t0, "line_spacing") == "1" && Eff(lib, t0, "justification") == "left" && Eff(lib, t0, "color") == "7" && t0.overrides.empty() && t0.use == c2::TextUse::Note,
                "new text before any choice: Standard (Arial, 1, left, 7)");
  d8test::Check(Eff(lib, t0, "weight") == "!" && Eff(lib, t0, "") == "!", "a property that styles do not have has no value");
  d8test::Check(lib.Create("NOTES", Def("Courier", 1.5, "center", 3)) && lib.Create("TITLE", Def("Times", 2, "right", 1)), "two styles are created");
  d8test::Check(!lib.Create("notes", Def("Mono", 1, "left", 2)) && !lib.Create("BAD1", Def("", 1, "left", 2)) && !lib.Create("BAD2", Def("A", 0, "left", 2)) && !lib.Create("BAD3", Def("A", -1, "left", 2)) &&
                    !lib.Create("BAD4", Def("A", 1, "top", 2)) && !lib.Create("BAD5", Def("A", 1, "left", 0)) && !lib.Create("BAD6", Def("A", 1, "left", 256)) && !lib.Create("", Def("A", 1, "left", 2)) && !lib.Has("BAD1") && !lib.Has("notes2"),
                "a second NOTES in any case and invalid definitions are refused");
  d8test::Check(!s12::SetCurrentTextStyle(s, lib, "NOSUCH") && s.Str("TEXTSTYLE") == "Standard", "an unknown style cannot be made current");
  const c2::StyledText before = s12::NewText(s, lib, c2::TextUse::Note);
  d8test::Check(s12::SetCurrentTextStyle(s, lib, "notes") && s.Str("TEXTSTYLE") == "notes", "NOTES (written in lower case) becomes current");
  c2::StyledText a = s12::NewText(s, lib, c2::TextUse::Note), b = s12::NewText(s, lib, c2::TextUse::Dimension);
  d8test::Check(Eff(lib, a, "font") == "Courier" && Eff(lib, a, "line_spacing") == "1.5" && Eff(lib, a, "justification") == "center" && Eff(lib, a, "color") == "3" && b.use == c2::TextUse::Dimension && Eff(lib, b, "font") == "Courier",
                "new text now uses NOTES: Courier, 1.5, center, 3");
  d8test::Check(Eff(lib, before, "font") == "Arial", "text made before the choice stays on Standard");
  c2::StyledText title;
  title.style = "TITLE";
  d8test::Check(Eff(lib, title, "font") == "Times" && Eff(lib, title, "line_spacing") == "2" && Eff(lib, title, "justification") == "right" && Eff(lib, title, "color") == "1", "TITLE text: Times, 2, right, 1");
  // a change of the style reaches every text, earlier or later
  d8test::Check(lib.Modify("NOTES", Def("Mono", 1.25, "left", 5)) && !lib.Modify("NOSUCH", Def("Mono", 1, "left", 5)) && !lib.Modify("NOTES", Def("", 1, "left", 5)), "NOTES is modified; an unknown style and an invalid definition are refused");
  c2::StyledText c = s12::NewText(s, lib, c2::TextUse::Table);
  for (const c2::StyledText* t : {static_cast<const c2::StyledText*>(&a), static_cast<const c2::StyledText*>(&b), static_cast<const c2::StyledText*>(&c)})
    d8test::Check(Eff(lib, *t, "font") == "Mono" && Eff(lib, *t, "line_spacing") == "1.25" && Eff(lib, *t, "justification") == "left" && Eff(lib, *t, "color") == "5", "every NOTES text shows the modified style");
  d8test::Check(Eff(lib, title, "font") == "Times" && Eff(lib, title, "color") == "1" && Eff(lib, before, "font") == "Arial", "texts of other styles are not changed");
  // overrides
  d8test::Check(c2::TextStyleLibrary::SetOverride(a, "font", "Serif") && Eff(lib, a, "font") == "Serif" && Eff(lib, a, "line_spacing") == "1.25" && Eff(lib, a, "justification") == "left" && Eff(lib, a, "color") == "5", "one text overrides its font only");
  d8test::Check(Eff(lib, b, "font") == "Mono" && Eff(lib, c, "font") == "Mono", "the other texts are not affected");
  d8test::Check(lib.Modify("NOTES", Def("Mono2", 3, "right", 9)) && Eff(lib, a, "font") == "Serif" && Eff(lib, a, "line_spacing") == "3" && Eff(lib, a, "justification") == "right" && Eff(lib, a, "color") == "9" && Eff(lib, b, "font") == "Mono2",
                "after another change the override stays and the other properties follow");
  d8test::Check(!c2::TextStyleLibrary::SetOverride(a, "weight", "bold") && !c2::TextStyleLibrary::SetOverride(a, "color", "") && Eff(lib, a, "color") == "9", "an unknown property and an empty value are refused");
  d8test::Check(c2::TextStyleLibrary::SetOverride(a, "color", "2") && Eff(lib, a, "color") == "2" && Eff(lib, a, "font") == "Serif", "a second override on the same text");
  // deleting
  d8test::Check(!lib.Delete("STANDARD") && !lib.Delete("NOSUCH") && lib.Has("STANDARD"), "STANDARD and unknown styles cannot be deleted");
  d8test::Check(lib.Delete("NOTES") && !lib.Has("NOTES") && Eff(lib, b, "font") == "Arial" && Eff(lib, b, "color") == "7", "after NOTES is deleted its texts show STANDARD");
  const c2::StyledText d = s12::NewText(s, lib, c2::TextUse::Note);
  d8test::Check(s.Str("TEXTSTYLE") == "notes" && d.style == "STANDARD" && Eff(lib, d, "font") == "Arial", "new text uses STANDARD when the current style no longer exists");
  d8test::Check(s12::SetCurrentTextStyle(s, lib, "TITLE") && s12::NewText(s, lib, c2::TextUse::Leader).style == "TITLE" && s12::NewText(s, lib, c2::TextUse::Leader).use == c2::TextUse::Leader, "TITLE can be made current");
}

}  // namespace
