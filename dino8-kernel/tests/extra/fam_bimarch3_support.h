// Shared checks of the bimarch3 DXF-structure family: the implementations under test are dino8::kernel::dxf (src/dxf_doc.cpp: symbol tables, blocks,
// thumbnail section, release ids, file writing) and cad2d::sv::InsertionScale (include/dino8/kernel/cad2d_sysvars.h). Expected values come from
// data/fam_bimarch3_data.h, built by tools/xo/family_harness/gen_bimarch3.py from the DXF file layout and the SI length definitions, never from this code.
#pragma once

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sysvars.h"
#include "dino8/kernel/dxf_doc.h"
#include "fam_bimarch3_types.h"
#include "fam_harness.h"

namespace fam_bimarch3 {

namespace dxf = dino8::kernel::dxf;
using dino8::kernel::Result;

inline std::vector<dxf::Group> ToGroups(const GList& l) {
  std::vector<dxf::Group> out;
  for (std::size_t i = 0; i < l.n; ++i) out.push_back({l.g[i].code, l.g[i].value});
  return out;
}
inline std::string Escaped(const std::string& t) {
  std::string o;
  for (char c : t) {
    if (c == '\n') o += "\\n";
    else o.push_back(c);
  }
  return o;
}
inline std::string BytesText(const Bytes& b) { return std::string(reinterpret_cast<const char*>(b.p), b.n); }

inline bool SameGroups(const std::vector<dxf::Group>& got, const GList& want, std::string* why = nullptr) {
  if (got.size() != want.n) {
    if (why) *why = "group count " + std::to_string(got.size()) + ", want " + std::to_string(want.n);
    return false;
  }
  for (std::size_t i = 0; i < want.n; ++i) {
    if (got[i].code != want.g[i].code || got[i].value != want.g[i].value) {
      if (why) *why = "group " + std::to_string(i) + ": got " + std::to_string(got[i].code) + " '" + got[i].value + "', want " + std::to_string(want.g[i].code) + " '" + want.g[i].value + "'";
      return false;
    }
  }
  return true;
}

inline void CheckGroups(const char* row, const char* label, const char* what, const std::vector<dxf::Group>& got, const GList& want) {
  std::string why;
  const bool ok = SameGroups(got, want, &why);
  d8test::Check(ok, famh::Where(row, label, (std::string(what) + (ok ? "" : ": " + why)).c_str()).c_str());
}

inline std::vector<dxf::Record> ToRecords(const GList* lists, std::size_t n) {
  std::vector<dxf::Record> out;
  for (std::size_t i = 0; i < n; ++i) out.push_back(ToGroups(lists[i]));
  return out;
}

// Writes a file holding `sections` for `version`; returns the Write result and leaves the bytes in `bytes`.
inline Result WriteFile(const std::string& version, const std::vector<dxf::Section>& sections, bool binary, std::string& bytes) {
  dxf::File f;
  f.version = version;
  f.sections = sections;
  dxf::WriteOptions o;
  o.binary = binary;
  const std::string path = famh::TempPath(binary ? "w.dxf" : "w.dxf");
  famh::Remove(path);
  const Result r = dxf::Write(path, f, o);
  bytes = famh::Exists(path) ? famh::ReadBytes(path) : std::string();
  famh::Remove(path);
  return r;
}

inline dxf::Section Sec(const char* name, const std::vector<dxf::Group>& groups) {
  dxf::Section s;
  s.name = name;
  s.groups = groups;
  return s;
}

// ---- probes: out-of-type values refused, limit values accepted, padded values written trimmed, in both encodings
inline void CheckProbeResult(const char* row, const char* label, const Probe& pr, int bin, Result r, const std::string& bytes, const std::string& base) {
  const int want = bin ? pr.binary : pr.ascii;
  const std::string what = std::string(bin ? "binary" : "ASCII") + " write with '" + Escaped(pr.value) + "' in group " + std::to_string(pr.index) +
                           (want == 0 ? " refused" : want == 1 ? " accepted" : " accepted and written like the unpadded value");
  d8test::Check((r == Result::Ok) == (want != 0), famh::Where(row, label, what.c_str()).c_str());
  if (want == 0) d8test::Check(bytes.empty(), famh::Where(row, label, (what + ", no file made").c_str()).c_str());
  if (want == 2) famh::CheckBytes(row, label, what.c_str(), bytes, base);
}

template <class CaseT>
inline void ProbeCase(const char* row, const CaseT& c, const char* version, const char* section_name) {
  const std::vector<dxf::Group> base = ToGroups(c.section);
  d8test::Check(c.n_probes >= 1, famh::Where(row, c.label, "case has probes").c_str());
  for (std::size_t p = 0; p < c.n_probes; ++p) {
    std::vector<dxf::Group> g = base;
    g[static_cast<std::size_t>(c.probes[p].index)].value = c.probes[p].value;
    for (int bin = 0; bin < 2; ++bin) {
      std::string bytes;
      const Result r = WriteFile(version, {Sec(section_name, g)}, bin != 0, bytes);
      CheckProbeResult(row, c.label, c.probes[p], bin, r, bytes, BytesText(bin ? c.bin : c.ascii));
    }
  }
}

// ---- symbol tables
inline std::vector<dxf::Table> ToTables(const TabCase& c) {
  std::vector<dxf::Table> out;
  for (std::size_t i = 0; i < c.n_tabs; ++i) {
    dxf::Table t;
    t.name = c.tabs[i].name;
    t.header = ToGroups(c.tabs[i].header);
    t.entries = ToRecords(c.tabs[i].entries, c.tabs[i].n_entries);
    out.push_back(t);
  }
  return out;
}
inline dxf::Table ToTable(const TabIn& in) {
  dxf::Table t;
  t.name = in.name;
  t.header = ToGroups(in.header);
  t.entries = ToRecords(in.entries, in.n_entries);
  return t;
}

inline void CheckTabBuild(const TabRow& row) {
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    const TabCase& c = row.cases[k];
    dxf::Section s;
    std::string err;
    const bool ok = dxf::BuildTablesSection(ToTables(c), s, &err);
    d8test::Check(ok, famh::Where(row.id, c.label, "table section built").c_str());
    CheckGroups(row.id, c.label, "built section equals the reference layout", s.groups, c.section);
    d8test::Check(s.name == "TABLES", famh::Where(row.id, c.label, "section is named TABLES").c_str());
  }
}

inline void CheckTabCounts(const TabRow& row) {
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    const TabCase& c = row.cases[k];
    dxf::Section s;
    dxf::BuildTablesSection(ToTables(c), s);
    // each TABLE record holds exactly one group 70 and it is the number of entries of that table (counted here from the input)
    const std::vector<dxf::Record> recs = dxf::SplitRecords(s.groups);
    std::size_t t = 0;
    for (const dxf::Record& r : recs) {
      if (r[0].value != "TABLE") continue;
      int n70 = 0;
      std::string val;
      for (const dxf::Group& g : r) {
        if (g.code == 70) {
          ++n70;
          val = g.value;
        }
      }
      d8test::Check(t < c.n_tabs && n70 == 1 && val == std::to_string(c.tabs[t].n_entries),
                    famh::Where(row.id, c.label, ("table " + std::to_string(t) + " holds one 70 group equal to its entry count").c_str()).c_str());
      ++t;
    }
    d8test::Check(t == c.n_tabs, famh::Where(row.id, c.label, "one TABLE record per table").c_str());
  }
}

inline void CheckTabFile(const TabRow& row, bool binary) {
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    const TabCase& c = row.cases[k];
    std::string bytes;
    const Result r = WriteFile(c.version, {Sec("TABLES", ToGroups(c.section))}, binary, bytes);
    d8test::Check(r == Result::Ok, famh::Where(row.id, c.label, binary ? "binary write accepted" : "ASCII write accepted").c_str());
    famh::CheckBytes(row.id, c.label, binary ? "binary file equals the reference layout" : "ASCII file equals the reference layout", bytes, BytesText(binary ? c.bin : c.ascii));
  }
}
inline void CheckTabAscii(const TabRow& row) { CheckTabFile(row, false); }
inline void CheckTabBinary(const TabRow& row) { CheckTabFile(row, true); }

inline void CheckTabParse(const TabRow& row) {
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    const TabCase& c = row.cases[k];
    dxf::Section s = Sec("TABLES", ToGroups(c.section));
    std::vector<dxf::Table> got;
    std::string err;
    const bool ok = dxf::ParseTablesSection(s, got, &err);
    d8test::Check(ok, famh::Where(row.id, c.label, ("table section parsed" + (ok ? std::string() : ": " + err)).c_str()).c_str());
    if (!ok) continue;
    d8test::Check(got.size() == c.n_tabs, famh::Where(row.id, c.label, "table count read back").c_str());
    for (std::size_t t = 0; t < got.size() && t < c.n_tabs; ++t) {
      const TabIn& w = c.tabs[t];
      const std::string at = "table " + std::to_string(t) + " (" + w.name + ")";
      d8test::Check(got[t].name == w.name, famh::Where(row.id, c.label, (at + " name read back").c_str()).c_str());
      CheckGroups(row.id, c.label, (at + " header groups read back").c_str(), got[t].header, w.header);
      d8test::Check(got[t].entries.size() == w.n_entries, famh::Where(row.id, c.label, (at + " entry count read back").c_str()).c_str());
      for (std::size_t e = 0; e < got[t].entries.size() && e < w.n_entries; ++e) {
        CheckGroups(row.id, c.label, (at + " entry " + std::to_string(e) + " read back").c_str(), got[t].entries[e], w.entries[e]);
      }
    }
  }
}

inline void CheckTabProbes(const TabRow& row) {
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    if (row.cases[k].n_probes > 0) ProbeCase(row.id, row.cases[k], row.cases[k].version, "TABLES");
  }
}

inline void CheckTabBadBuild(const TabRow& row) {
  d8test::Check(row.n_bad_build >= 1, famh::Where(row.id, "-", "row has refusal cases").c_str());
  for (std::size_t k = 0; k < row.n_bad_build; ++k) {
    dxf::Section s;
    std::string err;
    const bool ok = dxf::BuildTablesSection({ToTable(row.bad_build[k].tab)}, s, &err);
    d8test::Check(!ok && !err.empty(), famh::Where(row.id, row.bad_build[k].label, "builder refuses with a message").c_str());
  }
}

inline void CheckTabBadParse(const TabRow& row) {
  d8test::Check(row.n_bad_parse >= 1, famh::Where(row.id, "-", "row has parser refusal cases").c_str());
  for (std::size_t k = 0; k < row.n_bad_parse; ++k) {
    std::vector<dxf::Table> got;
    std::string err;
    const bool ok = dxf::ParseTablesSection(Sec("TABLES", ToGroups(row.bad_parse[k].groups)), got, &err);
    d8test::Check(!ok && !err.empty(), famh::Where(row.id, row.bad_parse[k].label, "parser refuses with a message").c_str());
  }
}

inline std::vector<dxf::Section> ToSections(const FileCase& c) {
  std::vector<dxf::Section> out;
  for (std::size_t i = 0; i < c.n_secs; ++i) out.push_back(Sec(c.secs[i].name, ToGroups(c.secs[i].groups)));
  return out;
}

inline void CheckTabKinds(const TabRow& row) {
  d8test::Check(row.n_kinds >= 1000, famh::Where(row.id, "-", "the type table covers every code from -2 to 1079").c_str());
  for (std::size_t k = 0; k < row.n_kinds; ++k) {
    const CodeKind& w = row.kinds[k];
    dxf::ValueKind want = dxf::ValueKind::Undefined;
    switch (w.kind) {
      case 's': want = dxf::ValueKind::String; break;
      case 'd': want = dxf::ValueKind::Double; break;
      case 'h': want = dxf::ValueKind::Int16; break;
      case 'i': want = dxf::ValueKind::Int32; break;
      case 'l': want = dxf::ValueKind::Int64; break;
      case 'b': want = dxf::ValueKind::Bool; break;
      case 'c': want = dxf::ValueKind::Chunk; break;
      default: break;
    }
    d8test::Check(dxf::KindOfGroupCode(w.code) == want, famh::Where(row.id, "-", ("value type of group code " + std::to_string(w.code) + " is '" + std::string(1, w.kind) + "'").c_str()).c_str());
  }
}

inline void CheckTabCodeProbes(const TabRow& row) {
  d8test::Check(row.n_cprobes >= 50, famh::Where(row.id, "-", "row has code probes").c_str());
  for (std::size_t k = 0; k < row.n_cprobes; ++k) {
    const CodeProbe& p = row.cprobes[k];
    for (int bin = 0; bin < 2; ++bin) {
      std::string bytes;
      const Result r = WriteFile("AC1015", {Sec("ENTITIES", {{0, "POINT"}, {p.code, p.value}})}, bin != 0, bytes);
      const int want = bin ? p.binary : p.ascii;
      const std::string what = std::string(bin ? "binary" : "ASCII") + " write of group " + std::to_string(p.code) + " with a value of " + std::to_string(std::string(p.value).size()) +
                               " characters (" + Escaped(std::string(p.value).substr(0, 24)) + ") " + (want ? "accepted" : "refused");
      d8test::Check((r == Result::Ok) == (want != 0), famh::Where(row.id, "-", what.c_str()).c_str());
      if (!want) d8test::Check(bytes.empty(), famh::Where(row.id, "-", (what + ", no file made").c_str()).c_str());
    }
  }
}

inline void CheckTabTypedFiles(const TabRow& row) {
  d8test::Check(row.n_files >= 2, famh::Where(row.id, "-", "row has typed file cases").c_str());
  for (std::size_t k = 0; k < row.n_files; ++k) {
    const FileCase& c = row.files[k];
    for (int bin = 0; bin < 2; ++bin) {
      std::string bytes;
      const Result r = WriteFile(c.version, ToSections(c), bin != 0, bytes);
      d8test::Check(r == Result::Ok, famh::Where(row.id, c.label, bin ? "binary write accepted" : "ASCII write accepted").c_str());
      famh::CheckBytes(row.id, c.label, bin ? "binary file equals the reference layout" : "ASCII file equals the reference layout", bytes, BytesText(bin ? c.bin : c.ascii));
    }
  }
}

// ---- blocks
inline std::vector<dxf::BlockDef> ToBlocks(const BlkDef* d, std::size_t n) {
  std::vector<dxf::BlockDef> out;
  for (std::size_t i = 0; i < n; ++i) {
    dxf::BlockDef b;
    b.name = d[i].name;
    b.layer = d[i].layer;
    b.flags = d[i].flags;
    b.base_x = d[i].bx;
    b.base_y = d[i].by;
    b.base_z = d[i].bz;
    b.xref_path = d[i].xref;
    b.handle = d[i].handle;
    b.owner = d[i].owner;
    b.end_handle = d[i].end_handle;
    b.entities = ToRecords(d[i].entities, d[i].n_entities);
    out.push_back(b);
  }
  return out;
}

inline void CheckBlkBuild(const BlkRow& row) {
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    const BlkCase& c = row.cases[k];
    dxf::Section s;
    std::string err;
    const bool ok = dxf::BuildBlocksSection(ToBlocks(c.defs, c.n), c.version, s, &err);
    d8test::Check(ok, famh::Where(row.id, c.label, ("block section built" + (ok ? std::string() : ": " + err)).c_str()).c_str());
    CheckGroups(row.id, c.label, "built section equals the reference layout", s.groups, c.section);
    d8test::Check(s.name == "BLOCKS", famh::Where(row.id, c.label, "section is named BLOCKS").c_str());
  }
}

inline void CheckBlkFile(const BlkRow& row, bool binary) {
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    const BlkCase& c = row.cases[k];
    std::string bytes;
    const Result r = WriteFile(c.version, {Sec("BLOCKS", ToGroups(c.section))}, binary, bytes);
    d8test::Check(r == Result::Ok, famh::Where(row.id, c.label, binary ? "binary write accepted" : "ASCII write accepted").c_str());
    famh::CheckBytes(row.id, c.label, binary ? "binary file equals the reference layout" : "ASCII file equals the reference layout", bytes, BytesText(binary ? c.bin : c.ascii));
  }
}
inline void CheckBlkAscii(const BlkRow& row) { CheckBlkFile(row, false); }
inline void CheckBlkBinary(const BlkRow& row) { CheckBlkFile(row, true); }

inline void CheckBlkParse(const BlkRow& row) {
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    const BlkCase& c = row.cases[k];
    std::vector<dxf::BlockDef> got;
    std::string err;
    const bool ok = dxf::ParseBlocksSection(Sec("BLOCKS", ToGroups(c.section)), got, &err);
    d8test::Check(ok, famh::Where(row.id, c.label, ("block section parsed" + (ok ? std::string() : ": " + err)).c_str()).c_str());
    if (!ok) continue;
    d8test::Check(got.size() == c.n, famh::Where(row.id, c.label, "definition count read back").c_str());
    for (std::size_t i = 0; i < got.size() && i < c.n; ++i) {
      const BlkDef& w = c.defs[i];
      const std::string at = "block " + std::string(w.name);
      d8test::Check(got[i].name == w.name, famh::Where(row.id, c.label, (at + " name").c_str()).c_str());
      d8test::Check(got[i].layer == w.layer, famh::Where(row.id, c.label, (at + " layer").c_str()).c_str());
      d8test::Check(got[i].flags == w.flags, famh::Where(row.id, c.label, (at + " flags").c_str()).c_str());
      d8test::Check(got[i].base_x == w.bx && got[i].base_y == w.by && got[i].base_z == w.bz, famh::Where(row.id, c.label, (at + " base point").c_str()).c_str());
      d8test::Check(got[i].xref_path == w.xref, famh::Where(row.id, c.label, (at + " xref path").c_str()).c_str());
      d8test::Check(got[i].handle == w.handle, famh::Where(row.id, c.label, (at + " handle").c_str()).c_str());
      d8test::Check(got[i].owner == w.owner, famh::Where(row.id, c.label, (at + " owner").c_str()).c_str());
      d8test::Check(got[i].end_handle == w.end_handle, famh::Where(row.id, c.label, (at + " end handle").c_str()).c_str());
      d8test::Check(got[i].entities.size() == w.n_entities, famh::Where(row.id, c.label, (at + " entity count").c_str()).c_str());
      for (std::size_t e = 0; e < got[i].entities.size() && e < w.n_entities; ++e) {
        CheckGroups(row.id, c.label, (at + " entity " + std::to_string(e)).c_str(), got[i].entities[e], w.entities[e]);
      }
    }
  }
}

// A text value holding a NUL byte cannot be written in the binary encoding (the value ends at a NUL): the write is refused and leaves no file, for the layer and the path,
// while the same definition without the NUL is written; a name holding a NUL is refused by the builder.
inline void CheckBlkNul(const BlkRow& row) {
  const char* const versions[] = {"AC1009", "AC1015", "AC1018", "AC1021", "AC1032"};
  for (const char* version : versions) {
    for (int which = 0; which < 3; ++which) {
      dxf::BlockDef b;
      b.name = "B";
      b.layer = "LAY";
      b.handle = "B1";
      b.owner = "B0";
      b.end_handle = "B2";
      if (which == 1) {
        b.flags = 4;
        b.xref_path = "a.dwg";
      }
      const std::string label = std::string(version) + (which == 0 ? " layer" : which == 1 ? " path" : " name");
      dxf::Section clean;
      std::string err;
      d8test::Check(dxf::BuildBlocksSection({b}, version, clean, &err), famh::Where(row.id, label.c_str(), "a block without a NUL builds").c_str());
      std::string bytes;
      d8test::Check(WriteFile(version, {clean}, true, bytes) == Result::Ok && !bytes.empty(), famh::Where(row.id, label.c_str(), "binary write without a NUL accepted").c_str());
      if (which == 0) b.layer = std::string("LA\0Y", 4);
      if (which == 1) b.xref_path = std::string("a\0.dwg", 6);
      if (which == 2) b.name = std::string("B\0C", 3);
      dxf::Section s;
      const bool built = dxf::BuildBlocksSection({b}, version, s, &err);
      if (which == 2) {
        d8test::Check(!built, famh::Where(row.id, label.c_str(), "a name holding a NUL is refused by the builder").c_str());
        continue;
      }
      d8test::Check(built, famh::Where(row.id, label.c_str(), "a text holding a NUL builds").c_str());
      bytes.clear();
      d8test::Check(WriteFile(version, {s}, true, bytes) != Result::Ok && bytes.empty(), famh::Where(row.id, label.c_str(), "binary write with a NUL refused, no file made").c_str());
    }
  }
}

inline void CheckBlkProbes(const BlkRow& row) {
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    if (row.cases[k].n_probes > 0) ProbeCase(row.id, row.cases[k], row.cases[k].version, "BLOCKS");
  }
}

inline void CheckBlkBadBuild(const BlkRow& row) {
  d8test::Check(row.n_bad_build >= 1, famh::Where(row.id, "-", "row has refusal cases").c_str());
  for (std::size_t k = 0; k < row.n_bad_build; ++k) {
    dxf::Section s;
    std::string err;
    const bool ok = dxf::BuildBlocksSection(ToBlocks(row.bad_build[k].defs, row.bad_build[k].n), row.bad_build[k].version, s, &err);
    d8test::Check(!ok && !err.empty(), famh::Where(row.id, row.bad_build[k].label, "builder refuses with a message").c_str());
  }
}

inline void CheckBlkBadParse(const BlkRow& row) {
  d8test::Check(row.n_bad_parse >= 1, famh::Where(row.id, "-", "row has parser refusal cases").c_str());
  for (std::size_t k = 0; k < row.n_bad_parse; ++k) {
    std::vector<dxf::BlockDef> got;
    std::string err;
    const bool ok = dxf::ParseBlocksSection(Sec("BLOCKS", ToGroups(row.bad_parse[k].groups)), got, &err);
    d8test::Check(!ok && !err.empty(), famh::Where(row.id, row.bad_parse[k].label, "parser refuses with a message").c_str());
  }
}

// ---- whole files made of sections (release ids, section availability, thumbnail presence)
template <class RowT>
inline void CheckFileEncoding(const RowT& row, bool binary) {
  int n = 0;
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    const FileCase& c = row.cases[k];
    if (!c.ok) continue;
    ++n;
    std::string bytes;
    const Result r = WriteFile(c.version, ToSections(c), binary, bytes);
    d8test::Check(r == Result::Ok, famh::Where(row.id, c.label, binary ? "binary write accepted" : "ASCII write accepted").c_str());
    famh::CheckBytes(row.id, c.label, binary ? "binary file equals the reference layout" : "ASCII file equals the reference layout", bytes, BytesText(binary ? c.bin : c.ascii));
  }
  d8test::Check(n >= 1, famh::Where(row.id, "-", "row has accepted file cases").c_str());
}
template <class RowT>
inline void CheckFileAscii(const RowT& row) { CheckFileEncoding(row, false); }
template <class RowT>
inline void CheckFileBinary(const RowT& row) { CheckFileEncoding(row, true); }

inline void CheckFileRefused(const VerRow& row) {
  int n = 0;
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    const FileCase& c = row.cases[k];
    if (c.ok) continue;
    ++n;
    for (int bin = 0; bin < 2; ++bin) {
      std::string bytes;
      const Result r = WriteFile(c.version, ToSections(c), bin != 0, bytes);
      d8test::Check(r != Result::Ok && bytes.empty(), famh::Where(row.id, c.label, bin ? "binary write refused, no file" : "ASCII write refused, no file").c_str());
    }
  }
  d8test::Check(n >= 1, famh::Where(row.id, "-", "row has refused ids").c_str());
  for (int bin = 0; bin < 2; ++bin) {  // a target that cannot be created is refused too
    dxf::File f;
    f.version = "AC1015";
    dxf::WriteOptions o;
    o.binary = bin != 0;
    const std::string path = famh::TempPath("nodir") + "/x.dxf";
    d8test::Check(dxf::Write(path, f, o) != Result::Ok && !famh::Exists(path), famh::Where(row.id, "-", bin ? "binary write into a missing folder refused" : "ASCII write into a missing folder refused").c_str());
  }
}

inline void CheckVerKnown(const VerRow& row) {
  for (std::size_t k = 0; k < row.n_known; ++k) {
    const std::string what = std::string("release id '") + Escaped(row.known[k].version) + "' is " + (row.known[k].known ? "recognised" : "not recognised");
    d8test::Check(dxf::IsKnownVersion(row.known[k].version) == (row.known[k].known != 0), famh::Where(row.id, "-", what.c_str()).c_str());
  }
}

inline void CheckVerAvail(const VerRow& row) {
  for (std::size_t k = 0; k < row.n_avail; ++k) {
    const VerAvail& a = row.avail[k];
    const std::string what = std::string("section ") + a.section + (a.exists ? " exists in " : " does not exist in ") + "release '" + a.version + "'";
    d8test::Check(dxf::SectionExistsIn(a.section, a.version) == (a.exists != 0), famh::Where(row.id, "-", what.c_str()).c_str());
  }
}

// ---- thumbnail section
inline void CheckThumbBuild(const ThRow& row) {
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    const ThCase& c = row.cases[k];
    if (!c.build) continue;
    const dxf::Section s = dxf::MakeThumbnailSection(BytesText(c.data));
    d8test::Check(s.name == "THUMBNAILIMAGE", famh::Where(row.id, c.label, "section is named THUMBNAILIMAGE").c_str());
    CheckGroups(row.id, c.label, "built section equals the reference layout", s.groups, c.section);
  }
}

inline void CheckThumbFile(const ThRow& row, bool binary) {
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    const ThCase& c = row.cases[k];
    std::string bytes;
    const Result r = WriteFile("AC1015", {Sec("THUMBNAILIMAGE", ToGroups(c.section))}, binary, bytes);
    d8test::Check(r == Result::Ok, famh::Where(row.id, c.label, binary ? "binary write accepted" : "ASCII write accepted").c_str());
    famh::CheckBytes(row.id, c.label, binary ? "binary file equals the reference layout" : "ASCII file equals the reference layout", bytes, BytesText(binary ? c.bin : c.ascii));
  }
}
inline void CheckThumbAscii(const ThRow& row) { CheckThumbFile(row, false); }
inline void CheckThumbBinary(const ThRow& row) { CheckThumbFile(row, true); }

inline void CheckThumbBytes(const ThRow& row) {
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    const ThCase& c = row.cases[k];
    std::string got;
    const bool ok = dxf::ThumbnailBytes(Sec("THUMBNAILIMAGE", ToGroups(c.section)), got);
    d8test::Check(ok, famh::Where(row.id, c.label, "section read").c_str());
    famh::CheckBytes(row.id, c.label, "bytes read back equal the image", got, BytesText(c.data));
  }
}

inline void CheckThumbBad(const ThRow& row) {
  d8test::Check(row.n_bad >= 1, famh::Where(row.id, "-", "row has refusal cases").c_str());
  for (std::size_t k = 0; k < row.n_bad; ++k) {
    std::string got = "untouched";
    const bool ok = dxf::ThumbnailBytes(Sec("THUMBNAILIMAGE", ToGroups(row.bad[k].groups)), got);
    d8test::Check(!ok, famh::Where(row.id, row.bad[k].label, "section refused").c_str());
  }
}

inline void CheckThumbProbes(const ThRow& row) {
  int n = 0;
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    const ThCase& c = row.cases[k];
    if (c.n_probes == 0) continue;
    ++n;
    ProbeCase(row.id, c, "AC1015", "THUMBNAILIMAGE");
  }
  d8test::Check(n >= 1, famh::Where(row.id, "-", "row has probes").c_str());
}

// ---- insertion units
inline void CheckUnitFactors(const UnitRow& row) {
  for (std::size_t k = 0; k < row.n_cases; ++k) {
    const UnitCase& c = row.cases[k];
    dino8::kernel::cad2d::sv::Store s(true);
    s.SetNumber("INSUNITS", c.drawing);
    const double got = dino8::kernel::cad2d::sv::InsertionScale(s, c.content);
    const std::string label = "content " + std::to_string(c.content) + " into drawing " + std::to_string(c.drawing);
    char buf[160];
    std::snprintf(buf, sizeof buf, "got %.17g, want %.17g", got, c.factor);
    d8test::Check(std::fabs(got - c.factor) <= 1e-12 * std::fabs(c.factor), famh::Where(row.id, label.c_str(), (std::string("factor ") + buf).c_str()).c_str());
  }
}

}  // namespace fam_bimarch3
