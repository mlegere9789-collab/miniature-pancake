// SQ14 interop squad: BCF 2.1 issue export (bcf.h Save / Validate).
//
// Row D8-FORMA-INTEROP-0008 (issues exported as BCF files with comments, image attachments, model elements, camera view)
//   -> Sq14InteropBcfExportArchive, Sq14InteropBcfExportRefusals
//
// ORACLE. The public BCF 2.1 layout (buildingSMART): a ZIP archive with bcf.version (<Version VersionId="2.1">), one folder per topic named by the topic
// GUID holding markup.bcf (<Markup> with <Topic Guid TopicType TopicStatus> and the children Title, Priority, Labels, CreationDate, CreationAuthor,
// AssignedTo, Description in that order; then <Comment Guid> with Date, Author, Comment, Viewpoint Guid; then <Viewpoints Guid> with Viewpoint and
// Snapshot file names), the viewpoint files (<VisualizationInfo Guid> with Components/Selection/Component IfcGuid, and PerspectiveCamera or
// OrthogonalCamera with CameraViewPoint, CameraDirection, CameraUpVector as X Y Z elements, FieldOfView in degrees or ViewToWorldScale) and the snapshot
// images. The archive is read here with the ZIP central directory, zlib's inflate and CRC-32 (sq14_interop_bcf_support.h), the XML with a separate
// small tree reader; nothing calls the kernel's reader. xs:dateTime shape, GUID shape (8-4-4-4-12 hex) and the IFC GlobalId alphabet (22 characters of
// 0-9 A-Z a-z _ $, the first 0-3) are from the XML Schema and IFC specifications.
//
// Clauses:
//  e1 the archive holds exactly bcf.version, then per topic markup.bcf, and per viewpoint its .bcfv and snapshot (names viewpoint.bcfv / snapshot.png, then
//     viewpoint-2.bcfv / snapshot-2.jpg ...), no directory entries, every CRC valid, an entry deflated only when that is smaller, names safe, bytes of
//     two saves identical; no topics gives the version part alone;
//  e2 bcf.version says 2.1; markup.bcf has the elements and attributes above in the order above, labels one element each, comments in order with their
//     viewpoint reference only when set, viewpoints naming their files; optional values that are empty are left out; special characters are escaped and
//     read back as typed;
//  e3 viewpoint files hold the camera numbers exactly (perspective with its field of view, orthogonal with its scale and no field of view), the selected
//     IFC GlobalIds in order; no Components element without a selection; no camera element without a camera;
//  e4 snapshots are stored byte for byte, PNG and JPEG, with the extension of their type;
//  e5 refused (nothing written is claimed valid): a topic GUID that is not a GUID or is used twice, no title, a creation date that is not a date and time
//     (also non existing days), no author, control characters in text, an empty label, comment GUID / date / author faults, a comment that refers to a
//     viewpoint the topic lacks, a viewpoint GUID fault or duplicate, a camera with a zero or parallel direction and up vector, a non finite number, a
//     field of view outside 0..180 (exclusive), a non positive scale, a selected component that is not an IFC GlobalId or is selected twice, a snapshot
//     that is neither PNG nor JPEG, an unwritable path; the neighbouring valid values are accepted.
// ============================================================================================================================================
#include <cmath>
#include <cstdlib>
#include <functional>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/bcf.h"
#include "sq14_interop_bcf_support.h"
#include "test_registry.h"

namespace {

namespace bcf = dino8::kernel::bcf;
using sq14b::TempPath;

std::string Hex(const char* h) {
  std::string out;
  for (size_t i = 0; h[i] != '\0' && h[i + 1] != '\0'; i += 2) {
    const char pair[3] = {h[i], h[i + 1], '\0'};
    out.push_back(static_cast<char>(std::strtol(pair, nullptr, 16)));
  }
  return out;
}

// A 1x1 PNG (signature, IHDR, IDAT, IEND chunks) and a minimal JFIF stream.
const std::string kPng = Hex("89504E470D0A1A0A0000000D4948445200000001000000010806000000" "1F15C489" "0000000A49444154789C63000100000500010D0A2DB4" "0000000049454E44AE426082");
const std::string kJpeg = Hex("FFD8FFE000104A46494600010100000100010000FFD9");

const char* const kTopicA = "3f1c2b0a-9d4e-4a6b-8c7d-0e1f2a3b4c5d";
const char* const kTopicB = "a1b2c3d4-e5f6-4789-9abc-def012345678";
const char* const kVp1 = "0a0a0a0a-1111-4222-8333-444444444444";
const char* const kVp2 = "0b0b0b0b-1111-4222-8333-444444444444";
const char* const kIfc1 = "2MlTq9vS0DCBsZ3bNu4KfG";
const char* const kIfc2 = "3cUr0gVwP9RzXi5hB6E_$a";
const char* const kIfc3 = "1sYBZ6qCT8wEoJ4aD2nL7M";

bcf::Topic TopicA() {
  bcf::Topic t;
  t.guid = kTopicA;
  t.type = "Issue";
  t.status = "Open";
  t.title = "Door clash on level 2";
  t.priority = "High";
  t.labels = {"Architecture", "Clash"};
  t.creation_date = "2025-03-14T09:26:53Z";
  t.creation_author = "alice@example.org";
  t.assigned_to = "bob@example.org";
  t.description = "Fire <door> & \"frame\" 5 > 3, it's 'tight'\nsecond line\ttab \xC3\xA9 \xE2\x82\xAC";
  bcf::Viewpoint v1;
  v1.guid = kVp1;
  v1.has_camera = true;
  v1.camera.perspective = true;
  v1.camera.position = {12.5, -3.25, 1.6};
  v1.camera.direction = {0, 1, 0};
  v1.camera.up = {0, 0, 1};
  v1.camera.field_of_view = 45.5;
  v1.selection = {kIfc1, kIfc2};
  v1.snapshot = kPng;
  bcf::Viewpoint v2;
  v2.guid = kVp2;
  v2.has_camera = true;
  v2.camera.perspective = false;
  v2.camera.position = {0, 0, 50};
  v2.camera.direction = {0, 0, -1};
  v2.camera.up = {0, 1, 0};
  v2.camera.view_to_world_scale = 12.5;
  v2.snapshot = kJpeg;
  t.viewpoints = {v1, v2};
  bcf::Comment c1;
  c1.guid = "c0000001-1111-4222-8333-444444444444";
  c1.date = "2025-03-14T09:30:00Z";
  c1.author = "alice@example.org";
  c1.text = "Please check <this> & that";
  bcf::Comment c2;
  c2.guid = "c0000002-1111-4222-8333-444444444444";
  c2.date = "2025-03-15T10:00:00+01:00";
  c2.author = "bob@example.org";
  c2.text = "Moved the door.";
  c2.viewpoint_guid = kVp1;
  t.comments = {c1, c2};
  return t;
}

bcf::Topic TopicB() {
  bcf::Topic t;
  t.guid = kTopicB;
  t.title = "Minimal";
  t.creation_date = "2024-02-29T23:59:59.250";
  t.creation_author = "carol";
  return t;
}

std::vector<sq14b::ZEntry> Open(const std::string& path, bool& ok) { return sq14b::ReadZip(sq14b::ReadBytes(path), ok); }

const sq14b::ZEntry* Find(const std::vector<sq14b::ZEntry>& z, const std::string& name) {
  for (const sq14b::ZEntry& e : z) {
    if (e.name == name) return &e;
  }
  return nullptr;
}

double Val(const sq14b::X* n, const char* child) {
  if (!n) return -12345.678;
  return sq14b::Num(n->Find(child));
}

D8_EXTRA_TEST(Sq14InteropBcfExportArchive) {
  const std::string path = TempPath("export.bcfzip");
  std::string err;
  const bool saved = bcf::Save(path, {TopicA(), TopicB()}, &err);
  d8test::Check(saved && err.empty(), "BCF export: two topics are saved");
  bool ok = false;
  const std::vector<sq14b::ZEntry> z = Open(path, ok);
  d8test::Check(ok, "BCF export: the file is a ZIP archive whose entries inflate and match their CRC-32");
  std::vector<std::string> names;
  for (const sq14b::ZEntry& e : z) names.push_back(e.name);
  const std::string A = kTopicA, B = kTopicB;
  d8test::Check(names == std::vector<std::string>({"bcf.version", A + "/markup.bcf", A + "/viewpoint.bcfv", A + "/snapshot.png", A + "/viewpoint-2.bcfv", A + "/snapshot-2.jpg", B + "/markup.bcf"}),
                "BCF export: the parts are bcf.version, then per topic markup.bcf and per viewpoint its .bcfv and snapshot with the extension of its type");
  int badMethod = 0;
  for (const sq14b::ZEntry& e : z) {
    const bool shrinks = !e.data.empty() && sq14b::DeflatedSize(e.data) < e.data.size();
    if (e.method != (shrinks ? 8 : 0)) ++badMethod;
    if (e.method == 8 && e.comp >= e.data.size()) ++badMethod;
    if (e.method == 0 && e.comp != e.data.size()) ++badMethod;
  }
  d8test::Check(badMethod == 0, "BCF export: an entry is deflated exactly when that makes it smaller, stored otherwise");
  const sq14b::ZEntry* png = Find(z, A + "/snapshot.png");
  const sq14b::ZEntry* jpg = Find(z, A + "/snapshot-2.jpg");
  d8test::Check(png && png->data == kPng && jpg && jpg->data == kJpeg, "BCF export: the snapshots are stored byte for byte (PNG and JPEG)");

  // e2: bcf.version
  sq14b::X ver;
  const sq14b::ZEntry* vz = Find(z, "bcf.version");
  d8test::Check(vz && sq14b::ParseDoc(vz->data, ver) && ver.name == "Version" && ver.At("VersionId") == "2.1" && ver.Find("DetailedVersion") && ver.Find("DetailedVersion")->text == "2.1", "BCF export: bcf.version names version 2.1");
  d8test::Check(vz && vz->data.compare(0, 39, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n") == 0, "BCF export: the parts are UTF-8 XML documents with a declaration");

  // markup of topic A
  sq14b::X mk;
  const sq14b::ZEntry* mz = Find(z, A + "/markup.bcf");
  const bool mkOk = mz && sq14b::ParseDoc(mz->data, mk) && mk.name == "Markup";
  d8test::Check(mkOk, "BCF export: markup.bcf is a well formed Markup document");
  if (mkOk) {
    d8test::Check(mk.KidNames() == std::vector<std::string>({"Topic", "Comment", "Comment", "Viewpoints", "Viewpoints"}), "BCF export: Markup holds the Topic, then the comments, then the viewpoints, in order");
    const sq14b::X* topic = mk.Find("Topic");
    d8test::Check(topic && topic->At("Guid") == A && topic->At("TopicType") == "Issue" && topic->At("TopicStatus") == "Open", "BCF export: Topic carries Guid, TopicType and TopicStatus");
    d8test::Check(topic && topic->KidNames() == std::vector<std::string>({"Title", "Priority", "Labels", "Labels", "CreationDate", "CreationAuthor", "AssignedTo", "Description"}),
                  "BCF export: Topic children are Title, Priority, one Labels per label, CreationDate, CreationAuthor, AssignedTo, Description in that order");
    d8test::Check(topic && topic->Find("Title")->text == "Door clash on level 2" && topic->Find("Priority")->text == "High" && topic->All("Labels")[0]->text == "Architecture" && topic->All("Labels")[1]->text == "Clash" &&
                      topic->Find("CreationDate")->text == "2025-03-14T09:26:53Z" && topic->Find("CreationAuthor")->text == "alice@example.org" && topic->Find("AssignedTo")->text == "bob@example.org",
                  "BCF export: the topic text values are those given");
    d8test::Check(topic && topic->Find("Description")->text == TopicA().description, "BCF export: the description reads back as typed (markup characters, quotes, line break, tab, accented and euro characters)");
    d8test::Check(mz->data.find("&lt;door&gt; &amp; ") != std::string::npos && mz->data.find("<door>") == std::string::npos && mz->data.find("&lt;this&gt; &amp; that") != std::string::npos,
                  "BCF export: markup characters are escaped in the file");
    const auto comments = mk.All("Comment");
    d8test::Check(comments.size() == 2 && comments[0]->At("Guid") == "c0000001-1111-4222-8333-444444444444" && comments[0]->KidNames() == std::vector<std::string>({"Date", "Author", "Comment"}) &&
                      comments[0]->Find("Date")->text == "2025-03-14T09:30:00Z" && comments[0]->Find("Author")->text == "alice@example.org" && comments[0]->Find("Comment")->text == "Please check <this> & that",
                  "BCF export: a comment has Guid, Date, Author, Comment and no Viewpoint when it has none");
    d8test::Check(comments.size() == 2 && comments[1]->KidNames() == std::vector<std::string>({"Date", "Author", "Comment", "Viewpoint"}) && comments[1]->Find("Viewpoint")->At("Guid") == kVp1 &&
                      comments[1]->Find("Date")->text == "2025-03-15T10:00:00+01:00" && comments[1]->Find("Comment")->text == "Moved the door.",
                  "BCF export: a comment that refers to a viewpoint says so with its Guid");
    const auto vps = mk.All("Viewpoints");
    d8test::Check(vps.size() == 2 && vps[0]->At("Guid") == kVp1 && vps[0]->KidNames() == std::vector<std::string>({"Viewpoint", "Snapshot"}) && vps[0]->Find("Viewpoint")->text == "viewpoint.bcfv" &&
                      vps[0]->Find("Snapshot")->text == "snapshot.png" && vps[1]->At("Guid") == kVp2 && vps[1]->Find("Viewpoint")->text == "viewpoint-2.bcfv" && vps[1]->Find("Snapshot")->text == "snapshot-2.jpg",
                  "BCF export: each Viewpoints element names its viewpoint file and snapshot");
  }
  // markup of the minimal topic: optional values are left out
  sq14b::X mk2;
  const sq14b::ZEntry* m2 = Find(z, B + "/markup.bcf");
  d8test::Check(m2 && sq14b::ParseDoc(m2->data, mk2) && mk2.KidNames() == std::vector<std::string>({"Topic"}) && mk2.Find("Topic")->attrs.size() == 1 && mk2.Find("Topic")->At("Guid") == B &&
                    mk2.Find("Topic")->KidNames() == std::vector<std::string>({"Title", "CreationDate", "CreationAuthor"}) && mk2.Find("Topic")->Find("CreationDate")->text == "2024-02-29T23:59:59.250",
                "BCF export: a topic without type, status, priority, labels, assignee, description, comments and viewpoints has only Title, CreationDate and CreationAuthor");

  // e3: viewpoint files
  sq14b::X v1;
  const sq14b::ZEntry* v1z = Find(z, A + "/viewpoint.bcfv");
  const bool v1ok = v1z && sq14b::ParseDoc(v1z->data, v1) && v1.name == "VisualizationInfo";
  d8test::Check(v1ok && v1.At("Guid") == kVp1 && v1.KidNames() == std::vector<std::string>({"Components", "PerspectiveCamera"}), "BCF export: the first viewpoint is a VisualizationInfo with its Guid, Components and a PerspectiveCamera");
  if (v1ok) {
    const sq14b::X* sel = v1.Find("Components") ? v1.Find("Components")->Find("Selection") : nullptr;
    d8test::Check(sel && sel->kids.size() == 2 && sel->kids[0].name == "Component" && sel->kids[0].At("IfcGuid") == kIfc1 && sel->kids[1].At("IfcGuid") == kIfc2, "BCF export: the selected IFC GlobalIds are listed in order as Component IfcGuid");
    const sq14b::X* cam = v1.Find("PerspectiveCamera");
    d8test::Check(cam && cam->KidNames() == std::vector<std::string>({"CameraViewPoint", "CameraDirection", "CameraUpVector", "FieldOfView"}) && Val(cam->Find("CameraViewPoint"), "X") == 12.5 &&
                      Val(cam->Find("CameraViewPoint"), "Y") == -3.25 && Val(cam->Find("CameraViewPoint"), "Z") == 1.6 && Val(cam->Find("CameraDirection"), "X") == 0 && Val(cam->Find("CameraDirection"), "Y") == 1 &&
                      Val(cam->Find("CameraDirection"), "Z") == 0 && Val(cam->Find("CameraUpVector"), "X") == 0 && Val(cam->Find("CameraUpVector"), "Y") == 0 && Val(cam->Find("CameraUpVector"), "Z") == 1 &&
                      sq14b::Num(cam->Find("FieldOfView")) == 45.5,
                  "BCF export: the perspective camera has the viewpoint, direction, up vector and field of view of the camera (X, Y, Z elements)");
  }
  sq14b::X v2;
  const sq14b::ZEntry* v2z = Find(z, A + "/viewpoint-2.bcfv");
  const bool v2ok = v2z && sq14b::ParseDoc(v2z->data, v2);
  d8test::Check(v2ok && v2.At("Guid") == kVp2 && v2.KidNames() == std::vector<std::string>({"OrthogonalCamera"}), "BCF export: a viewpoint without a selection has no Components; an orthogonal camera is an OrthogonalCamera");
  if (v2ok && v2.Find("OrthogonalCamera")) {
    const sq14b::X* cam = v2.Find("OrthogonalCamera");
    d8test::Check(cam->KidNames() == std::vector<std::string>({"CameraViewPoint", "CameraDirection", "CameraUpVector", "ViewToWorldScale"}) && Val(cam->Find("CameraViewPoint"), "Z") == 50 && Val(cam->Find("CameraDirection"), "Z") == -1 &&
                      Val(cam->Find("CameraUpVector"), "Y") == 1 && sq14b::Num(cam->Find("ViewToWorldScale")) == 12.5,
                  "BCF export: the orthogonal camera has its scale and no field of view");
  }
  // A viewpoint with neither camera nor selection nor snapshot is an empty VisualizationInfo, listed without a Snapshot.
  bcf::Topic bare = TopicB();
  bcf::Viewpoint vb;
  vb.guid = kVp1;
  bare.viewpoints = {vb};
  const std::string pb = TempPath("export_bare.bcfzip");
  bool okb = false;
  const bool savedBare = bcf::Save(pb, {bare}, &err);
  const std::vector<sq14b::ZEntry> zb = Open(pb, okb);
  sq14b::X bareV, bareM;
  d8test::Check(savedBare && okb && zb.size() == 3 && Find(zb, B + "/viewpoint.bcfv") && sq14b::ParseDoc(Find(zb, B + "/viewpoint.bcfv")->data, bareV) && bareV.kids.empty() && bareV.At("Guid") == kVp1 &&
                    sq14b::ParseDoc(Find(zb, B + "/markup.bcf")->data, bareM) && bareM.Find("Viewpoints") && bareM.Find("Viewpoints")->KidNames() == std::vector<std::string>({"Viewpoint"}),
                "BCF export: a viewpoint with nothing in it is an empty VisualizationInfo without Snapshot");
  // Exact number round trip through the text: values that need 17 digits.
  bcf::Topic num = TopicB();
  bcf::Viewpoint vn;
  vn.guid = kVp1;
  vn.has_camera = true;
  vn.camera.position = {0.1, 1e-7, 1e22};
  vn.camera.direction = {1.0 / 3.0, 0.5, 0.25};
  vn.camera.up = {-123456.789012345678, 0, 1};
  vn.camera.field_of_view = 179.99999999999997;
  num.viewpoints = {vn};
  const std::string pn = TempPath("export_num.bcfzip");
  bool okn = false;
  sq14b::X nv;
  const bool savedNum = bcf::Save(pn, {num}, &err);
  const std::vector<sq14b::ZEntry> zn = Open(pn, okn);
  const bool parsedNum = savedNum && okn && Find(zn, B + "/viewpoint.bcfv") && sq14b::ParseDoc(Find(zn, B + "/viewpoint.bcfv")->data, nv);
  const sq14b::X* ncam = parsedNum ? nv.Find("PerspectiveCamera") : nullptr;
  d8test::Check(ncam && Val(ncam->Find("CameraViewPoint"), "X") == 0.1 && Val(ncam->Find("CameraViewPoint"), "Y") == 1e-7 && Val(ncam->Find("CameraViewPoint"), "Z") == 1e22 &&
                    Val(ncam->Find("CameraDirection"), "X") == 1.0 / 3.0 && Val(ncam->Find("CameraUpVector"), "X") == -123456.789012345678 && sq14b::Num(ncam->Find("FieldOfView")) == 179.99999999999997,
                "BCF export: camera numbers are written so that they read back as the same doubles (0.1, 1e-7, 1/3, 1e22, 179.99999999999997)");
  // Determinism, and no topics.
  const std::string path2 = TempPath("export2.bcfzip");
  d8test::Check(bcf::Save(path2, {TopicA(), TopicB()}) && sq14b::ReadBytes(path) == sq14b::ReadBytes(path2), "BCF export: saving the same topics twice gives the same bytes");
  const std::string pe = TempPath("export_empty.bcfzip");
  bool oke = false;
  const bool savedEmpty = bcf::Save(pe, {});
  const std::vector<sq14b::ZEntry> ze = Open(pe, oke);
  d8test::Check(savedEmpty && oke && ze.size() == 1 && ze[0].name == "bcf.version", "BCF export: no topics give an archive with bcf.version alone");
}

D8_EXTRA_TEST(Sq14InteropBcfExportRefusals) {
  struct Case {
    const char* what;
    bcf::Topic topic;
    bool valid;
  };
  auto base = [] { return TopicA(); };
  std::vector<Case> cases;
  auto add = [&](const char* what, bool valid, const std::function<void(bcf::Topic&)>& f) {
    bcf::Topic t = base();
    f(t);
    cases.push_back({what, t, valid});
  };
  add("the sample", true, [](bcf::Topic&) {});
  add("guid 35 characters", false, [](bcf::Topic& t) { t.guid = "3f1c2b0a-9d4e-4a6b-8c7d-0e1f2a3b4c5"; });
  add("guid without hyphens", false, [](bcf::Topic& t) { t.guid = "3f1c2b0a9d4e4a6b8c7d0e1f2a3b4c5d1234"; });
  add("guid with a non hex digit", false, [](bcf::Topic& t) { t.guid = "3f1c2b0a-9d4e-4a6b-8c7d-0e1f2a3b4c5g"; });
  add("guid hyphen misplaced", false, [](bcf::Topic& t) { t.guid = "3f1c2b0a9-d4e-4a6b-8c7d-0e1f2a3b4c5d"; });
  add("guid in capitals", true, [](bcf::Topic& t) { t.guid = "3F1C2B0A-9D4E-4A6B-8C7D-0E1F2A3B4C5D"; });
  add("empty title", false, [](bcf::Topic& t) { t.title.clear(); });
  add("no creation author", false, [](bcf::Topic& t) { t.creation_author.clear(); });
  add("date month 13", false, [](bcf::Topic& t) { t.creation_date = "2025-13-01T00:00:00Z"; });
  add("date month 0", false, [](bcf::Topic& t) { t.creation_date = "2025-00-10T00:00:00Z"; });
  add("date day 0", false, [](bcf::Topic& t) { t.creation_date = "2025-01-00T00:00:00Z"; });
  add("date 30 February", false, [](bcf::Topic& t) { t.creation_date = "2024-02-30T00:00:00Z"; });
  add("date 29 February 2023", false, [](bcf::Topic& t) { t.creation_date = "2023-02-29T00:00:00Z"; });
  add("date 29 February 1900", false, [](bcf::Topic& t) { t.creation_date = "1900-02-29T00:00:00Z"; });
  add("date 29 February 2000", true, [](bcf::Topic& t) { t.creation_date = "2000-02-29T00:00:00Z"; });
  add("date 31 April", false, [](bcf::Topic& t) { t.creation_date = "2025-04-31T00:00:00Z"; });
  add("date 31 December", true, [](bcf::Topic& t) { t.creation_date = "2025-12-31T23:59:59Z"; });
  add("hour 24", false, [](bcf::Topic& t) { t.creation_date = "2025-01-01T24:00:00Z"; });
  add("minute 60", false, [](bcf::Topic& t) { t.creation_date = "2025-01-01T00:60:00Z"; });
  add("second 60", false, [](bcf::Topic& t) { t.creation_date = "2025-01-01T00:00:60Z"; });
  add("no T", false, [](bcf::Topic& t) { t.creation_date = "2025-01-01 00:00:00Z"; });
  add("no seconds", false, [](bcf::Topic& t) { t.creation_date = "2025-01-01T00:00Z"; });
  add("date only", false, [](bcf::Topic& t) { t.creation_date = "2025-01-01"; });
  add("offset +05:30", true, [](bcf::Topic& t) { t.creation_date = "2025-01-01T00:00:00+05:30"; });
  add("offset -08:00 with fraction", true, [](bcf::Topic& t) { t.creation_date = "2025-12-31T00:00:00.123-08:00"; });
  add("offset 14:30", false, [](bcf::Topic& t) { t.creation_date = "2025-01-01T00:00:00+14:30"; });
  add("offset hour 15", false, [](bcf::Topic& t) { t.creation_date = "2025-01-01T00:00:00+15:00"; });
  add("offset minute 60", false, [](bcf::Topic& t) { t.creation_date = "2025-01-01T00:00:00+05:60"; });
  add("offset without colon", false, [](bcf::Topic& t) { t.creation_date = "2025-01-01T00:00:00+0530"; });
  add("fraction without digits", false, [](bcf::Topic& t) { t.creation_date = "2025-01-01T00:00:00.Z"; });
  add("no zone", true, [](bcf::Topic& t) { t.creation_date = "2025-01-01T00:00:00"; });
  add("trailing text", false, [](bcf::Topic& t) { t.creation_date = "2025-01-01T00:00:00Zjunk"; });
  add("control character in title", false, [](bcf::Topic& t) { t.title = "bad\x01title"; });
  add("tab and newline in description", true, [](bcf::Topic& t) { t.description = "a\tb\nc\rd"; });
  add("control character in description", false, [](bcf::Topic& t) { t.description = "a\x1f"; });
  add("empty label", false, [](bcf::Topic& t) { t.labels.push_back(""); });
  add("empty comment text", true, [](bcf::Topic& t) { t.comments[0].text.clear(); });
  add("comment guid bad", false, [](bcf::Topic& t) { t.comments[0].guid = "nope"; });
  add("comment guid repeated", false, [](bcf::Topic& t) { t.comments[1].guid = t.comments[0].guid; });
  add("comment date bad", false, [](bcf::Topic& t) { t.comments[0].date = "yesterday"; });
  add("comment author empty", false, [](bcf::Topic& t) { t.comments[0].author.clear(); });
  add("comment control character", false, [](bcf::Topic& t) { t.comments[0].text = "x\x02y"; });
  add("comment refers to a missing viewpoint", false, [](bcf::Topic& t) { t.comments[1].viewpoint_guid = "0c0c0c0c-1111-4222-8333-444444444444"; });
  add("viewpoint guid bad", false, [](bcf::Topic& t) { t.viewpoints[0].guid = "xyz"; });
  add("viewpoint guid repeated", false, [](bcf::Topic& t) { t.viewpoints[1].guid = t.viewpoints[0].guid; });
  add("camera direction zero", false, [](bcf::Topic& t) { t.viewpoints[0].camera.direction = {0, 0, 0}; });
  add("camera up zero", false, [](bcf::Topic& t) { t.viewpoints[0].camera.up = {0, 0, 0}; });
  add("camera up parallel", false, [](bcf::Topic& t) { t.viewpoints[0].camera.up = {0, 2, 0}; });
  add("camera up opposite", false, [](bcf::Topic& t) { t.viewpoints[0].camera.up = {0, -1, 0}; });
  add("camera parallel, no axis alignment", false, [](bcf::Topic& t) { t.viewpoints[0].camera.direction = {1, 2, 3}; t.viewpoints[0].camera.up = {2, 4, 6}; });
  add("camera opposite, no axis alignment", false, [](bcf::Topic& t) { t.viewpoints[0].camera.direction = {1, 2, 3}; t.viewpoints[0].camera.up = {-1, -2, -3}; });
  add("camera parallel, one component zero", false, [](bcf::Topic& t) { t.viewpoints[0].camera.direction = {3, 0, 5}; t.viewpoints[0].camera.up = {-6, 0, -10}; });
  add("camera parallel in the xy plane", false, [](bcf::Topic& t) { t.viewpoints[0].camera.direction = {1, 5, 0}; t.viewpoints[0].camera.up = {2, 10, 0}; });
  add("camera oblique but not parallel", true, [](bcf::Topic& t) { t.viewpoints[0].camera.direction = {1, 2, 3}; t.viewpoints[0].camera.up = {3, 2, 1}; });
  add("camera slightly off parallel", true, [](bcf::Topic& t) { t.viewpoints[0].camera.direction = {1, 2, 3}; t.viewpoints[0].camera.up = {2, 4, 6.01}; });
  add("camera up almost parallel but fine", true, [](bcf::Topic& t) { t.viewpoints[0].camera.up = {0.001, 1, 0}; });
  add("camera direction tiny but fine", true, [](bcf::Topic& t) { t.viewpoints[0].camera.direction = {0, 1e-6, 0}; });
  add("camera position nan", false, [](bcf::Topic& t) { t.viewpoints[0].camera.position.x = std::nan(""); });
  add("camera position inf", false, [](bcf::Topic& t) { t.viewpoints[0].camera.position.z = std::numeric_limits<double>::infinity(); });
  add("camera up nan", false, [](bcf::Topic& t) { t.viewpoints[0].camera.up.z = std::nan(""); });
  add("field of view 0", false, [](bcf::Topic& t) { t.viewpoints[0].camera.field_of_view = 0; });
  add("field of view 180", false, [](bcf::Topic& t) { t.viewpoints[0].camera.field_of_view = 180; });
  add("field of view negative", false, [](bcf::Topic& t) { t.viewpoints[0].camera.field_of_view = -10; });
  add("field of view nan", false, [](bcf::Topic& t) { t.viewpoints[0].camera.field_of_view = std::nan(""); });
  add("field of view 179.5", true, [](bcf::Topic& t) { t.viewpoints[0].camera.field_of_view = 179.5; });
  add("field of view 0.5", true, [](bcf::Topic& t) { t.viewpoints[0].camera.field_of_view = 0.5; });
  add("orthogonal scale 0", false, [](bcf::Topic& t) { t.viewpoints[1].camera.view_to_world_scale = 0; });
  add("orthogonal scale negative", false, [](bcf::Topic& t) { t.viewpoints[1].camera.view_to_world_scale = -1; });
  add("orthogonal scale inf", false, [](bcf::Topic& t) { t.viewpoints[1].camera.view_to_world_scale = std::numeric_limits<double>::infinity(); });
  add("orthogonal ignores the field of view", true, [](bcf::Topic& t) { t.viewpoints[1].camera.field_of_view = 0; });
  add("perspective ignores the scale", true, [](bcf::Topic& t) { t.viewpoints[0].camera.view_to_world_scale = -5; });
  add("no camera is fine whatever its numbers", true, [](bcf::Topic& t) { t.viewpoints[0].has_camera = false; t.viewpoints[0].camera.direction = {0, 0, 0}; });
  add("selection 21 characters", false, [](bcf::Topic& t) { t.viewpoints[0].selection[0] = "2MlTq9vS0DCBsZ3bNu4Kf"; });
  add("selection 23 characters", false, [](bcf::Topic& t) { t.viewpoints[0].selection[0] = "2MlTq9vS0DCBsZ3bNu4KfGG"; });
  add("selection first character 4", false, [](bcf::Topic& t) { t.viewpoints[0].selection[0] = "4MlTq9vS0DCBsZ3bNu4KfG"; });
  add("selection first character 3", true, [](bcf::Topic& t) { t.viewpoints[0].selection[0] = "3MlTq9vS0DCBsZ3bNu4KfG"; });
  add("selection first character 0", true, [](bcf::Topic& t) { t.viewpoints[0].selection[0] = "0MlTq9vS0DCBsZ3bNu4KfG"; });
  add("selection with a hash", false, [](bcf::Topic& t) { t.viewpoints[0].selection[0] = "2MlTq9vS0DCBsZ3bNu4Kf#"; });
  add("selection twice", false, [](bcf::Topic& t) { t.viewpoints[0].selection[1] = t.viewpoints[0].selection[0]; });
  add("selection three", true, [](bcf::Topic& t) { t.viewpoints[0].selection.push_back(kIfc3); });
  add("snapshot is a GIF", false, [](bcf::Topic& t) { t.viewpoints[0].snapshot = "GIF89a....."; });
  add("snapshot too short for PNG", false, [](bcf::Topic& t) { t.viewpoints[0].snapshot = std::string("\x89PNG\r\n\x1a", 7); });
  add("snapshot two bytes of JPEG", false, [](bcf::Topic& t) { t.viewpoints[0].snapshot = std::string("\xFF\xD8", 2); });
  add("snapshot absent", true, [](bcf::Topic& t) { t.viewpoints[0].snapshot.clear(); });
  int wrong = 0;
  std::string wrongWhat;
  for (const Case& c : cases) {
    std::string err;
    const bool v = bcf::Validate({c.topic}, &err);
    const bool s = bcf::Save(TempPath("refuse.bcfzip"), {c.topic}, &err);
    if (v != c.valid || s != c.valid) {
      ++wrong;
      wrongWhat += std::string(c.what) + "; ";
    }
    if (!c.valid && err.empty()) {
      ++wrong;
      wrongWhat += std::string(c.what) + " (no message); ";
    }
  }
  d8test::Check(wrong == 0, wrongWhat.empty() ? "BCF export: every invalid topic is refused with a message and its valid neighbour accepted" : wrongWhat.c_str());
  // Two topics with the same guid; an unwritable path.
  bcf::Topic a = TopicA();
  bcf::Topic b = TopicB();
  std::string e1, e2;
  d8test::Check(bcf::Validate({a, b}) && !bcf::Validate({a, a}, &e1) && !e1.empty() && !bcf::Save(TempPath("refuse.bcfzip"), {a, a}) && bcf::Save(TempPath("refuse.bcfzip"), {a, b}), "BCF export: the same topic guid twice is refused");
  b.guid = a.guid;
  d8test::Check(!bcf::Validate({a, b}), "BCF export: two different topics may not share a guid");
  d8test::Check(!bcf::Save("/nonexistent_dir_sq14/x.bcfzip", {TopicA()}, &e2) && !e2.empty(), "BCF export: an unwritable path fails with a message");
  // Guid and date checks directly.
  d8test::Check(bcf::IsGuid("00000000-0000-0000-0000-000000000000") && bcf::IsGuid("abcdefAB-CDEF-0123-4567-89abcdefABCD") && !bcf::IsGuid("") && !bcf::IsGuid("00000000-0000-0000-0000-00000000000") &&
                    !bcf::IsGuid("00000000_0000-0000-0000-000000000000") && !bcf::IsGuid("00000000-0000-0000-0000-00000000000g") && !bcf::IsGuid("000000000-000-0000-0000-000000000000"),
                "BCF export: GUID shape is 8-4-4-4-12 hexadecimal digits");
  d8test::Check(bcf::IsDateTime("0001-01-01T00:00:00") && bcf::IsDateTime("9999-12-31T23:59:59.9Z") && !bcf::IsDateTime("") && !bcf::IsDateTime("2025-1-01T00:00:00") && !bcf::IsDateTime("2025-01-01T0:00:00") &&
                    !bcf::IsDateTime("2025-01-01t00:00:00") && !bcf::IsDateTime("2025/01/01T00:00:00") && !bcf::IsDateTime("2025-01-01T00-00-00") && !bcf::IsDateTime("2025-01-01T00:00-00") && !bcf::IsDateTime("2025-01-01T00:00:00z") &&
                    !bcf::IsDateTime("202x-01-01T00:00:00Z") && !bcf::IsDateTime("2025-0x-01T00:00:00Z") && !bcf::IsDateTime("2025-01-0xT00:00:00Z") && !bcf::IsDateTime("2025-01-01T0x:00:00Z") && !bcf::IsDateTime("2025-01-01T00:0x:00Z") &&
                    !bcf::IsDateTime("2025-01-01T00:00:0xZ") && !bcf::IsDateTime("2025-01-01T00:00:0Z") && !bcf::IsDateTime("2025-01-01T00:00:00+05:3x") && !bcf::IsDateTime("2025-01-01T00:00:00+0x:30") && !bcf::IsDateTime("x025-01-01T00:00:00Z") &&
                    !bcf::IsDateTime("2025-x1-01T00:00:00Z") && !bcf::IsDateTime("2025-01-x1T00:00:00Z") && !bcf::IsDateTime("2025-01-01Tx0:00:00Z") && !bcf::IsDateTime("2025-01-01T00:x0:00Z") && !bcf::IsDateTime("2025-01-01T00:00:x0Z") &&
                    !bcf::IsDateTime("2025-01-01T00:00:00+14:30") && !bcf::IsDateTime("2025-01-01T00:00:00-14:01") && bcf::IsDateTime("2025-01-01T00:00:00+13:59") && bcf::IsDateTime("2025-01-01T00:00:00-14:00") && !bcf::IsDateTime("2025-01-01T00:00:00+14:60") &&
                    bcf::IsDateTime("2025-01-01T00:00:00+14:00") && !bcf::IsDateTime("2025-01-01T00:00:00*14:00") && bcf::IsDateTime("2025-06-30T12:30:45-00:30"),
                "BCF export: date and time shape and range");
}

}  // namespace
