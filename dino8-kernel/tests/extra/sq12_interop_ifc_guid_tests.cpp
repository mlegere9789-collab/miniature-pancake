// SQ12 interop squad: the IFC GlobalId stored in an element parameter (IfcGUID) and written by dino8::kernel::WriteIfc4.
//
// Rows: D8-REVIT-CENSUS-2415 (IFC export: IfcGUID parameter that stores the global id)           -> Sq12InteropIfcStoredGuid
//       D8-REVIT-CENSUS-2402 (IFC export: store IFC GUID in parameter)                            -> Sq12InteropIfcStoredGuid
//       D8-REVIT-IFC-0016    (keep GlobalIds stable across exports via stored GUID parameters)    -> Sq12InteropIfcStoredGuid
//
// ORACLE. IFC4 / IFC2x3 IfcGloballyUniqueId (ISO 16739, "IfcGloballyUniqueId = STRING(22)"): the 128-bit GUID compressed by the IFC base-64 alphabet
// 0-9 A-Z a-z _ $ (value 0..63) into 22 characters, the first of which holds only the top two bits, so it is one of 0 1 2 3. The test decodes ids with
// its own decoder (sq12_interop_ifc_support.h DecodeGuid, shifting 2 + 21 * 6 bits) and checks that the stored value is written byte for byte, that
// invalid ones are never written, that two elements never share one, and that a stored id survives reordering, renaming and moving of the element
// while the generated ones do not (the negative control that shows the storing matters). Expected ids are chosen by hand in the test
// (0123456789ABCDEFGHIJKL, 3zzzzzzzzzzzzzzzzzzzzz, ...), not read from the writer.
//
// Clauses:
//  u1 an element whose IfcGUID parameter holds a valid id gets exactly that id as GlobalId (attribute 0 of the element entity), whatever its position (the first
//     IfcGUID parameter counts when there are several, and a later one never stands in for an invalid first);
//  u2 IfcGuidIsValid accepts 22 characters of the alphabet with first character 0..3 (the limits 0000... and 3zzz... included) and rejects: 21 and 23
//     characters, the empty text, a first character 4 or A, each character outside the alphabet (-, space, +, /, a non-ASCII byte), a trailing newline;
//  u3 an invalid stored value is not written: the element gets a generated valid id that differs from the stored text, and the report names the element;
//  u4 two elements with the same stored id: the first keeps it, the second gets a generated id (all ids of the file unique) and the report names it;
//  u5 IfcStoreGuids stores into every element lacking a valid unused IfcGUID the id of a full export, returns how many it changed, leaves valid ones
//     alone, replaces an invalid one, replaces the second holder of a duplicate; a second call changes 0;
//  u6 after IfcStoreGuids the file written with the parameters has the same GlobalIds as the file written before (element by element);
//  u7 stability: after IfcStoreGuids, writing the elements in reverse order, renamed and moved gives each element its stored id; without stored ids the
//     same reordering changes the ids of the elements (negative control);
//  u8 all GlobalIds of the file (project, site, storeys, elements, relations) are valid and unique when ids are stored, and the three aggregation relations
//     (project to site, site to building, building to its storeys) are there;
//  u9 IfcStoreGuids also stores ids for elements that a visible-only export hides and for elements of every storey, leaves the model's other switches (visible only,
//     split at storeys) as they were, and with split at storeys on stores the ids of the uncut export (a wall that crosses a storey counts once).
// ============================================================================================================================================
#include <set>
#include <string>
#include <vector>

#include "sq12_interop_ifc_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq12i;

bool Report(const std::vector<std::string>& r, const std::string& needle) {
  for (const std::string& l : r)
    if (l.find(needle) != std::string::npos) return true;
  return false;
}

IfcModelSpec Model() {
  IfcModelSpec m;
  IfcStoreySpec a, b;
  a.name = "L0";
  b.name = "L1";
  b.elevation = 3.0;
  a.elements = {Elem(IfcElementKind::Wall, "W1", 4, 0.2, 3), Elem(IfcElementKind::Wall, "W2", 5, 0.2, 3), Elem(IfcElementKind::Column, "C1", 0.4, 0.4, 3)};
  b.elements = {Elem(IfcElementKind::Slab, "S1", 6, 4, 0.25), Elem(IfcElementKind::Beam, "B1", 0.2, 0.4, 5)};
  m.storeys = {a, b};
  return m;
}

IfcElementSpec* Find(IfcModelSpec& m, const std::string& name) {
  for (IfcStoreySpec& s : m.storeys)
    for (IfcElementSpec& e : s.elements)
      if (e.name == name) return &e;
  return nullptr;
}

std::string Param(const IfcElementSpec& e) {
  for (const auto& p : e.parameters)
    if (p.first == "IfcGUID") return p.second;
  return "";
}

std::string IdOf(const File& f, const std::string& name) { return GlobalIdOf(f.ents, ElementId(f.ents, name)); }

}  // namespace

D8_EXTRA_TEST(Sq12InteropIfcStoredGuid) {
  const std::string kA = "0123456789ABCDEFGHIJKL", kB = "3zzzzzzzzzzzzzzzzzzzz_", kC = "2$$$$$$$$$$$$$$$$$$$$a";
  // u2: the validity rule.
  d8test::Check(std::string(IfcGuidParameterName()) == "IfcGUID", "guid: the parameter is named IfcGUID");
  d8test::Check(IfcGuidIsValid(kA) && IfcGuidIsValid(kB) && IfcGuidIsValid(kC), "guid u2: 22 characters of the alphabet with first character 0..3 are valid");
  d8test::Check(IfcGuidIsValid("0000000000000000000000") && IfcGuidIsValid("3zzzzzzzzzzzzzzzzzzzzz"), "guid u2: the limits 000... and 3zzz... are valid");
  d8test::Check(!IfcGuidIsValid("0123456789ABCDEFGHIJK") && !IfcGuidIsValid("0123456789ABCDEFGHIJKLM") && !IfcGuidIsValid(""), "guid u2: 21 characters, 23 characters and the empty text are invalid");
  d8test::Check(!IfcGuidIsValid("4123456789ABCDEFGHIJKL") && !IfcGuidIsValid("A123456789ABCDEFGHIJKL"), "guid u2: a first character of 4 or A (a value above 2 bits) is invalid");
  d8test::Check(!IfcGuidIsValid("0123456789ABCDEFGHIJK-") && !IfcGuidIsValid("0123456789ABCDEFGHIJK ") && !IfcGuidIsValid("0123456789ABCDEFGHIJK+") && !IfcGuidIsValid("0123456789ABCDEFGHIJK/") &&
                    !IfcGuidIsValid("0123456789ABCDEFGHIJK\n"), "guid u2: - space + / and a newline are outside the alphabet");
  d8test::Check(!IfcGuidIsValid(std::string("0123456789ABCDEFGHIJK\xC3")) && !IfcGuidIsValid(std::string("0123456789ABCDEFGHIJK\0", 22)), "guid u2: a non-ASCII byte and a NUL are outside the alphabet");
  // The first character takes values 0..3 only: 4 is the first rejected value, '3' accepted (boundary).
  d8test::Check(IfcGuidIsValid("3123456789ABCDEFGHIJKL") && !IfcGuidIsValid("4123456789ABCDEFGHIJKL"), "guid u2: first character 3 is the last valid one");

  // u1: stored ids are written as they are.
  IfcModelSpec m = Model();
  Find(m, "W2")->parameters.push_back({"IfcGUID", kA});
  Find(m, "B1")->parameters.push_back({"IfcGUID", kB});
  Find(m, "S1")->parameters.push_back({"Other", "x"});
  Find(m, "S1")->parameters.push_back({"IfcGUID", kC});
  std::vector<std::string> rep;
  const File f = Parse(WriteIfc4(m, &rep));
  d8test::Check(f.ok && IdOf(f, "W2") == kA && IdOf(f, "B1") == kB && IdOf(f, "S1") == kC, "guid u1: the stored ids are the GlobalIds of their elements");
  d8test::Check(IdOf(f, "W1") != kA && IdOf(f, "W1") != kB && IdOf(f, "W1") != kC && IfcGuidIsValid(IdOf(f, "W1")) && IfcGuidIsValid(IdOf(f, "C1")), "guid u1: elements without a stored id get a valid generated one (negative control)");
  d8test::Check(rep.empty(), "guid u1: valid stored ids give no report line");

  // u3: invalid stored values.
  IfcModelSpec bad = Model();
  Find(bad, "W1")->parameters.push_back({"IfcGUID", "not-a-guid"});
  Find(bad, "C1")->parameters.push_back({"IfcGUID", "4123456789ABCDEFGHIJKL"});
  std::vector<std::string> repbad;
  const File fb = Parse(WriteIfc4(bad, &repbad));
  d8test::Check(IfcGuidIsValid(IdOf(fb, "W1")) && IdOf(fb, "W1") != "not-a-guid" && IfcGuidIsValid(IdOf(fb, "C1")) && IdOf(fb, "C1") != "4123456789ABCDEFGHIJKL",
                "guid u3: an invalid stored id is replaced by a valid generated one");
  d8test::Check(Report(repbad, "W1") && Report(repbad, "C1") && !Report(repbad, "W2"), "guid u3: the report names the two elements with an invalid id and no other");

  // u4: duplicates.
  IfcModelSpec dup = Model();
  Find(dup, "W1")->parameters.push_back({"IfcGUID", kA});
  Find(dup, "C1")->parameters.push_back({"IfcGUID", kA});
  std::vector<std::string> repdup;
  const File fd = Parse(WriteIfc4(dup, &repdup));
  d8test::Check(IdOf(fd, "W1") == kA && IdOf(fd, "C1") != kA && IfcGuidIsValid(IdOf(fd, "C1")), "guid u4: the first holder keeps the id, the second gets a generated one");
  d8test::Check(Report(repdup, "C1") && !Report(repdup, "W1"), "guid u4: the report names the second holder only");
  std::set<std::string> uniq;
  for (const auto& kv : fd.ents)
    if (!kv.second.args.empty() && kv.second.args[0].size() == 24 && kv.second.args[0][0] == '\'') uniq.insert(Unquote(kv.second.args[0]));
  size_t rooted = 0;
  for (const auto& kv : fd.ents)
    if (!kv.second.args.empty() && kv.second.args[0].size() == 24 && kv.second.args[0][0] == '\'') ++rooted;
  d8test::Check(rooted == uniq.size() && rooted > 10, "guid u4: every GlobalId in the file is unique");

  // u5, u6: IfcStoreGuids.
  IfcModelSpec s = Model();
  Find(s, "W2")->parameters.push_back({"IfcGUID", kA});          // valid: kept
  Find(s, "C1")->parameters.push_back({"IfcGUID", "bad"});       // invalid: replaced
  Find(s, "B1")->parameters.push_back({"IfcGUID", kA});          // duplicate of W2's: replaced (W2 is the first holder in model order)
  Find(s, "S1")->parameters.push_back({"Colour", "red"});        // other parameter: kept, IfcGUID appended
  const File before = Parse(WriteIfc4(Model()));                 // ids of the untouched model (no parameters at all)
  const int changed = IfcStoreGuids(s);
  d8test::Check(changed == 4, "guid u5: four elements changed (W1 missing, C1 invalid, S1 missing, B1 duplicate); W2 kept");
  d8test::Check(Param(*Find(s, "W2")) == kA, "guid u5: a valid unused stored id is left alone");
  bool all_valid = true;
  std::set<std::string> ids;
  for (const IfcStoreySpec& st : s.storeys)
    for (const IfcElementSpec& e : st.elements) {
      all_valid = all_valid && IfcGuidIsValid(Param(e));
      ids.insert(Param(e));
    }
  d8test::Check(all_valid && ids.size() == 5, "guid u5: every element holds a valid IfcGUID and the five are different");
  d8test::Check(Find(s, "S1")->parameters.size() == 2 && Find(s, "S1")->parameters[0].first == "Colour", "guid u5: the other parameters of an element are kept in front");
  d8test::Check(Param(*Find(s, "C1")) != "bad" && Param(*Find(s, "B1")) != kA, "guid u5: the invalid id and the second holder of a duplicate were replaced");
  d8test::Check(IfcStoreGuids(s) == 0, "guid u5: a second call changes nothing");
  // u6: the stored ids are the ones of a full export of the model before storing (W1, S1 had none; C1 and B1's generated ids depend only on position).
  // The expectation is the id that the plain model gets: element by element the ids of `before`.
  d8test::Check(Param(*Find(s, "W1")) == IdOf(before, "W1") && Param(*Find(s, "S1")) == IdOf(before, "S1") && Param(*Find(s, "C1")) == IdOf(before, "C1") &&
                    Param(*Find(s, "B1")) == IdOf(before, "B1"),
                "guid u6: the stored ids are the GlobalIds a full export wrote for these elements");
  const File after = Parse(WriteIfc4(s));
  d8test::Check(IdOf(after, "W1") == IdOf(before, "W1") && IdOf(after, "S1") == IdOf(before, "S1") && IdOf(after, "C1") == IdOf(before, "C1") && IdOf(after, "B1") == IdOf(before, "B1") &&
                    IdOf(after, "W2") == kA,
                "guid u6: exporting with the stored ids gives the same GlobalIds as before for the four elements and kA for W2");

  // u7: stability under reordering, renaming, moving; negative control without stored ids.
  IfcModelSpec t = Model();
  const File first = Parse(WriteIfc4(t));
  IfcModelSpec plain_reordered = t;
  std::swap(plain_reordered.storeys[0].elements[0], plain_reordered.storeys[0].elements[1]);  // W1 <-> W2
  const File pr = Parse(WriteIfc4(plain_reordered));
  d8test::Check(IdOf(pr, "W1") != IdOf(first, "W1") && IdOf(pr, "W2") != IdOf(first, "W2"), "guid u7: without stored ids swapping two walls changes both ids (negative control)");
  IfcStoreGuids(t);
  IfcModelSpec moved = t;
  std::swap(moved.storeys[0].elements[0], moved.storeys[0].elements[1]);
  std::swap(moved.storeys[0].elements[1], moved.storeys[0].elements[2]);
  moved.storeys[0].elements[0].origin.x += 10.0;
  const std::string c1_old = Param(*Find(t, "C1")), w1_old = Param(*Find(t, "W1")), w2_old = Param(*Find(t, "W2"));
  Find(moved, "W1")->name = "Wall one renamed";
  const File fm = Parse(WriteIfc4(moved));
  d8test::Check(IdOf(fm, "Wall one renamed") == w1_old && IdOf(fm, "W2") == w2_old && IdOf(fm, "C1") == c1_old, "guid u7: with stored ids the elements keep their ids after reordering, renaming and moving");
  // u8: all ids unique and valid with storing.
  std::set<std::string> uniq2;
  size_t rooted2 = 0;
  bool valid2 = true;
  for (const auto& kv : fm.ents) {
    if (kv.second.args.empty() || kv.second.args[0].size() != 24 || kv.second.args[0][0] != '\'') continue;
    ++rooted2;
    valid2 = valid2 && IfcGuidIsValid(Unquote(kv.second.args[0]));
    unsigned long long hi, lo;
    valid2 = valid2 && DecodeGuid(Unquote(kv.second.args[0]), hi, lo);
    uniq2.insert(Unquote(kv.second.args[0]));
  }
  d8test::Check(rooted2 > 10 && valid2 && rooted2 == uniq2.size(), "guid u8: all GlobalIds of the file decode as 128-bit ids and are unique");

  // u8: the spatial aggregation relations are present and each carries a valid id (project > site > building > storeys).
  {
    const File fa = Parse(WriteIfc4(Model()));
    const std::vector<int> proj = IdsOf(fa.ents, "IFCPROJECT"), site = IdsOf(fa.ents, "IFCSITE"), bld = IdsOf(fa.ents, "IFCBUILDING"), sts = IdsOf(fa.ents, "IFCBUILDINGSTOREY");
    const std::vector<int> rels = IdsOf(fa.ents, "IFCRELAGGREGATES");
    bool ps = false, sb = false, bs = false;
    bool ids_ok = rels.size() == 3;
    for (int r : rels) {
      const auto& a = fa.ents.at(r).args;
      ids_ok = ids_ok && a.size() == 6 && IfcGuidIsValid(Unquote(a[0]));
      const int whole = RefId(a[4]);
      const std::vector<int> parts = RefList(a[5]);
      if (proj.size() == 1 && site.size() == 1 && whole == proj[0] && parts == std::vector<int>{site[0]}) ps = true;
      if (site.size() == 1 && bld.size() == 1 && whole == site[0] && parts == std::vector<int>{bld[0]}) sb = true;
      if (bld.size() == 1 && sts.size() == 2 && whole == bld[0] && parts == sts) bs = true;
    }
    d8test::Check(ids_ok && ps && sb && bs, "guid u8: three aggregation relations (project to site, site to building, building to its two storeys) each with a valid GlobalId");
  }

  // u5: the id generated for an element is also taken (a later element that stores exactly that text is a duplicate and gets its own generated id);
  // and where an element has two IfcGUID parameters the first one counts.
  {
    const File ref = Parse(WriteIfc4(Model()));
    IfcModelSpec c = Model();
    Find(c, "W2")->parameters.push_back({"IfcGUID", IdOf(ref, "W1")});  // W1 has no parameter: it is given IdOf(ref, "W1"); W2 stores the same text
    const int k = IfcStoreGuids(c);
    std::set<std::string> distinct;
    for (const IfcStoreySpec& st : c.storeys)
      for (const IfcElementSpec& e : st.elements) distinct.insert(Param(e));
    d8test::Check(k == 5 && Param(*Find(c, "W1")) == IdOf(ref, "W1") && Param(*Find(c, "W2")) == IdOf(ref, "W2") && distinct.size() == 5,
                  "guid u5: an id stored by hand that equals the id just generated for an earlier element is replaced (all five ids end up different)");
    IfcModelSpec two = Model();
    Find(two, "C1")->parameters.push_back({"IfcGUID", kA});
    Find(two, "C1")->parameters.push_back({"IfcGUID", kB});
    std::vector<std::string> rt;
    const File ft = Parse(WriteIfc4(two, &rt));
    d8test::Check(IdOf(ft, "C1") == kA && rt.empty(), "guid u1: with two IfcGUID parameters on one element the first one is the GlobalId");
    IfcModelSpec twobad = Model();
    Find(twobad, "C1")->parameters.push_back({"IfcGUID", "bad"});
    Find(twobad, "C1")->parameters.push_back({"IfcGUID", kB});
    const File ftb = Parse(WriteIfc4(twobad));
    d8test::Check(IdOf(ftb, "C1") != kB && IfcGuidIsValid(IdOf(ftb, "C1")), "guid u3: when the first of two IfcGUID parameters is invalid the second does not stand in for it");
  }

  // u9: hidden elements and the model's switches.
  IfcModelSpec h = Model();
  Find(h, "W1")->visible = false;
  h.visible_only = true;
  h.split_multistorey = true;
  const int n = IfcStoreGuids(h);
  d8test::Check(n == 5 && !Param(*Find(h, "W1")).empty() && h.visible_only && h.split_multistorey, "guid u9: a hidden element gets its id too, and the switches of the model stay as they were");
  const File fh = Parse(WriteIfc4(h));
  d8test::Check(ElementId(fh.ents, "W1") == -1 && IdOf(fh, "W2") == Param(*Find(h, "W2")), "guid u9: the visible-only export leaves the hidden element out and keeps the ids of the others");
  {
    const File all = Parse(WriteIfc4(Model()));  // the uncut export with every element shown: the ids that must have been stored
    bool same = true;
    for (const IfcStoreySpec& st : h.storeys)
      for (const IfcElementSpec& e : st.elements) same = same && Param(e) == IdOf(all, e.name);
    d8test::Check(same, "guid u9: the stored ids of the five elements, the hidden one included, are the ids of the export with everything shown");
  }

  // u9: a wall that crosses the storey at 3.0 (z 0 to 6, listed in the storey at 3.0) is cut in two by the export with split_multistorey and its lower piece moves to
  // the storey at 0, which shifts the positions (and so the generated ids) of the elements after it; the ids are stored for the elements of the model, the ones a full
  // export without cutting writes (the uncut wall counts once).
  IfcModelSpec t2 = Model();
  IfcElementSpec tall = Elem(IfcElementKind::Wall, "Tall", 4, 0.2, 6.0);  // listed first in the storey at 3.0 but starting at z 0: its lower piece goes to the storey at 0
  t2.storeys[1].elements.insert(t2.storeys[1].elements.begin(), tall);
  t2.split_multistorey = true;
  IfcModelSpec unsplit = t2;
  unsplit.split_multistorey = false;
  const File before_split = Parse(WriteIfc4(unsplit));
  const File cut = Parse(WriteIfc4(t2));
  d8test::Check(ElementId(cut.ents, "Tall [1/2]") >= 0 && ElementId(cut.ents, "Tall [2/2]") >= 0, "guid u9: (setup) the tall wall is cut into two pieces when split_multistorey is on");
  const int n2 = IfcStoreGuids(t2);
  bool match = n2 == 6 && t2.split_multistorey;
  for (const IfcStoreySpec& st : t2.storeys)
    for (const IfcElementSpec& e : st.elements) match = match && Param(e) == IdOf(before_split, e.name);
  d8test::Check(match, "guid u9: with split_multistorey on, IfcStoreGuids stores for the six elements of the model the ids of the uncut export (the cut pieces are not counted)");
}
