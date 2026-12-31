#pragma once

// Derived-quantity schedules of a building model (header only, namespace dino8::kernel::censusseventytwo).
// Each builder takes the elements of one kind, checks them, and returns a Table: a header row, one row per element in ascending id order, and
// total rows. Lengths, areas and volumes are closed-form (products, the polygon area from the cross products of the vertices, the Euclidean
// length). Tables are written as comma-separated text (RFC 4180 style), XML and HTML, and comma-separated text is read back.

#include <cmath>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/censusseventytwo_bimdoc.h"

namespace dino8::kernel::censusseventytwo {

struct Table {
  std::string name;
  std::vector<std::string> head;
  std::vector<std::vector<std::string>> rows;
  std::vector<std::vector<std::string>> totals;
};

constexpr double kPi = 3.14159265358979323846;

inline std::string Num(double v) { return ms::RealText(v == 0 ? 0.0 : v); }

// above 0 and at most 1000000
inline bool Dim(double v) { return std::isfinite(v) && v > 0 && v <= 1000000.0; }

// Checks the ids (clean, none twice) and returns the order that sorts them ascending by bytes.
inline bool OrderById(const std::vector<std::string>& ids, std::vector<size_t>& order, std::vector<std::string>& clean, std::string& msg) {
  std::vector<std::string> names;
  for (const std::string& id : ids) {
    std::string c;
    if (!CleanName(id, "schedule", c, msg)) return false;
    for (const std::string& e : names)
      if (SameName(e) == SameName(c)) { msg = "schedule: the id " + c + " is used twice"; return false; }
    names.push_back(c);
  }
  std::vector<size_t> idx;
  for (size_t i = 0; i < names.size(); ++i) idx.push_back(i);
  std::stable_sort(idx.begin(), idx.end(), [&](size_t a, size_t b) { return names[a] < names[b]; });
  order = idx;
  clean = names;
  return true;
}

struct WallIn {
  std::string id;
  double length = 0, height = 0, thickness = 0;
  std::vector<double> openings;  // areas of the openings in this wall
};

inline bool WallSchedule(const std::vector<WallIn>& in, Table& out, std::string& msg) {
  std::vector<std::string> ids, clean;
  for (const WallIn& w : in) ids.push_back(w.id);
  std::vector<size_t> order;
  if (!OrderById(ids, order, clean, msg)) return false;
  Table t;
  t.name = "Wall Schedule";
  t.head = {"id", "length", "height", "thickness", "gross_area", "opening_area", "net_area", "volume"};
  double sl = 0, sg = 0, so = 0, sn = 0, sv = 0;
  for (size_t k : order) {
    const WallIn& w = in[k];
    if (!Dim(w.length) || !Dim(w.height) || !Dim(w.thickness)) { msg = "walls: " + clean[k] + " needs a length, height and thickness above 0"; return false; }
    const double gross = w.length * w.height;
    double open = 0;
    for (double a : w.openings) {
      if (!(std::isfinite(a) && a >= 0)) { msg = "walls: an opening area of " + clean[k] + " is not 0 or more"; return false; }
      open += a;
    }
    if (open > gross) { msg = "walls: the openings of " + clean[k] + " are larger than its face"; return false; }
    const double net = gross - open;
    const double vol = net * w.thickness;
    t.rows.push_back({clean[k], Num(w.length), Num(w.height), Num(w.thickness), Num(gross), Num(open), Num(net), Num(vol)});
    sl += w.length; sg += gross; so += open; sn += net; sv += vol;
  }
  t.totals.push_back({"TOTAL", Num(sl), "", "", Num(sg), Num(so), Num(sn), Num(sv)});
  out = t;
  return true;
}

struct OpeningIn {
  std::string id, type;  // type: door or window
  double width = 0, height = 0;
  int count = 1;
};

inline bool OpeningSchedule(const std::vector<OpeningIn>& in, Table& out, std::string& msg) {
  std::vector<std::string> ids, clean;
  for (const OpeningIn& o : in) ids.push_back(o.id);
  std::vector<size_t> order;
  if (!OrderById(ids, order, clean, msg)) return false;
  Table t;
  t.name = "Door and Window Schedule";
  t.head = {"id", "type", "width", "height", "count", "area"};
  double cnt[2] = {0, 0}, area[2] = {0, 0};
  for (size_t k : order) {
    const OpeningIn& o = in[k];
    const std::string ty = ms::Lower(ms::TrimBlanks(o.type));
    if (ty != "door" && ty != "window") { msg = "openings: the type of " + clean[k] + " is neither door nor window"; return false; }
    if (!Dim(o.width) || !Dim(o.height)) { msg = "openings: " + clean[k] + " needs a width and height above 0"; return false; }
    if (o.count < 1 || o.count > 999) { msg = "openings: the count of " + clean[k] + " is not from 1 to 999"; return false; }
    const double a = static_cast<double>(o.count) * o.width * o.height;
    t.rows.push_back({clean[k], ty, Num(o.width), Num(o.height), std::to_string(o.count), Num(a)});
    const int slot = ty == "door" ? 0 : 1;
    cnt[slot] += o.count;
    area[slot] += a;
  }
  t.totals.push_back({"TOTAL", "door", "", "", Num(cnt[0]), Num(area[0])});
  t.totals.push_back({"TOTAL", "window", "", "", Num(cnt[1]), Num(area[1])});
  out = t;
  return true;
}

typedef std::vector<std::pair<double, double>> Polygon;

// Area (from the cross products of the vertices taken from the first one; the polygon must be simple) and perimeter; refuses fewer than 3 or more
// than 200 vertices, a coordinate that is not within 1000000, or an area of 0.
inline bool PolygonMeasures(const Polygon& p, const std::string& who, double& area, double& perimeter, std::string& msg) {
  if (p.size() < 3 || p.size() > 200) { msg = who + ": a polygon has 3 to 200 vertices"; return false; }
  for (const auto& v : p)
    if (!FiniteWithin(v.first, 1000000.0) || !FiniteWithin(v.second, 1000000.0)) { msg = who + ": a vertex is not a number within 1000000"; return false; }
  double twice = 0, per = 0;
  for (size_t i = 0; i < p.size(); ++i) {
    const auto& a = p[i];
    const auto& b = p[(i + 1) % p.size()];
    twice += a.first * b.second - b.first * a.second;
    per += std::sqrt((b.first - a.first) * (b.first - a.first) + (b.second - a.second) * (b.second - a.second));
  }
  if (twice == 0) { msg = who + ": the polygon has no area"; return false; }
  area = std::fabs(twice) / 2;
  perimeter = per;
  return true;
}

struct AreaIn {
  std::string id;
  Polygon outline;
  double depth = 0;  // zone: height; slab: thickness
};

inline bool PolygonSchedule(const std::vector<AreaIn>& in, bool slab, Table& out, std::string& msg) {
  const char* who = slab ? "slabs" : "zones";
  std::vector<std::string> ids, clean;
  for (const AreaIn& z : in) ids.push_back(z.id);
  std::vector<size_t> order;
  if (!OrderById(ids, order, clean, msg)) return false;
  Table t;
  t.name = slab ? "Slab Schedule" : "Zone Schedule";
  t.head = {"id", "area", "perimeter", slab ? "thickness" : "height", "volume"};
  double sa = 0, sp = 0, sv = 0;
  for (size_t k : order) {
    const AreaIn& z = in[k];
    double a = 0, p = 0;
    if (!PolygonMeasures(z.outline, std::string(who) + " " + clean[k], a, p, msg)) return false;
    if (!Dim(z.depth)) { msg = std::string(who) + ": " + clean[k] + " needs a " + (slab ? "thickness" : "height") + " above 0"; return false; }
    const double v = a * z.depth;
    t.rows.push_back({clean[k], Num(a), Num(p), Num(z.depth), Num(v)});
    sa += a; sp += p; sv += v;
  }
  t.totals.push_back({"TOTAL", Num(sa), Num(sp), "", Num(sv)});
  out = t;
  return true;
}

struct ColumnIn {
  std::string id, shape;  // rect: a = width, b = depth; round: a = diameter, b must be 0
  double a = 0, b = 0, height = 0;
};

inline bool ColumnSchedule(const std::vector<ColumnIn>& in, Table& out, std::string& msg) {
  std::vector<std::string> ids, clean;
  for (const ColumnIn& c : in) ids.push_back(c.id);
  std::vector<size_t> order;
  if (!OrderById(ids, order, clean, msg)) return false;
  Table t;
  t.name = "Column Schedule";
  t.head = {"id", "shape", "section_area", "height", "volume"};
  double sv = 0;
  for (size_t k : order) {
    const ColumnIn& c = in[k];
    const std::string sh = ms::Lower(ms::TrimBlanks(c.shape));
    double sec = 0;
    if (sh == "rect") {
      if (!Dim(c.a) || !Dim(c.b)) { msg = "columns: " + clean[k] + " needs a width and depth above 0"; return false; }
      sec = c.a * c.b;
    } else if (sh == "round") {
      if (!Dim(c.a) || c.b != 0) { msg = "columns: " + clean[k] + " needs a diameter above 0 and no second size"; return false; }
      sec = kPi * c.a * c.a / 4;
    } else {
      msg = "columns: the shape of " + clean[k] + " is neither rect nor round";
      return false;
    }
    if (!Dim(c.height)) { msg = "columns: " + clean[k] + " needs a height above 0"; return false; }
    const double v = sec * c.height;
    t.rows.push_back({clean[k], sh, Num(sec), Num(c.height), Num(v)});
    sv += v;
  }
  t.totals.push_back({"TOTAL", "", "", "", Num(sv)});
  out = t;
  return true;
}

struct BeamIn {
  std::string id;
  double x1 = 0, y1 = 0, z1 = 0, x2 = 0, y2 = 0, z2 = 0, width = 0, depth = 0;
};

inline bool BeamSchedule(const std::vector<BeamIn>& in, Table& out, std::string& msg) {
  std::vector<std::string> ids, clean;
  for (const BeamIn& b : in) ids.push_back(b.id);
  std::vector<size_t> order;
  if (!OrderById(ids, order, clean, msg)) return false;
  Table t;
  t.name = "Beam Schedule";
  t.head = {"id", "length", "width", "depth", "volume"};
  double sl = 0, sv = 0;
  for (size_t k : order) {
    const BeamIn& b = in[k];
    const double c[6] = {b.x1, b.y1, b.z1, b.x2, b.y2, b.z2};
    for (double v : c)
      if (!FiniteWithin(v, 1000000.0)) { msg = "beams: an end point of " + clean[k] + " is not a number within 1000000"; return false; }
    if (!Dim(b.width) || !Dim(b.depth)) { msg = "beams: " + clean[k] + " needs a width and depth above 0"; return false; }
    const double len = std::sqrt((b.x2 - b.x1) * (b.x2 - b.x1) + (b.y2 - b.y1) * (b.y2 - b.y1) + (b.z2 - b.z1) * (b.z2 - b.z1));
    if (!(len > 0)) { msg = "beams: " + clean[k] + " has no length"; return false; }
    const double v = len * b.width * b.depth;
    t.rows.push_back({clean[k], Num(len), Num(b.width), Num(b.depth), Num(v)});
    sl += len; sv += v;
  }
  t.totals.push_back({"TOTAL", Num(sl), "", "", Num(sv)});
  out = t;
  return true;
}

// ------------------------------------------------------------------------------------------------------------------- exchange

inline std::string CsvField(const std::string& f) {
  bool quote = false;
  for (char c : f)
    if (c == ',' || c == '"' || c == '\r' || c == '\n') quote = true;
  if (!quote) return f;
  std::string out = "\"";
  for (char c : f) {
    if (c == '"') out += '"';
    out += c;
  }
  return out + "\"";
}

inline void CsvRecord(const std::vector<std::string>& r, std::string& out) {
  for (size_t i = 0; i < r.size(); ++i) out += (i ? "," : "") + CsvField(r[i]);
  out += "\r\n";
}

// header, rows, then the total rows; fields with a comma, quote or line break are quoted with quotes doubled; every record ends in CR LF
inline std::string ToCsv(const Table& t) {
  std::string out;
  CsvRecord(t.head, out);
  for (const auto& r : t.rows) CsvRecord(r, out);
  for (const auto& r : t.totals) CsvRecord(r, out);
  return out;
}

inline std::string Escape(const std::string& s, const char* apos) {
  std::string out;
  for (char c : s) {
    if (c == '&') out += "&amp;";
    else if (c == '<') out += "&lt;";
    else if (c == '>') out += "&gt;";
    else if (c == '"') out += "&quot;";
    else if (c == '\'') out += apos;
    else out += c;
  }
  return out;
}

// <schedule name=".."> with one <row kind="data"> or <row kind="total"> per row, each with a <cell column=".."> per column
inline std::string ToXml(const Table& t) {
  std::string out = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<schedule name=\"" + Escape(t.name, "&apos;") + "\">\n";
  for (int pass = 0; pass < 2; ++pass) {
    for (const auto& r : pass ? t.totals : t.rows) {
      out += std::string("  <row kind=\"") + (pass ? "total" : "data") + "\">\n";
      for (size_t i = 0; i < r.size() && i < t.head.size(); ++i)
        out += "    <cell column=\"" + Escape(t.head[i], "&apos;") + "\">" + Escape(r[i], "&apos;") + "</cell>\n";
      out += "  </row>\n";
    }
  }
  return out + "</schedule>\n";
}

inline std::string ToHtml(const Table& t) {
  std::string out = "<!DOCTYPE html>\n<html>\n<head><meta charset=\"utf-8\"><title>" + Escape(t.name, "&#x27;") + "</title></head>\n<body>\n<table>\n<thead><tr>";
  for (const std::string& h : t.head) out += "<th>" + Escape(h, "&#x27;") + "</th>";
  out += "</tr></thead>\n<tbody>\n";
  for (const auto& r : t.rows) {
    out += "<tr>";
    for (const std::string& c : r) out += "<td>" + Escape(c, "&#x27;") + "</td>";
    out += "</tr>\n";
  }
  out += "</tbody>\n";
  if (!t.totals.empty()) {
    out += "<tfoot>\n";
    for (const auto& r : t.totals) {
      out += "<tr>";
      for (const std::string& c : r) out += "<td>" + Escape(c, "&#x27;") + "</td>";
      out += "</tr>\n";
    }
    out += "</tfoot>\n";
  }
  return out + "</table>\n</body>\n</html>\n";
}

// Reads comma-separated text (records end in CR LF or LF, the last may lack one, blank lines are skipped, quoted fields may hold commas, quotes
// doubled and line breaks). The first record is the header; every record needs as many fields as the header. The table's name is "Imported".
inline bool ImportCsv(const std::string& text, Table& out, std::string& msg) {
  std::vector<std::vector<std::string>> recs;
  std::vector<std::string> cur;
  std::string field;
  bool in_quote = false, after_quote = false, any = false;
  size_t line = 1;
  for (size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (in_quote) {
      if (c == '"') {
        if (i + 1 < text.size() && text[i + 1] == '"') { field += '"'; ++i; }
        else { in_quote = false; after_quote = true; }
      } else {
        if (c == '\n') ++line;
        field += c;
      }
      continue;
    }
    if (c == '"' && field.empty() && !after_quote) { in_quote = true; any = true; continue; }
    if (c == ',' || c == '\n' || (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n')) {
      if (c == '\r') ++i;
      cur.push_back(field);
      field.clear();
      after_quote = false;
      if (c != ',') {
        if (!(cur.size() == 1 && cur[0].empty() && !any)) recs.push_back(cur);
        cur.clear();
        any = false;
        ++line;
      }
      continue;
    }
    if (after_quote) { msg = "csv: text after a closing quote in line " + std::to_string(line); return false; }
    field += c;
  }
  if (in_quote) { msg = "csv: a quoted field is not closed"; return false; }
  if (!cur.empty() || !field.empty() || any) {
    cur.push_back(field);
    recs.push_back(cur);
  }
  if (recs.empty()) { msg = "csv: the text holds no header"; return false; }
  for (size_t i = 1; i < recs.size(); ++i)
    if (recs[i].size() != recs[0].size()) { msg = "csv: record " + std::to_string(i + 1) + " has " + std::to_string(recs[i].size()) + " fields, the header has " + std::to_string(recs[0].size()); return false; }
  Table t;
  t.name = "Imported";
  t.head = recs[0];
  t.rows.assign(recs.begin() + 1, recs.end());
  out = t;
  return true;
}

}  // namespace dino8::kernel::censusseventytwo
