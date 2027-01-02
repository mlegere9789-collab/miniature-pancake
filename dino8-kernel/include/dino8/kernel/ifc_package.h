#pragma once

#include <string>

namespace dino8::kernel {

// IFC file containers. A plain IFC file is ISO 10303-21 text (STEP physical file): it starts with "ISO-10303-21;" and ends with "END-ISO-10303-21;"
// (white space, a UTF-8 byte order mark before the first and white space after the last are allowed). An .ifcZIP file is a ZIP archive that holds exactly
// one such file, named *.ifc, stored in the archive deflated when that is smaller. The kind of a file is decided from its content, not from its name: a
// file that begins with the ZIP local header signature "PK\x03\x04" is read as an archive, any other file as plain STEP text.
//
// Not covered here (open row D8-ARCHICAD-SPLIT-7801): the XML encoding (.ifcXML), whose element layout follows the schema, and the checking of the STEP text
// beyond its first and last line.
enum class IfcContainer { Step, Zip };

// True when `text` has the shape of a STEP physical file (see above).
bool IsStepText(const std::string& text);

// Writes `step_text` as an .ifcZIP; `inner_name` is the name of the one entry and must be a plain file name (no '/', no control character, not empty) ending
// in ".ifc" (any case). Fails for text that is not STEP.
bool WriteIfcZip(const std::string& path, const std::string& step_text, const std::string& inner_name, std::string* error = nullptr);

// Reads a plain or zipped IFC file; `kind` (optional) says which it was. Fails for an archive that does not hold exactly one *.ifc entry or whose entry
// is not STEP text, for plain text that is not STEP, for an empty or missing file.
bool ReadIfc(const std::string& path, std::string& step_text, IfcContainer* kind = nullptr, std::string* error = nullptr);

}  // namespace dino8::kernel
