// SQ12 interop squad: the mesh file writers report a write failure (Mesh::Save3ds, SaveAmf, SaveGts, SaveVrml, SaveCollada, SaveX3d).
//
// Rows: the export and file-format rows of the six formats (D8-RHINO-CENSUS-0327, 0329, 0338, 0359, D8-SKETCHUP-CENSUS-0461, 0462, 0470,
// D8-ARCHICAD-CENSUS-0308, D8-BLENDER-CENSUS-2303, 0209) -> Sq12InteropMeshWritersFullDevice
//
// ORACLE. POSIX: the device /dev/full accepts the open and refuses every write with ENOSPC ("no space left on device"). A writer that returns a success
// result after a failed write would leave a truncated or empty file behind a report of success, which is the failure the export statements rule out. The
// mesh is a grid of 40 x 40 quads (1681 vertices), so every one of the six files is far larger than the buffer of a standard output stream (8 KiB) and
// a failed write is certain to surface before the stream is closed; the same mesh written to a temporary file (negative control) succeeds and is larger
// than 8 KiB. On a system without /dev/full the test checks only the negative control.
//
// Clause: x1 each of the six writers returns Result::Failed for /dev/full and Result::Ok for a temporary file, for the same mesh.
// ============================================================================================================================================
#include <array>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "sq8_interop_helpers.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Mesh;
using dino8::kernel::Result;
using sq8i::TempPath;

Mesh Grid(int n) {
  std::vector<std::array<double, 3>> pts;
  std::vector<std::vector<int>> faces;
  for (int j = 0; j <= n; ++j)
    for (int i = 0; i <= n; ++i) pts.push_back({0.37 * i + 0.001 * j, 0.41 * j, 0.01 * ((i * 7 + j * 3) % 11)});
  for (int j = 0; j < n; ++j)
    for (int i = 0; i < n; ++i) faces.push_back({j * (n + 1) + i, j * (n + 1) + i + 1, (j + 1) * (n + 1) + i + 1, (j + 1) * (n + 1) + i});
  return sq8i::MakeMesh(pts, faces);
}

}  // namespace

D8_EXTRA_TEST(Sq12InteropMeshWritersFullDevice) {
  const Mesh m = Grid(40);
  struct W {
    const char* name;
    std::function<Result(const std::string&)> save;
  };
  const W writers[] = {
      {"3ds", [&](const std::string& p) { return m.Save3ds(p); }},       {"amf", [&](const std::string& p) { return m.SaveAmf(p); }},
      {"gts", [&](const std::string& p) { return m.SaveGts(p); }},       {"vrml", [&](const std::string& p) { return m.SaveVrml(p); }},
      {"collada", [&](const std::string& p) { return m.SaveCollada(p); }}, {"x3d", [&](const std::string& p) { return m.SaveX3d(p); }},
  };
  const bool have_full = std::filesystem::exists("/dev/full");
  for (const W& w : writers) {
    const std::string path = TempPath(std::string("sq12_full_") + w.name + ".out");
    const bool ok = w.save(path) == Result::Ok;
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    std::remove(path.c_str());
    d8test::Check(ok && !ec && size > 8192, (std::string("full-device x1: ") + w.name + " writes the 40 x 40 grid to a temporary file (negative control, file above 8 KiB)").c_str());
    if (have_full) d8test::Check(w.save("/dev/full") == Result::Failed, (std::string("full-device x1: ") + w.name + " reports failure when the device refuses the write").c_str());
  }
}
