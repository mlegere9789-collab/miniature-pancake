// SQ12 interop squad: IGES 5.3 ASCII export and import of one curve (NurbsCurve::SaveIges, NurbsCurve::LoadIges), the Rational B-Spline Curve entity (type 126).
//
// Row D8-RHINO-CENSUS-0339 (IGES neutral CAD format, one curve) -> Sq12InteropIgesWriteDecoded, Sq12InteropIgesUnitsAndRead
//
// ORACLE. IGES 5.3 (ANSI/US PRO/IPO-100, ASME Y14.26M): a file of 80-column card images, the section letter in column 73 (S start, G global, D directory entry, P parameter
// data, T terminate) and the sequence number of the line within its section in columns 74-80. Global section: the parameter and record delimiters first as Hollerith
// strings "1H," and "1H;", then 24 further parameters (3 product id, 4 file name, 5 system id, 6 preprocessor version, 7 integer bits, 8 and 9 single precision
// magnitude and digits, 10 and 11 double precision magnitude and digits, 12 receiver id, 13 model space scale, 14 units flag, 15 units name, 16 and 17 line weight
// data, 18 date, 19 minimum resolution, 20 maximum coordinate, 21 author, 22 organisation, 23 version number (11 = IGES 5.3), 24 drafting standard, 25 model date, 26
// subset text); a Hollerith string is nHtext with n characters after the H whatever they are. Units flag: 1 inch, 2 millimetre, 3 the unit named in 15 (YARD), 4 foot, 5
// mile, 6 metre, 7 kilometre, 8 mil, 9 micron, 10 centimetre, 11 microinch. Directory entry: two lines of nine 8-column fields each: line 1 entity type, parameter data
// pointer (the sequence number of the first P line), structure, line font, level, view, transformation matrix, label display, status number; line 2 entity type, line weight,
// colour, parameter line count, form number, two reserved, label, subscript. Parameter data: free format, the entity type first, then fields separated by the parameter
// delimiter and ended by the record delimiter, in columns 1-64 of each P line with the directory entry number of the entity right justified in columns 65-72 (the DE line
// number of its first line). Terminate: S, G, D, P counts as letter + 7 digits in columns 1-32 and T0000001. Entity 126 parameters: 126, K (upper index of the control
// points = count - 1), M (degree), PROP1 (1 planar), PROP2 (1 closed), PROP3 (1 polynomial, 0 rational), PROP4 (1 periodic), the knots T(0..K+M+1), the weights W(0..K),
// the control points x y z (K + 1 triples), the parameter range V(0), V(1) and the unit normal XN YN ZN (0 0 0 when not planar). A real may be written with D in place of
// E; a record may continue over several P lines. The curve is the NURBS C(t) = sum N(i,M)(t) W(i) P(i) / sum N(i,M)(t) W(i); the test evaluates it with its own de Boor
// recursion on the decoded numbers. Writer files are decoded by the section scanner in this file; ImageIO-style loaders are not involved; foreign files are built here.
//
// Clauses of Sq12InteropIgesWriteDecoded (a cubic Bezier in 3D, a rational quarter circle, a closed square polyline, a line with awkward coordinates):
//  w1 every line is exactly 80 columns, the section letters and sequence numbers are right (S 1, G 1-n, D 1-2, P 1-m, T 1), the terminate counts are those of the file and
//     columns 33-72 of the T line are blank;
//  w2 Global: delimiters "1H," and "1H;", 26 parameters in all, units flag 2 and name "2HMM", 32 38 6 308 15 for the number representation, version 11, the file name field a
//     Hollerith string of the path;
//  w3 Directory: type 126 on both lines, parameter pointer 1, DE line 2 holds the number of P lines;
//  w4 each P line has the DE pointer 1 in columns 65-72; the record is 126, K, M, PROP1..PROP4 (planar, closed, polynomial = 1 only without weights, periodic 0), knots in the full
//     clamped form (K + M + 2 values), the weights, the control points, V0, V1 and the normal, with exactly that many fields, equal to the numbers of the curve;
//  w5 the weights of the quarter circle are 1, sqrt(2)/2, 1 and the normal is (0, 0, +-1); evaluating the decoded record with de Boor gives points of radius 1 within 1e-9 at five
//     parameters and the exact mid point (sqrt(2)/2, sqrt(2)/2);
//  w6 coordinates are written with 15 significant digits: a line with coordinates 123456.789012345, -0.000123456789, 1e-7 reads back within 1e-14 relative;
//  w7 the same curve gives the same bytes but for the date fields, and the written file loads back as a curve with the same control points and knots.
//  w6b magnitudes below 1e-13 are written as zero while 1e-13 and larger are kept; every real has a decimal point or an exponent (w4); the loaded curve is three dimensional and rational exactly when the file has non-unit weights;
// Clauses of Sq12InteropIgesUnitsAndRead (also: a Global section whose first two fields are omitted uses the default delimiters, unit names are read with blanks on both sides, a units flag of blanks counts as missing): SaveIges with each of the nine units writes its flag and name (IN 1, MM 2, YARD 3, FT 4, MI 5, M 6, KM 7, MICRON 9, CM 10) and the file
// loads in millimetres as the coordinates times 25.4, 1, 914.4, 304.8, 1609344, 1000, 1e6, 0.001, 10 with the declared unit reported; a unit without a flag (none, nanometres)
// is refused; the default is millimetres; a target of none leaves the numbers; flags 0, 8, 11, 12, flag 3 with another name, and a missing flag are refused when converting
// (with a message) and accepted with target none; foreign files: Hollerith strings with delimiters inside, D exponents, integers where reals go, spaces, CRLF, a record over
// several P lines, a line entity (110) before the curve is skipped; refusals: no directory entry, no type 126, K or M out of range or the record shorter than K and M need,
// an empty and a missing file.
// ============================================================================================================================================
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/curve.h"
#include "dino8/kernel/units.h"
#include "sq8_interop_helpers.h"
#include "test_registry.h"

namespace {

using dino8::kernel::NurbsCurve;
using dino8::kernel::Result;
using dino8::kernel::UnitSystem;
using sq8i::TempPath;

NurbsCurve MakeCurve(int degree, const std::vector<std::array<double, 3>>& cvs, const std::vector<double>& weights, const std::vector<double>& on_knots) {
  ON_NurbsCurve c;
  const bool rational = !weights.empty();
  c.Create(3, rational, degree + 1, static_cast<int>(cvs.size()));
  for (int i = 0; i < c.KnotCount(); ++i) c.SetKnot(i, on_knots[static_cast<size_t>(i)]);
  for (size_t i = 0; i < cvs.size(); ++i) {
    const double w = rational ? weights[i] : 1.0;
    if (rational) c.SetCV(static_cast<int>(i), ON_4dPoint(cvs[i][0] * w, cvs[i][1] * w, cvs[i][2] * w, w));
    else c.SetCV(static_cast<int>(i), ON_3dPoint(cvs[i][0], cvs[i][1], cvs[i][2]));
  }
  NurbsCurve out;
  out.raw() = c;
  return out;
}

// ---- the IGES file scanner of this test -----------------------------------------------------------------------------------------------
struct Iges {
  bool ok = false;
  std::vector<std::string> lines;                 // as read, without the line end
  std::vector<std::string> S, G, D, P, T;         // columns 1-72 of each line
  std::vector<std::string> Praw;                  // the whole P lines
};

Iges Scan(const std::string& text) {
  Iges f;
  f.ok = true;
  std::string cur;
  for (char c : text) {
    if (c == '\n') { f.lines.push_back(cur); cur.clear(); }
    else if (c != '\r') cur.push_back(c);
  }
  if (!cur.empty()) f.lines.push_back(cur);
  char last_section = 'S';
  std::map<char, int> seq;
  for (const std::string& l : f.lines) {
    if (l.size() != 80) { f.ok = false; continue; }
    const char s = l[72];
    const int n = std::atoi(l.substr(73, 7).c_str());
    if (!(s == 'S' || s == 'G' || s == 'D' || s == 'P' || s == 'T')) { f.ok = false; continue; }
    if (n != ++seq[s]) f.ok = false;
    last_section = s;
    const std::string body = l.substr(0, 72);
    if (s == 'S') f.S.push_back(body);
    if (s == 'G') f.G.push_back(body);
    if (s == 'D') f.D.push_back(body);
    if (s == 'P') { f.P.push_back(l.substr(0, 64)); f.Praw.push_back(l); }
    if (s == 'T') f.T.push_back(body);
  }
  if (last_section != 'T') f.ok = false;
  return f;
}

// Free format fields: split at the delimiters, a Hollerith nHtext field takes n characters whatever they are.
std::vector<std::string> Fields(const std::string& text, char pd, char rd) {
  std::vector<std::string> out;
  size_t i = 0;
  while (i <= text.size()) {
    while (i < text.size() && text[i] == ' ') ++i;
    size_t j = i;
    size_t k = j;
    while (k < text.size() && std::isdigit(static_cast<unsigned char>(text[k]))) ++k;
    if (k > j && k < text.size() && text[k] == 'H') {
      const size_t n = static_cast<size_t>(std::atol(text.substr(j, k - j).c_str()));
      j = k + 1 + n;
      out.push_back(text.substr(i, j - i));
      if (j >= text.size()) break;
      if (text[j] == rd) break;
      i = j + 1;
      continue;
    }
    while (j < text.size() && text[j] != pd && text[j] != rd) ++j;
    std::string t = text.substr(i, j - i);
    while (!t.empty() && t.back() == ' ') t.pop_back();
    out.push_back(t);
    if (j >= text.size() || text[j] == rd) break;
    i = j + 1;
  }
  return out;
}

double Num(const std::string& s) {
  std::string t = s;
  for (char& c : t) if (c == 'D' || c == 'd') c = 'E';
  return std::strtod(t.c_str(), nullptr);
}

std::string Join(const std::vector<std::string>& v) {
  std::string s;
  for (const std::string& x : v) s += x;
  return s;
}

// de Boor on homogeneous control points: the rational curve at t.
std::array<double, 3> Eval(int degree, const std::vector<double>& knots, const std::vector<double>& w, const std::vector<std::array<double, 3>>& p, double t) {
  const int n = static_cast<int>(p.size());
  int span = degree;
  while (span < n - 1 && t >= knots[static_cast<size_t>(span + 1)]) ++span;
  std::vector<std::array<double, 4>> d(static_cast<size_t>(degree + 1));
  for (int j = 0; j <= degree; ++j) {
    const size_t i = static_cast<size_t>(span - degree + j);
    d[static_cast<size_t>(j)] = {p[i][0] * w[i], p[i][1] * w[i], p[i][2] * w[i], w[i]};
  }
  for (int r = 1; r <= degree; ++r)
    for (int j = degree; j >= r; --j) {
      const double lo = knots[static_cast<size_t>(span - degree + j)], hi = knots[static_cast<size_t>(span + 1 + j - r)];
      const double a = hi == lo ? 0.0 : (t - lo) / (hi - lo);
      for (int k = 0; k < 4; ++k) d[static_cast<size_t>(j)][static_cast<size_t>(k)] = (1 - a) * d[static_cast<size_t>(j - 1)][static_cast<size_t>(k)] + a * d[static_cast<size_t>(j)][static_cast<size_t>(k)];
    }
  const auto& h = d[static_cast<size_t>(degree)];
  return {h[0] / h[3], h[1] / h[3], h[2] / h[3]};
}

struct Rec {
  bool ok = false;
  int K = 0, M = 0, planar = -1, closed = -1, poly = -1, periodic = -1;
  std::vector<double> knots, weights;
  std::vector<std::array<double, 3>> pts;
  double v0 = 0, v1 = 0, nx = 0, ny = 0, nz = 0;
  size_t fields = 0;
};

Rec Decode(const Iges& f) {
  Rec r;
  const std::vector<std::string> t = Fields(Join(f.P), ',', ';');
  r.fields = t.size();
  if (t.size() < 7 || t[0] != "126") return r;
  r.K = std::atoi(t[1].c_str());
  r.M = std::atoi(t[2].c_str());
  r.planar = std::atoi(t[3].c_str());
  r.closed = std::atoi(t[4].c_str());
  r.poly = std::atoi(t[5].c_str());
  r.periodic = std::atoi(t[6].c_str());
  const size_t nk = static_cast<size_t>(r.K + r.M + 2), n = static_cast<size_t>(r.K + 1);
  if (t.size() != 7 + nk + n + 3 * n + 2 + 3) return r;
  size_t i = 7;
  for (size_t k = 0; k < nk; ++k) r.knots.push_back(Num(t[i++]));
  for (size_t k = 0; k < n; ++k) r.weights.push_back(Num(t[i++]));
  for (size_t k = 0; k < n; ++k) { const double x = Num(t[i]), y = Num(t[i + 1]), z = Num(t[i + 2]); r.pts.push_back({x, y, z}); i += 3; }
  r.v0 = Num(t[i++]); r.v1 = Num(t[i++]);
  r.nx = Num(t[i++]); r.ny = Num(t[i++]); r.nz = Num(t[i++]);
  r.ok = true;
  return r;
}

std::string Written(const NurbsCurve& c, Result& r, UnitSystem u = UnitSystem::Millimeters, bool with_units = false) {
  const std::string path = TempPath("sq12_iges_out.igs");
  r = with_units ? c.SaveIges(path, u) : c.SaveIges(path);
  const std::string t = sq8i::ReadFileBytes(path);
  std::remove(path.c_str());
  return t;
}

bool NearAbs(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
bool NearRel(double a, double b, double tol) { return std::fabs(a - b) <= tol * std::max(1.0, std::fabs(b)); }

// ---- building foreign files ------------------------------------------------------------------------------------------------------------
std::string Card(const std::string& body, char sect, int n) {
  char buf[128];
  std::snprintf(buf, sizeof buf, "%-72s%c%7d", body.c_str(), sect, n);
  return buf;
}

// One G record text (fields joined by commas, ended by ;) in lines of 72 columns.
std::vector<std::string> Wrap(const std::string& text, size_t width) {
  std::vector<std::string> out;
  for (size_t i = 0; i < text.size(); i += width) out.push_back(text.substr(i, width));
  if (out.empty()) out.push_back("");
  return out;
}

struct Ent {
  int type;
  std::string record;  // parameter data text including the type and the ; (columns 1-64 per line, wrapped here)
};

std::string MakeIges(const std::vector<std::string>& gfields, const std::vector<Ent>& ents, const char* eol = "\n", size_t pwidth = 64) {
  std::string out;
  out += Card("test file", 'S', 1) + eol;
  std::string g;
  for (size_t i = 0; i < gfields.size(); ++i) g += gfields[i] + (i + 1 < gfields.size() ? "," : ";");
  const std::vector<std::string> gl = Wrap(g, 72);
  for (size_t i = 0; i < gl.size(); ++i) out += Card(gl[i], 'G', static_cast<int>(i) + 1) + eol;
  std::vector<std::vector<std::string>> pl;
  int pnext = 1;
  std::vector<int> pptr;
  for (const Ent& e : ents) { pl.push_back(Wrap(e.record, pwidth)); pptr.push_back(pnext); pnext += static_cast<int>(pl.back().size()); }
  int dseq = 0;
  for (size_t k = 0; k < ents.size(); ++k) {
    char d1[128], d2[128];
    std::snprintf(d1, sizeof d1, "%8d%8d%8d%8d%8d%8d%8d%8d%8sD%7d", ents[k].type, pptr[k], 0, 0, 0, 0, 0, 0, "00000000", ++dseq);
    std::snprintf(d2, sizeof d2, "%8d%8d%8d%8d%8d%8s%8s%-8s%8dD%7d", ents[k].type, 0, 0, static_cast<int>(pl[k].size()), 0, "", "", "", 0, ++dseq);
    out += std::string(d1) + eol + d2 + eol;
  }
  int pseq = 0;
  for (size_t k = 0; k < ents.size(); ++k)
    for (const std::string& l : pl[k]) {
      char b[128];
      std::snprintf(b, sizeof b, "%-64s%8dP%7d", l.c_str(), static_cast<int>(2 * k + 1), ++pseq);
      out += std::string(b) + eol;
    }
  char t[128];
  std::snprintf(t, sizeof t, "S%7dG%7dD%7dP%7d%40sT%7d", 1, static_cast<int>(gl.size()), dseq, pseq, "", 1);
  out += std::string(t) + eol;
  return out;
}

std::vector<std::string> GFields(const std::string& flag, const std::string& name) {
  return {"1H,", "1H;", "4Hprod", "4Hfile", "3Hsys", "3Hpre", "32", "38", "6", "308", "15", "4Hrecv", "1.0", flag, name, "1", "0.01", "13H20260101.0000", "1.E-6", "1.E6", "3Hme!", "3Horg", "11", "0", "13H20260101.0000"};
}

// A degree 3 Bezier record (K = 3): (0,0,0) (1,2,0) (3,2,1) (4,0,1)
std::string BezierRecord(const std::string& pts_text = "0.,0.,0.,1.,2.,0.,3.,2.,1.,4.,0.,1.,") {
  return "126,3,3,0,0,1,0,0.,0.,0.,0.,1.,1.,1.,1.,1.,1.,1.,1.," + pts_text + "0.,1.,0.,0.,0.;";
}

bool LoadIn(const std::string& text, NurbsCurve& c, UnitSystem target, UnitSystem* fu = nullptr, std::string* err = nullptr) {
  const std::string path = TempPath("sq12_iges_in.igs");
  sq8i::WriteFileBytes(path, text);
  const Result r = NurbsCurve::LoadIges(path, c, target, fu, err);
  std::remove(path.c_str());
  return r == Result::Ok;
}

}  // namespace

D8_EXTRA_TEST(Sq12InteropIgesWriteDecoded) {
  const double r2 = std::sqrt(2.0) / 2.0;
  struct C {
    const char* name;
    NurbsCurve curve;
    int K, M, planar, closed, poly;
    std::vector<double> knots, weights;
    std::vector<std::array<double, 3>> pts;
  };
  std::vector<C> cs;
  cs.push_back({"cubic Bezier", MakeCurve(3, {{0, 0, 0}, {1, 2, 0}, {3, 2, 1}, {4, 0, 1}}, {}, {0, 0, 0, 1, 1, 1}), 3, 3, 0, 0, 1, {0, 0, 0, 0, 1, 1, 1, 1}, {1, 1, 1, 1}, {{0, 0, 0}, {1, 2, 0}, {3, 2, 1}, {4, 0, 1}}});
  cs.push_back({"quarter circle", MakeCurve(2, {{1, 0, 0}, {1, 1, 0}, {0, 1, 0}}, {1, r2, 1}, {0, 0, 1, 1}), 2, 2, 1, 0, 0, {0, 0, 0, 1, 1, 1}, {1, r2, 1}, {{1, 0, 0}, {1, 1, 0}, {0, 1, 0}}});
  cs.push_back({"closed square", MakeCurve(1, {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {0, 0, 0}}, {}, {0, 1, 2, 3, 4}), 4, 1, 1, 1, 1, {0, 0, 1, 2, 3, 4, 4}, {1, 1, 1, 1, 1}, {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {0, 0, 0}}});
  for (const C& c : cs) {
    Result res = Result::Failed;
    const std::string text = Written(c.curve, res);
    const std::string tag = std::string(" for the ") + c.name;
    d8test::Check(res == Result::Ok, ("iges: the curve is written" + tag).c_str());
    const Iges f = Scan(text);
    d8test::Check(f.ok && f.S.size() == 1 && !f.G.empty() && f.D.size() == 2 && !f.P.empty() && f.T.size() == 1, ("iges w1: 80-column lines, section letters and sequence numbers 1..n, one S, two D, one T line" + tag).c_str());
    if (!f.ok || f.T.size() != 1) continue;
    char t[128];
    std::snprintf(t, sizeof t, "S%7dG%7dD%7dP%7d", 1, static_cast<int>(f.G.size()), 2, static_cast<int>(f.P.size()));
    d8test::Check(f.T[0].substr(0, 32) == t && f.T[0].substr(32).find_first_not_of(' ') == std::string::npos, ("iges w1: the terminate line counts S, G, D, P and is blank in columns 33-72" + tag).c_str());
    // w2: global
    const std::string g = Join(f.G);
    d8test::Check(g.compare(0, 8, "1H,,1H;,") == 0, ("iges w2: the Global section starts with the delimiters 1H, and 1H;" + tag).c_str());
    const std::vector<std::string> gp = Fields(g, ',', ';');
    d8test::Check(gp.size() == 26, ("iges w2: 26 Global parameters" + tag).c_str());
    if (gp.size() == 26) {
      d8test::Check(gp[13] == "2" && gp[14] == "2HMM", ("iges w2: units flag 2 and name 2HMM" + tag).c_str());
      d8test::Check(gp[6] == "32" && gp[7] == "38" && gp[8] == "6" && gp[9] == "308" && gp[10] == "15" && gp[22] == "11" && gp[23] == "0", ("iges w2: 32 38 6 308 15 number sizes, version 11, drafting standard 0" + tag).c_str());
      d8test::Check(gp[3].size() > 2 && gp[3].find('H') != std::string::npos && std::atoi(gp[3].c_str()) == static_cast<int>(gp[3].size() - gp[3].find('H') - 1), ("iges w2: the file name is a Hollerith string whose count matches its text" + tag).c_str());
    }
    // w3: directory
    const std::string d1 = f.D[0], d2 = f.D[1];
    auto field = [](const std::string& l, int i) { std::string s = l.substr(static_cast<size_t>(i) * 8, 8); size_t a = s.find_first_not_of(' '); return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(' ') - a + 1); };
    d8test::Check(field(d1, 0) == "126" && field(d1, 1) == "1" && field(d2, 0) == "126" && std::atoi(field(d2, 3).c_str()) == static_cast<int>(f.P.size()), ("iges w3: type 126 on both lines, parameter pointer 1, DE 2 holds the number of P lines" + tag).c_str());
    // w4: parameter data
    bool dep = true;
    for (const std::string& l : f.Praw) dep = dep && l.substr(64, 8) == "       1";
    d8test::Check(dep, ("iges w4: every P line carries the DE pointer 1 in columns 65-72" + tag).c_str());
    const Rec r = Decode(f);
    d8test::Check(r.ok, ("iges w4: the record has exactly the number of fields that K and M say" + tag).c_str());
    if (!r.ok) continue;
    d8test::Check(r.K == c.K && r.M == c.M && r.planar == c.planar && r.closed == c.closed && r.poly == c.poly && r.periodic == 0, ("iges w4: K, M, PROP1 planar, PROP2 closed, PROP3 polynomial, PROP4 periodic" + tag).c_str());
    bool same = r.knots.size() == c.knots.size() && r.weights.size() == c.weights.size() && r.pts.size() == c.pts.size();
    for (size_t i = 0; same && i < r.knots.size(); ++i) same = NearAbs(r.knots[i], c.knots[i], 1e-14);
    for (size_t i = 0; same && i < r.weights.size(); ++i) same = NearAbs(r.weights[i], c.weights[i], 1e-14);
    for (size_t i = 0; same && i < r.pts.size(); ++i) same = NearAbs(r.pts[i][0], c.pts[i][0], 1e-14) && NearAbs(r.pts[i][1], c.pts[i][1], 1e-14) && NearAbs(r.pts[i][2], c.pts[i][2], 1e-14);
    d8test::Check(same, ("iges w4: knots (full clamped form), weights and control points equal those of the curve" + tag).c_str());
    {  // every real of the record (all fields after the four PROP flags) is written with a decimal point or an exponent (IGES reals; "2" would be an integer)
      const std::vector<std::string> tk = Fields(Join(f.P), ',', ';');
      bool reals = tk.size() > 7;
      for (size_t i = 7; i < tk.size(); ++i) reals = reals && tk[i].find_first_of(".eEdD") != std::string::npos;
      d8test::Check(reals, ("iges w4: every knot, weight, coordinate, range value and normal component has a decimal point or an exponent" + tag).c_str());
    }
    d8test::Check(NearAbs(r.v0, c.knots[static_cast<size_t>(c.M)], 1e-14) && NearAbs(r.v1, c.knots[c.knots.size() - 1 - static_cast<size_t>(c.M)], 1e-14), ("iges w4: V0 and V1 are the ends of the parameter range" + tag).c_str());
    if (c.planar) d8test::Check(NearAbs(r.nx, 0, 1e-12) && NearAbs(r.ny, 0, 1e-12) && NearAbs(std::fabs(r.nz), 1, 1e-12), ("iges w5: a planar curve in z = 0 has the normal (0, 0, +-1)" + tag).c_str());
    else d8test::Check(r.nx == 0 && r.ny == 0 && r.nz == 0, ("iges w5: a non planar curve has the normal 0 0 0" + tag).c_str());
    // w7: bytes and load
    Result res2 = Result::Failed;
    const std::string again = Written(c.curve, res2);
    auto strip = [](std::string s) {  // the date fields differ between calls made in different seconds
      for (size_t i = 0; i + 15 < s.size(); ++i)
        if (s.compare(i, 3, "15H") == 0) for (size_t k = 0; k < 15; ++k) s[i + 3 + k] = '#';
      return s;
    };
    d8test::Check(strip(again) == strip(text), ("iges w7: the same curve gives the same bytes but for the date" + tag).c_str());
  }
  // w5: the quarter circle by de Boor on the decoded record.
  {
    Result res;
    const std::string text = Written(cs[1].curve, res);
    const Rec r = Decode(Scan(text));
    bool onc = r.ok;
    for (double t : {0.0, 0.25, 0.5, 0.75, 1.0}) {
      if (!r.ok) break;
      const std::array<double, 3> p = Eval(r.M, r.knots, r.weights, r.pts, t);
      onc = onc && NearAbs(std::hypot(p[0], p[1]), 1.0, 1e-9) && NearAbs(p[2], 0, 1e-12);
    }
    d8test::Check(onc, "iges w5: the decoded quarter circle has radius 1 at t = 0, 0.25, 0.5, 0.75, 1");
    const std::array<double, 3> m = r.ok ? Eval(r.M, r.knots, r.weights, r.pts, 0.5) : std::array<double, 3>{9, 9, 9};
    d8test::Check(NearAbs(m[0], r2, 1e-9) && NearAbs(m[1], r2, 1e-9), "iges w5: its mid point is (sqrt(2)/2, sqrt(2)/2)");
    d8test::Check(r.ok && NearAbs(r.weights[1], r2, 1e-14) && r.weights[0] == 1.0 && r.weights[2] == 1.0, "iges w5: the weights are 1, sqrt(2)/2, 1");
  }
  // w6: precision.
  {
    NurbsCurve line = MakeCurve(1, {{123456.789012345, -0.000123456789, 1e-7}, {-5.5, 7.25e5, 2.0}}, {}, {0, 1});
    Result res;
    const std::string text = Written(line, res);
    const Rec r = Decode(Scan(text));
    d8test::Check(r.ok && r.pts.size() == 2, "iges w6: the line is written and its record decodes");
    if (r.ok && r.pts.size() == 2) {
      d8test::Check(NearRel(r.pts[0][0], 123456.789012345, 1e-14) && NearRel(r.pts[0][1], -0.000123456789, 1e-14) && NearRel(r.pts[0][2], 1e-7, 1e-14) && NearRel(r.pts[1][1], 7.25e5, 1e-14),
                    "iges w6: 15 significant digits: 123456.789012345 and -0.000123456789 read back within 1e-14 relative (nine digits would give 1e-9)");
    }
    {  // magnitudes below 1e-13 are written as zero; 1e-13 itself and anything larger are kept
      NurbsCurve tiny = MakeCurve(1, {{1e-13, 9.9e-14, -1e-13}, {-9.9e-14, 2.5e-13, 0.5}}, {}, {0, 1});
      Result rt;
      const Rec rr = Decode(Scan(Written(tiny, rt)));
      d8test::Check(rr.ok && rr.pts.size() == 2 && NearRel(rr.pts[0][0], 1e-13, 1e-14) && rr.pts[0][1] == 0.0 && NearRel(rr.pts[0][2], -1e-13, 1e-14) && rr.pts[1][0] == 0.0 && NearRel(rr.pts[1][1], 2.5e-13, 1e-14) && rr.pts[1][2] == 0.5,
                    "iges w6: coordinates of magnitude below 1e-13 are written as zero, 1e-13 and 2.5e-13 are kept");
    }
    NurbsCurve back;
    const std::string path = TempPath("sq12_iges_rt.igs");
    sq8i::WriteFileBytes(path, text);
    d8test::Check(NurbsCurve::LoadIges(path, back) == Result::Ok && back.raw().CVCount() == 2 && NearRel(back.raw().CV(0)[0], 123456.789012345, 1e-14) && NearRel(back.raw().CV(1)[1], 7.25e5, 1e-14),
                  "iges w7: the file loads back as the same two control points");
    std::remove(path.c_str());
  }
  // w7: the cubic and the circle load back with the same control points and knots.
  for (size_t ci = 0; ci < 2; ++ci) {
    Result res;
    const std::string text = Written(cs[ci].curve, res);
    NurbsCurve back;
    const std::string path = TempPath("sq12_iges_rt2.igs");
    sq8i::WriteFileBytes(path, text);
    const bool ok = NurbsCurve::LoadIges(path, back) == Result::Ok;
    std::remove(path.c_str());
    bool same = ok && back.raw().CVCount() == cs[ci].curve.raw().CVCount() && back.raw().Degree() == cs[ci].curve.raw().Degree() && back.raw().KnotCount() == cs[ci].curve.raw().KnotCount() &&
                back.raw().Dimension() == 3 && back.raw().IsRational() == (ci == 1);
    for (int i = 0; same && i < back.raw().KnotCount(); ++i) same = NearAbs(back.raw().Knot(i), cs[ci].curve.raw().Knot(i), 1e-14);
    for (int i = 0; same && i < back.raw().CVCount(); ++i) {
      ON_4dPoint a, b;
      back.raw().GetCV(i, a);
      cs[ci].curve.raw().GetCV(i, b);
      same = NearAbs(a.x, b.x, 1e-13) && NearAbs(a.y, b.y, 1e-13) && NearAbs(a.z, b.z, 1e-13) && NearAbs(a.w, b.w, 1e-13);
    }
    d8test::Check(same, (std::string("iges w7: the ") + cs[ci].name + " loads back with the same degree, knots and homogeneous control points").c_str());
  }
}

D8_EXTRA_TEST(Sq12InteropIgesUnitsAndRead) {
  // Each unit: flag and name written, and the factor to millimetres on load.
  struct U {
    UnitSystem u;
    int flag;
    const char* name;
    double mm;
  };
  const U us[] = {{UnitSystem::Inches, 1, "IN", 25.4}, {UnitSystem::Millimeters, 2, "MM", 1.0}, {UnitSystem::Yards, 3, "YARD", 914.4}, {UnitSystem::Feet, 4, "FT", 304.8}, {UnitSystem::Miles, 5, "MI", 1609344.0},
                  {UnitSystem::Meters, 6, "M", 1000.0}, {UnitSystem::Kilometers, 7, "KM", 1e6}, {UnitSystem::Microns, 9, "MICRON", 0.001}, {UnitSystem::Centimeters, 10, "CM", 10.0}};
  const NurbsCurve line = MakeCurve(1, {{1, 2, 3}, {4, 5, 6}}, {}, {0, 1});
  for (const U& u : us) {
    Result res = Result::Failed;
    const std::string text = Written(line, res, u.u, true);
    const std::string tag = std::string(" for ") + u.name;
    d8test::Check(res == Result::Ok, ("iges u1: written with the unit" + tag).c_str());
    const std::vector<std::string> gp = Fields(Join(Scan(text).G), ',', ';');
    d8test::Check(gp.size() == 26 && std::atoi(gp[13].c_str()) == u.flag && gp[14] == std::to_string(std::string(u.name).size()) + "H" + u.name, ("iges u1: units flag and name in the Global section" + tag).c_str());
    NurbsCurve back;
    UnitSystem fu = UnitSystem::None;
    const std::string path = TempPath("sq12_iges_u.igs");
    sq8i::WriteFileBytes(path, text);
    const bool ok = NurbsCurve::LoadIges(path, back, UnitSystem::Millimeters, &fu) == Result::Ok;
    std::remove(path.c_str());
    d8test::Check(ok && fu == u.u && back.raw().CVCount() == 2 && NearRel(back.raw().CV(1)[0], 4 * u.mm, 1e-12) && NearRel(back.raw().CV(1)[2], 6 * u.mm, 1e-12) && NearRel(back.raw().CV(0)[1], 2 * u.mm, 1e-12),
                  ("iges u1: loaded in millimetres the coordinates are multiplied by the unit factor and the file unit is reported" + tag).c_str());
  }
  {
    const std::string p = TempPath("sq12_iges_none.igs");
    d8test::Check(line.SaveIges(p, UnitSystem::None) == Result::Failed && line.SaveIges(p, UnitSystem::Nanometers) == Result::Failed && line.SaveIges(p, UnitSystem::Decimeters) == Result::Failed, "iges u2: units without a flag (none, nanometres, decimetres) are refused");
    Result res;
    const Rec r = Decode(Scan(Written(line, res)));
    const std::vector<std::string> gp = Fields(Join(Scan(Written(line, res)).G), ',', ';');
    d8test::Check(gp.size() == 26 && gp[13] == "2" && gp[14] == "2HMM" && r.ok, "iges u2: SaveIges without a unit declares millimetres");
    std::remove(p.c_str());
  }
  // Foreign files.
  const std::vector<std::string> mm = GFields("2", "2HMM");
  {
    NurbsCurve c;
    d8test::Check(LoadIn(MakeIges(mm, {{126, BezierRecord()}}), c, UnitSystem::None) && c.raw().CVCount() == 4 && c.raw().Degree() == 3 && NearAbs(c.raw().CV(2)[0], 3, 1e-12) && NearAbs(c.raw().CV(3)[2], 1, 1e-12),
                  "iges r1: a hand-written cubic loads with its four control points");
    NurbsCurve c2;
    d8test::Check(LoadIn(MakeIges(mm, {{126, BezierRecord()}}, "\r\n"), c2, UnitSystem::None) && c2.raw().CVCount() == 4, "iges r1: the same file with CRLF line ends loads");
    // Hollerith strings with delimiters inside, D exponents, integers for reals, spaces before fields.
    std::vector<std::string> g = mm;
    g[2] = "9Ha,b;c,d e";
    g[3] = "5H;;;,,";
    NurbsCurve c3;
    const std::string rec = "126, 3, 3, 0, 0, 1, 0, 0, 0, 0, 0, 1.0D+00, 1, 1, 1, 1, 1, 1, 1, 0.D0, 0.D0, 0, 1.0D0, 2, 0, 0.3D1, 2, 1, 4., 0., 1, 0., 1., 0., 0., 0.;";
    d8test::Check(LoadIn(MakeIges(g, {{126, rec}}), c3, UnitSystem::Millimeters) && c3.raw().CVCount() == 4 && NearAbs(c3.raw().CV(1)[0], 1, 1e-12) && NearAbs(c3.raw().CV(1)[1], 2, 1e-12) && NearAbs(c3.raw().CV(2)[0], 3, 1e-12) && NearAbs(c3.raw().CV(3)[0], 4, 1e-12),
                  "iges r1: Hollerith strings holding delimiters, D exponents, integers where reals go and blanks before fields are read");
    // A 110 line entity before the curve is skipped, and the record spans several P lines (width 20).
    NurbsCurve c4;
    d8test::Check(LoadIn(MakeIges(mm, {{110, "110,0.,0.,0.,1.,1.,1.;"}, {126, BezierRecord()}}, "\n", 20), c4, UnitSystem::None) && c4.raw().CVCount() == 4 && NearAbs(c4.raw().CV(1)[1], 2, 1e-12),
                  "iges r1: a line entity before the curve is skipped and a record over many short P lines is joined");
  }
  // Unit conversion of a foreign file; the flag table.
  {
    for (const U& u : us) {
      NurbsCurve c;
      UnitSystem fu = UnitSystem::None;
      const bool ok = LoadIn(MakeIges(GFields(std::to_string(u.flag), u.flag == 3 ? "4HYARD" : std::to_string(std::string(u.name).size()) + "H" + u.name), {{126, BezierRecord()}}), c, UnitSystem::Millimeters, &fu);
      d8test::Check(ok && fu == u.u && NearRel(c.raw().CV(2)[0], 3 * u.mm, 1e-12) && NearRel(c.raw().CV(3)[0], 4 * u.mm, 1e-12), (std::string("iges u3: foreign file with flag ") + std::to_string(u.flag) + " scales to millimetres").c_str());
    }
    NurbsCurve c;
    UnitSystem fu = UnitSystem::None;
    d8test::Check(LoadIn(MakeIges(GFields("1", "2HIN"), {{126, BezierRecord()}}), c, UnitSystem::Meters, &fu) && fu == UnitSystem::Inches && NearRel(c.raw().CV(3)[0], 4 * 0.0254, 1e-12), "iges u3: inches to metres is 0.0254 per unit");
    NurbsCurve cn;
    d8test::Check(LoadIn(MakeIges(GFields("1", "2HIN"), {{126, BezierRecord()}}), cn, UnitSystem::None, &fu) && fu == UnitSystem::Inches && NearAbs(cn.raw().CV(3)[0], 4, 1e-12), "iges u3: a target of none leaves the numbers and reports the file unit");
    NurbsCurve c2;
    d8test::Check(LoadIn(MakeIges(GFields("3", "4Hyd  "), {{126, BezierRecord()}}), c2, UnitSystem::Millimeters, &fu) && fu == UnitSystem::Yards, "iges u3: flag 3 with the name 'yd  ' (blanks around it) is yards");
    NurbsCurve c3;
    d8test::Check(LoadIn(MakeIges(GFields("3", "2Hyd"), {{126, BezierRecord()}}), c3, UnitSystem::Millimeters, &fu) && fu == UnitSystem::Yards && NearRel(c3.raw().CV(3)[0], 4 * 914.4, 1e-12), "iges u3: flag 3 with the name yd (any case) is yards");
  }
  // Units refusals and the missing flag.
  {
    for (const char* flag : {"0", "8", "11", "12", "-1"}) {
      NurbsCurve c;
      UnitSystem fu = UnitSystem::Meters;
      std::string err;
      const bool conv = LoadIn(MakeIges(GFields(flag, "2HXX"), {{126, BezierRecord()}}), c, UnitSystem::Millimeters, &fu, &err);
      NurbsCurve c2;
      UnitSystem fu2 = UnitSystem::Meters;
      const bool keep = LoadIn(MakeIges(GFields(flag, "2HXX"), {{126, BezierRecord()}}), c2, UnitSystem::None, &fu2);
      d8test::Check(!conv && !err.empty() && keep && fu2 == UnitSystem::None, (std::string("iges u4: flag ") + flag + " is refused with a message when converting and accepted with target none (file unit none)").c_str());
    }
    NurbsCurve c;
    std::string err;
    d8test::Check(!LoadIn(MakeIges(GFields("3", "7HFURLONG"), {{126, BezierRecord()}}), c, UnitSystem::Millimeters, nullptr, &err) && !err.empty(), "iges u4: flag 3 with the name FURLONG is refused");
    std::vector<std::string> shortg(mm.begin(), mm.begin() + 13);  // no units flag at all
    NurbsCurve c2, c3;
    std::string err2;
    d8test::Check(!LoadIn(MakeIges(shortg, {{126, BezierRecord()}}), c2, UnitSystem::Millimeters, nullptr, &err2) && !err2.empty(), "iges u4: a Global section without parameter 14 is refused when converting");
    d8test::Check(LoadIn(MakeIges(shortg, {{126, BezierRecord()}}), c3, UnitSystem::None) && c3.raw().CVCount() == 4, "iges u4: and loads with target none");
  }
  // Omitted delimiter fields (the first two Global parameters empty: the defaults , and ;), a unit name padded on both sides, a blank units flag.
  {
    std::vector<std::string> gd = GFields("2", "2HMM");
    gd[0] = "";
    gd[1] = "";
    NurbsCurve cd;
    UnitSystem fud = UnitSystem::None;
    d8test::Check(LoadIn(MakeIges(gd, {{126, BezierRecord()}}), cd, UnitSystem::Meters, &fud) && fud == UnitSystem::Millimeters && cd.raw().CVCount() == 4 && NearRel(cd.raw().CV(3)[0], 4e-3, 1e-12),
                  "iges r2: a Global section whose first two fields are omitted uses the default delimiters , and ; and still gives the units");
    NurbsCurve cp;
    UnitSystem fup = UnitSystem::None;
    d8test::Check(LoadIn(MakeIges(GFields("3", "6H yd   "), {{126, BezierRecord()}}), cp, UnitSystem::Millimeters, &fup) && fup == UnitSystem::Yards && NearRel(cp.raw().CV(3)[0], 4 * 914.4, 1e-12),
                  "iges u3: flag 3 with the name ' yd   ' (blanks on both sides) is yards");
    NurbsCurve cb;
    std::string errb;
    d8test::Check(!LoadIn(MakeIges(GFields("   ", "2HMM"), {{126, BezierRecord()}}), cb, UnitSystem::Millimeters, nullptr, &errb) && errb.find("no units flag") != std::string::npos,
                  "iges u4: a units flag of blanks counts as missing (refused when converting, with the no-flag message)");
    NurbsCurve cb2;
    d8test::Check(LoadIn(MakeIges(GFields("   ", "2HMM"), {{126, BezierRecord()}}), cb2, UnitSystem::None) && cb2.raw().CVCount() == 4, "iges u4: and loads with target none");
  }
  // A blank (omitted) real field reads as zero: the z of the third control point is left empty.
  {
    NurbsCurve cz;
    d8test::Check(LoadIn(MakeIges(GFields("2", "2HMM"), {{126, BezierRecord("0.,0.,0.,1.,2.,0.,3.,2.,,4.,0.,1.,")}}), cz, UnitSystem::None) && cz.raw().CVCount() == 4 && cz.raw().CV(2)[2] == 0.0 && NearAbs(cz.raw().CV(2)[0], 3, 1e-12) && NearAbs(cz.raw().CV(3)[2], 1, 1e-12),
                  "iges r3: an omitted real field reads as zero and the fields after it keep their places");
  }
  // Structure refusals.
  {
    auto bad = [&](const std::string& text, const char* what) {
      NurbsCurve c;
      d8test::Check(!LoadIn(text, c, UnitSystem::None), what);
    };
    bad("", "iges f1: an empty file is refused");
    bad(MakeIges(mm, {{110, "110,0.,0.,0.,1.,1.,1.;"}}), "iges f1: a file without a type 126 entity is refused");
    { std::string t = MakeIges(mm, {{126, BezierRecord()}}); std::string cut; for (const std::string& l : sq8i::SplitLines(t)) if (l.size() > 72 && l[72] != 'D') cut += l + "\n"; bad(cut, "iges f1: a file without a Directory Entry section is refused"); }
    bad(MakeIges(mm, {{126, "126,3,3,0,0,1,0,0.,0.,0.,0.,1.,1.,1.,1.,1.,1.,1.,1.,0.,0.,0.,1.,2.,0.;"}}), "iges f1: a record that stops after two control points (K = 3 needs four) is refused");
    bad(MakeIges(mm, {{126, "126,3,3,0,0,1,0,0.,0.,0.;"}}), "iges f1: a record with only three of the eight knots is refused");
    bad(MakeIges(mm, {{126, "126,3,0,0,0,1,0,0.,0.,0.,0.,1.,1.,1.,1.,1.,1.,1.,1.,0.,0.,0.,1.,2.,0.,3.,2.,1.,4.,0.,1.,0.,1.,0.,0.,0.;"}}), "iges f1: degree 0 is refused");
    bad(MakeIges(mm, {{126, "126,-1,3,0,0,1,0,0.;"}}), "iges f1: K = -1 is refused");
    // Records long enough for their K and M, so that only the range limits can refuse them: a Bezier of degree M with K = M, and a cubic with K control points.
    auto bezier = [](int M) {
      std::string r = "126," + std::to_string(M) + "," + std::to_string(M) + ",0,0,1,0,";
      for (int i = 0; i <= M; ++i) r += "0.,";
      for (int i = 0; i <= M; ++i) r += "1.,";
      for (int i = 0; i <= M; ++i) r += "1.,";
      for (int i = 0; i <= M; ++i) r += std::to_string(i) + ".,0.,0.,";
      return r + "0.,1.,0.,0.,0.;";
    };
    { NurbsCurve c; d8test::Check(LoadIn(MakeIges(mm, {{126, bezier(1000)}}), c, UnitSystem::None) && c.raw().Degree() == 1000 && c.raw().CVCount() == 1001, "iges f1: degree 1000 with 1001 control points is accepted (negative control)"); }
    bad(MakeIges(mm, {{126, bezier(1001)}}), "iges f1: a complete record of degree 1001 is refused (M above 1000)");
    auto many = [](int count) {  // a cubic with `count` control points: K = count - 1, knots clamped, weights 1
      std::string r = "126," + std::to_string(count - 1) + ",3,0,0,1,0,0.,0.,0.,0.,";
      for (int i = 1; i < count - 3; ++i) r += std::to_string(i) + ".,";
      r += std::to_string(count - 3) + ".," + std::to_string(count - 3) + ".," + std::to_string(count - 3) + ".," + std::to_string(count - 3) + ".,";
      for (int i = 0; i < count; ++i) r += "1.,";
      for (int i = 0; i < count; ++i) r += std::to_string(i) + ".,0.,0.,";
      return r + "0.,1.,0.,0.,0.;";
    };
    { NurbsCurve c; d8test::Check(LoadIn(MakeIges(mm, {{126, many(100001)}}), c, UnitSystem::None) && c.raw().CVCount() == 100001, "iges f1: 100001 control points (K = 100000) are accepted (negative control)"); }
    bad(MakeIges(mm, {{126, many(100002)}}), "iges f1: a complete record with 100002 control points (K = 100001) is refused");
    { NurbsCurve c; std::string err; d8test::Check(NurbsCurve::LoadIges((std::filesystem::temp_directory_path() / "d8_missing_sq12.igs").string(), c, UnitSystem::None, nullptr, &err) == Result::Failed && !err.empty(), "iges f1: a missing file fails with a message"); }
  }
}
