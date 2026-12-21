// SQ14 interop squad: merging an IFC model into the running project (ifc_merge.h).
//
// Row D8-ARCHICAD-IFC-0020 (merge without overwriting; new IFC GlobalIds for imported elements; the originals kept as External IFC ID)
//   -> Sq14InteropIfcMergeKeepsProjectAndOriginals, Sq14InteropIfcMergeCollisions
//
// ORACLE. The IFC specification's IfcGloballyUniqueId: 22 characters of the alphabet 0-9 A-Z a-z _ $ (64 symbols, in that order) that encode a 128 bit
// number, the first character carrying the top 2 bits (so it is 0..3) and each following one 6 bits. The decoder in this file turns an id into its 16
// bytes by that rule and is the judge of validity and of distinctness; it shares no code with the kernel. The merge rules come from the row: the project's
// elements are not touched or reordered, every imported element is added after them with a new valid id that no other element has, and its original id
// is kept as its External IFC ID, byte for byte. Expected values for the collision cases follow from the documented recipe of ifc_merge.h
// (candidate k of imported element i is IfcGuid(seed/i/original/k)), with IfcGuid the kernel's seed-to-GlobalId function.
//
// Clauses:
//  m1 the project's elements come first, unchanged (id, external id, name, order); the imported ones follow in file order with their names;
//  m2 each imported element gets a valid id of 128 bits, different from its original, from every project id, from every other new id and from every
//     original id of the import; its External IFC ID is its original, exactly as written (also an invalid or empty one, which the report names);
//  m3 an imported id that the project already holds (the file merged before) overwrites nothing: the project's element is unchanged and the imported one
//     gets a new id; the same file merged twice gives four different new ids, both times with the same originals;
//  m4 the same input and seed give the same ids, another seed other ids;
//  m5 a candidate that is taken (by a project id or by an original of the import) is skipped and counted; the next one is used; 1001 candidates may be tried
//     (k = 0 to 1000), a project that holds all of them makes the merge fail with a message and the project stays as it was;
//  m6 nothing imported changes nothing; an empty project is fine; a null report is fine.
// ============================================================================================================================================
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/ifc_merge.h"
#include "dino8/kernel/ifc_writer.h"
#include "test_registry.h"

namespace {

using dino8::kernel::IfcMergeElement;
using dino8::kernel::IfcMergeReport;
using dino8::kernel::MergeIfcElements;

// IFC base 64 decoder; returns false when the id is not 22 symbols of the alphabet with a first symbol of 0..3.
bool Decode(const std::string& id, std::string& bytes16) {
  static const std::string alphabet = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_$";
  if (id.size() != 22) return false;
  unsigned __int128 v = 0;
  for (size_t i = 0; i < 22; ++i) {
    const size_t d = alphabet.find(id[i]);
    if (d == std::string::npos || id[i] == '\0') return false;
    if (i == 0 && d > 3) return false;
    v = (v << (i == 0 ? 2 : 6)) | d;
  }
  bytes16.clear();
  for (int i = 15; i >= 0; --i) bytes16.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
  return true;
}

IfcMergeElement El(const std::string& id, const std::string& name, const std::string& external = std::string()) {
  IfcMergeElement e;
  e.global_id = id;
  e.external_id = external;
  e.name = name;
  return e;
}

const char* const kP1 = "0wnR3dgG1HIYxkAu5v9PQz";
const char* const kP2 = "1sYBZ6qCT8wEoJ4aD2nL7M";
const char* const kP3 = "2MlTq9vS0DCBsZ3bNu4KfG";
const char* const kO1 = "3cUr0gVwP9RzXi5hB6E_$a";
const char* const kO2 = "2xKAbCdEfGhIjKlMnOpQrS";
const char* const kO3 = "1AbCdEfGhIjKlMnOpQrStU";
const char* const kO4 = "0$$$$$$$$$$$$$$$$$$$$$";

std::vector<IfcMergeElement> Project() { return {El(kP1, "Wall A"), El(kP2, "Slab B"), El(kP3, "Column C", "3ExternalOfC0000000000")}; }
std::vector<IfcMergeElement> Imported() { return {El(kO1, "Imported wall"), El(kO2, "Imported door"), El(kO3, "Imported window"), El(kO4, "Imported roof")}; }

D8_EXTRA_TEST(Sq14InteropIfcMergeKeepsProjectAndOriginals) {
  std::vector<IfcMergeElement> project = Project();
  const std::vector<IfcMergeElement> imported = Imported();
  IfcMergeReport rep;
  std::string err;
  const bool ok = MergeIfcElements(project, imported, "merge-1", &rep, &err);
  d8test::Check(ok && project.size() == 7 && rep.imported == 4 && rep.notes.empty() && rep.retried == 0, "IFC merge: four imported elements are added to a project of three");
  if (!ok || project.size() != 7) return;
  const std::vector<IfcMergeElement> before = Project();
  bool same = true;
  for (size_t i = 0; i < 3; ++i) same = same && project[i].global_id == before[i].global_id && project[i].external_id == before[i].external_id && project[i].name == before[i].name;
  d8test::Check(same, "IFC merge: the project's own elements come first, unchanged (id, external id, name, order)");
  bool carried = true;
  for (size_t i = 0; i < 4; ++i) carried = carried && project[3 + i].name == imported[i].name && project[3 + i].external_id == imported[i].global_id;
  d8test::Check(carried, "IFC merge: the imported elements follow in file order, each with its original id as External IFC ID");
  std::set<std::string> seen;
  bool distinct = true;
  for (const IfcMergeElement& e : project) {
    std::string b;
    distinct = distinct && Decode(e.global_id, b) && seen.insert(b).second;
  }
  d8test::Check(distinct, "IFC merge: all seven ids are valid 128 bit GlobalIds and all different");
  bool fresh = true;
  for (size_t i = 0; i < 4; ++i) {
    const IfcMergeElement& e = project[3 + i];
    std::string b;
    fresh = fresh && e.global_id != imported[i].global_id && Decode(e.global_id, b);
    for (const IfcMergeElement& o : imported) fresh = fresh && e.global_id != o.global_id;
    for (size_t k = 0; k < 3; ++k) fresh = fresh && e.global_id != before[k].global_id;
  }
  d8test::Check(fresh, "IFC merge: a new id differs from the original id, from every original of the import and from every project id");
  // A null report and a null error pointer are fine; a second call with the same input gives the same ids.
  std::vector<IfcMergeElement> again = Project();
  d8test::Check(MergeIfcElements(again, imported, "merge-1") && again.size() == 7, "IFC merge: report and error pointers are optional");
  bool deterministic = true;
  for (size_t i = 0; i < 7; ++i) deterministic = deterministic && again[i].global_id == project[i].global_id && again[i].external_id == project[i].external_id;
  d8test::Check(deterministic, "IFC merge: the same project, file and seed give the same ids");
  std::vector<IfcMergeElement> other = Project();
  MergeIfcElements(other, imported, "merge-2");
  bool differs = true;
  for (size_t i = 3; i < 7; ++i) differs = differs && other[i].global_id != project[i].global_id;
  d8test::Check(differs, "IFC merge: another seed gives other ids for every imported element");
  // Nothing imported, empty project.
  std::vector<IfcMergeElement> p2 = Project();
  IfcMergeReport r2;
  d8test::Check(MergeIfcElements(p2, {}, "s", &r2) && p2.size() == 3 && r2.imported == 0 && r2.retried == 0 && r2.notes.empty(), "IFC merge: merging nothing changes nothing");
  std::vector<IfcMergeElement> empty;
  d8test::Check(MergeIfcElements(empty, imported, "s") && empty.size() == 4 && empty[0].external_id == kO1 && empty[3].external_id == kO4, "IFC merge: an empty project takes all four, in order");
  // The report's counters on a clean merge, and notes on odd originals.
  std::vector<IfcMergeElement> p3 = Project();
  const std::vector<IfcMergeElement> odd = {El("not-an-ifc-guid", "odd 1"), El("", "odd 2"), El("2MlTq9vS0DCBsZ3bNu4Kf", "odd 3"), El(kO1, "dup 1"), El(kO1, "dup 2"), El("4MlTq9vS0DCBsZ3bNu4KfG", "odd 4")};
  IfcMergeReport r3;
  const bool okOdd = MergeIfcElements(p3, odd, "odd", &r3);
  d8test::Check(okOdd && p3.size() == 9 && r3.imported == 6, "IFC merge: elements whose ids are not valid GlobalIds are imported too");
  if (okOdd && p3.size() == 9) {
    d8test::Check(p3[3].external_id == "not-an-ifc-guid" && p3[4].external_id.empty() && p3[5].external_id == "2MlTq9vS0DCBsZ3bNu4Kf" && p3[6].external_id == kO1 && p3[7].external_id == kO1 && p3[8].external_id == "4MlTq9vS0DCBsZ3bNu4KfG",
                  "IFC merge: the External IFC ID is the original text, also when it is invalid, empty or repeated");
    std::set<std::string> ids;
    bool allNew = true;
    for (size_t i = 3; i < 9; ++i) {
      std::string b;
      allNew = allNew && Decode(p3[i].global_id, b) && ids.insert(b).second;
    }
    d8test::Check(allNew, "IFC merge: every one of them gets a valid id of its own, the two with the same original included");
    d8test::Check(r3.notes.size() == 5, "IFC merge: the report names the four invalid originals and the repeated one");
    bool named = true;
    for (const char* needle : {"not-an-ifc-guid", "element 1", "2MlTq9vS0DCBsZ3bNu4Kf", "4MlTq9vS0DCBsZ3bNu4KfG", "occurs more than once"}) {
      bool found = false;
      for (const std::string& n : r3.notes) found = found || n.find(needle) != std::string::npos;
      named = named && found;
    }
    d8test::Check(named, "IFC merge: the report lines name the element and the id");
  }
}

D8_EXTRA_TEST(Sq14InteropIfcMergeCollisions) {
  const std::string seed = "collide";
  const std::vector<IfcMergeElement> imported = Imported();
  // m3: the file merged twice, and an imported id that the project already holds.
  std::vector<IfcMergeElement> project = Project();
  d8test::Check(MergeIfcElements(project, imported, seed) && MergeIfcElements(project, imported, seed) && project.size() == 11, "IFC merge: the same file can be merged twice");
  std::set<std::string> ids;
  bool unique = true;
  for (const IfcMergeElement& e : project) {
    std::string b;
    unique = unique && Decode(e.global_id, b) && ids.insert(b).second;
  }
  bool externals = true;
  for (size_t i = 0; i < 4; ++i) externals = externals && project[3 + i].external_id == imported[i].global_id && project[7 + i].external_id == imported[i].global_id;
  d8test::Check(unique && externals, "IFC merge: merged twice, all eleven ids are valid and different and both copies keep the original ids");
  bool moved = true;
  for (size_t i = 0; i < 4; ++i) moved = moved && project[3 + i].global_id != project[7 + i].global_id;
  d8test::Check(moved, "IFC merge: the second copy of an element has another id than the first");
  // An imported id equal to a project id.
  std::vector<IfcMergeElement> p2 = Project();
  std::vector<IfcMergeElement> clash = {El(kP1, "same id as Wall A"), El(kO2, "fresh")};
  d8test::Check(MergeIfcElements(p2, clash, seed) && p2.size() == 5 && p2[0].global_id == kP1 && p2[0].name == "Wall A" && p2[0].external_id.empty() && p2[3].global_id != kP1 && p2[3].external_id == kP1 && p2[3].name == "same id as Wall A",
                "IFC merge: an imported id that the project already holds overwrites nothing: the project's element stays and the imported one gets a new id");
  // m5: candidate 0 of imported[0] is held by the project.
  const std::string original = kO1;
  auto candidate = [&](size_t i, const std::string& orig, int k) { return dino8::kernel::IfcGuid(seed + "/" + std::to_string(i) + "/" + orig + "/" + std::to_string(k)); };
  std::vector<IfcMergeElement> p3 = Project();
  p3.push_back(El(candidate(0, original, 0), "holds candidate 0"));
  IfcMergeReport r3;
  d8test::Check(MergeIfcElements(p3, {El(original, "x")}, seed, &r3) && p3.back().global_id == candidate(0, original, 1) && r3.retried == 1, "IFC merge: a taken first candidate is skipped and counted, the second is used");
  // The first candidate is an original id of the same import.
  std::vector<IfcMergeElement> p4 = Project();
  IfcMergeReport r4;
  d8test::Check(MergeIfcElements(p4, {El(original, "x"), El(candidate(0, original, 0), "original that equals a candidate")}, seed, &r4) && p4[3].global_id == candidate(0, original, 1) && r4.retried == 1 &&
                    p4[4].external_id == candidate(0, original, 0) && p4[4].global_id != candidate(0, original, 0),
                "IFC merge: a candidate that equals an original id of the same import is skipped too");
  // Two candidates in a row taken.
  std::vector<IfcMergeElement> p5 = Project();
  p5.push_back(El(candidate(0, original, 0), "k0"));
  p5.push_back(El(candidate(0, original, 1), "k1"));
  IfcMergeReport r5;
  d8test::Check(MergeIfcElements(p5, {El(original, "x")}, seed, &r5) && p5.back().global_id == candidate(0, original, 2) && r5.retried == 2, "IFC merge: two taken candidates are skipped, the third is used");
  // An id given earlier in the same merge is taken: element 1 has the same original and index differs, so make it collide by hand: candidate of element 1 is another sequence.
  std::vector<IfcMergeElement> p6 = Project();
  p6.push_back(El(candidate(1, original, 0), "holds candidate 0 of element 1"));
  IfcMergeReport r6;
  d8test::Check(MergeIfcElements(p6, {El(original, "first"), El(original, "second")}, seed, &r6) && p6[p6.size() - 2].global_id == candidate(0, original, 0) && p6.back().global_id == candidate(1, original, 1) && r6.retried == 1,
                "IFC merge: the index of the element is part of the candidate, so equal originals get different ids; a taken one is skipped");
  // Boundary of the attempts: k = 0..999 taken -> k = 1000 used; k = 0..1000 taken -> failure.
  std::vector<IfcMergeElement> p7 = Project();
  for (int k = 0; k < 1000; ++k) p7.push_back(El(candidate(0, original, k), "taken"));
  IfcMergeReport r7;
  std::string err7;
  const bool ok7 = MergeIfcElements(p7, {El(original, "x")}, seed, &r7, &err7);
  d8test::Check(ok7 && p7.size() == 3 + 1000 + 1 && p7.back().global_id == candidate(0, original, 1000) && r7.retried == 1000, "IFC merge: with candidates 0 to 999 taken the 1001st candidate (k = 1000) is used");
  std::vector<IfcMergeElement> p8 = Project();
  for (int k = 0; k <= 1000; ++k) p8.push_back(El(candidate(1, original, k), "taken"));  // element 1 of the import below
  const size_t size8 = p8.size();
  IfcMergeReport r8;
  r8.imported = 77;
  std::string err8;
  const bool ok8 = MergeIfcElements(p8, {El(kO2, "fine"), El(original, "x")}, seed, &r8, &err8);
  d8test::Check(!ok8 && !err8.empty() && err8.find("1") != std::string::npos && p8.size() == size8 && r8.imported == 77, "IFC merge: with candidates 0 to 1000 taken the merge fails with a message that names the element, the project and the report stay as they were");
}

}  // namespace
