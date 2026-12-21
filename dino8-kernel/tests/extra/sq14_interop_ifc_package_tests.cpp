// SQ14 interop squad: IFC containers, plain STEP (.ifc) and compressed (.ifcZIP) (ifc_package.h).
//
// Row D8-ARCHICAD-IFC-0056 (IFC data read and written as STEP and as a compressed .ifcZIP; the XML encoding is split off)
//   -> Sq14InteropIfcZipWriteDecoded, Sq14InteropIfcReadForms, Sq14InteropIfcStepShape
//
// ORACLE. ISO 10303-21 (STEP physical file): the text starts with "ISO-10303-21;" and ends with "END-ISO-10303-21;"; buildingSMART's .ifcZIP: a ZIP archive
// (PKWARE APPNOTE; local header signature "PK\3\4", central directory, deflate method 8 or stored 0, CRC-32) holding one .ifc file. The archive is read
// with the independent reader of sq14_interop_bcf_support.h (central directory, zlib inflate, CRC-32) and the archives read here are assembled by its
// writer; the kernel's reader and writer are never used to produce an expectation.
//
// Clauses:
//  p1 an .ifcZIP holds exactly one entry, named as asked, whose data is the STEP text byte for byte; it is deflated when that is smaller and stored when not;
//     a repetitive model text gets smaller; the file begins with PK\3\4;
//  p2 a plain .ifc is read as it is and an .ifcZIP is read to the same text; the kind says which; the kind is decided by content, not by file name;
//  p3 STEP shape: the first line, the last line, a byte order mark and white space around them, the shortest file (head and tail only), a missing or altered
//     head or tail, lower case, text before the head or after the tail are decided as ISO 10303-21 says;
//  p4 refused when reading: no .ifc entry, two .ifc entries, an .ifc entry that is not STEP, a damaged archive, plain text that is not STEP, an empty and a
//     missing file; accepted: .IFC and .Ifc entry names, an entry inside a folder; refused when writing: text that is not STEP, an entry name that is empty,
//     has no .ifc end, has a slash or a control character.
// ============================================================================================================================================
#include <string>
#include <vector>

#include "dino8/kernel/ifc_package.h"
#include "sq14_interop_bcf_support.h"
#include "test_registry.h"

namespace {

using dino8::kernel::IfcContainer;
using dino8::kernel::IsStepText;
using dino8::kernel::ReadIfc;
using dino8::kernel::WriteIfcZip;
using sq14b::TempPath;
using sq14b::ZEntry;

std::string StepText(int walls) {
  std::string s = "ISO-10303-21;\nHEADER;\nFILE_DESCRIPTION(('ViewDefinition [CoordinationView]'),'2;1');\nFILE_NAME('t.ifc','2026-12-21T00:00:00',(''),(''),'','','');\nFILE_SCHEMA(('IFC4'));\nENDSEC;\nDATA;\n";
  for (int i = 1; i <= walls; ++i) {
    s += "#" + std::to_string(i) + "=IFCWALL('0YvctVUKr0kugbFTf53O9L',$,'Wall " + std::to_string(i) + "',$,$,$,$,$,.STANDARD.);\n";
  }
  s += "ENDSEC;\nEND-ISO-10303-21;\n";
  return s;
}

ZEntry E(const std::string& name, const std::string& data, int method = 8) {
  ZEntry z;
  z.name = name;
  z.data = data;
  z.method = method;
  return z;
}

bool ReadText(const std::string& bytes, std::string& text, IfcContainer* kind = nullptr, std::string* err = nullptr) {
  const std::string p = TempPath("read.bin");
  sq14b::WriteBytes(p, bytes);
  return ReadIfc(p, text, kind, err);
}

D8_EXTRA_TEST(Sq14InteropIfcZipWriteDecoded) {
  const std::string step = StepText(400);
  const std::string path = TempPath("model.ifcZIP");
  std::string err;
  d8test::Check(WriteIfcZip(path, step, "model.ifc", &err), "ifcZIP: a STEP text is written as an .ifcZIP");
  const std::string bytes = sq14b::ReadBytes(path);
  d8test::Check(bytes.compare(0, 4, std::string("PK\x03\x04", 4)) == 0, "ifcZIP: the file begins with the ZIP local header signature");
  bool ok = false;
  const std::vector<ZEntry> z = sq14b::ReadZip(bytes, ok);
  d8test::Check(ok && z.size() == 1 && z[0].name == "model.ifc" && z[0].data == step, "ifcZIP: the archive has exactly one entry, model.ifc, whose data is the STEP text byte for byte (CRC-32 valid)");
  d8test::Check(ok && z.size() == 1 && z[0].method == 8 && z[0].comp < z[0].data.size() / 4 && bytes.size() < step.size() / 4, "ifcZIP: a repetitive model text is deflated to under a quarter of its size");
  // A tiny file: the method follows the size.
  const std::string tiny = "ISO-10303-21;END-ISO-10303-21;";
  const std::string tp = TempPath("tiny.ifcZIP");
  bool okTiny = false;
  const bool wroteTiny = WriteIfcZip(tp, tiny, "t.ifc");
  const std::vector<ZEntry> tz = sq14b::ReadZip(sq14b::ReadBytes(tp), okTiny);
  d8test::Check(wroteTiny && okTiny && tz.size() == 1 && tz[0].data == tiny && tz[0].method == (sq14b::DeflatedSize(tiny) < tiny.size() ? 8 : 0), "ifcZIP: the shortest STEP file is stored or deflated by size and reads back");
  // Entry names.
  bool names = true;
  for (const char* n : {"model.ifc", "MODEL.IFC", "my model.Ifc", "a.b.ifc", "\xC3\xA9t\xC3\xA9.ifc"}) {
    bool o = false;
    const std::string np = TempPath("names.ifcZIP");
    const bool w = WriteIfcZip(np, step, n);
    const std::vector<ZEntry> nz = sq14b::ReadZip(sq14b::ReadBytes(np), o);
    names = names && w && o && nz.size() == 1 && nz[0].name == n;
  }
  d8test::Check(names, "ifcZIP: the entry gets the name asked for (any case of .ifc, spaces, dots, non ASCII)");
  // The name ".ifc" alone is a valid entry name; "ifc" is not.
  bool ok4 = false;
  const std::string p4 = TempPath("dotifc.ifcZIP");
  const bool w4 = WriteIfcZip(p4, step, ".ifc");
  const std::vector<ZEntry> z4 = sq14b::ReadZip(sq14b::ReadBytes(p4), ok4);
  d8test::Check(w4 && ok4 && z4.size() == 1 && z4[0].name == ".ifc" && !WriteIfcZip(TempPath("x.ifcZIP"), step, "ifc") && !WriteIfcZip(TempPath("x.ifcZIP"), step, "x.abfc") && !WriteIfcZip(TempPath("x.ifcZIP"), step, "x.jfc") && !WriteIfcZip(TempPath("x.ifcZIP"), step, "x.icc"),
                "ifcZIP: the entry name .ifc is written, ifc and names that end in three of the four characters are refused");
  // Writing refusals.
  std::string e1, e2;
  const std::string rp = TempPath("refused.ifcZIP");
  d8test::Check(!WriteIfcZip(rp, "not step", "m.ifc", &e1) && !e1.empty() && !WriteIfcZip(rp, "", "m.ifc") && !WriteIfcZip(rp, step, "", &e2) && !e2.empty() && !WriteIfcZip(rp, step, "model.txt") && !WriteIfcZip(rp, step, "model.ifcx") &&
                    !WriteIfcZip(rp, step, "ifc") && !WriteIfcZip(rp, step, "a/b.ifc") && !WriteIfcZip(rp, step, "/b.ifc") && !WriteIfcZip(rp, step, "a\\b.ifc") && !WriteIfcZip(rp, step, "a\x01.ifc") && !WriteIfcZip(rp, step, "..") &&
                    !WriteIfcZip("/nonexistent_dir_sq14/x.ifcZIP", step, "m.ifc", &e1) && !e1.empty(),
                "ifcZIP: text that is not STEP, an empty, extension-less, foreign-extension or path-like entry name and an unwritable path are refused with a message");
}

D8_EXTRA_TEST(Sq14InteropIfcReadForms) {
  const std::string step = StepText(30);
  std::string text;
  IfcContainer kind = IfcContainer::Zip;
  std::string err;
  d8test::Check(ReadText(step, text, &kind, &err) && text == step && kind == IfcContainer::Step, "IFC read: a plain STEP file is read as it is, kind Step");
  text.clear();
  d8test::Check(ReadText(step, text) && text == step, "IFC read: the kind pointer is optional");
  // The same text in an archive assembled here, deflated and stored.
  for (int method : {8, 0}) {
    text.clear();
    kind = IfcContainer::Step;
    d8test::Check(ReadText(sq14b::BuildZip({E("x.ifc", step, method)}), text, &kind, &err) && text == step && kind == IfcContainer::Zip, method == 8 ? "IFC read: an .ifcZIP with a deflated entry is read to the same text, kind Zip" : "IFC read: an .ifcZIP with a stored entry is read to the same text");
  }
  // Content decides, not the name: the files are written under the wrong extension.
  const std::string zipBytes = sq14b::BuildZip({E("x.ifc", step)});
  sq14b::WriteBytes(TempPath("is_zip.ifc"), zipBytes);
  sq14b::WriteBytes(TempPath("is_step.ifcZIP"), step);
  std::string t1, t2;
  IfcContainer k1 = IfcContainer::Step, k2 = IfcContainer::Zip;
  d8test::Check(ReadIfc(TempPath("is_zip.ifc"), t1, &k1) && t1 == step && k1 == IfcContainer::Zip && ReadIfc(TempPath("is_step.ifcZIP"), t2, &k2) && t2 == step && k2 == IfcContainer::Step,
                "IFC read: a zip named .ifc is read as a zip and STEP text named .ifcZIP as text");
  // Entry names and folders.
  bool forms = true;
  for (const char* n : {"x.IFC", "x.Ifc", "folder/sub/model.ifc"}) {
    text.clear();
    forms = forms && ReadText(sq14b::BuildZip({E(n, step)}), text) && text == step;
  }
  d8test::Check(forms, "IFC read: the entry may end in .IFC or .Ifc and may lie in a folder");
  // The shortest names: ".ifc" (an entry that is nothing but the extension) counts, "ifc" and "fc" do not; names that end in three of the four characters do not.
  text.clear();
  d8test::Check(ReadText(sq14b::BuildZip({E(".ifc", step)}), text) && text == step && ReadText(sq14b::BuildZip({E("a.IFC", step)}), text), "IFC read: an entry named .ifc, and one named a.IFC, are the .ifc file");
  int wrongName = 0;
  for (const char* n : {"ifc", "fc", "c", "x.abfc", "x.ifd", "x.jfc", "x.icc", "x.ifcc", "x.fic", "xifc", ".if", "x.ifc.bak", "ifc.txt"}) {
    std::string t, m;
    if (ReadText(sq14b::BuildZip({E(n, step)}), t, nullptr, &m) || m.empty()) ++wrongName;
  }
  d8test::Check(wrongName == 0, "IFC read: entries called ifc, fc, x.abfc, x.ifd, x.jfc, x.icc, x.ifcc, x.fic, xifc, .if, x.ifc.bak or ifc.txt are not .ifc files");
  // Other entries next to the .ifc are ignored; the .ifc may come second.
  text.clear();
  d8test::Check(ReadText(sq14b::BuildZip({E("readme.txt", "hello"), E("x.ifc", step), E("thumb.png", "png")}), text) && text == step, "IFC read: other entries of the archive are ignored");
  // Refusals.
  struct Bad { const char* what; std::string bytes; };
  const Bad bads[] = {
      {"no .ifc entry", sq14b::BuildZip({E("readme.txt", "hello")})},
      {"empty archive", sq14b::BuildZip({})},
      {"two .ifc entries", sq14b::BuildZip({E("a.ifc", step), E("b.ifc", step)})},
      {"entry not STEP", sq14b::BuildZip({E("a.ifc", "hello")})},
      {"entry empty", sq14b::BuildZip({E("a.ifc", "", 0)})},
      {"entry name ends .ifcx", sq14b::BuildZip({E("a.ifcx", step)})},
      {"damaged crc", sq14b::BuildZip({E("a.ifc", step)}, "a.ifc")},
      {"truncated archive", sq14b::BuildZip({E("a.ifc", step)}).substr(0, 100)},
      {"PK header only", std::string("PK\x03\x04", 4)},
      {"plain text not STEP", "hello world"},
      {"plain text with only the head", "ISO-10303-21;\nHEADER;\nENDSEC;\n"},
      {"empty file", ""}};
  int accepted = 0;
  for (const Bad& b : bads) {
    std::string t, m;
    if (ReadText(b.bytes, t, nullptr, &m) || m.empty()) ++accepted;
  }
  std::string t3, m3;
  d8test::Check(accepted == 0 && !ReadIfc("/nonexistent_dir_sq14/none.ifc", t3, nullptr, &m3) && !m3.empty(), "IFC read: archives without or with several .ifc entries, a foreign entry, damage, plain text that is not STEP, an empty and a missing file are refused with a message");
  std::string keep = "kept";
  ReadText("junk", keep);
  d8test::Check(keep == "kept", "IFC read: a refused file leaves the text as it was");
}

D8_EXTRA_TEST(Sq14InteropIfcStepShape) {
  const std::string head = "ISO-10303-21;", tail = "END-ISO-10303-21;";
  struct Case { const char* what; std::string text; bool step; };
  const Case cases[] = {
      {"head and tail only", head + tail, true},
      {"with data", head + "\nHEADER;\nENDSEC;\nDATA;\nENDSEC;\n" + tail + "\n", true},
      {"byte order mark", "\xEF\xBB\xBF" + head + "\n" + tail, true},
      {"white space around", " \t\r\n" + head + "\n" + tail + " \r\n\t ", true},
      {"head and tail with one character less", head + tail.substr(0, tail.size() - 1), false},
      {"tail without its first character", head + tail.substr(1), false},
      {"head without semicolon", "ISO-10303-21\n" + tail, false},
      {"tail without semicolon", head + "\nEND-ISO-10303-21", false},
      {"lower case head", "iso-10303-21;\n" + tail, false},
      {"lower case tail", head + "\nend-iso-10303-21;", false},
      {"text before the head", "/* x */\n" + head + "\n" + tail, false},
      {"text after the tail", head + "\n" + tail + "\ntrailing", false},
      {"two byte order marks", "\xEF\xBB\xBF\xEF\xBB\xBF" + head + tail, false},
      {"tail first", tail + head, false},
      {"tail only", tail, false},
      {"head only", head, false},
      {"empty", "", false},
      {"white space only", " \n ", false},
      {"nul inside is no matter for the shape", head + std::string("\0", 1) + tail, true},
      {"head twice", head + head + tail, true}};
  int wrong = 0;
  std::string wrongWhat;
  for (const Case& c : cases) {
    if (IsStepText(c.text) != c.step) {
      ++wrong;
      wrongWhat += std::string(c.what) + "; ";
    }
  }
  d8test::Check(wrong == 0, wrongWhat.empty() ? "STEP shape: the head, the tail, a byte order mark, white space, the shortest file and every near miss are decided as ISO 10303-21 says" : wrongWhat.c_str());
}

}  // namespace
