// SQ10 ux squad: the remaining model length-unit options (units.h / units.cpp, Model::SetUnitSystem / ConvertUnits / .3dm round trip):
// Microns, Millimeters, Decimeters, Meters, Hectometers, Kilometers, Gigameters, Mils, Miles, Nautical miles, Astronomical units, Light years.
//
// Oracles, none of them taken from the code under test:
//  * the metres-per-unit table below is written from the definitions: international inch 0.0254 m (1959 agreement), foot 12 in, mile 5280 ft,
//    mil = 1/1000 in, nautical mile 1852 m (1929 international definition), SI prefixes, astronomical unit 149597870700 m (IAU 2012 resolution
//    B2), light year = c x Julian year = 299792458 m/s x 365.25 x 86400 s = 9460730472580800 m (IAU);
//  * a .3dm written by Model::Save is read back with openNURBS's own ONX_Model reader, which reports the unit as its own enum value;
//  * a 3-D polyline from (0,0,0) to (1,2,2) has length exactly 3 (1 + 4 + 4 = 9); converted from this unit to millimetres every coordinate is
//    multiplied by (metres per this unit) / 0.001, checked against the table, not against UnitScaleFactor.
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
const double kInch = 0.0254;

std::vector<Ref> RefTable() {
  return {
      {UnitSystem::Millimeters, ON::LengthUnitSystem::Millimeters, "Millimeters", "Millimeter", "mm", 1e-3},
      {UnitSystem::Centimeters, ON::LengthUnitSystem::Centimeters, "Centimeters", "Centimeter", "cm", 1e-2},
      {UnitSystem::Meters, ON::LengthUnitSystem::Meters, "Meters", "Meter", "m", 1.0},
      {UnitSystem::Kilometers, ON::LengthUnitSystem::Kilometers, "Kilometers", "Kilometer", "km", 1e3},
      {UnitSystem::Microns, ON::LengthUnitSystem::Microns, "Microns", "Micron", "um", 1e-6},
      {UnitSystem::Inches, ON::LengthUnitSystem::Inches, "Inches", "Inch", "in", kInch},
      {UnitSystem::Feet, ON::LengthUnitSystem::Feet, "Feet", "Foot", "ft", 12 * kInch},
      {UnitSystem::Yards, ON::LengthUnitSystem::Yards, "Yards", "Yard", "yd", 36 * kInch},
      {UnitSystem::Miles, ON::LengthUnitSystem::Miles, "Miles", "Mile", "mi", 5280 * 12 * kInch},
      {UnitSystem::Angstroms, ON::LengthUnitSystem::Angstroms, "Angstroms", "Angstrom", "\xC3\x85", 1e-10},
      {UnitSystem::Nanometers, ON::LengthUnitSystem::Nanometers, "Nanometers", "Nanometer", "nm", 1e-9},
      {UnitSystem::Decimeters, ON::LengthUnitSystem::Decimeters, "Decimeters", "Decimeter", "dm", 1e-1},
      {UnitSystem::Dekameters, ON::LengthUnitSystem::Dekameters, "Dekameters", "Dekameter", "dam", 1e1},
      {UnitSystem::Hectometers, ON::LengthUnitSystem::Hectometers, "Hectometers", "Hectometer", "hm", 1e2},
      {UnitSystem::Megameters, ON::LengthUnitSystem::Megameters, "Megameters", "Megameter", "Mm", 1e6},
      {UnitSystem::Gigameters, ON::LengthUnitSystem::Gigameters, "Gigameters", "Gigameter", "Gm", 1e9},
      {UnitSystem::Microinches, ON::LengthUnitSystem::Microinches, "Microinches", "Microinch", "uin", 1e-6 * kInch},
      {UnitSystem::Mils, ON::LengthUnitSystem::Mils, "Mils", "Mil", "mil", 1e-3 * kInch},
      {UnitSystem::NauticalMiles, ON::LengthUnitSystem::NauticalMiles, "Nautical miles", "Nautical mile", "nmi", 1852.0},
      {UnitSystem::AstronomicalUnits, ON::LengthUnitSystem::AstronomicalUnits, "Astronomical units", "Astronomical unit", "au", kAu},
      {UnitSystem::LightYears, ON::LengthUnitSystem::LightYears, "Light years", "Light year", "ly", 299792458.0 * 365.25 * 86400.0},
      {UnitSystem::Parsecs, ON::LengthUnitSystem::Parsecs, "Parsecs", "Parsec", "pc", 648000.0 / kPi * kAu},
  };
}

bool Rel(double a, double b, double tol) { return std::fabs(a - b) <= tol * std::fmax(std::fabs(a), std::fabs(b)); }

std::string Lower(std::string s) { for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; }
std::string Upper(std::string s) { for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return s; }

const ON_Curve* FirstCurve(const Model& m) {
  ONX_ModelComponentIterator it(m.raw(), ON_ModelComponent::Type::ModelGeometry);
  for (const ON_ModelComponent* c = it.FirstComponent(); c != nullptr; c = it.NextComponent()) {
    const auto* g = static_cast<const ON_ModelGeometryComponent*>(c);
    const ON_Curve* curve = ON_Curve::Cast(g->Geometry(nullptr));
    if (curve) return curve;
  }
  return nullptr;
}

NurbsCurve Diagonal() { return NurbsCurve::FromControlPoints({Point3d{0, 0, 0}, Point3d{1, 2, 2}}, 1); }

// Every clause of one unit option; `file_tag` is a plain ASCII word for the scratch file name.
void CheckUnitOption(UnitSystem u, const char* file_tag) {
  const std::vector<Ref> table = RefTable();
  const Ref* me = nullptr;
  for (const Ref& r : table) if (r.u == u) me = &r;
  const std::string t = file_tag;
  d8test::Check(me != nullptr, (t + ": the unit is in the reference table").c_str());
  if (me == nullptr) return;

  // Clause 1: one unit in metres, from the definition.
  d8test::Check(Rel(dino8::kernel::MetersPerUnit(u), me->metres, 1e-14), (t + ": metres per unit equals the definition").c_str());

  // Clause 2: conversion to and from each of the other 21 units is the ratio of the definitions; there and back multiplies to 1.
  bool all_to = true, all_back = true, all_model = true;
  int others = 0;
  for (const Ref& o : table) {
    if (o.u == u) continue;
    ++others;
    const double want = me->metres / o.metres;
    all_to = all_to && Rel(dino8::kernel::UnitScaleFactor(u, o.u), want, 1e-13);
    all_model = all_model && Rel(Model::UnitConversionFactor(u, o.u), want, 1e-13);
    all_back = all_back && Rel(dino8::kernel::UnitScaleFactor(u, o.u) * dino8::kernel::UnitScaleFactor(o.u, u), 1.0, 1e-13);
  }
  d8test::Check(others == 21 && all_to, (t + ": UnitScaleFactor to each of the 21 other units is the ratio of the definitions").c_str());
  d8test::Check(all_model, (t + ": Model::UnitConversionFactor agrees with the ratio of the definitions").c_str());
  d8test::Check(all_back, (t + ": the factor there and back multiplies to 1").c_str());
  d8test::Check(dino8::kernel::UnitScaleFactor(u, u) == 1.0 && Model::UnitConversionFactor(u, u) == 1.0, (t + ": a unit to itself is exactly 1").c_str());
  d8test::Check(dino8::kernel::UnitScaleFactor(u, UnitSystem::None) == 0.0 && dino8::kernel::UnitScaleFactor(UnitSystem::None, u) == 0.0 && Model::UnitConversionFactor(u, UnitSystem::None) == 1.0 &&
                    Model::UnitConversionFactor(UnitSystem::None, u) == 1.0,
                (t + ": the no-unit setting has no length: kernel factors 0, model factors 1").c_str());

  // Clause 3: the setting is stored in a .3dm file and read back, by the kernel and by openNURBS itself; another unit does not read back as this.
  const std::string path = "sq10_ux_unit_" + t + ".3dm";
  Model model;
  model.SetUnitSystem(u);
  d8test::Check(model.GetUnitSystem() == u, (t + ": the setting reads back before saving").c_str());
  model.AddCurve(Diagonal());
  d8test::Check(model.Save(path) == Result::Ok, (t + ": the model saves").c_str());
  Model loaded;
  d8test::Check(Model::Load(path, loaded) == Result::Ok && loaded.GetUnitSystem() == u, (t + ": the kernel reads the unit back from the file").c_str());
  ONX_Model raw;
  ON_TextLog quiet;
  d8test::Check(raw.Read(path.c_str(), &quiet) && raw.m_settings.m_ModelUnitsAndTolerances.m_unit_system.UnitSystem() == me->on,
                (t + ": openNURBS reads the unit of the saved file as the same unit").c_str());
  Model other;
  other.SetUnitSystem(u == UnitSystem::Meters ? UnitSystem::Feet : UnitSystem::Meters);
  d8test::Check(other.Save(path) == Result::Ok, (t + ": a second model saves").c_str());
  Model other_loaded;
  d8test::Check(Model::Load(path, other_loaded) == Result::Ok && other_loaded.GetUnitSystem() != u, (t + ": a file saved in another unit does not read back as this unit").c_str());
  std::remove(path.c_str());

  // Clause 4: converting a millimetre model to this unit and a model of this unit to millimetres scales all three coordinates exactly.
  Model to_unit;
  to_unit.SetUnitSystem(UnitSystem::Millimeters);
  to_unit.AddCurve(Diagonal());
  d8test::Check(to_unit.ConvertUnits(u) == Result::Ok && to_unit.GetUnitSystem() == u, (t + ": converting a millimetre model to this unit succeeds and sets it").c_str());
  const ON_Curve* c = FirstCurve(to_unit);
  const double f = 1e-3 / me->metres;  // 1 mm in this unit
  d8test::Check(c != nullptr && Rel(c->PointAtEnd().x, 1 * f, 1e-12) && Rel(c->PointAtEnd().y, 2 * f, 1e-12) && Rel(c->PointAtEnd().z, 2 * f, 1e-12) && c->PointAtStart().DistanceTo(ON_3dPoint(0, 0, 0)) == 0.0,
                (t + ": the end point (1, 2, 2) mm becomes (1, 2, 2) x 0.001 m / one unit in all three coordinates, the start stays at the origin").c_str());
  d8test::Check(c != nullptr && Rel(c->PointAtStart().DistanceTo(c->PointAtEnd()), 3 * f, 1e-12), (t + ": the length 3 mm becomes 3 x 0.001 m / one unit").c_str());
  Model from_unit;
  from_unit.SetUnitSystem(u);
  from_unit.AddCurve(Diagonal());
  d8test::Check(from_unit.ConvertUnits(UnitSystem::Millimeters) == Result::Ok && from_unit.GetUnitSystem() == UnitSystem::Millimeters, (t + ": converting a model of this unit to millimetres succeeds").c_str());
  const ON_Curve* c2 = FirstCurve(from_unit);
  const double g = me->metres / 1e-3;  // one of this unit in mm
  d8test::Check(c2 != nullptr && Rel(c2->PointAtEnd().x, 1 * g, 1e-12) && Rel(c2->PointAtEnd().y, 2 * g, 1e-12) && Rel(c2->PointAtEnd().z, 2 * g, 1e-12) && Rel(c2->PointAtStart().DistanceTo(c2->PointAtEnd()), 3 * g, 1e-12),
                (t + ": a 3-D diagonal of length 3 in this unit becomes 3 x metres-per-unit / 0.001 millimetres, every coordinate scaled").c_str());
  // Converting to or from the no-unit setting is refused and leaves the model alone.
  Model from_none;
  from_none.SetUnitSystem(UnitSystem::None);
  from_none.AddCurve(Diagonal());
  Model to_none;
  to_none.SetUnitSystem(u);
  to_none.AddCurve(Diagonal());
  const bool refused = from_none.ConvertUnits(u) == Result::Failed && from_none.GetUnitSystem() == UnitSystem::None && to_none.ConvertUnits(UnitSystem::None) == Result::Failed && to_none.GetUnitSystem() == u;
  const ON_Curve* c3 = FirstCurve(to_none);
  d8test::Check(refused && c3 != nullptr && c3->PointAtEnd().DistanceTo(ON_3dPoint(1, 2, 2)) == 0.0, (t + ": converting from or to the no-unit setting is refused and changes neither unit nor geometry").c_str());

  // Clause 5: names. Plural and singular in any letter case with blanks around, the exact abbreviation; unknown words are refused.
  UnitSystem got = UnitSystem::None;
  d8test::Check(dino8::kernel::ParseUnit(me->plural, got) && got == u, (t + ": the plural name parses").c_str());
  got = UnitSystem::None;
  d8test::Check(dino8::kernel::ParseUnit(Lower(me->singular), got) && got == u, (t + ": the singular name in lower case parses").c_str());
  got = UnitSystem::None;
  d8test::Check(dino8::kernel::ParseUnit(std::string("  ") + Upper(me->plural) + " \t", got) && got == u, (t + ": the name in capitals with blanks around parses").c_str());
  got = UnitSystem::None;
  d8test::Check(dino8::kernel::ParseUnit(me->abbr, got) && got == u, (t + ": the abbreviation parses").c_str());
  d8test::Check(std::string(dino8::kernel::UnitName(u)) == me->plural && std::string(dino8::kernel::UnitAbbreviation(u)) == me->abbr, (t + ": UnitName and UnitAbbreviation give the plural name and the abbreviation").c_str());
  got = UnitSystem::Meters;
  d8test::Check(!dino8::kernel::ParseUnit(std::string(me->plural) + "x", got) && got == UnitSystem::Meters && !dino8::kernel::ParseUnit("", got) && !dino8::kernel::ParseUnit("   ", got), (t + ": an unknown word, empty or blank text does not parse and leaves the result alone").c_str());
  {
    std::string wrong_first = me->plural, wrong_last = me->plural;
    wrong_first[0] = wrong_first[0] == 'X' ? 'Y' : 'X';
    wrong_last[wrong_last.size() - 1] = wrong_last[wrong_last.size() - 1] == 'x' ? 'y' : 'x';
    got = UnitSystem::Meters;
    d8test::Check(!dino8::kernel::ParseUnit(wrong_first, got) && !dino8::kernel::ParseUnit(wrong_last, got) && got == UnitSystem::Meters, (t + ": a name with a wrong first or last letter is not read as the unit").c_str());
  }
  // The abbreviation is exact (m, Mm and mm are three units) while names ignore case: the abbreviation with every letter's case flipped reads as
  // the unit whose exact abbreviation it is, else the unit whose name it equals ignoring case ("MIL" is Mil), else it is refused.
  {
    std::string flipped = me->abbr;
    for (char& ch : flipped) ch = std::islower(static_cast<unsigned char>(ch)) ? static_cast<char>(std::toupper(static_cast<unsigned char>(ch))) : static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    bool want_parsed = false;
    UnitSystem want = UnitSystem::None;
    for (const Ref& o : table) if (flipped == o.abbr) { want_parsed = true; want = o.u; }
    if (!want_parsed) {
      for (const Ref& o : table) if (Lower(flipped) == Lower(o.plural) || Lower(flipped) == Lower(o.singular)) { want_parsed = true; want = o.u; }
    }
    UnitSystem g2 = UnitSystem::None;
    const bool parsed = dino8::kernel::ParseUnit(flipped, g2);
    d8test::Check(parsed == want_parsed && (!parsed || g2 == want), (t + ": the abbreviation with every letter's case flipped reads as the unit that exact spelling or that name denotes, else is refused").c_str());
  }
  bool distinct = true;
  for (const Ref& o : table) {
    UnitSystem g3 = UnitSystem::None;
    if (o.u != u && dino8::kernel::ParseUnit(o.abbr, g3) && g3 == u) distinct = false;
  }
  d8test::Check(distinct, (t + ": no other unit's abbreviation parses as this unit").c_str());
  // The micro-sign spellings of um and uin; the sign alone is no unit.
  got = UnitSystem::None;
  d8test::Check(dino8::kernel::ParseUnit("\xC2\xB5m", got) && got == UnitSystem::Microns && dino8::kernel::ParseUnit("\xC2\xB5in", got) && got == UnitSystem::Microinches && !dino8::kernel::ParseUnit("\xC2\xB5", got) && !dino8::kernel::ParseUnit("\xC2\xB5mm", got),
                (t + ": the micro-sign spellings of um and uin parse; the sign alone and a longer word with it do not").c_str());
  // The whole table reads the same way.
  bool table_ok = true;
  for (const Ref& o : table) {
    UnitSystem a = UnitSystem::None, b = UnitSystem::None, c4 = UnitSystem::None;
    table_ok = table_ok && dino8::kernel::ParseUnit(o.abbr, a) && a == o.u && dino8::kernel::ParseUnit(o.plural, b) && b == o.u && dino8::kernel::ParseUnit(Lower(o.singular), c4) && c4 == o.u &&
               std::string(dino8::kernel::UnitName(o.u)) == o.plural && std::string(dino8::kernel::UnitAbbreviation(o.u)) == o.abbr;
  }
  d8test::Check(table_ok, (t + ": all 22 units read from their abbreviation, plural and singular, and report the listed name and abbreviation").c_str());
  int count = 0;
  for (UnitSystem v : dino8::kernel::AllLengthUnits()) if (v == u) ++count;
  d8test::Check(count == 1 && dino8::kernel::AllLengthUnits().size() == table.size(), (t + ": the unit is listed once among the 22 length units").c_str());
  d8test::Check(std::string(dino8::kernel::UnitName(UnitSystem::None)) == "None" && std::string(dino8::kernel::UnitAbbreviation(UnitSystem::None)).empty() && dino8::kernel::MetersPerUnit(UnitSystem::None) == 0.0 &&
                    std::string(dino8::kernel::UnitName(static_cast<UnitSystem>(99))).empty() && dino8::kernel::MetersPerUnit(static_cast<UnitSystem>(99)) == 0.0,
                (t + ": the no-unit setting is named None with no abbreviation and no length; an invalid value has neither name nor length").c_str());
}

// D8-RHINO-CENSUS-0530 .. 0548: one row per unit option.
D8_EXTRA_TEST(Sq10UxUnitMicrons) { CheckUnitOption(UnitSystem::Microns, "microns"); }
D8_EXTRA_TEST(Sq10UxUnitMillimeters) { CheckUnitOption(UnitSystem::Millimeters, "millimeters"); }
D8_EXTRA_TEST(Sq10UxUnitDecimeters) { CheckUnitOption(UnitSystem::Decimeters, "decimeters"); }
D8_EXTRA_TEST(Sq10UxUnitMeters) { CheckUnitOption(UnitSystem::Meters, "meters"); }
D8_EXTRA_TEST(Sq10UxUnitHectometers) { CheckUnitOption(UnitSystem::Hectometers, "hectometers"); }
D8_EXTRA_TEST(Sq10UxUnitKilometers) { CheckUnitOption(UnitSystem::Kilometers, "kilometers"); }
D8_EXTRA_TEST(Sq10UxUnitGigameters) { CheckUnitOption(UnitSystem::Gigameters, "gigameters"); }
D8_EXTRA_TEST(Sq10UxUnitMils) { CheckUnitOption(UnitSystem::Mils, "mils"); }
D8_EXTRA_TEST(Sq10UxUnitMiles) { CheckUnitOption(UnitSystem::Miles, "miles"); }
D8_EXTRA_TEST(Sq10UxUnitNauticalMiles) { CheckUnitOption(UnitSystem::NauticalMiles, "nauticalmiles"); }
D8_EXTRA_TEST(Sq10UxUnitAstronomicalUnits) { CheckUnitOption(UnitSystem::AstronomicalUnits, "astronomicalunits"); }
D8_EXTRA_TEST(Sq10UxUnitLightYears) { CheckUnitOption(UnitSystem::LightYears, "lightyears"); }

}  // namespace
