#include "dino8/kernel/bcf.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <set>

#include "dino8/kernel/ifc_writer.h"
#include "dino8/kernel/zip_pkg.h"

namespace dino8::kernel::bcf {

namespace {

bool Fail(std::string* error, const std::string& message) {
  if (error) *error = message;
  return false;
}

bool IsHex(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

bool AllDigits(const std::string& s, size_t at, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    if (s[at + i] < '0' || s[at + i] > '9') return false;
  }
  return true;
}

int Num(const std::string& s, size_t at, size_t n) {
  int v = 0;
  for (size_t i = 0; i < n; ++i) v = v * 10 + (s[at + i] - '0');
  return v;
}

bool XmlTextOk(const std::string& s) {
  for (char ch : s) {
    const unsigned char c = static_cast<unsigned char>(ch);
    if (c < 0x20 && c != '\t' && c != '\n' && c != '\r') return false;
  }
  return true;
}

std::string Escape(const std::string& s) {
  std::string out;
  for (char c : s) {
    switch (c) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      case '\'': out += "&apos;"; break;
      case '\r': out += "&#13;"; break;
      case '\n': out += "&#10;"; break;
      case '\t': out += "&#9;"; break;
      default: out.push_back(c);
    }
  }
  return out;
}

std::string Real(double v) {
  char buf[64];
  const auto r = std::to_chars(buf, buf + sizeof(buf), v);
  return std::string(buf, r.ptr);
}

bool IsImage(const std::string& s, bool* png = nullptr) {
  static const unsigned char kPng[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  if (s.size() >= 8 && std::equal(kPng, kPng + 8, reinterpret_cast<const unsigned char*>(s.data()))) {
    if (png) *png = true;
    return true;
  }
  if (s.size() >= 3 && static_cast<unsigned char>(s[0]) == 0xFF && static_cast<unsigned char>(s[1]) == 0xD8 && static_cast<unsigned char>(s[2]) == 0xFF) {
    if (png) *png = false;
    return true;
  }
  return false;
}

double Len(const Vec3& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

bool CameraOk(const Camera& c) {
  const Vec3* vs[3] = {&c.position, &c.direction, &c.up};
  for (const Vec3* v : vs) {
    if (!std::isfinite(v->x) || !std::isfinite(v->y) || !std::isfinite(v->z)) return false;
  }
  const double ld = Len(c.direction), lu = Len(c.up);
  const Vec3 cr = {c.direction.y * c.up.z - c.direction.z * c.up.y, c.direction.z * c.up.x - c.direction.x * c.up.z, c.direction.x * c.up.y - c.direction.y * c.up.x};
  if (!(Len(cr) > 1e-9 * ld * lu)) return false;  // parallel or opposite
  if (c.perspective) return std::isfinite(c.field_of_view) && c.field_of_view > 0.0 && c.field_of_view < 180.0;
  return std::isfinite(c.view_to_world_scale) && c.view_to_world_scale > 0.0;
}

// ---------------------------------------------------------------------------------------------------- XML
struct Node {
  std::string name;  // local name
  std::map<std::string, std::string> attrs;
  std::vector<Node> kids;
  std::string text;
  const Node* Child(const std::string& n) const {
    for (const Node& k : kids) {
      if (k.name == n) return &k;
    }
    return nullptr;
  }
  std::string Attr(const std::string& n) const {
    const auto it = attrs.find(n);
    return it == attrs.end() ? std::string() : it->second;
  }
};

std::string LocalName(const std::string& n) {
  const size_t c = n.rfind(':');
  return c == std::string::npos ? n : n.substr(c + 1);
}

void AppendUtf8(std::string& out, unsigned long cp) {
  if (cp < 0x80) {
    out.push_back(static_cast<char>(cp));
  } else if (cp < 0x800) {
    out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else if (cp < 0x10000) {
    out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else {
    out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  }
}

class Parser {
 public:
  Parser(const std::string& text, std::string* error) : s_(text), error_(error) {}

  bool Parse(Node& root) {
    if (s_.compare(0, 3, "\xEF\xBB\xBF") == 0) i_ = 3;
    if (!SkipMisc()) return false;
    if (i_ >= s_.size() || s_[i_] != '<') return Err("no root element");
    if (!Element(root, 0)) return false;
    if (!SkipMisc()) return false;
    if (i_ != s_.size()) return Err("content after the root element");
    return true;
  }

 private:
  bool Err(const std::string& m) { return Fail(error_, "XML: " + m); }
  bool Starts(const char* lit) const { return s_.compare(i_, std::char_traits<char>::length(lit), lit) == 0; }
  void Space() {
    while (i_ < s_.size() && (s_[i_] == ' ' || s_[i_] == '\t' || s_[i_] == '\r' || s_[i_] == '\n')) ++i_;
  }
  // Whitespace, comments, processing instructions (and the XML declaration); a DOCTYPE is refused.
  bool SkipMisc() {
    for (;;) {
      Space();
      if (Starts("<?")) {
        const size_t e = s_.find("?>", i_ + 2);
        if (e == std::string::npos) return Err("unterminated processing instruction");
        i_ = e + 2;
      } else if (Starts("<!--")) {
        const size_t e = s_.find("-->", i_ + 4);
        if (e == std::string::npos) return Err("unterminated comment");
        i_ = e + 3;
      } else if (Starts("<!DOCTYPE")) {
        return Err("DOCTYPE is not accepted");
      } else {
        return true;
      }
    }
  }
  bool Name(std::string& out) {
    const size_t a = i_;
    while (i_ < s_.size()) {
      const unsigned char c = static_cast<unsigned char>(s_[i_]);
      if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '/' || c == '>' || c == '=' || c == '<' || c == '"' || c == '\'') break;
      ++i_;
    }
    if (i_ == a) return Err("name expected");
    out = s_.substr(a, i_ - a);
    return true;
  }
  bool Decode(const std::string& raw, std::string& out) {
    out.clear();
    for (size_t k = 0; k < raw.size(); ++k) {
      if (raw[k] != '&') {
        out.push_back(raw[k]);
        continue;
      }
      const size_t e = raw.find(';', k);
      if (e == std::string::npos) return Err("unterminated entity");
      const std::string ent = raw.substr(k + 1, e - k - 1);
      if (ent == "amp") out.push_back('&');
      else if (ent == "lt") out.push_back('<');
      else if (ent == "gt") out.push_back('>');
      else if (ent == "quot") out.push_back('"');
      else if (ent == "apos") out.push_back('\'');
      else if (ent.size() >= 2 && ent[0] == '#') {
        const bool hex = ent[1] == 'x';
        const std::string digits = ent.substr(hex ? 2 : 1);
        if (digits.empty()) return Err("empty character reference");
        for (char d : digits) {
          if (hex ? !IsHex(d) : !(d >= '0' && d <= '9')) return Err("bad character reference");
        }
        if (digits.size() > 8) return Err("character reference out of range");
        const unsigned long cp = std::strtoul(digits.c_str(), nullptr, hex ? 16 : 10);
        if (cp == 0 || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return Err("character reference out of range");
        AppendUtf8(out, cp);
      } else {
        return Err("unknown entity &" + ent + ";");
      }
      k = e;
    }
    return true;
  }
  bool Element(Node& node, int depth) {
    if (depth > 64) return Err("nesting too deep");
    ++i_;  // '<'
    std::string qname;
    if (!Name(qname)) return false;
    node.name = LocalName(qname);
    for (;;) {
      Space();
      if (i_ >= s_.size()) return Err("unterminated start tag");
      if (s_[i_] == '/') {
        if (i_ + 1 >= s_.size() || s_[i_ + 1] != '>') return Err("bad empty-element tag");
        i_ += 2;
        return true;
      }
      if (s_[i_] == '>') {
        ++i_;
        break;
      }
      std::string an;
      if (!Name(an)) return false;
      Space();
      if (i_ >= s_.size() || s_[i_] != '=') return Err("attribute without value");
      ++i_;
      Space();
      if (i_ >= s_.size() || (s_[i_] != '"' && s_[i_] != '\'')) return Err("attribute value not quoted");
      const char q = s_[i_++];
      const size_t e = s_.find(q, i_);
      if (e == std::string::npos) return Err("unterminated attribute value");
      std::string value;
      if (!Decode(s_.substr(i_, e - i_), value)) return false;
      i_ = e + 1;
      const std::string local = LocalName(an);
      if (an.compare(0, 5, "xmlns") == 0) continue;
      if (!node.attrs.emplace(local, value).second) return Err("repeated attribute " + local);
    }
    for (;;) {
      if (i_ >= s_.size()) return Err("unterminated element " + qname);
      if (s_[i_] != '<') {
        const size_t e = s_.find('<', i_);
        if (e == std::string::npos) return Err("unterminated element " + qname);
        std::string piece;
        if (!Decode(s_.substr(i_, e - i_), piece)) return false;
        node.text += piece;
        i_ = e;
        continue;
      }
      if (Starts("</")) {
        i_ += 2;
        std::string close;
        if (!Name(close)) return false;
        Space();
        if (i_ >= s_.size() || s_[i_] != '>') return Err("bad end tag");
        ++i_;
        if (close != qname) return Err("end tag " + close + " does not match " + qname);
        return true;
      }
      if (Starts("<!--")) {
        const size_t e = s_.find("-->", i_ + 4);
        if (e == std::string::npos) return Err("unterminated comment");
        i_ = e + 3;
      } else if (Starts("<![CDATA[")) {
        const size_t e = s_.find("]]>", i_ + 9);
        if (e == std::string::npos) return Err("unterminated CDATA");
        node.text += s_.substr(i_ + 9, e - i_ - 9);
        i_ = e + 3;
      } else if (Starts("<?")) {
        const size_t e = s_.find("?>", i_ + 2);
        if (e == std::string::npos) return Err("unterminated processing instruction");
        i_ = e + 2;
      } else if (Starts("<!")) {
        return Err("declarations are not accepted");
      } else {
        Node kid;
        if (!Element(kid, depth + 1)) return false;
        node.kids.push_back(std::move(kid));
      }
    }
  }

  const std::string& s_;
  std::string* error_;
  size_t i_ = 0;
};

// ---------------------------------------------------------------------------------------------------- writing
std::string ViewpointFile(size_t k) { return k == 0 ? "viewpoint.bcfv" : "viewpoint-" + std::to_string(k + 1) + ".bcfv"; }
std::string SnapshotFile(size_t k, bool png) {
  return std::string(k == 0 ? "snapshot" : "snapshot-" + std::to_string(k + 1)) + (png ? ".png" : ".jpg");
}

void Elem(std::string& out, const std::string& indent, const char* tag, const std::string& value) {
  out += indent + "<" + tag + ">" + Escape(value) + "</" + tag + ">\n";
}

void Triple(std::string& out, const std::string& indent, const char* tag, const Vec3& v) {
  out += indent + "<" + tag + ">\n";
  Elem(out, indent + "  ", "X", Real(v.x));
  Elem(out, indent + "  ", "Y", Real(v.y));
  Elem(out, indent + "  ", "Z", Real(v.z));
  out += indent + "</" + tag + ">\n";
}

std::string MarkupXml(const Topic& t, const std::vector<std::pair<std::string, std::string>>& files) {
  std::string x = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
  x += "<Markup xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" xmlns:xsd=\"http://www.w3.org/2001/XMLSchema\">\n";
  x += "  <Topic Guid=\"" + Escape(t.guid) + "\"";
  if (!t.type.empty()) x += " TopicType=\"" + Escape(t.type) + "\"";
  if (!t.status.empty()) x += " TopicStatus=\"" + Escape(t.status) + "\"";
  x += ">\n";
  Elem(x, "    ", "Title", t.title);
  if (!t.priority.empty()) Elem(x, "    ", "Priority", t.priority);
  for (const std::string& l : t.labels) Elem(x, "    ", "Labels", l);
  Elem(x, "    ", "CreationDate", t.creation_date);
  Elem(x, "    ", "CreationAuthor", t.creation_author);
  if (!t.assigned_to.empty()) Elem(x, "    ", "AssignedTo", t.assigned_to);
  if (!t.description.empty()) Elem(x, "    ", "Description", t.description);
  x += "  </Topic>\n";
  for (const Comment& c : t.comments) {
    x += "  <Comment Guid=\"" + Escape(c.guid) + "\">\n";
    Elem(x, "    ", "Date", c.date);
    Elem(x, "    ", "Author", c.author);
    Elem(x, "    ", "Comment", c.text);
    if (!c.viewpoint_guid.empty()) x += "    <Viewpoint Guid=\"" + Escape(c.viewpoint_guid) + "\" />\n";
    x += "  </Comment>\n";
  }
  for (size_t k = 0; k < t.viewpoints.size(); ++k) {
    x += "  <Viewpoints Guid=\"" + Escape(t.viewpoints[k].guid) + "\">\n";
    Elem(x, "    ", "Viewpoint", files[k].first);
    if (!files[k].second.empty()) Elem(x, "    ", "Snapshot", files[k].second);
    x += "  </Viewpoints>\n";
  }
  x += "</Markup>\n";
  return x;
}

std::string VisualizationXml(const Viewpoint& v) {
  std::string x = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
  x += "<VisualizationInfo Guid=\"" + Escape(v.guid) + "\">\n";
  if (!v.selection.empty()) {
    x += "  <Components>\n    <Selection>\n";
    for (const std::string& g : v.selection) x += "      <Component IfcGuid=\"" + Escape(g) + "\" />\n";
    x += "    </Selection>\n  </Components>\n";
  }
  if (v.has_camera) {
    const Camera& c = v.camera;
    x += c.perspective ? "  <PerspectiveCamera>\n" : "  <OrthogonalCamera>\n";
    Triple(x, "    ", "CameraViewPoint", c.position);
    Triple(x, "    ", "CameraDirection", c.direction);
    Triple(x, "    ", "CameraUpVector", c.up);
    if (c.perspective) Elem(x, "    ", "FieldOfView", Real(c.field_of_view));
    else Elem(x, "    ", "ViewToWorldScale", Real(c.view_to_world_scale));
    x += c.perspective ? "  </PerspectiveCamera>\n" : "  </OrthogonalCamera>\n";
  }
  x += "</VisualizationInfo>\n";
  return x;
}

// ---------------------------------------------------------------------------------------------------- reading
bool ParseReal(const std::string& text, double& out) {
  size_t a = 0, b = text.size();
  while (a < b && (text[a] == ' ' || text[a] == '\t' || text[a] == '\r' || text[a] == '\n')) ++a;
  while (b > a && (text[b - 1] == ' ' || text[b - 1] == '\t' || text[b - 1] == '\r' || text[b - 1] == '\n')) --b;
  if (a == b) return false;
  const std::string t = text.substr(a, b - a);
  char* end = nullptr;
  const double v = std::strtod(t.c_str(), &end);
  if (end == t.c_str() || *end != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

bool ReadVec(const Node* n, Vec3& out) {
  if (!n) return false;
  const Node* x = n->Child("X");
  const Node* y = n->Child("Y");
  const Node* z = n->Child("Z");
  if (!x || !y || !z) return false;
  return ParseReal(x->text, out.x) && ParseReal(y->text, out.y) && ParseReal(z->text, out.z);
}

std::string Trimmed(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
  return s.substr(a, b - a);
}

bool ReadVisualization(const Node& root, Viewpoint& v, std::string* error) {
  if (root.name != "VisualizationInfo") return Fail(error, "viewpoint part is not a VisualizationInfo");
  if (const Node* comps = root.Child("Components")) {
    if (const Node* sel = comps->Child("Selection")) {
      for (const Node& k : sel->kids) {
        if (k.name == "Component" && !k.Attr("IfcGuid").empty()) v.selection.push_back(k.Attr("IfcGuid"));
      }
    }
  }
  const Node* cam = root.Child("PerspectiveCamera");
  const bool perspective = cam != nullptr;
  if (!cam) cam = root.Child("OrthogonalCamera");
  if (cam) {
    Camera c;
    c.perspective = perspective;
    if (!ReadVec(cam->Child("CameraViewPoint"), c.position) || !ReadVec(cam->Child("CameraDirection"), c.direction) || !ReadVec(cam->Child("CameraUpVector"), c.up)) {
      return Fail(error, "camera with a missing or non numeric point or vector");
    }
    const Node* extra = cam->Child(perspective ? "FieldOfView" : "ViewToWorldScale");
    double value = 0;
    if (!extra || !ParseReal(extra->text, value)) return Fail(error, "camera without a numeric FieldOfView or ViewToWorldScale");
    (perspective ? c.field_of_view : c.view_to_world_scale) = value;
    v.has_camera = true;
    v.camera = c;
  }
  return true;
}

}  // namespace

bool IsGuid(const std::string& s) {
  if (s.size() != 36) return false;
  for (size_t i = 0; i < 36; ++i) {
    if (i == 8 || i == 13 || i == 18 || i == 23) {
      if (s[i] != '-') return false;
    } else if (!IsHex(s[i])) {
      return false;
    }
  }
  return true;
}

bool IsDateTime(const std::string& s) {
  // YYYY-MM-DDThh:mm:ss
  if (s.size() < 19 || !AllDigits(s, 0, 4) || s[4] != '-' || !AllDigits(s, 5, 2) || s[7] != '-' || !AllDigits(s, 8, 2) || s[10] != 'T' || !AllDigits(s, 11, 2) || s[13] != ':' ||
      !AllDigits(s, 14, 2) || s[16] != ':' || !AllDigits(s, 17, 2)) {
    return false;
  }
  const int year = Num(s, 0, 4), month = Num(s, 5, 2), day = Num(s, 8, 2), hour = Num(s, 11, 2), minute = Num(s, 14, 2), second = Num(s, 17, 2);
  static const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month < 1 || month > 12 || day < 1) return false;
  const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  if (day > kDays[month - 1] + (month == 2 && leap ? 1 : 0)) return false;
  if (hour > 23 || minute > 59 || second > 59) return false;
  size_t p = 19;
  if (p < s.size() && s[p] == '.') {
    size_t q = p + 1;
    while (q < s.size() && s[q] >= '0' && s[q] <= '9') ++q;
    if (q == p + 1) return false;
    p = q;
  }
  if (p == s.size()) return true;
  if (s[p] == 'Z') return p + 1 == s.size();
  if ((s[p] == '+' || s[p] == '-') && p + 6 == s.size() && AllDigits(s, p + 1, 2) && s[p + 3] == ':' && AllDigits(s, p + 4, 2)) {
    const int zh = Num(s, p + 1, 2), zm = Num(s, p + 4, 2);
    return zh < 14 ? zm <= 59 : (zh == 14 && zm == 0);  // XML Schema: offsets from -14:00 to +14:00
  }
  return false;
}

bool Validate(const std::vector<Topic>& topics, std::string* error) {
  std::set<std::string> topicGuids;
  for (const Topic& t : topics) {
    const std::string who = "topic " + t.guid + ": ";
    if (!IsGuid(t.guid)) return Fail(error, "topic guid is not a GUID: " + t.guid);
    if (!topicGuids.insert(t.guid).second) return Fail(error, "repeated topic guid " + t.guid);
    if (t.title.empty()) return Fail(error, who + "no title");
    if (!IsDateTime(t.creation_date)) return Fail(error, who + "creation date is not a date and time");
    if (t.creation_author.empty()) return Fail(error, who + "no creation author");
    for (const std::string* s : {&t.type, &t.status, &t.title, &t.priority, &t.creation_author, &t.assigned_to, &t.description}) {
      if (!XmlTextOk(*s)) return Fail(error, who + "text with a control character");
    }
    for (const std::string& l : t.labels) {
      if (l.empty() || !XmlTextOk(l)) return Fail(error, who + "empty label or label with a control character");
    }
    std::set<std::string> vpGuids;
    for (const Viewpoint& v : t.viewpoints) {
      if (!IsGuid(v.guid)) return Fail(error, who + "viewpoint guid is not a GUID");
      if (!vpGuids.insert(v.guid).second) return Fail(error, who + "repeated viewpoint guid");
      if (v.has_camera && !CameraOk(v.camera)) return Fail(error, who + "camera is not valid");
      std::set<std::string> sel;
      for (const std::string& g : v.selection) {
        if (!IfcGuidIsValid(g)) return Fail(error, who + "selected component is not an IFC GlobalId: " + g);
        if (!sel.insert(g).second) return Fail(error, who + "component selected twice");
      }
      if (!v.snapshot.empty() && !IsImage(v.snapshot)) return Fail(error, who + "snapshot is neither PNG nor JPEG");
    }
    std::set<std::string> cGuids;
    for (const Comment& c : t.comments) {
      if (!IsGuid(c.guid)) return Fail(error, who + "comment guid is not a GUID");
      if (!cGuids.insert(c.guid).second) return Fail(error, who + "repeated comment guid");
      if (!IsDateTime(c.date)) return Fail(error, who + "comment date is not a date and time");
      if (c.author.empty() || !XmlTextOk(c.author) || !XmlTextOk(c.text)) return Fail(error, who + "comment without author or with a control character");
      if (!c.viewpoint_guid.empty() && vpGuids.count(c.viewpoint_guid) == 0) return Fail(error, who + "comment refers to a viewpoint the topic does not have");
    }
  }
  return true;
}

bool Save(const std::string& path, const std::vector<Topic>& topics, std::string* error) {
  if (!Validate(topics, error)) return false;
  std::vector<zip::Part> parts;
  parts.push_back({"bcf.version", "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Version VersionId=\"2.1\">\n  <DetailedVersion>2.1</DetailedVersion>\n</Version>\n"});
  for (const Topic& t : topics) {
    std::vector<std::pair<std::string, std::string>> files;
    std::vector<zip::Part> extra;
    for (size_t k = 0; k < t.viewpoints.size(); ++k) {
      const Viewpoint& v = t.viewpoints[k];
      std::string snap;
      extra.push_back({t.guid + "/" + ViewpointFile(k), VisualizationXml(v)});
      if (!v.snapshot.empty()) {
        bool png = true;
        IsImage(v.snapshot, &png);
        snap = SnapshotFile(k, png);
        extra.push_back({t.guid + "/" + snap, v.snapshot});
      }
      files.emplace_back(ViewpointFile(k), snap);
    }
    parts.push_back({t.guid + "/markup.bcf", MarkupXml(t, files)});
    for (zip::Part& p : extra) parts.push_back(std::move(p));
  }
  return zip::WriteArchive(path, parts, true, error);
}

bool Load(const std::string& path, std::vector<Topic>& topics, std::vector<std::string>* warnings, std::string* error) {
  std::vector<zip::Part> parts;
  if (!zip::ReadArchive(path, parts, error)) return false;
  std::map<std::string, const std::string*> by_name;
  for (const zip::Part& p : parts) by_name[p.name] = &p.data;
  const auto ver = by_name.find("bcf.version");
  if (ver == by_name.end()) return Fail(error, "no bcf.version part");
  Node vroot;
  if (!Parser(*ver->second, error).Parse(vroot)) return false;
  if (vroot.name != "Version" || (vroot.Attr("VersionId") != "2.1" && vroot.Attr("VersionId") != "2.0")) return Fail(error, "unsupported BCF version " + vroot.Attr("VersionId"));
  std::vector<Topic> out;
  for (const zip::Part& p : parts) {
    const size_t slash = p.name.find('/');
    if (slash == std::string::npos || slash + 1 + 10 != p.name.size() || p.name.compare(slash + 1, 10, "markup.bcf") != 0) continue;
    const std::string folder = p.name.substr(0, slash);
    Node markup;
    if (!Parser(p.data, error).Parse(markup)) return false;
    if (markup.name != "Markup") return Fail(error, folder + ": markup.bcf is not a Markup");
    const Node* topic = markup.Child("Topic");
    if (!topic) return Fail(error, folder + ": markup without a Topic");
    Topic t;
    t.guid = topic->Attr("Guid");
    if (t.guid.empty()) return Fail(error, folder + ": Topic without a Guid");
    t.type = topic->Attr("TopicType");
    t.status = topic->Attr("TopicStatus");
    auto text = [&](const char* n) { const Node* k = topic->Child(n); return k ? k->text : std::string(); };
    t.title = text("Title");
    t.priority = text("Priority");
    t.creation_date = text("CreationDate");
    t.creation_author = text("CreationAuthor");
    t.assigned_to = text("AssignedTo");
    t.description = text("Description");
    for (const Node& k : topic->kids) {
      if (k.name == "Labels") t.labels.push_back(k.text);
    }
    for (const Node& k : markup.kids) {
      if (k.name == "Comment") {
        Comment c;
        c.guid = k.Attr("Guid");
        if (const Node* d = k.Child("Date")) c.date = d->text;
        if (const Node* a = k.Child("Author")) c.author = a->text;
        if (const Node* x = k.Child("Comment")) c.text = x->text;
        if (const Node* vp = k.Child("Viewpoint")) c.viewpoint_guid = vp->Attr("Guid");
        t.comments.push_back(std::move(c));
      } else if (k.name == "Viewpoints") {
        Viewpoint v;
        v.guid = k.Attr("Guid");
        const Node* vf = k.Child("Viewpoint");
        const Node* sf = k.Child("Snapshot");
        const std::string vfile = vf ? Trimmed(vf->text) : std::string();
        const std::string sfile = sf ? Trimmed(sf->text) : std::string();
        if (!vfile.empty()) {
          const auto it = by_name.find(folder + "/" + vfile);
          if (it == by_name.end()) {
            if (warnings) warnings->push_back(folder + ": viewpoint file " + vfile + " is missing");
          } else {
            Node vroot2;
            if (!Parser(*it->second, error).Parse(vroot2) || !ReadVisualization(vroot2, v, error)) return false;
          }
        }
        if (!sfile.empty()) {
          const auto it = by_name.find(folder + "/" + sfile);
          if (it == by_name.end()) {
            if (warnings) warnings->push_back(folder + ": snapshot " + sfile + " is missing");
          } else {
            v.snapshot = *it->second;
          }
        }
        t.viewpoints.push_back(std::move(v));
      }
    }
    out.push_back(std::move(t));
  }
  topics = std::move(out);
  return true;
}

OpenedViewpoint OpenViewpoint(const Topic& topic, size_t viewpoint_index, const std::map<std::string, int>& element_by_guid) {
  OpenedViewpoint r;
  if (viewpoint_index >= topic.viewpoints.size()) {
    r.error = "the issue has no viewpoint " + std::to_string(viewpoint_index);
    return r;
  }
  const Viewpoint& v = topic.viewpoints[viewpoint_index];
  r.has_camera = v.has_camera;
  r.camera = v.camera;
  std::set<std::string> seen;
  for (const std::string& g : v.selection) {
    if (!seen.insert(g).second) continue;
    const auto it = element_by_guid.find(g);
    if (it == element_by_guid.end()) r.missing.push_back(g);
    else r.elements.push_back(it->second);
  }
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel::bcf
