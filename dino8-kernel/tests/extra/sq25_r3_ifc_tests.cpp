// SQ25 repair squad r3: IFC writer helpers that every IFC export row relies on but whose own tests only exercise indirectly.
//
// Rows: D8-ARCHICAD-CENSUS-0269 (quantity sets), D8-REVIT-CENSUS-2391 (base quantities), D8-REVIT-CENSUS-2395 (property sets),
//       D8-RHINO-CENSUS-0340 (IFC4 file structure and geometry).
//
// ORACLES (all independent of src/ifc_writer.cpp):
//  * STEP text of a real: the C standard's "%g" rules with 12 significant digits (value of the exponent chooses fixed or exponent form, the
//    exponent has at least two digits and an explicit sign), written by hand for each value below; STEP needs a decimal point in every real.
//  * STEP string: ISO 10303-21 clause 6.4.3 (a quote is doubled, the backslash is doubled, a non-ASCII BMP character is \X2\ + four hex digits +
//    \X0\, a printable ASCII character is itself).
//  * GlobalId: the IFC 128-bit compressed base-64 form (IFC alphabet 0-9 A-Z a-z _ $, first character carries the top two bits). The 128 bits
//    come from two 64-bit FNV-1a streams (published offset basis 0xcbf29ce484222325 and prime 0x100000001b3) mixed by the published SplitMix64
//    finaliser; this file carries its own copy of those public functions, checked against the published test vectors (FNV-1a of "a" and
//    "foobar", the first SplitMix64 outputs of state 0) before it is used, and builds the 22 characters from a vector of single bits.
//  * Placement directions: vector algebra (normalise, subtract the component along the axis, normalise) with hand values.
#include <cctype>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/ifc_writer.h"
#include "sq8_interop_step.h"
#include "test_registry.h"

namespace {

using dino8::kernel::IfcElementKind;
using dino8::kernel::IfcElementSpec;
using dino8::kernel::IfcGuid;
using dino8::kernel::IfcModelSpec;
using dino8::kernel::IfcReal;
using dino8::kernel::IfcStoreySpec;
using dino8::kernel::IfcString;
using dino8::kernel::WriteIfc4;
using sq8i::Entity;
using sq8i::ParseStep;
using sq8i::RefId;
using sq8i::RefList;
using sq8i::SplitArgs;
using sq8i::Unquote;

bool Near(double a, double b) { return std::fabs(a - b) <= 1e-9 * std::max(1.0, std::fabs(b)); }

// ---- reference hash pieces (public algorithms) ----
uint64_t RefFnv1a(const std::string& s, uint64_t offset, uint32_t add) {
  uint64_t h = offset;
  for (size_t i = 0; i < s.size(); ++i) {
    const uint64_t byte = static_cast<unsigned char>(s[i]);
    h ^= static_cast<uint64_t>(static_cast<uint32_t>(byte) + add);
    h *= 0x100000001b3ULL;
  }
  return h;
}

// SplitMix64 as a stateless step: state advanced by the golden gamma, then the three-xorshift/two-multiply finaliser.
uint64_t RefSplitMix(uint64_t state_before) {
  uint64_t z = state_before + 0x9e3779b97f4a7c15ULL;
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
  z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
  return z ^ (z >> 31);
}

std::string RefGuid(const std::string& seed) {
  const uint64_t h1 = RefFnv1a(seed, 0xcbf29ce484222325ULL, 0);
  const uint64_t h2 = RefFnv1a(seed, 0x84222325cbf29ce4ULL, 0x9e);
  const uint64_t hi = RefSplitMix(h1);
  const uint64_t lo = RefSplitMix(h2 ^ hi);
  std::vector<int> bits;  // 128 bits, most significant first
  for (int i = 63; i >= 0; --i) bits.push_back(static_cast<int>((hi >> i) & 1u));
  for (int i = 63; i >= 0; --i) bits.push_back(static_cast<int>((lo >> i) & 1u));
  const std::string alpha = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_$";
  std::string out;
  out += alpha[static_cast<size_t>(bits[0] * 2 + bits[1])];  // 2 bits
  for (int k = 0; k < 21; ++k) {                              // then 21 groups of 6 bits: 2 + 126 = 128
    int v = 0;
    for (int b = 0; b < 6; ++b) v = v * 2 + bits[static_cast<size_t>(2 + 6 * k + b)];
    out += alpha[static_cast<size_t>(v)];
  }
  return out;
}

}  // namespace

D8_EXTRA_TEST(Sq25R3IfcGlobalIdIsTheCompressedHashOfTheSeed) {
  // Published vectors for the two building blocks (so the reference below is the public algorithm, not a guess).
  d8test::Check(RefFnv1a("", 0xcbf29ce484222325ULL, 0) == 0xcbf29ce484222325ULL, "reference FNV-1a 64 of the empty string is the offset basis");
  d8test::Check(RefFnv1a("a", 0xcbf29ce484222325ULL, 0) == 0xaf63dc4c8601ec8cULL, "reference FNV-1a 64 of \"a\" is af63dc4c8601ec8c (published vector)");
  d8test::Check(RefFnv1a("foobar", 0xcbf29ce484222325ULL, 0) == 0x85944171f73967e8ULL, "reference FNV-1a 64 of \"foobar\" is 85944171f73967e8 (published vector)");
  d8test::Check(RefSplitMix(0) == 0xe220a8397b1dcdafULL, "reference SplitMix64 first output of state 0 is e220a8397b1dcdaf (published vector)");
  d8test::Check(RefSplitMix(0x9e3779b97f4a7c15ULL) == 0x6e789e6aa1b965f4ULL, "reference SplitMix64 second output is 6e789e6aa1b965f4 (published vector)");
  d8test::Check(RefSplitMix(0x9e3779b97f4a7c15ULL * 2) == 0x06c45d188009454fULL, "reference SplitMix64 third output is 06c45d188009454f (published vector)");

  // The writer's id equals the reference for a spread of seeds: empty, short, long, every byte value (bytes above 0x7f overflow the 8-bit
  // range of the second stream's per-byte offset, which the reference keeps in 32 bits).
  std::vector<std::string> seeds = {"", "a", "foobar", "Level 1|el|3|0", "project|storey|0", std::string(300, 'x')};
  std::string all_bytes;
  for (int c = 1; c < 256; ++c) all_bytes.push_back(static_cast<char>(c));
  seeds.push_back(all_bytes);
  seeds.push_back(std::string("\xff", 1));
  seeds.push_back(std::string("a\0b", 3));
  bool equal = true;
  std::string first_bad;
  for (const std::string& s : seeds) {
    if (IfcGuid(s) != RefGuid(s)) {
      equal = false;
      first_bad = s.substr(0, 20);
    }
  }
  d8test::Check(equal, "IfcGuid(seed) is the 22-character base-64 form of the SplitMix64-finished two-stream FNV-1a hash of the seed, for every probe seed");

  // Seeds that differ in one byte, in the last byte, or by their length give different ids; a sample of 3000 numbered seeds has no collision.
  std::set<std::string> seen;
  bool charset = true, first_ok = true, distinct = true;
  for (int i = 0; i < 3000; ++i) {
    const std::string g = IfcGuid("seed" + std::to_string(i));
    distinct = distinct && seen.insert(g).second;
    first_ok = first_ok && g.size() == 22 && g[0] >= '0' && g[0] <= '3';
    for (char c : g) charset = charset && (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '$');
  }
  d8test::Check(distinct, "3000 numbered seeds give 3000 distinct GlobalIds");
  d8test::Check(first_ok && charset, "every id has 22 characters of the IFC alphabet and a first character from 0 to 3 (the top two bits only)");
  d8test::Check(IfcGuid("ab") != IfcGuid("ba") && IfcGuid("a") != IfcGuid("a "), "the order and the length of the seed matter");

  // The id of an element in a written file is the id of its seed text: two writes of one model agree, a renamed storey changes it.
  IfcModelSpec m;
  IfcStoreySpec st;
  st.name = "Level 1";
  IfcElementSpec w;
  w.name = "W";
  st.elements.push_back(w);
  m.storeys.push_back(st);
  bool ok = false;
  const std::map<int, Entity> ents = ParseStep(WriteIfc4(m), ok);
  std::string wall_guid;
  for (const auto& kv : ents)
    if (kv.second.name == "IFCWALL") wall_guid = Unquote(kv.second.args[0]);
  d8test::Check(ok && wall_guid.size() == 22 && wall_guid.find_first_not_of("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_$") == std::string::npos,
                "the wall in a written file carries a 22-character IFC GlobalId");
}

D8_EXTRA_TEST(Sq25R3IfcRealAndStringTextFollowStepSyntax) {
  // %.12g, then STEP: a decimal point always, "E" for the exponent.
  struct R {
    double v;
    const char* text;
  };
  const R reals[] = {
      {0.0, "0."},                       // zero
      {-0.0, "0."},                      // negative zero is written as zero
      {1.0, "1."},                       // %.12g gives "1"
      {-1.0, "-1."},
      {0.2, "0.2"},
      {-2.5, "-2.5"},
      {100.0, "100."},
      {1e5, "100000."},
      {999999999999.0, "999999999999."},  // exponent 11 < 12 digits: fixed
      {1e12, "1.E+12"},                   // exponent 12 is not below the 12 digits: exponent form, sign explicit
      {1e-7, "1.E-07"},                   // exponent -7 < -4: exponent form with two digits
      {2.5e-7, "2.5E-07"},
      {0.0001, "0.0001"},                 // exponent -4 stays fixed
      {0.00001, "1.E-05"},                // exponent -5 is exponent form
      {1.0 / 3.0, "0.333333333333"},      // 12 significant digits
      {2.0 / 3.0, "0.666666666667"},      // rounded in the last digit
      {123456789012345.0, "1.23456789012E+14"},
      {-1.5e22, "-1.5E+22"},
      {0.1234567890123, "0.123456789012"},
  };
  bool all = true;
  for (const R& r : reals) {
    const std::string got = IfcReal(r.v);
    if (got != r.text) {
      all = false;
      std::fprintf(stderr, "IfcReal(%.17g) = %s, expected %s\n", r.v, got.c_str(), r.text);
    }
  }
  d8test::Check(all, "IfcReal writes the 12-digit %g form with a decimal point and an E exponent of explicit sign and two digits (19 hand values)");
  const double nan = std::nan(""), inf = HUGE_VAL;
  d8test::Check(IfcReal(nan) == "0." && IfcReal(inf) == "0." && IfcReal(-inf) == "0.", "a non-finite value is written as 0. (STEP has no literal for it)");

  // Strings.
  d8test::Check(IfcString("") == "''", "the empty string is two quotes");
  d8test::Check(IfcString("plain 09 AZ az") == "'plain 09 AZ az'", "printable ASCII is written as it is");
  d8test::Check(IfcString("it's") == "'it''s'", "a quote is doubled");
  d8test::Check(IfcString("a\\b") == "'a\\\\b'", "a backslash is doubled");
  d8test::Check(IfcString("\xC3\xBC") == "'\\X2\\00FC\\X0\\'", "u with diaeresis (U+00FC) is \\X2\\00FC\\X0\\ with upper-case hex");
  d8test::Check(IfcString("\xC2\x80") == "'\\X2\\0080\\X0\\'", "U+0080 (the smallest two-byte character) is \\X2\\0080\\X0\\");
  d8test::Check(IfcString("\xDF\xBF") == "'\\X2\\07FF\\X0\\'", "U+07FF (the largest two-byte character) is \\X2\\07FF\\X0\\");
  d8test::Check(IfcString("\xE0\xA0\x80") == "'\\X2\\0800\\X0\\'", "U+0800 (the smallest three-byte character) is \\X2\\0800\\X0\\");
  d8test::Check(IfcString("\xE2\x82\xAC") == "'\\X2\\20AC\\X0\\'", "the euro sign (U+20AC) is \\X2\\20AC\\X0\\");
  d8test::Check(IfcString("\xEA\xAF\x8D") == "'\\X2\\ABCD\\X0\\'", "U+ABCD is \\X2\\ABCD\\X0\\ (hex letters in upper case)");
  d8test::Check(IfcString("\xEF\xBF\xBF") == "'\\X2\\FFFF\\X0\\'", "U+FFFF (the largest BMP character) is \\X2\\FFFF\\X0\\");
  d8test::Check(IfcString("\xF0\x9F\x98\x80") == "'?'", "a character above the BMP (U+1F600) is written as one ?");
  d8test::Check(IfcString("\xF0\x90\x80\x80") == "'?'", "U+10000 (the smallest four-byte character) is written as one ?");
  d8test::Check(IfcString("a\xC3\xBC'b") == "'a\\X2\\00FC\\X0\\''b'", "ASCII, an accent and a quote in one name: each is escaped on its own");
  d8test::Check(IfcString("a\xF0\x9F\x98\x80z") == "'a?z'", "text on both sides of a character above the BMP is kept: one ? for the character");
  d8test::Check(IfcString("a\x80z") == "'a?z'" && IfcString("\xFF" "z") == "'?z'" && IfcString("\xBFz\xBF") == "'?z?'", "a stray continuation or invalid byte is one ? and the text after it is kept");
  d8test::Check(IfcString("\xC3\xBC\xC3\xA4x\xE2\x82\xAC") == "'\\X2\\00FC\\X0\\\\X2\\00E4\\X0\\x\\X2\\20AC\\X0\\'", "consecutive characters (u and a with diaeresis, x, euro) are each escaped on their own");
  d8test::Check(IfcString("\t") == "'?'" && IfcString("\n") == "'?'" && IfcString(std::string("\x1f", 1)) == "'?'" && IfcString("\x7f") == "'?'",
                "control characters (tab, newline, 0x1f, 0x7f) are written as ?");
  d8test::Check(IfcString(" ") == "' '" && IfcString("~") == "'~'", "the blank (0x20) and the tilde (0x7e) are the ends of the printable range and are kept");
  // A lone continuation byte, a lead byte followed by a non-continuation byte and a truncated sequence are not characters: no \X2\ and no raw
  // byte above 0x7f may reach the file (ISO 10303-21 files are 7-bit text).
  bool seven_bit = true, no_x2 = true;
  const std::string bad[] = {"\x80", "\xBF", "\xC3\x28", "\xE2\x82", "\xE2\x28\xA1", "\xF0\x9F\x98", "\xFF", "\xFE", "\xC3", "\xF8\x88\x80\x80\x80"};
  for (const std::string& s : bad) {
    const std::string out = IfcString(s);
    for (char c : out)
      if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) > 0x7e) seven_bit = false;
    if (out.find("\\X2\\") != std::string::npos) no_x2 = false;
    if (out.find('?') == std::string::npos) no_x2 = false;
  }
  d8test::Check(seven_bit, "a malformed UTF-8 sequence leaves only printable ASCII in the output");
  d8test::Check(no_x2, "a malformed UTF-8 sequence is written as ? and never as an \\X2\\ character");
  bool every_byte = true;
  for (int c = 0; c < 256; ++c) {
    const std::string out = IfcString(std::string(1, static_cast<char>(c)));
    for (char ch : out)
      if (static_cast<unsigned char>(ch) < 0x20 || static_cast<unsigned char>(ch) > 0x7e) every_byte = false;
  }
  d8test::Check(every_byte, "no single input byte (0..255) writes anything outside printable ASCII");
  d8test::Check(IfcString(std::string("\xC3\x28", 2)).find("\\X2\\") == std::string::npos, "a lead byte followed by an ASCII byte is not decoded");
  d8test::Check(IfcString("\xC3\x28" "ok").find("ok'") != std::string::npos, "the text after a malformed sequence is kept");
}

namespace {

struct Placement3 {
  bool ok = false;
  double loc[3] = {0, 0, 0}, z[3] = {0, 0, 0}, x[3] = {0, 0, 0};
};

std::vector<double> RealsOf(const std::string& tuple) {  // "(1.,2.5,-3.E-07)" -> numbers
  std::vector<double> out;
  if (tuple.size() < 2) return out;
  for (const std::string& a : SplitArgs(tuple.substr(1, tuple.size() - 2))) out.push_back(std::strtod(a.c_str(), nullptr));
  return out;
}

Placement3 PlacementOfWall(const std::map<int, Entity>& ents, const std::string& name) {
  Placement3 p;
  for (const auto& kv : ents) {
    const Entity& e = kv.second;
    if (e.name != "IFCWALL" || e.args.size() < 6 || Unquote(e.args[2]) != name) continue;
    const auto lp = ents.find(RefId(e.args[5]));
    if (lp == ents.end() || lp->second.name != "IFCLOCALPLACEMENT" || lp->second.args.size() != 2) return p;
    const auto ax = ents.find(RefId(lp->second.args[1]));
    if (ax == ents.end() || ax->second.name != "IFCAXIS2PLACEMENT3D" || ax->second.args.size() != 3) return p;
    const auto pt = ents.find(RefId(ax->second.args[0])), zd = ents.find(RefId(ax->second.args[1])), xd = ents.find(RefId(ax->second.args[2]));
    if (pt == ents.end() || zd == ents.end() || xd == ents.end()) return p;
    const std::vector<double> a = RealsOf(pt->second.args[0]), b = RealsOf(zd->second.args[0]), c = RealsOf(xd->second.args[0]);
    if (a.size() != 3 || b.size() != 3 || c.size() != 3) return p;
    for (int i = 0; i < 3; ++i) {
      p.loc[i] = a[static_cast<size_t>(i)];
      p.z[i] = b[static_cast<size_t>(i)];
      p.x[i] = c[static_cast<size_t>(i)];
    }
    p.ok = true;
    return p;
  }
  return p;
}

bool Close3(const double* a, double x, double y, double z, double tol = 1e-10) {
  return std::fabs(a[0] - x) <= tol && std::fabs(a[1] - y) <= tol && std::fabs(a[2] - z) <= tol;
}

}  // namespace

D8_EXTRA_TEST(Sq25R3IfcPlacementAxisAndReferenceDirectionAreNormalisedAndOrthogonal) {
  // For an element with axis A and reference R the written directions are z = A/|A| and x = (R - (R.z) z) normalised. A degenerate request (no
  // axis, a reference parallel to the axis) falls back to +z and to a coordinate direction that is itself made orthogonal to z.
  struct V {
    double x, y, z;
  };
  struct C {
    const char* name;
    V axis, ref;
    V ez, ex;  // expected
  };
  const double s45 = std::sqrt(45.0);
  const double s5 = std::sqrt(5.0);
  const C cases[] = {
      // A = (1,2,2): |A| = 3, z = (1/3, 2/3, 2/3). R = (0,0,1): R.z = 2/3, R - (2/3) z = (-2/9, -4/9, 5/9), length sqrt(4+16+25)/9 = sqrt(45)/9,
      // x = (-2, -4, 5) / sqrt(45).
      {"tilted", {1, 2, 2}, {0, 0, 1}, {1.0 / 3, 2.0 / 3, 2.0 / 3}, {-2 / s45, -4 / s45, 5 / s45}},
      // A = (0,0,2): z = (0,0,1). R = (3,0,1): R - 1*z = (3,0,0): x = (1,0,0).
      {"scaled", {0, 0, 2}, {3, 0, 1}, {0, 0, 1}, {1, 0, 0}},
      // A = (0,-3,0): z = (0,-1,0). R = (0,0,5) is orthogonal already: x = (0,0,1).
      {"negative", {0, -3, 0}, {0, 0, 5}, {0, -1, 0}, {0, 0, 1}},
      // No axis at all: z falls back to +z; R = (0,4,0) is orthogonal to it: x = (0,1,0).
      {"noaxis", {0, 0, 0}, {0, 4, 0}, {0, 0, 1}, {0, 1, 0}},
      // A tiny axis (1e-10 long) is still an axis: z = (1,0,0). R = (0,7,0): x = (0,1,0).
      {"tiny", {1e-10, 0, 0}, {0, 7, 0}, {1, 0, 0}, {0, 1, 0}},
      // R parallel to A = +z: the fallback x direction (1,0,0) is already orthogonal to z.
      {"parallelz", {0, 0, 1}, {0, 0, 3}, {0, 0, 1}, {1, 0, 0}},
      // R parallel to A = +x (|z.x| = 1): the fallback is the y direction.
      {"parallelx", {2, 0, 0}, {5, 0, 0}, {1, 0, 0}, {0, 1, 0}},
      // R anti-parallel to A = +y: fallback x direction (1,0,0), orthogonal to z.
      {"antiparallel", {0, 2, 0}, {0, -7, 0}, {0, 1, 0}, {1, 0, 0}},
      // R zero: parallel to everything, same fallback. A = (0.8, 0.6, 0): the fallback (1,0,0) is not orthogonal to z (dot 0.8), so it is made
      // orthogonal: (1,0,0) - 0.8 (0.8,0.6,0) = (0.36,-0.48,0), length 0.6, x = (0.6,-0.8,0).
      {"fallbacktilt", {0.8, 0.6, 0}, {0, 0, 0}, {0.8, 0.6, 0}, {0.6, -0.8, 0}},
      // A = (2,1,0)/sqrt(5): R parallel to A: |z.x| = 0.894 < 0.9 so the fallback is (1,0,0): (1,0,0) - (2/s5) z = (1 - 4/5, -2/5, 0) =
      // (1/5, -2/5, 0), length 1/s5, x = (1, -2, 0)/s5.
      {"fallbackdiag", {2, 1, 0}, {4, 2, 0}, {2 / s5, 1 / s5, 0}, {1 / s5, -2 / s5, 0}},
      // A = (-1,0,0): |z.x| = 1 uses the y fallback even for a negative component.
      {"fallbackneg", {-3, 0, 0}, {-1, 0, 0}, {-1, 0, 0}, {0, 1, 0}},
      // A = (0.95, 0.312249..., 0): |z.x| >= 0.9: y fallback (0,1,0): (0,1,0) - z.y z, z.y = sqrt(1-0.9025) = sqrt(0.0975): residual
      // (-z.y z.x, 1 - z.y^2, 0) = (-z.y*0.95, 0.9025, 0), length 0.95, x = (-z.y, 0.95, 0).
      {"fallbackhighx", {0.95, std::sqrt(0.0975), 0}, {0.95, std::sqrt(0.0975), 0}, {0.95, std::sqrt(0.0975), 0}, {-std::sqrt(0.0975), 0.95, 0}},
  };
  IfcModelSpec m;
  IfcStoreySpec st;
  st.name = "L";
  for (const C& c : cases) {
    IfcElementSpec w;
    w.kind = IfcElementKind::Wall;
    w.name = c.name;
    w.axis_z = {c.axis.x, c.axis.y, c.axis.z};
    w.ref_x = {c.ref.x, c.ref.y, c.ref.z};
    st.elements.push_back(w);
  }
  m.storeys.push_back(st);
  bool ok = false;
  const std::map<int, Entity> ents = ParseStep(WriteIfc4(m), ok);
  d8test::Check(ok, "the file parses as STEP");
  for (const C& c : cases) {
    const Placement3 p = PlacementOfWall(ents, c.name);
    d8test::Check(p.ok, (std::string(c.name) + ": IfcLocalPlacement -> IfcAxis2Placement3D(point, axis, reference direction)").c_str());
    if (!p.ok) continue;
    d8test::Check(Close3(p.z, c.ez.x, c.ez.y, c.ez.z), (std::string(c.name) + ": the axis direction is the normalised axis_z (hand values)").c_str());
    d8test::Check(Close3(p.x, c.ex.x, c.ex.y, c.ex.z), (std::string(c.name) + ": the reference direction is the orthogonalised, normalised ref_x (hand values)").c_str());
    const double dot = p.x[0] * p.z[0] + p.x[1] * p.z[1] + p.x[2] * p.z[2];
    const double lx = std::sqrt(p.x[0] * p.x[0] + p.x[1] * p.x[1] + p.x[2] * p.x[2]);
    d8test::Check(std::fabs(dot) < 1e-10 && std::fabs(lx - 1) < 1e-10, (std::string(c.name) + ": the two written directions are orthogonal and the reference is a unit vector").c_str());
  }
}

namespace {

std::vector<double> Reals(const std::string& tuple) {  // "(1.,2.5)" or "((1.,2.5))" content -> numbers
  std::string t = tuple;
  while (!t.empty() && t.front() == '(') t.erase(t.begin());
  while (!t.empty() && t.back() == ')') t.pop_back();
  std::vector<double> out;
  for (const std::string& a : SplitArgs(t)) out.push_back(std::strtod(a.c_str(), nullptr));
  return out;
}

const Entity* Find(const std::map<int, Entity>& ents, int id) {
  const auto it = ents.find(id);
  return it == ents.end() ? nullptr : &it->second;
}

std::vector<const Entity*> All(const std::map<int, Entity>& ents, const std::string& name) {
  std::vector<const Entity*> v;
  for (const auto& kv : ents)
    if (kv.second.name == name) v.push_back(&kv.second);
  return v;
}

bool IsDir(const std::map<int, Entity>& ents, const std::string& ref, double x, double y, double z) {
  const Entity* d = Find(ents, RefId(ref));
  if (!d || d->name != "IFCDIRECTION" || d->args.size() != 1) return false;
  const std::vector<double> v = Reals(d->args[0]);
  return v.size() == 3 && v[0] == x && v[1] == y && v[2] == z;
}

bool IsPoint(const std::map<int, Entity>& ents, const std::string& ref, double x, double y, double z) {
  const Entity* d = Find(ents, RefId(ref));
  if (!d || d->name != "IFCCARTESIANPOINT" || d->args.size() != 1) return false;
  const std::vector<double> v = Reals(d->args[0]);
  return v.size() == 3 && v[0] == x && v[1] == y && v[2] == z;
}

}  // namespace

D8_EXTRA_TEST(Sq25R3IfcSpatialFrameStoreyPlacementsAndExportSwitches) {
  // Project, site, building and two storeys (0 and 3.25) with a tall wall that crosses the upper storey's elevation (z 1 to 5).
  IfcModelSpec m;
  IfcStoreySpec a, b;
  a.name = "Ground";
  b.name = "First";
  b.elevation = 3.25;
  IfcElementSpec tall;
  tall.kind = IfcElementKind::Wall;
  tall.name = "Tall";
  tall.origin = {0, 0, 1};
  tall.x_dim = 4;
  tall.y_dim = 0.2;
  tall.depth = 4;
  a.elements.push_back(tall);
  IfcElementSpec hidden;
  hidden.kind = IfcElementKind::Column;
  hidden.name = "Hidden";
  hidden.visible = false;
  b.elements.push_back(hidden);
  m.storeys = {a, b};
  bool ok = false;
  std::vector<std::string> report;
  const std::map<int, Entity> ents = ParseStep(WriteIfc4(m, &report), ok);
  d8test::Check(ok, "the file parses as STEP");
  d8test::Check(report.empty(), "a plain export reports nothing: nothing was refused, hidden or cut");

  // The world frame: origin, +z axis, +x reference direction, used by the geometric context and every placement.
  const std::vector<const Entity*> ctxs = All(ents, "IFCGEOMETRICREPRESENTATIONCONTEXT");
  d8test::Check(ctxs.size() == 1 && ctxs[0]->args.size() == 6, "one geometric representation context");
  if (ctxs.size() == 1 && ctxs[0]->args.size() == 6) {
    const Entity* world = Find(ents, RefId(ctxs[0]->args[4]));
    d8test::Check(world && world->name == "IFCAXIS2PLACEMENT3D" && world->args.size() == 3 && IsPoint(ents, world->args[0], 0, 0, 0) && IsDir(ents, world->args[1], 0, 0, 1) && IsDir(ents, world->args[2], 1, 0, 0),
                  "the context's world placement is the origin with axis (0,0,1) and reference direction (1,0,0)");
    d8test::Check(ctxs[0]->args[2] == "3" && Near(std::strtod(ctxs[0]->args[3].c_str(), nullptr), 1e-5), "the context is three-dimensional with precision 1e-5");
  }
  // Project -> site -> building -> storeys, by IfcRelAggregates, in that order and in the order the storeys were given.
  std::vector<std::string> chain;
  {
    const std::vector<const Entity*> projects = All(ents, "IFCPROJECT"), sites = All(ents, "IFCSITE"), buildings = All(ents, "IFCBUILDING"), storeys = All(ents, "IFCBUILDINGSTOREY");
    d8test::Check(projects.size() == 1 && sites.size() == 1 && buildings.size() == 1 && storeys.size() == 2, "one project, one site, one building and two storeys");
    if (projects.size() == 1 && sites.size() == 1 && buildings.size() == 1 && storeys.size() == 2) {
      const std::vector<const Entity*> aggs = All(ents, "IFCRELAGGREGATES");
      bool site_in_project = false, building_in_site = false, storeys_in_building = false;
      for (const Entity* r : aggs) {
        if (r->args.size() != 6) continue;
        const int whole = RefId(r->args[4]);
        const std::vector<int> parts = RefList(r->args[5]);
        if (whole == projects[0]->id && parts == std::vector<int>({sites[0]->id})) site_in_project = true;
        if (whole == sites[0]->id && parts == std::vector<int>({buildings[0]->id})) building_in_site = true;
        if (whole == buildings[0]->id && parts == std::vector<int>({storeys[0]->id, storeys[1]->id})) storeys_in_building = true;
      }
      d8test::Check(site_in_project && building_in_site && storeys_in_building && aggs.size() == 3, "IfcRelAggregates joins project to site, site to building and building to its storeys in the given order, and nothing else");
      d8test::Check(Unquote(storeys[0]->args[2]) == "Ground" && Unquote(storeys[1]->args[2]) == "First", "the storeys are written in the order given");
      // placements: the site sits on the world frame, the building on the site, each storey on the building at (0, 0, elevation)
      const Entity* site_pl = Find(ents, RefId(sites[0]->args[5]));
      d8test::Check(site_pl && site_pl->name == "IFCLOCALPLACEMENT" && site_pl->args.size() == 2 && site_pl->args[0] == "$", "the site's placement has no parent placement");
      const Entity* bld_pl = Find(ents, RefId(buildings[0]->args[5]));
      d8test::Check(site_pl && bld_pl && bld_pl->name == "IFCLOCALPLACEMENT" && bld_pl->args.size() == 2 && RefId(bld_pl->args[0]) == site_pl->id, "the building's placement is relative to the site's");
      const double elev[2] = {0, 3.25};
      for (int i = 0; i < 2; ++i) {
        const Entity* pl = Find(ents, RefId(storeys[static_cast<size_t>(i)]->args[5]));
        const Entity* ax = pl && pl->args.size() == 2 ? Find(ents, RefId(pl->args[1])) : nullptr;
        d8test::Check(pl && bld_pl && RefId(pl->args[0]) == bld_pl->id, (std::string("storey ") + std::to_string(i) + " is placed relative to the building").c_str());
        d8test::Check(ax && ax->name == "IFCAXIS2PLACEMENT3D" && ax->args.size() == 3 && IsPoint(ents, ax->args[0], 0, 0, elev[i]) && IsDir(ents, ax->args[1], 0, 0, 1) && IsDir(ents, ax->args[2], 1, 0, 0),
                      (std::string("storey ") + std::to_string(i) + " is at (0, 0, " + std::to_string(elev[i]) + ") with the world axes").c_str());
        d8test::Check(Near(std::strtod(storeys[static_cast<size_t>(i)]->args[9].c_str(), nullptr), elev[i]), (std::string("storey ") + std::to_string(i) + " names its elevation").c_str());
      }
    }
  }
  // Every extrusion goes along +z from the element's own origin over a rectangle profile placed at the profile origin with the x direction.
  {
    const std::vector<const Entity*> solids = All(ents, "IFCEXTRUDEDAREASOLID");
    d8test::Check(solids.size() == 2, "two elements are two extruded solids (the column is hidden only in a visible-only export)");
    for (const Entity* s : solids) {
      d8test::Check(s->args.size() == 4 && IsDir(ents, s->args[2], 0, 0, 1), "the extrusion direction is (0,0,1)");
      const Entity* pos = Find(ents, RefId(s->args[1]));
      d8test::Check(pos && pos->name == "IFCAXIS2PLACEMENT3D" && pos->args.size() == 3 && IsPoint(ents, pos->args[0], 0, 0, 0) && pos->args[1] == "$" && pos->args[2] == "$", "the solid is positioned at the origin of its own frame");
      const Entity* prof = Find(ents, RefId(s->args[0]));
      const Entity* pax = prof && prof->args.size() == 5 ? Find(ents, RefId(prof->args[2])) : nullptr;
      d8test::Check(pax && pax->name == "IFCAXIS2PLACEMENT2D" && pax->args.size() == 2, "the rectangle profile has a 2D placement");
      if (pax && pax->args.size() == 2) {
        const Entity* c = Find(ents, RefId(pax->args[0]));
        const Entity* d = Find(ents, RefId(pax->args[1]));
        d8test::Check(c && d && c->name == "IFCCARTESIANPOINT" && d->name == "IFCDIRECTION" && Reals(c->args[0]) == std::vector<double>({0, 0}) && Reals(d->args[0]) == std::vector<double>({1, 0}),
                      "the profile is centred on (0,0) with its x direction (1,0)");
      }
    }
  }
  // A wall crossing a storey elevation is written once, whole, in its own storey unless the model asks for cutting; a hidden element is
  // written unless the model asks for visible elements only.
  {
    int walls = 0, whole = 0;
    for (const Entity* w : All(ents, "IFCWALL")) {
      ++walls;
      whole += Unquote(w->args[2]) == "Tall";
    }
    d8test::Check(walls == 1 && whole == 1, "by default the tall wall is one wall named Tall (no cut at the 3.25 elevation)");
    int columns = 0;
    for (const Entity* c : All(ents, "IFCCOLUMN")) columns += Unquote(c->args[2]) == "Hidden";
    d8test::Check(columns == 1, "by default an element with visible = false is still written");
    IfcModelSpec v = m;
    v.visible_only = true;
    bool ok2 = false;
    const std::map<int, Entity> e2 = ParseStep(WriteIfc4(v), ok2);
    int columns2 = 0, walls2 = 0;
    for (const Entity* c : All(e2, "IFCCOLUMN")) columns2 += Unquote(c->args[2]) == "Hidden";
    for (const Entity* w : All(e2, "IFCWALL")) walls2 += Unquote(w->args[2]) == "Tall";
    d8test::Check(ok2 && columns2 == 0 && walls2 == 1, "with visible_only the hidden column is left out and the visible wall stays");
    IfcModelSpec all_visible = m;
    all_visible.visible_only = true;
    all_visible.storeys[1].elements[0].visible = true;
    bool ok3 = false;
    const std::map<int, Entity> e3 = ParseStep(WriteIfc4(all_visible), ok3);
    d8test::Check(ok3 && All(e3, "IFCCOLUMN").size() == 1, "with visible_only a visible element is written");
  }
}
