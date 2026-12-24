// SQ6 cad squad: archiving and transmitting a sheet set (kernel header cad2d_pkg.h). The oracle is the file system itself: the archived files must have the same relative paths and the same bytes, which the test
// reads back and compares with what it wrote, and the transmittal text is the example written out by hand.
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_pkg.h"
#include "test_registry.h"

namespace {

namespace c2 = dino8::kernel::cad2d;
namespace fs = std::filesystem;

void Wr(const fs::path& p, const std::string& t) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f << t;
}
std::string Rd(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

// D8-AUTOCAD-SHEETSET-0007: "Publish a sheet set or saved sheet selection to DWF, DWFx, PDF or plotter, transmit it, and archive it to a folder as a package." (Narrowed to the transmittal report and the archive folder; publishing to the output
// formats and the plotter is a separate row.)
// Sheets A.dwg (3 bytes) and sub/B.dwg (4 bytes); B needs refs/x.dwg (5 bytes) and fonts/f.shx (2 bytes). The transmittal lists A.dwg, then sub/B.dwg with its two needs in sorted order, and "Files in package: 4". Archiving to a new folder copies the
// four files with the same relative paths and bytes and writes archive_manifest.txt with the lines "A.dwg 3", "fonts/f.shx 2", "refs/x.dwg 5", "sub/B.dwg 4" (sorted). With fonts/f.shx absent the archive reports it missing (not ok) but still copies the other three.
// Refused with nothing copied: a path that leaves the folder ("../evil.dwg", an absolute path), a destination that already holds files, a destination inside the sheet set folder, a base folder that does not exist.
D8_EXTRA_TEST(Sq6CadSheetSetArchive) {
  const fs::path root = fs::temp_directory_path() / ("d8_sq6_cad_pkg_" + std::to_string(static_cast<long long>(std::hash<std::string>()(std::string(__TIME__) + "pkg"))));
  fs::remove_all(root);
  const fs::path base = root / "set", dest = root / "archive";
  Wr(base / "A.dwg", "AAA");
  Wr(base / "sub" / "B.dwg", "BBBB");
  Wr(base / "refs" / "x.dwg", "XXXXX");
  Wr(base / "fonts" / "f.shx", "FF");
  const std::vector<std::string> sheets = {"A.dwg", "sub/B.dwg"};
  const std::map<std::string, std::vector<std::string>> deps = {{"sub/B.dwg", {"refs/x.dwg", "fonts/f.shx", "refs/x.dwg"}}};
  d8test::Check(c2::TransmittalReport(sheets, deps) == "Transmittal\nA.dwg\nsub/B.dwg\n  needs fonts/f.shx\n  needs refs/x.dwg\nFiles in package: 4\n" && c2::TransmittalReport({}, {}) == "Transmittal\nFiles in package: 0\n", "transmittal: the sheets with their sorted needs, each file counted once");
  const c2::ArchiveResult r = c2::ArchiveSheetSet(base.string(), sheets, deps, dest.string());
  d8test::Check(r.ok && r.error.empty() && r.missing.empty() && r.copied.size() == 4 && r.copied[0] == "A.dwg" && r.copied[1] == "fonts/f.shx" && r.copied[2] == "refs/x.dwg" && r.copied[3] == "sub/B.dwg", "archive: four files are copied, listed in sorted order");
  d8test::Check(Rd(dest / "A.dwg") == "AAA" && Rd(dest / "sub" / "B.dwg") == "BBBB" && Rd(dest / "refs" / "x.dwg") == "XXXXX" && Rd(dest / "fonts" / "f.shx") == "FF" && Rd(base / "A.dwg") == "AAA", "archive: the relative paths and the bytes are kept, the originals are untouched");
  d8test::Check(Rd(dest / "archive_manifest.txt") == "A.dwg 3\nfonts/f.shx 2\nrefs/x.dwg 5\nsub/B.dwg 4\n", "archive: the manifest lists each file with its size");
  d8test::Check(!c2::ArchiveSheetSet(base.string(), sheets, deps, dest.string()).ok && c2::ArchiveSheetSet(base.string(), sheets, deps, dest.string()).error.find("not empty") != std::string::npos, "archive: a destination that already holds files is refused");
  const fs::path dest2 = root / "archive2";
  fs::remove(base / "fonts" / "f.shx");
  const c2::ArchiveResult part = c2::ArchiveSheetSet(base.string(), sheets, deps, dest2.string());
  d8test::Check(!part.ok && part.missing.size() == 1 && part.missing[0] == "fonts/f.shx" && part.copied.size() == 3 && fs::exists(dest2 / "refs" / "x.dwg") && !fs::exists(dest2 / "fonts" / "f.shx") && Rd(dest2 / "archive_manifest.txt") == "A.dwg 3\nrefs/x.dwg 5\nsub/B.dwg 4\n",
                "archive: a missing dependency is reported, the other three files are still archived");
  const fs::path dest3 = root / "archive3";
  const c2::ArchiveResult up = c2::ArchiveSheetSet(base.string(), {"../evil.dwg"}, {}, dest3.string());
  const c2::ArchiveResult abs = c2::ArchiveSheetSet(base.string(), {(base / "A.dwg").string()}, {}, dest3.string());
  const c2::ArchiveResult dep_up = c2::ArchiveSheetSet(base.string(), {"A.dwg"}, {{"A.dwg", {"sub/../../x"}}}, dest3.string());
  d8test::Check(!up.ok && up.copied.empty() && !abs.ok && abs.copied.empty() && !dep_up.ok && dep_up.copied.empty() && !fs::exists(dest3), "archive: a path that leaves the sheet set folder, an absolute path and a dependency that leaves it are refused with nothing copied");
  const c2::ArchiveResult inside = c2::ArchiveSheetSet(base.string(), sheets, deps, (base / "out").string());
  const c2::ArchiveResult nobase = c2::ArchiveSheetSet((root / "nope").string(), sheets, deps, (root / "archive4").string());
  d8test::Check(!inside.ok && inside.copied.empty() && !fs::exists(base / "out") && !nobase.ok && !fs::exists(root / "archive4"), "archive: a destination inside the sheet set folder and a base folder that does not exist are refused");
  // H7 hardening. Oracles by hand (clauses of the row, expectations written before the code runs).
  // (1) A destination that exists but holds nothing is fine ("already holds files" is the refusal): with fonts/f.shx back, archiving all four files into the empty folder archive5 copies them.
  // (2) A destination that only shares a name prefix with the sheet set folder is not inside it: set2 next to set is allowed.
  // (3) The transmittal lists the sheets in the order given: with sub/B.dwg first, then A.dwg, where B needs refs/x.dwg and fonts/f.shx and A needs refs/x.dwg, the text is "Transmittal", "sub/B.dwg", "  needs fonts/f.shx",
  //     "  needs refs/x.dwg", "A.dwg", "  needs refs/x.dwg", "Files in package: 4" (sub/B, A, fonts/f, refs/x: the shared need counts once).
  // (4) Only the needs of the sheets being archived come along: an entry for another drawing, other.dwg, with needs refs/x.dwg adds nothing when only A.dwg is archived: copied is {A.dwg} alone and refs/x.dwg is absent.
  Wr(base / "fonts" / "f.shx", "FF");
  const fs::path empty_dest = root / "archive5";
  fs::create_directories(empty_dest);
  const c2::ArchiveResult into_empty = c2::ArchiveSheetSet(base.string(), sheets, deps, empty_dest.string());
  d8test::Check(into_empty.ok && into_empty.copied.size() == 4 && Rd(empty_dest / "fonts" / "f.shx") == "FF" && Rd(empty_dest / "archive_manifest.txt") == "A.dwg 3\nfonts/f.shx 2\nrefs/x.dwg 5\nsub/B.dwg 4\n", "archive: a destination folder that exists but is empty is accepted");
  const fs::path sibling = root / "set2";
  const c2::ArchiveResult next_to = c2::ArchiveSheetSet(base.string(), sheets, deps, sibling.string());
  d8test::Check(next_to.ok && next_to.copied.size() == 4 && fs::exists(sibling / "A.dwg"), "archive: a folder next to the sheet set folder whose name starts with the same letters is not inside it");
  const std::map<std::string, std::vector<std::string>> two_needs = {{"sub/B.dwg", {"refs/x.dwg", "fonts/f.shx"}}, {"A.dwg", {"refs/x.dwg"}}};
  d8test::Check(c2::TransmittalReport({"sub/B.dwg", "A.dwg"}, two_needs) == "Transmittal\nsub/B.dwg\n  needs fonts/f.shx\n  needs refs/x.dwg\nA.dwg\n  needs refs/x.dwg\nFiles in package: 4\n", "transmittal: the sheets stay in the order given and a shared need counts once");
  const std::map<std::string, std::vector<std::string>> with_other = {{"other.dwg", {"refs/x.dwg"}}};
  const fs::path dest6 = root / "archive6";
  const c2::ArchiveResult only_a = c2::ArchiveSheetSet(base.string(), {"A.dwg"}, with_other, dest6.string());
  d8test::Check(only_a.ok && only_a.copied.size() == 1 && only_a.copied[0] == "A.dwg" && !fs::exists(dest6 / "refs" / "x.dwg") && c2::TransmittalReport({"A.dwg"}, with_other) == "Transmittal\nA.dwg\nFiles in package: 1\n",
                "archive: only the needs of the sheets being archived come along");
  fs::remove_all(root);
}

}  // namespace
