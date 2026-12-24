// SQ14 interop squad: a file naming standard built from ordered attributes and applied to folders (file_naming.h).
//
// Row D8-FORMA-DATA-0012 (a file naming standard built from ordered attributes, after the ISO 19650 series, applied to selected folders)
//   -> Sq14InteropNamingBuildParse, Sq14InteropNamingStandardChecks, Sq14InteropNamingApplyToFolder
//
// ORACLE. The UK national annex to ISO 19650-2 names a file Project-Originator-Volume-Level-Type-Role-Number (seven fields joined by hyphens, e.g.
// PRJ-ABC-ZZ-01-DR-A-0001.dwg); the expected names below are written out by hand from that field order, the length ranges and character classes stated in
// file_naming.h (project 2-6, originator 3-6, volume 2, level 2, type 2, role 1-2 letters, number 4 digits; upper case letters and digits), and the counting
// rule of the folder operation (numbers count from `first` per folder, skipping a number whose full name is already there, in the byte order of the old
// names). The folder tests run on real temporary folders and read the result back from the file system.
//
// Clauses:
//  n1 BuildName joins the field values in the standard's order with the separator and appends the extension; every value is checked against its length range,
//     character classes and code list (limits on both sides of each range); a missing value, a bad extension and an invalid standard fail with a message;
//  n2 ParseName is the inverse: exactly as many parts as fields, each valid, the extension from the last dot kept; wrong part counts, empty parts, lower case and
//     wrong lengths fail; Build and Parse round trip;
//  n3 ValidateStandard refuses no fields, repeated or empty keys, a separator that cannot be in a file name, empty length ranges, fields that allow no character
//     and codes that do not fit their field;
//  n4 applying to a folder: files that already follow the standard are kept and their names stay taken; the others get the common values and the next free
//     number (zero padded, counted from `first`, in the order of the old names, one counter per folder) with their own extension; a rename is read back from the
//     disk with its content; a second run changes nothing; dry runs change nothing; subfolders only when asked, with their own numbering; folders themselves are
//     not renamed; missing or invalid common values, a counter field that is not all digits, a negative first number, a number that outgrows the field and a
//     missing folder fail with a message, the first of them before anything is renamed.
// ============================================================================================================================================
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <unistd.h>

#include "dino8/kernel/file_naming.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
namespace fs = std::filesystem;
using Values = std::map<std::string, std::string>;

Values Good() { return {{"project", "PRJ"}, {"originator", "ABC"}, {"volume", "ZZ"}, {"level", "01"}, {"type", "DR"}, {"role", "A"}, {"number", "0001"}}; }

std::string Name(const NamingStandard& s, const Values& v, const std::string& ext, std::string* err = nullptr) {
  std::string out = "<failed>";
  BuildName(s, v, ext, out, err);
  return out;
}

D8_EXTRA_TEST(Sq14InteropNamingBuildParse) {
  const NamingStandard s = Iso19650Standard();
  std::string err;
  d8test::Check(ValidateStandard(s, &err) && s.fields.size() == 7 && s.separator == '-', "naming: the ISO 19650 standard has seven fields joined by a hyphen");
  const char* keys[7] = {"project", "originator", "volume", "level", "type", "role", "number"};
  bool order = true;
  for (size_t i = 0; i < 7; ++i) order = order && s.fields[i].key == keys[i];
  d8test::Check(order, "naming: the fields are project, originator, volume, level, type, role, number, in that order");
  d8test::Check(Name(s, Good(), ".dwg") == "PRJ-ABC-ZZ-01-DR-A-0001.dwg" && Name(s, Good(), "") == "PRJ-ABC-ZZ-01-DR-A-0001" && Name(s, Good(), ".gz") == "PRJ-ABC-ZZ-01-DR-A-0001.gz" && Name(s, Good(), ".") == "PRJ-ABC-ZZ-01-DR-A-0001.", "naming: PRJ-ABC-ZZ-01-DR-A-0001 with the extension appended (none, .dwg, .gz, a bare dot)");
  // Each field at its limits: {key, valid values, invalid values}.
  struct Limit { const char* key; std::vector<std::string> valid, invalid; };
  const Limit limits[] = {
      {"project", {"P1", "PRJ", "PRJ123", "00", "AB12CD"}, {"", "P", "PRJ1234", "prj", "Prj", "PR-", "PR J", "PRJ_1", "P\xC3\x89"}},
      {"originator", {"ABC", "ABCDEF", "A1B", "123"}, {"", "AB", "ABCDEFG", "abc", "AB C", "A-B"}},
      {"volume", {"ZZ", "01", "A1", "XX"}, {"", "Z", "ZZZ", "zz", "Z-"}},
      {"level", {"00", "01", "B1", "ZZ", "99"}, {"", "0", "001", "b1", "-1"}},
      {"type", {"DR", "M3", "SH", "99"}, {"", "D", "DRW", "dr", "D R"}},
      {"role", {"A", "S", "AB", "Z"}, {"", "ABC", "a", "1", "A1", "ab"}},
      {"number", {"0001", "9999", "0000", "1234"}, {"", "001", "00001", "A001", "000a", "-001", "1 23"}}};
  int badValid = 0, badInvalid = 0;
  for (const Limit& l : limits) {
    for (const std::string& v : l.valid) {
      Values vals = Good();
      vals[l.key] = v;
      std::string built;
      if (!BuildName(s, vals, ".pdf", built) || built.find(v) == std::string::npos) ++badValid;
    }
    for (const std::string& v : l.invalid) {
      Values vals = Good();
      vals[l.key] = v;
      std::string built = "kept", e;
      if (BuildName(s, vals, ".pdf", built, &e) || built != "kept" || e.find(l.key) == std::string::npos) ++badInvalid;
    }
  }
  d8test::Check(badValid == 0 && badInvalid == 0, "naming: every field accepts values on both limits of its length range and character classes and refuses the values just outside, naming the field in the message");
  // Missing value, extra key, extension.
  Values missing = Good();
  missing.erase("level");
  std::string e1, e2, e3, e4, e5;
  std::string out;
  Values extra = Good();
  extra["comment"] = "ignored";
  d8test::Check(!BuildName(s, missing, ".dwg", out, &e1) && e1.find("level") != std::string::npos && BuildName(s, extra, ".dwg", out) && out == "PRJ-ABC-ZZ-01-DR-A-0001.dwg", "naming: a missing value fails with the field's name, an extra key is ignored");
  d8test::Check(!BuildName(s, Good(), "dwg", out, &e2) && !e2.empty() && !BuildName(s, Good(), "/x.dwg", out, &e3) && !e3.empty() && !BuildName(s, Good(), ".a/b", out, &e4) && !e4.empty() && !BuildName(s, Good(), ".tar.gz", out, &e5) && !e5.empty(), "naming: an extension that does not start with a dot, holds a slash or has a second dot is refused");
  // n2: parse.
  Values v;
  std::string ext;
  d8test::Check(ParseName(s, "PRJ-ABC-ZZ-01-DR-A-0001.dwg", v, ext) && ext == ".dwg" && v == Good(), "naming: a conforming name is parsed into its seven values and the extension");
  d8test::Check(ParseName(s, "PRJ-ABC-ZZ-01-DR-A-0001", v, ext) && ext.empty() && v == Good(), "naming: a name without extension parses with an empty extension");
  d8test::Check(ParseName(s, "AB-ABCDEF-01-B1-M3-AB-9999.gz", v, ext) && ext == ".gz" && v["project"] == "AB" && v["originator"] == "ABCDEF" && v["role"] == "AB" && v["number"] == "9999" && v["level"] == "B1", "naming: the extension is what follows the last dot");
  const char* const bad[] = {"", "x", "PRJ-ABC-ZZ-01-DR-A.dwg", "PRJ-ABC-ZZ-01-DR-A-0001-X.dwg", "PRJ--ZZ-01-DR-A-0001.dwg", "PRJ-ABC-ZZ-01-DR-A-0001-.dwg", "-PRJ-ABC-ZZ-01-DR-A-0001.dwg", "prj-ABC-ZZ-01-DR-A-0001.dwg",
                             "PRJ-ABC-ZZ-01-DR-A-001.dwg", "PRJ-ABC-ZZ-01-DR-A-00001.dwg", "PRJ-ABC-ZZ-1-DR-A-0001.dwg", "PRJ_ABC_ZZ_01_DR_A_0001.dwg", "PRJ-ABC-ZZ-01-DR-1-0001.dwg", "PRJ-ABC-ZZ-01-DR-A-0001.tar.dwg.x-y", "PRJ-ABC-ZZ-01-DR-A-0001.tar.gz"};
  int parsed = 0;
  for (const char* b : bad) {
    Values vv = {{"keep", "me"}};
    std::string ee, ex = "keep";
    if (ParseName(s, b, vv, ex, &ee) || ee.empty() || vv.size() != 1 || ex != "keep") ++parsed;
  }
  d8test::Check(parsed == 0, "naming: names with too few or too many parts, empty parts, lower case, wrong lengths, another separator or letters in the number are refused with a message and leave the output alone");
  // Round trip over a grid of values.
  int rt = 0;
  for (const std::string& p : {std::string("PR"), std::string("PRJ123")}) {
    for (const std::string& r : {std::string("A"), std::string("AB")}) {
      for (const std::string& n : {std::string("0000"), std::string("0420")}) {
        Values vals = Good();
        vals["project"] = p;
        vals["role"] = r;
        vals["number"] = n;
        Values back;
        std::string back_ext, built;
        if (!BuildName(s, vals, ".ifc", built) || !ParseName(s, built, back, back_ext) || back != vals || back_ext != ".ifc") ++rt;
      }
    }
  }
  d8test::Check(rt == 0, "naming: building and parsing round trip for short and long projects and roles and numbers");
}

D8_EXTRA_TEST(Sq14InteropNamingStandardChecks) {
  std::string err;
  {
    // Lower-case letters are accepted from a to z inclusive when the field allows them, and a is rejected when it does not.
    NamingStandard lo;
    lo.fields = {NameField{"k", 2, 8, false, true, false, {}}};
    std::string out, e2;
    d8test::Check(BuildName(lo, {{"k", "azbyz"}}, ".x", out, &e2) && out == "azbyz.x" && BuildName(lo, {{"k", "zz"}}, "", out, &e2) && out == "zz" && !BuildName(lo, {{"k", "aZ"}}, "", out, &e2) && !BuildName(lo, {{"k", "a1"}}, "", out, &e2),
                  "naming: a lower-case-only field accepts a through z including z and refuses upper-case letters and digits");
    NamingStandard badStd;
    std::map<std::string, std::string> vals;
    std::string ext, e3;
    d8test::Check(!ParseName(badStd, "PRJ-ABC-ZZ-01-DR-A-0001.dwg", vals, ext, &e3) && !e3.empty(), "naming: ParseName on an invalid standard fails with a message");
  }
  NamingStandard s = Iso19650Standard();
  d8test::Check(ValidateStandard(s), "naming standard: the default is valid");
  struct Case { const char* what; std::function<void(NamingStandard&)> f; bool valid; };
  const Case cases[] = {
      {"no fields", [](NamingStandard& x) { x.fields.clear(); }, false},
      {"repeated key", [](NamingStandard& x) { x.fields[1].key = "project"; }, false},
      {"empty key", [](NamingStandard& x) { x.fields[2].key.clear(); }, false},
      {"separator dot", [](NamingStandard& x) { x.separator = '.'; }, false},
      {"separator slash", [](NamingStandard& x) { x.separator = '/'; }, false},
      {"separator backslash", [](NamingStandard& x) { x.separator = '\\'; }, false},
      {"separator control", [](NamingStandard& x) { x.separator = '\t'; }, false},
      {"separator NUL", [](NamingStandard& x) { x.separator = '\0'; }, false},
      {"separator underscore", [](NamingStandard& x) { x.separator = '_'; }, true},
      {"minimum 0", [](NamingStandard& x) { x.fields[0].min_len = 0; }, false},
      {"maximum below minimum", [](NamingStandard& x) { x.fields[0].min_len = 5; x.fields[0].max_len = 4; }, false},
      {"minimum equals maximum", [](NamingStandard& x) { x.fields[0].min_len = 4; x.fields[0].max_len = 4; }, true},
      {"no character class", [](NamingStandard& x) { x.fields[3].upper = x.fields[3].lower = x.fields[3].digits = false; }, false},
      {"code too long", [](NamingStandard& x) { x.fields[4].codes = {"DR", "DRW"}; }, false},
      {"code with a character the field forbids", [](NamingStandard& x) { x.fields[4].codes = {"dr"}; }, false},
      {"codes that fit", [](NamingStandard& x) { x.fields[4].codes = {"DR", "M3"}; }, true}};
  int wrong = 0;
  std::string wrongWhat;
  for (const Case& c : cases) {
    NamingStandard x = Iso19650Standard();
    c.f(x);
    std::string e;
    if (ValidateStandard(x, &e) != c.valid || (!c.valid && e.empty())) {
      ++wrong;
      wrongWhat += std::string(c.what) + "; ";
    }
    std::string out;
    if (!c.valid && BuildName(x, Good(), ".dwg", out)) {
      ++wrong;
      wrongWhat += std::string(c.what) + " (build); ";
    }
  }
  d8test::Check(wrong == 0, wrongWhat.empty() ? "naming standard: no fields, repeated or empty keys, bad separators, empty ranges, no character class and codes that do not fit are refused, the valid variants accepted, and nothing is built from an invalid standard" : wrongWhat.c_str());
  // A custom standard: two fields, underscore separator, a code list, lower case allowed.
  NamingStandard c;
  c.separator = '_';
  c.fields = {NameField{"zone", 2, 4, true, true, false, {}}, NameField{"kind", 2, 2, true, false, false, {"DR", "MO"}}, NameField{"seq", 3, 3, false, false, true, {}}};
  Values vals = {{"zone", "Ab"}, {"kind", "MO"}, {"seq", "007"}};
  std::string out, e;
  d8test::Check(ValidateStandard(c) && BuildName(c, vals, ".rvt", out) && out == "Ab_MO_007.rvt", "naming standard: a custom standard with another separator, mixed case letters and a code list builds Ab_MO_007.rvt");
  vals["kind"] = "XX";
  d8test::Check(!BuildName(c, vals, ".rvt", out, &e) && e.find("kind") != std::string::npos && e.find("codes") != std::string::npos, "naming standard: a value that is not in the code list is refused naming the field");
  vals["kind"] = "dr";
  d8test::Check(!BuildName(c, vals, ".rvt", out), "naming standard: a code compares exactly, case included");
  NamingStandard mixed = c;
  mixed.fields[1].lower = true;  // lower case letters are allowed in kind, but the codes are DR and MO
  vals["kind"] = "dr";
  d8test::Check(ValidateStandard(mixed) && !BuildName(mixed, vals, ".rvt", out, &e) && e.find("codes") != std::string::npos && (vals["kind"] = "DR", BuildName(mixed, vals, ".rvt", out)) && out == "Ab_DR_007.rvt",
                "naming standard: with lower case letters allowed in the field a lower case dr still is not the code DR");
  Values pv;
  std::string pext;
  d8test::Check(ParseName(c, "Zone_DR_123.pdf", pv, pext) && pv["zone"] == "Zone" && pv["kind"] == "DR" && pv["seq"] == "123" && pext == ".pdf" && !ParseName(c, "Zone-DR-123.pdf", pv, pext) && !ParseName(c, "Zone_XX_123.pdf", pv, pext),
                "naming standard: parsing follows the separator and the code list");
}

std::string ReadAll(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

void Put(const fs::path& p, const std::string& content) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary) << content;
}

std::set<std::string> Listing(const fs::path& dir) {
  std::set<std::string> s;
  for (const auto& e : fs::directory_iterator(dir)) s.insert(e.path().filename().string() + (e.is_directory() ? "/" : ""));
  return s;
}

fs::path Fresh(const char* leaf) {
  const fs::path d = fs::temp_directory_path() / ("d8_sq14n_" + std::to_string(static_cast<long>(getpid())) + "_" + leaf);
  std::error_code ec;
  fs::remove_all(d, ec);
  fs::create_directories(d);
  return d;
}

D8_EXTRA_TEST(Sq14InteropNamingApplyToFolder) {
  const NamingStandard s = Iso19650Standard();
  Values common = Good();
  common.erase("number");
  const fs::path dir = Fresh("apply");
  Put(dir / "a.dwg", "content a");
  Put(dir / "a2.dwg", "content a2");
  Put(dir / "b.pdf", "content b");
  Put(dir / "c.ifc", "content c");
  Put(dir / "d", "content d");
  Put(dir / "PRJ-ABC-ZZ-01-DR-A-0002.dwg", "already named");
  Put(dir / "sub" / "x.dwg", "content x");
  FolderReport rep;
  // Dry run first: the report is the plan, the disk does not change.
  const std::set<std::string> before = Listing(dir);
  d8test::Check(ApplyNamingToFolder(s, dir.string(), common, "number", 1, false, true, rep) && rep.renamed.size() == 5 && Listing(dir) == before && rep.kept.size() == 1, "folder naming: a dry run reports the five renames and the kept file and changes nothing on disk");
  // Real run. Old names in byte order: a.dwg, a2.dwg, b.pdf, c.ifc, d. 0002.dwg is taken: a.dwg -> 0001.dwg, a2.dwg -> 0003.dwg (0002.dwg is taken), b.pdf -> 0004, c.ifc -> 0005, d -> 0006.
  d8test::Check(ApplyNamingToFolder(s, dir.string(), common, "number", 1, false, false, rep) && rep.error.empty(), "folder naming: the folder is processed");
  const std::string P = "PRJ-ABC-ZZ-01-DR-A-";
  const std::vector<std::pair<std::string, std::string>> want = {{"a.dwg", P + "0001.dwg"}, {"a2.dwg", P + "0003.dwg"}, {"b.pdf", P + "0004.pdf"}, {"c.ifc", P + "0005.ifc"}, {"d", P + "0006"}};
  bool planOk = rep.renamed.size() == 5;
  for (size_t i = 0; planOk && i < 5; ++i) planOk = fs::path(rep.renamed[i].from).filename() == want[i].first && fs::path(rep.renamed[i].to).filename() == want[i].second && fs::path(rep.renamed[i].to).parent_path() == dir;
  d8test::Check(planOk, "folder naming: the old names are taken in byte order and get 0001, 0003 (0002.dwg is taken), 0004, 0005 and 0006 with their own extensions (none for d)");
  d8test::Check(rep.kept.size() == 1 && fs::path(rep.kept[0]).filename() == P + "0002.dwg", "folder naming: the file that already follows the standard is kept");
  const std::set<std::string> after = Listing(dir);
  const std::set<std::string> expect = {P + "0001.dwg", P + "0002.dwg", P + "0003.dwg", P + "0004.pdf", P + "0005.ifc", P + "0006", "sub/"};
  d8test::Check(after == expect, "folder naming: the folder holds exactly the seven new names and the untouched subfolder");
  d8test::Check(ReadAll(dir / (P + "0001.dwg")) == "content a" && ReadAll(dir / (P + "0003.dwg")) == "content a2" && ReadAll(dir / (P + "0004.pdf")) == "content b" && ReadAll(dir / (P + "0005.ifc")) == "content c" && ReadAll(dir / (P + "0006")) == "content d" &&
                    ReadAll(dir / (P + "0002.dwg")) == "already named" && ReadAll(dir / "sub" / "x.dwg") == "content x",
                "folder naming: every file carries its own content under its new name, the kept file and the subfolder are untouched");
  // Idempotent.
  FolderReport again;
  d8test::Check(ApplyNamingToFolder(s, dir.string(), common, "number", 1, false, false, again) && again.renamed.empty() && again.kept.size() == 6 && Listing(dir) == expect, "folder naming: a second run renames nothing and keeps all six");
  // Recursive: the subfolder numbers from 1 on its own.
  FolderReport rec;
  d8test::Check(ApplyNamingToFolder(s, dir.string(), common, "number", 1, true, false, rec) && rec.renamed.size() == 1 && fs::path(rec.renamed[0].to) == dir / "sub" / (P + "0001.dwg") && ReadAll(dir / "sub" / (P + "0001.dwg")) == "content x" && !fs::exists(dir / "sub" / "x.dwg"),
                "folder naming: with recursion the subfolder's file is numbered from 1 in its own folder");
  // Numbers count per folder: two files in the root and one in the subfolder, run recursively.
  const fs::path dr = Fresh("perfolder");
  Put(dr / "k1.txt", "k1");
  Put(dr / "k2.txt", "k2");
  Put(dr / "sub" / "m.txt", "m");
  Put(dr / "sub" / "deeper" / "n.txt", "n");
  FolderReport rpf;
  d8test::Check(ApplyNamingToFolder(s, dr.string(), common, "number", 1, true, false, rpf) && rpf.renamed.size() == 4 && fs::exists(dr / (P + "0001.txt")) && fs::exists(dr / (P + "0002.txt")) && fs::exists(dr / "sub" / (P + "0001.txt")) &&
                    fs::exists(dr / "sub" / "deeper" / (P + "0001.txt")) && ReadAll(dr / "sub" / (P + "0001.txt")) == "m" && ReadAll(dr / "sub" / "deeper" / (P + "0001.txt")) == "n",
                "folder naming: with recursion every folder counts from the first number again (root 0001 and 0002, sub 0001, sub/deeper 0001)");
  // The first number and zero.
  const fs::path d2 = Fresh("first");
  Put(d2 / "p.txt", "p");
  Put(d2 / "q.txt", "q");
  FolderReport r2;
  d8test::Check(ApplyNamingToFolder(s, d2.string(), common, "number", 0, false, false, r2) && Listing(d2) == std::set<std::string>({P + "0000.txt", P + "0001.txt"}) && ReadAll(d2 / (P + "0000.txt")) == "p", "folder naming: counting from 0 gives 0000 and 0001");
  // Overflow: 9999 fits, 10000 does not; the first file is renamed, the second left.
  const fs::path d3 = Fresh("overflow");
  Put(d3 / "m.txt", "m");
  Put(d3 / "n.txt", "n");
  FolderReport r3;
  d8test::Check(!ApplyNamingToFolder(s, d3.string(), common, "number", 9999, false, false, r3) && !r3.error.empty() && r3.renamed.size() == 1 && Listing(d3) == std::set<std::string>({P + "9999.txt", "n.txt"}), "folder naming: a number that outgrows the field stops the run with a message after the files that fit");
  // Refusals before anything happens.
  const fs::path d4 = Fresh("refuse");
  Put(d4 / "r.txt", "r");
  const std::set<std::string> untouched = Listing(d4);
  Values noRole = common;
  noRole.erase("role");
  Values badRole = common;
  badRole["role"] = "a";
  Values badNumberInCommon = common;
  badNumberInCommon["number"] = "xx";  // the counter value from `common` is replaced anyway
  struct Case { const char* what; Values common; std::string counter; long first; std::string folder; bool ok; };
  const Case cases[] = {
      {"missing common value", noRole, "number", 1, d4.string(), false},
      {"invalid common value", badRole, "number", 1, d4.string(), false},
      {"counter is not a field", common, "nope", 1, d4.string(), false},
      {"counter takes letters", Good(), "project", 1, d4.string(), false},
      {"counter takes letters (role)", Good(), "role", 1, d4.string(), false},
      {"negative first number", common, "number", -1, d4.string(), false},
      {"folder does not exist", common, "number", 1, (d4 / "missing").string(), false},
      {"a file is not a folder", common, "number", 1, (d4 / "r.txt").string(), false},
      {"the counter value in common is ignored", badNumberInCommon, "number", 1, d4.string(), true}};
  int wrong = 0;
  std::string wrongWhat;
  for (const Case& c : cases) {
    FolderReport r;
    const bool got = ApplyNamingToFolder(s, c.folder, c.common, c.counter, c.first, false, true, r);
    if (got != c.ok || (!c.ok && (r.error.empty() || !r.renamed.empty())) || Listing(d4) != untouched) {
      ++wrong;
      wrongWhat += std::string(c.what) + "; ";
    }
  }
  d8test::Check(wrong == 0, wrongWhat.empty() ? "folder naming: a missing or invalid common value, a counter that is not a digit field, a negative first number and a folder that is not there fail with a message and no rename (checked in dry runs and on disk)" : wrongWhat.c_str());
  // Directories are processed in the byte order of their paths: the report lists the folder itself, then sub/a, then sub/b, whatever order the file system lists them in.
  const fs::path dro = fs::temp_directory_path() / ("d8_sq14nm_ord_" + std::to_string(getpid()));
  fs::remove_all(dro);
  fs::create_directories(dro / "b");
  fs::create_directories(dro / "a");
  Put(dro / "b" / "q.txt", "1");
  Put(dro / "a" / "q.txt", "2");
  Put(dro / "q.txt", "3");
  FolderReport rord;
  const bool okOrd = ApplyNamingToFolder(s, dro.string(), common, "number", 1, true, true, rord);
  d8test::Check(okOrd && rord.renamed.size() == 3 && fs::path(rord.renamed[0].from) == dro / "q.txt" && fs::path(rord.renamed[1].from) == dro / "a" / "q.txt" && fs::path(rord.renamed[2].from) == dro / "b" / "q.txt",
                "folder naming: the folder itself and its subfolders are reported in the byte order of their paths");
  fs::remove_all(dro);
  // An invalid standard fails too.
  NamingStandard bad = s;
  bad.fields.clear();
  FolderReport rb;
  d8test::Check(!ApplyNamingToFolder(bad, d4.string(), common, "number", 1, false, false, rb) && !rb.error.empty() && Listing(d4) == untouched, "folder naming: an invalid standard fails before anything is renamed");
}

}  // namespace
