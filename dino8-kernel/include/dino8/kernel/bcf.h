#pragma once

#include <map>
#include <string>
#include <vector>

namespace dino8::kernel::bcf {

// BIM Collaboration Format 2.1 (buildingSMART, public schema): issues ("topics") exchanged as a ZIP archive.
//   bcf.version                     <Version VersionId="2.1"><DetailedVersion>2.1</DetailedVersion></Version>
//   <topic guid>/markup.bcf         <Markup>: <Topic Guid TopicType TopicStatus> with Title, Priority, Labels (one element per label), CreationDate,
//                                   CreationAuthor, AssignedTo, Description; then <Comment Guid> (Date, Author, Comment, Viewpoint Guid) and
//                                   <Viewpoints Guid> (Viewpoint = file name, Snapshot = file name) elements
//   <topic guid>/<name>.bcfv        <VisualizationInfo Guid>: <Components><Selection><Component IfcGuid/> ...</Selection></Components> and either
//                                   <PerspectiveCamera> (CameraViewPoint, CameraDirection, CameraUpVector as X Y Z elements, FieldOfView in degrees)
//                                   or <OrthogonalCamera> (the same and ViewToWorldScale)
//   <topic guid>/<name>.png / .jpg  the viewpoint's snapshot, byte for byte
//
// Written: bcf.version, then per topic markup.bcf and per viewpoint "viewpoint.bcfv" / "snapshot.png" (the k-th, from the second on, "viewpoint-k.bcfv" /
// "snapshot-k.png"; ".jpg" for a JPEG snapshot). Optional elements and attributes that are empty are left out.
// Read: VersionId 2.0 or 2.1; every folder with a markup.bcf is a topic, in archive order; unknown elements are ignored; a viewpoint whose .bcfv or snapshot
// part is missing is kept without it and reported in `warnings`.
//
// Not covered here (open row D8-FORMA-SPLIT-7801): document references, bim snippets, related topics, due dates and index/stage fields, clipping planes,
// lines, bitmaps and coloring of viewpoints, the visibility defaults of the components, BCF 3.0 and the BCF-XML REST API.
struct Vec3 {
  double x = 0, y = 0, z = 0;
};

struct Camera {
  bool perspective = true;
  Vec3 position, direction, up;
  double field_of_view = 60.0;       // degrees, perspective cameras
  double view_to_world_scale = 1.0;  // orthogonal cameras
};

struct Viewpoint {
  std::string guid;
  bool has_camera = false;
  Camera camera;
  std::vector<std::string> selection;  // IFC GlobalIds of the selected components
  std::string snapshot;                // PNG or JPEG bytes; empty for none
};

struct Comment {
  std::string guid, date, author, text;
  std::string viewpoint_guid;  // empty, or the guid of one of the topic's viewpoints
};

struct Topic {
  std::string guid, type, status, title, priority, creation_date, creation_author, assigned_to, description;
  std::vector<std::string> labels;
  std::vector<Comment> comments;
  std::vector<Viewpoint> viewpoints;
};

// 8-4-4-4-12 hexadecimal digits (either case).
bool IsGuid(const std::string& s);
// xs:dateTime as BCF writes it: YYYY-MM-DDThh:mm:ss, an optional fraction, an optional Z or +hh:mm / -hh:mm; the date must exist (leap years included).
bool IsDateTime(const std::string& s);

// Checks the topics as Save does (valid and unique guids, title, dates, authors, comment references, cameras, snapshots, IFC GlobalIds, XML characters).
bool Validate(const std::vector<Topic>& topics, std::string* error = nullptr);
bool Save(const std::string& path, const std::vector<Topic>& topics, std::string* error = nullptr);
bool Load(const std::string& path, std::vector<Topic>& topics, std::vector<std::string>* warnings = nullptr, std::string* error = nullptr);

// Opening an issue's viewpoint in the running project: the saved camera, the elements of the selection found in `element_by_guid` (IFC GlobalId, compared
// exactly, to the project's element id) in selection order without repeats, and the GlobalIds that no element has. No IFC file is read.
struct OpenedViewpoint {
  bool ok = false;
  std::string error;
  bool has_camera = false;
  Camera camera;
  std::vector<int> elements;
  std::vector<std::string> missing;
};
OpenedViewpoint OpenViewpoint(const Topic& topic, size_t viewpoint_index, const std::map<std::string, int>& element_by_guid);

}  // namespace dino8::kernel::bcf
