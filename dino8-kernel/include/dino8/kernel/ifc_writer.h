#pragma once

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel {

// A minimal IFC4 (ISO 16739-1, ISO 10303-21 STEP text) writer for the building elements the app's parametric components model:
// one IfcProject with IfcSite, IfcBuilding and one or more IfcBuildingStorey, and in each storey walls, slabs, columns and beams
// as IfcExtrudedAreaSolid bodies over a rectangle profile, with IfcElementQuantity (length, area, volume) and IfcPropertySet
// data. Pure text output, no geometry kernel; units are SI (metre, square metre, cubic metre, radian).
//
// Scope (what is NOT written): no IfcOwnerHistory (optional in IFC4), no materials, no openings or doors/windows, no profiles other
// than a rectangle, no representation maps or styles. The file is a valid, self-consistent STEP file with referential integrity
// (every #id used is defined); it is not certified against any IFC viewer's import.

struct IfcVec3 {
  double x = 0, y = 0, z = 0;
};

enum class IfcElementKind { Wall, Slab, Column, Beam };

enum class IfcQuantityKind { Length, Area, Volume };
struct IfcQuantity {
  IfcQuantityKind kind = IfcQuantityKind::Length;
  std::string name;
  double value = 0;
};

// One IfcPropertySingleValue. `text` is written as IfcLabel; `is_real` writes `real` as IfcReal instead.
struct IfcProperty {
  std::string name;
  std::string text;
  bool is_real = false;
  double real = 0;
  bool is_bool = false;  // written as IfcBoolean (.T. / .F.) taken from `boolean`; wins over is_real
  bool boolean = false;
};
struct IfcPropertySetSpec {
  std::string name;  // e.g. "Pset_WallCommon"
  std::vector<IfcProperty> properties;
};

// A swept-solid element: the rectangle profile (x_dim by y_dim, centred on the element origin in the placement's x/y plane) is
// extruded `depth` along the placement's local z axis.
//   Wall:   x_dim = length, y_dim = thickness, depth = height; origin = centre of the wall base at its start-to-end midpoint.
//   Slab:   x_dim, y_dim = footprint, depth = thickness; origin = footprint centre on the top face (the slab extrudes downward:
//           set axis_z = (0, 0, -1)).
//   Column: x_dim, y_dim = section, depth = height; origin = centre of the base.
//   Beam:   x_dim = width, y_dim = height of the section, depth = length; the local z axis runs along the beam.
// axis_z is the extrusion axis, ref_x the local x direction (any vector not parallel to axis_z; it is orthogonalised).
// A classification reference an element carries: `system` names the classification system (a model-level IfcClassificationSpec with that
// name supplies its source and edition when one is listed), `identification` is the code inside the system (for example "21.2"), `name`
// the code's title.
struct IfcClassRef {
  std::string system;
  std::string identification;
  std::string name;
};
struct IfcClassificationSpec {
  std::string name;     // the system's name; element references are matched to it exactly
  std::string source;   // publisher, "" = not stated
  std::string edition;  // "" = not stated
};

struct IfcElementSpec {
  IfcElementKind kind = IfcElementKind::Wall;
  std::string name;
  IfcVec3 origin;  // world coordinates (metres)
  IfcVec3 axis_z{0, 0, 1};
  IfcVec3 ref_x{1, 0, 0};
  double x_dim = 1, y_dim = 1, depth = 1;
  // Quantities written in addition to the standard base quantities the writer derives from the geometry (see below).
  std::vector<IfcQuantity> extra_quantities;
  std::vector<IfcPropertySetSpec> property_sets;

  // --- export controls (all default to "write exactly as before") ---
  // Class override: "" writes the class of `kind`; otherwise the element is written as this class (case-insensitive name, see
  // IfcClassOverrideSupported). An unsupported name is reported and the element keeps the class of its kind. An overridden element
  // carries no PredefinedType and its quantity set is named "BaseQuantities" (the Qto_ names belong to the standard classes).
  std::string ifc_class;
  // false: the element is hidden in the view being exported (see IfcModelSpec::visible_only).
  bool visible = true;
  // Classification references; elements sharing (system, identification) share one IfcClassificationReference and one
  // IfcRelAssociatesClassification.
  std::vector<IfcClassRef> classifications;
  // Surface colour (components 0..1, clamped) and transparency (0 opaque .. 1 clear, clamped), written as an IfcSurfaceStyle
  // with IfcSurfaceStyleRendering on the body when has_colour is set.
  bool has_colour = false;
  double colour_r = 0.8, colour_g = 0.8, colour_b = 0.8;
  double transparency = 0;
  // Named parameters of the element (name, value text), the source a property mapping reads (see IfcApplyPropertyMapping). The parameter
  // named IfcGuidParameterName() holds the element's stored GlobalId (see there).
  std::vector<std::pair<std::string, std::string>> parameters;
  // The IFC predefined type (the PredefinedType attribute) as the IFC4 enumeration item name, case-insensitive ("SOLIDWALL", "ceiling"); ""
  // keeps the default of the class. See IfcPredefinedTypeSupported.
  std::string predefined_type;
  // Composite structure. `layers` (outermost first, thicknesses in metres) is written as one IfcMaterialLayerSet with its
  // IfcMaterialLayerSetUsage for a wall (stacked across the wall thickness, y_dim) or a slab (stacked down from the top face, depth); the
  // thicknesses must be positive and add up to that thickness within 1e-6 or no layer is written. `material_list` writes the distinct
  // materials of the layers as one IfcMaterialList instead (what a composite without a layer structure gets), also for a column or beam.
  std::vector<std::pair<std::string, double>> layers;
  bool material_list = false;
  // Classification of the element: structural function (load-bearing or not) and position (exterior or interior). A value that is set is written as
  // the IfcBoolean property LoadBearing and IsExternal (in that order of the IFC property set definition: IsExternal first) of the standard common property
  // set of the element's kind (Pset_WallCommon, Pset_SlabCommon, Pset_ColumnCommon, Pset_BeamCommon); an unset value writes nothing. The properties are added to
  // a property set of the same name from `property_sets` when there is one (a property of the same name there is replaced), else a new set follows the others. An
  // element with a class override gets no classification properties (the report says so), and nothing is written when write_property_sets is false.
  std::optional<bool> load_bearing;
  std::optional<bool> exterior;
};

// Georeference of the file. `enabled` false writes nothing of it. IFC4 writes one IfcProjectedCRS and one IfcMapConversion (source = the model context,
// target = that CRS) and the IfcSite position; IFC2x3 has no map conversion, so only the IfcSite position is written (and the report says so).
// The map conversion numbers and the site elevation are written with the fewest digits that read back as exactly the same double (the other reals of the
// file have 12 significant digits, which is 1e-5 m for a northing of 5e6).
// A map point is  (E, N, H) = (eastings, northings, orthogonal_height) + scale * (a x - b y, b x + a y, z)  for a model point (x, y, z), with
// (a, b) = (x_axis_abscissa, x_axis_ordinate) the direction of the model x axis in the map. The CRS needs a name (else nothing but the site position is
// written); the optional texts are written as $ when empty.
struct IfcGeoreference {
  bool enabled = false;
  std::string crs_name;  // e.g. "EPSG:25832"
  std::string crs_description, geodetic_datum, vertical_datum, map_projection, map_zone;
  double eastings = 0, northings = 0, orthogonal_height = 0;
  double x_axis_abscissa = 1, x_axis_ordinate = 0;
  double scale = 1;
  // Site position, written in both schemas when has_site_position: latitude -90..90 and longitude -180..180 in degrees, elevation in metres.
  bool has_site_position = false;
  double latitude_deg = 0, longitude_deg = 0, elevation = 0;
};
// The map conversion that puts the model point (sx, sy, sz) (the survey point) at the map point (east, north, height) when the model x axis points
// `rotation_deg` counter-clockwise from the map east axis and the model units are `scale` map units: a = cos, b = sin of the rotation, and the origin
// offset is the map point minus scale * (a sx - b sy, b sx + a sy, sz). Returns enabled = true with the CRS fields left empty.
IfcGeoreference IfcGeoreferenceFromSurveyPoint(double sx, double sy, double sz, double east, double north, double height, double rotation_deg,
                                               double scale = 1.0);
// An angle in degrees as the four integers of IfcCompoundPlaneAngleMeasure: degrees, minutes, seconds, millionth seconds, the angle rounded to the
// nearest millionth of a second; a negative angle gives every component the negative sign (-0 is 0).
std::array<int, 4> IfcCompoundAngle(double degrees);

struct IfcStoreySpec {
  std::string name;
  double elevation = 0;
  std::vector<IfcElementSpec> elements;
};

enum class IfcSchema { Ifc4, Ifc2x3 };

struct IfcModelSpec {
  // Schema of the file. Ifc4 writes FILE_SCHEMA(('IFC4')) and optional owner history; Ifc2x3 writes FILE_SCHEMA(('IFC2X3')), one
  // IfcOwnerHistory referenced by every rooted entity, no PredefinedType on walls, columns and beams, and four-attribute quantities
  // (no Formula), wraps styles in IfcPresentationStyleAssignment, and writes the 2x3 classification attribute lists.
  IfcSchema schema = IfcSchema::Ifc4;
  // The model view named in FILE_DESCRIPTION ("ViewDefinition [<this>]"); "" = the default of the schema (IFC4: CoordinationView,
  // IFC2x3: CoordinationView_V2.0).
  std::string view_definition;
  // true: only elements with visible == true are written (every other entity, relation and quantity of a hidden element is
  // omitted; the GlobalIds of the remaining elements are the same as in a full export).
  bool visible_only = false;
  // true: a wall or column that crosses storey elevations is cut at each of them (see IfcSplitAtStoreys).
  bool split_multistorey = false;
  // false: no IfcElementQuantity (and no relation to one) is written for any element.
  bool write_quantities = true;
  // false: the elements' property sets (IfcElementSpec::property_sets) are not written.
  bool write_property_sets = true;
  std::vector<IfcClassificationSpec> classifications;
  IfcGeoreference georeference;
  std::string project_name = "Project";
  std::string site_name = "Site";
  std::string building_name = "Building";
  std::vector<IfcStoreySpec> storeys;
  std::string file_name = "model.ifc";
  std::string timestamp = "2026-01-01T00:00:00";  // ISO 8601, written to FILE_NAME verbatim (fixed so output is reproducible)
  std::string author = "Dino 8";
};

// The base quantities the writer derives from the extrusion geometry for each kind (all exact products of the dimensions):
//   Wall   (Qto_WallBaseQuantities):   Length = x_dim, Width = y_dim, Height = depth, GrossFootprintArea = x_dim * y_dim,
//                                      GrossSideArea = x_dim * depth, GrossVolume = x_dim * y_dim * depth
//   Slab   (Qto_SlabBaseQuantities):   Depth = depth, Perimeter = 2 * (x_dim + y_dim), GrossArea = x_dim * y_dim, GrossVolume
//   Column (Qto_ColumnBaseQuantities): Length = depth, CrossSectionArea = x_dim * y_dim, GrossVolume
//   Beam   (Qto_BeamBaseQuantities):   Length = depth, CrossSectionArea = x_dim * y_dim, GrossVolume
std::vector<IfcQuantity> IfcBaseQuantities(const IfcElementSpec& e);

// True when `name` (case-insensitive, with or without the Ifc prefix case) is a class IfcElementSpec::ifc_class may name in `schema`:
// IfcWall, IfcSlab, IfcColumn, IfcBeam, IfcCovering, IfcMember, IfcPlate, IfcBuildingElementProxy and, in IFC4 only, IfcFooting.
bool IfcClassOverrideSupported(const std::string& name, IfcSchema schema);

// Cuts walls and columns (vertical extrusions, axis_z = +z) at the elevations of the storeys they cross. The pieces of an element are
// placed in the storey whose elevation is the highest one at or below the piece's bottom (the lowest storey when the piece starts
// below all of them); an elevation within 1e-6 m of an end of the element is not a cut. A piece keeps every field of the element
// except origin.z, depth and name ("<name> [k/n]", 1-based, bottom to top); an uncut element is returned unchanged. Slabs, beams and
// elements whose axis is not +z are never cut.
std::vector<IfcStoreySpec> IfcSplitAtStoreys(const std::vector<IfcStoreySpec>& storeys);

// The export choices offered for the schema and model view: key, label, schema, view definition string.
struct IfcExportPreset {
  std::string key;
  std::string label;
  IfcSchema schema;
  std::string view_definition;
};
const std::vector<IfcExportPreset>& IfcExportPresets();
// Sets model.schema and model.view_definition from the preset with this key; false (model untouched) for an unknown key.
bool IfcApplyExportPreset(IfcModelSpec& model, const std::string& key);

// A saved set of export choices. Text form (UTF-8, one `key=value` per line, the first line `ifc-export-setup 1`, `#` lines are comments, keys
// in any order, each at most once, missing keys keep the defaults below): name, schema (IFC4 | IFC2X3), view (a view definition, empty = the schema's
// default), visible_only, split_multistorey, base_quantities, property_sets (true | false).
struct IfcExportSetup {
  std::string name = "Default";
  IfcSchema schema = IfcSchema::Ifc4;
  std::string view_definition;
  bool visible_only = false;
  bool split_multistorey = false;
  bool base_quantities = true;
  bool property_sets = true;
};
std::string IfcExportSetupToText(const IfcExportSetup& setup);
// Parses the text form; false (setup untouched, `error` says why and on which line) for a wrong first line, an unknown key, a repeated key, a line
// without `=`, a value that is not valid for its key (booleans are exactly true or false), or a name that is empty.
bool IfcExportSetupFromText(const std::string& text, IfcExportSetup& setup, std::string* error = nullptr);
// Copies the setup's choices into the model (schema, view definition, the four switches); nothing else of the model changes.
void IfcApplyExportSetup(IfcModelSpec& model, const IfcExportSetup& setup);

// Property mapping: which property sets an element gets from its parameters. Text form: `#` comments and blank lines are ignored; `set <Pset
// name>: <kinds>` opens a set, <kinds> = `*` or a comma list of wall, slab, column, beam; the indented lines after it are `<Property name> = <type>
// <parameter>` with type `label` (text) or `real` (a number written as the parameter's value text).
struct IfcPropertyMappingEntry {
  std::string name;
  bool is_real = false;
  std::string parameter;
};
struct IfcPropertyMappingSet {
  std::string name;
  std::vector<IfcElementKind> kinds;  // empty = every kind
  std::vector<IfcPropertyMappingEntry> entries;
};
// false (`sets` untouched, `error` names the line) for a property line before any set, a set without a name or kinds, an unknown kind or type, an
// empty property or parameter name, a set without any property, or a line that is neither a comment, a set nor a property.
bool ParseIfcPropertyMapping(const std::string& text, std::vector<IfcPropertyMappingSet>& sets, std::string* error = nullptr);
// Adds to every element of a mapped kind one IfcPropertySetSpec per set: the properties whose parameter the element has (a real whose value text is
// not a number is left out and reported); a set with no property left is not added. Existing property sets of the element are kept in front.
void IfcApplyPropertyMapping(IfcModelSpec& model, const std::vector<IfcPropertyMappingSet>& sets, std::vector<std::string>* report = nullptr);

// The name of the element parameter that stores the element's IFC GlobalId. When the parameter holds a valid IfcGloballyUniqueId (exactly 22
// characters of 0-9 A-Z a-z _ $, the first one 0-3 as the value has 128 bits) WriteIfc4 writes it as the GlobalId of the element, so the id survives
// reordering, renaming and moving of the element; a value that is not valid, or that an earlier element already uses, is reported and replaced by the
// generated id.
const char* IfcGuidParameterName();
bool IfcGuidIsValid(const std::string& guid);
// Stores in every element that has no valid, unused IfcGUID parameter the GlobalId a full export (visible_only and split_multistorey off) writes for it
// now, adding or replacing the parameter; elements that already hold a valid one keep it. Returns the number of elements changed.
int IfcStoreGuids(IfcModelSpec& model);
// True when `value` (case-insensitive) is a PredefinedType enumeration item the IFC `schema` defines for the entity `ifc_class` ("IfcWall"..., case-
// insensitive): IFC4 for IfcWall, IfcSlab, IfcColumn, IfcBeam, IfcCovering, IfcMember and IfcPlate, IFC2x3 for IfcSlab only (the other classes have
// no such attribute there). USERDEFINED is not offered; NOTDEFINED is.
bool IfcPredefinedTypeSupported(const std::string& ifc_class, const std::string& value, IfcSchema schema);

// Writes the IFC STEP text (IFC4 unless model.schema says otherwise). `report`, when given, receives one line for every
// refused or notable choice (unsupported class override, hidden elements left out, elements cut at storeys). Entity ids are consecutive from #1 in a fixed order, GlobalIds are derived deterministically from the
// names and positions, so the same model always yields the same bytes.
std::string WriteIfc4(const IfcModelSpec& model, std::vector<std::string>* report = nullptr);

// Formats a real in STEP syntax (always with a decimal point, "1.E-05" style exponents, shortest round-trip-safe 12 digits). A non-finite value is
// written as 0. (STEP has no literal for it) and so is a negative zero.
std::string IfcReal(double v);
// STEP string literal: quotes doubled, backslash doubled, non-ASCII characters written as \X2\....\X0\ (BMP only; others '?').
std::string IfcString(const std::string& utf8);
// 22-character IfcGloballyUniqueId (128 bits in the IFC base-64 alphabet) derived from a seed string.
std::string IfcGuid(const std::string& seed);

}  // namespace dino8::kernel
