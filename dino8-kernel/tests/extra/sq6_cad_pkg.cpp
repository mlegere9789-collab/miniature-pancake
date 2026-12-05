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
  fs::remove_all(root);
}

}  // namespace
