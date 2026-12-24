// SQ16 drafting: building a selection set by object type and property filter (include/dino8/kernel/cad2d_sq16_select.h). Every expected set is worked out on paper from the
// drawing listed in the comment of the test; none is read back from the code under test.
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq16_select.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::cad2d::sq16;
using Ids = std::vector<int>;

QObject Circle(int id, const char* layer, double r, double color) {
  QObject o;
  o.id = id;
  o.type = "CIRCLE";
  o.props["LAYER"] = PropValue::Text(layer);
  o.props["RADIUS"] = PropValue::Num(r);
  o.props["COLOR"] = PropValue::Num(color);
  return o;
}
QObject Line(int id, const char* layer, double len, double color) {
  QObject o;
  o.id = id;
  o.type = "LINE";
  o.props["LAYER"] = PropValue::Text(layer);
  o.props["LENGTH"] = PropValue::Num(len);
  o.props["COLOR"] = PropValue::Num(color);
  return o;
}
QObject Text(int id, const char* layer, double h, const char* content) {
  QObject o;
  o.id = id;
  o.type = "TEXT";
  o.props["LAYER"] = PropValue::Text(layer);
  o.props["HEIGHT"] = PropValue::Num(h);
  o.props["CONTENTS"] = PropValue::Text(content);
  return o;
}
// The drawing: 1 circle WALLS r 3 colour 1; 2 circle WALLS r 5.5 colour 2; 3 circle Doors r 8 colour 1; 4 line WALLS length 10 colour 1; 5 line Doors length 4 colour 3; 6 text Notes height 2.5 "Front Door";
// 7 text NOTES height 1 "Door mat"; 8 text Notes height 2.5 "Window"; 9 circle Furn r 5 colour 3; 10 line Furn length 5 colour 2.
std::vector<QObject> Drawing() {
  return {Circle(1, "WALLS", 3, 1), Circle(2, "WALLS", 5.5, 2), Circle(3, "Doors", 8, 1), Line(4, "WALLS", 10, 1), Line(5, "Doors", 4, 3),
          Text(6, "Notes", 2.5, "Front Door"), Text(7, "NOTES", 1, "Door mat"), Text(8, "Notes", 2.5, "Window"), Circle(9, "Furn", 5, 3), Line(10, "Furn", 5, 2)};
}
QFilter F(const char* type, const char* prop, QOp op, PropValue v) {
  QFilter f;
  f.type = type;
  f.prop = prop;
  f.op = op;
  f.value = v;
  return f;
}
bool Sel(const QFilter& f, const QOptions& o, const Ids& current, const Ids& want) {
  Ids out{-1};
  return QuickSelect(Drawing(), current, f, o, out) && out == want;
}

// D8-AUTOCAD-MODIFY-0031: "Build a selection set from a drawing or current selection by object type and property filter using Equals, Not Equal To, Greater Than, Less Than or Wildcard Match, either including
// or excluding matches and either replacing or appending to the current set."
// The drawing is listed above (ten objects). By hand, whole drawing, include, replace: circles with radius > 5: {2 (5.5), 3 (8)} and not 9 (exactly 5); radius < 5: {1}; < 5.5: {1, 9}; = 5: {9}; <> 5: {1, 2, 3} (lines and text
// have no radius). Any type, colour = 1: {1, 3, 4}; colour <> 1: {2, 5, 9, 10} (text has no colour). Layer = "walls" (any case): {1, 2, 4}; with the type line: {4}; layer <> "WALLS" over all types: {3,5,6,7,8,9,10}. Wildcard on the
// contents: "*door*" {6, 7}; "Front*" {6}; "?indow" {8}; "Door" alone (no wildcard, whole text must match) {}; layer wildcard "N*" {6, 7, 8}. Select all of a type: text {6, 7, 8}, no type {1..10}. Type names in any
// case: "circle" and "Circle". A property no object has: {}. Exclude (the new set holds everything else that was looked at): circles with radius > 5 excluded gives the other eight {1, 4, 5, 6, 7, 8, 9, 10}.
// Looking only at the current selection {1, 2, 4, 9}: radius > 5 included {2}; excluded {1, 4, 9} (3 was not looked at); text contents "*" included {} and excluded {1,2,4,9}. Appending to the current selection {4, 5}: circles
// with radius > 5 give {2, 3, 4, 5} (replacing: {2, 3}); excluded and appended to {4}: {1, 4, 5, 6, 7, 8, 9, 10}; included and appended to {} is the plain result. An id of the selection that is not in the drawing (99) is ignored.
// Refused (the output left alone): Greater or Less with a text value; Wildcard with a number. A number matches when it differs by at most 1e-9: radius = 5.0000000001 gives {9}; 5.00000001 gives {}.
D8_EXTRA_TEST(Sq16QuickSelectByTypeAndProperty) {
  const QOptions inc;
  d8test::Check(Sel(F("CIRCLE", "radius", QOp::Greater, PropValue::Num(5)), inc, {}, {2, 3}), "circles with radius > 5: 2 and 3, not 9 (exactly 5)");
  d8test::Check(Sel(F("CIRCLE", "radius", QOp::Less, PropValue::Num(5)), inc, {}, {1}) && Sel(F("CIRCLE", "radius", QOp::Less, PropValue::Num(5.5)), inc, {}, {1, 9}), "radius < 5: 1; radius < 5.5: 1 and 9");
  d8test::Check(Sel(F("CIRCLE", "radius", QOp::Equals, PropValue::Num(5)), inc, {}, {9}) && Sel(F("CIRCLE", "radius", QOp::NotEqual, PropValue::Num(5)), inc, {}, {1, 2, 3}), "radius = 5: 9; radius <> 5: 1, 2, 3");
  d8test::Check(Sel(F("", "color", QOp::Equals, PropValue::Num(1)), inc, {}, {1, 3, 4}) && Sel(F("", "color", QOp::NotEqual, PropValue::Num(1)), inc, {}, {2, 5, 9, 10}), "any type, colour = 1: 1, 3, 4; colour <> 1: 2, 5, 9, 10");
  d8test::Check(Sel(F("", "layer", QOp::Equals, PropValue::Text("walls")), inc, {}, {1, 2, 4}) && Sel(F("LINE", "layer", QOp::Equals, PropValue::Text("WALLS")), inc, {}, {4}) &&
                    Sel(F("", "layer", QOp::NotEqual, PropValue::Text("WALLS")), inc, {}, {3, 5, 6, 7, 8, 9, 10}),
                "layer = walls (any case): 1, 2, 4; lines only: 4; layer <> WALLS: the other seven");
  d8test::Check(Sel(F("", "contents", QOp::Wildcard, PropValue::Text("*door*")), inc, {}, {6, 7}) && Sel(F("", "contents", QOp::Wildcard, PropValue::Text("Front*")), inc, {}, {6}) &&
                    Sel(F("", "contents", QOp::Wildcard, PropValue::Text("?indow")), inc, {}, {8}) && Sel(F("", "contents", QOp::Wildcard, PropValue::Text("Door")), inc, {}, {}) &&
                    Sel(F("", "layer", QOp::Wildcard, PropValue::Text("N*")), inc, {}, {6, 7, 8}),
                "wildcards: *door* 6, 7; Front* 6; ?indow 8; Door alone none; layer N* 6, 7, 8");
  d8test::Check(Sel(F("TEXT", "", QOp::All, PropValue()), inc, {}, {6, 7, 8}) && Sel(F("", "", QOp::All, PropValue()), inc, {}, {1, 2, 3, 4, 5, 6, 7, 8, 9, 10}) && Sel(F("circle", "", QOp::All, PropValue()), inc, {}, {1, 2, 3, 9}) &&
                    Sel(F("Hatch", "", QOp::All, PropValue()), inc, {}, {}),
                "all of a type: text 6, 7, 8; every object; circles in any case 1, 2, 3, 9; a type that is not there none");
  d8test::Check(Sel(F("", "weight", QOp::Equals, PropValue::Num(1)), inc, {}, {}) && Sel(F("CIRCLE", "length", QOp::Greater, PropValue::Num(0)), inc, {}, {}), "a property no object of the type has: nothing");
  QOptions exc;
  exc.exclude = true;
  d8test::Check(Sel(F("CIRCLE", "radius", QOp::Greater, PropValue::Num(5)), exc, {}, {1, 4, 5, 6, 7, 8, 9, 10}), "excluded: the other eight objects");
  QOptions sel_inc, sel_exc;
  sel_inc.apply_to_selection = true;
  sel_exc.apply_to_selection = true;
  sel_exc.exclude = true;
  d8test::Check(Sel(F("CIRCLE", "radius", QOp::Greater, PropValue::Num(5)), sel_inc, {1, 2, 4, 9}, {2}) && Sel(F("CIRCLE", "radius", QOp::Greater, PropValue::Num(5)), sel_exc, {1, 2, 4, 9}, {1, 4, 9}), "within the selection {1,2,4,9}: included 2, excluded 1, 4, 9");
  d8test::Check(Sel(F("TEXT", "contents", QOp::Wildcard, PropValue::Text("*")), sel_inc, {1, 2, 4, 9}, {}) && Sel(F("TEXT", "contents", QOp::Wildcard, PropValue::Text("*")), sel_exc, {1, 2, 4, 9}, {1, 2, 4, 9}), "no text in the selection: included none, excluded all four");
  d8test::Check(Sel(F("CIRCLE", "radius", QOp::Greater, PropValue::Num(5)), sel_inc, {99, 2}, {2}) && Sel(F("", "", QOp::All, PropValue()), sel_inc, {99}, {}), "an id that is not in the drawing is ignored");
  QOptions app, app_exc, app_sel;
  app.append = true;
  app_exc.append = true;
  app_exc.exclude = true;
  app_sel.append = true;
  app_sel.apply_to_selection = true;
  d8test::Check(Sel(F("CIRCLE", "radius", QOp::Greater, PropValue::Num(5)), app, {4, 5}, {2, 3, 4, 5}) && Sel(F("CIRCLE", "radius", QOp::Greater, PropValue::Num(5)), inc, {4, 5}, {2, 3}), "appended to {4, 5}: 2, 3, 4, 5; replacing: 2, 3");
  d8test::Check(Sel(F("CIRCLE", "radius", QOp::Greater, PropValue::Num(5)), app_exc, {4}, {1, 4, 5, 6, 7, 8, 9, 10}) && Sel(F("CIRCLE", "radius", QOp::Greater, PropValue::Num(5)), app_exc, {2}, {1, 2, 4, 5, 6, 7, 8, 9, 10}),
                "excluded and appended: the other eight plus the selection (2 is added back)");
  d8test::Check(Sel(F("CIRCLE", "radius", QOp::Greater, PropValue::Num(5)), app, {}, {2, 3}) && Sel(F("CIRCLE", "radius", QOp::Greater, PropValue::Num(5)), app_sel, {1, 3, 4}, {1, 3, 4}), "appending to nothing is the plain result; looking at {1,3,4} and appending keeps them");
  d8test::Check(Sel(F("CIRCLE", "radius", QOp::Equals, PropValue::Num(5.0000000001)), inc, {}, {9}) && Sel(F("CIRCLE", "radius", QOp::Equals, PropValue::Num(5.00000001)), inc, {}, {}), "numbers equal within 1e-9");
  Ids out{-5, -6};
  d8test::Check(!QuickSelect(Drawing(), {}, F("", "layer", QOp::Greater, PropValue::Text("A")), inc, out) && !QuickSelect(Drawing(), {}, F("", "layer", QOp::Less, PropValue::Text("A")), inc, out) &&
                    !QuickSelect(Drawing(), {}, F("", "radius", QOp::Wildcard, PropValue::Num(5)), inc, out) && out == Ids({-5, -6}),
                "Greater and Less with text, Wildcard with a number: refused, the output stays");
  d8test::Check(Sel(F("", "layer", QOp::Equals, PropValue::Num(1)), inc, {}, {}) && Sel(F("", "radius", QOp::Equals, PropValue::Text("5")), inc, {}, {}) && Sel(F("", "color", QOp::NotEqual, PropValue::Text("x")), inc, {}, {}) &&
                    Sel(F("", "layer", QOp::NotEqual, PropValue::Num(5)), inc, {}, {}),
                "a value of the wrong kind matches nothing, not even with the not-equal operator");
}

}  // namespace
