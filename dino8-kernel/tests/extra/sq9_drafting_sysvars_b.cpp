// SQ9 drafting squad, group B of system-variable rows (kernel header cad2d_sysvars.h): fillet and chamfer defaults, point display, linetype scales and
// the defaults of new objects. Expected values come from the row statements or from the arithmetic written above each test.
#include <cmath>
#include <set>
#include <string>

#include "sq9_drafting_support.h"

namespace {

using namespace sq9;

// D8-AUTOCAD-SYSVAR-0011 (narrowed): FILLETRAD (default 0) is the 2D fillet radius and is updated by the fillet command; FILLETRAD3D (default 1) is the 3D
// fillet radius; CHAMFERA and CHAMFERB are the two chamfer distances when CHAMMODE is 0 (default); CHAMFERC and CHAMFERD are the length and the angle when CHAMMODE is 1;
// the radii and distances are not negative and are saved in the drawing. Paper check of the length-and-angle form: C = 10, angle 30 degrees: first leg 10, second leg
// 10 tan 30 = 10 / sqrt 3 = 5.7735026918962575; angle 45 gives 10; angle 0 gives a zero second leg; 90 degrees or more (and a negative angle) has no chamfer.
D8_EXTRA_TEST(Sq9DraftingFilletChamferDefaults) {
  ExpectRegistryBasics();
  ExpectDefault("FILLETRAD", 0, 0);
  ExpectDefault("FILLETRAD3D", 1, 1);
  ExpectDefault("CHAMFERA", 0, 0);
  ExpectDefault("CHAMFERB", 0, 0);
  ExpectDefault("CHAMFERC", 0, 0);
  ExpectDefault("CHAMFERD", 0, 0);
  ExpectDefault("CHAMMODE", 0, 0);
  ExpectRange("FILLETRAD", 0, kNoLimit, 0.001);
  ExpectRange("FILLETRAD3D", 0, kNoLimit, 0.001);
  ExpectRange("CHAMFERA", 0, kNoLimit, 0.001);
  ExpectRange("CHAMFERB", 0, kNoLimit, 0.001);
  ExpectRange("CHAMFERC", 0, kNoLimit, 0.001);
  ExpectRange("CHAMMODE", 0, 1, 1);
  ExpectBadType("FILLETRAD", "two");
  ExpectBadType("CHAMMODE", "0.5");
  d8test::Check(InDrawing("FILLETRAD", "3", "1") == 1 && InDrawing("FILLETRAD3D", "4", "2") == 1 && InDrawing("CHAMFERA", "5", "1") == 1 && InDrawing("CHAMFERB", "6", "1") == 1 &&
                    InDrawing("CHAMFERC", "7", "1") == 1 && InDrawing("CHAMFERD", "40", "10") == 1 && InDrawing("CHAMMODE", "1", "0") == 1,
                "the fillet and chamfer defaults are written into the drawing");
  {
    sv::Store s(false);
    d8test::Check(sv::FilletCommandUsesRadius(s, 2.5) && s.Num("FILLETRAD") == 2.5 && s.Num("FILLETRAD3D") == 1, "the fillet command stores its radius 2.5 in FILLETRAD and leaves FILLETRAD3D alone");
    d8test::Check(!sv::FilletCommandUsesRadius(s, -1) && s.Num("FILLETRAD") == 2.5, "a negative radius is refused and FILLETRAD keeps 2.5");
    d8test::Check(sv::FilletCommandUsesRadius(s, 0) && s.Num("FILLETRAD") == 0, "a radius of 0 is accepted");
  }
  {
    sv::Store s(false);
    s.SetNumber("CHAMFERA", 3);
    s.SetNumber("CHAMFERB", 4);
    s.SetNumber("CHAMFERC", 10);
    s.SetNumber("CHAMFERD", 30);
    sv::ChamferLegs l = sv::CurrentChamferLegs(s);
    d8test::Check(l.ok && l.first == 3 && l.second == 4, "CHAMMODE 0: the legs are the distances CHAMFERA 3 and CHAMFERB 4");
    s.SetNumber("CHAMMODE", 1);
    l = sv::CurrentChamferLegs(s);
    d8test::Check(l.ok && l.first == 10 && Near(l.second, 10.0 / std::sqrt(3.0), 1e-12), "CHAMMODE 1: length 10 and angle 30 degrees give legs 10 and 10/sqrt(3)");
    s.SetNumber("CHAMFERD", 45);
    l = sv::CurrentChamferLegs(s);
    d8test::Check(l.ok && l.first == 10 && Near(l.second, 10, 1e-12), "CHAMMODE 1: angle 45 gives equal legs 10 and 10");
    s.SetNumber("CHAMFERD", 0);
    l = sv::CurrentChamferLegs(s);
    d8test::Check(l.ok && l.first == 10 && l.second == 0, "CHAMMODE 1: angle 0 gives a second leg of 0");
    s.SetNumber("CHAMFERD", 89.9);
    l = sv::CurrentChamferLegs(s);
    d8test::Check(l.ok && Near(l.second, 10.0 / std::tan(0.1 * std::acos(-1.0) / 180.0), 1e-6), "CHAMMODE 1: angle 89.9 degrees gives 10 / tan(0.1 degrees)");
    s.SetNumber("CHAMFERD", 90);
    d8test::Check(!sv::CurrentChamferLegs(s).ok, "CHAMMODE 1: an angle of 90 degrees has no chamfer");
    d8test::Check(s.SetNumber("CHAMFERD", 120) == sv::Res::Ok && s.Num("CHAMFERD") == 120 && !sv::CurrentChamferLegs(s).ok, "CHAMMODE 1: an angle of 120 degrees is stored and has no chamfer");
    d8test::Check(s.SetNumber("CHAMFERD", -5) == sv::Res::Ok && s.Num("CHAMFERD") == -5 && !sv::CurrentChamferLegs(s).ok, "CHAMFERD takes any number (-5 is stored) but a negative angle has no chamfer");
    s.SetNumber("CHAMFERD", 30);
    s.SetNumber("CHAMFERC", 20);
    l = sv::CurrentChamferLegs(s);
    d8test::Check(l.ok && l.first == 20 && Near(l.second, 20.0 / std::sqrt(3.0), 1e-12), "CHAMMODE 1: length 20 and angle 30 degrees give 20 and 20/sqrt(3)");
  }
}

// D8-AUTOCAD-SYSVAR-0025 (narrowed): PDMODE (default 0, saved in the drawing) is a base form 0 dot, 1 invisible, 2 plus, 3 cross, 4 tick, plus 32 for a circle round it, 64 for a
// square, 96 for both; the valid values are exactly 0-4, 32-36, 64-68 and 96-100. PDSIZE (default 0, saved): 0 means 5 percent of the drawing-area height, positive is the size
// itself, negative is a percentage of the viewport size. Existing points change at the next regeneration only.
// Paper check: drawing-area height 200, viewport size 80: PDSIZE 0 gives 10, 3 gives 3, -10 gives 8, -100 gives 80, -2.5 gives 2.
D8_EXTRA_TEST(Sq9DraftingPointDisplay) {
  ExpectDefault("PDMODE", 0, 0);
  ExpectDefault("PDSIZE", 0, 0);
  std::set<int> valid;
  for (int base : {0, 1, 2, 3, 4})
    for (int shape : {0, 32, 64, 96}) valid.insert(base + shape);
  d8test::Check(valid.size() == 20, "the statement's forms and shapes make 20 values");
  for (int v = -3; v <= 104; ++v) {
    sv::Store s(false);
    const bool ok = s.SetNumber("PDMODE", v) == sv::Res::Ok;
    d8test::Check(ok == (valid.count(v) == 1) && s.Num("PDMODE") == (ok ? v : 0), ("PDMODE " + std::to_string(v) + (valid.count(v) ? " accepted" : " refused")).c_str());
  }
  ExpectBadType("PDMODE", "3.5");
  ExpectBadType("PDSIZE", "x");
  d8test::Check(InDrawing("PDMODE", "35", "3") == 1 && InDrawing("PDSIZE", "-5", "2") == 1, "PDMODE and PDSIZE are written into the drawing");
  const sv::PointForm forms[5] = {sv::PointForm::Dot, sv::PointForm::Invisible, sv::PointForm::Plus, sv::PointForm::Cross, sv::PointForm::Tick};
  for (int base = 0; base < 5; ++base) {
    for (int shape : {0, 32, 64, 96}) {
      sv::PointSymbol p;
      const bool ok = sv::DecodePointMode(base + shape, p);
      d8test::Check(ok && p.form == forms[base] && p.circle == (shape == 32 || shape == 96) && p.square == (shape == 64 || shape == 96),
                    ("PDMODE " + std::to_string(base + shape) + " decodes to base " + std::to_string(base) + ", circle " + (shape & 32 ? "yes" : "no") + ", square " + (shape & 64 ? "yes" : "no")).c_str());
    }
  }
  {
    sv::PointSymbol p;
    d8test::Check(!sv::DecodePointMode(5, p) && !sv::DecodePointMode(31, p) && !sv::DecodePointMode(101, p) && !sv::DecodePointMode(-1, p), "modes 5, 31, 101 and -1 do not decode");
  }
  d8test::Check(Near(sv::PointSizeUnits(0, 200, 80), 10, 1e-12) && Near(sv::PointSizeUnits(3, 200, 80), 3, 1e-12) && Near(sv::PointSizeUnits(-10, 200, 80), 8, 1e-12) &&
                    Near(sv::PointSizeUnits(-100, 200, 80), 80, 1e-12) && Near(sv::PointSizeUnits(-2.5, 200, 80), 2, 1e-12),
                "point size: 0 is 5 percent of the 200 high area (10), 3 is 3, -10 is 10 percent of the 80 viewport (8), -100 is 80, -2.5 is 2");
  d8test::Check(Near(sv::PointSizeUnits(0, 40, 1000), 2, 1e-12) && Near(sv::PointSizeUnits(0.5, 40, 1000), 0.5, 1e-12), "point size: area height 40 gives 2 for PDSIZE 0; 0.5 stays 0.5");
  {
    sv::Store s(false);
    sv::PointDisplay disp;
    s.SetNumber("PDMODE", 35);
    s.SetNumber("PDSIZE", -5);
    d8test::Check(disp.mode == 0 && disp.size == 0, "existing points still show the old mode and size before a regeneration");
    disp.Regenerate(s);
    d8test::Check(disp.mode == 35 && disp.size == -5, "after the regeneration the points show PDMODE 35 and PDSIZE -5");
    s.SetNumber("PDMODE", 3);
    s.SetNumber("PDSIZE", 7);
    d8test::Check(disp.mode == 35 && disp.size == -5, "a later change shows only after the next regeneration");
    disp.Regenerate(s);
    d8test::Check(disp.mode == 3 && disp.size == 7, "second regeneration: mode 3, size 7");
  }
}

// D8-AUTOCAD-SYSVAR-0009 (narrowed): LTSCALE (non-zero, here positive, default 1) is the global linetype scale and CELTSCALE (positive, default 1) the scale of new objects
// relative to it; PSLTSCALE (default 1) chooses whether dashes follow paper-space units (1) or the viewport magnification (0); MSLTSCALE (default 1) scales Model tab
// linetypes by the annotation scale; all four are saved in the drawing.
// Paper check: LTSCALE 2, object scale 1.5, viewport magnification 0.02 (1:50): PSLTSCALE 1 gives 2 x 1.5 / 0.02 = 150 in model units, PSLTSCALE 0 gives 3.
// Model tab with annotation scale factor 25: MSLTSCALE 1 gives 3 x 25 = 75, MSLTSCALE 0 gives 3.
D8_EXTRA_TEST(Sq9DraftingLinetypeScales) {
  ExpectDefault("LTSCALE", 1, 1);
  ExpectDefault("CELTSCALE", 1, 1);
  ExpectDefault("PSLTSCALE", 1, 1);
  ExpectDefault("MSLTSCALE", 1, 1);
  ExpectRange("PSLTSCALE", 0, 1, 1);
  ExpectRange("MSLTSCALE", 0, 1, 1);
  for (const char* name : {"LTSCALE", "CELTSCALE"}) {
    sv::Store s(false);
    d8test::Check(s.SetNumber(name, 0) == sv::Res::OutOfRange && s.SetNumber(name, -2) == sv::Res::OutOfRange && s.Num(name) == 1, (std::string(name) + ": zero and negative scales refused").c_str());
    d8test::Check(s.SetNumber(name, 1e-9) == sv::Res::Ok && s.Num(name) == 1e-9 && s.SetNumber(name, 250) == sv::Res::Ok && s.Num(name) == 250, (std::string(name) + ": tiny and large positive scales accepted").c_str());
  }
  ExpectBadType("LTSCALE", "wide");
  ExpectBadType("MSLTSCALE", "on");
  d8test::Check(InDrawing("LTSCALE", "2.5", "1") == 1 && InDrawing("CELTSCALE", "0.5", "1") == 1 && InDrawing("PSLTSCALE", "0", "1") == 1 && InDrawing("MSLTSCALE", "0", "1") == 1,
                "the four linetype scale variables are written into the drawing");
  {
    sv::Store s(false);
    s.SetNumber("LTSCALE", 2);
    d8test::Check(Near(sv::ViewportDashScale(s, 1.5, 0.02), 150, 1e-9), "PSLTSCALE 1: LTSCALE 2 x object 1.5 / magnification 0.02 = 150");
    d8test::Check(Near(sv::ViewportDashScale(s, 1, 0.5), 4, 1e-12), "PSLTSCALE 1: 2 x 1 / 0.5 = 4");
    s.SetNumber("PSLTSCALE", 0);
    d8test::Check(Near(sv::ViewportDashScale(s, 1.5, 0.02), 3, 1e-12), "PSLTSCALE 0: the magnification does not enter, 2 x 1.5 = 3");
    d8test::Check(Near(sv::ModelTabDashScale(s, 1.5, 25), 75, 1e-12), "model tab, MSLTSCALE 1: 3 x 25 = 75");
    d8test::Check(Near(sv::ModelTabDashScale(s, 4, 10), 80, 1e-12), "model tab, MSLTSCALE 1: 2 x 4 x 10 = 80");
    s.SetNumber("MSLTSCALE", 0);
    d8test::Check(Near(sv::ModelTabDashScale(s, 1.5, 25), 3, 1e-12), "model tab, MSLTSCALE 0: 3");
    s.SetNumber("PSLTSCALE", 1);
    s.SetNumber("MSLTSCALE", 1);
    s.SetNumber("CELTSCALE", 3);  // the new-object scale is stored; objects carry it as their own scale
    d8test::Check(s.Num("CELTSCALE") == 3 && Near(sv::ModelTabDashScale(s, s.Num("CELTSCALE"), 1), 6, 1e-12), "an object created with CELTSCALE 3 shows dashes of 2 x 3 = 6 at annotation scale 1");
  }
}

// D8-AUTOCAD-SYSVAR-0010 (narrowed): drawing-saved defaults of new objects: CLAYER (default "0"), CECOLOR (default BYLAYER; BYLAYER, BYBLOCK, an index 1 to 255, a colour name
// red yellow green cyan blue magenta white = 1 to 7, or true colour red,green,blue with each part 0 to 255; stored as BYLAYER, BYBLOCK, the number or "r,g,b"), CELTYPE (default BYLAYER),
// CELWEIGHT in hundredths of a millimetre (default -1; -1 ByLayer, -2 ByBlock, -3 Default or one of the 24 standard weights 0 5 9 13 15 18 20 25 30 35 40 50 53 60 70 80 90 100 106
// 120 140 158 200 211) and CETRANSPARENCY (default -1 ByLayer; -1, -2 or 0 to 90). Colour books are not covered here.
D8_EXTRA_TEST(Sq9DraftingNewObjectDefaults) {
  ExpectTextDefault("CLAYER", "0", "0");
  ExpectTextDefault("CECOLOR", "BYLAYER", "BYLAYER");
  ExpectTextDefault("CELTYPE", "BYLAYER", "BYLAYER");
  ExpectDefault("CELWEIGHT", -1, -1);
  ExpectDefault("CETRANSPARENCY", -1, -1);
  d8test::Check(InDrawing("CLAYER", "WALLS", "0") == 1 && InDrawing("CECOLOR", "5", "1") == 1 && InDrawing("CELTYPE", "DASHED", "CONTINUOUS") == 1 &&
                    InDrawing("CELWEIGHT", "50", "25") == 1 && InDrawing("CETRANSPARENCY", "30", "10") == 1,
                "the five new-object defaults are written into the drawing");
  struct C { const char* in; const char* out; };  // accepted colour entries and their stored form
  const C good[] = {{"BYLAYER", "BYLAYER"}, {"bylayer", "BYLAYER"}, {"ByBlock", "BYBLOCK"}, {"1", "1"}, {"255", "255"}, {" 7 ", "7"}, {"120", "120"}, {"red", "1"}, {"Yellow", "2"},
                    {"GREEN", "3"}, {"cyan", "4"}, {"blue", "5"}, {"magenta", "6"}, {"white", "7"}, {"0,0,0", "0,0,0"}, {"255,255,255", "255,255,255"}, {"10, 200 ,30", "10,200,30"}};
  for (const C& c : good) {
    sv::Store s(false);
    d8test::Check(s.SetText("CECOLOR", c.in) == sv::Res::Ok && s.Str("CECOLOR") == c.out, (std::string("CECOLOR '") + c.in + "' is stored as '" + c.out + "'").c_str());
  }
  const char* bad[] = {"0", "256", "-1", "1.5", "", "purple", "1,2", "1,2,3,4", "256,0,0", "0,256,0", "0,0,256", "-1,0,0", "a,b,c", "1,,3", ",,", "1,2,"};
  for (const char* b : bad) {
    sv::Store s(false);
    s.SetText("CECOLOR", "5");
    d8test::Check(s.SetText("CECOLOR", b) == sv::Res::OutOfRange && s.Str("CECOLOR") == "5", (std::string("CECOLOR '") + b + "' refused, the colour stays 5").c_str());
  }
  const std::set<int> standard = {0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40, 50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211};
  for (int v = -6; v <= 215; ++v) {
    sv::Store s(false);
    const bool want = (v >= -3 && v <= -1) || standard.count(v) == 1;
    const bool ok = s.SetNumber("CELWEIGHT", v) == sv::Res::Ok;
    d8test::Check(ok == want && s.Num("CELWEIGHT") == (ok ? v : -1), ("CELWEIGHT " + std::to_string(v) + (want ? " accepted" : " refused")).c_str());
  }
  for (int v = -4; v <= 92; ++v) {
    sv::Store s(false);
    const bool want = v == -1 || v == -2 || (v >= 0 && v <= 90);
    const bool ok = s.SetNumber("CETRANSPARENCY", v) == sv::Res::Ok;
    d8test::Check(ok == want && s.Num("CETRANSPARENCY") == (ok ? v : -1), ("CETRANSPARENCY " + std::to_string(v) + (want ? " accepted" : " refused")).c_str());
  }
  ExpectBadType("CELWEIGHT", "heavy");
  ExpectBadType("CETRANSPARENCY", "25.5");
  {
    sv::Store s(false);
    s.SetText("CLAYER", "WALLS");
    s.SetText("CECOLOR", "255,128,0");
    s.SetText("CELTYPE", "HIDDEN");
    s.SetNumber("CELWEIGHT", 35);
    s.SetNumber("CETRANSPARENCY", 60);
    const sv::NewObjectDefaults n = sv::NewObject(s);
    d8test::Check(n.layer == "WALLS" && n.color == "255,128,0" && n.linetype == "HIDDEN" && n.lineweight == 35 && n.transparency == 60, "a new object gets the layer, colour, linetype, lineweight and transparency that were set");
    const sv::NewObjectDefaults d = sv::NewObject(sv::Store(true));
    d8test::Check(d.layer == "0" && d.color == "BYLAYER" && d.linetype == "BYLAYER" && d.lineweight == -1 && d.transparency == -1, "a new object in a fresh drawing: layer 0, everything ByLayer");
  }
}

// D8-AUTOCAD-LAYER-0024 (narrowed): transparency of an object is 0 to 90 percent, ByLayer (-1) or ByBlock (-2); the default for new objects is CETRANSPARENCY (ByLayer when
// not set). Drawn value: an own value 0 to 90 is used as it is; ByLayer takes the layer's value; ByBlock takes the insert's value; a layer or insert that has no value of its own
// (ByLayer or ByBlock itself) is opaque, 0 percent. Paper table: (object, layer, insert) -> shown: (40,25,60) 40; (-1,25,60) 25; (-2,25,60) 60; (-1,-2,60) 0; (-2,25,-1) 0; (0,25,60) 0; (90,25,60) 90.
D8_EXTRA_TEST(Sq9DraftingTransparency) {
  struct T { int obj, layer, insert, shown; };
  const T t[] = {{40, 25, 60, 40}, {-1, 25, 60, 25}, {-2, 25, 60, 60}, {-1, -2, 60, 0}, {-2, 25, -1, 0}, {0, 25, 60, 0}, {90, 25, 60, 90}, {-1, -1, 60, 0}, {-2, 25, -2, 0}, {-1, 0, 60, 0}, {-2, 25, 0, 0}, {-1, 90, 10, 90}, {-2, 5, 90, 90}};
  for (const T& r : t)
    d8test::Check(sv::ResolveTransparency(r.obj, r.layer, r.insert) == r.shown,
                  ("transparency object " + std::to_string(r.obj) + " layer " + std::to_string(r.layer) + " insert " + std::to_string(r.insert) + " shows " + std::to_string(r.shown)).c_str());
  sv::Store s(false);
  d8test::Check(s.Num("CETRANSPARENCY") == -1 && sv::NewObject(s).transparency == -1, "new objects are ByLayer when CETRANSPARENCY has not been set");
  for (int v = -4; v <= 92; ++v) {
    sv::Store t(false);
    const bool want = v == -1 || v == -2 || (v >= 0 && v <= 90);
    const bool ok = t.SetNumber("CETRANSPARENCY", v) == sv::Res::Ok;
    d8test::Check(ok == want && sv::NewObject(t).transparency == (ok ? v : -1), ("new-object transparency " + std::to_string(v) + (want ? " accepted" : " refused")).c_str());
  }
  d8test::Check(s.SetNumber("CETRANSPARENCY", 0) == sv::Res::Ok && s.SetNumber("CETRANSPARENCY", 90) == sv::Res::Ok && sv::NewObject(s).transparency == 90, "CETRANSPARENCY 0 and 90 are accepted and the new object takes 90");
  d8test::Check(s.SetNumber("CETRANSPARENCY", 91) == sv::Res::OutOfRange && s.SetNumber("CETRANSPARENCY", -3) == sv::Res::OutOfRange && sv::NewObject(s).transparency == 90, "91 and -3 are refused; the new object still takes 90");
  d8test::Check(s.SetNumber("CETRANSPARENCY", -2) == sv::Res::Ok && sv::NewObject(s).transparency == -2, "ByBlock (-2) is accepted for new objects");
}

}  // namespace
