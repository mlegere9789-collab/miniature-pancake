// SQ19 interop squad: link paths (link_paths.h): storing where a linked file is as a path relative to the file that links it, resolving it again,
// and re-pointing it when a folder moved.
//
// Rows (all four share these tests):
//   D8-REVIT-CENSUS-0348   link path type "relative": the path is stored relative to the host file
//   D8-BLENDER-CENSUS-2393 file references stored relative to the .blend file ("//" prefix)
//   D8-BLENDER-PAIN-0045   library references by project-relative identity, so that moving a project keeps its links
//   D8-ENSCAPE-REQ-0017    library paths in one project-relative setting that repairs itself when folders move
//   -> Sq19InteropLinkRelativeForms, Sq19InteropLinkResolveAndMove, Sq19InteropLinkBlendPrefix, Sq19InteropLinkMoveOnDisk, Sq19InteropLinkRepairSearch
//
// ORACLE. A relative path from the folder of a host file to a target is the climb "../" out of the host folder up to the common folder, then the way down to
// the target; that is the textbook definition and the same value std::filesystem::path::lexically_relative gives. Two ways to check it, neither using the
// code under test: (1) a table of cases worked out by hand below (each expected string is derived from the two paths in the comment next to it), (2) the C++
// standard library's lexically_relative over every pair of a 3-letter tree (3200 pairs). A real file tree on disk is moved with rename() and the stored text is
// resolved again; existence is asked of the file system, not of the code under test. Blend-relative text is the relative path with "//" in front (Blender's
// convention for paths relative to the .blend file).
//
// Clauses:
//  l1 relative text for sibling, sub folder, parent, cousin, the folder itself, the host itself, from and to the root; inputs with "\", ".", "..", doubled
//     slashes are normalised first; ".." at the root is dropped; names are compared with case (/p/lib vs /p/Lib differ), a drive letter without case;
//  l2 refusals: a relative host or target, a different drive letter, a different network share, a root against a drive; nothing is written to the output,
//     the message is not empty;
//  l3 equal to lexically_relative for all 3200 pairs, and Resolve(host, Make(host, target)) == target for each;
//  l4 Resolve: sub folder, "../x", climbing past the root stays at the root, an absolute path is only normalised, "." and "" give the host folder, a relative host is refused;
//  l5 moving host and target together keeps the stored text and the resolved path follows (also from a drive-letter machine to a Unix machine); moving only
//     the host changes what the text names;
//  l6 blend form: "//" + relative; reading it back; text that does not start with "//x" is only normalised; "///x" is no prefix;
//  l7 on disk: after renaming the folder that holds the project and its library, every stored link still names an existing file; after moving only the
//     project, links into the project still exist and the link that left it is reported not found;
//  l8 repair: an existing target is Found and untouched; a moved one is Moved with a relative text that exists; the candidate that shares more trailing parts
//     wins; equal shares are Ambiguous (sorted list, text unchanged); no candidate is Missing; the depth limit counts levels below the search root; a list
//     of links is repaired in order, each on its own.
// ============================================================================================================================================
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <unistd.h>

#include "dino8/kernel/link_paths.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
namespace fs = std::filesystem;

std::string Make(const std::string& host, const std::string& target) {
  std::string out = "<unchanged>", err;
  return MakeLinkRelative(host, target, out, &err) ? out : "<fail>";
}

std::string TempRoot(const char* leaf) {
  const std::string p = "/tmp/d8_sq19_link_" + std::to_string(static_cast<long>(getpid())) + "_" + leaf;
  std::error_code ec;
  fs::remove_all(p, ec);
  fs::create_directories(p);
  return p;
}

void Touch(const std::string& path) {
  fs::create_directories(fs::path(path).parent_path());
  std::ofstream(path) << "x";
}

}  // namespace

D8_EXTRA_TEST(Sq19InteropLinkRelativeForms) {
  using d8test::Check;
  // l1: hand-derived. Host folder = the host path without its last part.
  Check(Make("/p/a.rvt", "/p/x.rvt") == "x.rvt", "link: a sibling file is its bare name");
  Check(Make("/p/a.rvt", "/p/sub/x.rvt") == "sub/x.rvt", "link: a file in a sub folder");
  Check(Make("/p/a.rvt", "/x.rvt") == "../x.rvt", "link: a file in the parent of the host folder");
  Check(Make("/p/a.rvt", "/q/b/c.png") == "../q/b/c.png", "link: a cousin goes up one level and down two");
  Check(Make("/p/a.rvt", "/p") == ".", "link: the host folder itself is a dot");
  Check(Make("/p/a.rvt", "/p/a.rvt") == "a.rvt", "link: the host itself is its own name");
  Check(Make("/p/q/r/a.rvt", "/p/s/t.png") == "../../s/t.png", "link: two levels up then down");
  Check(Make("/p/q/r/a.rvt", "/z") == "../../../z", "link: three levels up to a file at the root");
  Check(Make("/a.rvt", "/b/c") == "b/c", "link: from a host at the root");
  Check(Make("/a.rvt", "/") == ".", "link: the root from a host at the root");
  Check(Make("/p/q/a.rvt", "/") == "../..", "link: the root from two levels down");
  Check(Make("/p//q/./r/../a.rvt", "\\p\\q\\lib\\x.dwg") == "lib/x.dwg", "link: doubled slashes, dots, double dots and backslashes are normalised first");
  Check(Make("/../p/a.rvt", "/p/x") == "x", "link: a double dot at the root of the host is dropped");
  Check(Make("/p/a.rvt", "/p/lib/../x") == "x", "link: a double dot inside the target is resolved");
  Check(Make("/p/lib/a", "/p/Lib/x") == "../Lib/x", "link: names are compared with case");
  Check(Make("/p/lib/a", "/p/lib2/x") == "../lib2/x", "link: a folder whose name only starts like the host folder is not the host folder");
  Check(Make("C:/proj/a.rvt", "c:/proj/lib/x.png") == "lib/x.png", "link: the drive letter is compared without case");
  Check(Make("C:/proj/a.rvt", "C:/other/x.png") == "../other/x.png", "link: another folder on the same drive");
  Check(Make("//srv/share/proj/a.rvt", "//srv/share/lib/b") == "../lib/b", "link: inside one network share");
  Check(Make("//srv/share/a", "//srv/share/b") == "b", "link: a host at the root of a share");
  Check(Make("//srv/share/a", "//srv/share") == "." && NormalizeLinkPath("//srv/share") == "//srv/share" && NormalizeLinkPath("//srv/share/") == "//srv/share" && IsAbsoluteLinkPath("//srv/share"),
        "link: a share alone is a root; the share folder from a file in it is a dot");
  Check(NormalizeLinkPath("//srv") == "/srv" && NormalizeLinkPath("//srv/share/x/../y") == "//srv/share/y", "link: a server name without a share is read as /srv; dots inside a share are resolved");

  // l2: refusals and the output left alone.
  Check(Make("C:/proj/a.rvt", "D:/proj/x.png") == "<fail>", "link: a different drive has no relative path");
  Check(Make("//srv/share/a", "//srv/other/b") == "<fail>", "link: a different share has no relative path");
  Check(Make("/srv/share/a", "//srv/share/b") == "<fail>", "link: a Unix root and a share are different roots");
  Check(Make("/p/a", "C:/p/b") == "<fail>", "link: a Unix root and a drive are different roots");
  Check(Make("p/a.rvt", "/p/x") == "<fail>", "link: a relative host is refused");
  Check(Make("/p/a.rvt", "x/y") == "<fail>", "link: a relative target is refused");
  Check(Make("C:dir/a", "/x") == "<fail>", "link: a drive letter without a slash is not a root");
  std::string out = "keep", err;
  Check(!MakeLinkRelative("p/a.rvt", "/p/x", out, &err) && out == "keep" && err.find("host") != std::string::npos, "link: a relative host says so");
  err.clear();
  Check(!MakeLinkRelative("/p/a.rvt", "x/y", out, &err) && out == "keep" && err.find("target") != std::string::npos, "link: a relative target says so");
  err.clear();
  Check(!MakeLinkRelative("/p/a", "D:/x", out, &err) && out == "keep" && !err.empty(), "link: a refusal leaves the output alone and says why");
  err.clear();
  Check(!MakeLinkRelative("C:/p/a", "/x", out, &err) && out == "keep" && !err.empty(), "link: a refusal for the root mismatch also says why");
  Check(MakeLinkRelative("/p/a", "/p/b", out) && out == "b", "link: the message pointer is optional");

  // l3: the standard library as the independent oracle over a 3-letter tree.
  std::vector<std::string> dirs = {""};  // "" is the root; then 3 + 9 + 27 folders of depth 1 to 3
  const char* names[3] = {"a", "b", "c"};
  size_t level_begin = 0;
  for (int d = 0; d < 3; ++d) {
    const size_t level_end = dirs.size();
    for (size_t i = level_begin; i < level_end; ++i)
      for (int k = 0; k < 3; ++k) dirs.push_back(dirs[i] + "/" + names[k]);
    level_begin = level_end;
  }
  std::vector<std::string> all = {"/"};
  for (const std::string& d : dirs)
    if (!d.empty()) all.push_back(d);
  int mismatches = 0, roundtrip = 0, pairs = 0;
  for (const std::string& hd : dirs) {
    const std::string host = hd + "/h.f";
    for (const std::string& t : all) {
      for (int leaf = 0; leaf < 2; ++leaf) {
        const std::string target = leaf ? (t == "/" ? "/t" : t + "/t") : t;
        const std::string want = fs::path(target).lexically_relative(fs::path(host).parent_path()).generic_string();
        const std::string got = Make(host, target);
        ++pairs;
        if (got != want) ++mismatches;
        if (ResolveLinkPath(host, got) != NormalizeLinkPath(target)) ++roundtrip;
      }
    }
  }
  Check(dirs.size() == 40 && all.size() == 40 && pairs == 3200, "link: the pair grid is 40 hosts by 80 targets");
  Check(mismatches == 0, "link: the relative text equals the standard library's lexically_relative for every pair");
  Check(roundtrip == 0, "link: resolving the relative text gives the target back for every pair");
}

D8_EXTRA_TEST(Sq19InteropLinkResolveAndMove) {
  using d8test::Check;
  // l4
  Check(ResolveLinkPath("/p/a.rvt", "sub/x") == "/p/sub/x", "resolve: a sub folder");
  Check(ResolveLinkPath("/p/a.rvt", "../x") == "/x", "resolve: one level up");
  Check(ResolveLinkPath("/p/a.rvt", "../../x") == "/x", "resolve: climbing past the root stays at the root");
  Check(ResolveLinkPath("/p/a.rvt", "/q/../r") == "/r", "resolve: an absolute path is only normalised");
  Check(ResolveLinkPath("/p/a.rvt", ".") == "/p", "resolve: a dot is the host folder");
  Check(ResolveLinkPath("/p/a.rvt", "") == "/p", "resolve: an empty text is the host folder");
  Check(ResolveLinkPath("C:/proj/a.rvt", "..\\lib\\x.png") == "C:/lib/x.png", "resolve: backslashes and a drive root");
  Check(ResolveLinkPath("//srv/share/p/a", "../../x") == "//srv/share/x", "resolve: climbing out of a share folder stops at the share");
  std::string err;
  Check(ResolveLinkPath("p/a.rvt", "x", &err).empty() && !err.empty(), "resolve: a relative host is refused with a message");
  Check(NormalizeLinkPath("a/../../b") == "../b" && NormalizeLinkPath("./") == "." && NormalizeLinkPath("/a/b/../..") == "/" && NormalizeLinkPath("C:/a/../..") == "C:",
        "normalize: leading double dots stay in a relative path, an empty result is a dot, a root stays a root");
  Check(IsAbsoluteLinkPath("/a") && IsAbsoluteLinkPath("C:/a") && IsAbsoluteLinkPath("//s/h/a") && IsAbsoluteLinkPath("c:\\a") && !IsAbsoluteLinkPath("a/b") && !IsAbsoluteLinkPath("C:a") && !IsAbsoluteLinkPath(""),
        "absolute: a slash, a drive and slash, a share; not a plain name, a bare drive prefix or the empty text");

  // l5: moving the host and the target together.
  std::string rel;
  Check(MakeLinkRelative("/old/proj/a.rvt", "/old/proj/lib/x.png", rel) && rel == "lib/x.png", "move: the stored text for a library in the project");
  Check(ResolveLinkPath("/new/place/proj/a.rvt", rel) == "/new/place/proj/lib/x.png", "move: the same text names the moved library after the project moved");
  Check(ResolveLinkPath("/old/a.rvt", rel) == "/old/lib/x.png" && ResolveLinkPath("/old/a.rvt", rel) != "/old/proj/lib/x.png",
        "move: moving only the host changes what the text names (negative control)");
  std::string rel2;
  Check(MakeLinkRelative("C:/Users/me/proj/a.rvt", "C:/Users/me/proj/lib/x.png", rel2) && rel2 == rel, "move: the text is the same on a drive-letter machine");
  Check(ResolveLinkPath("/home/you/proj/a.rvt", rel2) == "/home/you/proj/lib/x.png" && ResolveLinkPath("D:/work/proj/a.rvt", rel2) == "D:/work/proj/lib/x.png",
        "move: one stored text opens on a Unix machine and on another drive");
  std::string out_of_project;
  Check(MakeLinkRelative("/old/work/proj/a.rvt", "/old/work/shared/c.png", out_of_project) && out_of_project == "../shared/c.png" &&
            ResolveLinkPath("/new/work/proj/a.rvt", out_of_project) == "/new/work/shared/c.png",
        "move: a sibling folder of the project follows when both move together");
}

D8_EXTRA_TEST(Sq19InteropLinkBlendPrefix) {
  using d8test::Check;
  std::string out = "keep", err;
  Check(ToBlendRelative("/proj/scene.blend", "/proj/tex/a.png", out) && out == "//tex/a.png", "blend: a texture in a sub folder is //tex/a.png");
  Check(ToBlendRelative("/proj/scene.blend", "/shared/b.png", out) && out == "//../shared/b.png", "blend: a file beside the project folder is //../shared/b.png");
  Check(ToBlendRelative("/proj/scene.blend", "/proj/b.png", out) && out == "//b.png", "blend: a sibling file is //b.png");
  Check(ToBlendRelative("C:/proj/scene.blend", "c:/proj/tex/a.png", out) && out == "//tex/a.png", "blend: a drive-letter machine gives the same text");
  out = "keep";
  Check(!ToBlendRelative("C:/proj/scene.blend", "D:/a.png", out, &err) && out == "keep" && !err.empty(), "blend: another drive is refused and the output stays");
  Check(!ToBlendRelative("proj/scene.blend", "/a.png", out, &err) && out == "keep", "blend: a relative host is refused");
  Check(FromBlendRelative("/proj/scene.blend", "//tex/a.png") == "/proj/tex/a.png", "blend: reading //tex/a.png back");
  Check(FromBlendRelative("/proj/scene.blend", "//../shared/b.png") == "/shared/b.png", "blend: reading //../shared/b.png back");
  Check(FromBlendRelative("/new/proj/scene.blend", "//tex/a.png") == "/new/proj/tex/a.png", "blend: the same text after the project moved");
  Check(FromBlendRelative("/proj/scene.blend", "/abs/x/../y.png") == "/abs/y.png", "blend: absolute text without the prefix is only normalised");
  Check(FromBlendRelative("/proj/scene.blend", "///x") == "/x", "blend: three slashes are an absolute path, not the prefix");
  Check(FromBlendRelative("/proj/scene.blend", "tex/a.png") == "tex/a.png", "blend: plain relative text without the prefix is only normalised");
  Check(FromBlendRelative("/proj/scene.blend", "a/b.png") == "a/b.png" && FromBlendRelative("/proj/scene.blend", "x//y") == "x/y", "blend: a one-letter first folder followed by a slash is not the prefix");
  Check(FromBlendRelative("/proj/scene.blend", "//") == "/", "blend: the bare prefix is not a relative path");
  Check(FromBlendRelative("rel/s.blend", "//x", &err).empty() && !err.empty(), "blend: a relative host is refused for the prefix form");
  // round trip
  const char* targets[4] = {"/proj/tex/a.png", "/shared/b.png", "/proj/c.png", "/z/y/x.png"};
  int bad = 0;
  for (const char* t : targets) {
    std::string b;
    if (!ToBlendRelative("/proj/scene.blend", t, b) || FromBlendRelative("/proj/scene.blend", b) != t) ++bad;
  }
  Check(bad == 0, "blend: writing and reading back gives the target for four paths");
}

D8_EXTRA_TEST(Sq19InteropLinkMoveOnDisk) {
  using d8test::Check;
  const std::string base = TempRoot("move");
  const std::string work = base + "/work";
  Touch(work + "/proj/main.d8");
  Touch(work + "/proj/lib/a.png");
  Touch(work + "/proj/lib/sub/b.png");
  Touch(work + "/shared/c.png");
  const std::string host = work + "/proj/main.d8";
  std::string l1, l2, l3;
  Check(MakeLinkRelative(host, work + "/proj/lib/a.png", l1) && l1 == "lib/a.png" && MakeLinkRelative(host, work + "/proj/lib/sub/b.png", l2) && l2 == "lib/sub/b.png" &&
            MakeLinkRelative(host, work + "/shared/c.png", l3) && l3 == "../shared/c.png",
        "disk: the three stored texts");
  auto exists = [](const std::string& host_file, const std::string& rel) {
    std::error_code ec;
    return fs::exists(ResolveLinkPath(host_file, rel), ec);
  };
  Check(exists(host, l1) && exists(host, l2) && exists(host, l3), "disk: every stored link names an existing file before the move");
  // l7: move the whole folder that holds project and library
  const std::string work2 = base + "/work2";
  fs::rename(work, work2);
  const std::string host2 = work2 + "/proj/main.d8";
  Check(!exists(host, l1), "disk: the old place is empty (negative control)");
  Check(exists(host2, l1) && exists(host2, l2) && exists(host2, l3), "disk: after the folder with project and library moved, all three links name existing files");
  Check(ResolveLinkPath(host2, l3) == work2 + "/shared/c.png", "disk: the library outside the project resolves into the moved folder");
  // move only the project
  fs::create_directories(work2 + "/team");
  fs::rename(work2 + "/proj", work2 + "/team/proj");
  const std::string host3 = work2 + "/team/proj/main.d8";
  Check(exists(host3, l1) && exists(host3, l2), "disk: after moving only the project, links into the project still name existing files");
  Check(!exists(host3, l3), "disk: the link that left the project is reported as not found");
  const LinkRepair r = RepairLinkPath(host3, l3, work2, 4);
  Check(r.status == LinkStatus::Moved && r.relative == "../../shared/c.png" && exists(host3, r.relative), "disk: searching from the work folder re-points it to ../../shared/c.png");
  const LinkRepair ok = RepairLinkPath(host3, l1, work2, 4);
  Check(ok.status == LinkStatus::Found && ok.relative == l1 && ok.candidates.empty(), "disk: a link that still works is left alone");
  std::error_code ec;
  fs::remove_all(base, ec);
}

D8_EXTRA_TEST(Sq19InteropLinkRepairSearch) {
  using d8test::Check;
  const std::string R = TempRoot("repair");
  Touch(R + "/proj/main.d8");
  Touch(R + "/team/assets/libs/wood/w.txt");
  Touch(R + "/team/other/wood/w.txt");
  Touch(R + "/team/x/a/libs/wood/w.txt");
  Touch(R + "/team/readme.txt");
  Touch(R + "/a/b/c/deep1/f.txt");
  Touch(R + "/proj/keep/inplace.txt");
  Touch(R + "/team/other/inplace.txt");
  const std::string host = R + "/proj/main.d8";
  auto exists = [&](const std::string& rel) {
    std::error_code ec;
    return fs::exists(ResolveLinkPath(host, rel), ec);
  };
  // score: "libs/wood" shares wood+libs with team/x/a/libs/wood and team/assets/libs/wood (2) and only wood with team/other/wood (1): two best of equal score
  LinkRepair r = RepairLinkPath(host, "libs/wood", R, 8);
  Check(r.status == LinkStatus::Ambiguous && r.candidates.size() == 2 && r.candidates[0] == R + "/team/assets/libs/wood" && r.candidates[1] == R + "/team/x/a/libs/wood" && r.relative == "libs/wood",
        "repair: two candidates that share two trailing parts are ambiguous, sorted, and the text is unchanged");
  // "a/libs/wood" shares 3 parts with team/x/a/libs/wood, 2 with team/assets/libs/wood, 1 with team/other/wood
  r = RepairLinkPath(host, "a/libs/wood", R, 8);
  Check(r.status == LinkStatus::Moved && r.relative == "../team/x/a/libs/wood" && r.candidates.size() == 1 && r.candidates[0] == R + "/team/x/a/libs/wood" && exists(r.relative),
        "repair: the candidate that shares three trailing parts wins over those that share two or one");
  // leading ".." of the stored link are not parts: "../old/libs/wood" is [old, libs, wood]: team/assets/libs/wood shares 2, team/x/a/libs/wood shares 2 -> ambiguous
  r = RepairLinkPath(host, "../old/libs/wood", R, 8);
  Check(r.status == LinkStatus::Ambiguous && r.candidates.size() == 2, "repair: parts that are double dots do not count for the score");
  // a single part: all three wood folders share one part
  r = RepairLinkPath(host, "wood", R, 8);
  Check(r.status == LinkStatus::Ambiguous && r.candidates.size() == 3, "repair: with one part all three wood folders tie");
  // other/wood exists: Found even though other candidates exist
  r = RepairLinkPath(host, "../team/other/wood", R, 8);
  Check(r.status == LinkStatus::Found && r.relative == "../team/other/wood" && r.candidates.empty(), "repair: an existing target is Found and never replaced by a search hit");
  // a file that moved to a single place
  r = RepairLinkPath(host, "docs/readme.txt", R, 8);
  Check(r.status == LinkStatus::Moved && r.relative == "../team/readme.txt" && exists(r.relative), "repair: a moved file is found by its name");
  // nothing
  r = RepairLinkPath(host, "gone/nothing.txt", R, 8);
  Check(r.status == LinkStatus::Missing && r.candidates.empty() && r.relative == "gone/nothing.txt", "repair: no candidate is Missing and the text stays");
  r = RepairLinkPath(host, "", R, 8);
  Check(r.status == LinkStatus::Found, "repair: an empty text names the host folder, which exists");
  r = RepairLinkPath(R + "/no_such_folder/main.d8", ".", R, 8);
  Check(r.status == LinkStatus::Missing && r.candidates.empty() && r.relative == ".", "repair: a link with no name part whose folder does not exist is Missing");
  r = RepairLinkPath(R + "/no_such_folder/main.d8", "../..", R, 8);
  Check(r.status == LinkStatus::Found, "repair: a double-dot link that reaches an existing folder is Found");
  r = RepairLinkPath(host, "gone/nothing.txt", "", 8);
  Check(r.status == LinkStatus::Missing, "repair: an empty search root finds nothing");
  r = RepairLinkPath(host, "gone/nothing.txt", R + "/does_not_exist", 8);
  Check(r.status == LinkStatus::Missing, "repair: a search root that does not exist finds nothing");
  // depth: a/b/c/deep1 is level 4 below R
  r = RepairLinkPath(host, "old/deep1", R, 3);
  Check(r.status == LinkStatus::Missing, "repair: a folder four levels below the root is not found with depth 3");
  r = RepairLinkPath(host, "old/deep1", R, 4);
  Check(r.status == LinkStatus::Moved && r.relative == "../a/b/c/deep1" && exists(r.relative), "repair: it is found with depth 4");
  r = RepairLinkPath(host, "old/team", R, 1);
  Check(r.status == LinkStatus::Moved && r.relative == "../team", "repair: an entry directly in the search root is level 1");
  r = RepairLinkPath(host, "old/team", R, 0);
  Check(r.status == LinkStatus::Missing && r.relative == "old/team" && r.candidates.empty(), "repair: depth 0 looks at nothing below the root and leaves the text");
  r = RepairLinkPath(host, "old/team", R, -3);
  Check(r.status == LinkStatus::Missing && r.relative == "old/team", "repair: a negative depth looks at nothing either");
  // a list: each link on its own, in order
  const std::vector<LinkRepair> list = RepairLinkPaths(host, {"keep/inplace.txt", "a/libs/wood", "gone/nothing.txt", "wood"}, R, 8);
  // symbolic links to folders are not followed: a file that is only reachable through one is not found
  {
    const std::string outside = TempRoot("outside");
    Touch(outside + "/real/hidden/only_here.bin");
    std::error_code lec;
    fs::create_directory_symlink(outside + "/real", R + "/via_link", lec);
    Check(!lec && fs::exists(R + "/via_link/hidden/only_here.bin"), "repair: the symbolic link test folder is set up (the file exists through the link)");
    r = RepairLinkPath(host, "old/only_here.bin", R, 8);
    Check(r.status == LinkStatus::Missing && r.candidates.empty(), "repair: a file reachable only through a symbolic link is not found");
    r = RepairLinkPath(host, "old/only_here.bin", outside, 8);
    Check(r.status == LinkStatus::Moved && r.candidates.size() == 1, "repair: the same file is found when the real folder is the search root (negative control)");
    fs::remove(R + "/via_link", lec);
    fs::remove_all(outside, lec);
  }
  // a candidate on another root than the host has no relative path: listed, but Missing
  r = RepairLinkPath("D:/work/main.d8", "libs/wood", R, 8);
  Check(r.status == LinkStatus::Ambiguous && r.candidates.size() == 2, "repair: a drive-letter host with two candidates is ambiguous");
  r = RepairLinkPath("D:/work/main.d8", "a/libs/wood", R, 8);
  Check(r.status == LinkStatus::Missing && r.candidates.size() == 1 && r.candidates[0] == R + "/team/x/a/libs/wood" && r.relative == "a/libs/wood", "repair: one candidate on another root is listed but there is no relative path to it: Missing");
  Check(list.size() == 4 && list[0].status == LinkStatus::Found && list[1].status == LinkStatus::Moved && list[2].status == LinkStatus::Missing && list[3].status == LinkStatus::Ambiguous,
        "repair: a list of four library paths is repaired in order, each on its own");
  // an existing link to a file named like another candidate keeps its own place
  r = RepairLinkPath(host, "../team/other/inplace.txt", R, 8);
  Check(r.status == LinkStatus::Found, "repair: another file of the same name elsewhere does not matter when the target exists");
  r = RepairLinkPath(host, "moved/inplace.txt", R, 8);
  Check(r.status == LinkStatus::Ambiguous && r.candidates.size() == 2 && r.candidates[0] == R + "/proj/keep/inplace.txt", "repair: two files of the same name are ambiguous");
  std::error_code ec;
  fs::remove_all(R, ec);
}
