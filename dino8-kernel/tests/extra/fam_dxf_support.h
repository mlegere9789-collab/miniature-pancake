// Shared checks of the DXF entity-record family (P0-6 pilot): the implementation under test is dino8::kernel::dxf Write
// and Read (src/dxf_doc.cpp). The expected files come from data/fam_dxf_entities_data.h, built by
// tools/xo/family_harness/gen_dxf_entities.py from the DXF file reference, never from this code.
#pragma once

#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/dxf_doc.h"
#include "fam_dxf_types.h"
#include "fam_harness.h"

namespace famdxf {

namespace dxf = dino8::kernel::dxf;
inline const char* const kVersion = "AC1015";

inline char TypeOf(int code) {  // value types of the reference's code ranges (as in the generator, transcribed again here)
  if (code <= 9) return 's';
  if (code <= 59) return 'd';
  if (code <= 79) return 'h';
  if (code >= 90 && code <= 99) return 'i';
  if (code >= 100 && code <= 105) return 's';
  if (code >= 110 && code <= 149) return 'd';
  if (code >= 210 && code <= 239) return 'd';
  if (code >= 270 && code <= 289) return 'h';
  if (code >= 300 && code <= 369) return 's';
  return '?';
}

inline dxf::File MakeFile(const Case& c, const Refusal* bad = nullptr) {
  dxf::File f;
  f.version = kVersion;
  dxf::Section ent;
  ent.name = "ENTITIES";
  for (std::size_t i = 0; i < c.n_groups; ++i) {
    dxf::Group g;
    g.code = c.groups[i].code;
    g.value = (bad && bad->index == static_cast<int>(i)) ? bad->bad : c.groups[i].value;
    ent.groups.push_back(g);
  }
  f.sections.push_back(ent);
  return f;
}

inline bool WriteCase(const Case& c, bool binary, const std::string& path, const Refusal* bad = nullptr) {
  dxf::WriteOptions o;
  o.binary = binary;
  return dxf::Write(path, MakeFile(c, bad), o) == dino8::kernel::Result::Ok;
}

inline void CheckAsciiLayout(const Row& row) {
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    const Case& c = row.cases[k];
    const std::string path = famh::TempPath("a.dxf");
    famh::Remove(path);
    const bool ok = WriteCase(c, false, path);
    d8test::Check(ok, famh::Where(row.id, c.label, "ASCII write accepted").c_str());
    famh::CheckBytes(row.id, c.label, "ASCII file equals the reference layout", famh::ReadBytes(path), std::string(c.ascii, c.ascii_len));
    famh::Remove(path);
  }
}

inline void CheckBinaryLayout(const Row& row) {
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    const Case& c = row.cases[k];
    const std::string path = famh::TempPath("b.dxf");
    famh::Remove(path);
    const bool ok = WriteCase(c, true, path);
    d8test::Check(ok, famh::Where(row.id, c.label, "binary write accepted").c_str());
    famh::CheckBytes(row.id, c.label, "binary file equals the reference layout", famh::ReadBytes(path),
                     std::string(reinterpret_cast<const char*>(c.bin), c.bin_len));
    famh::Remove(path);
  }
}

// Reads the expected files (the generator's bytes, not written by Write) and compares the ENTITIES groups with the table.
inline void CheckReadBackBytes(const Row& row, const Case& c, const char* label, const char* data, std::size_t len, bool binary,
                               const char* want_version = kVersion) {
  const std::string path = famh::TempPath(binary ? "rb.dxf" : "ra.dxf");
  {
    std::FILE* fp = std::fopen(path.c_str(), "wb");
    d8test::Check(fp != nullptr, famh::Where(row.id, label, "scratch file opened").c_str());
    if (!fp) return;
    std::fwrite(data, 1, len, fp);
    std::fclose(fp);
  }
  dxf::File got;
  std::string err;
  const bool ok = dxf::Read(path, got, &err) == dino8::kernel::Result::Ok;
  famh::Remove(path);
  d8test::Check(ok, famh::Where(row.id, label, binary ? "binary file read" : "ASCII file read").c_str());
  if (!ok) return;
  d8test::Check(got.version == want_version, famh::Where(row.id, label, "version read ($ACADVER, or the default when the file has no HEADER)").c_str());
  const dxf::Section* ent = got.Find("ENTITIES");
  d8test::Check(ent != nullptr, famh::Where(row.id, label, "ENTITIES section present").c_str());
  if (!ent) return;
  d8test::Check(ent->groups.size() == c.n_groups, famh::Where(row.id, label, "group count read back").c_str());
  for (std::size_t i = 0; i < c.n_groups && i < ent->groups.size(); ++i) {
    const Grp& w = c.groups[i];
    const dxf::Group& g = ent->groups[i];
    const std::string at = "group " + std::to_string(i) + " (code " + std::to_string(w.code) + ")";
    if (g.code != w.code) {
      d8test::Check(false, famh::Where(row.id, label, (at + ": code differs, got " + std::to_string(g.code)).c_str()).c_str());
      break;
    }
    const char t = TypeOf(w.code);
    if (t == 'd' && binary) {  // the binary file holds the IEEE value, its text is the shortest form: compare numbers
      famh::CheckNumber(row.id, label, at, std::strtod(g.value.c_str(), nullptr), std::strtod(w.value, nullptr), c.tol);
    } else if ((t == 'h' || t == 'i') && binary) {
      d8test::Check(std::strtoll(g.value.c_str(), nullptr, 10) == std::strtoll(w.value, nullptr, 10),
                    famh::Where(row.id, label, (at + ": integer value read back").c_str()).c_str());
    } else {
      const bool same = g.value == w.value;
      d8test::Check(same, famh::Where(row.id, label, (at + ": text read back" + (same ? "" : ", got '" + g.value + "'")).c_str()).c_str());
    }
  }
}

inline void CheckReadBack(const Row& row, bool binary) {
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    const Case& c = row.cases[k];
    if (binary) {
      CheckReadBackBytes(row, c, c.label, reinterpret_cast<const char*>(c.bin), c.bin_len, true);
      for (std::size_t t = 0; t < c.n_trunc; ++t) {
        const std::string path = famh::TempPath("rt.dxf");
        std::FILE* fp = std::fopen(path.c_str(), "wb");
        if (fp) {
          std::fwrite(c.bin, 1, c.trunc[t], fp);
          std::fclose(fp);
        }
        dxf::File got;
        std::string err;
        const bool ok = dxf::Read(path, got, &err) == dino8::kernel::Result::Ok;
        famh::Remove(path);
        const std::string what = "binary file cut inside a value after " + std::to_string(c.trunc[t]) + " bytes is refused";
        d8test::Check(fp != nullptr && !ok && !err.empty(), famh::Where(row.id, c.label, (what + ", with a message").c_str()).c_str());
      }
    } else {
      CheckReadBackBytes(row, c, c.label, c.ascii, c.ascii_len, false);
      const std::string alt = std::string(c.label) + "/alt spelling";
      CheckReadBackBytes(row, c, alt.c_str(), c.ascii_alt, c.ascii_alt_len, false, "AC1009");
    }
  }
}

// One value outside the type of its code, per type present in the case: both encodings refuse and make no file.
inline void CheckRefusals(const Row& row) {
  const Case& c = row.cases[0];
  for (int bin = 0; bin < 2; ++bin) {  // a target that cannot be created is refused too
    const std::string bad = famh::TempPath("nodir") + "/x.dxf";
    d8test::Check(!WriteCase(c, bin != 0, bad), famh::Where(row.id, c.label, bin ? "binary write into a missing folder refused" : "ASCII write into a missing folder refused").c_str());
  }
  d8test::Check(c.n_refusals >= 1, famh::Where(row.id, c.label, "case has an out-of-type probe").c_str());
  for (std::size_t r = 0; r < c.n_refusals; ++r) {
    for (int bin = 0; bin < 2; ++bin) {
      const std::string path = famh::TempPath("x.dxf");
      famh::Remove(path);
      const std::string what = std::string(bin ? "binary" : "ASCII") + " write of '" + c.refusals[r].bad + "' in group " + std::to_string(c.refusals[r].index) + " refused";
      const bool ok = WriteCase(c, bin != 0, path, &c.refusals[r]);
      d8test::Check(!ok, famh::Where(row.id, c.label, what.c_str()).c_str());
      d8test::Check(!famh::Exists(path), famh::Where(row.id, c.label, (what + ", no file made").c_str()).c_str());
      famh::Remove(path);
    }
  }
}

}  // namespace famdxf
