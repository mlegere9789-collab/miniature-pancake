// SQ9 ux squad: the model length-unit options (units.h / units.cpp, Model::SetUnitSystem / ConvertUnits / .3dm round trip).
//
// Oracles, none of them taken from the code under test:
//  * the metres-per-unit table below is written from the definitions: international inch 0.0254 m, foot 12 in, yard 3 ft; SI prefixes; angstrom
//    1e-10 m; microinch 1e-6 in; nautical mile 1852 m; astronomical unit 149597870700 m (IAU 2012 resolution B2); light year = c x Julian year
//    = 299792458 m/s x 365.25 x 86400 s = 9460730472580800 m; parsec = 648000/pi astronomical units (IAU 2015 resolution B2);
//  * a .3dm written by Model::Save is read back with openNURBS's own ONX_Model reader, which reports the unit as its own enum value;
//  * a polyline of length 5 (the 3-4-5 triangle) scaled by ConvertUnits must have its end point (3, 4, 0) times (m_from / m_to), checked
//    against the table, not against UnitScaleFactor.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "opennurbs.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/file_io.h"
#include "dino8/kernel/units.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Model;
using dino8::kernel::NurbsCurve;
using dino8::kernel::Point3d;
using dino8::kernel::Result;
using dino8::kernel::UnitSystem;

struct Ref {
  UnitSystem u;
  ON::LengthUnitSystem on;
  const char* plural;
  const char* singular;
  const char* abbr;
  double metres;
};

const double kPi = std::acos(-1.0);
const double kAu = 149597870700.0;

std::vector<Ref> RefTable() {
  return {
      {UnitSystem::Millimeters, ON::LengthUnitSystem::Millimeters, "Millimeters", "Millimeter", "mm", 1e-3},
      {UnitSystem::Centimeters, ON::LengthUnitSystem::Centimeters, "Centimeters", "Centimeter", "cm", 1e-2},
      {UnitSystem::Meters, ON::LengthUnitSystem::Meters, "Meters", "Meter", "m", 1.0},
      {UnitSystem::Kilometers, ON::LengthUnitSystem::Kilometers, "Kilometers", "Kilometer", "km", 1e3},
      {UnitSystem::Microns, ON::LengthUnitSystem::Microns, "Microns", "Micron", "um", 1e-6},
      {UnitSystem::Inches, ON::LengthUnitSystem::Inches, "Inches", "Inch", "in", 0.0254},
      {UnitSystem::Feet, ON::LengthUnitSystem::Feet, "Feet", "Foot", "ft", 12 * 0.0254},
      {UnitSystem::Yards, ON::LengthUnitSystem::Yards, "Yards", "Yard", "yd", 36 * 0.0254},
      {UnitSystem::Miles, ON::LengthUnitSystem::Miles, "Miles", "Mile", "mi", 5280 * 12 * 0.0254},
      {UnitSystem::Angstroms, ON::LengthUnitSystem::Angstroms, "Angstroms", "Angstrom", "\xC3\x85", 1e-10},
      {UnitSystem::Nanometers, ON::LengthUnitSystem::Nanometers, "Nanometers", "Nanometer", "nm", 1e-9},
      {UnitSystem::Decimeters, ON::LengthUnitSystem::Decimeters, "Decimeters", "Decimeter", "dm", 1e-1},
      {UnitSystem::Dekameters, ON::LengthUnitSystem::Dekameters, "Dekameters", "Dekameter", "dam", 1e1},
      {UnitSystem::Hectometers, ON::LengthUnitSystem::Hectometers, "Hectometers", "Hectometer", "hm", 1e2},
      {UnitSystem::Megameters, ON::LengthUnitSystem::Megameters, "Megameters", "Megameter", "Mm", 1e6},
      {UnitSystem::Gigameters, ON::LengthUnitSystem::Gigameters, "Gigameters", "Gigameter", "Gm", 1e9},
      {UnitSystem::Microinches, ON::LengthUnitSystem::Microinches, "Microinches", "Microinch", "uin", 1e-6 * 0.0254},
      {UnitSystem::Mils, ON::LengthUnitSystem::Mils, "Mils", "Mil", "mil", 1e-3 * 0.0254},
      {UnitSystem::NauticalMiles, ON::LengthUnitSystem::NauticalMiles, "Nautical miles", "Nautical mile", "nmi", 1852.0},
      {UnitSystem::AstronomicalUnits, ON::LengthUnitSystem::AstronomicalUnits, "Astronomical units", "Astronomical unit", "au", kAu},
      {UnitSystem::LightYears, ON::LengthUnitSystem::LightYears, "Light years", "Light year", "ly", 299792458.0 * 365.25 * 86400.0},
      {UnitSystem::Parsecs, ON::LengthUnitSystem::Parsecs, "Parsecs", "Parsec", "pc", 648000.0 / kPi * kAu},
  };
}

bool Rel(double a, double b, double tol) { return std::fabs(a - b) <= tol * std::fmax(std::fabs(a), std::fabs(b)); }

std::string Lower(std::string s) { for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; }
std::string Upper(std::string s) { for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return s; }

// The first curve of a model (read through the raw openNURBS object).
const ON_Curve* FirstCurve(const Model& m) {
  ONX_ModelComponentIterator it(m.raw(), ON_ModelComponent::Type::ModelGeometry);
  for (const ON_ModelComponent* c = it.FirstComponent(); c != nullptr; c = it.NextComponent()) {
    const auto* g = static_cast<const ON_ModelGeometryComponent*>(c);
    const ON_Curve* curve = ON_Curve::Cast(g->Geometry(nullptr));
    if (curve) return curve;
  }
  return nullptr;
}

// Every clause of one unit option. Returns nothing; reports through d8test::Check with the unit name in the message.
void CheckUnitOption(UnitSystem u, const char* tag) {
  const std::vector<Ref> table = RefTable();
  const Ref* me = nullptr;
  for (const Ref& r : table) if (r.u == u) me = &r;
  const std::string t = tag;
  d8test::Check(me != nullptr, (t + ": the unit is in the reference table").c_str());
  if (me == nullptr) return;

  // 1. One unit in metres, from the definition.
  d8test::Check(Rel(dino8::kernel::MetersPerUnit(u), me->metres, 1e-14), (t + ": metres per unit equals the definition").c_str());

  // 2. Conversion to and from every other unit, from the ratio of the definitions; reciprocal pairs multiply to 1.
  bool all_to = true, all_back = true, all_model = true;
  for (const Ref& o : table) {
    if (o.u == u) continue;
    const double want = me->metres / o.metres;
    all_to = all_to && Rel(dino8::kernel::UnitScaleFactor(u, o.u), want, 1e-13);
    all_model = all_model && Rel(Model::UnitConversionFactor(u, o.u), want, 1e-13);
    all_back = all_back && Rel(dino8::kernel::UnitScaleFactor(u, o.u) * dino8::kernel::UnitScaleFactor(o.u, u), 1.0, 1e-13);
  }
  d8test::Check(all_to, (t + ": UnitScaleFactor to each of the 21 other units is the ratio of the definitions").c_str());
  d8test::Check(all_model, (t + ": Model::UnitConversionFactor agrees with the ratio of the definitions").c_str());
  d8test::Check(all_back, (t + ": the factor there and back multiplies to 1").c_str());
  d8test::Check(dino8::kernel::UnitScaleFactor(u, u) == 1.0 && Model::UnitConversionFactor(u, u) == 1.0, (t + ": a unit to itself is exactly 1").c_str());
  d8test::Check(dino8::kernel::UnitScaleFactor(u, UnitSystem::None) == 0.0 && Model::UnitConversionFactor(u, UnitSystem::None) == 1.0, (t + ": None has no length; the model conversion to None is 1").c_str());

  // 3. The setting is stored in a .3dm file and read back, by the kernel and by openNURBS itself.
  const std::string path = "sq9_ux_unit_" + std::string(me->abbr[0] == '\xC3' ? "angstrom" : me->abbr) + ".3dm";
  Model model;
  model.SetUnitSystem(u);
  d8test::Check(model.GetUnitSystem() == u, (t + ": the setting reads back before saving").c_str());
  model.AddCurve(NurbsCurve::FromControlPoints({Point3d{0, 0, 0}, Point3d{3, 4, 0}}, 1));
  d8test::Check(model.Save(path) == Result::Ok, (t + ": the model saves").c_str());
  Model loaded;
  d8test::Check(Model::Load(path, loaded) == Result::Ok && loaded.GetUnitSystem() == u, (t + ": the kernel reads the unit back from the file").c_str());
  ONX_Model raw;
  ON_TextLog quiet;
  d8test::Check(raw.Read(path.c_str(), &quiet) && raw.m_settings.m_ModelUnitsAndTolerances.m_unit_system.UnitSystem() == me->on,
                (t + ": openNURBS reads the unit of the saved file as the same unit").c_str());
  // A file saved with a different unit does not read back as this one.
  Model other;
  other.SetUnitSystem(u == UnitSystem::Meters ? UnitSystem::Feet : UnitSystem::Meters);
  d8test::Check(other.Save(path) == Result::Ok, (t + ": a second model saves").c_str());
  Model other_loaded;
  d8test::Check(Model::Load(path, other_loaded) == Result::Ok && other_loaded.GetUnitSystem() != u, (t + ": a file saved in another unit does not read back as this unit").c_str());
  std::remove(path.c_str());

  // 4. ConvertUnits from millimetres to this unit scales a 3-4-5 polyline by 0.001 m / metres-per-unit; this unit to metres gives 0.005 m.
  Model conv;
  conv.SetUnitSystem(UnitSystem::Millimeters);
  conv.AddCurve(NurbsCurve::FromControlPoints({Point3d{0, 0, 0}, Point3d{3, 4, 0}}, 1));
  d8test::Check(conv.ConvertUnits(u) == Result::Ok && conv.GetUnitSystem() == u, (t + ": converting a millimetre model to this unit succeeds and sets it").c_str());
  const ON_Curve* c = FirstCurve(conv);
  const double f = 1e-3 / me->metres;
  d8test::Check(c != nullptr && Rel(c->PointAtEnd().x, 3 * f, 1e-12) && Rel(c->PointAtEnd().y, 4 * f, 1e-12) && c->PointAtEnd().z == 0.0,
                (t + ": the end point (3, 4, 0) mm is scaled by exactly 0.001 m / one unit").c_str());
  const double len = c ? c->PointAtStart().DistanceTo(c->PointAtEnd()) : 0.0;
  d8test::Check(c != nullptr && Rel(len, 5 * f, 1e-12), (t + ": the length 5 mm becomes 5 x 0.001 m / one unit").c_str());
  d8test::Check(conv.ConvertUnits(UnitSystem::Meters) == Result::Ok, (t + ": converting on to metres succeeds").c_str());
  const ON_Curve* c2 = FirstCurve(conv);
  d8test::Check(c2 != nullptr && Rel(c2->PointAtEnd().x, 0.003, 1e-12) && Rel(c2->PointAtEnd().y, 0.004, 1e-12), (t + ": and the polyline is 3 mm by 4 mm again, in metres").c_str());

  // Converting to or from None has no meaning and is refused, leaving the model alone.
  Model from_none;
  from_none.SetUnitSystem(UnitSystem::None);
  from_none.AddCurve(NurbsCurve::FromControlPoints({Point3d{0, 0, 0}, Point3d{3, 4, 0}}, 1));
  Model to_none;
  to_none.SetUnitSystem(u);
  to_none.AddCurve(NurbsCurve::FromControlPoints({Point3d{0, 0, 0}, Point3d{3, 4, 0}}, 1));
  d8test::Check(from_none.ConvertUnits(u) == Result::Failed && from_none.GetUnitSystem() == UnitSystem::None && to_none.ConvertUnits(UnitSystem::None) == Result::Failed && to_none.GetUnitSystem() == u &&
                    Model::UnitConversionFactor(UnitSystem::None, u) == 1.0 && dino8::kernel::UnitScaleFactor(UnitSystem::None, u) == 0.0,
                (t + ": converting from or to None is refused and changes nothing; the factor from None is 0 (kernel) and 1 (model)").c_str());

  // 5. Names: the plural and singular in any letter case, the exact abbreviation; an unknown word and another unit's symbol do not match.
  UnitSystem got = UnitSystem::None;
  d8test::Check(dino8::kernel::ParseUnit(me->plural, got) && got == u, (t + ": the plural name parses").c_str());
  got = UnitSystem::None;
  d8test::Check(dino8::kernel::ParseUnit(Lower(me->singular), got) && got == u, (t + ": the singular name in lower case parses").c_str());
  got = UnitSystem::None;
  d8test::Check(dino8::kernel::ParseUnit(std::string("  ") + Upper(me->plural) + " \t", got) && got == u, (t + ": the name in capitals with blanks around parses").c_str());
  got = UnitSystem::None;
  d8test::Check(dino8::kernel::ParseUnit(me->abbr, got) && got == u, (t + ": the abbreviation parses").c_str());
  d8test::Check(std::string(dino8::kernel::UnitName(u)) == me->plural && std::string(dino8::kernel::UnitAbbreviation(u)) == me->abbr, (t + ": UnitName and UnitAbbreviation give the plural and the abbreviation").c_str());
  got = UnitSystem::Meters;
  d8test::Check(!dino8::kernel::ParseUnit(std::string(me->plural) + "x", got) && got == UnitSystem::Meters && !dino8::kernel::ParseUnit("", got), (t + ": an unknown word or empty text does not parse and leaves the result alone").c_str());
  {
    std::string wrong_first = me->plural, wrong_last = me->plural;
    wrong_first[0] = wrong_first[0] == 'X' ? 'Y' : 'X';
    wrong_last[wrong_last.size() - 1] = wrong_last[wrong_last.size() - 1] == 'x' ? 'y' : 'x';
    got = UnitSystem::Meters;
    d8test::Check(!dino8::kernel::ParseUnit(wrong_first, got) && !dino8::kernel::ParseUnit(wrong_last, got) && got == UnitSystem::Meters, (t + ": a name with a wrong first or last letter is not read as the unit").c_str());
  }
  {
    // A model cannot be saved into a directory that does not exist, and a missing file does not load.
    Model m2;
    m2.SetUnitSystem(u);
    Model loaded2;
    d8test::Check(m2.Save("/sq9_no_such_directory/unit.3dm") == Result::Failed && Model::Load("/sq9_no_such_directory/unit.3dm", loaded2) == Result::Failed, (t + ": saving into a missing directory and loading a missing file both fail").c_str());
  }
  bool distinct = true;
  for (const Ref& o : table) {
    UnitSystem g = UnitSystem::None;
    if (o.u != u && dino8::kernel::ParseUnit(o.abbr, g) && g == u) distinct = false;
  }
  d8test::Check(distinct, (t + ": no other unit's abbreviation parses as this unit").c_str());
  got = UnitSystem::None;
  d8test::Check(dino8::kernel::ParseUnit("\xC2\xB5m", got) && got == UnitSystem::Microns && dino8::kernel::ParseUnit("\xC2\xB5in", got) && got == UnitSystem::Microinches && !dino8::kernel::ParseUnit("\xC2\xB5", got),
                (t + ": the micro-sign spellings of um and uin parse; the sign alone does not").c_str());
  d8test::Check(std::string(dino8::kernel::UnitName(UnitSystem::None)) == "None" && std::string(dino8::kernel::UnitAbbreviation(UnitSystem::None)).empty() && std::string(dino8::kernel::UnitName(static_cast<UnitSystem>(99))).empty() &&
                    std::string(dino8::kernel::UnitAbbreviation(static_cast<UnitSystem>(99))).empty() && dino8::kernel::MetersPerUnit(UnitSystem::None) == 0.0 && dino8::kernel::MetersPerUnit(static_cast<UnitSystem>(99)) == 0.0,
                (t + ": None is named None with no abbreviation and no length; an invalid value has neither name nor length").c_str());
  // The whole table reads the same way: every unit's abbreviation, plural and lower-case singular give that unit, and its name and abbreviation are as listed.
  bool table_ok = true;
  for (const Ref& o : table) {
    UnitSystem a = UnitSystem::None, b = UnitSystem::None, c2 = UnitSystem::None;
    table_ok = table_ok && dino8::kernel::ParseUnit(o.abbr, a) && a == o.u && dino8::kernel::ParseUnit(o.plural, b) && b == o.u && dino8::kernel::ParseUnit(Lower(o.singular), c2) && c2 == o.u &&
               std::string(dino8::kernel::UnitName(o.u)) == o.plural && std::string(dino8::kernel::UnitAbbreviation(o.u)) == o.abbr;
  }
  d8test::Check(table_ok, (t + ": all 22 units read from their abbreviation, plural and singular, and report the listed name and abbreviation").c_str());
  int count = 0;
  for (UnitSystem v : dino8::kernel::AllLengthUnits()) if (v == u) ++count;
  d8test::Check(count == 1 && dino8::kernel::AllLengthUnits().size() == table.size(), (t + ": the unit is listed once among the length units").c_str());
}

// D8-RHINO-CENSUS-0549 and its siblings: each unit option below is one row.
D8_EXTRA_TEST(Sq9UxUnitParsecs) { CheckUnitOption(UnitSystem::Parsecs, "parsecs"); }
D8_EXTRA_TEST(Sq9UxUnitAngstroms) { CheckUnitOption(UnitSystem::Angstroms, "angstroms"); }
D8_EXTRA_TEST(Sq9UxUnitNanometers) { CheckUnitOption(UnitSystem::Nanometers, "nanometers"); }
D8_EXTRA_TEST(Sq9UxUnitFeet) { CheckUnitOption(UnitSystem::Feet, "feet"); }
D8_EXTRA_TEST(Sq9UxUnitInches) { CheckUnitOption(UnitSystem::Inches, "inches"); }
D8_EXTRA_TEST(Sq9UxUnitDekameters) { CheckUnitOption(UnitSystem::Dekameters, "dekameters"); }
D8_EXTRA_TEST(Sq9UxUnitMicroinches) { CheckUnitOption(UnitSystem::Microinches, "microinches"); }
D8_EXTRA_TEST(Sq9UxUnitYards) { CheckUnitOption(UnitSystem::Yards, "yards"); }
D8_EXTRA_TEST(Sq9UxUnitMegameters) { CheckUnitOption(UnitSystem::Megameters, "megameters"); }
D8_EXTRA_TEST(Sq9UxUnitCentimeters) { CheckUnitOption(UnitSystem::Centimeters, "centimeters"); }

// D8-SKETCHUP-CENSUS-0230: the five length units of the model-info list.
D8_EXTRA_TEST(Sq9UxUnitSketchupLengthList) {
  CheckUnitOption(UnitSystem::Inches, "su-inches");
  CheckUnitOption(UnitSystem::Feet, "su-feet");
  CheckUnitOption(UnitSystem::Millimeters, "su-millimeters");
  CheckUnitOption(UnitSystem::Centimeters, "su-centimeters");
  CheckUnitOption(UnitSystem::Meters, "su-meters");
}

}  // namespace
