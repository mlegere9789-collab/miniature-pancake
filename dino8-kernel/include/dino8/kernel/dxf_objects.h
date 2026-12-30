#pragma once

#include <string>
#include <vector>

#include "dino8/kernel/dxf_doc.h"

namespace dino8::kernel::dxf {

// Interchange rules of the DXF document layer that are plain public format facts: the group layout of a set of OBJECTS records, the CLASSES
// records, the typed HEADER variables, and the Julian date of a calendar time. Written from the public DXF reference layouts and from the
// mathematics of the Julian day number; nothing here comes from a vendor binary or help text.
//
// OBJECTS records. A record is "0 TYPE", "5 handle", an optional reactor block ("102 {ACAD_REACTORS", one "330 handle" per reactor, "102 }"),
// "330 owner handle", then the subclass markers (100) and fields of the type, in the order of the schema of the type. The schema of a type fixes
// which groups follow each marker, how often a group (or a group tuple) may repeat, and what each value must be (a 0/1 flag, a handle, a
// non-empty text, or any value that fits the value type of its group code). Types: GROUP, IDBUFFER, IMAGEDEF, IMAGEDEF_REACTOR, LAYER_FILTER,
// LAYER_INDEX, LIGHTLIST, RASTERVARIABLES, SECTIONMANAGER, SORTENTSTABLE, PDFDEFINITION / DGNDEFINITION / DWFDEFINITION (one schema),
// VBA_PROJECT, WIPEOUTVARIABLES and XRECORD.
struct ObjectData {
  std::string type;
  std::string handle;
  std::string owner;
  std::vector<std::string> reactors;
  std::vector<Group> fields;  // the groups after the subclass markers, markers left out
};
bool IsKnownObjectType(const std::string& type);
bool BuildObjectRecord(const ObjectData& object, Record& out, std::string* error = nullptr);
bool ParseObjectRecord(const Record& record, ObjectData& out, std::string* error = nullptr);

// CLASSES: "0 CLASS", 1 record name, 2 C++ class name, 3 application name, 90 proxy flags, 91 instance count, 280 was-a-proxy flag (0/1), 281 is-an-entity flag
// (0/1), all seven present in that order.
struct ClassRecord {
  std::string record_name;
  std::string cpp_name;
  std::string application;
  long long proxy_flags = 0;
  long long instance_count = 0;
  int was_proxy = 0;
  int is_entity = 0;
};
bool BuildClassRecord(const ClassRecord& c, Record& out, std::string* error = nullptr);
bool ParseClassRecord(const Record& record, ClassRecord& out, std::string* error = nullptr);
bool BuildClassesSection(const std::vector<ClassRecord>& classes, const std::string& version, Section& out, std::string* error = nullptr);
bool ParseClassesSection(const Section& section, std::vector<ClassRecord>& out, std::string* error = nullptr);

// HEADER: "9 $NAME" followed by the value groups of the variable. Known variables have fixed group codes (see the table in the source); an unknown
// variable keeps its groups, each of which must fit the value type of its code. $FINGERPRINTGUID and $VERSIONGUID must be "{8-4-4-4-12 hex digits}".
struct HeaderVar {
  std::string name;
  std::vector<Group> values;
};
bool HeaderVariableCodes(const std::string& name, std::vector<int>& codes);
bool BuildHeaderSection(const std::vector<HeaderVar>& vars, Section& out, std::string* error = nullptr);
bool ParseHeaderSection(const Section& section, std::vector<HeaderVar>& out, std::string* error = nullptr);

// Julian date (days, UTC, proleptic Gregorian calendar) of a calendar time, its inverse to the whole second, and elapsed seconds as day fractions.
bool JulianDateOf(int year, int month, int day, int hour, int minute, double second, double& jd);
bool CalendarOfJulianDate(double jd, int& year, int& month, int& day, int& hour, int& minute, int& second);
double DaysOfSeconds(double seconds);

}  // namespace dino8::kernel::dxf
