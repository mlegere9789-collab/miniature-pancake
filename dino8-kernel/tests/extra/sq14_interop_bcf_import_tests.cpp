// SQ14 interop squad: BCF 2.x issue import (bcf.h Load, OpenViewpoint) and the ZIP package layer (zip_pkg.h).
//
// Row D8-ARCHICAD-CENSUS-0286 (BCF import reads the issues of a BCF file)
//   -> Sq14InteropBcfImportBuiltArchives, Sq14InteropBcfImportRefusals, Sq14InteropBcfRoundTrip, Sq14InteropZipPackageParts
// Row D8-ARCHICAD-IFC-0035 (opening an imported issue restores its saved view and elements, identified by IFC GUID, without re-importing the IFC file)
//   -> Sq14InteropBcfOpenViewpoint
//
// ORACLE. The public BCF 2.0 / 2.1 layout (see sq14_interop_bcf_export_tests.cpp), the ZIP file format (PKWARE APPNOTE: local headers, central directory,
// end record, stored and deflate methods, CRC-32) and XML 1.0 (entities, CDATA, comments, declarations, single quoted attributes, byte order mark). The
// archives read here are assembled in this file, byte by byte, by the independent ZIP writer of sq14_interop_bcf_support.h in the way other tools write
// them (deflate and stored entries, other element order, extra elements, namespace declarations, CDATA, character references); the expected topics are
// worked out by hand from that text. The kernel's writer is only used for the round trip, whose expectation is the input itself.
//
// Clauses:
//  i1 a BCF 2.0 archive from another tool is read: topics in archive order (the markup.bcf parts), folders without markup and parts outside folders ignored;
//     Topic Guid / TopicType / TopicStatus attributes (single quoted), Title with entity and character references, Priority, Labels (several), CreationDate /
//     CreationAuthor / AssignedTo, Description in CDATA, unknown elements (Header, ReferenceLink, Index, ModifiedDate, DocumentReference, VerbalStatus, ...)
//     ignored; comments in order with Date, Author, text and their viewpoint reference; viewpoints in order;
//  i2 viewpoint files: perspective camera numbers (exponent form, padded), direction, up, field of view; orthogonal camera with its scale; the selected
//     components in order (a Component without IfcGuid and the components of Visibility are not selection); the snapshot bytes; a missing viewpoint file or
//     snapshot leaves the viewpoint without it and gives one warning each;
//  i3 stored and deflated entries both read; a byte order mark, a declaration, comments and processing instructions are skipped; dates are kept as written;
//  i4 refused: a version other than 2.0 and 2.1, a missing or malformed bcf.version, markup that is not well formed (unclosed, mismatched, bad attribute,
//     repeated attribute, trailing text, DOCTYPE, unknown or out of range entity), a Markup without Topic or a Topic without Guid, a camera with a missing or
//     non numeric number, a viewpoint part that is not a VisualizationInfo, a CRC mismatch, a truncated or empty file, a file that is not a ZIP archive, an
//     unsafe part name, a missing file;
//  i5 a save followed by a load gives back every field of every topic exactly (text with markup characters, line breaks, padding, accented characters; doubles;
//     snapshots; references);
//  o1 opening a viewpoint gives its camera as saved, the elements of the selection found by exact IFC GlobalId in selection order without repeats, the
//     GlobalIds not found; a viewpoint without camera, an empty selection, an index beyond the viewpoints are handled; the element index is not changed;
//  z1 the package layer: names, order, stored versus deflated, empty parts, large parts; unsafe names and repeated names refused on writing and reading; every
//     damaged field of an archive (method, flags, sizes, offsets, CRC, end record, truncation) is refused; directory entries skipped; a comment after the end record.
// ============================================================================================================================================
#include <cmath>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/bcf.h"
#include "dino8/kernel/zip_pkg.h"
#include "sq14_interop_bcf_support.h"
#include "test_registry.h"

namespace {

namespace bcf = dino8::kernel::bcf;
namespace zip = dino8::kernel::zip;
using sq14b::BuildZip;
using sq14b::TempPath;
using sq14b::ZEntry;

std::string Hex(const char* h) {
  std::string out;
  for (size_t i = 0; h[i] != '\0' && h[i + 1] != '\0'; i += 2) {
    const char pair[3] = {h[i], h[i + 1], '\0'};
    out.push_back(static_cast<char>(std::strtol(pair, nullptr, 16)));
  }
  return out;
}

const std::string kPng = Hex("89504E470D0A1A0A0000000D4948445200000001000000010806000000" "1F15C489" "0000000A49444154789C63000100000500010D0A2DB4" "0000000049454E44AE426082");

ZEntry E(const std::string& name, const std::string& data, int method = 0) {
  ZEntry z;
  z.name = name;
  z.data = data;
  z.method = method;
  return z;
}

bool LoadBytes(const std::string& bytes, std::vector<bcf::Topic>& out, std::vector<std::string>* warnings = nullptr, std::string* err = nullptr) {
  const std::string p = TempPath("import_in.bcfzip");
  sq14b::WriteBytes(p, bytes);
  return bcf::Load(p, out, warnings, err);
}

const char* const kG1 = "3f1c2b0a-9d4e-4a6b-8c7d-0e1f2a3b4c5d";
const char* const kG2 = "a1b2c3d4-e5f6-4789-9abc-def012345678";

const std::string kVersion20 =
    "\xEF\xBB\xBF<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<Version VersionId=\"2.0\" xsi:noNamespaceSchemaLocation=\"version.xsd\" "
    "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"><DetailedVersion>2.0</DetailedVersion></Version>";

std::string Markup1() {
  return std::string("\xEF\xBB\xBF<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n<!-- exported by another tool -->\r\n") +
         "<Markup xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" xmlns:xsd=\"http://www.w3.org/2001/XMLSchema\">\r\n"
         "  <Header>\r\n    <File IfcProject=\"0J$yPqHBD0Cwi0lAvwsh3F\" isExternal=\"true\"><Filename>model.ifc</Filename><Date>2020-01-01T00:00:00Z</Date><Reference>x</Reference></File>\r\n  </Header>\r\n"
         "  <Topic Guid='" + std::string(kG1) + "' TopicType='Clash' TopicStatus='Active'>\r\n"
         "    <ReferenceLink>https://example.org/1</ReferenceLink>\r\n"
         "    <Title>Beam &amp; column &#233; &#x1F600; &lt;x&gt;</Title>\r\n"
         "    <Priority>Normal</Priority>\r\n"
         "    <Index>3</Index>\r\n"
         "    <Labels>L1</Labels><Labels>L2</Labels>\r\n"
         "    <CreationDate>2020-05-05T10:11:12+02:00</CreationDate>\r\n"
         "    <CreationAuthor>dev@x</CreationAuthor>\r\n"
         "    <ModifiedDate>2020-06-06T00:00:00Z</ModifiedDate>\r\n"
         "    <AssignedTo>qa@x</AssignedTo>\r\n"
         "    <Description><![CDATA[Line <1> & more]]></Description>\r\n"
         "    <DocumentReference isExternal=\"true\"><ReferencedDocument>http://d</ReferencedDocument></DocumentReference>\r\n"
         "  </Topic>\r\n"
         "  <?tool note?>\r\n"
         "  <Comment Guid=\"c0000001-1111-4222-8333-444444444444\"><VerbalStatus>Open</VerbalStatus><Status>Open</Status><Date>2020-05-05T10:12:00Z</Date><Author>dev@x</Author><Comment>First</Comment>"
         "<Viewpoint Guid=\"0a0a0a0a-1111-4222-8333-444444444444\"/></Comment>\r\n"
         "  <Comment Guid=\"c0000002-1111-4222-8333-444444444444\"><Date>2020-05-06</Date><Author>qa@x</Author><Comment>Second</Comment></Comment>\r\n"
         "  <Viewpoints Guid=\"0a0a0a0a-1111-4222-8333-444444444444\"><Viewpoint>vp1.bcfv</Viewpoint><Snapshot>pic.png</Snapshot><Index>0</Index></Viewpoints>\r\n"
         "  <Viewpoints Guid=\"0b0b0b0b-1111-4222-8333-444444444444\"><Viewpoint>vp2.bcfv</Viewpoint></Viewpoints>\r\n"
         "  <Viewpoints Guid=\"0c0c0c0c-1111-4222-8333-444444444444\"><Viewpoint>gone.bcfv</Viewpoint><Snapshot>gone.png</Snapshot></Viewpoints>\r\n"
         "</Markup>\r\n";
}

const std::string kVp1 =
    "<VisualizationInfo Guid=\"0a0a0a0a-1111-4222-8333-444444444444\" xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\">\n"
    "  <Components>\n    <ViewSetupHints SpacesVisible=\"false\" />\n    <Selection>\n"
    "      <Component IfcGuid=\"2MlTq9vS0DCBsZ3bNu4KfG\" OriginatingSystem=\"Tool\" AuthoringToolId=\"12\"><X>ignored</X></Component>\n"
    "      <Component IfcGuid=\"3cUr0gVwP9RzXi5hB6E_$a\" />\n      <Component OriginatingSystem=\"nogid\" />\n    </Selection>\n"
    "    <Visibility DefaultVisibility=\"true\"><Exceptions><Component IfcGuid=\"1sYBZ6qCT8wEoJ4aD2nL7M\"/></Exceptions></Visibility>\n  </Components>\n"
    "  <PerspectiveCamera>\n    <CameraViewPoint><X> 1.5E+2 </X><Y>-2</Y><Z>3.25e0</Z></CameraViewPoint>\n"
    "    <CameraDirection><X>0</X><Y>1</Y><Z>0</Z></CameraDirection>\n    <CameraUpVector><X>0</X><Y>0</Y><Z>1</Z></CameraUpVector>\n"
    "    <FieldOfView>60</FieldOfView>\n  </PerspectiveCamera>\n  <Lines/><ClippingPlanes/>\n</VisualizationInfo>\n";

const std::string kVp2 =
    "<?xml version=\"1.0\"?><VisualizationInfo Guid=\"0b0b0b0b-1111-4222-8333-444444444444\"><OrthogonalCamera>"
    "<CameraViewPoint><X>0</X><Y>0</Y><Z>10</Z></CameraViewPoint><CameraDirection><X>0</X><Y>0</Y><Z>-1</Z></CameraDirection>"
    "<CameraUpVector><X>0</X><Y>1</Y><Z>0</Z></CameraUpVector><ViewToWorldScale>7</ViewToWorldScale></OrthogonalCamera></VisualizationInfo>";

std::string Markup2() {
  return "<?xml version=\"1.0\"?>\n<Markup><Topic Guid=\"" + std::string(kG2) + "\"><Title>Second topic</Title><CreationDate>x</CreationDate><CreationAuthor>y</CreationAuthor></Topic></Markup>";
}

std::vector<ZEntry> ForeignEntries() {
  return {E("bcf.version", kVersion20, 8),
          E("readme.txt", "hello"),
          E(std::string(kG2) + "/markup.bcf", Markup2(), 8),
          E("notes/readme.txt", "no markup here"),
          E(std::string(kG1) + "/extra/markup.bcf", "<Markup/>"),
          E(std::string(kG1) + "/markup.bcf", Markup1(), 8),
          E(std::string(kG1) + "/vp1.bcfv", kVp1, 8),
          E(std::string(kG1) + "/vp2.bcfv", kVp2, 0),
          E(std::string(kG1) + "/pic.png", kPng, 0)};
}

bool Near(double a, double b) { return a == b; }

D8_EXTRA_TEST(Sq14InteropBcfImportBuiltArchives) {
  std::vector<bcf::Topic> t;
  std::vector<std::string> warn;
  std::string err;
  const bool ok = LoadBytes(BuildZip(ForeignEntries()), t, &warn, &err);
  d8test::Check(ok && t.size() == 2, "BCF import: a BCF 2.0 archive of another tool is read, two topics (the folders with a markup.bcf)");
  if (!ok || t.size() != 2) return;
  d8test::Check(t[0].guid == kG2 && t[1].guid == kG1, "BCF import: topics come in archive order (the second folder first here), stray parts and folders without markup are ignored");
  const bcf::Topic& b = t[0];
  d8test::Check(b.title == "Second topic" && b.creation_date == "x" && b.creation_author == "y" && b.type.empty() && b.status.empty() && b.priority.empty() && b.assigned_to.empty() && b.description.empty() &&
                    b.labels.empty() && b.comments.empty() && b.viewpoints.empty(),
                "BCF import: a topic with only a title, date and author has nothing else; dates are kept as written");
  const bcf::Topic& a = t[1];
  d8test::Check(a.type == "Clash" && a.status == "Active" && a.priority == "Normal" && a.creation_date == "2020-05-05T10:11:12+02:00" && a.creation_author == "dev@x" && a.assigned_to == "qa@x",
                "BCF import: single quoted Topic attributes and the plain text elements are read");
  d8test::Check(a.title == "Beam & column \xC3\xA9 \xF0\x9F\x98\x80 <x>", "BCF import: entity and character references of the title decode (amp, #233, #x1F600, lt, gt)");
  d8test::Check(a.description == "Line <1> & more", "BCF import: a CDATA description is taken as written");
  d8test::Check(a.labels == std::vector<std::string>({"L1", "L2"}), "BCF import: every Labels element is a label, in order");
  d8test::Check(a.comments.size() == 2 && a.comments[0].guid == "c0000001-1111-4222-8333-444444444444" && a.comments[0].date == "2020-05-05T10:12:00Z" && a.comments[0].author == "dev@x" && a.comments[0].text == "First" &&
                    a.comments[0].viewpoint_guid == "0a0a0a0a-1111-4222-8333-444444444444" && a.comments[1].guid == "c0000002-1111-4222-8333-444444444444" && a.comments[1].date == "2020-05-06" &&
                    a.comments[1].author == "qa@x" && a.comments[1].text == "Second" && a.comments[1].viewpoint_guid.empty(),
                "BCF import: comments come in order with date, author, text and the viewpoint they refer to; the inner Comment element is the text");
  d8test::Check(a.viewpoints.size() == 3 && a.viewpoints[0].guid == "0a0a0a0a-1111-4222-8333-444444444444" && a.viewpoints[1].guid == "0b0b0b0b-1111-4222-8333-444444444444" && a.viewpoints[2].guid == "0c0c0c0c-1111-4222-8333-444444444444",
                "BCF import: viewpoints come in order of their Viewpoints elements");
  if (a.viewpoints.size() == 3) {
    const bcf::Viewpoint& v1 = a.viewpoints[0];
    d8test::Check(v1.has_camera && v1.camera.perspective && Near(v1.camera.position.x, 150) && Near(v1.camera.position.y, -2) && Near(v1.camera.position.z, 3.25) && Near(v1.camera.direction.x, 0) &&
                      Near(v1.camera.direction.y, 1) && Near(v1.camera.direction.z, 0) && Near(v1.camera.up.x, 0) && Near(v1.camera.up.y, 0) && Near(v1.camera.up.z, 1) && Near(v1.camera.field_of_view, 60),
                  "BCF import: the perspective camera is read with exponent and padded numbers (1.5E+2, 3.25e0)");
    d8test::Check(v1.selection == std::vector<std::string>({"2MlTq9vS0DCBsZ3bNu4KfG", "3cUr0gVwP9RzXi5hB6E_$a"}), "BCF import: the selection is the Component IfcGuid values of Selection in order, not those of Visibility and not a Component without IfcGuid");
    d8test::Check(v1.snapshot == kPng, "BCF import: the snapshot bytes are those of the named part");
    const bcf::Viewpoint& v2 = a.viewpoints[1];
    d8test::Check(v2.has_camera && !v2.camera.perspective && Near(v2.camera.view_to_world_scale, 7) && Near(v2.camera.position.z, 10) && Near(v2.camera.direction.z, -1) && Near(v2.camera.up.y, 1) && v2.selection.empty() && v2.snapshot.empty(),
                  "BCF import: an orthogonal camera is read with its scale; no selection and no snapshot when there are none");
    const bcf::Viewpoint& v3 = a.viewpoints[2];
    d8test::Check(!v3.has_camera && v3.selection.empty() && v3.snapshot.empty() && warn.size() == 2 && warn[0].find("gone.bcfv") != std::string::npos && warn[1].find("gone.png") != std::string::npos,
                  "BCF import: a viewpoint whose files are missing is kept without camera and snapshot and gives one warning for each");
  }
  // The same archive with every entry stored gives the same topics.
  std::vector<ZEntry> stored = ForeignEntries();
  for (ZEntry& z : stored) z.method = 0;
  std::vector<bcf::Topic> t2;
  const bool ok2 = LoadBytes(BuildZip(stored), t2);
  d8test::Check(ok2 && t2.size() == 2 && t2[1].title == a.title && t2[1].viewpoints.size() == 3 && t2[1].viewpoints[0].snapshot == kPng && t2[1].viewpoints[0].selection == a.viewpoints[0].selection, "BCF import: stored entries read like deflated ones");
  // A 2.1 version file with the usual layout; also no warnings pointer is fine.
  std::vector<ZEntry> v21 = ForeignEntries();
  v21[0] = E("bcf.version", "<?xml version=\"1.0\" encoding=\"UTF-8\"?><Version VersionId=\"2.1\"><DetailedVersion>2.1</DetailedVersion></Version>");
  std::vector<bcf::Topic> t3;
  d8test::Check(LoadBytes(BuildZip(v21), t3) && t3.size() == 2, "BCF import: version 2.1 is read as well");
  // A viewpoint element without a file name, and with a Snapshot but no Viewpoint file.
  std::vector<ZEntry> odd = ForeignEntries();
  odd[5] = E(std::string(kG1) + "/markup.bcf",
             "<Markup><Topic Guid=\"" + std::string(kG1) + "\"><Title>t</Title></Topic><Viewpoints Guid=\"0a0a0a0a-1111-4222-8333-444444444444\"><Snapshot>pic.png</Snapshot></Viewpoints><Viewpoints Guid=\"0b0b0b0b-1111-4222-8333-444444444444\"/></Markup>");
  std::vector<bcf::Topic> t4;
  std::vector<std::string> w4;
  const bool ok4 = LoadBytes(BuildZip(odd), t4, &w4);
  d8test::Check(ok4 && t4.size() == 2 && t4[1].viewpoints.size() == 2 && t4[1].viewpoints[0].snapshot == kPng && !t4[1].viewpoints[0].has_camera && t4[1].viewpoints[1].snapshot.empty() && w4.empty(),
                "BCF import: a Viewpoints element with only a snapshot or with nothing is read without warnings");
  // Namespace prefixes on elements and attributes are ignored (only the local names count); xmlns declarations are no attributes.
  const std::string g1 = kG1;
  std::vector<ZEntry> prefixed = {
      E("bcf.version", "<v:Version xmlns:v=\"urn:v\" VersionId=\"2.1\"/>"),
      E(g1 + "/markup.bcf",
        "<m:Markup xmlns:m=\"urn:m\" xmlns=\"urn:default\"><m:Topic m:Guid=\"" + g1 + "\" m:TopicType=\"Clash\"><m:Title>Prefixed</m:Title><m:Labels>P</m:Labels></m:Topic>"
        "<m:Comment m:Guid=\"c0000001-1111-4222-8333-444444444444\"><m:Date>d</m:Date><m:Author>a</m:Author><m:Comment>text</m:Comment><m:Viewpoint m:Guid=\"0a0a0a0a-1111-4222-8333-444444444444\"/></m:Comment>"
        "<m:Viewpoints m:Guid=\"0a0a0a0a-1111-4222-8333-444444444444\"><m:Viewpoint>v.bcfv</m:Viewpoint></m:Viewpoints></m:Markup>"),
      E(g1 + "/v.bcfv",
        "<x:VisualizationInfo xmlns:x=\"urn:x\"><x:Components><x:Selection><x:Component x:IfcGuid=\"2MlTq9vS0DCBsZ3bNu4KfG\"/></x:Selection></x:Components></x:VisualizationInfo>")};
  std::vector<bcf::Topic> tp;
  d8test::Check(LoadBytes(BuildZip(prefixed), tp) && tp.size() == 1 && tp[0].guid == g1 && tp[0].type == "Clash" && tp[0].title == "Prefixed" && tp[0].labels == std::vector<std::string>({"P"}) && tp[0].comments.size() == 1 &&
                    tp[0].comments[0].text == "text" && tp[0].comments[0].viewpoint_guid == "0a0a0a0a-1111-4222-8333-444444444444" && tp[0].viewpoints.size() == 1 && tp[0].viewpoints[0].selection == std::vector<std::string>({"2MlTq9vS0DCBsZ3bNu4KfG"}),
                "BCF import: elements and attributes with namespace prefixes are matched by their local names");
  // Character references cover every UTF-8 length: 1 (U+007F), 2 (U+0080, U+07FF), 3 (U+0800, U+FFFF), 4 (U+10000, U+10FFFF).
  std::vector<ZEntry> refs = {E("bcf.version", "<Version VersionId=\"2.1\"/>"),
                              E(g1 + "/markup.bcf", "<Markup><Topic Guid=\"" + g1 + "\"><Title>&#x7F;|&#x80;|&#x7FF;|&#x800;|&#xFFFF;|&#x10000;|&#x10FFFF;|&#65;&#x41;&#97;</Title></Topic></Markup>")};
  std::vector<bcf::Topic> tr;
  d8test::Check(LoadBytes(BuildZip(refs), tr) && tr.size() == 1 && tr[0].title == "\x7F|\xC2\x80|\xDF\xBF|\xE0\xA0\x80|\xEF\xBF\xBF|\xF0\x90\x80\x80|\xF4\x8F\xBF\xBF|AAa",
                "BCF import: character references decode to UTF-8 of 1, 2, 3 and 4 bytes at the limits of each length (7F, 80, 7FF, 800, FFFF, 10000, 10FFFF), decimal and hexadecimal");
  // Other whitespace before an attribute, around the equals sign, tabs and CRLF inside tags.
  std::vector<ZEntry> spacey = {E("bcf.version", "<Version\tVersionId = \"2.1\"\r\n/>"), E(g1 + "/markup.bcf", "<Markup\r\n><Topic\n\tGuid\t=\t'" + g1 + "'\r\n><Title >x</Title ></Topic ></Markup\n>")};
  std::vector<bcf::Topic> ts;
  d8test::Check(LoadBytes(BuildZip(spacey), ts) && ts.size() == 1 && ts[0].guid == g1 && ts[0].title == "x", "BCF import: tabs, line breaks and spaces inside tags, around equals signs and before the closing bracket are skipped");
  // A comment directly followed by the next markup (no separator) and a number whose only trailing whitespace is a carriage return.
  std::vector<ZEntry> tight = ForeignEntries();
  tight[6] = E(std::string(kG1) + "/vp1.bcfv", "<!--c--><VisualizationInfo><PerspectiveCamera><CameraViewPoint><X>1.5\r</X><Y>\r2</Y><Z>3</Z></CameraViewPoint><CameraDirection><X>0</X><Y>1</Y><Z>0</Z></CameraDirection><CameraUpVector><X>0</X><Y>0</Y><Z>1</Z></CameraUpVector><FieldOfView>60</FieldOfView></PerspectiveCamera></VisualizationInfo>");
  std::vector<bcf::Topic> tt;
  d8test::Check(LoadBytes(BuildZip(tight), tt) && tt.size() == 2 && tt[1].viewpoints[0].has_camera && Near(tt[1].viewpoints[0].camera.position.x, 1.5) && Near(tt[1].viewpoints[0].camera.position.y, 2) && Near(tt[1].viewpoints[0].camera.position.z, 3),
                "BCF import: a comment immediately followed by an element is skipped exactly, and a number with a trailing or leading carriage return parses");
  std::vector<ZEntry> tight2 = {E("bcf.version", "<Version VersionId=\"2.1\"/>"), E(g1 + "/markup.bcf", "<!--c--><Markup><!--d--><Topic Guid=\"" + g1 + "\"><Title>x</Title></Topic><!--e--></Markup>")};
  std::vector<bcf::Topic> tt2;
  d8test::Check(LoadBytes(BuildZip(tight2), tt2) && tt2.size() == 1 && tt2[0].title == "x", "BCF import: comments adjacent to elements at the document and element level are skipped without consuming the next character");
  // Selection tolerance: a Component with the attribute IfcGuid empty is not selection.
  std::vector<ZEntry> emptyGuid = ForeignEntries();
  emptyGuid[6] = E(std::string(kG1) + "/vp1.bcfv", "<VisualizationInfo><Components><Selection><Component IfcGuid=\"\"/><Component IfcGuid=\"2MlTq9vS0DCBsZ3bNu4KfG\"/></Selection></Components></VisualizationInfo>");
  std::vector<bcf::Topic> t5;
  d8test::Check(LoadBytes(BuildZip(emptyGuid), t5) && t5.size() == 2 && t5[1].viewpoints[0].selection == std::vector<std::string>({"2MlTq9vS0DCBsZ3bNu4KfG"}) && !t5[1].viewpoints[0].has_camera,
                "BCF import: an empty IfcGuid is not a selected component, and a viewpoint file without a camera has none");
}

D8_EXTRA_TEST(Sq14InteropBcfImportRefusals) {
  struct Case {
    const char* what;
    std::string bytes;
    bool valid;
  };
  auto with = [](size_t index, const std::string& data, int method = 0) {
    std::vector<ZEntry> e = ForeignEntries();
    e[index] = E(e[index].name, data, method);
    return BuildZip(e);
  };
  const std::string g1 = kG1;
  auto markupWith = [&](const std::string& body) { return "<Markup><Topic Guid=\"" + g1 + "\"><Title>t</Title></Topic>" + body + "</Markup>"; };
  std::vector<Case> cases;
  cases.push_back({"the foreign archive", BuildZip(ForeignEntries()), true});
  cases.push_back({"version 1.0", with(0, "<Version VersionId=\"1.0\"/>"), false});
  cases.push_back({"version 3.0", with(0, "<Version VersionId=\"3.0\"/>"), false});
  cases.push_back({"version 2.1.1", with(0, "<Version VersionId=\"2.1.1\"/>"), false});
  cases.push_back({"version attribute missing", with(0, "<Version/>"), false});
  cases.push_back({"version 2.1 plain", with(0, "<Version VersionId=\"2.1\"/>"), true});
  cases.push_back({"version root is not Version", with(0, "<Other VersionId=\"2.1\"/>"), false});
  cases.push_back({"version not XML", with(0, "2.1"), false});
  {
    std::vector<ZEntry> e = ForeignEntries();
    e.erase(e.begin());
    cases.push_back({"no bcf.version", BuildZip(e), false});
  }
  cases.push_back({"markup unclosed", with(5, "<Markup><Topic Guid=\"x\">"), false});
  cases.push_back({"markup mismatched tags", with(5, "<Markup><Topic Guid=\"x\"></Title></Markup>"), false});
  cases.push_back({"markup root is not Markup", with(5, "<Other><Topic Guid=\"x\"/></Other>"), false});
  cases.push_back({"markup without Topic", with(5, "<Markup/>"), false});
  cases.push_back({"topic without Guid", with(5, "<Markup><Topic><Title>t</Title></Topic></Markup>"), false});
  cases.push_back({"topic with empty Guid", with(5, "<Markup><Topic Guid=\"\"><Title>t</Title></Topic></Markup>"), false});
  cases.push_back({"attribute not quoted", with(5, "<Markup><Topic Guid=x/></Markup>"), false});
  cases.push_back({"attribute repeated", with(5, "<Markup><Topic Guid=\"a\" Guid=\"b\"/></Markup>"), false});
  cases.push_back({"attribute without value", with(5, "<Markup><Topic Guid/></Markup>"), false});
  cases.push_back({"text after root", with(5, markupWith("") + "junk"), false});
  cases.push_back({"second root", with(5, markupWith("") + "<Markup/>"), false});
  cases.push_back({"DOCTYPE", with(5, "<!DOCTYPE Markup [<!ENTITY a \"b\">]>" + markupWith("")), false});
  cases.push_back({"unknown entity", with(5, markupWith("<Comment Guid=\"c\"><Comment>&foo;</Comment></Comment>")), false});
  cases.push_back({"unterminated entity", with(5, markupWith("<Comment Guid=\"c\"><Comment>&amp</Comment></Comment>")), false});
  cases.push_back({"character reference 0", with(5, markupWith("<Comment Guid=\"c\"><Comment>&#0;</Comment></Comment>")), false});
  cases.push_back({"character reference surrogate", with(5, markupWith("<Comment Guid=\"c\"><Comment>&#xD800;</Comment></Comment>")), false});
  cases.push_back({"character reference beyond Unicode", with(5, markupWith("<Comment Guid=\"c\"><Comment>&#x110000;</Comment></Comment>")), false});
  cases.push_back({"character reference not a number", with(5, markupWith("<Comment Guid=\"c\"><Comment>&#xZZ;</Comment></Comment>")), false});
  cases.push_back({"character reference empty", with(5, markupWith("<Comment Guid=\"c\"><Comment>&#;</Comment></Comment>")), false});
  cases.push_back({"character reference last code point", with(5, markupWith("<Comment Guid=\"c\"><Comment>&#x10FFFF;</Comment></Comment>")), true});
  cases.push_back({"unterminated comment", with(5, markupWith("") + "<!-- x"), false});
  cases.push_back({"unterminated CDATA", with(5, markupWith("<Comment Guid=\"c\"><Comment><![CDATA[x</Comment></Comment>")), false});
  cases.push_back({"unterminated processing instruction", with(5, "<?xml version=\"1.0\"" + markupWith("")), false});
  cases.push_back({"declaration inside", with(5, markupWith("<!ELEMENT x>")), false});
  cases.push_back({"nesting 70 deep", with(5, [&] { std::string s = "<Markup>"; for (int i = 0; i < 70; ++i) s += "<a>"; for (int i = 0; i < 70; ++i) s += "</a>"; return s + "</Markup>"; }()), false});
  cases.push_back({"viewpoint camera X not numeric", with(6, "<VisualizationInfo><PerspectiveCamera><CameraViewPoint><X>abc</X><Y>0</Y><Z>0</Z></CameraViewPoint><CameraDirection><X>0</X><Y>1</Y><Z>0</Z></CameraDirection><CameraUpVector><X>0</X><Y>0</Y><Z>1</Z></CameraUpVector><FieldOfView>60</FieldOfView></PerspectiveCamera></VisualizationInfo>"), false});
  cases.push_back({"viewpoint camera Z missing", with(6, "<VisualizationInfo><PerspectiveCamera><CameraViewPoint><X>0</X><Y>0</Y></CameraViewPoint><CameraDirection><X>0</X><Y>1</Y><Z>0</Z></CameraDirection><CameraUpVector><X>0</X><Y>0</Y><Z>1</Z></CameraUpVector><FieldOfView>60</FieldOfView></PerspectiveCamera></VisualizationInfo>"), false});
  cases.push_back({"viewpoint camera direction missing", with(6, "<VisualizationInfo><PerspectiveCamera><CameraViewPoint><X>0</X><Y>0</Y><Z>0</Z></CameraViewPoint><CameraUpVector><X>0</X><Y>0</Y><Z>1</Z></CameraUpVector><FieldOfView>60</FieldOfView></PerspectiveCamera></VisualizationInfo>"), false});
  cases.push_back({"viewpoint camera up missing", with(6, "<VisualizationInfo><PerspectiveCamera><CameraViewPoint><X>0</X><Y>0</Y><Z>0</Z></CameraViewPoint><CameraDirection><X>0</X><Y>1</Y><Z>0</Z></CameraDirection><FieldOfView>60</FieldOfView></PerspectiveCamera></VisualizationInfo>"), false});
  cases.push_back({"viewpoint field of view missing", with(6, "<VisualizationInfo><PerspectiveCamera><CameraViewPoint><X>0</X><Y>0</Y><Z>0</Z></CameraViewPoint><CameraDirection><X>0</X><Y>1</Y><Z>0</Z></CameraDirection><CameraUpVector><X>0</X><Y>0</Y><Z>1</Z></CameraUpVector></PerspectiveCamera></VisualizationInfo>"), false});
  cases.push_back({"viewpoint scale missing", with(6, "<VisualizationInfo><OrthogonalCamera><CameraViewPoint><X>0</X><Y>0</Y><Z>0</Z></CameraViewPoint><CameraDirection><X>0</X><Y>1</Y><Z>0</Z></CameraDirection><CameraUpVector><X>0</X><Y>0</Y><Z>1</Z></CameraUpVector></OrthogonalCamera></VisualizationInfo>"), false});
  cases.push_back({"viewpoint field of view inf", with(6, "<VisualizationInfo><PerspectiveCamera><CameraViewPoint><X>0</X><Y>0</Y><Z>0</Z></CameraViewPoint><CameraDirection><X>0</X><Y>1</Y><Z>0</Z></CameraDirection><CameraUpVector><X>0</X><Y>0</Y><Z>1</Z></CameraUpVector><FieldOfView>inf</FieldOfView></PerspectiveCamera></VisualizationInfo>"), false});
  cases.push_back({"viewpoint part is not VisualizationInfo", with(6, "<Markup/>"), false});
  cases.push_back({"viewpoint part is not XML", with(6, "this is not xml"), false});
  cases.push_back({"viewpoint part empty", with(6, ""), false});
  cases.push_back({"markup part empty", with(5, ""), false});
  cases.push_back({"CRC mismatch", BuildZip(ForeignEntries(), std::string(kG1) + "/markup.bcf"), false});
  cases.push_back({"CRC mismatch in a part that is never read", BuildZip(ForeignEntries(), "readme.txt"), false});
  cases.push_back({"path traversal in a part name", [&] { std::vector<ZEntry> e = ForeignEntries(); e.push_back(E("../evil/markup.bcf", "<Markup/>")); return BuildZip(e); }(), false});
  cases.push_back({"absolute part name", [&] { std::vector<ZEntry> e = ForeignEntries(); e.push_back(E("/abs/markup.bcf", "<Markup/>")); return BuildZip(e); }(), false});
  cases.push_back({"repeated part name", [&] { std::vector<ZEntry> e = ForeignEntries(); e.push_back(E("readme.txt", "again")); return BuildZip(e); }(), false});
  cases.push_back({"directory entries are skipped", [&] { std::vector<ZEntry> e = ForeignEntries(); e.insert(e.begin() + 1, E(g1 + "/", "")); return BuildZip(e); }(), true});
  cases.push_back({"not a zip file", "PK this is only text", false});
  cases.push_back({"empty file", "", false});
  cases.push_back({"21 bytes", std::string(21, '\0'), false});
  cases.push_back({"22 zero bytes", std::string(22, '\0'), false});
  int wrong = 0;
  std::string wrongWhat;
  for (const Case& c : cases) {
    std::vector<bcf::Topic> t;
    std::string err;
    const bool got = LoadBytes(c.bytes, t, nullptr, &err);
    if (got != c.valid || (!c.valid && err.empty())) {
      ++wrong;
      wrongWhat += std::string(c.what) + "; ";
    }
  }
  d8test::Check(wrong == 0, wrongWhat.empty() ? "BCF import: every malformed archive, version, markup, viewpoint and part name is refused with a message, the neighbouring valid ones read" : wrongWhat.c_str());
  // Every proper prefix of an archive is refused.
  const std::string full = BuildZip(ForeignEntries());
  int prefixOk = 0;
  for (size_t cut = 0; cut < full.size(); ++cut) {
    std::vector<bcf::Topic> t;
    if (LoadBytes(full.substr(0, cut), t)) ++prefixOk;
  }
  d8test::Check(prefixOk == 0, "BCF import: every proper prefix of an archive is refused");
  std::vector<bcf::Topic> none;
  std::string err;
  d8test::Check(!bcf::Load("/nonexistent_dir_sq14/none.bcfzip", none, nullptr, &err) && !err.empty(), "BCF import: a missing file is refused with a message");
  // A failed load leaves the output as it was.
  std::vector<bcf::Topic> keep(1);
  keep[0].title = "kept";
  d8test::Check(!LoadBytes("junk", keep) && keep.size() == 1 && keep[0].title == "kept", "BCF import: a refused file leaves the topic list untouched");
}

bool SameVp(const bcf::Viewpoint& a, const bcf::Viewpoint& b) {
  if (a.guid != b.guid || a.has_camera != b.has_camera || a.selection != b.selection || a.snapshot != b.snapshot) return false;
  if (!a.has_camera) return true;
  const bcf::Camera &x = a.camera, &y = b.camera;
  return x.perspective == y.perspective && x.position.x == y.position.x && x.position.y == y.position.y && x.position.z == y.position.z && x.direction.x == y.direction.x && x.direction.y == y.direction.y &&
         x.direction.z == y.direction.z && x.up.x == y.up.x && x.up.y == y.up.y && x.up.z == y.up.z && (x.perspective ? x.field_of_view == y.field_of_view : x.view_to_world_scale == y.view_to_world_scale);
}

bool SameTopic(const bcf::Topic& a, const bcf::Topic& b) {
  if (a.guid != b.guid || a.type != b.type || a.status != b.status || a.title != b.title || a.priority != b.priority || a.creation_date != b.creation_date || a.creation_author != b.creation_author ||
      a.assigned_to != b.assigned_to || a.description != b.description || a.labels != b.labels || a.comments.size() != b.comments.size() || a.viewpoints.size() != b.viewpoints.size()) {
    return false;
  }
  for (size_t i = 0; i < a.comments.size(); ++i) {
    const bcf::Comment &x = a.comments[i], &y = b.comments[i];
    if (x.guid != y.guid || x.date != y.date || x.author != y.author || x.text != y.text || x.viewpoint_guid != y.viewpoint_guid) return false;
  }
  for (size_t i = 0; i < a.viewpoints.size(); ++i) {
    if (!SameVp(a.viewpoints[i], b.viewpoints[i])) return false;
  }
  return true;
}

bcf::Topic RichTopic() {
  bcf::Topic t;
  t.guid = kG1;
  t.type = "Issue & more <x>";
  t.status = "Open";
  t.title = "  padded <title> & \"quotes\" 'single' \xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80  ";
  t.priority = "1";
  t.labels = {"a", " b ", "c&d"};
  t.creation_date = "2025-03-14T09:26:53.5Z";
  t.creation_author = "a<b>@x";
  t.assigned_to = "who";
  t.description = "line1\r\nline2\n\ttabbed\rend";
  bcf::Viewpoint v1;
  v1.guid = "0a0a0a0a-1111-4222-8333-444444444444";
  v1.has_camera = true;
  v1.camera.position = {0.1, 1e-7, 1e22};
  v1.camera.direction = {1.0 / 3.0, 0.5, 0.25};
  v1.camera.up = {-123456.789012345678, 0, 1};
  v1.camera.field_of_view = 179.99999999999997;
  v1.selection = {"2MlTq9vS0DCBsZ3bNu4KfG", "3cUr0gVwP9RzXi5hB6E_$a", "1sYBZ6qCT8wEoJ4aD2nL7M"};
  v1.snapshot = kPng;
  bcf::Viewpoint v2;
  v2.guid = "0b0b0b0b-1111-4222-8333-444444444444";
  v2.has_camera = true;
  v2.camera.perspective = false;
  v2.camera.position = {-1.5, 2.5, -3.5};
  v2.camera.direction = {0, 0, -1};
  v2.camera.up = {0, 1, 0};
  v2.camera.view_to_world_scale = 0.001;
  bcf::Viewpoint v3;
  v3.guid = "0c0c0c0c-1111-4222-8333-444444444444";
  v3.snapshot = Hex("FFD8FFE000104A46494600010100000100010000FFD9");
  t.viewpoints = {v1, v2, v3};
  bcf::Comment c;
  c.guid = "c0000001-1111-4222-8333-444444444444";
  c.date = "2025-03-14T09:30:00Z";
  c.author = "me";
  c.text = "multi\nline <b>bold</b> & \xC3\xA9";
  c.viewpoint_guid = "0b0b0b0b-1111-4222-8333-444444444444";
  bcf::Comment c2;
  c2.guid = "c0000002-1111-4222-8333-444444444444";
  c2.date = "2025-03-15T00:00:00-05:00";
  c2.author = "you";
  t.comments = {c, c2};
  return t;
}

D8_EXTRA_TEST(Sq14InteropBcfRoundTrip) {
  bcf::Topic minimal;
  minimal.guid = kG2;
  minimal.title = "m";
  minimal.creation_date = "2024-01-01T00:00:00Z";
  minimal.creation_author = "x";
  const std::vector<bcf::Topic> in = {RichTopic(), minimal};
  const std::string path = TempPath("roundtrip.bcfzip");
  std::vector<bcf::Topic> out;
  std::string err;
  const bool saved = bcf::Save(path, in, &err);
  const bool loaded = saved && bcf::Load(path, out, nullptr, &err);
  d8test::Check(saved && loaded && out.size() == 2, "BCF round trip: two topics are saved and loaded");
  if (!loaded || out.size() != 2) return;
  d8test::Check(SameTopic(in[0], out[0]), "BCF round trip: the rich topic comes back field for field (markup characters, quotes, padding, line breaks, tab, accented, euro and emoji characters, cameras to the last digit, selections, both snapshot types, comment references)");
  d8test::Check(SameTopic(in[1], out[1]), "BCF round trip: the minimal topic comes back as it was");
  // Several saves and loads in a row do not drift.
  std::vector<bcf::Topic> again;
  d8test::Check(bcf::Save(path, out) && bcf::Load(path, again) && again.size() == 2 && SameTopic(in[0], again[0]) && SameTopic(in[1], again[1]), "BCF round trip: a second save and load of the loaded topics changes nothing");
  // Order of topics follows the order saved.
  std::vector<bcf::Topic> swapped = {in[1], in[0]};
  std::vector<bcf::Topic> swappedOut;
  d8test::Check(bcf::Save(path, swapped) && bcf::Load(path, swappedOut) && swappedOut.size() == 2 && swappedOut[0].guid == kG2 && swappedOut[1].guid == kG1, "BCF round trip: topics keep the order they were saved in");
  // The kernel's output read by the independent XML reader: the escaped control whitespace is a character reference.
  const std::vector<ZEntry> z = [&] { bool ok = false; return sq14b::ReadZip(sq14b::ReadBytes(path), ok); }();
  std::string markup;
  for (const ZEntry& e : z) {
    if (e.name == std::string(kG1) + "/markup.bcf") markup = e.data;
  }
  sq14b::X root;
  d8test::Check(sq14b::ParseDoc(markup, root) && root.Find("Topic") && root.Find("Topic")->Find("Description") && root.Find("Topic")->Find("Description")->text == RichTopic().description,
                "BCF round trip: the independent reader decodes the description with its carriage returns, line feeds and tab as typed");
}

D8_EXTRA_TEST(Sq14InteropBcfOpenViewpoint) {
  bcf::Topic t = RichTopic();
  // The project's own elements, by IFC GlobalId (the first character of the second and third differs in case from the selection to test exactness).
  const std::map<std::string, int> index = {{"2MlTq9vS0DCBsZ3bNu4KfG", 101}, {"3cUr0gVwP9RzXi5hB6E_$a", 102}, {"1sYBZ6qCT8wEoJ4aD2nL7M", 103}, {"0wnR3dgG1HIYxkAu5v9PQz", 104}};
  const std::map<std::string, int> before = index;
  const bcf::OpenedViewpoint o = bcf::OpenViewpoint(t, 0, index);
  d8test::Check(o.ok && o.error.empty() && o.elements == std::vector<int>({101, 102, 103}) && o.missing.empty(), "open viewpoint: the three selected elements are found by GlobalId, in selection order");
  d8test::Check(o.has_camera && o.camera.perspective && o.camera.position.x == 0.1 && o.camera.position.y == 1e-7 && o.camera.position.z == 1e22 && o.camera.direction.x == 1.0 / 3.0 && o.camera.direction.y == 0.5 &&
                    o.camera.direction.z == 0.25 && o.camera.up.x == -123456.789012345678 && o.camera.up.y == 0 && o.camera.up.z == 1 && o.camera.field_of_view == 179.99999999999997,
                "open viewpoint: the camera is the saved one, to the last digit");
  d8test::Check(index == before, "open viewpoint: the element index is not changed");
  // Unknown, case variants, repeats, order.
  bcf::Topic u = t;
  u.viewpoints[0].selection = {"1sYBZ6qCT8wEoJ4aD2nL7M", "2mltq9vs0dcbsz3bnu4kfg", "0wnR3dgG1HIYxkAu5v9PQz", "1sYBZ6qCT8wEoJ4aD2nL7M", "3AAAAAAAAAAAAAAAAAAAAA", "2MlTq9vS0DCBsZ3bNu4KfG", "2mltq9vs0dcbsz3bnu4kfg", "3AAAAAAAAAAAAAAAAAAAAA"};
  const bcf::OpenedViewpoint p = bcf::OpenViewpoint(u, 0, index);
  d8test::Check(p.ok && p.elements == std::vector<int>({103, 104, 101}) && p.missing == std::vector<std::string>({"2mltq9vs0dcbsz3bnu4kfg", "3AAAAAAAAAAAAAAAAAAAAA"}),
                "open viewpoint: GlobalIds are compared exactly (a lower case spelling is another id), found elements and missing ids come in selection order without repeats");
  // Other viewpoints: orthogonal camera, no camera and empty selection, index beyond the end.
  const bcf::OpenedViewpoint q = bcf::OpenViewpoint(t, 1, index);
  d8test::Check(q.ok && q.has_camera && !q.camera.perspective && q.camera.view_to_world_scale == 0.001 && q.camera.position.x == -1.5 && q.camera.direction.z == -1 && q.elements.empty() && q.missing.empty(),
                "open viewpoint: an orthogonal viewpoint with an empty selection restores its camera and no elements");
  const bcf::OpenedViewpoint r = bcf::OpenViewpoint(t, 2, index);
  d8test::Check(r.ok && !r.has_camera && r.elements.empty() && r.missing.empty(), "open viewpoint: a viewpoint with neither camera nor selection opens without either");
  const bcf::OpenedViewpoint s = bcf::OpenViewpoint(t, 3, index);
  d8test::Check(!s.ok && !s.error.empty() && s.elements.empty() && !s.has_camera, "open viewpoint: an index beyond the viewpoints fails with a message");
  bcf::Topic empty;
  const bcf::OpenedViewpoint e = bcf::OpenViewpoint(empty, 0, index);
  d8test::Check(!e.ok && !e.error.empty(), "open viewpoint: a topic without viewpoints fails");
  // An empty project finds nothing and reports everything.
  const bcf::OpenedViewpoint n = bcf::OpenViewpoint(t, 0, {});
  d8test::Check(n.ok && n.elements.empty() && n.missing == t.viewpoints[0].selection && n.has_camera, "open viewpoint: with no elements in the project every GlobalId is missing and the camera is still restored");
  // Through a file: save, load, open gives the same result as opening the original (no IFC file is involved).
  const std::string path = TempPath("open.bcfzip");
  std::vector<bcf::Topic> loaded;
  const bool trip = bcf::Save(path, {t}) && bcf::Load(path, loaded) && loaded.size() == 1;
  const bcf::OpenedViewpoint f = trip ? bcf::OpenViewpoint(loaded[0], 0, index) : bcf::OpenedViewpoint();
  d8test::Check(trip && f.ok && f.elements == o.elements && f.missing == o.missing && f.camera.position.z == 1e22 && f.camera.field_of_view == 179.99999999999997 && f.camera.up.x == -123456.789012345678,
                "open viewpoint: an issue saved to a BCF file and loaded again opens to the same camera and elements");
}

// ---- the package layer --------------------------------------------------------------------------------------------------------------------
void Patch16(std::string& s, size_t at, uint32_t v) {
  s[at] = static_cast<char>(v & 255);
  s[at + 1] = static_cast<char>((v >> 8) & 255);
}
void Patch32(std::string& s, size_t at, uint32_t v) {
  Patch16(s, at, v & 0xFFFF);
  Patch16(s, at + 2, v >> 16);
}

bool ReadParts(const std::string& bytes, std::vector<zip::Part>& parts, std::string* err = nullptr) {
  const std::string p = TempPath("zip_in.zip");
  sq14b::WriteBytes(p, bytes);
  return zip::ReadArchive(p, parts, err);
}

D8_EXTRA_TEST(Sq14InteropZipPackageParts) {
  // z1: names.
  const char* const good[] = {"a", "a/b/c.txt", "..a", "a..", ".hidden", "a b", "dir/file", "caf\xC3\xA9/x", "a.b/c"};
  const char* const bad[] = {"", "/abs", "a/../b", "..", ".", "a//b", "a\\b", "dir/", "a/./b", "a/b/", "../x", "a/..", "a\x01" "b", "a\x7f" "b", "/"};
  bool namesOk = true;
  for (const char* g : good) namesOk = namesOk && zip::IsSafePartName(g);
  for (const char* b : bad) namesOk = namesOk && !zip::IsSafePartName(b);
  d8test::Check(namesOk, "zip: safe names are relative '/' paths without empty, '.' or '..' segments, backslashes or control characters");
  // Writing: order, methods, content.
  std::string big(100000, 'a');
  std::string noise;
  unsigned s = 12345;
  for (int i = 0; i < 400; ++i) {
    s = s * 1664525u + 1013904223u;
    noise.push_back(static_cast<char>(s >> 24));
  }
  const std::vector<zip::Part> parts = {{"first.txt", "hello hello hello hello hello hello"}, {"dir/empty", ""}, {"dir/big", big}, {"noise.bin", noise}, {"caf\xC3\xA9.txt", "x"}, {"five", "aaaaa"}};
  const std::string path = TempPath("zip_out.zip");
  std::string err;
  d8test::Check(zip::WriteArchive(path, parts, true, &err), "zip: parts are written");
  bool ok = false;
  const std::vector<ZEntry> z = sq14b::ReadZip(sq14b::ReadBytes(path), ok);
  d8test::Check(ok && z.size() == 6 && z[0].name == "first.txt" && z[1].name == "dir/empty" && z[2].name == "dir/big" && z[3].name == "noise.bin" && z[4].name == "caf\xC3\xA9.txt" && z[5].name == "five", "zip: the archive has the parts in the order given with names and data intact");
  bool dataOk = ok && z.size() == 6;
  for (size_t i = 0; dataOk && i < z.size(); ++i) dataOk = z[i].data == parts[i].data;
  d8test::Check(dataOk, "zip: the data of every part inflates back exactly");
  // "aaaaa" deflates to exactly 5 bytes, as long as itself: not smaller, so it is stored.
  d8test::Check(sq14b::DeflatedSize("aaaaa") == 5 && ok && z.size() == 6 && z[5].method == 0 && z[5].comp == 5, "zip: a part whose deflate stream is as long as the part (aaaaa) is stored");
  d8test::Check(ok && z.size() == 6 && z[0].method == (sq14b::DeflatedSize(parts[0].data) < parts[0].data.size() ? 8 : 0) && z[1].method == 0 && z[2].method == 8 && z[2].comp < 1000 && z[3].method == 0 && z[3].comp == noise.size(),
                "zip: a part is deflated when that is smaller (100000 equal bytes), stored when not (noise, empty)");
  d8test::Check(ok && z.size() == 6 && (z[4].flags & 0x0800u) != 0, "zip: entries are flagged as UTF-8 names");
  const std::string path2 = TempPath("zip_out2.zip");
  bool ok2 = false;
  const bool wrote2 = zip::WriteArchive(path2, parts, false);
  const std::vector<ZEntry> z2 = sq14b::ReadZip(sq14b::ReadBytes(path2), ok2);
  bool allStored = ok2 && z2.size() == 6;
  for (const ZEntry& e : z2) allStored = allStored && e.method == 0 && e.comp == e.data.size();
  d8test::Check(wrote2 && allStored && z2[2].data == big, "zip: with compression off every part is stored");
  // Reading our own file back.
  std::vector<zip::Part> back;
  d8test::Check(zip::ReadArchive(path, back, &err) && back.size() == 6 && back[0].name == "first.txt" && back[0].data == parts[0].data && back[2].data == big && back[3].data == noise && back[1].data.empty(), "zip: ReadArchive gives the parts back in order");
  // Writing refusals.
  std::string e1, e2, e3;
  d8test::Check(!zip::WriteArchive(path, {{"a", "x"}, {"a", "y"}}, true, &e1) && !e1.empty() && !zip::WriteArchive(path, {{"../a", "x"}}, true, &e2) && !e2.empty() && !zip::WriteArchive("/nonexistent_dir_sq14/z.zip", {{"a", "x"}}, true, &e3) && !e3.empty() &&
                    zip::WriteArchive(path, {}, true),
                "zip: a repeated or unsafe name and an unwritable path are refused with a message; no parts make an empty archive");
  std::vector<zip::Part> emptyBack;
  d8test::Check(zip::ReadArchive(path, emptyBack) && emptyBack.empty(), "zip: an archive without entries reads as no parts");

  // Reading: an independently built archive with a directory entry, then damage to each field.
  const std::string built = BuildZip({E("d/", ""), E("d/one.txt", "one one one one one one one one", 8), E("two.bin", "two", 0)});
  std::vector<zip::Part> r;
  d8test::Check(ReadParts(built, r) && r.size() == 2 && r[0].name == "d/one.txt" && r[0].data == "one one one one one one one one" && r[1].name == "two.bin" && r[1].data == "two", "zip: an archive of another writer is read, directory entries are skipped");
  // Locate the central directory of `built` (single end record without comment).
  const size_t eocd = built.size() - 22;
  const size_t cd = sq14b::U32(built, eocd + 16);
  // The second central entry is "d/one.txt": skip the first (46 + name 2).
  const size_t c1 = cd + 46 + 2;
  struct Damage {
    const char* what;
    std::function<void(std::string&)> patch;
  };
  const Damage damages[] = {
      {"method 99", [&](std::string& s) { Patch16(s, c1 + 10, 99); }},
      {"method 1", [&](std::string& s) { Patch16(s, c1 + 10, 1); }},
      {"encrypted flag", [&](std::string& s) { Patch16(s, c1 + 8, 1); }},
      {"crc", [&](std::string& s) { Patch32(s, c1 + 16, sq14b::U32(s, c1 + 16) ^ 0x100u); }},
      {"compressed size beyond the file", [&](std::string& s) { Patch32(s, c1 + 20, 0x00FFFFFFu); }},
      {"compressed size short", [&](std::string& s) { Patch32(s, c1 + 20, sq14b::U32(s, c1 + 20) - 1); }},
      {"uncompressed size larger", [&](std::string& s) { Patch32(s, c1 + 24, sq14b::U32(s, c1 + 24) + 1); }},
      {"uncompressed size smaller", [&](std::string& s) { Patch32(s, c1 + 24, sq14b::U32(s, c1 + 24) - 1); }},
      {"stored entry with unequal sizes", [&](std::string& s) { Patch32(s, c1 + 46 + 9 + 24, 4); }},
      {"zip64 sizes", [&](std::string& s) { Patch32(s, c1 + 24, 0xFFFFFFFFu); }},
      {"local header offset beyond the file", [&](std::string& s) { Patch32(s, c1 + 42, 0x00FFFFFFu); }},
      {"local header signature", [&](std::string& s) { Patch32(s, sq14b::U32(s, c1 + 42), 0x12345678u); }},
      {"central directory signature", [&](std::string& s) { Patch32(s, c1, 0x12345678u); }},
      {"entry count too large", [&](std::string& s) { Patch16(s, eocd + 10, 9); Patch16(s, eocd + 8, 9); }},
      {"entry count differs between disks", [&](std::string& s) { Patch16(s, eocd + 8, 2); }},
      {"disk number", [&](std::string& s) { Patch16(s, eocd + 4, 1); }},
      {"central directory offset beyond the file", [&](std::string& s) { Patch32(s, eocd + 16, 0x00FFFFFFu); }},
      {"central directory size beyond the file", [&](std::string& s) { Patch32(s, eocd + 12, 0x00FFFFFFu); }},
      {"name length beyond the file", [&](std::string& s) { Patch16(s, c1 + 28, 60000); }},
      {"end record signature", [&](std::string& s) { Patch32(s, eocd, 0x12345678u); }}};
  int damageAccepted = 0;
  std::string damageWhat;
  for (const Damage& d : damages) {
    std::string s = built;
    d.patch(s);
    std::vector<zip::Part> out;
    std::string m;
    if (ReadParts(s, out, &m) || m.empty()) {
      ++damageAccepted;
      damageWhat += std::string(d.what) + "; ";
    }
  }
  d8test::Check(damageAccepted == 0, damageWhat.empty() ? "zip: damage to the method, flags, CRC, sizes, offsets, signatures, counts and end record is refused with a message" : damageWhat.c_str());
  // Names inside an archive.
  for (const char* n : {"../x", "/abs", "a\\b", "a//b", "a/../b"}) {
    std::vector<zip::Part> out;
    if (ReadParts(BuildZip({E(n, "x")}), out)) ++damageAccepted;
  }
  std::vector<zip::Part> dup;
  d8test::Check(damageAccepted == 0 && !ReadParts(BuildZip({E("a", "x"), E("a", "y")}), dup), "zip: unsafe and repeated names inside an archive are refused");
  // A comment after the end record is allowed (the end record is found by scanning back); junk before it too.
  std::string withComment = built;
  Patch16(withComment, eocd + 20, 5);
  withComment += "hello";
  std::vector<zip::Part> rc;
  d8test::Check(ReadParts(withComment, rc) && rc.size() == 2, "zip: an archive comment after the end record is allowed");
  // Every proper prefix of an archive is refused (the end record is missing).
  int prefix = 0;
  for (size_t cut = 0; cut < built.size(); ++cut) {
    std::vector<zip::Part> out;
    if (ReadParts(built.substr(0, cut), out)) ++prefix;
  }
  d8test::Check(prefix == 0, "zip: every proper prefix of an archive is refused");
  // Stored entry with unequal sizes is refused; a deflated entry with garbage is refused.
  std::vector<zip::Part> garbage;
  std::string g = built;
  const size_t local1 = sq14b::U32(g, c1 + 42);
  const size_t dataAt = local1 + 30 + 9;  // "d/one.txt" is 9 bytes long
  g[dataAt] = static_cast<char>(0xFF);
  g[dataAt + 1] = static_cast<char>(0xFF);
  d8test::Check(!ReadParts(g, garbage), "zip: corrupt deflate data is refused");
  // A missing file.
  std::vector<zip::Part> none;
  std::string m;
  d8test::Check(!zip::ReadArchive("/nonexistent_dir_sq14/none.zip", none, &m) && !m.empty(), "zip: a missing file is refused with a message");
}

}  // namespace
